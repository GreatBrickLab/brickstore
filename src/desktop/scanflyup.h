#pragma once
#include "utility/addperf.h"

#include <QApplication>
#include <QDateTime>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QTableView>
#include <QTimer>
#include <QWidget>

#include "common/config.h"
#include "common/documentmodel.h"
#include "desktop/view_p.h"
#include <QDialog>

#if defined(Q_OS_MACOS)
bool brickStoreMacReduceMotion();
#endif

namespace ScanFlyUp {

inline bool reducedMotion()
{
#if defined(Q_OS_MACOS)
    return brickStoreMacReduceMotion();
#else
    return false;
#endif
}

inline bool enabled()
{
    return Config::inst()->value(QStringLiteral("Scanner/FlyUpAnimation"), true).toBool()
            && !reducedMotion();
}

inline QModelIndex rowIndex(QTableView *table, DocumentModel *model, const BrickLink::Lot *lot)
{
    if (!table || !model || !lot || table->model() != model || !model->lots().contains(const_cast<BrickLink::Lot *>(lot)))
        return {};
    if (model->index(const_cast<BrickLink::Lot *>(lot), 0).isValid()) {
        const QModelIndex first = model->index(const_cast<BrickLink::Lot *>(lot), 0);
        int column = table->columnAt(0);
        if (column < 0)
            column = table->horizontalHeader()->logicalIndex(0);
        if (column < 0)
            column = 0;
        return model->index(first.row(), column);
    }
    return {};
}

inline QRect rowRect(QTableView *table, DocumentModel *model, const BrickLink::Lot *lot)
{
    const QModelIndex idx = rowIndex(table, model, lot);
    if (!idx.isValid() || table->isRowHidden(idx.row()))
        return {};
    const int y = table->rowViewportPosition(idx.row());
    return QRect(0, y, table->viewport()->width(), table->rowHeight(idx.row()));
}

inline bool rowVisible(QTableView *table, DocumentModel *model, const BrickLink::Lot *lot)
{
    const QRect r = rowRect(table, model, lot);
    return !r.isEmpty() && r.intersects(table->viewport()->rect());
}

inline bool holdScroll(QObject *view)
{
    if (!view || !view->property("FlyUpListener").toBool())
        return false;
    if (view->property("FlyUpPending").toInt() > 0)
        return true;
    const qint64 preparing = view->property("FlyUpPreparing").toLongLong();
    return preparing > 0 && QDateTime::currentMSecsSinceEpoch() - preparing < 1000;
}

inline bool jumpEnabled()
{
    return Config::inst()->value(QStringLiteral("MainWindow/SortingCockpit/JumpToDrawerOnAdd"), true).toBool();
}

inline bool editingTable(QTableView *table)
{
    if (!table)
        return false;
    if (auto *t = dynamic_cast<TableView *>(table); t && t->isEditingCell())
        return true;
    const QModelIndex current = table->currentIndex();
    if (current.isValid()) {
        if (QWidget *editor = table->indexWidget(current); editor && editor->isVisible())
            return true;
    }
    for (QWidget *w : QApplication::allWidgets()) {
        auto *dialog = qobject_cast<QDialog *>(w);
        if (!dialog || !dialog->isVisible())
            continue;
        const QVariant context = dialog->property("contextIndex");
        if (!context.isValid())
            continue;
        const QModelIndex idx = context.toModelIndex();
        if (table->isAncestorOf(dialog) || (idx.isValid() && idx.model() == table->model()))
            return true;
    }
    return false;
}

inline bool preserveEditing(QWidget *view, QTableView *table)
{
    return view && table && view->property("JumpToDrawerActive").toBool()
            && jumpEnabled() && editingTable(table);
}

constexpr int FlightMs = 400;
constexpr int FlashMs = 220;

class Overlay : public QWidget
{
public:
    struct Flight {
        QPointer<QWidget> view;
        QPointer<QTableView> table;
        QPointer<DocumentModel> model;
        BrickLink::Lot *lot = nullptr;
        QPixmap image;
        QPointF start;
        qint64 began = 0;
        qint64 landed = -1;
        bool offscreen = false;
    };

    explicit Overlay(QWidget *host)
        : QWidget(host, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowTransparentForInput
                        | Qt::WindowDoesNotAcceptFocus | Qt::NoDropShadowWindowHint)
    {
        setObjectName(QStringLiteral("ScanFlyUpOverlay"));
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setFocusPolicy(Qt::NoFocus);
        m_clock.start();
        m_timer = new QTimer(this);
        m_timer->setTimerType(Qt::PreciseTimer);
        m_timer->setInterval(16);
        connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });
        m_host = host;
    }

    ~Overlay() override
    {
        for (auto &f : m_flights)
            release(f);
    }

    int count() const { return int(m_flights.size()); }

    QPointF position(const Flight &f, qint64 now) const
    {
        const double t = f.landed >= 0 ? 1.0
                : std::clamp(double(now - f.began) / FlightMs, 0.0, 1.0);
        const double e = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(t);
        const QPointF end = destination(f);
        return f.start + (end - f.start) * e;
    }

    qint64 now() const { return m_clock.elapsed(); }

    void add(QWidget *view, QTableView *table, DocumentModel *model, BrickLink::Lot *lot,
             const QPixmap &image, const QPoint &start)
    {
        ADD_PERF("flyup");
        // Bound the work during a burst; overlapping flights keep their own timing.
        while (m_flights.size() >= 8) {
            if (m_flights.first().landed < 0)
                land(m_flights.first(), false);
            release(m_flights[0]);
            m_flights.removeFirst();
        }
        Flight f;
        f.view = view;
        f.table = table;
        f.model = model;
        f.lot = lot;
        f.image = image;
        f.start = start;
        f.began = now();
        f.offscreen = !rowVisible(table, model, lot);
        view->setProperty("FlyUpPending", view->property("FlyUpPending").toInt() + 1);
        view->setProperty("FlyUpActive", view->property("FlyUpActive").toInt() + 1);
        m_flights.append(f);

        QRect area;
        if (m_host)
            area = QRect(m_host->mapToGlobal(QPoint(0, 0)), m_host->size());
        for (const auto &flight : std::as_const(m_flights)) {
            area = area.united(QRect(flight.start.toPoint() - QPoint(48, 48), QSize(96, 96)));
            if (flight.table) {
                QWidget *vp = flight.table->viewport();
                area = area.united(QRect(vp->mapToGlobal(QPoint(0, 0)), vp->size()));
            }
        }
        if (geometry() != area)
            setGeometry(area);
        if (!isVisible())
            show();
        raise();
        if (!m_timer->isActive())
            m_timer->start();
        update();
    }

    const QVector<Flight> &flights() const { return m_flights; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        ADD_PERF("flyup");
        QPainter p(this);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(rect(), Qt::transparent);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const qint64 time = now();
        for (const auto &f : std::as_const(m_flights)) {
            if (f.landed >= 0) {
                if (!f.table || !f.model)
                    continue;
                QRect r = rowRect(f.table, f.model, f.lot);
                r = r.intersected(f.table->viewport()->rect());
                if (r.isEmpty())
                    continue;
                r.translate(f.table->viewport()->mapToGlobal(QPoint(0, 0)) - pos());
                const double fade = 1.0 - std::clamp(double(time - f.landed) / FlashMs, 0.0, 1.0);
                p.fillRect(r, QColor(34, 197, 94, int(125 * fade)));
                p.setPen(QPen(QColor(74, 222, 128, int(230 * fade)), 2));
                p.setBrush(Qt::NoBrush);
                p.drawRect(r.adjusted(1, 1, -1, -1));
                continue;
            }
            if (time < f.began)
                continue;
            const double t = std::clamp(double(time - f.began) / FlightMs, 0.0, 1.0);
            const double e = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(t);
            const double side = 56.0 - 16.0 * e;
            const QPointF c = position(f, time) - QPointF(pos());
            const QRectF box(c.x() - side / 2, c.y() - side / 2, side, side);
            p.setPen(QPen(QColor(255, 255, 255, 210), 1.5));
            p.setBrush(QColor(22, 27, 34, 235));
            p.drawRoundedRect(box, 7, 7);
            if (!f.image.isNull()) {
                QSizeF size = f.image.size();
                size.scale(box.adjusted(4, 4, -4, -4).size(), Qt::KeepAspectRatio);
                p.drawPixmap(QRectF(c.x() - size.width() / 2, c.y() - size.height() / 2,
                                    size.width(), size.height()), f.image, QRectF(f.image.rect()));
            } else {
                p.setBrush(QColor(34, 197, 94));
                p.setPen(Qt::NoPen);
                p.drawRoundedRect(box.adjusted(12, 16, -12, -16), 3, 3);
            }
        }
    }

private:
    QPointF destination(const Flight &f) const
    {
        if (!f.table || !f.model)
            return f.start;
        QWidget *vp = f.table->viewport();
        const QRect r = rowRect(f.table, f.model, f.lot);
        const QPoint local = f.offscreen || r.isEmpty()
                ? QPoint(std::min(80, vp->width() / 2), 8)
                : QPoint(std::min(80, vp->width() / 2), r.center().y());
        return vp->mapToGlobal(local);
    }

    void release(Flight &f)
    {
        if (f.view && f.lot) {
            f.view->setProperty("FlyUpActive", std::max(0, f.view->property("FlyUpActive").toInt() - 1));
            if (f.landed < 0)
                f.view->setProperty("FlyUpPending", std::max(0, f.view->property("FlyUpPending").toInt() - 1));
        }
        f.lot = nullptr;
    }

    void land(Flight &f, bool allowFlash = true)
    {
        f.landed = now();
        if (f.view)
            f.view->setProperty("FlyUpPending", std::max(0, f.view->property("FlyUpPending").toInt() - 1));
        if (f.table && f.model && f.lot && f.model->lots().contains(f.lot)) {
            if (f.offscreen && !preserveEditing(f.view, f.table)) {
                const QModelIndex idx = rowIndex(f.table, f.model, f.lot);
                if (idx.isValid())
                    f.table->scrollTo(idx, QAbstractItemView::EnsureVisible);
                // Vertical movement only: keep the user's horizontal position is handled by scrollTo normally.
            }
        }
        Q_UNUSED(allowFlash);
    }

    void tick()
    {
        ADD_PERF("flyup");
        const qint64 time = now();
        const bool stop = !enabled() || !m_host || !m_host->isVisible() || m_host->isMinimized();
        for (qsizetype i = 0; i < m_flights.size();) {
            Flight &f = m_flights[i];
            const bool valid = f.view && f.table && f.model && f.lot && f.model->lots().contains(f.lot);
            if (valid && f.landed < 0 && (stop || time - f.began >= FlightMs))
                land(f);
            if (!valid || stop || (f.landed >= 0 && time - f.landed >= FlashMs)) {
                release(f);
                m_flights.removeAt(i);
            } else {
                ++i;
            }
        }
        update();
        if (m_flights.isEmpty()) {
            m_timer->stop();
            hide();
        }
    }

    QPointer<QWidget> m_host;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    QVector<Flight> m_flights;
};

inline Overlay *overlayFor(QWidget *host)
{
    if (!host)
        return nullptr;
    QWidget *window = host->window();
    for (QObject *child : window->children()) {
        if (child->objectName() == QLatin1String("ScanFlyUpOverlay"))
            return dynamic_cast<Overlay *>(child);
    }
    return new Overlay(window);
}

} // namespace ScanFlyUp
