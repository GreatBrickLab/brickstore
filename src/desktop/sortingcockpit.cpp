// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>

#include <QButtonGroup>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMap>
#include <QPalette>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "bricklink/category.h"
#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/item.h"
#include "bricklink/lot.h"
#include "bricklink/picture.h"
#include "bricklink/priceguide.h"
#include "common/currency.h"
#include "common/document.h"
#include "common/documentmodel.h"
#include "quickaddbar.h"
#include "sortingcockpit.h"
#include "view.h"

namespace {

struct CockpitPalette {
    bool dark = false;
    QString surfaceBg;
    QString cardBg;
    QString cardHoverBg;
    QString border;
    QString textPrimary;
    QString textMuted;
    QString navy = u"#033D4F"_qs;
    QString navyHover = u"#055068"_qs;
    QString gold = u"#EEAC28"_qs;
    QString goldSoftBg;
    QString activeRowBg;
    QString successBg;
    QString successFg;
    QString warnBg;
    QString warnFg;
};

CockpitPalette paletteFor(const QWidget *w)
{
    CockpitPalette p;
    p.dark = w->palette().color(QPalette::Window).lightness() < 128;
    if (p.dark) {
        p.surfaceBg   = u"#161B22"_qs;
        p.cardBg      = u"#1F2630"_qs;
        p.cardHoverBg = u"#273140"_qs;
        p.border      = u"#2D3748"_qs;
        p.textPrimary = u"#F1F5F9"_qs;
        p.textMuted   = u"#94A3B8"_qs;
        p.navy        = u"#0B556E"_qs;
        p.navyHover   = u"#0F6A88"_qs;
        p.goldSoftBg  = u"rgba(238, 172, 40, 0.18)"_qs;
        p.activeRowBg = u"rgba(11, 85, 110, 0.35)"_qs;
        p.successBg   = u"rgba(34, 197, 94, 0.16)"_qs;
        p.successFg   = u"#4ADE80"_qs;
        p.warnBg      = u"rgba(245, 158, 11, 0.16)"_qs;
        p.warnFg      = u"#FBBF24"_qs;
    } else {
        p.surfaceBg   = u"#F6F8FA"_qs;
        p.cardBg      = u"#FFFFFF"_qs;
        p.cardHoverBg = u"#EEF3F7"_qs;
        p.border      = u"#DCE3EA"_qs;
        p.textPrimary = u"#0F172A"_qs;
        p.textMuted   = u"#64748B"_qs;
        p.navy        = u"#033D4F"_qs;
        p.navyHover   = u"#055068"_qs;
        p.goldSoftBg  = u"#FEF6E4"_qs;
        p.activeRowBg = u"#E6F1F5"_qs;
        p.successBg   = u"#ECFDF3"_qs;
        p.successFg   = u"#15803D"_qs;
        p.warnBg      = u"#FFFBEB"_qs;
        p.warnFg      = u"#B45309"_qs;
    }
    return p;
}

void clearLayout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }
}

QString formatCurrency(double val, const QString &ccode)
{
    return Currency::toDisplayString(val, ccode.isEmpty() ? u"USD"_qs : ccode, 2);
}

} // namespace

// ============================================================================
// CockpitAnalytics
// ============================================================================

CockpitAnalytics CockpitAnalytics::compute(const DocumentModel *model, const QString &activeDrawer)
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
            if (!lot)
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

    // Always include activeDrawer even if empty yet so user sees it in the rail
    if (!trimmedActive.isEmpty() && !drawerMap.contains(trimmedActive)) {
        DrawerStat ds;
        ds.key = trimmedActive;
        ds.label = trimmedActive;
        drawerMap.insert(trimmedActive, ds);
    }

    // Order: active drawer first (if present), then named drawers alphabetically, then (No Drawer)
    if (!trimmedActive.isEmpty() && drawerMap.contains(trimmedActive)) {
        result.drawers.append(drawerMap.take(trimmedActive));
    }
    DrawerStat noDrawerStat;
    const bool hasNoDrawer = drawerMap.contains(u"__EMPTY__"_qs);
    if (hasNoDrawer)
        noDrawerStat = drawerMap.take(u"__EMPTY__"_qs);

    for (auto it = drawerMap.cbegin(); it != drawerMap.cend(); ++it)
        result.drawers.append(it.value());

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
    setMinimumWidth(196);
    setMaximumWidth(280);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // Active Drawer Card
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
    m_newDrawerBtn->setToolTip(tr("Start a new drawer (Ctrl+Shift+D)"));
    connect(m_newDrawerBtn, &QPushButton::clicked, this, &DrawerRailWidget::newDrawerRequested);

    cardLayout->addWidget(caption);
    cardLayout->addLayout(pillRow);
    cardLayout->addWidget(m_newDrawerBtn);

    root->addWidget(m_activeCard, 0);

    auto *listHeader = new QLabel(tr("DRAWERS IN FILE"), this);
    listHeader->setObjectName(u"CockpitSectionCaption"_qs);
    root->addWidget(listHeader, 0);

    m_listScroll = new QScrollArea(this);
    m_listScroll->setObjectName(u"CockpitRailScroll"_qs);
    m_listScroll->setWidgetResizable(true);
    m_listScroll->setFrameShape(QFrame::NoFrame);
    m_listScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_listContainer = new QWidget(m_listScroll);
    m_listContainer->setObjectName(u"CockpitRailContainer"_qs);
    m_listLayout = new QVBoxLayout(m_listContainer);
    m_listLayout->setContentsMargins(0, 0, 0, 0);
    m_listLayout->setSpacing(4);
    m_listScroll->setWidget(m_listContainer);

    root->addWidget(m_listScroll, 1);

    applyTheme();
    refresh();
}

void DrawerRailWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange)
        applyTheme();
}

void DrawerRailWidget::applyTheme()
{
    const auto p = paletteFor(this);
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
            color: %7;
            border: 1px solid %8;
            border-radius: 6px;
            padding: 3px 9px;
            font-size: 13px;
            font-weight: 700;
        }
        QLabel#CockpitMutedText {
            color: %6;
            font-size: 11px;
            font-weight: 600;
        }
        QPushButton#CockpitPrimaryBtn {
            background: %7;
            color: #FFFFFF;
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
            padding: 8px 10px;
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
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold, p.goldSoftBg, p.navyHover, p.activeRowBg));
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
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &) { refresh(); });
        connect(m_view, &View::drawerFilterChanged, this, [this](const QString &, bool) { refresh(); });
        if (m_model) {
            auto sched = [this]() { refresh(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
    }
    refresh();
}

void DrawerRailWidget::refresh()
{
    const QString activeDrawer = m_view ? m_view->activeDrawer() : QString();
    const bool filterActive = m_view && m_view->hasDrawerFilter();
    const QString currentFilter = m_view ? m_view->drawerFilter() : QString();

    const auto analytics = CockpitAnalytics::compute(m_model, activeDrawer);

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

    clearLayout(m_listLayout);

    // "All Drawers" row
    {
        auto *allBtn = new QPushButton(m_listContainer);
        allBtn->setProperty("cockpitRow", true);
        allBtn->setProperty("selected", !filterActive);
        allBtn->setCursor(Qt::PointingHandCursor);
        allBtn->setText(tr("All Drawers\n%1 lots · %2 pcs")
                            .arg(analytics.totalLots)
                            .arg(analytics.totalPieces));
        connect(allBtn, &QPushButton::clicked, this, [this]() {
            if (m_view)
                m_view->clearDrawerFilter();
        });
        m_listLayout->addWidget(allBtn);
    }

    for (const auto &ds : analytics.drawers) {
        const bool isActive = !activeDrawer.isEmpty() && (ds.key == activeDrawer);
        const bool isSelected = filterActive && (currentFilter == ds.key);

        auto *rowBtn = new QPushButton(m_listContainer);
        rowBtn->setProperty("cockpitRow", true);
        rowBtn->setProperty("activeDrawer", isActive);
        rowBtn->setProperty("selected", isSelected);
        rowBtn->setCursor(Qt::PointingHandCursor);

        const QString titleLine = isActive
                ? tr("%1  ● Active").arg(ds.label)
                : ds.label;
        rowBtn->setText(QStringLiteral("%1\n%2 lots · %3 pcs")
                            .arg(titleLine)
                            .arg(ds.lots)
                            .arg(ds.pieces));
        const QString key = ds.key;
        connect(rowBtn, &QPushButton::clicked, this, [this, key]() {
            if (m_view)
                m_view->setDrawerFilter(key);
        });
        m_listLayout->addWidget(rowBtn);
    }

    m_listLayout->addStretch(1);
}

// ============================================================================
// CockpitTopBar
// ============================================================================

CockpitTopBar::CockpitTopBar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitTopBar"_qs);
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // Tier 1: Main Header Bar
    m_headerBar = new QFrame(this);
    m_headerBar->setObjectName(u"CockpitHeaderBar"_qs);
    m_headerBar->setMinimumHeight(48);
    auto *hLayout = new QHBoxLayout(m_headerBar);
    hLayout->setContentsMargins(14, 8, 14, 8);
    hLayout->setSpacing(10);

    m_brandBadge = new QLabel(tr("SORTING COCKPIT"), m_headerBar);
    m_brandBadge->setObjectName(u"CockpitBrandBadge"_qs);

    m_docTitleLabel = new QLabel(tr("No Document"), m_headerBar);
    m_docTitleLabel->setObjectName(u"CockpitDocTitle"_qs);

    m_summaryPill = new QLabel(tr("0 lots · 0 pcs · 0.0 oz"), m_headerBar);
    m_summaryPill->setObjectName(u"CockpitSummaryPill"_qs);

    m_autoAddBtn = new QToolButton(m_headerBar);
    m_autoAddBtn->setObjectName(u"CockpitAutoAddBtn"_qs);
    m_autoAddBtn->setCheckable(true);
    m_autoAddBtn->setCursor(Qt::PointingHandCursor);
    m_autoAddBtn->setText(tr("Auto-Add: OFF"));
    m_autoAddBtn->setToolTip(tr("Automatically add #1 phone scan match to the active drawer"));

    m_phoneScanBtn = new QPushButton(tr("Phone Scan"), m_headerBar);
    m_phoneScanBtn->setObjectName(u"CockpitPhoneScanBtn"_qs);
    m_phoneScanBtn->setCursor(Qt::PointingHandCursor);
    connect(m_phoneScanBtn, &QPushButton::clicked, this, &CockpitTopBar::phoneScanRequested);

    m_inspectorBtn = new QToolButton(m_headerBar);
    m_inspectorBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_inspectorBtn->setCheckable(true);
    m_inspectorBtn->setChecked(true);
    m_inspectorBtn->setCursor(Qt::PointingHandCursor);
    m_inspectorBtn->setText(tr("Inspector"));
    connect(m_inspectorBtn, &QToolButton::toggled, this, &CockpitTopBar::inspectorToggled);

    m_classicViewBtn = new QToolButton(m_headerBar);
    m_classicViewBtn->setObjectName(u"CockpitGhostBtn"_qs);
    m_classicViewBtn->setCursor(Qt::PointingHandCursor);
    m_classicViewBtn->setText(tr("← Classic View"));
    m_classicViewBtn->setToolTip(tr("Return to Classic BrickStore layout (Ctrl+Shift+K)"));
    connect(m_classicViewBtn, &QToolButton::clicked, this, &CockpitTopBar::classicViewRequested);

    hLayout->addWidget(m_brandBadge, 0);
    hLayout->addWidget(m_docTitleLabel, 0);
    hLayout->addWidget(m_summaryPill, 0);
    hLayout->addStretch(1);
    hLayout->addWidget(m_autoAddBtn, 0);
    hLayout->addWidget(m_phoneScanBtn, 0);
    hLayout->addWidget(m_inspectorBtn, 0);
    hLayout->addWidget(m_classicViewBtn, 0);

    outer->addWidget(m_headerBar, 0);

    // Tier 2: Runner-Up Swap Strip (auto-shown when scan candidates exist)
    m_runnerUpStrip = new QFrame(this);
    m_runnerUpStrip->setObjectName(u"CockpitRunnerUpStrip"_qs);
    m_runnerUpStrip->setVisible(false);
    auto *rLayout = new QHBoxLayout(m_runnerUpStrip);
    rLayout->setContentsMargins(14, 5, 14, 5);
    rLayout->setSpacing(8);

    m_runnerUpPrefix = new QLabel(m_runnerUpStrip);
    m_runnerUpPrefix->setObjectName(u"CockpitRunnerUpPrefix"_qs);

    m_pillsContainer = new QWidget(m_runnerUpStrip);
    m_pillsLayout = new QHBoxLayout(m_pillsContainer);
    m_pillsLayout->setContentsMargins(0, 0, 0, 0);
    m_pillsLayout->setSpacing(6);

    m_undoBtn = new QToolButton(m_runnerUpStrip);
    m_undoBtn->setObjectName(u"CockpitUndoBtn"_qs);
    m_undoBtn->setCursor(Qt::PointingHandCursor);
    m_undoBtn->setText(tr("Undo"));
    m_undoBtn->setToolTip(tr("Undo last added part (Ctrl+Z)"));
    connect(m_undoBtn, &QToolButton::clicked, this, &CockpitTopBar::undoRequested);

    m_dismissBtn = new QToolButton(m_runnerUpStrip);
    m_dismissBtn->setObjectName(u"CockpitDismissBtn"_qs);
    m_dismissBtn->setCursor(Qt::PointingHandCursor);
    m_dismissBtn->setText(u"×"_qs);
    m_dismissBtn->setToolTip(tr("Dismiss scan strip"));
    connect(m_dismissBtn, &QToolButton::clicked, this, [this]() {
        if (m_quickAddBar)
            m_quickAddBar->clearScanCandidates();
    });

    rLayout->addWidget(m_runnerUpPrefix, 0);
    rLayout->addWidget(m_pillsContainer, 0);
    rLayout->addStretch(1);
    rLayout->addWidget(m_undoBtn, 0);
    rLayout->addWidget(m_dismissBtn, 0);

    outer->addWidget(m_runnerUpStrip, 0);

    applyTheme();
}

void CockpitTopBar::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange)
        applyTheme();
}

void CockpitTopBar::applyTheme()
{
    const auto p = paletteFor(this);
    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitHeaderBar {
            background: %2;
            border-bottom: 1px solid %4;
        }
        QLabel#CockpitBrandBadge {
            background: %7;
            color: %8;
            border-radius: 5px;
            padding: 3px 8px;
            font-size: 10px;
            font-weight: 800;
            letter-spacing: 0.8px;
        }
        QLabel#CockpitDocTitle {
            color: %5;
            font-size: 14px;
            font-weight: 700;
        }
        QLabel#CockpitSummaryPill {
            background: %1;
            color: %6;
            border: 1px solid %4;
            border-radius: 10px;
            padding: 3px 10px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitAutoAddBtn {
            background: %1;
            color: %6;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 5px 10px;
            font-size: 12px;
            font-weight: 600;
        }
        QToolButton#CockpitAutoAddBtn:checked {
            background: %12;
            color: %13;
            border: 1px solid %13;
        }
        QPushButton#CockpitPhoneScanBtn {
            background: %7;
            color: #FFFFFF;
            border: none;
            border-radius: 7px;
            padding: 6px 12px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitPhoneScanBtn:hover {
            background: %10;
        }
        QToolButton#CockpitGhostBtn {
            background: transparent;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 5px 10px;
            font-size: 12px;
            font-weight: 600;
        }
        QToolButton#CockpitGhostBtn:hover {
            background: %3;
        }
        QToolButton#CockpitGhostBtn:checked {
            background: %11;
            border: 1px solid %7;
            color: %5;
        }
        QFrame#CockpitRunnerUpStrip {
            background: %9;
            border-bottom: 1px solid %8;
        }
        QLabel#CockpitRunnerUpPrefix {
            color: %5;
            font-size: 11px;
            font-weight: 700;
        }
        QToolButton[candPill="true"] {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 12px;
            padding: 3px 10px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton[candPill="true"]:hover {
            border-color: %7;
        }
        QToolButton[candPill="true"][active="true"] {
            background: %7;
            color: #FFFFFF;
            border: 1px solid %7;
        }
        QToolButton#CockpitUndoBtn {
            background: %2;
            color: %5;
            border: 1px solid %4;
            border-radius: 6px;
            padding: 3px 9px;
            font-size: 11px;
            font-weight: 600;
        }
        QToolButton#CockpitDismissBtn {
            background: transparent;
            color: %6;
            border: none;
            font-size: 14px;
            font-weight: 700;
            padding: 0 4px;
        }
    )").arg(p.surfaceBg, p.cardBg, p.cardHoverBg, p.border, p.textPrimary, p.textMuted,
            p.navy, p.gold, p.goldSoftBg, p.navyHover, p.activeRowBg, p.successBg, p.successFg));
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

    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::windowTitleChanged, this, [this]() { refreshSummary(); });
        if (m_model) {
            auto sched = [this]() { refreshSummary(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
    }

    if (m_quickAddBar) {
        m_autoAddBtn->blockSignals(true);
        m_autoAddBtn->setChecked(m_quickAddBar->isAutoAddOnScan());
        m_autoAddBtn->setText(m_quickAddBar->isAutoAddOnScan() ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
        m_autoAddBtn->blockSignals(false);

        connect(m_autoAddBtn, &QToolButton::toggled, m_quickAddBar, [this](bool on) {
            if (m_quickAddBar)
                m_quickAddBar->setAutoAddOnScan(on);
        });
        connect(m_quickAddBar, &QuickAddBar::autoAddOnScanChanged, this, [this](bool on) {
            m_autoAddBtn->blockSignals(true);
            m_autoAddBtn->setChecked(on);
            m_autoAddBtn->setText(on ? tr("Auto-Add: ON") : tr("Auto-Add: OFF"));
            m_autoAddBtn->blockSignals(false);
        });
        connect(m_quickAddBar, &QuickAddBar::scanCandidatesChanged, this, &CockpitTopBar::refreshCandidates);
        connect(m_quickAddBar, &QuickAddBar::phoneCameraStateChanged, this,
                [this](bool running, bool connected, const QString &, bool) {
                    if (connected)
                        m_phoneScanBtn->setText(tr("● Phone Ready"));
                    else if (running)
                        m_phoneScanBtn->setText(tr("Phone QR..."));
                    else
                        m_phoneScanBtn->setText(tr("Phone Scan"));
                });
    }

    refreshSummary();
    refreshCandidates();
}

void CockpitTopBar::setInspectorOpen(bool open)
{
    m_inspectorBtn->blockSignals(true);
    m_inspectorBtn->setChecked(open);
    m_inspectorBtn->blockSignals(false);
}

void CockpitTopBar::refreshSummary()
{
    if (!m_view || !m_view->document()) {
        m_docTitleLabel->setText(tr("No Document"));
        m_summaryPill->setText(tr("0 lots · 0 pcs · 0.0 oz"));
        return;
    }

    QString title = m_view->document()->fileNameOrTitle();
    if (title.isEmpty())
        title = tr("Untitled");
    m_docTitleLabel->setText(title);

    const auto stats = CockpitAnalytics::compute(m_model, m_view->activeDrawer());
    m_summaryPill->setText(tr("%1 lots · %2 pcs · %3 oz")
                               .arg(stats.totalLots)
                               .arg(stats.totalPieces)
                               .arg(QString::number(stats.totalWeightOz(), 'f', 1)));
}

void CockpitTopBar::refreshCandidates()
{
    clearLayout(m_pillsLayout);

    if (!m_quickAddBar || m_quickAddBar->lastCandidates().isEmpty()) {
        m_runnerUpStrip->setVisible(false);
        return;
    }

    const auto &cands = m_quickAddBar->lastCandidates();
    const int activeIdx = m_quickAddBar->activeCandidateIndex();
    const auto &shown = (activeIdx >= 0 && activeIdx < cands.size())
            ? cands.at(activeIdx)
            : cands.constFirst();

    const int pct = qBound(0, qRound(shown.score * 100.0), 100);
    const QString actionWord = m_quickAddBar->hasAutoAddedLot()
            ? tr("Auto-Added")
            : tr("Scanned");
    m_runnerUpPrefix->setText(tr("%1 %2 (%3%) — Swap:")
                                  .arg(actionWord, QString::fromLatin1(shown.item->id()))
                                  .arg(pct));

    const int count = std::min(4, static_cast<int>(cands.size()));
    for (int i = 0; i < count; ++i) {
        const auto &c = cands.at(i);
        const int cPct = qBound(0, qRound(c.score * 100.0), 100);
        auto *pill = new QToolButton(m_pillsContainer);
        pill->setProperty("candPill", true);
        pill->setProperty("active", i == activeIdx);
        pill->setCursor(Qt::PointingHandCursor);
        pill->setText(QStringLiteral("#%1 %2 (%3%)")
                          .arg(i + 1)
                          .arg(QString::fromLatin1(c.item->id()))
                          .arg(cPct));
        pill->setToolTip(tr("%1 — click to swap in-place (Ctrl+Alt+N cycles)").arg(c.item->name()));
        connect(pill, &QToolButton::clicked, this, [this, i]() {
            if (m_quickAddBar)
                m_quickAddBar->swapLastAddedToCandidate(i);
        });
        m_pillsLayout->addWidget(pill);
    }

    m_runnerUpStrip->setVisible(true);
}

// ============================================================================
// CockpitInspectorWidget
// ============================================================================

CockpitInspectorWidget::CockpitInspectorWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitInspector"_qs);
    setFrameShape(QFrame::NoFrame);
    setMinimumWidth(300);
    setMaximumWidth(420);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Segmented Tab Header
    m_tabHeader = new QFrame(this);
    m_tabHeader->setObjectName(u"CockpitTabHeader"_qs);
    auto *thLayout = new QHBoxLayout(m_tabHeader);
    thLayout->setContentsMargins(12, 10, 12, 10);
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

    m_tabAnalyticsBtn = makeTabBtn(tr("Analytics"), TabAnalytics);
    m_tabScanBtn = makeTabBtn(tr("Scan"), TabScan);
    m_tabCatalogBtn = makeTabBtn(tr("Catalog"), TabCatalog);
    m_tabAnalyticsBtn->setChecked(true);

    thLayout->addWidget(m_tabAnalyticsBtn);
    thLayout->addWidget(m_tabScanBtn);
    thLayout->addWidget(m_tabCatalogBtn);

    root->addWidget(m_tabHeader, 0);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(buildAnalyticsPage());
    m_stack->addWidget(buildScanPage());
    m_stack->addWidget(buildCatalogPage());
    root->addWidget(m_stack, 1);

    connect(m_tabGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_stack->setCurrentIndex(id);
        if (id == TabAnalytics)
            refreshAnalytics();
        else if (id == TabScan)
            refreshScanTab();
        else if (id == TabCatalog)
            refreshCatalogTab();
    });

    applyTheme();
}

QWidget *CockpitInspectorWidget::buildAnalyticsPage()
{
    auto *scroll = new QScrollArea(this);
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

    // Pieces per Drawer section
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

    // Split Across Drawers Health Check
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
    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(u"CockpitInspectorScroll"_qs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *page = new QWidget(scroll);
    page->setObjectName(u"CockpitInspectorPage"_qs);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    // Phone Camera Status Card
    auto *phoneCard = new QFrame(page);
    phoneCard->setObjectName(u"CockpitCard"_qs);
    auto *pl = new QVBoxLayout(phoneCard);
    pl->setContentsMargins(12, 12, 12, 12);
    pl->setSpacing(8);

    auto *pTitle = new QLabel(tr("DESK SCANNER"), phoneCard);
    pTitle->setObjectName(u"CockpitSectionCaption"_qs);

    m_phoneStatusBadge = new QLabel(tr("Phone Disconnected"), phoneCard);
    m_phoneStatusBadge->setObjectName(u"CockpitStatusPill"_qs);

    m_phoneStatusDetail = new QLabel(tr("Connect your iPhone over Wi-Fi to snap single parts directly into your active drawer."), phoneCard);
    m_phoneStatusDetail->setObjectName(u"CockpitMutedSmall"_qs);
    m_phoneStatusDetail->setWordWrap(true);

    m_connectPhoneBtn = new QPushButton(tr("Connect Phone (QR)"), phoneCard);
    m_connectPhoneBtn->setObjectName(u"CockpitPrimaryBtn"_qs);
    m_connectPhoneBtn->setCursor(Qt::PointingHandCursor);
    connect(m_connectPhoneBtn, &QPushButton::clicked, this, &CockpitInspectorWidget::connectPhoneRequested);

    m_multiPartBtn = new QPushButton(tr("Open Multi-Part Mat Scan"), phoneCard);
    m_multiPartBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
    m_multiPartBtn->setIcon(QIcon::fromTheme(u"camera-photo"_qs));
    m_multiPartBtn->setCursor(Qt::PointingHandCursor);
    connect(m_multiPartBtn, &QPushButton::clicked, this, &CockpitInspectorWidget::openMultiPartScanRequested);

    pl->addWidget(pTitle);
    pl->addWidget(m_phoneStatusBadge, 0, Qt::AlignLeft);
    pl->addWidget(m_phoneStatusDetail);
    pl->addWidget(m_connectPhoneBtn);
    pl->addWidget(m_multiPartBtn);
    layout->addWidget(phoneCard);

    // Live Candidates Card
    auto *candHeading = new QLabel(tr("LATEST SCAN CANDIDATES"), page);
    candHeading->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(candHeading);

    auto *candCard = new QFrame(page);
    candCard->setObjectName(u"CockpitCard"_qs);
    auto *cl = new QVBoxLayout(candCard);
    cl->setContentsMargins(12, 10, 12, 10);
    cl->setSpacing(8);
    m_candidatesHost = candCard;
    m_candidatesLayout = cl;
    layout->addWidget(candCard);

    // Gaming Mouse 4-Button Reference Card
    auto *mouseHeading = new QLabel(tr("GAMING MOUSE SHORTCUTS"), page);
    mouseHeading->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(mouseHeading);

    auto *mouseCard = new QFrame(page);
    mouseCard->setObjectName(u"CockpitCard"_qs);
    auto *ml = new QGridLayout(mouseCard);
    ml->setContentsMargins(12, 10, 12, 10);
    ml->setHorizontalSpacing(10);
    ml->setVerticalSpacing(6);

    const QVector<QPair<QString, QString>> rows = {
        { tr("Btn 1 · Confirm / Add"),   u"Ctrl+Alt+A"_qs },
        { tr("Btn 2 · Undo Last Add"),   u"Ctrl+Z"_qs },
        { tr("Btn 3 · Next Match Swap"), u"Ctrl+Alt+N"_qs },
        { tr("Btn 4 · Start New Drawer"),u"Ctrl+Shift+D"_qs },
    };
    for (int i = 0; i < rows.size(); ++i) {
        auto *lbl = new QLabel(rows.at(i).first, mouseCard);
        lbl->setObjectName(u"CockpitBodySmall"_qs);
        auto *key = new QLabel(rows.at(i).second, mouseCard);
        key->setObjectName(u"CockpitKeyCap"_qs);
        key->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        ml->addWidget(lbl, i, 0);
        ml->addWidget(key, i, 1, Qt::AlignRight);
    }
    layout->addWidget(mouseCard);

    layout->addStretch(1);
    scroll->setWidget(page);
    return scroll;
}

QWidget *CockpitInspectorWidget::buildCatalogPage()
{
    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(u"CockpitInspectorScroll"_qs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *page = new QWidget(scroll);
    page->setObjectName(u"CockpitInspectorPage"_qs);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    auto *selHeading = new QLabel(tr("SELECTED PART & PRICE GUIDE"), page);
    selHeading->setObjectName(u"CockpitSectionCaption"_qs);
    layout->addWidget(selHeading);

    auto *selCard = new QFrame(page);
    selCard->setObjectName(u"CockpitCard"_qs);
    auto *sl = new QVBoxLayout(selCard);
    sl->setContentsMargins(12, 12, 12, 12);
    sl->setSpacing(8);

    m_catImageLabel = new QLabel(selCard);
    m_catImageLabel->setAlignment(Qt::AlignCenter);
    m_catImageLabel->setMinimumHeight(96);

    m_catItemIdLabel = new QLabel(tr("No lot selected"), selCard);
    m_catItemIdLabel->setObjectName(u"CockpitKpiValue"_qs);

    m_catItemNameLabel = new QLabel(tr("Select any row in your inventory list to inspect its BrickLink catalog info and cached Price Guide."), selCard);
    m_catItemNameLabel->setObjectName(u"CockpitBodySmall"_qs);
    m_catItemNameLabel->setWordWrap(true);

    m_catColorLabel = new QLabel(selCard);
    m_catColorLabel->setObjectName(u"CockpitMutedSmall"_qs);

    m_catMetaLabel = new QLabel(selCard);
    m_catMetaLabel->setObjectName(u"CockpitMutedSmall"_qs);
    m_catMetaLabel->setWordWrap(true);

    m_catPriceGuideLabel = new QLabel(selCard);
    m_catPriceGuideLabel->setObjectName(u"CockpitBodySmall"_qs);
    m_catPriceGuideLabel->setWordWrap(true);

    sl->addWidget(m_catImageLabel);
    sl->addWidget(m_catItemIdLabel);
    sl->addWidget(m_catItemNameLabel);
    sl->addWidget(m_catColorLabel);
    sl->addWidget(m_catMetaLabel);
    sl->addWidget(m_catPriceGuideLabel);
    layout->addWidget(selCard);

    m_openCatalogBtn = new QPushButton(tr("Open Full Visual Catalog (Add Items)"), page);
    m_openCatalogBtn->setObjectName(u"CockpitPrimaryBtn"_qs);
    m_openCatalogBtn->setIcon(QIcon::fromTheme(u"edit-additems"_qs));
    m_openCatalogBtn->setCursor(Qt::PointingHandCursor);
    connect(m_openCatalogBtn, &QPushButton::clicked, this, &CockpitInspectorWidget::openFullCatalogRequested);
    layout->addWidget(m_openCatalogBtn);

    layout->addStretch(1);
    scroll->setWidget(page);
    return scroll;
}

void CockpitInspectorWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (e->type() == QEvent::ApplicationPaletteChange)
        applyTheme();
}

void CockpitInspectorWidget::applyTheme()
{
    const auto p = paletteFor(this);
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
            color: #FFFFFF;
            border: 1px solid %7;
        }
        QScrollArea#CockpitInspectorScroll, QWidget#CockpitInspectorPage {
            background: %1;
        }
        QFrame#CockpitCard {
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
        QLabel#CockpitKpiValue {
            color: %5;
            font-size: 18px;
            font-weight: 800;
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
            color: %7;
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
        QPushButton#CockpitPrimaryBtn {
            background: %7;
            color: #FFFFFF;
            border: none;
            border-radius: 7px;
            padding: 7px 12px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitPrimaryBtn:hover {
            background: %10;
        }
        QPushButton#CockpitSecondaryBtn {
            background: %1;
            color: %5;
            border: 1px solid %4;
            border-radius: 7px;
            padding: 7px 12px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#CockpitSecondaryBtn:hover {
            background: %3;
        }
        QProgressBar[cockpitBar="true"] {
            background: %1;
            border: none;
            border-radius: 4px;
            height: 8px;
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
            p.navy, p.gold, p.goldSoftBg, p.navyHover));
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
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &) { refreshAnalytics(); });
        if (m_model) {
            auto sched = [this]() {
                refreshAnalytics();
                if (currentTab() == TabCatalog)
                    refreshCatalogTab();
            };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
        if (m_view->document() && m_view->document()->selectionModel()) {
            m_modelConns.append(connect(m_view->document()->selectionModel(),
                                        &QItemSelectionModel::selectionChanged,
                                        this, [this]() {
                                            if (currentTab() == TabCatalog)
                                                refreshCatalogTab();
                                        }));
        }
    }

    if (m_quickAddBar) {
        connect(m_quickAddBar, &QuickAddBar::scanCandidatesChanged, this, &CockpitInspectorWidget::refreshScanTab);
        connect(m_quickAddBar, &QuickAddBar::phoneCameraStateChanged, this,
                [this](bool, bool, const QString &, bool) { refreshScanTab(); });
    }

    refreshAnalytics();
    refreshScanTab();
    refreshCatalogTab();
}

void CockpitInspectorWidget::setCurrentTab(Tab tab)
{
    const int idx = static_cast<int>(tab);
    m_stack->setCurrentIndex(idx);
    if (auto *b = m_tabGroup->button(idx))
        b->setChecked(true);
    if (tab == TabAnalytics)
        refreshAnalytics();
    else if (tab == TabScan)
        refreshScanTab();
    else if (tab == TabCatalog)
        refreshCatalogTab();
}

CockpitInspectorWidget::Tab CockpitInspectorWidget::currentTab() const
{
    return static_cast<Tab>(m_stack->currentIndex());
}

void CockpitInspectorWidget::refreshAnalytics()
{
    const QString activeDrawer = m_view ? m_view->activeDrawer() : QString();
    const QString ccode = m_model ? m_model->currencyCode() : u"USD"_qs;
    const auto stats = CockpitAnalytics::compute(m_model, activeDrawer);
    const auto p = paletteFor(this);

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

    // Pieces per Drawer bars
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
            nameLbl->setObjectName(u"CockpitBodySmall"_qs);
            QFont f = nameLbl->font();
            f.setBold(true);
            nameLbl->setFont(f);

            const QString metaStr = (ds.value > 0.0)
                    ? tr("%1 pcs · %2 lots · %3")
                          .arg(ds.pieces)
                          .arg(ds.lots)
                          .arg(formatCurrency(ds.value, ccode))
                    : tr("%1 pcs · %2 lots").arg(ds.pieces).arg(ds.lots);
            auto *metaLbl = new QLabel(metaStr, rowW);
            metaLbl->setObjectName(u"CockpitMutedSmall"_qs);

            topRow->addWidget(nameLbl);
            topRow->addStretch(1);
            topRow->addWidget(metaLbl);

            auto *bar = new QProgressBar(rowW);
            bar->setProperty("cockpitBar", true);
            bar->setProperty("gold", isActive);
            bar->setTextVisible(false);
            bar->setFixedHeight(8);
            bar->setRange(0, maxPieces);
            bar->setValue(ds.pieces);

            rl->addLayout(topRow);
            rl->addWidget(bar);
            m_drawerBarsLayout->addWidget(rowW);
        }
    }

    // Split Across Drawers Check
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
                    .arg(QString::fromLatin1(w.item->id()), colorName,
                         w.drawers.join(u", "_qs))
                    .arg(w.totalPieces),
                m_splitListHost);
            itemLbl->setWordWrap(true);
            itemLbl->setStyleSheet(QStringLiteral("background: %1; color: %2; border-radius: 6px; padding: 6px 8px; font-size: 11px;")
                                       .arg(p.warnBg, p.warnFg));
            m_splitListLayout->addWidget(itemLbl);
        }
    }
}

void CockpitInspectorWidget::refreshScanTab()
{
    const auto p = paletteFor(this);
#if defined(BS_HAS_PHONE_CAMERA)
    const bool running = m_quickAddBar && m_quickAddBar->isPhoneCameraRunning();
    const bool connected = m_quickAddBar && m_quickAddBar->isPhoneConnected();
    const QString status = m_quickAddBar ? m_quickAddBar->phoneStatusText() : QString();
    if (connected) {
        m_phoneStatusBadge->setText(tr("● Phone Connected"));
        m_phoneStatusBadge->setStyleSheet(
            QStringLiteral("background: %1; color: %2; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 700;")
                .arg(p.successBg, p.successFg));
    } else if (running) {
        m_phoneStatusBadge->setText(tr("Waiting for Phone QR Scan"));
        m_phoneStatusBadge->setStyleSheet(QString());
    } else {
        m_phoneStatusBadge->setText(tr("Phone Disconnected"));
        m_phoneStatusBadge->setStyleSheet(QString());
    }
    if (!status.isEmpty())
        m_phoneStatusDetail->setText(status);
#endif

    clearLayout(m_candidatesLayout);
    if (!m_quickAddBar || m_quickAddBar->lastCandidates().isEmpty()) {
        auto *empty = new QLabel(tr("Snap a part with your phone to see ranked Brickognize matches and 1-click swap controls here."), m_candidatesHost);
        empty->setObjectName(u"CockpitMutedSmall"_qs);
        empty->setWordWrap(true);
        m_candidatesLayout->addWidget(empty);
        return;
    }

    const auto &cands = m_quickAddBar->lastCandidates();
    const int activeIdx = m_quickAddBar->activeCandidateIndex();

    for (int i = 0; i < cands.size(); ++i) {
        const auto &c = cands.at(i);
        const int pct = qBound(0, qRound(c.score * 100.0), 100);
        const bool isActive = (i == activeIdx);

        auto *row = new QFrame(m_candidatesHost);
        row->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 8px;")
                               .arg(isActive ? p.activeRowBg : p.surfaceBg,
                                    isActive ? p.navy : p.border));
        auto *rl = new QVBoxLayout(row);
        rl->setContentsMargins(9, 7, 9, 7);
        rl->setSpacing(4);

        auto *top = new QHBoxLayout();
        top->setContentsMargins(0, 0, 0, 0);
        auto *title = new QLabel(
            QStringLiteral("#%1  %2").arg(i + 1).arg(QString::fromLatin1(c.item->id())), row);
        QFont tf = title->font();
        tf.setBold(true);
        title->setFont(tf);
        title->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 12px;").arg(p.textPrimary));

        auto *pctLbl = new QLabel(QStringLiteral("%1%").arg(pct), row);
        pctLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 11px; font-weight: 700;").arg(p.textMuted));

        top->addWidget(title);
        top->addStretch(1);
        top->addWidget(pctLbl);

        auto *nameLbl = new QLabel(c.item->name(), row);
        nameLbl->setWordWrap(true);
        nameLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 11px;").arg(p.textMuted));

        auto *bar = new QProgressBar(row);
        bar->setProperty("cockpitBar", true);
        bar->setProperty("gold", isActive);
        bar->setTextVisible(false);
        bar->setFixedHeight(6);
        bar->setRange(0, 100);
        bar->setValue(pct);

        rl->addLayout(top);
        rl->addWidget(nameLbl);
        rl->addWidget(bar);

        if (isActive) {
            auto *actLbl = new QLabel(tr("● Active Match"), row);
            actLbl->setStyleSheet(QStringLiteral("border: none; background: transparent; color: %1; font-size: 10px; font-weight: 700;").arg(p.navy));
            rl->addWidget(actLbl);
        } else {
            auto *swapBtn = new QPushButton(tr("Swap In-Place"), row);
            swapBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
            swapBtn->setCursor(Qt::PointingHandCursor);
            connect(swapBtn, &QPushButton::clicked, this, [this, i]() {
                if (m_quickAddBar)
                    m_quickAddBar->swapLastAddedToCandidate(i);
            });
            rl->addWidget(swapBtn);
        }

        m_candidatesLayout->addWidget(row);
    }
}

void CockpitInspectorWidget::refreshCatalogTab()
{
    const BrickLink::Lot *lot = nullptr;
    if (m_view && !m_view->selectedLots().isEmpty())
        lot = m_view->selectedLots().constFirst();
    else if (m_model && !m_model->lots().isEmpty())
        lot = m_model->lots().constFirst();

    if (!lot || !lot->item()) {
        m_catImageLabel->clear();
        m_catItemIdLabel->setText(tr("No lot selected"));
        m_catItemNameLabel->setText(tr("Select any row in your inventory list to inspect its BrickLink catalog info and cached Price Guide."));
        m_catColorLabel->clear();
        m_catMetaLabel->clear();
        m_catPriceGuideLabel->clear();
        return;
    }

    const auto *item = lot->item();
    const auto *color = lot->color();
    const QString ccode = m_model ? m_model->currencyCode() : u"USD"_qs;

    if (auto pic = BrickLink::core()->pictureCache()->picture(item, color, false); pic && pic->isValid() && !pic->image().isNull()) {
        m_catImageLabel->setPixmap(QPixmap::fromImage(pic->image()).scaled(120, 90, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        m_catImageLabel->setText(tr("(Image cached on demand)"));
    }

    m_catItemIdLabel->setText(QString::fromLatin1(item->id()));
    m_catItemNameLabel->setText(item->name());
    m_catColorLabel->setText(tr("Color: %1 · Drawer: %2")
                                 .arg(color ? color->name() : tr("N/A"),
                                      lot->remarks().trimmed().isEmpty() ? tr("(None)") : lot->remarks().trimmed()));

    const QString catName = item->category() ? item->category()->name() : tr("Unknown");
    m_catMetaLabel->setText(tr("Category: %1 · Weight: %2 g/pc")
                                .arg(catName)
                                .arg(QString::number(lot->weight(), 'f', 2)));

    if (auto pg = BrickLink::core()->priceGuideCache()->priceGuide(item, color, false); pg && pg->isValid()) {
        const auto cond = lot->condition();
        const double avg6m = pg->price(BrickLink::Time::PastSix, cond, BrickLink::Price::Average);
        const double avgCur = pg->price(BrickLink::Time::Current, cond, BrickLink::Price::Average);
        const int qtyCur = pg->quantity(BrickLink::Time::Current, cond);
        m_catPriceGuideLabel->setText(
            tr("Cached Price Guide (%1):<br>6-Mo Avg: <b>%2</b> · Current Avg: <b>%3</b> (%4 avail)")
                .arg(cond == BrickLink::Condition::New ? tr("New") : tr("Used"),
                     formatCurrency(avg6m, ccode),
                     formatCurrency(avgCur, ccode))
                .arg(qtyCur));
    } else {
        m_catPriceGuideLabel->setText(tr("Price Guide: not cached locally yet (use Classic Price Guide or Set Price to Price Guide to fetch)."));
    }
}
