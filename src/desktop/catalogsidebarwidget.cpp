// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDrag>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSet>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "bricklink/category.h"
#include "bricklink/core.h"
#include "bricklink/itemtype.h"
#include "bricklink/picture.h"
#include "catalogsidebarwidget.h"

namespace CockpitItemDrag {

QByteArray encode(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item)
        return { };
    const uint cid = color ? color->id() : 0u;
    return QByteArray(1, item->itemTypeId()) + '|' + item->id() + '|' + QByteArray::number(cid);
}

static Payload decodeRaw(const QByteArray &raw)
{
    Payload p;
    if (!BrickLink::core() || raw.isEmpty())
        return p;
    const QList<QByteArray> parts = raw.split('|');
    if (parts.size() < 2 || parts.at(0).isEmpty() || parts.at(1).isEmpty())
        return p;
    p.item = BrickLink::core()->item(parts.at(0).at(0), parts.at(1));
    if (parts.size() >= 3) {
        bool ok = false;
        const uint cid = parts.at(2).toUInt(&ok);
        if (ok)
            p.color = BrickLink::core()->color(cid);
    }
    return p;
}

Payload decode(const QMimeData *mime)
{
    if (!mime)
        return { };
    if (mime->hasFormat(QLatin1String(MimeType)))
        return decodeRaw(mime->data(QLatin1String(MimeType)));
    if (mime->hasFormat(QLatin1String(LegacyComesInMimeType)))
        return decodeRaw(mime->data(QLatin1String(LegacyComesInMimeType)));
    return { };
}

bool hasPayload(const QMimeData *mime)
{
    if (!mime)
        return false;
    return mime->hasFormat(QLatin1String(MimeType))
           || mime->hasFormat(QLatin1String(LegacyComesInMimeType));
}

QPixmap buildDragPixmap(const BrickLink::Item *item, const BrickLink::Color *color, bool dark)
{
    if (!item)
        return { };
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    const QSize logical(156, 52);
    QPixmap pm(logical * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF card(1.5, 1.5, logical.width() - 3.0, logical.height() - 3.0);
    p.setBrush(dark ? QColor(28, 33, 40, 238) : QColor(255, 255, 255, 242));
    p.setPen(QPen(QColor(u"#EEAC28"_qs), 1.6));
    p.drawRoundedRect(card, 8.0, 8.0);

    // Part thumbnail
    const QRect thumbRect(8, 6, 40, 40);
    const BrickLink::Color *picColor = color ? color : item->defaultColor();
    QImage img;
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        if (auto pic = BrickLink::core()->pictureCache()->picture(item, picColor, false);
            pic && pic->isValid() && !pic->image().isNull()) {
            img = pic->image();
        }
    }
    if (!img.isNull()) {
        const QSize scaled = img.size().scaled(thumbRect.size() * dpr, Qt::KeepAspectRatio);
        QImage s = img.scaled(scaled, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        s.setDevicePixelRatio(dpr);
        const QSize ls = s.size() / dpr;
        p.drawImage(thumbRect.x() + (thumbRect.width() - ls.width()) / 2,
                    thumbRect.y() + (thumbRect.height() - ls.height()) / 2, s);
    }

    // Part # + elided name
    const QRect textRect(54, 7, logical.width() - 62, 38);
    QFont boldF = p.font();
    boldF.setPointSize(9);
    boldF.setBold(true);
    p.setFont(boldF);
    p.setPen(dark ? QColor(u"#f0f6fc"_qs) : QColor(u"#0f172a"_qs));
    p.drawText(QRect(textRect.x(), textRect.y(), textRect.width(), 17),
               Qt::AlignLeft | Qt::AlignVCenter, QString::fromLatin1(item->id()));

    QFont subF = p.font();
    subF.setPointSize(8);
    subF.setBold(false);
    p.setFont(subF);
    p.setPen(dark ? QColor(u"#8b949e"_qs) : QColor(u"#475569"_qs));
    const QFontMetrics sfm(subF);
    p.drawText(QRect(textRect.x(), textRect.y() + 18, textRect.width(), 18),
               Qt::AlignLeft | Qt::AlignVCenter,
               sfm.elidedText(item->name(), Qt::ElideRight, textRect.width()));

    p.end();
    return pm;
}

void startDrag(QWidget *source, const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!source || !item)
        return;
    const QByteArray payload = encode(item, color);
    if (payload.isEmpty())
        return;

    auto *mime = new QMimeData();
    mime->setData(QLatin1String(MimeType), payload);
    mime->setText(QString::fromLatin1(item->id()));

    auto *drag = new QDrag(source);
    drag->setMimeData(mime);
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const QPixmap pm = buildDragPixmap(item, color, dark);
    if (!pm.isNull()) {
        drag->setPixmap(pm);
        drag->setHotSpot(QPoint(24, 26));
    }
    drag->exec(Qt::CopyAction);
}

} // namespace CockpitItemDrag

// ============================================================================
// CatalogSidebarModel
// ============================================================================

CatalogSidebarModel::CatalogSidebarModel(QObject *parent)
    : QAbstractListModel(parent)
{
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                this, [this](const BrickLink::PictureRef &pic) {
                    if (!pic || !pic->item() || m_visibleCount <= 0)
                        return;
                    const auto *target = pic->item();
                    for (int r = 0; r < m_visibleCount; ++r) {
                        if (m_allMatches.at(r) == target) {
                            const QModelIndex idx = index(r, 0);
                            emit dataChanged(idx, idx, { Qt::DecorationRole });
                        }
                    }
                });
    }
}

void CatalogSidebarModel::setMatches(QVector<const BrickLink::Item *> matches)
{
    beginResetModel();
    m_allMatches = std::move(matches);
    m_visibleCount = std::min(int(m_allMatches.size()), kPageSize);
    endResetModel();
    emit visibleCountChanged();
}

const BrickLink::Item *CatalogSidebarModel::itemAt(int row) const
{
    if (row < 0 || row >= m_visibleCount || row >= m_allMatches.size())
        return nullptr;
    return m_allMatches.at(row);
}

int CatalogSidebarModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_visibleCount;
}

QVariant CatalogSidebarModel::data(const QModelIndex &index, int role) const
{
    const auto *item = itemAt(index.row());
    if (!item)
        return { };
    switch (role) {
    case Qt::DisplayRole:
        return QStringLiteral("%1 — %2").arg(QString::fromLatin1(item->id()), item->name());
    case Qt::ToolTipRole:
        return QStringLiteral("%1 — %2\n%3")
            .arg(QString::fromLatin1(item->id()),
                 item->name(),
                 tr("Drag into your list or onto a drawer, or click + to add"));
    case ItemPtrRole:
        return QVariant::fromValue(reinterpret_cast<quintptr>(item));
    case ItemIdRole:
        return QString::fromLatin1(item->id());
    case ItemNameRole:
        return item->name();
    default:
        return { };
    }
}

Qt::ItemFlags CatalogSidebarModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled;
}

bool CatalogSidebarModel::canFetchMore(const QModelIndex &parent) const
{
    if (parent.isValid())
        return false;
    return m_visibleCount < m_allMatches.size();
}

void CatalogSidebarModel::fetchMore(const QModelIndex &parent)
{
    if (parent.isValid())
        return;
    const int remaining = int(m_allMatches.size()) - m_visibleCount;
    if (remaining <= 0)
        return;
    const int toAdd = std::min(remaining, kPageSize);
    beginInsertRows(QModelIndex(), m_visibleCount, m_visibleCount + toAdd - 1);
    m_visibleCount += toAdd;
    endInsertRows();
    emit visibleCountChanged();
}

// ============================================================================
// CatalogSidebarDelegate
// ============================================================================

CatalogSidebarDelegate::CatalogSidebarDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{ }

void CatalogSidebarDelegate::setHoveredIndex(const QModelIndex &idx, bool onPlus)
{
    m_hoveredIndex = idx;
    m_hoverOnPlus = onPlus;
}

QRect CatalogSidebarDelegate::plusButtonRect(const QRect &itemRect) const
{
    if (m_gridMode) {
        const QRect card = itemRect.adjusted(3, 3, -3, -3);
        return QRect(card.right() - 25, card.top() + 5, 21, 21);
    }
    const QRect row = itemRect.adjusted(4, 2, -4, -2);
    return QRect(row.right() - 28, row.center().y() - 11, 22, 22);
}

QSize CatalogSidebarDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    if (m_gridMode)
        return QSize(std::max(104, m_cardWidth), 124);
    return QSize(std::max(160, m_cardWidth), 48);
}

void CatalogSidebarDelegate::paint(QPainter *p, const QStyleOptionViewItem &option,
                                   const QModelIndex &index) const
{
    const auto ptr = index.data(CatalogSidebarModel::ItemPtrRole).value<quintptr>();
    const auto *item = reinterpret_cast<const BrickLink::Item *>(ptr);
    if (!item)
        return;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const bool selected = (option.state & QStyle::State_Selected);
    const bool hovered = (m_hoveredIndex == index) || (option.state & QStyle::State_MouseOver);
    const bool plusHovered = (m_hoveredIndex == index) && m_hoverOnPlus;

    const QColor cardBg = m_darkMode
        ? (selected ? QColor(u"#18303b"_qs) : (hovered ? QColor(u"#262d36"_qs) : QColor(u"#1c2128"_qs)))
        : (selected ? QColor(u"#e0f2fe"_qs) : (hovered ? QColor(u"#f1f5f9"_qs) : QColor(u"#ffffff"_qs)));
    const QColor border = selected
        ? QColor(u"#EEAC28"_qs)
        : (hovered ? QColor(u"#1a7f8a"_qs) : (m_darkMode ? QColor(u"#30363d"_qs) : QColor(u"#cbd5e1"_qs)));
    const QColor textPrimary = m_darkMode ? QColor(u"#e6edf3"_qs) : QColor(u"#0f172a"_qs);
    const QColor textMuted = m_darkMode ? QColor(u"#8b949e"_qs) : QColor(u"#475569"_qs);
    const QColor gripColor = hovered ? QColor(u"#EEAC28"_qs)
                                     : (m_darkMode ? QColor(u"#6e7681"_qs) : QColor(u"#94a3b8"_qs));

    const QRect card = m_gridMode ? option.rect.adjusted(3, 3, -3, -3)
                                  : option.rect.adjusted(4, 2, -4, -2);
    p->setBrush(cardBg);
    p->setPen(QPen(border, selected ? 1.6 : 1.0));
    p->drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);

    // Fetch thumbnail (triggers async load if not cached yet)
    QImage thumb;
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        const BrickLink::Color *c = item->defaultColor();
        if (auto pic = BrickLink::core()->pictureCache()->picture(item, c, true);
            pic && pic->isValid() && !pic->image().isNull()) {
            thumb = pic->image();
        }
    }

    const qreal dpr = p->device() ? p->device()->devicePixelRatioF() : 1.0;

    if (m_gridMode) {
        // Subtle ⋮⋮ drag grip top-left
        QFont gripFont = option.font;
        gripFont.setPointSize(9);
        gripFont.setBold(true);
        p->setFont(gripFont);
        p->setPen(gripColor);
        p->drawText(QRect(card.left() + 5, card.top() + 3, 20, 18), Qt::AlignLeft | Qt::AlignVCenter, u"⋮⋮"_qs);

        // Thumbnail centered in upper area
        const QRect thumbRect(card.left() + 18, card.top() + 8, std::max(24, card.width() - 36), 54);
        if (!thumb.isNull()) {
            const QSize target = thumb.size().scaled(thumbRect.size() * dpr, Qt::KeepAspectRatio);
            QImage s = thumb.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            s.setDevicePixelRatio(dpr);
            const QSize ls = s.size() / dpr;
            p->drawImage(thumbRect.x() + (thumbRect.width() - ls.width()) / 2,
                         thumbRect.y() + (thumbRect.height() - ls.height()) / 2, s);
        } else {
            p->setPen(Qt::NoPen);
            p->setBrush(m_darkMode ? QColor(255, 255, 255, 10) : QColor(15, 23, 42, 10));
            p->drawRoundedRect(thumbRect.adjusted(6, 6, -6, -6), 5, 5);
        }

        // Bold Part #
        QFont idFont = option.font;
        idFont.setPointSize(9);
        idFont.setBold(true);
        p->setFont(idFont);
        p->setPen(textPrimary);
        const QFontMetrics idFm(idFont);
        const QRect idRect(card.left() + 7, card.top() + 65, card.width() - 14, 16);
        p->drawText(idRect, Qt::AlignLeft | Qt::AlignVCenter,
                    idFm.elidedText(QString::fromLatin1(item->id()), Qt::ElideRight, idRect.width()));

        // 2-line elided Part Name
        QFont nameFont = option.font;
        nameFont.setPointSize(8);
        nameFont.setBold(false);
        p->setFont(nameFont);
        p->setPen(textMuted);
        const QFontMetrics nameFm(nameFont);
        const QRect nameRect(card.left() + 7, card.top() + 82, card.width() - 14, 30);
        const QString name = item->name();
        QTextLayout tl(name, nameFont);
        tl.beginLayout();
        int y = nameRect.top();
        for (int lineIdx = 0; lineIdx < 2; ++lineIdx) {
            QTextLine line = tl.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(nameRect.width());
            const int start = line.textStart();
            const int len = line.textLength();
            const bool isLast = (lineIdx == 1) && (start + len < name.size());
            const QString piece = isLast
                ? nameFm.elidedText(name.mid(start), Qt::ElideRight, nameRect.width())
                : name.mid(start, len);
            p->drawText(QRect(nameRect.left(), y, nameRect.width(), nameFm.height()),
                        Qt::AlignLeft | Qt::AlignVCenter, piece);
            y += nameFm.lineSpacing();
        }
        tl.endLayout();
    } else {
        // List mode: [⋮⋮] [thumb 36x34] [Part # + Name] [+]
        QFont gripFont = option.font;
        gripFont.setPointSize(9);
        gripFont.setBold(true);
        p->setFont(gripFont);
        p->setPen(gripColor);
        p->drawText(QRect(card.left() + 5, card.top(), 14, card.height()),
                    Qt::AlignCenter, u"⋮⋮"_qs);

        const QRect thumbRect(card.left() + 21, card.top() + 4, 38, card.height() - 8);
        if (!thumb.isNull()) {
            const QSize target = thumb.size().scaled(thumbRect.size() * dpr, Qt::KeepAspectRatio);
            QImage s = thumb.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            s.setDevicePixelRatio(dpr);
            const QSize ls = s.size() / dpr;
            p->drawImage(thumbRect.x() + (thumbRect.width() - ls.width()) / 2,
                         thumbRect.y() + (thumbRect.height() - ls.height()) / 2, s);
        }

        const int textLeft = thumbRect.right() + 7;
        const int textW = std::max(20, card.right() - 34 - textLeft);

        QFont idFont = option.font;
        idFont.setPointSize(9);
        idFont.setBold(true);
        p->setFont(idFont);
        p->setPen(textPrimary);
        const QFontMetrics idFm(idFont);
        p->drawText(QRect(textLeft, card.top() + 5, textW, 17), Qt::AlignLeft | Qt::AlignVCenter,
                    idFm.elidedText(QString::fromLatin1(item->id()), Qt::ElideRight, textW));

        QFont nameFont = option.font;
        nameFont.setPointSize(8);
        nameFont.setBold(false);
        p->setFont(nameFont);
        p->setPen(textMuted);
        const QFontMetrics nameFm(nameFont);
        p->drawText(QRect(textLeft, card.top() + 22, textW, 17), Qt::AlignLeft | Qt::AlignVCenter,
                    nameFm.elidedText(item->name(), Qt::ElideRight, textW));
    }

    // Crisp '+' quick-add button
    const QRect plusR = plusButtonRect(option.rect);
    const QColor plusBg = plusHovered
        ? QColor(u"#EEAC28"_qs)
        : (hovered ? QColor(u"#1a7f8a"_qs) : (m_darkMode ? QColor(u"#2b333d"_qs) : QColor(u"#e2e8f0"_qs)));
    const QColor plusFg = plusHovered
        ? QColor(u"#111827"_qs)
        : (hovered ? QColor(u"#ffffff"_qs) : textPrimary);
    p->setPen(Qt::NoPen);
    p->setBrush(plusBg);
    p->drawRoundedRect(plusR, 6.0, 6.0);
    QFont pf = option.font;
    pf.setPointSize(11);
    pf.setBold(true);
    p->setFont(pf);
    p->setPen(plusFg);
    p->drawText(plusR.adjusted(0, -1, 0, 0), Qt::AlignCenter, u"+"_qs);

    p->restore();
}

// ============================================================================
// CatalogSidebarListView
// ============================================================================

CatalogSidebarListView::CatalogSidebarListView(CatalogSidebarModel *model,
                                               CatalogSidebarDelegate *delegate,
                                               QWidget *parent)
    : QListView(parent)
    , m_model(model)
    , m_delegate(delegate)
{
    setObjectName(u"CockpitCatalogList"_qs);
    setModel(m_model);
    setItemDelegate(m_delegate);
    setMouseTracking(true);
    setUniformItemSizes(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setDragEnabled(false); // handled manually with CockpitItemDrag ghost pixmap
    setFrameShape(QFrame::NoFrame);
    setGridMode(true);
}

void CatalogSidebarListView::setGridMode(bool grid)
{
    m_gridMode = grid;
    m_delegate->setGridMode(grid);
    if (grid) {
        setViewMode(QListView::IconMode);
        setFlow(QListView::LeftToRight);
        setWrapping(true);
        setResizeMode(QListView::Adjust);
        setMovement(QListView::Static);
        setSpacing(0);
    } else {
        setViewMode(QListView::ListMode);
        setFlow(QListView::TopToBottom);
        setWrapping(false);
        setResizeMode(QListView::Adjust);
        setSpacing(0);
    }
    updateGridMetrics();
}

void CatalogSidebarListView::updateGridMetrics()
{
    const int vw = std::max(120, viewport()->width() - 4);
    if (m_gridMode) {
        const int cols = (vw >= 220) ? 2 : 1;
        const int cardW = std::max(108, vw / cols);
        m_delegate->setCardWidth(cardW);
        setGridSize(QSize(cardW, 124));
    } else {
        m_delegate->setCardWidth(vw);
        setGridSize(QSize());
    }
    doItemsLayout();
}

void CatalogSidebarListView::resizeEvent(QResizeEvent *e)
{
    QListView::resizeEvent(e);
    updateGridMetrics();
}

void CatalogSidebarListView::mousePressEvent(QMouseEvent *e)
{
    m_pressOnPlus = false;
    m_dragPending = false;
    m_pressIndex = indexAt(e->pos());
    if (e->button() == Qt::LeftButton && m_pressIndex.isValid()) {
        const QRect vr = visualRect(m_pressIndex);
        if (m_delegate->plusButtonRect(vr).contains(e->pos())) {
            m_pressOnPlus = true;
            setCurrentIndex(m_pressIndex);
            e->accept();
            return;
        }
        m_pressPos = e->pos();
        m_dragPending = true;
    }
    QListView::mousePressEvent(e);
}

void CatalogSidebarListView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_dragPending && (e->buttons() & Qt::LeftButton) && m_pressIndex.isValid()) {
        if ((e->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
            m_dragPending = false;
            if (const auto *item = m_model->itemAt(m_pressIndex.row())) {
                CockpitItemDrag::startDrag(this, item, item->defaultColor());
                return;
            }
        }
    }

    const QModelIndex idx = indexAt(e->pos());
    bool onPlus = false;
    if (idx.isValid()) {
        onPlus = m_delegate->plusButtonRect(visualRect(idx)).contains(e->pos());
        viewport()->setCursor(onPlus ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    } else {
        viewport()->setCursor(Qt::ArrowCursor);
    }
    m_delegate->setHoveredIndex(idx, onPlus);
    viewport()->update();
    QListView::mouseMoveEvent(e);
}

void CatalogSidebarListView::mouseReleaseEvent(QMouseEvent *e)
{
    m_dragPending = false;
    if (m_pressOnPlus && e->button() == Qt::LeftButton && m_pressIndex.isValid()) {
        m_pressOnPlus = false;
        const QModelIndex idx = indexAt(e->pos());
        if (idx == m_pressIndex && m_delegate->plusButtonRect(visualRect(idx)).contains(e->pos())) {
            if (const auto *item = m_model->itemAt(idx.row()))
                emit quickAddRequested(item, item->defaultColor());
            e->accept();
            return;
        }
    }
    m_pressOnPlus = false;
    QListView::mouseReleaseEvent(e);
}

void CatalogSidebarListView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QModelIndex idx = indexAt(e->pos());
    if (e->button() == Qt::LeftButton && idx.isValid()) {
        if (const auto *item = m_model->itemAt(idx.row())) {
            emit quickAddRequested(item, item->defaultColor());
            e->accept();
            return;
        }
    }
    QListView::mouseDoubleClickEvent(e);
}

void CatalogSidebarListView::leaveEvent(QEvent *e)
{
    m_delegate->setHoveredIndex(QModelIndex(), false);
    viewport()->setCursor(Qt::ArrowCursor);
    viewport()->update();
    QListView::leaveEvent(e);
}

// ============================================================================
// CatalogSidebarWidget
// ============================================================================

CatalogSidebarWidget::CatalogSidebarWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CatalogSidebarWidget"_qs);
    setFrameShape(QFrame::NoFrame);
    setMinimumWidth(210);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 6);
    root->setSpacing(6);

    // 1. Sticky compact search box (debounced 120 ms)
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"CockpitCatalogSearch"_qs);
    m_searchEdit->setPlaceholderText(tr("Search full catalog (part #, name)…"));
    m_searchEdit->setClearButtonEnabled(true);
    root->addWidget(m_searchEdit);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(120);
    connect(m_searchEdit, &QLineEdit::textChanged, m_searchTimer, qOverload<>(&QTimer::start));
    connect(m_searchTimer, &QTimer::timeout, this, &CatalogSidebarWidget::refreshResults);

    // 2. Type pills (Parts, Minifigs, Sets, All)
    auto *pillsRow = new QHBoxLayout();
    pillsRow->setContentsMargins(0, 0, 0, 0);
    pillsRow->setSpacing(4);
    m_typeGroup = new QButtonGroup(this);
    m_typeGroup->setExclusive(true);

    auto makePill = [&](const QString &text, const QString &objName, char typeId) {
        auto *btn = new QToolButton(this);
        btn->setObjectName(objName);
        btn->setProperty("catalogPill", true);
        btn->setText(text);
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_typeGroup->addButton(btn, int(typeId));
        pillsRow->addWidget(btn);
        return btn;
    };
    m_typePartsBtn    = makePill(tr("Parts"),    u"CatalogTypeParts"_qs,    'P');
    m_typeMinifigsBtn = makePill(tr("Minifigs"), u"CatalogTypeMinifigs"_qs, 'M');
    m_typeSetsBtn     = makePill(tr("Sets"),     u"CatalogTypeSets"_qs,     'S');
    m_typeAllBtn      = makePill(tr("All"),      u"CatalogTypeAll"_qs,      0);
    m_typePartsBtn->setChecked(true);
    root->addLayout(pillsRow);

    connect(m_typeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_typeFilter = char(id);
        refreshCategories();
        refreshResults();
    });

    // 3. Category dropdown + Grid/List toggle
    auto *filterRow = new QHBoxLayout();
    filterRow->setContentsMargins(0, 0, 0, 0);
    filterRow->setSpacing(4);

    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->setObjectName(u"CatalogCategoryCombo"_qs);
    m_categoryCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_categoryCombo->setMaxVisibleItems(20);
    filterRow->addWidget(m_categoryCombo, 1);

    m_viewModeBtn = new QToolButton(this);
    m_viewModeBtn->setObjectName(u"CatalogViewModeBtn"_qs);
    m_viewModeBtn->setCursor(Qt::PointingHandCursor);
    m_viewModeBtn->setToolTip(tr("Switch between 2-column Grid and compact List view"));
    m_viewModeBtn->setText(tr("☰ List"));
    connect(m_viewModeBtn, &QToolButton::clicked, this, [this]() {
        setGridMode(!isGridMode());
    });
    filterRow->addWidget(m_viewModeBtn);
    root->addLayout(filterRow);

    connect(m_categoryCombo, &QComboBox::currentIndexChanged, this, [this]() {
        if (!m_updatingCategories)
            refreshResults();
    });

    // 4. Discovery hint + result count
    m_hintLabel = new QLabel(tr("⋮⋮ Drag any part into your list or onto a drawer, or click +"), this);
    m_hintLabel->setObjectName(u"CatalogHintLabel"_qs);
    m_hintLabel->setWordWrap(true);
    root->addWidget(m_hintLabel);

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName(u"CatalogCountLabel"_qs);
    root->addWidget(m_countLabel);

    // 5. Fast virtualized visual card grid / list
    m_model = new CatalogSidebarModel(this);
    m_delegate = new CatalogSidebarDelegate(this);
    m_listView = new CatalogSidebarListView(m_model, m_delegate, this);
    root->addWidget(m_listView, 1);

    connect(m_model, &CatalogSidebarModel::visibleCountChanged,
            this, &CatalogSidebarWidget::updateCountLabel);
    connect(m_listView, &CatalogSidebarListView::quickAddRequested,
            this, &CatalogSidebarWidget::itemQuickAddRequested);

    // Lazy-load next page when scrolled near bottom
    connect(m_listView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int val) {
        auto *sb = m_listView->verticalScrollBar();
        if (sb && sb->maximum() > 0 && val >= sb->maximum() - 240 && m_model->canFetchMore(QModelIndex()))
            m_model->fetchMore(QModelIndex());
    });

    // Subtle footer link to Classic Add Dialog
    m_classicBtn = new QPushButton(tr("Classic Add Dialog ↗"), this);
    m_classicBtn->setObjectName(u"CatalogClassicLink"_qs);
    m_classicBtn->setFlat(true);
    m_classicBtn->setCursor(Qt::PointingHandCursor);
    connect(m_classicBtn, &QPushButton::clicked, this, &CatalogSidebarWidget::openClassicCatalogRequested);
    root->addWidget(m_classicBtn, 0, Qt::AlignRight);

    applyTheme();
    refreshCategories();
    refreshResults();
}

void CatalogSidebarWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

void CatalogSidebarWidget::applyTheme()
{
    if (m_applyingTheme)
        return;
    m_applyingTheme = true;

    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    if (m_delegate)
        m_delegate->setDarkMode(dark);

    const QString bg      = dark ? u"#161b22"_qs : u"#f8fafc"_qs;
    const QString cardBg  = dark ? u"#1c2128"_qs : u"#ffffff"_qs;
    const QString border  = dark ? u"#30363d"_qs : u"#cbd5e1"_qs;
    const QString text    = dark ? u"#e6edf3"_qs : u"#0f172a"_qs;
    const QString muted   = dark ? u"#8b949e"_qs : u"#475569"_qs;
    const QString accent  = u"#EEAC28"_qs;
    const QString teal    = u"#1a7f8a"_qs;

    setStyleSheet(QStringLiteral(R"(
        QFrame#CatalogSidebarWidget {
            background: %1;
            color: %4;
        }
        QLineEdit#CockpitCatalogSearch {
            background: %2;
            color: %4;
            border: 1px solid %3;
            border-radius: 7px;
            padding: 6px 8px;
            font-size: 12px;
        }
        QLineEdit#CockpitCatalogSearch:focus {
            border-color: %6;
        }
        QToolButton[catalogPill="true"] {
            background: %2;
            color: %5;
            border: 1px solid %3;
            border-radius: 11px;
            padding: 4px 6px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton[catalogPill="true"]:checked {
            background: %7;
            color: #ffffff;
            border-color: %7;
        }
        QComboBox#CatalogCategoryCombo {
            background: %2;
            color: %4;
            border: 1px solid %3;
            border-radius: 6px;
            padding: 4px 8px;
            font-size: 11px;
        }
        QToolButton#CatalogViewModeBtn {
            background: %2;
            color: %4;
            border: 1px solid %3;
            border-radius: 6px;
            padding: 4px 8px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CatalogViewModeBtn:hover {
            border-color: %6;
        }
        QLabel#CatalogHintLabel {
            color: %5;
            font-size: 10px;
            padding: 1px 2px;
        }
        QLabel#CatalogCountLabel {
            color: %5;
            font-size: 10px;
            font-weight: 600;
            padding: 0 2px;
        }
        QListView#CockpitCatalogList {
            background: transparent;
            border: none;
            outline: none;
        }
        QPushButton#CatalogClassicLink {
            color: %5;
            font-size: 11px;
            border: none;
            padding: 2px 4px;
        }
        QPushButton#CatalogClassicLink:hover {
            color: %6;
        }
    )").arg(bg, cardBg, border, text, muted, accent, teal));

    if (m_listView)
        m_listView->viewport()->update();
    m_applyingTheme = false;
}

void CatalogSidebarWidget::setSearchQuery(const QString &query)
{
    m_searchTimer->stop();
    const QSignalBlocker b(m_searchEdit);
    m_searchEdit->setText(query);
    refreshResults();
}

QString CatalogSidebarWidget::searchQuery() const
{
    return m_searchEdit ? m_searchEdit->text() : QString();
}

void CatalogSidebarWidget::setItemTypeFilter(char typeId)
{
    m_typeFilter = typeId;
    if (auto *btn = m_typeGroup->button(int(typeId)))
        btn->setChecked(true);
    refreshCategories();
    refreshResults();
}

void CatalogSidebarWidget::setCategoryFilter(uint categoryId)
{
    if (!m_categoryCombo)
        return;
    const int idx = m_categoryCombo->findData(categoryId);
    m_categoryCombo->setCurrentIndex(idx >= 0 ? idx : 0);
}

uint CatalogSidebarWidget::categoryFilter() const
{
    return m_categoryCombo ? m_categoryCombo->currentData().toUInt() : 0u;
}

void CatalogSidebarWidget::setGridMode(bool grid)
{
    if (!m_listView)
        return;
    m_listView->setGridMode(grid);
    if (m_viewModeBtn)
        m_viewModeBtn->setText(grid ? tr("☰ List") : tr("⊞ Grid"));
}

bool CatalogSidebarWidget::isGridMode() const
{
    return m_listView && m_listView->isGridMode();
}

int CatalogSidebarWidget::resultCount() const
{
    return m_model ? m_model->rowCount() : 0;
}

int CatalogSidebarWidget::totalMatchCount() const
{
    return m_model ? m_model->totalMatchCount() : 0;
}

const BrickLink::Item *CatalogSidebarWidget::selectedItem() const
{
    if (!m_listView || !m_model)
        return nullptr;
    const QModelIndex cur = m_listView->currentIndex();
    if (cur.isValid())
        return m_model->itemAt(cur.row());
    return m_model->itemAt(0);
}

bool CatalogSidebarWidget::triggerQuickAddSelected()
{
    const auto *item = selectedItem();
    if (!item)
        return false;
    emit itemQuickAddRequested(item, item->defaultColor());
    return true;
}

void CatalogSidebarWidget::refreshCategories()
{
    if (!m_categoryCombo || !BrickLink::core())
        return;
    m_updatingCategories = true;
    const uint prevCat = m_categoryCombo->currentData().toUInt();
    m_categoryCombo->clear();
    m_categoryCombo->addItem(tr("All Categories"), 0u);

    QSet<uint> activeCatIds;
    for (const auto &it : BrickLink::core()->items()) {
        if (m_typeFilter != 0 && it.itemTypeId() != m_typeFilter)
            continue;
        if (it.category())
            activeCatIds.insert(it.category()->id());
    }

    QVector<const BrickLink::Category *> cats;
    cats.reserve(activeCatIds.size());
    for (const auto &cat : BrickLink::core()->categories()) {
        if (activeCatIds.contains(cat.id()))
            cats.append(&cat);
    }
    std::sort(cats.begin(), cats.end(), [](const BrickLink::Category *a, const BrickLink::Category *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (const auto *cat : std::as_const(cats))
        m_categoryCombo->addItem(cat->name(), cat->id());

    const int restored = m_categoryCombo->findData(prevCat);
    m_categoryCombo->setCurrentIndex(restored >= 0 ? restored : 0);
    m_updatingCategories = false;
}

QString CatalogSidebarWidget::typePluralLabel() const
{
    switch (m_typeFilter) {
    case 'P': return tr("parts");
    case 'M': return tr("minifigs");
    case 'S': return tr("sets");
    default:  return tr("items");
    }
}

void CatalogSidebarWidget::updateCountLabel()
{
    if (!m_countLabel || !m_model)
        return;
    const QLocale loc;
    const int shown = m_model->rowCount();
    const int total = m_model->totalMatchCount();
    if (total == 0) {
        m_countLabel->setText(tr("No matching %1").arg(typePluralLabel()));
    } else if (shown < total) {
        m_countLabel->setText(tr("Showing %1 of %2 %3")
                                  .arg(loc.toString(shown), loc.toString(total), typePluralLabel()));
    } else {
        m_countLabel->setText(tr("Showing %1 %2").arg(loc.toString(total), typePluralLabel()));
    }
}

void CatalogSidebarWidget::refreshResults()
{
    if (!m_model || !BrickLink::core())
        return;

    const QString query = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    const uint catFilter = m_categoryCombo ? m_categoryCombo->currentData().toUInt() : 0u;

    QVector<const BrickLink::Item *> matches;
    const auto &allItems = BrickLink::core()->items();

    if (query.isEmpty()) {
        matches.reserve(std::min<int>(int(allItems.size()), 70000));
        for (const auto &it : allItems) {
            if (m_typeFilter != 0 && it.itemTypeId() != m_typeFilter)
                continue;
            if (catFilter != 0 && (!it.category() || it.category()->id() != catFilter))
                continue;
            matches.append(&it);
        }
    } else {
        const QString qLower = query.toLower();
        const QByteArray qLatin = qLower.toLatin1();
        const QStringList tokens = qLower.split(u' ', Qt::SkipEmptyParts);

        struct Ranked {
            const BrickLink::Item *item;
            int rank;
        };
        QVector<Ranked> scored;
        scored.reserve(512);

        for (const auto &it : allItems) {
            if (m_typeFilter != 0 && it.itemTypeId() != m_typeFilter)
                continue;
            if (catFilter != 0 && (!it.category() || it.category()->id() != catFilter))
                continue;

            const QByteArray idLow = it.id().toLower();
            int rank = -1;
            if (idLow == qLatin) {
                rank = 0;
            } else if (idLow.startsWith(qLatin)) {
                rank = 1;
            } else if (idLow.contains(qLatin)) {
                rank = 2;
            } else {
                const QString nameLow = it.name().toLower();
                bool allTokens = true;
                for (const QString &tok : tokens) {
                    if (!nameLow.contains(tok) && !QString::fromLatin1(idLow).contains(tok)) {
                        allTokens = false;
                        break;
                    }
                }
                if (allTokens)
                    rank = 3;
            }
            if (rank >= 0)
                scored.append({ &it, rank });
        }
        std::stable_sort(scored.begin(), scored.end(), [](const Ranked &a, const Ranked &b) {
            if (a.rank != b.rank)
                return a.rank < b.rank;
            return a.item->id().size() < b.item->id().size();
        });
        matches.reserve(scored.size());
        for (const auto &r : std::as_const(scored))
            matches.append(r.item);
    }

    m_model->setMatches(std::move(matches));
    if (m_model->rowCount() > 0)
        m_listView->setCurrentIndex(m_model->index(0, 0));
    m_listView->scrollToTop();
    updateCountLabel();
}

#include "moc_catalogsidebarwidget.cpp"
