// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDrag>
#include <QEvent>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSet>
#include <QSlider>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "bricklink/category.h"
#include "bricklink/core.h"
#include "bricklink/io.h"
#include "bricklink/itemtype.h"
#include "bricklink/lot.h"
#include "bricklink/picture.h"
#include "bricklink/relationship.h"
#include "common/config.h"
#include "catalogsidebarwidget.h"

namespace {

QIcon makeClearIcon(bool dark)
{
    const QSize sz(16, 16);
    QPixmap pm(sz * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(dark ? QColor(u"#30363d"_qs) : QColor(u"#cbd5e1"_qs));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QRectF(1.5, 1.5, 13.0, 13.0));
    p.setPen(QPen(dark ? QColor(u"#e6edf3"_qs) : QColor(u"#0f172a"_qs), 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(5.2, 5.2), QPointF(10.8, 10.8));
    p.drawLine(QPointF(10.8, 5.2), QPointF(5.2, 10.8));
    return QIcon(pm);
}

QIcon makeColorSwatchIcon(const QColor &c, int sz = 14)
{
    QPixmap pm(sz * 2, sz * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(c);
    p.setPen(QPen(QColor(0, 0, 0, 90), 1.0));
    p.drawRoundedRect(QRectF(1.0, 1.0, sz - 2.0, sz - 2.0), 3.0, 3.0);
    return QIcon(pm);
}

QHash<const BrickLink::Item *, int> &setCountCache()
{
    static QHash<const BrickLink::Item *, int> cache;
    static quint32 generation = BrickLink::Database::generation();
    // The keys are pointers into the database, so none of them are valid after an update
    if (const auto current = BrickLink::Database::generation(); current != generation) {
        cache.clear();
        generation = current;
    }
    return cache;
}

} // namespace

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

    QFont f = qApp ? qApp->font() : QFont();
    f.setPointSize(9);
    f.setBold(true);
    p.setFont(f);
    p.setPen(dark ? QColor(u"#e6edf3"_qs) : QColor(u"#0f172a"_qs));
    const QFontMetrics fmB(f);
    const QString idStr = QString::fromLatin1(item->id());
    p.drawText(QRect(54, 7, 94, 17), Qt::AlignLeft | Qt::AlignVCenter,
               fmB.elidedText(idStr, Qt::ElideRight, 94));

    f.setBold(false);
    f.setPointSize(8);
    p.setFont(f);
    p.setPen(dark ? QColor(u"#9ca3af"_qs) : QColor(u"#475569"_qs));
    const QFontMetrics fmN(f);
    p.drawText(QRect(54, 25, 94, 18), Qt::AlignLeft | Qt::AlignVCenter,
               fmN.elidedText(item->name(), Qt::ElideRight, 94));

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
    mime->setData(QLatin1String(LegacyComesInMimeType), payload);
    mime->setText(QString::fromLatin1(item->id()));

    auto *drag = new QDrag(source);
    drag->setMimeData(mime);
    const bool dark = source->palette().color(QPalette::Window).lightness() < 128;
    const QPixmap pm = buildDragPixmap(item, color, dark);
    if (!pm.isNull()) {
        drag->setPixmap(pm);
        drag->setHotSpot(QPoint(28, 26));
    }
    drag->exec(Qt::CopyAction);
}

} // namespace CockpitItemDrag

// ============================================================================
// CatalogSidebarModel
// ============================================================================

CatalogSidebarModel::CatalogSidebarModel(QObject *parent)
    : QAbstractListModel(parent)
{ }

void CatalogSidebarModel::setMatches(QVector<const BrickLink::Item *> matches)
{
    beginResetModel();
    m_inventoryMode = false;
    m_inventoryEntries.clear();
    m_checkedRows.clear();
    m_allMatches = std::move(matches);
    m_visibleCount = std::min<int>(int(m_allMatches.size()), kPageSize);
    endResetModel();
    emit visibleCountChanged();
    emit checkedCountChanged(0);
}

void CatalogSidebarModel::setInventoryEntries(QVector<SetPartEntry> entries)
{
    beginResetModel();
    m_inventoryMode = true;
    m_allMatches.clear();
    m_checkedRows.clear();
    m_inventoryEntries = std::move(entries);
    m_visibleCount = std::min<int>(int(m_inventoryEntries.size()), kPageSize);
    endResetModel();
    emit visibleCountChanged();
    emit checkedCountChanged(0);
}

const CatalogSidebarModel::SetPartEntry *CatalogSidebarModel::entryAt(int row) const
{
    if (!m_inventoryMode || row < 0 || row >= m_visibleCount || row >= m_inventoryEntries.size())
        return nullptr;
    return &m_inventoryEntries.at(row);
}

const BrickLink::Item *CatalogSidebarModel::itemAt(int row) const
{
    if (m_inventoryMode) {
        if (const auto *e = entryAt(row))
            return e->item;
        return nullptr;
    }
    if (row < 0 || row >= m_visibleCount || row >= m_allMatches.size())
        return nullptr;
    return m_allMatches.at(row);
}

int CatalogSidebarModel::rowForItem(const BrickLink::Item *item) const
{
    if (!item)
        return -1;
    if (m_inventoryMode) {
        for (int i = 0; i < m_inventoryEntries.size(); ++i) {
            if (m_inventoryEntries.at(i).item == item)
                return i;
        }
        return -1;
    }
    for (int i = 0; i < m_allMatches.size(); ++i) {
        if (m_allMatches.at(i) == item)
            return i;
    }
    return -1;
}

void CatalogSidebarModel::ensureRowVisible(int row)
{
    const int total = totalMatchCount();
    if (row < 0 || row >= total || row < m_visibleCount)
        return;
    const int nextCount = std::min<int>(total, std::max(row + 1, m_visibleCount + kPageSize));
    beginInsertRows(QModelIndex(), m_visibleCount, nextCount - 1);
    m_visibleCount = nextCount;
    endInsertRows();
    emit visibleCountChanged();
}

void CatalogSidebarModel::setChecked(int row, bool checked)
{
    if (row < 0 || row >= totalMatchCount())
        return;
    const bool had = m_checkedRows.contains(row);
    if (had == checked)
        return;
    if (checked)
        m_checkedRows.insert(row);
    else
        m_checkedRows.remove(row);
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, { EntryCheckedRole });
    emit checkedCountChanged(int(m_checkedRows.size()));
}

void CatalogSidebarModel::toggleChecked(int row)
{
    setChecked(row, !isChecked(row));
}

bool CatalogSidebarModel::isChecked(int row) const
{
    return m_checkedRows.contains(row);
}

void CatalogSidebarModel::clearChecked()
{
    if (m_checkedRows.isEmpty())
        return;
    m_checkedRows.clear();
    if (m_visibleCount > 0)
        emit dataChanged(index(0, 0), index(m_visibleCount - 1, 0), { EntryCheckedRole });
    emit checkedCountChanged(0);
}

QVector<CatalogSidebarModel::SetPartEntry> CatalogSidebarModel::checkedEntries() const
{
    QVector<SetPartEntry> out;
    if (!m_inventoryMode)
        return out;
    QVector<int> rows(m_checkedRows.cbegin(), m_checkedRows.cend());
    std::sort(rows.begin(), rows.end());
    for (int r : rows) {
        if (r >= 0 && r < m_inventoryEntries.size())
            out.append(m_inventoryEntries.at(r));
    }
    return out;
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
    case Qt::ToolTipRole: {
        const QString cat = item->category() ? item->category()->name() : tr("Uncategorized");
        const int sets = CatalogSidebarWidget::setCountForItem(item);
        const QString setsStr = (sets > 0) ? tr(" · %n set(s)", "", sets) : QString();
        return QStringLiteral("%1 — %2\n%3%4\n%5")
            .arg(QString::fromLatin1(item->id()),
                 item->name(),
                 cat,
                 setsStr,
                 tr("Drag into your list or onto a drawer, or click + to add"));
    }
    case ItemPtrRole:
        return QVariant::fromValue(reinterpret_cast<quintptr>(item));
    case ItemIdRole:
        return QString::fromLatin1(item->id());
    case ItemNameRole:
        return item->name();
    case SetCountRole:
        if (const auto *e = entryAt(index.row()))
            return e->setCount;
        return CatalogSidebarWidget::setCountForItem(item);
    case EntryColorRole:
        if (const auto *e = entryAt(index.row()))
            return QVariant::fromValue(reinterpret_cast<quintptr>(e->color));
        return QVariant::fromValue(quintptr(0));
    case EntryQuantityRole:
        if (const auto *e = entryAt(index.row()))
            return e->quantity;
        return 1;
    case EntryIsExtraRole:
        if (const auto *e = entryAt(index.row()))
            return e->isExtra;
        return false;
    case EntryIsRareRole:
        if (const auto *e = entryAt(index.row()))
            return e->isRare;
        return false;
    case EntryCheckedRole:
        return m_checkedRows.contains(index.row());
    case InventoryModeRole:
        return m_inventoryMode;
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
    return m_visibleCount < totalMatchCount();
}

void CatalogSidebarModel::fetchMore(const QModelIndex &parent)
{
    if (parent.isValid())
        return;
    const int remaining = totalMatchCount() - m_visibleCount;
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

int CatalogSidebarDelegate::cardHeight() const
{
    if (m_gridMode) {
        if (m_photoOnly)
            return m_photoSize + 24;
        return m_photoSize + 68;
    }
    return std::max(44, std::min(96, m_photoSize + 10));
}

QRect CatalogSidebarDelegate::qtyBadgeRect(const QRect &itemRect) const
{
    const QRect card = m_gridMode ? itemRect.adjusted(3, 3, -3, -3)
                                  : itemRect.adjusted(4, 2, -4, -2);
    return QRect(card.left() + 5, card.top() + 5, 34, 16);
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
        return QSize(std::max(60, m_cardWidth), cardHeight());
    return QSize(std::max(140, m_cardWidth), cardHeight());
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

    const bool invMode = index.data(CatalogSidebarModel::InventoryModeRole).toBool();
    const auto *entryColor = reinterpret_cast<const BrickLink::Color *>(
        index.data(CatalogSidebarModel::EntryColorRole).value<quintptr>());
    const int entryQty = invMode ? std::max(1, index.data(CatalogSidebarModel::EntryQuantityRole).toInt()) : 1;
    const bool entryExtra = invMode && index.data(CatalogSidebarModel::EntryIsExtraRole).toBool();
    const bool entryRare = invMode && index.data(CatalogSidebarModel::EntryIsRareRole).toBool();
    const bool entryChecked = invMode && index.data(CatalogSidebarModel::EntryCheckedRole).toBool();

    const bool selected = (option.state & QStyle::State_Selected) || entryChecked;
    const bool highlighted = (m_highlightedItem == item);
    const bool hovered = (m_hoveredIndex == index) || (option.state & QStyle::State_MouseOver);
    const bool plusHovered = (m_hoveredIndex == index) && m_hoverOnPlus;

    const QColor cardBg = m_darkMode
        ? ((highlighted || entryChecked) ? QColor(u"#2d2514"_qs) : (selected ? QColor(u"#18303b"_qs) : (hovered ? QColor(u"#262d36"_qs) : QColor(u"#1c2128"_qs))))
        : ((highlighted || entryChecked) ? QColor(u"#fef3c7"_qs) : (selected ? QColor(u"#e0f2fe"_qs) : (hovered ? QColor(u"#f1f5f9"_qs) : QColor(u"#ffffff"_qs))));
    const QColor border = (selected || highlighted || entryChecked)
        ? QColor(u"#EEAC28"_qs)
        : (hovered ? QColor(u"#1a7f8a"_qs) : (m_darkMode ? QColor(u"#30363d"_qs) : QColor(u"#cbd5e1"_qs)));
    const QColor textPrimary = m_darkMode ? QColor(u"#e6edf3"_qs) : QColor(u"#0f172a"_qs);
    const QColor textMuted = m_darkMode ? QColor(u"#8b949e"_qs) : QColor(u"#475569"_qs);
    const QColor gripColor = hovered ? QColor(u"#EEAC28"_qs)
                                     : (m_darkMode ? QColor(u"#6e7681"_qs) : QColor(u"#94a3b8"_qs));

    const QRect card = m_gridMode ? option.rect.adjusted(3, 3, -3, -3)
                                  : option.rect.adjusted(4, 2, -4, -2);
    p->setBrush(cardBg);
    p->setPen(QPen(border, (selected || highlighted) ? 1.8 : 1.0));
    p->drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);

    // Fetch thumbnail tinted by selected Quick Color if set, else item default color
    QImage thumb;
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        const BrickLink::Color *c = (invMode && entryColor) ? entryColor : (m_colorOverride ? m_colorOverride : item->defaultColor());
        auto takePicture = [&](const BrickLink::Color *col) {
            if (!col)
                return false;
            if (auto pic = BrickLink::core()->pictureCache()->picture(item, col, true);
                pic && pic->isValid() && !pic->image().isNull()) {
                thumb = pic->image();
                return true;
            }
            return false;
        };
        if (!takePicture(c) && m_colorOverride && !(invMode && entryColor)) {
            // The selected color has no picture for this part. Show a color the part actually comes in.
            if (!takePicture(item->defaultColor())) {
                for (const auto *known : item->knownColors()) {
                    if (takePicture(known))
                        break;
                }
            }
        }
    }

    const qreal dpr = p->device() ? p->device()->devicePixelRatioF() : 1.0;
    const int setCount = CatalogSidebarWidget::setCountForItem(item);

    auto drawSetBadge = [&](const QRect &anchor, bool compact) {
        if (setCount <= 0)
            return;
        QFont bf = option.font;
        bf.setPointSize(7);
        bf.setBold(true);
        p->setFont(bf);
        const QString text = compact ? QString::number(setCount) : tr("%1 sets").arg(setCount);
        const QFontMetrics bfm(bf);
        const int bw = std::min(anchor.width(), bfm.horizontalAdvance(text) + 8);
        const int bh = bfm.height() + 2;
        const QRect pill(anchor.left(), anchor.bottom() - bh + 1, bw, bh);
        p->setPen(Qt::NoPen);
        p->setBrush(m_darkMode ? QColor(15, 23, 42, 185) : QColor(226, 232, 240, 225));
        p->drawRoundedRect(pill, bh / 2.0, bh / 2.0);
        p->setPen(m_darkMode ? QColor(u"#cbd5e1"_qs) : QColor(u"#334155"_qs));
        p->drawText(pill, Qt::AlignCenter, text);
    };

    if (m_gridMode) {
        if (!m_photoOnly) {
            QFont gripFont = option.font;
            gripFont.setPointSize(9);
            gripFont.setBold(true);
            p->setFont(gripFont);
            p->setPen(gripColor);
            p->drawText(QRect(card.left() + 5, card.top() + 3, 20, 18), Qt::AlignLeft | Qt::AlignVCenter, u"⋮⋮"_qs);
        }

        const int thumbTop = m_photoOnly ? (card.top() + 6) : (card.top() + 8);
        const int thumbSideMargin = m_photoOnly ? 6 : 12;
        const QRect thumbRect(card.left() + thumbSideMargin, thumbTop,
                              std::max(24, card.width() - thumbSideMargin * 2), m_photoSize);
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
            p->drawRoundedRect(thumbRect.adjusted(4, 4, -4, -4), 5, 5);
        }

        if (m_photoOnly) {
            drawSetBadge(QRect(card.left() + 5, card.top() + 5, card.width() - 10, card.height() - 10), true);
        } else {
            drawSetBadge(QRect(card.left() + 6, thumbRect.top(), card.width() - 12, thumbRect.height()), false);

            const int idTop = thumbRect.bottom() + 4;
            QFont idFont = option.font;
            idFont.setPointSize(9);
            idFont.setBold(true);
            p->setFont(idFont);
            p->setPen(textPrimary);
            const QFontMetrics idFm(idFont);
            const QRect idRect(card.left() + 7, idTop, card.width() - 14, 16);
            p->drawText(idRect, Qt::AlignLeft | Qt::AlignVCenter,
                        idFm.elidedText(QString::fromLatin1(item->id()), Qt::ElideRight, idRect.width()));

            QFont nameFont = option.font;
            nameFont.setPointSize(8);
            nameFont.setBold(false);
            p->setFont(nameFont);
            p->setPen(textMuted);
            const QFontMetrics nameFm(nameFont);
            const QRect nameRect(card.left() + 7, idTop + 17, card.width() - 14, 30);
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
        }
    } else {
        QFont gripFont = option.font;
        gripFont.setPointSize(9);
        gripFont.setBold(true);
        p->setFont(gripFont);
        p->setPen(gripColor);
        p->drawText(QRect(card.left() + 5, card.top(), 14, card.height()),
                    Qt::AlignCenter, u"⋮⋮"_qs);

        const int thumbDim = std::max(32, card.height() - 8);
        const QRect thumbRect(card.left() + 21, card.top() + 4, thumbDim, thumbDim);
        if (!thumb.isNull()) {
            const QSize target = thumb.size().scaled(thumbRect.size() * dpr, Qt::KeepAspectRatio);
            QImage s = thumb.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            s.setDevicePixelRatio(dpr);
            const QSize ls = s.size() / dpr;
            p->drawImage(thumbRect.x() + (thumbRect.width() - ls.width()) / 2,
                         thumbRect.y() + (thumbRect.height() - ls.height()) / 2, s);
        }

        if (!m_photoOnly) {
            const int textLeft = thumbRect.right() + 7;
            const int textW = std::max(20, card.right() - 34 - textLeft);

            QFont idFont = option.font;
            idFont.setPointSize(9);
            idFont.setBold(true);
            p->setFont(idFont);
            p->setPen(textPrimary);
            const QFontMetrics idFm(idFont);
            const QString idWithSets = (setCount > 0)
                ? tr("%1  ·  %2 sets").arg(QString::fromLatin1(item->id())).arg(setCount)
                : QString::fromLatin1(item->id());
            p->drawText(QRect(textLeft, card.top() + 5, textW, 17), Qt::AlignLeft | Qt::AlignVCenter,
                        idFm.elidedText(idWithSets, Qt::ElideRight, textW));

            QFont nameFont = option.font;
            nameFont.setPointSize(8);
            nameFont.setBold(false);
            p->setFont(nameFont);
            p->setPen(textMuted);
            const QFontMetrics nameFm(nameFont);
            p->drawText(QRect(textLeft, card.top() + 22, textW, 17), Qt::AlignLeft | Qt::AlignVCenter,
                        nameFm.elidedText(item->name(), Qt::ElideRight, textW));
        } else {
            drawSetBadge(QRect(thumbRect.right() + 6, card.top() + 6, 48, card.height() - 12), false);
        }
    }

    // Crisp '+' quick-add button (always shown in text mode; shown on hover/select in photo-only)
    if (!m_photoOnly || hovered || selected) {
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
    }

    // v2.9 Set & Minifig Explorer corner badges: ×Qty, Extra, ★ Rare, and Select checkbox
    if (invMode) {
        QFont bf = option.font;
        bf.setPointSize(7);
        bf.setBold(true);
        p->setFont(bf);
        const QFontMetrics bfm(bf);
        int bx = card.left() + 5;
        const int by = card.top() + 5;

        auto drawPill = [&](const QString &txt, const QColor &bg, const QColor &fg) {
            const int pw = bfm.horizontalAdvance(txt) + 8;
            const int ph = 16;
            const QRect pr(bx, by, pw, ph);
            p->setPen(Qt::NoPen);
            p->setBrush(bg);
            p->drawRoundedRect(pr, 4.0, 4.0);
            p->setPen(fg);
            p->drawText(pr, Qt::AlignCenter, txt);
            bx += pw + 3;
        };

        drawPill(u"×%1"_qs.arg(entryQty), QColor(15, 23, 42, 220), QColor(u"#f8fafc"_qs));
        if (entryExtra)
            drawPill(tr("Extra"), QColor(u"#0f766e"_qs), QColor(u"#ffffff"_qs));
        if (entryRare && bx + 36 < plusButtonRect(option.rect).left())
            drawPill(tr("★ Rare"), QColor(u"#EEAC28"_qs), QColor(u"#111827"_qs));

        if (m_selectMode) {
            const QRect cb(card.right() - 20, card.bottom() - 20, 15, 15);
            p->setBrush(entryChecked ? QColor(u"#EEAC28"_qs) : (m_darkMode ? QColor(u"#0d1117"_qs) : QColor(u"#ffffff"_qs)));
            p->setPen(QPen(entryChecked ? QColor(u"#EEAC28"_qs) : QColor(u"#6e7681"_qs), 1.4));
            p->drawRoundedRect(cb, 3.0, 3.0);
            if (entryChecked) {
                p->setPen(QColor(u"#111827"_qs));
                p->drawText(cb, Qt::AlignCenter, u"✓"_qs);
            }
        }
    }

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

void CatalogSidebarListView::setSelectMode(bool on)
{
    if (m_selectMode == on)
        return;
    m_selectMode = on;
    if (m_delegate)
        m_delegate->setSelectMode(on);
    viewport()->update();
}

const BrickLink::Color *CatalogSidebarListView::effectiveColor(const BrickLink::Item *item, const QModelIndex &idx) const
{
    if (idx.isValid() && m_model && m_model->isInventoryMode()) {
        if (const auto *e = m_model->entryAt(idx.row()); e && e->color)
            return e->color;
    }
    if (m_colorOverride)
        return m_colorOverride;
    return item ? item->defaultColor() : nullptr;
}

void CatalogSidebarListView::setGridMode(bool grid)
{
    m_gridMode = grid;
    if (m_horizontalStrip) {
        m_delegate->setGridMode(true);
        updateGridMetrics();
        return;
    }
    m_delegate->setGridMode(grid);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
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

void CatalogSidebarListView::setHorizontalStrip(bool horizontal)
{
    if (m_horizontalStrip == horizontal)
        return;
    m_horizontalStrip = horizontal;
    if (horizontal) {
        m_delegate->setGridMode(true);
        setViewMode(QListView::IconMode);
        setFlow(QListView::LeftToRight);
        setWrapping(false);
        setResizeMode(QListView::Adjust);
        setMovement(QListView::Static);
        setSpacing(0);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        updateGridMetrics();
    } else {
        setGridMode(m_gridMode);
    }
}

void CatalogSidebarListView::updateGridMetrics()
{
    const int vw = std::max(120, viewport()->width() - 4);
    if (m_horizontalStrip) {
        const int photoPx = m_delegate->photoSize();
        const int cardW = m_delegate->isPhotoOnly()
            ? std::max(64, photoPx + 20)
            : std::max(108, photoPx + 36);
        m_columnCount = std::max(1, vw / cardW);
        m_delegate->setCardWidth(cardW);
        setGridSize(QSize(cardW, m_delegate->cardHeight()));
    } else if (m_gridMode) {
        const int photoPx = m_delegate->photoSize();
        const int desiredCardW = m_delegate->isPhotoOnly()
            ? (photoPx + 22)
            : std::max(104, photoPx + 42);
        const int cols = std::clamp(vw / desiredCardW, 1, 8);
        m_columnCount = cols;
        const int cardW = std::max(60, vw / cols);
        m_delegate->setCardWidth(cardW);
        setGridSize(QSize(cardW, m_delegate->cardHeight()));
    } else {
        m_columnCount = 1;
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
    m_pressOnQty = false;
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
        if (m_model && m_model->isInventoryMode() && m_delegate->qtyBadgeRect(vr).contains(e->pos())) {
            m_pressOnQty = true;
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
                CockpitItemDrag::startDrag(this, item, effectiveColor(item, m_pressIndex));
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
            if (const auto *item = m_model->itemAt(idx.row())) {
                const auto *col = effectiveColor(item, idx);
                int qty = 1;
                if (m_model->isInventoryMode() && (e->modifiers() & Qt::ShiftModifier)) {
                    if (const auto *ent = m_model->entryAt(idx.row()))
                        qty = std::max(1, ent->quantity);
                }
                emit quickAddWithQtyRequested(item, col, qty);
                if (qty == 1)
                    emit quickAddRequested(item, col);
            }
            e->accept();
            return;
        }
    }
    if (m_pressOnQty && e->button() == Qt::LeftButton && m_pressIndex.isValid()) {
        m_pressOnQty = false;
        const QModelIndex idx = indexAt(e->pos());
        if (idx == m_pressIndex && m_model && m_model->isInventoryMode()) {
            if (const auto *ent = m_model->entryAt(idx.row()); ent && ent->item) {
                const int qty = std::max(1, ent->quantity);
                emit quickAddWithQtyRequested(ent->item, effectiveColor(ent->item, idx), qty);
            }
            e->accept();
            return;
        }
    }
    m_pressOnPlus = false;
    m_pressOnQty = false;
    if (e->button() == Qt::LeftButton && m_pressIndex.isValid()) {
        const QModelIndex idx = indexAt(e->pos());
        if (idx == m_pressIndex) {
            if (m_selectMode && m_model && m_model->isInventoryMode()) {
                m_model->toggleChecked(idx.row());
                e->accept();
                return;
            }
            if (const auto *item = m_model->itemAt(idx.row()))
                emit itemClicked(item);
        }
    }
    QListView::mouseReleaseEvent(e);
}

void CatalogSidebarListView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QModelIndex idx = indexAt(e->pos());
    if (e->button() == Qt::LeftButton && idx.isValid()) {
        if (const auto *item = m_model->itemAt(idx.row())) {
            const auto *col = effectiveColor(item, idx);
            int qty = 1;
            if (m_model && m_model->isInventoryMode() && (e->modifiers() & Qt::ShiftModifier)) {
                if (const auto *ent = m_model->entryAt(idx.row()))
                    qty = std::max(1, ent->quantity);
            }
            emit quickAddWithQtyRequested(item, col, qty);
            if (qty == 1)
                emit quickAddRequested(item, col);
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

int CatalogSidebarWidget::setCountForItem(const BrickLink::Item *item)
{
    if (!item)
        return 0;
    auto &cache = setCountCache();
    auto it = cache.constFind(item);
    if (it != cache.constEnd())
        return it.value();

    const auto ai = item->appearsIn();
    QSet<const BrickLink::Item *> sets;
    for (auto cit = ai.constBegin(); cit != ai.constEnd(); ++cit) {
        for (const auto &entry : cit.value()) {
            if (entry.second)
                sets.insert(entry.second);
        }
    }
    const int count = int(sets.size());
    cache.insert(item, count);
    return count;
}

QByteArray CatalogSidebarWidget::baseNumericPartId(const QByteArray &id)
{
    QByteArray out;
    int i = 0;
    while (i < id.size() && !std::isdigit(static_cast<unsigned char>(id.at(i))))
        ++i;
    while (i < id.size() && std::isdigit(static_cast<unsigned char>(id.at(i)))) {
        out.append(id.at(i));
        ++i;
    }
    return out;
}

CatalogSidebarWidget::CatalogSidebarWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CatalogSidebarWidget"_qs);
    setFrameShape(QFrame::NoFrame);

    // Load persisted v2.7/v2.8 preferences
    m_photoSize = std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoSize"_qs, 64).toInt(), 40, 128);
    m_photoOnly = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoOnly"_qs, false).toBool();
    m_sortMode = static_cast<SortMode>(std::clamp(
        Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/SortMode"_qs, int(SortPopular)).toInt(),
        int(SortPopular), int(SortName)));
    m_scanMode = static_cast<ScanMode>(std::clamp(
        Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/ScanMode"_qs, int(ScanRecentStrip)).toInt(),
        int(ScanRecentStrip), int(ScanPinnedCard)));
    m_colorSyncEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/ColorSync"_qs, true).toBool();
    const bool initGrid = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/GridMode"_qs, true).toBool();

    m_mainLayout = new QBoxLayout(QBoxLayout::TopToBottom, this);
    m_mainLayout->setContentsMargins(6, 5, 6, 4);
    m_mainLayout->setSpacing(4);

    // Compact controls panel (top in vertical mode, fixed-width left column in horizontal mode)
    m_controlsPanel = new QWidget(this);
    m_controlsPanel->setObjectName(u"CatalogControlsPanel"_qs);
    auto *ctrlLay = new QVBoxLayout(m_controlsPanel);
    m_controlsLayout = ctrlLay;
    ctrlLay->setContentsMargins(0, 0, 0, 0);
    ctrlLay->setSpacing(4);

    m_topControlsLayout = new QBoxLayout(QBoxLayout::TopToBottom);
    m_topControlsLayout->setContentsMargins(0, 0, 0, 0);
    m_topControlsLayout->setSpacing(4);
    ctrlLay->addLayout(m_topControlsLayout);

    // Row 1: Search box + compact ⚙ View/Options popover button
    auto *searchRow = new QHBoxLayout();
    searchRow->setContentsMargins(0, 0, 0, 0);
    searchRow->setSpacing(4);

    m_searchEdit = new QLineEdit(m_controlsPanel);
    m_searchEdit->setObjectName(u"CockpitCatalogSearch"_qs);
    m_searchEdit->setPlaceholderText(tr("Search parts, minifigs, sets (e.g. 3001, slope)..."));
    m_searchEdit->setClearButtonEnabled(true);
    searchRow->addWidget(m_searchEdit, 1);

    m_optionsBtn = new QToolButton(m_controlsPanel);
    m_optionsBtn->setObjectName(u"CatalogOptionsBtn"_qs);
    m_optionsBtn->setText(u"⚙"_qs);
    {
        const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        const QString bg = dark ? u"#1c2128"_qs : u"#ffffff"_qs;
        const QString fg = dark ? u"#e6edf3"_qs : u"#0f172a"_qs;
        const QString border = dark ? u"#30363d"_qs : u"#cbd5e1"_qs;
        m_optionsBtn->setStyleSheet(QStringLiteral(
            "QToolButton#CatalogOptionsBtn { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; "
            "font-size: 18px; min-width: 28px; min-height: 26px; padding: 2px 6px; }")
            .arg(bg, fg, border));
    }
    m_optionsBtn->setToolTip(tr("Catalog view, sort, photo size & scan options"));
    m_optionsBtn->setCursor(Qt::PointingHandCursor);
    m_optionsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(m_optionsBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::openOptionsPopover);
    searchRow->addWidget(m_optionsBtn, 0);
    m_topControlsLayout->addLayout(searchRow, 1);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(120);
    connect(m_searchTimer, &QTimer::timeout, this, &CatalogSidebarWidget::refreshResults);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() {
        m_searchTimer->start();
    });

    // Clean ⚙ Options Popover (child of CatalogSidebarWidget so findChild & signals work)
    m_optionsPopover = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    m_optionsPopover->setObjectName(u"CatalogOptionsPopover"_qs);
    m_optionsPopover->setFrameShape(QFrame::StyledPanel);
    auto *popLay = new QVBoxLayout(m_optionsPopover);
    popLay->setContentsMargins(10, 9, 10, 9);
    popLay->setSpacing(7);

    // Popover section 1: Item Type pills
    auto *typeRow = new QHBoxLayout();
    typeRow->setContentsMargins(0, 0, 0, 0);
    typeRow->setSpacing(4);
    m_typeGroup = new QButtonGroup(this);
    m_typeGroup->setExclusive(true);

    auto makePill = [this](const QString &label, char typeId, const QString &objName) {
        auto *b = new QToolButton(m_optionsPopover);
        b->setObjectName(objName);
        b->setProperty("catalogPill", true);
        b->setCheckable(true);
        b->setText(label);
        b->setCursor(Qt::PointingHandCursor);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_typeGroup->addButton(b, int(typeId));
        return b;
    };

    m_typePartsBtn    = makePill(tr("Parts"),    'P', u"CatalogTypeParts"_qs);
    m_typeMinifigsBtn = makePill(tr("Minifigs"), 'M', u"CatalogTypeMinifigs"_qs);
    m_typeSetsBtn     = makePill(tr("Sets"),     'S', u"CatalogTypeSets"_qs);
    m_typeAllBtn      = makePill(tr("All"),       0,  u"CatalogTypeAll"_qs);
    m_typePartsBtn->setChecked(true);

    typeRow->addWidget(m_typePartsBtn);
    typeRow->addWidget(m_typeMinifigsBtn);
    typeRow->addWidget(m_typeSetsBtn);
    typeRow->addWidget(m_typeAllBtn);
    typeRow->addStretch(1);
    popLay->addLayout(typeRow);

    connect(m_typeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setItemTypeFilter(static_cast<char>(id));
    });

    // Popover section 2: Sort + Photo-only + Grid/List
    auto *sortViewRow = new QHBoxLayout();
    sortViewRow->setContentsMargins(0, 0, 0, 0);
    sortViewRow->setSpacing(6);

    auto *sortLbl = new QLabel(tr("Sort:"), m_optionsPopover);
    sortLbl->setObjectName(u"CatalogScanLabel"_qs);
    sortViewRow->addWidget(sortLbl, 0);

    m_sortCombo = new QComboBox(m_optionsPopover);
    m_sortCombo->setObjectName(u"CatalogSortCombo"_qs);
    m_sortCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_sortCombo->addItem(tr("Popular"), int(SortPopular));
    m_sortCombo->addItem(tr("Part #"),  int(SortPartNo));
    m_sortCombo->addItem(tr("Name"),    int(SortName));
    m_sortCombo->setCurrentIndex(int(m_sortMode));
    m_sortCombo->setToolTip(tr("Sort Catalog results by popularity (set count), Part #, or Name"));
    connect(m_sortCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            setSortMode(static_cast<SortMode>(m_sortCombo->itemData(idx).toInt()));
    });
    sortViewRow->addWidget(m_sortCombo, 0);

    m_photoOnlyBtn = new QToolButton(m_optionsPopover);
    m_photoOnlyBtn->setObjectName(u"CatalogPhotoOnlyBtn"_qs);
    m_photoOnlyBtn->setCheckable(true);
    m_photoOnlyBtn->setChecked(m_photoOnly);
    m_photoOnlyBtn->setText(tr("Photo-only"));
    m_photoOnlyBtn->setToolTip(tr("Hide text on cards; hover shows full part details"));
    m_photoOnlyBtn->setCursor(Qt::PointingHandCursor);
    m_photoOnlyBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(m_photoOnlyBtn, &QToolButton::toggled, this, &CatalogSidebarWidget::setPhotoOnly);
    sortViewRow->addWidget(m_photoOnlyBtn, 0);

    m_viewModeBtn = new QToolButton(m_optionsPopover);
    m_viewModeBtn->setObjectName(u"CatalogViewModeBtn"_qs);
    m_viewModeBtn->setCursor(Qt::PointingHandCursor);
    m_viewModeBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_viewModeBtn->setToolTip(tr("Switch between auto-fit Grid and compact List view"));
    connect(m_viewModeBtn, &QToolButton::clicked, this, [this]() {
        setGridMode(!isGridMode());
    });
    sortViewRow->addWidget(m_viewModeBtn, 0);
    sortViewRow->addStretch(1);
    popLay->addLayout(sortViewRow);

    // Popover section 3: Photo Size slider (40-128 px)
    auto *sizeRow = new QHBoxLayout();
    sizeRow->setContentsMargins(0, 0, 0, 0);
    sizeRow->setSpacing(6);
    auto *sizeLbl = new QLabel(tr("Photo size:"), m_optionsPopover);
    sizeLbl->setObjectName(u"CatalogScanLabel"_qs);
    sizeRow->addWidget(sizeLbl, 0);

    m_photoSizeSlider = new QSlider(Qt::Horizontal, m_optionsPopover);
    m_photoSizeSlider->setObjectName(u"CatalogPhotoSizeSlider"_qs);
    m_photoSizeSlider->setRange(40, 128);
    m_photoSizeSlider->setSingleStep(4);
    m_photoSizeSlider->setPageStep(16);
    m_photoSizeSlider->setTickPosition(QSlider::NoTicks);
    m_photoSizeSlider->setFixedWidth(120);
    m_photoSizeSlider->setValue(m_photoSize);
    m_photoSizeSlider->setToolTip(tr("Thumbnail size (40-128 px)"));
    m_photoSizeValueLabel = new QLabel(tr("%1 px").arg(m_photoSize), m_optionsPopover);
    m_photoSizeValueLabel->setObjectName(u"CatalogCountLabel"_qs);
    m_photoSizeValueLabel->setFixedWidth(38);
    connect(m_photoSizeSlider, &QSlider::valueChanged, this, [this](int px) {
        setPhotoSize(px);
    });
    sizeRow->addWidget(m_photoSizeSlider, 0);
    sizeRow->addWidget(m_photoSizeValueLabel, 0);
    sizeRow->addStretch(1);
    popLay->addLayout(sizeRow);

    // Popover section 4: On Scan mode selector
    auto *scanRow = new QHBoxLayout();
    scanRow->setContentsMargins(0, 0, 0, 0);
    scanRow->setSpacing(6);
    auto *scanLbl = new QLabel(tr("On Scan:"), m_optionsPopover);
    scanLbl->setObjectName(u"CatalogScanLabel"_qs);
    scanRow->addWidget(scanLbl, 0);

    m_scanModeCombo = new QComboBox(m_optionsPopover);
    m_scanModeCombo->setObjectName(u"CatalogScanModeCombo"_qs);
    m_scanModeCombo->addItem(tr("Recent Scans + See Nearby"), int(ScanRecentStrip));
    m_scanModeCombo->addItem(tr("Auto-jump to Category"),     int(ScanAutoJump));
    m_scanModeCombo->addItem(tr("Pinned Top Card"),           int(ScanPinnedCard));
    m_scanModeCombo->setCurrentIndex(int(m_scanMode));
    m_scanModeCombo->setToolTip(tr("Choose how Catalog responds when you scan a part"));
    connect(m_scanModeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            setScanMode(static_cast<ScanMode>(m_scanModeCombo->itemData(idx).toInt()));
    });
    scanRow->addWidget(m_scanModeCombo, 1);
    popLay->addLayout(scanRow);

    // Row 2: Compact Quick Color strip (non-truncated color chip + swatches + Any + ⇄ sync)
    m_colorBar = new QFrame(m_controlsPanel);
    m_colorBar->setObjectName(u"CatalogQuickColorBar"_qs);
    auto *colorLay = new QHBoxLayout(m_colorBar);
    colorLay->setContentsMargins(4, 2, 4, 2);
    colorLay->setSpacing(3);

    m_activeColorBtn = new QToolButton(m_colorBar);
    m_activeColorBtn->setObjectName(u"CatalogActiveColorBtn"_qs);
    m_activeColorBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_activeColorBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_activeColorBtn->setCursor(Qt::PointingHandCursor);
    m_activeColorBtn->setToolTip(tr("Pick any BrickLink color for Catalog thumbnails & quick-add"));
    connect(m_activeColorBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::openMoreColorsMenu);
    colorLay->addWidget(m_activeColorBtn, 0);

    static constexpr uint kCommonColorIds[] = { 11, 1, 86, 85, 5, 7, 3, 88 };
    for (uint cid : kCommonColorIds) {
        auto *sb = new QToolButton(m_colorBar);
        sb->setObjectName(u"CatalogSwatch_"_qs + QString::number(cid));
        sb->setProperty("catalogSwatch", true);
        sb->setProperty("colorId", cid);
        sb->setFixedSize(18, 18);
        sb->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        sb->setIconSize(QSize(14, 14));
        sb->setCursor(Qt::PointingHandCursor);
        connect(sb, &QToolButton::clicked, this, [this, cid]() {
            if (const auto *col = BrickLink::core()->color(cid))
                setSelectedColor(col);
        });
        m_swatchButtons.append(sb);
        colorLay->addWidget(sb, 0);
    }
    updateColorSwatches();

    m_colorAnyBtn = new QToolButton(m_colorBar);
    m_colorAnyBtn->setObjectName(u"CatalogColorAnyBtn"_qs);
    m_colorAnyBtn->setText(tr("Any"));
    m_colorAnyBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_colorAnyBtn->setToolTip(tr("Use each part's default color"));
    m_colorAnyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_colorAnyBtn, &QToolButton::clicked, this, [this]() {
        setSelectedColor(nullptr);
    });
    colorLay->addWidget(m_colorAnyBtn, 0);

    colorLay->addStretch(1);

    m_colorSyncBtn = new QToolButton(m_colorBar);
    m_colorSyncBtn->setObjectName(u"CatalogColorSyncBtn"_qs);
    m_colorSyncBtn->setCheckable(true);
    m_colorSyncBtn->setChecked(m_colorSyncEnabled);
    m_colorSyncBtn->setText(u"⇄"_qs);
    m_colorSyncBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_colorSyncBtn->setToolTip(tr("Sync Quick Color with Smart Colors sidebar & Quick-Add"));
    m_colorSyncBtn->setCursor(Qt::PointingHandCursor);
    connect(m_colorSyncBtn, &QToolButton::toggled, this, &CatalogSidebarWidget::setColorSyncEnabled);
    colorLay->addWidget(m_colorSyncBtn, 0);

    m_topControlsLayout->addWidget(m_colorBar, 0);
    rebuildQuickColorBar();

    // Conditional Recent Scans strip (visible only in ScanRecentStrip mode when non-empty)
    m_recentScansBar = new QFrame(m_controlsPanel);
    m_recentScansBar->setObjectName(u"CatalogRecentScansBar"_qs);
    m_recentScansLayout = new QHBoxLayout(m_recentScansBar);
    m_recentScansLayout->setContentsMargins(5, 3, 5, 3);
    m_recentScansLayout->setSpacing(4);
    m_recentScansBar->setVisible(false);
    ctrlLay->addWidget(m_recentScansBar);

    // Conditional Pinned Top Card (visible only in ScanPinnedCard mode when a part was scanned)
    m_pinnedScanCard = new QFrame(m_controlsPanel);
    m_pinnedScanCard->setObjectName(u"CatalogPinnedScanCard"_qs);
    auto *pinLay = new QHBoxLayout(m_pinnedScanCard);
    pinLay->setContentsMargins(6, 4, 6, 4);
    pinLay->setSpacing(6);
    m_pinnedThumb = new QLabel(m_pinnedScanCard);
    m_pinnedThumb->setFixedSize(36, 36);
    m_pinnedThumb->setAlignment(Qt::AlignCenter);
    pinLay->addWidget(m_pinnedThumb, 0);
    m_pinnedText = new QLabel(m_pinnedScanCard);
    m_pinnedText->setWordWrap(true);
    pinLay->addWidget(m_pinnedText, 1);
    m_pinnedNearbyBtn = new QToolButton(m_pinnedScanCard);
    m_pinnedNearbyBtn->setObjectName(u"CatalogPinnedNearbyBtn"_qs);
    m_pinnedNearbyBtn->setText(tr("Nearby"));
    m_pinnedNearbyBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_pinnedNearbyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_pinnedNearbyBtn, &QToolButton::clicked, this, [this]() {
        if (!m_recentScans.isEmpty() && m_recentScans.constFirst().item)
            jumpToItem(m_recentScans.constFirst().item);
    });
    pinLay->addWidget(m_pinnedNearbyBtn, 0);
    m_pinnedAddBtn = new QToolButton(m_pinnedScanCard);
    m_pinnedAddBtn->setObjectName(u"CatalogPinnedAddBtn"_qs);
    m_pinnedAddBtn->setText(u"+"_qs);
    m_pinnedAddBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_pinnedAddBtn->setCursor(Qt::PointingHandCursor);
    connect(m_pinnedAddBtn, &QToolButton::clicked, this, [this]() {
        if (!m_recentScans.isEmpty() && m_recentScans.constFirst().item) {
            const auto &e = m_recentScans.constFirst();
            const auto *col = m_selectedColor ? m_selectedColor : (e.color ? e.color : e.item->defaultColor());
            emit itemQuickAddRequested(e.item, col);
        }
    });
    pinLay->addWidget(m_pinnedAddBtn, 0);
    m_pinnedScanCard->setVisible(false);
    m_pinnedScanCard->installEventFilter(this);
    ctrlLay->addWidget(m_pinnedScanCard);

    // Conditional compact Jump filter banner (visible ONLY when a jump filter is active)
    m_jumpBanner = new QFrame(m_controlsPanel);
    m_jumpBanner->setObjectName(u"CatalogJumpBanner"_qs);
    auto *jumpV = new QBoxLayout(QBoxLayout::TopToBottom, m_jumpBanner);
    m_jumpBannerLayout = jumpV;
    jumpV->setContentsMargins(6, 3, 6, 3);
    jumpV->setSpacing(3);
    auto *jumpTop = new QHBoxLayout();
    jumpTop->setContentsMargins(0, 0, 0, 0);
    jumpTop->setSpacing(4);
    m_jumpLabel = new QLabel(m_jumpBanner);
    m_jumpLabel->setObjectName(u"CatalogJumpLabel"_qs);
    m_jumpLabel->setWordWrap(false);
    jumpTop->addWidget(m_jumpLabel, 1);
    m_jumpClearBtn = new QToolButton(m_jumpBanner);
    m_jumpClearBtn->setObjectName(u"CatalogJumpClearBtn"_qs);
    m_jumpClearBtn->setText(u"×"_qs);
    m_jumpClearBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_jumpClearBtn->setToolTip(tr("Clear Category & Nearby filter"));
    m_jumpClearBtn->setCursor(Qt::PointingHandCursor);
    connect(m_jumpClearBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::clearJumpFilter);
    jumpTop->addWidget(m_jumpClearBtn, 0);
    jumpV->addLayout(jumpTop);

    auto *jumpScopeRow = new QHBoxLayout();
    jumpScopeRow->setContentsMargins(0, 0, 0, 0);
    jumpScopeRow->setSpacing(4);
    m_jumpScopeGroup = new QButtonGroup(this);
    m_jumpScopeGroup->setExclusive(true);
    auto makeScopePill = [this](const QString &lbl, JumpScope sc, const QString &obj) {
        auto *b = new QToolButton(m_jumpBanner);
        b->setObjectName(obj);
        b->setProperty("catalogPill", true);
        b->setCheckable(true);
        b->setText(lbl);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        m_jumpScopeGroup->addButton(b, int(sc));
        return b;
    };
    m_jumpAllBtn    = makeScopePill(tr("All Related"), JumpAllRelated, u"CatalogJumpAllBtn"_qs);
    m_jumpNearbyBtn = makeScopePill(tr("Nearby #"),    JumpNearbyOnly, u"CatalogJumpNearbyBtn"_qs);
    m_jumpCatBtn    = makeScopePill(tr("Category"),    JumpCategoryOnly, u"CatalogJumpCatBtn"_qs);
    m_jumpAllBtn->setChecked(true);
    jumpScopeRow->addWidget(m_jumpAllBtn);
    jumpScopeRow->addWidget(m_jumpNearbyBtn);
    jumpScopeRow->addWidget(m_jumpCatBtn);
    m_jumpInsideBtn = new QToolButton(m_jumpBanner);
    m_jumpInsideBtn->setObjectName(u"CatalogJumpInsideBtn"_qs);
    m_jumpInsideBtn->setProperty("catalogPill", true);
    m_jumpInsideBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_jumpInsideBtn->setCursor(Qt::PointingHandCursor);
    m_jumpInsideBtn->setVisible(false);
    connect(m_jumpInsideBtn, &QToolButton::clicked, this, [this]() {
        const auto *target = m_contextInventoryItem ? m_contextInventoryItem : m_jumpSourceItem;
        if (target && !target->consistsOf().empty())
            openSetExplorer(target);
    });
    jumpScopeRow->addWidget(m_jumpInsideBtn);
    jumpScopeRow->addStretch(1);
    jumpV->addLayout(jumpScopeRow);
    connect(m_jumpScopeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setJumpScope(static_cast<JumpScope>(id));
    });
    m_jumpBanner->setVisible(false);
    ctrlLay->addWidget(m_jumpBanner);

    // v2.9 Set & Minifig Explorer / Interactive Part-Out bar
    m_setExplorerBar = new QFrame(m_controlsPanel);
    m_setExplorerBar->setObjectName(u"CatalogSetExplorerBar"_qs);
    auto *seV = new QVBoxLayout(m_setExplorerBar);
    seV->setContentsMargins(6, 4, 6, 4);
    seV->setSpacing(4);

    auto *seRow1 = new QHBoxLayout();
    seRow1->setContentsMargins(0, 0, 0, 0);
    seRow1->setSpacing(4);
    m_setTitleLabel = new QLabel(m_setExplorerBar);
    m_setTitleLabel->setObjectName(u"CatalogSetTitleLabel"_qs);
    m_setTitleLabel->setWordWrap(false);
    seRow1->addWidget(m_setTitleLabel, 1);

    m_setSelectBtn = new QToolButton(m_setExplorerBar);
    m_setSelectBtn->setObjectName(u"CatalogSetSelectBtn"_qs);
    m_setSelectBtn->setProperty("catalogPill", true);
    m_setSelectBtn->setCheckable(true);
    m_setSelectBtn->setText(tr("Select"));
    m_setSelectBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_setSelectBtn->setCursor(Qt::PointingHandCursor);
    connect(m_setSelectBtn, &QToolButton::toggled, this, &CatalogSidebarWidget::setSelectMode);
    seRow1->addWidget(m_setSelectBtn, 0);

    m_setAddSelectedBtn = new QToolButton(m_setExplorerBar);
    m_setAddSelectedBtn->setObjectName(u"CatalogSetAddSelectedBtn"_qs);
    m_setAddSelectedBtn->setProperty("catalogPill", true);
    m_setAddSelectedBtn->setText(tr("Add Selected"));
    m_setAddSelectedBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_setAddSelectedBtn->setCursor(Qt::PointingHandCursor);
    m_setAddSelectedBtn->setVisible(false);
    connect(m_setAddSelectedBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::triggerAddSelected);
    seRow1->addWidget(m_setAddSelectedBtn, 0);

    m_setPartOutBtn = new QToolButton(m_setExplorerBar);
    m_setPartOutBtn->setObjectName(u"CatalogSetPartOutBtn"_qs);
    m_setPartOutBtn->setText(tr("Part Out Set"));
    m_setPartOutBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_setPartOutBtn->setCursor(Qt::PointingHandCursor);
    m_setPartOutBtn->setStyleSheet(
        u"QToolButton { background: #EEAC28; color: #111827; border: 1px solid #d97706; border-radius: 6px; padding: 3px 8px; font-weight: 700; font-size: 11px; }"
        u"QToolButton:hover { background: #f5bf49; }"_qs);
    connect(m_setPartOutBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::triggerPartOutSet);
    seRow1->addWidget(m_setPartOutBtn, 0);

    m_setExitBtn = new QToolButton(m_setExplorerBar);
    m_setExitBtn->setObjectName(u"CatalogSetExitBtn"_qs);
    m_setExitBtn->setText(u"×"_qs);
    m_setExitBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_setExitBtn->setCursor(Qt::PointingHandCursor);
    m_setExitBtn->setToolTip(tr("Exit Set Explorer and return to Catalog"));
    connect(m_setExitBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::exitSetExplorer);
    seRow1->addWidget(m_setExitBtn, 0);
    seV->addLayout(seRow1);

    auto *seRow2 = new QHBoxLayout();
    seRow2->setContentsMargins(0, 0, 0, 0);
    seRow2->setSpacing(3);
    m_setFilterGroup = new QButtonGroup(this);
    m_setFilterGroup->setExclusive(true);
    auto makeSetPill = [this](const QString &lbl, SetFilter f, const QString &obj) {
        auto *b = new QToolButton(m_setExplorerBar);
        b->setObjectName(obj);
        b->setProperty("catalogPill", true);
        b->setCheckable(true);
        b->setText(lbl);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        m_setFilterGroup->addButton(b, int(f));
        return b;
    };
    auto *fAll   = makeSetPill(tr("All"),      SetFilterAll,      u"CatalogSetFilter_All"_qs);
    auto *fParts = makeSetPill(tr("Parts"),    SetFilterParts,    u"CatalogSetFilter_Parts"_qs);
    auto *fFigs  = makeSetPill(tr("Minifigs"), SetFilterMinifigs, u"CatalogSetFilter_Minifigs"_qs);
    auto *fRare  = makeSetPill(tr("Rare"),     SetFilterRare,     u"CatalogSetFilter_Rare"_qs);
    auto *fExtra = makeSetPill(tr("Extras"),   SetFilterExtras,   u"CatalogSetFilter_Extras"_qs);
    fAll->setChecked(true);
    seRow2->addWidget(fAll);
    seRow2->addWidget(fParts);
    seRow2->addWidget(fFigs);
    seRow2->addWidget(fRare);
    seRow2->addWidget(fExtra);
    connect(m_setFilterGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setSetFilter(static_cast<SetFilter>(id));
    });

    m_setSortCombo = new QComboBox(m_setExplorerBar);
    m_setSortCombo->setObjectName(u"CatalogSetSortCombo"_qs);
    m_setSortCombo->addItem(tr("Rarity"),  int(SetSortRarity));
    m_setSortCombo->addItem(tr("Qty ↓"),   int(SetSortQtyDesc));
    m_setSortCombo->addItem(tr("Color"),   int(SetSortColor));
    m_setSortCombo->addItem(tr("Part #"),  int(SetSortPartNo));
    m_setSortCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(m_setSortCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        setSetSort(static_cast<SetSort>(m_setSortCombo->itemData(idx).toInt()));
    });
    seRow2->addWidget(m_setSortCombo);
    seRow2->addStretch(1);
    seV->addLayout(seRow2);

    auto *seRow3 = new QHBoxLayout();
    seRow3->setContentsMargins(0, 0, 0, 0);
    seRow3->setSpacing(8);
    m_partOutExtrasChk = new QCheckBox(tr("Extras"), m_setExplorerBar);
    m_partOutExtrasChk->setObjectName(u"CatalogPartOutExtrasChk"_qs);
    m_partOutExtrasChk->setChecked(true);
    m_partOutExtrasChk->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_partOutFigsChk = new QCheckBox(tr("Part Out Figs"), m_setExplorerBar);
    m_partOutFigsChk->setObjectName(u"CatalogPartOutFigsChk"_qs);
    m_partOutFigsChk->setChecked(false);
    m_partOutFigsChk->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_partOutReplaceChk = new QCheckBox(tr("Replace Set"), m_setExplorerBar);
    m_partOutReplaceChk->setObjectName(u"CatalogPartOutReplaceChk"_qs);
    m_partOutReplaceChk->setChecked(false);
    m_partOutReplaceChk->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    seRow3->addWidget(m_partOutExtrasChk);
    seRow3->addWidget(m_partOutFigsChk);
    seRow3->addWidget(m_partOutReplaceChk);
    seRow3->addStretch(1);
    seV->addLayout(seRow3);

    m_setExplorerBar->setVisible(false);
    ctrlLay->addWidget(m_setExplorerBar);

    m_mainLayout->addWidget(m_controlsPanel, 0);

    // Fast virtualized visual card grid / list (or horizontal scrolling shelf in Top/Bottom mode)
    m_model = new CatalogSidebarModel(this);
    m_delegate = new CatalogSidebarDelegate(this);
    m_delegate->setPhotoSize(m_photoSize);
    m_delegate->setPhotoOnly(m_photoOnly);
    m_listView = new CatalogSidebarListView(m_model, m_delegate, this);
    m_mainLayout->addWidget(m_listView, 1);

    // Picture loads finish after the card is first painted. Redraw so a fallback
    // picture (a color the part actually comes in) replaces the blank thumbnail.
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                this, [this]() {
                    if (m_listView)
                        m_listView->viewport()->update();
                });
    }

    connect(m_model, &CatalogSidebarModel::visibleCountChanged,
            this, &CatalogSidebarWidget::updateCountLabel);
    connect(m_listView, &CatalogSidebarListView::quickAddRequested,
            this, &CatalogSidebarWidget::itemQuickAddRequested);
    connect(m_listView, &CatalogSidebarListView::quickAddWithQtyRequested,
            this, &CatalogSidebarWidget::itemQuickAddWithQtyRequested);
    connect(m_listView, &CatalogSidebarListView::itemClicked, this, [this](const BrickLink::Item *item) {
        if (item && !item->consistsOf().empty())
            setContextItem(item);
    });
    connect(m_model, &CatalogSidebarModel::checkedCountChanged, this, [this](int count) {
        if (m_setAddSelectedBtn) {
            m_setAddSelectedBtn->setVisible(m_exploredItem != nullptr && count > 0);
            m_setAddSelectedBtn->setText(tr("Add Selected (%1)").arg(count));
        }
    });

    connect(m_listView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int val) {
        auto *sb = m_listView->verticalScrollBar();
        if (sb && sb->maximum() > 0 && val >= sb->maximum() - 240 && m_model->canFetchMore(QModelIndex()))
            m_model->fetchMore(QModelIndex());
    });
    connect(m_listView->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this](int val) {
        auto *sb = m_listView->horizontalScrollBar();
        if (sb && sb->maximum() > 0 && val >= sb->maximum() - 240 && m_model->canFetchMore(QModelIndex()))
            m_model->fetchMore(QModelIndex());
    });

    // Subtle single-row footer: tiny result count on left, Classic Add Dialog link on right
    m_footerWidget = new QWidget(this);
    m_footerWidget->setObjectName(u"CatalogFooterWidget"_qs);
    auto *footLay = new QHBoxLayout(m_footerWidget);
    footLay->setContentsMargins(2, 0, 2, 0);
    footLay->setSpacing(6);
    m_countLabel = new QLabel(m_footerWidget);
    m_countLabel->setObjectName(u"CatalogCountLabel"_qs);
    footLay->addWidget(m_countLabel, 1);

    m_classicBtn = new QPushButton(tr("Classic ↗"), m_footerWidget);
    m_classicBtn->setObjectName(u"CatalogClassicLink"_qs);
    m_classicBtn->setFlat(true);
    m_classicBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_classicBtn->setCursor(Qt::PointingHandCursor);
    m_classicBtn->setToolTip(tr("Open Classic Add Items dialog"));
    connect(m_classicBtn, &QPushButton::clicked, this, &CatalogSidebarWidget::openClassicCatalogRequested);
    footLay->addWidget(m_classicBtn, 0);
    m_mainLayout->addWidget(m_footerWidget, 0);

    m_resetGuard = new DatabaseResetGuard(this, [this]() { dropDatabasePointers(); },
                                          [this]() { restoreDatabasePointers(); });

    setGridMode(initGrid);
    applyTheme();
    refreshResults();
}

bool CatalogSidebarWidget::isDatabaseResetting() const
{
    return m_resetGuard && m_resetGuard->isResetting();
}

void CatalogSidebarWidget::updateColorSwatches()
{
    // On the very first start, there are no colors until the database has been downloaded
    for (auto *sb : std::as_const(m_swatchButtons)) {
        const auto *col = BrickLink::core()->color(sb->property("colorId").toUInt());
        sb->setVisible(col != nullptr);
        sb->setIcon(col ? makeColorSwatchIcon(col->color(), 14) : QIcon());
        sb->setToolTip(col ? detachedFromDatabase(col->name()) : QString());
    }
}

void CatalogSidebarWidget::dropDatabasePointers()
{
    m_savedState = { };
    m_savedState.selectedColor = SavedColor(m_selectedColor);
    m_savedState.jumpSourceItem = SavedItem(m_jumpSourceItem);
    m_savedState.contextInventoryItem = SavedItem(m_contextInventoryItem);
    m_savedState.exploredItem = SavedItem(m_exploredItem);
    for (const auto &e : std::as_const(m_recentScans))
        m_savedState.recentScans.append({ SavedItem(e.item), SavedColor(e.color) });

    m_searchTimer->stop();
    m_selectedColor = nullptr;
    m_jumpSourceItem = nullptr;
    m_contextInventoryItem = nullptr;
    m_exploredItem = nullptr;
    m_recentScans.clear();
    m_scanDragTargets.clear();
    m_scanDragWidget.clear();

    m_delegate->setColorOverride(nullptr);
    m_delegate->setHighlightedItem(nullptr);
    m_delegate->setHoveredIndex({ }, false);
    m_listView->setColorOverride(nullptr);
    m_model->setMatches({ });

    setSelectMode(false);
    rebuildQuickColorBar();
    rebuildRecentScansUi();
    rebuildPinnedScanUi();
    updateScanSectionVisibility();
    updateSetExplorerUi();
    updateJumpBannerUi();
}

void CatalogSidebarWidget::restoreDatabasePointers()
{
    const SavedState saved = std::exchange(m_savedState, { });

    m_selectedColor = saved.selectedColor.resolve();
    m_jumpSourceItem = saved.jumpSourceItem.resolve();
    m_contextInventoryItem = saved.contextInventoryItem.resolve();
    m_exploredItem = saved.exploredItem.resolve();
    m_recentScans.clear();
    for (const auto &[item, color] : saved.recentScans) {
        if (const auto *resolved = item.resolve())
            m_recentScans.append({ resolved, color.resolve() });
    }

    m_delegate->setColorOverride(m_selectedColor);
    m_delegate->setHighlightedItem(m_jumpSourceItem);
    m_listView->setColorOverride(m_selectedColor);

    updateColorSwatches();
    rebuildQuickColorBar();
    rebuildRecentScansUi();
    rebuildPinnedScanUi();
    updateScanSectionVisibility();
    updateSetExplorerUi();
    updateJumpBannerUi();
    refreshResults();
}

void CatalogSidebarWidget::openOptionsPopover()
{
    if (!m_optionsPopover || !m_optionsBtn)
        return;
    m_optionsPopover->adjustSize();
    const QPoint below = m_optionsBtn->mapToGlobal(QPoint(m_optionsBtn->width() - m_optionsPopover->sizeHint().width(),
                                                          m_optionsBtn->height() + 4));
    m_optionsPopover->move(below);
    m_optionsPopover->show();
    m_optionsPopover->raise();
}

void CatalogSidebarWidget::updateScrollModeForSize()
{
    // Default to wrapping cards and scrolling down, including when Catalog
    // is placed in the bottom shelf. Use the side-scrolling strip only when
    // the list is too short to show one full card.
    // Use the Catalog's own height, not the list viewport, so switching
    // the controls between a row and a column cannot flip the choice back.
    const bool sideScroll = height() > 0 && height() < 110;
    setHorizontalMode(sideScroll);
}

void CatalogSidebarWidget::resizeEvent(QResizeEvent *e)
{
    QFrame::resizeEvent(e);
    updateScrollModeForSize();
}

void CatalogSidebarWidget::setHorizontalMode(bool horizontal)
{
    if (m_horizontalMode == horizontal)
        return;
    m_horizontalMode = horizontal;
    // Bottom/top docks are short and wide. Put the search and color filters
    // in one row across the top, and let the card strip use the full width
    // underneath, instead of a narrow left column with an empty box below it.
    if (m_mainLayout)
        m_mainLayout->setDirection(QBoxLayout::TopToBottom);
    if (m_topControlsLayout)
        m_topControlsLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (m_jumpBannerLayout)
        m_jumpBannerLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (m_controlsPanel) {
        m_controlsPanel->setMinimumWidth(0);
        m_controlsPanel->setMaximumWidth(QWIDGETSIZE_MAX);
        if (horizontal) {
            m_controlsPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
            if (m_mainLayout)
                m_mainLayout->setAlignment(m_controlsPanel, Qt::Alignment());
        } else {
            m_controlsPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
            if (m_mainLayout)
                m_mainLayout->setAlignment(m_controlsPanel, Qt::Alignment());
        }
    }
    if (m_footerWidget)
        m_footerWidget->setVisible(!horizontal);
    if (m_listView)
        m_listView->setHorizontalStrip(horizontal);
}

void CatalogSidebarWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

bool CatalogSidebarWidget::eventFilter(QObject *watched, QEvent *event)
{
    auto *w = qobject_cast<QWidget *>(watched);
    if (w && m_scanDragTargets.contains(w)) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                m_scanDragStartPos = me->pos();
                m_scanDragWidget = w;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            if ((me->buttons() & Qt::LeftButton) && m_scanDragWidget == w) {
                if ((me->pos() - m_scanDragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                    m_scanDragWidget.clear();
                    const auto entry = m_scanDragTargets.value(w);
                    if (entry.item) {
                        const auto *col = m_selectedColor ? m_selectedColor : (entry.color ? entry.color : entry.item->defaultColor());
                        CockpitItemDrag::startDrag(w, entry.item, col);
                        return true;
                    }
                }
            }
        }
    }
    return QFrame::eventFilter(watched, event);
}

void CatalogSidebarWidget::updateSearchClearIcon()
{
    if (!m_searchEdit)
        return;
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    for (QAction *act : m_searchEdit->actions()) {
        if (act->objectName() == u"_q_qlineeditclearaction"_qs) {
            act->setIcon(makeClearIcon(dark));
            break;
        }
    }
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
        QFrame#CatalogSidebarWidget { background: %1; color: %4; }
        QLineEdit#CockpitCatalogSearch {
            background: %2; color: %4; border: 1px solid %3;
            border-radius: 7px; padding: 5px 8px; font-size: 12px;
        }
        QLineEdit#CockpitCatalogSearch:focus { border-color: %6; }
        QToolButton[catalogPill="true"] {
            background: %2; color: %5; border: 1px solid %3;
            border-radius: 10px; padding: 3px 6px; font-size: 11px; font-weight: 600;
        }
        QToolButton[catalogPill="true"]:checked {
            background: %7; color: #ffffff; border-color: %7;
        }
        QComboBox#CatalogSortCombo, QComboBox#CatalogScanModeCombo {
            background: %2; color: %4; border: 1px solid %3;
            border-radius: 6px; padding: 3px 6px; font-size: 11px;
        }
        QFrame#CatalogOptionsPopover {
            background: %1; color: %4; border: 1.5px solid %6; border-radius: 9px;
        }
        QToolButton#CatalogOptionsBtn,
        QToolButton#CatalogViewModeBtn, QToolButton#CatalogPhotoOnlyBtn,
        QToolButton#CatalogActiveColorBtn, QToolButton#CatalogColorAnyBtn,
        QToolButton#CatalogColorSyncBtn, QToolButton#CatalogSeeNearbyBtn,
        QToolButton#CatalogPinnedNearbyBtn, QToolButton#CatalogPinnedAddBtn,
        QToolButton#CatalogJumpClearBtn {
            background: %2; color: %4; border: 1px solid %3;
            border-radius: 6px; padding: 3px 6px; font-size: 11px; font-weight: 600;
        }
        QToolButton#CatalogPhotoOnlyBtn:checked, QToolButton#CatalogColorSyncBtn:checked {
            background: %7; color: #ffffff; border-color: %7;
        }
        QToolButton#CatalogViewModeBtn:hover, QToolButton#CatalogSeeNearbyBtn:hover,
        QToolButton#CatalogJumpClearBtn:hover { border-color: %6; }
        QFrame#CatalogQuickColorBar, QFrame#CatalogRecentScansBar,
        QFrame#CatalogPinnedScanCard, QFrame#CatalogJumpBanner {
            background: %2; border: 1px solid %3; border-radius: 7px;
        }
        QFrame#CatalogJumpBanner { border-color: %6; }
        QLabel#CatalogHintLabel, QLabel#CatalogScanLabel { color: %5; font-size: 10px; padding: 1px 2px; }
        QLabel#CatalogCountLabel, QLabel#CatalogJumpLabel { color: %4; font-size: 10px; font-weight: 600; padding: 0 2px; }
        QListView#CockpitCatalogList { background: transparent; border: none; outline: none; }
        QPushButton#CatalogClassicLink { color: %5; font-size: 11px; border: none; padding: 2px 4px; }
        QPushButton#CatalogClassicLink:hover { color: %6; }
    )").arg(bg, cardBg, border, text, muted, accent, teal));

    updateSearchClearIcon();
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
    refreshResults();
}

void CatalogSidebarWidget::setCategoryFilter(uint categoryId)
{
    m_categoryFilter = categoryId;
    if (categoryId == 0)
        m_jumpSourceItem = nullptr;
    updateJumpBannerUi();
    refreshResults();
}

void CatalogSidebarWidget::setGridMode(bool grid)
{
    if (!m_listView)
        return;
    m_listView->setGridMode(grid);
    if (m_viewModeBtn)
        m_viewModeBtn->setText(grid ? tr("☰ List") : tr("⊞ Grid"));
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/GridMode"_qs, grid);
}

bool CatalogSidebarWidget::isGridMode() const
{
    return m_listView && m_listView->isGridMode();
}

void CatalogSidebarWidget::setPhotoSize(int px)
{
    const int clamped = std::clamp(px, 40, 128);
    if (m_photoSize == clamped && m_delegate && m_delegate->photoSize() == clamped)
        return;
    m_photoSize = clamped;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/PhotoSize"_qs, clamped);
    if (m_photoSizeSlider && m_photoSizeSlider->value() != clamped) {
        const QSignalBlocker b(m_photoSizeSlider);
        m_photoSizeSlider->setValue(clamped);
    }
    if (m_photoSizeValueLabel)
        m_photoSizeValueLabel->setText(tr("%1 px").arg(clamped));
    if (m_delegate)
        m_delegate->setPhotoSize(clamped);
    if (m_listView)
        m_listView->updateGridMetrics();
}

void CatalogSidebarWidget::setPhotoOnly(bool on)
{
    m_photoOnly = on;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/PhotoOnly"_qs, on);
    if (m_photoOnlyBtn) {
        const QSignalBlocker b(m_photoOnlyBtn);
        m_photoOnlyBtn->setChecked(on);
    }
    if (m_delegate)
        m_delegate->setPhotoOnly(on);
    if (m_listView)
        m_listView->updateGridMetrics();
}

void CatalogSidebarWidget::setSortMode(SortMode mode)
{
    m_sortMode = mode;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/SortMode"_qs, int(mode));
    if (m_sortCombo) {
        const QSignalBlocker b(m_sortCombo);
        const int idx = m_sortCombo->findData(int(mode));
        if (idx >= 0)
            m_sortCombo->setCurrentIndex(idx);
    }
    refreshResults();
}

int CatalogSidebarWidget::columnCount() const
{
    return m_listView ? m_listView->columnCount() : 1;
}

void CatalogSidebarWidget::setScanMode(ScanMode mode)
{
    m_scanMode = mode;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/ScanMode"_qs, int(mode));
    if (m_scanModeCombo) {
        const QSignalBlocker b(m_scanModeCombo);
        const int idx = m_scanModeCombo->findData(int(mode));
        if (idx >= 0)
            m_scanModeCombo->setCurrentIndex(idx);
    }
    updateScanSectionVisibility();
}

void CatalogSidebarWidget::notifyScannedPart(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item || isDatabaseResetting())
        return;

    // Deduplicate and prepend to recent scans (keep up to 6)
    for (int i = m_recentScans.size() - 1; i >= 0; --i) {
        if (m_recentScans.at(i).item == item)
            m_recentScans.removeAt(i);
    }
    m_recentScans.prepend({ item, color });
    while (m_recentScans.size() > 6)
        m_recentScans.removeLast();

    rebuildRecentScansUi();
    rebuildPinnedScanUi();
    updateScanSectionVisibility();

    if (m_scanMode == ScanAutoJump)
        jumpToItem(item);
}

void CatalogSidebarWidget::rebuildRecentScansUi()
{
    if (!m_recentScansLayout)
        return;
    while (QLayoutItem *li = m_recentScansLayout->takeAt(0)) {
        if (QWidget *w = li->widget()) {
            m_scanDragTargets.remove(w);
            w->deleteLater();
        }
        delete li;
    }

    const int maxShow = std::min<int>(int(m_recentScans.size()), 4);
    for (int i = 0; i < maxShow; ++i) {
        const auto &e = m_recentScans.at(i);
        auto *chip = new QToolButton(m_recentScansBar);
        chip->setObjectName(u"CatalogRecentChip_%1"_qs.arg(i));
        chip->setText(QString::fromLatin1(e.item->id()));
        chip->setToolTip(tr("%1 — %2\nClick to jump nearby, or drag into list")
                             .arg(QString::fromLatin1(e.item->id()), e.item->name()));
        chip->setCursor(Qt::OpenHandCursor);
        chip->setAutoRaise(true);
        if (BrickLink::core() && BrickLink::core()->pictureCache()) {
            const auto *c = m_selectedColor ? m_selectedColor : (e.color ? e.color : e.item->defaultColor());
            if (auto pic = BrickLink::core()->pictureCache()->picture(e.item, c, true);
                pic && pic->isValid() && !pic->image().isNull()) {
                chip->setIcon(QIcon(QPixmap::fromImage(pic->image().scaled(20, 20, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
                chip->setIconSize(QSize(18, 18));
                chip->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            }
        }
        connect(chip, &QToolButton::clicked, this, [this, item = SavedItem(e.item)]() {
            jumpToItem(item.resolve());
        });
        m_scanDragTargets.insert(chip, e);
        chip->installEventFilter(this);
        m_recentScansLayout->addWidget(chip);
    }
    m_recentScansLayout->addStretch(1);
}

void CatalogSidebarWidget::rebuildPinnedScanUi()
{
    if (!m_pinnedScanCard)
        return;
    m_scanDragTargets.remove(m_pinnedScanCard);
    if (m_recentScans.isEmpty())
        return;

    const auto &e = m_recentScans.constFirst();
    m_scanDragTargets.insert(m_pinnedScanCard, e);
    m_pinnedText->setText(u"<b>%1</b><br><span style='font-size:10px;'>%2</span>"_qs
                              .arg(QString::fromLatin1(e.item->id()), e.item->name().toHtmlEscaped()));
    QPixmap pm;
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        const auto *c = m_selectedColor ? m_selectedColor : (e.color ? e.color : e.item->defaultColor());
        if (auto pic = BrickLink::core()->pictureCache()->picture(e.item, c, true);
            pic && pic->isValid() && !pic->image().isNull()) {
            pm = QPixmap::fromImage(pic->image().scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    }
    m_pinnedThumb->setPixmap(pm);
}

void CatalogSidebarWidget::updateScanSectionVisibility()
{
    const bool hasScans = !m_recentScans.isEmpty();
    if (m_recentScansBar)
        m_recentScansBar->setVisible(hasScans && m_scanMode == ScanRecentStrip);
    if (m_pinnedScanCard)
        m_pinnedScanCard->setVisible(hasScans && m_scanMode == ScanPinnedCard);
}

void CatalogSidebarWidget::setSelectedColor(const BrickLink::Color *color, bool fromSync)
{
    if (m_selectedColor == color || isDatabaseResetting())
        return;
    m_selectedColor = color;
    if (m_delegate)
        m_delegate->setColorOverride(color);
    if (m_listView) {
        m_listView->setColorOverride(color);
        m_listView->viewport()->update();
    }
    rebuildQuickColorBar();
    rebuildRecentScansUi();
    rebuildPinnedScanUi();
    if (!fromSync)
        emit selectedColorChanged(color);
}

void CatalogSidebarWidget::setColorSyncEnabled(bool enabled)
{
    m_colorSyncEnabled = enabled;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/ColorSync"_qs, enabled);
    if (m_colorSyncBtn) {
        const QSignalBlocker b(m_colorSyncBtn);
        m_colorSyncBtn->setChecked(enabled);
    }
}

void CatalogSidebarWidget::rebuildQuickColorBar()
{
    if (!m_activeColorBtn)
        return;
    if (m_selectedColor) {
        m_activeColorBtn->setIcon(makeColorSwatchIcon(m_selectedColor->color(), 14));
        QString nm = m_selectedColor->name();
        if (nm.size() > 11)
            nm = nm.left(10) + u"…"_qs;
        m_activeColorBtn->setText(nm);
        m_activeColorBtn->setToolTip(tr("Catalog color: %1 (click to choose another)").arg(m_selectedColor->name()));
    } else {
        m_activeColorBtn->setIcon(QIcon());
        m_activeColorBtn->setText(tr("Color ▾"));
        m_activeColorBtn->setToolTip(tr("Pick a color for Catalog thumbnails & quick-add"));
    }
    if (m_colorAnyBtn)
        m_colorAnyBtn->setEnabled(m_selectedColor != nullptr);
}

void CatalogSidebarWidget::openMoreColorsMenu()
{
    if (!BrickLink::core())
        return;
    QMenu menu(this);
    auto *anyAct = menu.addAction(tr("Any / Item Default"));
    connect(anyAct, &QAction::triggered, this, [this]() { setSelectedColor(nullptr, false); });
    menu.addSeparator();

    QVector<const BrickLink::Color *> cols;
    for (const auto &c : BrickLink::core()->colors()) {
        if (c.id() > 0 && !c.name().isEmpty())
            cols.append(&c);
    }
    std::sort(cols.begin(), cols.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
        return a->popularity() > b->popularity();
    });
    const int limit = std::min<int>(int(cols.size()), 36);
    for (int i = 0; i < limit; ++i) {
        const auto *c = cols.at(i);
        auto *a = menu.addAction(makeColorSwatchIcon(c->color(), 14), detachedFromDatabase(c->name()));
        connect(a, &QAction::triggered, this, [this, col = SavedColor(c)]() {
            if (const auto *resolved = col.resolve())
                setSelectedColor(resolved, false);
        });
    }
    menu.exec(m_activeColorBtn->mapToGlobal(QPoint(0, m_activeColorBtn->height())));
}

void CatalogSidebarWidget::jumpToItem(const BrickLink::Item *item)
{
    if (!item || isDatabaseResetting())
        return;
    m_jumpSourceItem = item;
    m_categoryFilter = item->category() ? item->category()->id() : 0u;
    m_jumpScope = JumpAllRelated;
    if (m_jumpAllBtn)
        m_jumpAllBtn->setChecked(true);

    // Match the item's type filter so it is always visible
    if (m_typeFilter != 0 && m_typeFilter != item->itemTypeId()) {
        m_typeFilter = item->itemTypeId();
        if (auto *btn = m_typeGroup->button(int(m_typeFilter)))
            btn->setChecked(true);
    }
    // Clear search box so the jump view is unobstructed
    m_searchTimer->stop();
    if (m_searchEdit && !m_searchEdit->text().isEmpty()) {
        const QSignalBlocker b(m_searchEdit);
        m_searchEdit->clear();
    }
    if (m_delegate)
        m_delegate->setHighlightedItem(item);

    updateJumpBannerUi();
    refreshResults();

    if (m_model && m_listView) {
        const int row = m_model->rowForItem(item);
        if (row >= 0) {
            m_model->ensureRowVisible(row);
            const QModelIndex idx = m_model->index(row, 0);
            m_listView->setCurrentIndex(idx);
            m_listView->scrollTo(idx, QAbstractItemView::PositionAtCenter);
        }
    }
}

void CatalogSidebarWidget::jumpToCategory(const BrickLink::Category *category, const BrickLink::Item *focusItem)
{
    if (focusItem) {
        jumpToItem(focusItem);
        return;
    }
    if (!category)
        return;
    m_jumpSourceItem = nullptr;
    m_categoryFilter = category->id();
    m_jumpScope = JumpCategoryOnly;
    if (m_jumpCatBtn)
        m_jumpCatBtn->setChecked(true);
    if (m_delegate)
        m_delegate->setHighlightedItem(nullptr);
    updateJumpBannerUi();
    refreshResults();
}

void CatalogSidebarWidget::setJumpScope(JumpScope scope)
{
    m_jumpScope = scope;
    if (auto *btn = m_jumpScopeGroup ? m_jumpScopeGroup->button(int(scope)) : nullptr)
        btn->setChecked(true);
    refreshResults();
}

void CatalogSidebarWidget::clearJumpFilter()
{
    m_jumpSourceItem = nullptr;
    m_categoryFilter = 0;
    m_jumpScope = JumpAllRelated;
    if (m_delegate)
        m_delegate->setHighlightedItem(nullptr);
    updateJumpBannerUi();
    refreshResults();
}

void CatalogSidebarWidget::updateJumpBannerUi()
{
    if (!m_jumpBanner)
        return;
    const bool jumpActive = isJumpFilterActive();
    const bool hasInvOffer = (m_exploredItem == nullptr)
        && ((m_contextInventoryItem && !m_contextInventoryItem->consistsOf().empty())
            || (m_jumpSourceItem && !m_jumpSourceItem->consistsOf().empty()));
    const bool showBanner = (m_exploredItem == nullptr) && (jumpActive || hasInvOffer);
    m_jumpBanner->setVisible(showBanner);
    if (!showBanner)
        return;

    const auto *invItem = (m_contextInventoryItem && !m_contextInventoryItem->consistsOf().empty())
        ? m_contextInventoryItem
        : ((m_jumpSourceItem && !m_jumpSourceItem->consistsOf().empty()) ? m_jumpSourceItem : nullptr);

    const auto *cat = (m_categoryFilter && BrickLink::core()) ? BrickLink::core()->category(m_categoryFilter) : nullptr;
    const QString catName = cat ? cat->name() : QString();
    if (m_jumpSourceItem) {
        m_jumpLabel->setText(catName.isEmpty()
            ? tr("Nearby %1").arg(QString::fromLatin1(m_jumpSourceItem->id()))
            : tr("Nearby %1 · %2").arg(QString::fromLatin1(m_jumpSourceItem->id()), catName));
    } else if (!catName.isEmpty()) {
        m_jumpLabel->setText(tr("Category: %1").arg(catName));
    } else if (invItem) {
        m_jumpLabel->setText(tr("%1 — %2 (%3 parts)")
                                 .arg(QString::fromLatin1(invItem->id()),
                                      invItem->name())
                                 .arg(invItem->consistsOf().size()));
    }
    const bool hasSource = (m_jumpSourceItem != nullptr);
    if (m_jumpAllBtn)
        m_jumpAllBtn->setVisible(hasSource);
    if (m_jumpNearbyBtn)
        m_jumpNearbyBtn->setVisible(hasSource);
    if (m_jumpCatBtn)
        m_jumpCatBtn->setVisible(m_categoryFilter != 0);
    if (m_jumpInsideBtn) {
        m_jumpInsideBtn->setVisible(invItem != nullptr);
        if (invItem)
            m_jumpInsideBtn->setText(tr("Inside %1").arg(QString::fromLatin1(invItem->id())));
    }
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
    emit itemQuickAddRequested(item, m_selectedColor ? m_selectedColor : item->defaultColor());
    return true;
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
    if (m_listView)
        m_listView->setToolTip(m_countLabel->text());
}

void CatalogSidebarWidget::refreshResults()
{
    if (!m_model || !BrickLink::core() || isDatabaseResetting())
        return;
    if (m_exploredItem) {
        refreshSetExplorerEntries();
        return;
    }

    const QString query = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    const auto &allItems = BrickLink::core()->items();

    auto sortSlice = [this](QVector<const BrickLink::Item *> &vec) {
        if (m_sortMode == SortPopular) {
            std::stable_sort(vec.begin(), vec.end(), [](const BrickLink::Item *a, const BrickLink::Item *b) {
                const int sa = setCountForItem(a);
                const int sb = setCountForItem(b);
                if (sa != sb)
                    return sa > sb;
                return a->id() < b->id();
            });
        } else if (m_sortMode == SortPartNo) {
            std::stable_sort(vec.begin(), vec.end(), [](const BrickLink::Item *a, const BrickLink::Item *b) {
                return a->id() < b->id();
            });
        } else {
            std::stable_sort(vec.begin(), vec.end(), [](const BrickLink::Item *a, const BrickLink::Item *b) {
                return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
            });
        }
    };

    QVector<const BrickLink::Item *> matches;

    // Special Jump view: Nearby Part #s (base numeric prefix + mold variants) + Same Category
    if (m_jumpSourceItem && query.isEmpty()) {
        const QByteArray baseNum = baseNumericPartId(m_jumpSourceItem->id());
        QSet<const BrickLink::Item *> relSet;
        for (const auto *rm : m_jumpSourceItem->relationshipMatches()) {
            if (!rm)
                continue;
            for (const auto *it : rm->items()) {
                if (it)
                    relSet.insert(it);
            }
        }

        QVector<const BrickLink::Item *> nearby;
        QVector<const BrickLink::Item *> sameCat;
        for (const auto &it : allItems) {
            if (&it == m_jumpSourceItem)
                continue;
            if (m_typeFilter != 0 && it.itemTypeId() != m_typeFilter)
                continue;
            const bool isNearby = relSet.contains(&it)
                || (!baseNum.isEmpty() && baseNumericPartId(it.id()) == baseNum);
            const bool isSameCat = (m_categoryFilter != 0 && it.category() && it.category()->id() == m_categoryFilter);

            if (isNearby && (m_jumpScope == JumpAllRelated || m_jumpScope == JumpNearbyOnly))
                nearby.append(&it);
            else if (isSameCat && (m_jumpScope == JumpAllRelated || m_jumpScope == JumpCategoryOnly))
                sameCat.append(&it);
        }
        sortSlice(nearby);
        sortSlice(sameCat);

        matches.reserve(1 + nearby.size() + sameCat.size());
        matches.append(m_jumpSourceItem);
        matches.append(nearby);
        matches.append(sameCat);
    } else if (query.isEmpty()) {
        matches.reserve(std::min<int>(int(allItems.size()), 70000));
        for (const auto &it : allItems) {
            if (m_typeFilter != 0 && it.itemTypeId() != m_typeFilter)
                continue;
            if (m_categoryFilter != 0 && (!it.category() || it.category()->id() != m_categoryFilter))
                continue;
            matches.append(&it);
        }
        sortSlice(matches);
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
            if (m_categoryFilter != 0 && (!it.category() || it.category()->id() != m_categoryFilter))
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
        std::stable_sort(scored.begin(), scored.end(), [this](const Ranked &a, const Ranked &b) {
            if (a.rank != b.rank)
                return a.rank < b.rank;
            if (m_sortMode == SortPopular) {
                const int sa = setCountForItem(a.item);
                const int sb = setCountForItem(b.item);
                if (sa != sb)
                    return sa > sb;
            } else if (m_sortMode == SortName) {
                return a.item->name().compare(b.item->name(), Qt::CaseInsensitive) < 0;
            }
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


// ============================================================================
// Set & Minifig Explorer / Interactive Part-Out (v2.9)
// ============================================================================

QVector<CatalogSidebarModel::SetPartEntry> CatalogSidebarWidget::collectInventory(
    const BrickLink::Item *setOrFig, bool includeExtras, bool expandMinifigs)
{
    QVector<CatalogSidebarModel::SetPartEntry> out;
    if (!setOrFig)
        return out;

    // This uses the same rules as a normal part-out: no alternates and no counterparts
    const auto extraParts = includeExtras ? BrickLink::Status::Extra : BrickLink::Status::Exclude;
    auto partOut = [extraParts](const BrickLink::Item *item, const BrickLink::Color *color, int quantity) {
        return BrickLink::IO::fromPartInventory(item, color, quantity, BrickLink::Condition::Used, extraParts);
    };

    auto addEntry = [&out](const BrickLink::Lot *lot, bool isExtra) {
        const auto *item = lot->item();
        const auto *color = lot->color() ? lot->color() : item->defaultColor();
        for (auto &e : out) {
            if (e.item == item && e.color == color && e.isExtra == isExtra) {
                e.quantity += lot->quantity();
                return;
            }
        }
        CatalogSidebarModel::SetPartEntry e;
        e.item = item;
        e.color = color;
        e.quantity = lot->quantity();
        e.isExtra = isExtra;
        e.setCount = setCountForItem(item);
        e.isRare = (e.setCount >= 1 && e.setCount <= 3);
        out.append(e);
    };

    const auto parts = partOut(setOrFig, nullptr, 1);
    for (const auto *lot : parts.lots()) {
        const bool isExtra = (lot->status() == BrickLink::Status::Extra);
        // PartOutTrait::Minifigs would lose figs without an inventory and the status of extra figs
        if (expandMinifigs && lot->itemTypeId() == 'M' && !lot->item()->consistsOf().empty()) {
            const auto figParts = partOut(lot->item(), lot->color(), lot->quantity());
            for (const auto *figLot : figParts.lots())
                addEntry(figLot, isExtra || (figLot->status() == BrickLink::Status::Extra));
        } else {
            addEntry(lot, isExtra);
        }
    }
    return out;
}

void CatalogSidebarWidget::setContextItem(const BrickLink::Item *item)
{
    if (isDatabaseResetting())
        return;
    if (item && !item->consistsOf().empty())
        m_contextInventoryItem = item;
    else
        m_contextInventoryItem = nullptr;
    updateJumpBannerUi();
}

void CatalogSidebarWidget::openSetExplorer(const BrickLink::Item *setOrFig)
{
    if (!setOrFig || isDatabaseResetting() || setOrFig->consistsOf().empty())
        return;
    m_exploredItem = setOrFig;
    m_contextInventoryItem = setOrFig;
    m_setFilter = SetFilterAll;
    if (m_setFilterGroup) {
        if (auto *b = m_setFilterGroup->button(int(SetFilterAll)))
            b->setChecked(true);
    }
    setSelectMode(false);
    updateJumpBannerUi();
    updateSetExplorerUi();
    refreshSetExplorerEntries();
    emit exploredItemChanged(m_exploredItem);
}

void CatalogSidebarWidget::exitSetExplorer()
{
    if (!m_exploredItem)
        return;
    m_exploredItem = nullptr;
    setSelectMode(false);
    updateSetExplorerUi();
    updateJumpBannerUi();
    refreshResults();
    emit exploredItemChanged(nullptr);
}

void CatalogSidebarWidget::setSetFilter(SetFilter filter)
{
    if (m_setFilter == filter)
        return;
    m_setFilter = filter;
    if (m_setFilterGroup) {
        if (auto *b = m_setFilterGroup->button(int(filter)))
            b->setChecked(true);
    }
    refreshSetExplorerEntries();
}

void CatalogSidebarWidget::setSetSort(SetSort sort)
{
    if (m_setSort == sort)
        return;
    m_setSort = sort;
    if (m_setSortCombo) {
        const int idx = m_setSortCombo->findData(int(sort));
        if (idx >= 0) {
            const QSignalBlocker b(m_setSortCombo);
            m_setSortCombo->setCurrentIndex(idx);
        }
    }
    refreshSetExplorerEntries();
}

void CatalogSidebarWidget::setSelectMode(bool on)
{
    m_selectMode = on;
    if (m_setSelectBtn) {
        const QSignalBlocker b(m_setSelectBtn);
        m_setSelectBtn->setChecked(on);
    }
    if (!on && m_model)
        m_model->clearChecked();
    if (m_listView)
        m_listView->setSelectMode(on);
    if (m_setAddSelectedBtn)
        m_setAddSelectedBtn->setVisible(m_exploredItem != nullptr && m_model && m_model->checkedCount() > 0);
}

void CatalogSidebarWidget::setPartOutIncludeExtras(bool on)
{
    if (m_partOutExtrasChk)
        m_partOutExtrasChk->setChecked(on);
}

bool CatalogSidebarWidget::partOutIncludeExtras() const
{
    return m_partOutExtrasChk ? m_partOutExtrasChk->isChecked() : true;
}

void CatalogSidebarWidget::setPartOutExpandFigs(bool on)
{
    if (m_partOutFigsChk)
        m_partOutFigsChk->setChecked(on);
}

bool CatalogSidebarWidget::partOutExpandFigs() const
{
    return m_partOutFigsChk ? m_partOutFigsChk->isChecked() : false;
}

void CatalogSidebarWidget::setPartOutReplaceSet(bool on)
{
    if (m_partOutReplaceChk)
        m_partOutReplaceChk->setChecked(on);
}

bool CatalogSidebarWidget::partOutReplaceSet() const
{
    return m_partOutReplaceChk ? m_partOutReplaceChk->isChecked() : false;
}

void CatalogSidebarWidget::triggerPartOutSet()
{
    if (!m_exploredItem)
        return;
    const auto entries = collectInventory(m_exploredItem, partOutIncludeExtras(), partOutExpandFigs());
    if (entries.isEmpty())
        return;
    emit addInventoryEntriesRequested(entries, partOutReplaceSet(), m_exploredItem);
}

void CatalogSidebarWidget::triggerAddSelected()
{
    if (!m_exploredItem || !m_model)
        return;
    const auto entries = m_model->checkedEntries();
    if (entries.isEmpty())
        return;
    emit addInventoryEntriesRequested(entries, false, m_exploredItem);
    m_model->clearChecked();
}

void CatalogSidebarWidget::updateSetExplorerUi()
{
    if (!m_setExplorerBar)
        return;
    const bool active = (m_exploredItem != nullptr);
    m_setExplorerBar->setVisible(active);
    if (!active)
        return;
    const bool isFig = (m_exploredItem->itemTypeId() == 'M');
    if (m_setTitleLabel) {
        m_setTitleLabel->setText(tr("Inside %1 — %2")
                                     .arg(QString::fromLatin1(m_exploredItem->id()), m_exploredItem->name()));
    }
    if (m_setPartOutBtn)
        m_setPartOutBtn->setText(isFig ? tr("Part Out Fig") : tr("Part Out Set"));
    if (m_partOutFigsChk)
        m_partOutFigsChk->setVisible(!isFig);
    if (m_partOutReplaceChk)
        m_partOutReplaceChk->setText(isFig ? tr("Replace Fig") : tr("Replace Set"));
}

void CatalogSidebarWidget::refreshSetExplorerEntries()
{
    if (!m_exploredItem || !m_model)
        return;
    const QString query = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();
    auto all = collectInventory(m_exploredItem, true, false);
    QVector<CatalogSidebarModel::SetPartEntry> filtered;
    filtered.reserve(all.size());
    for (const auto &e : std::as_const(all)) {
        if (!e.item)
            continue;
        switch (m_setFilter) {
        case SetFilterAll:
            break;
        case SetFilterParts:
            if (e.item->itemTypeId() != 'P')
                continue;
            break;
        case SetFilterMinifigs:
            if (e.item->itemTypeId() != 'M')
                continue;
            break;
        case SetFilterRare:
            if (!e.isRare)
                continue;
            break;
        case SetFilterExtras:
            if (!e.isExtra)
                continue;
            break;
        }
        if (!query.isEmpty()) {
            const QString id = QString::fromLatin1(e.item->id()).toLower();
            const QString nm = e.item->name().toLower();
            const QString cn = e.color ? e.color->name().toLower() : QString();
            if (!id.contains(query) && !nm.contains(query) && !cn.contains(query))
                continue;
        }
        filtered.append(e);
    }

    std::stable_sort(filtered.begin(), filtered.end(), [this](const CatalogSidebarModel::SetPartEntry &a,
                                                              const CatalogSidebarModel::SetPartEntry &b) {
        switch (m_setSort) {
        case SetSortRarity: {
            const int sa = a.setCount > 0 ? a.setCount : 999999;
            const int sb = b.setCount > 0 ? b.setCount : 999999;
            if (sa != sb)
                return sa < sb;
            return a.item->id() < b.item->id();
        }
        case SetSortQtyDesc:
            if (a.quantity != b.quantity)
                return a.quantity > b.quantity;
            return a.item->id() < b.item->id();
        case SetSortColor: {
            const QString ca = a.color ? a.color->name() : QString();
            const QString cb = b.color ? b.color->name() : QString();
            if (ca != cb)
                return ca < cb;
            return a.item->id() < b.item->id();
        }
        case SetSortPartNo:
            return a.item->id() < b.item->id();
        }
        return false;
    });

    m_model->setInventoryEntries(std::move(filtered));
    updateCountLabel();
}
