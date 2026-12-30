#include "utility/addperf.h"
#include <QPersistentModelIndex>
#include "lotdialogfollower.h"
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QToolButton>
#include <QCursor>
#include <QMenu>
#include <QPainter>
#include <QLineEdit>
#include <QWheelEvent>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextLayout>
#include <QToolTip>
#include <QIcon>
#include <QTableView>
#include <QHeaderView>
#include <QItemDelegate>
#include <QStyleOptionFrame>
#include <QStyle>
#include <QApplication>
#include <QScrollBar>
#include <QtMath>
#include <QScopeGuard>
#include <QMetaProperty>
#include <QPixmapCache>
#include <QDebug>

#include "bricklink/core.h"
#include "bricklink/delegate.h"
#include "common/actionmanager.h"
#include "common/config.h"
#include "common/currency.h"
#include "common/documentmodel.h"
#include "common/eventfilter.h"
#include "utility/utility.h"
#include "documentdelegate.h"
#include "picturewidget.h"
#include "view.h"
#include "selectitemdialog.h"
#include "selectcolordialog.h"
#include "smartvalidator.h"


QCache<DocumentDelegate::TextLayoutCacheKey, QTextLayout> DocumentDelegate::s_textLayoutCache(5000);
bool DocumentDelegate::s_textLayoutCacheClearConnected = false;

static const quint64 differenceWarningMask = 0ULL
        | (1ULL << DocumentModel::PartNo)
        | (1ULL << DocumentModel::Color)
        | (1ULL << DocumentModel::Reserved);

static int columnSpacingInPixel()
{
    return 2 << Config::inst()->columnSpacing(); // 0,1,2 -> 2,4,8
}


DocumentDelegate::DocumentDelegate(QTableView *table)
    : QItemDelegate(table)
    , m_table(table)
{
    m_table->viewport()->setAttribute(Qt::WA_Hover);

    // we can't use eventFilter() in anything derived from QAbstractItemDelegate:
    // the eventFilter() function there will filter ANY event, because it thinks
    // everything is an editor widget.
    new EventFilter(table, { QEvent::LanguageChange }, [this](QObject *, QEvent *) {
        languageChange();
        return EventFilter::ContinueEventProcessing;
    });

    // we need to clear when the DB updates, because we cache item names from DB alloc pool
    if (!s_textLayoutCacheClearConnected) {
        s_textLayoutCacheClearConnected = true;

        connect(BrickLink::core()->database(), &BrickLink::Database::databaseReset,
                qApp, []() { s_textLayoutCache.clear(); });
    }
}

QRect DocumentDelegate::seeSimilarButtonRect(const QRect &cellRect, bool hasMinifigToggle) const
{
    const int sz = std::min(22, std::max(16, cellRect.height() - 6));
    const int rightOffset = hasMinifigToggle ? 40 : 6;
    return QRect(cellRect.right() - rightOffset - sz,
                 cellRect.center().y() - sz / 2, sz, sz);
}

int DocumentDelegate::defaultItemHeight(const QWidget *w)
{
    QSize picsize = BrickLink::core()->standardPictureSize()
            * double(Config::inst()->rowHeightPercent()) / 100.;

    QFontMetrics fm(w ? w->font() : QApplication::font("QTableView"));

    return std::max(2 + fm.height(), picsize.height() + 1 /* the grid lines */);
}

QSize DocumentDelegate::sizeHint(const QStyleOptionViewItem &option1, const QModelIndex &idx) const
{
    if (!idx.isValid())
        return {};

    int w = -1;
    const int columnSpacing = columnSpacingInPixel();

    if (idx.column() == DocumentModel::Picture) {
        w = 4 + (BrickLink::core()->standardPictureSize()
                 * double(Config::inst()->rowHeightPercent()) / 100.0).width();
    } else {
        w = QItemDelegate::sizeHint(option1, idx).width();

        const int qtTextMargin = QApplication::style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr) + 1;
        w -= 2 * qtTextMargin;
        w += 2 * columnSpacing;
    }

    static const QVector<int> twoLiners = {
        DocumentModel::Description,
        DocumentModel::Remarks,
        DocumentModel::Comments,
        DocumentModel::AlternateIds,
    };

    if (twoLiners.contains(idx.column())
            && (w > (idx.model()->headerData(idx.column(), Qt::Horizontal, DocumentModel::HeaderDefaultWidthRole).toInt()
                     * option1.fontMetrics.averageCharWidth()))) {
        w = int(w / 1.9);  // we can wrap to two lines (plus 10% safety margin)
    }

    if (idx.column() == DocumentModel::Color)
        w += (option1.decorationSize.width() + columnSpacing);

    QStyleOptionViewItem option(option1);

    return { w + 1 /* the grid lines*/, defaultItemHeight(option.widget) };
}

inline size_t qHash(const DocumentDelegate::TextLayoutCacheKey &key, size_t seed)
{
    size_t sizeHash = qHash((key.size.width() << 16) ^ key.size.height(), seed);
    return qHash(key.text) ^ sizeHash ^ key.fontSize ^ seed;
}

void DocumentDelegate::paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &idx) const
{
    ADD_PERF("view_paint");
    if (!idx.isValid())
        return;

    const auto *lot = idx.data(DocumentModel::LotPointerRole).value<const Lot *>();
    const auto *base = idx.data(DocumentModel::BaseLotPointerRole).value<const Lot *>();
    const auto errorFlags = idx.data(DocumentModel::ErrorFlagsRole).toULongLong();
    const auto differenceFlags = idx.data(DocumentModel::DifferenceFlagsRole).toULongLong();
    const auto nullValue = idx.model()->headerData(idx.column(), Qt::Horizontal, DocumentModel::HeaderNullValueRole);

    QString str = idx.data(Qt::DisplayRole).toString();
    if (nullValue.isValid() && (idx.data(Qt::EditRole) == nullValue))
        str = u"-"_qs;

    p->save();
    auto restorePainter = qScopeGuard([p] { p->restore(); });

    Qt::Alignment align = (Qt::Alignment(idx.data(Qt::TextAlignmentRole).toInt()) & ~Qt::AlignVertical_Mask) | Qt::AlignVCenter;

    bool isPrinting = (p->device()->devType() == QInternal::Printer);

    bool selected = (option.state & QStyle::State_Selected);
    bool active = (option.state & QStyle::State_Active);
    bool disabled = !(option.state & QStyle::State_Enabled);
    bool focus = (option.state & QStyle::State_HasFocus);
    bool nocolor = !lot->color();
    bool noitem = !lot->item();

    const QFontMetrics &fm = option.fontMetrics;
    QPalette::ColorGroup cg = disabled ? QPalette::Disabled : (active ? QPalette::Active : QPalette::Inactive);
    QColor normalbg = Utility::premultiplyAlpha(option.palette.color(cg, (option.features & QStyleOptionViewItem::Alternate) ? QPalette::AlternateBase : QPalette::Base));
    const bool cockpitMode = option.widget && option.widget->property("cockpitMode").toBool();
    const bool cockpitExcluded = cockpitMode && (lot->status() == BrickLink::Status::Exclude);

    QColor bg = normalbg;
    QColor fg = option.palette.color(cg, QPalette::Text);
    if (cockpitExcluded) {
        const bool darkBg = normalbg.lightness() < 128;
        const QColor wash = darkBg ? QColor(u"#5a1f24"_qs) : QColor(u"#f6c9cc"_qs);
        bg = wash;
        fg = darkBg ? QColor(u"#c9a3a6"_qs) : QColor(u"#7a3b40"_qs);
    }

    if (selected && cockpitExcluded) {
        // Keep the excluded wash visible under selection: blend highlight into the crimson wash.
        const QColor hi = Utility::premultiplyAlpha(option.palette.color(QPalette::Active, QPalette::Highlight));
        bg = Utility::gradientColor(bg, hi, 0.35f);
    } else if (selected) {
        bg = Utility::premultiplyAlpha(option.palette.color(QPalette::Active, QPalette::Highlight));
        fg = Utility::premultiplyAlpha(option.palette.color(QPalette::Active, QPalette::HighlightedText));
        if (!focus && !m_read_only)
            bg.setAlphaF(0.65f);
        if (!active || disabled)
            bg = QColor::fromHslF(bg.hslHueF(), bg.hslSaturationF() / 4, bg.lightnessF(), bg.alphaF());
    }

    int x = option.rect.x(), y = option.rect.y();
    int w = option.rect.width();
    int h = option.rect.height();
    int margin = columnSpacingInPixel();

    struct Tag {
        QColor foreground { Qt::transparent };
        QColor background { Qt::transparent };
        QString text;
        QPixmap icon;
        bool bold = false;
    } tag;

    if (differenceFlags & (1ULL << idx.column())) {
        bool warn = (differenceFlags & differenceWarningMask & (1ULL << idx.column()));
        int s = option.fontMetrics.height() / 10 * 8;
        QString key = u"dd_ti_"_qs + (warn ? u"!"_qs : u""_qs) + QString::number(s);
        QPixmap pix;

        if (!QPixmapCache::find(key, &pix)) {
            QIcon icon = warn ? QIcon::fromTheme(u"vcs-locally-modified-unstaged-small"_qs)
                              : QIcon::fromTheme(u"vcs-locally-modified-small"_qs);
            pix = QPixmap(icon.pixmap(s, QIcon::Normal, QIcon::On));
            QPixmapCache::insert(key, pix);
        }
        tag.icon = pix;
    }

    QImage image;
    int checkmark = 0;
    bool selectionFrame = false;
    QColor selectionFrameFill = Qt::white;

    if (!selected) {
        switch (idx.column()) {
        case DocumentModel::ItemType:
            if (lot->itemType())
                bg = Utility::shadeColor(lot->itemTypeId(), 0.1f);
            break;

        case DocumentModel::Category:
            if (lot->category())
                bg = Utility::shadeColor(int(lot->categoryId()), 0.2f);
            break;

        case DocumentModel::Quantity:
            if (lot->quantity() <= 0)
                bg = (lot->quantity() == 0) ? QColor::fromRgbF(1, 1, 0, 0.4f)
                                            : QColor::fromRgbF(1, 0, 0, 0.4f);
            break;

        case DocumentModel::QuantityDiff:
            if (base && (base->quantity() < lot->quantity()))
                bg = QColor::fromRgbF(0, 1, 0, 0.3f);
            else if (base && (base->quantity() > lot->quantity()))
                bg = QColor::fromRgbF(1, 0, 0, 0.3f);
            break;

        case DocumentModel::PriceOrig:
        case DocumentModel::QuantityOrig:
            fg.setAlphaF(0.5f);
            break;

        case DocumentModel::PriceDiff: {
            if (base && (base->price() < lot->price()))
                bg = QColor::fromRgbF(0, 1, 0, 0.3f);
            else if (base && (base->price() > lot->price()))
                bg = QColor::fromRgbF(1, 0, 0, 0.3f);
            break;
        }
        case DocumentModel::Total:
            bg = QColor::fromRgbF(1, 1, 0, 0.1f);
            break;

        case DocumentModel::Condition:
            if (lot->condition() != BrickLink::Condition::New) {
                bg = fg;
                bg.setAlphaF(0.3f);
            }
            break;

        case DocumentModel::TierP1:
        case DocumentModel::TierQ1:
            bg = fg;
            bg.setAlphaF(0.06f);
            break;

        case DocumentModel::TierP2:
        case DocumentModel::TierQ2:
            bg = fg;
            bg.setAlphaF(0.12f);
            break;

        case DocumentModel::TierP3:
        case DocumentModel::TierQ3:
            bg = fg;
            bg.setAlphaF(0.18f);
            break;

        }
    }

    switch (idx.column()) {
    case DocumentModel::Marker: {
        if (lot->isMarked()) {
            selectionFrame = true;
            if (lot->markerColor().isValid()) {
                selectionFrameFill = lot->markerColor();
                fg = Utility::textColor(selectionFrameFill);
            } else {
                selectionFrameFill = bg;
            }
        }
        break;
    }
    case DocumentModel::Status: {
        if (cockpitMode && !isPrinting) {
            p->fillRect(option.rect, bg);
            const bool isDark = option.palette.color(QPalette::Window).lightness() < 128;
            p->setRenderHint(QPainter::Antialiasing, true);
            if (cockpitExcluded) {
                const QRect pill = option.rect.adjusted(4, std::max(3, (h - 22) / 2), -4, -std::max(3, (h - 22) / 2));
                p->setBrush(isDark ? QColor(u"#2b2416"_qs) : QColor(u"#fef3c7"_qs));
                p->setPen(QPen(QColor(u"#EEAC28"_qs), 1.2));
                p->drawRoundedRect(pill, 6, 6);
                QFont bf = option.font;
                bf.setBold(true);
                bf.setPointSizeF(std::max(8.0, option.font.pointSizeF() - 1.0));
                p->setFont(bf);
                p->setPen(isDark ? QColor(u"#EEAC28"_qs) : QColor(u"#92400e"_qs));
                p->drawText(pill, Qt::AlignCenter, tr("Undo"));
            } else {
                const int sz = std::clamp(h - 8, 18, 24);
                const QRect btn(option.rect.center().x() - sz / 2, option.rect.center().y() - sz / 2, sz, sz);
                p->setBrush(isDark ? QColor(u"#262c34"_qs) : QColor(u"#f1f5f9"_qs));
                p->setPen(QPen(isDark ? QColor(u"#3d444d"_qs) : QColor(u"#cbd5e1"_qs), 1.0));
                p->drawRoundedRect(btn, 5, 5);
                QFont xf = option.font;
                xf.setBold(true);
                p->setFont(xf);
                p->setPen(isDark ? QColor(u"#8b949e"_qs) : QColor(u"#64748b"_qs));
                p->drawText(btn, Qt::AlignCenter, u"✕"_qs);
            }
            return;
        }
        int iconSize = std::min(fm.height() * 5 / 4, h * 3 / 4);
        QString key = u"dd_st_" + QString::number(quint32(lot->status())) + u"-"
                      + QString::number(iconSize);
        QPixmap pix;

        if (!QPixmapCache::find(key, &pix)) {
            QIcon icon;
            switch (lot->status()) {
            case BrickLink::Status::Exclude: icon = QIcon::fromTheme(u"vcs-removed"_qs); break;
            case BrickLink::Status::Extra  : icon = QIcon::fromTheme(u"vcs-added"_qs); break;
            default                        :
            case BrickLink::Status::Include: icon = QIcon::fromTheme(u"vcs-normal"_qs); break;
            }
            pix = QPixmap(icon.pixmap(iconSize));
            QPixmapCache::insert(key, pix);
        }
        image = pix.toImage();

        uint altid = lot->alternateId();
        bool cp = lot->counterPart();
        if (altid || cp) {
            tag.text = cp ? u"CP"_qs : QString::number(altid);
            tag.bold = (cp || !lot->alternate());
            tag.foreground = fg;
            if (cp || selected) {
                tag.background = fg;
                tag.background.setAlphaF(0.3f);
            } else {
                tag.background = Utility::shadeColor(int(1 + altid), .5f);
            }
        }
        break;
    }
    case DocumentModel::Description:
        if (cockpitMode && !isPrinting && lot->item()
            && lot->item()->itemTypeId() == 'M' && lot->item()->hasInventory()) {
            // Drawn as a dedicated right-aligned pill below so Description text elides cleanly before it
            break;
        }
        if (lot->item() && lot->item()->hasInventory()) {
            tag.text = tr("Inv");
            tag.foreground = bg;
            tag.background = fg;
            tag.background.setAlphaF(0.3f);

            if ((option.state & QStyle::State_MouseOver) && lot->quantity()) {
                tag.foreground = option.palette.color(QPalette::HighlightedText);
                tag.background = option.palette.color(QPalette::Highlight);
            }
        }
        break;

    case DocumentModel::Picture: {
        if (auto pic = BrickLink::core()->pictureCache()->picture(lot->item(), lot->color()))
            image = pic->image();
        double dpr = p->device()->devicePixelRatioF();
        QSize s = option.rect.size();

        if (!image.isNull()) {
            image = image.scaled(s * dpr, Qt::KeepAspectRatio, Qt::FastTransformation);
            image.setDevicePixelRatio(dpr);
        } else {
            image = BrickLink::core()->noImage(s);
        }

        selectionFrame = true;
        break;
    }
    case DocumentModel::Color: {
        if (lot->color())
            image = lot->color()->sampleImage(option.decorationSize.width(), option.rect.height());
        break;
    }
    case DocumentModel::Retain:
        checkmark = lot->retain() ? 1 : -1;
        break;

    case DocumentModel::Stockroom:
        if (lot->stockroom() == BrickLink::Stockroom::None)
            checkmark = -1;
        else
            str = QChar::fromLatin1('A' + char(lot->stockroom()) - char(BrickLink::Stockroom::A));
        break;
    }

    // on macOS, the dark mode alternate base color is white with alpha, making it a medium gray
    // since we need an opaque color for filling, we need to pre-multiply it:
    normalbg = Utility::premultiplyAlpha(normalbg);

    // we only want to do a single, opaque color fill, so we calculate the
    // final fill color using the normal bg color and our special bg color
    // (which most likely has an alpha component)
    bg = Utility::gradientColor(normalbg, bg, bg.alphaF());
    bg.setAlpha(255);
    p->fillRect(option.rect, (selectionFrame && !(cockpitExcluded && idx.column() == DocumentModel::Picture)) ? selectionFrameFill : bg);

    if (cockpitExcluded && !isPrinting) {
        const bool darkBg = normalbg.lightness() < 128;
        const QColor accent = darkBg ? QColor(u"#f85149"_qs) : QColor(u"#cf222e"_qs);
        if (idx.column() == DocumentModel::Picture) {
            p->fillRect(QRect(option.rect.left(), option.rect.top(), 4, option.rect.height()), accent);
        }
    }

    if (nocolor || noitem) {
        int d = option.rect.height();
        QString key = u"dd_stripe_" + QString::number(d);
        QPixmap pix;
        if (!QPixmapCache::find(key, &pix)) {
            pix = QPixmap::fromImage(Utility::stripeImage(d, Qt::red));
            QPixmapCache::insert(key, pix);
        }
        int offset = (option.features & QStyleOptionViewItem::Alternate) ? d : 0;
        offset -= m_table->horizontalScrollBar()->value();
        p->drawTiledPixmap(option.rect, pix, QPoint(option.rect.left() - offset, 0));
    }

    if (!tag.text.isEmpty()) {
        QFont font = option.font;
        font.setBold(tag.bold);
        QFontMetrics fontmetrics(font);
        int itw = std::max(int(1.5 * fontmetrics.height()),
                           2 * fontmetrics.horizontalAdvance(tag.text));

        QString key = u"dd_tag_" + QString::number(itw) + u"-" + tag.background.name();
        QPixmap pix;
        if (!QPixmapCache::find(key, &pix)) {
            pix = QPixmap(itw, itw);
            pix.fill(Qt::transparent);
            QPainter pixp(&pix);

            QRadialGradient grad(pix.rect().bottomRight(), pix.width());
            grad.setColorAt(0, tag.background);
            grad.setColorAt(0.6, tag.background);
            grad.setColorAt(1, Qt::transparent);

            pixp.fillRect(pix.rect(), grad);
            pixp.end();
            QPixmapCache::insert(key, pix);
        }
        int pw = std::min(pix.width(), option.rect.width());
        int ph = std::min(pix.height(), option.rect.height());

        p->drawPixmap(option.rect.right() - pw + 1, option.rect.bottom() - ph + 1, pix,
                      pix.width() - pw, pix.height() - ph, pw, ph);

        if (!tag.text.isEmpty()) {
            p->setPen(tag.foreground);
            QFont oldfont = p->font();
            p->setFont(font);
            p->drawText(option.rect.adjusted(0, 0, -1, -1), Qt::AlignRight | Qt::AlignBottom, tag.text);
            p->setFont(oldfont);
        }
    }
    if (!tag.icon.isNull()) {
        int s = tag.icon.size().height();

        QRect r { option.rect.topLeft(), QSize(s, s) };
        if (align & Qt::AlignLeft)
            r.moveRight(option.rect.right());
        p->setOpacity(0.5);
        p->drawPixmap(r, tag.icon);
        p->setOpacity(1);
    }

    if (errorFlags & (1ULL << idx.column())) {
        p->setPen(QColor::fromRgbF(1, 0, 0, 0.75));
        p->drawRect(QRectF(x+.5, y+.5, w-1, h-1));
        p->setPen(QColor::fromRgbF(1, 0, 0, 0.50));
        p->drawRect(QRectF(x+1.5, y+1.5, w-3, h-3));
    }

    p->setPen(fg);

    if (checkmark != 0) {
        if (isPrinting) {
            str = QString((checkmark > 0) ? u'\x2714' : u' ');
        } else {
            QStyleOptionViewItem opt(option);
            opt.state &= ~QStyle::State_HasFocus;
            opt.state |= ((checkmark > 0) ? QStyle::State_On : QStyle::State_Off);
            opt.features |= QStyleOptionViewItem::HasCheckIndicator;

            QStyle *style = option.widget ? option.widget->style() : QApplication::style();
            QRect r = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &opt, option.widget);
            r = r.translated(-r.left() + opt.rect.left(), 0);
            int dx = margin;
            if (align & Qt::AlignHCenter)
                dx = (w - r.width()) / 2;
            else if (align & Qt::AlignRight)
                dx = (w - r.width() - margin);
            opt.rect = r.translated(dx, 0);
            style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &opt, p, option.widget);
        }
    }
    else if (!image.isNull()) {
        int px = x;
        int py = y;

        QSize imgSize = image.size() / image.devicePixelRatio();

        if (align & Qt::AlignHCenter)
            px = option.rect.left() + (w - imgSize.width()) / 2;
        if (align & Qt::AlignVCenter)
            py = option.rect.top() + (h - imgSize.height()) / 2;

        if (cockpitExcluded && (idx.column() == DocumentModel::Picture || idx.column() == DocumentModel::Color)) {
            p->save();
            p->setOpacity(idx.column() == DocumentModel::Picture ? 0.38 : 0.45);
            p->drawImage(QPointF(px, py), image);
            p->restore();
        } else {
            p->drawImage(QPointF(px, py), image);
        }

        int delta = px + imgSize.width() + margin;
        w -= (delta - x);
        x = delta;
    }

    // v2.7: Obvious clickable Variants corner badge (+N) & hover highlight on Picture cell
    if (!cockpitExcluded && !isPrinting && idx.column() == DocumentModel::Picture
        && m_cockpitView && m_cockpitView->isCockpitMode()) {
        if (const auto *varLot = idx.data(DocumentModel::LotPointerRole).value<const Lot *>()) {
            const int varCount = m_cockpitView->variantCountForLot(varLot);
            if (varCount > 0) {
                p->save();
                p->setRenderHint(QPainter::Antialiasing, true);
                const bool isHovered = (m_hoveredRow == idx.row() && m_hoveredCol == idx.column());
                if (isHovered) {
                    p->setBrush(Qt::NoBrush);
                    p->setPen(QPen(QColor(u"#EEAC28"_qs), 2.0));
                    p->drawRoundedRect(QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5), 5.0, 5.0);
                }
                QFont vf = option.font;
                vf.setBold(true);
                vf.setPointSizeF(std::max(6.5, std::min(8.0, option.font.pointSizeF() - 1.5)));
                p->setFont(vf);
                const QString badgeTxt = u"+%1"_qs.arg(varCount);
                const QFontMetrics vfm(vf);
                const int bw = std::max(18, vfm.horizontalAdvance(badgeTxt) + 8);
                const int bh = vfm.height() + 2;
                const QRect badgeR(option.rect.right() - bw - 2, option.rect.bottom() - bh - 1, bw, bh);
                p->setPen(Qt::NoPen);
                p->setBrush(isHovered ? QColor(u"#EEAC28"_qs) : QColor(u"#1a7f8a"_qs));
                p->drawRoundedRect(badgeR, bh / 2.0, bh / 2.0);
                p->setPen(isHovered ? QColor(u"#111827"_qs) : QColor(u"#ffffff"_qs));
                p->drawText(badgeR, Qt::AlignCenter, badgeTxt);
                p->restore();
            }
        }
    }

    if (!isPrinting && idx.column() == DocumentModel::Picture && lot->item()
        && option.widget && option.widget->property("Picture3DCornerTable").toBool()) {
        QWidget *widget = const_cast<QWidget *>(option.widget);
        QPointer<QWidget> guarded(widget);
        if (!widget->property("Picture3DWatching").toBool()) {
            widget->setProperty("Picture3DWatching", true);
            PictureWidget::watch3DModels(widget, [guarded]() {
                if (auto *view = qobject_cast<QAbstractItemView *>(guarded.data()))
                    { AddPerf::count("viewport_updates"); view->viewport()->update(); }
            });
        }
        if (PictureWidget::has3DModel(lot->item())) {
            const QRect r = PictureWidget::corner3DRect(option.rect, cockpitExcluded ? 4 : 0);
            bool overlap = false;
            if (!cockpitExcluded && m_cockpitView && m_cockpitView->isCockpitMode()) {
                const int count = m_cockpitView->variantCountForLot(lot);
                if (count > 0) {
                    QFont vf = option.font;
                    vf.setBold(true);
                    vf.setPointSizeF(std::max(6.5, std::min(8.0, option.font.pointSizeF() - 1.5)));
                    const QFontMetrics vfm(vf);
                    const int bw = std::max(18, vfm.horizontalAdvance(u"+%1"_qs.arg(count)) + 8);
                    const int bh = vfm.height() + 2;
                    overlap = r.intersects(QRect(option.rect.right() - bw - 2,
                                                 option.rect.bottom() - bh - 1, bw, bh));
                }
            }
            if (r.isValid() && !overlap)
                PictureWidget::paintCorner3D(p, r);
        }
    }

    // v2.7: Subtle hover "See similar" icon button on Description cell
    if (!isPrinting && idx.column() == DocumentModel::Description
        && m_cockpitView && m_cockpitView->isCockpitMode()
        && m_hoveredRow >= 0 && m_hoveredRow == idx.row()) {
        if (const auto *simLot = idx.data(DocumentModel::LotPointerRole).value<const Lot *>(); simLot && simLot->item()) {
            const bool hasMinifig = (simLot->item()->itemTypeId() == 'M' && simLot->item()->hasInventory());
            const QRect btnR = seeSimilarButtonRect(option.rect, hasMinifig);
            if (btnR.isValid() && option.rect.contains(btnR)) {
                const bool darkBg = normalbg.lightness() < 128;
                p->save();
                p->setRenderHint(QPainter::Antialiasing, true);
                const auto *tableView = qobject_cast<const QAbstractItemView *>(option.widget);
                const bool over = tableView && btnR.contains(tableView->viewport()->mapFromGlobal(QCursor::pos()));
                const QColor accent(u"#1a7f8a"_qs);
                QColor chip = over ? accent : (darkBg ? QColor(u"#30363d"_qs) : QColor(u"#e6edf3"_qs));
                p->setBrush(chip);
                p->setPen(QPen(over ? accent.lighter(130) : (darkBg ? QColor(u"#57606a"_qs) : QColor(u"#8c959f"_qs)), 1.0));
                p->drawRoundedRect(QRectF(btnR).adjusted(0.5, 0.5, -0.5, -0.5), 5.0, 5.0);
                QFont sf = option.font;
                sf.setBold(true);
                sf.setPointSizeF(std::max(7.5, option.font.pointSizeF() - 1.0));
                p->setFont(sf);
                p->setPen(over ? QColor(Qt::white) : (darkBg ? QColor(u"#e6edf3"_qs) : QColor(u"#0f172a"_qs)));
                p->drawText(btnR, Qt::AlignCenter, u"⊞"_qs);
                p->restore();
            }
        }
    }

    if (cockpitExcluded && !isPrinting && idx.column() == DocumentModel::Picture) {
        const bool darkBg = normalbg.lightness() < 128;
        // subtle diagonal slash across the thumbnail
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(QPen(QColor(207, 34, 46, 150), 2.0));
        p->drawLine(option.rect.bottomLeft() + QPoint(4, -2), option.rect.topRight() + QPoint(-2, 2));
        QFont ef = option.font;
        ef.setBold(true);
        ef.setStrikeOut(false);
        const QString label = tr("EXCLUDED");
        const int avail = std::max(10, option.rect.width() - 10);
        double pt = std::max(6.0, std::min(8.0, option.font.pointSizeF() - 2.0));
        ef.setPointSizeF(pt);
        while (pt > 4.0 && QFontMetrics(ef).horizontalAdvance(label) > avail) {
            pt -= 0.5;
            ef.setPointSizeF(pt);
        }
        p->setFont(ef);
        const QFontMetrics efm(ef);
        const int bw = std::min(option.rect.width() - 4, efm.horizontalAdvance(label) + 8);
        const int bh = efm.height() + 2;
        const QRect badge(option.rect.center().x() - bw / 2, option.rect.bottom() - bh - 1, bw, bh);
        p->setPen(Qt::NoPen);
        p->setBrush(darkBg ? QColor(u"#da3633"_qs) : QColor(u"#cf222e"_qs));
        p->drawRoundedRect(badge, bh / 2.0, bh / 2.0);
        p->setPen(Qt::white);
        p->drawText(badge, Qt::AlignCenter, efm.elidedText(label, Qt::ElideRight, bw - 4));
        p->restore();
    }

    static const QVector<int> richTextColumns = {
        DocumentModel::Description,
        DocumentModel::Color,
        DocumentModel::Condition,
        DocumentModel::Comments,
        DocumentModel::Remarks,
        DocumentModel::Category,
        DocumentModel::ItemType,
        DocumentModel::Reserved,
        DocumentModel::Marker,
        DocumentModel::DateAdded,
        DocumentModel::DateLastSold,
        DocumentModel::AlternateIds,
    };

    const bool drawCockpitMinifigPill = cockpitMode && !isPrinting
        && (idx.column() == DocumentModel::Description)
        && lot->item() && (lot->item()->itemTypeId() == 'M') && lot->item()->hasInventory();
    if (drawCockpitMinifigPill) {
        const bool expanded = option.widget
            && (option.widget->property("cockpitExpandedMinifigLot").value<quintptr>()
                == reinterpret_cast<quintptr>(lot));
        const bool isDark = option.palette.color(QPalette::Window).lightness() < 128;
        const int pillW = 22;
        const int pillH = std::clamp(h - 8, 18, 22);
        const QRect pillRect(option.rect.right() - pillW - 5,
                             option.rect.center().y() - pillH / 2,
                             pillW, pillH);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        if (expanded) {
            p->setBrush(QColor(u"#2563eb"_qs));
            p->setPen(QPen(QColor(u"#60a5fa"_qs), 1.0));
        } else {
            p->setBrush(isDark ? QColor(u"#1f334d"_qs) : QColor(u"#dbeafe"_qs));
            p->setPen(QPen(isDark ? QColor(u"#388bfd"_qs) : QColor(u"#93c5fd"_qs), 1.0));
        }
        p->drawRoundedRect(pillRect, 5, 5);
        QFont pf = option.font;
        pf.setBold(true);
        p->setFont(pf);
        p->setPen(expanded ? QColor(u"#ffffff"_qs) : (isDark ? QColor(u"#79c0ff"_qs) : QColor(u"#1d4ed8"_qs)));
        p->drawText(pillRect, Qt::AlignCenter, expanded ? u"−"_qs : u"+"_qs);
        p->restore();
        w = std::max(0, w - (pillW + 10));
    }

    // Keep description text clear of the Show in catalog button.
    if (!isPrinting && idx.column() == DocumentModel::Description && lot->item()
            && m_cockpitView && m_cockpitView->isCockpitMode()) {
        const QRect btnR = seeSimilarButtonRect(option.rect, drawCockpitMinifigPill);
        if (option.rect.contains(btnR))
            w = std::max(0, std::min(w, btnR.left() - 4 - x + margin));
    }

    if (!str.isEmpty()) {
        int rw = w - 2 * margin;
        // v2.5.6: plain-text columns (Item Id, Quantity, Price...) must follow the view font /
        // Cockpit Text size slider, just like the rich-text columns that use option.font.
        {
            QFont tf = option.font;
            if (cockpitExcluded)
                tf.setStrikeOut(true);
            p->setFont(tf);
        }

        if (!richTextColumns.contains(idx.column())) {
            p->drawText(x + margin, y, rw, h, int(align), str);
        } else {
            static const QString elide = u"..."_qs;
            auto key = TextLayoutCacheKey { str, QSize(rw, h), uint(fm.height()) };
            QTextLayout *tlp = s_textLayoutCache.object(key);

            // an unlikely hash collision
            if (tlp && !(tlp->text() == str && QFontMetrics(tlp->font()).height() == fm.height())) {
                qDebug() << "TextLayoutCache: hash collision on:" << str;
                tlp = nullptr;
            }

            if (!tlp) {
                tlp = new QTextLayout(str, option.font, nullptr);
                tlp->setCacheEnabled(true);
                tlp->setTextOption(QTextOption(align));

                int lineCount = (h + fm.leading()) / fm.lineSpacing();
                int height = 0;

                tlp->beginLayout();
                for (int i = 0; i < lineCount; i++) {
                    QTextLine line = tlp->createLine();
                    if (!line.isValid())
                        break;

                    line.setLineWidth(rw);
                    height += fm.leading();
                    line.setPosition(QPoint(0, height));
                    height += int(line.height());

                    if ((i == (lineCount - 1)) && ((line.textStart() + line.textLength()) < str.length())) {
                        int elide_width = fm.horizontalAdvance(elide) + margin;
                        line.setLineWidth(rw - elide_width);
                    }
                }
                tlp->endLayout();

                if (!s_textLayoutCache.insert(key, tlp))
                    tlp = nullptr;
            }

            if (tlp && tlp->lineCount()) {
                const auto lastLine = tlp->lineAt(tlp->lineCount() - 1);
                int height = tlp->lineCount() * (fm.leading() + int(lastLine.height()));
                if (cockpitExcluded) {
                    // v2.5.6: strike through every wrapped line, not just one line in the middle.
                    p->save();
                    QFont stf = option.font;
                    stf.setStrikeOut(true);
                    const QFontMetrics stfm(stf);
                    p->setPen(QPen(fg, std::max(1.0, stfm.lineWidth() * 1.0)));
                    const QPoint origin(x + margin, y + (h - height) / 2);
                    for (int li = 0; li < tlp->lineCount(); ++li) {
                        const QTextLine ln = tlp->lineAt(li);
                        const int ly = origin.y() + int(ln.y() + ln.ascent() - stfm.strikeOutPos());
                        const int lw = int(std::ceil(ln.naturalTextWidth()));
                        p->drawLine(origin.x() + int(ln.x()), ly, origin.x() + int(ln.x()) + lw, ly);
                    }
                    p->restore();
                }

                quint64 elideHash = quint64(idx.row()) << 32 | quint64(idx.column());

                p->setClipRect(option.rect.adjusted(margin, 0, -margin, 0)); // QTextLayout doesn't clip
                tlp->draw(p, QPoint(x + margin, y + (h - height)/2));
                if (lastLine.textStart() + lastLine.textLength() < str.length()) {
                    int elidePos = int(lastLine.naturalTextWidth());
                    p->drawText(QPoint(x + margin + int(elidePos),
                                       y + (h - height)/2 + (tlp->lineCount() - 1) * fm.lineSpacing() + fm.ascent()),
                                elide);
                    m_elided.insert(elideHash);
                } else {
                    m_elided.remove(elideHash);
                }
                p->setClipRect(option.rect);
            }
        }
    }
    if (selectionFrame && selected) {
        int lines = std::max(4, option.rect.height() / 20);
        QColor c = bg;
        for (int i = 0; i < lines; ++i) {
            c.setAlphaF(1.f - float(i) / float(lines + lines - 2));
            p->setPen(c);
            p->drawRect(option.rect.adjusted(i, i, -i - 1, -i -1));
        }
    }
    if (focus && !selected) {
        p->setPen(QPen { fg, 1, Qt::DotLine });
        p->drawRect(option.rect.adjusted(0, 0, -1, -1));
    }
}

bool DocumentDelegate::editorEvent(QEvent *e, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &idx)
{
    if (m_read_only)
        return false;

    if (!e || !model || !idx.isValid())
        return false;

    switch (e->type()) {
    case QEvent::KeyPress:
    case QEvent::MouseButtonDblClick: {
        if (nonInlineEdit(e, option, idx))
            return true;
        break;
    }
    default: break;
    }

    return QItemDelegate::editorEvent(e, model, option, idx);
}

bool DocumentDelegate::nonInlineEdit(QEvent *e, const QStyleOptionViewItem &option, const QModelIndex &idx)
{
    auto *model = const_cast<QAbstractItemModel *>(idx.model());

    bool accept = true;

    bool dblclick = (e->type() == QEvent::MouseButtonDblClick);
    bool keypress = (e->type() == QEvent::KeyPress);
    bool editkey = false;
    bool fakeeditkey = false;
    int key = -1;

    if (keypress) {
        auto *ke = static_cast<QKeyEvent *>(e);
        key = ke->key();
        fakeeditkey = (key == Qt::Key_Execute);
        editkey = ((key == Qt::Key_Return) || (key == Qt::Key_Enter))
                && ((ke->modifiers() == Qt::NoModifier) || (ke->modifiers() == Qt::ControlModifier));
    }

    switch (idx.column()) {
    case DocumentModel::Retain:
        if (dblclick || (keypress && editkey))
            setModelDataInternal(!idx.data(Qt::EditRole).toBool(), model, idx);
        break;

    case DocumentModel::Stockroom: {
        bool noneKey = (QKeySequence(key) == QKeySequence(tr("-", "set stockroom to none")));
        const auto value = idx.data(Qt::EditRole).value<BrickLink::Stockroom>();
        BrickLink::Stockroom setValue = value;

        if (keypress && (key == Qt::Key_A))
            setValue = BrickLink::Stockroom::A;
        else if (keypress && (key == Qt::Key_B))
            setValue = BrickLink::Stockroom::B;
        else if (keypress && (key == Qt::Key_C))
            setValue = BrickLink::Stockroom::C;
        else if (keypress && noneKey)
            setValue = BrickLink::Stockroom::None;
        else if (dblclick || (keypress && editkey))
            setValue = BrickLink::Stockroom((int(value) + 1) % int(BrickLink::Stockroom::Count));

        if (setValue != value)
            setModelDataInternal(QVariant::fromValue(setValue), model, idx);
        break;
    }
    case DocumentModel::Condition: {
        bool newKey = (QKeySequence(key) == QKeySequence(tr("N", "set condition to new")));
        bool usedKey = (QKeySequence(key) == QKeySequence(tr("U", "set condition to used")));

        const auto value = idx.data(Qt::EditRole).value<BrickLink::Condition>();
        BrickLink::Condition setValue = value;

        if (keypress && newKey)
            setValue = BrickLink::Condition::New;
        else if (keypress && usedKey)
            setValue = BrickLink::Condition::Used;
        else if (dblclick || (keypress && editkey))
            setValue = BrickLink::Condition((int(value) + 1) % int(BrickLink::Condition::Count));

        if (setValue != value)
            setModelDataInternal(QVariant::fromValue(setValue), model, idx);
        break;
    }
    case DocumentModel::Status: {
        if (option.widget && option.widget->property("cockpitMode").toBool())
            return false;
        bool includeKey = (QKeySequence(key) == QKeySequence(tr("I", "set status to include")));
        bool excludeKey = (QKeySequence(key) == QKeySequence(tr("E", "set status to exclude")));
        bool extraKey = (QKeySequence(key) == QKeySequence(tr("X", "set status to extra")));

        const auto value = idx.data(Qt::EditRole).value<BrickLink::Status>();
        BrickLink::Status setValue = value;

        if (keypress && includeKey)
            setValue = BrickLink::Status::Include;
        else if (keypress && excludeKey)
            setValue = BrickLink::Status::Exclude;
        else if (keypress && extraKey)
            setValue = BrickLink::Status::Extra;
        else if (dblclick || (keypress && editkey))
            setValue = BrickLink::Status((int(value) + 1) % int(BrickLink::Status::Count));

        if (setValue != value)
            setModelDataInternal(QVariant::fromValue(setValue), model, idx);
        break;
    }
    case DocumentModel::Description: {
        auto item = idx.data(Qt::EditRole).value<const BrickLink::Item *>();
        const bool cockpitMode = option.widget && option.widget->property("cockpitMode").toBool();
        if (cockpitMode && item && item->itemTypeId() == 'M' && item->hasInventory()
            && (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonRelease || dblclick)) {
            auto me = static_cast<QMouseEvent *>(e);
            if (me->pos().x() >= (option.rect.right() - 32))
                return false;
        }

        if (dblclick && cockpitMode && item && seeSimilarButtonRect(option.rect, item->itemTypeId() == 'M' && item->hasInventory())
                .contains(static_cast<QMouseEvent *>(e)->pos())) {
            break; // the Show in catalog button already handled this click
        }

        if (dblclick && item && item->hasInventory()) {
            auto me = static_cast<QMouseEvent *>(e);
            int d = option.rect.height() / 2;

            if ((me->pos().x() > (option.rect.right() - d))
                    && (me->pos().y() > (option.rect.bottom() - d))) {
                if (auto a = ActionManager::inst()->qAction("edit_partoutitems")) {
                    if (a->isEnabled())
                        a->trigger();
                    break;
                }
            }
        }
        Q_FALLTHROUGH();
    }
    case DocumentModel::Picture:
        if (dblclick || (keypress && (editkey || fakeeditkey))) {
            if (!m_select_item) {
                m_select_item = new SelectItemDialog(true /*popup mode*/, m_table);
                m_select_item->setWindowTitle(tr("Change Part"));
                m_select_item->setModal(false);
                m_select_item->setWindowModality(Qt::NonModal);

                new LotDialogFollower(m_select_item, m_table, DocumentModel::Picture,
                                      [this](const QModelIndex &target) {
                    auto *dm = qobject_cast<DocumentModel *>(const_cast<QAbstractItemModel *>(target.model()));
                    Lot *lot = dm ? dm->lot(target) : nullptr;
                    if (!lot || !m_select_item)
                        return;
                    m_select_item->setItem(lot->item());
                    QVector<const BrickLink::Item *> variants;
                    if (m_cockpitView)
                        variants = m_cockpitView->alternateItemsForLot(lot);
                    m_select_item->setLotContext(lot->color(), variants);
                    m_select_item->scrollListToCurrentItem();
                });

                connect(m_select_item, &QDialog::finished, this, [this](int result) {
                    if (result != QDialog::Accepted)
                        return;
                    if (auto *follower = LotDialogFollower::of(m_select_item);
                            follower && !follower->prepareApply())
                        return;
                    auto ctxIdx = m_select_item->property("contextIndex").toModelIndex();
                    auto *ctxModel = const_cast<QAbstractItemModel *>(ctxIdx.model());
                    auto *dm = qobject_cast<DocumentModel *>(ctxModel);
                    if (!dm || !ctxIdx.isValid() || !m_select_item->hasColorChoice()) {
                        setModelDataInternal(QVariant::fromValue(m_select_item->item()), ctxModel, ctxIdx);
                        return;
                    }
                    const auto *newItem = m_select_item->item();
                    if (!newItem)
                        return;
                    const auto *newColor = m_select_item->color();
                    QList<BrickLink::Lot *> lots;
                    const auto selected = m_table->selectionModel()->selectedRows();
                    for (const auto &s : selected) {
                        if (auto *l = dm->lot(ctxIdx.siblingAtRow(s.row())))
                            lots.append(l);
                    }
                    const bool changeColor = m_select_item->colorChanged() && newColor;
                    bool anyChange = false;
                    for (auto *l : std::as_const(lots)) {
                        if (l->item() != newItem || (changeColor && l->color() != newColor))
                            anyChange = true;
                    }
                    if (!anyChange)
                        return;
                    dm->beginMacro();
                    setModelDataInternal(QVariant::fromValue(newItem), ctxModel, ctxIdx);
                    if (changeColor) {
                        const QModelIndex colorIndex = dm->index(lots.isEmpty() ? dm->lot(ctxIdx) : lots.constFirst(),
                                                                 DocumentModel::Color);
                        if (colorIndex.isValid())
                            setModelDataInternal(QVariant::fromValue(newColor), ctxModel, colorIndex);
                    }
                    dm->endMacro(tr("Change item and color"));
                });
            }
            // Always use the clicked row: the Picture column's edit data is an image, not an item.
            const Lot *clickedLot = idx.data(DocumentModel::LotPointerRole).value<const Lot *>();
            const BrickLink::Item *item = clickedLot ? clickedLot->item()
                    : idx.siblingAtColumn(DocumentModel::Description).data(Qt::EditRole).value<const BrickLink::Item *>();
            m_select_item->setItem(item);
            QVector<const BrickLink::Item *> variants;
            if (clickedLot && m_cockpitView)
                variants = m_cockpitView->alternateItemsForLot(clickedLot);
            const BrickLink::Color *color = clickedLot ? clickedLot->color()
                    : idx.siblingAtColumn(DocumentModel::Color).data(Qt::EditRole).value<const BrickLink::Color *>();
            m_select_item->setLotContext(color, variants);

            QRect centerOn;
            if (!fakeeditkey) {
                centerOn = QRect(m_table->viewport()->mapToGlobal(option.rect.topLeft()),
                                 option.rect.size());
            }

            const bool itemDialogWasOpen = m_select_item->isVisible();
            if (!itemDialogWasOpen) {
                m_select_item->setPopupPosition(centerOn);
                m_select_item->updateScanButtons();
            }
            m_select_item->setProperty("contextIndex", idx);
            if (auto *follower = LotDialogFollower::of(m_select_item)) {
                follower->resetRetarget();
                follower->bind(idx);
            }
            m_select_item->show();
            m_select_item->raise();
        }
        break;

    case DocumentModel::Color:
        if (dblclick || (keypress && (editkey || fakeeditkey))) {
            if (!m_select_color) {
                m_select_color = new SelectColorDialog(true /*popup mode*/, m_table);
                m_select_color->setWindowTitle(tr("Modify Color"));
                m_select_color->setModal(false);
                m_select_color->setWindowModality(Qt::NonModal);

                new LotDialogFollower(m_select_color, m_table, DocumentModel::Color,
                                      [this](const QModelIndex &target) {
                    auto *dm = qobject_cast<DocumentModel *>(const_cast<QAbstractItemModel *>(target.model()));
                    Lot *lot = dm ? dm->lot(target) : nullptr;
                    if (lot && m_select_color)
                        m_select_color->setColorAndItem(lot->color(), lot->item());
                });

                connect(m_select_color, &QDialog::finished, this, [this](int result) {
                    if (result == QDialog::Accepted) {
                        if (auto *follower = LotDialogFollower::of(m_select_color);
                                follower && !follower->prepareApply())
                            return;
                        auto ctxIdx = m_select_color->property("contextIndex").toModelIndex();
                        auto *ctxModel = const_cast<QAbstractItemModel *>(ctxIdx.model());
                        setModelDataInternal(QVariant::fromValue(m_select_color->color()), ctxModel, ctxIdx);
                    }
                });
            }
            auto color = idx.data(Qt::EditRole).value<const BrickLink::Color *>();
            auto item = idx.siblingAtColumn(DocumentModel::Description).data(Qt::EditRole)
                    .value<const BrickLink::Item *>();
            m_select_color->setColorAndItem(color, item);

            QRect centerOn;
            if (!fakeeditkey) {
                centerOn = QRect(m_table->viewport()->mapToGlobal(option.rect.topLeft()),
                                 option.rect.size());
            }

            if (!m_select_color->isVisible())
                m_select_color->setPopupPosition(centerOn);
            m_select_color->setProperty("contextIndex", idx);
            if (auto *follower = LotDialogFollower::of(m_select_color)) {
                follower->resetRetarget();
                follower->bind(idx);
            }
            m_select_color->show();
        }
        break;

    default:
        accept = false;
        break;
    }
    return accept;
}

QWidget *DocumentDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &/*option*/, const QModelIndex &idx) const
{
    if (m_read_only)
        return nullptr;

    if (!idx.isValid())
        return nullptr;

    auto *model = static_cast<const DocumentModel *>(idx.model());

    QValidator *valid = nullptr;
    switch (idx.column()) {
    case DocumentModel::Sale        : valid = new SmartIntValidator(-1000, 99, 0, nullptr); break;
    case DocumentModel::Quantity    :
    case DocumentModel::QuantityDiff: valid = new SmartIntValidator(-DocumentModel::maxQuantity,
                                                                    DocumentModel::maxQuantity, 0, nullptr); break;
    case DocumentModel::Bulk        : valid = new SmartIntValidator(1, DocumentModel::maxQuantity, 1, nullptr); break;
    case DocumentModel::TierQ1      :
    case DocumentModel::TierQ2      :
    case DocumentModel::TierQ3      : valid = new SmartIntValidator(0, DocumentModel::maxQuantity, 0, nullptr); break;
    case DocumentModel::Price       :
    case DocumentModel::Cost        :
    case DocumentModel::TierP1      :
    case DocumentModel::TierP2      :
    case DocumentModel::TierP3      : valid = new SmartDoubleValidator(0, DocumentModel::maxLocalPrice(model->currencyCode()), 3, 0, nullptr); break;
    case DocumentModel::PriceDiff   : valid = new SmartDoubleValidator(-DocumentModel::maxLocalPrice(model->currencyCode()),
                                                                       DocumentModel::maxLocalPrice(model->currencyCode()), 3, 0, nullptr); break;
    case DocumentModel::TotalWeight :
    case DocumentModel::Weight      : valid = new SmartDoubleValidator(0., 100000., 2, 0, nullptr); break;
    default                         : break;
    }

    if (!m_lineedit) {
        m_lineedit = new QLineEdit(parent);
        m_lineedit->setFrame(m_lineedit->style()->styleHint(QStyle::SH_ItemView_DrawDelegateFrame,
                                                            nullptr, m_lineedit));
        // Wheel on an open quantity editor changes the number. The edit is committed
        // by the normal delegate path when the editor loses focus.
        new EventFilter(m_lineedit, { QEvent::Wheel }, [edit = m_lineedit](QObject *, QEvent *e) {
            if (!edit || !edit->property("wheelQuantityEditor").toBool() || !edit->hasFocus())
                return EventFilter::ContinueEventProcessing;
            auto *we = static_cast<QWheelEvent *>(e);
            int dy = we->angleDelta().y();
            if (dy == 0)
                dy = we->pixelDelta().y();
            if (dy == 0)
                return EventFilter::ContinueEventProcessing;
            bool ok = false;
            int value = edit->text().trimmed().toInt(&ok);
            if (!ok)
                return EventFilter::ContinueEventProcessing;
            value += (dy > 0) ? 1 : -1;
            if (value < 1)
                value = 1;
            edit->setText(QString::number(value));
            edit->selectAll();
            e->accept();
            return EventFilter::StopEventProcessing;
        });
    }
    const bool qtyEditor = (idx.column() == DocumentModel::Quantity
                            || idx.column() == DocumentModel::QuantityDiff);
    m_lineedit->setProperty("wheelQuantityEditor", qtyEditor);
    m_lineedit->setAlignment(Qt::Alignment(idx.data(Qt::TextAlignmentRole).toInt()));

    if (valid)
        m_lineedit->setValidator(valid);

    return m_lineedit;
}

void DocumentDelegate::destroyEditor(QWidget *editor, const QModelIndex &index) const
{
    if (editor != m_lineedit) {
        QItemDelegate::destroyEditor(editor, index);
    } else {
        auto oldValid = m_lineedit->validator();
        m_lineedit->setValidator(nullptr);
        delete oldValid;
    }
}

void DocumentDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}

bool DocumentDelegate::helpEvent(QHelpEvent *event, QAbstractItemView *view,
                                 const QStyleOptionViewItem &option, const QModelIndex &idx)
{
    if (!event || !view || !idx.isValid() || (event->type() != QEvent::ToolTip))
        return QItemDelegate::helpEvent(event, view, option, idx);

    auto f = static_cast<DocumentModel::Field>(idx.column());

    const auto *item = idx.data(DocumentModel::LotPointerRole).value<const Lot *>();
    if (!item)
        return false;

    if (f == DocumentModel::Description && item->item() && m_cockpitView && m_cockpitView->isCockpitMode()) {
        const bool hasMinifig = (item->item()->itemTypeId() == 'M' && item->item()->hasInventory());
        const QRect btnR = seeSimilarButtonRect(option.rect, hasMinifig);
        if (btnR.contains(event->pos())) {
            QToolTip::showText(event->globalPos(), tr("Show in catalog"), view, btnR);
            return true;
        }
    }
    if (f == DocumentModel::Picture) {
        if (view->property("Picture3DCornerTable").toBool() && item->item()
            && PictureWidget::has3DModel(item->item())) {
            const bool excluded = item->status() == BrickLink::Status::Exclude;
            const QRect button = PictureWidget::corner3DRect(option.rect, excluded ? 4 : 0);
            if (button.contains(event->pos())) {
                QToolTip::showText(event->globalPos(), tr("Open a 3D view to rotate and zoom this part"), view, button);
                return true;
            }
        }
        if (m_cockpitView && m_cockpitView->isCockpitMode()) {
            const int varCount = m_cockpitView->variantCountForLot(item);
            if (varCount > 0) {
                const QString tip = tr("Click the +%1 badge to view variants. Double-click to change this part.").arg(varCount);
                QToolTip::showText(event->globalPos(), tip, view, option.rect);
                return true;
            }
        }
        if (item->item())
            BrickLink::ToolTip::inst()->show(item->item(), item->color(), nullptr, event->globalPos(), view);
    } else {
        QString text = idx.data(Qt::DisplayRole).toString();
        QString tip = idx.data(Qt::ToolTipRole).toString();

        const auto differenceFlags = idx.data(DocumentModel::DifferenceFlagsRole).toULongLong();
        if (differenceFlags & (1ULL << idx.column())) {
            if (tip.isEmpty())
                tip = text;
            if (differenceFlags & differenceWarningMask & (1ULL << idx.column())) {
                tip = tip + u"<br><br>"
                      + tr("This change cannot be applied via BrickLink's Mass-Update mechanism!");
            }
            QString oldText = idx.data(DocumentModel::BaseToolTipRole).toString();

            tip = tip + u"<br><br>"
                  + tr("The original value of this field was:") + u"<br><b>" + oldText + u"</b>";
        }

        bool isElided = m_elided.contains(quint64(idx.row()) << 32 | quint64(idx.column()));
        if (!tip.isEmpty() && ((tip != text) || isElided)) {
            if (!QToolTip::isVisible() || (QToolTip::text() != tip))
                QToolTip::showText(event->globalPos(), tip, view, option.rect);
        } else {
            QToolTip::hideText();
        }
    }
    return true;
}

void DocumentDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    QVariant v = index.data(Qt::EditRole);
    switch (static_cast<DocumentModel::Field>(index.column())) {
    case DocumentModel::Price:
    case DocumentModel::PriceDiff:
    case DocumentModel::Cost:
    case DocumentModel::TierP1:
    case DocumentModel::TierP2:
    case DocumentModel::TierP3:
        v = Currency::toString(v.toDouble());
        break;
    case DocumentModel::TotalWeight:
    case DocumentModel::Weight:
        v = Utility::weightToString(v.toDouble(), Config::inst()->measurementSystem());
        break;
    default:
        break;
    }

    QByteArray n = editor->metaObject()->userProperty().name();
    if (!n.isEmpty()) {
        if (!v.isValid())
            v = QVariant(editor->property(n).metaType(), nullptr);
        editor->setProperty(n, v);
    }
}

void DocumentDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
    QByteArray n = editor->metaObject()->userProperty().name();
    if (!n.isEmpty()) {
        QVariant v = editor->property(n);

        switch (static_cast<DocumentModel::Field>(index.column())) {
        case DocumentModel::PartNo:
            v = v.toString().simplified();
            break;
        case DocumentModel::Price:
        case DocumentModel::PriceDiff:
        case DocumentModel::Cost:
        case DocumentModel::TierP1:
        case DocumentModel::TierP2:
        case DocumentModel::TierP3:
            if (!v.toString().startsWith(u'='))
                v = Currency::fromString(v.toString());
            break;
        case DocumentModel::TotalWeight:
        case DocumentModel::Weight:
            if (!v.toString().startsWith(u'='))
                v = Utility::stringToWeight(v.toString(), Config::inst()->measurementSystem());
            break;
        default:
            break;
        }

        setModelDataInternal(v, model, index);
    }
}

void DocumentDelegate::setModelDataInternal(const QVariant &value, QAbstractItemModel *model,
                                            const QModelIndex &index) const
{
    bool intCalc = false;
    bool doubleCalc = false;
    int intNumber = 0;
    double doubleNumber = 0;
    char op = 0;

    QString str = value.toString();
    if ((str.length() >= 3) && str.startsWith(u'=')) {
        auto type = model->data(index, Qt::EditRole).userType();
        intCalc = (type == QMetaType::Int);
        doubleCalc = (type == QMetaType::Double);
        op = str.at(1).toLatin1();
        if (QByteArray("+-*/").contains(op)) {
            if (intCalc)
                intNumber = QLocale().toInt(str.mid(2));
            else if (doubleCalc)
                doubleNumber = QLocale().toDouble(str.mid(2));
        }
    }

    auto selection = m_table->selectionModel()->selectedRows();
    for (const auto &s : std::as_const(selection)) {
        QVariant newValue = value;

        if (intCalc || doubleCalc) {
            QVariant oldValue = model->data(index.siblingAtRow(s.row()), Qt::EditRole);
            switch (op) {
            case '+': intCalc ? newValue = oldValue.toInt() + intNumber
                        : newValue = oldValue.toDouble() + doubleNumber; break;
            case '-': intCalc ? newValue = oldValue.toInt() - intNumber
                        : newValue = oldValue.toDouble() - doubleNumber; break;
            case '*': intCalc ? newValue = oldValue.toInt() * intNumber
                        : newValue = oldValue.toDouble() * doubleNumber; break;
            case '/': intCalc ? newValue = oldValue.toInt() / (intNumber ? intNumber : 1)
                        : newValue = oldValue.toDouble() / (!qFuzzyIsNull(doubleNumber)
                                                            ? doubleNumber : 1); break;
            default: newValue = oldValue; break;
            }
        }
        model->setData(index.siblingAtRow(s.row()), newValue);
    }
}

void DocumentDelegate::languageChange()
{
    // these get recreated on the next use with the correct title
    delete m_select_color.data();
    delete m_select_item.data();
}

void DocumentDelegate::setReadOnly(bool ro)
{
    m_read_only = ro;
}

bool DocumentDelegate::isReadOnly() const
{
    return m_read_only;
}

#include "moc_documentdelegate.cpp"
