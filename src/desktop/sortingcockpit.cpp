// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#if defined(Q_OS_WIN)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <shellapi.h>
#  ifdef small
#    undef small
#  endif
#endif
#include <QClipboard>
#include <QDateTime>
#include <QActionGroup>
#include <QMenu>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QListWidget>
#include <QMap>
#include <QKeySequenceEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSet>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#if defined(BS_HAS_QT_MULTIMEDIA)
#  include <QCamera>
#  include <QCameraDevice>
#  include <QImageCapture>
#  include <QMediaCaptureSession>
#  include <QMediaDevices>
#  include <QVideoWidget>
#  include <QVideoSink>
#  include <QVideoFrame>
#endif

#include "bricklink/category.h"
#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/item.h"
#include "bricklink/itemtype.h"
#include "bricklink/lot.h"
#include "bricklink/picture.h"
#include "common/currency.h"
#include "common/actionmanager.h"
#include "common/config.h"
#include "common/document.h"
#include "common/documentmodel.h"
#include "scanner/multipartsegmenter.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/qrcode.h"
#endif
#include "quickaddbar.h"
#if defined(BS_HAS_PHONE_CAMERA)
#include "scanner/phonecamera.h"
#endif
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QStyle>

#include "catalogsidebarwidget.h"
#include "sortingcockpit.h"
#include "cockpitsounds.h"
#include "sortingsoundsdialog.h"
#include "view.h"
#include "view_p.h"
#include "picturewidget.h"
#include "utility/utility.h"
#include "flowlayout.h"

namespace {

constexpr double MultiPartAutoAddThreshold = 0.80;

struct CockpitPalette {
    bool dark = false;
    QString surfaceBg;
    QString cardBg;
    QString cardHoverBg;
    QString border;
    QString textPrimary;
    QString textMuted;
    QString navy;
    QString navyHover;
    QString gold = u"#EEAC28"_qs;
    QString activePillBg;
    QString activePillFg;
    QString goldSoftBg;
    QString activeRowBg;
    QString successBg;
    QString successFg;
    QString warnBg;
    QString warnFg;
};

bool isAppDarkMode()
{
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

CockpitPalette currentPalette()
{
    CockpitPalette p;
    p.dark = isAppDarkMode();
    if (p.dark) {
        p.surfaceBg    = u"#1b1f24"_qs;
        p.cardBg       = u"#22272e"_qs;
        p.cardHoverBg  = u"#2d333b"_qs;
        p.border       = u"#373e47"_qs;
        p.textPrimary  = u"#e6edf3"_qs;
        p.textMuted    = u"#8b949e"_qs;
        p.navy         = u"#0b5b75"_qs;
        p.navyHover    = u"#0e6f8f"_qs;
        p.activePillBg = u"#2d2412"_qs;
        p.activePillFg = u"#ffe49e"_qs;
        p.goldSoftBg   = u"#282215"_qs;
        p.activeRowBg  = u"#163240"_qs;
        p.successBg    = u"#132c1e"_qs;
        p.successFg    = u"#4ade80"_qs;
        p.warnBg       = u"#2d2412"_qs;
        p.warnFg       = u"#fbbf24"_qs;
    } else {
        p.surfaceBg    = u"#f6f8fa"_qs;
        p.cardBg       = u"#ffffff"_qs;
        p.cardHoverBg  = u"#eef3f7"_qs;
        p.border       = u"#dce3ea"_qs;
        p.textPrimary  = u"#0f172a"_qs;
        p.textMuted    = u"#64748b"_qs;
        p.navy         = u"#033d4f"_qs;
        p.navyHover    = u"#055068"_qs;
        p.activePillBg = u"#fef6e4"_qs;
        p.activePillFg = u"#033d4f"_qs;
        p.goldSoftBg   = u"#fef6e4"_qs;
        p.activeRowBg  = u"#e6f1f5"_qs;
        p.successBg    = u"#ecfdf3"_qs;
        p.successFg    = u"#15803d"_qs;
        p.warnBg       = u"#fffbeb"_qs;
        p.warnFg       = u"#b45309"_qs;
    }
    return p;
}

void clearLayout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
}

QString formatCurrency(double val, const QString &ccode)
{
    return Currency::toDisplayString(val, ccode.isEmpty() ? u"USD"_qs : ccode, 2);
}

QPixmap partThumbnailPixmap(const BrickLink::Item *item, const BrickLink::Color *color, const QSize &size)
{
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return {};
    const BrickLink::Color *c = color;
    if (!c && item->itemType() && item->itemType()->hasColors()) {
        const auto known = item->knownColors();
        c = !known.isEmpty() ? known.constFirst() : BrickLink::core()->color(86);
    }
    auto usable = [](const auto &pic) {
        return pic && pic->isValid() && !pic->image().isNull();
    };
    BrickLink::PictureRef pic = BrickLink::core()->pictureCache()->picture(item, c, true);
    // Vintage mold variants never existed in the row's color: fall back to a color they have.
    const BrickLink::Color *fb = View::variantPictureColor(item, c);
    if (!usable(pic) && fb && (fb != c))
        pic = BrickLink::core()->pictureCache()->picture(item, fb, true);
    if (usable(pic))
        return QPixmap::fromImage(pic->image()).scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return {};
}

QIcon colorSwatchIcon(const BrickLink::Color *col)
{
    if (!col)
        return {};
    return QIcon(QPixmap::fromImage(col->sampleImage(14, 14)));
}

} // namespace

// ============================================================================
// CockpitAnalytics
// ============================================================================

CockpitAnalytics CockpitAnalytics::compute(const DocumentModel *model, const QString &activeDrawer, const QStringList &knownDrawers)
{
    CockpitAnalytics result;
    const QString trimmedActive = activeDrawer.trimmed();

    QMap<QString, DrawerStat> drawerMap;
    struct SplitAccum {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        QSet<QString> drawerSet;
        int totalPieces = 0;
    };
    QHash<quintptr, QVector<SplitAccum>> splitBuckets;

    if (model) {
        const auto &lots = model->lots();
        for (const BrickLink::Lot *lot : lots) {
            if (!lot || lot->status() == BrickLink::Status::Exclude)
                continue;
            const int qty = std::max(0, lot->quantity());
            const double weightG = std::max(0.0, lot->totalWeight());
            const double unitPrice = lot->price();
            const double lotValue = (unitPrice > 0.0) ? (unitPrice * qty) : 0.0;
            const bool unpriced = (unitPrice <= 0.0);

            result.totalLots += 1;
            result.totalPieces += qty;
            result.totalWeightGrams += weightG;
            result.totalValue += lotValue;
            if (unpriced)
                result.unpricedLots += 1;

            const QString rem = lot->remarks().trimmed();
            const QString key = rem.isEmpty() ? u"__EMPTY__"_qs : rem;
            auto &ds = drawerMap[key];
            if (ds.key.isEmpty()) {
                ds.key = key;
                ds.label = rem.isEmpty() ? QObject::tr("(No Drawer)") : rem;
            }
            ds.lots += 1;
            ds.pieces += qty;
            ds.weightGrams += weightG;
            ds.value += lotValue;
            if (unpriced)
                ds.unpricedLots += 1;

            if (lot->item()) {
                const quintptr h = reinterpret_cast<quintptr>(lot->item());
                auto &vec = splitBuckets[h];
                bool found = false;
                for (auto &acc : vec) {
                    if (acc.item == lot->item() && acc.color == lot->color()) {
                        acc.drawerSet.insert(ds.label);
                        acc.totalPieces += qty;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    SplitAccum acc;
                    acc.item = lot->item();
                    acc.color = lot->color();
                    acc.drawerSet.insert(ds.label);
                    acc.totalPieces = qty;
                    vec.append(acc);
                }
            }
        }
    }

    for (const QString &known : knownDrawers) {
        const QString k = known.trimmed();
        if (!k.isEmpty() && !drawerMap.contains(k)) {
            DrawerStat ds;
            ds.key = k;
            ds.label = k;
            drawerMap.insert(k, ds);
        }
    }
    if (!trimmedActive.isEmpty() && !drawerMap.contains(trimmedActive)) {
        DrawerStat ds;
        ds.key = trimmedActive;
        ds.label = trimmedActive;
        drawerMap.insert(trimmedActive, ds);
    }

    // Stable natural order: making a drawer Active only highlights it in place, never moves it.
    DrawerStat noDrawerStat;
    const bool hasNoDrawer = drawerMap.contains(u"__EMPTY__"_qs);
    if (hasNoDrawer)
        noDrawerStat = drawerMap.take(u"__EMPTY__"_qs);

    for (auto it = drawerMap.cbegin(); it != drawerMap.cend(); ++it)
        result.drawers.append(it.value());
    std::sort(result.drawers.begin(), result.drawers.end(), [](const DrawerStat &a, const DrawerStat &b) {
        return Utility::naturalCompare(a.key, b.key) == std::strong_ordering::less;
    });

    if (hasNoDrawer)
        result.drawers.append(noDrawerStat);

    for (auto it = splitBuckets.cbegin(); it != splitBuckets.cend(); ++it) {
        for (const auto &acc : it.value()) {
            if (acc.drawerSet.size() >= 2) {
                SplitLotWarning w;
                w.item = acc.item;
                w.color = acc.color;
                w.drawers = acc.drawerSet.values();
                std::sort(w.drawers.begin(), w.drawers.end());
                w.totalPieces = acc.totalPieces;
                result.splitLots.append(w);
            }
        }
    }

    std::sort(result.splitLots.begin(), result.splitLots.end(),
              [](const SplitLotWarning &a, const SplitLotWarning &b) {
                  if (a.totalPieces != b.totalPieces)
                      return a.totalPieces > b.totalPieces;
                  return a.item->id() < b.item->id();
              });

    return result;
}

// ============================================================================
// DrawerRailWidget
// ============================================================================

DrawerRailWidget::DrawerRailWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitDrawerRail"_qs);
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    setMinimumWidth(184);
    setMaximumWidth(260);

    m_rootLayout = new QBoxLayout(QBoxLayout::TopToBottom, this);
    m_rootLayout->setContentsMargins(10, 8, 10, 8);
    m_rootLayout->setSpacing(8);
    auto *root = m_rootLayout;

    m_activeCard = new QFrame(this);
    m_activeCard->setObjectName(u"CockpitActiveDrawerCard"_qs);
    auto *cardLayout = new QVBoxLayout(m_activeCard);
    cardLayout->setContentsMargins(12, 10, 12, 12);
    cardLayout->setSpacing(8);

    auto *caption = new QLabel(tr("ACTIVE DRAWER"), m_activeCard);
    caption->setObjectName(u"CockpitSectionCaption"_qs);

    auto *pillRow = new QHBoxLayout();
    pillRow->setContentsMargins(0, 0, 0, 0);
    pillRow->setSpacing(8);

    m_activeDrawerPill = new QLabel(tr("Not Set"), m_activeCard);
    m_activeDrawerPill->setObjectName(u"CockpitActivePill"_qs);

    m_activeDrawerCount = new QLabel(tr("0 pcs"), m_activeCard);
    m_activeDrawerCount->setObjectName(u"CockpitMutedText"_qs);

    pillRow->addWidget(m_activeDrawerPill, 0);
    pillRow->addStretch(1);
    pillRow->addWidget(m_activeDrawerCount, 0);

    m_newDrawerBtn = new QPushButton(tr("+ New Drawer"), m_activeCard);
    m_newDrawerBtn->setObjectName(u"CockpitPrimaryBtn"_qs);
    m_newDrawerBtn->setCursor(Qt::PointingHandCursor);
    m_newDrawerBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_newDrawerBtn->setToolTip(tr("Start a new drawer (Ctrl+Shift+D)"));
    connect(m_newDrawerBtn, &QPushButton::clicked, this, &DrawerRailWidget::newDrawerRequested);

    cardLayout->addWidget(caption);
    cardLayout->addLayout(pillRow);
    cardLayout->addWidget(m_newDrawerBtn);

    root->addWidget(m_activeCard, 0);

    m_listHeader = new QLabel(tr("DRAWERS IN FILE"), this);
    m_listHeader->setObjectName(u"CockpitSectionCaption"_qs);
    root->addWidget(m_listHeader, 0);

    m_dropHint = new QLabel(tr("Click to filter · Drop a part onto a drawer"), this);
    m_dropHint->setObjectName(u"CockpitMutedText"_qs);
    m_dropHint->setWordWrap(true);
    root->addWidget(m_dropHint, 0);

    m_listScroll = new QScrollArea(this);
    m_listScroll->setObjectName(u"CockpitRailScroll"_qs);
    m_listScroll->setWidgetResizable(true);
    m_listScroll->setFrameShape(QFrame::NoFrame);
    m_listScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_listContainer = new QWidget(m_listScroll);
    m_listContainer->setObjectName(u"CockpitRailContainer"_qs);
    m_listLayout = new QBoxLayout(QBoxLayout::TopToBottom, m_listContainer);
    m_listLayout->setContentsMargins(0, 0, 0, 0);
    m_listLayout->setSpacing(4);
    m_listScroll->setWidget(m_listContainer);

    root->addWidget(m_listScroll, 1);

    applyTheme();
    refresh();
}

void DrawerRailWidget::setHorizontalMode(bool horizontal)
{
    if (m_horizontalMode == horizontal)
        return;
    m_horizontalMode = horizontal;
    if (horizontal) {
        setMinimumWidth(0);
        setMaximumWidth(QWIDGETSIZE_MAX);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    } else {
        setMinimumWidth(184);
        setMaximumWidth(260);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    }
    if (m_rootLayout)
        m_rootLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (m_listHeader)
        m_listHeader->setVisible(!horizontal);
    if (m_dropHint)
        m_dropHint->setVisible(!horizontal);
    if (m_listLayout)
        m_listLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (m_listScroll) {
        m_listScroll->setHorizontalScrollBarPolicy(horizontal ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
        m_listScroll->setVerticalScrollBarPolicy(horizontal ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    }
    for (auto *btn : std::as_const(m_drawerButtons)) {
        if (btn)
            btn->setSizePolicy(horizontal ? QSizePolicy::Fixed : QSizePolicy::Preferred, QSizePolicy::Fixed);
    }
}

void DrawerRailWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

void DrawerRailWidget::applyTheme()
{
    const int darkNow = isAppDarkMode() ? 1 : 0;
    if (m_applyingTheme || m_lastThemeDark == darkNow)
        return;
    m_applyingTheme = true;
    m_lastThemeDark = darkNow;

    const auto p = currentPalette();
    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitDrawerRail {
            background: %1;
            border-right: 1px solid %4;
        }
        QFrame#CockpitActiveDrawerCard {
            background: %2;
            border: 1px solid %4;
            border-radius: 10px;
        }
        QLabel#CockpitSectionCaption {
            color: %6;
            font-size: 10px;
            font-weight: 700;
            letter-spacing: 0.8px;
        }
        QLabel#CockpitActivePill {
            background: %9;
            color: %12;
            border: 1.5px solid %8;
            border-radius: 6px;
            padding: 3px 10px;
            font-size: 13px;
            font-weight: 800;
        }
        QLabel#CockpitMutedText {
            color: %6;
            font-size: 11px;
            font-weight: 600;
        }
        QPushButton#CockpitPrimaryBtn {
            background: %7;
            color: #ffffff;
            border: none;
            border-radius: 7px;
            padding: 7px 12px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitPrimaryBtn:hover {
            background: %10;
        }
        QScrollArea#CockpitRailScroll, QWidget#CockpitRailContainer {
            background: transparent;
        }
        QPushButton[cockpitRow="true"] {
            text-align: left;
            background: transparent;
            color: %5;
            border: 1px solid transparent;
            border-radius: 8px;
            padding: 7px 10px;
            font-size: 12px;
        }
        QPushButton[cockpitRow="true"]:hover {
            background: %3;
        }
        QPushButton[cockpitRow="true"][activeDrawer="true"] {
            background: %2;
            border: 1px solid %4;
            border-left: 3px solid %8;
        }
        QPushButton[cockpitRow="true"][selected="true"] {
            background: %11;
            border: 1px solid %7;
            font-weight: 700;
        }
        QPushButton[cockpitRow="true"][dropHover="true"] {
            background: %9;
            border: 2px solid %8;
            color: %12;
            font-weight: 700;
        }
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold, p.activePillBg, p.navyHover, p.activeRowBg, p.activePillFg));

    m_applyingTheme = false;
}

void DrawerRailWidget::disconnectModel()
{
    for (const auto &c : std::as_const(m_modelConns))
        disconnect(c);
    m_modelConns.clear();
    m_model = nullptr;
}

void DrawerRailWidget::attach(View *view)
{
    disconnectModel();
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);

    m_view = view;
    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &) { scheduleRefresh(); });
        connect(m_view, &View::drawerFilterChanged, this, [this](const QString &, bool) { scheduleRefresh(); });
        if (m_model) {
            auto sched = [this]() { scheduleRefresh(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
    }
    refresh();
}

void DrawerRailWidget::scheduleRefresh()
{
    if (m_refreshPending)
        return;
    m_refreshPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_refreshPending = false;
        refresh();
    });
}

void DrawerRailWidget::refresh()
{
    const QString activeDrawer = m_view ? m_view->activeDrawer() : QString();
    const bool filterActive = m_view && m_view->hasDrawerFilter();
    const QString currentFilter = m_view ? m_view->drawerFilter() : QString();

    const auto analytics = CockpitAnalytics::compute(m_model, activeDrawer, m_view ? m_view->knownDrawers() : QStringList());

    int activePieces = 0;
    for (const auto &ds : analytics.drawers) {
        if (!activeDrawer.isEmpty() && ds.key == activeDrawer) {
            activePieces = ds.pieces;
            break;
        }
    }
    m_activeDrawerPill->setText(activeDrawer.isEmpty() ? tr("Not Set") : activeDrawer);
    m_activeDrawerCount->setText(tr("%1 pcs").arg(activePieces));
    m_newDrawerBtn->setEnabled(m_view != nullptr);

    m_drawerButtons.clear();
    clearLayout(m_listLayout);

    {
        auto *allBtn = new QPushButton(m_listContainer);
        allBtn->setProperty("cockpitRow", true);
        allBtn->setProperty("selected", !filterActive);
        allBtn->setSizePolicy(m_horizontalMode ? QSizePolicy::Fixed : QSizePolicy::Preferred, QSizePolicy::Fixed);
        allBtn->setCursor(Qt::PointingHandCursor);
        auto lotLabel = [](int n) { return (n == 1) ? tr("1 lot") : tr("%1 lots").arg(n); };
        allBtn->setText(tr("All Drawers\n%1 · %2 pcs")
                            .arg(lotLabel(analytics.totalLots))
                            .arg(analytics.totalPieces));
        connect(allBtn, &QPushButton::clicked, this, [this]() {
            if (m_view)
                m_view->clearDrawerFilter();
        });
        m_listLayout->addWidget(allBtn);
    }

    auto drawersList = analytics.drawers;
    if (!activeDrawer.isEmpty()) {
        bool foundActive = false;
        for (const auto &ds : std::as_const(drawersList)) {
            if (ds.key == activeDrawer) {
                foundActive = true;
                break;
            }
        }
        if (!foundActive) {
            decltype(analytics.drawers)::value_type emptyActive;
            emptyActive.key = activeDrawer;
            emptyActive.label = activeDrawer;
            drawersList.append(emptyActive);
        }
    }

    auto lotLabelRow = [](int n) { return (n == 1) ? tr("1 lot") : tr("%1 lots").arg(n); };
    for (const auto &ds : std::as_const(drawersList)) {
        const bool isActive = !activeDrawer.isEmpty() && (ds.key == activeDrawer);
        const bool isSelected = filterActive && (currentFilter == ds.key);

        auto *rowBtn = new QPushButton(m_listContainer);
        rowBtn->setProperty("cockpitRow", true);
        rowBtn->setProperty("activeDrawer", isActive);
        rowBtn->setProperty("selected", isSelected);
        rowBtn->setSizePolicy(m_horizontalMode ? QSizePolicy::Fixed : QSizePolicy::Preferred, QSizePolicy::Fixed);
        rowBtn->setCursor(Qt::PointingHandCursor);

        const QString titleLine = isActive ? tr("%1  ● Active").arg(ds.label) : ds.label;
        rowBtn->setText(QStringLiteral("%1\n%2 · %3 pcs")
                            .arg(titleLine)
                            .arg(lotLabelRow(ds.lots))
                            .arg(ds.pieces));
        const QString key = ds.key;
        const bool isNamed = (key != u"__EMPTY__"_qs);
        rowBtn->setToolTip(isNamed
            ? tr("Click to filter to %1 (also sets %1 as Active Drawer)\nDrop any part here to add it directly to %1").arg(ds.label)
            : tr("Click to filter to items without a drawer"));
        if (isNamed) {
            rowBtn->setAcceptDrops(true);
            rowBtn->setProperty("drawerKey", key);
            rowBtn->setProperty("normalText", rowBtn->text());
            rowBtn->installEventFilter(this);
            m_drawerButtons.insert(key, rowBtn);
        }
        connect(rowBtn, &QPushButton::clicked, this, [this, key, isNamed]() {
            if (!m_view)
                return;
            if (isNamed)
                m_view->setActiveDrawer(key);
            m_view->setDrawerFilter(key);
        });
        m_listLayout->addWidget(rowBtn);
    }

    m_listLayout->addStretch(1);
    if (m_listContainer)
        m_listContainer->updateGeometry();
}

QPushButton *DrawerRailWidget::drawerRowButton(const QString &drawerKey) const
{
    return m_drawerButtons.value(drawerKey, nullptr);
}

bool DrawerRailWidget::eventFilter(QObject *watched, QEvent *event)
{
    auto *btn = qobject_cast<QPushButton *>(watched);
    if (!btn || !btn->property("drawerKey").isValid())
        return QFrame::eventFilter(watched, event);

    const QString key = btn->property("drawerKey").toString();
    auto setDropHover = [](QPushButton *b, bool on, const QString &k) {
        if (b->property("dropHover").toBool() == on)
            return;
        b->setProperty("dropHover", on);
        if (on)
            b->setText(tr("⬇ Drop into %1").arg(k));
        else
            b->setText(b->property("normalText").toString());
        b->style()->unpolish(b);
        b->style()->polish(b);
        b->update();
    };

    switch (event->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove: {
        auto *de = static_cast<QDragMoveEvent *>(event);
        if (CockpitItemDrag::hasPayload(de->mimeData())) {
            de->setDropAction(Qt::CopyAction);
            de->accept();
            setDropHover(btn, true, key);
            return true;
        }
        break;
    }
    case QEvent::DragLeave:
        setDropHover(btn, false, key);
        return true;
    case QEvent::Drop: {
        auto *de = static_cast<QDropEvent *>(event);
        setDropHover(btn, false, key);
        const auto payload = CockpitItemDrag::decode(de->mimeData());
        if (payload.isValid()) {
            de->setDropAction(Qt::CopyAction);
            de->accept();
            emit partDroppedOnDrawer(payload.item, payload.color, key);
            return true;
        }
        de->ignore();
        return true;
    }
    default:
        break;
    }
    return QFrame::eventFilter(watched, event);
}

// ============================================================================
// CockpitTopBar (Slim v6 Top Bar)
// ============================================================================

CockpitTopBar::CockpitTopBar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitTopBar"_qs);
    setFrameShape(QFrame::NoFrame);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_headerBar = new QFrame(this);
    m_headerBar->setObjectName(u"CockpitHeaderBar"_qs);
    auto *hLayout = new QHBoxLayout(m_headerBar);
    hLayout->setContentsMargins(6, 3, 6, 3);
    hLayout->setSpacing(4);

    m_brandBadge = new QLabel(tr("SORTING COCKPIT v2.9"), m_headerBar);
    m_brandBadge->setObjectName(u"CockpitBrandBadge"_qs);

    m_docTitleEdit = new QLineEdit(tr("Untitled"), m_headerBar);
    m_docTitleEdit->setObjectName(u"CockpitDocTitle"_qs);
    m_docTitleEdit->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_docTitleEdit->setMinimumWidth(36);
    m_docTitleEdit->setFrame(false);
    m_docTitleEdit->setAccessibleName(tr("File title"));
    m_docTitleEdit->setPlaceholderText(tr("Untitled"));
    connect(m_docTitleEdit, &QLineEdit::editingFinished, this, [this]() {
        if (!m_view || !m_view->document())
            return;
        const QString text = m_docTitleEdit->text().trimmed();
        if (!text.isEmpty() && (text != m_view->document()->title()))
            m_view->document()->setTitle(text);
        refreshSummary();
    });

    m_quickAddToggleBtn = new QToolButton(m_headerBar);
    m_quickAddToggleBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_quickAddToggleBtn->setCheckable(true);
    m_quickAddToggleBtn->setChecked(false);
    m_quickAddToggleBtn->setCursor(Qt::PointingHandCursor);
    m_quickAddToggleBtn->setText(tr("+ Add"));
    m_quickAddToggleBtn->setToolTip(tr("Show/hide manual Quick-Add bar (Ctrl+K)"));
    connect(m_quickAddToggleBtn, &QToolButton::toggled, this, &CockpitTopBar::quickAddToggled);

    m_columnsBtn = new QToolButton(m_headerBar);
    m_columnsBtn->setObjectName(u"CockpitColumnsBtn"_qs);
    m_columnsBtn->setProperty("cockpitGhost", true);
    m_columnsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_columnsBtn->setCursor(Qt::PointingHandCursor);
    m_columnsBtn->setText(tr("Columns"));
    m_columnsBtn->setToolTip(tr("Load Column Layout"));
    m_columnsBtn->setAccessibleName(tr("Load Column Layout"));
    m_columnsBtn->setPopupMode(QToolButton::InstantPopup);
    if (auto *loadAction = ActionManager::inst()->qAction("view_column_layout_load"))
        m_columnsBtn->setMenu(loadAction->menu());

    m_summaryPill = new QLabel(tr("0 lots · 0 pcs · 0.0 oz"), m_headerBar);
    m_summaryPill->setObjectName(u"CockpitSummaryPill"_qs);
    m_summaryPill->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_layoutsBtn = new QToolButton(m_headerBar);
    m_layoutsBtn->setObjectName(u"CockpitLayoutsBtn"_qs);
    m_layoutsBtn->setProperty("cockpitGhost", true);
    m_layoutsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_layoutsBtn->setCursor(Qt::PointingHandCursor);
    m_layoutsBtn->setText(tr("Layouts"));
    m_layoutsBtn->setToolTip(tr("1-click workspace layouts & saved custom layouts"));
    m_layoutsBtn->setAccessibleName(tr("Layouts"));
    m_layoutsBtn->setPopupMode(QToolButton::InstantPopup);

    m_panelsBtn = new QToolButton(m_headerBar);
    m_panelsBtn->setObjectName(u"CockpitPanelsBtn"_qs);
    m_panelsBtn->setProperty("cockpitGhost", true);
    m_panelsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_panelsBtn->setCursor(Qt::PointingHandCursor);
    m_panelsBtn->setText(tr("Panels"));
    m_panelsBtn->setToolTip(tr("Show or hide dockable panels"));
    m_panelsBtn->setAccessibleName(tr("Panels"));
    m_panelsBtn->setPopupMode(QToolButton::InstantPopup);

    m_optionsBtn = new QToolButton(m_headerBar);
    m_optionsBtn->setObjectName(u"CockpitOptionsBtn"_qs);
    m_optionsBtn->setProperty("cockpitGhost", true);
    m_optionsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_optionsBtn->setCursor(Qt::PointingHandCursor);
    m_optionsBtn->setText(tr("Options"));
    m_optionsBtn->setToolTip(tr("Sorting options"));
    m_optionsBtn->setAccessibleName(tr("Options"));
    m_optionsBtn->setPopupMode(QToolButton::InstantPopup);

    m_helpBtn = new QToolButton(m_headerBar);
    m_helpBtn->setObjectName(u"CockpitHelpBtn"_qs);
    m_helpBtn->setProperty("cockpitGhost", true);
    m_helpBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_helpBtn->setCheckable(true);
    m_helpBtn->setChecked(false);
    m_helpBtn->setCursor(Qt::PointingHandCursor);
    m_helpBtn->setText(u"?"_qs);
    m_helpBtn->setToolTip(tr("Click-to-Explain Help Mode (F1)"));
    m_helpBtn->setAccessibleName(tr("Help"));
    connect(m_helpBtn, &QToolButton::toggled, this, &CockpitTopBar::helpModeToggled);

    m_inspectorBtn = new QToolButton(m_headerBar);
    m_inspectorBtn->setObjectName(u"CockpitInspectorBtn"_qs);
    m_inspectorBtn->setProperty("cockpitGhost", true);
    m_inspectorBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_inspectorBtn->setCheckable(true);
    m_inspectorBtn->setChecked(true);
    m_inspectorBtn->setCursor(Qt::PointingHandCursor);
    m_inspectorBtn->setText(tr("Inspector"));
    connect(m_inspectorBtn, &QToolButton::toggled, this, &CockpitTopBar::inspectorToggled);

    m_classicViewBtn = new QToolButton(m_headerBar);
    m_classicViewBtn->setObjectName(u"CockpitClassicBtn"_qs);
    m_classicViewBtn->setProperty("cockpitGhost", true);
    m_classicViewBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_classicViewBtn->setCursor(Qt::PointingHandCursor);
    m_classicViewBtn->setText(tr("← Classic"));
    m_classicViewBtn->setToolTip(tr("Return to Classic BrickStore layout (Ctrl+Shift+K)"));
    connect(m_classicViewBtn, &QToolButton::clicked, this, &CockpitTopBar::classicViewRequested);

    m_phoneQrBtn = new QToolButton(m_headerBar);
    m_phoneQrBtn->setObjectName(u"CockpitPhoneQrBtn"_qs);
    m_phoneQrBtn->setMinimumWidth(116);
    m_phoneQrBtn->setCursor(Qt::PointingHandCursor);
    m_phoneQrBtn->setText(tr("Phone QR"));
    m_phoneQrBtn->setToolTip(tr("Show Phone Camera QR code or manage phone connection"));
    connect(m_phoneQrBtn, &QToolButton::clicked, this, &CockpitTopBar::showPhoneQrPopover);

    m_autoAddBtn = new QToolButton(m_headerBar);
    m_autoAddBtn->setObjectName(u"CockpitTopAutoAddBtn"_qs);
    m_autoAddBtn->setCheckable(true);
    m_autoAddBtn->setCursor(Qt::PointingHandCursor);
    m_autoAddBtn->setText(tr("Auto-Add: OFF"));
    m_autoAddBtn->setToolTip(tr("Automatically add recognized phone scans to the active drawer"));
    connect(m_autoAddBtn, &QToolButton::toggled, this, [this](bool on) {
        m_autoAddBtn->setText(on ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
        if (m_quickAddBar && (m_quickAddBar->isAutoAddOnScan() != on))
            m_quickAddBar->setAutoAddOnScan(on);
    });

    hLayout->addWidget(m_brandBadge, 0);
    hLayout->addWidget(m_docTitleEdit, 1);
    hLayout->addWidget(m_quickAddToggleBtn, 0);
    hLayout->addWidget(m_columnsBtn, 0);
    hLayout->addWidget(m_phoneQrBtn, 0);
    hLayout->addWidget(m_autoAddBtn, 0);
    hLayout->addWidget(m_summaryPill, 0);
    hLayout->addWidget(m_layoutsBtn, 0);
    hLayout->addWidget(m_panelsBtn, 0);
    hLayout->addWidget(m_optionsBtn, 0);
    hLayout->addWidget(m_helpBtn, 0);
    hLayout->addWidget(m_inspectorBtn, 0);
    hLayout->addWidget(m_classicViewBtn, 0);

    outer->addWidget(m_headerBar, 0);

    // v2.9: 1-time dismissible First-Run Welcome Strip
    m_welcomeStrip = new QFrame(this);
    m_welcomeStrip->setObjectName(u"CockpitWelcomeStrip"_qs);
    auto *wLay = new QHBoxLayout(m_welcomeStrip);
    wLay->setContentsMargins(12, 4, 12, 4);
    wLay->setSpacing(8);

    auto *wLbl = new QLabel(
        tr("Welcome to Sorting Cockpit v2.9 — pick a preset in Layouts, or click ? for a 60-sec guided tour."),
        m_welcomeStrip);
    wLbl->setObjectName(u"CockpitWelcomeLabel"_qs);
    wLay->addWidget(wLbl, 1);

    auto *wTourBtn = new QToolButton(m_welcomeStrip);
    wTourBtn->setObjectName(u"CockpitWelcomeTourBtn"_qs);
    wTourBtn->setText(tr("Start Tour"));
    wTourBtn->setCursor(Qt::PointingHandCursor);
    connect(wTourBtn, &QToolButton::clicked, this, [this]() {
        dismissWelcomeStrip();
        emit startTourRequested();
    });
    wLay->addWidget(wTourBtn, 0);

    auto *wCloseBtn = new QToolButton(m_welcomeStrip);
    wCloseBtn->setObjectName(u"CockpitWelcomeDismissBtn"_qs);
    wCloseBtn->setText(u"×"_qs);
    wCloseBtn->setToolTip(tr("Dismiss welcome tip"));
    wCloseBtn->setCursor(Qt::PointingHandCursor);
    connect(wCloseBtn, &QToolButton::clicked, this, &CockpitTopBar::dismissWelcomeStrip);
    wLay->addWidget(wCloseBtn, 0);

    m_welcomeStrip->setVisible(!isWelcomeStripDismissed());
    outer->addWidget(m_welcomeStrip, 0);

    applyTheme();
}

void CockpitTopBar::dismissWelcomeStrip()
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/WelcomeDismissed"_qs, true);
    if (m_welcomeStrip)
        m_welcomeStrip->setVisible(false);
}

bool CockpitTopBar::isWelcomeStripDismissed() const
{
    return Config::inst()->value(u"MainWindow/SortingCockpit/WelcomeDismissed"_qs, false).toBool();
}

bool CockpitTopBar::isLightPalette(const QPalette &pal)
{
    return pal.color(QPalette::Window).lightness() > 128;
}

QString CockpitTopBar::windowsFirewallRuleCommand(const QString &exePath)
{
    const QString nativeExe = QDir::toNativeSeparators(exePath.trimmed());
    return u"advfirewall firewall add rule name=\"BrickStore Phone Camera (Private)\" dir=in action=allow program=\""_qs
           + nativeExe
           + u"\" profile=private enable=yes"_qs;
}

void CockpitTopBar::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

void CockpitTopBar::applyTheme()
{
    const int darkNow = isAppDarkMode() ? 1 : 0;
    if (m_applyingTheme || m_lastThemeDark == darkNow)
        return;
    m_applyingTheme = true;
    m_lastThemeDark = darkNow;

    const auto p = currentPalette();
    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitHeaderBar {
            background: %2;
            border-bottom: 1px solid %4;
        }
        QFrame#CockpitWelcomeStrip {
            background: %3;
            border-bottom: 1px solid %4;
        }
        QLabel#CockpitWelcomeLabel {
            color: %5;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitWelcomeTourBtn {
            background: #EEAC28;
            color: #111827;
            border: 1px solid #d4961a;
            border-radius: 5px;
            padding: 2px 8px;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton#CockpitWelcomeTourBtn:hover {
            background: #f5bf4f;
        }
        QToolButton#CockpitWelcomeDismissBtn {
            background: transparent;
            color: %6;
            border: none;
            font-size: 14px;
            font-weight: 700;
            padding: 0 4px;
        }
        QToolButton#CockpitWelcomeDismissBtn:hover {
            color: %5;
        }
        QLabel#CockpitBrandBadge {
            background: %7;
            color: %8;
            border-radius: 5px;
            padding: 3px 8px;
            font-size: 10px;
            font-weight: 800;
            letter-spacing: 0.7px;
        }
        QLineEdit#CockpitDocTitle {
            color: %5;
            background: transparent;
            border: 1px solid transparent;
            border-radius: 5px;
            padding: 2px 6px;
            font-size: 13px;
            font-weight: 700;
        }
        QLineEdit#CockpitDocTitle:hover {
            border-color: %4;
            background: %1;
        }
        QLineEdit#CockpitDocTitle:focus {
            border-color: %8;
            background: %1;
        }
        QLabel#CockpitSummaryPill {
            background: %1;
            color: %6;
            border: 1px solid %4;
            border-radius: 11px;
            padding: 2px 7px;
            font-size: 10px;
            font-weight: 600;
        }
        QToolButton#CockpitGhostBtn, QToolButton[cockpitGhost="true"] {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 3px 7px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitLayoutsBtn::menu-indicator, QToolButton#CockpitPanelsBtn::menu-indicator, QToolButton#CockpitOptionsBtn::menu-indicator, QToolButton#CockpitColumnsBtn::menu-indicator, QToolButton#CockpitSoundsMenuBtn::menu-indicator {
            image: none;
            width: 0px;
        }
        QToolButton#CockpitGhostBtn:hover, QToolButton[cockpitGhost="true"]:hover {
            background: %3;
        }
        QToolButton#CockpitGhostBtn:checked, QToolButton[cockpitGhost="true"]:checked, QToolButton#CockpitTopAutoAddBtn:checked {
            background: %7;
            color: #ffffff;
            border-color: %7;
        }
        QToolButton#CockpitPhoneQrBtn, QToolButton#CockpitTopAutoAddBtn {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 3px 7px;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton#CockpitPhoneQrBtn:hover, QToolButton#CockpitTopAutoAddBtn:hover {
            background: %3;
        }
        QToolButton#CockpitPhoneQrBtn[connected="true"] {
            background: #143627;
            color: #4ade80;
            border-color: #22c55e;
        }
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold));

    m_applyingTheme = false;
}

void CockpitTopBar::disconnectModel()
{
    for (const auto &c : std::as_const(m_modelConns))
        disconnect(c);
    m_modelConns.clear();
    m_model = nullptr;
}

void CockpitTopBar::attach(View *view, QuickAddBar *quickAddBar)
{
    disconnectModel();
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    if (m_quickAddBar)
        disconnect(m_quickAddBar, nullptr, this, nullptr);

    m_view = view;
    m_quickAddBar = quickAddBar;

    if (m_quickAddBar) {
        auto syncPhonePill = [this](bool /*running*/, bool connected, const QString & /*status*/, bool /*err*/) {
            if (!m_phoneQrBtn)
                return;
            m_phoneQrBtn->setProperty("connected", connected);
            m_phoneQrBtn->setText(connected ? tr("• Phone Connected") : tr("Phone QR"));
            m_phoneQrBtn->style()->unpolish(m_phoneQrBtn);
            m_phoneQrBtn->style()->polish(m_phoneQrBtn);
            if (connected)
                dismissPhoneQrPopover();
        };
        connect(m_quickAddBar, &QuickAddBar::phoneCameraStateChanged, this, syncPhonePill);
        syncPhonePill(m_quickAddBar->isPhoneCameraRunning(), m_quickAddBar->isPhoneConnected(),
                      m_quickAddBar->phoneStatusText(), m_quickAddBar->phoneStatusIsError());

        auto syncAutoAdd = [this](bool on) {
            if (!m_autoAddBtn)
                return;
            m_autoAddBtn->blockSignals(true);
            m_autoAddBtn->setChecked(on);
            m_autoAddBtn->setText(on ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
            m_autoAddBtn->blockSignals(false);
        };
        connect(m_quickAddBar, &QuickAddBar::autoAddOnScanChanged, this, syncAutoAdd);
        syncAutoAdd(m_quickAddBar->isAutoAddOnScan());
    }

    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::windowTitleChanged, this, [this]() { scheduleRefreshSummary(); });
        if (m_model) {
            auto sched = [this]() { scheduleRefreshSummary(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::layoutChanged, this, sched));
        }
    }

    refreshSummary();
}

void CockpitTopBar::scheduleRefreshSummary()
{
    if (m_summaryPending)
        return;
    m_summaryPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_summaryPending = false;
        refreshSummary();
    });
}

void CockpitTopBar::setHelpModeActive(bool active)
{
    if (m_helpBtn && m_helpBtn->isChecked() != active) {
        const QSignalBlocker b(m_helpBtn);
        m_helpBtn->setChecked(active);
    }
}

void CockpitTopBar::setInspectorOpen(bool open)
{
    m_inspectorBtn->blockSignals(true);
    m_inspectorBtn->setChecked(open);
    m_inspectorBtn->blockSignals(false);
}

void CockpitTopBar::setQuickAddExpanded(bool expanded)
{
    if (!m_quickAddToggleBtn)
        return;
    m_quickAddToggleBtn->blockSignals(true);
    m_quickAddToggleBtn->setChecked(expanded);
    m_quickAddToggleBtn->blockSignals(false);
}

bool CockpitTopBar::isQuickAddExpanded() const
{
    return m_quickAddToggleBtn && m_quickAddToggleBtn->isChecked();
}

void CockpitTopBar::dismissPhoneQrPopover()
{
    if (m_phoneQrPopover) {
        m_phoneQrPopover->close();
        m_phoneQrPopover = nullptr;
    }
}

QString CockpitTopBar::windowsFirewallElevatedArguments(const QString &exePath)
{
    return u"/c netsh advfirewall firewall delete rule name=\"BrickStore Phone Camera (Private)\" >nul 2>&1 & netsh "_qs
           + windowsFirewallRuleCommand(exePath);
}

void CockpitTopBar::requestWindowsFirewallRule()
{
    ++m_firewallLaunchCount;
    const QString args = windowsFirewallElevatedArguments(QCoreApplication::applicationFilePath());
    if (m_firewallLauncherForTest) {
        m_firewallLauncherForTest(args);
        return;
    }
#if defined(Q_OS_WIN)
    // Elevated launch, deferred out of the popup's click handler. Works whether the
    // user approves or cancels UAC; the Phone QR popup may already be gone by now.
    const std::wstring wArgs = args.toStdWString();
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    sei.hwnd = nullptr;
    sei.lpVerb = L"runas";
    sei.lpFile = L"cmd.exe";
    sei.lpParameters = wArgs.c_str();
    sei.nShow = SW_HIDE;
    const bool launched = ::ShellExecuteExW(&sei);
    if (launched && m_phoneQrBtn)
        m_phoneQrBtn->setToolTip(tr("Firewall rule prompt opened — approve UAC to allow your phone on Wi-Fi."));
    if (!launched) {
        const DWORD err = ::GetLastError();
        if (m_phoneQrBtn) {
            m_phoneQrBtn->setToolTip(err == ERROR_CANCELLED
                ? tr("Firewall prompt was cancelled — your phone may be blocked on Wi-Fi.")
                : tr("Could not open the firewall prompt."));
        }
    }
#endif
#if !defined(Q_OS_WIN)
    if (m_phoneQrBtn)
        m_phoneQrBtn->setToolTip(tr("Firewall rule prompt opened — approve UAC to allow your phone on Wi-Fi."));
#endif
}

void CockpitTopBar::showPhoneQrPopover()
{
    if (m_phoneQrPopover && m_phoneQrPopover->isVisible()) {
        dismissPhoneQrPopover();
        return;
    }
    if (m_quickAddBar && !m_quickAddBar->isPhoneCameraRunning())
        m_quickAddBar->startPhoneCameraServer();

    const bool isLight = isLightPalette(palette());
    auto *pop = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    pop->setObjectName(u"CockpitPhoneQrPopover"_qs);
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setFixedWidth(296);
    if (isLight) {
        pop->setStyleSheet(
            u"QFrame#CockpitPhoneQrPopover { background: #ffffff; color: #1f2328; border: 1.5px solid #033D4F; border-radius: 10px; } "
            u"QLabel { color: #24292f; font-size: 11px; } "
            u"QLabel#CockpitPhoneQrTitle { color: #033D4F; font-size: 12px; font-weight: 700; } "
            u"QLabel#CockpitPhoneQrTipLabel { color: #7c4a03; background: #fff8e6; border: 1px solid #eab308; border-radius: 6px; padding: 5px 7px; font-size: 10.5px; } "
            u"QLabel#CockpitPhoneQrWifiNote { color: #57606a; font-size: 10px; } "
            u"QLabel#CockpitPhoneQrFirewallStatus { color: #0f766e; font-size: 10px; font-weight: 600; } "
            u"QLineEdit { background: #f6f8fa; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; padding: 4px 6px; font-size: 10px; } "
            u"QPushButton { background: #f6f8fa; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: 600; } "
            u"QPushButton:hover { border-color: #033D4F; color: #033D4F; } "
            u"QPushButton#CockpitPhoneQrFirewallBtn { background: #033D4F; color: #ffffff; border-color: #033D4F; } "
            u"QPushButton#CockpitPhoneQrFirewallBtn:hover { background: #05526a; }"_qs);
    } else {
        pop->setStyleSheet(
            u"QFrame#CockpitPhoneQrPopover { background: #1c2128; color: #e6edf3; border: 1px solid #373e47; border-radius: 10px; } "
            u"QLabel { color: #c9d1d9; font-size: 11px; } "
            u"QLabel#CockpitPhoneQrTitle { color: #ffffff; font-size: 12px; font-weight: 700; } "
            u"QLabel#CockpitPhoneQrTipLabel { color: #fde68a; background: #261e0e; border: 1px solid #594418; border-radius: 6px; padding: 5px 7px; font-size: 10.5px; } "
            u"QLabel#CockpitPhoneQrWifiNote { color: #8b949e; font-size: 10px; } "
            u"QLabel#CockpitPhoneQrFirewallStatus { color: #4ade80; font-size: 10px; font-weight: 600; } "
            u"QLineEdit { background: #0d1117; color: #c9d1d9; border: 1px solid #30363d; border-radius: 6px; padding: 4px 6px; font-size: 10px; } "
            u"QPushButton { background: #262c34; color: #e6edf3; border: 1px solid #373e47; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: 600; } "
            u"QPushButton:hover { background: #30363d; } "
            u"QPushButton#CockpitPhoneQrFirewallBtn { background: #033D4F; color: #ffffff; border-color: #1a7f8a; } "
            u"QPushButton#CockpitPhoneQrFirewallBtn:hover { background: #05526a; }"_qs);
    }

    auto *lay = new QVBoxLayout(pop);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(7);

    auto *title = new QLabel(tr("Scan QR with Phone Camera"), pop);
    title->setObjectName(u"CockpitPhoneQrTitle"_qs);
    title->setAlignment(Qt::AlignCenter);
    lay->addWidget(title);

    // Mode toggle: Cloud Relay | Local Wi-Fi
    auto *modeRow = new QHBoxLayout();
    modeRow->setSpacing(4);
    auto *relayModeBtn = new QPushButton(tr("Cloud Relay"), pop);
    relayModeBtn->setObjectName(u"CockpitPhoneQrRelayModeBtn"_qs);
    relayModeBtn->setCheckable(true);
    auto *localModeBtn = new QPushButton(tr("Local Wi-Fi"), pop);
    localModeBtn->setObjectName(u"CockpitPhoneQrLocalModeBtn"_qs);
    localModeBtn->setCheckable(true);
    const QString modeBtnCss = isLight
        ? u"QPushButton { padding: 4px 8px; font-size: 10.5px; } QPushButton:checked { background: #033D4F; color: #ffffff; border-color: #033D4F; }"_qs
        : u"QPushButton { padding: 4px 8px; font-size: 10.5px; } QPushButton:checked { background: #033D4F; color: #EEAC28; border-color: #EEAC28; }"_qs;
    relayModeBtn->setStyleSheet(modeBtnCss);
    localModeBtn->setStyleSheet(modeBtnCss);
    modeRow->addWidget(relayModeBtn, 1);
    modeRow->addWidget(localModeBtn, 1);
    lay->addLayout(modeRow);

    auto *relayStatusLbl = new QLabel(pop);
    relayStatusLbl->setObjectName(u"CockpitPhoneQrRelayStatus"_qs);
    relayStatusLbl->setWordWrap(true);
    relayStatusLbl->setAlignment(Qt::AlignCenter);
    lay->addWidget(relayStatusLbl);

    auto *relayUrlWrap = new QWidget(pop);
    relayUrlWrap->setObjectName(u"CockpitPhoneQrRelayUrlWrap"_qs);
    auto *relayUrlRow = new QHBoxLayout(relayUrlWrap);
    relayUrlRow->setContentsMargins(0, 0, 0, 0);
    relayUrlRow->setSpacing(4);
    auto *relayUrlEdit = new QLineEdit(pop);
    relayUrlEdit->setObjectName(u"CockpitPhoneQrRelayUrlEdit"_qs);
    relayUrlEdit->setPlaceholderText(u"https://brickstore-cam-staging.gbl.rocks"_qs);
#if defined(BS_HAS_PHONE_CAMERA)
    if (m_quickAddBar)
        relayUrlEdit->setText(m_quickAddBar->phoneRelayUrl());
#endif
    auto *relaySaveBtn = new QPushButton(tr("Save"), pop);
    relaySaveBtn->setObjectName(u"CockpitPhoneQrRelaySaveBtn"_qs);
    relayUrlRow->addWidget(relayUrlEdit, 1);
    relayUrlRow->addWidget(relaySaveBtn, 0);
    lay->addWidget(relayUrlWrap);

    auto *qrLbl = new QLabel(pop);
    qrLbl->setAlignment(Qt::AlignCenter);
    qrLbl->setFixedSize(196, 196);
    qrLbl->setStyleSheet(u"QLabel { background: #ffffff; border: 1px solid #d0d7de; border-radius: 8px; padding: 6px; }"_qs);
    lay->addWidget(qrLbl, 0, Qt::AlignHCenter);

    auto *tipLbl = new QLabel(
        tr("First time on your phone: tap <b>Advanced → Proceed / Visit site</b> so Safari or Chrome lets the camera open."),
        pop);
    tipLbl->setObjectName(u"CockpitPhoneQrTipLabel"_qs);
    tipLbl->setWordWrap(true);
    lay->addWidget(tipLbl);

    auto *wifiNote = new QLabel(
        tr("Both devices must be on the same Wi-Fi (on Windows, set your Wi-Fi network profile to Private)."),
        pop);
    wifiNote->setObjectName(u"CockpitPhoneQrWifiNote"_qs);
    wifiNote->setWordWrap(true);
    lay->addWidget(wifiNote);

    auto *urlRow = new QHBoxLayout();
    urlRow->setSpacing(6);
    auto *urlEdit = new QLineEdit(pop);
    urlEdit->setObjectName(u"CockpitPhoneQrUrlEdit"_qs);
    urlEdit->setReadOnly(true);
    auto *copyBtn = new QPushButton(tr("Copy"), pop);
    copyBtn->setObjectName(u"CockpitPhoneQrCopyBtn"_qs);
    connect(copyBtn, &QPushButton::clicked, pop, [copyBtn, urlEdit]() {
        const QString cur = urlEdit->text().trimmed();
        if (cur.startsWith(u"http"_qs)) {
            if (auto *cb = QApplication::clipboard())
                cb->setText(cur);
            copyBtn->setText(tr("Copied!"));
            QTimer::singleShot(1400, copyBtn, [copyBtn]() { copyBtn->setText(tr("Copy")); });
        }
    });
    urlRow->addWidget(urlEdit, 1);
    urlRow->addWidget(copyBtn, 0);
    lay->addLayout(urlRow);

    auto *fwStatus = new QLabel(pop);
    fwStatus->setObjectName(u"CockpitPhoneQrFirewallStatus"_qs);
    fwStatus->setWordWrap(true);
    fwStatus->setVisible(false);
    QPushButton *fwBtn = nullptr;
#if defined(Q_OS_WIN)
    fwBtn = new QPushButton(tr("Allow on Wi-Fi (Firewall)"), pop);
    fwBtn->setObjectName(u"CockpitPhoneQrFirewallBtn"_qs);
    fwBtn->setCursor(Qt::PointingHandCursor);
    connect(fwBtn, &QPushButton::clicked, this, [this]() {
        // Do NOT launch the elevated UAC prompt from inside this click handler: the UAC
        // secure desktop makes this Qt::Popup lose activation, so Qt closes it and
        // WA_DeleteOnClose deletes it (and this button) while the click is still being
        // delivered -> use-after-free crash in Qt6Core. Defer to the next event loop turn,
        // owned by the persistent top bar, and never touch popup children afterwards.
        QTimer::singleShot(0, this, [this]() { requestWindowsFirewallRule(); });
    });
    lay->addWidget(fwBtn);
#endif
    lay->addWidget(fwStatus);

    auto refreshPopover = [this, relayModeBtn, localModeBtn, relayStatusLbl, relayUrlWrap,
                           qrLbl, tipLbl, wifiNote, urlEdit, copyBtn, fwBtn]() {
#if defined(BS_HAS_PHONE_CAMERA)
        const bool relayMode = m_quickAddBar && m_quickAddBar->isPhoneRelayMode();
        const bool relayActive = m_quickAddBar && m_quickAddBar->isPhoneRelayActive();
        relayModeBtn->setChecked(relayMode);
        localModeBtn->setChecked(!relayMode);
        relayUrlWrap->setVisible(relayMode);
        relayStatusLbl->setVisible(relayMode);
        if (relayMode && m_quickAddBar) {
            relayStatusLbl->setText(m_quickAddBar->phoneRelayStatusText());
            relayStatusLbl->setStyleSheet(relayActive
                ? u"QLabel { color: #22c55e; font-size: 10.5px; font-weight: 700; }"_qs
                : u"QLabel { color: #eab308; font-size: 10.5px; font-weight: 600; }"_qs);
        }
        tipLbl->setVisible(!relayActive);
        wifiNote->setVisible(!relayActive);
        if (fwBtn)
            fwBtn->setVisible(!relayActive);

        const QString u = m_quickAddBar ? m_quickAddBar->phoneSessionUrl() : QString();
        urlEdit->setText(u.isEmpty() ? tr("Starting camera server...") : u);
        urlEdit->setCursorPosition(0);
        copyBtn->setEnabled(!u.isEmpty());
        if (m_quickAddBar) {
            const QImage qr = m_quickAddBar->phoneSessionQrImage(180);
            if (!qr.isNull())
                qrLbl->setPixmap(QPixmap::fromImage(qr));
        }
#else
        Q_UNUSED(relayModeBtn); Q_UNUSED(localModeBtn); Q_UNUSED(relayStatusLbl);
        Q_UNUSED(relayUrlWrap); Q_UNUSED(qrLbl); Q_UNUSED(tipLbl); Q_UNUSED(wifiNote);
        Q_UNUSED(urlEdit); Q_UNUSED(copyBtn); Q_UNUSED(fwBtn);
#endif
    };

#if defined(BS_HAS_PHONE_CAMERA)
    connect(relayModeBtn, &QPushButton::clicked, pop, [this, refreshPopover]() {
        if (m_quickAddBar)
            m_quickAddBar->setPhoneRelayMode(true);
        refreshPopover();
    });
    connect(localModeBtn, &QPushButton::clicked, pop, [this, refreshPopover]() {
        if (m_quickAddBar)
            m_quickAddBar->setPhoneRelayMode(false);
        refreshPopover();
    });
    connect(relaySaveBtn, &QPushButton::clicked, pop, [this, relayUrlEdit, refreshPopover]() {
        if (m_quickAddBar)
            m_quickAddBar->setPhoneRelayUrl(relayUrlEdit->text());
        refreshPopover();
    });
    if (m_quickAddBar) {
        connect(m_quickAddBar, &QuickAddBar::phoneRelayStateChanged, pop, refreshPopover);
    }
#endif
    refreshPopover();

    auto *btnRow = new QHBoxLayout();
    auto *discBtn = new QPushButton(tr("Disconnect"), pop);
    connect(discBtn, &QPushButton::clicked, this, [this]() {
        if (m_quickAddBar)
            m_quickAddBar->stopPhoneCamera();
        dismissPhoneQrPopover();
    });
    auto *closeBtn = new QPushButton(tr("Hide"), pop);
    connect(closeBtn, &QPushButton::clicked, pop, &QFrame::close);
    btnRow->addWidget(discBtn);
    btnRow->addWidget(closeBtn);
    lay->addLayout(btnRow);

    m_phoneQrPopover = pop;
    pop->adjustSize();
    const QPoint pos = m_phoneQrBtn
        ? m_phoneQrBtn->mapToGlobal(QPoint(0, m_phoneQrBtn->height() + 4))
        : mapToGlobal(QPoint(width() - pop->width() - 12, height() + 4));
    pop->move(pos);
    pop->show();
}

void CockpitTopBar::refreshSummary()
{
    if (!m_view || !m_view->document()) {
        m_docTitleEdit->setText(tr("No Document"));
        m_docTitleEdit->setEnabled(false);
        m_summaryPill->setText(tr("0 lots · 0 pcs · 0.0 oz"));
        return;
    }

    m_docTitleEdit->setEnabled(true);
    if (!m_docTitleEdit->hasFocus()) {
        QString title = m_view->document()->fileNameOrTitle();
        if (title.isEmpty())
            title = tr("Untitled");
        m_docTitleEdit->setText(title);
        m_docTitleEdit->setToolTip(tr("%1 — click to rename").arg(title));
    }

    const auto stats = CockpitAnalytics::compute(m_model, m_view->activeDrawer());
    const QString lotWord = (stats.totalLots == 1) ? tr("1 lot") : tr("%1 lots").arg(stats.totalLots);
    m_summaryPill->setText(tr("%1 · %2 pcs · %3 oz")
                               .arg(lotWord)
                               .arg(stats.totalPieces)
                               .arg(QString::number(stats.totalWeightOz(), 'f', 1)));
}

// ============================================================================
// CockpitTableActionStrip (directly above Parts Table rows)
// ============================================================================

CockpitTableActionStrip::CockpitTableActionStrip(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitTableActionStrip"_qs);
    setFrameShape(QFrame::NoFrame);

    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(8, 2, 8, 2);
    row->setSpacing(6);

    auto makeBtn = [this](const QString &text, const QString &tip, const QString &objName = u"CockpitStripBtn"_qs) {
        auto *b = new QToolButton(this);
        b->setObjectName(objName);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        b->setText(text);
        b->setToolTip(tip);
        return b;
    };

    m_drawerChip = new QLabel(tr("Drawer: Not Set"), this);
    m_drawerChip->setObjectName(u"CockpitStripDrawerPill"_qs);
    m_drawerChip->setMinimumWidth(136);

    m_condBtn = makeBtn(tr("Used"), tr("Sticky condition for scanned & added parts (click to toggle Used / New)"), u"CockpitCondPill"_qs);
    m_condBtn->setCheckable(true);
    const int savedCond = Config::inst()->value(u"MainWindow/SortingCockpit/StickyCondition"_qs,
                                                int(BrickLink::Condition::Used)).toInt();
    m_stickyCondition = (savedCond == int(BrickLink::Condition::New))
        ? BrickLink::Condition::New : BrickLink::Condition::Used;
    connect(m_condBtn, &QToolButton::clicked, this, [this]() {
        setStickyCondition(m_stickyCondition == BrickLink::Condition::New
                           ? BrickLink::Condition::Used : BrickLink::Condition::New);
    });

    const bool savedAutoPrice = Config::inst()->value(u"MainWindow/SortingCockpit/AutoPrice"_qs, true).toBool();
    m_autoPriceBtn = makeBtn(tr("Auto-Price"),
                             tr("Automatically fill unit prices from BrickStore's built-in Price Guide when adding or editing lots"),
                             u"CockpitAutoPriceBtn"_qs);
    m_autoPriceBtn->setCheckable(true);
    m_autoPriceBtn->setChecked(savedAutoPrice);
    m_autoPriceBtn->setPopupMode(QToolButton::MenuButtonPopup);
    connect(m_autoPriceBtn, &QToolButton::toggled, this, [this](bool enabled) {
        if (m_view)
            m_view->setAutoPriceEnabled(enabled);
        else
            Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPrice"_qs, enabled);
    });

    auto *autoPriceMenu = new QMenu(m_autoPriceBtn);
    autoPriceMenu->setObjectName(u"CockpitAutoPriceMenu"_qs);

    auto *timeGroup = new QActionGroup(autoPriceMenu);
    timeGroup->setExclusive(true);
    auto *timePastSixAct = autoPriceMenu->addAction(tr("Last 6 Months Sales"));
    timePastSixAct->setObjectName(u"CockpitAutoPriceTimePastSix"_qs);
    timePastSixAct->setCheckable(true);
    timePastSixAct->setData(int(BrickLink::Time::PastSix));
    timeGroup->addAction(timePastSixAct);
    auto *timeCurrentAct = autoPriceMenu->addAction(tr("Current Inventory"));
    timeCurrentAct->setObjectName(u"CockpitAutoPriceTimeCurrent"_qs);
    timeCurrentAct->setCheckable(true);
    timeCurrentAct->setData(int(BrickLink::Time::Current));
    timeGroup->addAction(timeCurrentAct);

    autoPriceMenu->addSeparator();
    auto *priceGroup = new QActionGroup(autoPriceMenu);
    priceGroup->setExclusive(true);
    struct PriceChoice { QString label; BrickLink::Price price; QString obj; };
    const QVector<PriceChoice> priceChoices = {
        { tr("Minimum"),          BrickLink::Price::Lowest,   u"CockpitAutoPriceTypeLowest"_qs },
        { tr("Average"),          BrickLink::Price::Average,  u"CockpitAutoPriceTypeAverage"_qs },
        { tr("Quantity Average"), BrickLink::Price::WAverage, u"CockpitAutoPriceTypeWAverage"_qs },
        { tr("Maximum"),          BrickLink::Price::Highest,  u"CockpitAutoPriceTypeHighest"_qs },
    };
    for (const auto &pc : priceChoices) {
        auto *act = autoPriceMenu->addAction(pc.label);
        act->setObjectName(pc.obj);
        act->setCheckable(true);
        act->setData(int(pc.price));
        priceGroup->addAction(act);
    }

    autoPriceMenu->addSeparator();
    auto *condGroup = new QActionGroup(autoPriceMenu);
    condGroup->setExclusive(true);
    struct CondChoice { QString label; View::AutoPriceConditionMode mode; QString obj; };
    const QVector<CondChoice> condChoices = {
        { tr("Match Lot Condition (New / Used)"), View::AutoPriceConditionMode::MatchLot,  u"CockpitAutoPriceCondMatch"_qs },
        { tr("Always Used"),                      View::AutoPriceConditionMode::ForceUsed, u"CockpitAutoPriceCondUsed"_qs },
        { tr("Always New"),                       View::AutoPriceConditionMode::ForceNew,  u"CockpitAutoPriceCondNew"_qs },
    };
    for (const auto &cc : condChoices) {
        auto *act = autoPriceMenu->addAction(cc.label);
        act->setObjectName(cc.obj);
        act->setCheckable(true);
        act->setData(int(cc.mode));
        condGroup->addAction(act);
    }

    auto updateAutoPriceTooltip = [this]() {
        if (!m_autoPriceBtn)
            return;
        const auto t = m_view ? m_view->autoPriceTime() : View::savedAutoPriceTime();
        const auto p = m_view ? m_view->autoPriceType() : View::savedAutoPriceType();
        const auto c = m_view ? m_view->autoPriceConditionMode() : View::savedAutoPriceConditionMode();
        const QString tStr = (t == BrickLink::Time::Current) ? tr("Current Inventory") : tr("Last 6 Months Sales");
        QString pStr = tr("Average");
        if (p == BrickLink::Price::Lowest) pStr = tr("Minimum");
        else if (p == BrickLink::Price::WAverage) pStr = tr("Quantity Average");
        else if (p == BrickLink::Price::Highest) pStr = tr("Maximum");
        const QString cStr = (c == View::AutoPriceConditionMode::ForceUsed)
            ? tr("Always Used")
            : ((c == View::AutoPriceConditionMode::ForceNew) ? tr("Always New") : tr("Match Lot Condition"));
        m_autoPriceBtn->setToolTip(
            tr("Auto-Price (%1 · %2 · %3)\nClick to toggle; use the arrow to change the Price Guide option")
                .arg(tStr, pStr, cStr));
    };

    auto applySelectedOption = [this, timeGroup, priceGroup, condGroup, updateAutoPriceTooltip]() {
        const auto t = timeGroup->checkedAction()
            ? static_cast<BrickLink::Time>(timeGroup->checkedAction()->data().toInt())
            : View::savedAutoPriceTime();
        const auto p = priceGroup->checkedAction()
            ? static_cast<BrickLink::Price>(priceGroup->checkedAction()->data().toInt())
            : View::savedAutoPriceType();
        const auto c = condGroup->checkedAction()
            ? static_cast<View::AutoPriceConditionMode>(condGroup->checkedAction()->data().toInt())
            : View::savedAutoPriceConditionMode();
        if (m_view) {
            m_view->setAutoPriceOption(t, p, c);
        } else {
            Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceTime"_qs, int(t));
            Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceType"_qs, int(p));
            Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPriceCondition"_qs, int(c));
        }
        updateAutoPriceTooltip();
    };

    connect(timeGroup, &QActionGroup::triggered, this, [applySelectedOption](QAction *) { applySelectedOption(); });
    connect(priceGroup, &QActionGroup::triggered, this, [applySelectedOption](QAction *) { applySelectedOption(); });
    connect(condGroup, &QActionGroup::triggered, this, [applySelectedOption](QAction *) { applySelectedOption(); });

    connect(autoPriceMenu, &QMenu::aboutToShow, this, [this, timeGroup, priceGroup, condGroup]() {
        const int curTime = int(m_view ? m_view->autoPriceTime() : View::savedAutoPriceTime());
        const int curPrice = int(m_view ? m_view->autoPriceType() : View::savedAutoPriceType());
        const int curCond = int(m_view ? m_view->autoPriceConditionMode() : View::savedAutoPriceConditionMode());
        for (QAction *a : timeGroup->actions())
            a->setChecked(a->data().toInt() == curTime);
        for (QAction *a : priceGroup->actions())
            a->setChecked(a->data().toInt() == curPrice);
        for (QAction *a : condGroup->actions())
            a->setChecked(a->data().toInt() == curCond);
    });

    m_autoPriceBtn->setMenu(autoPriceMenu);
    updateAutoPriceTooltip();

    m_muteBtn = makeBtn(View::isAudioMuted() ? tr("🔇 Muted") : tr("🔊 Sound"),
                        tr("Mute/unmute or customize the Sorting Cockpit sounds"),
                        u"CockpitSoundsMenuBtn"_qs);
    m_muteBtn->setPopupMode(QToolButton::InstantPopup);
    m_muteBtn->setStyleSheet(u"QToolButton::menu-indicator { image: none; width: 0px; height: 0px; }"_qs);

    // Zoom slider (0.75..2.20, persisted in MainWindow/SortingCockpit/ZoomFactor)
    auto *zoomLbl = new QLabel(tr("Zoom"), this);
    zoomLbl->setObjectName(u"CockpitStripMuted"_qs);
    m_zoomSlider = new QSlider(Qt::Horizontal, this);
    m_zoomSlider->setObjectName(u"CockpitZoomSlider"_qs);
    m_zoomSlider->setRange(75, 220);
    m_zoomSlider->setFixedWidth(92);
    const int savedZoomPct = std::clamp(
        int(std::lround(Config::inst()->value(u"MainWindow/SortingCockpit/ZoomFactor"_qs, 1.0).toDouble() * 100.0)),
        75, 220);
    m_zoomSlider->setValue(savedZoomPct);
    m_zoomSlider->setToolTip(tr("Row height and thumbnail zoom (75% - 220%)"));
    m_zoomValueLabel = new QLabel(QString::number(savedZoomPct) + u"%"_qs, this);
    m_zoomValueLabel->setObjectName(u"CockpitStripMuted"_qs);
    m_zoomValueLabel->setFixedWidth(34);
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int pct) {
        m_zoomValueLabel->setText(QString::number(pct) + u"%"_qs);
        const double factor = double(pct) / 100.0;
        if (m_view)
            m_view->setCockpitZoomFactor(factor);
        else
            Config::inst()->setValue(u"MainWindow/SortingCockpit/ZoomFactor"_qs, factor);
    });

    // Text size slider (8pt..16pt, persisted in MainWindow/SortingCockpit/TextSizePt)
    auto *textLbl = new QLabel(tr("Text"), this);
    textLbl->setObjectName(u"CockpitStripMuted"_qs);
    m_textSizeSlider = new QSlider(Qt::Horizontal, this);
    m_textSizeSlider->setObjectName(u"CockpitTextSizeSlider"_qs);
    m_textSizeSlider->setRange(8, 16);
    m_textSizeSlider->setFixedWidth(74);
    const int savedTextPt = std::clamp(
        Config::inst()->value(u"MainWindow/SortingCockpit/TextSizePt"_qs, 10).toInt(), 8, 16);
    m_textSizeSlider->setValue(savedTextPt);
    m_textSizeSlider->setToolTip(tr("Table font size (8pt - 16pt)"));
    m_textSizeValueLabel = new QLabel(QString::number(savedTextPt) + u"pt"_qs, this);
    m_textSizeValueLabel->setObjectName(u"CockpitStripMuted"_qs);
    m_textSizeValueLabel->setFixedWidth(28);
    connect(m_textSizeSlider, &QSlider::valueChanged, this, [this](int pt) {
        m_textSizeValueLabel->setText(QString::number(pt) + u"pt"_qs);
        if (m_view)
            m_view->setCockpitTextSizePt(pt);
        else
            Config::inst()->setValue(u"MainWindow/SortingCockpit/TextSizePt"_qs, pt);
    });

    m_flashBadge = new QLabel(this);
    m_flashBadge->setObjectName(u"CockpitFlashBadge"_qs);
    m_flashBadge->setVisible(false);

    m_flashBadgeTimer = new QTimer(this);
    m_flashBadgeTimer->setSingleShot(true);
    connect(m_flashBadgeTimer, &QTimer::timeout, this, [this]() {
        if (m_flashBadge)
            m_flashBadge->setVisible(false);
    });

    row->addWidget(m_drawerChip, 0);
    row->addWidget(m_condBtn, 0);
    row->addWidget(m_autoPriceBtn, 0);
    auto *soundsMenu = new QMenu(m_muteBtn);
    soundsMenu->setObjectName(u"CockpitSoundsMenu"_qs);
    auto *muteAct = soundsMenu->addAction(tr("Mute Sounds"));
    muteAct->setObjectName(u"CockpitSoundsMuteAction"_qs);
    connect(muteAct, &QAction::triggered, this, [this]() {
        View::setAudioMuted(!View::isAudioMuted());
        if (m_muteBtn)
            m_muteBtn->setText(View::isAudioMuted() ? tr("🔇 Muted") : tr("🔊 Sound"));
    });
    soundsMenu->addSeparator();
    auto *themeGroup = new QActionGroup(soundsMenu);
    themeGroup->setExclusive(true);
    for (const auto &t : CockpitSounds::themes()) {
        auto *ta = soundsMenu->addAction(t.name);
        ta->setObjectName(u"CockpitSoundsTheme_"_qs + t.id);
        ta->setCheckable(true);
        ta->setChecked(CockpitSounds::currentTheme() == t.theme);
        themeGroup->addAction(ta);
        connect(ta, &QAction::triggered, this, [t]() {
            CockpitSounds::applyTheme(t.theme);
            CockpitSounds::preview(CockpitSounds::soundFor(View::FeedbackTone::NewPart));
        });
    }
    soundsMenu->addSeparator();
    auto *demoAct = soundsMenu->addAction(tr("▶ Test Full Run"));
    demoAct->setObjectName(u"CockpitSoundsTestFullRunAction"_qs);
    connect(demoAct, &QAction::triggered, this, []() { CockpitSounds::playDemoSequence(); });
    auto *customizeAct = soundsMenu->addAction(tr("Customize Sounds…"));
    customizeAct->setObjectName(u"CockpitCustomizeSoundsAction"_qs);
    connect(customizeAct, &QAction::triggered, this, [this]() { SortingSoundsDialog::showDialog(this); });
    connect(soundsMenu, &QMenu::aboutToShow, this, [this, soundsMenu, muteAct]() {
        const bool muted = View::isAudioMuted();
        muteAct->setText(muted ? tr("Unmute Sounds") : tr("Mute Sounds"));
        if (m_muteBtn)
            m_muteBtn->setText(muted ? tr("🔇 Muted") : tr("🔊 Sound"));
        const auto cur = CockpitSounds::themeId(CockpitSounds::currentTheme());
        for (auto *a : soundsMenu->actions()) {
            if (a->objectName().startsWith(u"CockpitSoundsTheme_"_qs))
                a->setChecked(a->objectName().mid(19) == cur);
        }
    });
    m_muteBtn->setMenu(soundsMenu);
    row->addWidget(m_muteBtn, 0);
    row->addStretch(1);
    row->addWidget(zoomLbl, 0);
    row->addWidget(m_zoomSlider, 0);
    row->addWidget(m_zoomValueLabel, 0);
    row->addWidget(textLbl, 0);
    row->addWidget(m_textSizeSlider, 0);
    row->addWidget(m_textSizeValueLabel, 0);
    row->addWidget(m_flashBadge, 0);

    m_colorLockBar = new QFrame(this);
    m_colorLockBar->setObjectName(u"CockpitColorLockBar"_qs);
    m_colorLockBar->setVisible(false);
    auto *lockLay = new QHBoxLayout(m_colorLockBar);
    lockLay->setContentsMargins(8, 2, 6, 2);
    lockLay->setSpacing(6);
    m_colorLockLabel = new QLabel(m_colorLockBar);
    m_colorLockLabel->setObjectName(u"CockpitColorLockLabel"_qs);
    m_colorLockUnlock = new QToolButton(m_colorLockBar);
    m_colorLockUnlock->setObjectName(u"CockpitColorLockUnlock"_qs);
    m_colorLockUnlock->setText(tr("Unlock"));
    m_colorLockUnlock->setCursor(Qt::PointingHandCursor);
    m_colorLockDismiss = new QToolButton(m_colorLockBar);
    m_colorLockDismiss->setObjectName(u"CockpitColorLockDismiss"_qs);
    m_colorLockDismiss->setText(u"×"_qs);
    m_colorLockDismiss->setToolTip(tr("Hide this reminder. The color stays locked."));
    m_colorLockDismiss->setCursor(Qt::PointingHandCursor);
    lockLay->addWidget(m_colorLockLabel);
    lockLay->addWidget(m_colorLockUnlock);
    lockLay->addWidget(m_colorLockDismiss);
    m_colorLockBar->setStyleSheet(u"QFrame#CockpitColorLockBar { background: #143627; border: 1px solid #22c55e; border-radius: 8px; }"
                                  u"QLabel#CockpitColorLockLabel { color: #4ade80; font-weight: 700; font-size: 11px; }"
                                  u"QToolButton { background: transparent; color: #bbf7d0; border: 1px solid #22c55e; border-radius: 5px; padding: 1px 6px; font-size: 11px; font-weight: 700; }"_qs);
    connect(m_colorLockUnlock, &QToolButton::clicked, this, [this]() {
        if (m_view)
            m_view->setColorLock(false);
    });
    connect(m_colorLockDismiss, &QToolButton::clicked, this, [this]() {
        m_colorLockDismissed = true;
        if (m_colorLockBar)
            m_colorLockBar->setVisible(false);
    });
    row->addWidget(m_colorLockBar, 0);

    setStickyCondition(m_stickyCondition);
    applyTheme();
}

void CockpitTableActionStrip::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

void CockpitTableActionStrip::applyTheme()
{
    const int darkNow = isAppDarkMode() ? 1 : 0;
    if (m_applyingTheme || m_lastThemeDark == darkNow)
        return;
    m_applyingTheme = true;
    m_lastThemeDark = darkNow;

    const auto p = currentPalette();
    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitTableActionStrip {
            background: %1;
            border-bottom: 1px solid %4;
        }
        QToolButton#CockpitStripBtn, QToolButton#CockpitAutoPriceBtn {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 6px;
            padding: 3px 9px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitAutoPriceBtn {
            padding-right: 22px;
        }
        QToolButton#CockpitAutoPriceBtn::menu-button {
            subcontrol-origin: border;
            subcontrol-position: top right;
            width: 18px;
            border-left: 1px solid %4;
            border-top-right-radius: 6px;
            border-bottom-right-radius: 6px;
            background: transparent;
        }
        QToolButton#CockpitAutoPriceBtn::menu-button:hover {
            background: rgba(255, 255, 255, 0.12);
        }
        QToolButton#CockpitAutoPriceBtn::menu-arrow {
            width: 8px;
            height: 8px;
        }
        QToolButton#CockpitSoundsMenuBtn::menu-indicator {
            image: none;
            width: 0px;
            height: 0px;
        }
        QToolButton#CockpitStripBtn:hover, QToolButton#CockpitAutoPriceBtn:hover {
            background: %3;
        }
        QToolButton#CockpitStripBtn:checked, QToolButton#CockpitAutoPriceBtn:checked {
            background: %7;
            color: #ffffff;
            border-color: %7;
        }
        QLabel#CockpitStripDrawerPill {
            background: %9;
            color: %5;
            border: 1px solid %8;
            border-radius: 6px;
            padding: 2px 8px;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton#CockpitCondPill {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 6px;
            padding: 3px 9px;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton#CockpitCondPill:checked {
            background: %7;
            color: %8;
            border-color: %8;
        }
        QLabel#CockpitStripMuted {
            color: %6;
            font-size: 11px;
            font-weight: 600;
        }
        QLabel#CockpitFlashBadge {
            background: %10;
            color: %11;
            border-radius: 8px;
            padding: 2px 9px;
            font-size: 11px;
            font-weight: 700;
        }
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold, p.goldSoftBg, p.successBg, p.successFg));

    m_applyingTheme = false;
}

void CockpitTableActionStrip::disconnectModel()
{
    for (const auto &c : std::as_const(m_modelConns))
        disconnect(c);
    m_modelConns.clear();
    m_model = nullptr;
}

void CockpitTableActionStrip::attach(View *view, QuickAddBar *quickAddBar)
{
    disconnectModel();
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    m_view = view;
    m_quickAddBar = quickAddBar;

    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::activeDrawerChanged, this, [this]() { refreshState(); });
        connect(m_view, &View::drawerModeChanged, this, [this](bool) { refreshState(); });
        connect(m_view, &View::colorLockChanged, this, [this](bool locked, const BrickLink::Color *) {
            if (locked)
                m_colorLockDismissed = false;
            refreshColorLockBar();
        });
        connect(m_view, &View::autoPriceChanged, this, [this](bool enabled) {
            if (m_autoPriceBtn && m_autoPriceBtn->isChecked() != enabled) {
                const QSignalBlocker b(m_autoPriceBtn);
                m_autoPriceBtn->setChecked(enabled);
            }
        });
        if (m_autoPriceBtn) {
            const QSignalBlocker b(m_autoPriceBtn);
            m_autoPriceBtn->setChecked(m_view->isAutoPriceEnabled());
        }
        connect(m_view, &View::cockpitZoomChanged, this, [this](double factor) {
            const int pct = std::clamp(int(std::lround(factor * 100.0)), 75, 220);
            if (m_zoomSlider && m_zoomSlider->value() != pct) {
                m_zoomSlider->blockSignals(true);
                m_zoomSlider->setValue(pct);
                m_zoomSlider->blockSignals(false);
                m_zoomValueLabel->setText(QString::number(pct) + u"%"_qs);
            }
        });
        connect(m_view, &View::cockpitTextSizeChanged, this, [this](int pt) {
            const int clamped = std::clamp(pt, 8, 16);
            if (m_textSizeSlider && m_textSizeSlider->value() != clamped) {
                m_textSizeSlider->blockSignals(true);
                m_textSizeSlider->setValue(clamped);
                m_textSizeSlider->blockSignals(false);
                m_textSizeValueLabel->setText(QString::number(clamped) + u"pt"_qs);
            }
        });
        connect(m_view, &View::rowFlashed, this, [this](const BrickLink::Lot *, const QString &badge) {
            if (!badge.isEmpty())
                showFlashBadge(badge);
        });
    }
    if (m_quickAddBar)
        m_quickAddBar->setCondition(m_stickyCondition);

    refreshState();
}

void CockpitTableActionStrip::refreshColorLockBar()
{
    if (!m_colorLockBar)
        return;
    const bool locked = m_view && m_view->isColorLockEnabled() && m_view->lockedColor();
    if (!locked) {
        m_colorLockBar->setVisible(false);
        return;
    }
    m_colorLockLabel->setText(tr("🔒 Color Lock ON: %1").arg(m_view->lockedColor()->name()));
    m_colorLockBar->setVisible(!m_colorLockDismissed);
}

void CockpitTableActionStrip::refreshState()
{
    refreshColorLockBar();
    const QString activeDr = m_view ? m_view->activeDrawer() : QString();
    const bool drawerModeOn = !m_view || m_view->isDrawerModeEnabled();
    m_drawerChip->setVisible(drawerModeOn);
    m_drawerChip->setText(activeDr.isEmpty() ? tr("Drawer: Not Set") : tr("Drawer: %1").arg(activeDr));
    if (m_view) {
        const int pct = std::clamp(int(std::lround(m_view->cockpitZoomFactor() * 100.0)), 75, 220);
        m_zoomSlider->blockSignals(true);
        m_zoomSlider->setValue(pct);
        m_zoomSlider->blockSignals(false);
        m_zoomValueLabel->setText(QString::number(pct) + u"%"_qs);

        const int pt = std::clamp(m_view->cockpitTextSizePt(), 8, 16);
        m_textSizeSlider->blockSignals(true);
        m_textSizeSlider->setValue(pt);
        m_textSizeSlider->blockSignals(false);
        m_textSizeValueLabel->setText(QString::number(pt) + u"pt"_qs);
    }
    m_muteBtn->blockSignals(true);
    m_muteBtn->setChecked(View::isAudioMuted());
    m_muteBtn->setText(View::isAudioMuted() ? tr("🔇 Muted") : tr("🔊 Sound"));
    m_muteBtn->blockSignals(false);
}

void CockpitTableActionStrip::setStickyCondition(BrickLink::Condition cond)
{
    m_stickyCondition = (cond == BrickLink::Condition::New)
        ? BrickLink::Condition::New : BrickLink::Condition::Used;
    Config::inst()->setValue(u"MainWindow/SortingCockpit/StickyCondition"_qs, int(m_stickyCondition));
    m_condBtn->blockSignals(true);
    m_condBtn->setChecked(m_stickyCondition == BrickLink::Condition::New);
    m_condBtn->setText(m_stickyCondition == BrickLink::Condition::New ? tr("New") : tr("Used"));
    m_condBtn->blockSignals(false);
    if (m_quickAddBar)
        m_quickAddBar->setCondition(m_stickyCondition);
}

void CockpitTableActionStrip::showFlashBadge(const QString &text)
{
    if (!m_flashBadge || text.isEmpty())
        return;
    m_flashBadge->setText(text);
    m_flashBadge->setVisible(true);
    m_flashBadgeTimer->start(1800);
}

// ============================================================================
// CockpitInspectorWidget
// ============================================================================

CockpitInspectorWidget::CockpitInspectorWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitInspector"_qs);
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    setMinimumWidth(300);
    setMaximumWidth(420);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_tabHeader = new QFrame(this);
    m_tabHeader->setObjectName(u"CockpitTabHeader"_qs);
    auto *thLayout = new QHBoxLayout(m_tabHeader);
    thLayout->setContentsMargins(12, 9, 12, 9);
    thLayout->setSpacing(6);

    m_tabGroup = new QButtonGroup(this);
    m_tabGroup->setExclusive(true);

    auto makeTabBtn = [this](const QString &label, int id) {
        auto *b = new QToolButton(m_tabHeader);
        b->setProperty("cockpitTab", true);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setText(label);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_tabGroup->addButton(b, id);
        return b;
    };

    m_tabScanBtn = makeTabBtn(tr("Scan"), TabScan);
    m_tabAnalyticsBtn = makeTabBtn(tr("Analytics"), TabAnalytics);
    m_tabCatalogBtn = makeTabBtn(tr("Catalog"), TabCatalog);
    m_tabScanBtn->setChecked(true);

    thLayout->addWidget(m_tabScanBtn);
    thLayout->addWidget(m_tabAnalyticsBtn);
    thLayout->addWidget(m_tabCatalogBtn);

    root->addWidget(m_tabHeader, 0);

    m_stack = new QStackedWidget(this);
    // Build the 5 standalone dockable panels (Scanner, 3D Viewer, Variants, Analytics, Catalog)
    m_scannerPanel = buildScanPage();
    m_analyticsPanel = buildAnalyticsPage();
    m_shutterWidget = new CockpitShutterWidget(this);
    connect(m_shutterWidget, &CockpitShutterWidget::snapRequested,
            this, &CockpitInspectorWidget::triggerShutterSnap);
    connect(m_shutterWidget, &CockpitShutterWidget::cameraSelected,
            this, [this](const QByteArray &id) { selectWebcamById(id, true); });
    connect(m_shutterWidget, &CockpitShutterWidget::stopCameraRequested,
            this, [this]() {
#if defined(BS_HAS_QT_MULTIMEDIA)
                stopWebcam();
#endif
            });
    connect(m_shutterWidget, &CockpitShutterWidget::showFullScannerRequested,
            this, &CockpitInspectorWidget::showFullScannerRequested);
    syncShutterCameraList();
    initShutterCamera();

    m_webcamPanel = new QWidget(this);
    m_webcamPanel->setObjectName(u"CockpitWebcamPanel"_qs);
    {
        auto *wLay = new QVBoxLayout(m_webcamPanel);
        wLay->setContentsMargins(10, 10, 10, 10);
        wLay->setSpacing(8);
        auto *wTitle = new QLabel(tr("USB / Desktop Webcam"), m_webcamPanel);
        wTitle->setStyleSheet(u"font-weight: 700; font-size: 12px;"_qs);
        auto *wDesc = new QLabel(tr("Open BrickStore's live webcam scanner for desktop camera sorting."), m_webcamPanel);
        wDesc->setWordWrap(true);
        auto *wBtn = new QPushButton(tr("Open Webcam Scanner"), m_webcamPanel);
        wBtn->setObjectName(u"CockpitOpenWebcamBtn"_qs);
        connect(wBtn, &QPushButton::clicked, this, []() {
            if (auto *a = ActionManager::inst()->qAction("edit_additems"))
                a->trigger();
        });
        wLay->addWidget(wTitle);
        wLay->addWidget(wDesc);
        wLay->addWidget(wBtn);
        wLay->addStretch(1);
    }

    m_catalogPanel = buildCatalogPage();
    root->addWidget(m_stack, 1);

    connect(m_tabGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setCurrentTab(static_cast<Tab>(id));
    });

    if (Scanner::core()) {
        connect(Scanner::core(), &Scanner::Core::detailedScanFinished,
                this, &CockpitInspectorWidget::onDetailedScanFinished);
        connect(Scanner::core(), &Scanner::Core::detailedScanFailed,
                this, &CockpitInspectorWidget::onDetailedScanFailed);
    }

    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                this, [this]() {
                    QTimer::singleShot(60, this, &CockpitInspectorWidget::refreshScanTab);
                    if (currentTab() == TabCatalog && !m_catResults.isEmpty())
                        QTimer::singleShot(50, this, [this]() {
                            for (int i = 0; i < m_catResultList->count() && i < m_catResults.size(); ++i) {
                                if (auto *li = m_catResultList->item(i); li && li->icon().isNull()) {
                                    if (const QPixmap pm = partThumbnailPixmap(m_catResults.at(i), nullptr, QSize(44, 34)); !pm.isNull())
                                        li->setIcon(QIcon(pm));
                                }
                            }
                        });
                });
    }

    m_resetGuard = new DatabaseResetGuard(this, [this]() { dropDatabasePointers(); },
                                          [this]() { restoreDatabasePointers(); });

    applyTheme();
}

bool CockpitInspectorWidget::isDatabaseResetting() const
{
    return m_resetGuard && m_resetGuard->isResetting();
}

void CockpitInspectorWidget::dropDatabasePointers()
{
    m_savedMpParts.clear();
    for (auto &entry : m_mpParts) {
        SavedMultiPart saved { SavedItem(entry.item), SavedColor(entry.color), { } };
        for (const auto &c : std::as_const(entry.candidates))
            saved.candidates.append({ SavedItem(c.item), SavedColor(c.color), c.score });
        m_savedMpParts.append(saved);
        entry.item = nullptr;
        entry.color = nullptr;
        entry.candidates.clear();
    }

    m_stickyLot = nullptr;
    m_previewVariant = nullptr;
    m_variantCurrentItem = nullptr;
    m_catSelectedItem = nullptr;
    m_catResults.clear();
    m_variantDragTile.clear();
    m_variantTiles.clear();
    clearLayout(m_candidatesLayout);
    if (m_colorSwatchHost && m_colorSwatchHost->layout())
        clearLayout(m_colorSwatchHost->layout());
    clearLayout(m_mpCardsLayout);
    if (m_pictureWidget)
        m_pictureWidget->setItemAndColor(nullptr, nullptr);
    if (m_swapPreviewBtn)
        m_swapPreviewBtn->setVisible(false);
    m_variantTitleLabel->clear();
    m_variantSubLabel->clear();
    if (m_variantCategoryChip)
        m_variantCategoryChip->setVisible(false);
}

void CockpitInspectorWidget::restoreDatabasePointers()
{
    for (qsizetype i = 0; i < std::min(m_savedMpParts.size(), m_mpParts.size()); ++i) {
        const auto &saved = m_savedMpParts.at(i);
        auto &entry = m_mpParts[i];
        entry.item = saved.item.resolve();
        entry.color = saved.color.resolve();
        for (const auto &c : saved.candidates) {
            if (const auto *item = c.item.resolve())
                entry.candidates.append(View::LotScanCandidate { item, c.color.resolve(), c.score });
        }
    }
    m_savedMpParts.clear();

    rebuildMultiPartCards();
    refreshAnalytics();
    refreshScanTab();
}

CockpitInspectorWidget::~CockpitInspectorWidget()
{
    m_destroying = true;
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_captureSession)
        m_captureSession->setCamera(nullptr);
    if (m_camera) {
        m_camera->stop();
        m_camera.reset();
    }
#endif
}

QWidget *CockpitInspectorWidget::buildAnalyticsPage()
{
    auto *scroll = new QScrollArea(nullptr);
    scroll->setObjectName(u"CockpitInspectorScroll"_qs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *page = new QWidget(scroll);
    page->setObjectName(u"CockpitInspectorPage"_qs);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    auto *kpiHeading = new QLabel(tr("LIVE .BSX INVENTORY ANALYTICS"), page);
    kpiHeading->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(kpiHeading);

    auto *kpiGrid = new QGridLayout();
    kpiGrid->setSpacing(8);

    auto makeKpiCard = [page](const QString &caption, QLabel **valOut, QLabel **subOut = nullptr) {
        auto *card = new QFrame(page);
        card->setObjectName(u"CockpitCard"_qs);
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(10, 9, 10, 9);
        cl->setSpacing(2);
        auto *cap = new QLabel(caption, card);
        cap->setObjectName(u"CockpitMutedSmall"_qs);
        auto *val = new QLabel(u"0"_qs, card);
        val->setObjectName(u"CockpitKpiValue"_qs);
        cl->addWidget(cap);
        cl->addWidget(val);
        if (subOut) {
            auto *sub = new QLabel(card);
            sub->setObjectName(u"CockpitMutedSmall"_qs);
            cl->addWidget(sub);
            *subOut = sub;
        }
        *valOut = val;
        return card;
    };

    kpiGrid->addWidget(makeKpiCard(tr("Total Lots"), &m_kpiLotsVal), 0, 0);
    kpiGrid->addWidget(makeKpiCard(tr("Total Pieces"), &m_kpiPiecesVal), 0, 1);
    kpiGrid->addWidget(makeKpiCard(tr("Est. Weight"), &m_kpiWeightVal), 1, 0);
    kpiGrid->addWidget(makeKpiCard(tr("Est. Value"), &m_kpiValueVal, &m_kpiValueSub), 1, 1);
    layout->addLayout(kpiGrid);

    auto *drawerHeading = new QLabel(tr("PIECES PER DRAWER"), page);
    drawerHeading->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(drawerHeading);

    auto *barsCard = new QFrame(page);
    barsCard->setObjectName(u"CockpitCard"_qs);
    auto *barsCardLayout = new QVBoxLayout(barsCard);
    barsCardLayout->setContentsMargins(12, 10, 12, 10);
    barsCardLayout->setSpacing(8);
    m_drawerBarsHost = barsCard;
    m_drawerBarsLayout = barsCardLayout;
    layout->addWidget(barsCard);

    m_splitHeaderLabel = new QLabel(tr("SPLIT ACROSS DRAWERS CHECK"), page);
    m_splitHeaderLabel->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(m_splitHeaderLabel);

    auto *splitCard = new QFrame(page);
    splitCard->setObjectName(u"CockpitCard"_qs);
    auto *splitCardLayout = new QVBoxLayout(splitCard);
    splitCardLayout->setContentsMargins(12, 10, 12, 10);
    splitCardLayout->setSpacing(6);
    m_splitListHost = splitCard;
    m_splitListLayout = splitCardLayout;
    layout->addWidget(splitCard);

    layout->addStretch(1);
    scroll->setWidget(page);
    return scroll;
}


QWidget *CockpitInspectorWidget::buildScanPage()
{
    auto *scroll = new QScrollArea(nullptr);
    scroll->setObjectName(u"CockpitInspectorScroll"_qs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *page = new QWidget(scroll);
    page->setObjectName(u"CockpitInspectorPage"_qs);
    m_scannerPageLayout = new QBoxLayout(QBoxLayout::TopToBottom, page);
    m_scannerPageLayout->setContentsMargins(6, 6, 6, 6);
    m_scannerPageLayout->setSpacing(6);
    auto *layout = m_scannerPageLayout;

    m_scannerControlsPanel = new QWidget(page);
    auto *srcWrap = new QVBoxLayout(m_scannerControlsPanel);
    srcWrap->setContentsMargins(0, 0, 0, 0);
    srcWrap->setSpacing(4);

    // 4 concise source pills: Cam | Phone | Multi | Photo
    auto *srcRow = new QHBoxLayout();
    srcRow->setContentsMargins(0, 0, 0, 0);
    srcRow->setSpacing(4);

    m_scanSourceGroup = new QButtonGroup(this);
    m_scanSourceGroup->setExclusive(true);

    auto makeSrcBtn = [this](const QString &text, int id) {
        auto *b = new QToolButton(m_scannerControlsPanel);
        b->setProperty("scanSrc", true);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setText(text);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_scanSourceGroup->addButton(b, id);
        return b;
    };

    m_srcWebcamBtn = makeSrcBtn(tr("Cam"), SourceWebcam);
    m_srcPhoneBtn = makeSrcBtn(tr("Phone"), SourcePhone);
    m_srcMultiPartBtn = makeSrcBtn(tr("Multi"), SourceMultiPart);
    m_srcPhoneBtn->setChecked(true);

    m_loadPhotoBtn = new QToolButton(m_scannerControlsPanel);
    m_loadPhotoBtn->setObjectName(u"CockpitSmallBtn"_qs);
    m_loadPhotoBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_loadPhotoBtn->setCursor(Qt::PointingHandCursor);
    m_loadPhotoBtn->setText(tr("Photo"));
    m_loadPhotoBtn->setToolTip(tr("Load a part or mat photo from disk"));
    connect(m_loadPhotoBtn, &QToolButton::clicked, this, &CockpitInspectorWidget::loadPhotoFromDisk);

    srcRow->addWidget(m_srcWebcamBtn);
    srcRow->addWidget(m_srcPhoneBtn);
    srcRow->addWidget(m_srcMultiPartBtn);
    srcRow->addWidget(m_loadPhotoBtn);
    srcRow->addStretch(1);
    srcWrap->addLayout(srcRow);
    layout->addWidget(m_scannerControlsPanel, 0);

    // Keep hidden m_autoAddBtn for API compatibility (visible Auto-Add lives in top bar)
    m_autoAddBtn = new QToolButton(page);
    m_autoAddBtn->setObjectName(u"CockpitAutoAddBtn"_qs);
    m_autoAddBtn->setCheckable(true);
    m_autoAddBtn->setText(tr("Auto-Add: OFF"));
    m_autoAddBtn->hide();

    // Source Stack
    m_scanSourceStack = new QStackedWidget(page);
    m_scanSourceStack->setObjectName(u"CockpitScanSourceStack"_qs);
    m_scanSourceStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);

    // --- Source 0: Native Webcam ---
    {
        auto *camCard = new QFrame(m_scanSourceStack);
        camCard->setObjectName(u"CockpitCard"_qs);
        auto *cl = new QVBoxLayout(camCard);
        cl->setContentsMargins(10, 10, 10, 10);
        cl->setSpacing(8);

        m_webcamCombo = new QComboBox(camCard);
        connect(m_webcamCombo, &QComboBox::currentIndexChanged, this, [this](int) {
            syncShutterCameraList();
        });
        m_webcamStatusLabel = new QLabel(camCard);
        m_webcamStatusLabel->setObjectName(u"CockpitMutedSmall"_qs);
        m_webcamStatusLabel->setWordWrap(true);

#if defined(BS_HAS_QT_MULTIMEDIA)
        m_mediaDevices = new QMediaDevices(this);
        m_captureSession = new QMediaCaptureSession(this);
        m_imageCapture = new QImageCapture(this);
        m_videoWidget = new QVideoWidget(camCard);
        m_videoWidget->setMinimumHeight(110);
        m_videoWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_videoWidget->setStyleSheet(u"background: #0d1117; border-radius: 6px;"_qs);
        m_captureSession->setVideoOutput(m_videoWidget);
        m_videoSink = m_videoWidget->videoSink();
        if (m_videoSink) {
            connect(m_videoSink, &QVideoSink::videoFrameChanged, this,
                    [this](const QVideoFrame &frame) { handleAutoSnapFrame(frame); });
        }
        m_captureSession->setImageCapture(m_imageCapture);

        connect(m_mediaDevices, &QMediaDevices::videoInputsChanged,
                this, &CockpitInspectorWidget::refreshWebcamDevices);
        connect(m_imageCapture, &QImageCapture::imageCaptured,
                this, [this](int, const QImage &img) {
                    if (!img.isNull() && m_nextCaptureIsMultiPart) {
                        setScanSource(SourceMultiPart);
                        processMultiPartImage(img);
                    } else if (!img.isNull() && Scanner::core()) {
                        const uint sid = Scanner::core()->scanDetailed(img, nullptr, true);
                        if (sid) {
                            m_singleWebcamScans.insert(sid, { img, View::ScanTarget(m_view) });
                            m_webcamStatusLabel->setText(tr("Identifying snapped part..."));
                            return; // the badge is reset when the scan is done
                        }
                    }
                    resetShutterBadge();
                });
        connect(m_imageCapture, &QImageCapture::readyForCaptureChanged,
                this, &CockpitInspectorWidget::onShutterCameraReady);
        connect(m_imageCapture, &QImageCapture::errorOccurred,
                this, [this](int, QImageCapture::Error, const QString &errorString) {
                    onShutterCaptureFailed(errorString);
                });

        m_webcamToggleBtn = new QPushButton(tr("Start"), camCard);
        m_webcamToggleBtn->setObjectName(u"CockpitPrimaryBtn"_qs);
        m_webcamToggleBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_webcamToggleBtn->setCursor(Qt::PointingHandCursor);
        connect(m_webcamToggleBtn, &QPushButton::clicked, this, [this]() {
            if (m_camera)
                stopWebcam();
            else
                startWebcam();
        });

        auto *camTopRow = new QHBoxLayout();
        camTopRow->setContentsMargins(0, 0, 0, 0);
        camTopRow->setSpacing(5);
        camTopRow->addWidget(m_webcamCombo, 1);
        camTopRow->addWidget(m_webcamToggleBtn, 0);

        auto *snapRow = new QHBoxLayout();
        snapRow->setContentsMargins(0, 0, 0, 0);
        snapRow->setSpacing(6);
        m_webcamSnapSingleBtn = new QPushButton(tr("Snap Part"), camCard);
        m_webcamSnapSingleBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
        m_webcamSnapSingleBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_webcamSnapSingleBtn->setCursor(Qt::PointingHandCursor);
        m_webcamSnapSingleBtn->setEnabled(false);
        connect(m_webcamSnapSingleBtn, &QPushButton::clicked, this, [this]() {
            captureWebcamFrame(false);
        });

        m_webcamSnapMatBtn = new QPushButton(tr("Snap Mat"), camCard);
        m_webcamSnapMatBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
        m_webcamSnapMatBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_webcamSnapMatBtn->setCursor(Qt::PointingHandCursor);
        m_webcamSnapMatBtn->setEnabled(false);
        connect(m_webcamSnapMatBtn, &QPushButton::clicked, this, [this]() {
            captureWebcamFrame(true);
        });
        snapRow->addWidget(m_webcamSnapSingleBtn, 0);
        snapRow->addWidget(m_webcamSnapMatBtn, 0);
        snapRow->addStretch(1);

        // Auto-Snap removed from visible UI per user preference
        m_autoSnapBtn = new QToolButton(camCard);
        m_autoSnapBtn->hide();

        cl->setContentsMargins(6, 6, 6, 6);
        cl->setSpacing(5);
        cl->addLayout(camTopRow, 0);
        cl->addWidget(m_videoWidget, 1);
        cl->addLayout(snapRow, 0);
        cl->addWidget(m_webcamStatusLabel, 0);
        refreshWebcamDevices();
#else
        m_webcamStatusLabel->setText(tr("Qt Multimedia webcam support is not enabled in this build. Use Phone or Photo instead."));
        cl->addWidget(m_webcamStatusLabel);
#endif
        m_scanSourceStack->addWidget(camCard);
    }

    // --- Source 1: Embedded Phone Camera ---
    {
        auto *phoneCard = new QFrame(m_scanSourceStack);
        phoneCard->setObjectName(u"CockpitCard"_qs);
        auto *pl = new QVBoxLayout(phoneCard);
        pl->setContentsMargins(10, 10, 10, 10);
        pl->setSpacing(8);

        m_phoneStatusBtn = new QPushButton(tr("Phone Ready"), phoneCard);
        m_phoneStatusBtn->setObjectName(u"CockpitPhoneStatusBtn"_qs);
        m_phoneStatusBtn->setCursor(Qt::PointingHandCursor);
        m_phoneStatusBtn->setToolTip(tr("Click to open Phone QR / connection sheet"));
        connect(m_phoneStatusBtn, &QPushButton::clicked, this, [this]() {
#if defined(BS_HAS_PHONE_CAMERA)
            if (!m_quickAddBar)
                return;
            if (!m_quickAddBar->isPhoneCameraRunning()) {
                m_phoneQrExpanded = true;
                m_quickAddBar->startPhoneCameraServer();
            } else {
                m_phoneQrExpanded = !m_phoneQrExpanded;
            }
            updatePhonePanel();
#endif
        });
        m_phoneStatusBadge = new QLabel(tr("Phone Disconnected"), phoneCard);
        m_phoneStatusBadge->setObjectName(u"CockpitStatusPill"_qs);
        m_phoneStatusBadge->setVisible(false);

        m_phoneQrLabel = new QLabel(phoneCard);
        m_phoneQrLabel->setAlignment(Qt::AlignCenter);
        m_phoneQrLabel->setVisible(false);
        m_phoneQrLabel->setStyleSheet(u"background: #ffffff; border-radius: 8px; padding: 6px;"_qs);

        m_phoneStatusDetail = new QLabel(tr("Connect your iPhone over Wi-Fi to snap parts directly into your active drawer."), phoneCard);
        m_phoneStatusDetail->setObjectName(u"CockpitMutedSmall"_qs);
        m_phoneStatusDetail->setWordWrap(true);

        auto *btnRow = new QHBoxLayout();
        btnRow->setSpacing(6);
        m_phoneStartToggleBtn = new QPushButton(tr("Connect Phone (QR)"), phoneCard);
        m_phoneStartToggleBtn->setObjectName(u"CockpitPhoneBtn"_qs);
        m_phoneStartToggleBtn->setCursor(Qt::PointingHandCursor);
        connect(m_phoneStartToggleBtn, &QPushButton::clicked, this, [this]() {
#if defined(BS_HAS_PHONE_CAMERA)
            if (!m_quickAddBar)
                return;
            if (!m_quickAddBar->isPhoneCameraRunning()) {
                m_phoneQrExpanded = true;
                m_quickAddBar->startPhoneCameraServer();
            } else {
                m_phoneQrExpanded = !m_phoneQrExpanded;
            }
            updatePhonePanel();
#endif
        });

        m_phoneDisconnectBtn = new QPushButton(tr("Disconnect"), phoneCard);
        m_phoneDisconnectBtn->setObjectName(u"CockpitPhoneBtn"_qs);
        m_phoneDisconnectBtn->setCursor(Qt::PointingHandCursor);
        m_phoneDisconnectBtn->setVisible(false);
        connect(m_phoneDisconnectBtn, &QPushButton::clicked, this, [this]() {
#if defined(BS_HAS_PHONE_CAMERA)
            if (m_quickAddBar)
                m_quickAddBar->stopPhoneCamera();
            m_phoneQrExpanded = true;
            updatePhonePanel();
#endif
        });

        btnRow->addWidget(m_phoneStartToggleBtn, 0);
        btnRow->addWidget(m_phoneDisconnectBtn, 0);

        auto *statusRow = new QHBoxLayout();
        statusRow->setSpacing(6);
        statusRow->addWidget(m_phoneStatusBtn, 0, Qt::AlignVCenter);
        statusRow->addStretch(1);
        statusRow->addLayout(btnRow);
        pl->setContentsMargins(8, 6, 8, 6);
        pl->setSpacing(6);
        pl->addLayout(statusRow);
        pl->addWidget(m_phoneQrLabel, 0, Qt::AlignCenter);
        pl->addWidget(m_phoneStatusDetail);
        m_scanSourceStack->addWidget(phoneCard);
    }

    // --- Source 2: Embedded Multi-Part Mat ---
    {
        auto *mpCard = new QFrame(m_scanSourceStack);
        mpCard->setObjectName(u"CockpitCard"_qs);
        auto *ml = new QVBoxLayout(mpCard);
        ml->setContentsMargins(10, 10, 10, 10);
        ml->setSpacing(8);

        m_mpPreviewLabel = new QLabel(tr("Load a mat photo or click Snap Mat in Webcam to detect & auto-add multiple parts (>= 80%)."), mpCard);
        m_mpPreviewLabel->setObjectName(u"CockpitMutedSmall"_qs);
        m_mpPreviewLabel->setAlignment(Qt::AlignCenter);
        m_mpPreviewLabel->setWordWrap(true);
        m_mpPreviewLabel->setMinimumHeight(88);

        m_mpStatusLabel = new QLabel(mpCard);
        m_mpStatusLabel->setObjectName(u"CockpitMutedSmall"_qs);
        m_mpStatusLabel->setWordWrap(true);

        m_mpCardsHost = new QWidget(mpCard);
        m_mpCardsLayout = new QVBoxLayout(m_mpCardsHost);
        m_mpCardsLayout->setContentsMargins(0, 0, 0, 0);
        m_mpCardsLayout->setSpacing(6);

        ml->addWidget(m_mpPreviewLabel);
        ml->addWidget(m_mpStatusLabel);
        ml->addWidget(m_mpCardsHost);
        m_scanSourceStack->addWidget(mpCard);
    }

    m_scanSourceStack->setCurrentIndex(SourcePhone);
    connect(m_scanSourceGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_scanSourceStack->setCurrentIndex(id);
        if (id == SourcePhone)
            updatePhonePanel();
        fitScanSourceStack();
    });
    layout->addWidget(m_scanSourceStack);

    // --- Captured Photo vs Active Variant Visual Comparison ---
    m_compareCard = new QFrame(page);
    m_compareCard->setObjectName(u"CockpitCard"_qs);
    m_compareCard->setVisible(false);
    m_compareCard->hide();
    auto *cmpLayout = new QVBoxLayout(m_compareCard);
    cmpLayout->setContentsMargins(10, 8, 10, 8);
    cmpLayout->setSpacing(6);

    m_compareHeading = new QLabel(tr("PHOTO vs SELECTED VARIANT"), m_compareCard);
    m_compareHeading->setObjectName(u"CockpitSectionCaption"_qs);
    m_rowDeleteBtn = new QToolButton(m_compareCard);
    m_rowDeleteBtn->setObjectName(u"CockpitRowDeleteBtn"_qs);
    m_rowDeleteBtn->setCursor(Qt::PointingHandCursor);
    m_rowDeleteBtn->setText(tr("Delete"));
    m_rowDeleteBtn->setToolTip(tr("Delete this row (undo with Ctrl+Z)"));
    m_rowDeleteBtn->setAccessibleName(tr("Delete selected row"));
    m_rowDeleteBtn->setVisible(false);
    connect(m_rowDeleteBtn, &QToolButton::clicked, this, [this]() {
        BrickLink::Lot *lot = m_stickyLot;
        if (m_view && lot)
            m_view->deleteLotUndoable(lot);
    });
    auto *cmpHeadRow = new QHBoxLayout();
    cmpHeadRow->setContentsMargins(0, 0, 0, 0);
    m_rowCondBtn = new QToolButton(m_compareCard);
    m_rowCondBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_rowCondBtn->setCursor(Qt::PointingHandCursor);
    m_rowCondBtn->setToolTip(tr("Toggle Used / New (undoable)"));
    m_rowCondBtn->setVisible(false);
    connect(m_rowCondBtn, &QToolButton::clicked, this, [this]() {
        BrickLink::Lot *lot = m_stickyLot;
        if (!m_view || !lot || !m_view->model() || !m_view->model()->index(lot).isValid())
            return;
        BrickLink::Lot updated(*lot);
        updated.setCondition(lot->condition() == BrickLink::Condition::New ? BrickLink::Condition::Used
                                                                            : BrickLink::Condition::New);
        m_view->model()->changeLot(lot, updated);
    });
    m_rowQtyMinusBtn = new QToolButton(m_compareCard);
    m_rowQtyMinusBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_rowQtyMinusBtn->setText(u"\u2212"_qs);
    m_rowQtyMinusBtn->setAccessibleName(tr("Decrease quantity"));
    m_rowQtyMinusBtn->setCursor(Qt::PointingHandCursor);
    m_rowQtyMinusBtn->setVisible(false);
    m_rowQtyPlusBtn = new QToolButton(m_compareCard);
    m_rowQtyPlusBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_rowQtyPlusBtn->setText(u"+"_qs);
    m_rowQtyPlusBtn->setAccessibleName(tr("Increase quantity"));
    m_rowQtyPlusBtn->setCursor(Qt::PointingHandCursor);
    m_rowQtyPlusBtn->setVisible(false);
    m_rowQtyLabel = new QLabel(m_compareCard);
    m_rowQtyLabel->setObjectName(u"CockpitBodyBold"_qs);
    m_rowQtyLabel->setVisible(false);
    auto stepQty = [this](int delta) {
        BrickLink::Lot *lot = m_stickyLot;
        if (!m_view || !lot || !m_view->model() || !m_view->model()->index(lot).isValid())
            return;
        const int q = lot->quantity() + delta;
        if (q < 1)
            return;
        BrickLink::Lot updated(*lot);
        updated.setQuantity(q);
        m_view->model()->changeLot(lot, updated);
    };
    connect(m_rowQtyMinusBtn, &QToolButton::clicked, this, [stepQty]() { stepQty(-1); });
    connect(m_rowQtyPlusBtn, &QToolButton::clicked, this, [stepQty]() { stepQty(1); });

    cmpHeadRow->addWidget(m_compareHeading, 1);
    cmpHeadRow->addWidget(m_rowCondBtn, 0);
    cmpHeadRow->addWidget(m_rowQtyMinusBtn, 0);
    cmpHeadRow->addWidget(m_rowQtyLabel, 0);
    cmpHeadRow->addWidget(m_rowQtyPlusBtn, 0);
    cmpHeadRow->addWidget(m_rowDeleteBtn, 0);
    cmpLayout->addLayout(cmpHeadRow);

    auto *cmpRow = new QHBoxLayout();
    cmpRow->setSpacing(8);

    m_capturedPhotoLabel = new QLabel(m_compareCard);
    m_capturedPhotoLabel->setFixedSize(60, 60);
    m_capturedPhotoLabel->setAlignment(Qt::AlignCenter);
    m_capturedPhotoLabel->setObjectName(u"CockpitThumbBox"_qs);

    m_variantThumbLabel = new QLabel(m_compareCard);
    m_variantThumbLabel->setFixedSize(60, 60);
    m_variantThumbLabel->setAlignment(Qt::AlignCenter);
    m_variantThumbLabel->setObjectName(u"CockpitThumbBox"_qs);

    auto *varInfo = new QVBoxLayout();
    varInfo->setContentsMargins(0, 0, 0, 0);
    varInfo->setSpacing(2);
    m_variantTitleLabel = new QLabel(m_compareCard);
    m_variantTitleLabel->setObjectName(u"CockpitBodyBold"_qs);
    m_variantSubLabel = new QLabel(m_compareCard);
    m_variantSubLabel->setObjectName(u"CockpitMutedSmall"_qs);
    m_variantSubLabel->setWordWrap(true);
    m_variantCategoryChip = new QToolButton(m_compareCard);
    m_variantCategoryChip->setObjectName(u"CockpitVariantCategoryChip"_qs);
    m_variantCategoryChip->setCursor(Qt::PointingHandCursor);
    m_variantCategoryChip->setToolTip(tr("Jump to this Category & Nearby parts in Catalog"));
    m_variantCategoryChip->setVisible(false);
    connect(m_variantCategoryChip, &QToolButton::clicked, this, [this]() {
        if (m_variantCurrentItem)
            emit showInCatalogRequested(m_variantCurrentItem);
    });
    varInfo->addWidget(m_variantTitleLabel);
    varInfo->addWidget(m_variantSubLabel);
    varInfo->addWidget(m_variantCategoryChip, 0, Qt::AlignLeft);
    varInfo->addStretch(1);

    cmpRow->addWidget(m_capturedPhotoLabel);
    cmpRow->addWidget(m_variantThumbLabel);
    cmpRow->addLayout(varInfo, 1);
    cmpLayout->addLayout(cmpRow);

    m_colorSwatchHost = new QWidget(m_compareCard);
    auto *swatchLayout = new FlowLayout(m_colorSwatchHost, FlowLayout::HorizontalFirst, 0, 5, 4);
    swatchLayout->setContentsMargins(0, 2, 0, 0);
    swatchLayout->setSpacing(5);
    m_colorSwatchHost->setVisible(false);
    cmpLayout->addWidget(m_colorSwatchHost);
    // The middle selected-row card is redundant with the table; it is dropped completely.
    m_compareCard->setVisible(false);

    layout->addStretch(1);
    scroll->setWidget(page);
    scroll->setObjectName(u"CockpitScannerPanel"_qs);

    // --- Standalone Dock Panel: 3D Viewer (PictureWidget + Swap button) ---
    m_viewer3DPanel = new QFrame(nullptr);
    m_viewer3DPanel->setObjectName(u"CockpitViewer3DPanel"_qs);
    static_cast<QFrame *>(m_viewer3DPanel)->setFrameShape(QFrame::NoFrame);
    auto *v3Layout = new QVBoxLayout(m_viewer3DPanel);
    v3Layout->setContentsMargins(6, 6, 6, 6);
    v3Layout->setSpacing(6);

    m_pictureWidget = new PictureWidget(m_viewer3DPanel);
    m_pictureWidget->setObjectName(u"CockpitPictureWidget"_qs);
    m_pictureWidget->setMinimumHeight(200);
    m_pictureWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_pictureWidget->setPrefer3D(Config::inst()->value(u"MainWindow/SortingCockpit/Prefer3D"_qs, true).toBool());
    m_pictureWidget->setItemAndColor(nullptr, nullptr);
    v3Layout->addWidget(m_pictureWidget, 1);

    // Preview-before-swap: single-clicking a variant tile shows it in the 3D viewer above;
    // this button commits the swap. Double-clicking a tile swaps immediately.
    m_swapPreviewBtn = new QPushButton(m_viewer3DPanel);
    m_swapPreviewBtn->setObjectName(u"CockpitSwapPreviewBtn"_qs);
    m_swapPreviewBtn->setCursor(Qt::PointingHandCursor);
    m_swapPreviewBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #EEAC28; color: #1b1f24; border: none; border-radius: 6px;"
        " padding: 5px 10px; font-weight: 600; }"
        "QPushButton:hover { background: #f5be4a; }"));
    m_swapPreviewBtn->setVisible(false);
    connect(m_swapPreviewBtn, &QPushButton::clicked, this, [this]() {
        swapStickyToItem(m_previewVariant);
    });
    v3Layout->addWidget(m_swapPreviewBtn, 0);

    // --- Standalone Dock Panel: Variants (ALTERNATE PARTS & MOLD VARIANTS) ---
    auto *varScroll = new QScrollArea(nullptr);
    varScroll->setObjectName(u"CockpitVariantsPanel"_qs);
    varScroll->setWidgetResizable(true);
    varScroll->setFrameShape(QFrame::NoFrame);
    varScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *varPage = new QWidget(varScroll);
    varPage->setObjectName(u"CockpitInspectorPage"_qs);
    auto *varLayout = new QVBoxLayout(varPage);
    varLayout->setContentsMargins(8, 8, 8, 8);
    varLayout->setSpacing(8);

    m_candidatesHeading = new QLabel(tr("ALTERNATE PARTS & MOLD VARIANTS"), varPage);
    m_candidatesHeading->setObjectName(u"CockpitSectionCaption"_qs);
    varLayout->addWidget(m_candidatesHeading);

    auto *varHint = new QLabel(tr("Click to preview 3D · Double-click to swap · ⋮⋮ Drag to add"), varPage);
    varHint->setObjectName(u"CockpitMutedSmall"_qs);
    varHint->setWordWrap(true);
    varLayout->addWidget(varHint);

    auto *candCard = new QFrame(varPage);
    candCard->setObjectName(u"CockpitCard"_qs);
    auto *cl = new QVBoxLayout(candCard);
    cl->setContentsMargins(8, 8, 8, 8);
    cl->setSpacing(6);
    m_candidatesHost = candCard;
    m_candidatesLayout = cl;
    varLayout->addWidget(candCard);
    varLayout->addStretch(1);

    varScroll->setWidget(varPage);
    m_variantsPanel = varScroll;

    return scroll;
}

QWidget *CockpitInspectorWidget::buildCatalogPage()
{
    m_catalogSidebar = new CatalogSidebarWidget(nullptr);
    connect(m_catalogSidebar, &CatalogSidebarWidget::openClassicCatalogRequested,
            this, &CockpitInspectorWidget::openClassicCatalogRequested);
    connect(m_catalogSidebar, &CatalogSidebarWidget::itemQuickAddRequested,
            this, [this](const BrickLink::Item *item, const BrickLink::Color *color) {
                if (!item)
                    return;
                if (receivers(SIGNAL(catalogQuickAddRequested(const BrickLink::Item*,const BrickLink::Color*))) > 0) {
                    emit catalogQuickAddRequested(item, color);
                } else if (m_view) {
                    m_view->addComesInItem(item, color, BrickLink::Condition::Used);
                }
            });
    return m_catalogSidebar;
}

void CockpitInspectorWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange || e->type() == QEvent::PaletteChange)
        applyTheme();
}

void CockpitInspectorWidget::applyTheme()
{
    const int darkNow = isAppDarkMode() ? 1 : 0;
    if (m_applyingTheme || m_lastThemeDark == darkNow)
        return;
    m_applyingTheme = true;
    m_lastThemeDark = darkNow;

    const auto p = currentPalette();
    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitInspector {
            background: %1;
            border-left: 1px solid %4;
        }
        QFrame#CockpitTabHeader {
            background: %2;
            border-bottom: 1px solid %4;
        }
        QToolButton[cockpitTab="true"] {
            background: transparent;
            color: %6;
            border: 1px solid transparent;
            border-radius: 7px;
            padding: 6px 8px;
            font-size: 12px;
            font-weight: 600;
        }
        QToolButton[cockpitTab="true"]:hover {
            background: %3;
            color: %5;
        }
        QToolButton[cockpitTab="true"]:checked {
            background: %7;
            color: #ffffff;
            border: 1px solid %7;
        }
        QToolButton[scanSrc="true"] {
            background: %2;
            color: %6;
            border: 1px solid %4;
            border-radius: 6px;
            padding: 5px 6px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton[scanSrc="true"]:checked {
            background: %7;
            color: #ffffff;
            border: 1px solid %7;
        }
        QToolButton#CockpitSmallBtn {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 6px;
            padding: 5px 8px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitSmallBtn:hover {
            background: %3;
        }
        QScrollArea#CockpitInspectorScroll, QWidget#CockpitInspectorPage {
            background: %1;
        }
        QFrame#CockpitCard {
            background: %2;
            border: 1px solid %4;
            border-radius: 10px;
        }
        QLabel#CockpitThumbBox {
            background: %1;
            border: 1px solid %4;
            border-radius: 6px;
        }
        QLabel#CockpitSectionCaption {
            color: %6;
            font-size: 10px;
            font-weight: 700;
            letter-spacing: 0.8px;
        }
        QLabel#CockpitKpiValue {
            color: %5;
            font-size: 18px;
            font-weight: 800;
        }
        QLabel#CockpitBodyBold {
            color: %5;
            font-size: 12px;
            font-weight: 700;
        }
        QLabel#CockpitBodySmall {
            color: %5;
            font-size: 12px;
        }
        QLabel#CockpitMutedSmall {
            color: %6;
            font-size: 11px;
        }
        QLabel#CockpitStatusPill {
            background: %9;
            color: %11;
            border: 1px solid %8;
            border-radius: 10px;
            padding: 3px 10px;
            font-size: 11px;
            font-weight: 700;
        }
        QLabel#CockpitKeyCap {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 4px;
            padding: 2px 6px;
            font-size: 11px;
            font-weight: 600;
        }
        QLineEdit#CockpitCatalogSearch {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 6px 9px;
            font-size: 12px;
        }
        QLineEdit#CockpitCatalogSearch:focus {
            border-color: %7;
        }
        QListWidget#CockpitCatalogList {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 8px;
            padding: 4px;
            outline: none;
        }
        QListWidget#CockpitCatalogList::item {
            padding: 5px 6px;
            border-radius: 6px;
        }
        QListWidget#CockpitCatalogList::item:selected {
            background: %7;
            color: #ffffff;
        }
        QPushButton#CockpitPrimaryBtn {
            background: %7;
            color: #ffffff;
            border: none;
            border-radius: 7px;
            padding: 7px 12px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitPrimaryBtn:hover {
            background: %10;
        }
        QPushButton#CockpitPrimaryBtn:disabled {
            background: %4;
            color: %6;
        }
        QPushButton#CockpitSecondaryBtn {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 6px 10px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitSecondaryBtn:hover {
            background: %3;
        }
        QPushButton#CockpitPhoneBtn {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 4px 8px;
            font-size: 11px;
            font-weight: 600;
        }
        QPushButton#CockpitPhoneBtn:hover {
            background: %3;
        }
        QPushButton#CockpitLinkBtn {
            background: transparent;
            color: %6;
            border: none;
            font-size: 11px;
            font-weight: 600;
            padding: 2px 4px;
        }
        QPushButton#CockpitLinkBtn:hover {
            color: %5;
        }
        QProgressBar[cockpitBar="true"] {
            background: %1;
            border: none;
            border-radius: 4px;
            height: 7px;
            text-align: center;
        }
        QProgressBar[cockpitBar="true"]::chunk {
            background: %7;
            border-radius: 4px;
        }
        QProgressBar[cockpitBar="true"][gold="true"]::chunk {
            background: %8;
        }
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold, p.activePillBg, p.navyHover, p.activePillFg));

    const QString sheet = styleSheet() + QStringLiteral(R"(
        QScrollArea#CockpitScannerPanel, QScrollArea#CockpitVariantsPanel,
        QFrame#CockpitViewer3DPanel, QWidget#CockpitInspectorPage {
            background: %1;
        }
        QToolButton#CockpitAutoAddBtn {
            background: %2;
            color: %4;
            border: 1px solid %3;
            border-radius: 7px;
            padding: 4px 10px;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton#CockpitAutoAddBtn:checked {
            background: %7;
            color: %8;
            border-color: %8;
        }
        QPushButton#CockpitPhoneStatusBtn {
            background: %6;
            color: %4;
            border: 1px solid %5;
            border-radius: 10px;
            padding: 3px 10px;
            font-size: 11px;
            font-weight: 700;
        }
    )").arg(p.surfaceBg, p.cardBg, p.border, p.textPrimary, p.gold, p.goldSoftBg, p.successBg, p.successFg);
    for (QWidget *panel : { m_scannerPanel, m_webcamPanel, m_viewer3DPanel, m_variantsPanel, m_analyticsPanel }) {
        if (panel)
            panel->setStyleSheet(sheet);
    }
    if (m_catalogSidebar)
        m_catalogSidebar->applyTheme();

    m_applyingTheme = false;
}

void CockpitInspectorWidget::disconnectModel()
{
    for (const auto &c : std::as_const(m_modelConns))
        disconnect(c);
    m_modelConns.clear();
    m_model = nullptr;
}

void CockpitInspectorWidget::attach(View *view, QuickAddBar *quickAddBar)
{
    disconnectModel();
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    if (m_quickAddBar)
        disconnect(m_quickAddBar, nullptr, this, nullptr);

    m_view = view;
    m_quickAddBar = quickAddBar;

    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &) { scheduleRefreshAnalytics(); });
        if (m_model) {
            auto sched = [this]() { scheduleRefreshAnalytics(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
    }

    if (m_quickAddBar) {
        if (m_autoAddBtn) {
            const QSignalBlocker b(m_autoAddBtn);
            m_autoAddBtn->setChecked(m_quickAddBar->isAutoAddOnScan());
            m_autoAddBtn->setText(m_quickAddBar->isAutoAddOnScan() ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
            disconnect(m_autoAddBtn, &QToolButton::toggled, nullptr, nullptr);
            connect(m_autoAddBtn, &QToolButton::toggled, m_quickAddBar, [this](bool on) {
                if (m_quickAddBar)
                    m_quickAddBar->setAutoAddOnScan(on);
            });
            connect(m_quickAddBar, &QuickAddBar::autoAddOnScanChanged, this, [this](bool on) {
                const QSignalBlocker bb(m_autoAddBtn);
                m_autoAddBtn->setChecked(on);
                m_autoAddBtn->setText(on ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
            });
        }
        connect(m_quickAddBar, &QuickAddBar::scanCandidatesChanged, this, [this]() {
            QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
        });
        connect(m_quickAddBar, &QuickAddBar::phoneCameraStateChanged, this,
                [this](bool, bool connected, const QString &, bool) {
                    if (connected)
                        m_phoneQrExpanded = false; // auto-collapse QR on phone connect!
                    QTimer::singleShot(0, this, &CockpitInspectorWidget::updatePhonePanel);
                });
        connect(m_quickAddBar, &QuickAddBar::phonePhotoReceived, this,
                [this](const QImage &img, bool *handled) {
            if (m_view && m_view->isCockpitMode() && currentTab() == TabScan
                    && scanSource() == SourceMultiPart && !img.isNull()) {
                if (handled)
                    *handled = true;
                processMultiPartImage(img);
            }
        });
    }

    if (m_catAddBtn)
        m_catAddBtn->setEnabled(m_view != nullptr && m_catSelectedItem != nullptr);

    refreshAnalytics();
    refreshScanTab();

    m_stickyLot = nullptr;
    if (m_view) {
        connect(m_view, &View::lotSelectionChanged, this, [this]() {
            QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
        });
        connect(m_view, &View::lotScanMetaChanged, this, [this](const BrickLink::Lot *) {
            QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
        });
        connect(m_view, &View::lotAdded, this, [this](BrickLink::Lot *lot) {
            if (m_view && lot && m_view->isCockpitMode())
                m_view->selectLot(lot);
        });
        if (m_model) {
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, [this]() {
                QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
            }));
        }
    }
}

void CockpitInspectorWidget::scheduleRefreshAnalytics()
{
    if (m_analyticsPending)
        return;
    m_analyticsPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_analyticsPending = false;
        refreshAnalytics();
    });
}

void CockpitInspectorWidget::setCurrentTab(Tab tab)
{
    m_activeTab = tab;
    if (auto *btn = m_tabGroup->button(int(tab)))
        btn->setChecked(true);
    if (tab == TabAnalytics)
        refreshAnalytics();
    else if (tab == TabScan)
        refreshScanTab();
    else if (tab == TabCatalog)
        refreshCatalogTab();
    emit panelActivationRequested(tab);
}

CockpitInspectorWidget::Tab CockpitInspectorWidget::currentTab() const
{
    return m_activeTab;
}

bool CockpitInspectorWidget::confirmPreviewSwap()
{
    if (!m_previewVariant || !m_stickyLot || (m_previewVariant == m_stickyLot->item()))
        return false;
    swapStickyToItem(m_previewVariant);
    return true;
}

void CockpitInspectorWidget::fitScanSourceStack()
{
    if (!m_scanSourceStack)
        return;
    // QStackedWidget sizes to its tallest page; let only the visible page decide the height.
    for (int i = 0; i < m_scanSourceStack->count(); ++i) {
        QWidget *w = m_scanSourceStack->widget(i);
        if (!w)
            continue;
        const bool current = (i == m_scanSourceStack->currentIndex());
        w->setSizePolicy(QSizePolicy::Preferred, current ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    }
    m_scanSourceStack->updateGeometry();
    if (auto *lay = m_scanSourceStack->parentWidget() ? m_scanSourceStack->parentWidget()->layout() : nullptr)
        lay->invalidate();
}

void CockpitInspectorWidget::setScanSource(ScanSource source)
{
    const int idx = static_cast<int>(source);
    m_scanSourceStack->setCurrentIndex(idx);
    if (auto *b = m_scanSourceGroup->button(idx))
        b->setChecked(true);
    if (source == SourcePhone)
        updatePhonePanel();
    fitScanSourceStack();
}

CockpitInspectorWidget::ScanSource CockpitInspectorWidget::scanSource() const
{
    return static_cast<ScanSource>(m_scanSourceStack->currentIndex());
}

void CockpitInspectorWidget::refreshAnalytics()
{
    if (isDatabaseResetting())
        return;

    const QString activeDrawer = m_view ? m_view->activeDrawer() : QString();
    const QString ccode = m_model ? m_model->currencyCode() : u"USD"_qs;
    const auto stats = CockpitAnalytics::compute(m_model, activeDrawer);
    const auto p = currentPalette();

    m_kpiLotsVal->setText(QString::number(stats.totalLots));
    m_kpiPiecesVal->setText(QString::number(stats.totalPieces));
    m_kpiWeightVal->setText(tr("%1 oz").arg(QString::number(stats.totalWeightOz(), 'f', 1)));
    m_kpiValueVal->setText(formatCurrency(stats.totalValue, ccode));
    if (stats.unpricedLots > 0)
        m_kpiValueSub->setText(tr("%1 unpriced").arg(stats.unpricedLots));
    else if (stats.totalLots > 0)
        m_kpiValueSub->setText(tr("All lots priced"));
    else
        m_kpiValueSub->setText(tr("Empty file"));

    clearLayout(m_drawerBarsLayout);
    int maxPieces = 1;
    for (const auto &ds : stats.drawers)
        maxPieces = std::max(maxPieces, ds.pieces);

    if (stats.drawers.isEmpty()) {
        auto *empty = new QLabel(tr("Add parts to see per-drawer breakdown."), m_drawerBarsHost);
        empty->setObjectName(u"CockpitMutedSmall"_qs);
        m_drawerBarsLayout->addWidget(empty);
    } else {
        for (const auto &ds : stats.drawers) {
            const bool isActive = !activeDrawer.isEmpty() && (ds.key == activeDrawer);
            auto *rowW = new QWidget(m_drawerBarsHost);
            auto *rl = new QVBoxLayout(rowW);
            rl->setContentsMargins(0, 0, 0, 0);
            rl->setSpacing(3);

            auto *topRow = new QHBoxLayout();
            topRow->setContentsMargins(0, 0, 0, 0);
            auto *nameLbl = new QLabel(isActive ? tr("%1  ●").arg(ds.label) : ds.label, rowW);
            nameLbl->setObjectName(u"CockpitBodyBold"_qs);

            const QString dsLotWord = (ds.lots == 1) ? tr("1 lot") : tr("%1 lots").arg(ds.lots);
            const QString metaStr = (ds.value > 0.0)
                    ? tr("%1 pcs · %2 · %3")
                          .arg(ds.pieces)
                          .arg(dsLotWord)
                          .arg(formatCurrency(ds.value, ccode))
                    : tr("%1 pcs · %2").arg(ds.pieces).arg(dsLotWord);
            auto *metaLbl = new QLabel(metaStr, rowW);
            metaLbl->setObjectName(u"CockpitMutedSmall"_qs);

            topRow->addWidget(nameLbl);
            topRow->addStretch(1);
            topRow->addWidget(metaLbl);

            auto *bar = new QProgressBar(rowW);
            bar->setProperty("cockpitBar", true);
            bar->setProperty("gold", isActive);
            bar->setTextVisible(false);
            bar->setFixedHeight(7);
            bar->setRange(0, maxPieces);
            bar->setValue(ds.pieces);

            rl->addLayout(topRow);
            rl->addWidget(bar);
            m_drawerBarsLayout->addWidget(rowW);
        }
    }

    clearLayout(m_splitListLayout);
    if (stats.splitLots.isEmpty()) {
        m_splitHeaderLabel->setText(tr("SPLIT ACROSS DRAWERS CHECK"));
        auto *okLbl = new QLabel(tr("✓ No split lots — every part + color is in a single drawer."), m_splitListHost);
        okLbl->setWordWrap(true);
        okLbl->setStyleSheet(QStringLiteral("background: %1; color: %2; border-radius: 6px; padding: 8px; font-size: 11px; font-weight: 600;")
                                 .arg(p.successBg, p.successFg));
        m_splitListLayout->addWidget(okLbl);
    } else {
        m_splitHeaderLabel->setText(tr("⚠ %1 SPLIT LOT(S) DETECTED").arg(stats.splitLots.size()));
        const int maxShow = std::min(8, static_cast<int>(stats.splitLots.size()));
        for (int i = 0; i < maxShow; ++i) {
            const auto &w = stats.splitLots.at(i);
            const QString colorName = w.color ? w.color->name() : tr("N/A");
            auto *itemLbl = new QLabel(
                tr("<b>%1</b> · %2<br><span style='font-size:10px;'>Drawers: %3 (%4 pcs)</span>")
                    .arg(QString::fromLatin1(w.item->id()), colorName, w.drawers.join(u", "_qs))
                    .arg(w.totalPieces),
                m_splitListHost);
            itemLbl->setWordWrap(true);
            itemLbl->setStyleSheet(QStringLiteral("background: %1; color: %2; border-radius: 6px; padding: 6px 8px; font-size: 11px;")
                                       .arg(p.warnBg, p.warnFg));
            m_splitListLayout->addWidget(itemLbl);
        }
    }
}

void CockpitInspectorWidget::updatePhonePanel()
{
    const auto p = currentPalette();
#if defined(BS_HAS_PHONE_CAMERA)
    const bool running = m_quickAddBar && m_quickAddBar->isPhoneCameraRunning();
    const bool connected = m_quickAddBar && m_quickAddBar->isPhoneConnected();
    const QString status = m_quickAddBar ? m_quickAddBar->phoneStatusText() : QString();
    const QString url = m_quickAddBar ? m_quickAddBar->phoneSessionUrl() : QString();

    if (connected) {
        const QString ss = QStringLiteral("background: %1; color: %2; border: 1px solid %2; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 700;")
                               .arg(p.successBg, p.successFg);
        m_phoneStatusBadge->setText(tr("● Phone Connected"));
        m_phoneStatusBadge->setStyleSheet(ss);
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("● Phone Connected"));
            m_phoneStatusBtn->setStyleSheet(ss);
        }
    } else if (running) {
        m_phoneStatusBadge->setText(tr("Phone Ready (QR)"));
        m_phoneStatusBadge->setStyleSheet(QString());
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("Phone Ready (QR)"));
            m_phoneStatusBtn->setStyleSheet(QString());
        }
    } else {
        m_phoneStatusBadge->setText(tr("Phone Ready"));
        m_phoneStatusBadge->setStyleSheet(QString());
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("Phone Ready"));
            m_phoneStatusBtn->setStyleSheet(QString());
        }
    }

    if (!status.isEmpty())
        m_phoneStatusDetail->setText(status);

    const bool showQr = running && m_phoneQrExpanded && !url.isEmpty();
    if (showQr) {
        const QImage qr = Scanner::qrCodeImage(url, 148);
        if (!qr.isNull())
            m_phoneQrLabel->setPixmap(QPixmap::fromImage(qr));
    }
    m_phoneQrLabel->setVisible(showQr);
    // Compact one-row bar while the phone is connected; details only when the QR is shown.
    m_phoneStatusDetail->setVisible(!(connected && !showQr));
    m_phoneDisconnectBtn->setVisible(running);
    if (!running)
        m_phoneStartToggleBtn->setText(tr("Connect Phone (QR)"));
    else
        m_phoneStartToggleBtn->setText(showQr ? tr("Hide QR") : tr("Show QR"));
#else
    Q_UNUSED(p);
    m_phoneStatusBadge->setText(tr("Phone Camera Unavailable"));
#endif
}

void CockpitInspectorWidget::swapStickyToItem(const BrickLink::Item *alt)
{
    BrickLink::Lot *lot = m_stickyLot;
    m_previewVariant = nullptr;
    if (!m_view || !lot || !alt || !m_view->model() || !m_view->model()->index(lot).isValid() || (lot->item() == alt)) {
        refreshScanTab();
        return;
    }
    BrickLink::Lot updated(*lot);
    updated.setItem(alt);
    if (alt->itemType() && !alt->itemType()->hasColors())
        updated.setColor(BrickLink::core()->color(0));
    m_view->model()->changeLot(lot, updated);
    QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
}

bool CockpitInspectorWidget::eventFilter(QObject *watched, QEvent *event)
{
    auto *tile = qobject_cast<QToolButton *>(watched);
    if (tile && m_variantTiles.contains(tile)) {
        if (event->type() == QEvent::MouseButtonDblClick) {
            m_variantDragTile = nullptr;
            QTimer::singleShot(0, this, [this, alt = SavedItem(m_variantTiles.value(tile))]() {
                swapStickyToItem(alt.resolve());
            });
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                m_variantDragTile = tile;
                m_variantDragStartPos = me->pos();
            }
        } else if (event->type() == QEvent::MouseMove && m_variantDragTile == tile) {
            auto *me = static_cast<QMouseEvent *>(event);
            if ((me->buttons() & Qt::LeftButton)
                && (me->pos() - m_variantDragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                m_variantDragTile = nullptr;
                const BrickLink::Item *alt = m_variantTiles.value(tile);
                const BrickLink::Color *col = (m_stickyLot && m_stickyLot->color())
                    ? m_stickyLot->color()
                    : (alt ? alt->defaultColor() : nullptr);
                if (alt)
                    CockpitItemDrag::startDrag(tile, alt, col);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_variantDragTile = nullptr;
        }
    }
    return QFrame::eventFilter(watched, event);
}

void CockpitInspectorWidget::refreshScanTab()
{
    updatePhonePanel();
    fitScanSourceStack();
    if (isDatabaseResetting())
        return;

    const auto p = currentPalette();
    m_variantTiles.clear();
    clearLayout(m_candidatesLayout);
    if (m_colorSwatchHost && m_colorSwatchHost->layout())
        clearLayout(m_colorSwatchHost->layout());

    // Row-sticky: follow the single selected row in the table when there is one.
    BrickLink::Lot *sticky = (m_view && m_view->model()) ? m_view->selectedRowLot() : nullptr;
    if (sticky != m_stickyLot)
        m_previewVariant = nullptr;
    m_stickyLot = sticky;
    if (m_previewVariant && sticky && (m_previewVariant == sticky->item()))
        m_previewVariant = nullptr;
    const bool rowMode = (sticky != nullptr);

    if (m_pictureWidget) {
        if (sticky && sticky->item()) {
            if (m_previewVariant)
                m_pictureWidget->setItemAndColor(m_previewVariant, sticky->color());
            else
                m_pictureWidget->setItemAndColor(sticky->item(), sticky->color());
        } else {
            m_pictureWidget->setItemAndColor(nullptr, nullptr);
        }
    }
    if (m_swapPreviewBtn) {
        const bool showSwap = sticky && sticky->item() && m_previewVariant && (m_previewVariant != sticky->item());
        m_swapPreviewBtn->setVisible(showSwap);
        if (showSwap) {
            const QString id = QString::fromLatin1(m_previewVariant->id());
            m_swapPreviewBtn->setText(tr("Swap to %1").arg(id));
            m_swapPreviewBtn->setAccessibleName(tr("Swap to %1").arg(id));
        }
    }
    if (m_compareCard)
        m_compareCard->setVisible(false);

    auto setRowControls = [this](bool on) {
        if (m_rowDeleteBtn)
            m_rowDeleteBtn->setVisible(on);
        if (m_rowCondBtn)
            m_rowCondBtn->setVisible(on);
        if (m_rowQtyMinusBtn)
            m_rowQtyMinusBtn->setVisible(on);
        if (m_rowQtyPlusBtn)
            m_rowQtyPlusBtn->setVisible(on);
        if (m_rowQtyLabel)
            m_rowQtyLabel->setVisible(on);
    };

    if (rowMode) {
        const auto meta = m_view->lotScanMeta(sticky);
        const QImage captured = meta.capturedPhoto;
        const BrickLink::Item *item = sticky->item();
        const BrickLink::Color *color = sticky->color();

        setRowControls(true);
        if (m_compareHeading) {
            const int row = m_view->model()->index(sticky).row() + 1;
            m_compareHeading->setText(item ? tr("Row %1 · %2").arg(row).arg(QString::fromLatin1(item->id()))
                                           : tr("SELECTED ROW"));
        }
        if (m_rowCondBtn)
            m_rowCondBtn->setText(sticky->condition() == BrickLink::Condition::New ? tr("New") : tr("Used"));
        if (m_rowQtyLabel)
            m_rowQtyLabel->setText(tr("×%1").arg(sticky->quantity()));
        if (m_candidatesHeading)
            m_candidatesHeading->setText(tr("ALTERNATE PARTS & MOLD VARIANTS"));

        if (!captured.isNull()) {
            m_capturedPhotoLabel->setVisible(true);
            m_capturedPhotoLabel->setPixmap(QPixmap::fromImage(captured).scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            m_capturedPhotoLabel->setPixmap(QPixmap());
            m_capturedPhotoLabel->setVisible(false);
        }
        if (item) {
            if (const QPixmap vt = partThumbnailPixmap(item, color, QSize(56, 56)); !vt.isNull()) {
                m_variantThumbLabel->setPixmap(vt);
            } else {
                m_variantThumbLabel->setPixmap(QPixmap());
                m_variantThumbLabel->setText(QString::fromLatin1(item->id()));
            }
            m_variantTitleLabel->setText(QString::fromLatin1(item->id()));
            m_variantSubLabel->setText(detachedFromDatabase(item->name())
                                       + (color ? (u" · "_qs + color->name()) : QString()));
            m_variantCurrentItem = item;
            if (m_variantCategoryChip) {
                if (item->category()) {
                    m_variantCategoryChip->setText(item->category()->name() + u" ↗"_qs);
                    m_variantCategoryChip->setVisible(true);
                } else {
                    m_variantCategoryChip->setVisible(false);
                }
            }
        }

        // Alternate parts picture grid: Brickognize candidates first, then BrickLink mold variants.
        const auto alts = m_view->alternateItemsForLot(sticky);
        auto *gridHost = new QWidget(m_candidatesHost);
        auto *grid = new QGridLayout(gridHost);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(6);
        constexpr int Cols = 4;
        int shown = 0;
        for (const BrickLink::Item *alt : alts) {
            if (!alt || shown >= 16)
                continue;
            auto *tile = new QToolButton(gridHost);
            tile->setFixedSize(64, 64);
            tile->setIconSize(QSize(54, 44));
            tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            tile->setText(QString::fromLatin1(alt->id()));
            tile->setToolTip(QString::fromLatin1(alt->id()) + u"  "_qs + alt->name());
            tile->setAccessibleName(tr("Swap to %1").arg(QString::fromLatin1(alt->id())));
            tile->setCursor(Qt::OpenHandCursor);
            const bool current = (alt == item);
            tile->setStyleSheet(QStringLiteral(
                "QToolButton { background: %1; border: %2px solid %3; border-radius: 6px; font-size: 9px; color: %4; padding: 1px; }"
                "QToolButton:hover { border-color: #EEAC28; }")
                .arg(p.cardBg)
                .arg(current ? 2 : 1)
                .arg(current ? p.gold : p.border, p.textMuted));
            if (const QPixmap pm = partThumbnailPixmap(alt, color, QSize(54, 44)); !pm.isNull())
                tile->setIcon(QIcon(pm));
            tile->setProperty("altVariant", true);
            tile->setAccessibleName(tr("Preview %1 in 3D").arg(QString::fromLatin1(alt->id())));
            tile->setToolTip(QString::fromLatin1(alt->id()) + u"  "_qs + alt->name()
                             + u"\n"_qs + tr("Click to preview 3D · Double-click to swap · ⋮⋮ Drag to add"));
            if (m_previewVariant && (alt == m_previewVariant) && !current) {
                tile->setStyleSheet(tile->styleSheet()
                    + QStringLiteral("QToolButton { border: 2px dashed #58a6ff; }"));
            }
            connect(tile, &QToolButton::clicked, this, [this, saved = SavedItem(alt)]() {
                BrickLink::Lot *lot = m_stickyLot;
                if (!lot)
                    return;
                const auto *clickedItem = saved.resolve();
                m_previewVariant = (clickedItem == lot->item()) ? nullptr : clickedItem;
                QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
            });
            tile->installEventFilter(this);
            m_variantTiles.insert(tile, alt);
            grid->addWidget(tile, shown / Cols, shown % Cols);
            ++shown;
        }
        if (shown <= 1) {
            auto *none = new QLabel(tr("No alternate parts or mold variants found for this row."), gridHost);
            none->setObjectName(u"CockpitMutedSmall"_qs);
            none->setWordWrap(true);
            grid->addWidget(none, 1, 0, 1, Cols);
        }
        m_candidatesLayout->addWidget(gridHost);

        // Colors: suggested color first (never hidden), then pinned colors, then known colors.
        if (m_colorSwatchHost && m_colorSwatchHost->layout() && item
            && item->itemType() && item->itemType()->hasColors()) {
            auto *sl = m_colorSwatchHost->layout();
            const BrickLink::Color *suggested = m_view->suggestedColorForLot(sticky);
            auto applyColor = [this](const BrickLink::Color *col) {
                BrickLink::Lot *lot = m_stickyLot;
                if (!m_view || !lot || !col || !m_view->model() || !m_view->model()->index(lot).isValid())
                    return;
                if (lot->color() == col)
                    return;
                BrickLink::Lot updated(*lot);
                updated.setColor(col);
                m_view->model()->changeLot(lot, updated);
            };
            if (suggested && (suggested->id() != 0)) {
                const bool matches = (color == suggested);
                auto *chip = new QToolButton(m_colorSwatchHost);
                chip->setObjectName(u"CockpitSuggestedColorChip"_qs);
                chip->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
                chip->setIcon(QIcon(QPixmap::fromImage(suggested->sampleImage(16, 16))));
                chip->setIconSize(QSize(16, 16));
                chip->setText(matches ? tr("Suggested ✓") : tr("Suggested"));
                chip->setToolTip(matches ? tr("Photo suggested color: %1 (current)").arg(suggested->name())
                                         : tr("Restore photo suggested color: %1").arg(suggested->name()));
                chip->setAccessibleName(tr("Suggested color %1").arg(suggested->name()));
                chip->setCursor(Qt::PointingHandCursor);
                chip->setStyleSheet(QStringLiteral("QToolButton { border: %1px solid %2; border-radius: 5px; padding: 1px 5px; font-size: 10px; color: %3; background: %4; }")
                                        .arg(matches ? 2 : 1)
                                        .arg(p.gold, p.textPrimary, p.cardBg));
                connect(chip, &QToolButton::clicked, this, [applyColor, saved = SavedColor(suggested)]() {
                    applyColor(saved.resolve());
                });
                sl->addWidget(chip);
            }

            QVector<const BrickLink::Color *> known = item->knownColors();
            if (known.isEmpty()) {
                static const uint commonIds[] = { 11, 1, 86, 85, 5, 7, 3, 6, 88, 2, 4, 15 };
                for (uint cid : commonIds) {
                    if (const auto *cc = BrickLink::core()->color(cid))
                        known.append(cc);
                }
            }
            const QSet<uint> pinned = Config::inst()->pinnedColorIds();
            QVector<const BrickLink::Color *> ordered;
            for (const auto *kc : std::as_const(known)) {
                if (kc && pinned.contains(kc->id()) && !ordered.contains(kc))
                    ordered.append(kc);
            }
            for (uint pid : pinned) {
                if (const auto *pc = BrickLink::core()->color(pid)) {
                    if (!ordered.contains(pc))
                        ordered.append(pc);
                }
            }
            for (const auto *kc : std::as_const(known)) {
                if (kc && !ordered.contains(kc))
                    ordered.append(kc);
            }
            const int maxSwatches = std::min(12, static_cast<int>(ordered.size()));
            for (int i = 0; i < maxSwatches; ++i) {
                const BrickLink::Color *col = ordered.at(i);
                auto *sw = new QToolButton(m_colorSwatchHost);
                sw->setFixedSize(22, 22);
                sw->setCursor(Qt::PointingHandCursor);
                sw->setToolTip(pinned.contains(col->id()) ? tr("%1 (Pinned)").arg(col->name())
                                                          : detachedFromDatabase(col->name()));
                sw->setAccessibleName(tr("Set color %1").arg(col->name()));
                sw->setIcon(QIcon(QPixmap::fromImage(col->sampleImage(16, 16))));
                sw->setIconSize(QSize(16, 16));
                const bool isCur = (col == color);
                sw->setStyleSheet(QStringLiteral("QToolButton { border: %1px solid %2; border-radius: 4px; background: %3; padding: 0; }")
                                      .arg(isCur ? 2 : 1)
                                      .arg(isCur ? p.gold : p.border, p.cardBg));
                connect(sw, &QToolButton::clicked, this, [applyColor, saved = SavedColor(col)]() {
                    applyColor(saved.resolve());
                });
                sl->addWidget(sw);
            }
            auto *allBtn = new QToolButton(m_colorSwatchHost);
            allBtn->setObjectName(u"CockpitGhostBtn"_qs);
            allBtn->setText(tr("All Colors..."));
            allBtn->setCursor(Qt::PointingHandCursor);
            connect(allBtn, &QToolButton::clicked, this, [this]() {
                BrickLink::Lot *lot = m_stickyLot;
                if (!m_view || !lot || !m_view->model() || !m_view->tableView())
                    return;
                const QModelIndex idx = m_view->model()->index(lot);
                if (idx.isValid())
                    m_view->tableView()->edit(m_view->model()->index(idx.row(), DocumentModel::Color));
            });
            sl->addWidget(allBtn);
            if (auto *box = qobject_cast<QBoxLayout *>(sl))
                box->addStretch(1);
            m_colorSwatchHost->setVisible(true);
        } else if (m_colorSwatchHost) {
            m_colorSwatchHost->setVisible(false);
        }
        return;
    }

    // No single row selected: show the latest scan (or a clean empty state).
    setRowControls(false);
    if (m_colorSwatchHost)
        m_colorSwatchHost->setVisible(false);
    m_capturedPhotoLabel->setVisible(true);
    if (m_candidatesHeading)
        m_candidatesHeading->setText(tr("LATEST SCAN CANDIDATES"));
    if (m_compareHeading)
        m_compareHeading->setText(tr("PHOTO vs SELECTED VARIANT"));

    QVector<View::LotScanCandidate> cands;
    QImage captured;
    int activeIdx = -1;
    if (m_quickAddBar) {
        for (const auto &lc : m_quickAddBar->lastCandidates())
            cands.append(View::LotScanCandidate { lc.item, lc.color, lc.score });
        captured = m_quickAddBar->lastScanPhoto();
        activeIdx = m_quickAddBar->activeCandidateIndex();
    }

    if (cands.isEmpty()) {
        m_capturedPhotoLabel->setPixmap(QPixmap());
        m_variantThumbLabel->setPixmap(QPixmap());
        m_variantTitleLabel->clear();
        m_variantSubLabel->clear();
        m_variantCurrentItem = nullptr;
        if (m_variantCategoryChip)
            m_variantCategoryChip->setVisible(false);
        const bool anyRows = m_view && m_view->model() && (m_view->model()->rowCount() > 0);
        auto *empty = new QLabel(anyRows
                                     ? tr("Select a row in the table to see its photo, alternate parts and colors.")
                                     : tr("Snap a part with your Webcam or Phone to see ranked matches with thumbnails and 1-click swap controls."),
                                 m_candidatesHost);
        empty->setObjectName(u"CockpitMutedSmall"_qs);
        empty->setWordWrap(true);
        m_candidatesLayout->addWidget(empty);
        return;
    }

    const auto &activeCand = (activeIdx >= 0 && activeIdx < cands.size()) ? cands.at(activeIdx) : cands.constFirst();
    if (activeCand.item) {
        if (!captured.isNull()) {
            m_capturedPhotoLabel->setPixmap(QPixmap::fromImage(captured).scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            m_capturedPhotoLabel->setPixmap(QPixmap());
            m_capturedPhotoLabel->setText(tr("Photo"));
        }
        if (const QPixmap vt = partThumbnailPixmap(activeCand.item, activeCand.color, QSize(56, 56)); !vt.isNull()) {
            m_variantThumbLabel->setPixmap(vt);
        } else {
            m_variantThumbLabel->setPixmap(QPixmap());
            m_variantThumbLabel->setText(QString::fromLatin1(activeCand.item->id()));
        }
        const int aPct = qBound(0, qRound(activeCand.score * 100.0), 100);
        m_variantTitleLabel->setText(QStringLiteral("#%1  %2 (%3%)")
                                         .arg(activeIdx + 1)
                                         .arg(QString::fromLatin1(activeCand.item->id()))
                                         .arg(aPct));
        m_variantSubLabel->setText(detachedFromDatabase(activeCand.item->name()));
    }

    for (int i = 0; i < cands.size(); ++i) {
        const auto &c = cands.at(i);
        if (!c.item)
            continue;
        const int pct = qBound(0, qRound(c.score * 100.0), 100);
        const bool isActive = (i == activeIdx);

        auto *row = new QFrame(m_candidatesHost);
        row->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 8px;")
                               .arg(isActive ? p.activeRowBg : p.surfaceBg,
                                    isActive ? p.navy : p.border));
        auto *rl = new QVBoxLayout(row);
        rl->setContentsMargins(8, 7, 8, 7);
        rl->setSpacing(5);

        auto *topRow = new QHBoxLayout();
        topRow->setContentsMargins(0, 0, 0, 0);
        topRow->setSpacing(8);

        auto *thumbLbl = new QLabel(row);
        thumbLbl->setFixedSize(72, 56);
        thumbLbl->setAlignment(Qt::AlignCenter);
        thumbLbl->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 5px;")
                                    .arg(p.cardBg, p.border));
        if (const QPixmap pm = partThumbnailPixmap(c.item, c.color, QSize(68, 52)); !pm.isNull())
            thumbLbl->setPixmap(pm);
        else
            thumbLbl->setText(QString::fromLatin1(c.item->id()));

        auto *infoCol = new QVBoxLayout();
        infoCol->setContentsMargins(0, 0, 0, 0);
        infoCol->setSpacing(2);

        auto *headLine = new QHBoxLayout();
        headLine->setContentsMargins(0, 0, 0, 0);
        auto *title = new QLabel(QStringLiteral("#%1  %2").arg(i + 1).arg(QString::fromLatin1(c.item->id())), row);
        title->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 13px; font-weight: 700;").arg(p.textPrimary));
        auto *pctLbl = new QLabel(QStringLiteral("%1%").arg(pct), row);
        pctLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 11px; font-weight: 700;").arg(p.textMuted));
        headLine->addWidget(title);
        headLine->addStretch(1);
        headLine->addWidget(pctLbl);

        auto *nameLbl = new QLabel(detachedFromDatabase(c.item->name()), row);
        nameLbl->setWordWrap(true);
        nameLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 11px;").arg(p.textMuted));

        infoCol->addLayout(headLine);
        infoCol->addWidget(nameLbl);
        topRow->addWidget(thumbLbl, 0);
        topRow->addLayout(infoCol, 1);

        auto *bar = new QProgressBar(row);
        bar->setProperty("cockpitBar", true);
        bar->setProperty("gold", isActive);
        bar->setTextVisible(false);
        bar->setFixedHeight(6);
        bar->setRange(0, 100);
        bar->setValue(pct);

        rl->addLayout(topRow);
        rl->addWidget(bar);

        if (isActive) {
            auto *actLbl = new QLabel(tr("● Active Match"), row);
            actLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 10px; font-weight: 700;")
                                      .arg(p.dark ? p.gold : p.navy));
            rl->addWidget(actLbl);
        } else {
            auto *swapBtn = new QPushButton(tr("Swap In-Place"), row);
            swapBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
            swapBtn->setCursor(Qt::PointingHandCursor);
            connect(swapBtn, &QPushButton::clicked, this, [this, i]() {
                if (m_quickAddBar)
                    m_quickAddBar->swapLastAddedToCandidate(i);
                QTimer::singleShot(0, this, &CockpitInspectorWidget::refreshScanTab);
            });
            rl->addWidget(swapBtn);
        }
        m_candidatesLayout->addWidget(row);
    }
}

void CockpitInspectorWidget::loadPhotoFromDisk()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open Part or Mat Photo"), QString(),
        tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (path.isEmpty())
        return;

    QImage img(path);
    if (img.isNull())
        return;

    if (scanSource() == SourceMultiPart) {
        processMultiPartImage(img);
    } else if (Scanner::core()) {
        const uint sid = Scanner::core()->scanDetailed(img, nullptr, true);
        if (sid) {
#if defined(BS_HAS_QT_MULTIMEDIA)
            m_singleWebcamScans.insert(sid, { img, View::ScanTarget(m_view) });
#endif
        }
    }
}

int CockpitInspectorWidget::processMultiPartImage(const QImage &image)
{
    if (image.isNull())
        return 0;

    m_mpSourcePhoto = image;
    m_mpParts.clear();
    m_savedMpParts.clear();

    const auto seg = Scanner::MultiPartSegmenter::segment(image);
    const auto crops = Scanner::MultiPartSegmenter::cropParts(image, seg.parts);

    for (int i = 0; i < seg.parts.size() && i < crops.size(); ++i) {
        MultiPartEntry entry;
        entry.id = ++m_lastMpEntryId;
        entry.target = View::ScanTarget(m_view);
        entry.box = seg.parts.at(i).boundingBox;
        entry.crop = crops.at(i);
        if (Scanner::core())
            entry.scanId = Scanner::core()->scanDetailed(entry.crop, nullptr, true);
        m_mpParts.append(entry);
    }

    m_mpStatusLabel->setText(m_mpParts.isEmpty()
        ? tr("No separated parts detected on mat. Spread parts slightly apart on a clean mat.")
        : tr("Detected %1 part(s) — identifying...").arg(m_mpParts.size()));

    updateMultiPartPreview();
    rebuildMultiPartCards();
    return static_cast<int>(m_mpParts.size());
}

void CockpitInspectorWidget::updateMultiPartPreview()
{
    if (m_mpSourcePhoto.isNull())
        return;

    QImage annotated = m_mpSourcePhoto.convertToFormat(QImage::Format_ARGB32);
    QPainter painter(&annotated);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const int penW = std::max(2, std::min(annotated.width(), annotated.height()) / 180);

    for (int i = 0; i < m_mpParts.size(); ++i) {
        const auto &e = m_mpParts.at(i);
        const QColor col = e.autoAdded ? QColor(u"#22c55e"_qs) : QColor(u"#eeac28"_qs);
        painter.setPen(QPen(col, penW));
        painter.drawRect(e.box);
    }
    painter.end();

    m_mpPreviewLabel->setPixmap(QPixmap::fromImage(annotated).scaled(280, 145, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void CockpitInspectorWidget::rebuildMultiPartCards()
{
    clearLayout(m_mpCardsLayout);
    const auto p = currentPalette();

    int autoCount = 0;
    int reviewCount = 0;

    for (int i = 0; i < m_mpParts.size(); ++i) {
        const auto &e = m_mpParts.at(i);
        if (e.autoAdded) {
            ++autoCount;
            continue;
        }
        if (e.handled || !e.item)
            continue;
        ++reviewCount;

        auto *card = new QFrame(m_mpCardsHost);
        card->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 7px;")
                                .arg(p.surfaceBg, p.border));
        auto *cl = new QHBoxLayout(card);
        cl->setContentsMargins(6, 5, 6, 5);
        cl->setSpacing(6);

        auto *thumb = new QLabel(card);
        thumb->setFixedSize(36, 28);
        thumb->setAlignment(Qt::AlignCenter);
        if (const QPixmap pm = partThumbnailPixmap(e.item, e.color, QSize(34, 26)); !pm.isNull())
            thumb->setPixmap(pm);
        else if (!e.crop.isNull())
            thumb->setPixmap(QPixmap::fromImage(e.crop).scaled(34, 26, Qt::KeepAspectRatio, Qt::SmoothTransformation));

        const int pct = qBound(0, qRound(e.score * 100.0), 100);
        auto *lbl = new QLabel(QStringLiteral("<b>%1</b> (%2%)<br>%3")
                                   .arg(QString::fromLatin1(e.item->id()))
                                   .arg(pct)
                                   .arg(e.item->name()), card);
        lbl->setWordWrap(true);
        lbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 11px;").arg(p.textPrimary));

        auto *addBtn = new QToolButton(card);
        addBtn->setText(tr("Add"));
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setObjectName(u"CockpitSmallBtn"_qs);
        connect(addBtn, &QToolButton::clicked, this, [this, id = e.id]() {
            addMultiPartEntry(id, false);
        });

        auto *skipBtn = new QToolButton(card);
        skipBtn->setText(u"×"_qs);
        skipBtn->setCursor(Qt::PointingHandCursor);
        skipBtn->setObjectName(u"CockpitSmallBtn"_qs);
        connect(skipBtn, &QToolButton::clicked, this, [this, id = e.id]() {
            for (auto &entry : m_mpParts) {
                if (entry.id == id) {
                    entry.handled = true;
                    QTimer::singleShot(0, this, &CockpitInspectorWidget::rebuildMultiPartCards);
                }
            }
        });

        cl->addWidget(thumb);
        cl->addWidget(lbl, 1);
        cl->addWidget(addBtn);
        cl->addWidget(skipBtn);
        m_mpCardsLayout->addWidget(card);
    }

    if (!m_mpParts.isEmpty()) {
        m_mpStatusLabel->setText(tr("%1 detected · %2 auto-added (>=80%) · %3 to review")
                                     .arg(m_mpParts.size())
                                     .arg(autoCount)
                                     .arg(reviewCount));
    }
}

void CockpitInspectorWidget::addMultiPartEntry(uint entryId, bool isAutoAdd)
{
    if (View::isDrawerPromptOpen()) {
        View::runAfterDrawerPrompt(this, [this, entryId, isAutoAdd]() {
            addMultiPartEntry(entryId, isAutoAdd);
        });
        return;
    }

    auto findEntry = [this, entryId]() {
        return std::find_if(m_mpParts.begin(), m_mpParts.end(), [entryId](const auto &e) {
            return e.id == entryId;
        });
    };

    auto it = findEntry();
    if (it == m_mpParts.end() || !it->item || it->handled || !m_view || !m_view->model())
        return;
    if (isAutoAdd && !it->target.matches(m_view))
        return; // the document was switched: leave this part up for review

    // Copies, because a new mat photo can replace m_mpParts while the drawer prompt is open
    const MultiPartEntry entry = *it;
    const QPointer<View> view = m_view;

    auto *lot = new BrickLink::Lot(entry.item, entry.color ? entry.color : BrickLink::core()->color(0));
    lot->setQuantity(1);
    const int condition = Config::inst()->value(u"MainWindow/SortingCockpit/StickyCondition"_qs,
                                                int(BrickLink::Condition::Used)).toInt();
    lot->setCondition((condition == int(BrickLink::Condition::New)) ? BrickLink::Condition::New
                                                                   : BrickLink::Condition::Used);
    if (view->isDrawerModeEnabled() && !entry.target.drawer().isEmpty())
        lot->setRemarks(entry.target.drawer());
    if (!view->addLotWithDrawer(lot, true) || !view)
        return; // cancelled: leave this part up for review
    if (auto *added = view->lastAddedLot(); added && !entry.candidates.isEmpty())
        view->setLotScanCandidates(added, entry.candidates, entry.crop);

    it = findEntry();
    if (it != m_mpParts.end()) {
        it->handled = true;
        it->autoAdded = true;
    }
    updateMultiPartPreview();
    QTimer::singleShot(0, this, &CockpitInspectorWidget::rebuildMultiPartCards);
}

void CockpitInspectorWidget::onDetailedScanFinished(uint scanId, const Scanner::Core::DetailedScanResult &result)
{
    if (isDatabaseResetting()) {
        onDetailedScanFailed(scanId, tr("Database update in progress — try again"));
        return;
    }
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_singleWebcamScans.contains(scanId)) {
        const SingleScan scan = m_singleWebcamScans.take(scanId);
        resetShutterBadge();
        if (!m_quickAddBar)
            return;
        QVector<QuickAddBar::ScanCandidate> cands;
        const BrickLink::Color *color = (!result.colors.isEmpty()) ? result.colors.constFirst().color : nullptr;
        const int maxC = std::min(5, static_cast<int>(result.items.size()));
        for (int i = 0; i < maxC; ++i) {
            if (result.items.at(i).item)
                cands.append(QuickAddBar::ScanCandidate { result.items.at(i).item, color, result.items.at(i).score });
        }
        m_quickAddBar->applyScannedCandidates(cands, Scanner::Core::cropPhotoToBoundingBox(scan.photo, result.boundingBox),
                                              scan.target);
        if (m_webcamStatusLabel) {
            m_webcamStatusLabel->setText(cands.isEmpty()
                ? (View::playFeedbackTone(View::FeedbackTone::NotRecognized),
                   tr("No match found — try repositioning the part."))
                : tr("Matched %1 (%2%)").arg(QString::fromLatin1(cands.first().item->id()))
                                        .arg(qBound(0, qRound(cands.first().score * 100.0), 100)));
        }
        return;
    }
#endif

    for (auto &entry : m_mpParts) {
        if (entry.scanId != scanId)
            continue;
        entry.scanId = 0;
        if (!result.items.isEmpty() && result.items.constFirst().item) {
            entry.item = result.items.constFirst().item;
            entry.score = result.items.constFirst().score;
            entry.color = (!result.colors.isEmpty() && result.colors.constFirst().color)
                    ? result.colors.constFirst().color
                    : BrickLink::core()->color(0);
            entry.candidates.clear();
            const int maxC = std::min(5, static_cast<int>(result.items.size()));
            for (int ci = 0; ci < maxC; ++ci) {
                if (result.items.at(ci).item)
                    entry.candidates.append(View::LotScanCandidate { result.items.at(ci).item, entry.color, result.items.at(ci).score });
            }

            // This can replace m_mpParts, so entry must not be used anymore afterwards
            if (entry.score >= MultiPartAutoAddThreshold)
                addMultiPartEntry(entry.id, true);
        }
        updateMultiPartPreview();
        QTimer::singleShot(0, this, &CockpitInspectorWidget::rebuildMultiPartCards);
        return;
    }
}

void CockpitInspectorWidget::onDetailedScanFailed(uint scanId, const QString &error)
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_singleWebcamScans.remove(scanId)) {
        resetShutterBadge();
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Scan error: %1").arg(error));
        return;
    }
#else
    Q_UNUSED(error);
#endif
    for (auto &entry : m_mpParts) {
        if (entry.scanId == scanId) {
            entry.scanId = 0;
            entry.handled = true;
            QTimer::singleShot(0, this, &CockpitInspectorWidget::rebuildMultiPartCards);
            return;
        }
    }
}

#if defined(BS_HAS_QT_MULTIMEDIA)
void CockpitInspectorWidget::refreshWebcamDevices()
{
    if (!m_webcamCombo)
        return;
    m_webcamCombo->clear();
    const auto devices = QMediaDevices::videoInputs();
    if (devices.isEmpty()) {
        m_webcamCombo->addItem(tr("No webcam detected"), QByteArray());
        m_webcamCombo->setEnabled(false);
        if (m_webcamToggleBtn)
            m_webcamToggleBtn->setEnabled(false);
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("No camera found. Connect a USB webcam or switch to Phone."));
        return;
    }

    m_webcamCombo->setEnabled(true);
    if (m_webcamToggleBtn)
        m_webcamToggleBtn->setEnabled(true);
    for (const auto &dev : devices)
        m_webcamCombo->addItem(dev.description(), dev.id());
    if (m_webcamStatusLabel)
        m_webcamStatusLabel->setText(tr("%1 camera(s) available — click Start Camera.").arg(devices.size()));
    syncShutterCameraList();
}

void CockpitInspectorWidget::startWebcam()
{
    stopWebcam();
    if (!m_webcamCombo || !m_captureSession)
        return;
    const QByteArray camId = m_webcamCombo->currentData().toByteArray();
    if (camId.isEmpty())
        return;

    QCameraDevice chosen;
    for (const auto &dev : QMediaDevices::videoInputs()) {
        if (dev.id() == camId) {
            chosen = dev;
            break;
        }
    }
    if (chosen.isNull())
        return;

    m_camera = std::make_unique<QCamera>(chosen);
    m_captureSession->setCamera(m_camera.get());
    m_camera->start();

    if (m_webcamToggleBtn)
        m_webcamToggleBtn->setText(tr("Stop"));
    if (m_webcamSnapSingleBtn)
        m_webcamSnapSingleBtn->setEnabled(true);
    if (m_webcamSnapMatBtn)
        m_webcamSnapMatBtn->setEnabled(true);
    if (m_webcamStatusLabel)
        m_webcamStatusLabel->setText(tr("Camera live — snap a single part or multi-part mat."));
    if (m_shutterWidget)
        m_shutterWidget->setStatus(CockpitShutterWidget::Live, tr("Snap"));
}

void CockpitInspectorWidget::stopWebcam()
{
    // Child widgets can already be gone while the inspector is being torn down at exit.
    if (m_destroying)
        return;
    m_pendingShutterSnap = false;
    m_shutterTimeout->stop();
    if (m_captureSession)
        m_captureSession->setCamera(nullptr);
    if (m_camera) {
        m_camera->stop();
        m_camera.reset();
    }
    if (m_webcamToggleBtn)
        m_webcamToggleBtn->setText(tr("Start"));
    if (m_webcamSnapSingleBtn)
        m_webcamSnapSingleBtn->setEnabled(false);
    if (m_webcamSnapMatBtn)
        m_webcamSnapMatBtn->setEnabled(false);
    if (m_shutterWidget) {
        m_shutterWidget->setLiveFrame(QImage());
        m_shutterWidget->setStatus(CockpitShutterWidget::Idle, tr("Ready"));
    }
}

void CockpitInspectorWidget::captureWebcamFrame(bool multiPartMode)
{
    if (!m_camera || !m_imageCapture || !m_imageCapture->isReadyForCapture())
        return;
    m_nextCaptureIsMultiPart = multiPartMode;
    m_imageCapture->capture();
}
#endif

// ============================================================================
// Built-In Catalog Implementation
// ============================================================================

void CockpitInspectorWidget::refreshCatalogTab()
{
    if (m_catalogSidebar && m_catalogSidebar->resultCount() == 0)
        m_catalogSidebar->refreshResults();
}

void CockpitInspectorWidget::setCatalogSearch(const QString &query)
{
    if (m_catalogSidebar)
        m_catalogSidebar->setSearchQuery(query);
}

int CockpitInspectorWidget::catalogResultCount() const
{
    return m_catalogSidebar ? m_catalogSidebar->resultCount() : 0;
}

void CockpitInspectorWidget::updateCatalogResults()
{
    if (!m_catResultList || !BrickLink::core())
        return;

    const QString query = m_catSearchEdit ? m_catSearchEdit->text().trimmed() : QString();
    const char typeFilter = m_catTypeCombo ? static_cast<char>(m_catTypeCombo->currentData().toInt()) : 0;
    const uint catFilter = m_catCategoryCombo ? m_catCategoryCombo->currentData().toUInt() : 0u;

    m_catResults.clear();
    m_catResultList->clear();

    constexpr int MaxResults = 40;

    if (!query.isEmpty()) {
        const auto ranked = QuickAddBar::rankItems(query, 120);
        for (const auto *it : ranked) {
            if (!it)
                continue;
            if (typeFilter != 0 && it->itemTypeId() != typeFilter)
                continue;
            if (catFilter != 0 && (!it->category() || it->category()->id() != catFilter))
                continue;
            m_catResults.append(it);
            if (m_catResults.size() >= MaxResults)
                break;
        }
    } else {
        for (const auto &it : BrickLink::core()->items()) {
            if (typeFilter != 0 && it.itemTypeId() != typeFilter)
                continue;
            if (catFilter != 0 && (!it.category() || it.category()->id() != catFilter))
                continue;
            m_catResults.append(&it);
            if (m_catResults.size() >= MaxResults)
                break;
        }
    }

    for (const auto *it : std::as_const(m_catResults)) {
        auto *row = new QListWidgetItem(
            QStringLiteral("%1 — %2").arg(QString::fromLatin1(it->id()), it->name()),
            m_catResultList);
        if (const QPixmap pm = partThumbnailPixmap(it, nullptr, QSize(44, 34)); !pm.isNull())
            row->setIcon(QIcon(pm));
    }

    if (m_catResultList->count() > 0)
        m_catResultList->setCurrentRow(0);
    else
        onCatalogSelectionChanged();
}

void CockpitInspectorWidget::populateCatalogColors(const BrickLink::Item *item)
{
    if (!m_catColorCombo || !BrickLink::core())
        return;

    const uint prevId = m_catColorCombo->currentData().toUInt();
    m_catColorCombo->clear();

    if (!item || (item->itemType() && !item->itemType()->hasColors())) {
        if (const auto *na = BrickLink::core()->color(0))
            m_catColorCombo->addItem(colorSwatchIcon(na), na->name(), na->id());
        m_catColorCombo->setEnabled(false);
        return;
    }

    m_catColorCombo->setEnabled(true);
    QSet<uint> seen;
    const auto known = item->knownColors();
    for (const auto *c : known) {
        if (c && !seen.contains(c->id())) {
            seen.insert(c->id());
            m_catColorCombo->addItem(colorSwatchIcon(c), c->name(), c->id());
        }
    }
    if (!seen.isEmpty())
        m_catColorCombo->insertSeparator(m_catColorCombo->count());

    for (const auto &c : BrickLink::core()->colors()) {
        if (!seen.contains(c.id()))
            m_catColorCombo->addItem(colorSwatchIcon(&c), c.name(), c.id());
    }

    const int prevIdx = (prevId != 0) ? m_catColorCombo->findData(prevId) : -1;
    m_catColorCombo->setCurrentIndex(prevIdx >= 0 ? prevIdx : 0);
}

void CockpitInspectorWidget::onCatalogSelectionChanged()
{
    const int row = m_catResultList ? m_catResultList->currentRow() : -1;
    m_catSelectedItem = (row >= 0 && row < m_catResults.size()) ? m_catResults.at(row) : nullptr;
    populateCatalogColors(m_catSelectedItem);
    if (m_catAddBtn)
        m_catAddBtn->setEnabled(m_view != nullptr && m_catSelectedItem != nullptr);
}

bool CockpitInspectorWidget::addSelectedCatalogItem()
{
    if (!m_catalogSidebar || !m_view || !m_view->model())
        return false;
    return m_catalogSidebar->triggerQuickAddSelected();
}

#if defined(BS_HAS_QT_MULTIMEDIA)
void CockpitInspectorWidget::handleAutoSnapFrame(const QVideoFrame &frame)
{
    if (!frame.isValid())
        return;
    if (m_shutterWidget && m_shutterWidget->isVisible()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastShutterFrameMs >= 55) {
            m_lastShutterFrameMs = now;
            const QImage img = frame.toImage();
            if (!img.isNull())
                m_shutterWidget->setLiveFrame(img);
        }
    }
    if (!m_autoSnapEnabled)
        return;
    if (!isVisible() || (currentTab() != TabScan) || (scanSource() != SourceWebcam))
        return;

    const QImage img = frame.toImage();
    if (img.isNull())
        return;
    const QImage small = img.scaled(64, 48, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                             .convertToFormat(QImage::Format_Grayscale8);
    QVector<quint8> cur(64 * 48);
    for (int y = 0; y < 48; ++y) {
        const uchar *line = small.constScanLine(y);
        for (int x = 0; x < 64; ++x)
            cur[y * 64 + x] = line[x];
    }

    auto meanDiff = [](const QVector<quint8> &a, const QVector<quint8> &b) {
        if (a.size() != b.size() || a.isEmpty())
            return 0.0;
        long long sum = 0;
        for (qsizetype i = 0; i < a.size(); ++i)
            sum += std::abs(int(a.at(i)) - int(b.at(i)));
        return double(sum) / double(a.size());
    };

    constexpr double MotionThreshold = 6.0;
    constexpr double StillThreshold = 2.5;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    if (m_autoSnapPrevFrame.isEmpty()) {
        m_autoSnapPrevFrame = cur;
        m_autoSnapStillFrame = cur;
        return;
    }

    const double frameDiff = meanDiff(cur, m_autoSnapPrevFrame);
    m_autoSnapPrevFrame = cur;

    if (!m_autoSnapArmed) {
        // Waiting for a clear scene change (part removed) before arming again.
        if (frameDiff > MotionThreshold) {
            m_autoSnapArmed = true;
            m_autoSnapMotionSeen = false;
            m_autoSnapStillSince = 0;
        }
        return;
    }

    if (frameDiff > MotionThreshold) {
        m_autoSnapMotionSeen = true;
        m_autoSnapStillSince = 0;
        m_autoSnapStillFrame = cur;
        return;
    }

    if (!m_autoSnapMotionSeen)
        return;

    if (meanDiff(cur, m_autoSnapStillFrame) > StillThreshold) {
        m_autoSnapStillFrame = cur;
        m_autoSnapStillSince = now;
        return;
    }
    if (m_autoSnapStillSince == 0) {
        m_autoSnapStillSince = now;
        return;
    }
    if ((now - m_autoSnapStillSince) >= 500) {
        m_autoSnapArmed = false;
        m_autoSnapMotionSeen = false;
        m_autoSnapStillSince = 0;
        captureWebcamFrame(false);
    }
}
#endif


// ============================================================================
// CockpitShutterWidget (Resizable Live Camera Preview Shutter Button)
// ============================================================================

CockpitShutterWidget::CockpitShutterWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(u"CockpitShutterWidget"_qs);
    setMinimumSize(84, 64);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setToolTip(tr("Click anywhere on the live preview to snap a part (or press your custom hotkey)"));

    m_flashTimer = new QTimer(this);
    m_flashTimer->setSingleShot(true);
    m_flashTimer->setInterval(180);
    connect(m_flashTimer, &QTimer::timeout, this, [this]() {
        m_flashing = false;
        update();
    });

    const QString savedKey = Config::inst()->value(u"MainWindow/SortingCockpit/ShutterHotkey"_qs, u"F9"_qs).toString();
    m_hotkey = QKeySequence(savedKey);

    m_hotkeyBtn = new QToolButton(this);
    m_hotkeyBtn->setObjectName(u"CockpitShutterHotkeyBtn"_qs);
    m_hotkeyBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_hotkeyBtn->setCursor(Qt::PointingHandCursor);
    m_hotkeyBtn->setToolTip(tr("Click to set custom keyboard shortcut for Shutter Snap"));
    m_hotkeyBtn->setStyleSheet(
        u"QToolButton { background: rgba(13, 17, 23, 195); color: #EEAC28; border: 1px solid rgba(238, 172, 40, 180); "
        "border-radius: 5px; padding: 2px 6px; font-size: 10px; font-weight: 700; } "
        "QToolButton:hover { background: #EEAC28; color: #111827; }"_qs);
    connect(m_hotkeyBtn, &QToolButton::clicked, this, &CockpitShutterWidget::openHotkeyPopover);

    m_hotkeyPopover = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    m_hotkeyPopover->setObjectName(u"CockpitShutterHotkeyPopover"_qs);
    m_hotkeyPopover->setStyleSheet(
        u"QFrame#CockpitShutterHotkeyPopover { background: #161b22; color: #e6edf3; border: 1.5px solid #EEAC28; border-radius: 8px; } "
        "QPushButton { background: #1a7f8a; color: #ffffff; border: none; border-radius: 5px; padding: 4px 8px; font-size: 11px; font-weight: 600; } "
        "QPushButton#CockpitShutterClearKeyBtn { background: #262c34; color: #c9d1d9; border: 1px solid #373e47; }"_qs);
    auto *popLay = new QVBoxLayout(m_hotkeyPopover);
    popLay->setContentsMargins(8, 8, 8, 8);
    popLay->setSpacing(6);
    auto *popLbl = new QLabel(tr("Shutter Shortcut:"), m_hotkeyPopover);
    popLbl->setStyleSheet(u"font-size: 11px; font-weight: 700;"_qs);
    popLay->addWidget(popLbl);

    m_hotkeyEdit = new QKeySequenceEdit(m_hotkey, m_hotkeyPopover);
    m_hotkeyEdit->setObjectName(u"CockpitShutterHotkeyEdit"_qs);
    m_hotkeyEdit->setMaximumSequenceLength(1);
    popLay->addWidget(m_hotkeyEdit);

    auto *popBtns = new QHBoxLayout();
    popBtns->setSpacing(5);
    auto *setBtn = new QPushButton(tr("Save"), m_hotkeyPopover);
    setBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(setBtn, &QPushButton::clicked, this, [this]() {
        setHotkey(m_hotkeyEdit->keySequence(), true);
        m_hotkeyPopover->hide();
    });
    auto *clrBtn = new QPushButton(tr("Clear"), m_hotkeyPopover);
    clrBtn->setObjectName(u"CockpitShutterClearKeyBtn"_qs);
    clrBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(clrBtn, &QPushButton::clicked, this, [this]() {
        m_hotkeyEdit->clear();
        setHotkey(QKeySequence(), true);
        m_hotkeyPopover->hide();
    });
    popBtns->addWidget(setBtn);
    popBtns->addWidget(clrBtn);
    popBtns->addStretch(1);
    popLay->addLayout(popBtns);

    // v2.9 Top-left compact camera selector pill (never triggers snap)
    m_cameraBtn = new QToolButton(this);
    m_cameraBtn->setObjectName(u"CockpitShutterCameraBtn"_qs);
    m_cameraBtn->setText(u"🎥 ▾"_qs);
    m_cameraBtn->setCursor(Qt::PointingHandCursor);
    m_cameraBtn->setToolTip(tr("Switch camera, stop preview, or open full Scanner"));
    m_cameraBtn->setPopupMode(QToolButton::InstantPopup);
    m_cameraBtn->setStyleSheet(
        u"QToolButton { background: rgba(13, 17, 23, 195); color: #e6edf3; border: 1px solid rgba(148, 163, 184, 150); "
        "border-radius: 5px; padding: 2px 5px; font-size: 10px; font-weight: 700; } "
        "QToolButton:hover { border-color: #EEAC28; color: #EEAC28; } "
        "QToolButton::menu-indicator { image: none; width: 0px; }"_qs);
    m_cameraMenu = new QMenu(this);
    m_cameraMenu->setObjectName(u"CockpitShutterCameraMenu"_qs);
    m_cameraBtn->setMenu(m_cameraMenu);
    rebuildCameraMenu();

    updateCameraBadge();
    updateHotkeyBadge();
}

void CockpitShutterWidget::setLiveFrame(const QImage &frame)
{
    m_liveFrame = frame;
    if (isVisible())
        update();
}

void CockpitShutterWidget::setStatus(Status status, const QString &text)
{
    m_status = status;
    m_statusText = text;
    if (isVisible())
        update();
}

void CockpitShutterWidget::triggerFlash()
{
    m_flashing = true;
    m_flashTimer->start();
    update();
}

void CockpitShutterWidget::setHotkey(const QKeySequence &seq, bool persist)
{
    m_hotkey = seq;
    if (persist)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ShutterHotkey"_qs, m_hotkey.toString(QKeySequence::PortableText));
    if (m_hotkeyEdit && m_hotkeyEdit->keySequence() != m_hotkey)
        m_hotkeyEdit->setKeySequence(m_hotkey);
    updateHotkeyBadge();
    emit hotkeyChanged(m_hotkey);
}

void CockpitShutterWidget::updateHotkeyBadge()
{
    if (!m_hotkeyBtn)
        return;
    const QString txt = m_hotkey.isEmpty() ? tr("Key") : m_hotkey.toString(QKeySequence::NativeText);
    m_hotkeyBtn->setText(txt);
    m_hotkeyBtn->adjustSize();
    m_hotkeyBtn->move(std::max(4, width() - m_hotkeyBtn->width() - 6), 6);
}

void CockpitShutterWidget::openHotkeyPopover()
{
    if (!m_hotkeyPopover || !m_hotkeyBtn)
        return;
    if (m_hotkeyEdit)
        m_hotkeyEdit->setKeySequence(m_hotkey);
    m_hotkeyPopover->adjustSize();
    const QPoint pos = m_hotkeyBtn->mapToGlobal(QPoint(m_hotkeyBtn->width() - m_hotkeyPopover->sizeHint().width(),
                                                       m_hotkeyBtn->height() + 4));
    m_hotkeyPopover->move(pos);
    m_hotkeyPopover->show();
    m_hotkeyPopover->raise();
    if (m_hotkeyEdit)
        m_hotkeyEdit->setFocus();
}

void CockpitShutterWidget::setAvailableCameras(const QVector<QPair<QByteArray, QString>> &cameras,
                                               const QByteArray &activeId)
{
    m_cameras = cameras;
    m_activeCameraId = activeId;
    rebuildCameraMenu();
    updateCameraBadge();
}

void CockpitShutterWidget::updateCameraBadge()
{
    if (!m_cameraBtn)
        return;
    m_cameraBtn->setText(width() < 120 ? u"🎥"_qs : u"🎥 ▾"_qs);
    m_cameraBtn->adjustSize();
    m_cameraBtn->move(6, 6);
    m_cameraBtn->raise();
}

void CockpitShutterWidget::rebuildCameraMenu()
{
    if (!m_cameraMenu)
        return;
    m_cameraMenu->clear();
    if (m_cameras.isEmpty()) {
        auto *noneAct = m_cameraMenu->addAction(tr("No cameras detected"));
        noneAct->setEnabled(false);
    } else {
        for (const auto &cam : std::as_const(m_cameras)) {
            auto *act = m_cameraMenu->addAction(cam.second);
            act->setCheckable(true);
            act->setChecked(!m_activeCameraId.isEmpty() && cam.first == m_activeCameraId);
            act->setData(cam.first);
            connect(act, &QAction::triggered, this, [this, id = cam.first]() {
                m_activeCameraId = id;
                rebuildCameraMenu();
                emit cameraSelected(id);
            });
        }
    }
    m_cameraMenu->addSeparator();
    auto *stopAct = m_cameraMenu->addAction(tr("Stop Camera"));
    stopAct->setObjectName(u"CockpitShutterStopCamAction"_qs);
    connect(stopAct, &QAction::triggered, this, &CockpitShutterWidget::stopCameraRequested);

    auto *fullAct = m_cameraMenu->addAction(tr("Show Full Scanner"));
    fullAct->setObjectName(u"CockpitShutterShowScannerAction"_qs);
    connect(fullAct, &QAction::triggered, this, &CockpitShutterWidget::showFullScannerRequested);
}

void CockpitShutterWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateCameraBadge();
    updateHotkeyBadge();
}

void CockpitShutterWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        triggerFlash();
        emit snapRequested();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void CockpitShutterWidget::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(event);
}

void CockpitShutterWidget::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QWidget::leaveEvent(event);
}

void CockpitShutterWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF r = QRectF(rect()).adjusted(2.0, 2.0, -2.0, -2.0);
    QPainterPath clip;
    clip.addRoundedRect(r, 8.0, 8.0);
    p.save();
    p.setClipPath(clip);

    p.fillRect(r, QColor(u"#0d1117"_qs));
    if (!m_liveFrame.isNull()) {
        const QSize target = m_liveFrame.size().scaled(r.size().toSize(), Qt::KeepAspectRatioByExpanding);
        const QRectF dest(r.center().x() - target.width() / 2.0,
                          r.center().y() - target.height() / 2.0,
                          target.width(), target.height());
        p.drawImage(dest, m_liveFrame);
    } else {
        p.setPen(QColor(u"#c9d1d9"_qs));
        QFont f = font();
        f.setPointSize(width() < 130 ? 8 : 10);
        f.setBold(true);
        p.setFont(f);
        const QString msg = (width() < 130) ? tr("📷 Snap") : tr("📷 Click to start & snap");
        p.drawText(r.adjusted(6, 18, -6, -18), Qt::AlignCenter | Qt::TextWordWrap, msg);
    }

    const QString pillTxt = m_statusText.isEmpty()
        ? (m_status == Live ? tr("Snap") : (m_status == Scanning ? tr("Scanning…") : tr("Ready")))
        : m_statusText;
    QFont pf = font();
    pf.setPointSize(9);
    pf.setBold(true);
    p.setFont(pf);
    const QFontMetrics pfm(pf);
    const int pw = std::min(int(r.width()) - 14, pfm.horizontalAdvance(pillTxt) + 24);
    const int ph = 20;
    const QRectF pillR(r.left() + 6.0, r.bottom() - ph - 6.0, std::max(44, pw), ph);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(13, 17, 23, 195));
    p.drawRoundedRect(pillR, 6.0, 6.0);

    const QColor dotCol = (m_status == Live)
        ? QColor(u"#22c55e"_qs)
        : (m_status == Scanning ? QColor(u"#EEAC28"_qs) : QColor(u"#8b949e"_qs));
    p.setBrush(dotCol);
    p.drawEllipse(QPointF(pillR.left() + 9.0, pillR.center().y()), 3.5, 3.5);

    p.setPen(QColor(u"#e6edf3"_qs));
    const QRectF txtR = pillR.adjusted(17.0, 0.0, -5.0, 0.0);
    p.drawText(txtR, Qt::AlignLeft | Qt::AlignVCenter,
               pfm.elidedText(pillTxt, Qt::ElideRight, int(txtR.width())));

    if (m_flashing) {
        p.fillRect(r, QColor(255, 255, 255, 90));
    }
    p.restore();

    const QColor borderCol = m_flashing
        ? QColor(u"#ffffff"_qs)
        : (m_hovered ? QColor(u"#EEAC28"_qs) : QColor(u"#30363d"_qs));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(borderCol, (m_flashing || m_hovered) ? 2.5 : 1.2));
    p.drawRoundedRect(r, 8.0, 8.0);
}

void CockpitInspectorWidget::triggerShutterSnap()
{
    if (m_shutterWidget)
        m_shutterWidget->triggerFlash();

    if (!m_shutterCamera.isOpen()) {
        if (m_shutterCamera.isAvailable())
            m_shutterCamera.open();
        if (!m_shutterCamera.isOpen()) {
            if (m_shutterWidget)
                m_shutterWidget->setStatus(CockpitShutterWidget::Idle, tr("No camera"));
            return;
        }
    } else if (m_pendingShutterSnap) {
        return; // one snap is waiting already
    }

    // Never restart an open camera: wait for it instead
    if (m_shutterCamera.isReady()) {
        captureShutterFrame();
    } else {
        m_pendingShutterSnap = true;
        m_shutterTimeout->start();
        if (m_shutterWidget)
            m_shutterWidget->setStatus(CockpitShutterWidget::Scanning, tr("Starting…"));
    }
}

void CockpitInspectorWidget::initShutterCamera()
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    m_shutterCamera.isOpen = [this]() { return m_camera && m_imageCapture; };
    m_shutterCamera.isReady = [this]() { return m_imageCapture && m_imageCapture->isReadyForCapture(); };
    m_shutterCamera.isAvailable = [this]() {
        return m_webcamCombo && !m_webcamCombo->currentData().toByteArray().isEmpty();
    };
    m_shutterCamera.open = [this]() { startWebcam(); };
    m_shutterCamera.capture = [this]() { captureWebcamFrame(false); };
#else
    m_shutterCamera.isOpen = m_shutterCamera.isReady = m_shutterCamera.isAvailable = []() { return false; };
    m_shutterCamera.open = m_shutterCamera.capture = []() { };
#endif

    m_shutterTimeout = new QTimer(this);
    m_shutterTimeout->setSingleShot(true);
    m_shutterTimeout->setInterval(5000);
    connect(m_shutterTimeout, &QTimer::timeout, this, [this]() {
        m_pendingShutterSnap = false;
        resetShutterBadge();
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("The camera did not get ready — try again."));
    });
}

void CockpitInspectorWidget::setShutterTimeout(int msec)
{
    m_shutterTimeout->setInterval(msec);
}

void CockpitInspectorWidget::captureShutterFrame()
{
    if (m_shutterWidget)
        m_shutterWidget->setStatus(CockpitShutterWidget::Scanning, tr("Scanning…"));
    m_shutterCamera.capture();
}

void CockpitInspectorWidget::onShutterCameraReady(bool ready)
{
    if (!ready || !m_pendingShutterSnap)
        return;
    m_pendingShutterSnap = false;
    m_shutterTimeout->stop();
    captureShutterFrame();
}

void CockpitInspectorWidget::onShutterCaptureFailed(const QString &error)
{
    m_pendingShutterSnap = false;
    m_shutterTimeout->stop();
    resetShutterBadge();
    if (m_webcamStatusLabel)
        m_webcamStatusLabel->setText(tr("Camera error: %1").arg(error));
}

void CockpitInspectorWidget::resetShutterBadge()
{
    if (!m_shutterWidget || m_pendingShutterSnap)
        return;
    if (m_shutterCamera.isOpen())
        m_shutterWidget->setStatus(CockpitShutterWidget::Live, tr("Snap"));
    else
        m_shutterWidget->setStatus(CockpitShutterWidget::Idle, tr("Ready"));
}

void CockpitInspectorWidget::setScannerHorizontalMode(bool horizontal)
{
    if (m_scannerPageLayout)
        m_scannerPageLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    if (m_scannerControlsPanel)
        m_scannerControlsPanel->setMaximumWidth(horizontal ? 220 : QWIDGETSIZE_MAX);
}

void CockpitInspectorWidget::setVariantsHorizontalMode(bool horizontal)
{
    if (m_variantsPageLayout)
        m_variantsPageLayout->setDirection(horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}


void CockpitInspectorWidget::syncShutterCameraList()
{
    if (!m_shutterWidget)
        return;
    QVector<QPair<QByteArray, QString>> cams;
    QByteArray activeId;
    if (m_webcamCombo) {
        for (int i = 0; i < m_webcamCombo->count(); ++i) {
            const QByteArray id = m_webcamCombo->itemData(i).toByteArray();
            if (!id.isEmpty())
                cams.append({ id, m_webcamCombo->itemText(i) });
        }
        activeId = m_webcamCombo->currentData().toByteArray();
    }
    m_shutterWidget->setAvailableCameras(cams, activeId);
}

void CockpitInspectorWidget::selectWebcamById(const QByteArray &deviceId, bool startIfIdle)
{
    if (deviceId.isEmpty())
        return;
    bool foundInCombo = false;
    if (m_webcamCombo) {
        const int idx = m_webcamCombo->findData(deviceId);
        if (idx >= 0) {
            const QSignalBlocker b(m_webcamCombo);
            m_webcamCombo->setCurrentIndex(idx);
            foundInCombo = true;
        }
    }
    if (foundInCombo)
        syncShutterCameraList();
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_camera) {
        stopWebcam();
        startWebcam();
    } else if (startIfIdle) {
        startWebcam();
    }
#else
    Q_UNUSED(startIfIdle)
#endif
}
