#include "utility/addperf.h"
#include <QChildEvent>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QLabel>
#include <QPalette>
#include <QMenu>
#include <QLayout>
#include <QVector>
#include <QApplication>
#include <QAction>
#include <QDesktopServices>
#include <QHelpEvent>
#include <QToolButton>
#include <QStyle>
#include <QClipboard>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QScopeGuard>
#include <QStackedLayout>

#include <QCoro/QCoroSignal>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/delegate.h"
#include "bricklink/item.h"
#include "bricklink/picture.h"
#include "common/application.h"
#include "common/eventfilter.h"
#include "common/uihelpers.h"
#include "ldraw/library.h"
#include "ldraw/partimagerenderer.h"
#include "ldraw/renderwidget.h"
#include "picturewidget.h"
#include "renderimagedialog.h"
#include "rendersettingsdialog.h"



#include <memory>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QScrollBar>
#include <QPainter>
#include <QMouseEvent>
#include <QPersistentModelIndex>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QTableView>
#include <QTimer>
#include <QToolTip>
#include <QAbstractButton>
#include "bricklink/database.h"
#include "bricklink/lot.h"
#include "common/documentmodel.h"
#include "ldraw/part.h"
#include "databaseresetguard.h"

namespace {

class ModelAvailability : public QObject
{
public:
    enum State { Loading = 0, Available = 1, Missing = 2 };

    explicit ModelAvailability(LDraw::Library *library)
        : QObject(library), m_library(library)
    {
        connect(&m_timer, &QTimer::timeout, this, [this]() { notify(); });
        m_timer.setSingleShot(true);
        m_timer.setInterval(20);
        connect(library, &LDraw::Library::libraryAboutToBeReset, this, [this]() { reset(); });
        connect(library, &LDraw::Library::libraryReset, this, [this]() { reset(); });
        connect(library, &LDraw::Library::validChanged, this, [this]() { reset(); });
    }

    bool available(const QByteArray &rawId)
    {
        if (!m_library || rawId.isEmpty())
            return false;
        const QByteArray id(rawId.constData(), rawId.size());
        const auto it = m_cache.constFind(id);
        if (it != m_cache.cend())
            return *it == Available;
        const auto status = m_library->updateStatus();
        if (status == LDraw::UpdateStatus::Updating)
            return false;
        m_cache.insert(id, Loading);
        const quint64 generation = m_generation;
        m_library->partFromBrickLinkId(id).then(this, [this, id, generation](const LDraw::PartRef &part) {
            if (generation != m_generation)
                return;
            if (m_library && (m_library->updateStatus() == LDraw::UpdateStatus::Updating)) {
                m_cache.remove(id);
                return;
            }
            m_cache[id] = part ? Available : Missing;
            if (part && !m_timer.isActive())
                m_timer.start();
        });
        return false;
    }

    struct Watcher {
        QPointer<QObject> owner;
        std::function<void()> callback;
    };

    void watch(QObject *owner, std::function<void()> callback)
    {
        for (auto &w : m_watchers) {
            if (w.owner == owner) {
                w.callback = std::move(callback);
                return;
            }
        }
        m_watchers.append({ owner, std::move(callback) });
    }

private:
    void reset()
    {
        ++m_generation;
        m_cache.clear();
        if (!m_timer.isActive())
            m_timer.start();
    }

    void notify()
    {
        for (qsizetype i = m_watchers.size(); i-- > 0; ) {
            if (!m_watchers.at(i).owner)
                m_watchers.removeAt(i);
        }
        const auto watchers = m_watchers;
        for (const auto &w : watchers) {
            if (w.owner)
                w.callback();
        }
    }

    QPointer<LDraw::Library> m_library;
    QHash<QByteArray, State> m_cache;
    QVector<Watcher> m_watchers;
    QTimer m_timer;
    quint64 m_generation = 0;
};

ModelAvailability *modelAvailability()
{
    auto *lib = LDraw::library();
    if (!lib)
        return nullptr;
    static QPointer<ModelAvailability> cache;
    if (!cache || cache->parent() != lib)
        cache = new ModelAvailability(lib);
    return cache;
}

QWidget *showCorner3D(QWidget *host, QWidget *owner, const QRect &area,
                      const BrickLink::Item *item, const BrickLink::Color *color,
                      int leftInset = 0, std::function<void()> closed = {});
void closeCorner3D();
QWidget *corner3DFor(const QWidget *owner);
void setCorner3DArea(QWidget *overlay, const QRect &area);

class Picture3DClickFilter : public QObject
{
public:
    Picture3DClickFilter(QWidget *picture, QWidget *buttonHost)
        : QObject(picture), m_picture(picture), m_host(buttonHost ? buttonHost : picture)
    {
        setObjectName(u"Picture3DClickFilter"_qs);
        m_button = new QToolButton(m_host);
        m_button->setObjectName(u"Picture3DCornerButton"_qs);
        m_button->setText(u"3D"_qs);
        m_button->setAccessibleName(PictureWidget::tr("Open 3D view"));
        m_button->setToolTip(PictureWidget::tr("Open a 3D view to rotate and zoom this part"));
        m_button->setFocusPolicy(Qt::NoFocus);
        m_button->setCursor(Qt::PointingHandCursor);
        m_button->setStyleSheet(u"QToolButton { background: #1a5060; color: #ffffff; border: 1px solid #ffffff;"
                                u" border-radius: 3px; padding: 0px; margin: 0px; font-size: 10px; font-weight: 700; }"
                                u"QToolButton:hover { background: #0e7490; }"_qs);
        m_button->hide();
        picture->installEventFilter(this);
        m_button->installEventFilter(this);
        m_button->setCheckable(true);
        connect(m_button, &QToolButton::clicked, this, [this]() { toggle(); });
        if (auto *cache = modelAvailability()) {
            QPointer<Picture3DClickFilter> guard(this);
            cache->watch(this, [guard]() {
                if (guard)
                    guard->refresh();
            });
        }
    }

    ~Picture3DClickFilter() override
    {
        if (corner3DFor(m_picture))
            closeCorner3D();
        if (m_button)
            m_button->deleteLater();
    }

    void toggle()
    {
        if (corner3DFor(m_picture)) {
            closeCorner3D();
            refresh();
            return;
        }
        const auto *item = m_item.resolve();
        if (!item || !PictureWidget::has3DModel(item)) {
            refresh();
            return;
        }
        const QRect area = m_host == m_picture ? m_picture->rect() : m_picture->geometry();
        QPointer<Picture3DClickFilter> guard(this);
        showCorner3D(m_host, m_picture, area, item, m_color.resolve(), 0, [guard]() {
            if (guard && guard->m_button) {
                guard->m_button->setChecked(false);
                guard->refresh();
            }
        });
        refresh();
    }

    void set(const BrickLink::Item *item, const BrickLink::Color *color)
    {
        if ((item != m_item.resolve() || color != m_color.resolve()) && corner3DFor(m_picture))
            closeCorner3D();
        m_item = SavedItem(item);
        m_color = SavedColor(color);
        if (auto *cache = modelAvailability()) {
            QPointer<Picture3DClickFilter> guard(this);
            cache->watch(this, [guard]() {
                if (guard)
                    guard->refresh();
            });
        }
        refresh();
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_button) {
            if (e->type() == QEvent::MouseButtonDblClick)
                return true; // a double-click on the corner button must not open another action
            return false;
        }
        if (o == m_picture) {
            switch (e->type()) {
            case QEvent::Resize:
            case QEvent::Move:
                if (auto *live = corner3DFor(m_picture))
                    setCorner3DArea(live, m_host == m_picture ? m_picture->rect() : m_picture->geometry());
                refresh();
                break;
            case QEvent::Hide:
                if (corner3DFor(m_picture))
                    closeCorner3D();
                refresh();
                break;
            case QEvent::Show:
                refresh();
                break;
            default:
                break;
            }
        }
        return false;
    }

private:
    void refresh()
    {
        if (!m_button)
            return;
        const auto *item = m_item.resolve();
        const QRect area = m_host == m_picture ? m_picture->rect() : m_picture->geometry();
        const QRect r = PictureWidget::corner3DRect(area);
        const bool show = item && r.isValid() && PictureWidget::has3DModel(item)
                && (m_host == m_picture || !m_picture->isHidden());
        const bool live = corner3DFor(m_picture) != nullptr;
        m_button->setChecked(live);
        if (show && !live) {
            m_button->setGeometry(r);
            m_button->show();
            m_button->raise();
        } else {
            m_button->hide();
        }
    }

    QWidget *m_picture;
    QWidget *m_host;
    QPointer<QToolButton> m_button;
    SavedItem m_item;
    SavedColor m_color;
};

const BrickLink::Lot *picture3DLot(const QModelIndex &index)
{
    const QVariant value = index.data(DocumentModel::LotPointerRole);
    if (value.metaType() == QMetaType::fromType<BrickLink::Lot *>())
        return value.value<BrickLink::Lot *>();
    return value.value<const BrickLink::Lot *>();
}

} // namespace

namespace {

class Inline3DOverlay : public QWidget
{
public:
    Inline3DOverlay(QWidget *host, const QRect &area, const BrickLink::Item *item,
                    const BrickLink::Color *color, std::function<void()> closed)
        : QWidget(host), m_item(item), m_color(color), m_closed(std::move(closed))
    {
        setObjectName(u"Part3DInline"_qs);
        setProperty("partId", QString::fromLatin1(item->id()));
        setProperty("colorId", color ? int(color->id()) : -1);
        setAttribute(Qt::WA_StyledBackground, true);
        setAutoFillBackground(true);
        QPalette pal = palette();
        pal.setColor(QPalette::Window, QColor(22, 27, 34));
        setPalette(pal);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        setMinimumSize(0, 0);
        setToolTip(PictureWidget::tr("Drag to rotate. Click to return to the 2D picture."));
        setGeometry(area);

        m_fallback = new QLabel(this);
        m_fallback->setObjectName(u"Part3DInlineFallback"_qs);
        m_fallback->setAlignment(Qt::AlignCenter);
        m_fallback->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_fallback->setGeometry(rect());

        m_status = new QLabel(this);
        m_status->setObjectName(u"Part3DInlineStatus"_qs);
        m_status->setTextFormat(Qt::PlainText);
        m_status->setWordWrap(true);
        m_status->setAlignment(Qt::AlignCenter);
        m_status->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_status->setStyleSheet(u"QLabel { color: white; background: rgba(13,17,23,180); border: none; font-size: 9px; padding: 0; }"_qs);

        if (LDraw::RenderWidget::isGPUSupported() && LDraw::library()) {
            m_render = new LDraw::RenderWidget(Application::inst()->qmlEngine(), this);
            m_render->setObjectName(u"Part3DInlineRenderer"_qs);
            m_render->setMinimumSize(0, 0);
            m_render->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
            if (m_render->layout())
                m_render->layout()->setSizeConstraint(QLayout::SetNoConstraint);
            for (auto *w : m_render->findChildren<QWidget *>()) {
                w->setMinimumSize(0, 0);
                w->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
            }
            m_render->setGeometry(rect());
            m_render->hide();
        }

        showFallback(PictureWidget::tr("Loading 3D model…"));
        if (!LDraw::library()) {
            showFallback(PictureWidget::tr("No 3D model is available for this part. Showing the 2D picture."));
        } else {
            LDraw::library()->partFromBrickLinkId(item->id())
                .then(this, [this](const LDraw::PartRef &part) {
                    if (m_done)
                        return;
                    if (!part) {
                        showFallback(PictureWidget::tr("No 3D model is available for this part. Showing the 2D picture."));
                        return;
                    }
                    if (!m_render || m_render->findChild<QLabel *>(u"LDrawRenderError"_qs)) {
                        showFallback(PictureWidget::tr("The 3D view is not available. Showing the 2D picture."));
                        return;
                    }
                    const auto *it = m_item.resolve();
                    if (!it)
                        return;
                    m_render->setItemAndColor(it, m_color.resolve());
                    m_fallback->hide();
                    m_status->hide();
                    m_render->setGeometry(rect());
                    m_render->show();
                    track(this);
                });
        }

        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                this, [this](const BrickLink::PictureRef &) {
                    if (!m_done && m_fallback->isVisible())
                        updateFallback();
                });
        auto invalidate = [this]() {
            if (m_render)
                m_render->clear();
            finish();
        };
        connect(BrickLink::core()->database(), &BrickLink::Database::databaseAboutToBeReset, this, invalidate);
        if (LDraw::library())
            connect(LDraw::library(), &LDraw::Library::libraryAboutToBeReset, this, invalidate);

        track(this);
        show();
        raise();
    }

    QSize sizeHint() const override { return QSize(0, 0); }
    QSize minimumSizeHint() const override { return QSize(0, 0); }

    bool isCorner() const { return m_corner; }

    void recolor(const BrickLink::Color *color)
    {
        if (m_done)
            return;
        m_color = SavedColor(color);
        setProperty("colorId", color ? int(color->id()) : -1);
        const auto *item = m_item.resolve();
        if (m_render && m_render->isVisible() && item)
            m_render->setItemAndColor(item, color);
        else
            updateFallback();
    }

    std::function<bool(QWheelEvent *)> colorWheel;

    void setColorWheel(std::function<bool(QWheelEvent *)> callback)
    {
        colorWheel = std::move(callback);
        track(this);
    }

    void makeCorner(int leftInset)
    {
        m_corner = true;
        m_leftInset = leftInset;
        setObjectName(u"Part3DCornerLive"_qs);
        setCursor(Qt::SizeAllCursor);
        setFocusPolicy(Qt::NoFocus);
        setToolTip(PictureWidget::tr("Drag to rotate. Use the mouse wheel or pinch to zoom. Click 3D again to return to the 2D picture."));
        QPalette pal = palette();
        pal.setColor(QPalette::Window, Qt::white);
        setPalette(pal);

        m_toggle = new QToolButton(this);
        m_toggle->setObjectName(u"Part3DCornerLiveToggle"_qs);
        m_toggle->setText(u"3D"_qs);
        m_toggle->setCheckable(true);
        m_toggle->setChecked(true);
        m_toggle->setAccessibleName(PictureWidget::tr("Return to 2D picture"));
        m_toggle->setToolTip(PictureWidget::tr("Return to the 2D picture"));
        m_toggle->setFocusPolicy(Qt::NoFocus);
        m_toggle->setCursor(Qt::PointingHandCursor);
        m_toggle->setStyleSheet(u"QToolButton { background: #f5b942; color: #111827; border: 1px solid #ffffff;"
                                u" border-radius: 3px; padding: 0px; margin: 0px; font-size: 10px; font-weight: 700; }"
                                u"QToolButton:hover { background: #ffd166; }"_qs);
        m_toggle->show();
        track(this);
        arrange();
    }

    QToolButton *toggleButton() const { return m_toggle; }

    void addVariantButton(const QRect &relative, const QString &text, std::function<void()> clicked)
    {
        auto *button = new QToolButton(this);
        button->setObjectName(u"Part3DCornerLiveVariants"_qs);
        button->setText(text);
        button->setToolTip(PictureWidget::tr("View variants"));
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(u"QToolButton { background: #1a7f8a; color: #ffffff; border: none;"
                              u" border-radius: 6px; padding: 0px; margin: 0px; font-size: 10px; font-weight: 700; }"_qs);
        button->setGeometry(relative);
        button->show();
        m_variants = button;
        connect(button, &QToolButton::clicked, this, std::move(clicked));
        track(this);
    }

    void setDoubleClick(std::function<void(const QPoint &)> callback)
    {
        m_doubleClick = std::move(callback);
    }

    void toggleWithDelay()
    {
        if (m_done)
            return;
        // Keep the visible state until the toggle actually happens.
        if (m_toggle)
            m_toggle->setChecked(true);
        const int delay = m_doubleClick && !m_tableDoubleClickImmediate ? QApplication::doubleClickInterval() : 0;
        if (m_togglePending)
            return;
        m_togglePending = true;
        QTimer::singleShot(delay, this, [this]() {
            if (!m_done && m_togglePending)
                finish();
        });
    }

    void finish(bool notify = true)
    {
        if (m_done)
            return;
        m_done = true;
        hide();
        setObjectName(QString());
        deleteLater();
        auto cb = std::move(m_closed);
        m_closed = nullptr;
        if (notify && cb)
            cb();
    }

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        QWidget::resizeEvent(e);
        arrange();
    }

    void mousePressEvent(QMouseEvent *e) override { e->accept(); }
    void mouseReleaseEvent(QMouseEvent *e) override { e->accept(); }
    void mouseDoubleClickEvent(QMouseEvent *e) override { e->accept(); }
    void wheelEvent(QWheelEvent *e) override { e->accept(); }

    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (m_done)
            return false;
        switch (e->type()) {
        case QEvent::ChildAdded: {
            auto *child = static_cast<QChildEvent *>(e)->child();
            if (auto *w = qobject_cast<QWidget *>(child))
                track(w);
            break;
        }
        case QEvent::MouseButtonPress: {
            auto *me = static_cast<QMouseEvent *>(e);
            if (m_corner && isControl(o))
                return false;
            m_pressed = me->button() == Qt::LeftButton;
            m_press = me->globalPosition().toPoint();
            m_dragged = false;
            break;
        }
        case QEvent::MouseButtonDblClick: {
            if (!m_corner)
                break;
            m_pressed = false;
            m_togglePending = false;
            auto *me = static_cast<QMouseEvent *>(e);
            if (me->button() == Qt::LeftButton && m_doubleClick) {
                const QPoint pos = me->globalPosition().toPoint();
                auto callback = m_doubleClick;
                QTimer::singleShot(0, this, [this, callback, pos]() {
                    if (!m_done)
                        callback(pos);
                });
                return true;
            }
            break;
        }
        case QEvent::MouseMove: {
            auto *me = static_cast<QMouseEvent *>(e);
            if (m_pressed && (me->globalPosition().toPoint() - m_press).manhattanLength()
                    >= std::max(3, QApplication::startDragDistance() / 2))
                m_dragged = true;
            break;
        }
        case QEvent::Wheel:
            if (colorWheel && !m_corner && colorWheel(static_cast<QWheelEvent *>(e))) {
                e->accept();
                return true;
            }
            break;
        case QEvent::MouseButtonRelease: {
            auto *me = static_cast<QMouseEvent *>(e);
            if (m_corner) {
                m_pressed = false;
                break; // Only the 3D button returns this picture to 2D.
            }
            if (m_pressed && me->button() == Qt::LeftButton) {
                m_pressed = false;
                const QPoint pos = me->globalPosition().toPoint();
                if (!m_dragged && (pos - m_press).manhattanLength() < QApplication::startDragDistance()
                        && rect().contains(mapFromGlobal(pos))) {
                    QTimer::singleShot(0, this, [this]() { finish(); });
                }
            }
            break;
        }
        default:
            break;
        }
        Q_UNUSED(o);
        return false;
    }

private:
    bool isControl(QObject *o) const
    {
        return o && (o == m_toggle || o == m_variants);
    }

    void track(QWidget *w)
    {
        w->removeEventFilter(this);
        w->installEventFilter(this);
        for (auto *child : w->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            track(child);
    }

    void updateFallback()
    {
        const auto *it = m_item.resolve();
        if (!it || !BrickLink::core() || !BrickLink::core()->pictureCache())
            return;
        auto pic = BrickLink::core()->pictureCache()->picture(it, m_color.resolve(), true);
        if (pic && pic->isValid() && !pic->image().isNull())
            m_fallback->setPixmap(QPixmap::fromImage(pic->image().scaled(
                std::max(1, width()), std::max(1, height() * 2 / 3),
                Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }

    void showFallback(const QString &message)
    {
        if (m_render)
            m_render->hide();
        updateFallback();
        m_fallback->show();
        m_status->setText(message);
        setToolTip(message + QChar(10) + PictureWidget::tr("Click to return to the 2D picture."));
        m_status->show();
        if (m_corner)
            setToolTip(message + QChar(10) + PictureWidget::tr("Click 3D to return to the 2D picture."));
        arrange();
    }

    void arrange()
    {
        if (!m_fallback)
            return;
        const int statusH = std::max(1, height() / 3);
        m_fallback->setGeometry(0, 0, width(), std::max(1, height() - statusH));
        m_status->setGeometry(0, height() - statusH, width(), statusH);
        if (m_render)
            m_render->setGeometry(rect());
        m_status->raise();
        if (m_toggle) {
            m_toggle->setGeometry(PictureWidget::corner3DRect(rect(), m_leftInset));
            m_toggle->raise();
        }
        if (m_variants)
            m_variants->raise();
    }

    SavedItem m_item;
    SavedColor m_color;
    std::function<void()> m_closed;
    QLabel *m_fallback = nullptr;
    QLabel *m_status = nullptr;
    LDraw::RenderWidget *m_render = nullptr;
    bool m_done = false;
    bool m_pressed = false;
    bool m_dragged = false;
    QPoint m_press;
    bool m_corner = false;
    int m_leftInset = 0;
    QToolButton *m_toggle = nullptr;
    QToolButton *m_variants = nullptr;
    std::function<void(const QPoint &)> m_doubleClick;
    bool m_togglePending = false;
    bool m_tableDoubleClickImmediate = true;
};

class Inline3DClickFilter : public QObject
{
public:
    Inline3DClickFilter(QWidget *source, std::function<QRect()> area)
        : QObject(source), m_source(source), m_area(std::move(area))
    {
        setObjectName(u"Part3DInlineClick"_qs);
        source->installEventFilter(this);
    }

    // Several pictures may share a host; identify the overlay showing this picture.
    QWidget *overlay() const
    {
        return m_overlay && m_overlay->objectName() == u"Part3DInline"_qs ? m_overlay.data() : nullptr;
    }

    void updateColor(const BrickLink::Color *color)
    {
        m_color = SavedColor(color);
    }

    void set(const BrickLink::Item *item, const BrickLink::Color *color)
    {
        if (overlay() && (m_item.resolve() != item || m_color.resolve() != color))
            static_cast<Inline3DOverlay *>(m_overlay.data())->finish();
        m_item = SavedItem(item);
        m_color = SavedColor(color);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o != m_source)
            return false;
        switch (e->type()) {
        case QEvent::Resize: {
            const QRect r = area();
            if (overlay() && overlay()->geometry() != r)
                overlay()->setGeometry(r);
            break;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick: {
            auto *me = static_cast<QMouseEvent *>(e);
            m_pressed = me->button() == Qt::LeftButton && m_item.resolve()
                    && PictureWidget::has3DModel(m_item.resolve())
                    && area().contains(me->position().toPoint());
            if (m_pressed) {
                m_press = me->globalPosition().toPoint();
                e->accept();
                return true;
            }
            break;
        }
        case QEvent::MouseButtonRelease: {
            auto *me = static_cast<QMouseEvent *>(e);
            if (m_pressed && me->button() == Qt::LeftButton) {
                m_pressed = false;
                if ((me->globalPosition().toPoint() - m_press).manhattanLength() < QApplication::startDragDistance()
                        && area().contains(me->position().toPoint())) {
                    const SavedItem item = m_item;
                    const SavedColor color = m_color;
                    QTimer::singleShot(0, this, [this, item, color]() {
                        if (!item.resolve() || overlay())
                            return;
                        QToolTip::hideText();
                        m_overlay = new Inline3DOverlay(m_source, area(), item.resolve(), color.resolve(), nullptr);
                    });
                }
                e->accept();
                return true;
            }
            break;
        }
        default:
            break;
        }
        return false;
    }

private:
    QRect area() const { return m_area ? m_area() : m_source->rect(); }

    QWidget *m_source;
    std::function<QRect()> m_area;
    SavedItem m_item;
    SavedColor m_color;
    QPointer<QWidget> m_overlay;
    bool m_pressed = false;
    QPoint m_press;
};

QPointer<Inline3DOverlay> &activeCorner3D()
{
    static QPointer<Inline3DOverlay> active;
    return active;
}

QPointer<QWidget> &activeCorner3DOwner()
{
    static QPointer<QWidget> owner;
    return owner;
}

void closeCorner3D()
{
    auto overlay = activeCorner3D();
    activeCorner3D() = nullptr;
    activeCorner3DOwner() = nullptr;
    if (overlay)
        overlay->finish(true);
}

QWidget *corner3DFor(const QWidget *owner)
{
    if (owner && activeCorner3D() && activeCorner3DOwner() == owner)
        return activeCorner3D();
    return nullptr;
}

QWidget *showCorner3D(QWidget *host, QWidget *owner, const QRect &area,
                      const BrickLink::Item *item, const BrickLink::Color *color,
                      int leftInset, std::function<void()> closed)
{
    closeCorner3D();
    if (!host || !item || !BrickLink::core() || !PictureWidget::has3DModel(item))
        return nullptr;
    QToolTip::hideText();
    auto *overlay = new Inline3DOverlay(host, area, item, color, std::move(closed));
    overlay->makeCorner(leftInset);
    QObject::connect(overlay->toggleButton(), &QToolButton::clicked, overlay, [overlay]() {
        overlay->toggleWithDelay();
    });
    activeCorner3D() = overlay;
    activeCorner3DOwner() = owner;
    return overlay;
}

void setCorner3DArea(QWidget *overlay, const QRect &area)
{
    if (overlay)
        overlay->setGeometry(area);
}

} // namespace

namespace {

class TableCorner3D : public QObject
{
public:
    TableCorner3D(QTableView *table, const QModelIndex &index,
                  std::function<QRect(const QModelIndex &)> badge,
                  std::function<void(const QModelIndex &)> showVariants)
        : QObject(table), m_table(table), m_index(index), m_badge(std::move(badge)),
          m_showVariants(std::move(showVariants))
    {
        const auto *lot = picture3DLot(index);
        m_lot = lot;
        m_item = SavedItem(lot->item());
        m_color = SavedColor(lot->color());
        m_cell = table->visualRect(index);
        QPointer<TableCorner3D> guard(this);
        const int inset = lot->status() == BrickLink::Status::Exclude ? 4 : 0;
        auto *widget = showCorner3D(table->viewport(), table, m_cell, lot->item(), lot->color(), inset,
                                   [guard]() {
            if (guard) {
                guard->disconnectModel();
                guard->deleteLater();
            }
        });
        m_overlay = static_cast<Inline3DOverlay *>(widget);
        if (!m_overlay) {
            deleteLater();
            return;
        }
        m_overlay->setProperty("partRow", index.row());
        connect(m_overlay.data(), &QObject::destroyed, this, [this]() {
            disconnectModel();
            deleteLater();
        });

        m_overlay->setDoubleClick([guard](const QPoint &global) {
            if (!guard || !guard->m_table || !guard->m_index.isValid())
                return;
            QTableView *table = guard->m_table;
            closeCorner3D();
            const QPoint local = table->viewport()->mapFromGlobal(global);
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(local), QPointF(global),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(table->viewport(), &press);
            QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(local), QPointF(global),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(table->viewport(), &dbl);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(local), QPointF(global),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(table->viewport(), &release);
        });

        auto close = [guard]() {
            if (guard)
                guard->close();
        };
        for (auto *bar : { table->verticalScrollBar(), table->horizontalScrollBar() })
            m_connections.append(connect(bar, &QScrollBar::valueChanged, this, close));
        for (auto *header : { static_cast<QHeaderView *>(table->horizontalHeader()),
                              static_cast<QHeaderView *>(table->verticalHeader()) }) {
            m_connections.append(connect(header, &QHeaderView::sectionResized, this, close));
            m_connections.append(connect(header, &QHeaderView::sectionMoved, this, close));
            m_connections.append(connect(header, &QHeaderView::sortIndicatorChanged, this, close));
            m_connections.append(connect(header, &QHeaderView::sectionCountChanged, this, close));
        }
        if (auto *model = table->model()) {
            m_connections.append(connect(model, &QAbstractItemModel::modelAboutToBeReset, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::modelReset, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::layoutAboutToBeChanged, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::layoutChanged, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::rowsAboutToBeMoved, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::columnsAboutToBeRemoved, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::columnsAboutToBeMoved, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::rowsInserted, this, close));
            m_connections.append(connect(model, &QAbstractItemModel::dataChanged, this,
                [guard](const QModelIndex &topLeft, const QModelIndex &bottomRight) {
                if (!guard || !guard->m_table)
                    return;
                if (!guard->m_index.isValid()) {
                    guard->close();
                    return;
                }
                const QModelIndex idx(guard->m_index);
                if (idx.row() < topLeft.row() || idx.row() > bottomRight.row())
                    return;
                const auto *lot = picture3DLot(idx);
                if (lot != guard->m_lot || !lot || lot->item() != guard->m_item.resolve()
                        || lot->color() != guard->m_color.resolve())
                    guard->close();
            }));
        }

        new EventFilter(this, table->viewport(), { QEvent::Hide, QEvent::Resize, QEvent::Paint },
                        [guard](QObject *, QEvent *e) {
            if (!guard || !guard->m_table)
                return EventFilter::ContinueEventProcessing;
            if (e->type() == QEvent::Hide || !guard->m_index.isValid()
                    || guard->m_table->model() != guard->m_index.model()
                    || guard->m_table->visualRect(guard->m_index) != guard->m_cell)
                guard->close();
            return EventFilter::ContinueEventProcessing;
        });
    }

    void addVariants(int count)
    {
        if (!m_overlay || !m_table || !m_index.isValid() || !m_badge || !m_showVariants || count <= 0)
            return;
        const QRect b = m_badge(m_index);
        if (!b.isValid())
            return;
        QPointer<TableCorner3D> guard(this);
        m_overlay->addVariantButton(b.translated(-m_cell.topLeft()), u"+%1"_qs.arg(count), [guard]() {
            if (!guard || !guard->m_index.isValid())
                return;
            const QPersistentModelIndex idx = guard->m_index;
            const auto callback = guard->m_showVariants;
            QTableView *table = guard->m_table;
            guard->close();
            if (table) {
                QTimer::singleShot(0, table, [idx, callback]() {
                    if (idx.isValid() && callback)
                        callback(idx);
                });
            }
        });
    }

    void close()
    {
        if (m_overlay && activeCorner3D() == m_overlay)
            closeCorner3D();
    }

private:
    void disconnectModel()
    {
        for (const auto &c : std::as_const(m_connections))
            disconnect(c);
        m_connections.clear();
    }

    QPointer<QTableView> m_table;
    QPersistentModelIndex m_index;
    std::function<QRect(const QModelIndex &)> m_badge;
    std::function<void(const QModelIndex &)> m_showVariants;
    QPointer<Inline3DOverlay> m_overlay;
    const BrickLink::Lot *m_lot = nullptr;
    SavedItem m_item;
    SavedColor m_color;
    QRect m_cell;
    QVector<QMetaObject::Connection> m_connections;
};

} // namespace

QWidget *PictureWidget::showInline3D(QWidget *host, const QRect &area, const BrickLink::Item *item,
                                     const BrickLink::Color *color, std::function<void()> closed)
{
    if (!host || !item || !BrickLink::core())
        return nullptr;
    closeInline3D(host, false);
    QToolTip::hideText();
    return new Inline3DOverlay(host, area, item, color, std::move(closed));
}

void PictureWidget::recolorInline3D(QWidget *host, const BrickLink::Color *color)
{
    if (!host)
        return;
    if (auto *f = dynamic_cast<Inline3DClickFilter *>(
            host->findChild<QObject *>(u"Part3DInlineClick"_qs, Qt::FindDirectChildrenOnly)))
        f->updateColor(color);
    if (auto *overlay = dynamic_cast<Inline3DOverlay *>(inline3D(host)))
        overlay->recolor(color);
}

void PictureWidget::setInline3DColorWheel(QWidget *host, std::function<bool(QWheelEvent *)> callback)
{
    if (auto *overlay = dynamic_cast<Inline3DOverlay *>(inline3D(host))) {
        overlay->setProperty("Picture3DColorWheel", true);
        overlay->setColorWheel(std::move(callback));
    }
}

QWidget *PictureWidget::inline3D(const QWidget *host)
{
    if (!host)
        return nullptr;
    return host->findChild<QWidget *>(u"Part3DInline"_qs, Qt::FindDirectChildrenOnly);
}

bool PictureWidget::hasInline3D(const QWidget *host)
{
    return host && host->findChild<QWidget *>(u"Part3DInline"_qs) != nullptr;
}

void PictureWidget::closeInline3D(QWidget *host, bool notify)
{
    if (!host)
        return;
    const auto children = host->findChildren<QWidget *>(u"Part3DInline"_qs);
    for (auto *child : children) {
        if (auto *overlay = dynamic_cast<Inline3DOverlay *>(child))
            overlay->finish(notify);
    }
}

void PictureWidget::attachInline3D(QWidget *picture, const BrickLink::Item *item,
                                  const BrickLink::Color *color, std::function<QRect()> area)
{
    if (!picture)
        return;
    auto *f = dynamic_cast<Inline3DClickFilter *>(
        picture->findChild<QObject *>(u"Part3DInlineClick"_qs, Qt::FindDirectChildrenOnly));
    if (!f)
        f = new Inline3DClickFilter(picture, std::move(area));
    f->set(item, color);
}

bool PictureWidget::has3DModel(const BrickLink::Item *item)
{
    if (!item)
        return false;
    auto *cache = modelAvailability();
    return cache && cache->available(item->id());
}

void PictureWidget::watch3DModels(QObject *owner, std::function<void()> callback)
{
    if (!owner)
        return;
    if (auto *cache = modelAvailability())
        cache->watch(owner, std::move(callback));
}

namespace {
class ModelToggleBinder : public QObject
{
public:
    explicit ModelToggleBinder(QAbstractButton *button) : QObject(button), m_button(button)
    {
        setObjectName(u"ModelToggleBinder"_qs);
    }
    void set(const BrickLink::Item *item, bool availableHardware)
    {
        m_item = SavedItem(item);
        m_hardware = availableHardware;
        watch3DModelsAdapter();
        refresh();
    }
    void watch3DModelsAdapter()
    {
        QPointer<ModelToggleBinder> self(this);
        PictureWidget::watch3DModels(this, [self]() {
            if (self)
                self->refresh();
        });
    }
    void refresh()
    {
        if (!m_button)
            return;
        const auto *item = m_item.resolve();
        const bool show = m_hardware && item && PictureWidget::has3DModel(item);
        if (m_button->isHidden() == !show)
            return;
        m_button->setVisible(show);
    }
private:
    QPointer<QAbstractButton> m_button;
    SavedItem m_item;
    bool m_hardware = true;
};
}

void PictureWidget::bind3DToggle(QAbstractButton *button, const BrickLink::Item *item, bool availableHardware)
{
    if (!button)
        return;
    auto *binder = dynamic_cast<ModelToggleBinder *>(
        button->findChild<QObject *>(u"ModelToggleBinder"_qs, Qt::FindDirectChildrenOnly));
    if (!binder) {
        binder = new ModelToggleBinder(button);
        QSizePolicy policy = button->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        button->setSizePolicy(policy);
        button->hide();
    }
    binder->set(item, availableHardware);
}

QRect PictureWidget::corner3DRect(const QRect &cell, int leftInset)
{
    QRect r(cell.left() + 2 + leftInset, cell.top() + 2, 23, 15);
    if (r.right() > cell.right() || r.bottom() > cell.bottom())
        return { };
    return r;
}

void PictureWidget::paintCorner3D(QPainter *p, const QRect &r)
{
    ADD_PERF("model3d");
    if (!p || !r.isValid())
        return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    QFont f = p->font();
    f.setPixelSize(10);
    f.setBold(true);
    p->setFont(f);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(u"#1a5060"_qs));
    p->drawRoundedRect(QRectF(r), 3, 3);
    p->setPen(Qt::white);
    p->drawText(r, Qt::AlignCenter, u"3D"_qs);
    p->restore();
}

void PictureWidget::attach3DView(QWidget *picture, const BrickLink::Item *item, const BrickLink::Color *color)
{
    attach3DView(picture, item, color, nullptr);
}

void PictureWidget::attach3DView(QWidget *picture, const BrickLink::Item *item, const BrickLink::Color *color,
                                 QWidget *buttonHost)
{
    if (!picture)
        return;
    auto *f = dynamic_cast<Picture3DClickFilter *>(
        picture->findChild<QObject *>(u"Picture3DClickFilter"_qs, Qt::FindDirectChildrenOnly));
    if (!f)
        f = new Picture3DClickFilter(picture, buttonHost);
    f->set(item, color);
    if (!picture->property("Picture3DPassThrough").toBool())
        picture->unsetCursor();
}

void PictureWidget::attach3DTable(QTableView *table, std::function<QRect(const QModelIndex &)> variantBadge,
                                  std::function<void(const QModelIndex &)> showVariants,
                                  std::function<int(const QModelIndex &)> variantCount)
{
    struct State {
        QPoint releasePos;
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        bool mouse = false;
        bool doubleClick = false;
        bool variants = false;
    };
    auto state = std::make_shared<State>();
    auto *timer = new QTimer(table);
    timer->setSingleShot(true);
    timer->setTimerType(Qt::PreciseTimer);
    timer->setObjectName(u"Part3DTableTimer"_qs);
    auto pending = std::make_shared<QPersistentModelIndex>();
    table->setProperty("Picture3DCornerTable", true);
    QPointer<QTableView> guardedTable(table);
    watch3DModels(table, [guardedTable]() {
        if (guardedTable)
            { AddPerf::count("viewport_updates"); guardedTable->viewport()->update(); }
    });

    new EventFilter(table, table->viewport(),
                    { QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick,
                      QEvent::Hide, QEvent::KeyPress },
                    [state, timer, pending](QObject *, QEvent *e) {
        if (e->type() == QEvent::MouseButtonRelease) {
            auto *me = static_cast<QMouseEvent *>(e);
            state->releasePos = me->position().toPoint();
            state->modifiers = me->modifiers();
            state->mouse = true;
        } else if (e->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(e);
            if (me->button() == Qt::LeftButton) {
                state->doubleClick = false;
                timer->stop();
                *pending = QPersistentModelIndex();
            } else {
                timer->stop();
                *pending = QPersistentModelIndex();
            }
        } else {
            if (e->type() == QEvent::MouseButtonDblClick)
                state->doubleClick = true;
            timer->stop();
            *pending = QPersistentModelIndex();
        }
        return EventFilter::ContinueEventProcessing;
    });

    connect(timer, &QTimer::timeout, table, [table, pending, state, showVariants, variantBadge, variantCount]() {
        if (!pending->isValid() || !table->isVisible())
            return;
        const QModelIndex idx(*pending);
        *pending = QPersistentModelIndex();
        if (state->variants) {
            if (showVariants)
                showVariants(idx);
            return;
        }
        const BrickLink::Lot *lot = picture3DLot(idx);
        if (lot && lot->item() && has3DModel(lot->item()))
            {
                auto *live = new TableCorner3D(table, idx, variantBadge, showVariants);
                if (variantCount)
                    live->addVariants(variantCount(idx));
            }
    });

    connect(table, &QTableView::clicked, table,
            [table, state, timer, pending, variantBadge, showVariants](const QModelIndex &idx) {
        timer->stop();
        *pending = QPersistentModelIndex();
        const bool mouse = state->mouse;
        state->mouse = false;
        if (state->doubleClick)
            return;
        if (!idx.isValid() || idx.column() != DocumentModel::Picture)
            return;
        const Qt::KeyboardModifiers modifiers = mouse ? state->modifiers : QApplication::keyboardModifiers();
        if (modifiers & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
            return;
        state->variants = false;
        QRect badge;
        if (variantBadge && showVariants)
            badge = variantBadge(idx);
        if (mouse && badge.isValid() && badge.contains(state->releasePos)) {
            state->variants = true;
        } else {
            const BrickLink::Lot *lot = picture3DLot(idx);
            if (!mouse || !lot || !lot->item() || !has3DModel(lot->item()))
                return; // A plain click only selects the row.
            const int inset = lot->status() == BrickLink::Status::Exclude ? 4 : 0;
            const QRect button = corner3DRect(table->visualRect(idx), inset);
            if (!button.isValid() || !button.contains(state->releasePos)
                    || (badge.isValid() && badge.intersects(button)))
                return;
        }
        *pending = QPersistentModelIndex(idx);
        // Both picture actions wait, so a double-click opens only Change Part.
        timer->start(QApplication::doubleClickInterval());
    });
}

PictureWidget::PictureWidget(QWidget *parent)
    : QFrame(parent)
{
    setBackgroundRole(QPalette::Base);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
    setAutoFillBackground(true);

    w_text = new QLabel(this);
    w_text->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    w_text->setWordWrap(true);
    w_text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    w_text->setContextMenuPolicy(Qt::DefaultContextMenu);

    new EventFilter(w_text, { QEvent::ContextMenu }, [this](QObject *, QEvent *) {
        w_text->setContextMenuPolicy(w_text->hasSelectedText() ? Qt::DefaultContextMenu
                                                               : Qt::NoContextMenu);
        return EventFilter::ContinueEventProcessing;
    });

    w_image = new QLabel(this);
    w_image->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    w_image->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    w_image->setMinimumSize(2 * BrickLink::core()->standardPictureSize());
    w_image->setAutoFillBackground(true);
    w_image->setWordWrap(true);

    w_ldraw = new LDraw::RenderWidget(Application::inst()->qmlEngine(), this);

    w_stackLayout = new QStackedLayout();
    w_stackLayout->setStackingMode(QStackedLayout::StackAll);

    auto layout = new QVBoxLayout(this);
    layout->addWidget(w_text);
    layout->addLayout(w_stackLayout, 10);
    w_stackLayout->addWidget(w_image);
    w_stackLayout->addWidget(w_ldraw);
    layout->setContentsMargins(2, 6, 2, 2);

    w_2d = new QToolButton(this);
    w_2d->setText(u"2D"_qs);
    w_2d->setProperty("iconScaling", true);
    w_2d->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
    connect(w_2d, &QToolButton::clicked, this, [this]() {
        setPrefer3D(false);
        emit prefer3DChosen(false);
    });

    w_3d = new QToolButton(this);
    w_3d->setText(u"3D"_qs);
    w_3d->setProperty("iconScaling", true);
    w_3d->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
    connect(w_3d, &QToolButton::clicked, this, [this]() {
        setPrefer3D(true);
        emit prefer3DChosen(true);
    });

    auto font = w_2d->font();
    font.setBold(true);
    w_2d->setFont(font);
    w_3d->setFont(font);

    m_rescaleIcon = QIcon::fromTheme(u"zoom-fit-best"_qs);
    m_reloadIcon = QIcon::fromTheme(u"view-refresh"_qs);

    w_reloadRescale = new QToolButton(this);
    w_reloadRescale->setProperty("iconScaling", true);
    w_reloadRescale->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);

    w_reloadRescale->setIcon(m_reloadIcon);
    connect(w_reloadRescale, &QToolButton::clicked,
            this, [this]() {
        if (w_stackLayout->currentWidget() == w_ldraw) {
            w_ldraw->resetCamera();
        } else if (m_pic) {
            BrickLink::core()->pictureCache()->updatePicture(m_pic, true);
            m_currentImageSize = { };
            showImage();
        }
    });

    auto buttons = new QHBoxLayout();
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(w_2d, 10);
    buttons->addWidget(w_3d, 10);
    buttons->addWidget(w_reloadRescale, 10);
    layout->addLayout(buttons);

    m_blCatalog = new QAction(QIcon::fromTheme(u"bricklink-catalog"_qs), { }, this);
    connect(m_blCatalog, &QAction::triggered, this, [this]() {
        Application::openUrl(BrickLink::Core::urlForCatalogInfo(m_item, m_color));
    });

    m_blPriceGuide = new QAction(QIcon::fromTheme(u"bricklink-priceguide"_qs), { }, this);
    connect(m_blPriceGuide, &QAction::triggered, this, [this]() {
        Application::openUrl(BrickLink::Core::urlForPriceGuideInfo(m_item, m_color));
    });

    m_blLotsForSale = new QAction(QIcon::fromTheme(u"bricklink-lotsforsale"_qs), { }, this);
    connect(m_blLotsForSale, &QAction::triggered, this, [this]() {
        Application::openUrl(BrickLink::Core::urlForLotsForSale(m_item, m_color));
    });
    m_renderSettings = new QAction({ }, this);
    connect(m_renderSettings, &QAction::triggered, this, []() {
        RenderSettingsDialog::inst()->show();
    });

    m_screenshot3D = new QAction(QIcon::fromTheme(u"camera-photo"_qs), { }, this);
    connect(m_screenshot3D, &QAction::triggered, this, &PictureWidget::screenshot3D);

    m_copyImage = new QAction(QIcon::fromTheme(u"edit-copy"_qs), { }, this);
    connect(m_copyImage, &QAction::triggered, this, [this]() {
        if (!m_image.isNull()) // never replace the clipboard's contents with nothing
            QGuiApplication::clipboard()->setImage(m_image);
    });

    m_saveImageAs = new QAction(QIcon::fromTheme(u"document-save"_qs), { }, this);
    connect(m_saveImageAs, &QAction::triggered, this, [this]() {
        if (!m_image.isNull())
            saveImage(m_image);
    });

    connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
            this, [this](const BrickLink::PictureRef &pic) {
        if (pic == m_pic) {
            if (pic->isValid())
                m_image = pic->image();
            m_currentImageSize = { };
            showImage();
        }
    });

    connect(LDraw::library(), &LDraw::Library::libraryAboutToBeReset,
            this, [this]() {
        w_ldraw->clear();
    });

    connect(w_stackLayout, &QStackedLayout::currentChanged, this, &PictureWidget::stackSwitch);

    connect(w_ldraw, &LDraw::RenderWidget::canRenderChanged,
            this, [this](bool b) {
        if (!b)
            w_stackLayout->setCurrentWidget(w_image);
        else if (prefer3D() && m_supports3D) {
            w_stackLayout->setCurrentWidget(w_ldraw);
        }
        w_3d->setEnabled(b);
    });

    new EventFilter(w_image, { QEvent::Resize, QEvent::Show }, [this](QObject *, QEvent *) {
        showImage();
        return EventFilter::ContinueEventProcessing;
    });

    paletteChange();
    languageChange();

    m_supports3D = w_ldraw->isGPUSupported();
    bind3DToggle(w_3d, m_item, m_supports3D);
    bind3DToggle(w_2d, m_item, m_supports3D);
    if (!m_supports3D)
        w_3d->setVisible(false);

    setPrefer3D(m_prefer3D);
    stackSwitch();
}

void PictureWidget::stackSwitch()
{
    bool is3D = (w_stackLayout->currentWidget() == w_ldraw);
    w_reloadRescale->setIcon(is3D ? m_rescaleIcon : m_reloadIcon);
    w_reloadRescale->setToolTip(is3D ? tr("Center view") : tr("Update"));
    m_renderSettings->setVisible(is3D);
    m_screenshot3D->setVisible(is3D && LDraw::canRenderPartImages);
    m_copyImage->setVisible(!is3D);
    m_saveImageAs->setVisible(!is3D);

    if (!is3D) {
        w_ldraw->stopAnimation();
        showImage();
    }

    auto markText = [](const char *text, bool marked) {
        QString str = QString::fromLatin1(text);
        if (marked) {
            str.prepend(u'\x2308');
            str.append(u'\x230b');
        }
        return str;
    };

    w_2d->setText(markText("2D", !is3D));
    w_3d->setText(markText("3D", is3D));
}

void PictureWidget::languageChange()
{
    m_renderSettings->setText(tr("3D Render Settings..."));
    m_screenshot3D->setText(tr("3D Screenshot..."));
    m_copyImage->setText(tr("Copy Image"));
    m_saveImageAs->setText(tr("Save Image as..."));
    m_blCatalog->setText(tr("Show BrickLink Catalog Info..."));
    m_blPriceGuide->setText(tr("Show BrickLink Price Guide Info..."));
    m_blLotsForSale->setText(tr("Show Lots for Sale on BrickLink..."));
}

void PictureWidget::paletteChange()
{
    if (w_image) {
        auto pal = w_image->palette();
        pal.setColor(w_image->backgroundRole(), Qt::white);
        w_image->setPalette(pal);
    }
}

PictureWidget::~PictureWidget() = default;

void PictureWidget::setItemAndColor(const BrickLink::Item *item, const BrickLink::Color *color)
{
    ADD_PERF("picture");
    if ((item == m_item) && (color == m_color))
        return;

    m_item = item;
    m_color = color;
    m_image = { };
    m_currentImageSize = { };

    m_pic = item ? BrickLink::core()->pictureCache()->picture(item, color, true)
                 : BrickLink::PictureRef { };
    if (m_pic && m_pic->isValid())
        m_image = m_pic->image();

    m_blCatalog->setVisible(item);
    m_blPriceGuide->setVisible(item && color);
    m_blLotsForSale->setVisible(item && color);

    QString s = BrickLink::core()->itemHtmlDescription(m_item, m_color,
                                                       palette().color(QPalette::Highlight));
    w_text->setText(u"<center>" + s + u"</center>");
    w_image->setPixmap({ });
    m_currentImageSize = { }; // showImage() caches the pixmap's size: clearing one clears both
    w_reloadRescale->setEnabled(m_item);

    // has to come last: a 2D-only item makes this emit canRender(false) synchronously, which
    // switches the stack over to w_image and repaints it - anything still pending above would
    // clear that pixmap again. Only canRender(true) is asynchronous.
    w_ldraw->setItemAndColor(item, color);
    w_3d->setEnabled(w_ldraw->canRender());
    bind3DToggle(w_3d, item, w_ldraw && m_supports3D);
    bind3DToggle(w_2d, item, w_ldraw && m_supports3D);
    w_ldraw->setProperty("Picture3DPassThrough", true);
    attach3DView(w_image, item, color);
    attach3DView(w_ldraw, item, color);

    if (w_stackLayout->currentWidget() == w_image)
        showImage();
}

QCoro::Task<> PictureWidget::screenshot3D()
{
    const auto *item = m_item;
    const auto *color = m_color;
    if (!item)
        co_return;

    LDraw::PartImageOptions opts;
    // a screenshot is a still of what is on screen, so it keeps the orientation the user
    // dragged to. Zoom is not carried over - the border replaces them.
    opts.rotation = w_ldraw->modelRotation();
    opts.renderLines = w_ldraw->renderLines();

    QPointer<PictureWidget> that = this;
    RenderImageDialog::Action action = { };
    {
        QPointer<RenderImageDialog> dlg = new RenderImageDialog(this);
        dlg->setWindowModality(Qt::ApplicationModal);
        dlg->show();
        int result = co_await qCoro(dlg.get(), &QDialog::finished);
        if (!dlg || !that) // safeguard
            co_return;
        dlg->deleteLater();
        if (result != QDialog::Accepted)
            co_return;

        action = dlg->action();
        opts.size = dlg->imageSize();
        opts.background = dlg->background();
        opts.margin = dlg->border();
    }

    QImage img = co_await LDraw::renderPartImage(item, color, opts);
    if (img.isNull() || !that)
        co_return;

    if (action == RenderImageDialog::Action::CopyToClipboard)
        QGuiApplication::clipboard()->setImage(img);
    else
        co_await saveImage(img);
}

QCoro::Task<> PictureWidget::saveImage(QImage img)
{
    if (img.isNull())
        co_return;

    QString suggestion;
    if (m_item) {
        suggestion = QString::fromLatin1(m_item->id());
        if (m_color)
            suggestion = suggestion + u' ' + m_color->name();
    }

    // the filter list cannot be a braced-init-list in the co_await expression: gcc 13 ICEs on
    // braced-init temporaries in a co_await operand (build_special_member_call, cp/call.cc)
    const QList<QPair<QString, QStringList>> filters = { { tr("PNG Image"), { u"png"_qs } } };

    const auto fileName = co_await UIHelpers::getSaveFileName(
                { }, filters, tr("Save Image"), suggestion);
    if (!fileName)
        co_return;

    QString fn = *fileName;
    if (fn.right(4) != u".png")
        fn = fn + u".png";
    if (!img.save(fn, "PNG"))
        co_await UIHelpers::warning(tr("Failed to save the image to %1.").arg(fn));
}

bool PictureWidget::prefer3D() const
{
    return m_prefer3D;
}

void PictureWidget::setPrefer3D(bool b)
{
    if (m_prefer3D != b)
        m_prefer3D = b;

    w_stackLayout->setCurrentWidget((b && m_supports3D) ? static_cast<QWidget *>(w_ldraw) : w_image);
}

void PictureWidget::showImage()
{
    if (w_stackLayout->currentWidget() != w_image)
        return;

    if (m_pic && ((m_pic->updateStatus() == BrickLink::UpdateStatus::Updating) ||
                  (m_pic->updateStatus() == BrickLink::UpdateStatus::Loading))) {
        w_image->setText(u"<center><i>" + tr("Please wait... updating") + u"</i></center>");
    } else if (m_pic && w_image->isVisible()) {
        bool hasImage = !m_image.isNull();
        QPixmap p;
        QSize pSize;
        QSize displaySize = w_image->contentsRect().size();

        if (hasImage) {
            if (displaySize == m_currentImageSize)
                return;

            pSize = m_image.size();
        } else {
            pSize = 4 * BrickLink::core()->standardPictureSize();
        }
        m_currentImageSize = hasImage ? displaySize : QSize { };

        QSize sz = pSize.scaled(displaySize, Qt::KeepAspectRatio).boundedTo(pSize * 2);

        if (hasImage) {
            auto dpr = devicePixelRatioF();
            QImage img = m_image.scaled(sz * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p = QPixmap::fromImage(std::move(img));
            p.setDevicePixelRatio(dpr);
        } else {
            p = QPixmap::fromImage(BrickLink::core()->noImage(sz));
        }
        w_image->setPixmap(p);

    } else {
        w_image->setText({ });
    }
}

void PictureWidget::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    else if (e->type() == QEvent::PaletteChange)
        paletteChange();
    QFrame::changeEvent(e);
}

bool PictureWidget::event(QEvent *e)
{
    if (m_item && e && e->type() == QEvent::ToolTip) {
        return BrickLink::ToolTip::inst()->show(m_item, m_color, nullptr,
                                                static_cast<QHelpEvent *>(e)->globalPos(), this);
    }
    return QFrame::event(e);
}

void PictureWidget::contextMenuEvent(QContextMenuEvent *e)
{
    if (m_item) {
        if (!m_contextMenu) {
            m_contextMenu = new QMenu(this);
            m_contextMenu->addAction(tr("Open 3D View"), this, [this]() {
                QWidget *picture = w_stackLayout->currentWidget();
                if (auto *f = dynamic_cast<Picture3DClickFilter *>(
                        picture->findChild<QObject *>(u"Picture3DClickFilter"_qs, Qt::FindDirectChildrenOnly)))
                    f->toggle();
            });
            m_contextMenu->addAction(m_blCatalog);
            m_contextMenu->addAction(m_blPriceGuide);
            m_contextMenu->addAction(m_blLotsForSale);
            m_contextMenu->addSeparator();
            m_contextMenu->addAction(m_renderSettings);
            m_contextMenu->addSeparator();
            m_contextMenu->addAction(m_screenshot3D);
            m_contextMenu->addAction(m_copyImage);
            m_contextMenu->addAction(m_saveImageAs);
        }
        m_contextMenu->popup(e->globalPos());
    }
    e->accept();
}

#include "moc_picturewidget.cpp"
