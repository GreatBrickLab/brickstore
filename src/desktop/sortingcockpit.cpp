#include "desktop/wheelguard.h"
#include "desktop/phoneaddfeedback.h"
#include "utility/addperf.h"
#include <QScopeGuard>
#include <QCheckBox>
#include <QEventLoop>
#include <QThread>
#include "common/eventfilter.h"
#include "desktop/shutterpanel.h"
#include "common/multipartscanfeature.h"
#include <QUrlQuery>
#include <limits>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <functional>
#include <utility>
#include <QSignalBlocker>
#include <QScrollBar>
#include <QTransform>
#include <QWheelEvent>
#include <QWindow>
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
#include <QDockWidget>
#include <QDateTime>
#include <QActionGroup>
#include <QMenu>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QComboBox>
#include <QAbstractSpinBox>
#include <QTextEdit>
#include <QEvent>
#include <QContextMenuEvent>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QUndoStack>
#include <QHelpEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QGraphicsOpacityEffect>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QTextLayout>
#include <QTextDocumentFragment>
#include <QTextOption>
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
#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractScrollArea>
#include <QScrollArea>
#include <QSlider>
#include <QSet>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QEnterEvent>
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

#include "scanner/capture.h"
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
#include "scanner/boxsimilarity.h"
#include <QScopeGuard>
#include "scanner/barcodedecoder.h"
#include "cockpithelp.h"
#include <QMimeData>
#include <QShortcut>
#include <QScreen>
#include <QGuiApplication>
#include <QUrl>
#include <QKeySequence>
#include <QCursor>
#include <QPair>
#include <QImageReader>
#include <QTextBrowser>
#include <QDialog>
#include <QDialogButtonBox>
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/qrcode.h"
#endif
#include "quickaddbar.h"
#include "desktop/scanscores.h"
#include "desktop/scanflyup.h"
#if defined(BS_HAS_PHONE_CAMERA)
#include "scanner/phonecamera.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "desktop/phonesessionmemory.h"
#endif
#endif
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QStyle>

#include "catalogsidebarwidget.h"
#include "sortingcockpit.h"
#include "standalonewebcampanel.h"
#include "cockpitsounds.h"
#include "sortingsoundsdialog.h"
#include "view.h"
#include "view_p.h"
#include "picturewidget.h"
#include "utility/utility.h"
#include "flowlayout.h"

namespace {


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
            // Status text changes at the start and end of every phone scan.
            // Restyling the button only matters when the connection itself changes.
            const QVariant previous = m_phoneQrBtn->property("connected");
            const QString text = connected ? tr("• Phone Connected") : tr("Phone QR");
            if (previous.isValid() && previous.toBool() == connected && m_phoneQrBtn->text() == text)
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
    m_drawerChip->setCursor(Qt::PointingHandCursor);
    m_drawerChip->setToolTip(tr("Click to set or change the drawer"));
    m_drawerChip->installEventFilter(this);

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


static std::function<bool(bool)> s_drawerPreviewClick;

constexpr bool ScannerBoxModeEnabled = false; // Temporarily off: set true to restore Box mode and its toggle.
#if defined(BS_HAS_QT_MULTIMEDIA)
// Keeps a toggle button in sync with explicit showing and hiding of its panel.
class ScannerPanelVisibilitySync : public QObject
{
public:
    ScannerPanelVisibilitySync(QWidget *panel, QToolButton *button)
        : QObject(panel), m_panel(panel), m_button(button)
    {
        panel->installEventFilter(this);
        button->installEventFilter(this);
    }

    std::function<void(bool)> changed;

    void replaceButton(QToolButton *button)
    {
        m_button->removeEventFilter(this);
        m_button = button;
        m_button->installEventFilter(this);
    }

    void setOpen(bool open)
    {
        m_panel->setVisible(open);
        sync();
    }

    void sync()
    {
        const bool open = !m_panel->isHidden();
        if (m_button->isChecked() != open) {
            const QSignalBlocker blocker(m_button);
            m_button->setChecked(open);
        }
        if (changed)
            changed(open);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const auto type = event->type();
        if (watched == m_panel) {
            if (type == QEvent::ShowToParent || type == QEvent::HideToParent)
                sync();
        } else if (watched == m_button
                   && (type == QEvent::MouseButtonPress || type == QEvent::KeyPress)) {
            m_button->setProperty("scannerPanelWasOpen", !m_panel->isHidden());
        }
        return false;
    }

private:
    QWidget *m_panel;
    QToolButton *m_button;
};
#endif

#if defined(BS_HAS_QT_MULTIMEDIA)
class ScannerPanelCallback : public QObject
{
public:
    ScannerPanelCallback(QWidget *panel, std::function<void()> callback)
        : QObject(panel), m_callback(std::move(callback))
    {
        panel->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent)
            m_callback();
        return false;
    }
private:
    std::function<void()> m_callback;
};
#endif

constexpr bool ScannerTopColorLockEnabled = true; // Set false to remove the top-row Color Lock copy.

#if defined(BS_HAS_QT_MULTIMEDIA)
// ============================================================================
// WebcamPreviewWidget: painted live webcam or still-photo preview with a movable,
// resizable green guide (Box mode) or a pointer-following guide (Point and click).
// ============================================================================

static constexpr double WebcamGuideMinScale = 0.03;
static constexpr double WebcamGuideMaxScale = 0.90;
static constexpr double WebcamGuideDefaultScale = 0.62;
static constexpr double WebcamGuidePadding = 0.08; // crop = guide + 8% on each side
static constexpr double WebcamDragThreshold = 4.0;

// Shared, remembered size and label setting for the scanner's result popups.
struct ScannerPopupPrefs {
    // Zero means the popup stays until another scan replaces it or the user closes it.
    // A separate setting makes Stay the default even if an older timed value was saved.
    static int confirmDuration()
    {
        const int ms = Config::inst()->value(u"Scanner/ScanPopupDurationMs"_qs, 0).toInt();
        return ms == 1000 || ms == 1500 || ms == 2000 || ms == 3000 ? ms : 0;
    }
    static int nextConfirmDuration(int ms)
    {
        return ms == 0 ? 1000 : ms == 1000 ? 1500 : ms == 1500 ? 2000 : ms == 2000 ? 3000 : 0;
    }
    static QSizeF customSize(bool choices = false)
    {
        const double w = Config::inst()->value(choices ? u"Scanner/ChoicePopupWidth"_qs : u"Scanner/PopupWidth"_qs, 0.0).toDouble();
        const double h = Config::inst()->value(choices ? u"Scanner/ChoicePopupHeight"_qs : u"Scanner/PopupHeight"_qs, 0.0).toDouble();
        return w > 0 && h > 0 ? QSizeF(w, h) : QSizeF();
    }
    static void setCustomSize(const QSizeF &size, bool choices = false)
    {
        if (size.isEmpty())
            return;
        Config::inst()->setValue(choices ? u"Scanner/ChoicePopupWidth"_qs : u"Scanner/PopupWidth"_qs, size.width());
        Config::inst()->setValue(choices ? u"Scanner/ChoicePopupHeight"_qs : u"Scanner/PopupHeight"_qs, size.height());
    }
    static double scale()
    {
        return std::clamp(Config::inst()->value(u"Scanner/PopupScale"_qs, 1.0).toDouble(), 0.75, 3.0);
    }
    static void setScale(double s) { Config::inst()->setValue(u"Scanner/PopupScale"_qs, std::clamp(s, 0.75, 3.0)); }
    static bool labels() { return Config::inst()->value(u"Scanner/PopupLabels"_qs, true).toBool(); }
    static void setLabels(bool on) { Config::inst()->setValue(u"Scanner/PopupLabels"_qs, on); }
    static QPointF clampPopup(const QPointF &pos, const QSizeF &size, const QRectF &bounds)
    {
        return QPointF(std::clamp(pos.x(), bounds.left(), std::max(bounds.left(), bounds.left() + bounds.width() - size.width())),
                       std::clamp(pos.y(), bounds.top(), std::max(bounds.top(), bounds.top() + bounds.height() - size.height())));
    }
    static bool hasCustomPosition()
    {
        auto *c = Config::inst();
        if (!c->contains(u"Scanner/ScanPopupFixedX"_qs) || !c->contains(u"Scanner/ScanPopupFixedY"_qs))
            return false;
        bool a = false, b = false;
        const double x = c->value(u"Scanner/ScanPopupFixedX"_qs).toDouble(&a);
        const double y = c->value(u"Scanner/ScanPopupFixedY"_qs).toDouble(&b);
        return a && b && std::isfinite(x) && std::isfinite(y);
    }
    static QPointF windowOffset(const QWidget *w)
    {
        return QPointF(w->mapToGlobal(QPoint(0, 0)) - w->window()->mapToGlobal(QPoint(0, 0)));
    }
    // Save the top-left corner within the application window, independent of the scanned part.
    static void saveFixedPosition(const QWidget *w, const QPointF &local)
    {
        const QPointF fixed = local + windowOffset(w);
        auto *c = Config::inst();
        c->setValue(u"Scanner/ScanPopupFixedX"_qs, fixed.x());
        c->setValue(u"Scanner/ScanPopupFixedY"_qs, fixed.y());
        c->sync();
    }
    static void resetCustomPosition()
    {
        auto *c = Config::inst();
        for (const QString &key : { u"Scanner/ScanPopupFixedX"_qs, u"Scanner/ScanPopupFixedY"_qs,
                                    u"Scanner/PopupPositionDirection"_qs, u"Scanner/PopupPositionDistance"_qs,
                                    u"Scanner/PopupPositionWidth"_qs, u"Scanner/PopupPositionHeight"_qs })
            c->remove(key);
        c->sync();
    }
    static QPointF clampToAreas(const QPointF &pos, const QSizeF &size, const QVector<QRectF> &areas)
    {
        if (areas.isEmpty())
            return pos;
        QPointF best = pos;
        double bestDistance = std::numeric_limits<double>::max();
        for (const QRectF &area : areas) {
            if (area.isEmpty())
                continue;
            const QPointF candidate = clampPopup(pos, size, area);
            const double d = std::hypot(candidate.x() - pos.x(), candidate.y() - pos.y());
            if (d < bestDistance) {
                best = candidate;
                bestDistance = d;
            }
        }
        return best;
    }
    static bool fixedPosition(const QWidget *w, const QSizeF &size, QPointF *result)
    {
        if (!w || !hasCustomPosition())
            return false;
        auto *c = Config::inst();
        const QPointF fixed(c->value(u"Scanner/ScanPopupFixedX"_qs).toDouble(),
                            c->value(u"Scanner/ScanPopupFixedY"_qs).toDouble());
        const QWidget *win = w->window();
        const QPointF origin(win->mapToGlobal(QPoint(0, 0)));
        const QRectF hostGlobal(origin, QSizeF(win->size()));
        QVector<QRectF> areas;
        for (QScreen *screen : QGuiApplication::screens()) {
            const QRectF area = hostGlobal.intersected(QRectF(screen->availableGeometry()));
            if (!area.isEmpty())
                areas.append(area);
        }
        if (areas.isEmpty())
            areas.append(hostGlobal);
        const QPointF global = clampToAreas(origin + fixed, size, areas);
        *result = global - QPointF(w->mapToGlobal(QPoint(0, 0)));
        return true;
    }
    static void paintMoveGrip(QPainter &p, const QRectF &r)
    {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(33, 38, 45, 220));
        p.drawRoundedRect(r, 3, 3);
        p.setBrush(QColor(0xcb, 0xd5, 0xe1));
        const QPointF c = r.center();
        for (int col = 0; col < 3; ++col)
            for (int row = 0; row < 2; ++row)
                p.drawEllipse(c + QPointF((col - 1) * 4.0, row == 0 ? -2.0 : 2.0), 1.0, 1.0);
        p.restore();
    }
    static bool zoomModifier(const QWheelEvent *e)
    {
        return e->modifiers().testFlag(Qt::ControlModifier) || e->modifiers().testFlag(Qt::MetaModifier);
    }
};

class WebcamCountdownWidget : public QWidget
{
public:
    explicit WebcamCountdownWidget(QWidget *parent) : QWidget(parent)
    {
        setObjectName(u"WebcamAutoCountdown"_qs);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setAccessibleName(tr("Auto popup countdown"));
    }

    void setTime(int remaining, int duration)
    {
        if (m_remaining == remaining && m_duration == duration && !accessibleDescription().isEmpty())
            return;
        m_remaining = remaining;
        m_duration = duration;
        setProperty("remainingMs", remaining);
        setProperty("durationMs", duration);
        const QString tip = duration == 0
                ? tr("Stays open until the next scan or until you close it. Click to change: Stay, 1, 1.5, 2 or 3 seconds.")
                : tr("%1 s left. Click to change the time: Stay, 1, 1.5, 2 or 3 seconds.")
                .arg(QString::number(std::ceil(std::max(0, remaining) / 100.0) / 10.0));
        setAccessibleDescription(tip);
        setToolTip(tip);
        update();
    }

    std::function<void()> clicked;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF c = QRectF(rect()).adjusted(2, 2, -2, -2);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(13, 17, 23));
        p.drawEllipse(c.adjusted(-1, -1, 1, 1));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0x94, 0xa3, 0xb8), 2.5));
        p.drawEllipse(c);
        p.setPen(QPen(QColor(0x22, 0xc5, 0x5e), 2.5, Qt::SolidLine, Qt::RoundCap));
        const double fraction = m_duration > 0 ? std::clamp(double(m_remaining) / m_duration, 0.0, 1.0) : 1.0;
        p.drawArc(c, 90 * 16, -int(std::lround(360 * 16 * fraction)));
        QFont f = font();
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        if (m_duration == 0)
            f.setPixelSize(9);
        p.setFont(f);
        p.drawText(c, Qt::AlignCenter, m_duration == 0 ? QStringLiteral("∞")
                   : QString::number(std::max(0, int(std::ceil(m_remaining / 1000.0)))));
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_pressed = e->button() == Qt::LeftButton;
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_pressed && e->button() == Qt::LeftButton) {
            m_pressed = false;
            if (rect().contains(e->position().toPoint()) && clicked)
                clicked();
        }
        e->accept();
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override { e->accept(); }

private:
    int m_remaining = 0;
    int m_duration = 0;
    bool m_pressed = false;
};

class WebcamPreviewWidget : public QWidget
{
public:
    friend class CockpitInspectorWidget;
    explicit WebcamPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setProperty("BrickStoreCameraPreview", true);
        setMinimumHeight(100);
        // The viewport size is determined by the dock, never by the zoomed image.
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        setMouseTracking(true);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        m_sink = new QVideoSink(this);
        connect(m_sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &frame) {
            if (!frame.isValid())
                return;
            // Converting is expensive: do it at most once per frame, and only if it is needed.
            m_pendingFrame = frame;
            if (isVisible() && !m_stillMode && !m_phoneLive) {
                m_frame = liveFrame();
                update();
            }
        });
        const double saved = Config::inst()->value(u"Scanner/WebcamGuideScale"_qs, WebcamGuideDefaultScale).toDouble();
        m_guideScale = std::clamp(saved, WebcamGuideMinScale, WebcamGuideMaxScale);
        const bool point = ScannerBoxModeEnabled
            ? Config::inst()->value(u"Scanner/WebcamGuideMode"_qs, u"center"_qs).toString() == u"point"_qs
            : true;
        m_guideCenter = QPointF(std::clamp(Config::inst()->value(u"Scanner/WebcamGuideX"_qs, 0.5).toDouble(), 0.0, 1.0),
                                std::clamp(Config::inst()->value(u"Scanner/WebcamGuideY"_qs, 0.5).toDouble(), 0.0, 1.0));
        m_clickTimer = new QTimer(this);
        m_clickTimer->setSingleShot(true);
        connect(m_clickTimer, &QTimer::timeout, this, [this]() { flushDeferredClick(); });
        setPointMode(point, false);
        m_fill = Config::inst()->value(u"Scanner/ViewFill"_qs, false).toBool();
        m_popupScale = ScannerPopupPrefs::scale();
        m_popupLabels = ScannerPopupPrefs::labels();
        m_feedbackTimer = new QTimer(this);
        m_feedbackTimer->setInterval(33);
        connect(m_feedbackTimer, &QTimer::timeout, this, [this]() {
            if (m_feedbackVisible && m_confirm) {
                tickConfirmation(m_confirmClock.isValid() ? m_confirmClock.restart() : 0);
            } else if (m_feedbackVisible) {
                // Color swatches stay up about 4 s, and never fade out while the pointer is over them.
                const bool picking = feedbackInteractive();
                const qint64 holdMs = picking ? 4000 : 1500;
                if (PictureWidget::inline3D(this) || m_popupResizing || m_popupDragging
                        || (feedbackControls() && m_feedbackHovered)) {
                    m_feedbackTime.restart();
                } else if (m_feedbackTime.elapsed() >= holdMs) {
                    m_feedbackVisible = false;
                    if (m_countdownWidget)
                        m_countdownWidget->hide();
                    if (m_feedback3DButton)
                        m_feedback3DButton->hide();
                    m_feedbackImage = QPixmap();
                    m_colorChoices.clear();
                    m_colorWheelEnabled = false;
                    m_feedbackHovered = false;
                } else if (m_feedbackImage.isNull() && m_feedbackHasItem
                           && (!databaseReady || databaseReady())) {
                    m_feedbackImage = partThumbnailPixmap(m_feedbackItem.resolve(),
                                                          m_feedbackCatalogColor.resolve(), feedbackThumbSize());
                }
            }
            if (m_undoFlashVisible && m_undoFlashTime.elapsed() >= 350)
                m_undoFlashVisible = false;
            if (m_strokeFading && m_strokeFade.elapsed() >= 700) {
                m_strokeFading = false;
                m_stroke.clear();
            }
            if (!m_feedbackVisible && !m_undoFlashVisible && !m_strokeFading)
                m_feedbackTimer->stop();
            update();
        });
        auto makeScroll = [this](Qt::Orientation orientation, const QString &name) {
            auto *bar = new QScrollBar(orientation, this);
            bar->setObjectName(name);
            bar->setAccessibleName(name == u"ScannerHorizontalScrollBar"_qs
                                   ? tr("Scroll preview horizontally") : tr("Scroll preview vertically"));
            bar->setFocusPolicy(Qt::NoFocus);
            bar->setCursor(Qt::ArrowCursor);
            bar->setStyleSheet(
                u"QScrollBar { background: rgba(13,17,23,220); border: 1px solid #475569; margin: 0; }"_qs
                + u"QScrollBar::handle { background: #b6c2cf; border: 1px solid #e2e8f0; border-radius: 3px; }"_qs
                + u"QScrollBar::handle:horizontal { min-width: 24px; }"_qs
                + u"QScrollBar::handle:vertical { min-height: 24px; }"_qs
                + u"QScrollBar::handle:hover { background: #e2e8f0; }"_qs
                + u"QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: none; }"_qs
                + u"QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }"_qs);
            bar->hide();
            bar->installEventFilter(this);
            connect(bar, &QScrollBar::valueChanged, this, [this, orientation](int value) {
                const QRectF img = imageRect(), area = viewArea();
                if (m_frame.isNull() || img.isEmpty())
                    return;
                flushDeferredClick();
                syncViewCenter();
                if (orientation == Qt::Horizontal)
                    m_viewCenter.setX((value / 10.0 + area.width() / 2.0) / img.width());
                else
                    m_viewCenter.setY((value / 10.0 + area.height() / 2.0) / img.height());
                syncViewCenter();
                syncFeedbackHover();
                update();
            });
            return bar;
        };
        m_hScroll = makeScroll(Qt::Horizontal, u"ScannerHorizontalScrollBar"_qs);
        m_vScroll = makeScroll(Qt::Vertical, u"ScannerVerticalScrollBar"_qs);

        m_flashTimer = new QTimer(this);
        m_flashTimer->setSingleShot(true);
        m_flashTimer->setInterval(350);
        connect(m_flashTimer, &QTimer::timeout, this, [this]() {
            m_flashing = false;
            update();
        });
    }

    bool pointMode() const { return m_pointMode; }

    void setPointMode(bool point, bool persist = true)
    {
        if (!ScannerBoxModeEnabled) {
            point = true;
            persist = false;
        }
        flushDeferredClick();
        m_pointMode = point;
        m_pressed = false;
        m_dragCorner = false;
        m_dragMove = false;
        m_stroke.clear();
        m_strokeFading = false;
        m_hovering = false;
        setCursor(point ? Qt::CrossCursor : Qt::PointingHandCursor);
        setToolTip(point
            ? tr("Click a part to scan, or paint over it and let go.\nScroll to size the box; it's also your paintbrush.\nRight-click to undo the last scan.")
            : tr("Click a part to scan, or paint over it and let go.\nScroll to size the box; it's also your paintbrush.\nRight-click to undo the last scan."));
        if (modeChanged)
            modeChanged(point);
        if (persist)
            Config::inst()->setValue(u"Scanner/WebcamGuideMode"_qs, point ? u"point"_qs : u"center"_qs);
        update();
    }

    // Maps a widget position through the aspect-fit picture to normalized camera coordinates.
    bool pointInFrame(const QPointF &pos, QPointF *normalized) const
    {
        const QRectF img = imageRect();
        if (m_frame.isNull() || img.isEmpty() || !img.contains(pos) || !QRectF(rect()).contains(pos))
            return false;
        *normalized = QPointF((pos.x() - img.left()) / img.width(),
                              (pos.y() - img.top()) / img.height());
        return true;
    }

    static QRectF pointBox(const QSizeF &frame, const QPointF &normalized, double scale, bool padded)
    {
        const double side = std::min(frame.width(), frame.height()) * scale
                * (padded ? (1.0 + 2.0 * WebcamGuidePadding) : 1.0);
        const double w = std::min(side, frame.width());
        const double h = std::min(side, frame.height());
        const double x = std::clamp(normalized.x() * frame.width() - w / 2.0, 0.0, frame.width() - w);
        const double y = std::clamp(normalized.y() * frame.height() - h / 2.0, 0.0, frame.height() - h);
        return QRectF(x, y, w, h);
    }

    static QRect pointCropRect(const QSize &frame, const QPointF &normalized, double scale)
    {
        if (frame.isEmpty())
            return { };
        return pointBox(QSizeF(frame), normalized, scale, true).toAlignedRect()
                .intersected(QRect(QPoint(0, 0), frame));
    }

    QPointF guideCenter() const
    {
        const QSizeF size = m_frame.isNull() ? imageRect().size() : QSizeF(m_frame.size());
        if (size.isEmpty())
            return m_guideCenter;
        const QPointF c = pointBox(size, m_guideCenter, m_guideScale, false).center();
        return QPointF(c.x() / size.width(), c.y() / size.height());
    }

    void setGuideCenter(const QPointF &normalized, bool persist)
    {
        const QSizeF size = m_frame.isNull() ? imageRect().size() : QSizeF(m_frame.size());
        if (!size.isEmpty()) {
            const QPointF c = pointBox(size, normalized, m_guideScale, false).center();
            m_guideCenter = QPointF(c.x() / size.width(), c.y() / size.height());
        } else {
            m_guideCenter = normalized;
        }
        update();
        if (persist) {
            Config::inst()->setValue(u"Scanner/WebcamGuideX"_qs, m_guideCenter.x());
            Config::inst()->setValue(u"Scanner/WebcamGuideY"_qs, m_guideCenter.y());
        }
    }

    QImage liveFrame() const
    {
        if (m_pendingFrame.isValid()) {
            const QVideoFrame frame = std::exchange(m_pendingFrame, QVideoFrame());
            QImage img = frame.toImage();
            if (!img.isNull()) {
                const int rot = int(frame.rotation());
                if (rot != 0)
                    img = img.transformed(QTransform().rotate(rot));
                if (frame.mirrored())
                    img = img.mirrored(true, false);
                m_liveFrame = img;
            }
        }
        return m_liveFrame;
    }
    bool stillMode() const { return m_stillMode; }
    QImage stillPhoto() const { return m_stillPhoto; }
    void setLiveFrameForTesting(const QImage &img) { m_pendingFrame = QVideoFrame(); m_liveFrame = img; if (!m_stillMode) { m_frame = img; update(); } }

    bool phoneLive() const { return m_phoneLive; }
    void setPhoneLive(bool on, const QImage &image = QImage())
    {
        if (!on && !m_phoneLive)
            return;
        if (on) {
            if (!m_phoneLive) {
                clearFeedback();
                resetView();
                m_stillMode = false;
                m_pressed = m_hovering = m_flashing = false;
                m_stroke.clear();
                m_strokeFading = false;
            }
            m_phoneLive = true;
            if (!image.isNull())
                m_phoneFrame = image;
            m_frame = m_phoneFrame;
        } else {
            clearFeedback();
            resetView();
            m_phoneLive = false;
            m_frame = m_stillMode ? m_stillPhoto : liveFrame();
        }
        update();
    }

    void setStillMode(bool on)
    {
        if (m_phoneLive) {
            if (!on) {
                // Leaving the phone tab restores the webcam.
                setPhoneLive(false);
                return;
            }
            m_phoneLive = false;
            m_stillMode = false;
        }
        if (m_stillMode == on)
            return;
        clearFeedback();
        resetView();
        m_stillMode = on;
        m_frame = on ? m_stillPhoto : liveFrame();
        m_pressed = m_hovering = m_flashing = false;
        m_stroke.clear();
        m_strokeFading = false;
        update();
    }

    void setStillPhoto(const QImage &photo)
    {
        m_stillPhoto = photo;
        m_stillDots.clear();
        m_stillDotGen++;
        if (m_stillMode) {
            clearFeedback();
            resetView();
            m_frame = photo;
            m_pressed = m_hovering = m_flashing = false;
            m_stroke.clear();
            m_strokeFading = false;
            update();
        }
    }

    quint64 stillGeneration() const { return m_stillDotGen; }
    int stillDotCount() const { return int(m_stillDots.size()); }
    void addStillDot(quint64 id, const QPointF &normalized)
    {
        m_stillDots.append(qMakePair(id, normalized));
        update();
    }
    void removeStillDot(quint64 id)
    {
        if (m_stillDots.removeIf([id](const QPair<quint64, QPointF> &d) { return d.first == id; }))
            update();
    }

    // The crop for a painted stroke: its bounding box, widened by the brush, plus 10% padding.
    static QRectF strokeCrop(const QSizeF &frame, const QVector<QPointF> &stroke, double brush)
    {
        if (frame.isEmpty() || stroke.isEmpty())
            return { };
        double x0 = frame.width(), y0 = frame.height(), x1 = 0, y1 = 0;
        for (const QPointF &n : stroke) {
            const double x = n.x() * frame.width(), y = n.y() * frame.height();
            x0 = std::min(x0, x); y0 = std::min(y0, y);
            x1 = std::max(x1, x); y1 = std::max(y1, y);
        }
        double w = x1 - x0 + brush;
        double h = y1 - y0 + brush;
        const double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
        // Keep very thin strokes from becoming slivers.
        const double longest = std::max(w, h);
        w = std::max(w, longest * 0.6);
        h = std::max(h, longest * 0.6);
        w = std::min(w * 1.2, frame.width());
        h = std::min(h * 1.2, frame.height());
        const double x = std::clamp(cx - w / 2.0, 0.0, frame.width() - w);
        const double y = std::clamp(cy - h / 2.0, 0.0, frame.height() - h);
        return QRectF(x / frame.width(), y / frame.height(), w / frame.width(), h / frame.height());
    }

    static QRect normalizedCropRect(const QSize &frame, const QRectF &n)
    {
        if (frame.isEmpty())
            return { };
        return QRectF(n.x() * frame.width(), n.y() * frame.height(),
                      n.width() * frame.width(), n.height() * frame.height())
                .toAlignedRect().intersected(QRect(QPoint(0, 0), frame));
    }

    void flashPoint(const QPointF &normalized)
    {
        m_flashPoint = normalized;
        m_flashScale = m_guideScale;
        m_flashing = true;
        m_flashTimer->start();
        update();
    }

    QVideoSink *videoSink() const { return m_sink; }
    double guideScale() const { return m_guideScale; }

    void setGuideScale(double s, bool persist)
    {
        s = std::clamp(s, WebcamGuideMinScale, WebcamGuideMaxScale);
        if (!qFuzzyCompare(s, m_guideScale)) {
            m_guideScale = s;
            update();
        }
        if (persist)
            Config::inst()->setValue(u"Scanner/WebcamGuideScale"_qs, m_guideScale);
    }

    void clearFrame()
    {
        m_pendingFrame = QVideoFrame();
        m_liveFrame = QImage();
        if (m_stillMode || m_phoneLive)
            return;
        clearFeedback();
        resetView();
        m_frame = QImage();
        m_hovering = false;
        m_flashing = false;
        update();
    }

    QRectF viewArea() const { return QRectF(rect()).adjusted(1, 1, -1, -1); }

    // Where the whole frame is drawn, after Fit/Fill and the digital zoom and pan.
    // Every click and crop goes through this rectangle, so it maps back to frame coordinates.
    QRectF imageRect() const
    {
        const QRectF area = viewArea();
        if (m_frame.isNull() || area.isEmpty())
            return area;
        QSizeF s = m_frame.size();
        s.scale(area.size(), m_fill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
        s *= m_viewZoom;
        auto axis = [](double start, double span, double len, double center) {
            if (len <= span)
                return start + (span - len) / 2.0;
            return std::clamp(start + span / 2.0 - center * len, start + span - len, start);
        };
        return QRectF(QPointF(axis(area.left(), area.width(), s.width(), m_viewCenter.x()),
                              axis(area.top(), area.height(), s.height(), m_viewCenter.y())), s);
    }

    QSize sizeHint() const override { return QSize(320, 240); }
    QSize minimumSizeHint() const override { return QSize(120, 100); }

    bool fillMode() const { return m_fill; }
    void setFillMode(bool on, bool persist = true)
    {
        flushDeferredClick();
        m_fill = on;
        if (persist)
            Config::inst()->setValue(u"Scanner/ViewFill"_qs, on);
        syncViewCenter();
        update();
    }

    double viewZoom() const { return m_viewZoom; }

    void setViewZoom(double zoom, const QPointF &anchor)
    {
        if (m_frame.isNull())
            return;
        zoom = std::clamp(zoom, 1.0, 6.0);
        if (zoom < 1.01)
            zoom = 1.0;
        flushDeferredClick();
        const QRectF before = imageRect();
        const QPointF fixed = clampedFramePoint(anchor);
        const QPointF anchorOnImage(before.left() + fixed.x() * before.width(), before.top() + fixed.y() * before.height());
        const QSizeF s = before.size() * (zoom / m_viewZoom);
        m_viewZoom = zoom;
        const QRectF area = viewArea();
        const QPointF topLeft = anchorOnImage - QPointF(fixed.x() * s.width(), fixed.y() * s.height());
        m_viewCenter = QPointF((area.center().x() - topLeft.x()) / s.width(), (area.center().y() - topLeft.y()) / s.height());
        syncViewCenter();
        update();
    }

    void panView(const QPointF &delta)
    {
        const QRectF img = imageRect();
        if (m_frame.isNull() || img.isEmpty())
            return;
        syncViewCenter();
        m_viewCenter -= QPointF(delta.x() / img.width(), delta.y() / img.height());
        syncViewCenter();
        update();
    }

    void resetView()
    {
        cancelDeferredClick();
        m_viewZoom = 1.0;
        m_viewCenter = QPointF(0.5, 0.5);
        m_panning = false;
        update();
    }

    QRectF guideRect() const
    {
        const QRectF img = imageRect();
        return pointBox(img.size(), m_guideCenter, m_guideScale, false).translated(img.topLeft());
    }

    // Crops a captured still to the box at its current location plus 8% padding.
    QImage cropToGuide(const QImage &still) const
    {
        if (still.isNull())
            return { };
        const QRect px = pointCropRect(still.size(), m_guideCenter, m_guideScale);
        if (px.width() < 8 || px.height() < 8)
            return { };
        return still.copy(px);
    }

    // Painted feedback never intercepts mouse events.
    void showFeedback(const QPointF &normalized, const QString &part, const QString &color,
                      const BrickLink::Item *item, const BrickLink::Color *catalogColor)
    {
        m_feedbackScore.clear();
        PictureWidget::closeInline3D(this, false);
        m_feedbackVisible = true;
        m_feedbackHintVisible = false;
        m_feedbackPoint = normalized;
        m_feedbackPart = part;
        m_feedbackColor = color;
        m_popupScale = ScannerPopupPrefs::scale();
        m_popupCustomSize = ScannerPopupPrefs::customSize();
        m_popupLabels = ScannerPopupPrefs::labels();
        m_popupResizing = false;
        m_popupAnchored = false;
        m_popupDragging = false;
        m_popupDragMoved = false;
        m_confirm = false;
        m_confirmColors = false;
        m_confirmResized = QSizeF();
        m_feedbackImage = item ? partThumbnailPixmap(item, catalogColor, feedbackThumbSize()) : QPixmap();
        m_feedbackItem = item ? SavedItem(item) : SavedItem();
        m_feedbackCatalogColor = catalogColor ? SavedColor(catalogColor) : SavedColor();
        m_feedbackHasItem = item != nullptr;
        m_colorChoices.clear();
        m_colorWheelEnabled = false;
        m_fixedColorPopup = false;
        syncFeedbackHover();
        m_feedbackTime.start();
        m_feedbackTimer->start();
        update();
    }

    struct FeedbackColorChoice {
        SavedColor color;
        QString name;
        QColor rgb;
        bool current = false;
    };

    void setColorChoices(const QVector<FeedbackColorChoice> &choices)
    {
        if (!m_feedbackVisible)
            return;
        m_colorChoices = choices;
        syncFeedbackHover();
        m_feedbackTime.restart();
        m_feedbackTimer->start();
        update();
    }

    const BrickLink::Color *colorChoiceAt(int index) const
    {
        if (index < 0 || index >= m_colorChoices.size())
            return nullptr;
        return m_colorChoices.at(index).color.resolve();
    }

    void updateFeedbackColor(const QString &color, const BrickLink::Item *item, const BrickLink::Color *catalogColor)
    {
        if (!m_feedbackVisible)
            return;
        m_feedbackColor = color;
        m_feedbackCatalogColor = catalogColor ? SavedColor(catalogColor) : SavedColor();
        if (item)
            m_feedbackImage = partThumbnailPixmap(item, catalogColor, feedbackThumbSize());
        bool swatchShown = false;
        int currentIndex = -1;
        const int visibleColors = int(feedbackLayout().swatches.size());
        for (int i = 0; i < m_colorChoices.size(); ++i) {
            auto &c = m_colorChoices[i];
            c.current = catalogColor && c.color.resolve() == catalogColor;
            if (c.current)
                currentIndex = i;
            swatchShown = swatchShown || (c.current && i < visibleColors);
        }
        if (!swatchShown && currentIndex >= visibleColors && visibleColors > 0) {
            const auto selected = m_colorChoices.takeAt(currentIndex);
            m_colorChoices.prepend(selected);
            swatchShown = true;
        }
        if (catalogColor && !swatchShown && !m_colorChoices.isEmpty()
                && m_feedbackHasItem && m_feedbackItem.resolve()
                && (!databaseReady || databaseReady())
                && m_feedbackItem.resolve()->knownColors().contains(catalogColor)) {
            auto &c = m_colorChoices.first();
            c.color = SavedColor(catalogColor);
            c.name = detachedFromDatabase(catalogColor->name());
            c.rgb = catalogColor->color();
            c.current = true;
        }
        if (catalogColor)
            PictureWidget::recolorInline3D(this, catalogColor);
        updateFeedback3DButton();
        m_feedbackTime.restart();
        update();
    }

    void toggleFeedback3D()
    {
        if (PictureWidget::inline3D(this)) {
            PictureWidget::closeInline3D(this);
            updateFeedback3DButton();
            return;
        }
        if (databaseReady && !databaseReady())
            return;
        const auto *item = m_feedbackItem.resolve();
        if (!item || !PictureWidget::has3DModel(item))
            return;
        const FeedbackLayout fl = feedbackLayout();
        m_popupAnchored = true;
        m_popupAnchor = fl.box.topLeft();
        const QRect picture = feedbackPictureRect(fl).toRect();
        m_feedbackHintVisible = false;
        QToolTip::hideText();
        QPointer<WebcamPreviewWidget> preview(this);
        PictureWidget::showInline3D(this, picture, item, m_feedbackCatalogColor.resolve(), [preview]() {
            if (!preview)
                return;
            preview->m_confirmClock.restart();
            preview->m_feedbackTime.restart();
            preview->syncFeedbackHover();
            preview->updateFeedback3DButton();
            preview->update();
        });
        PictureWidget::setInline3DColorWheel(this, [preview, this](QWheelEvent *wheel) {
            if (!preview || !m_feedbackVisible || !m_colorWheelEnabled || !colorWheelStepped)
                return false;
            const int dy = wheel->angleDelta().y();
            const int delta = dy != 0 ? dy : wheel->pixelDelta().y();
            if (delta != 0) {
                m_wheelAccum += delta;
                if (std::abs(m_wheelAccum) >= 120 || (dy == 0 && std::abs(m_wheelAccum) >= 20)) {
                    colorWheelStepped(m_wheelAccum > 0 ? -1 : +1);
                    m_wheelAccum = 0;
                }
            }
            m_feedbackHovered = true;
            m_feedbackTime.restart();
            return true;
        });
        updateFeedback3DButton();
    }

    void updateFeedback3DButton()
    {
        const bool ready = !databaseReady || databaseReady();
        const BrickLink::Item *item = ready && m_feedbackVisible ? m_feedbackItem.resolve() : nullptr;
        if (!m_feedback3DButton) {
            if (!m_feedbackVisible)
                return;
            m_feedback3DButton = new QToolButton(this);
            m_feedback3DButton->setObjectName(u"WebcamFeedback3D"_qs);
            m_feedback3DButton->setText(u"3D"_qs);
            m_feedback3DButton->setCheckable(true);
            m_feedback3DButton->setFocusPolicy(Qt::NoFocus);
            m_feedback3DButton->setCursor(Qt::PointingHandCursor);
            m_feedback3DButton->setToolTip(tr("Switch between 2D and 3D. Drag the 3D model to rotate it."));
            m_feedback3DButton->setAccessibleName(tr("Switch between 2D and 3D"));
            m_feedback3DButton->setStyleSheet(
                u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #475569; border-radius: 3px; padding: 0; font-size: 9px; font-weight: 700; }"
                u"QToolButton:checked { color: #111827; background: #f5b942; }"_qs);
            m_feedback3DButton->hide();
            connect(m_feedback3DButton, &QToolButton::clicked, this, [this]() { toggleFeedback3D(); });
            QPointer<WebcamPreviewWidget> preview(this);
            PictureWidget::watch3DModels(m_feedback3DButton, [preview, this]() {
                if (preview)
                    preview->updateFeedback3DButton();
            });
        }
        const bool show = item && feedbackControls() && !feedbackLayout().unknown
                && PictureWidget::has3DModel(item);
        if (!show) {
            m_feedback3DButton->hide();
            return;
        }
        const FeedbackLayout fl = feedbackLayout();
        const QRect button = fl.threeD.toRect();
        if (m_feedback3DButton->geometry() != button)
            m_feedback3DButton->setGeometry(button);
        m_feedback3DButton->setChecked(PictureWidget::inline3D(this) != nullptr);
        if (m_feedback3DButton->isHidden())
            m_feedback3DButton->show();
        m_feedback3DButton->raise();
    }

    void updateCountdownWidget()
    {
        if (!confirmationShown()) {
            if (m_countdownWidget)
                m_countdownWidget->hide();
            return;
        }
        if (!m_countdownWidget) {
            m_countdownWidget = new WebcamCountdownWidget(this);
            m_countdownWidget->clicked = [this]() {
                if (!confirmationShown())
                    return;
                m_confirmDuration = ScannerPopupPrefs::nextConfirmDuration(m_confirmDuration);
                Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, m_confirmDuration);
                m_confirmRemaining = m_confirmDuration;
                m_confirmClock.start();
                updateCountdownWidget();
                update();
            };
        }
        const QRect geometry = feedbackLayout().countdown.toRect();
        if (m_countdownWidget->geometry() != geometry)
            m_countdownWidget->setGeometry(geometry);
        m_countdownWidget->setTime(m_confirmRemaining, m_confirmDuration);
        if (m_countdownWidget->isHidden())
            m_countdownWidget->show();
        m_countdownWidget->raise();
    }

    void setFixedColorPopup(bool fixed) { m_fixedColorPopup = fixed; }
    bool colorChoicesShown() const { return m_feedbackVisible && !m_colorChoices.isEmpty(); }
    bool feedbackInteractive() const { return m_feedbackVisible && (m_colorWheelEnabled || !m_colorChoices.isEmpty()); }
    void setColorWheelEnabled(bool on)
    {
        m_colorWheelEnabled = on && m_feedbackVisible;
        syncFeedbackHover();
        m_feedbackTime.restart();
    }
    bool feedbackShown() const { return m_feedbackVisible; }
    QString feedbackColorName() const { return m_feedbackColor; }

    bool feedbackControls() const { return m_feedbackVisible && !m_feedbackPart.isEmpty(); }

    QSize feedbackThumbSize() const
    {
        const int side = qRound(96 * m_popupScale);
        return QSize(side, side);
    }

    void setPopupScale(double s, bool persist)
    {
        m_popupScale = std::clamp(s, 0.75, 3.0);
        if (persist) {
            ScannerPopupPrefs::setScale(m_popupScale);
            if (m_feedbackHasItem && (!databaseReady || databaseReady()))
                m_feedbackImage = partThumbnailPixmap(m_feedbackItem.resolve(), m_feedbackCatalogColor.resolve(),
                                                      feedbackThumbSize());
        }
        m_feedbackTime.restart();
        update();
    }
    double popupScale() const { return m_popupScale; }
    bool popupLabels() const { return m_popupLabels; }

    struct FeedbackLayout {
        QRectF box;
        QRectF toggle;
        QRectF close;
        QRectF countdown;
        QRectF threeD;
        QRectF changePart;
        QRectF changeColor;
        QRectF grip;
        QRectF moveGrip;
        QRectF resetPosition;
        QVector<QRectF> swatches;
        bool unknown = false;
    };

    // Pick a spot away from the scanned part and its surrounding area.
    QPointF popupPositionAway(const QSizeF &size, const QPointF &normalized, const QRectF &bounds,
                              const QRectF &scanArea = QRectF()) const
    {
        const QPointF at = normalizedToWidget(normalized);
        QRectF brush;
        if (!m_frame.isNull())
            brush = frameBoxToWidget(pointBox(QSizeF(m_frame.size()), normalized, m_guideScale, false));
        if (brush.isEmpty())
            brush = QRectF(at - QPointF(8, 8), QSizeF(16, 16));
        if (!scanArea.isEmpty())
            brush = brush.united(scanArea);
        QPointF custom;
        if (ScannerPopupPrefs::fixedPosition(this, size, &custom))
            return custom;
        const double w = size.width(), h = size.height();
        const double left = bounds.left(), top = bounds.top();
        const double right = std::max(left, bounds.left() + bounds.width() - w);
        const double bottom = std::max(top, bounds.top() + bounds.height() - h);
        QVector<QPointF> candidates {
            QPointF(left, top), QPointF(right, top), QPointF(left, bottom), QPointF(right, bottom),
            QPointF((left + right) / 2, top), QPointF((left + right) / 2, bottom),
            QPointF(left, (top + bottom) / 2), QPointF(right, (top + bottom) / 2),
            QPointF(brush.left() - w - 12, at.y() - h / 2),
            QPointF(brush.right() + 12, at.y() - h / 2),
            QPointF(at.x() - w / 2, brush.top() - h - 12),
            QPointF(at.x() - w / 2, brush.bottom() + 12)
        };
        const double margin = std::max(36.0, std::min(brush.width(), brush.height()) * 0.5);
        const QRectF nearby = brush.adjusted(-margin, -margin, margin, margin);
        QPointF best(left, top);
        double bestScore = std::numeric_limits<double>::max();
        for (const QPointF &c : std::as_const(candidates)) {
            const QPointF pos(std::clamp(c.x(), left, right), std::clamp(c.y(), top, bottom));
            const QRectF r(pos, size);
            const QRectF a = r.intersected(brush);
            const QRectF b = r.intersected(nearby);
            const double dx = std::max({ r.left() - at.x(), 0.0, at.x() - r.right() });
            const double dy = std::max({ r.top() - at.y(), 0.0, at.y() - r.bottom() });
            const double score = 100.0 * a.width() * a.height() + 4.0 * b.width() * b.height()
                    - 30.0 * std::hypot(dx, dy);
            if (score < bestScore) {
                bestScore = score;
                best = pos;
            }
        }
        return best;
    }

    QRectF feedbackStrokeArea() const
    {
        return m_feedbackStrokeArea.isEmpty() ? QRectF() : frameBoxToWidget(
            QRectF(m_feedbackStrokeArea.x() * m_frame.width(), m_feedbackStrokeArea.y() * m_frame.height(),
                   m_feedbackStrokeArea.width() * m_frame.width(), m_feedbackStrokeArea.height() * m_frame.height()));
    }

    void setFeedbackScore(double score)
    {
        m_feedbackScore = ScanScores::percent(score);
        update();
    }

    void startConfirmation()
    {
        if (!feedbackControls())
            return;
        m_confirm = true;
        m_confirmColors = m_colorChoices.size() >= 2;
        m_confirmDuration = ScannerPopupPrefs::confirmDuration();
        m_confirmRemaining = m_confirmDuration;
        m_confirmClock.start();
        m_feedbackImage = m_feedbackHasItem && (!databaseReady || databaseReady())
                ? partThumbnailPixmap(m_feedbackItem.resolve(), m_feedbackCatalogColor.resolve(), QSize(64, 64))
                : QPixmap();
        syncFeedbackHover();
        m_feedbackTimer->start();
        updateCountdownWidget();
        update();
    }
    bool confirmationShown() const { return m_feedbackVisible && m_confirm; }

    void tickConfirmation(qint64 delta)
    {
        if (!confirmationShown())
            return;
        const QPoint local = mapFromGlobal(QCursor::pos());
        const bool over = underMouse() && feedbackLayout().box.contains(QPointF(local));
        const bool paused = PictureWidget::inline3D(this) || over || m_feedbackHovered
                || m_popupResizing || m_swatchPressed || m_popupDragging;
        if (m_confirmDuration == 0)
            return;
        if (!paused)
            m_confirmRemaining -= int(std::max<qint64>(0, delta));
        if (m_confirmDuration > 0 && m_confirmRemaining <= 0)
            clearFeedback();
        update();
    }

    void setConfirmationPart(const QString &part, const QString &color,
                             const BrickLink::Item *item, const BrickLink::Color *catalogColor)
    {
        PictureWidget::closeInline3D(this, false);
        m_feedbackPart = part;
        m_feedbackColor = color;
        m_feedbackItem = SavedItem(item);
        m_feedbackCatalogColor = catalogColor ? SavedColor(catalogColor) : SavedColor();
        m_feedbackHasItem = item != nullptr;
        m_feedbackImage = item ? partThumbnailPixmap(item, catalogColor, QSize(64, 64)) : QPixmap();
        m_colorChoices.clear();
        m_colorWheelEnabled = false;
        m_fixedColorPopup = false;
        m_confirmColors = false;
        m_confirmRemaining = m_confirmDuration;
        m_confirmClock.start();
        update();
    }


    FeedbackLayout feedbackLayout() const
    {
        FeedbackLayout out;
        const QPointF at = normalizedToWidget(m_feedbackPoint);
        out.unknown = m_feedbackPart.isEmpty();
        const int n = out.unknown || m_colorChoices.size() < 2 ? 0 : std::min(16, int(m_colorChoices.size()));
        double prefW = out.unknown ? 116 : 112;
        double prefH = out.unknown ? 34 : 104;
        const double sw = std::clamp(26.0 + (m_popupScale - 1.0) * 7.0, 24.0, 40.0);
        const double gap = 5.0;
        const double textH = m_popupLabels ? (m_feedbackColor.isEmpty() ? 16.0 : 30.0) : 0.0;
        const double image = 66.0 * m_popupScale;
        if (!out.unknown) {
            prefH = image + textH + 8;
            prefW = std::max(112 * m_popupScale, n > 0 ? std::min(n, 4) * (sw + gap) + 24.0 : 90.0);
            if (n > 0)
                prefH += sw + 8.0;
            else
                prefH += 12.0; // room for the grip
            if (!m_popupCustomSize.isEmpty()) {
                prefW = m_popupCustomSize.width();
                prefH = m_popupCustomSize.height();
            }
        }
        if (m_confirm && !out.unknown) {
            prefW = 252;
            prefH = 82;
            if (m_confirmColors && n > 0)
                prefH += sw + 7;
            if (m_popupAnchored && m_confirmResized.isValid()) {
                prefW = m_confirmResized.width();
                prefH = m_confirmResized.height();
            }
        }
        const double w = std::min<double>(prefW, std::max(1, width() - 4));
        const double h = std::min<double>(prefH, std::max(1, height() - 4));
        const QRectF bounds = feedbackBounds(QSizeF(w, h));
        Q_UNUSED(at);
        QPointF topLeft = popupPositionAway(QSizeF(w, h), m_feedbackPoint, bounds, feedbackStrokeArea());
        if (m_popupDragging && m_popupDragMoved)
            topLeft = ScannerPopupPrefs::clampPopup(m_popupDragPos, QSizeF(w, h), bounds);
        else if (m_popupAnchored && !out.unknown && !ScannerPopupPrefs::hasCustomPosition())
            topLeft = QPointF(std::clamp(m_popupAnchor.x(), 2.0, std::max(2.0, width() - w - 2.0)),
                              std::clamp(m_popupAnchor.y(), 2.0, std::max(2.0, height() - h - 2.0)));
        out.box = QRectF(topLeft, QSizeF(w, h));
        if (!out.unknown) {
            out.toggle = QRectF(out.box.left() + 3, out.box.top() + 3, 14, 14);
            out.close = out.toggle.translated(17, 0);
            out.grip = QRectF(out.box.right() - 13, out.box.bottom() - 13, 12, 12);
        }
        if (m_confirm && !out.unknown) {
            out.countdown = QRectF(out.box.right() - 28, out.box.top() + 1, 25, 25);
            const double swatchSpace = m_confirmColors && n > 0 ? sw + 7 : 0;
            const double by = out.box.bottom() - 23 - swatchSpace;
            double bx = out.box.left() + 58;
            if (m_confirmCanChangePart) {
                out.changePart = QRectF(bx, by, std::min(78.0, std::max(1.0, out.box.right() - bx - 5)), 18);
                bx += 82;
            }
            if (n > 0)
                out.changeColor = QRectF(bx, by, std::min(70.0, std::max(1.0, out.box.right() - bx - 5)), 18);
        }
        if (n > 0 && (!m_confirm || m_confirmColors)) {
            // Leave room on the right for the resize grip.
            const double available = std::max(1.0, w - 22.0);
            int cols = std::max(1, int(std::floor((available + gap) / (sw + gap))));
            cols = std::min(cols, n);
            double size = sw;
            if (cols < n || cols == 16) {
                const double fitted = (available - (cols - 1) * gap) / cols;
                size = std::clamp(fitted, 24.0, 40.0);
            }
            size = std::min(size, available);
            int rows = 1;
            if (n > cols) {
                const double twoRows = 2.0 * size + gap + 8.0;
                const double minImage = std::max(32.0, image * 0.65);
                if (h >= textH + 8.0 + minImage + twoRows
                        && (!m_popupCustomSize.isEmpty() || m_popupScale > 1.25))
                    rows = 2;
            }
            const int shown = std::min(n, cols * rows);
            const int usedRows = (shown + cols - 1) / cols;
            const double rowWidth = cols * size + (cols - 1) * gap;
            const double startX = out.box.left() + 7.0 + std::max(0.0, (available - rowWidth) / 2.0);
            const double startY = out.box.bottom() - 5.0 - usedRows * size - (usedRows - 1) * gap;
            for (int i = 0; i < shown; ++i) {
                const int r = i / cols;
                const int c = i % cols;
                out.swatches.append(QRectF(startX + c * (size + gap), startY + r * (size + gap), size, size));
            }
        }
        if (!out.unknown) {
            out.moveGrip = QRectF(out.box.left() + 37, out.box.top() + 3, 16, 14);
            out.threeD = QRectF((m_confirm ? out.countdown.left() : out.box.right()) - 26,
                                out.box.top() + 3, 22, 15);
            if (ScannerPopupPrefs::hasCustomPosition()) {
                const double end = out.threeD.left() - 3;
                const double available = end - out.moveGrip.right() - 3;
                const double resetW = available >= 28 ? 28 : std::max(0.0, available);
                if (resetW >= 10)
                    out.resetPosition = QRectF(end - resetW, out.box.top() + 3, resetW, 14);
            }
        }
        return out;
    }

    QRectF feedbackBounds(const QSizeF &size) const
    {
        QRectF bounds(2, 2, std::max(1, width() - 4), std::max(1, height() - 4));
        if (scrollNeeded(Qt::Horizontal))
            bounds.setHeight(std::max(1.0, bounds.height() - 14));
        if (scrollNeeded(Qt::Vertical))
            bounds.setWidth(std::max(1.0, bounds.width() - 14));
        if (size.width() > bounds.width() || size.height() > bounds.height())
            bounds = QRectF(2, 2, std::max(1, width() - 4), std::max(1, height() - 4));
        return bounds;
    }

    bool feedbackControlAt(const FeedbackLayout &fl, const QPointF &pos) const
    {
        return fl.close.adjusted(-1, -1, 1, 1).contains(pos)
                || fl.toggle.adjusted(-1, -1, 2, 2).contains(pos)
                || fl.grip.adjusted(-2, -2, 1, 1).contains(pos)
                || (m_confirm && (fl.countdown.adjusted(-1, -1, 1, 1).contains(pos)
                    || fl.changePart.contains(pos) || fl.changeColor.contains(pos)))
                || fl.resetPosition.contains(pos) || colorSwatchAt(pos) >= 0;
    }

    void resetFeedbackPosition()
    {
        ScannerPopupPrefs::resetCustomPosition();
        m_popupAnchored = false;
        m_popupDragging = false;
        m_popupDragMoved = false;
        m_feedbackTime.restart();
        syncFeedbackHover();
        update();
    }

    QRectF feedbackPictureRect(const FeedbackLayout &layout) const
    {
        const QRectF box = layout.box;
        const double swatchBand = layout.swatches.isEmpty() ? 0.0
                : box.bottom() - layout.swatches.first().top() + 1.0;
        QRectF area;
        if (m_confirm) {
            area = QRectF(box.left() + 6, box.top() + 21, 46,
                          std::max(1.0, box.height() - 27 - swatchBand));
        } else {
            const double textH = !m_popupLabels ? 0.0 : (m_feedbackColor.isEmpty() ? 16.0 : 30.0);
            const double band = swatchBand > 0 ? swatchBand : 12.0;
            area = QRectF(box.left() + 5, box.top() + 4, box.width() - 10,
                          std::max(1.0, box.height() - textH - 8 - band));
        }
        area = area.intersected(box);
        return area;
    }

    bool feedbackPictureHit(const QPointF &pos) const
    {
        if (!feedbackControls() || !m_feedbackHasItem || m_feedbackImage.isNull())
            return false;
        const FeedbackLayout layout = feedbackLayout();
        if (layout.unknown || !feedbackPictureRect(layout).contains(pos))
            return false;
        for (const QRectF &control : { layout.toggle, layout.close, layout.grip,
                                       layout.moveGrip, layout.resetPosition, layout.threeD, layout.countdown }) {
            if (control.adjusted(-2, -2, 2, 2).contains(pos))
                return false;
        }
        return true;
    }

    void finishPopupDrag(const QPointF &pos)
    {
        if (!m_popupDragging)
            return;
        updatePopupDrag(pos);
        const bool moved = m_popupDragMoved;
        const QRectF box = feedbackLayout().box;
        m_popupDragging = false;
        m_popupDragMoved = false;
        if (moved && m_feedbackVisible) {
            ScannerPopupPrefs::saveFixedPosition(this, box.topLeft());
            m_popupAnchored = true;
            m_popupAnchor = box.topLeft();
        }
        m_feedbackTime.restart();
        syncFeedbackHover();
        setCursor(m_pointMode ? Qt::CrossCursor : boxCursor(pos));
        update();
    }

    void updatePopupDrag(const QPointF &pos)
    {
        const QPointF d = pos - m_popupDragPress;
        if (!m_popupDragMoved && d.manhattanLength() < WebcamDragThreshold)
            return;
        m_popupDragMoved = true;
        m_popupAnchored = false;
        const QSizeF size = feedbackLayout().box.size();
        m_popupDragPos = ScannerPopupPrefs::clampPopup(m_popupDragStart + d, size, feedbackBounds(size));
        m_feedbackHoverPos = pos;
        m_feedbackHovered = true;
        m_feedbackTime.restart();
        setCursor(Qt::ClosedHandCursor);
        update();
    }

    void syncFeedbackHover()
    {
        m_feedbackHoverPos = mapFromGlobal(QCursor::pos());
        m_feedbackHovered = feedbackControls() && feedbackLayout().box.contains(m_feedbackHoverPos);
    }

    // Name shown at once while the pointer is over a swatch or an unlabeled part.
    QString feedbackCaption() const
    {
        if (!m_feedbackHovered || m_popupResizing || m_popupDragging || !feedbackControls())
            return QString();
        const FeedbackLayout fl = feedbackLayout();
        if (fl.toggle.contains(m_feedbackHoverPos) || fl.close.contains(m_feedbackHoverPos)
                || fl.grip.contains(m_feedbackHoverPos) || fl.moveGrip.contains(m_feedbackHoverPos)
                || fl.resetPosition.contains(m_feedbackHoverPos) || fl.countdown.contains(m_feedbackHoverPos)
                || fl.changePart.contains(m_feedbackHoverPos) || fl.changeColor.contains(m_feedbackHoverPos))
            return QString();
        const int hit = colorSwatchAt(m_feedbackHoverPos);
        if (hit >= 0)
            return m_colorChoices.at(hit).name;
        if (!m_popupLabels && fl.box.contains(m_feedbackHoverPos))
            return m_feedbackPart + (m_feedbackColor.isEmpty() ? QString() : u", "_qs + m_feedbackColor);
        return QString();
    }

    int colorSwatchAt(const QPointF &pos) const
    {
        if (!colorChoicesShown())
            return -1;
        const auto layout = feedbackLayout();
        for (int i = 0; i < layout.swatches.size(); ++i) {
            if (layout.swatches.at(i).adjusted(-2, -2, 2, 2).contains(pos))
                return i;
        }
        return -1;
    }

    void clearFeedback()
    {
        PictureWidget::closeInline3D(this, false);
        if (m_feedback3DButton)
            m_feedback3DButton->hide();
        if (m_countdownWidget)
            m_countdownWidget->hide();
        if (!m_feedbackVisible)
            return;
        m_feedbackVisible = false;
        m_confirm = false;
        m_confirmColors = false;
        m_feedbackImage = QPixmap();
        m_colorChoices.clear();
        m_colorWheelEnabled = false;
        m_feedbackHovered = false;
        m_popupResizing = false;
        m_popupAnchored = false;
        if (m_popupDragging)
            m_swatchPressed = true;
        m_popupDragging = false;
        m_popupDragMoved = false;
        update();
    }

    void flashUndo(const QPointF &pos)
    {
        clearFeedback();
        m_undoFlashVisible = true;
        m_undoFlashPos = pos;
        m_undoFlashTime.start();
        m_feedbackTimer->start();
        update();
    }

    void dropFeedbackDatabaseData()
    {
        m_feedbackHasItem = false;
    }

    QPointF normalizedToWidget(const QPointF &n) const
    {
        const QRectF img = imageRect();
        return QPointF(img.left() + n.x() * img.width(), img.top() + n.y() * img.height());
    }

    QPointF capturePoint = QPointF(0.5, 0.5);
    bool captureFromClick = false;
    std::function<void(const QPointF &)> undoRequested;
    std::function<void(int)> colorChoicePicked;
    std::function<void()> confirmationChangePart;
    std::function<void(int)> colorWheelStepped;
    std::function<bool(const QRectF &)> strokeSnapRequested;
    std::function<void()> previewPressed;
    // True when a global position is on the unsure-part choice popup (or on the spot it
    // occupied during the click that closed it). Such clicks must never start a new scan.
    std::function<bool(const QPoint &)> choicePopupBlocks;
    bool m_choiceClickSwallowed = false;
    std::function<bool()> databaseReady;

    std::function<void()> snapRequested;
    std::function<bool(const QPointF &)> pointSnapRequested;
    std::function<void(bool)> modeChanged;
    bool canPan() const
    {
        if (m_frame.isNull())
            return false;
        const QRectF img = imageRect(), area = viewArea();
        return m_viewZoom > 1.0 || (m_fill && (img.width() > area.width() + 0.5 || img.height() > area.height() + 0.5));
    }
    void flushDeferredClick()
    {
        if (!m_deferredClick)
            return;
        m_clickTimer->stop();
        auto scan = std::move(m_deferredClick);
        m_deferredClick = nullptr;
        scan();
        clickPending = false;
    }

protected:
    void paintConfirmation(QPainter &p, const FeedbackLayout &layout)
    {
        p.save();
        p.setClipRect(layout.box.adjusted(1, 1, -1, -1), Qt::IntersectClip);
        const QRectF box = layout.box;
        QFont f = p.font();
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0x22, 0xc5, 0x5e));
        const double controlsEnd = !layout.resetPosition.isEmpty() ? layout.resetPosition.left()
                : (m_feedback3DButton && !m_feedback3DButton->isHidden() ? layout.threeD.left() : layout.countdown.left());
        const double addedEnd = controlsEnd - 3;
        p.drawText(QRectF(box.left() + 59, box.top() + 2, std::max(1.0, addedEnd - box.left() - 59), 17),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   m_feedbackScore.isEmpty() ? tr("Added") : tr("Added · %1").arg(m_feedbackScore));

        const double swatchSpace = layout.swatches.isEmpty() ? 0.0 : box.bottom() - layout.swatches.first().top() + 1;
        const QRectF imageArea(box.left() + 6, box.top() + 21, 46,
                               std::max(1.0, box.height() - 27 - swatchSpace));
        if (!m_feedbackImage.isNull()) {
            QSizeF size = m_feedbackImage.size();
            size.scale(imageArea.size(), Qt::KeepAspectRatio);
            p.drawPixmap(QRectF(imageArea.center().x() - size.width() / 2,
                                imageArea.center().y() - size.height() / 2, size.width(), size.height()),
                         m_feedbackImage, QRectF(m_feedbackImage.rect()));
        }
        p.setPen(Qt::white);
        const QFontMetrics fm(f);
        const double tx = box.left() + 58;
        const int tw = std::max(1, int(box.right() - tx - 5));
        if (m_popupLabels) {
            p.drawText(QRectF(tx, box.top() + 21, tw, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       fm.elidedText(m_feedbackPart, Qt::ElideRight, tw));
            f.setBold(false);
            p.setFont(f);
            p.setPen(QColor(0xcb, 0xd5, 0xe1));
            const QString color = m_feedbackColor.isEmpty() ? tr("No color") : m_feedbackColor;
            p.drawText(QRectF(tx, box.top() + 38, tw, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       QFontMetrics(f).elidedText(color, Qt::ElideRight, tw));
        }
        f.setPixelSize(10);
        f.setBold(false);
        p.setFont(f);
        auto button = [&](const QRectF &r, const QString &text) {
            if (r.isEmpty())
                return;
            p.setPen(QPen(QColor(0x47, 0x55, 0x69), 1));
            p.setBrush(QColor(0x21, 0x26, 0x2d));
            p.drawRoundedRect(r, 3, 3);
            p.setPen(QColor(0xe6, 0xed, 0xf3));
            p.drawText(r, Qt::AlignCenter, text);
        };
        button(layout.changePart, tr("Change part"));
        button(layout.changeColor, tr("Color"));

        for (int i = 0; i < layout.swatches.size(); ++i) {
            const auto &choice = m_colorChoices.at(i);
            p.setBrush(choice.rgb.isValid() ? choice.rgb : QColor(120, 120, 120));
            p.setPen(QPen(choice.current ? QColor(0x22, 0xc5, 0x5e) : QColor(0x8b, 0x94, 0x9e),
                          choice.current ? 2.5 : 1.0));
            p.drawRoundedRect(layout.swatches.at(i), 4, 4);
        }

        p.restore();
    }

    void paintEvent(QPaintEvent *) override
    {
        paintCamera();
        paintViewOverlays();
        if (!m_feedbackVisible && !m_undoFlashVisible)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setClipRect(rect());
        if (m_feedbackVisible) {
            const qint64 elapsed = m_feedbackTime.elapsed();
            const bool picking = feedbackInteractive();
            const double fadeStart = picking ? 3600.0 : 1100.0;
            const double fadeEnd = picking ? 4000.0 : 1500.0;
            double opacity = elapsed <= fadeStart ? 1.0 : std::clamp((fadeEnd - elapsed) / (fadeEnd - fadeStart), 0.0, 1.0);
            if (m_confirm || PictureWidget::inline3D(this)
                    || (feedbackControls() && (m_feedbackHovered || m_popupResizing || m_popupDragging)))
                opacity = 1.0;
            p.setOpacity(opacity);
            const FeedbackLayout layout = feedbackLayout();
            updateFeedback3DButton();
            updateCountdownWidget();
            if (auto *inlineView = PictureWidget::inline3D(this)) {
                const QRect picture = feedbackPictureRect(layout).toRect();
                if (inlineView->geometry() != picture)
                    inlineView->setGeometry(picture);
            }
            const bool unknown = layout.unknown;
            const QRectF box = layout.box;
            const double swatchBand = layout.swatches.isEmpty() ? 0.0 : layout.box.bottom() - layout.swatches.first().top() + 1.0;
            p.setPen(QPen(unknown ? QColor(0xf5, 0x9e, 0x0b) : QColor(0x22, 0xc5, 0x5e), 1.5));
            p.setBrush(QColor(13, 17, 23, 235));
            p.drawRoundedRect(box, 7, 7);
            QFont f = p.font();
            f.setPixelSize(11);
            f.setBold(true);
            p.setFont(f);
            p.setPen(Qt::white);
            if (unknown) {
                p.drawText(box.adjusted(4, 2, -4, -2), Qt::AlignCenter, tr("?  Not recognized"));
            } else {
                const double textH = !m_popupLabels ? 0.0 : (m_feedbackColor.isEmpty() ? 16.0 : 30.0);
                const double band = swatchBand > 0 ? swatchBand : 12.0;
                if (m_confirm) {
                    paintConfirmation(p, layout);
                } else {

                QRectF imageArea(box.left() + 5, box.top() + 4, box.width() - 10,
                                 std::max(1.0, box.height() - textH - 8 - band));
                if (!m_feedbackImage.isNull()) {
                    QSizeF s = QSizeF(m_feedbackImage.size());
                    s.scale(imageArea.size(), Qt::KeepAspectRatio);
                    p.drawPixmap(QRectF(imageArea.center().x() - s.width() / 2,
                                        imageArea.center().y() - s.height() / 2, s.width(), s.height()),
                                 m_feedbackImage, QRectF(m_feedbackImage.rect()));
                }
                if (m_popupLabels) {
                    const QFontMetrics fm(f);
                    QRectF line(box.left() + 4, box.bottom() - textH - 2 - band, box.width() - 8, 15);
                    p.drawText(line, Qt::AlignCenter, fm.elidedText(m_feedbackPart, Qt::ElideRight, int(line.width())));
                    if (!m_feedbackColor.isEmpty()) {
                        f.setBold(false);
                        p.setFont(f);
                        line.translate(0, 14);
                        p.drawText(line, Qt::AlignCenter,
                                   QFontMetrics(f).elidedText(m_feedbackColor, Qt::ElideRight, int(line.width())));
                    }
                }
                for (int i = 0; i < layout.swatches.size(); ++i) {
                    const auto &choice = m_colorChoices.at(i);
                    const QRectF sr = layout.swatches.at(i);
                    QColor fill = choice.rgb.isValid() ? choice.rgb : QColor(120, 120, 120);
                    p.setBrush(fill);
                    p.setPen(QPen(choice.current ? QColor(0x22, 0xc5, 0x5e) : QColor(0x8b, 0x94, 0x9e),
                                  choice.current ? 2.5 : 1.0));
                    p.drawRoundedRect(sr, 4, 4);
                }
                }
                QFont smallFont = p.font();
                smallFont.setPixelSize(9);
                smallFont.setBold(true);
                p.setFont(smallFont);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(33, 38, 45, 210));
                p.drawRoundedRect(layout.toggle, 3, 3);
                p.drawRoundedRect(layout.close, 3, 3);
                p.setPen(m_popupLabels ? QColor(0xe6, 0xed, 0xf3) : QColor(0x6e, 0x76, 0x81));
                p.drawText(layout.toggle, Qt::AlignCenter, u"T"_qs);
                p.setPen(QPen(QColor(0xe6, 0xed, 0xf3), 1.4, Qt::SolidLine, Qt::RoundCap));
                const QRectF x = layout.close.adjusted(4, 4, -4, -4);
                p.drawLine(x.topLeft(), x.bottomRight());
                p.drawLine(x.topRight(), x.bottomLeft());
                ScannerPopupPrefs::paintMoveGrip(p, layout.moveGrip);
                if (!m_feedbackScore.isEmpty()) {
                    const QRectF scoreRect(box.left() + 59, box.top() + 3, 32, 15);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(33, 38, 45, 220));
                    p.drawRoundedRect(scoreRect, 3, 3);
                    p.setPen(QColor(0xe6, 0xed, 0xf3));
                    p.drawText(scoreRect, Qt::AlignCenter, m_feedbackScore);
                }
                if (!layout.resetPosition.isEmpty()) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(33, 38, 45, 220));
                    p.drawRoundedRect(layout.resetPosition, 3, 3);
                    p.setPen(QColor(0xe6, 0xed, 0xf3));
                    p.drawText(layout.resetPosition, Qt::AlignCenter,
                               layout.resetPosition.width() >= 28 ? tr("Auto") : QString::fromUtf8("↶"));
                }
                p.setPen(QPen(QColor(0x8b, 0x94, 0x9e), 1.2));
                const QPointF cornerPt = layout.grip.bottomRight() - QPointF(2, 2);
                for (int i = 1; i <= 2; ++i)
                    p.drawLine(cornerPt - QPointF(i * 4.0, 0), cornerPt - QPointF(0, i * 4.0));

                if (m_feedbackHintVisible && m_feedbackHovered) {
                    QStringList hints;
                    if (m_colorWheelEnabled)
                        hints << tr("Scroll: change color");
                    if (feedbackPictureHit(m_feedbackHoverPos))
                        hints << tr("Click: 3D");
                    if (!hints.isEmpty()) {
                        p.save();
                        p.setClipRect(box.adjusted(2, 2, -2, -2));
                        QFont hf = f;
                        hf.setPixelSize(10);
                        hf.setBold(false);
                        p.setFont(hf);
                        const QFontMetrics hfm(hf);
                        const int avail = std::max(1, int(box.width()) - 16);
                        QString hint = hints.join(u" · "_qs);
                        if (hfm.horizontalAdvance(hint) > avail)
                            hint = hints.join(QChar(10));
                        const QRect measured = hfm.boundingRect(QRect(0, 0, avail, 200),
                            Qt::AlignCenter | Qt::TextWordWrap, hint);
                        const double hw = std::min<double>(box.width() - 6, measured.width() + 10);
                        const double hh = std::min<double>(box.height() - 6, measured.height() + 6);
                        const double top = box.top() + 20;
                        const double bottom = layout.swatches.isEmpty() ? box.bottom() - 4
                                                                        : layout.swatches.first().top() - 3;
                        const double hy = std::max(top, std::min(bottom - hh, box.bottom() - hh - 3));
                        const QRectF hr(box.center().x() - hw / 2, hy, hw, hh);
                        p.setPen(QPen(QColor(115, 125, 139), 1));
                        p.setBrush(QColor(13, 17, 23, 235));
                        p.drawRoundedRect(hr, 4, 4);
                        p.setPen(Qt::white);
                        p.drawText(hr.adjusted(3, 2, -3, -2), Qt::AlignCenter | Qt::TextWordWrap, hint);
                        p.restore();
                    }
                }

                const QString caption = feedbackCaption();
                if (!caption.isEmpty()) {
                    QFont cf = f;
                    cf.setPixelSize(11);
                    cf.setBold(true);
                    p.setFont(cf);
                    const QFontMetrics cfm(cf);
                    const QString text = cfm.elidedText(caption, Qt::ElideRight, std::max(1, width() - 16));
                    const double cw = std::min<double>(cfm.horizontalAdvance(text) + 12, width());
                    const double ch = 18;
                    const int hit = colorSwatchAt(m_feedbackHoverPos);
                    const double cx = hit >= 0 ? layout.swatches.at(hit).center().x() : box.center().x();
                    double cy = box.bottom() + 3;
                    if (cy + ch > height() - 1)
                        cy = box.top() - ch - 3;
                    if (cy < 1)
                        cy = !layout.swatches.isEmpty() ? layout.swatches.first().top() - ch - 3 : box.center().y();
                    const QRectF cr(std::clamp(cx - cw / 2, 0.0, std::max(0.0, width() - cw)), cy, cw, ch);
                    p.setPen(QPen(QColor(0x8b, 0x94, 0x9e), 1));
                    p.setBrush(QColor(13, 17, 23, 245));
                    p.drawRoundedRect(cr, 4, 4);
                    p.setPen(Qt::white);
                    p.drawText(cr, Qt::AlignCenter, text);
                }
            }
        }
        if (m_undoFlashVisible) {
            const double opacity = std::clamp(1.0 - m_undoFlashTime.elapsed() / 350.0, 0.0, 1.0);
            p.setOpacity(opacity);
            p.setPen(QPen(QColor(239, 68, 68), 2));
            p.setBrush(QColor(239, 68, 68, 110));
            p.drawEllipse(m_undoFlashPos, 20, 20);
        }
    }

    void paintViewOverlays()
    {
        if (m_frame.isNull())
            return;
        if (m_viewZoom <= 1.0)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()), 6, 6);
        p.setClipPath(clip);
        if (m_viewZoom > 1.0) {
            QFont f = p.font();
            f.setPixelSize(11);
            f.setBold(true);
            p.setFont(f);
            const QString text = QString::number(m_viewZoom, 'f', 1) + u"\u00d7"_qs;
            const QRectF badge(width() - (QFontMetrics(f).horizontalAdvance(text) + 10) - 6, 6,
                               QFontMetrics(f).horizontalAdvance(text) + 10, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(13, 17, 23, 200));
            p.drawRoundedRect(badge, 5, 5);
            p.setPen(QColor(0xe6, 0xed, 0xf3));
            p.drawText(badge, Qt::AlignCenter, text);
        }
    }

    void paintCamera()
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()), 6, 6);
        p.setClipPath(clip);
        p.fillRect(rect(), QColor(0x0d, 0x11, 0x17));

        if (m_frame.isNull()) {
            p.setPen(QColor(0x8b, 0x94, 0x9e));
            p.drawText(rect().adjusted(8, 4, -8, -4), Qt::AlignCenter | Qt::TextWordWrap,
                       m_stillMode ? tr("No photo yet. Tap Send Photo on your phone, open an image, or paste one.")
                                   : tr("Camera off. Pick a camera and click Start."));
            return;
        }

        const QRectF img = imageRect();
        if (QRectF(rect()).contains(img)) {
            p.drawImage(img, m_frame);
        } else {
            // Only scale the visible part of a zoomed or filled frame.
            const QRectF vis = img.intersected(QRectF(rect()));
            const double kx = m_frame.width() / img.width(), ky = m_frame.height() / img.height();
            p.drawImage(vis, m_frame, QRectF((vis.left() - img.left()) * kx, (vis.top() - img.top()) * ky,
                                             vis.width() * kx, vis.height() * ky));
        }

        if (m_stillMode) {
            p.setPen(QPen(QColor(0, 0, 0, 110), 1));
            p.setBrush(QColor(0x22, 0xc5, 0x5e, 150));
            for (const auto &dot : std::as_const(m_stillDots))
                p.drawEllipse(normalizedToWidget(dot.second), 3.0, 3.0);
            p.setBrush(Qt::NoBrush);
        }

        if (m_pointMode) {
            p.save();
            p.setClipRect(img, Qt::IntersectClip);
            const bool painting = m_pressed && m_moved && !m_stroke.isEmpty();
            if (!m_stroke.isEmpty() && (painting || m_strokeFading)) {
                const double alpha = m_strokeFading ? std::clamp(1.0 - m_strokeFade.elapsed() / 700.0, 0.0, 1.0) : 1.0;
                QPainterPath path(normalizedToWidget(m_stroke.first()));
                for (int i = 1; i < m_stroke.size(); ++i)
                    path.lineTo(normalizedToWidget(m_stroke.at(i)));
                path.lineTo(normalizedToWidget(m_stroke.last()) + QPointF(0.1, 0.1));
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(0x22, 0xc5, 0x5e, int(110 * alpha)), brushWidth(),
                              Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(path);
            }
            if (m_hovering) {
                const QColor green(0x22, 0xc5, 0x5e);
                QRectF g = frameBoxToWidget(pointBox(QSizeF(m_frame.size()), m_hoverPoint, m_guideScale, false));
                const double inset = std::min(2.0, g.width() / 12.0);
                g.adjust(inset, inset, -inset, -inset);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(0x22, 0xc5, 0x5e, 217), 1));
                const double radius = std::min(6.0, g.width() / 4.0);
                p.drawRoundedRect(g, radius, radius);
                const double len = std::min(18.0, std::max(0.0, g.width() / 3.0));
                p.setPen(QPen(green, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                for (int i = 0; i < 4; ++i) {
                    const double sx = (i & 1) ? -1.0 : 1.0;
                    const double sy = (i & 2) ? -1.0 : 1.0;
                    const QPointF c(sx > 0 ? g.left() : g.right(), sy > 0 ? g.top() : g.bottom());
                    p.drawLine(c, c + QPointF(sx * len, 0));
                    p.drawLine(c, c + QPointF(0, sy * len));
                }
            }
            if (m_flashing) {
                const QRectF f = frameBoxToWidget(pointBox(QSizeF(m_frame.size()), m_flashPoint, m_flashScale, false))
                                     .adjusted(2, 2, -2, -2);
                p.setBrush(QColor(0xff, 0xff, 0xff, 100));
                p.setPen(QPen(QColor(0xff, 0xff, 0xff), 3));
                p.drawRoundedRect(f, 6, 6);
            }
            p.restore();
            return;
        }

        // Dim everything outside the guide a little so the box stands out.
        const QRectF g = guideRect();
        QPainterPath outside;
        outside.addRect(img.intersected(QRectF(rect())));
        QPainterPath inside;
        inside.addRoundedRect(g, 12, 12);
        p.fillPath(outside.subtracted(inside), QColor(0, 0, 0, 70));

        const QColor green(0x22, 0xc5, 0x5e);
        p.setBrush(Qt::NoBrush);
        QPen thin(QColor(0x22, 0xc5, 0x5e, 217), 1);
        p.setPen(thin);
        p.drawRoundedRect(g, 12, 12);

        const double len = std::min(22.0, g.width() / 3.0);
        QPen bold(green, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(bold);
        const double r = 11.0;
        auto corner = [&](QPointF c, double sx, double sy) {
            QPainterPath path;
            path.moveTo(c.x() + sx * len, c.y());
            path.lineTo(c.x() + sx * r, c.y());
            path.quadTo(c, QPointF(c.x(), c.y() + sy * r));
            path.lineTo(c.x(), c.y() + sy * len);
            p.drawPath(path);
        };
        corner(g.topLeft(), 1, 1);
        corner(g.topRight(), -1, 1);
        corner(g.bottomLeft(), 1, -1);
        corner(g.bottomRight(), -1, -1);

        // Small corner handles show the box can be dragged.
        p.setPen(QPen(QColor(0x0d, 0x11, 0x17), 1.5));
        p.setBrush(green);
        for (const QPointF &c : { g.topLeft(), g.topRight(), g.bottomLeft(), g.bottomRight() })
            p.drawEllipse(c, 4.0, 4.0);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        m_popupResetPressed = false;
        if (s_drawerPreviewClick && (e->button() == Qt::LeftButton || e->button() == Qt::RightButton)) {
            cancelDeferredClick();
            m_drawerPressed = true;
            m_lastPressOnPopup = true;
            e->accept();
            return;
        }
        flushDeferredClick();
        m_lastPressOnPopup = false;
        if (e->button() == Qt::RightButton) {
            e->accept();
            return;
        }
        if (!m_frame.isNull() && (e->button() == Qt::MiddleButton
                || (e->button() == Qt::LeftButton && m_spaceHeld && canPan()))) {
            m_panning = true;
            m_panButton = e->button();
            m_panLast = e->position();
            m_lastPressOnPopup = true;
            setCursor(Qt::ClosedHandCursor);
            update();
            e->accept();
            return;
        }
        if (e->button() != Qt::LeftButton) {
            QWidget::mousePressEvent(e);
            return;
        }
        m_lastPressOnPopup = (choicePopupBlocks && choicePopupBlocks(e->globalPosition().toPoint()))
                || (m_feedbackVisible && feedbackLayout().box.contains(e->position()));
        if (choicePopupBlocks && choicePopupBlocks(e->globalPosition().toPoint())) {
            m_choiceClickSwallowed = true;
            e->accept();
            return;
        }
        m_choiceClickSwallowed = false;
        if (feedbackControls()) {
            const FeedbackLayout fl = feedbackLayout();
            if (fl.resetPosition.contains(e->position())) {
                resetFeedbackPosition();
                m_swatchPressed = true;
                m_popupResetPressed = true;
                e->accept();
                return;
            }
            if (fl.close.adjusted(-1, -1, 1, 1).contains(e->position())) {
                m_lastPressOnPopup = true;
                m_swatchPressed = true; // consume the release without scanning
                clearFeedback();
                e->accept();
                return;
            }
            if (m_confirm && fl.countdown.adjusted(-1, -1, 1, 1).contains(e->position())) {
                m_confirmDuration = ScannerPopupPrefs::nextConfirmDuration(m_confirmDuration);
                Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, m_confirmDuration);
                m_confirmRemaining = m_confirmDuration;
                m_confirmClock.start();
                m_swatchPressed = true;
                update();
                e->accept();
                return;
            }
            if (m_confirm && fl.changePart.contains(e->position())) {
                m_swatchPressed = true;
                if (confirmationChangePart)
                    confirmationChangePart();
                e->accept();
                return;
            }
            if (m_confirm && fl.changeColor.contains(e->position())) {
                m_swatchPressed = true;
                m_confirmColors = !m_confirmColors;
                syncFeedbackHover();
                update();
                e->accept();
                return;
            }
            if (fl.grip.adjusted(-2, -2, 1, 1).contains(e->position())) {
                m_popupResizing = true;
                m_popupAnchored = true;
                m_popupAnchor = fl.box.topLeft();
                m_popupStartScale = m_popupScale;
                m_popupStartSize = fl.box.size();
                m_popupPress = e->position();
                m_feedbackHovered = true;
                e->accept();
                return;
            }
            if (fl.toggle.adjusted(-1, -1, 2, 2).contains(e->position()) && colorSwatchAt(e->position()) < 0) {
                m_popupLabels = !m_popupLabels;
                ScannerPopupPrefs::setLabels(m_popupLabels);
                m_swatchPressed = true;
                m_feedbackTime.restart();
                update();
                e->accept();
                return;
            }
        }
        if (colorChoicesShown()) {
            const int hit = colorSwatchAt(e->position());
            if (hit >= 0) {
                // Picking a color changes the lot just added; it never starts a new scan.
                m_swatchPressed = true;
                if (colorChoicePicked)
                    colorChoicePicked(hit);
                e->accept();
                return;
            }
        }
        if (feedbackControls()) {
            const FeedbackLayout fl = feedbackLayout();
            if (fl.box.contains(e->position())) {
                m_popupDragging = true;
                m_popupDragMoved = false;
                m_popupDragPress = e->position();
                m_popupDragStart = fl.box.topLeft();
                m_popupDragPos = m_popupDragStart;
                m_feedbackTime.restart();
                e->accept();
                return;
            }
        }
        m_swatchPressed = false;
        if (!PictureWidget::inline3D(this))
            clearFeedback();
        if (previewPressed)
            previewPressed();
        m_pressed = true;
        m_moved = false;
        m_pressPos = e->position();
        m_stroke.clear();
        m_strokeFading = false;
        if (m_pointMode) {
            QPointF start;
            if (pointInFrame(e->position(), &start))
                m_stroke.append(start);
        }
        m_dragCorner = !m_pointMode && !m_frame.isNull() && nearCorner(e->position());
        m_dragMove = !m_pointMode && !m_dragCorner && !m_frame.isNull() && guideRect().contains(e->position());
        m_dragStartBox = guideRect();
        if (m_dragCorner) {
            m_dragStartScale = m_guideScale;
            setCursor(Qt::SizeFDiagCursor);
        }
        e->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && m_popupResetPressed) {
            m_popupResetPressed = false;
            m_swatchPressed = true;
            e->accept();
            return;
        }
        if (e->button() == Qt::LeftButton && !s_drawerPreviewClick && feedbackControls()) {
            const FeedbackLayout fl = feedbackLayout();
            if (fl.moveGrip.contains(e->position())) {
                resetFeedbackPosition();
                m_swatchPressed = true;
                m_popupResetPressed = true;
                setCursor(m_pointMode ? Qt::CrossCursor : boxCursor(e->position()));
                e->accept();
                return;
            }
            if (fl.box.contains(e->position()) && !feedbackControlAt(fl, e->position())) {
                m_popupDragging = true;
                m_popupDragMoved = false;
                m_popupDragPress = e->position();
                m_popupDragStart = fl.box.topLeft();
                m_popupDragPos = m_popupDragStart;
                e->accept();
                return;
            }
        }
        if (s_drawerPreviewClick) {
            m_drawerPressed = true;
            e->accept();
            return;
        }
        if (e->button() == Qt::LeftButton && !m_frame.isNull() && viewMoved() && !m_lastPressOnPopup
                && !(choicePopupBlocks && choicePopupBlocks(e->globalPosition().toPoint()))
                && !(m_feedbackVisible && feedbackLayout().box.contains(e->position()))) {
            resetView();
            if (m_pointMode)
                m_hovering = pointInFrame(e->position(), &m_hoverPoint);
            m_choiceClickSwallowed = true; // its release must not scan
            e->accept();
            return;
        }
        QWidget::mouseDoubleClickEvent(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_popupDragging) {
            if (!e->buttons().testFlag(Qt::LeftButton))
                finishPopupDrag(e->position());
            else
                updatePopupDrag(e->position());
            e->accept();
            return;
        }
        if (m_panning) {
            panView(e->position() - m_panLast);
            m_panLast = e->position();
            if (m_pointMode)
                m_hovering = pointInFrame(e->position(), &m_hoverPoint);
            e->accept();
            return;
        }
        if (m_popupResizing) {
            const QPointF d = e->position() - m_popupPress;
            const double maxW = std::max(1.0, double(width()) - 4.0);
            const double maxH = std::max(1.0, double(height()) - 4.0);
            const double textH = m_popupLabels ? (m_feedbackColor.isEmpty() ? 16.0 : 30.0) : 0.0;
            const double minW = std::min(maxW, 80.0);
            const double minH = std::min(maxH, textH + 48.0 + (m_colorChoices.size() >= 2 ? 28.0 : 0.0));
            const QSizeF resized(std::clamp(m_popupStartSize.width() + d.x(), minW, maxW),
                                 std::clamp(m_popupStartSize.height() + d.y(), minH, maxH));
            if (m_confirm)
                m_confirmResized = resized;
            else
                m_popupCustomSize = resized;
            update();
            setCursor(Qt::SizeFDiagCursor);
            e->accept();
            return;
        }
        if (feedbackControls()) {
            const FeedbackLayout fl = feedbackLayout();
            const bool over = fl.box.contains(e->position());
            if (!m_pressed && fl.moveGrip.contains(e->position()))
                setCursor(Qt::OpenHandCursor);
            else if (!m_pressed && cursor().shape() == Qt::OpenHandCursor)
                setCursor(over ? Qt::ArrowCursor : (m_pointMode ? Qt::CrossCursor : boxCursor(e->position())));
            const QString captionBefore = feedbackCaption();
            m_feedbackHoverPos = e->position();
            if (m_feedbackHintVisible && (!over || colorSwatchAt(e->position()) >= 0)) {
                m_feedbackHintVisible = false;
                update();
            }
            if (over && feedbackCaption() != captionBefore)
                update();
            if (over != m_feedbackHovered) {
                m_feedbackHovered = over;
                if (!over)
                    m_feedbackTime.restart();
                update();
            }
        }
        if (m_pressed && !m_dragCorner && (e->position() - m_pressPos).manhattanLength() > WebcamDragThreshold)
            m_moved = true;
        if (m_pointMode) {
            m_hovering = pointInFrame(e->position(), &m_hoverPoint);
            if (m_pressed && !m_stroke.isEmpty() && !m_frame.isNull()) {
                const QPointF n = clampedFramePoint(e->position());
                if ((normalizedToWidget(m_stroke.last()) - e->position()).manhattanLength() >= 2)
                    m_stroke.append(n);
            }
            update();
            e->accept();
            return;
        }
        if (m_pressed && m_dragCorner) {
            const QRectF img = imageRect();
            const double shorter = std::min(img.width(), img.height());
            if (shorter > 0) {
                // Move outward from the box's center to grow.
                const QPointF c = m_dragStartBox.center();
                const QPointF d = e->position() - m_pressPos;
                const double sx = m_pressPos.x() >= c.x() ? 1.0 : -1.0;
                const double sy = m_pressPos.y() >= c.y() ? 1.0 : -1.0;
                setGuideScale(m_dragStartScale + (d.x() * sx + d.y() * sy) / shorter, false);
            }
            m_moved = true;
        } else if (m_pressed && m_dragMove && m_moved) {
            const QRectF img = imageRect();
            if (!img.isEmpty()) {
                const QPointF c = m_dragStartBox.center() + (e->position() - m_pressPos);
                setGuideCenter(QPointF((c.x() - img.left()) / img.width(), (c.y() - img.top()) / img.height()), false);
                setCursor(Qt::ClosedHandCursor);
            }
        } else if (!m_pressed) {
            setCursor(boxCursor(e->position()));
        }
        e->accept();
    }

    void contextMenuEvent(QContextMenuEvent *e) override
    {
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_popupDragging && e->button() == Qt::LeftButton) {
            finishPopupDrag(e->position());
            e->accept();
            return;
        }
        if (m_drawerPressed || (s_drawerPreviewClick && !m_panning)) {
            const bool pressed = m_drawerPressed;
            m_drawerPressed = false;
            if (pressed && e->button() == Qt::LeftButton && s_drawerPreviewClick)
                s_drawerPreviewClick(true);
            m_pressed = false;
            m_stroke.clear();
            e->accept();
            return;
        }
        if (m_panning && e->button() == m_panButton) {
            m_panning = false;
            setCursor(m_spaceHeld ? Qt::OpenHandCursor : (m_pointMode ? Qt::CrossCursor : boxCursor(e->position())));
            update();
            e->accept();
            return;
        }
        if (e->button() == Qt::RightButton) {
            if (undoRequested)
                undoRequested(e->position());
            e->accept();
            return;
        }
        if (e->button() == Qt::LeftButton && m_choiceClickSwallowed) {
            m_choiceClickSwallowed = false;
            e->accept();
            return;
        }
        if (e->button() == Qt::LeftButton && m_popupResizing) {
            m_popupResizing = false;
            if (!m_confirm) {
                ScannerPopupPrefs::setCustomSize(m_popupCustomSize);
                setPopupScale(m_popupScale, true);
            }
            syncFeedbackHover();
            setCursor(Qt::ArrowCursor);
            e->accept();
            return;
        }
        if (e->button() == Qt::LeftButton && m_swatchPressed) {
            m_swatchPressed = false;
            e->accept();
            return;
        }
        if (e->button() != Qt::LeftButton || !m_pressed) {
            QWidget::mouseReleaseEvent(e);
            return;
        }
        const bool wasCorner = m_dragCorner;
        const bool wasMove = m_dragMove;
        if (!wasCorner && (e->position() - m_pressPos).manhattanLength() > WebcamDragThreshold)
            m_moved = true;
        m_pressed = false;
        m_dragCorner = false;
        m_dragMove = false;
        if (wasCorner) {
            // A drag that starts on a guide corner only resizes the box; it never snaps.
            Config::inst()->setValue(u"Scanner/WebcamGuideScale"_qs, m_guideScale);
        } else if (m_pointMode) {
            QPointF normalized;
            if (m_moved && !m_stroke.isEmpty() && !m_frame.isNull() && strokeSnapRequested) {
                m_stroke.append(clampedFramePoint(e->position()));
                const QRectF img = imageRect();
                const double brush = brushWidth() * m_frame.width() / std::max(1.0, img.width());
                const QRectF area = strokeCrop(QSizeF(m_frame.size()), m_stroke, brush);
                rememberClick(area.center());
                strokeSnapRequested(area);
                m_strokeFading = true;
                m_strokeFade.start();
                m_feedbackTimer->start();
            } else if (!m_moved && pointInFrame(e->position(), &normalized) && pointSnapRequested) {
                scanAfterClick([this, normalized]() {
                    rememberClick(normalized);
                    if (pointSnapRequested && pointSnapRequested(normalized))
                        flashPoint(normalized);
                });
            }
            if (!m_strokeFading)
                m_stroke.clear();
        } else if ((wasMove || !m_moved) && !m_frame.isNull() && snapRequested) {
            if (wasMove && m_moved) {
                const QRectF img = imageRect();
                if (!img.isEmpty()) {
                    const QPointF c = m_dragStartBox.center() + (e->position() - m_pressPos);
                    setGuideCenter(QPointF((c.x() - img.left()) / img.width(), (c.y() - img.top()) / img.height()), true);
                }
            }
            QPointF normalized = guideCenter();
            if (!m_moved)
                pointInFrame(e->position(), &normalized);
            auto scan = [this, normalized]() {
                rememberClick(normalized);
                if (snapRequested)
                    snapRequested();
                clickPending = false;
            };
            if (m_moved)
                scan();
            else
                scanAfterClick(scan);
        }
        clickPending = false;
        if (m_pointMode)
            setCursor(Qt::CrossCursor);
        else
            setCursor(boxCursor(e->position()));
        update();
        e->accept();
    }

    void enterEvent(QEnterEvent *e) override
    {
        qApp->installEventFilter(this);
        QWidget::enterEvent(e);
    }

    void hideEvent(QHideEvent *e) override
    {
        if (m_popupDragging)
            finishPopupDrag(m_popupDragPress + (m_popupDragPos - m_popupDragStart));
        flushDeferredClick();
        m_spaceHeld = false;
        m_panning = false;
        if (qApp)
            qApp->removeEventFilter(this);
        QWidget::hideEvent(e);
    }

    // Space+drag panning works without stealing keyboard focus from the rest of the window.
    bool eventFilter(QObject *watched, QEvent *e) override
    {
        const auto t = e->type();
        if (watched && (watched == m_hScroll || watched == m_vScroll) && scrollBarEventFilter(watched, e))
            return true;
        if (t == QEvent::ApplicationDeactivate || t == QEvent::WindowDeactivate) {
            m_spaceHeld = false;
        } else if (t == QEvent::KeyPress || t == QEvent::KeyRelease || t == QEvent::ShortcutOverride) {
            auto *key = static_cast<QKeyEvent *>(e);
            if (key->key() == Qt::Key_Space && (m_spaceHeld || key->modifiers() == Qt::NoModifier)) {
                if (t == QEvent::KeyRelease && m_spaceHeld) {
                    if (!key->isAutoRepeat()) {
                        m_spaceHeld = false;
                        if (!m_panning)
                            setCursor(m_pointMode ? Qt::CrossCursor : boxCursor(mapFromGlobal(QCursor::pos())));
                        if (!underMouse())
                            qApp->removeEventFilter(this);
                    }
                    return true;
                }
                if (t != QEvent::KeyRelease && !m_spaceHeld && key->isAutoRepeat())
                    return false;
                QWidget *focus = QApplication::focusWidget();
                const bool typing = focus && focus != this && (qobject_cast<QLineEdit *>(focus)
                        || qobject_cast<QAbstractSpinBox *>(focus)
                        || (qobject_cast<QTextEdit *>(focus) && !qobject_cast<QTextEdit *>(focus)->isReadOnly())
                        || (qobject_cast<QComboBox *>(focus) && qobject_cast<QComboBox *>(focus)->isEditable()));
                if (t != QEvent::KeyRelease && (m_spaceHeld || (canPan() && underMouse() && isVisible()
                        && !typing && !QApplication::activeModalWidget()))) {
                    e->accept();
                    if (t == QEvent::KeyPress) {
                        m_spaceHeld = true;
                        if (!m_panning)
                            setCursor(Qt::OpenHandCursor);
                    }
                    return true;
                }
            }
        }
        return QWidget::eventFilter(watched, e);
    }

    void leaveEvent(QEvent *e) override
    {
        if (!m_spaceHeld)
            qApp->removeEventFilter(this);
        m_hovering = false;
        if (m_feedbackHovered) {
            m_feedbackHovered = false;
            m_feedbackTime.restart();
        }
        update();
        QWidget::leaveEvent(e);
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const int dy = e->angleDelta().y();
        const auto mods = e->modifiers();
        const bool shift = mods.testFlag(Qt::ShiftModifier);
        if (!m_frame.isNull() && !ScannerPopupPrefs::zoomModifier(e) && shift) {
            // Some platforms turn Shift + wheel into horizontal scrolling.
            const bool pixels = e->angleDelta().isNull();
            const QPoint d = pixels ? e->pixelDelta() : e->angleDelta();
            const int delta = d.y() != 0 ? d.y() : d.x();
            m_viewWheelAccum += delta;
            const int step = pixels ? 20 : 60;
            if (std::abs(m_viewWheelAccum) >= step) {
                const double factor = std::clamp(std::abs(m_viewWheelAccum) / (pixels ? 40.0 : 120.0), 0.25, 3.0);
                const double mult = std::pow(m_viewWheelAccum > 0 ? 1.15 : 1.0 / 1.15, factor);
                m_viewWheelAccum = 0;
                setViewZoom(m_viewZoom * mult, e->position());
                if (m_pointMode)
                    m_hovering = pointInFrame(e->position(), &m_hoverPoint);
            }
            e->accept();
            return;
        }
        flushDeferredClick();
        // Resizing continues while the left button is held during a painted stroke.
        if (m_pressed && m_pointMode && !m_frame.isNull() && !ScannerPopupPrefs::zoomModifier(e)) {
            const int delta = dy != 0 ? dy : e->pixelDelta().y();
            if (delta != 0)
                setGuideScale(m_guideScale * (delta > 0 ? 1.08 : 1.0 / 1.08), true);
            e->accept();
            return;
        }
        if (feedbackControls() && ScannerPopupPrefs::zoomModifier(e) && feedbackLayout().box.contains(e->position())) {
            const int delta = dy != 0 ? dy : (e->angleDelta().x() != 0 ? e->angleDelta().x() : e->pixelDelta().y());
            if (delta != 0) {
                m_popupZoomAccum += delta;
                if (std::abs(m_popupZoomAccum) >= 60) {
                    const QSizeF before = feedbackLayout().box.size();
                    const double oldScale = m_popupScale;
                    const double nextScale = std::clamp(m_popupScale * (m_popupZoomAccum > 0 ? 1.1 : 1.0 / 1.1), 0.75, 3.0);
                    if (!m_popupCustomSize.isEmpty()) {
                        m_popupCustomSize = before * (nextScale / oldScale);
                        const double maxW = std::max(1.0, double(width()) - 4.0);
                        const double maxH = std::max(1.0, double(height()) - 4.0);
                        m_popupCustomSize = QSizeF(std::min(m_popupCustomSize.width(), maxW),
                                                   std::min(m_popupCustomSize.height(), maxH));
                        ScannerPopupPrefs::setCustomSize(m_popupCustomSize);
                    }
                    setPopupScale(nextScale, true);
                    m_popupZoomAccum = 0;
                }
            }
            m_feedbackHovered = true;
            e->accept();
            return;
        }
        if (m_feedbackVisible && m_fixedColorPopup && feedbackLayout().box.contains(e->position())) {
            e->accept();
            return;
        }
        if (m_feedbackVisible && (QApplication::activePopupWidget()
                || (colorSwatchAt(e->position()) >= 0))
                && feedbackLayout().box.contains(e->position())) {
            e->accept();
            return;
        }
        if (m_feedbackVisible && m_colorWheelEnabled && feedbackLayout().box.contains(e->position())) {
            const int delta = dy != 0 ? dy : e->pixelDelta().y();
            if (delta != 0 && colorWheelStepped) {
                m_wheelAccum += delta;
                if (std::abs(m_wheelAccum) >= 120 || (dy == 0 && std::abs(m_wheelAccum) >= 20)) {
                    colorWheelStepped(m_wheelAccum > 0 ? -1 : +1);
                    m_wheelAccum = 0;
                }
                m_feedbackHovered = true;
                m_feedbackTime.restart();
            }
            e->accept();
            return;
        }
        // Preserve the normal angle-based step, and accept trackpad events that
        // only provide pixelDelta. High-resolution wheels send smaller angle deltas.
        const int pixels = e->pixelDelta().y();
        if (dy == 0 && pixels == 0) {
            e->ignore();
            return;
        }
        const double steps = dy != 0 ? double(dy) / 120.0 : double(pixels) / 40.0;
        setGuideScale(m_guideScale * std::pow(1.08, steps), true);
        e->accept();
    }

public:
    bool clickPending = false;

private:
    void syncViewCenter()
    {
        const QRectF img = imageRect();
        if (m_frame.isNull() || img.isEmpty())
            return;
        const QPointF c = viewArea().center();
        m_viewCenter = QPointF((c.x() - img.left()) / img.width(), (c.y() - img.top()) / img.height());
    }

    bool viewMoved() const
    {
        return m_viewZoom > 1.0
                || (canPan() && (std::abs(m_viewCenter.x() - 0.5) > 1e-3 || std::abs(m_viewCenter.y() - 0.5) > 1e-3));
    }

    void cancelDeferredClick()
    {
        m_clickTimer->stop();
        m_deferredClick = nullptr;
    }

    // While zoomed or filled, wait briefly so a double-click can reset the view without scanning.
    void scanAfterClick(std::function<void()> scan)
    {
        if (!viewMoved()) {
            scan();
            return;
        }
        m_deferredClick = std::move(scan);
        m_clickTimer->start(std::clamp(QApplication::doubleClickInterval(), 150, 300));
    }

    void rememberClick(const QPointF &normalized)
    {
        capturePoint = normalized;
        clickPending = true;
    }

    QRectF frameBoxToWidget(const QRectF &box) const
    {
        const QRectF img = imageRect();
        if (m_frame.isNull())
            return { };
        const double sx = img.width() / m_frame.width();
        const double sy = img.height() / m_frame.height();
        return QRectF(img.left() + box.x() * sx, img.top() + box.y() * sy,
                      box.width() * sx, box.height() * sy);
    }

    bool scrollNeeded(Qt::Orientation orientation) const
    {
        if (m_frame.isNull())
            return false;
        const QRectF img = imageRect(), area = viewArea();
        // Scrollbars overlay the preview, so showing them never changes the layout.
        return orientation == Qt::Horizontal ? img.width() > area.width() + 0.5
                                             : img.height() > area.height() + 0.5;
    }

    void syncScrollBars()
    {
        if (!m_hScroll || !m_vScroll)
            return;
        const bool h = scrollNeeded(Qt::Horizontal), v = scrollNeeded(Qt::Vertical);
        const QRectF img = imageRect(), area = viewArea();
        const int thickness = 14;
        auto sync = [&](QScrollBar *bar, bool visible, bool horizontal) {
            if (!visible) {
                bar->hide();
                return;
            }
            const double len = horizontal ? img.width() : img.height();
            const double span = horizontal ? area.width() : area.height();
            const double offset = horizontal ? area.left() - img.left() : area.top() - img.top();
            const QSignalBlocker block(bar);
            bar->setRange(0, std::max(0, qRound((len - span) * 10.0)));
            bar->setPageStep(std::max(1, qRound(span * 10.0)));
            bar->setSingleStep(300);
            bar->setValue(qRound(std::clamp(offset, 0.0, std::max(0.0, len - span)) * 10.0));
            const QRect geometry = horizontal
                ? QRect(1, std::max(0, height() - thickness - 1),
                        std::max(1, width() - 2 - (v ? thickness : 0)), thickness)
                : QRect(std::max(0, width() - thickness - 1), 1,
                        thickness, std::max(1, height() - 2 - (h ? thickness : 0)));
            if (bar->geometry() != geometry)
                bar->setGeometry(geometry);
            if (bar->isHidden()) {
                bar->show();
                bar->raise();
            }
        };
        sync(m_hScroll, h, true);
        sync(m_vScroll, v, false);
    }

    bool scrollBarEventFilter(QObject *watched, QEvent *e)
    {
        if ((watched == m_hScroll || watched == m_vScroll) && watched) {
            if (e->type() == QEvent::Wheel) {
                auto *we = static_cast<QWheelEvent *>(e);
                if (we->modifiers().testFlag(Qt::ShiftModifier) || we->modifiers().testFlag(Qt::ControlModifier)
                        || we->modifiers().testFlag(Qt::MetaModifier)) {
                    QWheelEvent forwarded(mapFromGlobal(we->globalPosition()), we->globalPosition(),
                                          we->pixelDelta(), we->angleDelta(), we->buttons(),
                                          we->modifiers(), we->phase(), we->inverted());
                    wheelEvent(&forwarded);
                    e->accept();
                    return true;
                }
            }
            if (e->type() == QEvent::MouseButtonDblClick)
                return true;
        }
        return QWidget::eventFilter(watched, e);
    }

    bool event(QEvent *e) override
    {
        const auto type = e->type();
        if (type == QEvent::UpdateRequest || type == QEvent::Paint || type == QEvent::Resize || type == QEvent::Show)
            syncScrollBars();
        if (e->type() == QEvent::ToolTip && feedbackControls()) {
            {
                auto *help = static_cast<QHelpEvent *>(e);
                const FeedbackLayout fl = feedbackLayout();
                QString extra;
                if (fl.close.contains(help->pos()))
                    extra = tr("Close");
                else if (fl.moveGrip.contains(help->pos()))
                    extra = tr("Drag to move the popup. Double-click to restore automatic placement.");
                else if (fl.resetPosition.contains(help->pos()))
                    extra = tr("Reset to automatic popup placement");
                else if (m_confirm && fl.countdown.contains(help->pos()))
                    extra = m_confirmDuration == 0
                        ? tr("Stays open until the next scan or until you close it. Click to choose a timed countdown.")
                        : tr("Hides after %1 s. Click to change between Stay, 1, 1.5, 2 and 3 seconds.")
                                .arg(QString::number(m_confirmDuration / 1000.0));
                if (!extra.isEmpty()) {
                    QToolTip::showText(help->globalPos(), extra, this);
                    return true;
                }
            }
            auto *help = static_cast<QHelpEvent *>(e);
            const FeedbackLayout fl = feedbackLayout();
            QString tip;
            if (fl.toggle.contains(help->pos()))
                tip = m_popupLabels ? tr("Hide the text labels") : tr("Show the text labels");
            else if (fl.grip.contains(help->pos()))
                tip = tr("Drag to resize the popup");
            if (!tip.isEmpty()) {
                QToolTip::showText(help->globalPos(), tip, this);
                return true;
            }
            if (!feedbackCaption().isEmpty()) {
                QToolTip::hideText();
                return true;
            }
            if (colorSwatchAt(help->pos()) < 0 && feedbackLayout().box.contains(help->pos())
                    && (m_colorWheelEnabled || feedbackPictureHit(help->pos()))) {
                // Draw the hint inside the popup so narrow popups cannot cut it off.
                QToolTip::hideText();
                m_feedbackHoverPos = help->pos();
                m_feedbackHintVisible = true;
                update();
                return true;
            }
        }
        if (e->type() == QEvent::ToolTip && !m_pointMode && !m_frame.isNull()) {
            auto *help = static_cast<QHelpEvent *>(e);
            if (nearCorner(help->pos())) {
                QToolTip::showText(help->globalPos(),
                    tr("Scroll the mouse wheel over the picture to resize the green box. Resizing does not scan a part.\nRight-click to undo the last scan."), this);
                return true;
            }
        }
        return QWidget::event(e);
    }

    bool nearCorner(const QPointF &pos) const
    {
        const QRectF g = guideRect();
        // Small boxes keep room in the middle for moving them.
        const double grab = std::clamp(g.width() / 4.0, 4.0, 16.0);
        for (const QPointF &c : { g.topLeft(), g.topRight(), g.bottomLeft(), g.bottomRight() }) {
            if (std::abs(pos.x() - c.x()) <= grab && std::abs(pos.y() - c.y()) <= grab)
                return true;
        }
        return false;
    }

    Qt::CursorShape boxCursor(const QPointF &pos) const
    {
        if (m_frame.isNull())
            return Qt::PointingHandCursor;
        if (nearCorner(pos))
            return Qt::SizeFDiagCursor;
        return guideRect().contains(pos) ? Qt::OpenHandCursor : Qt::PointingHandCursor;
    }

    QPointF clampedFramePoint(const QPointF &pos) const
    {
        const QRectF img = imageRect();
        return QPointF(std::clamp((pos.x() - img.left()) / std::max(1.0, img.width()), 0.0, 1.0),
                       std::clamp((pos.y() - img.top()) / std::max(1.0, img.height()), 0.0, 1.0));
    }

    double brushWidth() const
    {
        const QRectF img = imageRect();
        return std::min(img.width(), img.height()) * m_guideScale;
    }

    bool m_fill = false;
    double m_viewZoom = 1.0;
    QPointF m_viewCenter { 0.5, 0.5 };
    bool m_panning = false;
    Qt::MouseButton m_panButton = Qt::NoButton;
    QPointF m_panLast;
    bool m_spaceHeld = false;
    int m_viewWheelAccum = 0;
    bool m_lastPressOnPopup = false;
    QTimer *m_clickTimer = nullptr;
    std::function<void()> m_deferredClick;
    QVideoSink *m_sink = nullptr;
    QImage m_frame;
    mutable QVideoFrame m_pendingFrame; // newest camera frame, not converted yet
    mutable QImage m_liveFrame;
    QImage m_stillPhoto;
    bool m_stillMode = false;
    quint64 m_stillDotGen = 1;
    QVector<QPair<quint64, QPointF>> m_stillDots;
    QPointF m_guideCenter { 0.5, 0.5 };
    QRectF m_dragStartBox;
    bool m_dragMove = false;
    QVector<QPointF> m_stroke;
    bool m_strokeFading = false;
    QElapsedTimer m_strokeFade;
    bool m_colorWheelEnabled = false;
    bool m_fixedColorPopup = false;
    int m_wheelAccum = 0;
    double m_popupScale = 1.0;
    QSizeF m_popupCustomSize;
    bool m_popupLabels = true;
    bool m_popupResizing = false;
    bool m_popupDragging = false;
    bool m_popupDragMoved = false;
    bool m_popupResetPressed = false;
    QPointF m_popupDragPress;
    QPointF m_popupDragStart;
    QPointF m_popupDragPos;
    bool m_popupAnchored = false;
    QPointF m_popupAnchor;
    QPointF m_popupPress;
    QSizeF m_popupStartSize;
    double m_popupStartScale = 1.0;
    int m_popupZoomAccum = 0;
    double m_guideScale = WebcamGuideDefaultScale;
    bool m_pointMode = true;
    bool m_hovering = false;
    bool m_flashing = false;
    QPointF m_hoverPoint;
    QPointF m_flashPoint;
    double m_flashScale = WebcamGuideDefaultScale;
    QTimer *m_flashTimer = nullptr;
    bool m_pressed = false;
    bool m_moved = false;
    bool m_dragCorner = false;
    QPointF m_pressPos;
    double m_dragStartScale = WebcamGuideDefaultScale;
    QTimer *m_feedbackTimer = nullptr;
    QElapsedTimer m_feedbackTime;
    QElapsedTimer m_undoFlashTime;
    bool m_feedbackVisible = false;
    bool m_undoFlashVisible = false;
    bool m_feedbackHasItem = false;
    QToolButton *m_feedback3DButton = nullptr;
    WebcamCountdownWidget *m_countdownWidget = nullptr;
    QString m_feedbackScore;
    QPointF m_feedbackPoint;
    QPointF m_undoFlashPos;
    QString m_feedbackPart;
    QString m_feedbackColor;
    QPixmap m_feedbackImage;
    SavedItem m_feedbackItem;
    SavedColor m_feedbackCatalogColor;
    QVector<FeedbackColorChoice> m_colorChoices;
    bool m_feedbackHovered = false;
    bool m_feedbackHintVisible = false;
    QPointF m_feedbackHoverPos;
    bool m_swatchPressed = false;
    bool m_confirm = false;
    bool m_confirmColors = false;
    int m_confirmDuration = 3000;
    int m_confirmRemaining = 3000;
    QElapsedTimer m_confirmClock;
    QSizeF m_confirmResized;
    QRectF m_feedbackStrokeArea;
    QScrollBar *m_hScroll = nullptr;
    QScrollBar *m_vScroll = nullptr;

public:
    QPointF choicePositionAway(const QSizeF &size, const QPointF &normalized) const
    {
        return popupPositionAway(size, normalized,
                                 QRectF(2, 2, std::max(1, width() - 4), std::max(1, height() - 4)),
                                 feedbackStrokeArea());
    }
    QPointF choicePointOnWidget(const QPointF &normalized) const { return normalizedToWidget(normalized); }
    const QImage &displayedFrame()
    {
        // while hidden, new frames are only converted when somebody asks for them
        if (!m_stillMode && !m_phoneLive && m_pendingFrame.isValid())
            m_frame = liveFrame();
        return m_frame;
    }
    void setConfirmationCanChangePart(bool on) { m_confirmCanChangePart = on; }
    void setFeedbackStrokeArea(const QRectF &area) { m_feedbackStrokeArea = area; }
private:
    bool m_confirmCanChangePart = false;
    bool m_drawerPressed = false;
    bool m_phoneLive = false;
    QImage m_phoneFrame;
};
// Webcam card keeps enough room for every control, including wrapped button rows.
class WebcamCard : public QFrame
{
public:
    explicit WebcamCard(QWidget *parent = nullptr) : QFrame(parent) { }

    void setActive(bool active)
    {
        m_active = active;
        if (active) {
            syncMinimumSize();
            return;
        }
        // Don't impose the webcam card's size on the other scanner sources.
        setMinimumSize(0, 0);
        if (m_scroll && m_savedScroll) {
            m_scroll->setMinimumSize(m_savedScrollSize);
            m_savedScroll = false;
        }
    }

    void syncMinimumSize()
    {
        QLayout *l = layout();
        if (!l || m_syncing || !m_active)
            return;
        m_syncing = true;
        const QMargins m = l->contentsMargins();
        const int frameW = std::max(0, width() - contentsRect().width());
        const int frameH = std::max(0, height() - contentsRect().height());
        const int extraW = m.left() + m.right() + frameW;
        const int extraH = m.top() + m.bottom() + frameH;

        int cardWidth = width();
        for (QWidget *w = parentWidget(); w; w = w->parentWidget()) {
            if (auto *scroll = qobject_cast<QScrollArea *>(w)) {
                QWidget *page = scroll->widget();
                if (page && page->layout()) {
                    const QMargins pm = page->layout()->contentsMargins();
                    const int avail = scroll->viewport()->width() - pm.left() - pm.right();
                    if (avail > 0)
                        cardWidth = std::min(cardWidth, avail);
                }
                break;
            }
        }
        const int innerW = std::max(1, cardWidth - extraW);
        int minW = 0;
        int minH = extraH;
        int visible = 0;
        for (int i = 0; i < l->count(); ++i) {
            QLayoutItem *item = l->itemAt(i);
            if (!item || item->isEmpty())
                continue;
            const QSize hint = item->minimumSize();
            QSize own = hint;
            if (QWidget *w = item->widget())
                own = own.expandedTo(QSize(w->minimumWidth(), w->minimumHeight()));
            minW = std::max(minW, own.width());
            int h = own.height();
            if (item->hasHeightForWidth()) {
                const int forWidth = item->heightForWidth(innerW);
                // Wrapped labels report their preferred height; use at least that so the text fits.
                h = std::max(h, forWidth);
            }
            minH += h;
            ++visible;
        }
        if (visible > 1)
            minH += l->spacing() * (visible - 1);
        const QSize target(minW + extraW, minH);
        if (minimumSize() != target)
            setMinimumSize(target);

        // Keep the Scanner dock large enough to show the whole webcam card.
        for (QWidget *w = parentWidget(); w; w = w->parentWidget()) {
            auto *scroll = qobject_cast<QScrollArea *>(w);
            if (!scroll)
                continue;
            QWidget *page = scroll->widget();
            QWidget *stack = parentWidget();
            auto *pl = page ? qobject_cast<QBoxLayout *>(page->layout()) : nullptr;
            if (!pl || !stack)
                break;
            const QMargins pm = pl->contentsMargins();
            int pw = pm.left() + pm.right();
            int ph = pm.top() + pm.bottom();
            int maxW = 0, maxH = 0, count = 0;
            for (int i = 0; i < pl->count(); ++i) {
                QLayoutItem *item = pl->itemAt(i);
                if (!item || item->isEmpty())
                    continue;
                QSize sz = item->minimumSize();
                if (item->widget() == stack)
                    sz = target;
                pw += sz.width();
                ph += sz.height();
                maxW = std::max(maxW, sz.width());
                maxH = std::max(maxH, sz.height());
                ++count;
            }
            const int spacing = std::max(0, pl->spacing()) * std::max(0, count - 1);
            QSize need;
            if (pl->direction() == QBoxLayout::LeftToRight || pl->direction() == QBoxLayout::RightToLeft)
                need = QSize(pw + spacing, maxH + pm.top() + pm.bottom());
            else
                need = QSize(maxW + pm.left() + pm.right(), ph + spacing);
            need += QSize(2 * scroll->frameWidth(), 2 * scroll->frameWidth());
            if (!m_savedScroll) {
                m_scroll = scroll;
                m_savedScrollSize = scroll->minimumSize();
                m_savedScroll = true;
            }
            // The dock already works at 300 px wide; never require more width than that.
            need.setWidth(std::min(need.width(), 300));
            need = need.expandedTo(m_savedScrollSize);
            if (scroll->minimumSize() != need)
                scroll->setMinimumSize(need);
            break;
        }
        m_syncing = false;
    }

protected:
    bool event(QEvent *e) override
    {
        const bool result = QFrame::event(e);
        switch (e->type()) {
        case QEvent::LayoutRequest:
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::StyleChange:
        case QEvent::FontChange:
            syncMinimumSize();
            break;
        default:
            break;
        }
        return result;
    }

private:
    bool m_syncing = false;
    bool m_active = true;
    QPointer<QScrollArea> m_scroll;
    QSize m_savedScrollSize;
    bool m_savedScroll = false;
};

#endif



// Wrapping row used only by the wide Scanner layout.
class ScannerWideRowLayout : public QLayout
{
public:
    enum Kind { Header, Bottom };
    explicit ScannerWideRowLayout(Kind kind, QWidget *parent = nullptr) : QLayout(parent), m_kind(kind)
    {
        setContentsMargins(0, 0, 0, 0);
        setSpacing(6);
    }
    ~ScannerWideRowLayout() override { qDeleteAll(m_items); }

    QWidget *combo = nullptr;
    QWidget *toggle = nullptr;
    QLabel *status = nullptr;

    void addItem(QLayoutItem *item) override { m_items.append(item); }
    int count() const override { return int(m_items.count()); }
    QLayoutItem *itemAt(int i) const override { return i >= 0 && i < m_items.count() ? m_items.at(i) : nullptr; }
    QLayoutItem *takeAt(int i) override { return i >= 0 && i < m_items.count() ? m_items.takeAt(i) : nullptr; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return arrange(QRect(0, 0, w, 0), false); }
    Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
    void setGeometry(const QRect &r) override { QLayout::setGeometry(r); arrange(r, true); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize s(0, 0);
        for (auto *item : m_items) {
            if (item->isEmpty())
                continue;
            QSize m = item->minimumSize();
            if (item->widget() == toggle)
                m = m.expandedTo(toggle->sizeHint());
            s = s.expandedTo(m);
        }
        return s;
    }

private:
    static int itemWidth(QLayoutItem *item) { return item->sizeHint().width(); }

    int arrange(const QRect &rect, bool apply) const
    {
        const int left = rect.x();
        const int right = rect.x() + std::max(1, rect.width());
        const int width = right - left;
        const int gap = 6;
        const int vgap = 4;
        int x = left, y = rect.y(), row = -1;
        QVector<int> heights;
        struct Placed { QLayoutItem *item; int x; int y; int w; int h; int row; };
        QVector<Placed> placed;

        auto newRow = [&]() {
            if (row >= 0)
                y += heights[row] + vgap;
            ++row;
            heights.append(0);
            x = left;
        };
        auto place = [&](QLayoutItem *item, int w, int h = -1) {
            if (row < 0)
                newRow();
            w = std::max(1, std::min(w, width));
            if (h < 0)
                h = item->sizeHint().height();
            placed.append({ item, x, y, w, h, row });
            heights[row] = std::max(heights[row], h);
            x += w + gap;
        };

        for (int i = 0; i < m_items.count(); ++i) {
            QLayoutItem *item = m_items.at(i);
            if (!item || item->isEmpty())
                continue;
            QWidget *w = item->widget();
            if (m_kind == Header && w && w == combo) {
                QLayoutItem *start = nullptr;
                if (i + 1 < m_items.count() && m_items.at(i + 1)->widget() == toggle
                        && toggle && !m_items.at(i + 1)->isEmpty())
                    start = m_items.at(++i);
                const int sw = start ? itemWidth(start) : 0;
                const int minCombo = std::max(combo->minimumWidth(), combo->minimumSizeHint().width());
                const int needed = minCombo + (start ? gap + sw : 0);
                if (row < 0)
                    newRow();
                if (x > left && x + needed > right)
                    newRow();
                if (start && x + needed > right) {
                    place(item, std::min(width, std::max(minCombo, 220)));
                    newRow();
                    place(start, sw);
                    continue;
                }
                const int available = right - x - (start ? gap + sw : 0);
                const int comboW = std::max(1, std::min(available, 360));
                place(item, comboW);
                if (start)
                    place(start, sw);
                continue;
            }
            if (m_kind == Bottom && w && w == status) {
                const int textW = status->fontMetrics().horizontalAdvance(status->text()) + 8;
                if (row < 0)
                    newRow();
                const int available = right - x;
                if (status->text().isEmpty()) {
                    if (apply)
                        item->setGeometry(QRect(right, y, 0, 0));
                    continue;
                }
                if (available >= textW) {
                    placed.append({ item, right - textW, y, textW, status->fontMetrics().height() + 4, row });
                    heights[row] = std::max(heights[row], status->fontMetrics().height() + 4);
                    x = right;
                } else if (available >= 180) {
                    // Use the remaining space on the same row, wrapping a moderately long message.
                    const int h = status->heightForWidth(available);
                    if (h <= std::max(heights[row], status->fontMetrics().height() + 4) + 2) {
                        placed.append({ item, x, y, available, h, row });
                        heights[row] = std::max(heights[row], h);
                        x = right;
                    } else {
                        newRow();
                        place(item, width, status->heightForWidth(width));
                    }
                } else {
                    newRow();
                    place(item, width, status->heightForWidth(width));
                }
                continue;
            }
            int iw = itemWidth(item);
            if (row < 0)
                newRow();
            if (x > left && x + iw > right)
                newRow();
            if (m_kind == Header && w == toggle)
                iw = std::max(iw, toggle->minimumSizeHint().width());
            place(item, iw);
        }
        if (apply) {
            for (const auto &p : placed) {
                const int offset = std::max(0, (heights[p.row] - p.h) / 2);
                p.item->setGeometry(QRect(p.x, p.y + offset, p.w, p.h));
            }
        }
        return row < 0 ? 0 : y + heights[row] - rect.y();
    }

    Kind m_kind;
    QVector<QLayoutItem *> m_items;
};

static void scannerRemoveFromLayout(QLayout *layout, QWidget *widget)
{
    if (!layout || !widget)
        return;
    for (int i = 0; i < layout->count(); ++i) {
        if (layout->itemAt(i) && layout->itemAt(i)->widget() == widget) {
            delete layout->takeAt(i);
            return;
        }
    }
}

static void scannerMoveWidget(QWidget *widget, QLayout *from, QLayout *to, QWidget *parent)
{
    if (!widget || !to || !parent)
        return;
    const bool hidden = widget->isHidden();
    scannerRemoveFromLayout(from, widget);
    if (widget->parentWidget() != parent)
        widget->setParent(parent);
    to->addWidget(widget);
    widget->setVisible(!hidden);
}

class ScannerWideController : public QObject
{
public:
    ScannerWideController(QScrollArea *scroll, QBoxLayout *page, QWidget *controls,
                          QStackedWidget *stack, const QList<QWidget *> &tabs)
        : QObject(scroll), m_scroll(scroll), m_page(page), m_controls(controls), m_stack(stack)
    {
        setObjectName(u"ScannerWideController"_qs);
        m_tabs = tabs;
        m_header = controls;
        m_headerLayout = controls->layout();
        scroll->installEventFilter(this);
        connect(stack, &QStackedWidget::currentChanged, this, [this](int) { syncCameraVisibility(); });
    }

    void setWebcam(QFrame *card, QHBoxLayout *top, FlowLayout *bottom, QComboBox *combo,
                   QPushButton *toggle, QLabel *status, QWidget *session = nullptr)
    {
        m_card = card;
        m_bottom = bottom;
        m_combo = combo;
        m_toggle = toggle;
        m_status = status;
        m_session = session;
        m_statusRow = nullptr;
        for (int i = 0; i < card->layout()->count(); ++i) {
            QLayout *child = card->layout()->itemAt(i)->layout();
            if (child && child->indexOf(status) >= 0) {
                m_statusRow = static_cast<QHBoxLayout *>(child);
                break;
            }
        }
        scannerMoveWidget(combo, top, m_headerLayout, m_header);
        scannerMoveWidget(toggle, top, m_headerLayout, m_header);
        syncCameraVisibility();
        m_wideBottom = new ScannerWideRowLayout(ScannerWideRowLayout::Bottom);
        m_wideBottom->status = status;
        auto *cl = static_cast<QVBoxLayout *>(card->layout());
        cl->insertLayout(cl->indexOf(bottom), m_wideBottom);
        for (int i = 0; i < bottom->count(); ++i)
            if (QWidget *w = bottom->itemAt(i)->widget())
                m_bottomWidgets.append(w);
        status->installEventFilter(this);
        card->installEventFilter(this);
        m_statusAlignment = status->alignment();
    }

    void setPhotoMode(bool on)
    {
        m_photoMode = on;
        syncCameraVisibility();
    }

    void refresh()
    {
        if (m_busy || m_updating || !m_scroll || !m_page)
            return;
        QWidget *dock = nullptr;
        for (QWidget *w = m_scroll->parentWidget(); w; w = w->parentWidget()) {
            if (qobject_cast<QDockWidget *>(w)) {
                dock = w;
                break;
            }
        }
        if (dock && m_dock != dock) {
            if (m_dock)
                m_dock->removeEventFilter(this);
            m_dock = dock;
            dock->installEventFilter(this);
        }
        const QSize size = dock ? dock->size() : m_scroll->size();
        const bool wide = size.height() > 0 && size.width() > size.height() * 1.6;

        m_busy = true;
        if (wide != m_wide)
            apply(wide);
        m_page->setDirection(QBoxLayout::TopToBottom);
        m_busy = false;
        syncMinimum();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_status || (m_card && watched == m_card && event->type() == QEvent::LayoutRequest)) {
            if (m_wide && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Paint)) {
                if (m_lastStatus != m_status->text()) {
                    m_lastStatus = m_status->text();
                    if (m_wideBottom)
                        m_wideBottom->invalidate();
                    if (m_card && m_card->layout())
                        m_card->layout()->invalidate();
                }
            }
            return false;
        }
        if ((watched == m_scroll || watched == m_dock)
                && (event->type() == QEvent::Resize || event->type() == QEvent::Show
                    || event->type() == QEvent::ParentChange)) {
            if (!m_busy && !m_pending) {
                m_pending = true;
                QTimer::singleShot(0, this, [this]() {
                    m_pending = false;
                    refresh();
                });
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void syncCameraVisibility()
    {
        if (!m_stack)
            return;
        const bool webcam = m_stack->currentWidget() == m_card && m_card && !m_photoMode;
        if (m_combo)
            m_combo->setVisible(webcam);
        if (m_toggle)
            m_toggle->setVisible(webcam);
        if (m_headerLayout)
            m_headerLayout->invalidate();
    }

    void apply(bool wide)
    {
        m_wide = wide;
        auto *cardLayout = m_card ? static_cast<QVBoxLayout *>(m_card->layout()) : nullptr;
        if (wide) {
            if (m_card) {
                for (QWidget *w : std::as_const(m_bottomWidgets))
                    scannerMoveWidget(w, m_bottom, m_wideBottom, m_card);
                QLayout *statusLayout = m_statusRow ? static_cast<QLayout *>(m_statusRow) : cardLayout;
                if (m_session)
                    scannerMoveWidget(m_session, statusLayout, m_wideBottom, m_card);
                scannerRemoveFromLayout(statusLayout, m_status);
                m_wideBottom->addWidget(m_status);
                m_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                m_lastStatus = m_status->text();
            }
            if (m_page->count() > 0) {
                const int last = m_page->count() - 1;
                if (m_page->itemAt(last)->spacerItem()) {
                    m_trailingStretch = m_page->stretch(last);
                    m_page->setStretch(last, 0);
                }
            }
        } else {
            if (m_card) {
                for (QWidget *w : std::as_const(m_bottomWidgets))
                    scannerMoveWidget(w, m_wideBottom, m_bottom, m_card);
                scannerRemoveFromLayout(m_wideBottom, m_status);
                if (m_statusRow) {
                    m_statusRow->addWidget(m_status, 1);
                    if (m_session)
                        scannerMoveWidget(m_session, m_wideBottom, m_statusRow, m_card);
                } else {
                    cardLayout->addWidget(m_status);
                }
                m_status->setAlignment(m_statusAlignment);
            }
            if (m_page->count() > 0) {
                const int last = m_page->count() - 1;
                if (m_page->itemAt(last)->spacerItem())
                    m_page->setStretch(last, m_trailingStretch);
            }
        }
        m_controls->layout()->invalidate();
        m_page->invalidate();
        if (cardLayout)
            cardLayout->invalidate();
    }

    void syncMinimum()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        if (auto *card = dynamic_cast<WebcamCard *>(m_card.data()))
            card->syncMinimumSize();
#endif
    }

    QPointer<QScrollArea> m_scroll;
    QPointer<QWidget> m_dock;
    QBoxLayout *m_page = nullptr;
    QPointer<QWidget> m_controls;
    QPointer<QStackedWidget> m_stack;
    QPointer<QFrame> m_card;
    QWidget *m_header = nullptr;
    QLayout *m_headerLayout = nullptr;
    ScannerWideRowLayout *m_wideBottom = nullptr;
    FlowLayout *m_bottom = nullptr;
    QComboBox *m_combo = nullptr;
    bool m_photoMode = false;
    QPushButton *m_toggle = nullptr;
    QLabel *m_status = nullptr;
    QWidget *m_session = nullptr;
    QHBoxLayout *m_statusRow = nullptr;
    QList<QWidget *> m_tabs;
    QList<QWidget *> m_bottomWidgets;
    Qt::Alignment m_statusAlignment;
    QString m_lastStatus;
    bool m_wide = false;
    bool m_busy = false;
    bool m_updating = false;
    bool m_pending = false;
    int m_trailingStretch = 1;
};

static ScannerWideController *scannerWideController(QWidget *panel)
{
    if (!panel)
        return nullptr;
    for (QObject *child : panel->children())
        if (child->objectName() == u"ScannerWideController"_qs)
            return static_cast<ScannerWideController *>(child);
    return nullptr;
}



#if defined(BS_HAS_QT_MULTIMEDIA)
constexpr double WebcamUncertainThreshold = 0.70;

static QString webcamColorName(const BrickLink::Color *color)
{
    return color && color->id() != 0 ? detachedFromDatabase(color->name()) : QString();
}

int s_scanCardPictureComputes = 0;
bool s_scanCardPictureCacheEnabled = true;

QPixmap scanCardPicture(const QPixmap &source, const QSize &size)
{
    if (source.isNull() || size.width() <= 0 || size.height() <= 0)
        return { };
    static QHash<QString, QPixmap> cache;
    const QString key = QString::number(source.cacheKey()) + QLatin1Char(':')
            + QString::number(size.width()) + QLatin1Char('x') + QString::number(size.height());
    const auto hit = cache.constFind(key);
    if (s_scanCardPictureCacheEnabled && hit != cache.cend())
        return hit.value();
    ++s_scanCardPictureComputes;
    QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32);
    const QColor corner = image.pixelColor(0, 0);
    const bool transparent = corner.alpha() < 32;
    const QColor background = transparent || corner.alpha() < 200 ? QColor(Qt::white) : corner;

    // Remove only uniform outer catalog padding; never stretch or crop the part itself.
    auto isBackground = [&](int x, int y) {
        const QColor px = image.pixelColor(x, y);
        if (px.alpha() < 32)
            return true;
        return std::abs(px.red() - background.red()) <= 10
            && std::abs(px.green() - background.green()) <= 10
            && std::abs(px.blue() - background.blue()) <= 10;
    };
    int left = image.width(), right = -1, top = image.height(), bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (!isBackground(x, y)) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (right >= left && bottom >= top)
        image = image.copy(QRect(QPoint(left, top), QPoint(right, bottom)));

    QImage canvas(size, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(background);
    const QImage scaled = image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&canvas);
    painter.drawImage((size.width() - scaled.width()) / 2, (size.height() - scaled.height()) / 2, scaled);
    painter.end();
    const QPixmap result = QPixmap::fromImage(canvas);
    if (s_scanCardPictureCacheEnabled) {
        if (cache.size() >= 64)
            cache.clear();
        cache.insert(key, result);
    }
    return result;
}

class PopupGrip : public QWidget
{
public:
    explicit PopupGrip(QWidget *parent) : QWidget(parent)
    {
        setObjectName(u"WebcamChoiceGrip"_qs);
        setFixedSize(12, 12);
        setCursor(Qt::SizeFDiagCursor);
        setToolTip(tr("Drag to resize the popup"));
    }
    std::function<void()> began;
    std::function<void(const QPoint &)> moved;
    std::function<void()> ended;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(0x8b, 0x94, 0x9e), 1.2));
        const QPointF c(width() - 2, height() - 2);
        for (int i = 1; i <= 2; ++i)
            p.drawLine(c - QPointF(i * 4.0, 0), c - QPointF(0, i * 4.0));
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton)
            return;
        m_drag = true;
        m_start = e->globalPosition().toPoint();
        if (began)
            began();
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_drag && moved)
            moved(e->globalPosition().toPoint() - m_start);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_drag) {
            m_drag = false;
            if (ended)
                ended();
        }
        e->accept();
    }
private:
    bool m_drag = false;
    QPoint m_start;
};

class PopupMoveGrip : public QWidget
{
public:
    explicit PopupMoveGrip(QWidget *parent) : QWidget(parent)
    {
        setObjectName(u"WebcamChoiceMoveGrip"_qs);
        setFixedSize(16, 16);
        setCursor(Qt::OpenHandCursor);
        setToolTip(tr("Drag to move the popup. Double-click to restore automatic placement."));
        setAccessibleName(tr("Move popup"));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        ScannerPopupPrefs::paintMoveGrip(p, QRectF(rect()));
    }
};

class ScanCatalogNameLabel : public QLabel
{
public:
    ScanCatalogNameLabel(QWidget *parent, const QString &name, const QString &objectName, int lines = 1)
        : QLabel(parent), m_lines(lines)
    {
        setObjectName(objectName);
        setTextFormat(Qt::PlainText);
        setFocusPolicy(Qt::NoFocus);
        m_textFont = QApplication::font();
        m_textFont.setPixelSize(11);
        m_textFont.setWeight(QFont::Medium);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setContentsMargins(0, 0, 0, 0);
        setIndent(0);
        setFixedHeight(objectName == u"WebcamScanCatalogName"_qs ? 20 : 18 * lines);
        setFullName(name);
    }

    void setFullName(const QString &name)
    {
        if (property("fullCatalogName").isValid() && m_full == name)
            return;
        m_full = name;
        setProperty("fullCatalogName", name);
        setText(name);
        setAccessibleName(name);
        // Keep the tooltip plain unless the catalog name contains markup characters.
        setToolTip(name.contains(QLatin1Char('<')) || name.contains(QLatin1Char('&'))
                       ? Qt::convertFromPlainText(name) : name);
        update();
    }

    static bool darkTheme()
    {
        return QApplication::palette().color(QPalette::Window).lightness() < 128;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = darkTheme();
        const QColor background(dark ? u"#0d1117"_qs : u"#ffffff"_qs);
        // Candidate captions sit directly on the scan popup, which is dark in both themes.
        const bool caption = objectName() == u"WebcamCandidateCatalogName"_qs
                || objectName() == u"WebcamAlternativeCatalogName"_qs;
        const QColor ink((dark || caption) ? u"#f0f6fc"_qs : u"#111827"_qs);
        if (!caption) {
            p.setPen(QPen(QColor(dark ? u"#59636e"_qs : u"#6b7280"_qs), 1));
            p.setBrush(background);
            p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
        }

        const QString text = m_full.simplified();
        const int width = std::max(1, this->width() - 6);
        QStringList lines;
        QTextLayout layout(text, m_textFont);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        while (lines.size() < m_lines) {
            QTextLine line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(width);
            const int start = line.textStart();
            if (lines.size() == m_lines - 1) {
                lines.append(QFontMetrics(m_textFont).elidedText(text.mid(start), Qt::ElideRight, width));
                break;
            }
            lines.append(text.mid(start, line.textLength()).trimmed());
        }
        layout.endLayout();

        const QFontMetrics fm(m_textFont);
        const int lineHeight = fm.lineSpacing();
        int y = (height() - int(lines.size()) * lineHeight) / 2;
        p.setFont(m_textFont);
        p.setPen(ink);
        p.setClipRect(rect().adjusted(2, 1, -2, -1));
        for (const QString &line : std::as_const(lines)) {
            p.drawText(QRect(3, y, width, lineHeight), Qt::AlignHCenter | Qt::AlignVCenter, line);
            y += lineHeight;
        }
    }

    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
                || event->type() == QEvent::StyleChange)
            update();
    }

private:
    QString m_full;
    QFont m_textFont;
    int m_lines;
};

class WebcamFeedback : public QObject
{
public:
    friend class CockpitInspectorWidget;
    struct Entry {
        QPointer<DocumentModel> model;
        BrickLink::Lot *lot = nullptr;
        QByteArray itemId;
        char itemType = 0;
        uint colorId = 0;
        QString part;
        const QUndoCommand *command = nullptr;
        int commandIndex = -1;
        int beforeQty = 0;
        int afterQty = 0;
        int added = 1;
        bool newLot = false;
        bool valid = true;
        bool newDrawer = false;
        bool missing = false;
        int childCount = 0;
        quint64 session = 0;
        quint64 autoSerial = 0;
        const QUndoCommand *splitCommand = nullptr;
        BrickLink::Lot *splitOriginal = nullptr;
        bool colorChanged = false;
        bool colorAmended = false;
        QVector<const QUndoCommand *> colorCommands;
        QVector<const QUndoCommand *> moreCommands; // one per click on +1
        quint64 stillId = 0;
        QString scoreLog;
        int boxCount = 1;
        QString boxNote;
    };

    int m_nextBoxCount = 1;
    QString m_nextBoxNote;
    bool m_nextColorUncertain = false;
    bool m_recordBox = false;
    int m_pickBoxCount = 1;
    QString m_pickBoxNote;
    bool m_pickBox = false;

    struct Before {
        QPointer<DocumentModel> model;
        QHash<quintptr, int> lots;
        QSet<QString> drawers;
        const QUndoCommand *top = nullptr;
        int index = -1;
        QVector<int> tones;
    };

    struct SavedAutoCandidate {
        SavedItem item;
        double score = 0.0;
    };

    WebcamFeedback(QObject *parent, WebcamPreviewWidget *preview, QLabel *status, QFrame */*card*/)
        : QObject(parent), m_preview(preview), m_status(status)
    {
        setObjectName(u"WebcamFeedback"_qs);
        m_choiceTimer = new QTimer(this);
        m_choiceTimer->setSingleShot(true);
        m_choiceTimer->setInterval(6000);
        connect(m_choiceTimer, &QTimer::timeout, this, [this]() {
            if (m_addedPopup || ScannerPopupPrefs::confirmDuration() == 0)
                return;
            if (m_choiceResizing || m_choiceMoving || PictureWidget::hasInline3D(m_choices)
                    || (m_fullColorPopup && m_fullColorPopup->isVisible())
                    || (m_choices && m_choices->underMouse())) {
                m_choiceTimer->start();
                return;
            }
            dismissChoices();
        });
        preview->installEventFilter(this);

        preview->undoRequested = [this](const QPointF &pos) {
            dismissChoices();
            undo(pos);
        };
        preview->previewPressed = [this]() {
            if (PictureWidget::hasInline3D(m_choices))
                return;
            if (ScannerPopupPrefs::confirmDuration() != 0)
                dismissChoices();
            // In Stay mode the popup remains until the next scan result replaces it.
        };
        preview->choicePopupBlocks = [this](const QPoint &global) {
            if (m_choices && m_choices->isVisible()
                    && m_choices->rect().contains(m_choices->mapFromGlobal(global)))
                return true;
            if (m_choiceCatalogName && m_choiceCatalogName->isVisible()
                    && m_choiceCatalogName->rect().contains(m_choiceCatalogName->mapFromGlobal(global)))
                return true;
            return m_choiceGuard && m_choiceGuardRect.contains(global);
        };
        preview->colorChoicePicked = [this](int index) { applyColorChoice(index); };
        preview->confirmationChangePart = nullptr;
        auto watchScreen = [this](QScreen *screen) {
            connect(screen, &QScreen::availableGeometryChanged, this, [this]() {
                if (m_choices && ScannerPopupPrefs::hasCustomPosition() && !m_choiceMoving)
                    layoutChoices(false);
            });
        };
        for (QScreen *screen : QGuiApplication::screens())
            watchScreen(screen);
        auto refreshScreens = [this]() {
            if (m_choices && ScannerPopupPrefs::hasCustomPosition() && !m_choiceMoving)
                layoutChoices(false);
        };
        connect(qApp, &QGuiApplication::screenAdded, this, [watchScreen, refreshScreens](QScreen *screen) {
            watchScreen(screen);
            Q_UNUSED(refreshScreens);
        });
        connect(qApp, &QGuiApplication::screenAdded, this, refreshScreens);
        connect(qApp, &QGuiApplication::screenRemoved, this, refreshScreens);
        m_autoTimer = new QTimer(this);
        m_autoTimer->setInterval(50);
        connect(m_autoTimer, &QTimer::timeout, this, [this]() {
            AddPerf::count("auto_timer");
            if (!m_addedPopup || !m_choices) {
                m_autoTimer->stop();
                return;
            }
            const int delta = int(m_autoClock.restart());
            tickAddedPopup(delta);
        });
        preview->colorWheelStepped = [this](int direction) { stepColor(direction); };
    }

    ~WebcamFeedback() override
    {
        if (qApp)
            qApp->removeEventFilter(this);
        if (m_choiceCatalogName)
            delete m_choiceCatalogName;
        if (m_choices)
            delete m_choices;
        if (m_parkedChoices)
            delete m_parkedChoices;
    }

    std::function<DocumentModel *()> currentModel;
    std::function<View *()> currentView;

    void resetSession()
    {
        ++m_session;
        m_parts = 0;
        m_lots = 0;
        updateSession();
    }

    void clearTransient()
    {
        // A camera update must not close a popup while its 3D view is open.
        if (PictureWidget::hasInline3D(m_choices) || PictureWidget::inline3D(m_preview))
            return;
        dismissChoices();
        if (m_preview)
            m_preview->clearFeedback();
    }

    void databaseDrop()
    {
        PictureWidget::closeInline3D(m_choices, false);
        if (m_preview)
            PictureWidget::closeInline3D(m_preview, false);
        clearTransient();
        if (m_preview)
            m_preview->dropFeedbackDatabaseData();
    }

    void discardUndo()
    {
        m_entries.clear();
        clearTransient();
    }

    void captureBefore(DocumentModel *model)
    {
        ADD_PERF("popup");
        Before b;
        b.model = model;
        if (model) {
            for (BrickLink::Lot *lot : model->lots()) {
                if (!lot)
                    continue;
                b.lots.insert(reinterpret_cast<quintptr>(lot), lot->quantity());
                const QString d = lot->remarks().trimmed().toLower();
                if (!d.isEmpty())
                    b.drawers.insert(d);
            }
            if (auto *stack = model->undoStack()) {
                b.index = stack->index();
                if (b.index > 0)
                    b.top = stack->command(b.index - 1);
            }
        }
        for (int i = 0; i < 9; ++i)
            b.tones.append(View::feedbackToneCount(static_cast<View::FeedbackTone>(i)));
        m_before = std::move(b);
    }

    void record(DocumentModel *model, View *view, BrickLink::Lot *lot, const QPointF &point, bool showPopup,
                const QImage &photo = QImage(), const BrickLink::Color * = nullptr, quint64 stillGen = 0)
    {
        ADD_PERF("popup");
        if (!model || !lot || !lot->item() || !model->lots().contains(lot))
            return;
        watch(model);
        Entry e;
        e.model = model;
        e.lot = lot;
        e.itemId = QByteArray(lot->item()->id().constData(), lot->item()->id().size());
        e.itemType = lot->item()->itemTypeId();
        e.colorId = lot->color() ? lot->color()->id() : 0;
        e.part = QString::fromLatin1(e.itemId);
        e.afterQty = lot->quantity();
        e.session = m_session;

        const quintptr key = reinterpret_cast<quintptr>(lot);
        if (m_before.model == model) {
            const bool existed = m_before.lots.contains(key);
            e.newLot = !existed;
            e.beforeQty = existed ? m_before.lots.value(key) : 0;
            e.added = e.afterQty - e.beforeQty;
            const QString drawer = lot->remarks().trimmed().toLower();
            e.newDrawer = !drawer.isEmpty() && !m_before.drawers.contains(drawer);
        } else {
            e.newLot = view && view->lastAddMergedQuantity() == 0;
            e.added = view && view->lastAddMergedQuantity() > 0 ? view->lastAddMergedQuantity() : lot->quantity();
            e.beforeQty = std::max(0, e.afterQty - e.added);
        }
        if (e.added <= 0)
            e.added = 1;

        if (auto *stack = model->undoStack()) {
            const int idx = stack->index();
            if (idx > 0) {
                const QUndoCommand *top = stack->command(idx - 1);
                if (m_before.model == model && top != m_before.top && idx == m_before.index + 1) {
                    e.command = top;
                    e.commandIndex = idx - 1;
                    e.childCount = top->childCount();
                }
            }
        }

        if (stillGen && m_preview && m_preview->stillGeneration() == stillGen) {
            e.stillId = ++m_nextStillId;
            m_preview->addStillDot(e.stillId, point);
        }
        if (m_recordBox) {
            e.boxCount = m_nextBoxCount;
            e.boxNote = m_nextBoxNote;
        }
        m_parts += e.added;
        if (e.newLot)
            ++m_lots;
        updateSession();
        m_entries.append(e);
        while (m_entries.size() > 30)
            m_entries.removeFirst();

        if (showPopup && m_preview
                && (PictureWidget::inline3D(m_preview) || PictureWidget::hasInline3D(m_choices))) {
            // Keep the popup the user is inspecting; the new scan is still recorded.
            m_entries.last().autoSerial = ++m_nextAutoSerial;
        } else if (showPopup && m_preview) {
            m_entries.last().autoSerial = ++m_nextAutoSerial;
            m_preview->setFeedbackStrokeArea(m_recordScanArea);
            m_recordScanArea = QRectF();
            m_confirmSerial = m_entries.last().autoSerial;
            m_confirmView = view;
            m_confirmPhoto = photo;
            m_confirmPoint = point;
            if (!m_confirmationPending)
                m_confirmCandidates.clear();

            m_addedScore = -1;
            for (const auto &c : std::as_const(m_confirmCandidates)) {
                if (c.item.resolve() == lot->item()) {
                    m_addedScore = c.score;
                    break;
                }
            }
            if (m_addedScore < 0) {
                if (const auto *entry = ScanScores::find(ScanScores::state().current); entry && entry->score >= 0)
                    m_addedScore = entry->score;
            }
            m_addedAlternatives = m_confirmCandidates;
            m_addedLocked = view && view->isColorLockEnabled();
            showAddedPopup(m_confirmationPending);
        }

        // Cockpit drawer adds already play their normal tone (new lots asynchronously).
        // Fill in the same tone for the other add paths, without duplicating sounds.
        if (m_before.model == model && view) {
            auto played = [this](View::FeedbackTone t) {
                const int i = int(t);
                return i < m_before.tones.size() && View::feedbackToneCount(t) > m_before.tones.at(i);
            };
            const bool existingDrawerPath = view->isCockpitMode()
                    && (view->isDrawerModeEnabled() || !lot->remarks().isEmpty());
            // The view trims remarks for its own checks; its merge branch uses the final remarks.
            const bool special = played(View::FeedbackTone::VariantOrLowConfidence)
                    || played(View::FeedbackTone::RareColor);
            if (auto sound = DesktopScanSound::current; sound && !View::isAudioMuted()) {
                sound->fallback = static_cast<int>(e.newLot ? View::FeedbackTone::NewPart
                                                            : View::FeedbackTone::MergedPart);
                sound->emitTone = [](int value) {
                    DesktopScanSound::Deliver direct(nullptr);
                    View::playFeedbackTone(static_cast<View::FeedbackTone>(value));
                };
            } else if (!special && e.newDrawer && !played(View::FeedbackTone::NewDrawer)) {
                View::playFeedbackTone(View::FeedbackTone::NewDrawer);
            } else if (!existingDrawerPath && !special
                       && !played(View::FeedbackTone::NewPart)
                       && !played(View::FeedbackTone::MergedPart)) {
                View::playFeedbackTone(e.newLot ? View::FeedbackTone::NewPart : View::FeedbackTone::MergedPart);
            }
        }
        m_before = Before();
    }

    void recordConfident(DocumentModel *model, View *view, BrickLink::Lot *lot, const QPointF &point,
                         const QImage &photo, const BrickLink::Color *recognized, quint64 stillGen,
                         const QVector<SavedAutoCandidate> &candidates, const QRectF &scanArea)
    {
        ADD_PERF("popup");
        m_confirmationPending = true;
        m_confirmCandidates = candidates;
        m_recordScanArea = scanArea;
        record(model, view, lot, point, true, photo, recognized, stillGen);
        m_confirmationPending = false;
        m_recordScanArea = QRectF();
    }

    void setLastScanScore(const QString &log, double score)
    {
        if (m_entries.isEmpty())
            return;
        m_entries.last().scoreLog = log;
        if (!m_preview)
            return;
        // If another popup is in 3D, the new scan did not replace it.
        if (m_confirmationPending)
            return;
        const auto &last = m_entries.last();
        if (m_addedPopup && m_choices && last.autoSerial == m_confirmSerial) {
            setAddedPopupScore(score);
            return;
        }
        if (last.autoSerial && last.autoSerial == m_confirmSerial)
            m_preview->setFeedbackScore(score);
        else if (m_preview->feedbackShown() && !PictureWidget::inline3D(m_preview))
            m_preview->setFeedbackScore(score);
    }

    void setRecordScanArea(const QRectF &area) { m_recordScanArea = area; }

    // Color is "in question" when the part comes in more than one known color and the photo
    // match is not decisive: the recognizer gave no color, the photo could not be sampled,
    // the best photo color differs from the lot's color, the best photo color is a poor match
    // (deltaE > 20), or the runner-up is within 8 deltaE of the best.
    static QVector<const BrickLink::Color *> knownColorsOf(const BrickLink::Item *item)
    {
    ADD_PERF("known_colors");
        QVector<const BrickLink::Color *> known;
        if (!item)
            return known;
        for (const auto *c : item->knownColors()) {
            if (c && c->id() != 0 && !known.contains(c))
                known.append(c);
        }
        // Read the catalog once instead of decoding it twice for every sort comparison.
        if (known.size() > 1) {
            QHash<const BrickLink::Color *, int> counts;
            auto setCounts = item->appearsIn();
            for (const auto *c : std::as_const(known))
                counts.insert(c, static_cast<int>(setCounts.value(c).size()));
            std::sort(known.begin(), known.end(), [&counts](const BrickLink::Color *a, const BrickLink::Color *b) {
                const int ca = counts.value(a), cb = counts.value(b);
                if (ca != cb)
                    return ca > cb;
                return a->id() < b->id();
            });
        }
        return known;
    }

    static double photoDistance(const QColor &sample, const BrickLink::Color *c)
    {
        double d = View::labDeltaE(sample, c->color());
        // Photos of ordinary parts are rarely chrome, glitter or special finishes.
        if (c->isModulex() || c->isChrome() || c->isMetallic() || c->isGlitter() || c->isSpeckle())
            d += 15.0;
        return d;
    }

    static QVector<const BrickLink::Color *> rankedKnownColors(const BrickLink::Item *item, const QImage &photo)
    {
        ADD_PERF("color_analysis");
        auto known = knownColorsOf(item);
        const QColor sample = View::samplePhotoPatchColor(photo);
        if (sample.isValid()) {
            QHash<const BrickLink::Color *, double> distances;
            for (const auto *c : std::as_const(known))
                distances.insert(c, View::labDeltaE(sample, c->color()));
            std::stable_sort(known.begin(), known.end(), [&distances](const BrickLink::Color *a, const BrickLink::Color *b) {
                return distances.value(a) < distances.value(b);
            });
        }
        return known;
    }

    // Returns null when the color is not decisive enough to add without asking.
    static const BrickLink::Color *decisiveColor(View *view, const BrickLink::Item *item,
                                                const QImage &photo, const BrickLink::Color *recognized)
    {
        if (!item)
            return nullptr;
        const auto known = knownColorsOf(item);
        if (!item->itemType() || !item->itemType()->hasColors())
            return BrickLink::core()->color(0);
        if (known.isEmpty()) {
            if (item->knownColors().contains(BrickLink::core()->color(0)))
                return BrickLink::core()->color(0);
            return nullptr;
        }
        if (view && view->isColorLockEnabled()) {
            const auto *locked = view->lockedColor();
            return locked && known.contains(locked) ? locked : nullptr;
        }
        if (known.size() == 1)
            return known.first();

        const QColor sample = View::samplePhotoPatchColor(photo);
        const auto ranked = rankedKnownColors(item, photo);
        if (sample.isValid()) {
            const auto *best = ranked.at(0);
            const double d0 = View::labDeltaE(sample, best->color());
            const double d1 = View::labDeltaE(sample, ranked.at(1)->color());
            // A special finish must not win just because its base color looks similar.
            if (best->isModulex() || best->isChrome() || best->isMetallic() || best->isGlitter() || best->isSpeckle())
                return recognized == best ? best : nullptr;
            if (d0 <= 20.0 && d1 - d0 >= 8.0)
                return best;
            return nullptr;
        }
        return nullptr;
    }

    void offerColorChoices(const Entry &e, View *view, const QImage &photo, const BrickLink::Color *recognized)
    {
    ADD_PERF("offer_colors");
        m_colorLot = nullptr;
        m_colorModel = nullptr;
        m_colorOrder.clear();
        if (!m_preview || !e.lot || !e.lot->item())
            return;
        if (view && view->isColorLockEnabled())
            return;
        const auto *item = e.lot->item();
        if (!item->itemType() || !item->itemType()->hasColors())
            return;
        const QColor sample = View::samplePhotoPatchColor(photo);
        const auto order = rankedKnownColors(item, photo);
        if (order.size() <= 1) {
            m_preview->setFixedColorPopup(true);
            m_preview->setColorChoices({ });
            m_preview->setColorWheelEnabled(false);
            return;
        }
        for (const auto *c : std::as_const(order))
            m_colorOrder.append(SavedColor(c));
        m_colorLot = e.lot;
        m_colorModel = e.model;
        m_preview->setColorWheelEnabled(true);

        bool uncertain = !recognized || recognized->id() == 0 || !sample.isValid();
        if (!uncertain) {
            const double d0 = View::labDeltaE(sample, order.at(0)->color());
            const double d1 = View::labDeltaE(sample, order.at(1)->color());
            const bool mismatch = e.lot->color() && e.lot->color()->id() != order.at(0)->id();
            uncertain = (d1 - d0) < 8.0 || d0 > 20.0 || mismatch;
        }
        if (!uncertain && !m_confirmationPending)
            return;

        QVector<WebcamPreviewWidget::FeedbackColorChoice> choices;
        for (const auto *c : std::as_const(order)) {
            if (choices.size() >= 16)
                break;
            WebcamPreviewWidget::FeedbackColorChoice ch;
            ch.color = SavedColor(c);
            ch.name = detachedFromDatabase(c->name());
            ch.rgb = c->color();
            ch.current = e.lot->color() == c;
            choices.append(ch);
        }
        if (e.lot->color() && order.contains(e.lot->color())) {
            bool shown = false;
            for (const auto &ch : std::as_const(choices))
                shown = shown || ch.current;
            if (!shown && !choices.isEmpty()) {
                auto &ch = choices.last();
                ch.color = SavedColor(e.lot->color());
                ch.name = detachedFromDatabase(e.lot->color()->name());
                ch.rgb = e.lot->color()->color();
                ch.current = true;
            }
        }
        m_preview->setColorChoices(choices);
    }

    void stepColor(int direction)
    {
        if (!m_preview || (m_ready && !m_ready()) || m_colorOrder.size() < 2)
            return;
        if (!m_colorModel || !m_colorLot || !m_colorModel->lots().contains(m_colorLot)
                || !m_colorLot->item() || knownColorsOf(m_colorLot->item()).size() <= 1)
            return;
        if (!m_colorModel || !m_colorLot || !m_colorModel->lots().contains(m_colorLot))
            return;
        const auto *current = m_colorLot->color();
        int at = -1;
        for (int i = 0; i < m_colorOrder.size(); ++i) {
            if (m_colorOrder.at(i).resolve() == current) {
                at = i;
                break;
            }
        }
        const int n = int(m_colorOrder.size());
        const int next = at < 0 ? 0 : ((at + (direction > 0 ? 1 : -1)) % n + n) % n;
        applyColor(m_colorOrder.at(next).resolve());
    }

    void applyColorChoice(int index)
    {
        if (!m_preview || (m_ready && !m_ready()))
            return;
        applyColor(m_preview->colorChoiceAt(index));
    }

    Entry *confirmationEntry()
    {
        for (int i = int(m_entries.size()) - 1; i >= 0; --i) {
            if (m_entries[i].autoSerial == m_confirmSerial && m_confirmSerial != 0) {
                dropUndoneExtras(m_entries[i]);
                return &m_entries[i];
            }
        }
        return nullptr;
    }

    // A +1 that was undone with the keyboard no longer belongs to the scan.
    static void dropUndoneExtras(Entry &e)
    {
        const QUndoStack *stack = e.model ? e.model->undoStack() : nullptr;
        if (!stack)
            return;
        for (int i = int(e.moreCommands.size()) - 1; i >= 0; --i) {
            bool active = false;
            for (int j = stack->index() - 1; j >= 0 && !active; --j)
                active = stack->command(j) == e.moreCommands.at(i);
            if (!active) {
                e.moreCommands.removeAt(i);
                e.added = std::max(1, e.added - 1);
                e.boxCount = std::max(1, e.boxCount - 1);
                --e.afterQty;
            }
        }
    }

    // Add one more of the part shown in the popup.
    void addOneMore()
    {
        Entry *e = confirmationEntry();
        if (!m_addedPopup || !validConfirmation(e)) {
            if (m_status)
                m_status->setText(tr("That part was changed or removed; scan it again."));
            return;
        }
        DocumentModel *model = e->model;
        BrickLink::Lot updated(*e->lot);
        updated.setQuantity(e->lot->quantity() + 1);
        model->changeLot(e->lot, updated, DocumentModel::Quantity);
        e = confirmationEntry();
        QUndoStack *stack = model->undoStack();
        if (!e || !stack || stack->index() <= 0)
            return;
        e->moreCommands.append(stack->command(stack->index() - 1));
        ++e->added;
        ++e->boxCount;
        e->afterQty = e->lot->quantity();
        if (e->session == m_session)
            ++m_parts;
        updateSession();
        if (m_choiceTitle && m_choiceStaleTitle.isEmpty())
            m_choiceTitle->setText(addedTitle());
        m_autoRemaining = m_autoDuration;
        updateAddedCountdown();
        if (m_status)
            m_status->setText(tr("Added 1 more %1 (qty %2)").arg(e->part).arg(e->lot->quantity()));
        View::playFeedbackTone(View::FeedbackTone::MergedPart);
    }

    bool validConfirmation(Entry *e) const
    {
        if (!e || !liveLot(*e) || e->missing || (m_ready && !m_ready()))
            return false;
        if (currentModel && currentModel() != e->model)
            return false;
        const auto *item = e->lot->item();
        const uint colorId = e->lot->color() ? e->lot->color()->id() : 0;
        return item && item->id() == e->itemId && item->itemTypeId() == e->itemType && colorId == e->colorId;
    }

    const BrickLink::Color *colorForReplacement(const BrickLink::Item *item, const BrickLink::Color *current) const
    {
        if (!item)
            return nullptr;
        const auto known = knownColorsOf(item);
        if (known.isEmpty())
            return !item->itemType() || !item->itemType()->hasColors()
                    ? BrickLink::core()->color(0)
                    : (item->knownColors().isEmpty() ? BrickLink::core()->color(0) : item->knownColors().first());
        if (m_confirmView && m_confirmView->isColorLockEnabled() && known.contains(m_confirmView->lockedColor()))
            return m_confirmView->lockedColor();
        if (current && known.contains(current))
            return current;
        return rankedKnownColors(item, m_confirmPhoto).first();
    }

    bool correctConfirmation(const BrickLink::Item *item, const BrickLink::Color *color)
    {
        Entry *e = confirmationEntry();
        if (!item || !color || !validConfirmation(e))
            return false;
        DocumentModel *model = e->model;
        BrickLink::Lot *lot = e->lot;
        if (lot->item() == item && lot->color() == color)
            return true;

        QUndoStack *stack = model->undoStack();
        const QUndoCommand *top = stack && stack->index() > 0 ? stack->command(stack->index() - 1) : nullptr;
        BrickLink::Lot *result = lot;
        if (!e->newLot && lot->quantity() > e->added) {
            auto *split = new BrickLink::Lot(*lot);
            split->setItem(item);
            split->setColor(color);
            split->setQuantity(e->added);
            BrickLink::Lot remaining(*lot);
            remaining.setQuantity(lot->quantity() - e->added);
            model->beginMacro();
            model->changeLot(lot, remaining);
            model->insertLotsAfter(lot, BrickLink::LotList { split });
            model->endMacro(tr("Corrected the scanned part"));
            result = split;
            e = confirmationEntry();
            if (!e)
                return false;
            e->newLot = true;
            e->beforeQty = 0;
            if (e->session == m_session)
                ++m_lots;
            if (stack && stack->index() > 0)
                e->colorCommands.append(stack->command(stack->index() - 1));
            e->splitCommand = stack && stack->index() > 0 ? stack->command(stack->index() - 1) : nullptr;
            e->splitOriginal = lot;
        } else {
            BrickLink::Lot updated(*lot);
            updated.setItem(item);
            updated.setColor(color);
            bool amended = false;
            if ((e->command && top == e->command)
                    || (!e->colorCommands.isEmpty() && top == e->colorCommands.last() && top != e->splitCommand))
                amended = model->amendLastCommand({ { lot, updated } });
            if (!amended) {
                model->changeLot(lot, updated);
                e = confirmationEntry();
                if (e && stack && stack->index() > 0 && stack->command(stack->index() - 1) != e->command)
                    e->colorCommands.append(stack->command(stack->index() - 1));
            } else if (top == e->command) {
                e->colorAmended = true;
            }
        }
        e = confirmationEntry();
        if (!e || !model->lots().contains(result))
            return false;
        e->lot = result;
        if (result != lot)
            ScanScores::splitAdjusted(model, lot, e->scoreLog);
        ScanScores::corrected(e->scoreLog, model, result);
        e->itemId = QByteArray(item->id().constData(), item->id().size());
        e->itemType = item->itemTypeId();
        e->colorId = color->id();
        e->part = QString::fromLatin1(e->itemId);
        e->afterQty = result->quantity();
        e->colorChanged = true;
        updateSession();

        if (m_addedPopup && m_choices) {
            if (e->part != QString() && !m_choiceImages.isEmpty()) {
                auto &ci = m_choiceImages[0];
                const bool partChanged = ci.item.resolve() != item;
                ci.item = SavedItem(item);
                ci.color = SavedColor(color);
                ci.nameText = e->part;
                ci.colorText = webcamColorName(color);
                const QString correctedName = detachedFromDatabase(item->name());
                if (m_choiceCatalogName)
                    m_choiceCatalogName->setFullName(correctedName);
                if (ci.catalogLabel)
                    ci.catalogLabel->setFullName(correctedName);
                ci.caption = e->part + u" "_qs + detachedFromDatabase(item->name()) + u", "_qs + ci.colorText;
                if (ci.button) {
                    ci.button->setAccessibleName(ci.caption);
                    ci.button->setToolTip(ci.caption);
                    if (partChanged) {
                        PictureWidget::closeInline3D(ci.button);
                        if (auto *three = ci.button->findChild<QToolButton *>(u"WebcamChoice3D"_qs))
                            PictureWidget::bind3DToggle(three, item);
                    } else {
                        PictureWidget::recolorInline3D(ci.button, color);
                    }
                }
                const int w = ci.button ? ci.button->width() : 100;
                if (ci.nameLabel)
                    ci.nameLabel->setText(QFontMetrics(ci.nameLabel->font()).elidedText(ci.nameText, Qt::ElideRight, w - 8));
                if (ci.colorLabel)
                    ci.colorLabel->setText(QFontMetrics(ci.colorLabel->font()).elidedText(ci.colorText, Qt::ElideRight, w - 8));
                ci.source = partThumbnailPixmap(item, color, choiceThumbSize());
                if (ci.label)
                    renderChoicePicture(ci);
            }
            for (const auto &candidate : std::as_const(m_addedAlternatives)) {
                if (candidate.item.resolve() == item) {
                    setAddedPopupScore(candidate.score);
                    break;
                }
            }
            QPointer<QFrame> frame(m_choices);
            QTimer::singleShot(0, this, [this, frame]() {
                if (frame && frame == m_choices)
                    rebuildChoiceColors();
            });
            m_autoRemaining = m_autoDuration;
            updateAddedCountdown();
        }
        if (m_status)
            m_status->setText(tr("Changed to %1").arg(e->part));
        return true;
    }

    void setAddedPopupScore(double score)
    {
        if (!m_addedPopup || !m_choices || !std::isfinite(score))
            return;
        m_choiceStaleTitle.clear();
        m_addedScore = score;
        const QString text = ScanScores::percent(score);
        if (m_choiceTitle)
            m_choiceTitle->setText(addedTitle());
        m_choices->setProperty("topMatchScore", text);
        if (!m_choiceImages.isEmpty() && m_choiceImages[0].button) {
            if (auto *label = m_choiceImages[0].button->findChild<QLabel *>(u"WebcamChoiceCardScore"_qs)) {
                label->setText(text);
                label->show();
            }
        }
    }

    void showAddedPopup(bool autoAdd)
    {
        Entry *e = confirmationEntry();
        if (!e || !liveLot(*e) || !e->lot->item())
            return;
        const double score = m_addedScore;
        m_buildingAdded = true;
        m_addedAuto = autoAdd;
        showChoices({ QuickAddBar::ScanCandidate { e->lot->item(), e->lot->color(),
                                                   score >= 0 ? score : 0.0 } },
                    m_confirmPoint, {}, false, m_confirmPhoto);
        m_buildingAdded = false;
    }

    void updateAddedCountdown()
    {
        if (m_addedCountdown)
            m_addedCountdown->setTime(m_autoRemaining, m_autoDuration);
    }

    // The popup still shows an earlier scan, so say so instead of letting it look like a new result.
    void markChoicesStale(const QString &title)
    {
        if (!m_choices || !m_choiceTitle)
            return;
        m_choiceStaleTitle = title;
        m_choiceTitle->setText(title);
        m_choiceTitle->setStyleSheet(u"QLabel { color: #fbbf24; background: transparent; border: none; font-size: 11px; font-weight: 700; }"_qs);
        m_choiceTitle->setToolTip(tr("The part below is from an earlier scan. Nothing was added this time."));
        m_choices->setProperty("ScanPopupStale", true);
        for (const auto &ci : std::as_const(m_choiceImages)) {
            if (ci.label && !ci.label->graphicsEffect()) {
                auto *dim = new QGraphicsOpacityEffect(ci.label);
                dim->setOpacity(0.35);
                ci.label->setGraphicsEffect(dim);
            }
        }
        layoutChoices(false);
    }

    void scanNotRecognized()
    {
        if (m_addedPopup && ScannerPopupPrefs::confirmDuration() == 0)
            markChoicesStale(tr("No match"));
        else
            dismissChoices();
    }

    // The popup never has the keyboard focus, so it must not take keys meant for something else.
    bool keysBelongElsewhere() const
    {
        if (QApplication::activePopupWidget() || QApplication::activeModalWidget())
            return true;
        const QWidget *focus = QApplication::focusWidget();
        if (!focus || !m_choices)
            return false;
        const QWidget *host = m_choices->parentWidget();
        if (host && focus->window() != host->window() && focus->window() != m_choices)
            return true;
        // An empty search field may keep the focus while scanning; typing in progress wins.
        if (auto *edit = qobject_cast<const QLineEdit *>(focus)) {
            if (!edit->text().isEmpty())
                return true;
        } else if (focus->inherits("QTextEdit") || focus->inherits("QPlainTextEdit")
                   || focus->inherits("QAbstractSpinBox")) {
            return true;
        }
        for (const QWidget *w = focus; w; w = w->parentWidget()) {
            if (w->inherits("QAbstractItemView"))
                return w != focus; // a cell editor
        }
        return false;
    }

    void tickAddedPopup(int delta)
    {
        if (!m_addedPopup || !m_choices || !m_addedCountdown)
            return;
        if (m_autoDuration == 0)
            return;
        const QPoint local = m_choices->mapFromGlobal(QCursor::pos());
        const bool over = m_choices->underMouse() && m_choices->rect().contains(local);
        const bool paused = PictureWidget::hasInline3D(m_choices) || over || m_choiceMoving
                || m_choiceResizing || m_addedCardPressed
                || (m_fullColorPopup && m_fullColorPopup->isVisible());
        if (!paused)
            m_autoRemaining -= std::max(0, delta);
        if (m_autoRemaining <= 0) {
            dismissChoices();
            return;
        }
        updateAddedCountdown();
    }

    void applyColor(const BrickLink::Color *col)
    {
        DocumentModel *model = m_colorModel;
        BrickLink::Lot *lot = m_colorLot;
        if (!col || !model || !lot || !model->lots().contains(lot))
            return;
        if (!knownColorsOf(lot->item()).contains(col))
            return;
        if (m_addedPopup && m_choices) {
            Entry *confirmed = confirmationEntry();
            if (confirmed && confirmed->lot == lot && confirmed->model == model) {
                correctConfirmation(lot->item(), col);
                return;
            }
        }
        if (m_preview && m_preview->confirmationShown()) {
            Entry *confirmed = confirmationEntry();
            if (confirmed && confirmed->lot == lot && confirmed->model == model) {
                correctConfirmation(lot->item(), col);
                return;
            }
        }
        Entry *entry = nullptr;
        for (int i = int(m_entries.size()) - 1; i >= 0; --i) {
            if (m_entries[i].lot == lot && m_entries[i].model == model && m_entries[i].valid) {
                entry = &m_entries[i];
                break;
            }
        }
        if (!entry)
            return;
        if (lot->color() == col) {
            m_preview->updateFeedbackColor(webcamColorName(col), lot->item(), col);
            return;
        }

        if (!entry->newLot && lot->quantity() > entry->added) {
            // Change only the pieces from this scan; keep earlier merged pieces as they were.
            const int index = int(entry - m_entries.data());
            auto *split = new BrickLink::Lot(*lot);
            split->setColor(col);
            split->setQuantity(entry->added);
            BrickLink::Lot remaining(*lot);
            remaining.setQuantity(lot->quantity() - entry->added);
            model->beginMacro();
            model->changeLot(lot, remaining);
            model->insertLotsAfter(lot, BrickLink::LotList { split });
            model->endMacro(tr("Changed the color of the scanned part"));
            if (index < 0 || index >= m_entries.size())
                return;
            entry = &m_entries[index];
            QUndoStack *stack = model->undoStack();
            const QUndoCommand *command = stack && stack->index() > 0 ? stack->command(stack->index() - 1) : nullptr;
            entry->lot = split;
            ScanScores::splitAdjusted(model, lot, entry->scoreLog);
            ScanScores::corrected(entry->scoreLog, model, split);
            entry->newLot = true;
            entry->beforeQty = 0;
            entry->afterQty = split->quantity();
            entry->colorChanged = true;
            entry->colorId = col->id();
            entry->splitCommand = command;
            entry->splitOriginal = lot;
            if (command)
                entry->colorCommands.append(command);
            if (entry->session == m_session)
                ++m_lots;
            m_colorLot = split;
            updateSession();
            m_preview->updateFeedbackColor(webcamColorName(col), split->item(), col);
            return;
        }

        // Do not amend a split command with a later color change; create a separate
        // command so undoing the split still restores the original merged lot.
        BrickLink::Lot updated(*lot);
        updated.setColor(col);
        QUndoStack *stack = model->undoStack();
        const QUndoCommand *top = stack && stack->index() > 0 ? stack->command(stack->index() - 1) : nullptr;

        // Fold the color change into the scan's own undo command when that command is still
        // on top, so one right-click undo removes the add (and the color change with it).
        bool amended = false;
        const bool topIsOurs = entry->command && top == entry->command
                && (entry->colorCommands.isEmpty() || entry->colorAmended);
        if (topIsOurs && entry->colorCommands.isEmpty())
            amended = model->amendLastCommand({ { lot, updated } });
        else if (topIsOurs && entry->colorAmended)
            amended = model->amendLastCommand({ { lot, updated } });
        if (!amended && entry->colorAmended && top == entry->command) {
            // already amended once; amend again
            amended = model->amendLastCommand({ { lot, updated } });
        }
        if (!amended && !entry->colorCommands.isEmpty() && top == entry->colorCommands.last()
                && top != entry->splitCommand
                && model->amendLastCommand({ { lot, updated } }))
            amended = true;
        if (!amended) {
            model->changeLot(lot, updated);
            if (stack && stack->index() > 0 && stack->command(stack->index() - 1) != entry->command)
                entry->colorCommands.append(stack->command(stack->index() - 1));
        } else {
            entry->colorAmended = true;
        }
        entry->colorChanged = true;
        entry->colorId = col->id();
        m_preview->updateFeedbackColor(webcamColorName(col), lot->item(), col);
    }

    static bool choiceColorUncertain(const BrickLink::Item *item, const BrickLink::Color *color,
                                     const QImage &photo)
    {
        if (!item || !item->itemType() || !item->itemType()->hasColors())
            return false;
        const auto order = rankedKnownColors(item, photo);
        if (order.size() <= 1)
            return false;
        if (!color || color->id() == 0 || !order.contains(color))
            return true;
        const QColor sample = View::samplePhotoPatchColor(photo);
        if (!sample.isValid())
            return true;
        const double d0 = View::labDeltaE(sample, order.at(0)->color());
        const double d1 = View::labDeltaE(sample, order.at(1)->color());
        return (d1 - d0) < 8.0 || d0 > 20.0 || color != order.at(0);
    }

    void rebuildChoiceColors()
    {
        if (!m_choices || !m_choiceColorLayout)
            return;
        while (QLayoutItem *li = m_choiceColorLayout->takeAt(0)) {
            if (auto *w = li->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete li;
        }
        if ((m_ready && !m_ready()) || m_choiceColorIndex < 0 || m_choiceColorIndex >= m_choiceImages.size())
            return;
        const auto &ci = m_choiceImages.at(m_choiceColorIndex);
        const auto *item = ci.item.resolve();
        if (!item)
            return;
        const auto known = knownColorsOf(item);
        QVector<const BrickLink::Color *> order;
        const auto *current = ci.color.resolve();
        const bool locked = choiceColorsLocked();
        bool uncertain = choiceColorUncertain(item, current, m_choicePhoto);
        if (ci.button) {
            const QString key = QString::fromLatin1(item->id()) + QLatin1Char('/')
                    + (item->itemType() ? QString::number(int(item->itemTypeId())) : QString());
            if (ci.button->property("ScanColorItem").toString() != key) {
                ci.button->setProperty("ScanColorItem", key);
                ci.button->setProperty("ScanColorUncertain", uncertain);
            } else {
                uncertain = ci.button->property("ScanColorUncertain").toBool();
            }
        }
        if (!locked && uncertain && known.size() > 1) {
            auto add = [&](const BrickLink::Color *color) {
                if (order.size() < 6 && color && color->id() != 0 && known.contains(color)
                        && BrickLink::core()->color(color->id()) == color && !order.contains(color))
                    order.append(color);
            };
            const auto ranked = rankedKnownColors(item, m_choicePhoto);
            if (View::samplePhotoPatchColor(m_choicePhoto).isValid()) {
                for (int i = 0; i < ranked.size() && i < 3; ++i)
                    add(ranked.at(i));
            } else {
                add(current);
                for (const auto &other : std::as_const(m_choiceImages)) {
                    if (other.item.resolve() == item)
                        add(other.color.resolve());
                    if (order.size() >= 3)
                        break;
                }
            }
            for (const auto *color : known)
                add(color);
            // Keep the selected color visible without changing the order of the other swatches.
            if (current && known.contains(current) && !order.contains(current) && !order.isEmpty())
                order.last() = current;
        }
        for (const auto *color : std::as_const(order)) {
            auto *sw = new QToolButton(m_choiceColorContent);
            sw->setObjectName(u"WebcamChoiceColor_"_qs + QString::number(color->id()));
            sw->setProperty("colorId", color->id());
            sw->setProperty("itemId", QString::fromLatin1(item->id()));
            sw->setProperty("selected", color == current);
            sw->setCheckable(true);
            sw->setChecked(color == current);
            sw->setFixedSize(32, 32);
            sw->setFocusPolicy(Qt::NoFocus);
            sw->setCursor(Qt::PointingHandCursor);
            sw->setToolTip(detachedFromDatabase(color->name()));
            sw->setAccessibleName(detachedFromDatabase(color->name()));
            const bool selected = color == current;
            sw->setStyleSheet(QStringLiteral(
                "QToolButton { background: %1; border: %2; border-radius: 5px; padding: 0; }"
                "QToolButton:hover { background: %1; border: %3; border-radius: 5px; padding: 0; }")
                .arg(color->color().name(),
                     selected ? u"3px solid #ffffff"_qs : u"1px solid #8b949e"_qs,
                     selected ? u"3px solid #ffffff"_qs : u"2px solid #22c55e"_qs));
            const SavedColor saved(color);
            const int index = m_choiceColorIndex;
            connect(sw, &QToolButton::clicked, m_choices, [this, index, saved]() {
                setChoiceColor(index, saved.resolve());
                QPointer<QFrame> frame(m_choices);
                QTimer::singleShot(0, this, [this, frame]() {
                    if (frame && frame == m_choices)
                        rebuildChoiceColors();
                });
            });
            m_choiceColorLayout->addWidget(sw, 0, Qt::AlignVCenter);
        }
        if (!order.isEmpty()) {
            auto *more = new QToolButton(m_choiceColorContent);
            more->setObjectName(u"WebcamChoiceMoreColors"_qs);
            more->setText(tr("More colors…"));
            more->setToolTip(tr("Show more catalog colors for this part"));
            more->setAccessibleName(tr("More colors…"));
            more->setFocusPolicy(Qt::NoFocus);
            more->setCursor(Qt::PointingHandCursor);
            more->setStyleSheet(u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #475569; border-radius: 5px; padding: 0 5px; font-size: 11px; }"
                                u"QToolButton:hover { border-color: #22c55e; }"_qs);
            connect(more, &QToolButton::clicked, m_choices, [this, more]() { openChoiceColorPopup(more); });
            m_choiceColorLayout->addWidget(more, 0, Qt::AlignVCenter);
        }
        m_choiceColorContent->setProperty("knownColors", int(known.size()));
        if (m_choiceRowWidth > 0)
            fitChoiceColors(m_choiceRowWidth);
        const bool visible = !order.isEmpty();
        const bool changed = m_choiceColorContent->isHidden() == visible;
        m_choiceColorContent->setVisible(visible);
        if (changed && m_choices->isVisible()) {
            QPointer<QFrame> frame(m_choices);
            QTimer::singleShot(0, this, [this, frame]() {
                if (frame && frame == m_choices)
                    layoutChoices(false);
            });
        }
    }

    View *choiceView() const
    {
        if (m_addedPopup && m_confirmView)
            return m_confirmView;
        return currentView ? currentView() : m_confirmView.data();
    }

    bool choiceColorsLocked() const
    {
        View *view = choiceView();
        return (m_addedPopup && m_addedLocked) || (view && view->isColorLockEnabled());
    }

    bool fullColorPopupContains(QObject *object) const
    {
        if (!m_fullColorPopup || !object)
            return false;
        for (QObject *o = object; o; o = o->parent()) {
            if (o == m_fullColorPopup)
                return true;
        }
        if (auto *w = qobject_cast<QWidget *>(object)) {
            for (QWidget *x = w; x; x = x->parentWidget()) {
                if (x == m_fullColorPopup)
                    return true;
            }
        }
        return QApplication::activePopupWidget()
                && fullColorPopupContains(static_cast<QObject *>(nullptr), QApplication::activePopupWidget());
    }

    bool fullColorPopupContains(QObject *, QWidget *popup) const
    {
        for (QWidget *x = popup; x; x = x->parentWidget()) {
            if (x == m_fullColorPopup)
                return true;
        }
        return false;
    }

    void openChoiceColorPopup(QWidget *anchor)
    {
        if (!m_choices || (m_ready && !m_ready()) || choiceColorsLocked()
                || m_choiceColorIndex < 0 || m_choiceColorIndex >= m_choiceImages.size())
            return;
        if (m_fullColorPopup)
            m_fullColorPopup->close();
        const int index = m_choiceColorIndex;
        const auto &ci = m_choiceImages.at(index);
        const auto *item = ci.item.resolve();
        if (!item)
            return;
        const SavedItem savedItem(item);
        QPointer<QFrame> frame(m_choices);
        QPointer<WebcamFeedback> self(this);
        m_fullColorPopup = View::showScanColorPopup(
            choiceView(), anchor, item, ci.color.resolve(), m_choicePhoto,
            [self, frame, index, savedItem](const BrickLink::Color *color) {
                if (!self || !frame || frame != self->m_choices || index >= self->m_choiceImages.size())
                    return;
                if (self->m_choiceImages.at(index).item.resolve() != savedItem.resolve()
                        || self->choiceColorsLocked())
                    return;
                self->m_choiceColorIndex = index;
                self->setChoiceColor(index, color);
            });
        m_choiceTimer->start();
    }

    void setChoiceColor(int index, const BrickLink::Color *color)
    {
        if ((m_ready && !m_ready()) || index < 0 || index >= m_choiceImages.size() || !color)
            return;
        if (choiceColorsLocked())
            return;
        auto &ci = m_choiceImages[index];
        const auto *item = ci.item.resolve();
        if (!item || !knownColorsOf(item).contains(color))
            return;
        if (m_addedPopup) {
            if (m_addedLocked)
                return;
            correctConfirmation(item, color);
            return;
        }
        ci.color = SavedColor(color);
        m_choiceColorsChanged.insert(index);
        ci.colorText = webcamColorName(color);
        ci.caption = QString::fromLatin1(item->id()) + u" "_qs + detachedFromDatabase(item->name())
                + u", "_qs + ci.colorText;
        if (ci.colorLabel) {
            const int w = ci.button ? ci.button->width() : 100;
            ci.colorLabel->setText(QFontMetrics(ci.colorLabel->font()).elidedText(ci.colorText, Qt::ElideRight, w - 8));
        }
        if (ci.label) {
            ci.source = partThumbnailPixmap(item, color, choiceThumbSize());
            renderChoicePicture(ci);
        }
        if (ci.button) {
            ci.button->setAccessibleName(ci.caption);
            PictureWidget::recolorInline3D(ci.button, color);
        }
        m_choiceColorIndex = index;
        m_choiceTimer->start();
        // Rebuild after the clicked swatch has finished delivering its signal.
        QPointer<QFrame> frame(m_choices);
        QTimer::singleShot(0, this, [this, frame]() {
            if (frame && frame == m_choices)
                rebuildChoiceColors();
        });
    }

    bool cycleChoiceColor(int index, QWheelEvent *wheel)
    {
        if ((m_ready && !m_ready()) || index < 0 || index >= m_choiceImages.size())
            return false;
        if (choiceColorsLocked()) {
            wheel->accept();
            return true;
        }
        const auto &ci = m_choiceImages.at(index);
        const auto *item = ci.item.resolve();
        const auto order = rankedKnownColors(item, m_choicePhoto);
        if (order.isEmpty())
            return false;
        const int angle = wheel->angleDelta().y();
        const int pixels = wheel->pixelDelta().y();
        const int delta = angle != 0 ? angle : pixels;
        wheel->accept();
        if (delta == 0)
            return true;
        m_choiceColorWheelAccum += delta;
        const int threshold = angle != 0 ? 120 : 20;
        if (std::abs(m_choiceColorWheelAccum) >= threshold) {
            const int direction = m_choiceColorWheelAccum > 0 ? -1 : 1;
            m_choiceColorWheelAccum = 0;
            const int n = int(order.size());
            const int at = int(order.indexOf(ci.color.resolve()));
            const int next = at < 0 ? 0 : ((at + direction) % n + n) % n;
            m_choiceColorShown.insert(index);
            setChoiceColor(index, order.at(next));
        }
        return true;
    }

    int popupBoxCount()
    {
        if (m_addedPopup || m_buildingAdded) {
            if (Entry *e = confirmationEntry())
                return e->boxCount;
            return 1;
        }
        return m_pickBox ? m_pickBoxCount : 1;
    }

    QString popupBoxNote()
    {
        if (m_addedPopup || m_buildingAdded) {
            if (Entry *e = confirmationEntry())
                return e->boxNote;
            return { };
        }
        return m_pickBox ? m_pickBoxNote : QString();
    }

    QString addedTitle()
    {
        QString text = m_addedAuto ? tr("Added") : tr("Selected");
        const int count = popupBoxCount();
        if (count > 1)
            text += tr(" ×%1").arg(count);
        if (!popupBoxNote().isEmpty())
            text += u" — "_qs + tr("Not sure, check it");
        // After +1 only the count is shown, so the popup (and the button) stays where it is.
        // The score is still on the picture.
        const Entry *e = confirmationEntry();
        if (m_addedScore >= 0 && !(e && !e->moreCommands.isEmpty()))
            text += u" · "_qs + ScanScores::percent(m_addedScore);
        return text;
    }

    void showChoices(const QVector<QuickAddBar::ScanCandidate> &candidates, const QPointF &point,
                     std::function<void(int)> choose, bool = false, const QImage &photo = QImage())
    {
        ADD_PERF("popup");
        parkChoices();
        if (!m_preview) {
            dropParkedChoices();
            return;
        }
        m_preview->clearFeedback();
        QVector<QuickAddBar::ScanCandidate> real;
        for (const auto &c : candidates) {
            if (!c.item)
                continue;
            bool dup = false;
            for (const auto &r : std::as_const(real)) {
                if (r.item == c.item && r.color == c.color) {
                    dup = true;
                    break;
                }
            }
            if (!dup)
                real.append(c);
            if (real.size() >= 16)
                break;
        }
        if (real.isEmpty()) {
            dropParkedChoices();
            return;
        }
        QWidget *host = m_preview->window();
        m_choicePhoto = photo;
        m_choiceColorIndex = 0;
        m_addedPopup = m_buildingAdded;
        m_choiceColorsReserved = false;
        for (const auto &c : std::as_const(real)) {
            if (c.item && c.item->itemType() && c.item->itemType()->hasColors()
                    && !knownColorsOf(c.item).isEmpty() && !(m_addedPopup && m_addedLocked))
                m_choiceColorsReserved = true;
        }
        m_choiceScale = ScannerPopupPrefs::scale();
        m_choiceLabels = ScannerPopupPrefs::labels();
        QFrame *frame = nullptr;
        if (m_parkedChoices && m_parkedChoices->parentWidget() == host) {
            frame = m_parkedChoices;
            m_parkedChoices = nullptr;
            ++m_parkedGeneration;
            PictureWidget::closeInline3D(frame, false);
            delete frame->layout();
            const auto children = frame->children();
            for (QObject *child : children) {
                // Old controls may still be delivering the event that started this replacement.
                if (auto *widget = qobject_cast<QWidget *>(child)) {
                    widget->hide();
                    widget->setParent(host);
                    widget->hide();
                } else {
                    child->setParent(nullptr);
                }
                child->setObjectName(QString());
                QObject::disconnect(child, nullptr, nullptr, nullptr);
                child->deleteLater();
            }
            if (!frame->isWindow())
                frame->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
            frame->setEnabled(true);
            frame->setCursor(Qt::ArrowCursor);
            frame->unsetCursor();
        } else {
            dropParkedChoices();
            frame = new QFrame(host, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        }
        m_choices = frame;
        m_choiceAnchorValid = false;
        m_choiceSuspended = false;
        m_choiceRestorePopup = false;
        m_choiceRestoreCaption = false;
        frame->setAttribute(Qt::WA_ShowWithoutActivating);
        frame->setObjectName(u"WebcamCandidateChoices"_qs);
        frame->setProperty("ScanPopup", true);
        frame->setProperty("ScanPopupStale", false);
        m_choiceStaleTitle.clear();
        frame->setProperty("ScanPopupMode", m_addedPopup ? (m_addedAuto ? u"auto"_qs : u"selected"_qs)
                                                         : u"pick"_qs);
        frame->setMinimumWidth(190);
        frame->setStyleSheet(u"QFrame#WebcamCandidateChoices { background: #0d1117; border: 1px solid #f59e0b; border-radius: 7px; }"
                             "QFrame#WebcamCandidateChoices QToolButton { color: #e6edf3; background: #161b22; border: 1px solid #30363d; border-radius: 5px; padding: 2px; }"
                             "QFrame#WebcamCandidateChoices QToolButton:hover { border-color: #22c55e; background: #21262d; }"
                             "QFrame#WebcamCandidateChoices QLabel { color: #e6edf3; background: transparent; border: none; font-size: 11px; }"_qs);
        auto *outer = new QVBoxLayout(frame);
        outer->setContentsMargins(3, 2, 3, 7);
        outer->setSpacing(2);
        const int realCount = int(real.size());
        m_choiceCustomSize = ScannerPopupPrefs::customSize(true);
        const QString titleText = realCount <= 1
                ? tr("Not sure — choose this part (1)")
                : tr("Not sure — choose a part (1–%1)").arg(realCount);
        double topScore = 0.0;
        for (const auto &c : std::as_const(real)) {
            if (std::isfinite(c.score))
                topScore = std::max(topScore, c.score);
        }
        const QString shownTitle = m_addedPopup
                ? addedTitle()
                : titleText + u" · "_qs + ScanScores::percent(topScore);
        auto *title = new QLabel(shownTitle, frame);        title->setObjectName(u"WebcamChoiceScore"_qs);
        frame->setProperty("topMatchScore", ScanScores::percent(topScore));
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *header = new QHBoxLayout();
        header->setContentsMargins(0, 0, 0, 0);
        header->setSpacing(4);
        m_choicePoint = point;
        m_choiceMoving = false;
        m_choiceMoveChanged = false;
        m_choiceIgnoreRelease = false;
        header->addWidget(new PopupMoveGrip(frame), 0);
        header->addWidget(title, 1);
        m_choiceTitle = title;
        auto *resetPosition = new QPushButton(tr("Auto"), frame);
        resetPosition->setObjectName(u"WebcamChoiceResetPosition"_qs);
        resetPosition->setFixedSize(32, 16);
        resetPosition->setFocusPolicy(Qt::NoFocus);
        resetPosition->setCursor(Qt::PointingHandCursor);
        resetPosition->setAutoDefault(false);
        resetPosition->setStyleSheet(u"QPushButton { color: #e6edf3; background: #21262d; border: none; border-radius: 3px; padding: 0; font-size: 9px; font-weight: 700; }"_qs);
        resetPosition->setToolTip(tr("Reset to automatic popup placement"));
        resetPosition->setAccessibleName(resetPosition->toolTip());
        // Keep its space, so the popup does not change size (and shift) after being dragged.
        QSizePolicy resetPolicy = resetPosition->sizePolicy();
        resetPolicy.setRetainSizeWhenHidden(true);
        resetPosition->setSizePolicy(resetPolicy);
        resetPosition->setVisible(ScannerPopupPrefs::hasCustomPosition());
        connect(resetPosition, &QPushButton::clicked, this, [this]() { resetChoicePosition(); });
        header->addWidget(resetPosition, 0);
        m_choiceResetPosition = resetPosition;
        if (m_addedPopup && m_addedAuto) {
            auto *countdown = new WebcamCountdownWidget(frame);
            countdown->setFixedSize(25, 25);
            m_addedCountdown = countdown;
            m_autoDuration = ScannerPopupPrefs::confirmDuration();
            m_autoRemaining = m_autoDuration;
            countdown->setTime(m_autoRemaining, m_autoDuration);
            countdown->clicked = [this]() {
                m_autoDuration = ScannerPopupPrefs::nextConfirmDuration(m_autoDuration);
                Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, m_autoDuration);
                m_autoRemaining = m_autoDuration;
                m_autoClock.start();
                updateAddedCountdown();
            };
            header->addWidget(countdown, 0);
        }
        auto *toggle = new QPushButton(u"T"_qs, frame);
        toggle->setObjectName(u"WebcamChoiceTextToggle"_qs);
        toggle->setCheckable(true);
        toggle->setChecked(m_choiceLabels);
        toggle->setFixedSize(16, 16);
        toggle->setFocusPolicy(Qt::NoFocus);
        toggle->setCursor(Qt::PointingHandCursor);
        toggle->setAutoDefault(false);
        toggle->setStyleSheet(u"QPushButton { color: #6e7681; background: #21262d; border: none; border-radius: 3px; padding: 0; font-size: 9px; font-weight: 700; }"
                              u"QPushButton:checked { color: #e6edf3; }"_qs);
        toggle->setToolTip(tr("Hide or show the text labels"));
        toggle->setAccessibleName(toggle->toolTip());
        connect(toggle, &QPushButton::toggled, this, [this](bool on) {
            m_choiceLabels = on;
            ScannerPopupPrefs::setLabels(on);
            layoutChoices();
            m_choiceTimer->start();
        });
        header->addWidget(toggle, 0);
        auto *close = new QPushButton(QStringLiteral("×"), frame);
        close->setObjectName(u"WebcamChoiceClose"_qs);
        close->setFixedSize(16, 16);
        close->setFocusPolicy(Qt::NoFocus);
        close->setCursor(Qt::PointingHandCursor);
        close->setAutoDefault(false);
        close->setStyleSheet(u"QPushButton { color: #e6edf3; background: #21262d; border: none; border-radius: 3px; padding: 0; font-size: 12px; font-weight: 700; }"_qs);
        close->setToolTip(tr("Close"));
        close->setAccessibleName(tr("Close"));
        connect(close, &QPushButton::clicked, this, [this]() { dismissChoices(); });
        header->addWidget(close, 0);
        outer->addLayout(header);
        auto *row = new QGridLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        outer->addLayout(row);
        {
            const QString boxNote = popupBoxNote();
            const int boxCount = popupBoxCount();
            frame->setProperty("BoxScanCount", boxCount);
            frame->setProperty("BoxScanNote", boxNote);
            if (!boxNote.isEmpty() || boxCount > 1) {
                auto *note = new QLabel(boxNote.isEmpty() ? tr("Added ×%1").arg(boxCount)
                                                         : boxNote, frame);
                if (!m_addedPopup && !boxNote.isEmpty()) {
                    QString choice = boxNote;
                    choice.replace(tr(", added 1 because "), tr(", choose 1 because "));
                    note->setText(choice);
                }
                note->setObjectName(u"WebcamBoxScanNote"_qs);
                note->setTextFormat(Qt::PlainText);
                note->setAttribute(Qt::WA_TransparentForMouseEvents);
                note->setStyleSheet(boxNote.isEmpty()
                    ? u"QLabel { color: #e6edf3; background: transparent; border: none; font-size: 11px; font-weight: 600; }"_qs
                    : u"QLabel { color: #fbbf24; background: transparent; border: none; font-size: 11px; }"_qs);
                outer->addWidget(note);
            }
        }

        m_choose = std::move(choose);
        m_choiceCount = realCount;
        m_choiceImages.clear();
        for (int i = 0; i < m_choiceCount; ++i) {
            const auto &c = real.at(i);
            auto *button = new QToolButton(frame);
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::NoFocus);
            button->setFixedSize(100, 82);
            button->setObjectName(u"WebcamChoiceCard"_qs);
            button->setStyleSheet(u"QFrame#WebcamCandidateChoices QToolButton#WebcamChoiceCard { color: #e6edf3; background: #161b22; border: 1px solid #30363d; border-radius: 4px; padding: 0; margin: 0; }"
                                  u"QFrame#WebcamCandidateChoices QToolButton#WebcamChoiceCard:hover { border-color: #22c55e; background: #21262d; }"_qs);
            auto *bl = new QVBoxLayout(button);
            bl->setContentsMargins(0, 0, 0, 0);
            bl->setSpacing(0);
            auto *image = new QLabel(button);
            image->setObjectName(u"WebcamChoicePicture"_qs);
            image->setContentsMargins(0, 0, 0, 0);
            image->setIndent(0);
            image->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            image->setAlignment(Qt::AlignCenter);
            image->setFixedHeight(44);
            const QString part = QString::fromLatin1(c.item->id());
            const QString color = webcamColorName(c.color);
            auto *name = new QLabel(QString::number(i + 1) + u". "_qs + part, button);
            name->setAlignment(Qt::AlignCenter);
            name->setText(QFontMetrics(name->font()).elidedText(name->text(), Qt::ElideRight, 92));
            auto *col = new QLabel(QFontMetrics(name->font()).elidedText(color, Qt::ElideRight, 92), button);
            col->setAlignment(Qt::AlignCenter);
            for (QLabel *l : { image, name, col }) {
                l->setAttribute(Qt::WA_TransparentForMouseEvents);
                bl->addWidget(l);
            }
            const QString partName = detachedFromDatabase(c.item->name());
            ScanCatalogNameLabel *candidateName = nullptr;
            if (realCount > 1) {
                candidateName = new ScanCatalogNameLabel(button, partName, u"WebcamCandidateCatalogName"_qs);
                candidateName->setAttribute(Qt::WA_TransparentForMouseEvents);
                bl->addWidget(candidateName);
            }
            const QString captionText = part + (partName.isEmpty() ? QString() : u" "_qs + partName)
                    + (color.isEmpty() ? QString() : u", "_qs + color);
            button->setAccessibleName(captionText);
            button->setAttribute(Qt::WA_Hover, true);
            button->setMouseTracking(true);
            ChoiceImage ci { image, SavedItem(c.item), SavedColor(c.color) };
            ci.button = button;
            ci.nameLabel = name;
            ci.colorLabel = col;
            ci.catalogLabel = candidateName;
            ci.nameText = m_addedPopup ? part : QString::number(i + 1) + u". "_qs + part;
            name->setText(name->fontMetrics().elidedText(ci.nameText, Qt::ElideRight, 92));
            button->setToolTip(captionText);
            ci.colorText = color;
            ci.caption = captionText;
            m_choiceImages.append(ci);
            row->addWidget(button, 0, i);
            connect(button, &QToolButton::clicked, this, [this, i]() {
                if (!m_addedPopup)
                    pick(i);
            });
            if (m_addedPopup) {
                button->setCursor(Qt::OpenHandCursor);
                new EventFilter(button, { QEvent::MouseButtonPress, QEvent::MouseMove,
                                           QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick },
                                [this, button](QObject *, QEvent *event) {
                    auto *me = static_cast<QMouseEvent *>(event);
                    if (!m_choices)
                        return EventFilter::ContinueEventProcessing;
                    switch (event->type()) {
                    case QEvent::MouseButtonPress:
                    case QEvent::MouseButtonDblClick:
                        if (me->button() == Qt::LeftButton) {
                            m_addedCardPressed = true;
                            m_choiceMoveChanged = false;
                            m_choiceMovePress = me->globalPosition().toPoint();
                            m_choiceMoveStart = choiceLocalPos();
                        }
                        break;
                    case QEvent::MouseMove:
                        if (m_addedCardPressed && me->buttons().testFlag(Qt::LeftButton))
                            updateChoiceMove(me->globalPosition().toPoint());
                        break;
                    case QEvent::MouseButtonRelease:
                        if (m_addedCardPressed && me->button() == Qt::LeftButton) {
                            m_addedCardPressed = false;
                            if (m_choiceMoveChanged)
                                finishChoiceMove(me->globalPosition().toPoint());
                        }
                        break;
                    default:
                        break;
                    }
                    button->setDown(false);
                    event->accept();
                    return EventFilter::StopEventProcessing;
                });
            }
            QPointer<QToolButton> plus;
            if (m_addedPopup) {
                plus = new QToolButton(button);
                plus->setObjectName(u"WebcamChoiceAddOne"_qs);
                plus->setText(u"+1"_qs);
                plus->setAccessibleName(tr("Add one more"));
                plus->setToolTip(tr("Add one more of this part"));
                plus->setFocusPolicy(Qt::NoFocus);
                plus->setCursor(Qt::PointingHandCursor);
                plus->setFixedSize(28, 20);
                plus->setStyleSheet(u"QToolButton { color: #ffffff; background: #15803d; border: 1px solid #22c55e; border-radius: 4px; padding: 0; font-size: 12px; font-weight: 700; }"
                                    u"QToolButton:hover { background: #16a34a; }"
                                    u"QToolButton:pressed { background: #166534; }"_qs);
                connect(plus, &QToolButton::clicked, this, [this]() { addOneMore(); });
            }
            auto placePlus = [plus, button, image]() {
                if (!plus)
                    return;
                plus->move(button->width() - plus->width() - 2,
                           std::max(20, image->y() + image->height() - plus->height() - 2));
                plus->raise();
            };
            placePlus();
            auto *three = new QToolButton(button);
            three->setObjectName(u"WebcamChoice3D"_qs);
            three->setText(u"3D"_qs);
            three->setAccessibleName(tr("Switch between 2D and 3D"));
            three->setToolTip(tr("Click to switch between 2D and 3D. Drag the model to rotate it."));
            three->setFocusPolicy(Qt::NoFocus);
            three->setCursor(Qt::PointingHandCursor);
            three->setFixedSize(22, 16);
            three->setStyleSheet(u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #475569; border-radius: 3px; padding: 0; font-size: 9px; }"_qs);
            three->move(button->width() - three->width() - 2, 2);
            PictureWidget::bind3DToggle(three, c.item);
            auto *scoreLabel = new QLabel(ScanScores::percent(c.score), button);
            scoreLabel->setObjectName(u"WebcamChoiceCardScore"_qs);
            scoreLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
            scoreLabel->setAlignment(Qt::AlignCenter);
            scoreLabel->setStyleSheet(u"QLabel { color: #e6edf3; background: #21262d; border: none; border-radius: 3px; padding: 0; font-size: 10px; font-weight: 700; }"_qs);
            scoreLabel->ensurePolished();
            scoreLabel->setGeometry(2, 2, std::max(36, scoreLabel->fontMetrics().horizontalAdvance(scoreLabel->text()) + 8), 16);
            if (m_addedPopup && m_addedScore < 0)
                scoreLabel->hide();
            scoreLabel->raise();
            button->setProperty("ScanPictureColorWheel", true);
            new EventFilter(button, { QEvent::Wheel, QEvent::Enter, QEvent::HoverEnter },
                            [this, i, button](QObject *, QEvent *e) {
                if (i < 0 || i >= m_choiceImages.size() || m_choiceImages.at(i).button != button)
                    return EventFilter::ContinueEventProcessing;
                if (e->type() == QEvent::Wheel) {
                    if (cycleChoiceColor(i, static_cast<QWheelEvent *>(e)))
                        return EventFilter::StopEventProcessing;
                    return EventFilter::ContinueEventProcessing;
                }
                // Keep the row tied to a card while that card is showing 3D.
                if (m_choiceColorIndex != i
                    && !(m_choiceColorIndex >= 0 && m_choiceColorIndex < m_choiceImages.size()
                         && PictureWidget::inline3D(m_choiceImages.at(m_choiceColorIndex).button))) {
                    m_choiceColorIndex = i;
                    rebuildChoiceColors();
                }
                return EventFilter::ContinueEventProcessing;
            });
            const SavedItem savedItem(c.item);
            connect(three, &QToolButton::clicked, button, [this, button, three, savedItem, i]() {
                if (PictureWidget::inline3D(button)) {
                    PictureWidget::closeInline3D(button);
                    return;
                }
                const auto *it = savedItem.resolve();
                if (!it || !PictureWidget::has3DModel(it))
                    return;
                const auto *color = i < m_choiceImages.size() ? m_choiceImages.at(i).color.resolve() : nullptr;
                QPointer<QToolButton> guard(three);
                QPointer<WebcamFeedback> self(this);
                PictureWidget::showInline3D(button, button->rect().adjusted(1, 1, -1, -1),
                    it, color, [guard, self]() {
                        if (guard)
                            guard->setText(u"3D"_qs);
                        if (self && self->m_choices && !PictureWidget::hasInline3D(self->m_choices))
                            self->m_choiceTimer->start();
                    });
                if (PictureWidget::inline3D(button)) {
                    three->setText(u"2D"_qs);
                    PictureWidget::setInline3DColorWheel(button, [this, self, i](QWheelEvent *wheel) {
                        return self && cycleChoiceColor(i, wheel);
                    });
                    if (m_choiceColorIndex != i) {
                        m_choiceColorIndex = i;
                        rebuildChoiceColors();
                    }
                }
                three->raise();
            });
            new EventFilter(button, { QEvent::Resize }, [button, three, placePlus](QObject *, QEvent *) {
                three->move(button->width() - three->width() - 2, 2);
                if (auto *overlay = PictureWidget::inline3D(button))
                    overlay->setGeometry(button->rect().adjusted(1, 1, -1, -1));
                three->raise();
                placePlus();
                return EventFilter::ContinueEventProcessing;
            });
        }
        m_choiceRowWidth = 0;
        m_choiceColorContent = new QWidget(frame);
        m_choiceColorContent->setObjectName(u"WebcamChoiceColors"_qs);
        m_choiceColorContent->setProperty("BrickStoreScrollOnly", true);
        ScrollOnlyWheelGuard::install();
        m_choiceColorLayout = new QHBoxLayout(m_choiceColorContent);
        m_choiceColorLayout->setContentsMargins(0, 0, 0, 0);
        m_choiceColorLayout->setSpacing(4);
        m_choiceColorLayout->setAlignment(Qt::AlignHCenter);
        m_choiceColorContent->setFixedHeight(32);
        outer->addWidget(m_choiceColorContent);
        if (m_addedPopup && m_nextColorUncertain && !m_choiceImages.isEmpty() && m_choiceImages.first().button) {
            auto *button = m_choiceImages.first().button.data();
            const auto *item = m_choiceImages.first().item.resolve();
            if (item) {
                const QString key = QString::fromLatin1(item->id()) + QLatin1Char('/')
                        + (item->itemType() ? QString::number(int(item->itemTypeId())) : QString());
                button->setProperty("ScanColorItem", key);
                button->setProperty("ScanColorUncertain", true);
            }
        }
        rebuildChoiceColors();

        if (m_addedPopup && !m_choiceImages.isEmpty()) {
            QVBoxLayout *alternatives = nullptr;
            int count = 0;
            const auto *currentItem = m_choiceImages.first().item.resolve();
            for (const auto &candidate : std::as_const(m_addedAlternatives)) {
                const auto *item = candidate.item.resolve();
                if (!item || item == currentItem)
                    continue;
                if (!alternatives) {
                    alternatives = new QVBoxLayout();
                    alternatives->setContentsMargins(0, 0, 0, 0);
                    alternatives->setSpacing(3);
                    outer->addLayout(alternatives);
                }
                auto *alt = new QToolButton(frame);
                alt->setObjectName(u"WebcamAddedAlternative"_qs);
                alt->setFocusPolicy(Qt::NoFocus);
                alt->setCursor(Qt::PointingHandCursor);
                alt->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
                const QString id = QString::fromLatin1(item->id());
                const QString alternativeName = detachedFromDatabase(item->name());
                auto *altId = new QLabel(id, alt);
                altId->setTextFormat(Qt::PlainText);
                altId->setAttribute(Qt::WA_TransparentForMouseEvents);
                auto *altName = new ScanCatalogNameLabel(alt, alternativeName, u"WebcamAlternativeCatalogName"_qs, 1);
                altName->setAttribute(Qt::WA_TransparentForMouseEvents);
                auto *altLayout = new QHBoxLayout(alt);
                altLayout->setContentsMargins(4, 1, 3, 1);
                altLayout->setSpacing(4);
                altLayout->addWidget(altId);
                altLayout->addWidget(altName, 1);
                alt->setFixedHeight(altName->height() + 4);
                const QString alternativeTip = tr("Change this scan to %1 (%2)").arg(id, ScanScores::percent(candidate.score))
                        + QLatin1Char('\n') + alternativeName;
                alt->setToolTip(alternativeName.contains(QLatin1Char('<')) || alternativeName.contains(QLatin1Char('&'))
                                    ? Qt::convertFromPlainText(alternativeTip) : alternativeTip);
                alt->setAccessibleName(id + QLatin1Char(' ') + alternativeName);
                alternatives->addWidget(alt, 1);
                const SavedItem savedItem(item);
                const quint64 serial = m_confirmSerial;
                connect(alt, &QToolButton::clicked, frame, [this, savedItem, serial]() {
                    Entry *e = confirmationEntry();
                    const auto *next = savedItem.resolve();
                    if (serial != m_confirmSerial || !next || !validConfirmation(e))
                        return;
                    correctConfirmation(next, colorForReplacement(next, e->lot->color()));
                });
                if (++count >= 2)
                    break;
            }
        }

        refreshChoiceImages();
        if (BrickLink::core() && BrickLink::core()->pictureCache()) {
            m_pictureConnection = connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                                          this, [this](const BrickLink::PictureRef &) { refreshChoiceImages(); });
        }

        auto *grip = new PopupGrip(frame);
        m_choiceGrip = grip;
        grip->began = [this]() {
            m_choiceResizing = true;
            m_choiceStartScale = m_choiceScale;
            m_choiceStartSize = m_choices ? m_choices->size() : QSize(1, 1);
            m_choiceTimer->stop();
        };
        grip->moved = [this](const QPoint &d) {
            if (m_choices && m_choiceImages.size() > 3) {
                QWidget *host = m_choices->parentWidget();
                const int maxW = std::max(1, host->width());
                const int maxH = std::max(1, host->height());
                m_choiceCustomSize = QSizeF(
                    std::clamp(m_choiceStartSize.width() + d.x(), std::min(120, maxW), maxW),
                    std::clamp(m_choiceStartSize.height() + d.y(), std::min(80, maxH), maxH));
                layoutChoices(false);
                return;
            }
            const double grow = std::max(0.2, 1.0 + (d.x() / double(std::max(1, m_choiceStartSize.width()))
                                                     + d.y() / double(std::max(1, m_choiceStartSize.height()))) / 2.0);
            m_choiceScale = std::clamp(m_choiceStartScale * grow, 0.75, 3.0);
            layoutChoices(false);
        };
        grip->ended = [this]() {
            m_choiceResizing = false;
            if (m_choiceImages.size() > 3)
                ScannerPopupPrefs::setCustomSize(m_choiceCustomSize, true);
            ScannerPopupPrefs::setScale(m_choiceScale);
            layoutChoices();
            m_choiceTimer->start();
        };
        m_choiceCaption = new QLabel(host);
        m_choiceCaption->setObjectName(u"WebcamChoiceCaption"_qs);
        m_choiceCaption->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_choiceCaption->setTextFormat(Qt::PlainText);
        m_choiceCaption->setAlignment(Qt::AlignCenter);
        m_choiceCaption->setStyleSheet(u"QLabel#WebcamChoiceCaption { color: #ffffff; background: #0d1117; border: 1px solid #8b949e; border-radius: 4px; padding: 2px 6px; font-size: 11px; font-weight: 600; }"_qs);
        m_choiceCaption->hide();
        m_choiceCaption->setParent(host, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        m_choiceCatalogName = new ScanCatalogNameLabel(
            host, detachedFromDatabase(real.first().item->name()), u"WebcamScanCatalogName"_qs);
        m_choiceCatalogName->setParent(host, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        m_choiceCatalogName->setAttribute(Qt::WA_ShowWithoutActivating);
        m_choiceCaption->setAttribute(Qt::WA_ShowWithoutActivating);
        m_choiceCatalogName->hide();
        applyChoiceSizes(true);
        arrangeChoices(host->size());
        frame->adjustSize();
        QSize size = frame->sizeHint().boundedTo(host->size());
        if (m_choiceImages.size() > 3 && !m_choiceCustomSize.isEmpty())
            size = m_choiceCustomSize.toSize().boundedTo(host->size()).expandedTo(frame->minimumSizeHint().boundedTo(host->size()));
        const QPoint choicePos = choicePosition(size);
        int x = choicePos.x();
        int y = choicePos.y();
        x = std::clamp(x, 0, std::max(0, host->width() - size.width()));
        y = std::clamp(y, 0, std::max(0, host->height() - size.height()));
        if (m_choiceCatalogName && !ScannerPopupPrefs::hasCustomPosition()) {
            const int needed = size.height() + m_choiceCatalogName->height() + 1;
            if (needed <= host->height())
                y = std::min(y, host->height() - needed);
        }
        setChoiceLocalGeometry(QRect(QPoint(x, y), size));
        placeChoiceGrip();
        frame->show();
        frame->raise();
        placeChoiceCatalogName();
        qApp->installEventFilter(this);
        if (choiceHostUnavailable())
            syncChoiceWindows(true);
        m_choiceTimer->start();
        if (m_addedCountdown) {
            m_autoClock.start();
            m_autoTimer->start();
        }
    }

    QRectF choiceBounds(const QSize &size) const
    {
        QWidget *host = m_choices->parentWidget();
        QRectF bounds(QPointF(m_preview->mapTo(host, QPoint(2, 2))),
                      QSizeF(std::max(1, m_preview->width() - 4), std::max(1, m_preview->height() - 4)));
        // A resized picker can be larger than the preview; keep it inside the window.
        if (size.width() > bounds.width()) {
            bounds.setLeft(0);
            bounds.setWidth(host->width());
        }
        if (size.height() > bounds.height()) {
            bounds.setTop(0);
            bounds.setHeight(host->height());
        }
        return bounds;
    }
    QPointF choiceClickPoint() const
    {
        QWidget *host = m_choices->parentWidget();
        return QPointF(m_preview->mapTo(host, QPoint(0, 0))) + m_preview->choicePointOnWidget(m_choicePoint);
    }
    QPoint choicePosition(const QSize &size) const
    {
        QPointF custom;
        if (ScannerPopupPrefs::fixedPosition(m_choices->parentWidget(), QSizeF(size), &custom))
            return custom.toPoint();
        QWidget *host = m_choices->parentWidget();
        return m_preview->mapTo(host, m_preview->choicePositionAway(QSizeF(size), m_choicePoint).toPoint());
    }
    void resetChoicePosition()
    {
        ScannerPopupPrefs::resetCustomPosition();
        m_choiceMoving = false;
        m_choiceMoveChanged = false;
        if (!m_choices || !m_preview)
            return;
        if (m_choiceResetPosition)
            m_choiceResetPosition->hide();
        layoutChoices(false);
        QWidget *host = m_choices->parentWidget();
        const QPoint pos = choicePosition(m_choices->size());
        moveChoiceLocal(QPoint(std::clamp(pos.x(), 0, std::max(0, host->width() - m_choices->width())),
                               std::clamp(pos.y(), 0, std::max(0, host->height() - m_choices->height()))));
        if (m_choiceCaption && m_choiceCaption->isVisible())
            placeChoiceCaption();
        m_choiceTimer->start();
    }
    // Round n: the scan popup is a top-level tool window owned by the main window,
    // so painting or moving it no longer repaints the parts table underneath.
    // Its position is still kept in main-window coordinates.
    static bool choiceIsWindow(const QWidget *w)
    {
        return w && w->isWindow();
    }
    QPoint choiceLocalPos() const
    {
        if (!m_choices)
            return { };
        QWidget *host = m_choices->parentWidget();
        if (choiceIsWindow(m_choices) && host) {
            if (m_choiceAnchorValid)
                return m_choiceAnchor;
            return host->mapFromGlobal(m_choices->geometry().topLeft());
        }
        return m_choices->pos();
    }
    QRect choiceLocalGeometry() const
    {
        if (!m_choices)
            return { };
        return QRect(choiceLocalPos(), m_choices->size());
    }
    void moveChoiceLocal(const QPoint &local)
    {
        if (!m_choices)
            return;
        setChoiceLocalGeometry(QRect(local, m_choices->size()));
    }
    void setChoiceLocalGeometry(const QRect &local)
    {
        if (!m_choices)
            return;
        QWidget *host = m_choices->parentWidget();
        const QPoint target = (choiceIsWindow(m_choices) && host) ? host->mapToGlobal(local.topLeft()) : local.topLeft();
        m_choiceAnchor = local.topLeft();
        m_choiceAnchorValid = true;
        if (host)
            m_choiceHostOrigin = host->mapToGlobal(QPoint(0, 0));
        const QRect g(target, local.size());
        if (m_choices->geometry() != g)
            m_choices->setGeometry(g);
    }

    bool choiceHostUnavailable() const
    {
        QWidget *host = m_choices ? m_choices->parentWidget() : nullptr;
        return host && (!host->isVisible() || host->window()->isMinimized());
    }

    void syncChoiceWindows(bool hideNow = false)
    {
        if (!m_choices)
            return;
        QWidget *host = m_choices->parentWidget();
        if (!host)
            return;
        if (hideNow || choiceHostUnavailable()) {
            if (!m_choiceSuspended) {
                m_choiceSuspended = true;
                m_choiceRestorePopup = m_choices->isVisible() || !m_choices->isHidden();
                m_choiceRestoreCaption = m_choiceCaption &&
                        (m_choiceCaption->isVisible() || !m_choiceCaption->isHidden());
            }
            if (m_choiceCatalogName)
                m_choiceCatalogName->hide();
            if (m_choiceCaption)
                m_choiceCaption->hide();
            m_choices->hide();
            if (m_parkedChoices)
                m_parkedChoices->hide();
            return;
        }
        if (m_choiceAnchorValid)
            setChoiceLocalGeometry(QRect(m_choiceAnchor, m_choices->size()));
        if (m_choiceSuspended) {
            m_choiceSuspended = false;
            if (m_choiceRestorePopup)
                m_choices->show();
            if (m_choiceRestoreCaption && m_choiceCaption && !m_choiceCaptionText.isEmpty())
                m_choiceCaption->show();
            m_choiceRestorePopup = false;
            m_choiceRestoreCaption = false;
        }
        placeChoiceCatalogName();
        if (m_choiceCaption && m_choiceCaption->isVisible())
            placeChoiceCaption();
    }

    QPixmap grabChoiceScreenshot(QRect area)
    {
        if (!m_choices || !m_choices->parentWidget())
            return { };
        QWidget *host = m_choices->parentWidget();
        area = area.intersected(host->rect());
        QPixmap shot = host->grab(area);
        if (shot.isNull())
            return shot;
        QPainter painter(&shot);
        const QList<QWidget *> layers { m_choices.data(), m_choiceCatalogName.data(), m_choiceCaption.data() };
        for (QWidget *layer : layers) {
            if (!layer || !layer->isVisible() || !layer->isWindow())
                continue;
            const QPoint at = host->mapFromGlobal(layer->mapToGlobal(QPoint(0, 0))) - area.topLeft();
            const QPixmap image = layer->grab();
            QSizeF size = image.deviceIndependentSize();
            painter.drawPixmap(QRectF(at, size), image, QRectF(QPointF(0, 0), QSizeF(image.size())));
        }
        painter.end();
        return shot;
    }

    void updateChoiceMove(const QPoint &global)
    {
        const QPoint d = global - m_choiceMovePress;
        if (!m_choiceMoveChanged && d.manhattanLength() < WebcamDragThreshold)
            return;
        m_choiceMoveChanged = true;
        showChoiceCaption(QString());
        const QPointF pos = ScannerPopupPrefs::clampPopup(QPointF(m_choiceMoveStart + d),
                                                         QSizeF(m_choices->size()), choiceBounds(m_choices->size()));
        moveChoiceLocal(pos.toPoint());
    }
    void finishChoiceMove(const QPoint &global)
    {
        if (!m_choiceMoving || !m_choices || !m_preview)
            return;
        updateChoiceMove(global);
        m_choiceMoving = false;
        if (m_choiceMoveChanged) {
            ScannerPopupPrefs::saveFixedPosition(m_choices->parentWidget(), QPointF(choiceLocalPos()));
            if (m_choiceResetPosition)
                m_choiceResetPosition->show();
        }
        m_choiceMoveChanged = false;
        m_choiceTimer->start();
    }
    bool choiceDragArea(QWidget *w) const
    {
        for (QWidget *x = w; x; x = x->parentWidget()) {
            if (x == m_choices)
                return true;
            if (qobject_cast<QAbstractButton *>(x) || qobject_cast<QAbstractSlider *>(x)
                    || qobject_cast<QAbstractScrollArea *>(x) || x == m_choiceGrip
                    || x == m_addedCountdown)
                return false;
        }
        return false;
    }

    double choiceCardScale() const
    {
        return m_choiceImages.size() > 3
                ? std::clamp(1.0 + (m_choiceScale - 1.0) * 0.25, 0.9, 1.5)
                : m_choiceScale;
    }

    QSize choiceThumbSize() const
    {
        const double s = choiceCardScale();
        return QSize(qRound(240 * s), qRound(160 * s));
    }

    // The color row adapts to the card: swatches shrink first, then the last ones are left out.
    // It never makes the popup wider.
    void fitChoiceColors(int width)
    {
        if (!m_choiceColorContent || !m_choiceColorLayout)
            return;
        constexpr int MaxSize = 32, MinSize = 22;
        QVector<QToolButton *> swatches;
        QToolButton *more = nullptr;
        for (int i = 0; i < m_choiceColorLayout->count(); ++i) {
            auto *button = qobject_cast<QToolButton *>(m_choiceColorLayout->itemAt(i)->widget());
            if (!button)
                continue;
            if (button->objectName() == u"WebcamChoiceMoreColors"_qs)
                more = button;
            else
                swatches.append(button);
        }
        if (swatches.isEmpty() || !more)
            return;
        const int gap = m_choiceColorLayout->spacing();
        const int knownCount = m_choiceColorContent->property("knownColors").toInt();
        int shown = int(swatches.size());
        more->ensurePolished();
        const QFontMetrics fm(more->font());
        const QString fullText = tr("More colors…");
        const int fullWidth = fm.horizontalAdvance(fullText) + 14;
        const bool full = shown * (MaxSize + gap) + fullWidth <= width;
        const int moreWidth = full ? fullWidth : fm.horizontalAdvance(u"+999"_qs) + 8;
        while (shown > 1 && (width - moreWidth) / shown - gap < MinSize)
            --shown;
        const int size = std::clamp((width - moreWidth) / shown - gap, MinSize, MaxSize);
        // Never leave out the selected color.
        int left = shown;
        for (auto *button : std::as_const(swatches)) {
            if (button->isChecked())
                --left;
        }
        for (auto *button : std::as_const(swatches)) {
            const bool show = button->isChecked() || left-- > 0;
            button->setFixedSize(size, size);
            button->setVisible(show);
        }
        const int hidden = std::max(0, knownCount - shown);
        more->setText(full ? fullText : hidden > 0 ? u"+%1"_qs.arg(hidden) : u"…"_qs);
        more->setFixedSize(moreWidth, size);
        m_choiceColorContent->setFixedHeight(size);
        m_choiceColorLayout->invalidate();
    }

    void arrangeChoices(const QSize &available)
    {
        if (!m_choices || m_choiceImages.isEmpty())
            return;
        auto *outer = qobject_cast<QVBoxLayout *>(m_choices->layout());
        if (!outer || outer->count() < 2)
            return;
        auto *grid = qobject_cast<QGridLayout *>(outer->itemAt(1)->layout());
        if (!grid)
            return;
        const int total = int(m_choiceImages.size());
        int shown = total;
        int cols = total;
        const int baseWidth = qRound((total > 1 ? 120 : 100) * choiceCardScale());
        for (auto &ci : m_choiceImages) {
            if (ci.button)
                ci.button->setFixedWidth(baseWidth);
        }
        if (total > 3) {
            const QSize card = m_choiceImages.first().button ? m_choiceImages.first().button->size() : QSize(100, 82);
            const int headerH = m_choiceLabels ? 22 : 18;
            if (!m_choiceCustomSize.isEmpty()) {
                const QSize target = m_choiceCustomSize.toSize().boundedTo(available);
                cols = std::max(1, (target.width() - 12 + 4) / (card.width() + 4));
                const int rows = std::max(1, (target.height() - 20 - headerH + 4) / (card.height() + 4));
                shown = std::min(total, cols * rows);
            } else {
                shown = std::min(total, 3);
                cols = shown;
            }
            cols = std::min(cols, shown);
        }
        while (grid->count() > 0)
            delete grid->takeAt(0);
        for (int i = 0; i < total; ++i) {
            if (auto *button = m_choiceImages[i].button.data()) {
                if (i < shown) {
                    grid->addWidget(button, i / cols, i % cols, Qt::AlignCenter);
                    button->show();
                } else {
                    button->hide();
                }
            }
        }
        m_choiceCount = shown;
        if (m_choiceTitle && m_choiceStaleTitle.isEmpty()) {
            if (m_addedPopup)
                m_choiceTitle->setText(addedTitle());
            else
                m_choiceTitle->setText((shown <= 1 ? tr("Not sure — choose this part (1)")
                                                   : tr("Not sure — choose a part (1–%1)").arg(shown))
                    + u" · "_qs + m_choices->property("topMatchScore").toString());
        }
        grid->invalidate();
        outer->invalidate();

        // Use the width the popup already needs; don't leave a narrow card centered in it.
        int innerWidth = cols * baseWidth + std::max(0, cols - 1) * 4;
        for (int i = 0; i < outer->count(); ++i) {
            QLayoutItem *entry = outer->itemAt(i);
            if (entry->layout() == grid)
                continue;
            if (entry->isEmpty() || (m_choiceColorContent && entry->widget() == m_choiceColorContent))
                continue;
            entry->invalidate(); // nested layouts keep the size of an earlier title
            innerWidth = std::max(innerWidth, entry->sizeHint().width());
        }
        const QMargins margins = outer->contentsMargins();
        const int frame = 2 * m_choices->frameWidth();
        const int side = margins.left() + margins.right() + frame;
        innerWidth = std::max(innerWidth, m_choices->minimumWidth() - side);
        if (total > 3 && !m_choiceCustomSize.isEmpty())
            innerWidth = std::max(innerWidth, m_choiceCustomSize.toSize().width() - side);
        innerWidth = std::min(innerWidth, std::max(cols * baseWidth + std::max(0, cols - 1) * 4,
                                                   available.width() - side));
        m_choiceRowWidth = innerWidth;
        fitChoiceColors(innerWidth);
        const int cardWidth = std::max(1, (innerWidth - std::max(0, cols - 1) * 4) / std::max(1, cols));
        for (int i = 0; i < total; ++i) {
            auto &ci = m_choiceImages[i];
            if (ci.button) {
                ci.button->setFixedWidth(i < shown ? cardWidth : baseWidth);
                ci.button->layout()->activate();
                const QFontMetrics fm(ci.nameLabel->font());
                ci.nameLabel->setText(fm.elidedText(ci.nameText, Qt::ElideRight, ci.button->width() - 6));
                ci.colorLabel->setText(fm.elidedText(ci.colorText, Qt::ElideRight, ci.button->width() - 6));
            }
            renderChoicePicture(ci);
        }
        grid->invalidate();
        outer->invalidate();
    }

    void applyChoiceSizes(bool rerender)
    {
        if (m_choiceTitle)
            m_choiceTitle->setVisible(m_choiceLabels || !m_choiceStaleTitle.isEmpty());
        const double s = choiceCardScale();
        const int w = qRound((m_choiceImages.size() > 1 ? 120 : 100) * s);
        const int imageH = qRound(44 * s);
        const int h = m_choiceLabels ? imageH + 32 : imageH + 2;
        for (auto &ci : m_choiceImages) {
            if (!ci.button)
                continue;
            ci.button->setFixedSize(w, h + (ci.catalogLabel ? ci.catalogLabel->height() : 0));
            const QFontMetrics fm(ci.nameLabel->font());
            ci.nameLabel->setText(fm.elidedText(ci.nameText, Qt::ElideRight, w - 8));
            ci.colorLabel->setText(fm.elidedText(ci.colorText, Qt::ElideRight, w - 8));
            ci.nameLabel->setVisible(m_choiceLabels);
            ci.colorLabel->setVisible(m_choiceLabels);
            if (ci.label) {
                ci.label->setFixedHeight(imageH);
                if (rerender)
                    ci.label->clear();
                else if (!ci.source.isNull())
                    renderChoicePicture(ci);
            }
        }
        if (rerender)
            refreshChoiceImages();
    }

    void placeChoiceGrip()
    {
        if (m_choices && m_choiceGrip) {
            m_choiceGrip->move(m_choices->width() - 12, m_choices->height() - 12);
            m_choiceGrip->raise();
        }
    }

    void layoutChoices(bool rerender = true)
    {
        ADD_PERF("popup_layout");
        if (!m_choices)
            return;
        applyChoiceSizes(rerender);
        QWidget *host = m_choices->parentWidget();
        arrangeChoices(host->size());
        m_choices->layout()->activate();
        QSize size = m_choices->sizeHint().boundedTo(host->size());
        if (m_choiceImages.size() > 3 && !m_choiceCustomSize.isEmpty())
            size = m_choiceCustomSize.toSize().boundedTo(host->size())
                       .expandedTo(m_choices->minimumSizeHint().boundedTo(host->size()));
        QPoint pos = choiceLocalPos();
        if (m_preview && ScannerPopupPrefs::hasCustomPosition() && !m_choiceMoving) {
            pos = choicePosition(size);
        }
        pos.setX(std::clamp(pos.x(), 0, std::max(0, host->width() - size.width())));
        pos.setY(std::clamp(pos.y(), 0, std::max(0, host->height() - size.height())));
        if (m_choiceCatalogName && !m_choiceMoving && !ScannerPopupPrefs::hasCustomPosition()) {
            const int needed = size.height() + m_choiceCatalogName->height() + 1;
            if (needed <= host->height())
                pos.setY(std::min(pos.y(), host->height() - needed));
        }
        setChoiceLocalGeometry(QRect(pos, size));
        placeChoiceGrip();
        placeChoiceCatalogName();
        if (m_choiceCaption && m_choiceCaption->isVisible())
            placeChoiceCaption();
    }

    void placeChoiceCatalogName()
    {
        if (!m_choices || !m_choiceCatalogName)
            return;
        QWidget *host = m_choices->parentWidget();
        if (!host)
            return;
        const QRect r = choiceLocalGeometry();
        const int w = std::min(r.width(), std::max(1, host->width()));
        const int h = m_choiceCatalogName->height();
        const int x = std::clamp(r.x(), 0, std::max(0, host->width() - w));
        int y = r.bottom() + 1;
        // Only use the space above if the user dragged the popup to the bottom edge.
        if (y + h > host->height())
            y = std::max(0, r.top() - h - 1);
        const QRect target(x, y, w, h);
        const QRect globalTarget(choiceIsWindow(m_choiceCatalogName) ? host->mapToGlobal(target.topLeft()) : target.topLeft(), target.size());
        if (m_choiceCatalogName->geometry() != globalTarget)
            m_choiceCatalogName->setGeometry(globalTarget);
        if (m_choices->isVisible() && !m_choiceSuspended) {
            if (!m_choiceCatalogName->isVisible()) {
                m_choiceCatalogName->show();
                m_choiceCatalogName->raise();
            }
        } else {
            m_choiceCatalogName->hide();
        }
    }

    void placeChoiceCaption()
    {
        QWidget *host = m_choices->parentWidget();
        const QFontMetrics fm(m_choiceCaption->font());
        const int maxW = std::max(40, std::min(host->width() - 4, std::max(220, m_choices->width() + 40)));
        m_choiceCaption->setText(fm.elidedText(m_choiceCaptionText, Qt::ElideRight, maxW - 16));
        const QSize s = m_choiceCaption->sizeHint().boundedTo(host->size());
        const QRect r = choiceLocalGeometry();
        const int x = std::clamp(r.center().x() - s.width() / 2, 0, std::max(0, host->width() - s.width()));
        int y = r.bottom() + 3;
        if (y + s.height() > host->height())
            y = std::max(0, r.top() - s.height() - 3);
        const QPoint captionTopLeft(x, y);
        m_choiceCaption->setGeometry(QRect(choiceIsWindow(m_choiceCaption) ? host->mapToGlobal(captionTopLeft) : captionTopLeft, s));
    }

    void showChoiceCaption(const QString &text)
    {
        // Full details are available as tooltips; hovering never creates another panel.
        if (!m_choices || !m_choiceCaption || !text.isEmpty())
            return;
        if (!m_choices || !m_choiceCaption)
            return;
        if (text.isEmpty() || m_choiceResizing) {
            m_choiceCaptionText.clear();
            m_choiceCaption->hide();
            return;
        }
        if (text == m_choiceCaptionText && m_choiceCaption->isVisible())
            return;
        m_choiceCaptionText = text;
        m_choiceCaption->ensurePolished();
        placeChoiceCaption();
        if (m_choiceSuspended) {
            m_choiceRestoreCaption = true;
            return;
        }
        m_choiceCaption->show();
        m_choiceCaption->raise();
    }

    void dropParkedChoices()
    {
        ++m_parkedGeneration;
        if (m_parkedChoices) {
            m_parkedChoices->hide();
            m_parkedChoices->setObjectName(QString());
            m_parkedChoices->deleteLater();
            m_parkedChoices = nullptr;
        }
    }
    void parkChoices()
    {
        if (!m_choices)
            return;
        dropParkedChoices();
        m_parkingChoices = true;
        dismissChoices();
        m_parkingChoices = false;
        if (!m_parkedChoices)
            return;
        m_parkedChoices->setEnabled(false);
        const quint64 generation = ++m_parkedGeneration;
        QTimer::singleShot(0, this, [this, generation]() {
            if (generation == m_parkedGeneration && m_parkedChoices)
                m_parkedChoices->hide();
        });
    }

    void dismissChoices()
    {
        m_choiceSuspended = false;
        m_choiceRestorePopup = false;
        m_choiceRestoreCaption = false;
        if (!m_parkingChoices)
            dropParkedChoices();
        if (m_choiceResizing) {
            ScannerPopupPrefs::setScale(m_choiceScale);
            if (m_choiceImages.size() > 3)
                ScannerPopupPrefs::setCustomSize(m_choiceCustomSize, true);
        }
        m_choiceResizing = false;
        m_choiceMoving = false;
        m_choiceMoveChanged = false;
        m_choiceIgnoreRelease = false;
        if (m_choices && m_choices->isVisible()) {
            m_choiceGuardRect = QRect(m_choices->mapToGlobal(QPoint(0, 0)), m_choices->size());
            // Keep guarding only while this click's button is still held (dismissed on press).
            m_choiceGuard = m_choiceGuard && QApplication::mouseButtons().testFlag(Qt::LeftButton);
            if (m_choiceGuard) {
                QTimer::singleShot(0, this, [this]() {
                    if (!QApplication::mouseButtons().testFlag(Qt::LeftButton))
                        m_choiceGuard = false;
                });
            }
        }
        m_choiceTimer->stop();
        if (m_autoTimer)
            m_autoTimer->stop();
        m_addedPopup = false;
        m_addedCardPressed = false;
        m_addedCountdown = nullptr;
        if (qApp)
            qApp->removeEventFilter(this);
        disconnect(m_pictureConnection);
        m_choiceImages.clear();
        m_choose = nullptr;
        m_choiceCount = 0;
        m_choiceColorsChanged.clear();
        m_choiceColorShown.clear();
        m_choiceColorLayout = nullptr;
        m_choiceColorContent = nullptr;
        m_choiceColorWheelAccum = 0;
        m_choicePhoto = QImage();
        m_choiceCaptionText.clear();
        if (m_choiceCatalogName) {
            m_choiceCatalogName->hide();
            m_choiceCatalogName->setObjectName(QString());
            m_choiceCatalogName->deleteLater();
            m_choiceCatalogName = nullptr;
        }
        if (m_choiceCaption) {
            m_choiceCaption->hide();
            m_choiceCaption->setObjectName(QString());
            m_choiceCaption->deleteLater();
            m_choiceCaption = nullptr;
        }
        if (m_fullColorPopup) {
            m_fullColorPopup->hide();
            m_fullColorPopup->close();
            m_fullColorPopup = nullptr;
        }
        if (m_choices) {
            if (m_parkingChoices) {
                m_parkedChoices = m_choices;
            } else {
                m_choices->hide();
                m_choices->setObjectName(QString());
                m_choices->deleteLater();
            }
            m_choices = nullptr;
        }
    }

    void setDatabaseCheck(std::function<bool()> ready) { m_ready = std::move(ready); }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (m_choices) {
            const auto type = event->type();
            QWidget *host = m_choices->parentWidget();
            if (host && watched == host) {
                switch (type) {
                case QEvent::Hide:
                    syncChoiceWindows(true);
                    break;
                case QEvent::Move:
                case QEvent::Show:
                    syncChoiceWindows();
                    // Qt may reposition or restore owned windows after the host's Show event.
                    QTimer::singleShot(0, this, [this]() {
                        if (m_choices && !choiceHostUnavailable())
                            syncChoiceWindows();
                    });
                    break;
                case QEvent::WindowStateChange:
                    if (host->window()->isMinimized())
                        syncChoiceWindows(true);
                    else
                        syncChoiceWindows();
                    break;
                default:
                    break;
                }
            } else if (watched == m_choices && type == QEvent::Move && host
                       && m_choiceAnchorValid
                       && host->mapToGlobal(QPoint(0, 0)) == m_choiceHostOrigin) {
                m_choiceAnchor = host->mapFromGlobal(m_choices->geometry().topLeft());

            }
        }
        if (m_choices && m_fullColorPopup && m_fullColorPopup->isVisible()) {
            const auto type = event->type();
            bool inFull = fullColorPopupContains(watched);
            if (auto *window = qobject_cast<QWindow *>(watched)) {
                for (QWindow *w = window; w; w = w->transientParent()) {
                    if (w == m_fullColorPopup->windowHandle()) {
                        inFull = true;
                        break;
                    }
                }
            }
            if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick) {
                const auto *me = static_cast<QMouseEvent *>(event);
                QWidget *under = QApplication::widgetAt(me->globalPosition().toPoint());
                inFull = inFull || fullColorPopupContains(under)
                        || m_fullColorPopup->frameGeometry().contains(me->globalPosition().toPoint());
            }
            if (inFull && type != QEvent::ApplicationDeactivate)
                return false;
        }
        if (m_choices && watched == m_preview && event->type() == QEvent::Hide
                && (m_choiceSuspended || choiceHostUnavailable())) {
            syncChoiceWindows(true);
            return false;
        }
        if (m_choiceSuspended && m_choices && watched == m_preview && event->type() == QEvent::Resize)
            return false;
        if (watched == m_preview && (event->type() == QEvent::Hide || event->type() == QEvent::Resize)) {
            if (m_choices) {
                if (event->type() == QEvent::Resize && ScannerPopupPrefs::confirmDuration() == 0)
                    layoutChoices(false);
                else
                    dismissChoices();
            }
        }
        if (m_choices && ScannerPopupPrefs::hasCustomPosition() && !m_choiceMoving
                && m_choices->parentWidget() == watched
                && (event->type() == QEvent::Move || event->type() == QEvent::Resize)) {
            const QPoint fixed = choicePosition(m_choices->size());
            if (choiceLocalPos() != fixed)
                moveChoiceLocal(fixed);
        }
        if (!m_choices)
            return false;

        if (watched == m_choices) {
            switch (event->type()) {
            case QEvent::Move:
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::Hide:
                placeChoiceCatalogName();
                break;
            default:
                break;
            }
        }

        auto *dragWidget = qobject_cast<QWidget *>(watched);
        if (dragWidget && m_preview) {
            const auto type = event->type();
            const bool inside = dragWidget == m_choices || m_choices->isAncestorOf(dragWidget);
            if (m_choiceMoving && (type == QEvent::MouseMove || type == QEvent::MouseButtonRelease)) {
                auto *me = static_cast<QMouseEvent *>(event);
                if (type == QEvent::MouseMove) {
                    if (me->buttons().testFlag(Qt::LeftButton))
                        updateChoiceMove(me->globalPosition().toPoint());
                    else
                        finishChoiceMove(me->globalPosition().toPoint());
                    event->accept();
                    return true;
                }
                if (me->button() == Qt::LeftButton) {
                    finishChoiceMove(me->globalPosition().toPoint());
                    m_choiceGuard = false;
                    event->accept();
                    return true;
                }
            }
            if (inside && m_addedPopup && type == QEvent::MouseButtonRelease) {
                auto *me = static_cast<QMouseEvent *>(event);
                if (me->button() == Qt::RightButton) {
                    const QPointF pos = QPointF(m_preview->mapFromGlobal(me->globalPosition().toPoint()));
                    dismissChoices();
                    undo(pos);
                    event->accept();
                    return true;
                }
            }
            if (inside && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick)) {
                auto *me = static_cast<QMouseEvent *>(event);
                if (me->button() == Qt::LeftButton && choiceDragArea(dragWidget)) {
                    m_choiceGuardRect = QRect(m_choices->mapToGlobal(QPoint(0, 0)), m_choices->size());
                    m_choiceGuard = true;
                    if (type == QEvent::MouseButtonDblClick
                            && dragWidget->objectName() == u"WebcamChoiceMoveGrip"_qs) {
                        resetChoicePosition();
                        m_choiceIgnoreRelease = true;
                    } else {
                        m_choiceMoving = true;
                        m_choiceMoveChanged = false;
                        m_choiceMovePress = me->globalPosition().toPoint();
                        m_choiceMoveStart = choiceLocalPos();
                    }
                    event->accept();
                    return true;
                }
            }
            if (type == QEvent::MouseButtonRelease && m_choiceIgnoreRelease
                    && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
                m_choiceIgnoreRelease = false;
                m_choiceGuard = false;
                event->accept();
                return true;
            }
        }

        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::HoverEnter:
        case QEvent::HoverMove:
            for (const auto &ci : std::as_const(m_choiceImages)) {
                if (watched == ci.button) {
                    showChoiceCaption(ci.caption);
                    break;
                }
            }
            break;
        case QEvent::Leave:
        case QEvent::HoverLeave:
            for (const auto &ci : std::as_const(m_choiceImages)) {
                if (watched == ci.button) {
                    if (ci.caption == m_choiceCaptionText)
                        showChoiceCaption(QString());
                    break;
                }
            }
            break;
        case QEvent::ShortcutOverride:
        case QEvent::KeyPress: {
            auto *key = static_cast<QKeyEvent *>(event);
            const auto mods = key->modifiers() & ~Qt::KeypadModifier;
            if (mods != Qt::NoModifier || keysBelongElsewhere())
                break;
            const int k = key->key();
            int choice = -1;
            if (k >= Qt::Key_1 && k <= Qt::Key_9)
                choice = k - Qt::Key_1;
            if (k == Qt::Key_Escape || (!m_addedPopup && choice >= 0 && choice < m_choiceCount)) {
                event->accept();
                if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
                    if (k == Qt::Key_Escape)
                        dismissChoices();
                    else
                        pick(choice);
                }
                return true;
            }
            break;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::NonClientAreaMouseButtonPress: {
            auto *me = static_cast<QMouseEvent *>(event);
            // Mouse presses are delivered to the QWindow first. That object is not a QWidget,
            // so the old check treated every press, including one on a choice button, as an
            // outside click and hid the popup before the button could receive the click.
            const QPoint local = m_choices->mapFromGlobal(me->globalPosition().toPoint());
            if (m_choices->isVisible() && m_choices->rect().contains(local)) {
                // Remember where the popup is, so if it closes before the release the
                // preview still refuses to treat this click as a new scan.
                m_choiceGuardRect = QRect(m_choices->mapToGlobal(QPoint(0, 0)), m_choices->size());
                m_choiceGuard = true;
                break;
            }
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && (w == m_choices || m_choices->isAncestorOf(w)))
                break;
            if (m_choiceCatalogName && m_choiceCatalogName->isVisible()
                    && m_choiceCatalogName->rect().contains(
                        m_choiceCatalogName->mapFromGlobal(me->globalPosition().toPoint())))
                break;
            // While viewing 3D, outside clicks leave the popup open.
            if (PictureWidget::hasInline3D(m_choices))
                break;
            // A click outside dismisses timed popups. Stay popups remain open.
            // Never consume the click itself.
            if (ScannerPopupPrefs::confirmDuration() != 0)
                dismissChoices();
            break;
        }
        case QEvent::MouseButtonRelease:
            // The click that closed the popup is over; later clicks scan normally.
            if (!m_choices)
                m_choiceGuard = false;
            break;
        case QEvent::Wheel: {
            auto *wheel = static_cast<QWheelEvent *>(event);
            if (!ScannerPopupPrefs::zoomModifier(wheel) || !m_choices->isVisible()
                    || !m_choices->rect().contains(m_choices->mapFromGlobal(wheel->globalPosition().toPoint())))
                break;
            const int delta = wheel->angleDelta().y() != 0 ? wheel->angleDelta().y()
                    : (wheel->angleDelta().x() != 0 ? wheel->angleDelta().x() : wheel->pixelDelta().y());
            m_choiceZoomAccum += delta;
            if (std::abs(m_choiceZoomAccum) >= 60) {
                const double oldCardScale = choiceCardScale();
                const QSize before = m_choices->size();
                m_choiceScale = std::clamp(m_choiceScale * (m_choiceZoomAccum > 0 ? 1.1 : 1.0 / 1.1), 0.75, 3.0);
                if (m_choiceImages.size() > 3) {
                    m_choiceCustomSize = QSizeF(before) * (choiceCardScale() / oldCardScale);
                    m_choiceCustomSize = m_choiceCustomSize.boundedTo(QSizeF(m_choices->parentWidget()->size()));
                    ScannerPopupPrefs::setCustomSize(m_choiceCustomSize, true);
                }
                m_choiceZoomAccum = 0;
                ScannerPopupPrefs::setScale(m_choiceScale);
                layoutChoices();
            }
            m_choiceTimer->start();
            event->accept();
            return true;
        }
        case QEvent::ApplicationDeactivate:
            if (ScannerPopupPrefs::confirmDuration() != 0)
                dismissChoices();
            break;
        default:
            break;
        }
        return false;
    }

private:
    struct ChoiceImage {
        QPointer<QLabel> label;
        SavedItem item;
        SavedColor color;
        QPointer<QToolButton> button = nullptr;
        QPointer<QLabel> nameLabel = nullptr;
        QPointer<QLabel> colorLabel = nullptr;
        QPointer<ScanCatalogNameLabel> catalogLabel = nullptr;
        QString nameText = QString();
        QString colorText = QString();
        QPixmap source = QPixmap();
        QString caption = QString();
    };

    void renderChoicePicture(ChoiceImage &ci)
    {
        if (!ci.label)
            return;
        if (ci.source.isNull()) {
            ci.label->clear();
            return;
        }
        if (ci.button && ci.button->layout())
            ci.button->layout()->activate();
        const QSize size(std::max(1, ci.button
                                      ? std::max(ci.button->width() - 2, ci.label->width())
                                      : ci.label->width()),
                         std::max(1, ci.label->minimumHeight()));
        ci.label->setPixmap(scanCardPicture(ci.source, size));
    }

    void refreshChoiceImages()
    {
        if (m_ready && !m_ready())
            return;
        for (auto &ci : m_choiceImages) {
            if (ci.label && ci.label->pixmap().isNull()) {
                ci.source = partThumbnailPixmap(ci.item.resolve(), ci.color.resolve(), choiceThumbSize());
                renderChoicePicture(ci);
            }
        }
    }

    void pick(int i)
    {
        if (i < 0 || i >= m_choiceCount || !m_choose)
            return;
        auto choose = std::move(m_choose);
        m_pickedChoiceColor = SavedColor();
        m_hasPickedChoiceColor = false;
        if (i < m_choiceImages.size() && m_choiceColorsChanged.contains(i)) {
            m_pickedChoiceColor = m_choiceImages.at(i).color;
            m_hasPickedChoiceColor = true;
        }
        if (ScannerPopupPrefs::confirmDuration() == 0)
            parkChoices(); // Stay: the same popup goes on to show the added part
        else
            dismissChoices();
        choose(i);
        m_hasPickedChoiceColor = false;
        m_pickedChoiceColor = SavedColor();
    }

    void updateSession() { }

    static bool liveLot(const Entry &e)
    {
        if (!e.valid || !e.model || !e.lot || !e.model->lots().contains(e.lot))
            return false;
        return true;
    }

    void watch(DocumentModel *model)
    {
        if (m_watched.contains(model))
            return;
        m_watched.insert(model);
        if (auto *stack = model->undoStack()) {
            connect(stack, &QUndoStack::indexChanged, this, [this, model]() {
                // Keep the count in the title right after a keyboard undo.
                if (!m_addedPopup || !m_choiceTitle || !m_choiceStaleTitle.isEmpty())
                    return;
                if (Entry *e = confirmationEntry(); e && e->model == model)
                    m_choiceTitle->setText(addedTitle());
            });
        }
        connect(model, &QObject::destroyed, this, [this, model]() {
            m_watched.remove(model);
            for (auto &e : m_entries) {
                if (!e.model) {
                    e.valid = false;
                    e.lot = nullptr;
                }
            }
        });
        connect(model, &DocumentModel::lotCountChanged, this, [this, model](int) {
            // Lots removed by another action must never be reused through a stale pointer.
            if (m_undoing)
                return;
            for (auto &e : m_entries) {
                if (e.model == model && e.valid && !model->lots().contains(e.lot)) {
                    // Keyboard undo of a recorded command can be followed by redo; keep the
                    // command identity, but skip entries that disappeared for other reasons.
                    e.missing = true;
                } else if (e.model == model && e.valid) {
                    e.missing = false;
                }
            }
        });
    }

    void undo(const QPointF &pos)
    {
        DocumentModel *model = currentModel ? currentModel() : nullptr;
        if (!model || (m_ready && !m_ready()))
            return;

        while (!m_entries.isEmpty()) {
            // Only undo in the document currently open.
            int idx = -1;
            for (int i = int(m_entries.size()) - 1; i >= 0; --i) {
                if (m_entries.at(i).model == model) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0)
                break;
            Entry e = m_entries.takeAt(idx);
            if (!e.valid || !liveLot(e))
                continue;
            dropUndoneExtras(e);

            const auto *item = e.lot->item();
            const uint colorId = e.lot->color() ? e.lot->color()->id() : 0;
            if (!item || item->id() != e.itemId || item->itemTypeId() != e.itemType || colorId != e.colorId) {
                QUndoStack *stack = model->undoStack();
                bool undone = false;
                if (stack && e.command) {
                    for (int i = stack->index(); i < stack->count(); ++i) {
                        if (stack->command(i) == e.command) {
                            undone = true;
                            break;
                        }
                    }
                }
                if (undone)
                    continue;
                // Do not silently undo an older scan when the latest one was edited.
                m_entries.insert(idx, e);
                if (m_status)
                    m_status->setText(tr("The last scanned part was edited; undo it in the table."));
                return;
            }

            QUndoStack *stack = model->undoStack();

            // If this exact command is in the redo history, the user already undid it with the keyboard.
            bool alreadyUndone = false;
            if (stack && e.command) {
                for (int i = stack->index(); i < stack->count(); ++i) {
                    if (stack->command(i) == e.command) {
                        alreadyUndone = true;
                        break;
                    }
                }
            }
            if (alreadyUndone)
                continue;

            m_undoing = true;
            if (stack && !e.colorCommands.isEmpty()) {
                int guard = 0;
                while (guard++ <= e.colorCommands.size() && stack->index() > 0
                       && e.colorCommands.contains(stack->command(stack->index() - 1))) {
                    const QUndoCommand *undoing = stack->command(stack->index() - 1);
                    stack->undo();
                    if (e.splitCommand && undoing == e.splitCommand) {
                        if (!e.splitOriginal || !model->lots().contains(e.splitOriginal))
                            break;
                        e.lot = e.splitOriginal;
                        e.afterQty = e.lot->quantity();
                        e.newLot = false;
                    }
                }
            }
            const QUndoCommand *topNow = stack && stack->index() > 0 ? stack->command(stack->index() - 1) : nullptr;
            if (topNow && topNow == e.command && e.lot->quantity() == e.afterQty) {
                stack->undo();
            } else if (e.newLot && e.lot->quantity() <= e.added) {
                model->removeLot(e.lot);
            } else {
                BrickLink::Lot updated(*e.lot);
                updated.setQuantity(std::max(0, e.lot->quantity() - e.added));
                if (updated.quantity() == 0 && e.newLot)
                    model->removeLot(e.lot);
                else
                    model->changeLot(e.lot, updated, DocumentModel::Quantity);
            }
            m_undoing = false;
            if (e.stillId && m_preview)
                m_preview->removeStillDot(e.stillId);

            if (e.session == m_session) {
                m_parts = std::max(0, m_parts - e.added);
                if (e.newLot)
                    m_lots = std::max(0, m_lots - 1);
                updateSession();
            }
            if (m_status)
                m_status->setText(tr("Undid %1").arg(e.part));
            if (m_preview)
                m_preview->flashUndo(pos);
            View::playFeedbackTone(View::FeedbackTone::RowUndone);
            return;
        }
        if (m_status)
            m_status->setText(tr("No webcam add to undo."));
    }

    QPointer<WebcamPreviewWidget> m_preview;
    QPointer<QLabel> m_status;
    QPointer<QFrame> m_choices;
    QPoint m_choiceAnchor;
    QPoint m_choiceHostOrigin;
    bool m_choiceAnchorValid = false;
    bool m_choiceSuspended = false;
    bool m_choiceRestorePopup = false;
    bool m_choiceRestoreCaption = false;
    QPointer<QFrame> m_parkedChoices;
    bool m_parkingChoices = false;
    quint64 m_parkedGeneration = 0;
    QTimer *m_choiceTimer = nullptr;
    QTimer *m_autoTimer = nullptr;
    QPointer<WebcamCountdownWidget> m_addedCountdown;
    QElapsedTimer m_autoClock;
    bool m_buildingAdded = false;
    bool m_addedPopup = false;
    bool m_addedAuto = false;
    bool m_addedLocked = false;
    bool m_addedCardPressed = false;
    int m_autoDuration = 3000;
    int m_autoRemaining = 3000;
    double m_addedScore = -1;
    QVector<Entry> m_entries;
    Before m_before;
    QSet<DocumentModel *> m_watched;
    QVector<ChoiceImage> m_choiceImages;
    QMetaObject::Connection m_pictureConnection;
    std::function<void(int)> m_choose;
    std::function<bool()> m_ready;
public:
    SavedColor m_pickedChoiceColor;
    bool m_hasPickedChoiceColor = false;
private:
    QImage m_choicePhoto;
    int m_choiceColorIndex = 0;
    int m_choiceColorWheelAccum = 0;
    bool m_choiceColorsReserved = false;
    int m_choiceRowWidth = 0;
    QSet<int> m_choiceColorsChanged;
    QSet<int> m_choiceColorShown;
    QPointer<QWidget> m_fullColorPopup;
    QPointer<QWidget> m_choiceColorContent;
    QHBoxLayout *m_choiceColorLayout = nullptr;
    int m_choiceCount = 0;
    double m_choiceScale = 1.0;
    QSizeF m_choiceCustomSize;
    bool m_choiceLabels = true;
    bool m_choiceResizing = false;
    bool m_choiceMoving = false;
    bool m_choiceMoveChanged = false;
    bool m_choiceIgnoreRelease = false;
    QPointF m_choicePoint;
    QPoint m_choiceMovePress;
    QPoint m_choiceMoveStart;
    QPointer<QPushButton> m_choiceResetPosition;
    double m_choiceStartScale = 1.0;
    QSize m_choiceStartSize;
    int m_choiceZoomAccum = 0;
    QPointer<QLabel> m_choiceTitle;
    QString m_choiceStaleTitle;
    QPointer<QLabel> m_choiceCaption;
    QPointer<ScanCatalogNameLabel> m_choiceCatalogName;
    QString m_choiceCaptionText;
    QPointer<PopupGrip> m_choiceGrip;
    int m_parts = 0;
    int m_lots = 0;
    quint64 m_session = 1;
    bool m_undoing = false;
    QRect m_choiceGuardRect;
    bool m_choiceGuard = false;
    QPointer<DocumentModel> m_colorModel;
    BrickLink::Lot *m_colorLot = nullptr;
    QVector<SavedColor> m_colorOrder;
    quint64 m_nextStillId = 0;
    quint64 m_nextAutoSerial = 0;
    quint64 m_confirmSerial = 0;
    bool m_confirmationPending = false;
    QPointer<View> m_confirmView;
    QImage m_confirmPhoto;
    QPointF m_confirmPoint;
    QRectF m_recordScanArea;
    QVector<SavedAutoCandidate> m_confirmCandidates;
    QVector<SavedAutoCandidate> m_addedAlternatives;
};

static bool s_confidentScanPending = false;
static QVector<WebcamFeedback::SavedAutoCandidate> s_confidentCandidates;

static WebcamFeedback *webcamFeedback(const QObject *owner)
{
    if (!owner)
        return nullptr;
    const auto children = owner->children();
    for (QObject *child : children)
        if (child->objectName() == u"WebcamFeedback"_qs)
            return static_cast<WebcamFeedback *>(child);
    return nullptr;
}
#endif

static QPointer<CockpitInspectorWidget> s_scannerInspector;

#if defined(Q_OS_MACOS)
QString brickStoreDecodeMacQr(const QImage &image);
#endif

static QPointer<QWidget> s_activeDrawerScanner;

class DrawerScanBox : public QWidget
{
public:
    DrawerScanBox(QWidget *parent, std::function<void(const QString &)> onCode)
        : QWidget(parent), m_onCode(std::move(onCode))
    {
        setObjectName(u"CockpitDrawerScanner"_qs);
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(4);
        auto *buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 0, 0, 0);
        m_button = new QPushButton(tr("Scan a Drawer"), this);
        m_button->setObjectName(u"CockpitScanDrawerBtn"_qs);
        m_button->setAutoDefault(false);
        m_button->setCursor(Qt::PointingHandCursor);
        #if defined(Q_OS_MACOS)
        m_button->setToolTip(tr("Read the drawer's barcode or QR code from the webcam"));
#else
        m_button->setToolTip(tr("Read the drawer's barcode from the webcam"));
#endif
        buttons->addWidget(m_button, 1);
        m_cancel = new QPushButton(tr("Cancel"), this);
        m_cancel->setObjectName(u"CockpitCancelDrawerScanBtn"_qs);
        m_cancel->setAutoDefault(false);
        m_cancel->setCursor(Qt::PointingHandCursor);
        m_cancel->setToolTip(tr("Cancel drawer scanning without changing the drawer"));
        m_cancel->hide();
        buttons->addWidget(m_cancel);
        lay->addLayout(buttons);
        m_view = new QLabel(this);
        m_view->setObjectName(u"CockpitDrawerScannerPreview"_qs);
        m_view->setAlignment(Qt::AlignCenter);
        m_view->setFixedSize(288, 162);
        m_view->setStyleSheet(u"QLabel { background: #0d1117; color: #c9d1d9; border-radius: 6px; }"_qs);
        m_view->setWordWrap(true);
        m_view->setCursor(Qt::PointingHandCursor);
        m_view->setToolTip(tr("Click to read the drawer code now"));
        m_view->installEventFilter(this);
        m_view->hide();
        lay->addWidget(m_view, 0, Qt::AlignHCenter);
        m_hint = new QLabel(this);
        m_hint->setWordWrap(true);
        m_hint->hide();
        lay->addWidget(m_hint);
        m_timer = new QTimer(this);
        m_timer->setInterval(100);
        connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });
        connect(m_button, &QPushButton::clicked, this, [this]() {
            if (m_active)
                decodeNow(true);
            else
                start();
        });
        connect(m_cancel, &QPushButton::clicked, this, [this]() { cancel(); });
    }

    ~DrawerScanBox() override
    {
        if (s_activeDrawerScanner == this) {
            s_activeDrawerScanner = nullptr;
            s_drawerPreviewClick = { };
        }
        releaseCamera();
    }

    std::function<void()> cancelled;

    void start()
    {
        if (m_active)
            return;
        if (s_activeDrawerScanner && s_activeDrawerScanner != this)
            static_cast<DrawerScanBox *>(s_activeDrawerScanner.data())->cancel();
        m_active = true;
        m_decoding = false;
        s_activeDrawerScanner = this;
        s_drawerPreviewClick = [this](bool decode) {
            if (decode)
                decodeNow(true);
            return true;
        };
        m_view->show();
        m_hint->show();
        m_cancel->show();
        m_button->setText(tr("Read code now"));
        m_hint->setText(tr("Hold up the drawer label. The code is read automatically, or click the picture."));
        CockpitInspectorWidget *inspector = s_scannerInspector;
        m_lastDecode = 0;
        m_attempt = 0;
        m_clock.start();
        m_timer->start();
        if (!inspector) {
            m_view->setText(tr("No webcam is available."));
            return;
        }
        m_inspector = inspector;
        m_started = inspector->openWebcamForDrawer();
        m_view->setText(tr("Starting camera…"));
        adjustSize();
        if (QWidget *w = window())
            w->adjustSize();
    }

    void cancel()
    {
        auto callback = cancelled;
        stop();
        if (callback)
            callback();
    }

protected:
    void hideEvent(QHideEvent *e) override
    {
        stop();
        QWidget::hideEvent(e);
    }

    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (watched == m_view && (e->type() == QEvent::MouseButtonPress
                                  || e->type() == QEvent::MouseButtonRelease
                                  || e->type() == QEvent::MouseButtonDblClick)) {
            auto *me = static_cast<QMouseEvent *>(e);
            if (me->button() == Qt::LeftButton) {
                if (e->type() == QEvent::MouseButtonRelease
                        && m_view->rect().contains(me->position().toPoint()))
                    decodeNow(true);
                e->accept();
                return true;
            }
        }
        return QWidget::eventFilter(watched, e);
    }

private:
    void releaseCamera()
    {
        if (m_started && m_inspector)
            m_inspector->closeWebcamForDrawer();
        m_started = false;
    }

    void stop()
    {
        m_active = false;
        m_timer->stop();
        if (s_activeDrawerScanner == this) {
            s_activeDrawerScanner = nullptr;
            s_drawerPreviewClick = { };
        }
        releaseCamera();
        m_view->clear();
        m_view->hide();
        m_hint->hide();
        m_cancel->hide();
        m_button->setText(tr("Scan a Drawer"));
        if (QWidget *w = window(); w && w->isVisible())
            w->adjustSize();
    }

    void tick()
    {
        if (!m_inspector) {
            cancel();
            return;
        }
        QImage frame = m_inspector->webcamFrameForDrawer();
        if (frame.isNull()) {
            if (m_clock.elapsed() > 2500) {
                const QString st = m_inspector->webcamStatusForDrawer();
                m_view->setText(st.isEmpty() ? tr("No webcam picture.") : st);
            }
            return;
        }
        m_view->setPixmap(QPixmap::fromImage(frame.scaled(m_view->size(), Qt::KeepAspectRatio, Qt::FastTransformation)));
        const qint64 now = m_clock.elapsed();
        if (now - m_lastDecode < 250)
            return;
        decodeNow(false);
    }

    void decodeNow(bool manual)
    {
        if (!m_active || m_decoding || !m_inspector)
            return;
        m_decoding = true;
        QImage frame = m_inspector->webcamFrameForDrawer();
        if (frame.isNull()) {
            m_decoding = false;
            if (manual)
                m_hint->setText(tr("Waiting for the webcam…"));
            return;
        }
        QString text;
#if defined(BS_HAS_QT_MULTIMEDIA)
        QImage scaled = frame;
        if (scaled.width() > 1280)
            scaled = scaled.scaledToWidth(1280, Qt::FastTransformation);
        const bool full = manual || ((m_attempt++ % 3) == 2);
        text = Scanner::BarcodeDecoder::decode(full ? frame : scaled).text;
        if (text.isEmpty() && manual && frame.size() != scaled.size())
            text = Scanner::BarcodeDecoder::decode(scaled).text;
#if defined(Q_OS_MACOS)
        if (text.isEmpty() && (manual || (m_attempt % 2) == 0))
            text = brickStoreDecodeMacQr(scaled);
#endif
#endif
        m_lastDecode = m_clock.elapsed();
        m_decoding = false;
        const QString code = CockpitInspectorWidget::cleanDrawerLabel(text);
        if (code.isEmpty()) {
            if (manual)
                m_hint->setText(tr("No code read. Hold the label steady; scanning continues automatically."));
            return;
        }

        auto countTones = []() {
            return View::feedbackToneCount(View::FeedbackTone::DrawerSwitched)
                    + View::feedbackToneCount(View::FeedbackTone::NewDrawer);
        };
        const int before = countTones();
        QPointer<CockpitInspectorWidget> inspector = m_inspector;
        auto callback = m_onCode;
        auto done = cancelled;
        stop();
        if (callback)
            callback(code);
        if (!inspector)
            return;
        inspector->showDrawerScanConfirmation(code);

        // The empty-drawer dialog applies the scanned code only after its event loop ends.
        auto *check = new QTimer(inspector);
        check->setInterval(50);
        connect(check, &QTimer::timeout, inspector, [check, before, countTones]() {
            if (View::isDrawerPromptOpen())
                return;
            if (countTones() == before)
                View::playFeedbackTone(View::FeedbackTone::DrawerSwitched);
            check->stop();
            check->deleteLater();
        });
        check->start();
        if (done)
            done();
    }

    std::function<void(const QString &)> m_onCode;
    QPushButton *m_button = nullptr;
    QPushButton *m_cancel = nullptr;
    QLabel *m_view = nullptr;
    QLabel *m_hint = nullptr;
    QTimer *m_timer = nullptr;
    QPointer<CockpitInspectorWidget> m_inspector;
    bool m_started = false;
    bool m_active = false;
    bool m_decoding = false;
    QElapsedTimer m_clock;
    qint64 m_lastDecode = 0;
    int m_attempt = 0;
};

QString CockpitInspectorWidget::cleanDrawerLabel(const QString &code)
{
    QString out;
    const QString trimmed = code.trimmed();
    for (QChar ch : trimmed) {
        if (ch.isPrint() && !ch.isSpace())
            out += ch;
        if (out.size() >= 40)
            break;
    }
    return out;
}

void CockpitInspectorWidget::showDrawerScanConfirmation(const QString &code)
{
    const QString text = tr("Drawer read: %1").arg(code);
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_webcamStatusLabel)
        m_webcamStatusLabel->setText(text);
#endif
    QWidget *host = m_scannerControlsPanel ? m_scannerControlsPanel->window() : window();
    if (!host)
        return;
    const auto old = host->findChildren<QLabel *>(u"CockpitDrawerScanConfirmation"_qs,
                                                   Qt::FindDirectChildrenOnly);
    for (auto *label : old) {
        label->hide();
        label->setObjectName(QString());
        label->deleteLater();
    }
    auto *toast = new QLabel(text, host);
    toast->setObjectName(u"CockpitDrawerScanConfirmation"_qs);
    toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    toast->setTextFormat(Qt::PlainText);
    toast->setStyleSheet(u"QLabel { background: #14532d; color: #ffffff; border: 1px solid #22c55e; border-radius: 6px; padding: 6px 10px; font-weight: 600; }"_qs);
    toast->adjustSize();
    QPoint pos((host->width() - toast->width()) / 2, 12);
    if (m_scannerControlsPanel)
        pos = m_scannerControlsPanel->mapTo(host, QPoint(8, m_scannerControlsPanel->height() + 6));
    pos.setX(std::clamp(pos.x(), 0, std::max(0, host->width() - toast->width())));
    pos.setY(std::clamp(pos.y(), 0, std::max(0, host->height() - toast->height())));
    toast->move(pos);
    toast->show();
    toast->raise();
    QTimer::singleShot(1600, toast, [toast]() { toast->hide(); toast->deleteLater(); });
}

void CockpitInspectorWidget::addDrawerScanner(QWidget *host, QVBoxLayout *layout, int index, bool startNow,
                                              std::function<void(const QString &)> onCode)
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    auto *box = new DrawerScanBox(host, std::move(onCode));
    layout->insertWidget(index, box);
    if (startNow)
        box->start();
#else
    Q_UNUSED(host); Q_UNUSED(layout); Q_UNUSED(index); Q_UNUSED(startNow); Q_UNUSED(onCode);
#endif
}

// Returns true when the camera was started for this scan.
bool CockpitInspectorWidget::openWebcamForDrawer()
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_camera)
        return false;
    if (!m_webcamCombo || m_webcamCombo->currentData().toByteArray().isEmpty())
        return false;
    startWebcam();
    return true;
#else
    return false;
#endif
}

void CockpitInspectorWidget::closeWebcamForDrawer()
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    stopWebcam();
#endif
}

QImage CockpitInspectorWidget::webcamFrameForDrawer() const
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    return (m_camera && m_webcamPreview) ? m_webcamPreview->liveFrame() : QImage();
#else
    return { };
#endif
}

QString CockpitInspectorWidget::webcamStatusForDrawer() const
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (!m_webcamCombo || m_webcamCombo->currentData().toByteArray().isEmpty())
        return tr("No webcam found.");
    if (!m_cameraPermissionOk)
        return tr("Allow camera access for BrickStore.");
#endif
    return tr("Waiting for the webcam…");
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
    if (!ShutterPanelEnabled)
        m_shutterWidget->hide();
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

    s_scannerInspector = this;
    View::setDrawerScannerFactory([](QWidget *host, QVBoxLayout *layout, int index,
                                     std::function<void(const QString &)> onCode) {
        addDrawerScanner(host, layout, index, false, std::move(onCode));
    });
    View::setDrawerApplier([](View *view, const QString &code) {
        if (s_scannerInspector && s_scannerInspector->m_view == view && s_scannerInspector->m_quickAddBar)
            s_scannerInspector->m_quickAddBar->applyScannedDrawer(code);
        else if (view)
            view->setActiveDrawer(code);
    });

    m_webcamPanel = new QWidget(this);
    m_webcamPanel->setObjectName(u"CockpitWebcamPanel"_qs);
    if (!StandaloneWebcamPanelEnabled)
        m_webcamPanel->hide();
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
        connect(wBtn, &QPushButton::clicked, this, [this]() {
            setCurrentTab(TabScan);
            setScanSource(SourceWebcam);
            emit showFullScannerRequested();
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
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (auto *fb = webcamFeedback(this))
        fb->databaseDrop();
#endif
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


#if defined(BS_HAS_QT_MULTIMEDIA)
static QIcon scannerCompactIcon(const QString &kind, const QColor &color = QColor())
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);
    const QColor c = color.isValid() ? color : QColor(u"#e6edf3"_qs);
    p.setPen(QPen(c, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if (kind == u"drawer"_qs) {
        p.drawRoundedRect(QRectF(2, 2, 12, 5), 1, 1);
        p.drawRoundedRect(QRectF(2, 9, 12, 5), 1, 1);
        p.drawLine(QPointF(6.5, 4.5), QPointF(9.5, 4.5));
        p.drawLine(QPointF(6.5, 11.5), QPointF(9.5, 11.5));
    } else if (kind == u"undo"_qs) {
        p.drawLine(QPointF(6, 2.5), QPointF(2.5, 6));
        p.drawLine(QPointF(2.5, 6), QPointF(6, 9.5));
        QPainterPath path(QPointF(3, 6));
        path.lineTo(9, 6);
        path.cubicTo(15, 6, 15, 13, 9, 13);
        p.drawPath(path);
    } else if (kind == u"color"_qs) {
        p.drawRoundedRect(QRectF(3, 7, 10, 7), 1, 1);
        p.drawArc(QRectF(5, 2, 6, 10), 0, 180 * 16);
        p.drawLine(QPointF(5, 7), QPointF(5, 7));
    } else if (kind == u"brush"_qs) {
        p.drawLine(QPointF(13.5, 2.5), QPointF(7, 9));
        p.drawEllipse(QRectF(2.5, 9, 5.5, 4.5));
    } else if (kind == u"zoom"_qs) {
        p.drawEllipse(QRectF(2, 2, 8.5, 8.5));
        p.drawLine(QPointF(9.5, 9.5), QPointF(14, 14));
    } else if (kind == u"fit"_qs) {
        p.drawPolyline(QPolygonF({ QPointF(6, 2), QPointF(2, 2), QPointF(2, 6) }));
        p.drawPolyline(QPolygonF({ QPointF(10, 2), QPointF(14, 2), QPointF(14, 6) }));
        p.drawPolyline(QPolygonF({ QPointF(2, 10), QPointF(2, 14), QPointF(6, 14) }));
        p.drawPolyline(QPolygonF({ QPointF(14, 10), QPointF(14, 14), QPointF(10, 14) }));
    } else if (kind == u"settings"_qs) {
        p.drawEllipse(QRectF(4.5, 4.5, 7, 7));
        for (int i = 0; i < 8; ++i) {
            p.save();
            p.translate(8, 8);
            p.rotate(i * 45);
            p.drawLine(QPointF(0, 5), QPointF(0, 6.5));
            p.restore();
        }
    } else if (kind == u"help"_qs) {
        p.drawEllipse(QRectF(2, 2, 12, 12));
        QFont f = p.font();
        f.setPixelSize(10);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(1, 1, 14, 14), Qt::AlignCenter, u"?"_qs);
    } else if (kind == u"phone"_qs) {
        p.drawRoundedRect(QRectF(4.5, 1.5, 7, 13), 1, 1);
        p.drawPoint(QPointF(8, 12));
    } else if (kind == u"photo"_qs) {
        p.drawRoundedRect(QRectF(2, 3, 12, 10), 1, 1);
        p.drawPolyline(QPolygonF({ QPointF(3, 12), QPointF(7, 7), QPointF(10, 10), QPointF(12, 8), QPointF(13, 12) }));
    } else {
        p.drawRoundedRect(QRectF(1.5, 4.5, 13, 9), 1, 1);
        p.drawEllipse(QRectF(5.5, 6.5, 5, 5));
        p.drawLine(QPointF(5, 3), QPointF(10, 3));
    }
    p.end();
    pm.setDevicePixelRatio(2);
    return QIcon(pm);
}
#endif

#if defined(BS_HAS_QT_MULTIMEDIA)
// Theme-aware Scanner header. Set each control directly so native Windows and
// macOS styles and parent stylesheets cannot wash out the resting state.
static void applyScannerHeaderTheme(QWidget *header)
{
    if (!header)
        return;
    const bool dark = isAppDarkMode();
    const QVariant previous = header->property("scannerHeaderDark");
    if (previous.isValid() && previous.toBool() == dark)
        return;
    header->setProperty("scannerHeaderDark", dark);

    auto color = [dark](const char *light, const char *night) {
        return QString::fromLatin1(dark ? night : light);
    };
    const QString text = color("#111827", "#f3f4f6");
    const QString bg = color("#e8eef5", "#303944");
    const QString border = color("#526071", "#a8b3c1");
    const QString hover = color("#dbeafe", "#3b4858");
    const QString pressed = color("#cbdcf5", "#465569");
    const QString disabledText = color("#435066", "#c3cbd5");
    const QString disabledBg = color("#f3f4f6", "#22272e");
    const QString disabledBorder = color("#5f6b7a", "#9aa6b5");
    const QString checked = u"#14532d"_qs;
    const QString primary = color("#0b5b75", "#125b82");
    const QString primaryBorder = color("#0b5b75", "#9cc3e6");
    const QString focus = color("#1d4ed8", "#fde047");

    auto fill = [&](QString css) {
        const QList<QPair<QString, QString>> values {
            { u"$disabledText"_qs, disabledText }, { u"$disabledBg"_qs, disabledBg },
            { u"$disabledBorder"_qs, disabledBorder }, { u"$primaryBorder"_qs, primaryBorder },
            { u"$primary"_qs, primary }, { u"$text"_qs, text }, { u"$bg"_qs, bg },
            { u"$border"_qs, border }, { u"$hover"_qs, hover }, { u"$pressed"_qs, pressed },
            { u"$checked"_qs, checked }, { u"$focus"_qs, focus }
        };
        for (const auto &v : values)
            css.replace(v.first, v.second);
        return css;
    };

    const QString tools = fill(u"QToolButton { color: $text; background-color: $bg; border: 1px solid $border; border-radius: 4px; padding: 1px 3px; font-size: 11px; font-weight: 600; } "_qs + u"QToolButton:hover { background-color: $hover; border-color: $text; } "_qs + u"QToolButton:pressed { background-color: $pressed; } "_qs + u"QToolButton:checked { color: #ffffff; background-color: $checked; border-color: $primaryBorder; } "_qs + u"QToolButton:focus { border-color: $focus; } "_qs + u"QToolButton:disabled { font-weight: 400; color: $disabledText; background-color: $disabledBg; border: 1px solid $disabledBorder; } "_qs);

    for (auto *w : header->findChildren<QWidget *>()) {
        if (w->property("scannerTopGroup").toBool())
            w->setStyleSheet(u"QWidget[scannerTopGroup=\"true\"] { border-left: 1px solid "_qs + border + u"; }"_qs);
        if (auto *b = qobject_cast<QToolButton *>(w)) {
            b->setAutoRaise(false);
            b->setStyleSheet(tools);
            const QString kind = b->property("scannerIconKind").toString();
            if (!kind.isEmpty()) {
                QIcon icon;
                const QPixmap normal = scannerCompactIcon(kind, QColor(text)).pixmap(16, 16);
                const QPixmap selected = scannerCompactIcon(kind, QColor(Qt::white)).pixmap(16, 16);
                const QPixmap disabled = scannerCompactIcon(kind, QColor(disabledText)).pixmap(16, 16);
                icon.addPixmap(normal, QIcon::Normal, QIcon::Off);
                icon.addPixmap(selected, QIcon::Normal, QIcon::On);
                icon.addPixmap(normal, QIcon::Active, QIcon::Off);
                icon.addPixmap(selected, QIcon::Active, QIcon::On);
                icon.addPixmap(disabled, QIcon::Disabled, QIcon::Off);
                icon.addPixmap(disabled, QIcon::Disabled, QIcon::On);
                b->setIcon(icon);
            }
        } else if (auto *push = qobject_cast<QPushButton *>(w)) {
            push->setStyleSheet(fill(u"QPushButton { color: #ffffff; background-color: $primary; border: 1px solid $primaryBorder; border-radius: 4px; padding: 0px 5px; font-size: 11px; font-weight: 600; min-height: 18px; } "_qs + u"QPushButton:hover, QPushButton:pressed { background-color: #083f52; } "_qs + u"QPushButton:focus { border-color: $focus; } "_qs + u"QPushButton:disabled { font-weight: 400; color: $disabledText; background-color: $disabledBg; border: 1px solid $disabledBorder; } "_qs));
        } else if (auto *combo = qobject_cast<QComboBox *>(w)) {
            combo->setStyleSheet(fill(u"QComboBox { color: $text; background-color: $bg; border: 1px solid $border; border-radius: 4px; padding: 0px 4px; font-size: 11px; } "_qs + u"QComboBox:focus { border-color: $focus; } "_qs + u"QComboBox:disabled { color: $disabledText; background-color: $disabledBg; border: 1px solid $disabledBorder; } "_qs));
        } else if (auto *sl = qobject_cast<QSlider *>(w)) {
            sl->setStyleSheet(fill(u"QSlider { min-height: 16px; max-height: 18px; } "_qs + u"QSlider::groove:horizontal { height: 3px; background: $border; border-radius: 1px; } "_qs + u"QSlider::handle:horizontal { background: $bg; border: 1px solid $text; width: 8px; margin: -4px 0; border-radius: 4px; } "_qs + u"QSlider::handle:horizontal:disabled { background: $disabledBg; border-color: $disabledBorder; } "_qs));
        } else if (auto *label = qobject_cast<QLabel *>(w)) {
            const QString kind = label->property("scannerIconKind").toString();
            if (!kind.isEmpty())
                label->setPixmap(scannerCompactIcon(kind, QColor(text)).pixmap(13, 14));
            else
                label->setStyleSheet(fill(u"QLabel { color: $text; background: transparent; font-size: "_qs
                    + (label->objectName().startsWith(u"ScannerTopAutoThreshold"_qs) ? u"10px"_qs : u"11px"_qs)
                    + u"; } QLabel:disabled { color: $disabledText; }"_qs));
        }
    }
}
#endif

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
    if (auto *fb = webcamFeedback(this))
        fb->clearTransient();
#endif
#if defined(BS_HAS_QT_MULTIMEDIA)
    // The camera panel lives in a dock that may already be gone, so nothing may react to
    // the signals that are sent while the camera shuts down.
    if (m_imageCapture)
        m_imageCapture->disconnect(this);
    if (m_camera)
        m_camera->disconnect(this);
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



#if defined(BS_HAS_PHONE_CAMERA) && defined(BS_HAS_QT_MULTIMEDIA)
static Scanner::PhoneCameraServer *scannerPhoneServer(const QObject *owner)
{
    return owner ? dynamic_cast<Scanner::PhoneCameraServer *>(
        owner->findChild<QObject *>(u"ScannerPhoneServer"_qs, Qt::FindDirectChildrenOnly)) : nullptr;
}
#endif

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
    m_scannerControlsPanel->setObjectName(u"ScannerWideHeader"_qs);

    // Always above the preview: Cam | Phone | Photo | camera list | Start/Stop
    auto *srcRow = new FlowLayout(m_scannerControlsPanel, FlowLayout::HorizontalFirst, 0, 3, 2);
    srcRow->setSkipHiddenWidgets(true);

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
    m_srcPhotoBtn = makeSrcBtn(tr("Photo"), SourcePhoto);
    m_srcPhotoBtn->setToolTip(tr("Scan parts in a still photo from your phone, an image file, or the clipboard"));
    m_srcPhoneBtn->setChecked(true);

    srcRow->addWidget(m_srcWebcamBtn);
    srcRow->addWidget(m_srcPhoneBtn);
    srcRow->addWidget(m_srcPhotoBtn);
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
        QFrame *camCard = nullptr;
#if defined(BS_HAS_QT_MULTIMEDIA)
        camCard = new WebcamCard(m_scanSourceStack);
#else
        camCard = new QFrame(m_scanSourceStack);
#endif
        camCard->setObjectName(u"CockpitCard"_qs);
        auto *cl = new QVBoxLayout(camCard);
        cl->setContentsMargins(10, 10, 10, 10);
        cl->setSpacing(8);

        m_webcamCombo = new QComboBox(camCard);
        // Shrink the camera list first so Start/Stop always stays visible beside it.
        m_webcamCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_webcamCombo->setMinimumContentsLength(6);
        m_webcamCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_webcamCombo->setMinimumWidth(80);
        connect(m_webcamCombo, &QComboBox::currentIndexChanged, this, [this](int) {
            syncShutterCameraList();
        });
        m_webcamStatusLabel = new QLabel(camCard);
        m_webcamStatusLabel->setObjectName(u"CockpitMutedSmall"_qs);
        m_webcamStatusLabel->setContentsMargins(0, 0, 0, 0);
        m_webcamStatusLabel->setStyleSheet(u"font-size: 11px;"_qs);
        m_webcamStatusLabel->setWordWrap(true);

#if defined(BS_HAS_QT_MULTIMEDIA)
        m_mediaDevices = new QMediaDevices(this);
        m_captureSession = new QMediaCaptureSession(this);
        m_imageCapture = new QImageCapture(this);
        m_webcamPreview = new WebcamPreviewWidget(camCard);
        m_webcamPreview->setObjectName(u"CockpitWebcamPreview"_qs);
        m_webcamPreview->snapRequested = [this]() {
            if (m_webcamPreview->phoneLive()) {
                if (m_webcamPreview->pointSnapRequested)
                    m_webcamPreview->pointSnapRequested(QPointF(0.5, 0.5));
                return;
            }
            // Scan the inside of the box where it currently sits.
            if (m_webcamPreview->stillMode()) {
                scanStillPhoto(false, m_webcamPreview->capturePoint, QRectF());
                return;
            }
            if (m_camera)
                captureWebcamFrame(false, true);
            else
                m_webcamStatusLabel->setText(tr("Camera is not running. Click Start and try again."));
        };
        auto pointSnap = [this](const QPointF &normalized, const QRectF &area) {
            updateWebcamScanTimeout();
            if (m_webcamPreview->phoneLive()) {
                if (m_webcamPointCapturing || !m_singleWebcamScans.isEmpty()) {
                    m_webcamStatusLabel->setText(tr("Scanning… the previous part is still being identified."));
                    return false;
                }
                if (auto *fb = webcamFeedback(this)) {
                    if (ScannerPopupPrefs::confirmDuration() != 0)
                        fb->dismissChoices();
                }
                m_webcamPreview->clearFeedback();
                m_webcamPreview->capturePoint = normalized;
                m_webcamPoint = normalized;
                m_webcamPointScale = m_webcamPreview->guideScale();
                m_webcamPointArea = area;
                startPreviewScan(m_webcamPreview->displayedFrame(), true, true, false);
                return !m_singleWebcamScans.isEmpty();
            }
            if (m_webcamPreview->stillMode())
                return scanStillPhoto(true, normalized, area);
            if (!m_camera || !m_imageCapture || !m_imageCapture->isReadyForCapture()) {
                m_webcamStatusLabel->setText(!m_camera
                    ? tr("Camera is not running. Click Start and try again.")
                    : tr("Camera is not ready to take a picture — try again."));
                return false;
            }
            // Ignore clicks until the previous capture and recognition have finished.
            if (m_webcamPointCapturing || !m_singleWebcamScans.isEmpty()) {
                m_webcamStatusLabel->setText(tr("Scanning… the previous part is still being identified."));
                return false;
            }
            captureWebcamFrame(false, true);
            m_webcamPointCapturing = true;
            m_webcamPoint = normalized;
            m_webcamPointScale = m_webcamPreview->guideScale();
            m_webcamPointArea = area;
            return true;
        };
        m_webcamPreview->pointSnapRequested = [pointSnap](const QPointF &normalized) {
            return pointSnap(normalized, QRectF());
        };
        m_webcamPreview->strokeSnapRequested = [pointSnap](const QRectF &area) {
            return pointSnap(area.center(), area);
        };
        m_captureSession->setVideoSink(m_webcamPreview->videoSink());
        m_videoSink = m_webcamPreview->videoSink();
        if (m_videoSink) {
            connect(m_videoSink, &QVideoSink::videoFrameChanged, this,
                    [this](const QVideoFrame &frame) { AddPerf::count("camera_frames"); handleAutoSnapFrame(frame); });
        }
        m_captureSession->setImageCapture(m_imageCapture);

        connect(m_mediaDevices, &QMediaDevices::videoInputsChanged,
                this, &CockpitInspectorWidget::refreshWebcamDevices);
        connect(m_imageCapture, &QImageCapture::imageCaptured,
                this, [this](int captureId, const QImage &img) {
                    updateWebcamScanTimeout();
                    if (m_expiredWebcamCaptures.removeAll(captureId) > 0)
                        return;
                    m_webcamCaptureDeadline = 0;
                    m_webcamCaptureId = -1;
                    const bool cropToGuide = m_nextCaptureCropToGuide;
                    m_nextCaptureCropToGuide = false;
                    const bool pointCapture = m_webcamPointCapturing;
                    m_webcamPointCapturing = false;
                    if (!img.isNull() && m_nextCaptureIsMultiPart) {
                        processMultiPartImage(img);
                        updateWebcamScanTimeout();
                        resetShutterBadge();
                        return;
                    }
                    startPreviewScan(img, cropToGuide, pointCapture, false);
                });
        connect(m_imageCapture, &QImageCapture::readyForCaptureChanged,
                this, &CockpitInspectorWidget::onShutterCameraReady);
        connect(m_imageCapture, &QImageCapture::errorOccurred,
                this, [this](int captureId, QImageCapture::Error, const QString &errorString) {
                    if (m_expiredWebcamCaptures.removeAll(captureId) > 0)
                        return;
                    m_webcamCaptureDeadline = 0;
                    m_webcamCaptureId = -1;
                    updateWebcamScanTimeout();
                    m_webcamPointCapturing = false;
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

        m_photoControls = new QWidget(camCard);
        m_photoControls->setObjectName(u"CockpitPhotoControls"_qs);
        auto *photoRow = new QHBoxLayout(m_photoControls);
        photoRow->setContentsMargins(0, 0, 0, 0);
        photoRow->setSpacing(5);
        m_loadPhotoBtn = new QToolButton(m_photoControls);
        m_loadPhotoBtn->setObjectName(u"CockpitSmallBtn"_qs);
        m_loadPhotoBtn->setCursor(Qt::PointingHandCursor);
        m_loadPhotoBtn->setText(tr("Open…"));
        m_loadPhotoBtn->setToolTip(tr("Open an image file"));
        connect(m_loadPhotoBtn, &QToolButton::clicked, this, &CockpitInspectorWidget::loadPhotoFromDisk);
        auto *pasteBtn = new QToolButton(m_photoControls);
        pasteBtn->setObjectName(u"CockpitSmallBtn"_qs);
        pasteBtn->setProperty("photoPaste", true);
        pasteBtn->setCursor(Qt::PointingHandCursor);
        pasteBtn->setText(tr("Paste"));
        pasteBtn->setToolTip(tr("Paste an image from the clipboard (%1)").arg(
            QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText)));
        connect(pasteBtn, &QToolButton::clicked, this, &CockpitInspectorWidget::pastePhotoFromClipboard);
        for (QObject *o : { static_cast<QObject *>(m_webcamPreview), static_cast<QObject *>(m_loadPhotoBtn),
                            static_cast<QObject *>(pasteBtn), static_cast<QObject *>(m_srcPhotoBtn) })
            o->installEventFilter(this);
        photoRow->addWidget(m_loadPhotoBtn);
        photoRow->addWidget(pasteBtn);
        photoRow->addStretch(1);
        m_photoControls->hide();

        auto *snapRow = new FlowLayout(FlowLayout::HorizontalFirst, 0, 6, 5);
        snapRow->setObjectName(u"ScannerCameraBottomRow"_qs);

        // Auto-Snap removed from visible UI per user preference
        m_autoSnapBtn = new QToolButton(camCard);
        m_autoSnapBtn->hide();

        cl->setContentsMargins(6, 6, 6, 6);
        cl->setSpacing(5);
        cl->addLayout(camTopRow, 0);
        cl->addWidget(m_photoControls, 0);

        m_scannerHelpBtn = new QToolButton(camCard);
        m_scannerHelpBtn->setObjectName(u"CockpitScannerHelpBtn"_qs);
        m_scannerHelpBtn->hide();
        m_scannerHelpBtn->setText(tr("How to use"));
        m_scannerHelpBtn->setCheckable(true);
        m_scannerHelpBtn->setCursor(Qt::PointingHandCursor);
        m_scannerHelpBtn->setToolTip(tr("Show or hide instructions for using the scanner"));
        m_scannerHelpBtn->setStyleSheet(u"QToolButton { color: #e6edf3; background: transparent; border: 1px solid #30363d; border-radius: 6px; padding: 3px 8px; font-size: 12px; font-weight: 600; } QToolButton:hover, QToolButton:checked { background: #21262d; }"_qs);

        if (ScannerBoxModeEnabled) {
            auto *modeGroup = new QWidget(camCard);
            modeGroup->setObjectName(u"CockpitWebcamMode"_qs);
            modeGroup->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            auto *modeLay = new QHBoxLayout(modeGroup);
            modeLay->setContentsMargins(0, 0, 0, 0);
            modeLay->setSpacing(0);
            auto *centerModeBtn = new QToolButton(modeGroup);
            auto *pointModeBtn = new QToolButton(modeGroup);
            centerModeBtn->setObjectName(u"CockpitWebcamCenter"_qs);
            pointModeBtn->setObjectName(u"CockpitWebcamPoint"_qs);
            centerModeBtn->setText(tr("Box"));
            pointModeBtn->setText(tr("Point and click"));
            centerModeBtn->setToolTip(tr("Drag the box onto a part and let go to scan.\nClick inside the box to scan there. Resize it with the mouse wheel or by dragging a corner.\nRight-click to undo the last scan."));
            pointModeBtn->setToolTip(tr("Click a part to scan, or paint over it and let go.\nResize the box with the mouse wheel over the picture.\nRight-click to undo the last scan."));
            centerModeBtn->setStyleSheet(u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #30363d; border-top-left-radius: 6px; border-bottom-left-radius: 6px; padding: 3px 8px; font-size: 12px; font-weight: 600; } QToolButton:checked { background: #166534; border-color: #22c55e; color: #ffffff; }"_qs);
            pointModeBtn->setStyleSheet(u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #30363d; border-top-right-radius: 6px; border-bottom-right-radius: 6px; padding: 3px 8px; font-size: 12px; font-weight: 600; } QToolButton:checked { background: #166534; border-color: #22c55e; color: #ffffff; }"_qs);
            auto *modeButtons = new QButtonGroup(modeGroup);
            modeButtons->setExclusive(true);
            for (auto *b : { centerModeBtn, pointModeBtn }) {
                b->setCheckable(true);
                b->setCursor(Qt::PointingHandCursor);
                modeButtons->addButton(b);
                modeLay->addWidget(b);
            }
            (m_webcamPreview->pointMode() ? pointModeBtn : centerModeBtn)->setChecked(true);
            connect(centerModeBtn, &QToolButton::clicked, this, [this]() { m_webcamPreview->setPointMode(false); });
            connect(pointModeBtn, &QToolButton::clicked, this, [this]() { m_webcamPreview->setPointMode(true); });
            snapRow->addWidget(modeGroup);
        }


        m_webcamLockBtn = new QToolButton(camCard);
        m_webcamLockBtn->setObjectName(u"CockpitWebcamLock"_qs);
        m_webcamLockBtn->setText(tr("Lock"));
        m_webcamLockBtn->setCheckable(true);
        m_webcamLockBtn->setCursor(Qt::PointingHandCursor);
        m_webcamLockBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_webcamLockBtn->setToolTip(tr("Lock the current focus, exposure, and white balance. Turn off to return to automatic."));
        m_webcamLockBtn->setStyleSheet(u"QToolButton { color: #e6edf3; background: #21262d; border: 1px solid #30363d; border-radius: 6px; padding: 3px 8px; font-size: 12px; font-weight: 600; } QToolButton:checked { background: #166534; border-color: #22c55e; color: #ffffff; }"_qs);
        snapRow->addWidget(m_webcamLockBtn);
        m_webcamLockBtn->hide();
        connect(m_webcamLockBtn, &QToolButton::toggled, this, [this](bool locked) {
            QCamera *cam = m_camera.get();
            if (!cam || !cam->isActive()) {
                const QSignalBlocker block(m_webcamLockBtn);
                m_webcamLockBtn->setChecked(false);
                m_webcamLockBtn->setText(tr("Lock"));
                return;
            }
            const auto features = cam->supportedFeatures();
            if (locked) {
                const float focus = cam->focusDistance();
                const float exposure = cam->exposureTime();
                const int iso = cam->isoSensitivity();
                const int temperature = cam->colorTemperature();
                if (cam->isFocusModeSupported(QCamera::FocusModeManual)) {
                    cam->setFocusMode(QCamera::FocusModeManual);
                    if (features.testFlag(QCamera::Feature::FocusDistance) && focus >= 0)
                        cam->setFocusDistance(focus);
                }
                const bool manualExposure = cam->isExposureModeSupported(QCamera::ExposureManual);
                if (manualExposure)
                    cam->setExposureMode(QCamera::ExposureManual);
                if (exposure > 0 && (features.testFlag(QCamera::Feature::ManualExposureTime) || manualExposure))
                    cam->setManualExposureTime(exposure);
                if (iso > 0 && (features.testFlag(QCamera::Feature::IsoSensitivity) || manualExposure))
                    cam->setManualIsoSensitivity(iso);
                if (cam->isWhiteBalanceModeSupported(QCamera::WhiteBalanceManual) && temperature > 0) {
                    cam->setWhiteBalanceMode(QCamera::WhiteBalanceManual);
                    if (features.testFlag(QCamera::Feature::ColorTemperature))
                        cam->setColorTemperature(temperature);
                }
            } else {
                unlockWebcamSettings();
            }
            m_webcamLockBtn->setText(locked ? tr("Locked") : tr("Lock"));
            updateWebcamControls();
        });

        m_webcamControlsPanel = new QWidget(camCard);
        m_webcamControlsPanel->setObjectName(u"CockpitWebcamControls"_qs);
        auto *ctlGrid = new QGridLayout(m_webcamControlsPanel);
        ctlGrid->setContentsMargins(0, 0, 0, 0);
        ctlGrid->setHorizontalSpacing(6);
        ctlGrid->setVerticalSpacing(2);
        ctlGrid->setHorizontalSpacing(10);
        ctlGrid->setColumnStretch(0, 1);
        ctlGrid->setColumnStretch(1, 1);
        const QString ctlCss = u"QComboBox, QSlider { font-size: 11px; } QLabel { color: #8b949e; font-size: 11px; }"_qs;
        m_webcamControlsPanel->setStyleSheet(ctlCss);
        int ctlRow = 0;
        auto addCtlRow = [&](const QString &label, QWidget *field, QWidget *&rowHolder) {
            rowHolder = new QWidget(m_webcamControlsPanel);
            auto *rl = new QHBoxLayout(rowHolder);
            rl->setContentsMargins(0, 0, 0, 0);
            rl->setSpacing(4);
            auto *lab = new QLabel(label, rowHolder);
            lab->setFixedWidth(58);
            rl->addWidget(lab, 0);
            rl->addWidget(field, 1);
            ctlGrid->addWidget(rowHolder, ctlRow / 2, ctlRow % 2);
            ++ctlRow;
        };
        m_webcamZoomSlider = new QSlider(Qt::Horizontal, m_webcamControlsPanel);
        m_webcamZoomSlider->setToolTip(tr("Camera zoom"));
        addCtlRow(tr("Zoom"), m_webcamZoomSlider, m_webcamZoomRow);

        auto *focusField = new QWidget(m_webcamControlsPanel);
        auto *focusLay = new QHBoxLayout(focusField);
        focusLay->setContentsMargins(0, 0, 0, 0);
        focusLay->setSpacing(6);
        m_webcamFocusCombo = new QComboBox(focusField);
        m_webcamFocusSlider = new QSlider(Qt::Horizontal, focusField);
        m_webcamFocusSlider->setRange(0, 100);
        m_webcamFocusSlider->setToolTip(tr("Manual focus distance"));
        focusLay->addWidget(m_webcamFocusCombo, 0);
        focusLay->addWidget(m_webcamFocusSlider, 1);
        addCtlRow(tr("Focus"), focusField, m_webcamFocusRow);

        m_webcamExposureSlider = new QSlider(Qt::Horizontal, m_webcamControlsPanel);
        m_webcamExposureSlider->setRange(-20, 20);
        m_webcamExposureSlider->setToolTip(tr("Exposure compensation"));
        addCtlRow(tr("Exposure"), m_webcamExposureSlider, m_webcamExposureRow);

        m_webcamWbCombo = new QComboBox(m_webcamControlsPanel);
        m_webcamWbCombo->setToolTip(tr("White balance"));
        addCtlRow(tr("White bal."), m_webcamWbCombo, m_webcamWbRow);

        auto *resetBtn = new QPushButton(tr("Reset"), m_webcamControlsPanel);
        resetBtn->setObjectName(u"CockpitSecondaryBtn"_qs);
        resetBtn->setCursor(Qt::PointingHandCursor);
        resetBtn->setToolTip(tr("Put the camera controls back to their defaults"));
        connect(resetBtn, &QPushButton::clicked, this, [this]() { resetWebcamControls(); });
        ctlGrid->addWidget(resetBtn, (ctlRow + 1) / 2, 1, Qt::AlignRight);
        m_webcamControlsNote = new QLabel(tr("This camera does not offer zoom, focus, exposure, or white balance controls."), m_webcamControlsPanel);
        m_webcamControlsNote->setObjectName(u"CockpitMutedSmall"_qs);
        m_webcamControlsNote->setWordWrap(true);
        ctlGrid->addWidget(m_webcamControlsNote, (ctlRow + 1) / 2 + 1, 0, 1, 2);

        m_webcamControlsPanel->hide();

        connect(m_webcamZoomSlider, &QSlider::valueChanged, this, [this](int v) {
            if (m_camera)
                m_camera->setZoomFactor(float(v) / 100.0f);
        });
        connect(m_webcamFocusCombo, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!m_camera || m_webcamFocusCombo->count() == 0)
                return;
            const auto mode = QCamera::FocusMode(m_webcamFocusCombo->currentData().toInt());
            m_camera->setFocusMode(mode);
            const bool manual = (mode == QCamera::FocusModeManual)
                    && m_camera->supportedFeatures().testFlag(QCamera::Feature::FocusDistance);
            m_webcamFocusSlider->setEnabled(manual);
        });
        connect(m_webcamFocusSlider, &QSlider::valueChanged, this, [this](int v) {
            if (m_camera && m_camera->focusMode() == QCamera::FocusModeManual)
                m_camera->setFocusDistance(float(v) / 100.0f);
        });
        connect(m_webcamExposureSlider, &QSlider::valueChanged, this, [this](int v) {
            if (m_camera)
                m_camera->setExposureCompensation(float(v) / 10.0f);
        });
        connect(m_webcamWbCombo, &QComboBox::currentIndexChanged, this, [this](int) {
            if (m_camera && m_webcamWbCombo->count() > 0)
                m_camera->setWhiteBalanceMode(QCamera::WhiteBalanceMode(m_webcamWbCombo->currentData().toInt()));
        });
        updateWebcamControls();

        cl->addWidget(m_webcamPreview, 1);
        m_webcamPointHint = new QLabel(tr("Click a part to scan, or paint over it and let go."), camCard);
        m_webcamPointHint->setObjectName(u"CockpitMutedSmall"_qs);
        m_webcamPointHint->setWordWrap(false);
        m_webcamPointHint->setAccessibleName(m_webcamPointHint->text());
        cl->addWidget(m_webcamPointHint, 0);
        m_webcamPreview->modeChanged = [this](bool point) {
            m_webcamPointHint->setVisible(point && !Config::inst()->value(u"Scanner/WebcamPointHintDone"_qs, false).toBool());
        };
        m_webcamPreview->modeChanged(m_webcamPreview->pointMode());
        auto *help = new QTextBrowser(camCard);
        help->setObjectName(u"CockpitScannerHelp"_qs);
        help->setHtml(CockpitHelpController::scannerInstructionsHtml());
        help->setOpenLinks(false);
        help->setFocusPolicy(Qt::NoFocus);
        help->setFixedHeight(170);
        help->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        help->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        help->setStyleSheet(u"QTextBrowser { color: #e6edf3; background: #161b22; border: 1px solid #30363d; border-radius: 6px; padding: 4px 6px; font-size: 12px; }"_qs);
        help->setAccessibleName(tr("Scanner instructions"));
        m_scannerHelpPanel = help;
        help->hide();
        auto *helpSync = new ScannerPanelVisibilitySync(m_scannerHelpPanel, m_scannerHelpBtn);
        helpSync->setObjectName(u"ScannerHelpVisibilitySync"_qs);
        helpSync->changed = [this](bool) {
            if (!m_destroying)
                fitScanSourceStack();
        };
        connect(m_scannerHelpBtn, &QToolButton::toggled, this, [this, helpSync](bool on) {
            helpSync->setOpen(on);
            fitScanSourceStack();
        });
        connect(m_scannerHelpBtn, &QToolButton::clicked, this, [this, helpSync](bool on) {
            const QVariant before = m_scannerHelpBtn->property("scannerPanelWasOpen");
            m_scannerHelpBtn->setProperty("scannerPanelWasOpen", QVariant());
            helpSync->setOpen(before.isValid() ? !before.toBool() : on);
        });
        cl->addWidget(help, 0);
        cl->addLayout(snapRow, 0);
        // Lock lives with the camera settings.
        if (snapRow->indexOf(m_webcamLockBtn) >= 0) {
            QLayoutItem *item = snapRow->takeAt(snapRow->indexOf(m_webcamLockBtn));
            delete item;
        }
        m_webcamLockBtn->setParent(m_webcamControlsPanel);
        ctlGrid->addWidget(m_webcamLockBtn, (ctlRow + 1) / 2, 0, Qt::AlignLeft);
        updateWebcamControls();
        cl->addWidget(m_webcamControlsPanel, 0);
        auto *feedback = new WebcamFeedback(this, m_webcamPreview, m_webcamStatusLabel, camCard);
        feedback->currentModel = [this]() -> DocumentModel * { return m_view ? m_view->model() : nullptr; };
        feedback->currentView = [this]() -> View * { return m_view; };
        feedback->setDatabaseCheck([this]() { return !m_destroying && !isDatabaseResetting(); });
        m_webcamPreview->databaseReady = [this]() { return !m_destroying && !isDatabaseResetting(); };
        auto *webcamStatusRow = new QHBoxLayout();
        webcamStatusRow->setContentsMargins(0, 0, 0, 0);
        webcamStatusRow->setSpacing(4);
        webcamStatusRow->addWidget(m_webcamStatusLabel, 1);
        cl->addLayout(webcamStatusRow, 0);
        refreshWebcamDevices();
        if (auto *webcamCard = dynamic_cast<WebcamCard *>(camCard))
            webcamCard->syncMinimumSize();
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
        pl->setContentsMargins(8, 4, 8, 4);
        pl->setSpacing(2);
        pl->addLayout(statusRow);
        pl->addWidget(m_phoneQrLabel, 0, Qt::AlignCenter);
        pl->addWidget(m_phoneStatusDetail);
#if defined(BS_HAS_PHONE_CAMERA) && defined(BS_HAS_QT_MULTIMEDIA)
        auto *previewToggle = new QToolButton(phoneCard);
        previewToggle->setObjectName(u"ScannerPhonePreviewToggle"_qs);
        previewToggle->setAutoRaise(true);
        previewToggle->setText(tr("Local Wi-Fi photo and live feed (separate QR)"));
        previewToggle->setCheckable(true);
        previewToggle->setCursor(Qt::PointingHandCursor);
        previewToggle->setToolTip(tr("Show a separate local Wi-Fi connection for previewing phone photos. It does not add scanned parts automatically."));
        pl->addWidget(previewToggle, 0, Qt::AlignLeft);

        auto *previewPanel = new QWidget(phoneCard);
        previewPanel->setObjectName(u"ScannerPhonePreviewPanel"_qs);
        auto *previewLayout = new QVBoxLayout(previewPanel);
        previewLayout->setContentsMargins(0, 0, 0, 0);
        previewLayout->setSpacing(4);
        auto *previewInfo = new QLabel(tr("This separate connection is only for displaying photos or a live feed. To add parts automatically, use Connect Phone (QR) above."), previewPanel);
        previewInfo->setWordWrap(true);
        previewLayout->addWidget(previewInfo);
        auto *previewQr = new QLabel(previewPanel);
        previewQr->setObjectName(u"ScannerPhonePreviewQr"_qs);
        previewQr->setAlignment(Qt::AlignCenter);
        previewQr->setStyleSheet(u"background: #ffffff; border-radius: 8px; padding: 6px;"_qs);
        previewLayout->addWidget(previewQr, 0, Qt::AlignCenter);
        auto *previewStatus = new QLabel(previewPanel);
        previewStatus->setObjectName(u"ScannerPhonePreviewStatus"_qs);
        previewStatus->setWordWrap(true);
        previewLayout->addWidget(previewStatus);

        auto *previewButtons = new QHBoxLayout();
        auto *resume = new QPushButton(tr("Show received image"), previewPanel);
        resume->setObjectName(u"ScannerPhoneResumeBtn"_qs);
        resume->setCursor(Qt::PointingHandCursor);
        resume->setToolTip(tr("Return to the last photo or live feed received from the Scanner phone"));
        previewButtons->addWidget(resume);
        auto *stopPreview = new QPushButton(tr("Disconnect photo and live feed"), previewPanel);
        previewButtons->addWidget(stopPreview);
        previewButtons->addStretch(1);
        previewLayout->addLayout(previewButtons);
        pl->addWidget(previewPanel);
        previewPanel->hide();

        connect(resume, &QPushButton::clicked, this, [this]() { showScannerPhoneImage(QImage(), false); });
        connect(previewToggle, &QToolButton::toggled, this, [this, previewPanel, previewQr, previewStatus](bool on) {
            if (on) {
                auto *server = ensureScannerPhoneServer();
                if (server) {
                    server->setProperty("scannerQrStarted", true);
                    if (server->isListening()) {
                        QUrl u = server->url();
                        QUrlQuery query(u);
                        query.addQueryItem(u"mode"_qs, u"scanner"_qs);
                        u.setQuery(query);
                        previewQr->setPixmap(QPixmap::fromImage(Scanner::qrCodeImage(u.toString(), 148)));
                        previewQr->show();
                    } else {
                        previewQr->hide();
                    }
                    previewStatus->setText(server->property("scannerStatus").toString());
                }
            }
            previewPanel->setVisible(on);
        });
        connect(stopPreview, &QPushButton::clicked, this, [this, previewToggle]() {
            if (auto *server = scannerPhoneServer(this)) {
                server->stop();
                server->setObjectName(QString());
                server->deleteLater();
            }
            previewToggle->setChecked(false);
        });
        auto *previewTimer = new QTimer(previewPanel);
        previewTimer->setInterval(500);
        connect(previewTimer, &QTimer::timeout, previewPanel, [this, previewPanel, previewStatus]() {
            if (previewPanel->isVisible()) {
                if (auto *server = scannerPhoneServer(this))
                    previewStatus->setText(server->property("scannerStatus").toString());
            }
        });
        previewTimer->start();
#endif
        m_scanSourceStack->addWidget(phoneCard);
    }

    // --- Legacy multi-part list, created only when multi-part scanning is restored ---
    if (MultiPartScanEnabled) {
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
    m_scanSource = SourcePhone;
    connect(m_scanSourceGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setScanSource(ScanSource(id));
#if defined(BS_HAS_QT_MULTIMEDIA)
        if (id == SourcePhone && m_webcamPreview && m_webcamPreview->phoneLive()) {
            m_webcamPreview->setPhoneLive(false);
            m_scanSourceStack->setCurrentIndex(SourcePhone);
            updatePhonePanel();
            fitScanSourceStack();
        }
#endif
#if defined(BS_HAS_QT_MULTIMEDIA)
        if (id == SourcePhoto && m_webcamPreview)
            m_webcamPreview->setFocus(Qt::OtherFocusReason);
#endif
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
    auto *wideController = new ScannerWideController(scroll, m_scannerPageLayout, m_scannerControlsPanel,
        m_scanSourceStack, { m_srcWebcamBtn, m_srcPhoneBtn, m_srcPhotoBtn });
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (auto *card = qobject_cast<QFrame *>(m_scanSourceStack->widget(SourceWebcam))) {
        QHBoxLayout *cameraTop = nullptr;
        FlowLayout *cameraBottom = nullptr;
        for (int i = 0; i < card->layout()->count(); ++i) {
            QLayoutItem *item = card->layout()->itemAt(i);
            QLayout *child = item ? item->layout() : nullptr;
            if (!child)
                continue;
            if (child->indexOf(m_webcamCombo) >= 0)
                cameraTop = qobject_cast<QHBoxLayout *>(child);
            else if (child->objectName() == u"ScannerCameraBottomRow"_qs)
                cameraBottom = dynamic_cast<FlowLayout *>(child);
        }
        if (cameraTop && cameraBottom)
            wideController->setWebcam(card, cameraTop, cameraBottom, m_webcamCombo, m_webcamToggleBtn, m_webcamStatusLabel,
                                      nullptr);
    }
#endif


#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_webcamPreview) {
        QWidget *header = m_scannerControlsPanel;
        QLayout *top = header->layout();
        const QString css =
            u"QWidget[scannerTopGroup=\"true\"] { border-left: 1px solid #30363d; }"_qs
            + u"QToolButton { color: #e6edf3; background: transparent; border: 1px solid #30363d; border-radius: 4px; padding: 1px 3px; font-size: 11px; font-weight: 600; }"_qs
            + u"QToolButton:hover { background: #21262d; }"_qs
            + u"QToolButton:checked { background: #166534; border-color: #22c55e; }"_qs
            + u"QToolButton:disabled { color: #6e7681; }"_qs;
        auto group = [header, top, css](const QString &name) {
            auto *w = new QWidget(header);
            w->setObjectName(name);
            w->setProperty("scannerTopGroup", true);
            w->setAttribute(Qt::WA_StyledBackground);
            w->setStyleSheet(css);
            w->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            auto *l = new QHBoxLayout(w);
            l->setContentsMargins(3, 0, 0, 0);
            l->setSpacing(2);
            top->addWidget(w);
            return w;
        };
        auto button = [](QWidget *parent, const QString &name, const QString &text,
                         const QString &tip, bool checkable = false) {
            auto *b = new QToolButton(parent);
            b->setObjectName(name);
            b->setText(text);
            b->setToolTip(tip);
            b->setAccessibleName(text);
            b->setCheckable(checkable);
            b->setCursor(Qt::PointingHandCursor);
            b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            parent->layout()->addWidget(b);
            return b;
        };
        auto slider = [](QWidget *parent, const QString &name, int min, int max, const QString &tip,
                         QLabel **text) {
            auto *box = new QWidget(parent);
            auto *l = new QHBoxLayout(box);
            l->setContentsMargins(0, 0, 0, 0);
            l->setSpacing(2);
            *text = new QLabel(box);
            (*text)->setFixedWidth(name == u"ScannerTopZoom"_qs ? 30 : 28);
            QFont f = (*text)->font();
            f.setPixelSize(10);
            (*text)->setFont(f);
            auto *icon = new QLabel(box);
            const QString kind = name == u"ScannerTopZoom"_qs ? u"zoom"_qs : u"brush"_qs;
            icon->setProperty("scannerIconKind", kind);
            icon->setPixmap(scannerCompactIcon(kind).pixmap(12, 12));
            icon->setFixedSize(13, 14);
            icon->setToolTip(tip);
            l->addWidget(icon);
            auto *sl = new QSlider(Qt::Horizontal, box);
            sl->setObjectName(name);
            sl->setRange(min, max);
            sl->setFixedWidth(42);
            sl->setStyleSheet(u"QSlider { min-height: 16px; max-height: 18px; }"_qs
                + u"QSlider::groove:horizontal { height: 3px; background: #475569; border-radius: 1px; }"_qs
                + u"QSlider::handle:horizontal { background: #e6edf3; width: 9px; margin: -3px 0; border-radius: 4px; }"_qs);
            sl->setFocusPolicy(Qt::StrongFocus);
            sl->setToolTip(tip);
            sl->setAccessibleName(tip);
            (*text)->setToolTip(tip);
            l->addWidget(*text);
            l->addWidget(sl);
            parent->layout()->addWidget(box);
            return sl;
        };

        // Scan workflow first; original controls remain in their existing places.
        auto *scanGroup = group(u"ScannerTopScanGroup"_qs);
        auto *drawerBtn = button(scanGroup, u"ScannerTopDrawer"_qs, tr("Drawer"),
                                 
#if defined(Q_OS_MACOS)
                                 tr("Scan a drawer barcode or QR code continuously. Click either camera picture to read it now.")
#else
                                 tr("Scan drawer barcodes continuously. Click either camera picture to read it now.")
#endif
                                 );
        auto topDrawer = std::make_shared<QPointer<QDialog>>();
        connect(drawerBtn, &QPushButton::clicked, this, [this, topDrawer]() {
            if (*topDrawer) {
                (*topDrawer)->raise();
                (*topDrawer)->activateWindow();
                return;
            }
            auto *dlg = new QDialog(m_scannerControlsPanel->window(), Qt::Tool);
            dlg->setObjectName(u"ScannerNextDrawerDialog"_qs);
            dlg->setWindowTitle(tr("Scan Drawer"));
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->setModal(false);
            dlg->setStyleSheet(u"QDialog { background: #1c2128; color: #e6edf3; } QLabel { color: #e6edf3; }"_qs);
            auto *lay = new QVBoxLayout(dlg);
            const QPointer<QDialog> guard(dlg);
            auto *box = new DrawerScanBox(dlg, [this](const QString &code) {
                if (m_quickAddBar)
                    m_quickAddBar->applyScannedDrawer(code);
                else if (m_view)
                    m_view->setActiveDrawer(code);
            });
            box->cancelled = [guard]() {
                if (guard)
                    QTimer::singleShot(0, guard.data(), &QDialog::close);
            };
            s_scannerInspector = this;
            lay->addWidget(box);
            *topDrawer = dlg;
            dlg->move(m_scannerControlsPanel->mapToGlobal(QPoint(8, m_scannerControlsPanel->height() + 4)));
            dlg->show();
            box->start();
        });

        auto *undoBtn = button(scanGroup, u"ScannerTopUndo"_qs, tr("Undo"),
                               tr("Undo the last part added by the Scanner. Right-click in the preview does the same."));
        connect(undoBtn, &QPushButton::clicked, this, [this]() {
            if (m_webcamPreview->undoRequested)
                m_webcamPreview->undoRequested(QRectF(m_webcamPreview->rect()).center());
        });

        auto *editGroup = group(u"ScannerTopBrushGroup"_qs);
        QLabel *brushText = nullptr;
        auto *brush = slider(editGroup, u"ScannerTopBrush"_qs,
                             qRound(WebcamGuideMinScale * 100), qRound(WebcamGuideMaxScale * 100),
                             tr("Brush size. Scroll over the preview without a modifier key to resize the green box."),
                             &brushText);
        auto *brushSave = new QTimer(brush);
        brushSave->setSingleShot(true);
        brushSave->setInterval(250);
        connect(brushSave, &QTimer::timeout, this, [this]() {
            m_webcamPreview->setGuideScale(m_webcamPreview->guideScale(), true);
        });
        connect(brush, &QSlider::valueChanged, this, [this, brushSave](int value) {
            m_webcamPreview->setGuideScale(value / 100.0, false);
            brushSave->start();
        });

        auto *colorBtn = button(editGroup, u"ScannerTopColorLock"_qs, tr("Color"),
                                tr("Lock the color of the last scanned part. Click again to unlock."), true);
        // Set ScannerTopColorLockEnabled to false to remove only the top-row Color Lock button.
        colorBtn->setVisible(ScannerTopColorLockEnabled);
        connect(colorBtn, &QPushButton::clicked, this, [this, colorBtn](bool on) {
            if (!m_view || isDatabaseResetting()) {
                colorBtn->setChecked(false);
                return;
            }
            if (m_view->isColorLockEnabled()) {
                m_view->setColorLock(false);
            } else if (on) {
                const BrickLink::Color *color = nullptr;
                BrickLink::Lot *last = m_view->lastAddedLot();
                if (last && m_view->model() && m_view->model()->lots().contains(last))
                    color = last->color();
                if ((!color || color->id() == 0) && m_quickAddBar)
                    color = m_quickAddBar->currentColor();
                if (color && color->id() != 0)
                    m_view->setColorLock(true, color);
                else if (m_webcamStatusLabel)
                    m_webcamStatusLabel->setText(tr("Scan a colored part first, then use Color Lock."));
            }
            colorBtn->setChecked(m_view->isColorLockEnabled());
        });

        auto *autoGroup = group(u"ScannerTopAutoThresholdGroup"_qs);
        autoGroup->layout()->addWidget(
            ScanScores::createControl(autoGroup, u"ScannerTopAutoThreshold"_qs));

        auto *viewGroup = group(u"ScannerTopViewGroup"_qs);
        QLabel *zoomText = nullptr;
        auto *zoom = slider(viewGroup, u"ScannerTopZoom"_qs, 100, 600,
                            tr("Zoom the preview from 1× to 6×. Shift + scroll over the preview. Double-click the preview to reset."),
                            &zoomText);
        connect(zoom, &QSlider::valueChanged, this, [this](int value) {
            m_webcamPreview->setViewZoom(value / 100.0, QRectF(m_webcamPreview->rect()).center());
        });
        auto *fill = button(viewGroup, u"ScannerTopFitFill"_qs, tr("Fit"),
                            tr("Switch between Fit (whole picture) and Fill (crop to fill the panel). Pan a zoomed picture with the scrollbars, middle-drag, or Space + drag."),
                            true);
        connect(fill, &QToolButton::clicked, this, [this, fill](bool) {
            const bool on = !m_webcamPreview->fillMode();
            m_webcamPreview->setFillMode(on);
            fill->setChecked(on);
            fill->setText(on ? tr("Fill") : tr("Fit"));
        });

        auto *helpGroup = group(u"ScannerTopHelpGroup"_qs);
        auto *helpTop = button(helpGroup, u"ScannerTopHelp"_qs, tr("Help"),
                               tr("Show or hide Scanner instructions. Click to toggle."), true);
        if (m_scannerHelpBtn) {
            auto *oldHelp = m_scannerHelpBtn;
            m_scannerHelpBtn = helpTop;
            if (m_scannerHelpPanel) {
                auto *sync = static_cast<ScannerPanelVisibilitySync *>(
                    m_scannerHelpPanel->findChild<QObject *>(u"ScannerHelpVisibilitySync"_qs, Qt::FindDirectChildrenOnly));
                if (sync)
                    sync->replaceButton(helpTop);
            }
            delete oldHelp;
        } else {
            m_scannerHelpBtn = helpTop;
        }
        connect(helpTop, &QToolButton::clicked, this, [this, helpTop](bool) {
            if (scanSource() == SourcePhone)
                setScanSource(SourceWebcam);
            if (!m_scannerHelpPanel)
                return;
            const bool show = m_scannerHelpPanel->isHidden();
            m_scannerHelpPanel->setVisible(show);
            if (m_scannerHelpBtn)
                m_scannerHelpBtn->setChecked(show);
            helpTop->setChecked(show);
            fitScanSourceStack();
        });

        colorBtn->setAccessibleName(tr("Color Lock"));
        helpTop->setAccessibleName(tr("How to use"));
        const QList<QPair<QToolButton *, QString>> compactIcons {
            { drawerBtn, u"drawer"_qs }, { undoBtn, u"undo"_qs }, { colorBtn, u"color"_qs },
            { fill, u"fit"_qs }, { helpTop, u"help"_qs }
        };
        for (const auto &entry : compactIcons) {
            entry.first->setProperty("scannerIconKind", entry.second);
            entry.first->setIcon(scannerCompactIcon(entry.second));
            // These controls also work before the camera starts.
            entry.first->setEnabled(true);
            entry.first->setIconSize(QSize(12, 12));
            entry.first->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            entry.first->setFixedHeight(22);
        }
        for (auto *source : { m_srcWebcamBtn, m_srcPhoneBtn, m_srcPhotoBtn }) {
            const QString kind = source == m_srcWebcamBtn ? u"camera"_qs
                                 : source == m_srcPhoneBtn ? u"phone"_qs : u"photo"_qs;
            source->setProperty("scannerIconKind", kind);
            source->setIcon(scannerCompactIcon(kind));
            source->setEnabled(true);
            source->setIconSize(QSize(12, 12));
            source->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            source->setFixedHeight(22);
        }
        if (m_webcamCombo) {
            m_webcamCombo->setMinimumWidth(72);
            m_webcamCombo->setMaximumWidth(130);
            m_webcamCombo->setMinimumContentsLength(5);
            QFont f = m_webcamCombo->font();
            f.setPixelSize(11);
            m_webcamCombo->setFont(f);
            m_webcamCombo->setFixedHeight(22);
        }
        if (m_webcamToggleBtn) {
            m_webcamToggleBtn->setStyleSheet(m_webcamToggleBtn->styleSheet()
                + u"QPushButton#CockpitPrimaryBtn { padding: 1px 5px; font-size: 11px; min-height: 18px; }"_qs);
            m_webcamToggleBtn->setFixedHeight(22);
        }

        applyScannerHeaderTheme(header);
        auto syncTop = [this, header, drawerBtn, brush, brushText, colorBtn, zoom, zoomText, fill,
                        helpTop]() {
            AddPerf::count("sync_top");
            if (m_destroying || !m_webcamPreview)
                return;
            applyScannerHeaderTheme(header);
            const bool hasDrawer = m_view && !m_view->activeDrawer().isEmpty();
            const QString drawerText = hasDrawer ? tr("Next") : tr("Drawer");
            if (drawerBtn->text() != drawerText)
                drawerBtn->setText(drawerText);
            drawerBtn->setAccessibleName(hasDrawer ? tr("Scan Next Drawer") : tr("Scan Drawer"));
            {
                const QSignalBlocker b(brush);
                brush->setValue(qRound(m_webcamPreview->guideScale() * 100));
                brushText->setText(tr("%1%").arg(qRound(m_webcamPreview->guideScale() * 100)));
            }
            {
                const QSignalBlocker b(zoom);
                if (!zoom->isSliderDown())
                    zoom->setValue(qRound(m_webcamPreview->viewZoom() * 100));
                zoomText->setText(tr("%1×").arg(QString::number(m_webcamPreview->viewZoom(), 'f', 1)));
            }
            const bool frame = !m_webcamPreview->displayedFrame().isNull();
            zoom->setEnabled(frame);
            fill->setChecked(m_webcamPreview->fillMode());
            fill->setText(m_webcamPreview->fillMode() ? tr("Fill") : tr("Fit"));
            const bool locked = m_view && m_view->isColorLockEnabled();
            colorBtn->setChecked(locked);
            if (locked && !isDatabaseResetting()) {
                colorBtn->setToolTip(tr("Color Lock: %1. Click to unlock.").arg(m_view->lockedColor()->name()));
            } else {
                colorBtn->setToolTip(tr("Lock the color of the last scanned part. Click again to unlock."));
            }
            if (m_scannerHelpPanel) {
                const bool open = !m_scannerHelpPanel->isHidden();
                helpTop->setChecked(open);
                if (m_scannerHelpBtn && m_scannerHelpBtn->isChecked() != open)
                    m_scannerHelpBtn->setChecked(open);
            }
        };
        auto bindPanel = [header, syncTop](QWidget *panel, QToolButton *original, QToolButton *copy) {
            if (!panel || !original)
                return;
            auto syncCopy = [panel, copy]() {
                const QSignalBlocker blocker(copy);
                copy->setChecked(!panel->isHidden());
            };
            connect(original, &QToolButton::toggled, copy, [syncCopy](bool) { syncCopy(); });
            auto *filter = new ScannerPanelCallback(panel, [syncTop, syncCopy]() {
                syncCopy();
                syncTop();
            });
            Q_UNUSED(filter);
        };
        bindPanel(m_scannerHelpPanel, m_scannerHelpBtn, helpTop);
        auto *topTimer = new QTimer(header);
        topTimer->setInterval(150);
        connect(topTimer, &QTimer::timeout, header, [header, syncTop]() {
            if (header->isVisible())
                syncTop();
        });
        topTimer->start();
        syncTop();
    }
#endif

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
    connect(m_pictureWidget, &PictureWidget::prefer3DChosen, this, [](bool prefer3D) {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/Prefer3D"_qs, prefer3D);
    });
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
            padding: 2px 4px;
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
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_scannerControlsPanel
            && m_scannerControlsPanel->findChild<QToolButton *>(u"ScannerTopHelp"_qs))
        applyScannerHeaderTheme(m_scannerControlsPanel);
#endif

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
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (view != m_view) {
        if (auto *fb = webcamFeedback(this))
            fb->clearTransient();
    }
#endif
    disconnectModel();
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    if (m_quickAddBar)
        disconnect(m_quickAddBar, nullptr, this, nullptr);

    m_view = view;
    m_quickAddBar = quickAddBar;
    s_scannerInspector = this;

    if (m_view) {
        m_model = m_view->model();
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &) { scheduleRefreshAnalytics(); });
#if defined(BS_HAS_QT_MULTIMEDIA)
        // Also dismiss the first-use hint when Auto-Add is off and the user adds the part manually.
        connect(m_view, &View::lotAdded, this, [this](BrickLink::Lot *lot) {
            if (!m_webcamPointHintItem.isEmpty() && lot && lot->item()
                    && QString::fromLatin1(lot->item()->id()) == m_webcamPointHintItem)
                finishWebcamPointHint();
        });
#endif
        if (m_model) {
            auto sched = [this]() { scheduleRefreshAnalytics(); };
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsInserted, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::rowsRemoved, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::dataChanged, this, sched));
            m_modelConns.append(connect(m_model, &QAbstractItemModel::modelReset, this, sched));
        }
    }

    if (m_view)
        m_view->setProperty("FlyUpListener", m_quickAddBar != nullptr);

    if (m_quickAddBar) {
        connect(m_quickAddBar, &QuickAddBar::cameraScanRecorded, this,
                [this](const BrickLink::Item *item, const BrickLink::Color *color,
                       const QImage &photo, double, BrickLink::Lot *lot) {
            if (!m_view)
                return;
            const bool deferred = m_view->property("FlyUpDeferredScroll").toBool();
            m_view->setProperty("FlyUpPreparing", 0);
            m_view->setProperty("FlyUpDeferredScroll", false);
            if (m_view->preserveViewWhileEditing())
                return;
            DocumentModel *model = m_view->model();
            QTableView *table = m_view->tableView();
            if (!model || !table || !lot || !model->lots().contains(lot))
                return;
            QWidget *source = m_scannerPanel ? m_scannerPanel : static_cast<QWidget *>(this);
            QPoint start = source->mapToGlobal(source->rect().center());
#if defined(BS_HAS_QT_MULTIMEDIA)
            if (m_webcamPreview && m_webcamPreview->isVisible()) {
                const auto *entry = ScanScores::find(ScanScores::state().current);
                const QPointF normalized = entry && entry->hasLocation
                        ? QPointF(entry->locationX, entry->locationY) : QPointF(0.5, 0.5);
                start = m_webcamPreview->mapToGlobal(m_webcamPreview->choicePointOnWidget(normalized).toPoint());
            }
#endif
            if (!m_view->isCockpitMode() || !ScanFlyUp::enabled() || !table->isVisible()
                    || !source->isVisible() || isDatabaseResetting()) {
                if (deferred) {
                    const QModelIndex idx = ScanFlyUp::rowIndex(table, model, lot);
                    if (idx.isValid())
                        table->scrollTo(idx, QAbstractItemView::PositionAtCenter);
                }
                return;
            }
            QImage image;
            if (item && BrickLink::core() && BrickLink::core()->pictureCache()) {
                auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
                if (pic && pic->isValid())
                    image = pic->image();
            }
            if (image.isNull())
                image = photo;
            QPixmap pixmap;
            if (!image.isNull())
                pixmap = QPixmap::fromImage(image.scaled(QSize(64, 64), Qt::KeepAspectRatio, Qt::SmoothTransformation));
            if (auto *overlay = ScanFlyUp::overlayFor(this))
                overlay->add(m_view, table, model, lot, pixmap, start);
        });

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
                    if (!property("phonePanelUpdatePending").toBool()) {
                        setProperty("phonePanelUpdatePending", true);
                        QTimer::singleShot(0, this, [this]() {
                            setProperty("phonePanelUpdatePending", false);
                            updatePhonePanel();
                        });
                    }
                });
        connect(m_quickAddBar, &QuickAddBar::phonePhotoReceived, this,
                [this](const QImage &img, bool *handled) {
            if (m_view && m_view->isCockpitMode() && currentTab() == TabScan
                    && scanSource() == SourcePhoto && !img.isNull()) {
#if defined(BS_HAS_QT_MULTIMEDIA)
                if (handled)
                    *handled = true;
                showStillPhoto(img);
#else
                if (handled)
                    *handled = true;
                processMultiPartImage(img);
#endif
            }
        });
        connect(m_quickAddBar, &QuickAddBar::phoneStillPhotoReceived, this, [this](const QImage &img) {
#if defined(BS_HAS_QT_MULTIMEDIA)
            setScanSource(SourcePhoto);
            showStillPhoto(img);
            if (currentTab() != TabScan)
                setCurrentTab(TabScan);
#else
            Q_UNUSED(img);
#endif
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
            if (m_view && lot && m_view->isCockpitMode() && !m_view->preserveViewWhileEditing())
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
        const bool grow = current && (i == SourceWebcam);
        w->setSizePolicy(QSizePolicy::Preferred,
                         !current ? QSizePolicy::Ignored : (grow ? QSizePolicy::Expanding : QSizePolicy::Preferred));
    }
    // The webcam preview grows with the Scanner window; other sources keep their natural height.
    const bool webcam = (m_scanSourceStack->currentIndex() == SourceWebcam);
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (auto *card = dynamic_cast<WebcamCard *>(m_scanSourceStack->widget(SourceWebcam)))
        card->setActive(webcam);
    // Hidden sources shouldn't force the webcam card wider than the dock.
    for (int i = 0; i < m_scanSourceStack->count(); ++i) {
        if (QWidget *w = m_scanSourceStack->widget(i))
            w->setSizePolicy((webcam && i != SourceWebcam) ? QSizePolicy::Ignored : QSizePolicy::Preferred,
                             w->sizePolicy().verticalPolicy());
    }
#endif
    m_scanSourceStack->setSizePolicy(QSizePolicy::Expanding, webcam ? QSizePolicy::Expanding : QSizePolicy::Maximum);
    m_scanSourceStack->updateGeometry();
    if (auto *lay = m_scanSourceStack->parentWidget() ? m_scanSourceStack->parentWidget()->layout() : nullptr) {
        if (auto *box = qobject_cast<QBoxLayout *>(lay))
            box->setStretchFactor(m_scanSourceStack, webcam ? 100 : 0);
        lay->invalidate();
    }
}


#if defined(BS_HAS_PHONE_CAMERA) && defined(BS_HAS_QT_MULTIMEDIA)
Scanner::PhoneCameraServer *CockpitInspectorWidget::ensureScannerPhoneServer()
{
    auto *server = scannerPhoneServer(this);
    if (!server) {
        server = new Scanner::PhoneCameraServer(this);
        server->setObjectName(u"ScannerPhoneServer"_qs);
        auto *memory = new PhoneSessionMemory(server,
            [this]() -> View * { return m_view.data(); },
            [this]() -> CockpitInspectorWidget * { return m_destroying ? nullptr : this; },
            [server](const QString &drawer) { server->setActiveDrawer(drawer); });
        QPointer<PhoneSessionMemory> guarded(memory);
        server->setSessionHandler([guarded](const QString &op, const QString &key, const QJsonObject &patch) {
            return guarded ? guarded->handle(op, key, patch) : QJsonObject();
        });
        server->enableFastPhoneScans([]() { });
        connect(server, &Scanner::PhoneCameraServer::clientConnected, this, [this, server]() {
            server->setProperty("scannerConnected", true);
            server->setProperty("scannerStatus", tr("Scanner phone connected. Send a photo to click parts on it."));
            updatePhonePanel();
        });
        auto still = [this, server](const QImage &image) {
            if (m_destroying || image.isNull())
                return;
            server->setProperty("scannerStatus", tr("Photo received."));
            showScannerPhoneImage(image, false);
        };
        connect(server, &Scanner::PhoneCameraServer::stillPhotoReceived, this, still);
        // Existing phone-page captures sent through this separate connection also become stills.
        connect(server, &Scanner::PhoneCameraServer::imageReceived, this, still);
        connect(server, &Scanner::PhoneCameraServer::imageWithFallbackReceived, this,
                [still](const QImage &image, const QImage &full) { still(full.isNull() ? image : full); });
        connect(server, &Scanner::PhoneCameraServer::clientImageReceived, this,
                [still](const QImage &image, const QImage &full, const QString &, bool) {
                    still(full.isNull() ? image : full);
                });
        connect(server, &Scanner::PhoneCameraServer::liveFrameReceived, this, [this, server](const QImage &image) {
            if (m_destroying || image.isNull() || !m_webcamPreview)
                return;
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const qint64 previous = server->property("scannerLastLive").toLongLong();
            server->setProperty("scannerLastLive", now);
            if (m_scanSource == SourcePhone && m_webcamPreview->phoneLive()) {
                m_webcamPreview->setPhoneLive(true, image);
            } else if (m_scanSource == SourcePhone || now - previous > 2000) {
                showScannerPhoneImage(image, true);
            }
            m_scannerPhoneLiveFrame = image;
        });
    }
    if (!server->isListening()) {
        if (server->start()) {
            server->setProperty("scannerStatus", tr("Scan this code with your phone to pair it with the Scanner."));
        } else {
            server->setProperty("scannerStatus", server->lastError().isEmpty()
                                ? tr("Could not start the Scanner phone connection.") : server->lastError());
        }
    }
    return server;
}

void CockpitInspectorWidget::showScannerPhoneImage(const QImage &image, bool live)
{
    if (!m_webcamPreview)
        return;
    if (image.isNull()) {
        // Resume from the pairing panel.
        if (!m_scannerPhoneLiveFrame.isNull() && property("scannerPhoneLastWasLive").toBool()) {
            showScannerPhoneImage(m_scannerPhoneLiveFrame, true);
        } else if (!m_webcamPreview->stillPhoto().isNull()) {
            setScanSource(SourcePhoto);
        }
        return;
    }
    setProperty("scannerPhoneLastWasLive", live);
    if (!live) {
        showStillPhoto(image);
    } else {
        m_scanSource = SourcePhone;
        if (auto *b = m_scanSourceGroup->button(SourcePhone))
            b->setChecked(true);
        m_scanSourceStack->setCurrentIndex(SourceWebcam);
        if (auto *fb = webcamFeedback(this))
            fb->clearTransient();
        m_webcamPreview->setPhoneLive(true, image);
        m_photoControls->hide();
        if (m_scannerPanel) {
            if (auto *c = scannerWideController(m_scannerControlsPanel))
                c->setPhotoMode(true);
            // The controller belongs to the scroll area; find it there as well.
            for (QObject *child : m_scannerPanel->findChildren<QObject *>(u"ScannerWideController"_qs))
                static_cast<ScannerWideController *>(child)->setPhotoMode(true);
        }
        fitScanSourceStack();
        updateWebcamControls();
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Phone live. Click a part to scan, or paint over it and let go."));
    }
    if (currentTab() != TabScan)
        setCurrentTab(TabScan);
}
#endif

void CockpitInspectorWidget::setScanSource(ScanSource source)
{
    if (!MultiPartScanEnabled && source == SourceMultiPart)
        source = SourceWebcam;
    const int idx = static_cast<int>(source);
    const bool changed = (m_scanSource != source);
    m_scanSource = source;
#if defined(BS_HAS_QT_MULTIMEDIA)
    m_scanSourceStack->setCurrentIndex(source == SourcePhoto ? int(SourceWebcam) : idx);
    if (changed && m_webcamPreview && m_webcamPreview->phoneLive())
        m_webcamPreview->setPhoneLive(false);
#else
    m_scanSourceStack->setCurrentIndex(idx);
#endif
    if (auto *b = m_scanSourceGroup->button(idx))
        b->setChecked(true);
    if (source == SourcePhone)
        updatePhonePanel();
    if (changed)
        applyPhotoMode();
    fitScanSourceStack();
}

CockpitInspectorWidget::ScanSource CockpitInspectorWidget::scanSource() const
{
    return m_scanSource;
}

void CockpitInspectorWidget::applyPhotoMode()
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (!m_webcamPreview)
        return;
    const bool photo = (m_scanSource == SourcePhoto);
    if (auto *fb = webcamFeedback(this))
        fb->clearTransient();
    m_webcamPreview->setStillMode(photo);
    // The Photo tab takes keyboard focus so Ctrl/Cmd-V pastes an image there.
    m_webcamPreview->setFocusPolicy(photo ? Qt::StrongFocus : Qt::NoFocus);
    if (m_photoControls)
        m_photoControls->setVisible(photo);
    if (m_scannerPanel) {
        for (QObject *child : m_scannerPanel->children()) {
            if (child->objectName() == u"ScannerWideController"_qs) {
                static_cast<ScannerWideController *>(child)->setPhotoMode(photo);
                break;
            }
        }
    }
    updateWebcamControls();
    if (photo) {
        m_webcamStatusLabel->setText(m_webcamPreview->stillPhoto().isNull()
            ? tr("Send a photo from your phone, open one, or paste one.")
            : tr("Click a part in the photo to scan it."));
    } else if (m_scanSource == SourceWebcam) {
        m_webcamStatusLabel->setText(m_camera ? tr("Camera live.") : tr("Pick a camera and click Start."));
    }
#endif
}

void CockpitInspectorWidget::showStillPhoto(const QImage &photo)
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (!m_webcamPreview || photo.isNull())
        return;
    if (m_scanSource != SourcePhoto)
        setScanSource(SourcePhoto);
    if (auto *fb = webcamFeedback(this))
        fb->clearTransient();
    m_webcamPreview->setStillPhoto(photo);
    m_webcamStatusLabel->setText(tr("Photo ready. Click a part to scan it."));
#else
    Q_UNUSED(photo);
#endif
}

QImage CockpitInspectorWidget::stillPhoto() const
{
#if defined(BS_HAS_QT_MULTIMEDIA)
    return m_webcamPreview ? m_webcamPreview->stillPhoto() : QImage();
#else
    return { };
#endif
}

void CockpitInspectorWidget::pastePhotoFromClipboard()
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    QImage img;
    if (mime && mime->hasImage())
        img = qvariant_cast<QImage>(mime->imageData());
    if (img.isNull() && mime && mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile())
                continue;
            QImageReader reader(url.toLocalFile());
            reader.setAutoTransform(true);
            img = reader.read();
            if (!img.isNull())
                break;
        }
    }
    if (img.isNull()) {
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("There is no image on the clipboard."));
        return;
    }
    showStillPhoto(img);
}

void CockpitInspectorWidget::refreshAnalytics()
{
    ADD_PERF("analytics");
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
        if (m_phoneStatusBadge->styleSheet() != ss) m_phoneStatusBadge->setStyleSheet(ss);
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("● Phone Connected"));
            if (m_phoneStatusBtn->styleSheet() != ss) m_phoneStatusBtn->setStyleSheet(ss);
        }
    } else if (running) {
        m_phoneStatusBadge->setText(tr("Phone Ready (QR)"));
        if (m_phoneStatusBadge->styleSheet() != QString()) m_phoneStatusBadge->setStyleSheet(QString());
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("Phone Ready (QR)"));
            if (m_phoneStatusBtn->styleSheet() != QString()) m_phoneStatusBtn->setStyleSheet(QString());
        }
    } else {
        m_phoneStatusBadge->setText(tr("Phone Ready"));
        if (m_phoneStatusBadge->styleSheet() != QString()) m_phoneStatusBadge->setStyleSheet(QString());
        if (m_phoneStatusBtn) {
            m_phoneStatusBtn->setText(tr("Phone Ready"));
            if (m_phoneStatusBtn->styleSheet() != QString()) m_phoneStatusBtn->setStyleSheet(QString());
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
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_scanSource == SourcePhoto && watched != m_webcamPreview && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
            && (watched == m_srcPhotoBtn || watched == m_loadPhotoBtn || watched->property("photoPaste").toBool())
            && static_cast<QKeyEvent *>(event)->matches(QKeySequence::Paste))
        return eventFilter(m_webcamPreview, event);
    if (watched == m_webcamPreview && m_scanSource == SourcePhoto) {
        const auto type = event->type();
        if (type == QEvent::ShortcutOverride || type == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (key->matches(QKeySequence::Paste)) {
                event->accept();
                if (type == QEvent::KeyPress && !key->isAutoRepeat())
                    pastePhotoFromClipboard();
                return true;
            }
        }
    }
#endif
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
    ADD_PERF("view_refresh");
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

        PictureWidget::attach3DView(m_capturedPhotoLabel, item, color);
        PictureWidget::attach3DView(m_variantThumbLabel, item, color);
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
                chip->setToolTip(detachedFromDatabase(suggested->name()));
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
                sw->setToolTip(detachedFromDatabase(col->name()));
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
    PictureWidget::attach3DView(m_capturedPhotoLabel, nullptr);
    PictureWidget::attach3DView(m_variantThumbLabel, nullptr);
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
        PictureWidget::attach3DView(m_capturedPhotoLabel, activeCand.item, activeCand.color);
        PictureWidget::attach3DView(m_variantThumbLabel, activeCand.item, activeCand.color);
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
        PictureWidget::attach3DView(thumbLbl, c.item, c.color);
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
        m_scannerPanel ? m_scannerPanel : static_cast<QWidget *>(this), tr("Open Photo"), QString(),
        tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.heic)"));
    if (path.isEmpty())
        return;

    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (img.isNull()) {
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("That image could not be opened."));
        return;
    }
#if defined(BS_HAS_QT_MULTIMEDIA)
    showStillPhoto(img);
    if (m_webcamPreview)
        m_webcamPreview->setFocus(Qt::OtherFocusReason);
#else
    processMultiPartImage(img);
#endif
}

int CockpitInspectorWidget::processMultiPartImage(const QImage &image)
{
    if (!MultiPartScanEnabled)
        return 0;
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
    if (!m_mpPreviewLabel)
        return;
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
    if (!m_mpCardsLayout)
        return;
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

#if defined(BS_HAS_QT_MULTIMEDIA)
QString CockpitInspectorWidget::applyWebcamScanResult(const SingleScan &scan,
        const QVector<WebcamScanCandidate> &candidates, const QImage &cropPhoto, bool chosen)
{
    AddPerf::Root addPerfRoot;
    if (s_drawerPreviewClick)
        return tr("Drawer scanning is active — no part added.");
    QVector<QuickAddBar::ScanCandidate> cands;
    for (const auto &c : candidates)
        cands.append(QuickAddBar::ScanCandidate { c.item.resolve(), c.color.resolve(), c.score });
    QString status = tr("Matched %1 (%2%)").arg(
        cands.isEmpty() || !cands.first().item ? QString() : QString::fromLatin1(cands.first().item->id()))
        .arg(cands.isEmpty() ? 0 : qBound(0, qRound(cands.first().score * 100.0), 100));
    if (!m_quickAddBar || isDatabaseResetting())
        return status;
            QString scanLog = scan.scoreLog;
            if (scanLog.isEmpty())
                scanLog = ScanScores::begin(cands, scan.webcam ? u"webcam"_qs : u"photo"_qs,
                                           chosen ? u"pick"_qs : u"scan"_qs);
            if (auto *entry = ScanScores::find(scanLog)) {
                entry->hasLocation = true;
                entry->locationX = scan.location.x();
                entry->locationY = scan.location.y();
            }
            const bool autoAdd = m_quickAddBar->isAutoAddOnScan() || chosen;
            const int boxCount = scan.boxAddCount > 1 ? scan.boxAddCount : 1;
            const QString boxNote = scan.boxNote;
            const bool pointScan = scan.point;
            if (pointScan && !m_webcamPointHint.isNull()
                    && !Config::inst()->value(u"Scanner/WebcamPointHintDone"_qs, false).toBool())
                m_webcamPointHintItem = QString::fromLatin1(cands.first().item->id());
            // Observe the existing add path, including scans deferred by a drawer prompt.
            auto connection = std::make_shared<QMetaObject::Connection>();
            auto addedStatus = std::make_shared<QString>();
            auto synchronous = std::make_shared<bool>(true);
            auto beforeConnection = std::make_shared<QMetaObject::Connection>();
            if (autoAdd && scan.webcam) {
                *beforeConnection = connect(m_quickAddBar, &QuickAddBar::partScanned, this,
                    [this, beforeConnection](const BrickLink::Item *, const BrickLink::Color *) {
                        disconnect(*beforeConnection);
                        if (auto *fb = webcamFeedback(this))
                            fb->captureBefore(m_view ? m_view->model() : nullptr);
                    });
            }
            if (autoAdd) {
                *connection = connect(m_quickAddBar, &QuickAddBar::cameraScanRecorded, this,
                    [this, connection, beforeConnection, addedStatus, synchronous, pointScan,
                     webcamScan = scan.webcam, location = scan.location, cropPhoto, stillGen = scan.stillGen,
                     confident = s_confidentScanPending, confidentCandidates = s_confidentCandidates, scanArea = scan.scanArea, pickedFromPopup = chosen,
                     recognized = candidates.isEmpty() ? SavedColor() : candidates.first().color, scanLog,
                     boxCount, boxNote, confirmedPick = scan.boxConfirmedPick,
                     colorUncertain = scan.boxColorUncertain]
                    (const BrickLink::Item *, const BrickLink::Color *, const QImage &, double score, BrickLink::Lot *lot) {
                        if (isDatabaseResetting()) {
                            disconnect(*connection);
                            return;
                        }
                        QString msg;
                        if (lot && lot->item()) {
                            const int addedCount = boxCount > 1 || !boxNote.isEmpty()
                                    ? std::max(1, m_quickAddBar ? m_quickAddBar->property("LastBoxScanCount").toInt() : 1)
                                    : 1;
                            const QString addedNote = boxCount > 1 || !boxNote.isEmpty()
                                    ? (m_quickAddBar ? m_quickAddBar->property("LastBoxScanNote").toString() : boxNote)
                                    : QString();
                            auto *boxFeedback = webcamScan ? webcamFeedback(this) : nullptr;
                            if (boxFeedback) {
                                boxFeedback->m_recordBox = true;
                                boxFeedback->m_nextBoxCount = addedCount;
                                boxFeedback->m_nextBoxNote = addedNote;
                                boxFeedback->m_nextColorUncertain = colorUncertain;
                            }
                            QPointer<WebcamFeedback> guardedFeedback(boxFeedback);
                            auto clearBox = qScopeGuard([guardedFeedback]() {
                                auto *boxFeedback = guardedFeedback.data();
                                if (boxFeedback) {
                                    boxFeedback->m_recordBox = false;
                                    boxFeedback->m_nextBoxCount = 1;
                                    boxFeedback->m_nextBoxNote.clear();
                                    boxFeedback->m_nextColorUncertain = false;
                                }
                            });
                            Q_UNUSED(clearBox);
                            if (pointScan)
                                finishWebcamPointHint();
                            // Confident auto-adds also pass chosen=true to force the recognized color,
                            // but they still show the normal Added popup. A user's pick closes the picker,
                            // except in Stay mode; then it shows the added part.
                            if (pickedFromPopup && !confident && !confirmedPick && webcamScan && m_view
                                    && ScannerPopupPrefs::confirmDuration() != 0) {
                                if (auto *fb = webcamFeedback(this)) {
                                    fb->record(m_view->model(), m_view, lot, location, false, cropPhoto,
                                               recognized.resolve(), stillGen);
                                    fb->setLastScanScore(scanLog, score);
                                }
                            } else if (webcamScan && m_view) {
                                if (auto *fb = webcamFeedback(this)) {
                                    if (confident) {
                                        fb->recordConfident(m_view->model(), m_view, lot, location, cropPhoto,
                                                            recognized.resolve(), stillGen, confidentCandidates, scanArea);
                                    } else {
                                        fb->recordConfident(m_view->model(), m_view, lot, location, cropPhoto,
                                                            recognized.resolve(), stillGen, confidentCandidates, scanArea);
                                    }
                                    double shownScore = score;
                                    if (const auto *entry = ScanScores::find(scanLog); entry && entry->score >= 0
                                            && entry->action != u"pick"_qs)
                                        shownScore = entry->score;
                                    fb->setLastScanScore(scanLog, shownScore);
                                }
                            }
                            msg = tr("Added %1 (qty %2)").arg(QString::fromLatin1(lot->item()->id())).arg(lot->quantity());
                            if (addedCount > 1)
                                msg = tr("Added %1 ×%2 (qty %3)").arg(QString::fromLatin1(lot->item()->id()))
                                      .arg(addedCount).arg(lot->quantity());
                            if (!addedNote.isEmpty())
                                msg += u" — "_qs + addedNote;
                        }
                        disconnect(*connection);
                        disconnect(*beforeConnection);
                        *addedStatus = msg;
                        if (!*synchronous && !msg.isEmpty() && !m_destroying && m_webcamStatusLabel)
                            m_webcamStatusLabel->setText(msg);
                    });
            }
            QPointer<CockpitInspectorWidget> self(this);
            {
                ScanScores::Scope logScope(scanLog);
                m_quickAddBar->applyScannedCandidates(cands, cropPhoto, scan.target, QJsonObject(), chosen,
                                                      boxCount, boxNote, scan.boxConfirmedPick);
            }
            if (!self)
                return QString();
            *synchronous = false;
            if (!addedStatus->isEmpty()) {
                status = *addedStatus;
            } else if (autoAdd) {
                if (View::isDrawerPromptOpen()) {
                    status += tr(" — waiting for the drawer prompt.");
                } else {
                    disconnect(*connection);
                    disconnect(*beforeConnection);
                    if (m_quickAddBar && m_quickAddBar->statusLabel()
                            && !m_quickAddBar->statusLabel()->text().isEmpty()
                            && m_quickAddBar->statusLabel()->text().contains(tr("another document")))
                        status += QStringLiteral(" — ") + m_quickAddBar->statusLabel()->text();
                    else
                        status += tr(" — not added.");
                }
            }
    return status;
}
#endif


#if defined(BS_HAS_QT_MULTIMEDIA)
bool CockpitInspectorWidget::testWebcamChoiceClick(int clickIndex, QString *report)
{
    auto say = [&](const QString &t) { if (report) *report = t; };
    auto *fb = webcamFeedback(this);
    if (!fb || !m_webcamPreview || !m_view || !m_view->model()) {
        say(u"webcam feedback, preview, or document missing"_qs);
        return false;
    }
    const auto *a = BrickLink::core()->item('P', "3001");
    const auto *b = BrickLink::core()->item('P', "3002");
    const auto *red = BrickLink::core()->color(5);
    const auto *blue = BrickLink::core()->color(7);
    if (!a || !b || !red || !blue) {
        say(u"catalog items missing"_qs);
        return false;
    }
    DocumentModel *model = m_view->model();
    if (m_quickAddBar)
        m_quickAddBar->selectColor(BrickLink::core()->color(1)); // must not leak into the chosen part
    const int lotsBefore = int(model->lots().size());
    const auto scansBefore = m_singleWebcamScans.size();

    QVector<QuickAddBar::ScanCandidate> choices {
        QuickAddBar::ScanCandidate { a, red, 0.55 },
        QuickAddBar::ScanCandidate { b, blue, 0.50 },
    };
    const BrickLink::Item *wantItem = clickIndex == 0 ? a : b;
    const BrickLink::Color *wantColor = clickIndex == 0 ? red : blue;
    fb->showChoices(choices, QPointF(0.5, 0.5), [this, choices](int index) {
        if (index < 0 || index >= choices.size() || !m_quickAddBar)
            return;
        SingleScan scan;
        scan.webcam = true;
        scan.target = View::ScanTarget(m_view);
        QVector<WebcamScanCandidate> one { { SavedItem(choices.at(index).item), SavedColor(choices.at(index).color),
                                            choices.at(index).score } };
        applyWebcamScanResult(scan, one, QImage(), true);
    });
    QCoreApplication::processEvents();
    QPointer<QWidget> popup = m_webcamPreview->window()->findChild<QWidget *>(u"WebcamCandidateChoices"_qs);
    if (!popup || !popup->isVisible()) {
        say(u"choice popup not shown"_qs);
        return false;
    }
    const auto buttons = popup->findChildren<QToolButton *>(u"WebcamChoiceCard"_qs);
    if (buttons.size() != 2 || clickIndex < 0 || clickIndex >= buttons.size()) {
        say(u"expected 2 choice buttons, got %1"_qs.arg(buttons.size()));
        fb->dismissChoices();
        return false;
    }
    QToolButton *button = buttons.at(clickIndex);
    QEnterEvent enter(QPointF(button->rect().center()), QPointF(button->mapTo(button->window(), button->rect().center())),
                      QPointF(button->mapToGlobal(button->rect().center())));
    QCoreApplication::sendEvent(button, &enter);
    // Hovering shows the details as a tooltip, not as another panel.
    QPointer<QLabel> caption = fb->m_choiceCaption.data();
    if (!button->toolTip().startsWith(QString::fromLatin1(wantItem->id()))) {
        say(u"choice tooltip does not name the part"_qs);
        fb->dismissChoices();
        return false;
    }
    QWindow *win = popup->window()->windowHandle();
    const QPoint global = button->mapToGlobal(button->rect().center());
    const QPoint inWindow = win->mapFromGlobal(global);
    // Deliver through the window, as the platform does, so the application event filter
    // sees the press on the QWindow before the button gets it.
    const QPointF localPos(inWindow);
    const QPointF globalPos(global);
    QMouseEvent press(QEvent::MouseButtonPress, localPos, globalPos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, localPos, globalPos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &release);
    QCoreApplication::processEvents();

    const int lotsAfter = int(model->lots().size());
    bool found = false;
    for (BrickLink::Lot *lot : model->lots()) {
        if (lot && lot->item() == wantItem && lot->color() == wantColor)
            found = true;
    }
    const bool newScan = m_singleWebcamScans.size() != scansBefore || m_webcamCaptureId != -1;
    if (caption && caption->isVisible()) {
        say(u"choice caption stayed after the popup closed"_qs);
        fb->dismissChoices();
        return false;
    }
    const bool popupGone = !popup || !popup->isVisible();
    // A Stay popup stays and shows the picked part; a timed one closes.
    const bool stay = ScannerPopupPrefs::confirmDuration() == 0;
    const bool popupRight = popupGone != stay
            && (!stay || (fb->m_addedPopup && !fb->m_choiceImages.isEmpty()
                            && fb->m_choiceImages.first().item.resolve() == wantItem));
    QString lotList;
    for (BrickLink::Lot *lot : model->lots()) {
        if (lot && lot->item())
            lotList += u" [%1/%2]"_qs.arg(QString::fromLatin1(lot->item()->id())).arg(lot->color() ? lot->color()->id() : 0);
    }
    say(u"lots %1 -> %2, chosen lot present=%3, new scan=%4, popup closed=%5, status=%6"_qs
            .arg(lotsBefore).arg(lotsAfter).arg(found).arg(newScan).arg(popupGone)
            .arg(m_webcamStatusLabel ? m_webcamStatusLabel->text() : QString()) + lotList);
    fb->dismissChoices();
    return found && lotsAfter == lotsBefore + 1 && !newScan && popupRight;
}

QString CockpitInspectorWidget::testScannerRoundA(const QString &action, bool fill)
{
    auto *p = m_webcamPreview;
    if (!p)
        return u"no preview"_qs;
    p->grab();
    QCoreApplication::processEvents();
    p->syncScrollBars();

    if (action == u"wheelSetup"_qs) {
        p->clearFeedback();
        QImage frame(640, 480, QImage::Format_RGB32);
        frame.fill(QColor(40, 40, 40));
        p->setLiveFrameForTesting(frame);
        p->setFillMode(false, false);
        p->setViewZoom(1.0, QPointF(p->rect().center()));
        p->setGuideScale(0.4, false);
    }
    if (action.startsWith(u"wheel"_qs)) {
        if (action == u"wheelStateAndRestore"_qs) {
            p->clearFrame();
        }
        p->setProperty("testGuideScale", p->guideScale());
        p->setProperty("testGuideWidth", p->guideRect().width());
        p->setProperty("testGuideHeight", p->guideRect().height());
        p->setProperty("testViewZoom", p->viewZoom());
        return { };
    }
    if (action == u"mode"_qs) {
        p->setFillMode(fill, false);
        p->resetView();
    } else if (action == u"check"_qs) {
        auto *hs = p->findChild<QScrollBar *>(u"ScannerHorizontalScrollBar"_qs);
        auto *vs = p->findChild<QScrollBar *>(u"ScannerVerticalScrollBar"_qs);
        if (!hs || !vs)
            return u"scrollbars missing"_qs;
        const QRectF img = p->imageRect(), area = p->viewArea();
        const bool h = img.width() > area.width() + 0.5;
        const bool v = img.height() > area.height() + 0.5;
        const QString desc = u"fill=%1 zoom=%2 image=%3x%4 view=%5x%6 bars=%7%8"_qs
            .arg(p->fillMode()).arg(p->viewZoom()).arg(img.width()).arg(img.height())
            .arg(area.width()).arg(area.height()).arg(!hs->isHidden()).arg(!vs->isHidden());
        qInfo().noquote() << desc;
        if ((!hs->isHidden()) != h || (!vs->isHidden()) != v)
            return u"scrollbar mismatch: "_qs + desc;
        if ((h && !p->rect().contains(hs->geometry())) || (v && !p->rect().contains(vs->geometry())))
            return u"scrollbar outside preview: "_qs + desc;
        if (h) {
            const int old = hs->value();
            hs->setValue(hs->maximum());
            if (std::abs(p->imageRect().right() - p->viewArea().right()) > 1.5)
                return u"horizontal scrollbar did not scroll: "_qs + desc;
            hs->setValue(old);
        }
        if (v) {
            const int old = vs->value();
            vs->setValue(vs->minimum());
            if (std::abs(p->imageRect().top() - p->viewArea().top()) > 1.5)
                return u"vertical scrollbar did not scroll: "_qs + desc;
            vs->setValue(old);
        }
    } else if (action.startsWith(u"boxMulti-"_qs)) {
        auto *fb = webcamFeedback(this);
        const auto *first = BrickLink::core()->item('P', "3001");
        const auto *second = BrickLink::core()->item('P', "3002");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        if (!fb || !first || !second || !red || !blue || !m_view || !m_view->model() || !m_quickAddBar)
            return u"box scan test setup missing"_qs;

        DocumentModel *model = m_view->model();
        QSet<BrickLink::Lot *> before;
        for (auto *lot : model->lots())
            before.insert(lot);
        const bool oldAuto = m_quickAddBar->isAutoAddOnScan();
        const bool oldMerge = m_quickAddBar->mergeCheck()->isChecked();
        const int oldQty = m_quickAddBar->qtySpin()->value();
        const bool oldLock = m_view->isColorLockEnabled();
        const auto *oldLockColor = m_view->lockedColor();
        const bool oldApplyColor = m_view->isAutoApplyColorEnabled();
        const QString oldDrawer = m_quickAddBar->activeDrawer();
        const QVariant oldThreshold = Config::inst()->value(u"Scanner/AutoAddThresholdPercent"_qs);
        const QVariant oldDuration = Config::inst()->value(u"Scanner/ScanPopupDurationMs"_qs);
        QVector<uint> usedIds;
        auto cleanup = qScopeGuard([&]() {
            fb->dismissChoices();
            fb->discardUndo();
            for (uint id : std::as_const(usedIds))
                m_singleWebcamScans.remove(id);
            m_boxRecognizerForTesting = { };
            BrickLink::LotList added;
            for (auto *lot : model->lots())
                if (!before.contains(lot))
                    added.append(lot);
            if (!added.isEmpty())
                model->removeLots(added);
            m_quickAddBar->setAutoAddOnScan(oldAuto);
            m_quickAddBar->setMergeEnabled(oldMerge);
            m_quickAddBar->setQuantity(oldQty);
            m_quickAddBar->setActiveDrawer(oldDrawer);
            m_view->setColorLock(oldLock, oldLockColor);
            m_view->setAutoApplyColorEnabled(oldApplyColor);
            if (oldThreshold.isValid())
                Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, oldThreshold);
            else
                Config::inst()->remove(u"Scanner/AutoAddThresholdPercent"_qs);
            if (oldDuration.isValid())
                Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, oldDuration);
            else
                Config::inst()->remove(u"Scanner/ScanPopupDurationMs"_qs);
            updateWebcamScanTimeout();
        });

        fb->dismissChoices();
        fb->discardUndo();
        m_quickAddBar->setAutoAddOnScan(true);
        m_quickAddBar->setMergeEnabled(true);
        m_quickAddBar->setQuantity(1);
        m_quickAddBar->setActiveDrawer(u"A"_qs);
        m_view->setColorLock(false);
        m_view->setAutoApplyColorEnabled(true);
        Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, 80);
        Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 3000);

        auto total = [&]() {
            int n = 0;
            for (auto *lot : model->lots())
                if (!before.contains(lot))
                    n += lot->quantity();
            return n;
        };
        auto lotCount = [&]() {
            int n = 0;
            for (auto *lot : model->lots())
                if (!before.contains(lot))
                    ++n;
            return n;
        };
        auto resultFor = [](const BrickLink::Item *item, const BrickLink::Color *color, double score) {
            Scanner::Core::DetailedScanResult r;
            Scanner::Core::DetailedItemMatch m;
            m.item = item;
            m.score = score;
            r.items.append(m);
            Scanner::Core::DetailedColorMatch c;
            c.color = color;
            c.score = 0.98;
            r.colors.append(c);
            return r;
        };

        const QString kind = action.mid(9);
        const bool single = kind == u"single"_qs;
        const bool different = kind == u"different"_qs;
        const bool low = kind == u"low"_qs;
        const bool timeout = kind == u"timeout"_qs;
        const bool realistic = kind.startsWith(u"real|"_qs);

        QImage image(320, 240, QImage::Format_RGB32);
        image.fill(QColor(25, 25, 25));
        {
            QPainter painter(&image);
            painter.fillRect(QRect(30, 90, 100, 50), red->color());
            if (single) {
                // The second region is a single connected part.
            } else if (different || low) {
                painter.fillRect(QRect(185, 70, 100, 95), red->color());
            } else {
                painter.fillRect(QRect(185, 90, 100, 50), red->color());
            }
        }
        if (timeout) {
            image.fill(QColor(25, 25, 25));
            QPainter painter(&image);
            painter.fillRect(QRect(30, 90, 100, 50), red->color());
            painter.fillRect(QRect(185, 70, 100, 95), red->color());
        }

        const BrickLink::Color *fixtureColor = red;
        int expectedQuantity = 0, fixtureBlobs = 0;
        QString fixturePath, fixtureMode;
        qint64 logStart = 0;
        if (realistic) {
            const QStringList fields = kind.split(QLatin1Char('|'));
            if (fields.size() != 5)
                return u"invalid realistic box test"_qs;
            fixtureMode = fields.at(1);
            expectedQuantity = fields.at(2).toInt();
            fixtureBlobs = fields.at(3).toInt();
            fixturePath = fields.at(4);
            image = QImage(fixturePath).convertToFormat(QImage::Format_RGB32);
            if (image.isNull())
                return u"realistic box image missing: "_qs + fixturePath;
            Scanner::MultiPartSegmenter::Options options;
            options.greenBox = true;
            const auto seg = Scanner::MultiPartSegmenter::segment(image, options);
            if (seg.parts.size() != fixtureBlobs || seg.parts.isEmpty())
                return u"unexpected blob count for "_qs + fixturePath + u": "_qs
                        + QString::number(seg.parts.size());
            const QColor sample = Scanner::BoxSimilarity::describe(image, seg, 0).color;
            double best = 1e9;
            fixtureColor = nullptr;
            for (const auto *c : WebcamFeedback::knownColorsOf(first)) {
                const double d = View::labDeltaE(sample, c->color());
                if (d < best) {
                    best = d;
                    fixtureColor = c;
                }
            }
            if (!fixtureColor)
                return u"no color for realistic box image"_qs;
            Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, 85);
            logStart = QFileInfo(ScanScores::logPath()).size();
        }

        static uint nextId = 0xfffe0000u;
        QVector<uint> requests;
        m_boxRecognizerForTesting = [&](const QImage &) {
            const uint id = ++nextId;
            requests.append(id);
            usedIds.append(id);
            return id;
        };

        auto run = [&]() {
            requests.clear();
            const uint initial = ++nextId;
            usedIds.append(initial);
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
            m_singleWebcamScans.insert(initial, scan);
            const double initialScore = !realistic ? 0.96
                    : fixtureMode == u"exact"_qs ? 0.85
                    : fixtureMode == u"below"_qs ? 0.84
                    : 0.96;
            onDetailedScanFinished(initial, resultFor(first, fixtureColor, initialScore));
            if (timeout) {
                for (uint id : std::as_const(requests)) {
                    if (m_singleWebcamScans.contains(id))
                        m_singleWebcamScans[id].deadlineMs = QDateTime::currentMSecsSinceEpoch() - 1;
                }
                updateWebcamScanTimeout();
                QEventLoop loop;
                QTimer::singleShot(30, &loop, &QEventLoop::quit);
                loop.exec();
                return;
            }
            for (int i = int(requests.size()) - 1; i >= 0; --i) {
                const auto *item = (different || (realistic && fixtureMode == u"different"_qs)) && i == 1
                        ? second : first;
                double score = low && i == 1 ? 0.55 : 0.95;
                if (realistic && (fixtureMode == u"below"_qs
                        || (fixtureMode == u"bloblow"_qs && i == 1)))
                    score = 0.84;
                if (realistic && fixtureMode == u"bloblow"_qs && i == 1)
                    score = 0.69;
                onDetailedScanFinished(requests.at(i), resultFor(item, fixtureColor, score));
            }
        };

        auto popupText = [&]() {
            QString text;
            if (fb->m_choices) {
                for (auto *label : fb->m_choices->findChildren<QLabel *>())
                    text += label->text() + QLatin1Char('\n');
            }
            return text;
        };
        auto status = [&]() {
            return m_webcamStatusLabel ? m_webcamStatusLabel->text() : QString();
        };
        auto saveShot = [&](const QString &name) {
            const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (out.isEmpty() || !fb->m_choices)
                return;
            QWidget *host = fb->m_choices->parentWidget();
            QRect area = fb->choiceLocalGeometry();
            if (fb->m_choiceCatalogName)
                area = area.united(QRect(host->mapFromGlobal(fb->m_choiceCatalogName->geometry().topLeft()), fb->m_choiceCatalogName->size()));
            fb->grabChoiceScreenshot(area.adjusted(-8, -8, 8, 8)).save(out + QLatin1Char('/') + name);
        };
        auto details = [&](const QString &what) {
            return what + u"; quantity="_qs + QString::number(total())
                    + u", lots="_qs + QString::number(lotCount())
                    + u", extra requests="_qs + QString::number(requests.size())
                    + u", status="_qs + status() + u", popup="_qs + popupText();
        };

        if (kind == u"roundi-popup"_qs || kind == u"roundi-sound"_qs) {
            auto wait = [](int ms = 60) {
                QEventLoop loop;
                QTimer::singleShot(ms, &loop, &QEventLoop::quit);
                loop.exec();
                QCoreApplication::processEvents();
            };
            const QStringList prefKeys { u"Scanner/PopupScale"_qs, u"Scanner/PopupLabels"_qs };
            QVector<QVariant> prefs;
            for (const auto &key : prefKeys)
                prefs.append(Config::inst()->value(key));
            const bool oldMute = View::isAudioMuted();
            auto restore = qScopeGuard([&]() {
                fb->dismissChoices();
                for (int i = 0; i < prefKeys.size(); ++i) {
                    if (prefs.at(i).isValid()) Config::inst()->setValue(prefKeys.at(i), prefs.at(i));
                    else Config::inst()->remove(prefKeys.at(i));
                }
                View::setAudioMuted(oldMute);
            });
            Config::inst()->setValue(u"Scanner/PopupScale"_qs, 1.0);
            Config::inst()->setValue(u"Scanner/PopupLabels"_qs, true);
            Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 3000);
            View::setAudioMuted(false);

            auto reset = [&]() {
                fb->dismissChoices();
                fb->discardUndo();
                BrickLink::LotList added;
                for (auto *lot : model->lots())
                    if (!before.contains(lot))
                        added.append(lot);
                if (!added.isEmpty())
                    model->removeLots(added);
                wait(30);
            };
            auto makeImage = [](const QColor &color, bool pair) {
                QImage im(320, 240, QImage::Format_RGB32);
                if (pair) {
                    im.fill(QColor(25, 25, 25));
                    QPainter painter(&im);
                    painter.fillRect(QRect(30, 90, 100, 50), color);
                    painter.fillRect(QRect(185, 90, 100, 50), color);
                } else {
                    im.fill(QColor(25, 25, 25));
                    QPainter painter(&im);
                    painter.fillRect(QRect(130, 100, 60, 40), color);
                }
                return im;
            };
            // Keep the camera preview stable: resizing it intentionally dismisses scan popups.
            QList<QWidget *> stable;
            if (m_webcamStatusLabel)
                stable.append(m_webcamStatusLabel);
            stable.append(p);
            QList<QList<QSize>> oldSizes;
            QList<QSizePolicy> oldPolicies;
            for (auto *w : std::as_const(stable)) {
                oldSizes.append({ w->minimumSize(), w->maximumSize() });
                oldPolicies.append(w->sizePolicy());
            }
            auto restoreSizes = qScopeGuard([&]() {
                for (int i = 0; i < stable.size(); ++i) {
                    stable.at(i)->setMinimumSize(oldSizes.at(i).at(0));
                    stable.at(i)->setMaximumSize(oldSizes.at(i).at(1));
                    stable.at(i)->setSizePolicy(oldPolicies.at(i));
                }
            });
            if (m_webcamStatusLabel)
                m_webcamStatusLabel->setFixedHeight(std::max(40, m_webcamStatusLabel->height()));
            wait(50);
            p->setFixedHeight(p->height());
            wait(50);
            auto scan = [&](const QImage &im, const BrickLink::Color *color, double score, bool choice) {
                fb->dismissChoices();
                requests.clear();
                const uint initial = ++nextId;
                usedIds.append(initial);
                SingleScan sc;
                sc.photo = im;
                sc.boxPhoto = im;
                sc.target = View::ScanTarget(m_view);
                sc.point = true;
                sc.webcam = true;
                sc.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
                m_singleWebcamScans.insert(initial, sc);
                auto result = resultFor(first, color, score);
                if (choice) {
                    Scanner::Core::DetailedItemMatch alt;
                    alt.item = second;
                    alt.score = std::max(0.1, score - 0.1);
                    result.items.append(alt);
                }
                onDetailedScanFinished(initial, result);
                for (int i = 0; i < requests.size(); ++i)
                    onDetailedScanFinished(requests.at(i), resultFor(first, color, score));
                wait();
            };

            if (kind == u"roundi-sound"_qs) {
                View::setAudioMuted(false);
                QStringList failures;
                struct Case { const char *name; bool pair; bool pick; bool merge; bool alternatives; };
                const QVector<Case> cases {
                    { "single", false, false, false, false },
                    { "single-merged", false, false, true, false },
                    { "times2", true, false, false, false },
                    { "times2-merged", true, false, true, false },
                    { "add-after-pick", false, true, false, true },
                    { "pick-times2", true, true, false, false },
                    { "single-warning", false, false, false, true },
                };
                auto toneList = []() {
                    QString text;
                    for (int i = 0; i < 9; ++i)
                        text += QString::number(i) + u":"_qs
                              + QString::number(View::feedbackToneCount(static_cast<View::FeedbackTone>(i))) + u" "_qs;
                    return text;
                };
                auto allTones = []() {
                    int n = 0;
                    for (int i = 0; i < 9; ++i)
                        n += View::feedbackToneCount(static_cast<View::FeedbackTone>(i));
                    return n;
                };
                for (const auto &c : cases) {
                    reset();
                    const QImage im = c.pair ? makeImage(red->color(), true) : makeImage(red->color(), false);
                    if (c.merge) {
                        scan(makeImage(red->color(), false), red, 0.98, false);
                        fb->dismissChoices();
                        wait();
                    }
                    const int start = total();
                    const double score = c.pick ? (c.pair ? 0.75 : 0.50) : 0.98;
                    View::resetFeedbackToneCounts();
                    scan(im, red, score, c.alternatives);
                    if (c.pick) {
                        if (!fb->m_choices || fb->m_addedPopup || total() != start) {
                            failures.append(QString::fromLatin1(c.name) + u": no choice popup; "_qs + details(toneList()));
                            continue;
                        }
                        if (allTones() != 0)
                            failures.append(QString::fromLatin1(c.name) + u": sound before picking; "_qs + toneList());
                        View::resetFeedbackToneCounts();
                        auto *card = fb->m_choiceImages.first().button.data();
                        if (card)
                            card->click();
                        else
                            fb->pick(0);
                        wait(150);
                    }
                    wait(100);
                    const int added = View::feedbackToneCount(View::FeedbackTone::NewPart)
                            + View::feedbackToneCount(View::FeedbackTone::MergedPart)
                            + View::feedbackToneCount(View::FeedbackTone::VariantOrLowConfidence)
                            + View::feedbackToneCount(View::FeedbackTone::RareColor);
                    const int all = allTones();
                    qInfo().noquote() << "ROUNDI SOUND" << c.name << "quantity" << total() - start
                                      << "tones" << toneList();
                    if (total() - start != (c.pair ? 2 : 1))
                        failures.append(QString::fromLatin1(c.name) + u": wrong quantity; "_qs + details(toneList()));
                    if (added != 1 || all != 1)
                        failures.append(QString::fromLatin1(c.name) + u": expected exactly one added sound; "_qs + toneList());
                    const auto expectedTone = c.merge ? View::FeedbackTone::MergedPart : View::FeedbackTone::NewPart;
                    if (!c.alternatives || c.pick) {
                        if (View::feedbackToneCount(expectedTone) != 1)
                            failures.append(QString::fromLatin1(c.name) + u": wrong added sound; "_qs + toneList());
                    }
                }

                // The disabled old multi-part mode must remain disabled.
                if (MultiPartScanEnabled)
                    failures.append(u"MultiPartScanEnabled must remain false"_qs);
                return failures.join(u"\n"_qs);
            }

            QStringList failures;
            auto fail = [&](const QString &text) { failures.append(details(text)); };
            const auto known = WebcamFeedback::knownColorsOf(first);
            const BrickLink::Color *certain = nullptr, *uncertain = nullptr;
            for (const auto *c : known) {
                const QImage im = makeImage(c->color(), false);
                if (!WebcamFeedback::choiceColorUncertain(first, c, im)) {
                    if (!certain || c == red)
                        certain = c;
                } else if (!uncertain) {
                    uncertain = c;
                }
            }
            if (!certain)
                return details(u"could not find a decisive catalog color"_qs);

            auto swatches = [&]() {
                QList<QToolButton *> result;
                if (fb->m_choiceColorContent) {
                    for (int i = 0; i < fb->m_choiceColorLayout->count(); ++i) {
                        auto *b = qobject_cast<QToolButton *>(fb->m_choiceColorLayout->itemAt(i)->widget());
                        if (b && b->isVisible() && b->objectName().startsWith(u"WebcamChoiceColor_"_qs))
                            result.append(b);
                    }
                }
                return result;
            };
            auto checkCards = [&](const QString &where) {
                if (!fb->m_choices) {
                    fail(where + u": popup missing"_qs);
                    return;
                }
                for (const auto &ci : std::as_const(fb->m_choiceImages)) {
                    if (!ci.button || !ci.button->isVisible())
                        continue;
                    if (!ci.label || ci.label->width() < ci.button->width() - 2
                            || ci.label->x() > 1 || ci.label->y() > 1)
                        fail(where + u": picture does not fill the card width"_qs);
                    if (!ci.label)
                        continue;
                    if (ci.source.isNull()) {
                        // Offline test fixture: a padded picture on a white catalog background.
                        QImage fixture(160, 100, QImage::Format_ARGB32);
                        fixture.fill(Qt::white);
                        {
                            QPainter painter(&fixture);
                            const auto *c = ci.color.resolve();
                            painter.fillRect(QRect(40, 25, 80, 50), c ? c->color() : QColor(Qt::red));
                        }
                        auto replacement = WebcamFeedback::ChoiceImage(ci);
                        replacement.source = QPixmap::fromImage(fixture);
                        // ci refers to the stored card; keep the fixture for later layouts.
                        const_cast<WebcamFeedback::ChoiceImage &>(ci).source = replacement.source;
                    }
                    {
                        auto &stored = const_cast<WebcamFeedback::ChoiceImage &>(ci);
                        fb->renderChoicePicture(stored);
                    }
                    if (ci.label->pixmap().isNull())
                        fail(where + u": picture was not rendered"_qs);
                    if (!ci.label->pixmap().isNull()) {
                        const QSize pix = ci.label->pixmap().deviceIndependentSize().toSize();
                        if (pix.width() < ci.label->width() - 1)
                            fail(where + u": rendered picture is narrower than its card; picture="_qs
                                 + QString::number(pix.width()) + u", label="_qs + QString::number(ci.label->width())
                                 + u", card="_qs + QString::number(ci.button->width()));
                    }
                    for (const QString &name : { u"WebcamChoice3D"_qs, u"WebcamChoiceCardScore"_qs }) {
                        auto *overlay = ci.button->findChild<QWidget *>(name);
                        if (!overlay)
                            fail(where + u": missing overlay "_qs + name);
                        else if (!ci.button->rect().contains(overlay->geometry()) || overlay->y() > 2)
                            fail(where + u": overlay is not in a top corner "_qs + name);
                    }
                }
                qInfo().noquote() << "ROUNDI POPUP" << where << fb->m_choices->size()
                                  << "card" << (fb->m_choiceImages.first().button
                                        ? fb->m_choiceImages.first().button->size() : QSize())
                                  << "swatches" << swatches().size();
            };
            auto wheel = [&](QWidget *w, int delta) {
                const QPointF pos(w->rect().center());
                QWheelEvent e(pos, w->mapToGlobal(pos), QPoint(), QPoint(0, delta),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(w, &e);
                wait(30);
            };

            // Certain color: no swatch row at all.
            // The first added row can change the camera preview width.
            scan(makeImage(certain->color(), false), certain, 0.98, false);
            scan(makeImage(certain->color(), false), certain, 0.98, false);
            if (!fb->m_choices || !fb->m_addedPopup)
                return details(u"certain scan did not show the Added popup after layout settled"_qs);
            scan(makeImage(certain->color(), false), certain, 0.98, false);
            if (!fb->m_choices || !fb->m_addedPopup)
                return details(u"certain scan did not show the Added popup"_qs);
            checkCards(u"added-certain"_qs);
            if (fb->m_choiceColorContent->isVisible() || !swatches().isEmpty())
                fail(u"certain color still shows swatches"_qs);
            const int certainHeight = fb->m_choices->height();
            const int certainWidth = fb->m_choices->width();
            saveShot(u"roundi-added.png"_qs);

            // Uncertain color: at most six large catalog swatches.
            reset();
            const QImage uncertainImage = uncertain ? makeImage(uncertain->color(), false) : QImage();
            const auto *uncertainColor = uncertain ? uncertain : red;
            fb->showChoices({ QuickAddBar::ScanCandidate { first, uncertainColor, 0.70 },
                              QuickAddBar::ScanCandidate { second, second->defaultColor(), 0.60 } },
                            QPointF(0.5, 0.5), [](int) {}, false, uncertainImage);
            wait();
            if (!fb->m_choices)
                return details(u"uncertain choice popup missing"_qs);
            checkCards(u"not-sure"_qs);
            auto list = swatches();
            if (list.size() != std::min(6, int(known.size())))
                fail(u"wrong number of color swatches: "_qs + QString::number(list.size()));
            for (auto *b : std::as_const(list)) {
                const auto *c = BrickLink::core()->color(b->property("colorId").toUInt());
                if (!c || !known.contains(c))
                    fail(u"swatch is not a known catalog color"_qs);
                else if (b->toolTip() != c->name())
                    fail(u"swatch tooltip does not name its color"_qs);
                if (b->width() < 22 || b->height() < 22)
                    fail(u"swatch is smaller than 22 px"_qs);
                if (!fb->m_choices->rect().contains(QRect(b->mapTo(fb->m_choices, QPoint()), b->size())))
                    fail(u"swatch is clipped by the popup"_qs);
                const bool selected = c == fb->m_choiceImages.at(0).color.resolve();
                if (b->isChecked() != selected || (selected && !b->styleSheet().contains(u"3px solid"_qs)))
                    fail(u"selected swatch ring is wrong"_qs);
            }
            const auto ranked = WebcamFeedback::rankedKnownColors(first, uncertainImage);
            if (uncertain && !list.isEmpty() && list.first()->property("colorId").toUInt() != ranked.first()->id())
                fail(u"first swatch is not the camera's top color match"_qs);
            if (!fb->m_choices->findChildren<QScrollArea *>(u"WebcamChoiceColors"_qs).isEmpty()
                    || fb->m_choiceColorContent->findChild<QScrollBar *>())
                fail(u"the old scrolling color strip is still present"_qs);
            auto *more = fb->m_choiceColorContent->findChild<QToolButton *>(u"WebcamChoiceMoreColors"_qs);
            if (!more || !more->isVisible() || more->text().isEmpty() || more->accessibleName() != tr("More colors…"))
                return details(u"More colors button missing"_qs);
            if (!fb->m_choices->rect().contains(QRect(more->mapTo(fb->m_choices, QPoint()), more->size())))
                fail(u"More colors button is clipped"_qs);
            saveShot(u"roundi-not-sure.png"_qs);

            if (list.size() > 1) {
                QToolButton *targetButton = nullptr;
                for (auto *b : std::as_const(list))
                    if (!b->isChecked()) { targetButton = b; break; }
                if (targetButton) {
                    const uint id = targetButton->property("colorId").toUInt();
                    targetButton->click();
                    wait();
                    if (fb->m_choiceImages.at(0).color.resolve()->id() != id)
                        fail(u"clicking a swatch did not select its color"_qs);
                }
            }
            const auto *beforeWheel = fb->m_choiceImages.at(0).color.resolve();
            list = swatches();
            if (!list.isEmpty())
                wheel(list.first(), -120);
            if (fb->m_choiceImages.at(0).color.resolve() != beforeWheel)
                fail(u"wheel over a swatch changed the color"_qs);
            wheel(fb->m_choiceImages.at(0).button, -120);
            if (fb->m_choiceImages.at(0).color.resolve() == beforeWheel)
                fail(u"wheel over the picture did not change the color"_qs);

            // More colors opens the existing full picker and preserves the scan popup.
            more = nullptr;
            for (auto *b : fb->m_choiceColorContent->findChildren<QToolButton *>(u"WebcamChoiceMoreColors"_qs))
                if (b->isVisible()) more = b;
            if (!more)
                return details(u"More colors button disappeared"_qs);
            more->click();
            wait();
            if (!fb->m_fullColorPopup || !fb->m_fullColorPopup->isVisible()
                    || fb->m_fullColorPopup->objectName() != u"CockpitColorWheelPopup"_qs || !fb->m_choices)
                return details(u"More colors did not open the full color popup"_qs);
            auto *fullList = fb->m_fullColorPopup->findChild<QListWidget *>(u"CockpitColorListWidget"_qs);
            if (!fullList)
                return details(u"full color list missing"_qs);
            const auto *currentColor = fb->m_choiceImages.at(0).color.resolve();
            QListWidgetItem *chooseItem = nullptr;
            bool currentVisible = false;
            for (int i = fullList->count() - 1; i >= 0; --i) {
                auto *it = fullList->item(i);
                const auto *c = BrickLink::core()->color(it->data(Qt::UserRole).toUInt());
                if (c == currentColor)
                    currentVisible = !it->isHidden()
                            && fullList->viewport()->rect().intersects(fullList->visualItemRect(it));
                if (!chooseItem && c && c != currentColor && known.contains(c))
                    chooseItem = it;
            }
            if (!currentVisible)
                fail(u"full color popup did not scroll to the current color"_qs);
            if (chooseItem) {
                const auto *chosen = BrickLink::core()->color(chooseItem->data(Qt::UserRole).toUInt());
                emit fullList->itemClicked(chooseItem);
                wait();
                if (!fb->m_choices || fb->m_choiceImages.at(0).color.resolve() != chosen)
                    fail(u"full color popup selection was not applied to the scan"_qs);
                if (total() != 0)
                    fail(u"choosing a color added a part before picking"_qs);
            } else {
                fail(u"full color popup has no alternative catalog color"_qs);
            }

            // Added but uncertain: same controls, and choosing from the full popup corrects the lot.
            reset();
            fb->showChoices({ QuickAddBar::ScanCandidate { first, red, 0.70 } },
                            QPointF(0.5, 0.5), [](int) {}, false, QImage());
            {
                auto *lot = new BrickLink::Lot(first, red);
                lot->setQuantity(1);
                fb->dismissChoices();
                fb->captureBefore(model);
                model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
                fb->recordConfident(model, m_view, lot, QPointF(0.5, 0.5), QImage(), red, 0,
                                    { WebcamFeedback::SavedAutoCandidate { SavedItem(first), 0.86 } }, QRectF());
                wait();
                checkCards(u"added-uncertain"_qs);
                if (swatches().isEmpty())
                    fail(u"uncertain Added popup has no color swatches"_qs);
                if (fb->m_choices) {
                    const int uncertainHeight = fb->m_choices->height();
                    qInfo() << "ROUNDI HEIGHT" << certainHeight << uncertainHeight;
                    if (uncertainHeight - certainHeight > 36)
                        fail(u"color row makes the popup too tall"_qs);
                    // The titles may differ by a few pixels.
                    if (fb->m_choices->width() - certainWidth > 8)
                        fail(u"color row makes the popup wider"_qs);
                    saveShot(u"roundi-added-uncertain.png"_qs);
                }
                more = nullptr;
                for (auto *b : fb->m_choiceColorContent->findChildren<QToolButton *>(u"WebcamChoiceMoreColors"_qs))
                    if (b->isVisible()) more = b;
                if (!more)
                    return details(u"Added popup More colors button missing"_qs);
                more->click();
                wait();
                fullList = fb->m_fullColorPopup
                        ? fb->m_fullColorPopup->findChild<QListWidget *>(u"CockpitColorListWidget"_qs) : nullptr;
                if (!fullList)
                    return details(u"Added popup did not open the full color list"_qs);
                chooseItem = nullptr;
                for (int i = 0; i < fullList->count(); ++i) {
                    if (fullList->item(i)->data(Qt::UserRole).toUInt() == blue->id())
                        chooseItem = fullList->item(i);
                }
                if (!chooseItem)
                    return details(u"blue is missing from the full color list"_qs);
                emit fullList->itemClicked(chooseItem);
                wait();
                int blueCount = 0;
                for (auto *l : model->lots())
                    if (!before.contains(l) && l->color() == blue)
                        blueCount += l->quantity();
                if (blueCount != 1 || total() != 1)
                    fail(u"full color popup did not correct the added lot"_qs);
            }

            // Color lock prevents changing colors.
            fb->dismissChoices();
            m_view->setColorLock(true, red);
            fb->showChoices({ QuickAddBar::ScanCandidate { first, red, 0.70 } },
                            QPointF(0.5, 0.5), [](int) {}, false, QImage());
            wait();
            if (!fb->m_choices)
                return details(u"locked popup missing"_qs);
            if (fb->m_choiceColorContent->isVisible())
                fail(u"color lock still shows editable swatches"_qs);
            wheel(fb->m_choiceImages.at(0).button, -120);
            fb->setChoiceColor(0, blue);
            if (fb->m_choiceImages.at(0).color.resolve() != red)
                fail(u"color lock did not preserve the color"_qs);
            m_view->setColorLock(false);

            // Larger popup, as on a scaled-up Mac display.
            reset();
            Config::inst()->setValue(u"Scanner/PopupScale"_qs, 2.0);
            scan(makeImage(certain->color(), false), certain, 0.98, false);
            checkCards(u"added-certain-scaled"_qs);
            saveShot(u"roundi-added-scaled.png"_qs);
            fb->showChoices({ QuickAddBar::ScanCandidate { first, uncertainColor, 0.70 },
                              QuickAddBar::ScanCandidate { second, second->defaultColor(), 0.60 } },
                            QPointF(0.5, 0.5), [](int) {}, false, uncertainImage);
            wait();
            checkCards(u"not-sure-scaled"_qs);
            saveShot(u"roundi-not-sure-scaled.png"_qs);
            return failures.join(u"\n"_qs);
        }

        if (kind.startsWith(u"replay\n"_qs)) {
            const QStringList f = kind.split(QLatin1Char('\n'));
            if (f.size() != 6)
                return u"invalid replay test"_qs;
            const QString input = f.at(1);
            auto field = [&](const QString &name) {
                for (const QString &token : input.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                    if (token.startsWith(name + QLatin1Char('=')))
                        return token.mid(name.size() + 1);
                }
                return QString();
            };
            auto list = [&](const QString &name) {
                QString value = field(name);
                if (value.startsWith(QLatin1Char('[')) && value.endsWith(QLatin1Char(']')))
                    value = value.mid(1, value.size() - 2);
                return value.split(QLatin1Char(','), Qt::SkipEmptyParts);
            };
            const int count = field(u"blobs"_qs).toInt();
            const int split = f.at(3).isEmpty() ? field(u"split"_qs).toInt() : f.at(3).toInt();
            const int wanted = f.at(4).toInt();
            const QStringList ids = list(u"blob_parts"_qs);
            const QStringList scores = list(u"blob_scores"_qs);
            if (count < 2 || ids.size() != count || scores.size() != count)
                return u"invalid replay fields"_qs;
            Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, f.at(2).toInt());

            const auto *wholeItem = BrickLink::core()->item('P', ids.last().toLatin1());
            if (!wholeItem)
                return u"replay part missing: "_qs + ids.last();
            const auto known = WebcamFeedback::knownColorsOf(wholeItem);
            const BrickLink::Color *replayColor = known.contains(red) ? red
                    : known.isEmpty() ? red : known.first();
            const QColor pixel = replayColor->color();
            image.fill(QColor(25, 25, 25));
            {
                QPainter painter(&image);
                painter.fillRect(QRect(25, 75, 120, 65), pixel);
                painter.fillRect(QRect(195, 80, 55, 95), pixel);
            }
            Scanner::MultiPartSegmenter::Options options;
            options.greenBox = true;
            const auto seg = Scanner::MultiPartSegmenter::segment(image, options);
            if (int(seg.parts.size()) != count || seg.splitParts != 0)
                return u"replay image must contain naturally separate blobs"_qs;
            QVector<Scanner::BoxSimilarity::Blob> blobs;
            for (int i = 0; i < count; ++i)
                blobs.append(Scanner::BoxSimilarity::describe(image, seg, i));
            const auto guard = Scanner::BoxSimilarity::countGuard(image, seg, blobs);
            using Guard = Scanner::BoxSimilarity::CountGuard;
            if (guard != Guard::Shape && guard != Guard::Size)
                return u"replay image must fail the previous shape or size guard"_qs;

            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(wholeItem, replayColor, field(u"whole_score"_qs).toDouble() / 100.0);
            batch->generation = BrickLink::Database::generation();
            batch->count = count;
            batch->splitParts = split;
            batch->guard = f.at(3) == u"cut"_qs ? int(Guard::Cut) : int(guard);
            if (f.at(3) == u"cut"_qs)
                batch->splitParts = 1;
            for (int i = 0; i < count; ++i) {
                const auto *it = BrickLink::core()->item('P', ids.at(i).toLatin1());
                if (!it)
                    return u"replay part missing: "_qs + ids.at(i);
                BoxRecognition rec;
                rec.item = SavedItem(it);
                rec.color = SavedColor(i == 1 && f.at(5).contains(u"different-color"_qs) ? blue : replayColor);
                rec.score = scores.at(i).toDouble() / 100.0;
                rec.photoColor = f.at(5).contains(u"different-color"_qs) && i == 1 ? blue->color() : pixel;
                rec.done = true;
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            scan.boxDiagnostic = input.left(input.indexOf(u" decision="_qs));
            const qint64 start = QFileInfo(ScanScores::logPath()).size();
            completeBoxScan(scan);
            const SingleScan completed = m_completedBoxScan;
            if (completed.boxAddCount != wanted) {
                return u"replay expected decision count "_qs + QString::number(wanted)
                        + u", got "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision;
            }
            QString expectedDecision = f.at(5);
            if (expectedDecision.startsWith(u"different-color:"_qs))
                expectedDecision = expectedDecision.mid(16);
            if (completed.boxDecision != expectedDecision)
                return u"replay expected decision "_qs + expectedDecision
                        + u", got "_qs + completed.boxDecision;

            resumeBoxScan(completed);
            QFile log(ScanScores::logPath());
            if (!log.open(QIODevice::ReadOnly))
                return details(u"replay log missing"_qs);
            log.seek(start);
            const QString addedLog = QString::fromUtf8(log.readAll());
            if (!addedLog.contains(u"decision="_qs + expectedDecision))
                return details(u"replay decision was not logged: "_qs + addedLog);
            const bool wholeConfident = field(u"whole_score"_qs).toDouble() >= f.at(2).toDouble();
            if (wanted > 1 || wholeConfident) {
                if (total() != wanted)
                    return details(u"replay added the wrong quantity; "_qs + addedLog);
            } else {
                // A whole-box result below the normal threshold still asks the user to choose.
                if (total() != 0 || !fb->m_choices || fb->m_addedPopup)
                    return details(u"uncertain replay should show the normal choice popup; "_qs + addedLog);
                fb->pick(0);
                const int pickedCount = completed.boxPickCount > 1 ? completed.boxPickCount : 1;
                if (total() != pickedCount)
                    return details(u"choosing a part after an uncertain replay added the wrong quantity"_qs);
            }
            return { };
        }

        if (kind.startsWith(u"roundg\n"_qs)) {
            const QStringList f = kind.split(QLatin1Char('\n'));
            if (f.size() != 3)
                return u"invalid roundg replay"_qs;
            const QString input = f.at(1);
            const QString mode = f.at(2);
            auto field = [&](const QString &name) {
                for (const QString &token : input.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                    if (token.startsWith(name + QLatin1Char('=')))
                        return token.mid(name.size() + 1);
                }
                return QString();
            };
            auto list = [&](const QString &name) {
                QString value = field(name);
                if (value.startsWith(QLatin1Char('[')) && value.endsWith(QLatin1Char(']')))
                    value = value.mid(1, value.size() - 2);
                return value.split(QLatin1Char(','), Qt::SkipEmptyParts);
            };
            Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, 85);
            const auto *tile = BrickLink::core()->item('P', "3023");
            const auto *color69 = BrickLink::core()->color(69);
            if (!tile || !color69)
                return u"roundg replay part or color is missing"_qs;
            const QStringList ids = list(u"blob_parts"_qs);
            const QStringList scores = list(u"blob_scores"_qs);
            if (ids.size() != 2 || scores.size() != 2)
                return u"invalid roundg replay fields"_qs;

            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(tile, color69, field(u"whole_score"_qs).toDouble() / 100.0);
            if (mode == u"different-pick"_qs) {
                Scanner::Core::DetailedItemMatch other {};
                other.item = second;
                other.score = 0.40;
                batch->original.items.append(other);
            }
            batch->generation = BrickLink::Database::generation();
            batch->count = 2;
            batch->splitParts = mode == u"split"_qs ? 1 : 0;
            batch->guard = int(batch->splitParts ? Scanner::BoxSimilarity::CountGuard::Cut
                                                  : Scanner::BoxSimilarity::CountGuard::Allowed);
            for (int i = 0; i < 2; ++i) {
                BoxRecognition rec;
                const auto *it = BrickLink::core()->item('P', ids.at(i).toLatin1());
                rec.item = SavedItem(it);
                rec.score = scores.at(i).toDouble() / 100.0;
                rec.photoColor = color69->color();
                // The photo does not settle the catalog shade.
                rec.color = SavedColor();
                if (mode == u"auto"_qs || mode == u"split"_qs || mode == u"low-blob"_qs)
                    rec.recognizedColor = SavedColor(color69);
                if (mode == u"conflicting-colors"_qs)
                    rec.recognizedColor = SavedColor(i == 0 ? color69 : blue);
                rec.done = true;
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }

            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            scan.boxDiagnostic = input.left(input.indexOf(u" decision="_qs));
            completeBoxScan(scan);
            SingleScan completed = m_completedBoxScan;
            const bool automatic = mode == u"auto"_qs;
            if (completed.boxAddCount != (automatic ? 2 : 1))
                return u"unexpected initial count "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision;
            resumeBoxScan(completed);

            if (!automatic) {
                if (total() != 0 || !fb->m_choices || fb->m_addedPopup)
                    return details(u"expected a choice popup before picking"_qs);
                int index = 0;
                if (mode == u"different-pick"_qs) {
                    index = -1;
                    for (int i = 0; i < fb->m_choiceImages.size(); ++i) {
                        if (fb->m_choiceImages.at(i).item.resolve() == second)
                            index = i;
                    }
                } else if (!fb->m_choiceImages.isEmpty()) {
                    fb->m_choiceImages[0].color = SavedColor(color69);
                    fb->m_choiceColorsChanged.insert(0);
                }
                if (index < 0)
                    return details(u"alternative part is missing from the choice popup"_qs);
                fb->pick(index);
            }

            // The minimum blob score only limits automatic adding. Both separate blobs
            // agreed on the part, so an explicit user pick of that part still adds both.
            const bool multiple = automatic || mode == u"pick"_qs || mode == u"low-blob"_qs;
            const int wanted = multiple ? 2 : 1;
            if (total() != wanted || lotCount() != 1)
                return details(u"roundg replay added the wrong quantity"_qs);
            for (auto *lot : model->lots()) {
                if (!before.contains(lot) && mode != u"different-pick"_qs
                        && (lot->item() != tile || lot->color() != color69))
                    return details(u"roundg replay added the wrong part or color"_qs);
            }
            if (multiple) {
                if (!status().contains(tr("×%1").arg(2)))
                    return details(u"roundg status is missing ×2"_qs);
                if (!fb->m_choices || !fb->m_addedPopup || !popupText().contains(tr("×%1").arg(2)))
                    return details(u"roundg Added popup is missing ×2"_qs);
                fb->undo(QPointF(0.5, 0.5));
                if (total() != 0)
                    return details(u"one Undo did not remove both parts"_qs);
            }
            return { };
        }

        if (kind.startsWith(u"fallback-"_qs)) {
            const QString mode = kind.mid(9);
            const auto *whole = BrickLink::core()->item('P', mode == u"uncertain"_qs ? "34103" : "2431");
            const auto *other = BrickLink::core()->item('P', "59233");
            const auto *shade = BrickLink::core()->color(mode == u"uncertain"_qs ? 48 : 103);
            if (!whole || !other || !shade)
                return u"fallback test catalog item missing"_qs;
            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(whole, shade, 0.87);
            batch->generation = BrickLink::Database::generation();
            batch->count = 3;
            batch->splitParts = 0;
            batch->guard = int(Scanner::BoxSimilarity::CountGuard::Allowed);
            if (mode == u"shapes"_qs)
                batch->guard = int(Scanner::BoxSimilarity::CountGuard::Shape);
            for (int i = 0; i < 3; ++i) {
                BoxRecognition rec;
                rec.done = true;
                rec.photoColor = shade->color();
                if (mode == u"empty"_qs) {
                    if (i == 0) {
                        rec.item = SavedItem(other);
                        rec.score = 0.51;
                        rec.color = SavedColor(shade);
                    } else {
                        rec.score = 0.0;
                    }
                } else if (mode == u"uncertain"_qs) {
                    rec.item = SavedItem(whole);
                    rec.score = i == 0 ? 0.70 : 0.86;
                    rec.color = SavedColor();
                    rec.photoColor = QColor();
                } else if (mode == u"shapes"_qs) {
                    rec.item = SavedItem(whole);
                    rec.score = 0.40;
                } else if (mode == u"different"_qs) {
                    rec.item = SavedItem(i == 2 ? other : whole);
                    rec.score = i == 2 ? 0.90 : 0.88;
                    rec.color = SavedColor(shade);
                } else {
                    return u"unknown fallback mode"_qs;
                }
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            completeBoxScan(scan);
            const SingleScan completed = m_completedBoxScan;
            const int wanted = (mode == u"empty"_qs || mode == u"uncertain"_qs) ? 3 : 1;
            if (completed.boxAddCount != wanted)
                return u"fallback expected count "_qs + QString::number(wanted)
                        + u", got "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision;
            if (wanted == 3 && completed.boxItem.resolve() != whole)
                return u"fallback did not use the whole-box part"_qs;
            if (wanted == 3 && !completed.boxColorUncertain
                    && !completed.boxDecision.contains(u"whole_box_fallback"_qs)
                    && completed.boxAddCount == 3 && mode == u"empty"_qs)
                return u"fallback add was not marked color-uncertain"_qs;
            if (wanted == 3 && mode == u"uncertain"_qs && completed.boxAddCount != 3)
                return u"uncertain color case did not add 3"_qs;
            if (wanted == 3 && (!completed.boxColorUncertain
                    || completed.boxDecision != u"add_3_whole_box_fallback"_qs))
                return u"fallback add was not marked uncertain"_qs;
            if (mode == u"empty"_qs) {
                // Exercise the response path with two pending blobs; the last response
                // is deliberately left pending so this diagnostic check adds nothing.
                auto pending = std::make_shared<BoxBatch>();
                pending->original = batch->original;
                pending->generation = batch->generation;
                pending->count = 3;
                pending->blobGroups = { 0, 1, 1 };
                pending->recognitions.resize(3);
                BoxCropInfo info;
                info.width = 224;
                info.height = 112;
                info.padded = true;
                info.upscaled = true;
                info.foregroundPixels = 500;
                pending->cropInfo = { info, info, info };
                pending->requestIndex.insert(0xfffe0001u, 1);
                SingleScan waiting = scan;
                waiting.boxBatch = pending;
                m_singleWebcamScans.insert(0xfffe0001u, waiting);
                const QString logName = ScanScores::logPath() + u".empty-blobs.log"_qs;
                const qint64 logBefore = QFileInfo(logName).size();
                Scanner::Core::DetailedScanResult unresolved;
                Scanner::Core::DetailedItemMatch raw {};
                raw.score = 0.37;
                unresolved.items.append(raw);
                finishBoxRequest(0xfffe0001u, unresolved);
                m_singleWebcamScans.remove(0xfffe0001u);
                QFile log(logName);
                if (!log.open(QIODevice::ReadOnly) || !log.seek(logBefore))
                    return u"empty blob diagnostic log was not written"_qs;
                const auto lines = log.readAll().split(char(10));
                int logged = 0;
                for (const auto &line : lines) {
                    if (line.isEmpty())
                        continue;
                    ++logged;
                    if (!line.contains("crop_width=224 crop_height=112 padded=1 upscaled=1")
                            || !line.contains("candidates=1 top_raw_score=0.37"))
                        return QString::fromUtf8(line);
                }
                if (logged != 2)
                    return u"expected one diagnostic line for each empty blob"_qs;
            }
            resumeBoxScan(completed);
            if (wanted == 3) {
                if (total() != 3)
                    return details(u"fallback added the wrong quantity"_qs);
                fb->undo(QPointF(0.5, 0.5));
                if (total() != 0)
                    return details(u"one Undo did not remove the fallback add"_qs);
            } else if (total() > 1) {
                return details(u"guard case added more than one"_qs);
            }
            return { };
        }

        if (kind.startsWith(u"roundm-"_qs)) {
            const QString mode = kind.mid(7);
            const auto *whole = BrickLink::core()->item('P', "14716");
            const auto *other = BrickLink::core()->item('P', "4519");
            const auto *black = BrickLink::core()->color(11);
            const auto *white = BrickLink::core()->color(1);
            const auto *dbg = BrickLink::core()->color(85);
            const auto *dg = BrickLink::core()->color(10);
            if (!whole || !other || !black || !white || !dbg || !dg)
                return u"round m test catalog item missing"_qs;
            const BrickLink::Color *left = black;
            const BrickLink::Color *right = black;
            const BrickLink::Item *secondItem = whole;
            double firstScore = 0.83, secondScore = 0.61;
            int wanted = 2;
            bool wantFlag = false;
            QString wantGuard = u"ok"_qs;
            if (mode == u"weak-different"_qs) {
                secondItem = other;
                firstScore = 0.84;
                secondScore = 0.58;
                wantFlag = true;
            } else if (mode == u"confident-different"_qs) {
                secondItem = other;
                firstScore = 0.90;
                secondScore = 0.95;
                wanted = 1;
                wantGuard = u"different_part"_qs;
            } else if (mode == u"black-white"_qs) {
                right = white;
                firstScore = 0.91;
                secondScore = 0.93;
                wanted = 1;
                wantGuard = u"color"_qs;
            } else if (mode == u"dbg-dg"_qs) {
                left = dbg;
                right = dg;
                firstScore = 0.91;
                secondScore = 0.90;
                wantFlag = true;
            } else if (mode != u"same-low"_qs) {
                return u"unknown round m mode"_qs;
            }
            Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, 85);
            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(whole, left, 0.88);
            batch->generation = BrickLink::Database::generation();
            batch->count = 2;
            batch->splitParts = 0;
            batch->guard = int(Scanner::BoxSimilarity::CountGuard::Allowed);
            for (int i = 0; i < 2; ++i) {
                BoxRecognition rec;
                rec.done = true;
                rec.item = SavedItem(i == 0 ? whole : secondItem);
                const auto *co = i == 0 ? left : right;
                rec.color = SavedColor(co);
                rec.recognizedColor = SavedColor(co);
                rec.photoColor = co->color();
                rec.score = i == 0 ? firstScore : secondScore;
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            completeBoxScan(scan);
            const SingleScan completed = m_completedBoxScan;
            if (completed.boxAddCount != wanted)
                return u"round m expected count "_qs + QString::number(wanted)
                        + u", got "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision + u" "_qs + completed.boxDiagnostic;
            if (!completed.boxDiagnostic.contains(u" guard="_qs + wantGuard))
                return u"round m expected guard="_qs + wantGuard + u": "_qs + completed.boxDiagnostic;
            if (wanted == 2 && completed.boxItem.resolve() != whole)
                return u"round m did not use the whole-box part: "_qs + completed.boxDecision;
            if (wanted == 2 && mode != u"same-low"_qs && completed.boxColorUncertain != wantFlag)
                return u"round m color-uncertain flag mismatch: "_qs + completed.boxDecision;
            resumeBoxScan(completed);
            if (wanted == 2) {
                if (total() != 2)
                    return details(u"round m added the wrong quantity"_qs);
                fb->undo(QPointF(0.5, 0.5));
                if (total() != 0)
                    return details(u"one Undo did not remove the round m add"_qs);
            } else if (total() > 1) {
                return details(u"round m guard case added more than one"_qs);
            }
            return { };
        }

        if (kind.startsWith(u"roundo-"_qs)) {
            const QString mode = kind.mid(7);
            const auto *whole = BrickLink::core()->item('P', "14716");
            const auto *other = BrickLink::core()->item('P', "4519");
            const auto *black = BrickLink::core()->color(11);
            const auto *white = BrickLink::core()->color(1);
            const auto *dbg = BrickLink::core()->color(85);
            const auto *dg = BrickLink::core()->color(10);
            if (!whole || !other || !black || !white || !dbg || !dg)
                return u"round o test catalog item missing"_qs;
            const BrickLink::Color *left = black;
            const BrickLink::Color *right = black;
            const BrickLink::Item *secondItem = whole;
            const BrickLink::Item *firstItemForOrder = whole;
            double firstScore = 0.83, secondScore = 0.61;
            int wanted = 2;
            bool wantFlag = false;
            QString wantGuard = u"ok"_qs;
            if (mode == u"weak-different"_qs) {
                secondItem = other;
                firstScore = 0.84;
                secondScore = 0.58;
                wantFlag = true;
            } else if (mode == u"confident-different"_qs) {
                secondItem = other;
                firstScore = 0.90;
                secondScore = 0.95;
                wanted = 1;
                wantGuard = u"different_part"_qs;
            } else if (mode == u"black-white"_qs) {
                right = white;
                firstScore = 0.91;
                secondScore = 0.93;
                wanted = 1;
                wantGuard = u"color"_qs;
            } else if (mode == u"dbg-dg"_qs) {
                left = dbg;
                right = dg;
                firstScore = 0.91;
                secondScore = 0.90;
                wantFlag = true;
            } else if (mode == u"order-90-58"_qs || mode == u"order-58-90"_qs) {
                secondItem = other;
                firstScore = mode == u"order-90-58"_qs ? 0.90 : 0.58;
                secondScore = mode == u"order-90-58"_qs ? 0.58 : 0.90;
                if (mode == u"order-58-90"_qs)
                    std::swap(secondItem, firstItemForOrder);
                wantFlag = true;
            } else if (mode == u"shape-80-78"_qs || mode == u"shape-78-80"_qs) {
                secondItem = other;
                firstScore = mode == u"shape-80-78"_qs ? 0.80 : 0.78;
                secondScore = mode == u"shape-80-78"_qs ? 0.78 : 0.80;
                if (mode == u"shape-78-80"_qs)
                    std::swap(secondItem, firstItemForOrder);
                wanted = 1;
                wantGuard = u"shape"_qs;
            } else if (mode == u"weak-parts-80-78"_qs) {
                secondItem = other;
                firstScore = 0.80;
                secondScore = 0.78;
                wantFlag = true;
            } else if (mode != u"same-low"_qs) {
                return u"unknown round o mode"_qs;
            }
            Config::inst()->setValue(u"Scanner/AutoAddThresholdPercent"_qs, 85);
            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(whole, left, 0.88);
            batch->generation = BrickLink::Database::generation();
            batch->count = 2;
            batch->splitParts = 0;
            batch->guard = int(Scanner::BoxSimilarity::CountGuard::Allowed);
            if (mode.startsWith(u"shape-"_qs))
                batch->guard = int(Scanner::BoxSimilarity::CountGuard::Shape);
            for (int i = 0; i < 2; ++i) {
                BoxRecognition rec;
                rec.done = true;
                rec.item = SavedItem(i == 0 ? firstItemForOrder : secondItem);
                const auto *co = i == 0 ? left : right;
                rec.color = SavedColor(co);
                rec.recognizedColor = SavedColor(co);
                rec.photoColor = co->color();
                rec.score = i == 0 ? firstScore : secondScore;
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            completeBoxScan(scan);
            const SingleScan completed = m_completedBoxScan;
            if (completed.boxAddCount != wanted)
                return u"round o expected count "_qs + QString::number(wanted)
                        + u", got "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision + u" "_qs + completed.boxDiagnostic;
            if (!completed.boxDiagnostic.contains(u" guard="_qs + wantGuard))
                return u"round o expected guard="_qs + wantGuard + u": "_qs + completed.boxDiagnostic;
            if (wanted == 2 && completed.boxItem.resolve() != whole)
                return u"round o did not use the whole-box part: "_qs + completed.boxDecision;
            if (wanted == 2 && mode != u"same-low"_qs && completed.boxColorUncertain != wantFlag)
                return u"round o color-uncertain flag mismatch: "_qs + completed.boxDecision;
            resumeBoxScan(completed);
            if (wanted == 2) {
                if (total() != 2)
                    return details(u"round o added the wrong quantity"_qs);
                fb->undo(QPointF(0.5, 0.5));
                if (total() != 0)
                    return details(u"one Undo did not remove the round o add"_qs);
            } else if (total() > 1) {
                return details(u"round o guard case added more than one"_qs);
            }
            return { };
        }

        if (kind.startsWith(u"colorgroup-"_qs)) {
            const QString mode = kind.mid(11);
            const auto *part = BrickLink::core()->item('P', "3001");
            const auto *dbg = BrickLink::core()->color(85);
            const auto *dg = BrickLink::core()->color(10);
            const auto *lbg = BrickLink::core()->color(86);
            const auto *lg = BrickLink::core()->color(9);
            const auto *black = BrickLink::core()->color(11);
            const auto *white = BrickLink::core()->color(1);
            if (!part || !dbg || !dg || !lbg || !lg || !black || !white)
                return u"color group catalog colors missing"_qs;
            const BrickLink::Color *left = dbg;
            const BrickLink::Color *right = dg;
            int wanted = 2;
            bool wantUncertain = true;
            if (mode == u"lbg-lg"_qs) {
                left = lbg;
                right = lg;
            } else if (mode == u"white-black"_qs) {
                left = white;
                right = black;
                wanted = 1;
                wantUncertain = false;
            } else if (mode == u"red-blue"_qs) {
                left = red;
                right = blue;
                wanted = 1;
                wantUncertain = false;
            } else if (mode == u"same-drift"_qs) {
                left = dg;
                right = dg;
                wantUncertain = false;
            } else if (mode != u"dbg-dg"_qs) {
                return u"unknown color group mode"_qs;
            }

            auto batch = std::make_shared<BoxBatch>();
            batch->original = resultFor(part, left, 0.96);
            batch->generation = BrickLink::Database::generation();
            batch->count = 2;
            batch->splitParts = 0;
            batch->guard = int(Scanner::BoxSimilarity::CountGuard::Allowed);
            for (int i = 0; i < 2; ++i) {
                BoxRecognition rec;
                rec.item = SavedItem(part);
                const auto *co = i == 0 ? left : right;
                rec.color = SavedColor(co);
                rec.recognizedColor = SavedColor(co);
                rec.score = i == 0 ? 0.91 : 0.97;
                // Same-color drift: photo samples differ by more than the old photo limit,
                // but both still name the same catalog color.
                rec.photoColor = mode == u"same-drift"_qs
                        ? (i == 0 ? QColor(132, 131, 117) : QColor(70, 69, 62))
                        : co->color();
                rec.done = true;
                batch->recognitions.append(rec);
                batch->blobGroups.append(i);
            }
            SingleScan scan;
            scan.photo = image;
            scan.boxPhoto = image;
            scan.target = View::ScanTarget(m_view);
            scan.point = true;
            scan.webcam = true;
            scan.boxAnalyzed = true;
            scan.boxBatch = batch;
            completeBoxScan(scan);
            const SingleScan completed = m_completedBoxScan;
            if (completed.boxAddCount != wanted)
                return u"color group expected count "_qs + QString::number(wanted)
                        + u", got "_qs + QString::number(completed.boxAddCount)
                        + u": "_qs + completed.boxDecision;
            if (wanted > 1) {
                const auto *chosen = completed.boxColor.resolve();
                if (chosen != right)
                    return u"color group did not use the highest-confidence blob color"_qs;
                if (completed.boxColorUncertain != wantUncertain)
                    return u"color group uncertain flag mismatch"_qs;
            }
            resumeBoxScan(completed);
            if (wanted > 1) {
                if (total() != 2)
                    return details(u"color group added the wrong quantity"_qs);
                if (wantUncertain) {
                    if (!fb->m_choices || fb->m_choiceImages.isEmpty() || !fb->m_choiceImages.first().button)
                        return details(u"mixed color group did not show the added popup"_qs);
                    if (!fb->m_choiceImages.first().button->property("ScanColorUncertain").toBool())
                        return details(u"mixed color group was not marked color-uncertain"_qs);
                    int swatches = 0;
                    const auto buttons = fb->m_choices->findChildren<QAbstractButton *>();
                    for (auto *b : buttons) {
                        if (b && b->isVisible() && b->objectName().startsWith(u"WebcamChoiceColor_"_qs))
                            ++swatches;
                    }
                    if (swatches < 2)
                        return details(u"mixed color group did not show catalog swatches"_qs);
                }
            } else if (total() > 1) {
                return details(u"different colors were added together"_qs);
            }
            return { };
        }

        if (kind == u"picture-cache"_qs) {
            QPixmap source(80, 60);
            source.fill(Qt::white);
            {
                QPainter painter(&source);
                painter.fillRect(QRect(18, 12, 40, 32), QColor(180, 40, 40));
            }
            const int cacheBefore = s_scanCardPictureComputes;
            const QPixmap a = scanCardPicture(source, QSize(64, 40));
            const int afterFirst = s_scanCardPictureComputes;
            const QPixmap b = scanCardPicture(source, QSize(64, 40));
            const int afterSecond = s_scanCardPictureComputes;
            if (a.isNull() || b.isNull())
                return u"card picture cache returned an empty picture"_qs;
            if (afterFirst != cacheBefore + 1)
                return u"first card picture was not computed"_qs;
            if (afterSecond != afterFirst)
                return u"layout recomputed the card picture"_qs;
            QPixmap big(320, 240);
            big.fill(Qt::white);
            {
                QPainter painter(&big);
                painter.fillRect(QRect(40, 30, 220, 160), QColor(40, 90, 180));
            }
            QElapsedTimer clock;
            clock.start();
            const QPixmap miss = scanCardPicture(big, QSize(180, 120));
            const double missMs = double(clock.nsecsElapsed()) / 1000000.0;
            clock.restart();
            constexpr int repeats = 95;
            for (int i = 0; i < repeats; ++i)
                scanCardPicture(big, QSize(180, 120));
            const double hitMs = double(clock.nsecsElapsed()) / 1000000.0;
            qInfo().noquote() << "CARD_PICTURE_TIMING uncached_ms" << missMs
                              << "cached_95_ms" << hitMs
                              << "cached_each_ms" << (hitMs / repeats)
                              << "null" << miss.isNull();
            if (!fb->m_choices) {
                const auto *item = BrickLink::core()->item('P', "3001");
                const auto *cacheRed = BrickLink::core()->color(5);
                if (item && cacheRed)
                    fb->showChoices({ QuickAddBar::ScanCandidate { item, cacheRed, 0.9 } },
                                    QPointF(0.5, 0.5), [](int) {}, false, QImage());
                QCoreApplication::processEvents();
            }
            if (fb->m_choices) {
                for (auto &ci : fb->m_choiceImages) {
                    if (ci.source.isNull())
                        ci.source = big;
                }
                s_scanCardPictureCacheEnabled = false;
                int layoutBefore = s_scanCardPictureComputes;
                clock.restart();
                for (int i = 0; i < repeats; ++i)
                    fb->layoutChoices(false);
                const double beforeMs = double(clock.nsecsElapsed()) / 1000000.0;
                const int beforeComputes = s_scanCardPictureComputes - layoutBefore;
                s_scanCardPictureCacheEnabled = true;
                layoutBefore = s_scanCardPictureComputes;
                clock.restart();
                for (int i = 0; i < repeats; ++i)
                    fb->layoutChoices(false);
                const double afterMs = double(clock.nsecsElapsed()) / 1000000.0;
                qInfo().noquote() << "POPUP_LAYOUT_TIMING repeats" << repeats
                                  << "before_ms" << beforeMs
                                  << "before_computes" << beforeComputes
                                  << "after_ms" << afterMs
                                  << "after_computes" << (s_scanCardPictureComputes - layoutBefore);
            }
            return { };
        }

        if (kind == u"roundn-paint"_qs) {
            auto wait = [](int ms) {
                QEventLoop loop;
                QTimer::singleShot(ms, &loop, &QEventLoop::quit);
                loop.exec();
            };
            struct Restore {
                QVariant duration = Config::inst()->value(u"Scanner/ScanPopupDurationMs"_qs, 0);
                QVariant x = Config::inst()->value(u"Scanner/ScanPopupFixedX"_qs, QVariant());
                QVariant y = Config::inst()->value(u"Scanner/ScanPopupFixedY"_qs, QVariant());
                ~Restore() {
                    auto *c = Config::inst();
                    c->setValue(u"Scanner/ScanPopupDurationMs"_qs, duration);
                    ScannerPopupPrefs::resetCustomPosition();
                    if (x.isValid()) c->setValue(u"Scanner/ScanPopupFixedX"_qs, x);
                    if (y.isValid()) c->setValue(u"Scanner/ScanPopupFixedY"_qs, y);
                }
            } restore;
            Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 0);
            ScannerPopupPrefs::resetCustomPosition();

            auto metric = [](const char *key) {
                const auto &m = AddPerf::state().metrics;
                const auto it = m.find(key);
                return it == m.end() ? 0 : it->second.calls;
            };
            auto lineCount = [](const QString &line, const QString &key) {
                for (const QString &part : line.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                    if (part.startsWith(key + QLatin1Char('=')))
                        return part.mid(key.size() + 1).toInt();
                }
                return -1;
            };
            auto *tv = m_view ? m_view->findChild<QTableView *>() : nullptr;
            if (!tv)
                return u"parts table missing"_qs;
            struct PaintCounter : QObject {
                int paints = 0;
                bool eventFilter(QObject *, QEvent *e) override {
                    if (e->type() == QEvent::Paint) ++paints;
                    return false;
                }
            } counter;
            tv->viewport()->installEventFilter(&counter);

            QVector<int> paints, refreshes, pictures, models, viewportPaints;
            int repaintCount = -1, moveCount = -1;
            for (int i = 0; i < 10; ++i) {
                AddPerf::beginScan();
                AddPerf::state().lastLine.clear();
                counter.paints = 0;
                run();
                if (i == 2 && fb->m_choices) {
                    // Drag the Stay popup once, as Dylan did.
                    QWidget *popup = fb->m_choices;
                    const QPoint start = popup->mapToGlobal(QPoint(8, 8));
                    QMouseEvent press(QEvent::MouseButtonPress, QPointF(8, 8), QPointF(start),
                                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(popup, &press);
                    for (int step = 1; step <= 20; ++step) {
                        const QPoint g = start + QPoint(step * 4, step * 2);
                        QMouseEvent move(QEvent::MouseMove, QPointF(popup->mapFromGlobal(g)), QPointF(g),
                                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(popup, &move);
                        wait(15);
                    }
                    const QPoint end = start + QPoint(80, 40);
                    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(popup->mapFromGlobal(end)), QPointF(end),
                                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(popup, &release);
                }
                // Simulate live camera frames repainting the preview.
                for (int f = 0; f < 60; ++f) {
                    if (m_webcamPreview)
                        m_webcamPreview->update();
                    wait(16);
                }
                for (int w = 0; w < 40 && AddPerf::state().active; ++w)
                    wait(25);
                const QString line = AddPerf::state().lastLine;
                if (AddPerf::state().active || !line.contains(u" add_perf "_qs))
                    return details(u"performance window did not close automatically in Stay mode"_qs);
                for (const QString &key : { u"sync_top"_qs, u"auto_timer"_qs, u"camera_frames"_qs,
                                            u"data_changed"_qs, u"viewport_updates"_qs }) {
                    if (lineCount(line, key) < 0)
                        return details(u"performance log is missing "_qs + key);
                }
                paints.append(metric("view_paint"));
                refreshes.append(metric("view_refresh"));
                pictures.append(metric("picture"));
                models.append(metric("model3d"));
                viewportPaints.append(counter.paints);
                qInfo().noquote() << u"Paint budget add"_qs << (i + 1)
                                  << u"view_paint"_qs << paints.last()
                                  << u"view_refresh"_qs << refreshes.last()
                                  << u"picture"_qs << pictures.last()
                                  << u"model3d"_qs << models.last()
                                  << u"viewport_paints"_qs << viewportPaints.last();

                if (total() != (i + 1) * 2)
                    return details(u"paint budget scan added the wrong quantity"_qs);
                if (!fb->m_choices || !fb->m_choices->isVisible())
                    return details(u"Stay popup is missing"_qs);

                if (i == 0) {
                    // Idle activity after the window closed must not be counted.
                    const auto closedMetrics = AddPerf::state().metrics;
                    AddPerf::count("camera_frames");
                    {
                        ADD_PERF("view_paint");
                    }
                    tv->viewport()->update();
                    wait(300);
                    for (const auto &entry : AddPerf::state().metrics) {
                        const auto it = closedMetrics.find(entry.first);
                        if (it == closedMetrics.end() || it->second.calls != entry.second.calls)
                            return details(u"idle activity was counted after the performance window closed"_qs);
                    }
                    if (AddPerf::state().lastLine != line || lineCount(line, u"sync_top"_qs) <= 0)
                        return details(u"performance counters were not recorded correctly"_qs);
                }

                if (i == 4) {
                    QWidget *popup = fb->m_choices;
                    QWidget *host = popup->parentWidget();
                    const QPoint original = fb->choiceLocalPos();
                    const QPoint table = host->mapFromGlobal(tv->viewport()->mapToGlobal(QPoint(20, 20)));
                    fb->moveChoiceLocal(table);
                    wait(100);
                    if (!QRect(popup->mapToGlobal(QPoint()), popup->size()).intersects(
                            QRect(tv->viewport()->mapToGlobal(QPoint()), tv->viewport()->size())))
                        return details(u"test popup does not overlap the parts table"_qs);

                    counter.paints = 0;
                    for (int f = 0; f < 60; ++f) {
                        popup->update();
                        if (fb->m_choiceCatalogName)
                            fb->m_choiceCatalogName->update();
                        wait(16);
                    }
                    wait(50);
                    repaintCount = counter.paints;
                    counter.paints = 0;
                    for (int f = 0; f < 60; ++f) {
                        fb->moveChoiceLocal(table + QPoint(f % 10, (f / 10) % 5));
                        wait(16);
                    }
                    fb->moveChoiceLocal(table);
                    wait(50);
                    moveCount = counter.paints;
                    qInfo().noquote() << u"Paint budget overlap: 60 popup repaints ->"_qs << repaintCount
                                      << u"table paints; 60 popup moves ->"_qs << moveCount << u"table paints"_qs;
                    fb->moveChoiceLocal(original);
                    wait(50);
                }
            }

            for (int i = 0; i < 10; ++i) {
                if (paints[i] > 100 || refreshes[i] > (i == 0 ? 150 : 30)
                        || pictures[i] > (i == 0 ? 3000 : 1000) || models[i] > 100
                        || viewportPaints[i] > 15) {
                    return details(u"paint budget exceeded on add "_qs + QString::number(i + 1));
                }
            }
            // Later adds must not cost more than earlier ones, apart from small timing differences.
            auto nonGrowing = [](const QVector<int> &v, int tolerance) {
                const int early = std::max(v[1], v[3]);
                for (int i = 5; i < v.size(); ++i) {
                    if (v[i] > early + tolerance)
                        return false;
                }
                return true;
            };
            if (!nonGrowing(paints, 10) || !nonGrowing(refreshes, 5)
                    || !nonGrowing(pictures, 150) || !nonGrowing(models, 10)
                    || !nonGrowing(viewportPaints, 5))
                return details(u"paint or refresh counts grew over repeated adds"_qs);
            if (repaintCount < 0 || repaintCount > 5 || moveCount < 0 || moveCount > 5)
                return details(u"repainting or moving the popup over the table repainted the table too often"_qs);

            // The popup and both attached labels follow the main window.
            QWidget *host = fb->m_choices->parentWidget();
            if (!fb->m_choiceCatalogName || !fb->m_choiceCaption)
                return details(u"popup labels missing"_qs);
            QWidget *popup = fb->m_choices;
            QWidget *label = fb->m_choiceCatalogName;
            QWidget *caption = fb->m_choiceCaption;
            // Keep the saved popup clear of the edges, including the small offscreen test display.
            const QPoint nearTop(30, 30);
            ScannerPopupPrefs::saveFixedPosition(host, QPointF(nearTop));
            fb->moveChoiceLocal(nearTop);
            fb->m_choiceCaptionText = u"Caption"_qs;
            fb->placeChoiceCaption();
            caption->show();

            auto localRect = [host](QWidget *w) {
                return QRect(host->mapFromGlobal(w->mapToGlobal(QPoint(0, 0))), w->size());
            };
            const QPoint hostPos = host->pos();
            const Qt::WindowStates hostState = host->windowState();
            const QRect popupBefore = localRect(popup);
            const QRect labelBefore = localRect(label);
            const QRect captionBefore = localRect(caption);
            struct RestoreHost {
                QPointer<QWidget> host;
                QPoint pos;
                Qt::WindowStates state;
                ~RestoreHost() {
                    if (!host) return;
                    host->setWindowState(state);
                    host->show();
                    host->move(pos);
                }
            } restoreHost { host, hostPos, hostState };

            auto aligned = [&](const QString &what) -> QString {
                if (!fb->m_choices || !fb->m_choiceCatalogName || !fb->m_choiceCaption)
                    return what + u": scan popup was dismissed"_qs;
                if (!popup->isVisible() || !label->isVisible() || !caption->isVisible())
                    return what + u": popup, catalog name or caption is hidden"_qs;
                if (localRect(popup) != popupBefore || localRect(label) != labelBefore
                        || localRect(caption) != captionBefore)
                    return what + u": popup or its labels did not follow the main window"_qs;
                return { };
            };
            auto allHidden = [&]() {
                return !popup->isVisible() && (!fb->m_choiceCatalogName || !label->isVisible())
                        && (!fb->m_choiceCaption || !caption->isVisible());
            };

            host->move(hostPos + QPoint(40, 30));
            wait(100);
            if (host->pos() != hostPos + QPoint(40, 30))
                return details(u"test could not move the main window"_qs);
            QString error = aligned(u"moving main window"_qs);
            if (!error.isEmpty()) return details(error);

            host->showMinimized();
            wait(100);
            if (!fb->m_choices || !allHidden())
                return details(u"minimizing the main window did not hide and keep the scan popup"_qs);
            if (!fb->m_choices)
                return details(u"minimizing dismissed the scan popup"_qs);

            host->setWindowState(hostState & ~Qt::WindowMinimized);
            host->show();
            wait(100);
            error = aligned(u"restoring main window"_qs);
            if (!error.isEmpty()) return details(error);

            host->hide();
            wait(100);
            if (!fb->m_choices || !allHidden())
                return details(u"hiding the main window did not hide and keep the scan popup"_qs);
            host->move(hostPos + QPoint(20, 15));
            host->show();
            wait(100);
            error = aligned(u"showing hidden main window"_qs);
            if (!error.isEmpty()) return details(error);

            host->move(hostPos);
            wait(100);
            error = aligned(u"moving main window back"_qs);
            if (!error.isEmpty()) return details(error);

            caption->hide();
            fb->m_choiceCaptionText.clear();
            wait(50);

            const QRect area = fb->choiceLocalGeometry().united(localRect(label))
                    .adjusted(-8, -8, 8, 8).intersected(host->rect());
            const QImage shot = fb->grabChoiceScreenshot(area).toImage();
            if (shot.isNull())
                return details(u"could not capture the scan popup"_qs);
            for (QWidget *layer : { popup, label }) {
                const QImage own = layer->grab().toImage();
                const QPoint at = localRect(layer).topLeft() - area.topLeft();
                int same = 0, checked = 0;
                const qreal dpr = shot.devicePixelRatio();
                const qreal ownDpr = own.devicePixelRatio();
                for (int y = 3; y < layer->height() - 3; y += 3) {
                    for (int x = 3; x < layer->width() - 3; x += 3) {
                        const QPoint sp(qRound((at.x() + x) * dpr), qRound((at.y() + y) * dpr));
                        const QPoint lp(qRound(x * ownDpr), qRound(y * ownDpr));
                        if (!shot.rect().contains(sp) || !own.rect().contains(lp))
                            continue;
                        ++checked;
                        if (shot.pixelColor(sp) == own.pixelColor(lp))
                            ++same;
                    }
                }
                if (!checked || same * 100 < checked * 80)
                    return details(u"screenshot does not show "_qs + layer->objectName());
            }
            const QString shotsDir = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            QString shotPath = qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS") + u".roundn.png"_qs;
            if (!shotsDir.isEmpty())
                shotPath = shotsDir + u"/roundn-popup.png"_qs;
            if (!shot.save(shotPath))
                return details(u"could not save the scan popup screenshot"_qs);
            qInfo().noquote() << u"Paint budget screenshot"_qs << shotPath;
            return { };
        }

        if (kind == u"performance"_qs) {
            // Run the same two-part scan and add on a 1080p frame and a populated document.
            const QImage base = image;
            for (int i = 0; i < 10; ++i) {
                const bool separate = i % 2 == 1;
                image = QImage(1920, 1080, QImage::Format_RGB32);
                image.fill(QColor(25, 25, 25));
                {
                    QPainter painter(&image);
                    painter.fillRect(QRect(350, 400, 400, 200), red->color());
                    painter.fillRect(separate ? QRect(1150, 400, 320, 250) : QRect(1150, 400, 400, 200),
                                     red->color());
                }
                // Use an empty drawer-specific part so every other run creates a new lot.
                BrickLink::LotList previous;
                for (auto *lot : model->lots())
                    if (!before.contains(lot))
                        previous.append(lot);
                if (!previous.isEmpty())
                    model->removeLots(previous);
                fb->dismissChoices();
                fb->discardUndo();
                QCoreApplication::processEvents();

                AddPerf::beginScan();
                QElapsedTimer timer;
                timer.start();
                run();
                const double addMs = double(timer.nsecsElapsed()) / 1000000.0;
                QCoreApplication::processEvents();
                window()->repaint();
                const double paintedMs = double(timer.nsecsElapsed()) / 1000000.0;
                AddPerf::flush();
                if (paintedMs >= 1000.0)
                    return details(u"adding a part took %1 ms"_qs.arg(paintedMs));
                qInfo().noquote() << "BENCH" << i << "lots" << model->lots().size()
                                  << "quantity" << total() << "add" << addMs << "painted" << paintedMs
                                  << AddPerf::state().lastLine;
                if (total() != 2)
                    return details(u"performance scan added the wrong quantity"_qs);
            }
            Q_UNUSED(base);
            return { };
        }

        Q_UNUSED(blue);
        if (MultiPartScanEnabled)
            return u"the old Multi-Part Scan UI must remain disabled"_qs;

        run();
        if (realistic) {
            QFile log(ScanScores::logPath());
            if (!log.open(QIODevice::ReadOnly))
                return details(u"scan score log missing"_qs);
            log.seek(logStart);
            const QString addedLog = QString::fromUtf8(log.readAll());
            int diagnosticLines = 0;
            for (const QString &line : addedLog.split(QLatin1Char('\n'))) {
                if (line.contains(u"\"box_count\""_qs)) {
                    ++diagnosticLines;
                    if (!line.contains(u"blobs="_qs + QString::number(fixtureBlobs) + u" "_qs)
                            || !line.contains(u"blob_scores=["_qs)
                            || !line.contains(u"decision="_qs)
                            || line.contains(fixturePath))
                        return details(u"invalid box diagnostic: "_qs + line);
                }
            }
            if (diagnosticLines != 1)
                return details(u"expected one box diagnostic, got "_qs + QString::number(diagnosticLines)
                               + u": "_qs + addedLog);
            if (fixtureMode == u"below"_qs) {
                if (total() != 0 || !fb->m_choices || fb->m_addedPopup)
                    return details(u"scores below 85% must not add automatically"_qs);
                if (!status().contains(u"2 seen, added 1 because"_qs))
                    return details(u"low-confidence status is missing"_qs);
                return { };
            }
            if (total() != expectedQuantity)
                return details(u"wrong quantity for "_qs + QFileInfo(fixturePath).fileName()
                               + u"; "_qs + addedLog);
            if (expectedQuantity > 1) {
                if (!status().contains(tr("×%1").arg(expectedQuantity)))
                    return details(u"status is missing the multiple count"_qs);
                if (!addedLog.contains(u"decision=add_2"_qs))
                    return details(u"diagnostic does not record the multiple add"_qs);
            } else if (fixtureBlobs > 1) {
                const QString prefix = QString::number(fixtureBlobs) + u" seen, added 1 because "_qs;
                if (!status().contains(prefix))
                    return details(u"status does not explain why only one was added"_qs);
            } else if (status().contains(u" seen, added 1 because "_qs)) {
                return details(u"single part showed a multiple-part status"_qs);
            }
            if (fixtureMode == u"different"_qs || fixtureMode == u"bloblow"_qs) {
                if (requests.size() != 2)
                    return details(u"the two blobs should have separate recognition results"_qs);
            }
            return { };
        }
        if (single) {
            if (total() != 1 || lotCount() != 1 || !requests.isEmpty())
                return details(u"a single part must add one without extra recognition"_qs);
            auto *singleTitle = fb->m_choices
                    ? fb->m_choices->findChild<QLabel *>(u"WebcamChoiceScore"_qs) : nullptr;
            if (!singleTitle || !fb->m_addedPopup
                    || singleTitle->text() != u"Added · "_qs + ScanScores::percent(0.96))
                return details(u"single-part popup is missing or wrong"_qs);
            if (fb->m_choices->findChild<QLabel *>(u"WebcamBoxScanNote"_qs))
                return details(u"single part showed a multi-part note"_qs);

            // Picking from the choice popup keeps its previous behavior: add one and close the picker.
            SingleScan pickScan;
            const uint initial = ++nextId;
            usedIds.append(initial);
            pickScan.photo = image;
            pickScan.boxPhoto = image;
            pickScan.target = View::ScanTarget(m_view);
            pickScan.point = true;
            pickScan.webcam = true;
            m_singleWebcamScans.insert(initial, pickScan);
            onDetailedScanFinished(initial, resultFor(first, red, 0.50));
            if (!fb->m_choices || fb->m_addedPopup)
                return details(u"uncertain single part did not show the choice popup"_qs);
            fb->pick(0);
            if (total() != 2 || fb->m_choices)
                return details(u"choosing a part did not add one and close the choice popup"_qs);
            return { };
        }
        if (different || low || timeout) {
            const QString expected = different ? u"the parts or colors differ"_qs
                                               : (timeout ? u"recognition timed out"_qs : u"not all parts reached 65% confidence"_qs);
            if (total() != 1 || lotCount() != 1)
                return details(u"uncertain or different parts must add only one"_qs);
            if (requests.size() != 2)
                return details(u"different-looking parts should be recognized separately"_qs);
            auto *note = fb->m_choices ? fb->m_choices->findChild<QLabel *>(u"WebcamBoxScanNote"_qs) : nullptr;
            if (!note || !note->isVisible() || !note->text().contains(expected))
                return details(u"popup is missing the multi-part note"_qs);
            if (!status().contains(expected) || !popupText().contains(u"Not sure"_qs))
                return details(u"status or uncertainty is missing"_qs);
            if (different)
                saveShot(u"scan-popup-different-parts.png"_qs);

            // A low-confidence whole box should still show the normal choice popup.
            if (different) {
                const uint initial = ++nextId;
                usedIds.append(initial);
                SingleScan scan;
                scan.photo = image;
                scan.boxPhoto = image;
                scan.target = View::ScanTarget(m_view);
                scan.point = true;
                scan.webcam = true;
                m_singleWebcamScans.insert(initial, scan);
                requests.clear();
                onDetailedScanFinished(initial, resultFor(first, red, 0.50));
                for (int i = 0; i < requests.size(); ++i)
                    onDetailedScanFinished(requests.at(i), resultFor(i == 0 ? first : second, red, 0.95));
                auto *choiceNote = fb->m_choices
                        ? fb->m_choices->findChild<QLabel *>(u"WebcamBoxScanNote"_qs) : nullptr;
                if (total() != 1 || !fb->m_choices || fb->m_addedPopup
                        || !choiceNote || !choiceNote->text().contains(expected))
                    return details(u"uncertain whole box did not show the choice popup with a note"_qs);
            }
            return { };
        }

        if (total() != 2 || lotCount() != 1)
            return details(u"two identical parts must add quantity 2 on one lot"_qs);
        if (!requests.isEmpty())
            return details(u"closely matching parts made an extra recognition request"_qs);
        auto *title = fb->m_choices ? fb->m_choices->findChild<QLabel *>(u"WebcamChoiceScore"_qs) : nullptr;
        if (!title || !title->text().contains(u"×2"_qs) || !status().contains(u"×2"_qs))
            return details(u"popup or status does not show ×2"_qs);
        if (auto *drawer = m_view->findChild<QLabel *>(u"AddedDrawerStatus"_qs);
                drawer && !drawer->isHidden() && !drawer->text().contains(u"×2"_qs))
            return details(u"drawer status does not show ×2: "_qs + drawer->text());

        if (kind == u"identical"_qs) {
            saveShot(u"scan-popup-multi-add.png"_qs);
            run();
            if (total() != 4 || lotCount() != 1)
                return details(u"a second identical box must merge into the same lot"_qs);
            return { };
        }
        if (kind == u"undo"_qs) {
            fb->undo(QPointF(0.5, 0.5));
            if (total() != 0 || lotCount() != 0)
                return details(u"one undo must remove the whole new multi-part lot"_qs);

            QImage singleImage(320, 240, QImage::Format_RGB32);
            singleImage.fill(QColor(25, 25, 25));
            {
                QPainter painter(&singleImage);
                painter.fillRect(QRect(30, 90, 100, 50), red->color());
            }
            m_quickAddBar->applyScannedCandidates({ { first, red, 0.96 } }, singleImage,
                                                  View::ScanTarget(m_view), QJsonObject(), true);
            if (total() != 1)
                return details(u"could not create the existing lot for the merge undo check"_qs);
            run();
            if (total() != 3 || lotCount() != 1)
                return details(u"multi-part scan did not merge with the existing lot"_qs);
            fb->undo(QPointF(0.5, 0.5));
            if (total() != 1 || lotCount() != 1)
                return details(u"one undo must remove the whole merged multi-part add"_qs);
            fb->undo(QPointF(0.5, 0.5));
            return { };
        }
        return u"unknown box scan test"_qs;
    } else if (action == u"catalogNames"_qs) {
        auto *fb = webcamFeedback(this);
        const auto *first = BrickLink::core()->item('P', "3001");
        const auto *second = BrickLink::core()->item('P', "3002");
        const auto *third = BrickLink::core()->item('P', "3003");
        const auto *red = BrickLink::core()->color(5);
        if (!fb || !first || !second || !third || !red || !m_view || !m_view->model())
            return u"catalog name test setup missing"_qs;

        const QPalette original = QApplication::palette();
        const QStringList keys { u"Scanner/PopupScale"_qs, u"Scanner/PopupLabels"_qs,
                                 u"Scanner/ScanPopupDurationMs"_qs };
        QVector<QVariant> saved;
        for (const auto &key : keys)
            saved.append(Config::inst()->value(key));
        DocumentModel *model = m_view->model();
        BrickLink::LotList created;
        auto cleanup = qScopeGuard([&]() {
            fb->dismissChoices();
            QApplication::setPalette(original);
            applyTheme();
            for (int i = 0; i < keys.size(); ++i) {
                if (saved.at(i).isValid()) Config::inst()->setValue(keys.at(i), saved.at(i));
                else Config::inst()->remove(keys.at(i));
            }
            BrickLink::LotList remaining;
            for (auto *lot : std::as_const(created))
                if (model->lots().contains(lot))
                    remaining.append(lot);
            if (!remaining.isEmpty())
                model->removeLots(remaining);
        });
        Config::inst()->setValue(u"Scanner/PopupScale"_qs, 1.0);
        Config::inst()->setValue(u"Scanner/PopupLabels"_qs, true);
        Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 3000);

        auto theme = [this, original](bool dark) {
            QPalette pal = original;
            const QColor window(dark ? u"#1b1f24"_qs : u"#ffffff"_qs);
            const QColor ink(dark ? u"#e6edf3"_qs : u"#111827"_qs);
            for (auto role : { QPalette::Window, QPalette::Base, QPalette::Button })
                pal.setColor(role, window);
            for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
                pal.setColor(role, ink);
            QApplication::setPalette(pal);
            applyTheme();
            QCoreApplication::processEvents();
        };
        auto check = [](QWidget *root, QLabel *label, const BrickLink::Item *item, const QString &where) -> QString {
            if (!root || !label || !label->isVisible())
                return where + u": catalog name label is missing"_qs;
            const QString expected = item->name();
            if (expected.isEmpty())
                return where + u": catalog item has no name"_qs;
            if (label->property("fullCatalogName").toString() != expected
                    || label->accessibleName() != expected || label->toolTip().isEmpty()
                    || !QTextDocumentFragment::fromHtml(label->toolTip()).toPlainText().contains(
                           expected.section(QLatin1Char(' '), 0, 0)))
                return where + u": wrong catalog name or tooltip; expected "_qs + expected;
            if (label->toolTip() != expected && !Qt::mightBeRichText(label->toolTip()))
                return where + u": tooltip does not contain the full catalog name"_qs;
            const QPoint labelPos = label->isWindow() ? root->mapFromGlobal(label->mapToGlobal(QPoint(0, 0)))
                                                      : label->mapTo(root, QPoint(0, 0));
            if (!root->rect().contains(QRect(labelPos, label->size())))
                return where + u": catalog name is outside its parent area"_qs;
            QWidget *renderParent = (label->parentWidget() && !label->isWindow()) ? label->parentWidget() : label;
            const QImage img = renderParent == label ? label->grab().toImage()
                    : renderParent->grab(label->geometry()).toImage().scaled(
                          label->size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
            if (label->height() < 18 || label->height() > 22)
                return where + u": catalog name is not a compact strip (height "_qs
                        + QString::number(label->height()) + u")"_qs;
            if (img.isNull())
                return where + u": could not render catalog name"_qs;
            const QColor background = img.pixelColor(img.width() / 2, 2);
            auto luminance = [](const QColor &c) {
                auto channel = [](double v) {
                    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
                };
                return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
            };
            double best = 1.0;
            for (int y = 2; y < img.height() - 2; ++y) {
                for (int x = 2; x < img.width() - 2; ++x) {
                    const double a = luminance(background);
                    const double b = luminance(img.pixelColor(x, y));
                    best = std::max(best, (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05));
                }
            }
            if (best < 4.5)
                return where + u": catalog name contrast is too low ("_qs + QString::number(best) + u")"_qs;
            return {};
        };

        QVector<QImage> shots;
        auto capture = [fb, &shots]() {
            QWidget *popup = fb->m_choices;
            if (!popup || !fb->m_choiceCatalogName)
                return;
            QWidget *host = popup->parentWidget();
            const QRect area = fb->choiceLocalGeometry().united(QRect(host->mapFromGlobal(fb->m_choiceCatalogName->geometry().topLeft()), fb->m_choiceCatalogName->size()))
                    .adjusted(-8, -8, 8, 8).intersected(host->rect());
            shots.append(fb->grabChoiceScreenshot(area).toImage());
        };
        auto bottom = [fb]() -> QLabel * {
            return fb->m_choiceCatalogName.data();
        };
        auto checkBottom = [&](const BrickLink::Item *item) -> QString {
            QLabel *label = bottom();
            if (!fb->m_choices || !label)
                return u"scan popup or its catalog name is missing"_qs;
            const QRect popup = fb->m_choices->geometry();
            if (label->geometry().top() != popup.bottom() + 1 || label->x() != popup.x())
                return u"catalog name is not directly under the scan popup"_qs;
            return check(fb->m_choices->parentWidget(), label, item, u"scan popup"_qs);
        };

        // Several candidates: every candidate shows its own catalog name.
        const QVector<QuickAddBar::ScanCandidate> choices {
            { first, red, 0.70 }, { second, red, 0.65 }, { third, red, 0.60 }
        };
        for (bool dark : { false, true }) {
            theme(dark);
            fb->showChoices(choices, QPointF(0.5, 0.5), [](int) {});
            QCoreApplication::processEvents();
            if (!fb->m_choices || fb->m_choiceImages.size() != 3)
                return u"candidate popup did not show three candidates"_qs;
            QString error = checkBottom(first);
            if (!error.isEmpty())
                return error;
            for (int i = 0; i < 3; ++i) {
                QWidget *card = fb->m_choiceImages.at(i).button;
                auto *label = card ? card->findChild<QLabel *>(u"WebcamCandidateCatalogName"_qs) : nullptr;
                error = check(card, label, choices.at(i).item, u"candidate"_qs);
                if (!error.isEmpty())
                    return error;
                if (label->geometry().top() < fb->m_choiceImages.at(i).label->geometry().bottom())
                    return u"candidate catalog name is not below its thumbnail"_qs;
            }
            if (!dark)
                capture();
            fb->dismissChoices();
        }
        theme(false);

        // Long names keep a fixed size and retain the full name in the tooltip.
        const BrickLink::Item *longest = first;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'P' && it.name().size() > longest->name().size()
                    && it.name().size() < 120)
                longest = &it;
        }
        if (longest == first)
            return u"no long catalog name found"_qs;

        auto *lot = new BrickLink::Lot(first, red);
        lot->setQuantity(1);
        lot->setRemarks(u"A"_qs);
        fb->captureBefore(model);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        created.append(lot);
        const QVector<WebcamFeedback::SavedAutoCandidate> candidates {
            { SavedItem(first), 0.86 }, { SavedItem(second), 0.60 }, { SavedItem(longest), 0.50 }
        };
        fb->recordConfident(model, m_view, lot, QPointF(0.5, 0.5), QImage(), red, 0, candidates, QRectF());
        QCoreApplication::processEvents();
        if (!fb->m_choices || !fb->m_addedPopup)
            return u"added scan popup did not appear"_qs;
        QString error = checkBottom(first);
        if (!error.isEmpty())
            return error;
        const auto alts = fb->m_choices->findChildren<QToolButton *>(u"WebcamAddedAlternative"_qs);
        if (alts.size() != 2)
            return u"added scan popup did not show two alternatives"_qs;
        const QVector<const BrickLink::Item *> expectedAlts { second, longest };
        for (int i = 0; i < alts.size(); ++i) {
            auto *label = alts.at(i)->findChild<QLabel *>(u"WebcamAlternativeCatalogName"_qs);
            error = check(alts.at(i), label, expectedAlts.at(i), u"alternative"_qs);
            if (!error.isEmpty())
                return error;
            if (!alts.at(i)->toolTip().contains(expectedAlts.at(i)->name())
                    && !Qt::mightBeRichText(alts.at(i)->toolTip()))
                return u"alternative tooltip does not contain the full catalog name"_qs;
        }
        capture();

        const QRect popupGeometry = fb->m_choices->geometry();
        const QRect labelGeometry = bottom()->geometry();
        for (int i = 0; i < 3; ++i) {
            fb->tickAddedPopup(100);
            QCoreApplication::processEvents();
            if (!fb->m_choices || !bottom())
                return u"scan popup closed during the countdown check"_qs;
            if (fb->m_choices->geometry() != popupGeometry || bottom()->geometry() != labelGeometry)
                return u"scan popup or catalog name moved or resized during the countdown"_qs;
        }

        // The label follows the popup when it moves.
        fb->m_choices->move(std::max(0, popupGeometry.x() - 10), std::max(0, popupGeometry.y() - 10));
        QCoreApplication::processEvents();
        error = checkBottom(first);
        if (!error.isEmpty())
            return error;

        // Choosing an alternative updates the name under the popup.
        alts.first()->click();
        QCoreApplication::processEvents();
        error = checkBottom(second);
        if (!error.isEmpty())
            return error;

        theme(true);
        QCoreApplication::processEvents();
        error = checkBottom(second);
        if (!error.isEmpty())
            return error;
        capture();

        QPointer<QLabel> oldLabel = bottom();
        fb->dismissChoices();
        if (fb->m_choiceCatalogName || (oldLabel && oldLabel->isVisible()))
            return u"catalog name remained after the scan popup closed"_qs;

        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        if (!out.isEmpty() && !shots.isEmpty()) {
            int width = 0, height = 0;
            for (const auto &shot : std::as_const(shots)) {
                width += shot.width();
                height = std::max(height, shot.height());
            }
            // Stack the screenshots vertically so each remains readable.
            width = 0;
            height = 0;
            for (const auto &shot : std::as_const(shots)) {
                width = std::max(width, shot.width());
                height += shot.height();
            }
            QImage combined(width, height, QImage::Format_ARGB32);
            combined.fill(QColor(128, 128, 128));
            {
                QPainter painter(&combined);
                int y = 0;
                for (const auto &shot : std::as_const(shots)) {
                    painter.drawImage(0, y, shot);
                    y += shot.height();
                }
            }
            if (!combined.save(out + u"/scan-popup-catalog-names.png"_qs))
                return u"could not save catalog name screenshot"_qs;
        }
        return {};
    } else if (action == u"popup"_qs) {
        const auto *item = BrickLink::core()->item('P', "3001");
        const auto *red = BrickLink::core()->color(5);
        if (!item || !red)
            return u"catalog item missing"_qs;
        if (auto *fb = webcamFeedback(this))
            fb->dismissChoices();
        p->clearFeedback();
        p->showFeedback(QPointF(0.5, 0.5), u"3001"_qs, u"Red"_qs, item, red);
        p->setColorChoices({ WebcamPreviewWidget::FeedbackColorChoice { SavedColor(red), u"Red"_qs, QColor(Qt::red), true } });
        p->startConfirmation();

        struct { QRectF box; QRectF picture; } before { p->feedbackLayout().box, p->feedbackPictureRect(p->feedbackLayout()) };
        QPointF at = before.picture.center();
        if (!p->feedbackPictureHit(at))
            return u"confirmation picture is not clickable"_qs;
        auto click = [p](QWidget *w, const QPointF &pos) {
            QMouseEvent press(QEvent::MouseButtonPress, pos, w->mapToGlobal(pos),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, pos, w->mapToGlobal(pos),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(w, &press);
            QCoreApplication::sendEvent(w, &release);
            QCoreApplication::processEvents();
        };
        click(p, at);
        QPointer<QWidget> overlay = PictureWidget::inline3D(p);
        if (!overlay)
            return u"clicking confirmation picture did not show inline 3D"_qs;
        if (overlay->property("colorId").toInt() != 5 || overlay->property("partId").toString() != u"3001"_qs)
            return u"inline 3D has the wrong part or color"_qs;
        if (p->feedbackLayout().box != before.box)
            return u"confirmation popup moved or resized when opening 3D"_qs;
        const int remaining = p->m_confirmRemaining;
        p->tickConfirmation(60000);
        if (!p->confirmationShown() || p->m_confirmRemaining != remaining)
            return u"confirmation countdown did not pause in 3D"_qs;
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        
        if (!out.isEmpty())
            p->grab().save(out + u"/popup-inline-3d.png"_qs);

        // Dragging rotates and must not switch back to 2D.
        const QPointF c = overlay->rect().center();
        QMouseEvent press(QEvent::MouseButtonPress, c, overlay->mapToGlobal(c), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent move(QEvent::MouseMove, c + QPointF(15, 0), overlay->mapToGlobal(c + QPointF(15, 0)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, c + QPointF(15, 0), overlay->mapToGlobal(c + QPointF(15, 0)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(overlay, &press);
        QCoreApplication::sendEvent(overlay, &move);
        QCoreApplication::sendEvent(overlay, &release);
        QCoreApplication::processEvents();
        if (!PictureWidget::inline3D(p))
            return u"dragging the 3D model switched back to 2D"_qs;

        click(overlay, overlay->rect().center());
        if (PictureWidget::inline3D(p))
            return u"clicking inline 3D did not return to 2D"_qs;
        if (p->feedbackLayout().box != before.box)
            return u"confirmation popup moved or resized when returning to 2D"_qs;
        p->tickConfirmation(60000);
        if (p->confirmationShown())
            return u"confirmation countdown did not resume in 2D"_qs;

        // The separate choice popup uses a corner button and keeps its cards selectable.
        auto *fb = webcamFeedback(this);
        if (!fb)
            return u"scanner feedback missing"_qs;
        int picked = -1;
        fb->showChoices({ QuickAddBar::ScanCandidate { item, red, 0.8 } }, QPointF(0.5, 0.5),
                        [&picked](int i) { picked = i; });
        QCoreApplication::processEvents();
        QWidget *choices = p->window()->findChild<QWidget *>(u"WebcamCandidateChoices"_qs);
        if (!choices || !choices->isVisible())
            return u"choice popup missing"_qs;
        const QRect choiceGeometry = choices->geometry();
        auto *three = choices->findChild<QToolButton *>(u"WebcamChoice3D"_qs);
        if (!three)
            return u"choice popup 3D button missing"_qs;
        three->click();
        QCoreApplication::processEvents();
        if (!PictureWidget::hasInline3D(choices) || picked != -1)
            return u"choice popup 3D button failed or selected the part"_qs;
        if (choices->geometry() != choiceGeometry)
            return u"choice popup moved or resized"_qs;
        three->click();
        QCoreApplication::processEvents();
        if (PictureWidget::hasInline3D(choices))
            return u"choice popup did not return to 2D"_qs;
        fb->dismissChoices();
        p->clearFeedback();
    } else if (action == u"roundb"_qs) {
        auto *fb = webcamFeedback(this);
        const auto *item = BrickLink::core()->item('P', "3001");
        const auto *red = BrickLink::core()->color(5);
        if (!fb || !item || !red || !m_quickAddBar || !m_view)
            return u"scanner test setup missing"_qs;
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        auto wait = [](int ms) {
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < ms) {
                QCoreApplication::processEvents();
                QThread::msleep(5);
            }
        };
        auto click = [](QWidget *w, const QPointF &pos) {
            for (QWidget *top : QApplication::topLevelWidgets()) {
                if (top->inherits("AnnouncementsDialog"))
                    top->close();
            }
            QMouseEvent press(QEvent::MouseButtonPress, pos, w->mapToGlobal(pos),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, pos, w->mapToGlobal(pos),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(w, &press);
            QCoreApplication::sendEvent(w, &release);
            QCoreApplication::processEvents();
        };
        auto wheel = [](QWidget *w, const QPointF &pos, int delta) {
            for (QWidget *top : QApplication::topLevelWidgets()) {
                if (top->inherits("AnnouncementsDialog"))
                    top->close();
            }
            QWheelEvent e(pos, w->mapToGlobal(pos), QPoint(), QPoint(0, delta),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(w, &e);
            QCoreApplication::processEvents();
        };
        const QString thresholdKey = u"Scanner/AutoAddThresholdPercent"_qs;
        const QVariant oldThreshold = Config::inst()->value(thresholdKey);
        const QVariant oldDuration = Config::inst()->value(u"Scanner/ScanPopupDurationMs"_qs);
        const bool oldAuto = m_quickAddBar->isAutoAddOnScan();
        const QVariant oldFly = Config::inst()->value(u"Scanner/FlyUpAnimation"_qs);
        auto cleanup = qScopeGuard([&]() {
            fb->dismissChoices();
            p->clearFeedback();
            if (oldThreshold.isValid()) Config::inst()->setValue(thresholdKey, oldThreshold);
            else Config::inst()->remove(thresholdKey);
            ScanScores::syncControls();
            if (oldDuration.isValid()) Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, oldDuration);
            else Config::inst()->remove(u"Scanner/ScanPopupDurationMs"_qs);
            m_quickAddBar->setAutoAddOnScan(oldAuto);
            if (oldFly.isValid()) Config::inst()->setValue(u"Scanner/FlyUpAnimation"_qs, oldFly);
            else Config::inst()->remove(u"Scanner/FlyUpAnimation"_qs);
        });

        for (int i = 0; i < 100 && !PictureWidget::has3DModel(item); ++i)
            wait(20);
        if (!PictureWidget::has3DModel(item))
            return u"3001 model was not found"_qs;
        const BrickLink::Item *missing = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'B') {
                missing = &it;
                break;
            }
        }
        if (!missing)
            return u"no item without a model"_qs;
        PictureWidget::has3DModel(missing);
        wait(100);
        if (PictureWidget::has3DModel(missing))
            return u"unexpected model for the missing-model item"_qs;

        fb->dismissChoices();
        p->clearFeedback();
        fb->showChoices({ QuickAddBar::ScanCandidate { item, red, 0.86 },
                          QuickAddBar::ScanCandidate { missing, missing->defaultColor(), 0.62 } },
                        QPointF(0.5, 0.5), [](int) {}, false, QImage());
        wait(80);
        QWidget *choices = p->window()->findChild<QWidget *>(u"WebcamCandidateChoices"_qs);
        if (!choices || !choices->isVisible())
            return u"pick popup missing"_qs;
        auto *swatches = choices->findChild<QWidget *>(u"WebcamChoiceColors"_qs);
        if (!swatches || !swatches->isVisible())
            return u"pick popup color swatches are not visible"_qs;
        int swatchCount = 0;
        for (auto *b : swatches->findChildren<QToolButton *>())
            if (b->isVisible() && b->objectName().startsWith(u"WebcamChoiceColor_"_qs))
                ++swatchCount;
        if (swatchCount < 2)
            return u"pick popup has too few color swatches"_qs;
        if (fb->m_choiceImages.size() != 2)
            return u"pick popup cards missing"_qs;
        QToolButton *card = fb->m_choiceImages.at(0).button;
        QToolButton *otherCard = fb->m_choiceImages.at(1).button;
        auto *three = card->findChild<QToolButton *>(u"WebcamChoice3D"_qs);
        auto *otherThree = otherCard->findChild<QToolButton *>(u"WebcamChoice3D"_qs);
        if (!three || !three->isVisible() || !otherThree || otherThree->isVisible())
            return u"pick popup 3D buttons do not match model availability"_qs;
        auto *title = choices->findChild<QLabel *>(u"WebcamChoiceScore"_qs);
        if (!title || !title->isVisible() || !title->text().contains(u"86%"_qs))
            return u"pick popup score missing"_qs;
        if (!out.isEmpty())
            choices->grab().save(out + u"/roundb-pick-colors.png"_qs);

        wheel(card, QPointF(card->rect().center()), -120);
        wait(30);
        const auto *changed = fb->m_choiceImages.at(0).color.resolve();
        if (!changed || changed == red)
            return QString(u"scrolling over the pick picture did not change its color (ready %1, known %2, card enabled %3, visible %4, modal %5)"_qs)
                .arg(!fb->m_ready || fb->m_ready())
                .arg(WebcamFeedback::knownColorsOf(item).size())
                .arg(card->isEnabled())
                .arg(card->isVisible())
                .arg(QApplication::activeModalWidget() ? QString::fromLatin1(QApplication::activeModalWidget()->metaObject()->className()) : QString());
        three->click();
        wait(50);
        auto *live = PictureWidget::inline3D(card);
        if (!live || live->property("colorId").toUInt() != changed->id())
            return u"pick popup 3D did not use the changed color"_qs;
        wheel(live, QPointF(live->rect().center()), -120);
        wait(30);
        const auto *third = fb->m_choiceImages.at(0).color.resolve();
        if (!third || third == changed || PictureWidget::inline3D(card)->property("colorId").toUInt() != third->id())
            return u"scrolling over the pick 3D view did not recolor it"_qs;
        three->click();

        QWidget *firstSwatch = nullptr;
        for (auto *b : swatches->findChildren<QToolButton *>())
            if (b->isVisible() && b->objectName().startsWith(u"WebcamChoiceColor_"_qs))
                firstSwatch = b;
        if (firstSwatch)
            wheel(firstSwatch, QPointF(firstSwatch->rect().center()), -120);
        if (fb->m_choiceImages.at(0).color.resolve() != third)
            return u"scrolling the swatch list changed the selected color"_qs;
        fb->dismissChoices();

        // One unified popup for automatic and selected scans.
        Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 3000);
        auto scanPopupCount = [p]() {
            int n = p->feedbackShown() ? 1 : 0;
            for (auto *w : QApplication::allWidgets()) {
                if (w->isVisible() && (w->objectName() == u"WebcamCandidateChoices"_qs
                                       || w->objectName() == u"ScanConfidencePick"_qs))
                    ++n;
            }
            return n;
        };
        auto visibleChoices = [p, fb]() -> QWidget * {
            for (auto *w : p->window()->findChildren<QWidget *>(u"WebcamCandidateChoices"_qs))
                if (w->isVisible())
                    return w;
            if (fb->m_choices && fb->m_choices->isVisible())
                return fb->m_choices;
            return nullptr;
        };
        {
            DocumentModel *popupModel = m_view->model();
            auto *popupLot = new BrickLink::Lot(item, red);
            popupLot->setQuantity(1);
            fb->captureBefore(popupModel);
            popupModel->addLots({ popupLot }, DocumentModel::AddLotMode::AddAsNew);
            const QVector<WebcamFeedback::SavedAutoCandidate> candidates {
                { SavedItem(item), 0.86 }
            };
            fb->recordConfident(popupModel, m_view, popupLot, QPointF(0.5, 0.5), QImage(), red, 0,
                                candidates, QRectF());
            wait(80);
            QPointer<QWidget> popup = visibleChoices();
            if (!popup || scanPopupCount() != 1)
                return QString(u"auto-add did not show exactly one scan popup (count %1)"_qs).arg(scanPopupCount());
            QWidget *count = popup->findChild<QWidget *>(u"WebcamAutoCountdown"_qs);
            if (!count || !count->isVisible() || count->width() < 20)
                return u"auto-add countdown is not visible"_qs;
            auto *popupSwatches = popup->findChild<QWidget *>(u"WebcamChoiceColors"_qs);
            if (!popupSwatches || !popupSwatches->isVisible())
                return u"auto-add popup color swatches are not visible"_qs;
            if (fb->m_choiceImages.isEmpty() || !fb->m_choiceImages.at(0).button)
                return u"auto-add popup picture is missing"_qs;
            QToolButton *autoCard = fb->m_choiceImages.at(0).button;
            auto *auto3d = autoCard->findChild<QToolButton *>(u"WebcamChoice3D"_qs);
            if (!auto3d || !auto3d->isVisible())
                return u"Auto popup 3D button missing for a part with a model"_qs;
            auto *autoTitle = popup->findChild<QLabel *>(u"WebcamChoiceScore"_qs);
            if (!autoTitle || !autoTitle->text().contains(u"86%"_qs))
                return u"Auto popup score missing"_qs;
            if (!out.isEmpty())
                popup->grab().save(out + u"/roundb-auto-countdown.png"_qs);

            click(autoCard, QPointF(autoCard->rect().center()));
            wait(30);
            if (!popup || !popup->isVisible() || scanPopupCount() != 1)
                return u"clicking the auto-add picture opened another popup or closed it"_qs;
            click(count, QPointF(count->rect().center()));
            if (ScannerPopupPrefs::confirmDuration() != 0)
                return u"clicking the countdown did not cycle from 3 seconds to Stay and save it"_qs;
            // Click again to select 1 second, so the following check still covers a timed countdown.
            click(count, QPointF(count->rect().center()));
            if (ScannerPopupPrefs::confirmDuration() != 1000)
                return u"clicking the countdown did not cycle from Stay to 1 second and save it"_qs;
            auto3d->click();
            wait(50);
            if (!PictureWidget::hasInline3D(popup))
                return u"Auto popup did not open 3D"_qs;
            const int remaining = fb->m_autoRemaining;
            fb->tickAddedPopup(5000);
            if (fb->m_autoRemaining != remaining || !popup || !popup->isVisible())
                return u"countdown did not pause in 3D"_qs;
            auto3d->click();
            PictureWidget::closeInline3D(autoCard);

            fb->dismissChoices();
            if (scanPopupCount() != 0)
                return u"scan popup remained after closing it"_qs;

            int pickChoice = -1;
            fb->showChoices({ QuickAddBar::ScanCandidate { missing, missing->defaultColor(), 0.62 },
                              QuickAddBar::ScanCandidate { item, red, 0.60 } },
                            QPointF(0.5, 0.5), [&pickChoice](int i) { pickChoice = i; }, false, QImage());
            wait(80);
            QWidget *pickPopup = visibleChoices();
            if (!pickPopup || scanPopupCount() != 1)
                return u"pick scan did not show exactly one popup"_qs;
            if (fb->m_choiceImages.isEmpty())
                return u"second pick popup cards missing"_qs;
            auto *missing3d = fb->m_choiceImages.at(0).button->findChild<QToolButton *>(u"WebcamChoice3D"_qs);
            if (missing3d && missing3d->isVisible())
                return u"pick popup shows 3D for an item without a model"_qs;
            Q_UNUSED(pickChoice);
            fb->dismissChoices();

            fb->record(popupModel, m_view, popupLot, QPointF(0.5, 0.5), true);
            wait(80);
            if (!visibleChoices() || scanPopupCount() != 1)
                return u"selected scan did not show exactly one popup"_qs;
            fb->dismissChoices();
            p->clearFeedback();
            if (popupModel->lots().contains(popupLot))
                popupModel->removeLot(popupLot);
            wait(30);
        }

        // Threshold control.
        QWidget *header = m_scannerControlsPanel;
        auto *slider = header ? header->findChild<QSlider *>(u"ScannerTopAutoThresholdSlider"_qs) : nullptr;
        auto *label = header ? header->findChild<QLabel *>(u"ScannerTopAutoThresholdLabel"_qs) : nullptr;
        if (!slider || !label || !slider->isVisible() || !label->isVisible())
            return u"auto-add threshold slider is not visible on the scanner top bar"_qs;
        Config::inst()->remove(thresholdKey);
        ScanScores::syncControls();
        if (label->text() != u"Auto 80%"_qs || slider->minimum() * 5 != 60
                || slider->maximum() * 5 != 95 || slider->value() * 5 != 80)
            return u"auto-add threshold default or range is wrong"_qs;
        if (slider->toolTip() != u"Matches at or above this add automatically"_qs)
            return u"auto-add threshold tooltip is wrong"_qs;
        const QRect headerBefore = header->geometry();
        const QSize controlBefore = slider->parentWidget()->size();
        slider->setValue(17);
        wait(30);
        if (label->text() != u"Auto 85%"_qs || Config::inst()->value(thresholdKey).toInt() != 85
                || std::abs(QuickAddBar::AutoAddMinimumScore() - 0.85) > 0.0001)
            return u"changing the auto-add threshold did not save it"_qs;
        if (header->geometry() != headerBefore || slider->parentWidget()->size() != controlBefore)
            return u"changing the auto-add threshold changed the top bar layout"_qs;
        if (!out.isEmpty())
            header->grab().save(out + u"/roundb-threshold-topbar.png"_qs);

        DocumentModel *model = m_view->model();
        auto quantity = [model, item]() {
            int total = 0;
            for (auto *lot : model->lots())
                if (lot->item() == item)
                    total += lot->quantity();
            return total;
        };
        m_quickAddBar->setAutoAddOnScan(true);
        Config::inst()->setValue(u"Scanner/FlyUpAnimation"_qs, true);
        QImage photo(80, 60, QImage::Format_RGB32);
        photo.fill(Qt::red);

        auto closePicks = [this]() {
            for (auto *d : m_quickAddBar->findChildren<QDialog *>(u"ScanConfidencePick"_qs))
                if (!d->property("scanChoiceDone").toBool())
                    d->reject();
        };

        int before = quantity();
        m_quickAddBar->applyScannedCandidates({ { item, red, 0.82 } }, photo, View::ScanTarget(m_view),
                                             QJsonObject { { u"phoneScanId"_qs, 1 } });
        wait(50);
        QDialog *pickDialog = nullptr;
        for (auto *d : m_quickAddBar->findChildren<QDialog *>(u"ScanConfidencePick"_qs))
            if (d->isVisible() && !d->property("scanChoiceDone").toBool())
                pickDialog = d;
        if (pickDialog || quantity() != before + 1)
            return u"phone match below the threshold did not add directly without a dialog"_qs;
        for (auto *w : QApplication::topLevelWidgets()) {
            if (w->isVisible() && qobject_cast<QDialog *>(w) && !w->inherits("AnnouncementsDialog"))
                return u"phone scan opened a desktop dialog: "_qs + w->windowTitle();
        }
        BrickLink::Lot *phoneLot = m_view->lastPhoneScanLot();
        if (!phoneLot || !ScanScores::needsCheck(model, phoneLot))
            return u"phone match below the threshold was not flagged for checking"_qs;
        closePicks();
        wait(30);

        slider->setValue(16); // 80%
        before = quantity();
        m_quickAddBar->applyScannedCandidates({ { item, red, 0.80 } }, photo, View::ScanTarget(m_view),
                                             QJsonObject { { u"phoneScanId"_qs, 2 } });
        QElapsedTimer flightTime;
        flightTime.start();
        auto *overlay = dynamic_cast<ScanFlyUp::Overlay *>(
            this->window()->findChild<QWidget *>(u"ScanFlyUpOverlay"_qs, Qt::FindDirectChildrenOnly));
        const bool animate = ScanFlyUp::enabled() && m_view->isCockpitMode();
        const QRect tableBefore = m_view->tableView()->geometry();
        if (animate) {
            if (!overlay || !overlay->isVisible() || overlay->count() == 0)
                return u"adding a phone scan did not start the fly-up animation"_qs;
            if (!overlay->isWindow() || !overlay->testAttribute(Qt::WA_TransparentForMouseEvents)
                    || !overlay->testAttribute(Qt::WA_ShowWithoutActivating)
                    || !overlay->windowFlags().testFlag(Qt::WindowTransparentForInput)
                    || overlay->focusPolicy() != Qt::NoFocus)
                return u"fly-up overlay can take focus or block clicks"_qs;
        }
        for (int frame = 0; frame < 4; ++frame) {
            if (overlay && overlay->isVisible() && !out.isEmpty()) {
                QPixmap base = window()->grab();
                QPainter painter(&base);
                const QPoint offset = overlay->mapToGlobal(QPoint(0, 0)) - window()->mapToGlobal(QPoint(0, 0));
                painter.drawPixmap(offset, overlay->grab());
                painter.end();
                base.save(out + u"/roundb-flyup-%1.png"_qs.arg(frame));
            }
            if (frame == 1) {
                // A second quick add overlaps the first.
                m_quickAddBar->applyScannedCandidates({ { item, red, 0.88 } }, photo,
                                                     View::ScanTarget(m_view),
                                                     QJsonObject { { u"phoneScanId"_qs, 3 } });
                if (animate && overlay->count() < 2)
                    return u"quick successive adds did not overlap"_qs;
            }
            wait(120);
        }
        Q_UNUSED(flightTime);
        if (quantity() < before + 2)
            return u"matches at or above the threshold were not added"_qs;
        if (m_view->tableView()->geometry() != tableBefore)
            return u"fly-up animation changed the table layout"_qs;
        for (int i = 0; i < 50 && overlay && overlay->count() > 0; ++i)
            wait(20);
        if (overlay && overlay->isVisible())
            return u"fly-up overlay did not close"_qs;

        Config::inst()->setValue(u"Scanner/FlyUpAnimation"_qs, false);
        m_quickAddBar->applyScannedCandidates({ { item, red, 0.91 } }, photo, View::ScanTarget(m_view),
                                             QJsonObject { { u"phoneScanId"_qs, 4 } });
        if (overlay && overlay->count() != 0)
            return u"fly-up animation ran while turned off"_qs;

        QFile log(ScanScores::logPath());
        if (!log.open(QIODevice::ReadOnly))
            return u"local scan score log missing"_qs;
        const QByteArray logged = log.readAll();
        if (!logged.contains("top_score") || !logged.contains("\"82\"") || !logged.contains("\"80\"")
                || !logged.contains("\"auto_added\"") || !logged.contains("\"added_check_it\""))
            return u"local scan score log is incomplete: "_qs + QString::fromUtf8(logged.right(1500));
        closePicks();
    }
    return { };
}


bool CockpitInspectorWidget::testWebcamTeardown()
{
    // On quit the docks (and with them the camera panel) are deleted before the inspector.
    // The camera then still reports that it stopped, which used to crash.
    const QPointer<CockpitInspectorWidget> previous = s_scannerInspector;
    auto *inspector = new CockpitInspectorWidget;
    inspector->m_camera = std::make_unique<QCamera>(QCameraDevice());
    QCamera *cam = inspector->m_camera.get();
    int late = 0;
    QObject::connect(cam, &QCamera::activeChanged, inspector, [inspector, &late](bool) {
        ++late;
        inspector->updateWebcamControls();
    });
    inspector->m_captureSession->setCamera(cam);
    bool stopped = false;
    QObject::connect(inspector->m_captureSession, &QMediaCaptureSession::cameraChanged, cam, [cam, &stopped]() {
        stopped = true;
        emit cam->activeChanged(false);
    });
    delete inspector->m_scannerPanel;
    delete inspector;
    s_scannerInspector = previous;
    return stopped && late == 0;
}

bool CockpitInspectorWidget::testScannerPopupDrag(QString *report)
{
    ScannerPopupPrefs::resetCustomPosition();
    struct Restore {
        bool labels = ScannerPopupPrefs::labels();
        ~Restore() {
            ScannerPopupPrefs::resetCustomPosition();
            ScannerPopupPrefs::setLabels(labels);
        }
    } restore;
    auto fail = [report](const QString &why) {
        if (report)
            *report = why;
        return false;
    };
    const auto *brick = BrickLink::core()->item('P', "3001");
    const auto *other = BrickLink::core()->item('P', "3002");
    if (!brick || !other)
        return fail(u"catalog parts missing"_qs);

    QWidget host;
    host.resize(900, 650);
    QWidget *frameOwner = &host;
    WebcamPreviewWidget p(frameOwner);
    p.setGeometry(0, 0, 900, 650);
    p.setFillMode(false, false);
    QImage frame(900, 650, QImage::Format_RGB32);
    frame.fill(Qt::gray);
    p.setLiveFrameForTesting(frame);
    QFrame card(&host);
    card.hide();
    QLabel status(&host);
    status.hide();
    WebcamFeedback fb(&host, &p, &status, &card);
    host.show();
    QCoreApplication::processEvents();

    int scans = 0;
    p.pointSnapRequested = [&](const QPointF &) { ++scans; return true; };
    auto send = [&](QWidget *w, QEvent::Type type, const QPointF &pos) {
        const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = type == QEvent::MouseButtonRelease ? Qt::MouseButtons(Qt::NoButton)
                                                                          : Qt::MouseButtons(Qt::LeftButton);
        QMouseEvent e(type, pos, w->mapToGlobal(pos), button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &e);
    };
    auto click = [&](QWidget *w, const QPointF &pos) {
        send(w, QEvent::MouseButtonPress, pos);
        send(w, QEvent::MouseButtonRelease, pos);
    };
    auto closeEnough = [](const QPointF &a, const QPointF &b, double tolerance = 1.6) {
        return std::abs(a.x() - b.x()) <= tolerance && std::abs(a.y() - b.y()) <= tolerance;
    };
    auto confirm = [&](const QPointF &point) {
        p.clearFeedback();
        p.showFeedback(point, u"3001"_qs, QString(), brick, nullptr);
        p.startConfirmation();
    };
    const QPointF middle(0.5, 0.5);
    confirm(middle);
    const QRectF initial = p.feedbackLayout().box;
    if (!p.feedbackLayout().resetPosition.isEmpty())
        return fail(u"reset is visible before any custom placement"_qs);

    const QPointF body = initial.topLeft() + QPointF(25, 45);
    click(&p, body);
    if (!p.confirmationShown() || ScannerPopupPrefs::hasCustomPosition() || scans)
        return fail(u"a simple click on the popup changed it or started a scan"_qs);

    QPointF start = p.feedbackLayout().moveGrip.center();
    const QPointF target = p.normalizedToWidget(middle) + QPointF(20, 20);
    QPointF delta = target - initial.topLeft();
    send(&p, QEvent::MouseButtonPress, start);
    send(&p, QEvent::MouseMove, start + delta);
    if (ScannerPopupPrefs::hasCustomPosition())
        return fail(u"popup position was saved before dropping"_qs);
    send(&p, QEvent::MouseButtonRelease, start + delta);
    if (!ScannerPopupPrefs::hasCustomPosition() || !closeEnough(p.feedbackLayout().box.topLeft(), target))
        return fail(u"dragging the confirmation grip did not move and save the popup"_qs);

    Config::inst()->sync();
    {
        QSettings disk(qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS"), QSettings::IniFormat);
        if (!disk.contains(u"Scanner/ScanPopupFixedX"_qs) || !disk.contains(u"Scanner/ScanPopupFixedY"_qs))
            return fail(u"popup position was not written to settings"_qs);
    }

    const QPointF next(0.3, 0.35);
    confirm(next);
    if (!closeEnough(p.feedbackLayout().box.topLeft(), target))
        return fail(u"the next confirmation did not use the saved position"_qs);

    const QPointF edge(0.98, 0.97);
    confirm(edge);
    const QRectF flipped = p.feedbackLayout().box;
    if (!QRectF(p.rect()).contains(flipped))
        return fail(u"popup went outside the preview closeEnough an edge"_qs);
    if (!closeEnough(flipped.topLeft(), target))
        return fail(u"popup moved when the next part was near an edge"_qs);

    confirm(middle);
    start = p.feedbackLayout().moveGrip.center();
    click(&p, start);
    send(&p, QEvent::MouseButtonDblClick, start);
    send(&p, QEvent::MouseButtonRelease, start);
    if (ScannerPopupPrefs::hasCustomPosition() || !closeEnough(p.feedbackLayout().box.topLeft(), initial.topLeft()))
        return fail(u"double-clicking the confirmation grip did not restore automatic placement"_qs);

    start = p.feedbackLayout().box.topLeft() + QPointF(25, 45);
    send(&p, QEvent::MouseButtonPress, start);
    send(&p, QEvent::MouseMove, start + QPointF(35, 25));
    send(&p, QEvent::MouseButtonRelease, start + QPointF(35, 25));
    if (!ScannerPopupPrefs::hasCustomPosition()
            || !closeEnough(p.feedbackLayout().box.topLeft(), initial.topLeft() + QPointF(35, 25)))
        return fail(u"dragging the confirmation body failed"_qs);
    if (p.feedbackLayout().resetPosition.isEmpty())
        return fail(u"confirmation reset button missing"_qs);
    click(&p, p.feedbackLayout().resetPosition.center());
    if (ScannerPopupPrefs::hasCustomPosition() || !closeEnough(p.feedbackLayout().box.topLeft(), initial.topLeft()))
        return fail(u"confirmation reset button failed"_qs);

    // Dragging beyond the preview clamps the popup.
    start = p.feedbackLayout().moveGrip.center();
    send(&p, QEvent::MouseButtonPress, start);
    send(&p, QEvent::MouseMove, QPointF(-500, -500));
    send(&p, QEvent::MouseButtonRelease, QPointF(-500, -500));
    if (!QRectF(p.rect()).contains(p.feedbackLayout().box))
        return fail(u"dragging moved the confirmation outside the preview"_qs);
    ScannerPopupPrefs::resetCustomPosition();
    p.clearFeedback();

    const QVector<QuickAddBar::ScanCandidate> choices {
        { brick, nullptr, 0.55 }, { other, nullptr, 0.50 }
    };
    int picked = 0;
    auto show = [&](const QPointF &point) {
        fb.showChoices(choices, point, [&](int) { ++picked; });
        QCoreApplication::processEvents();
        return fb.m_choices.data();
    };
    QFrame *picker = show(middle);
    if (!picker)
        return fail(u"pick popup did not open"_qs);
    const QPoint pickerInitial = picker->pos();
    auto *grip = picker->findChild<QWidget *>(u"WebcamChoiceMoveGrip"_qs);
    auto *reset = picker->findChild<QPushButton *>(u"WebcamChoiceResetPosition"_qs);
    if (!grip || !reset)
        return fail(u"pick popup move or reset control missing"_qs);

    auto *toggle = picker->findChild<QPushButton *>(u"WebcamChoiceTextToggle"_qs);
    click(toggle, QPointF(toggle->rect().center()));
    click(toggle, QPointF(toggle->rect().center()));
    if (ScannerPopupPrefs::hasCustomPosition() || picker->pos() != pickerInitial)
        return fail(u"using a pick popup control moved or saved it"_qs);

    const QPointF pickerAt = fb.choiceClickPoint();
    // Leave room for the popup on the 800 px wide offscreen test display.
    const QPoint pickerTarget = (pickerAt + QPointF(5, 25)).toPoint();
    start = QPointF(grip->rect().center());
    QPointF d = QPointF(pickerTarget - picker->pos());
    send(grip, QEvent::MouseButtonPress, start);
    // The grip moves with the popup; send events whose global positions follow the pointer.
    {
        const QPointF globalStart = grip->mapToGlobal(start);
        QMouseEvent move(QEvent::MouseMove, start + d, globalStart + d, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grip, &move);
        QMouseEvent release(QEvent::MouseButtonRelease, start, globalStart + d, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grip, &release);
    }
    if (!ScannerPopupPrefs::hasCustomPosition() || (picker->pos() - pickerTarget).manhattanLength() > 2)
        return fail(u"dragging the pick popup grip did not move and save it"_qs);
    const QPoint pickerSaved = picker->pos();
    const int pickerWidth = picker->width();

    picker = show(next);
    if (!picker || picker->pos() != pickerSaved)
        return fail(u"the next pick popup did not use the saved position: %1,%2 %3x%4, saved %5,%6 (was %7 wide)"_qs
                    .arg(picker ? picker->x() : -1).arg(picker ? picker->y() : -1)
                    .arg(picker ? picker->width() : -1).arg(picker ? picker->height() : -1)
                    .arg(pickerSaved.x()).arg(pickerSaved.y()).arg(pickerWidth));

    grip = picker->findChild<QWidget *>(u"WebcamChoiceMoveGrip"_qs);
    QPoint before = picker->pos();
    const QPointF background(3, picker->height() - 4);
    {
        const QPointF globalStart = picker->mapToGlobal(background);
        const QPointF moveBy(-20, -15);
        send(picker, QEvent::MouseButtonPress, background);
        QMouseEvent move(QEvent::MouseMove, background, globalStart + moveBy, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(picker, &move);
        QMouseEvent release(QEvent::MouseButtonRelease, background, globalStart + moveBy, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(picker, &release);
    }
    if (picker->pos() != before + QPoint(-20, -15))
        return fail(u"dragging the pick popup background failed"_qs);

    picker = show(edge);
    if (!picker || !p.rect().contains(picker->geometry()))
        return fail(u"pick popup went outside the preview closeEnough an edge"_qs);

    picker = show(middle);
    grip = picker->findChild<QWidget *>(u"WebcamChoiceMoveGrip"_qs);
    start = QPointF(grip->rect().center());
    click(grip, start);
    send(grip, QEvent::MouseButtonDblClick, start);
    send(grip, QEvent::MouseButtonRelease, start);
    if (ScannerPopupPrefs::hasCustomPosition() || picker->pos() != pickerInitial)
        return fail(u"double-clicking the pick popup grip did not restore automatic placement"_qs);

    ScannerPopupPrefs::saveFixedPosition(picker->parentWidget(), QPointF(picker->pos()));
    picker = show(middle);
    reset = picker->findChild<QPushButton *>(u"WebcamChoiceResetPosition"_qs);
    if (!reset || reset->isHidden())
        return fail(u"pick popup reset button missing"_qs);
    click(reset, QPointF(reset->rect().center()));
    if (ScannerPopupPrefs::hasCustomPosition() || picker->pos() != pickerInitial)
        return fail(u"pick popup reset button failed"_qs);
    fb.dismissChoices();
    if (scans || picked)
        return fail(u"moving a popup started a scan or selected a part"_qs);
    if (report)
        *report = u"ok"_qs;
    return true;
}

bool CockpitInspectorWidget::testScannerPersistentPopup(QString *report)
{
    auto *config = Config::inst();
    const QVariant oldDuration = config->value(u"Scanner/ScanPopupDurationMs"_qs);
    ScannerPopupPrefs::resetCustomPosition();
    struct Restore {
        QVariant duration;
        ~Restore() {
            ScannerPopupPrefs::resetCustomPosition();
            if (duration.isValid())
                Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, duration);
            else
                Config::inst()->remove(u"Scanner/ScanPopupDurationMs"_qs);
        }
    } restore { oldDuration };
    auto fail = [report](const QString &why) {
        if (report)
            *report = why;
        return false;
    };
    if (!m_view || !m_view->model())
        return fail(u"no document"_qs);

    const auto *brick = BrickLink::core()->item('P', "3001");
    const auto *other = BrickLink::core()->item('P', "3002");
    const auto *red = BrickLink::core()->color(5);
    if (!brick || !other || !red)
        return fail(u"catalog parts missing"_qs);

    config->remove(u"Scanner/ScanPopupDurationMs"_qs);
    if (ScannerPopupPrefs::confirmDuration() != 0)
        return fail(u"Stay is not the default"_qs);

    QWidget host;
    host.setGeometry(0, 0, 900, 650);
    WebcamPreviewWidget p(&host);
    p.setGeometry(0, 0, 900, 650);
    QImage image(900, 650, QImage::Format_RGB32);
    image.fill(Qt::gray);
    p.setLiveFrameForTesting(image);
    QFrame card(&host);
    card.hide();
    QLabel status(&host);
    status.hide();
    WebcamFeedback fb(&host, &p, &status, &card);
    host.show();
    QCursor::setPos(host.mapToGlobal(QPoint(895, 645)));
    QCoreApplication::processEvents();

    DocumentModel *model = m_view->model();
    auto *lot = new BrickLink::Lot(brick, red);
    lot->setQuantity(1);
    model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
    auto *otherLot = new BrickLink::Lot(other, red);
    otherLot->setQuantity(1);
    model->addLots({ otherLot }, DocumentModel::AddLotMode::AddAsNew);

    auto show = [&](BrickLink::Lot *which, const QPointF &point) -> QFrame * {
        fb.parkChoices();
        fb.recordConfident(model, m_view, which, point, QImage(), red, 0,
                           { { SavedItem(which->item()), 0.95 } }, QRectF());
        QCoreApplication::processEvents();
        return fb.m_choices.data();
    };
    auto cleanup = [&]() {
        fb.dismissChoices();
        p.clearFeedback();
        if (model->lots().contains(lot))
            model->removeLot(lot);
        if (model->lots().contains(otherLot))
            model->removeLot(otherLot);
    };
    auto checkedFail = [&](const QString &why) {
        cleanup();
        return fail(why);
    };

    QPointer<QFrame> popup = show(lot, QPointF(0.5, 0.5));
    if (!popup || !popup->isVisible() || !fb.m_addedCountdown)
        return checkedFail(u"added popup did not open"_qs);

    QEventLoop loop;
    QTimer::singleShot(3300, &loop, &QEventLoop::quit);
    loop.exec();
    if (!popup || !popup->isVisible())
        return checkedFail(u"popup disappeared after more than 3 seconds"_qs);
    fb.tickAddedPopup(10000);
    if (!popup || !popup->isVisible())
        return checkedFail(u"Stay popup closed when time elapsed"_qs);

    QFrame *firstDefault = popup.data();
    QFrame *same = show(otherLot, QPointF(0.2, 0.3));
    if (!same || same != firstDefault || !same->isVisible())
        return checkedFail(u"a new scan did not reuse the existing popup"_qs);
    if (fb.m_choiceImages.isEmpty() || fb.m_choiceImages.first().item.resolve() != other)
        return checkedFail(u"the reused popup did not show the new part"_qs);
    int visible = 0;
    for (auto *w : host.findChildren<QWidget *>(u"WebcamCandidateChoices"_qs))
        visible += w->isVisible() ? 1 : 0;
    if (visible != 1)
        return checkedFail(u"more than one scan popup is visible"_qs);

    auto *grip = same->findChild<QWidget *>(u"WebcamChoiceMoveGrip"_qs);
    if (!grip)
        return checkedFail(u"move grip missing"_qs);
    const QPointF local = grip->rect().center();
    const QPointF global = grip->mapToGlobal(local);
    const QPoint target(35, 45);
    const QPointF delta(target - (same->isWindow() ? host.mapFromGlobal(same->geometry().topLeft()) : same->pos()));
    QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grip, &press);
    QMouseEvent move(QEvent::MouseMove, local + delta, global + delta, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grip, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global + delta, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grip, &release);
    QCoreApplication::processEvents();
    if (!fb.m_choices || (fb.m_choices->isWindow() ? host.mapFromGlobal(fb.m_choices->geometry().topLeft()) : fb.m_choices->pos()) != target)
        return checkedFail(u"dragging did not place the popup at the requested position"_qs);

    same = show(lot, QPointF(0.8, 0.8));
    if (!same || same != firstDefault || (same->isWindow() ? host.mapFromGlobal(same->geometry().topLeft()) : same->pos()) != target)
        return checkedFail(u"the dragged position was not kept for the next scan"_qs);

    config->sync();
    {
        QSettings disk(qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS"), QSettings::IniFormat);
        const QVariant x = disk.value(u"Scanner/ScanPopupFixedX"_qs);
        const QVariant y = disk.value(u"Scanner/ScanPopupFixedY"_qs);
        if (!x.isValid() || !y.isValid())
            return checkedFail(u"dragged position was not saved to disk"_qs);
        fb.dismissChoices();
        config->remove(u"Scanner/ScanPopupFixedX"_qs);
        config->remove(u"Scanner/ScanPopupFixedY"_qs);
        if (ScannerPopupPrefs::hasCustomPosition())
            return checkedFail(u"could not clear the position before reloading"_qs);
        QSettings reloaded(qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS"), QSettings::IniFormat);
        Q_UNUSED(reloaded);
        config->setValue(u"Scanner/ScanPopupFixedX"_qs, x);
        config->setValue(u"Scanner/ScanPopupFixedY"_qs, y);
    }
    {
        WebcamFeedback reopened(&host, &p, &status, &card);
        reopened.showChoices({ { brick, red, 0.55 } }, QPointF(0.7, 0.2), [](int) { });
        if (!reopened.m_choices || (reopened.m_choices->isWindow() ? host.mapFromGlobal(reopened.m_choices->geometry().topLeft()) : reopened.m_choices->pos()) != target)
            return checkedFail(u"a reopened popup did not restore the saved position"_qs);
        reopened.dismissChoices();
    }

    same = show(lot, QPointF(0.3, 0.7));
    if (!same || (same->isWindow() ? host.mapFromGlobal(same->geometry().topLeft()) : same->pos()) != target)
        return checkedFail(u"popup did not reopen at the saved position"_qs);

    // Cycle through Stay and every timed choice, then restore Stay.
    auto *countdown = fb.m_addedCountdown.data();
    if (!countdown || !countdown->clicked)
        return checkedFail(u"countdown missing"_qs);
    for (int expected : { 1000, 1500, 2000, 3000, 0 }) {
        countdown->clicked();
        if (ScannerPopupPrefs::confirmDuration() != expected)
            return checkedFail(u"countdown cycle is wrong"_qs);
    }

    // Stay on: the next scan keeps the popup open.
    same = show(otherLot, QPointF(0.4, 0.4));
    if (!same || !same->isVisible())
        return checkedFail(u"the next scan did not keep the popup open"_qs);

    // +1 adds one more of the shown part, and both kinds of undo count it correctly.
    {
        const int before = otherLot->quantity();
        auto *plus = same->findChild<QToolButton *>(u"WebcamChoiceAddOne"_qs);
        if (!plus || !plus->isVisible())
            return checkedFail(u"+1 button missing"_qs);
        plus->click();
        QCoreApplication::processEvents(); // clicks in one event loop pass would share an undo step
        plus->click();
        auto *entry = fb.confirmationEntry();
        if (otherLot->quantity() != before + 2 || !entry || entry->added != 3
                || !fb.m_choiceTitle->text().contains(u"×3"_qs) || fb.m_choices != same)
            return checkedFail(u"+1 did not add one more"_qs);
        if (qEnvironmentVariableIsSet("BRICKSTORE_TEST_SHOTS"))
            same->grab().save(qEnvironmentVariable("BRICKSTORE_TEST_SHOTS") + u"/popup-plus.png"_qs);
        if (fb.m_choiceTitle->width() < fb.m_choiceTitle->sizeHint().width())
            return checkedFail(u"the title is cut off after +1"_qs);
        model->undoStack()->undo();
        entry = fb.confirmationEntry();
        if (otherLot->quantity() != before + 1 || !entry || entry->added != 2
                || !fb.m_choiceTitle->text().contains(u"×2"_qs))
            return checkedFail(u"undoing a +1 was not noticed"_qs);
        model->undoStack()->undo();
        if (otherLot->quantity() != before || fb.confirmationEntry()->added != 1)
            return checkedFail(u"undoing both +1 clicks left the wrong count"_qs);
    }

    // A failed scan must not leave the previous part looking like a new add.
    const int stayWidth = same->width();
    fb.scanNotRecognized();
    if (!fb.m_choices || !same->property("ScanPopupStale").toBool() || !fb.m_choiceTitle
            || fb.m_choiceTitle->text() == fb.addedTitle() || !fb.m_choiceTitle->isVisible())
        return checkedFail(u"a popup that stays open was not marked after a failed scan"_qs);
    if (qEnvironmentVariableIsSet("BRICKSTORE_TEST_SHOTS"))
        same->grab().save(qEnvironmentVariable("BRICKSTORE_TEST_SHOTS") + u"/popup-stale.png"_qs);
    if (same->width() > stayWidth)
        return checkedFail(u"the failed-scan title made the popup wider: %1 -> %2, title %3, row %4"_qs
                           .arg(stayWidth).arg(same->width()).arg(fb.m_choiceTitle->sizeHint().width()).arg(fb.m_choiceRowWidth));
    same = show(lot, QPointF(0.4, 0.4));
    if (!same || same->property("ScanPopupStale").toBool() || fb.m_choiceTitle->text() != fb.addedTitle())
        return checkedFail(u"a new add did not clear the failed-scan title"_qs);

    // Digits and Esc typed into a field must reach that field, not the popup.
    {
        int picked = -1;
        fb.showChoices({ { brick, red, 0.55 }, { other, red, 0.5 } }, QPointF(0.5, 0.5),
                       [&picked](int i) { picked = i; });
        QLineEdit edit(&host);
        edit.show();
        host.activateWindow();
        edit.setFocus();
        QCoreApplication::processEvents();
        if (QApplication::focusWidget() != &edit)
            return checkedFail(u"test field did not get the focus"_qs);
        auto press = [&edit](int key, const QString &text) {
            QKeyEvent down(QEvent::KeyPress, key, Qt::NoModifier, text);
            QCoreApplication::sendEvent(&edit, &down);
        };
        edit.setText(u"1"_qs);
        press(Qt::Key_2, u"2"_qs);
        press(Qt::Key_Escape, QString());
        if (picked != -1 || !fb.m_choices || edit.text() != u"12"_qs)
            return checkedFail(u"the popup took keys typed into a field"_qs);
        edit.clear();
        press(Qt::Key_2, u"2"_qs);
        if (picked != 1)
            return checkedFail(u"number keys no longer pick a part"_qs);
    }
    same = show(lot, QPointF(0.4, 0.4));

    auto *close = same ? same->findChild<QPushButton *>(u"WebcamChoiceClose"_qs) : nullptr;
    if (!close)
        return checkedFail(u"close button missing"_qs);
    close->click();
    if (fb.m_choices || same->isVisible())
        return checkedFail(u"close button did not close the popup"_qs);

    // A saved position outside the current host is pulled back into view.
    config->setValue(u"Scanner/ScanPopupFixedX"_qs, 5000.0);
    config->setValue(u"Scanner/ScanPopupFixedY"_qs, -3000.0);
    same = show(lot, QPointF(0.5, 0.5));
    if (!same || !host.rect().contains(same->isWindow() ? QRect(host.mapFromGlobal(same->geometry().topLeft()), same->size()) : same->geometry()))
        return checkedFail(u"off-screen saved position was not clamped"_qs);
    QScreen *screen = QGuiApplication::screenAt(same->mapToGlobal(QPoint(0, 0)));
    if (!screen || !screen->availableGeometry().contains(QRect(same->mapToGlobal(QPoint(0, 0)), same->size()))) {
        const QRect globalRect(same->mapToGlobal(QPoint(0, 0)), same->size());
        bool contained = false;
        for (QScreen *candidate : QGuiApplication::screens())
            contained = contained || candidate->availableGeometry().contains(globalRect);
        if (!contained)
            return checkedFail(u"clamped popup is not on a visible screen"_qs);
    }

    const QVector<QRectF> twoScreens { QRectF(-1280, 0, 1280, 1024), QRectF(0, 0, 1920, 1080) };
    const QVector<QRectF> oneScreen { QRectF(0, 0, 1920, 1080) };
    if (ScannerPopupPrefs::clampToAreas(QPointF(-400, 100), QSizeF(300, 200), twoScreens) != QPointF(-400, 100)
            || ScannerPopupPrefs::clampToAreas(QPointF(-400, 100), QSizeF(300, 200), oneScreen) != QPointF(0, 100)
            || ScannerPopupPrefs::clampToAreas(QPointF(3000, 3000), QSizeF(300, 200), oneScreen) != QPointF(1620, 880))
        return checkedFail(u"clamping for a changed monitor layout is wrong"_qs);

    ScannerPopupPrefs::resetCustomPosition();
    same = show(lot, QPointF(0.5, 0.5));
    const QPoint expectedDefault = p.choicePositionAway(QSizeF(same ? same->size() : QSize()), QPointF(0.5, 0.5)).toPoint();
    if (!same)
        return checkedFail(u"popup did not open after resetting position"_qs);
    QPoint bounded(std::clamp(expectedDefault.x(), 0, std::max(0, host.width() - same->width())),
                   std::clamp(expectedDefault.y(), 0, std::max(0, host.height() - same->height())));
    if (fb.m_choiceCatalogName) {
        const int needed = same->height() + fb.m_choiceCatalogName->height() + 1;
        if (needed <= host.height())
            bounded.setY(std::min(bounded.y(), host.height() - needed));
    }
    if ((same->isWindow() ? host.mapFromGlobal(same->geometry().topLeft()) : same->pos()) != bounded)
        return checkedFail(u"reset did not restore default placement"_qs);

    Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, 1000);
    same = show(lot, QPointF(0.5, 0.5));
    if (!same)
        return checkedFail(u"timed popup did not open"_qs);
    QCursor::setPos(host.mapToGlobal(QPoint(895, 645)));
    fb.tickAddedPopup(1500);
    if (fb.m_choices)
        return checkedFail(u"timed popup did not close when its countdown ended"_qs);

    cleanup();
    if (report)
        *report = u"ok"_qs;
    return true;
}

bool CockpitInspectorWidget::testScannerAutoAddPolish(QString *report)
{
    auto fail = [report](const QString &why) {
        if (report)
            *report = why;
        return false;
    };
    WebcamPreviewWidget p;
    p.resize(600, 420);
    p.setFillMode(false, false);
    QImage frame(600, 400, QImage::Format_RGB32);
    frame.fill(Qt::gray);
    p.setLiveFrameForTesting(frame);
    int scans = 0;
    p.pointSnapRequested = [&](const QPointF &) { ++scans; return true; };
    auto click = [&](const QPointF &pos) {
        QMouseEvent press(QEvent::MouseButtonPress, pos, p.mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, pos, p.mapToGlobal(pos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&p, &press);
        QCoreApplication::sendEvent(&p, &release);
    };
    auto *brick = BrickLink::core()->item('P', "3001");
    const BrickLink::Item *single = nullptr;
    int singleCount = 0;
    for (const auto &it : BrickLink::core()->items()) {
        if (it.itemTypeId() == 'P' && WebcamFeedback::knownColorsOf(&it).size() == 1) {
            single = &it;
            if (QByteArray(it.id()).contains('p'))
                break;
        }
    }
    Q_UNUSED(singleCount);
    if (!brick || !single)
        return fail(u"catalog parts missing"_qs);
    const auto many = WebcamFeedback::knownColorsOf(brick);
    if (many.size() < 2)
        return fail(u"3001 should have several known colors"_qs);

    p.setGuideScale(0.5, false);
    p.showFeedback(QPointF(0.5, 0.5), u"3001"_qs, QString(), brick, many.first());
    auto layout = p.feedbackLayout();
    if (!QRectF(p.rect()).contains(layout.box))
        return fail(u"popup is outside the preview"_qs);
    if (layout.box.contains(p.normalizedToWidget(QPointF(0.5, 0.5))))
        return fail(u"popup covers the clicked point"_qs);
    if (layout.close.isEmpty() || layout.toggle.isEmpty() || layout.close.intersects(layout.toggle))
        return fail(u"close and text toggle are missing or overlap"_qs);
    click(layout.close.center());
    if (p.feedbackShown() || scans != 0)
        return fail(u"closing the popup failed or started a scan"_qs);

    p.showFeedback(QPointF(0.01, 0.01), u"3001"_qs, QString(), brick, many.first());
    p.setConfirmationCanChangePart(true);
    p.startConfirmation();
    layout = p.feedbackLayout();
    if (!p.confirmationShown() || layout.countdown.isEmpty() || layout.changePart.isEmpty()
            || !QRectF(p.rect()).contains(layout.box))
        return fail(u"confirmation popup layout is wrong"_qs);
    p.m_feedbackHovered = true;
    const int beforePause = p.m_confirmRemaining;
    p.tickConfirmation(500);
    if (p.m_confirmRemaining != beforePause)
        return fail(u"hovering did not pause the countdown"_qs);
    p.m_feedbackHovered = false;

    QWidget *countdown = p.findChild<QWidget *>(u"WebcamAutoCountdown"_qs);
    if (!countdown)
        return fail(u"confirmation countdown widget missing"_qs);
    const int originalDuration = ScannerPopupPrefs::confirmDuration();
    {
        const QPointF pos = countdown->rect().center();
        QMouseEvent press(QEvent::MouseButtonPress, pos, countdown->mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, pos, countdown->mapToGlobal(pos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(countdown, &press);
        QCoreApplication::sendEvent(countdown, &release);
    }
    const bool cycled = ScannerPopupPrefs::confirmDuration() == ScannerPopupPrefs::nextConfirmDuration(originalDuration);
    Config::inst()->setValue(u"Scanner/ScanPopupDurationMs"_qs, originalDuration);
    if (!cycled || scans != 0)
        return fail(u"clicking the countdown did not save the next duration"_qs);
    if (!p.underMouse()) {
        p.m_feedbackHovered = false;
        if (p.m_confirmDuration == 0) {
            p.tickConfirmation(10000);
            if (!p.feedbackShown())
                return fail(u"confirmation did not stay open"_qs);
            p.m_confirmDuration = 1000;
            p.m_confirmRemaining = 1000;
        }
        p.tickConfirmation(10000);
        if (p.feedbackShown())
            return fail(u"confirmation did not hide when the countdown ended"_qs);
    }
    p.clearFeedback();

    auto *hs = p.findChild<QScrollBar *>(u"ScannerHorizontalScrollBar"_qs);
    auto *vs = p.findChild<QScrollBar *>(u"ScannerVerticalScrollBar"_qs);
    if (!hs || !vs)
        return fail(u"preview scrollbars missing"_qs);
    p.resetView();
    p.syncScrollBars();
    if (!hs->isHidden() || !vs->isHidden())
        return fail(u"scrollbars visible at Fit"_qs);
    const bool originalFill = p.fillMode();
    p.setFillMode(true, false);
    p.syncScrollBars();
    const QRectF fillImage = p.imageRect(), fillArea = p.viewArea();
    const bool fillBaseCorrect =
        (!hs->isHidden() == (fillImage.width() > fillArea.width() + 0.5))
        && (!vs->isHidden() == (fillImage.height() > fillArea.height() + 0.5));
    p.setViewZoom(2.0, QPointF(300, 210));
    p.syncScrollBars();
    const bool fillZoomVisible = !hs->isHidden() || !vs->isHidden();
    p.resetView();
    p.setFillMode(originalFill, false);
    p.syncScrollBars();
    if (!fillBaseCorrect)
        return fail(u"scrollbars do not match overflow at Fill, zoom 1x"_qs);
    if (!fillZoomVisible)
        return fail(u"scrollbars hidden while Fill is zoomed"_qs);
    p.setViewZoom(2.0, QPointF(300, 210));
    p.syncScrollBars();
    if (hs->isHidden() || vs->isHidden())
        return fail(u"scrollbars hidden while zoomed"_qs);
    hs->setValue(hs->maximum());
    vs->setValue(vs->minimum());
    if (std::abs(p.imageRect().right() - p.viewArea().right()) > 1.0
            || std::abs(p.imageRect().top() - p.viewArea().top()) > 1.0)
        return fail(u"scrollbars did not pan the preview"_qs);
    p.resetView();
    p.syncScrollBars();
    if (!hs->isHidden() || !vs->isHidden())
        return fail(u"scrollbars remained after reset"_qs);

    if (!m_view || !m_view->model())
        return fail(u"no document"_qs);
    DocumentModel *model = m_view->model();
    auto *fb = webcamFeedback(this);
    if (!fb)
        return fail(u"scanner feedback missing"_qs);

    const bool locked = m_view->isColorLockEnabled();
    m_view->setColorLock(false);
    auto *lot = new BrickLink::Lot(brick, many.first());
    lot->setQuantity(1);
    lot->setRemarks(m_view->activeDrawer());
    fb->captureBefore(model);
    model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
    const int lotsAfterAdd = int(model->lots().size());
    const QImage sameColor = [&]() {
        QImage image(32, 32, QImage::Format_RGB32);
        image.fill(many.first()->color());
        return image;
    }();
    Q_UNUSED(sameColor);

    const auto *other = BrickLink::core()->item('P', "3002");
    QVector<WebcamFeedback::SavedAutoCandidate> alternatives {
        { SavedItem(brick), 0.95 }, { SavedItem(other), 0.03 }
    };
    fb->recordConfident(model, m_view, lot, QPointF(0.5, 0.5), QImage(), many.first(), 0,
                        alternatives, QRectF());
    QString error;
    const auto listed = fb->m_colorOrder;
    if (listed.isEmpty())
        error = u"multi-color part has no scroll colors"_qs;
    for (const auto &saved : listed) {
        if (!brick->knownColors().contains(saved.resolve()))
            error = u"popup scrolling offered a color the part does not come in"_qs;
    }
    for (const auto &saved : listed) {
        const auto *before = model->lots().contains(lot) ? lot->color() : nullptr;
        Q_UNUSED(before);
        Q_UNUSED(saved);
        fb->stepColor(1);
        auto *entry = fb->confirmationEntry();
        if (!entry || !entry->lot || !brick->knownColors().contains(entry->lot->color()))
            error = u"popup scrolling selected an unknown color"_qs;
        if (int(model->lots().size()) != lotsAfterAdd)
            error = u"changing color added another lot"_qs;
        if (!error.isEmpty())
            break;
    }
    if (error.isEmpty() && other) {
        const auto *color = fb->colorForReplacement(other, many.first());
        if (!fb->correctConfirmation(other, color)) {
            error = u"could not change the added part"_qs;
        } else {
            auto *entry = fb->confirmationEntry();
            if (!entry || entry->lot->item() != other || int(model->lots().size()) != lotsAfterAdd)
                error = u"changing part did not replace the added lot"_qs;
        }
    }

    if (error.isEmpty()) {
        auto *one = new BrickLink::Lot(single, WebcamFeedback::knownColorsOf(single).first());
        one->setQuantity(2);
        one->setRemarks(m_view->activeDrawer());
        model->addLots({ one }, DocumentModel::AddLotMode::AddAsNew);
        fb->captureBefore(model);
        BrickLink::Lot increased(*one);
        increased.setQuantity(3);
        model->changeLot(one, increased);
        fb->recordConfident(model, m_view, one, QPointF(0.4, 0.4), QImage(), one->color(), 0,
                            { { SavedItem(single), 0.96 }, { SavedItem(brick), 0.02 } }, QRectF());
        const auto *singleColor = one->color();
        fb->stepColor(1);
        if (one->color() != singleColor || !fb->m_colorOrder.isEmpty()) {
            error = u"scrolling changed a single-color part"_qs;
        } else if (m_view->stepCockpitColorByWheel(model->index(one), 1)) {
            error = u"Color cell scrolling changed a single-color part"_qs;
        } else {
            const int count = int(model->lots().size());
            if (!fb->correctConfirmation(brick, many.first())) {
                error = u"could not correct a merged scan"_qs;
            } else {
                auto *entry = fb->confirmationEntry();
                if (one->quantity() != 2 || one->item() != single || !entry
                        || entry->lot->item() != brick || entry->lot->quantity() != 1
                        || int(model->lots().size()) != count + 1)
                    error = u"correcting a merged scan changed the earlier pieces"_qs;
            }
        }
    }

    if (error.isEmpty()) {
        fb->discardUndo();
        if (fb->m_preview)
            fb->m_preview->clearFeedback();
        const auto *originalColor = many.at(0);
        const auto *changedColor = many.at(1);
        auto *merged = new BrickLink::Lot(brick, originalColor);
        merged->setQuantity(4);
        merged->setRemarks(m_view->activeDrawer());
        model->addLots({ merged }, DocumentModel::AddLotMode::AddAsNew);
        fb->captureBefore(model);
        BrickLink::Lot increased(*merged);
        increased.setQuantity(5);
        model->changeLot(merged, increased);
        fb->record(model, m_view, merged, QPointF(0.5, 0.5), true);
        fb->offerColorChoices(fb->m_entries.last(), m_view, QImage(), originalColor);
        const bool wasConfirmation = fb->m_preview && fb->m_preview->confirmationShown();
        fb->applyColor(changedColor);
        const auto &entry = fb->m_entries.last();
        if (wasConfirmation)
            error = u"scanner color test unexpectedly used the confirmation path"_qs;
        else if (merged->color() != originalColor || merged->quantity() != 4
                 || !entry.lot || entry.lot == merged || entry.lot->color() != changedColor
                 || entry.lot->quantity() != 1)
            error = u"changing a scanned part's color changed earlier merged pieces"_qs;
        else {
            fb->undo(QPointF(0.5, 0.5));
            if (!model->lots().contains(merged) || merged->quantity() != 4 || merged->color() != originalColor)
                error = u"undoing a recolored merged scan did not restore the earlier pieces"_qs;
        }
    }

    if (error.isEmpty()) {
        fb->discardUndo();
        if (fb->m_preview)
            fb->m_preview->clearFeedback();
        auto addScan = [&](const BrickLink::Color *color) {
            auto *added = new BrickLink::Lot(brick, color);
            added->setQuantity(1);
            added->setRemarks(m_view->activeDrawer());
            fb->captureBefore(model);
            model->addLots({ added }, DocumentModel::AddLotMode::AddAsNew);
            fb->record(model, m_view, added, QPointF(0.5, 0.5), true);
            return added;
        };
        auto *older = addScan(many.at(0));
        auto *latest = addScan(many.at(0));
        BrickLink::Lot edited(*latest);
        edited.setColor(many.at(1));
        model->changeLot(latest, edited);
        fb->undo(QPointF(0.5, 0.5));
        if (!model->lots().contains(older) || !model->lots().contains(latest))
            error = u"scanner undo removed another scan after the latest scan was edited"_qs;
        else if (fb->m_entries.isEmpty() || fb->m_entries.last().lot != latest)
            error = u"scanner undo discarded the edited scan"_qs;
    }

    if (error.isEmpty()) {
        auto *testLot = model->lots().isEmpty() ? nullptr : model->lots().back();
        Q_UNUSED(testLot);
        for (BrickLink::Lot *l : model->lots()) {
            if (l && l->item() == brick) {
                for (int i = 0; i < many.size() + 1; ++i) {
                    m_view->stepCockpitColorByWheel(model->index(l), 1);
                    if (!brick->knownColors().contains(l->color())) {
                        error = u"Color cell offered a color the part does not come in"_qs;
                        break;
                    }
                }
                break;
            }
        }
    }
    m_view->setColorLock(locked);
    fb->discardUndo();
    if (!error.isEmpty())
        return fail(error);
    if (report)
        *report = u"ok"_qs;
    return true;
}

bool CockpitInspectorWidget::testScannerGestures(QString *report)
{
    auto say = [&](const QString &t) { if (report) *report = t; return false; };
    WebcamPreviewWidget p;
    p.resize(402, 402);
    QImage img(400, 400, QImage::Format_RGB32);
    img.fill(Qt::gray);
    p.setLiveFrameForTesting(img);
    const double oldScale = p.guideScale();
    const QPointF oldCenter = p.guideCenter();
    const bool oldPoint = p.pointMode();
    int boxScans = 0, pointScans = 0;
    QRectF stroke;
    p.snapRequested = [&]() { ++boxScans; };
    p.pointSnapRequested = [&](const QPointF &) { ++pointScans; return true; };
    p.strokeSnapRequested = [&](const QRectF &r) { stroke = r; return true; };
    auto send = [&](QEvent::Type t, const QPointF &pos) {
        QMouseEvent ev(t, pos, p.mapToGlobal(pos), t == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                       t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&p, &ev);
    };
    auto drag = [&](const QPointF &a, const QPointF &b) {
        send(QEvent::MouseButtonPress, a);
        send(QEvent::MouseMove, (a + b) / 2);
        send(QEvent::MouseMove, b);
        send(QEvent::MouseButtonRelease, b);
    };
    QString failure;
    p.setPointMode(false, false);
    p.setGuideScale(0.25, false);
    p.setGuideCenter(QPointF(0.5, 0.5), false);
    QPointF c = p.guideRect().center();
    drag(c, c + QPointF(80, -60));
    const QPointF moved = p.guideCenter();
    if (std::abs(moved.x() - 0.7) > 0.01 || std::abs(moved.y() - 0.35) > 0.01)
        failure = u"box did not move: %1,%2"_qs.arg(moved.x()).arg(moved.y());
    else if (boxScans != 1)
        failure = u"drag-to-scan count %1"_qs.arg(boxScans);
    else if (std::abs(Config::inst()->value(u"Scanner/WebcamGuideX"_qs).toDouble() - 0.7) > 0.01)
        failure = u"box position not saved"_qs;
    if (failure.isEmpty()) {
        c = p.guideRect().center();
        send(QEvent::MouseButtonPress, c);
        send(QEvent::MouseButtonRelease, c + QPointF(1, 1));
        if (boxScans != 2)
            failure = u"click in box did not scan"_qs;
    }
    if (failure.isEmpty()) {
        const QPointF corner = p.guideRect().bottomRight();
        drag(corner, corner + QPointF(20, 20));
        if (boxScans != 2 || p.guideScale() <= 0.25)
            failure = u"corner drag scanned or did not resize"_qs;
    }
    if (failure.isEmpty()) {
        QImage frame(400, 400, QImage::Format_RGB32);
        frame.fill(Qt::black);
        QPainter(&frame).fillRect(QRect(260, 120, 40, 40), Qt::white);
        const QImage crop = p.cropToGuide(frame);
        if (crop.isNull() || qGray(crop.pixel(crop.width() / 2, crop.height() / 2)) < 200)
            failure = u"crop is not at the moved box"_qs;
    }
    if (failure.isEmpty()) {
        p.setPointMode(true, false);
        send(QEvent::MouseButtonPress, QPointF(100, 100));
        send(QEvent::MouseButtonRelease, QPointF(102, 101));
        if (pointScans != 1 || stroke.isValid())
            failure = u"plain point click failed"_qs;
    }
    if (failure.isEmpty()) {
        drag(QPointF(100, 100), QPointF(200, 150));
        if (pointScans != 1 || !stroke.contains(QPointF(0.25, 0.25)) || !stroke.contains(QPointF(0.49, 0.37)))
            failure = u"painted stroke crop %1,%2 %3x%4"_qs.arg(stroke.x()).arg(stroke.y()).arg(stroke.width()).arg(stroke.height());
    }
    if (failure.isEmpty()) {
        WebcamPreviewWidget v;
        v.resize(602, 202);
        QImage wide(1600, 900, QImage::Format_RGB32);
        // Encode the position in each pixel's color.
        for (int y = 0; y < wide.height(); ++y) {
            auto *line = reinterpret_cast<QRgb *>(wide.scanLine(y));
            for (int x = 0; x < wide.width(); ++x)
                line[x] = qRgb(x * 255 / 1599, y * 255 / 899, 0);
        }
        v.setLiveFrameForTesting(wide);
        v.setPointMode(true, false);
        v.setGuideScale(0.1, false);
        v.setFillMode(false, false);
        auto wheel = [&](const QPointF &pos, Qt::KeyboardModifiers m, int d) {
            QWheelEvent ev(pos, v.mapToGlobal(pos), QPoint(), QPoint(d, 0), Qt::NoButton, m, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&v, &ev);
        };
        auto mouse = [&](QEvent::Type t, const QPointF &pos, Qt::MouseButton b = Qt::LeftButton) {
            QMouseEvent ev(t, pos, v.mapToGlobal(pos), t == QEvent::MouseMove ? Qt::NoButton : b,
                           (t == QEvent::MouseButtonRelease || t == QEvent::MouseMove) ? Qt::NoButton : b, Qt::NoModifier);
            QCoreApplication::sendEvent(&v, &ev);
        };
        QPointF clicked(-1, -1);
        int clicks = 0;
        v.pointSnapRequested = [&](const QPointF &n) { clicked = n; ++clicks; return true; };
        auto mapped = [&](const QPointF &pos) {
            clicks = 0;
            mouse(QEvent::MouseButtonPress, pos);
            mouse(QEvent::MouseButtonRelease, pos);
            v.flushDeferredClick();
            if (clicks != 1)
                return false;
            // The widget pixel under pos must be the frame pixel that was clicked.
            const QRectF img = v.imageRect();
            if (std::abs(clicked.x() - (pos.x() - img.left()) / img.width()) > 1e-6
                    || std::abs(clicked.y() - (pos.y() - img.top()) / img.height()) > 1e-6)
                return false;
            const QRect crop = WebcamPreviewWidget::pointCropRect(wide.size(), clicked, v.guideScale());
            const QImage c = wide.copy(crop);
            const QRgb mid = c.pixel(c.width() / 2, c.height() / 2);
            return std::abs(qRed(mid) - clicked.x() * 255) < 3 && std::abs(qGreen(mid) - clicked.y() * 255) < 3;
        };
        const QPointF probe(301, 101);
        v.setFillMode(true, false);
        const QRectF filled = v.imageRect();
        if (std::abs(filled.width() - 600) > 0.5 || filled.height() < 300)
            failure = u"fill did not fill the panel"_qs;
        else if (!mapped(QPointF(151, 51)) || std::abs(clicked.x() - 0.25) > 0.005)
            failure = u"fill click mapping %1,%2"_qs.arg(clicked.x()).arg(clicked.y());
        if (failure.isEmpty()) {
            const double box = v.guideScale();
            const QPointF anchor(201, 81);
            QPointF before, after;
            v.pointInFrame(anchor, &before);
            for (int i = 0; i < 6; ++i)
                wheel(anchor, Qt::ShiftModifier, 120);
            v.pointInFrame(anchor, &after);
            if (v.viewZoom() < 2.0 || v.guideScale() != box)
                failure = u"shift+wheel zoom %1"_qs.arg(v.viewZoom());
            else if ((before - after).manhattanLength() > 0.002)
                failure = u"zoom did not stay around the cursor"_qs;
            else if (!mapped(QPointF(351, 121)))
                failure = u"zoomed click mapping"_qs;
        }
        if (failure.isEmpty()) {
            QPointF before, after;
            v.pointInFrame(probe, &before);
            mouse(QEvent::MouseButtonPress, probe, Qt::MiddleButton);
            mouse(QEvent::MouseMove, probe + QPointF(-40, 20));
            mouse(QEvent::MouseButtonRelease, probe + QPointF(-40, 20), Qt::MiddleButton);
            v.pointInFrame(probe + QPointF(-40, 20), &after);
            if ((before - after).manhattanLength() > 0.002 || clicks != 1)
                failure = u"middle-drag pan failed"_qs;
            else if (!mapped(probe))
                failure = u"panned click mapping"_qs;
        }
        if (failure.isEmpty()) {
            clicks = 0;
            mouse(QEvent::MouseButtonPress, probe);
            mouse(QEvent::MouseButtonRelease, probe);
            mouse(QEvent::MouseButtonDblClick, probe);
            mouse(QEvent::MouseButtonRelease, probe);
            v.flushDeferredClick();
            if (v.viewZoom() != 1.0 || clicks != 0)
                failure = u"double-click reset failed: zoom %1 clicks %2"_qs.arg(v.viewZoom()).arg(clicks);
        }
    }
    if (failure.isEmpty()) {
        const auto *red = BrickLink::core()->color(5);
        p.showFeedback(QPointF(0.5, 0.5), u"3001"_qs, u"Red"_qs, nullptr, red);
        p.setColorChoices({ WebcamPreviewWidget::FeedbackColorChoice { SavedColor(red), u"Red"_qs, QColor(Qt::red), true } });
        const QPointF at = p.feedbackLayout().swatches.first().center();
        QMouseEvent move(QEvent::MouseMove, at, p.mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&p, &move);
        if (p.feedbackCaption() != u"Red"_qs)
            failure = u"swatch caption did not appear on hover"_qs;
        p.clearFeedback();
        if (failure.isEmpty() && !p.feedbackCaption().isEmpty())
            failure = u"swatch caption stayed"_qs;
    }
    p.setGuideScale(oldScale, true);
    p.setGuideCenter(oldCenter, true);
    p.setPointMode(oldPoint, true);
    if (!failure.isEmpty())
        return say(failure);
    if (report)
        *report = u"ok"_qs;
    return true;
}
#else
bool CockpitInspectorWidget::testScannerGestures(QString *) { return true; }
QString CockpitInspectorWidget::testScannerRoundA(const QString &, bool) { return { }; }
bool CockpitInspectorWidget::testScannerPopupDrag(QString *) { return true; }
bool CockpitInspectorWidget::testScannerPersistentPopup(QString *) { return true; }
bool CockpitInspectorWidget::testWebcamTeardown() { return true; }
bool CockpitInspectorWidget::testScannerAutoAddPolish(QString *) { return true; }
#endif

#if defined(BS_HAS_QT_MULTIMEDIA)
namespace {

const Scanner::Core::DetailedItemMatch *topBoxMatch(const Scanner::Core::DetailedScanResult &result)
{
    const Scanner::Core::DetailedItemMatch *top = nullptr;
    for (const auto &match : result.items) {
        if (match.item && (!top || match.score > top->score))
            top = &match;
    }
    return top;
}

// Catalog colors whose RGB values are this close are treated as the same shade
// for a green-box multi-add. 12 groups Dark Bluish Gray with Dark Gray (about 6)
// and Light Bluish Gray with Light Gray (about 6), and stays below White vs Light
// Gray (about 21), Light Gray vs Dark Gray (about 21) and Black vs Dark Gray (about 36).
constexpr double BoxCatalogColorGroupDeltaE = 12.0;

bool boxCatalogColorsGroup(const BrickLink::Color *a, const BrickLink::Color *b)
{
    if (!a || !b)
        return false;
    if (a == b)
        return true;
    if (!a->color().isValid() || !b->color().isValid())
        return false;
    return View::labDeltaE(a->color(), b->color()) <= BoxCatalogColorGroupDeltaE;
}

const BrickLink::Color *nearestCatalogColor(const QColor &sample)
{
    if (!sample.isValid() || !BrickLink::core())
        return nullptr;
    const BrickLink::Color *best = nullptr;
    double bestDistance = 1e9;
    for (const auto &c : BrickLink::core()->colors()) {
        if (c.id() == 0 || !c.color().isValid())
            continue;
        const double d = View::labDeltaE(sample, c.color());
        if (d < bestDistance) {
            bestDistance = d;
            best = &c;
        }
    }
    return best;
}

// When both blobs were given the same catalog color, a real hue difference still
// means different colors (red vs orange). Lightness is ignored: shadow and glare
// change it. Hue is compared only when both samples have real chroma.
constexpr double BoxPhotoHueSplitDegrees = 8.0;
constexpr double BoxPhotoHueMinChroma = 15.0;

void boxSampleLab(const QColor &c, double &L, double &a, double &b)
{
    auto lin = [](double u) {
        u /= 255.0;
        return (u <= 0.04045) ? (u / 12.92) : std::pow((u + 0.055) / 1.055, 2.4);
    };
    const double r = lin(c.red());
    const double g = lin(c.green());
    const double bl = lin(c.blue());
    const double x = (r * 0.4124564 + g * 0.3575761 + bl * 0.1804375) / 0.95047;
    const double y = (r * 0.2126729 + g * 0.7151522 + bl * 0.0721750);
    const double z = (r * 0.0193339 + g * 0.1191920 + bl * 0.9503041) / 1.08883;
    auto f = [](double t) { return (t > 0.008856) ? std::cbrt(t) : (7.787 * t + 16.0 / 116.0); };
    const double fx = f(x), fy = f(y), fz = f(z);
    L = 116.0 * fy - 16.0;
    a = 500.0 * (fx - fy);
    b = 200.0 * (fy - fz);
}

bool boxPhotoHueDiffers(const QColor &a, const QColor &b)
{
    if (!a.isValid() || !b.isValid())
        return false;
    double l1, a1, b1, l2, a2, b2;
    boxSampleLab(a, l1, a1, b1);
    boxSampleLab(b, l2, a2, b2);
    const double c1 = std::hypot(a1, b1);
    const double c2 = std::hypot(a2, b2);
    if (c1 < BoxPhotoHueMinChroma || c2 < BoxPhotoHueMinChroma)
        return false;
    double h1 = std::atan2(b1, a1) * 180.0 / 3.14159265358979323846;
    double h2 = std::atan2(b2, a2) * 180.0 / 3.14159265358979323846;
    double dh = std::abs(h1 - h2);
    if (dh > 180.0)
        dh = 360.0 - dh;
    return dh >= BoxPhotoHueSplitDegrees;
}

// Photo samples group when they name the same catalog color, or catalog colors
// within BoxCatalogColorGroupDeltaE. If they name the same catalog color, a
// meaningful hue difference still splits them.
bool boxPhotoColorsGroup(const QColor &a, const QColor &b)
{
    if (!a.isValid() || !b.isValid())
        return false;
    const auto *ca = nearestCatalogColor(a);
    const auto *cb = nearestCatalogColor(b);
    if (ca && cb) {
        if (!boxCatalogColorsGroup(ca, cb))
            return false;
        if (ca == cb)
            return !boxPhotoHueDiffers(a, b);
        return true;
    }
    return View::labDeltaE(a, b) <= BoxCatalogColorGroupDeltaE;
}

bool boxAssignedPairGroups(const BrickLink::Color *a, const BrickLink::Color *b,
                           const QColor &photoA, const QColor &photoB)
{
    if (!boxCatalogColorsGroup(a, b))
        return false;
    if (a == b)
        return !boxPhotoHueDiffers(photoA, photoB);
    return true;
}

// Round m: colors only block a brush multi-add when they are clearly different.
// Clearly different means the catalog colors are more than 25 apart in Lab, or both
// samples have real chroma (C* of at least 15) and their hues differ by 15 degrees or more.
// Closer shades, such as Dark Bluish Gray and Dark Gray, add together and are flagged.
constexpr double BoxClearColorDeltaE = 25.0;
constexpr double BoxClearHueDegrees = 15.0;

bool boxSamplesClearlyDiffer(const QColor &a, const QColor &b)
{
    if (!a.isValid() || !b.isValid())
        return false;
    if (View::labDeltaE(a, b) > BoxClearColorDeltaE)
        return true;
    double l1, a1, b1, l2, a2, b2;
    boxSampleLab(a, l1, a1, b1);
    boxSampleLab(b, l2, a2, b2);
    if (std::hypot(a1, b1) < BoxPhotoHueMinChroma || std::hypot(a2, b2) < BoxPhotoHueMinChroma)
        return false;
    double h1 = std::atan2(b1, a1) * 180.0 / 3.14159265358979323846;
    double h2 = std::atan2(b2, a2) * 180.0 / 3.14159265358979323846;
    double dh = std::abs(h1 - h2);
    if (dh > 180.0)
        dh = 360.0 - dh;
    return dh >= BoxClearHueDegrees;
}

bool boxColorsClearlyDiffer(const BrickLink::Color *a, const BrickLink::Color *b)
{
    if (!a || !b || a == b)
        return false;
    if (a->id() == 0 || b->id() == 0)
        return false;
    return boxSamplesClearlyDiffer(a->color(), b->color());
}

// Determine the visible color without letting a color lock hide a different physical color.
const BrickLink::Color *boxBlobColor(const BrickLink::Item *item, const QColor &sample,
                                     const BrickLink::Color *recognized)
{
    ADD_PERF("blob_color");
    if (!item || !BrickLink::core())
        return nullptr;
    if (!item->itemType() || !item->itemType()->hasColors())
        return BrickLink::core()->color(0);
    const auto known = WebcamFeedback::knownColorsOf(item);
    if (known.isEmpty())
        return recognized;
    if (!sample.isValid())
        return nullptr;
    const BrickLink::Color *best = nullptr;
    double bestDistance = 1e9, secondDistance = 1e9;
    for (const auto *c : known) {
        const double d = View::labDeltaE(sample, c->color());
        if (d < bestDistance) {
            secondDistance = bestDistance;
            bestDistance = d;
            best = c;
        } else if (d < secondDistance) {
            secondDistance = d;
        }
    }
    if (!best || bestDistance > 30.0)
        return nullptr;
    if (recognized && known.contains(recognized)) {
        const double dr = View::labDeltaE(sample, recognized->color());
        if (recognized == best || dr <= bestDistance + 5.0)
            return recognized;
        return nullptr;
    }
    return secondDistance - bestDistance >= 5.0 ? best : nullptr;
}

}

// Record why an individual blob produced no usable part. Stored beside scan-scores.csv.
template <typename Crops>
void logEmptyBoxRecognition(const QVector<int> &blobGroups, int group,
                            const QString &reason, const Scanner::Core::DetailedScanResult &result,
                            const Crops &crops)
{
    const int candidates = int(result.items.size() + result.extraAlternates.size());
    bool haveScore = false;
    double topRaw = 0;
    auto consider = [&](const QVector<Scanner::Core::DetailedItemMatch> &matches) {
        for (const auto &match : matches) {
            if (std::isfinite(match.score) && (!haveScore || match.score > topRaw)) {
                topRaw = match.score;
                haveScore = true;
            }
        }
    };
    consider(result.items);
    consider(result.extraAlternates);

    QByteArray data;
    for (int i = 0; i < blobGroups.size(); ++i) {
        if (blobGroups.at(i) != group)
            continue;
        QString line = QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
                + QStringLiteral(" blob_empty blob=") + QString::number(i + 1)
                + QStringLiteral(" group=") + QString::number(group + 1)
                + QStringLiteral(" reason=") + reason;
        if (i < crops.size()) {
            const auto &crop = crops.at(i);
            line += QStringLiteral(" crop_width=") + QString::number(crop.width)
                    + QStringLiteral(" crop_height=") + QString::number(crop.height)
                    + QStringLiteral(" padded=") + QString::number(crop.padded ? 1 : 0)
                    + QStringLiteral(" upscaled=") + QString::number(crop.upscaled ? 1 : 0)
                    + QStringLiteral(" foreground_pixels=") + QString::number(crop.foregroundPixels);
        } else {
            line += QStringLiteral(" crop_width=0 crop_height=0 padded=0 upscaled=0 foreground_pixels=0");
        }
        line += QStringLiteral(" candidates=") + QString::number(candidates)
                + QStringLiteral(" top_raw_score=")
                + (haveScore ? QString::number(topRaw, 'g', 6) : QStringLiteral("none"));
        data += line.toUtf8() + '\n';
    }
    if (data.isEmpty())
        return;
    const QString scores = ScanScores::logPath();
    const QString path = QFileInfo(scores).absolutePath() + QLatin1Char('/')
            + (qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS")
               ? QStringLiteral("scan-empty-blobs.log")
               : QFileInfo(scores).fileName() + QStringLiteral(".empty-blobs.log"));
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.size() > 2 * 1024 * 1024)
        (void) file.open(QIODevice::WriteOnly | QIODevice::Truncate);
    else
        (void) file.open(QIODevice::WriteOnly | QIODevice::Append);
    if (file.isOpen())
        file.write(data);
}

bool CockpitInspectorWidget::beginBoxAnalysis(SingleScan &scan, const Scanner::Core::DetailedScanResult &result)
{
    scan.boxAnalyzed = true;
    if (scan.boxPhoto.isNull() || !scan.webcam || !m_quickAddBar || !m_view)
        return false;

    Scanner::MultiPartSegmenter::Options options;
    options.greenBox = true;
    const auto seg = Scanner::MultiPartSegmenter::segment(scan.boxPhoto, options);
    const int count = int(seg.parts.size());
    const auto *initial = topBoxMatch(result);
    const double threshold = ScanScores::threshold();
    const QString whole = initial && std::isfinite(initial->score)
            ? QString::number(initial->score * 100.0, 'f', 0) : QStringLiteral("unknown");
    auto diagnostic = [&](const QStringList &scores) {
        return QStringLiteral("blobs=%1 split=%2 ignored=%3 whole_score=%4 blob_scores=[%5]")
                .arg(count).arg(seg.splitParts).arg(seg.ignoredBackgroundParts)
                .arg(whole, scores.join(QLatin1Char(',')));
    };
    QStringList unknown;
    for (int i = 0; i < count; ++i)
        unknown.append(QStringLiteral("unknown"));
    scan.boxDiagnostic = diagnostic(unknown);
    scan.boxDecision = count == 0 ? QStringLiteral("single_no_blobs")
                                  : QStringLiteral("single_one_blob");
    if (count < 2) {
        if (result.items.isEmpty())
            scan.boxDecision += QStringLiteral("_not_recognized");
        return false;
    }
    if (result.items.isEmpty()) {
        scan.boxDecision = QStringLiteral("none_not_recognized");
        return false;
    }
    if (!m_quickAddBar->isAutoAddOnScan()) {
        scan.boxNote = tr("%1 seen, added 1 because automatic adding is off").arg(count);
        scan.boxDecision = QStringLiteral("single_auto_add_off");
        return false;
    }
    if (count >= options.maxParts) {
        scan.boxNote = tr("%1 or more seen, added 1 because there are too many parts to count safely").arg(count);
        scan.boxDecision = QStringLiteral("single_too_many_blobs");
        return false;
    }

    QVector<Scanner::BoxSimilarity::Blob> blobs;
    QVector<Scanner::BoxSimilarity::Blob> groups;
    QVector<int> blobGroups;
    bool allColorsClose = true;
    QColor firstColor;
    for (int i = 0; i < count; ++i) {
        auto blob = Scanner::BoxSimilarity::describe(scan.boxPhoto, seg, i);
        if (i == 0)
            firstColor = blob.color;
        else if (!boxPhotoColorsGroup(firstColor, blob.color))
            allColorsClose = false;

        int group = -1;
        for (int g = 0; g < groups.size(); ++g) {
            if (Scanner::BoxSimilarity::similar(groups.at(g), blob)) {
                group = g;
                break;
            }
        }
        if (group < 0) {
            group = int(groups.size());
            groups.append(blob);
        }
        blobGroups.append(group);
        blobs.append(std::move(blob));
    }

    auto batch = std::make_shared<BoxBatch>();
    batch->original = result;
    batch->generation = BrickLink::Database::generation();
    batch->count = count;
    batch->blobGroups = blobGroups;
    batch->guard = int(Scanner::BoxSimilarity::countGuard(scan.boxPhoto, seg, blobs));
    batch->splitParts = seg.splitParts;
    for (const auto &part : std::as_const(seg.parts)) {
        if (part.splitGroup >= 0 && batch->splitParts == 0)
            batch->splitParts = 1;
    }
    batch->recognitions.resize(groups.size());
    for (int i = 0; i < groups.size(); ++i)
        batch->recognitions[i].photoColor = groups.at(i).color;
    for (int i = 0; i < blobs.size(); ++i) {
        const auto &sent = groups.at(blobGroups.at(i));
        BoxCropInfo info;
        info.width = sent.crop.isNull() ? 0 : sent.crop.width();
        info.height = sent.crop.isNull() ? 0 : sent.crop.height();
        info.padded = sent.cropPadded;
        info.upscaled = sent.cropUpscaled;
        info.foregroundPixels = sent.foregroundPixels;
        batch->cropInfo.append(info);
    }

    scan.boxBatch = batch;
    scan.boxAddCount = 1;
    scan.boxNote = QString::number(count);

    if (groups.size() == 1 && allColorsClose && initial && initial->score >= threshold) {
        // Reuse the recognition already made for the box only when every blob closely matches.
        auto &rec = batch->recognitions[0];
        const auto *recognized = result.colors.isEmpty() ? nullptr : result.colors.first().color;
        rec.item = SavedItem(initial->item);
        rec.color = SavedColor(boxBlobColor(initial->item, firstColor, recognized));
        rec.recognizedColor = SavedColor(recognized);
        rec.score = initial->score;
        rec.done = true;
        batch->reused = true;
        completeBoxScan(scan);
        scan = m_completedBoxScan;
        return false;
    }

    if (batch->guard != int(Scanner::BoxSimilarity::CountGuard::Allowed) && groups.size() > 4) {
        scan.boxNote = tr("%1 seen, added 1 because the parts differ in size or shape").arg(count);
        scan.boxDecision = QStringLiteral("single_different_shapes");
        scan.boxBatch.reset();
        return false;
    }
    if (groups.size() > 4) {
        // Too many different-looking parts: don't spend more recognition requests.
        scan.boxNote = tr("%1 seen, added 1 because the parts differ").arg(count);
        scan.boxDecision = QStringLiteral("single_different_parts");
        scan.boxBatch.reset();
        return false;
    }

    // Register every request before any response is processed.
    AddPerf::beginRecognitionWait();
    QVector<uint> ids(groups.size(), 0);
    for (int i = 0; i < groups.size(); ++i) {
        const QImage &crop = groups.at(i).crop;
        ids[i] = m_boxRecognizerForTesting
                ? m_boxRecognizerForTesting(crop)
                : (Scanner::core() ? Scanner::core()->scanDetailed(crop, nullptr, true) : 0);
    }
    bool any = false;
    for (uint id : std::as_const(ids))
        any = any || id != 0;

    for (int i = 0; i < groups.size(); ++i) {
        if (ids[i] == 0) {
            batch->recognitions[i].done = true;
            logEmptyBoxRecognition(batch->blobGroups, i, QStringLiteral("not_started"),
                                   Scanner::Core::DetailedScanResult { }, batch->cropInfo);
        } else {
            batch->requests.append(ids[i]);
            batch->requestIndex.insert(ids[i], i);
        }
    }
    if (!any) {
        completeBoxScan(scan);
        scan = m_completedBoxScan;
        return false;
    }

    scan.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
    for (uint id : std::as_const(batch->requests))
        m_singleWebcamScans.insert(id, scan);
    updateWebcamScanTimeout();
    return true;
}

void CockpitInspectorWidget::completeBoxScan(SingleScan scan)
{
    const auto batch = scan.boxBatch;
    scan.boxAnalyzed = true;
    scan.boxAddCount = 1;
    if (!batch) {
        m_completedBoxScan = scan;
        return;
    }
    const int count = batch->count;
    bool low = false, differ = false, uncertainColor = false;
    bool clearColorSplit = false;
    bool confidentDifferentPart = false;
    // Round o: blobs that name another part, but below the auto threshold.
    bool weakDifferentPart = false;
    const BrickLink::Item *item = nullptr;
    const BrickLink::Color *color = nullptr;
    const double threshold = ScanScores::threshold();
    const bool current = batch->generation == BrickLink::Database::generation();
    const auto *wholeMatch = topBoxMatch(batch->original);
    const double minimumBlob = ScanScores::blobThreshold();
    bool relaxed = current && !batch->timedOut && wholeMatch && std::isfinite(wholeMatch->score)
            && wholeMatch->score >= threshold && minimumBlob < threshold && !batch->recognitions.isEmpty();
    if (relaxed) {
        for (const auto &rec : std::as_const(batch->recognitions)) {
            if (!rec.done || !rec.item.resolve() || !std::isfinite(rec.score)
                    || !(rec.score >= minimumBlob)) {
                relaxed = false;
                break;
            }
        }
    }
    // When every blob is the same part, combine the whole-box score with the average blob score.
    scan.boxPickCount = 1;
    scan.boxPickItem = SavedItem();
    scan.boxPickColor = SavedColor();
    batch->combinedConfidence = -1;
    const BrickLink::Item *agreedItem = nullptr;
    const BrickLink::Color *agreedColor = nullptr;
    bool agreed = current && !batch->timedOut && count >= 2 && !batch->recognitions.isEmpty();
    bool colorsConflict = false;
    bool sameRecognized = agreed;
    const BrickLink::Color *recognizedCommon = nullptr;
    bool photoColorsClose = true;
    bool mixedCatalogColors = false;
    auto validColor = [](const BrickLink::Item *it, const BrickLink::Color *co) {
        return co && (co->id() != 0 || (it && it->itemType() && !it->itemType()->hasColors()));
    };
    if (agreed) {
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            if (!rec.done || !it || !std::isfinite(rec.score)) {
                agreed = false;
                break;
            }
            if (!agreedItem)
                agreedItem = it;
            else if (agreedItem != it) {
                agreed = false;
                break;
            }
            const auto *co = rec.color.resolve();
            if (validColor(it, co)) {
                if (!agreedColor)
                    agreedColor = co;
                else if (!boxCatalogColorsGroup(agreedColor, co))
                    colorsConflict = true;
                else if (agreedColor != co)
                    mixedCatalogColors = true;
            }
            const auto *rc = rec.recognizedColor.resolve();
            if (!validColor(it, rc))
                sameRecognized = false;
            else if (!recognizedCommon)
                recognizedCommon = rc;
            else if (!boxCatalogColorsGroup(recognizedCommon, rc))
                sameRecognized = false;
            else if (recognizedCommon != rc)
                mixedCatalogColors = true;
            const auto &firstRec = batch->recognitions.first();
            const QColor a = firstRec.photoColor;
            const auto *firstAssigned = firstRec.color.resolve();
            const bool assignedGroup = validColor(it, co) && validColor(firstRec.item.resolve(), firstAssigned)
                    && boxAssignedPairGroups(firstAssigned, co, firstRec.photoColor, rec.photoColor);
            if (!assignedGroup && !boxPhotoColorsGroup(a, rec.photoColor))
                photoColorsClose = false;
        }
    }
    bool recognizedColorsAgree = false;
    if (agreed) {
        // A shared recognized color can settle an uncertain shade, but cannot override
        // clearly different colors visible in the photo.
        recognizedColorsAgree = sameRecognized && recognizedCommon && photoColorsClose;
        if (recognizedColorsAgree) {
            for (const auto &rec : std::as_const(batch->recognitions)) {
                if (!rec.photoColor.isValid()
                        || View::labDeltaE(rec.photoColor, recognizedCommon->color()) > 40.0) {
                    recognizedColorsAgree = false;
                    break;
                }
            }
        }
        if (recognizedColorsAgree && !mixedCatalogColors) {
            for (auto &rec : batch->recognitions)
                rec.color = SavedColor(recognizedCommon);
            agreedColor = recognizedCommon;
            colorsConflict = false;
        } else if (recognizedColorsAgree) {
            // Near recognized shades stay grouped, but keep each blob's own color
            // so the highest-confidence blob can supply the lot color.
            colorsConflict = false;
        } else {
            // Distinct colors reported directly by the recognizer are also a real disagreement.
            const BrickLink::Color *firstRecognized = nullptr;
            for (const auto &rec : std::as_const(batch->recognitions)) {
                const auto *co = rec.color.resolve();
                const auto *rc = rec.recognizedColor.resolve();
                const auto *effective = validColor(agreedItem, co) ? co
                        : validColor(agreedItem, rc) ? rc : nullptr;
                if (effective) {
                    if (!firstRecognized)
                        firstRecognized = effective;
                    else if (!boxCatalogColorsGroup(firstRecognized, effective))
                        colorsConflict = true;
                    else if (firstRecognized != effective)
                        mixedCatalogColors = true;
                }
            }
        }

        double sum = 0;
        int n = 0;
        bool blobsValid = true;
        QVector<int> groups = batch->blobGroups;
        if (groups.isEmpty()) {
            for (int i = 0; i < batch->recognitions.size(); ++i)
                groups.append(i);
        }
        for (int g : std::as_const(groups)) {
            if (g < 0 || g >= batch->recognitions.size()) {
                blobsValid = false;
                break;
            }
            const double score = batch->recognitions.at(g).score;
            sum += score;
            ++n;
            if (!(score >= minimumBlob))
                blobsValid = false;
        }
        if (n > 0) {
            double combined = sum / n;
            if (wholeMatch && wholeMatch->item == agreedItem && std::isfinite(wholeMatch->score))
                combined = std::max(combined, wholeMatch->score);
            batch->combinedConfidence = combined;
            if (blobsValid && combined >= threshold && minimumBlob <= threshold)
                relaxed = true;
        }

        using Guard = Scanner::BoxSimilarity::CountGuard;
        const bool safeCount = batch->splitParts == 0 || Guard(batch->guard) == Guard::Allowed;
        // If the recognizer did not give a common color, clearly different photo colors
        // still indicate different physical colors.
        if (safeCount && !colorsConflict && (photoColorsClose || recognizedColorsAgree)) {
            scan.boxPickCount = count;
            scan.boxPickItem = SavedItem(agreedItem);
            scan.boxPickColor = SavedColor(agreedColor);
        }
    } else {
        recognizedColorsAgree = false;
    }
    const double required = relaxed ? minimumBlob : threshold;
    batch->relaxedConfidence = false;

    // Round o: compare every blob with one reference part, so the blob order cannot
    // change the result. The reference is the confident whole-box part; otherwise it
    // is the part named by the most confident blob (ties keep the earlier blob).
    const BrickLink::Item *referenceItem = nullptr;
    if (wholeMatch && wholeMatch->item && std::isfinite(wholeMatch->score) && wholeMatch->score >= threshold) {
        referenceItem = wholeMatch->item;
    } else {
        double bestScore = -1;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            if (rec.done && it && std::isfinite(rec.score) && rec.score > bestScore) {
                bestScore = rec.score;
                referenceItem = it;
            }
        }
    }

    if (!current) {
        low = true;
    } else {
        // Normal auto-add accepts a confident part even when its exact catalog shade
        // is uncertain. Use the same correction-friendly choice only if every visible
        // blob has the same color and every blob is confidently the same part.
        bool shareColor = !batch->recognitions.isEmpty();
        bool missingColor = false;
        const BrickLink::Item *sharedItem = nullptr;
        const BrickLink::Color *sharedColor = nullptr;
        QColor firstPhoto;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            const auto *co = rec.color.resolve();
            if (!rec.done || !it || !std::isfinite(rec.score) || !(rec.score >= required)
                    || !rec.photoColor.isValid()) {
                shareColor = false;
                break;
            }
            if (!sharedItem) {
                sharedItem = it;
                firstPhoto = rec.photoColor;
            } else if (sharedItem != it || !boxPhotoColorsGroup(firstPhoto, rec.photoColor)) {
                shareColor = false;
                break;
            }
            if (!co)
                missingColor = true;
            else if (!sharedColor)
                sharedColor = co;
            else if (!boxCatalogColorsGroup(sharedColor, co)) {
                shareColor = false;
                break;
            } else if (sharedColor != co) {
                mixedCatalogColors = true;
            }
        }
        if (shareColor && missingColor && sharedItem) {
            const Scanner::Core::DetailedItemMatch *initial = topBoxMatch(batch->original);
            const bool combinedConfident = agreed && agreedItem == sharedItem
                    && batch->combinedConfidence >= threshold;
            if ((initial && initial->item == sharedItem && initial->score >= threshold)
                    || (combinedConfident && !(initial && initial->item != sharedItem
                                               && initial->score >= threshold))) {
                if (!sharedColor) {
                    const auto *recognized = batch->original.colors.isEmpty()
                            ? nullptr : batch->original.colors.first().color;
                    const QImage crop = Scanner::Core::cropPhotoToBoundingBox(scan.photo, batch->original.boundingBox);
                    sharedColor = WebcamFeedback::decisiveColor(m_view, sharedItem, crop, recognized);
                    const auto ranked = WebcamFeedback::rankedKnownColors(sharedItem, crop);
                    if (!sharedColor && m_view && m_view->isColorLockEnabled()
                            && ranked.contains(m_view->lockedColor()))
                        sharedColor = m_view->lockedColor();
                    if (!sharedColor && recognized && recognized->id() != 0 && ranked.contains(recognized)) {
                        // Accept the recognizer's color if it is reasonably consistent
                        // with the actual pixels; don't hide a visibly different color.
                        if (View::labDeltaE(firstPhoto, recognized->color()) <= 40.0)
                            sharedColor = recognized;
                    }
                    if (!sharedColor) {
                        const auto known = WebcamFeedback::knownColorsOf(sharedItem);
                        double best = 1e9;
                        for (const auto *c : known) {
                            const double d = View::labDeltaE(firstPhoto, c->color());
                            if (d < best) {
                                best = d;
                                sharedColor = c;
                            }
                        }
                        // Only resolve ambiguous neighbouring shades, not a distant color.
                        if (best > 40.0)
                            sharedColor = nullptr;
                    }
                }
                if (sharedColor) {
                    for (auto &rec : batch->recognitions)
                        rec.color = SavedColor(sharedColor);
                }
            }
        }

        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            const auto *co = rec.color.resolve();
            if (!rec.done || !it || !std::isfinite(rec.score) || !(rec.score >= required)) {
                low = true;
                continue;
            }
            if (!co) {
                low = true;
                uncertainColor = true;
                continue;
            }
            if (!item) {
                item = it;
                color = co;
            } else if (referenceItem ? it != referenceItem : it != item) {
                // Round m: a blob named as another part blocks only when it is confident.
                if (rec.score >= threshold) {
                    differ = true;
                    confidentDifferentPart = true;
                } else {
                    weakDifferentPart = true;
                }
            } else if (boxColorsClearlyDiffer(color, co)) {
                differ = true;
                clearColorSplit = true;
            } else if (co != color || !boxCatalogColorsGroup(color, co)) {
                mixedCatalogColors = true;
            }
        }
        for (int i = 1; i < batch->recognitions.size(); ++i) {
            const auto &firstRec = batch->recognitions.first();
            const auto &rec = batch->recognitions.at(i);
            const auto *firstAssigned = firstRec.color.resolve();
            const auto *assigned = rec.color.resolve();
            const bool assignedGroup = firstAssigned && assigned && firstAssigned->id() != 0 && assigned->id() != 0
                    && boxAssignedPairGroups(firstAssigned, assigned, firstRec.photoColor, rec.photoColor);
            if (!assignedGroup && !boxPhotoColorsGroup(firstRec.photoColor, rec.photoColor)
                    && !recognizedColorsAgree) {
                // Round m: near shades are flagged, not blocked.
                if (boxSamplesClearlyDiffer(firstRec.photoColor, rec.photoColor)
                        || boxColorsClearlyDiffer(firstAssigned, assigned)) {
                    differ = true;
                    clearColorSplit = true;
                } else {
                    mixedCatalogColors = true;
                }
            }
        }
        if (referenceItem) {
            for (const auto &rec : std::as_const(batch->recognitions)) {
                const auto *it = rec.item.resolve();
                if (!rec.done || !it || it == referenceItem || !std::isfinite(rec.score))
                    continue;
                if (rec.score >= threshold) {
                    differ = true;
                    confidentDifferentPart = true;
                } else {
                    weakDifferentPart = true;
                }
            }
        }
        const auto *initial = topBoxMatch(batch->original);
        if (initial && item && initial->item != item && initial->score >= threshold
                && !(referenceItem && item == referenceItem))
            differ = true;
        if (m_view && m_view->isColorLockEnabled() && color && color != m_view->lockedColor())
            differ = true;
    }

    QStringList scores;
    QStringList parts;
    for (int group : std::as_const(batch->blobGroups)) {
        if (group < 0 || group >= batch->recognitions.size()) {
            scores.append(QStringLiteral("unknown"));
            continue;
        }
        const auto &rec = batch->recognitions.at(group);
        scores.append(rec.done && std::isfinite(rec.score)
                      ? QString::number(rec.score * 100.0, 'f', 0) : QStringLiteral("unknown"));
        if (current) {
            const QString id = ScanScores::partId(rec.item.resolve());
            parts.append(id.isEmpty() ? QStringLiteral("unknown") : id);
        }
    }
    const int at = int(scan.boxDiagnostic.indexOf(QStringLiteral("blob_scores=")));
    if (at >= 0)
        scan.boxDiagnostic.truncate(at);
    scan.boxDiagnostic += QStringLiteral("blob_scores=[") + scores.join(QLatin1Char(','))
            + QStringLiteral("] blob_parts=[") + parts.join(QLatin1Char(','))
            + QStringLiteral("] recognition=") + (batch->reused ? QStringLiteral("whole") : QStringLiteral("blobs"));

    using Guard = Scanner::BoxSimilarity::CountGuard;
    Guard guard = Guard(batch->guard);
    bool shapeOverridden = false;
    if (current && batch->splitParts == 0) {
        // Report different recognized parts even when their individual scores are lower.
        const BrickLink::Item *seenItem = nullptr;
        const BrickLink::Color *seenColor = nullptr;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            const auto *co = rec.color.resolve();
            if (!it)
                continue;
            if (!seenItem) {
                seenItem = it;
                seenColor = co;
            } else if (referenceItem ? it != referenceItem : seenItem != it) {
                // Round m: a blob named as another part blocks only when it is confident.
                if (std::isfinite(rec.score) && rec.score >= threshold) {
                    differ = true;
                    confidentDifferentPart = true;
                } else {
                    weakDifferentPart = true;
                }
            } else if (seenColor && co && boxColorsClearlyDiffer(seenColor, co)) {
                differ = true;
                clearColorSplit = true;
            } else if (seenColor && co && (seenColor != co || !boxCatalogColorsGroup(seenColor, co))) {
                mixedCatalogColors = true;
            }
        }
    }
    if (batch->splitParts == 0 && guard != Guard::Allowed) {
        // Perspective, shadows and rotation can change the outline of naturally separate parts.
        // The strict shape guard remains in force for blobs created by splitting touching parts.
        shapeOverridden = !low && !differ && item && color
                && !batch->timedOut;
        if (shapeOverridden || guard != Guard::Cut || differ || low)
            guard = Guard::Allowed;
        // Round o: a shape or size guard blocks when the blobs name different parts,
        // even if those blobs are below the auto threshold.
        const bool wholeBoxConfident = wholeMatch && wholeMatch->item && std::isfinite(wholeMatch->score)
                && wholeMatch->score >= threshold;
        if (weakDifferentPart && !confidentDifferentPart && wholeBoxConfident
                && (Guard(batch->guard) == Guard::Shape || Guard(batch->guard) == Guard::Size)) {
            shapeOverridden = false;
            guard = Guard(batch->guard);
        }
    }
    // Fallback: the whole box is confident and the blobs look alike, but blob
    // recognition was weak, empty, or left the color uncertain.
    bool wholeBoxFallback = false;
    // Round m: also runs when a weak blob named another part, and accepts blobs of any score.
    if ((low || differ || uncertainColor || !item || !color) && !confidentDifferentPart
            && current && !batch->timedOut && count >= 2
            && wholeMatch && wholeMatch->item && std::isfinite(wholeMatch->score)
            && wholeMatch->score >= threshold
            && Guard(batch->guard) == Guard::Allowed
            && (batch->splitParts == 0 || Guard(batch->guard) == Guard::Allowed)) {
        const BrickLink::Item *wholeItem = wholeMatch->item;
        bool confidentDifferent = false;
        bool colorsOk = true;
        const BrickLink::Color *firstAssigned = nullptr;
        QColor firstPhoto;
        bool havePhoto = false;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *it = rec.item.resolve();
            if (it && it != wholeItem && std::isfinite(rec.score) && rec.score >= threshold)
                confidentDifferent = true;
            const auto *co = rec.color.resolve();
            if (co && co->id() != 0) {
                if (!firstAssigned)
                    firstAssigned = co;
                else if (boxColorsClearlyDiffer(firstAssigned, co))
                    colorsOk = false;
            }
            if (rec.photoColor.isValid()) {
                if (!havePhoto) {
                    firstPhoto = rec.photoColor;
                    havePhoto = true;
                } else if (boxSamplesClearlyDiffer(firstPhoto, rec.photoColor)) {
                    colorsOk = false;
                }
            }
        }
        const auto *wholeColor = batch->original.colors.isEmpty() ? nullptr : batch->original.colors.first().color;
        if (m_view && m_view->isColorLockEnabled() && wholeColor != m_view->lockedColor())
            colorsOk = false;
        if (!colorsOk)
            clearColorSplit = true;
        if (!confidentDifferent && colorsOk && wholeColor && wholeColor->id() != 0) {
            item = wholeItem;
            color = wholeColor;
            low = false;
            differ = false;
            uncertainColor = false;
            wholeBoxFallback = true;
            scan.boxColorUncertain = true;
            guard = Guard::Allowed;
        }
    }
    // Round o: if the blobs disagree about the part, add the reference part.
    if (weakDifferentPart && !confidentDifferentPart && referenceItem && item && item != referenceItem
            && wholeMatch && wholeMatch->item == referenceItem) {
        const auto *wholeColor = batch->original.colors.isEmpty() ? nullptr : batch->original.colors.first().color;
        item = referenceItem;
        if (wholeColor && wholeColor->id() != 0)
            color = wholeColor;
    }
    if (!low && !differ && item && color && count >= 2 && guard == Guard::Allowed) {
        bool usedRelaxed = false;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            if (rec.score < threshold)
                usedRelaxed = true;
        }
        batch->relaxedConfidence = usedRelaxed;
        if (mixedCatalogColors) {
            const BrickLink::Color *bestColor = nullptr;
            double bestScore = -1;
            for (const auto &rec : std::as_const(batch->recognitions)) {
                const auto *co = rec.color.resolve();
                if (!co || co->id() == 0 || !std::isfinite(rec.score))
                    continue;
                if (!bestColor || rec.score > bestScore) {
                    bestColor = co;
                    bestScore = rec.score;
                }
            }
            if (bestColor)
                color = bestColor;
            scan.boxColorUncertain = true;
        }
        scan.boxAddCount = count;
        scan.boxItem = SavedItem(item);
        scan.boxColor = SavedColor(color);
        scan.boxNote.clear();
        scan.boxDecision = QStringLiteral("add_%1").arg(count);
        if (weakDifferentPart)
            scan.boxColorUncertain = true;
        if (wholeBoxFallback)
            scan.boxDecision += QStringLiteral("_whole_box_fallback");
        else if (shapeOverridden && usedRelaxed)
            scan.boxDecision += QStringLiteral("_separate_same_part_relaxed_confidence");
        else if (shapeOverridden)
            scan.boxDecision += QStringLiteral("_separate_same_part");
        else if (batch->combinedConfidence >= threshold && wholeMatch
                 && wholeMatch->score < threshold && usedRelaxed)
            scan.boxDecision += QStringLiteral("_average_confidence");
        else if (usedRelaxed)
            scan.boxDecision += QStringLiteral("_relaxed_confidence");
    } else if (batch->timedOut) {
        scan.boxNote = tr("%1 seen, added 1 because recognition timed out").arg(count);
        scan.boxDecision = QStringLiteral("single_timeout");
    } else if (guard == Guard::Cut) {
        scan.boxNote = tr("%1 seen, added 1 because the regions may be pieces of one part").arg(count);
        scan.boxDecision = QStringLiteral("single_uncertain_split");
    } else if (differ) {
        scan.boxNote = tr("%1 seen, added 1 because the parts or colors differ").arg(count);
        scan.boxDecision = QStringLiteral("single_different_parts");
    } else if (guard == Guard::Size || guard == Guard::Shape) {
        scan.boxNote = tr("%1 seen, added 1 because the parts differ in size or shape").arg(count);
        scan.boxDecision = guard == Guard::Size ? QStringLiteral("single_different_sizes")
                                                : QStringLiteral("single_different_shapes");
    } else if (!current) {
        scan.boxNote = tr("%1 seen, added 1 because the catalog changed").arg(count);
        scan.boxDecision = QStringLiteral("single_catalog_changed");
    } else if (uncertainColor) {
        scan.boxNote = tr("%1 seen, added 1 because the color is uncertain").arg(count);
        scan.boxDecision = QStringLiteral("single_uncertain_color");
    } else {
        const bool wholeConfident = (wholeMatch && std::isfinite(wholeMatch->score)
                && wholeMatch->score >= threshold) || batch->combinedConfidence >= threshold;
        scan.boxNote = tr("%1 seen, added 1 because not all parts reached %2 confidence")
                .arg(count).arg(ScanScores::percent(wholeConfident ? minimumBlob : threshold));
        scan.boxDecision = wholeConfident ? QStringLiteral("single_low_confidence")
                                          : QStringLiteral("single_whole_low_confidence");
    }
    if (mixedCatalogColors && scan.boxPickCount > 1) {
        const BrickLink::Color *bestColor = nullptr;
        double bestScore = -1;
        for (const auto &rec : std::as_const(batch->recognitions)) {
            const auto *co = rec.color.resolve();
            if (!co || co->id() == 0 || !std::isfinite(rec.score))
                continue;
            if (!bestColor || rec.score > bestScore) {
                bestColor = co;
                bestScore = rec.score;
            }
        }
        if (bestColor)
            scan.boxPickColor = SavedColor(bestColor);
        scan.boxColorUncertain = true;
    }
    {
        QString guardName = QStringLiteral("ok");
        if (scan.boxAddCount < 2) {
            if (guard != Guard::Allowed && weakDifferentPart && !confidentDifferentPart && !clearColorSplit)
                guardName = QStringLiteral("shape");
            else if (confidentDifferentPart || (differ && !clearColorSplit))
                guardName = QStringLiteral("different_part");
            else if (clearColorSplit)
                guardName = QStringLiteral("color");
            else if (guard != Guard::Allowed)
                guardName = QStringLiteral("shape");
            else if (scan.boxDecision == QStringLiteral("single_different_shapes")
                     || scan.boxDecision == QStringLiteral("single_different_sizes"))
                guardName = QStringLiteral("shape");
        }
        scan.boxDiagnostic += QStringLiteral(" guard=") + guardName;
    }
    m_completedBoxScan = scan;
}

void CockpitInspectorWidget::finishBoxRequest(uint scanId, const Scanner::Core::DetailedScanResult &result)
{
    if (!m_singleWebcamScans.contains(scanId))
        return;
    SingleScan scan = m_singleWebcamScans.take(scanId);
    auto batch = scan.boxBatch;
    if (!batch)
        return;
    const int index = batch->requestIndex.value(scanId, -1);
    if (index >= 0 && index < batch->recognitions.size()) {
        auto &rec = batch->recognitions[index];
        rec.done = true;
        if (batch->generation != BrickLink::Database::generation()) {
            logEmptyBoxRecognition(batch->blobGroups, index, QStringLiteral("catalog_changed"),
                                   result, batch->cropInfo);
        } else if (!topBoxMatch(result)) {
            logEmptyBoxRecognition(batch->blobGroups, index,
                                   batch->failedRequest ? QStringLiteral("request_failed")
                                                        : QStringLiteral("no_match"),
                                   result, batch->cropInfo);
        }
        batch->failedRequest = false;
        if (batch->generation == BrickLink::Database::generation()) {
            if (const auto *top = topBoxMatch(result)) {
                const auto *recognized = result.colors.isEmpty() ? nullptr : result.colors.first().color;
                rec.item = SavedItem(top->item);
                rec.color = SavedColor(boxBlobColor(top->item, rec.photoColor, recognized));
                rec.recognizedColor = SavedColor(recognized);
                rec.score = top->score;
            }
        }
    }
    for (const auto &rec : std::as_const(batch->recognitions)) {
        if (!rec.done)
            return;
    }
    for (uint id : std::as_const(batch->requests))
        m_singleWebcamScans.remove(id);
    completeBoxScan(scan);
    resumeBoxScan(m_completedBoxScan);
}

void CockpitInspectorWidget::resumeBoxScan(SingleScan scan)
{
    AddPerf::endRecognitionWait();
    updateWebcamScanTimeout();
    if (m_destroying)
        return;
    if (!scan.boxBatch || scan.boxBatch->generation != BrickLink::Database::generation()) {
        resetShutterBadge();
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("The catalog changed during the scan — scan again."));
        return;
    }
    Scanner::Core::DetailedScanResult result = scan.boxBatch->original;
    if (scan.boxAddCount > 1) {
        const auto *item = scan.boxItem.resolve();
        const auto *color = scan.boxColor.resolve();
        if (item && color) {
            double score = 1.0;
            if (scan.boxBatch->relaxedConfidence) {
                // The combined confidence met the auto-add threshold; each blob met the lower limit.
                const auto *whole = topBoxMatch(result);
                score = whole && whole->item == item ? whole->score : 0.0;
                if (scan.boxBatch->combinedConfidence >= ScanScores::threshold())
                    score = std::max(score, scan.boxBatch->combinedConfidence);
            } else {
                for (const auto &rec : std::as_const(scan.boxBatch->recognitions))
                    score = std::min(score, rec.score);
            }
            QVector<Scanner::Core::DetailedItemMatch> items;
            Scanner::Core::DetailedItemMatch first {};
            first.item = item;
            first.score = score;
            items.append(first);
            for (const auto &match : std::as_const(result.items)) {
                if (match.item && match.item != item)
                    items.append(match);
            }
            result.items = items;
            Scanner::Core::DetailedColorMatch c {};
            c.color = color;
            c.score = 1.0;
            result.colors = { c };
        }
    }
    scan.boxBatch.reset();
    // Use a local synthetic id only to re-enter the normal completion path.
    uint replay = 0xffff0000u;
    while (m_singleWebcamScans.contains(replay))
        --replay;
    m_singleWebcamScans.insert(replay, scan);
    onDetailedScanFinished(replay, result);
}
#endif

void CockpitInspectorWidget::onDetailedScanFinished(uint scanId, const Scanner::Core::DetailedScanResult &result)
{
    if (isDatabaseResetting()) {
        onDetailedScanFailed(scanId, tr("Database update in progress — try again"));
        return;
    }
#if defined(BS_HAS_QT_MULTIMEDIA)
    if (m_singleWebcamScans.contains(scanId) && m_singleWebcamScans.value(scanId).boxBatch) {
        finishBoxRequest(scanId, result);
        return;
    }
    if (m_singleWebcamScans.contains(scanId)) {
        SingleScan scan = m_singleWebcamScans.take(scanId);
        if ((result.items.isEmpty() || !result.items.constFirst().item)
                && !scan.fullFrame.isNull() && !scan.retried && Scanner::core()) {
            const uint retryId = Scanner::core()->scanDetailed(scan.fullFrame, nullptr, true);
            if (retryId) {
                SingleScan retry = scan;
                retry.photo = scan.fullFrame;
                retry.fullFrame = QImage();
                retry.retried = true;
                retry.point = false;
                retry.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
                m_singleWebcamScans.insert(retryId, retry);
                updateWebcamScanTimeout();
                if (m_webcamStatusLabel)
                    m_webcamStatusLabel->setText(tr("No match in the box, checking the whole picture..."));
                return;
            }
        }
        resetShutterBadge();
        updateWebcamScanTimeout();
        if (!m_quickAddBar) {
            if (m_webcamStatusLabel)
                m_webcamStatusLabel->setText(tr("Scan error: the part input panel is not available."));
            return;
        }
        QVector<QuickAddBar::ScanCandidate> cands;
        const BrickLink::Color *color = (!result.colors.isEmpty()) ? result.colors.constFirst().color : nullptr;
        const int maxC = std::min(5, static_cast<int>(result.items.size()));
        for (int i = 0; i < maxC; ++i) {
            if (result.items.at(i).item)
                cands.append(QuickAddBar::ScanCandidate { result.items.at(i).item, color, result.items.at(i).score });
        }
        if (scan.webcam) {
            if (cands.isEmpty()) {
                for (const auto &match : result.items) {
                    if (match.item)
                        cands.append(QuickAddBar::ScanCandidate { match.item, color, match.score });
                    if (cands.size() >= 3)
                        break;
                }
            }
        }
        if (s_drawerPreviewClick) {
            if (m_webcamStatusLabel)
                m_webcamStatusLabel->setText(tr("Scanning for a drawer code — no part added."));
            return;
        }
        AddPerf::endRecognitionWait();
        if (!scan.boxAnalyzed && !scan.boxPhoto.isNull()) {
            if (beginBoxAnalysis(scan, result))
                return;
            if (scan.boxAddCount > 1 && scan.boxBatch) {
                resumeBoxScan(scan);
                return;
            }
            scan.boxBatch.reset();
        }
        const QImage cropPhoto = Scanner::Core::cropPhotoToBoundingBox(scan.photo, result.boundingBox);
        SingleScan loggedScan = scan;
        loggedScan.scoreLog = ScanScores::begin(cands, scan.webcam ? u"webcam"_qs : u"photo"_qs,
                                               cands.isEmpty() ? u"not_recognized"_qs : u"scan"_qs);
        ScanScores::boxDecision(loggedScan.scoreLog, loggedScan.boxDiagnostic, loggedScan.boxDecision);
        QString status;
        if (cands.isEmpty()) {
            status = tr("Not recognized — try repositioning the part.");
            if (scan.webcam && m_webcamPreview) {
                if (auto *fb = webcamFeedback(this))
                    fb->scanNotRecognized();
                m_webcamPreview->showFeedback(scan.location, QString(), QString(), nullptr, nullptr);
            }
            ScanScores::Scope logScope(loggedScan.scoreLog);
            m_quickAddBar->applyScannedCandidates(cands, cropPhoto, scan.target);
        } else {
            status = tr("Matched %1 (%2%)").arg(QString::fromLatin1(cands.first().item->id()))
                                          .arg(qBound(0, qRound(cands.first().score * 100.0), 100));
            QVector<WebcamScanCandidate> saved;
            for (const auto &c : std::as_const(cands))
                saved.append({ SavedItem(c.item), SavedColor(c.color), c.score });

            auto *fb = scan.webcam ? webcamFeedback(this) : nullptr;
            int topIndex = 0;
            for (int i = 1; i < cands.size(); ++i) {
                if (cands.at(i).score > cands.at(topIndex).score)
                    topIndex = i;
            }
            const bool highConfidence = fb && m_view && m_quickAddBar->isAutoAddOnScan()
                    && cands.at(topIndex).score >= ScanScores::threshold();
            const BrickLink::Color *confidentColor = highConfidence
                    ? WebcamFeedback::decisiveColor(m_view, cands.at(topIndex).item, cropPhoto, color) : nullptr;
            if (highConfidence && !confidentColor) {
                // The part match alone decides whether to add. An uncertain color is
                // still available to correct in the added-part popup.
                const auto *item = cands.at(topIndex).item;
                const auto ranked = WebcamFeedback::rankedKnownColors(item, cropPhoto);
                if (m_view->isColorLockEnabled() && m_view->lockedColor()
                        && ranked.contains(m_view->lockedColor()))
                    confidentColor = m_view->lockedColor();
                else if (color && color->id() != 0 && ranked.contains(color))
                    confidentColor = color;
                else if (!ranked.isEmpty())
                    confidentColor = ranked.first();
                else if (BrickLink::core())
                    confidentColor = BrickLink::core()->color(0);
            }
            if (loggedScan.boxAddCount > 1) {
                const auto *boxItem = loggedScan.boxItem.resolve();
                const auto *boxColor = loggedScan.boxColor.resolve();
                if (highConfidence && boxItem && boxColor && cands.at(topIndex).item == boxItem
                        && cands.at(topIndex).score >= ScanScores::threshold()) {
                    confidentColor = boxColor;
                } else {
                    loggedScan.boxNote = tr("%1 seen, added 1 because the final match is not certain")
                            .arg(loggedScan.boxAddCount);
                    loggedScan.boxAddCount = 1;
                    loggedScan.boxDecision = QStringLiteral("single_final_match_uncertain");
                    ScanScores::boxDecision(loggedScan.scoreLog, loggedScan.boxDiagnostic, loggedScan.boxDecision);
                }
            }
            if (confidentColor) {
                fb->parkChoices();
                QVector<WebcamFeedback::SavedAutoCandidate> alternatives;
                QVector<Scanner::Core::DetailedItemMatch> all = result.items;
                all += result.extraAlternates;
                std::stable_sort(all.begin(), all.end(), [](const Scanner::Core::DetailedItemMatch &a,
                                                          const Scanner::Core::DetailedItemMatch &b) {
                    return a.score > b.score;
                });
                for (const auto &match : std::as_const(all)) {
                    if (!match.item)
                        continue;
                    bool duplicate = false;
                    for (const auto &a : std::as_const(alternatives))
                        duplicate = duplicate || a.item.resolve() == match.item;
                    if (!duplicate)
                        alternatives.append({ SavedItem(match.item), match.score });
                    if (alternatives.size() >= 16)
                        break;
                }
                s_confidentScanPending = true;
                s_confidentCandidates = alternatives;
                QPointer<CockpitInspectorWidget> self(this);
                const QVector<WebcamScanCandidate> one {
                    { SavedItem(cands.at(topIndex).item), SavedColor(confidentColor), cands.at(topIndex).score }
                };
                status = applyWebcamScanResult(loggedScan, one, cropPhoto, true);
                if (!self)
                    return;
                s_confidentScanPending = false;
                s_confidentCandidates.clear();
                if (m_webcamStatusLabel)
                    m_webcamStatusLabel->setText(status);
                return;
            }
            if (fb && ((m_quickAddBar->isAutoAddOnScan()
            && !(cands.at(topIndex).score >= ScanScores::threshold()))
           || (!m_quickAddBar->isAutoAddOnScan() && cands.first().score < WebcamUncertainThreshold)
           || (highConfidence && !confidentColor))) {
                // Keep additional real recognition results for an explicitly enlarged choice popup.
                for (int i = maxC; i < result.items.size() && saved.size() < 16; ++i) {
                    if (result.items.at(i).item)
                        saved.append({ SavedItem(result.items.at(i).item), SavedColor(color), result.items.at(i).score });
                }
                // Keep the highest-scoring candidates for an explicit choice.
                std::stable_sort(saved.begin(), saved.end(), [](const WebcamScanCandidate &a, const WebcamScanCandidate &b) {
                    return a.score > b.score;
                });
                QVector<WebcamScanCandidate> unique;
                for (const auto &c : std::as_const(saved)) {
                    const auto *ci = c.item.resolve();
                    if (!ci)
                        continue;
                    const auto *cc = c.color.resolve();
                    bool dup = false;
                    for (const auto &u : std::as_const(unique)) {
                        if (u.item.resolve() == ci && u.color.resolve() == cc) {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup)
                        unique.append(c);
                    if (unique.size() >= 16)
                        break;
                }
                saved = unique;
                QVector<QuickAddBar::ScanCandidate> choices;
                for (const auto &c : std::as_const(saved))
                    choices.append(QuickAddBar::ScanCandidate { c.item.resolve(), c.color.resolve(), c.score });
                m_webcamPointHintItem.clear();
                if (saved.isEmpty()) {
                    fb->scanNotRecognized();
                    status = tr("Not recognized — try repositioning the part.");
                    if (m_webcamPreview)
                        m_webcamPreview->showFeedback(scan.location, QString(), QString(), nullptr, nullptr);
                    View::playFeedbackTone(View::FeedbackTone::NotRecognized);
                } else {
                if (m_webcamPreview)
                    m_webcamPreview->setFeedbackStrokeArea(scan.scanArea);
                if (auto *entry = ScanScores::find(loggedScan.scoreLog)) {
                    entry->action = u"pick"_qs;
                    ScanScores::write(*entry);
                }
                fb->m_pickBox = true;
                fb->m_pickBoxCount = 1;
                fb->m_pickBoxNote = loggedScan.boxNote;
                fb->showChoices(choices, scan.location, [this, scan = loggedScan, saved, cropPhoto](int index) {
                    if (m_destroying || isDatabaseResetting() || index < 0 || index >= saved.size())
                        return;
                    if (!saved.at(index).item.resolve() || !m_quickAddBar)
                        return;
                    auto picked = saved.at(index);
                    if (auto *feedback = webcamFeedback(m_webcamPreview);
                        feedback && feedback->m_hasPickedChoiceColor && picked.item.resolve()) {
                        const auto *color = feedback->m_pickedChoiceColor.resolve();
                        if (color && picked.item.resolve()->knownColors().contains(color))
                            picked.color = SavedColor(color);
                    }
                    ScanScores::choose(scan.scoreLog, picked.item.resolve(), picked.color.resolve());
                    SingleScan confirmed = scan;
                    const auto *pickItem = picked.item.resolve();
                    if (confirmed.boxPickCount > 1 && pickItem && confirmed.boxPickItem.resolve() == pickItem) {
                        auto *pickColor = picked.color.resolve();
                        if (!pickColor || (pickColor->id() == 0 && pickItem->itemType()
                                           && pickItem->itemType()->hasColors())) {
                            pickColor = m_view && m_view->isColorLockEnabled()
                                    ? m_view->lockedColor() : confirmed.boxPickColor.resolve();
                            if (pickColor)
                                picked.color = SavedColor(pickColor);
                        }
                        if (pickColor) {
                            confirmed.boxAddCount = confirmed.boxPickCount;
                            confirmed.boxItem = SavedItem(pickItem);
                            confirmed.boxColor = SavedColor(pickColor);
                            confirmed.boxNote.clear();
                            confirmed.boxConfirmedPick = true;
                            confirmed.boxDecision = QStringLiteral("add_%1_confirmed_pick").arg(confirmed.boxAddCount);
                            ScanScores::boxDecision(confirmed.scoreLog, confirmed.boxDiagnostic,
                                                    confirmed.boxDecision);
                        }
                    }
                    const QString chosenStatus = applyWebcamScanResult(confirmed, { picked }, cropPhoto, true);
                    if (m_webcamStatusLabel)
                        m_webcamStatusLabel->setText(chosenStatus);
                }, false, cropPhoto);
                fb->m_pickBox = false;
                fb->m_pickBoxNote.clear();
                status = saved.size() <= 1
                        ? tr("Not sure — choose this part (1).")
                        : tr("Not sure — choose a part (1–%1).").arg(saved.size());
                }
            } else {
                if (fb)
                    fb->parkChoices();
                QPointer<CockpitInspectorWidget> self(this);
                status = applyWebcamScanResult(loggedScan, saved, cropPhoto, false);
                if (!self)
                    return;
            }
        }
        if (loggedScan.boxAddCount > 1 && !status.contains(tr("×%1").arg(loggedScan.boxAddCount)))
            status += tr(" ×%1").arg(loggedScan.boxAddCount);
        if (!loggedScan.boxNote.isEmpty() && !status.contains(loggedScan.boxNote))
            status += u" — "_qs + loggedScan.boxNote;
        if (m_webcamStatusLabel) {
            if (cands.isEmpty())
                View::playFeedbackTone(View::FeedbackTone::NotRecognized);
            m_webcamStatusLabel->setText(status);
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
            if (entry.score >= ScanScores::threshold())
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
    if (m_singleWebcamScans.contains(scanId) && m_singleWebcamScans.value(scanId).boxBatch) {
        m_singleWebcamScans.value(scanId).boxBatch->failedRequest = true;
        finishBoxRequest(scanId, Scanner::Core::DetailedScanResult {});
        return;
    }
    if (m_singleWebcamScans.contains(scanId)) {
        const SingleScan scan = m_singleWebcamScans.take(scanId);
        if (!scan.fullFrame.isNull() && !scan.retried && Scanner::core()) {
            const uint retryId = Scanner::core()->scanDetailed(scan.fullFrame, nullptr, true);
            if (retryId) {
                SingleScan retry = scan;
                retry.photo = scan.fullFrame;
                retry.fullFrame = QImage();
                retry.retried = true;
                retry.point = false;
                retry.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
                m_singleWebcamScans.insert(retryId, retry);
                updateWebcamScanTimeout();
                return;
            }
        }
        resetShutterBadge();
        updateWebcamScanTimeout();
        if (auto *fb = webcamFeedback(this))
            fb->markChoicesStale(tr("Scan failed"));
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Scan error: %1").arg(error.isEmpty() ? tr("Recognition failed without a reason.") : error));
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

    // macOS hands back blank frames unless camera access was granted, so ask first.
    // The callback runs right away if already decided, or after the user answers the prompt.
    if (!m_cameraPermissionOk) {
        auto sync = std::make_shared<bool>(true);
        QPointer<CockpitInspectorWidget> self(this);
        Scanner::Capture::checkSystemPermissions(this, [self, sync](bool ok) {
            if (!self)
                return;
            self->m_cameraPermissionOk = ok;
            if (!ok) {
                if (self->m_webcamStatusLabel)
                    self->m_webcamStatusLabel->setText(([]() -> QString {
#if defined(Q_OS_WIN)
                        return tr("Camera access is off. Turn on camera access for desktop apps in Windows Settings > Privacy & security > Camera, then restart BrickStore.");
#else
                        return tr("Camera access is off. Turn on BrickStore in System Settings > Privacy & Security > Camera, then restart BrickStore.");
#endif
                    })());
                return;
            }
            if (!*sync)
                QTimer::singleShot(0, self, [self] { if (self) self->startWebcam(); });
        });
        *sync = false;
        if (!m_cameraPermissionOk) {
            if (m_webcamStatusLabel && m_webcamStatusLabel->text().indexOf(QLatin1String("access is off")) < 0)
                #if defined(Q_OS_WIN)
                m_webcamStatusLabel->setText(tr("Allow camera access when Windows asks for permission."));
#else
                m_webcamStatusLabel->setText(tr("Allow camera access in the macOS prompt."));
#endif
            return;
        }
    }

    m_camera = std::make_unique<QCamera>(chosen);
    connect(m_camera.get(), &QCamera::supportedFeaturesChanged, this, [this]() { updateWebcamControls(); });
    if (auto *fb = webcamFeedback(this))
        fb->resetSession();
    connect(m_camera.get(), &QCamera::errorOccurred, this, [this](QCamera::Error, const QString &msg) {
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Camera error: %1").arg(msg));
    });
    m_captureSession->setCamera(m_camera.get());
    m_camera->start();
    connect(m_camera.get(), &QCamera::activeChanged, this, [this](bool) { updateWebcamControls(); });
    updateWebcamControls();

    if (m_webcamToggleBtn)
        m_webcamToggleBtn->setText(tr("Stop"));
    if (m_webcamStatusLabel && m_scanSource != SourcePhoto)
        m_webcamStatusLabel->setText(m_webcamPreview && m_webcamPreview->pointMode()
            ? tr("Camera live. Click a part to scan, or paint over it and let go.")
            : tr("Camera live. Click a part to scan, or paint over it and let go."));
    if (m_shutterWidget)
        m_shutterWidget->setStatus(CockpitShutterWidget::Live, tr("Snap"));
}

void CockpitInspectorWidget::stopWebcam()
{
    // Child widgets can already be gone while the inspector is being torn down at exit.
    if (m_destroying)
        return;
    m_pendingShutterSnap = false;
    m_webcamCaptureDeadline = 0;
    m_webcamCaptureId = -1;
    m_webcamPointCapturing = false;
    m_shutterTimeout->stop();
    if (m_captureSession)
        m_captureSession->setCamera(nullptr);
    if (m_camera) {
        m_camera->stop();
        m_camera.reset();
    }
    if (m_webcamToggleBtn)
        m_webcamToggleBtn->setText(tr("Start"));
    if (m_shutterWidget) {
        m_shutterWidget->setLiveFrame(QImage());
        m_shutterWidget->setStatus(CockpitShutterWidget::Idle, tr("Ready"));
    }
    if (auto *fb = webcamFeedback(this))
        fb->clearTransient();
    if (m_webcamLockBtn) {
        const QSignalBlocker block(m_webcamLockBtn);
        m_webcamLockBtn->setChecked(false);
        m_webcamLockBtn->setText(tr("Lock"));
    }
    if (m_webcamPreview)
        m_webcamPreview->clearFrame();
    updateWebcamControls();
}

void CockpitInspectorWidget::updateWebcamScanTimeout()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool captureExpired = false;
    bool scanExpired = false;
    if (m_webcamCaptureDeadline > 0 && m_webcamCaptureDeadline <= now) {
        if (m_webcamCaptureId >= 0)
            m_expiredWebcamCaptures.append(m_webcamCaptureId);
        m_webcamCaptureDeadline = 0;
        m_webcamCaptureId = -1;
        m_webcamPointCapturing = false;
        captureExpired = true;
    }
    qint64 next = m_webcamCaptureDeadline;
    QVector<SingleScan> expiredBoxes;
    for (auto it = m_singleWebcamScans.begin(); it != m_singleWebcamScans.end(); ) {
        if (it->deadlineMs > 0 && it->deadlineMs <= now) {
            if (it->boxBatch) {
                bool collected = false;
                for (const auto &previous : std::as_const(expiredBoxes))
                    collected = collected || previous.boxBatch == it->boxBatch;
                if (!collected)
                    expiredBoxes.append(it.value());
            } else {
                scanExpired = true;
            }
            it = m_singleWebcamScans.erase(it);
        } else {
            if (it->deadlineMs > 0 && (!next || it->deadlineMs < next))
                next = it->deadlineMs;
            ++it;
        }
    }
    if (captureExpired || scanExpired) {
        resetShutterBadge();
        if (auto *fb = webcamFeedback(this))
            fb->markChoicesStale(tr("Scan failed"));
        if (m_webcamStatusLabel) {
            m_webcamStatusLabel->setText(captureExpired
                ? tr("Scan timed out — the camera did not return a picture within 8 seconds. Try again.")
                : tr("Scan timed out — recognition did not answer within 8 seconds. Try again."));
        }
    }
    if (!expiredBoxes.isEmpty()) {
        // Resume after this timer pass so the normal completion path can reschedule the timer.
        QTimer::singleShot(0, this, [this, expiredBoxes]() {
            QPointer<CockpitInspectorWidget> self(this);
            for (const auto &expired : expiredBoxes) {
                if (!self || m_destroying)
                    return;
                if (isDatabaseResetting()) {
                    resetShutterBadge();
                    continue;
                }
                for (int timedOutIndex = 0; timedOutIndex < expired.boxBatch->recognitions.size(); ++timedOutIndex) {
                    auto &rec = expired.boxBatch->recognitions[timedOutIndex];
                    if (!rec.done) {
                        rec.done = true;
                        rec.score = 0;
                        expired.boxBatch->timedOut = true;
                        logEmptyBoxRecognition(expired.boxBatch->blobGroups, timedOutIndex,
                                               QStringLiteral("timeout"), Scanner::Core::DetailedScanResult { },
                                               expired.boxBatch->cropInfo);
                    }
                }
                completeBoxScan(expired);
                SingleScan completed = m_completedBoxScan;
                m_completedBoxScan = SingleScan { };
                resumeBoxScan(completed);
            }
        });
    }
    if (!next) {
        if (m_webcamScanTimeout)
            m_webcamScanTimeout->stop();
        return;
    }
    if (!m_webcamScanTimeout) {
        m_webcamScanTimeout = new QTimer(this);
        m_webcamScanTimeout->setSingleShot(true);
        connect(m_webcamScanTimeout, &QTimer::timeout, this, [this]() {
            if (!m_destroying)
                updateWebcamScanTimeout();
        });
    }
    m_webcamScanTimeout->start(int(std::max<qint64>(1, next - now)));
}

void CockpitInspectorWidget::finishWebcamPointHint()
{
    m_webcamPointHintItem.clear();
    if (!Config::inst()->value(u"Scanner/WebcamPointHintDone"_qs, false).toBool())
        Config::inst()->setValue(u"Scanner/WebcamPointHintDone"_qs, true);
    if (m_webcamPointHint)
        m_webcamPointHint->hide();
}

void CockpitInspectorWidget::captureWebcamFrame(bool multiPartMode, bool cropToGuide)
{
    if (s_drawerPreviewClick) {
        s_drawerPreviewClick(true);
        return;
    }
    updateWebcamScanTimeout();
    if (!m_camera || !m_imageCapture || !m_imageCapture->isReadyForCapture()) {
        if (m_webcamStatusLabel) {
            m_webcamStatusLabel->setText(!m_camera
                ? tr("Camera is not running. Click Start and try again.")
                : tr("Camera is not ready to take a picture — try again."));
        }
        return;
    }
    if (m_webcamStatusLabel)
        m_webcamStatusLabel->setText(tr("Scanning…"));
    m_nextCaptureIsMultiPart = multiPartMode;
    m_nextCaptureCropToGuide = cropToGuide && !multiPartMode;
    m_webcamPointCapturing = false;
    m_webcamPointArea = QRectF();
    if (m_webcamPreview && !m_webcamPreview->clickPending)
        m_webcamPreview->capturePoint = (cropToGuide && !m_webcamPreview->pointMode())
                ? m_webcamPreview->guideCenter() : QPointF(0.5, 0.5);
    if (m_webcamPreview)
        m_webcamPreview->clearFeedback();
    if (auto *fb = webcamFeedback(this)) {
        if (ScannerPopupPrefs::confirmDuration() != 0)
            fb->dismissChoices();
    }
    m_webcamCaptureDeadline = QDateTime::currentMSecsSinceEpoch() + 8000;
    m_webcamCaptureId = -1;
    const int captureId = m_imageCapture->capture();
    if (m_webcamCaptureDeadline) {
        if (captureId < 0)
            m_webcamCaptureDeadline = 0;
        else
            m_webcamCaptureId = captureId;
    }
    updateWebcamScanTimeout();
}

bool CockpitInspectorWidget::scanStillPhoto(bool point, const QPointF &location, const QRectF &area)
{
    if (s_drawerPreviewClick) {
        s_drawerPreviewClick(true);
        return false;
    }
    updateWebcamScanTimeout();
    const QImage photo = m_webcamPreview ? m_webcamPreview->stillPhoto() : QImage();
    if (photo.isNull())
        return false;
    if (m_webcamPointCapturing || !m_singleWebcamScans.isEmpty()) {
        m_webcamStatusLabel->setText(tr("Scanning… the previous part is still being identified."));
        return false;
    }
    if (auto *fb = webcamFeedback(this)) {
        if (ScannerPopupPrefs::confirmDuration() != 0)
            fb->dismissChoices();
    }
    m_webcamPreview->clearFeedback();
    m_webcamPreview->capturePoint = location;
    m_webcamPoint = location;
    m_webcamPointScale = m_webcamPreview->guideScale();
    m_webcamPointArea = area;
    startPreviewScan(photo, true, point, true);
    return !m_singleWebcamScans.isEmpty();
}

void CockpitInspectorWidget::startPreviewScan(const QImage &img, bool cropToGuide, bool pointCapture, bool still)
{
    QRectF recordedScanArea;
    if (!img.isNull() && Scanner::core()) {
        // Box mode scans the box crop (+8% padding) and keeps the full frame to retry. A still
        // photo usually holds many parts, so it never retries the whole picture.
        QImage scanImg = img;
        QImage fullFrame;
        QImage exactBox;
        if (pointCapture) {
            const QRect area = m_webcamPointArea.isValid()
                    ? WebcamPreviewWidget::normalizedCropRect(img.size(), m_webcamPointArea)
                    : WebcamPreviewWidget::pointCropRect(img.size(), m_webcamPoint, m_webcamPointScale);
            recordedScanArea = pointCapture ? m_webcamPointArea : QRectF();
            m_webcamPointArea = QRectF();
            if (area.width() < 8 || area.height() < 8) {
                if (auto *fb = webcamFeedback(this))
                    fb->scanNotRecognized();
                m_webcamStatusLabel->setText(tr("Not recognized — try repositioning the part."));
                if (m_webcamPreview)
                    m_webcamPreview->showFeedback(m_webcamPoint, QString(), QString(), nullptr, nullptr);
                resetShutterBadge();
                return;
            }
            scanImg = img.copy(area); // Point and click never retries the full frame.
        } else if (cropToGuide && m_webcamPreview) {
            const QImage crop = m_webcamPreview->cropToGuide(img);
            if (!crop.isNull()) {
                scanImg = crop;
                if (!still)
                    fullFrame = img;
            }
        }
        if (m_webcamPreview && (pointCapture || cropToGuide)) {
            QRectF inner;
            if (pointCapture && recordedScanArea.isValid()) {
                inner = QRectF(recordedScanArea.x() * img.width(), recordedScanArea.y() * img.height(),
                               recordedScanArea.width() * img.width(), recordedScanArea.height() * img.height());
            } else if (pointCapture) {
                inner = WebcamPreviewWidget::pointBox(QSizeF(img.size()), m_webcamPoint, m_webcamPointScale, false);
            } else {
                inner = WebcamPreviewWidget::pointBox(QSizeF(img.size()), m_webcamPreview->guideCenter(),
                                                      m_webcamPreview->guideScale(), false);
            }
            // Count only pixels fully inside the box, excluding the recognition crop's padding.
            const int left = int(std::ceil(inner.left()));
            const int top = int(std::ceil(inner.top()));
            const int right = int(std::floor(inner.right()));
            const int bottom = int(std::floor(inner.bottom()));
            const QRect exact = QRect(left, top, right - left, bottom - top).intersected(img.rect());
            if (exact.width() >= 8 && exact.height() >= 8)
                exactBox = img.copy(exact);
        }
        if ((pointCapture || cropToGuide) && !scanImg.isNull()
                && std::min(scanImg.width(), scanImg.height()) < 320) {
            const double factor = 320.0 / double(std::min(scanImg.width(), scanImg.height()));
            scanImg = scanImg.scaled(int(std::ceil(scanImg.width() * factor)),
                                     int(std::ceil(scanImg.height() * factor)),
                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        AddPerf::beginScan();
        AddPerf::beginRecognitionWait();
        const uint sid = Scanner::core()->scanDetailed(scanImg, nullptr, true);
        if (sid) {
            SingleScan pointOrGuide { scanImg, View::ScanTarget(m_view), fullFrame, false };
            pointOrGuide.point = pointCapture;
            pointOrGuide.webcam = true;
            pointOrGuide.boxPhoto = exactBox;
            pointOrGuide.scanArea = recordedScanArea;
            if (m_webcamPreview)
                pointOrGuide.location = pointCapture ? m_webcamPoint : m_webcamPreview->capturePoint;
            if (still && m_webcamPreview)
                pointOrGuide.stillGen = m_webcamPreview->stillGeneration();
            pointOrGuide.deadlineMs = QDateTime::currentMSecsSinceEpoch() + 8000;
            m_singleWebcamScans.insert(sid, pointOrGuide);
            updateWebcamScanTimeout();
            if (m_webcamStatusLabel)
                m_webcamStatusLabel->setText(tr("Scanning…"));
            return; // the badge is reset when the scan is done
        }
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Scan error: recognition could not be started."));
    } else if (img.isNull()) {
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Scan error: the camera returned an empty picture."));
    } else if (!Scanner::core()) {
        if (m_webcamStatusLabel)
            m_webcamStatusLabel->setText(tr("Scan error: recognition is not available."));
    }
    if (auto *fb = webcamFeedback(this))
        fb->markChoicesStale(tr("Scan failed"));
    updateWebcamScanTimeout();
    resetShutterBadge();
}

void CockpitInspectorWidget::updateWebcamControls()
{
    if (m_destroying || !m_webcamControlsPanel)
        return;
    QCamera *cam = m_camera.get();
    const bool live = cam && cam->isActive();
    m_webcamControlsPanel->setEnabled(live);

    const QSignalBlocker bz(m_webcamZoomSlider);
    const QSignalBlocker bf(m_webcamFocusCombo);
    const QSignalBlocker bfd(m_webcamFocusSlider);
    const QSignalBlocker be(m_webcamExposureSlider);
    const QSignalBlocker bw(m_webcamWbCombo);

    // Zoom
    const bool hasZoom = live && cam->maximumZoomFactor() > 1.0f
            && cam->maximumZoomFactor() > cam->minimumZoomFactor();
    m_webcamZoomRow->setVisible(hasZoom);
    if (hasZoom) {
        m_webcamZoomSlider->setRange(qRound(cam->minimumZoomFactor() * 100.0f),
                                     qRound(cam->maximumZoomFactor() * 100.0f));
        m_webcamZoomSlider->setValue(qRound(cam->zoomFactor() * 100.0f));
    }

    // Focus
    m_webcamFocusCombo->clear();
    if (live) {
        const std::pair<QCamera::FocusMode, QString> modes[] = {
            { QCamera::FocusModeAuto, tr("Auto") },
            { QCamera::FocusModeManual, tr("Manual") },
        };
        for (const auto &[mode, name] : modes) {
            if (cam->isFocusModeSupported(mode))
                m_webcamFocusCombo->addItem(name, int(mode));
        }
        const int idx = m_webcamFocusCombo->findData(int(cam->focusMode()));
        if (idx >= 0)
            m_webcamFocusCombo->setCurrentIndex(idx);
    }
    const bool hasFocusDistance = live && cam->supportedFeatures().testFlag(QCamera::Feature::FocusDistance);
    m_webcamFocusSlider->setVisible(hasFocusDistance);
    m_webcamFocusSlider->setEnabled(hasFocusDistance && cam->focusMode() == QCamera::FocusModeManual);
    if (hasFocusDistance)
        m_webcamFocusSlider->setValue(qRound(cam->focusDistance() * 100.0f));
    // Auto-only focus with no manual distance is not a real control, so hide it.
    m_webcamFocusRow->setVisible(m_webcamFocusCombo->count() > 1 || hasFocusDistance);

    // Exposure compensation
    const bool hasExposure = live && cam->supportedFeatures().testFlag(QCamera::Feature::ExposureCompensation);
    m_webcamExposureRow->setVisible(hasExposure);
    if (hasExposure)
        m_webcamExposureSlider->setValue(qRound(cam->exposureCompensation() * 10.0f));

    // White balance
    m_webcamWbCombo->clear();
    if (live) {
        const std::pair<QCamera::WhiteBalanceMode, QString> modes[] = {
            { QCamera::WhiteBalanceAuto, tr("Auto") },
            { QCamera::WhiteBalanceSunlight, tr("Sunlight") },
            { QCamera::WhiteBalanceCloudy, tr("Cloudy") },
            { QCamera::WhiteBalanceShade, tr("Shade") },
            { QCamera::WhiteBalanceTungsten, tr("Tungsten") },
            { QCamera::WhiteBalanceFluorescent, tr("Fluorescent") },
            { QCamera::WhiteBalanceFlash, tr("Flash") },
        };
        for (const auto &[mode, name] : modes) {
            if (cam->isWhiteBalanceModeSupported(mode))
                m_webcamWbCombo->addItem(name, int(mode));
        }
        const int idx = m_webcamWbCombo->findData(int(cam->whiteBalanceMode()));
        if (idx >= 0)
            m_webcamWbCombo->setCurrentIndex(idx);
    }
    m_webcamWbRow->setVisible(m_webcamWbCombo->count() > 1);
    if (m_webcamLockBtn) {
        const bool supported = cam && (
            cam->isFocusModeSupported(QCamera::FocusModeManual)
            || cam->isExposureModeSupported(QCamera::ExposureManual)
            || cam->supportedFeatures().testFlag(QCamera::Feature::ManualExposureTime)
            || cam->supportedFeatures().testFlag(QCamera::Feature::IsoSensitivity));
        m_webcamLockBtn->setVisible(supported);
        m_webcamLockBtn->setEnabled(live);
    }
    const bool anySlider = hasZoom || m_webcamFocusCombo->count() > 1 || hasFocusDistance
            || hasExposure || m_webcamWbCombo->count() > 1;
    if (m_webcamControlsNote)
        m_webcamControlsNote->setVisible(!anySlider);
    const bool hasLock = m_webcamLockBtn && !m_webcamLockBtn->isHidden() && live;
    const bool showCamera = (anySlider || hasLock) && m_scanSource != SourcePhoto;
    const bool changed = (m_webcamControlsPanel->isHidden() == showCamera);
    m_webcamControlsPanel->setVisible(showCamera);
    if (changed)
        fitScanSourceStack();
}

void CockpitInspectorWidget::unlockWebcamSettings()
{
    QCamera *cam = m_camera.get();
    if (!cam)
        return;
    if (cam->isFocusModeSupported(QCamera::FocusModeAuto))
        cam->setFocusMode(QCamera::FocusModeAuto);
    if (cam->isExposureModeSupported(QCamera::ExposureAuto))
        cam->setExposureMode(QCamera::ExposureAuto);
    if (cam->supportedFeatures().testFlag(QCamera::Feature::ManualExposureTime))
        cam->setAutoExposureTime();
    if (cam->supportedFeatures().testFlag(QCamera::Feature::IsoSensitivity))
        cam->setAutoIsoSensitivity();
    if (cam->isWhiteBalanceModeSupported(QCamera::WhiteBalanceAuto))
        cam->setWhiteBalanceMode(QCamera::WhiteBalanceAuto);
    if (m_webcamLockBtn) {
        const QSignalBlocker block(m_webcamLockBtn);
        m_webcamLockBtn->setChecked(false);
        m_webcamLockBtn->setText(tr("Lock"));
    }
}

void CockpitInspectorWidget::resetWebcamControls()
{
    QCamera *cam = m_camera.get();
    if (!cam)
        return;
    if (m_webcamLockBtn && m_webcamLockBtn->isChecked())
        unlockWebcamSettings();
    cam->setZoomFactor(std::clamp(1.0f, cam->minimumZoomFactor(), cam->maximumZoomFactor()));
    if (cam->isFocusModeSupported(QCamera::FocusModeAuto))
        cam->setFocusMode(QCamera::FocusModeAuto);
    if (cam->supportedFeatures().testFlag(QCamera::Feature::ExposureCompensation))
        cam->setExposureCompensation(0.0f);
    if (cam->isWhiteBalanceModeSupported(QCamera::WhiteBalanceAuto))
        cam->setWhiteBalanceMode(QCamera::WhiteBalanceAuto);
    updateWebcamControls();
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
            const QImage img = m_webcamPreview ? m_webcamPreview->liveFrame() : frame.toImage();
            if (!img.isNull())
                m_shutterWidget->setLiveFrame(img);
        }
    }
    if (!m_autoSnapEnabled)
        return;
    if (!isVisible() || (currentTab() != TabScan) || (scanSource() != SourceWebcam))
        return;

    const QImage img = m_webcamPreview ? m_webcamPreview->liveFrame() : frame.toImage();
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
    if (!ShutterPanelEnabled)
        return;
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
    Q_UNUSED(horizontal);
    if (m_scannerPageLayout)
        m_scannerPageLayout->setDirection(QBoxLayout::TopToBottom);
    if (m_scannerControlsPanel)
        m_scannerControlsPanel->setMaximumWidth(QWIDGETSIZE_MAX);
    if (auto *wide = scannerWideController(m_scannerPanel))
        wide->refresh();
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

bool CockpitTableActionStrip::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_drawerChip && event->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && m_drawerChip->rect().contains(me->position().toPoint())) {
            openDrawerPopup();
            return true;
        }
    } else if (watched == m_drawerChip && event->type() == QEvent::MouseButtonPress) {
        return true;
    }
    return QFrame::eventFilter(watched, event);
}

void CockpitTableActionStrip::openDrawerPopup()
{
    if (!m_view || !m_drawerChip)
        return;
    auto *popup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    popup->setObjectName(u"CockpitDrawerPopup"_qs);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setStyleSheet(u"QFrame#CockpitDrawerPopup { background: #1c2128; border: 1px solid #373e47; border-radius: 10px; }"
                         u"QFrame#CockpitDrawerPopup QLabel { color: #e6edf3; background: transparent; }"
                         u"QFrame#CockpitDrawerPopup QLineEdit { background: #0d1117; color: #e6edf3; border: 1px solid #373e47; border-radius: 6px; padding: 5px 8px; }"
                         u"QFrame#CockpitDrawerPopup QPushButton, QFrame#CockpitDrawerPopup QToolButton { background: #21262d; color: #e6edf3; border: 1px solid #373e47; border-radius: 6px; padding: 5px 10px; font-weight: 600; }"
                         u"QFrame#CockpitDrawerPopup QPushButton:hover, QFrame#CockpitDrawerPopup QToolButton:hover { background: #30363d; border-color: #22c55e; }"_qs);
    popup->setFixedWidth(310);
    auto *lay = new QVBoxLayout(popup);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(6);

    auto *edit = new QLineEdit(popup);
    edit->setObjectName(u"CockpitDrawerPopupEdit"_qs);
    edit->setPlaceholderText(tr("Type a drawer name, then press Enter"));
    edit->setAccessibleName(tr("Drawer name"));
    edit->setText(m_view->activeDrawer());
    edit->selectAll();
    lay->addWidget(edit);

    const QPointer<QFrame> guard(popup);
    const QPointer<View> view(m_view);
    const QPointer<QuickAddBar> quickAdd(m_quickAddBar);
    auto apply = [guard, view, quickAdd](const QString &code) {
        const QString drawer = code.trimmed();
        if (drawer.isEmpty() || !view)
            return;
        if (quickAdd)
            quickAdd->applyScannedDrawer(drawer);
        else
            view->setActiveDrawer(drawer);
        if (guard)
            QTimer::singleShot(0, guard.data(), &QWidget::close);
    };
    connect(edit, &QLineEdit::returnPressed, popup, [edit, apply]() { apply(edit->text()); });
    CockpitInspectorWidget::addDrawerScanner(popup, lay, -1, false, apply);

    // Recent drawers first, then the other drawers in this file.
    QStringList drawers;
    auto addDrawer = [&drawers](const QString &d) {
        const QString name = d.trimmed();
        if (!name.isEmpty() && !drawers.contains(name, Qt::CaseInsensitive) && drawers.size() < 12)
            drawers.append(name);
    };
    const QStringList &known = m_view->knownDrawers();
    for (auto it = known.crbegin(); it != known.crend(); ++it)
        addDrawer(*it);
    if (m_view->model()) {
        const auto &lots = m_view->model()->lots();
        for (auto it = lots.crbegin(); it != lots.crend() && drawers.size() < 12; ++it) {
            if (*it && (*it)->status() != BrickLink::Status::Exclude)
                addDrawer((*it)->remarks());
        }
    }
    drawers.removeIf([current = m_view->activeDrawer()](const QString &d) {
        return d.compare(current, Qt::CaseInsensitive) == 0;
    });
    if (!drawers.isEmpty()) {
        auto *label = new QLabel(tr("Recent drawers"), popup);
        label->setStyleSheet(u"QLabel { color: #8b949e; font-size: 11px; font-weight: 700; }"_qs);
        lay->addWidget(label);
        auto *host = new QWidget(popup);
        auto *flow = new FlowLayout(host, FlowLayout::HorizontalFirst, 0, 4, 4);
        for (const QString &d : std::as_const(drawers)) {
            auto *btn = new QToolButton(host);
            btn->setObjectName(u"CockpitDrawerPick"_qs);
            btn->setText(QFontMetrics(btn->font()).elidedText(d, Qt::ElideRight, 130));
            btn->setToolTip(d);
            btn->setCursor(Qt::PointingHandCursor);
            connect(btn, &QToolButton::clicked, popup, [apply, d]() { apply(d); });
            flow->addWidget(btn);
        }
        lay->addWidget(host);
    }

    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), popup);
    connect(esc, &QShortcut::activated, popup, &QWidget::close);

    popup->adjustSize();
    QPoint at = m_drawerChip->mapToGlobal(QPoint(0, m_drawerChip->height() + 4));
    if (QScreen *screen = m_drawerChip->screen()) {
        const QRect avail = screen->availableGeometry();
        at.setX(std::clamp(at.x(), avail.left(), std::max(avail.left(), avail.right() - popup->width())));
        at.setY(std::clamp(at.y(), avail.top(), std::max(avail.top(), avail.bottom() - popup->height())));
    }
    popup->move(at);
    popup->show();
    edit->setFocus();
}
