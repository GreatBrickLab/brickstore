// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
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
#include "bricklink/itemtype.h"
#include "bricklink/picture.h"
#include "bricklink/relationship.h"
#include "common/config.h"
#include "catalogsidebarwidget.h"

namespace {

static constexpr int kPhotoSteps[4] = { 40, 64, 96, 128 };

int photoSizeToStep(int px)
{
    int best = 1;
    int bestDist = std::abs(px - kPhotoSteps[1]);
    for (int i = 0; i < 4; ++i) {
        const int d = std::abs(px - kPhotoSteps[i]);
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return best;
}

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
    m_allMatches = std::move(matches);
    m_visibleCount = std::min<int>(int(m_allMatches.size()), kPageSize);
    endResetModel();
    emit visibleCountChanged();
}

const BrickLink::Item *CatalogSidebarModel::itemAt(int row) const
{
    if (row < 0 || row >= m_visibleCount || row >= m_allMatches.size())
        return nullptr;
    return m_allMatches.at(row);
}

int CatalogSidebarModel::rowForItem(const BrickLink::Item *item) const
{
    if (!item)
        return -1;
    for (int i = 0; i < m_allMatches.size(); ++i) {
        if (m_allMatches.at(i) == item)
            return i;
    }
    return -1;
}

void CatalogSidebarModel::ensureRowVisible(int row)
{
    if (row < 0 || row >= m_allMatches.size() || row < m_visibleCount)
        return;
    const int nextCount = std::min<int>(int(m_allMatches.size()), std::max(row + 1, m_visibleCount + kPageSize));
    beginInsertRows(QModelIndex(), m_visibleCount, nextCount - 1);
    m_visibleCount = nextCount;
    endInsertRows();
    emit visibleCountChanged();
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
        return CatalogSidebarWidget::setCountForItem(item);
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

int CatalogSidebarDelegate::cardHeight() const
{
    if (m_gridMode) {
        if (m_photoOnly)
            return m_photoSize + 24;
        return m_photoSize + 68;
    }
    return std::max(44, std::min(96, m_photoSize + 10));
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

    const bool selected = (option.state & QStyle::State_Selected);
    const bool highlighted = (m_highlightedItem == item);
    const bool hovered = (m_hoveredIndex == index) || (option.state & QStyle::State_MouseOver);
    const bool plusHovered = (m_hoveredIndex == index) && m_hoverOnPlus;

    const QColor cardBg = m_darkMode
        ? (highlighted ? QColor(u"#2d2514"_qs) : (selected ? QColor(u"#18303b"_qs) : (hovered ? QColor(u"#262d36"_qs) : QColor(u"#1c2128"_qs))))
        : (highlighted ? QColor(u"#fef3c7"_qs) : (selected ? QColor(u"#e0f2fe"_qs) : (hovered ? QColor(u"#f1f5f9"_qs) : QColor(u"#ffffff"_qs))));
    const QColor border = (selected || highlighted)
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
        const BrickLink::Color *c = m_colorOverride ? m_colorOverride : item->defaultColor();
        if (auto pic = BrickLink::core()->pictureCache()->picture(item, c, true);
            pic && pic->isValid() && !pic->image().isNull()) {
            thumb = pic->image();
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

const BrickLink::Color *CatalogSidebarListView::effectiveColor(const BrickLink::Item *item) const
{
    if (m_colorOverride)
        return m_colorOverride;
    return item ? item->defaultColor() : nullptr;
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
                CockpitItemDrag::startDrag(this, item, effectiveColor(item));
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
                emit quickAddRequested(item, effectiveColor(item));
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
            emit quickAddRequested(item, effectiveColor(item));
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
    setMinimumWidth(210);

    // Load persisted v2.7 view options
    m_photoSize = std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoSize"_qs, 64).toInt(), 40, 128);
    m_photoOnly = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoOnly"_qs, false).toBool();
    m_sortMode = static_cast<SortMode>(std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/SortMode"_qs, int(SortPopular)).toInt(), 0, 2));
    m_scanMode = static_cast<ScanMode>(std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/ScanMode"_qs, int(ScanRecentStrip)).toInt(), 0, 2));
    m_colorSyncEnabled = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/ColorSync"_qs, true).toBool();
    const bool initGrid = Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/GridMode"_qs, true).toBool();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 6);
    root->setSpacing(5);

    // 1. Sticky compact search box with crisp clear '×' button (debounced 120 ms)
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"CockpitCatalogSearch"_qs);
    m_searchEdit->setPlaceholderText(tr("Search catalog (part #, name)…"));
    m_searchEdit->setClearButtonEnabled(true);
    root->addWidget(m_searchEdit);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(120);
    connect(m_searchEdit, &QLineEdit::textChanged, m_searchTimer, qOverload<>(&QTimer::start));
    connect(m_searchTimer, &QTimer::timeout, this, &CatalogSidebarWidget::refreshResults);

    // 2. Type pills (Parts, Minifigs, Sets, All) — NO overwhelming Categories dropdown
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
        refreshResults();
    });

    // 3. Compact View Options bar: Sort | Photo Size Slider | Photo-Only | Grid/List
    auto *optsRow = new QHBoxLayout();
    optsRow->setContentsMargins(0, 0, 0, 0);
    optsRow->setSpacing(4);

    m_sortCombo = new QComboBox(this);
    m_sortCombo->setObjectName(u"CatalogSortCombo"_qs);
    m_sortCombo->addItem(tr("Popular"), int(SortPopular));
    m_sortCombo->addItem(tr("Part #"),  int(SortPartNo));
    m_sortCombo->addItem(tr("Name"),    int(SortName));
    m_sortCombo->setCurrentIndex(int(m_sortMode));
    m_sortCombo->setToolTip(tr("Sort catalog by popularity (set count), Part #, or Name"));
    connect(m_sortCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            setSortMode(static_cast<SortMode>(m_sortCombo->itemData(idx).toInt()));
    });
    optsRow->addWidget(m_sortCombo, 0);

    m_photoSizeSlider = new QSlider(Qt::Horizontal, this);
    m_photoSizeSlider->setObjectName(u"CatalogPhotoSizeSlider"_qs);
    m_photoSizeSlider->setRange(0, 3);
    m_photoSizeSlider->setSingleStep(1);
    m_photoSizeSlider->setPageStep(1);
    m_photoSizeSlider->setTickPosition(QSlider::NoTicks);
    m_photoSizeSlider->setFixedWidth(56);
    m_photoSizeSlider->setValue(photoSizeToStep(m_photoSize));
    m_photoSizeSlider->setToolTip(tr("Thumbnail size (Small / Medium / Large / XL)"));
    connect(m_photoSizeSlider, &QSlider::valueChanged, this, [this](int step) {
        setPhotoSize(kPhotoSteps[std::clamp(step, 0, 3)]);
    });
    optsRow->addWidget(m_photoSizeSlider, 0);

    m_photoOnlyBtn = new QToolButton(this);
    m_photoOnlyBtn->setObjectName(u"CatalogPhotoOnlyBtn"_qs);
    m_photoOnlyBtn->setCheckable(true);
    m_photoOnlyBtn->setChecked(m_photoOnly);
    m_photoOnlyBtn->setText(tr("Photo"));
    m_photoOnlyBtn->setToolTip(tr("Photo-only cards (hide text; hover shows full details)"));
    m_photoOnlyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_photoOnlyBtn, &QToolButton::toggled, this, &CatalogSidebarWidget::setPhotoOnly);
    optsRow->addWidget(m_photoOnlyBtn, 0);

    m_viewModeBtn = new QToolButton(this);
    m_viewModeBtn->setObjectName(u"CatalogViewModeBtn"_qs);
    m_viewModeBtn->setCursor(Qt::PointingHandCursor);
    m_viewModeBtn->setToolTip(tr("Switch between auto-fit Grid and compact List view"));
    connect(m_viewModeBtn, &QToolButton::clicked, this, [this]() {
        setGridMode(!isGridMode());
    });
    optsRow->addWidget(m_viewModeBtn, 0);
    optsRow->addStretch(1);
    root->addLayout(optsRow);

    // 4. Quick Color pill bar + Sync with Smart Colors
    m_colorBar = new QFrame(this);
    m_colorBar->setObjectName(u"CatalogQuickColorBar"_qs);
    auto *colorLay = new QHBoxLayout(m_colorBar);
    colorLay->setContentsMargins(4, 3, 4, 3);
    colorLay->setSpacing(3);

    m_activeColorBtn = new QToolButton(m_colorBar);
    m_activeColorBtn->setObjectName(u"CatalogActiveColorBtn"_qs);
    m_activeColorBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_activeColorBtn->setCursor(Qt::PointingHandCursor);
    m_activeColorBtn->setToolTip(tr("Pick any BrickLink color for Catalog thumbnails & quick-add"));
    connect(m_activeColorBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::openMoreColorsMenu);
    colorLay->addWidget(m_activeColorBtn);

    static constexpr uint kCommonColorIds[] = { 11, 1, 86, 85, 5, 7, 3, 88 };
    for (uint cid : kCommonColorIds) {
        const auto *col = BrickLink::core() ? BrickLink::core()->color(cid) : nullptr;
        if (!col)
            continue;
        auto *sw = new QToolButton(m_colorBar);
        sw->setObjectName(u"CatalogSwatch_%1"_qs.arg(cid));
        sw->setProperty("colorId", cid);
        sw->setFixedSize(16, 16);
        sw->setIconSize(QSize(14, 14));
        sw->setIcon(makeColorSwatchIcon(col->color(), 14));
        sw->setToolTip(col->name());
        sw->setCursor(Qt::PointingHandCursor);
        sw->setAutoRaise(true);
        connect(sw, &QToolButton::clicked, this, [this, col]() { setSelectedColor(col, false); });
        m_swatchButtons.append(sw);
        colorLay->addWidget(sw);
    }

    colorLay->addStretch(1);

    m_colorAnyBtn = new QToolButton(m_colorBar);
    m_colorAnyBtn->setObjectName(u"CatalogColorAnyBtn"_qs);
    m_colorAnyBtn->setText(tr("Any"));
    m_colorAnyBtn->setToolTip(tr("Reset Catalog color to default"));
    m_colorAnyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_colorAnyBtn, &QToolButton::clicked, this, [this]() { setSelectedColor(nullptr, false); });
    colorLay->addWidget(m_colorAnyBtn);

    m_colorSyncBtn = new QToolButton(m_colorBar);
    m_colorSyncBtn->setObjectName(u"CatalogColorSyncBtn"_qs);
    m_colorSyncBtn->setCheckable(true);
    m_colorSyncBtn->setChecked(m_colorSyncEnabled);
    m_colorSyncBtn->setText(u"⇄"_qs);
    m_colorSyncBtn->setToolTip(tr("Sync Catalog Quick Color with Smart Colors panel"));
    m_colorSyncBtn->setCursor(Qt::PointingHandCursor);
    connect(m_colorSyncBtn, &QToolButton::toggled, this, &CatalogSidebarWidget::setColorSyncEnabled);
    colorLay->addWidget(m_colorSyncBtn);

    root->addWidget(m_colorBar);
    rebuildQuickColorBar();

    // 5. On Scan mode selector
    auto *scanRow = new QHBoxLayout();
    scanRow->setContentsMargins(0, 0, 0, 0);
    scanRow->setSpacing(4);
    auto *scanLbl = new QLabel(tr("On Scan:"), this);
    scanLbl->setObjectName(u"CatalogScanLabel"_qs);
    scanRow->addWidget(scanLbl);

    m_scanModeCombo = new QComboBox(this);
    m_scanModeCombo->setObjectName(u"CatalogScanModeCombo"_qs);
    m_scanModeCombo->addItem(tr("Recent Scans + See Nearby"), int(ScanRecentStrip));
    m_scanModeCombo->addItem(tr("Auto-jump to Category"),     int(ScanAutoJump));
    m_scanModeCombo->addItem(tr("Pinned Top Card"),           int(ScanPinnedCard));
    m_scanModeCombo->setCurrentIndex(int(m_scanMode));
    m_scanModeCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_scanModeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            setScanMode(static_cast<ScanMode>(m_scanModeCombo->itemData(idx).toInt()));
    });
    scanRow->addWidget(m_scanModeCombo, 1);
    root->addLayout(scanRow);

    // 5a. Recent Scans horizontal strip + 1-click See Nearby
    m_recentScansBar = new QFrame(this);
    m_recentScansBar->setObjectName(u"CatalogRecentScansBar"_qs);
    auto *rsOuter = new QHBoxLayout(m_recentScansBar);
    rsOuter->setContentsMargins(4, 3, 4, 3);
    rsOuter->setSpacing(4);
    m_recentScansLayout = new QHBoxLayout();
    m_recentScansLayout->setContentsMargins(0, 0, 0, 0);
    m_recentScansLayout->setSpacing(3);
    rsOuter->addLayout(m_recentScansLayout, 1);
    m_seeNearbyBtn = new QToolButton(m_recentScansBar);
    m_seeNearbyBtn->setObjectName(u"CatalogSeeNearbyBtn"_qs);
    m_seeNearbyBtn->setText(tr("See Nearby"));
    m_seeNearbyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_seeNearbyBtn, &QToolButton::clicked, this, [this]() {
        if (!m_recentScans.isEmpty())
            jumpToItem(m_recentScans.constFirst().item);
    });
    rsOuter->addWidget(m_seeNearbyBtn, 0);
    m_recentScansBar->setVisible(false);
    root->addWidget(m_recentScansBar);

    // 5b. Pinned Top Card (does not scroll catalog)
    m_pinnedScanCard = new QFrame(this);
    m_pinnedScanCard->setObjectName(u"CatalogPinnedScanCard"_qs);
    m_pinnedScanCard->setCursor(Qt::OpenHandCursor);
    m_pinnedScanCard->installEventFilter(this);
    auto *pinLay = new QHBoxLayout(m_pinnedScanCard);
    pinLay->setContentsMargins(6, 4, 6, 4);
    pinLay->setSpacing(6);
    m_pinnedThumb = new QLabel(m_pinnedScanCard);
    m_pinnedThumb->setFixedSize(34, 34);
    m_pinnedThumb->setAlignment(Qt::AlignCenter);
    pinLay->addWidget(m_pinnedThumb);
    m_pinnedText = new QLabel(m_pinnedScanCard);
    m_pinnedText->setWordWrap(true);
    pinLay->addWidget(m_pinnedText, 1);
    m_pinnedNearbyBtn = new QToolButton(m_pinnedScanCard);
    m_pinnedNearbyBtn->setObjectName(u"CatalogPinnedNearbyBtn"_qs);
    m_pinnedNearbyBtn->setText(tr("Nearby"));
    m_pinnedNearbyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_pinnedNearbyBtn, &QToolButton::clicked, this, [this]() {
        if (!m_recentScans.isEmpty())
            jumpToItem(m_recentScans.constFirst().item);
    });
    pinLay->addWidget(m_pinnedNearbyBtn);
    m_pinnedAddBtn = new QToolButton(m_pinnedScanCard);
    m_pinnedAddBtn->setObjectName(u"CatalogPinnedAddBtn"_qs);
    m_pinnedAddBtn->setText(u"+"_qs);
    m_pinnedAddBtn->setCursor(Qt::PointingHandCursor);
    connect(m_pinnedAddBtn, &QToolButton::clicked, this, [this]() {
        if (!m_recentScans.isEmpty()) {
            const auto &e = m_recentScans.constFirst();
            emit itemQuickAddRequested(e.item, m_selectedColor ? m_selectedColor : (e.color ? e.color : e.item->defaultColor()));
        }
    });
    pinLay->addWidget(m_pinnedAddBtn);
    m_pinnedScanCard->setVisible(false);
    root->addWidget(m_pinnedScanCard);

    // 6. Active Jump filter banner (Category + Part-# neighbors) with '×' clear button
    m_jumpBanner = new QFrame(this);
    m_jumpBanner->setObjectName(u"CatalogJumpBanner"_qs);
    auto *jbVert = new QVBoxLayout(m_jumpBanner);
    jbVert->setContentsMargins(6, 4, 6, 4);
    jbVert->setSpacing(4);
    auto *jbTop = new QHBoxLayout();
    jbTop->setContentsMargins(0, 0, 0, 0);
    jbTop->setSpacing(4);
    m_jumpLabel = new QLabel(m_jumpBanner);
    m_jumpLabel->setObjectName(u"CatalogJumpLabel"_qs);
    m_jumpLabel->setWordWrap(true);
    jbTop->addWidget(m_jumpLabel, 1);
    m_jumpClearBtn = new QToolButton(m_jumpBanner);
    m_jumpClearBtn->setObjectName(u"CatalogJumpClearBtn"_qs);
    m_jumpClearBtn->setText(u"×"_qs);
    m_jumpClearBtn->setToolTip(tr("Clear Category & Nearby filter"));
    m_jumpClearBtn->setCursor(Qt::PointingHandCursor);
    connect(m_jumpClearBtn, &QToolButton::clicked, this, &CatalogSidebarWidget::clearJumpFilter);
    jbTop->addWidget(m_jumpClearBtn, 0);
    jbVert->addLayout(jbTop);

    auto *jbScope = new QHBoxLayout();
    jbScope->setContentsMargins(0, 0, 0, 0);
    jbScope->setSpacing(3);
    m_jumpScopeGroup = new QButtonGroup(this);
    m_jumpScopeGroup->setExclusive(true);
    auto makeScope = [&](const QString &lbl, const QString &obj, JumpScope sc) {
        auto *b = new QToolButton(m_jumpBanner);
        b->setObjectName(obj);
        b->setProperty("catalogPill", true);
        b->setText(lbl);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        m_jumpScopeGroup->addButton(b, int(sc));
        jbScope->addWidget(b);
        return b;
    };
    m_jumpAllBtn    = makeScope(tr("All Related"), u"CatalogJumpAll"_qs,      JumpAllRelated);
    m_jumpNearbyBtn = makeScope(tr("Nearby #"),    u"CatalogJumpNearby"_qs,   JumpNearbyOnly);
    m_jumpCatBtn    = makeScope(tr("Category"),    u"CatalogJumpCategory"_qs, JumpCategoryOnly);
    m_jumpAllBtn->setChecked(true);
    jbScope->addStretch(1);
    jbVert->addLayout(jbScope);
    connect(m_jumpScopeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setJumpScope(static_cast<JumpScope>(id));
    });
    m_jumpBanner->setVisible(false);
    root->addWidget(m_jumpBanner);

    // 7. Discovery hint + result count
    m_hintLabel = new QLabel(tr("⋮⋮ Drag any part into your list or onto a drawer, or click +"), this);
    m_hintLabel->setObjectName(u"CatalogHintLabel"_qs);
    m_hintLabel->setWordWrap(true);
    root->addWidget(m_hintLabel);

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName(u"CatalogCountLabel"_qs);
    root->addWidget(m_countLabel);

    // 8. Fast virtualized visual card grid / list
    m_model = new CatalogSidebarModel(this);
    m_delegate = new CatalogSidebarDelegate(this);
    m_delegate->setPhotoSize(m_photoSize);
    m_delegate->setPhotoOnly(m_photoOnly);
    m_listView = new CatalogSidebarListView(m_model, m_delegate, this);
    root->addWidget(m_listView, 1);

    connect(m_model, &CatalogSidebarModel::visibleCountChanged,
            this, &CatalogSidebarWidget::updateCountLabel);
    connect(m_listView, &CatalogSidebarListView::quickAddRequested,
            this, &CatalogSidebarWidget::itemQuickAddRequested);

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

    setGridMode(initGrid);
    applyTheme();
    refreshResults();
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
    px = std::clamp(px, 40, 128);
    m_photoSize = px;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/Catalog/PhotoSize"_qs, px);
    if (m_photoSizeSlider) {
        const QSignalBlocker b(m_photoSizeSlider);
        m_photoSizeSlider->setValue(photoSizeToStep(px));
    }
    if (m_delegate)
        m_delegate->setPhotoSize(px);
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
    if (!item)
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
        connect(chip, &QToolButton::clicked, this, [this, item = e.item]() { jumpToItem(item); });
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
    if (m_selectedColor == color)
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
        auto *a = menu.addAction(makeColorSwatchIcon(c->color(), 14), c->name());
        connect(a, &QAction::triggered, this, [this, c]() { setSelectedColor(c, false); });
    }
    menu.exec(m_activeColorBtn->mapToGlobal(QPoint(0, m_activeColorBtn->height())));
}

void CatalogSidebarWidget::jumpToItem(const BrickLink::Item *item)
{
    if (!item)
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
    const bool active = isJumpFilterActive();
    m_jumpBanner->setVisible(active);
    if (!active)
        return;

    const auto *cat = (m_categoryFilter && BrickLink::core()) ? BrickLink::core()->category(m_categoryFilter) : nullptr;
    const QString catName = cat ? cat->name() : QString();
    if (m_jumpSourceItem) {
        m_jumpLabel->setText(catName.isEmpty()
            ? tr("Nearby %1").arg(QString::fromLatin1(m_jumpSourceItem->id()))
            : tr("Nearby %1 · %2").arg(QString::fromLatin1(m_jumpSourceItem->id()), catName));
    } else {
        m_jumpLabel->setText(tr("Category: %1").arg(catName));
    }
    const bool hasSource = (m_jumpSourceItem != nullptr);
    if (m_jumpAllBtn)
        m_jumpAllBtn->setVisible(hasSource);
    if (m_jumpNearbyBtn)
        m_jumpNearbyBtn->setVisible(hasSource);
    if (m_jumpCatBtn)
        m_jumpCatBtn->setVisible(m_categoryFilter != 0);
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
}

void CatalogSidebarWidget::refreshResults()
{
    if (!m_model || !BrickLink::core())
        return;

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
