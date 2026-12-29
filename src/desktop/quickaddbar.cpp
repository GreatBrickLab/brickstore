#include "utility/addperf.h"
#include "desktop/picturewidget.h"
#include "common/multipartscanfeature.h"
#include <QFocusEvent>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QCompleter>
#include <QDialog>
#include <QListWidget>
#include <memory>
#include <QDialogButtonBox>
#include <QVBoxLayout>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QWheelEvent>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTimer>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QToolButton>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/picture.h"
#include "bricklink/priceguide.h"
#include "bricklink/item.h"
#include "bricklink/relationship.h"
#include "bricklink/itemtype.h"
#include "bricklink/lot.h"
#include "common/config.h"
#include "common/documentmodel.h"
#include "view.h"
#include "quickaddbar.h"
#include "desktop/scanscores.h"
#include "desktop/scanflyup.h"
#include "desktop/wheelguard.h"
#include "phoneaddfeedback.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "desktop/phonesessionmemory.h"
#endif
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/core.h"
#  include "desktop/sortingcockpit.h"
#  include "scanner/phonecamera.h"
#if defined(BS_HAS_PHONE_RELAY)
#  include "scanner/phonecamerarelay.h"
#endif
#  include "phonecameradialog.h"
#endif

namespace {

constexpr int ItemFullIdRole = Qt::UserRole + 1;
constexpr int ColorIdRole = Qt::UserRole + 1;
constexpr int ColorActionRole = Qt::UserRole + 2;

QIcon colorSwatchIcon(const BrickLink::Color *col)
{
    if (!col)
        return {};
    return QIcon(QPixmap::fromImage(col->sampleImage(14, 14)));
}

QString formatSuggestionLabel(const BrickLink::Item *item)
{
    if (!item)
        return {};
    const QString id = QString::fromLatin1(item->id());
    const QString name = item->name();
    if (item->itemTypeId() != 'P' && item->itemType())
        return QStringLiteral("%1 — %2 [%3]").arg(id, name, item->itemType()->name());
    return QStringLiteral("%1 — %2").arg(id, name);
}

} // namespace

static QJsonArray phoneCandidateList(const QVector<QuickAddBar::ScanCandidate> &cands, int activeIndex,
                                     QVector<QByteArray> &thumbs, bool &show, const BrickLink::Color *lotColor,
                                     bool loadThumbs = true);
static QByteArray phoneCandidateThumb(const BrickLink::Item *item, const BrickLink::Color *color);
static QByteArray encodePhonePicture(const QImage &image, int size, int quality);
static QByteArray phoneBannerCatalog(const BrickLink::Item *item, const BrickLink::Color *color);
static void phoneDocCounts(const View *view, QJsonObject &obj);

QuickAddBar::QuickAddBar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"QuickAddBar"_qs);
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setStyleSheet(u"QFrame#QuickAddBar { border-bottom: 1px solid palette(mid); }"_qs);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(6);

    m_drawerEdit = new QLineEdit(this);
    m_drawerEdit->setObjectName(u"quickAddDrawer"_qs);
    m_drawerEdit->setClearButtonEnabled(true);
    m_drawerEdit->setMinimumWidth(84);
    m_drawerEdit->setMaximumWidth(112);

    m_newDrawerButton = new QToolButton(this);
    m_newDrawerButton->setObjectName(u"quickAddNewDrawer"_qs);
    m_newDrawerButton->setAutoRaise(true);

    m_drawerDivider = new QFrame(this);
    m_drawerDivider->setFrameShape(QFrame::VLine);
    m_drawerDivider->setFrameShadow(QFrame::Sunken);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"quickAddSearch"_qs);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(150);
    m_searchEdit->installEventFilter(this);

    m_recentDropdownBtn = new QToolButton(this);
    m_recentDropdownBtn->setObjectName(u"QuickAddRecentDropdownBtn"_qs);
    m_recentDropdownBtn->setText(u"▾"_qs);
    m_recentDropdownBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_recentDropdownBtn->setFixedSize(22, 26);
    m_recentDropdownBtn->setCursor(Qt::PointingHandCursor);
    m_recentDropdownBtn->setFocusPolicy(Qt::NoFocus);
    m_recentDropdownBtn->setToolTip(tr("Show recent items (without clearing)"));
    connect(m_recentDropdownBtn, &QToolButton::clicked, this, &QuickAddBar::toggleRecentDropdown);

    m_completerModel = new QStandardItemModel(this);
    m_completer = new QCompleter(m_completerModel, this);
    m_completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setMaxVisibleItems(12);
    m_completer->popup()->setMinimumWidth(360);
    m_completer->popup()->setIconSize(QSize(36, 36));
    m_completer->popup()->setMouseTracking(true);
    m_completer->popup()->viewport()->setMouseTracking(true);
    m_completer->popup()->viewport()->installEventFilter(this);
    m_completer->popup()->installEventFilter(this);
    m_searchEdit->setMouseTracking(true);
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated, this,
                [this](const BrickLink::PictureRef &) {
            if (m_hoverPreview && m_hoverPreview->isVisible() && m_hoverItem)
                showHoverPreview(m_hoverItem, m_hoverColor, m_hoverPreview->pos() - QPoint(18, 12));
        });
    }
    m_searchEdit->setCompleter(m_completer);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(50);

    m_colorCombo = new QComboBox(this);
    m_colorCombo->setObjectName(u"quickAddColor"_qs);
    m_colorCombo->setMaxVisibleItems(20);
    m_colorCombo->setMinimumContentsLength(10);
    m_colorCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_colorCombo->setMinimumWidth(125);

    m_qtySpin = new QSpinBox(this);
    m_qtySpin->setObjectName(u"quickAddQty"_qs);
    m_qtySpin->setRange(1, 99999);
    m_qtySpin->setValue(1);
    m_qtySpin->setMinimumWidth(78);
    m_qtySpin->setMaximumWidth(98);
    m_qtySpin->installEventFilter(this);
    if (m_qtySpin->findChild<QLineEdit *>())
        m_qtySpin->findChild<QLineEdit *>()->installEventFilter(this);
    m_colorCombo->installEventFilter(this);

    m_condCombo = new QComboBox(this);
    m_condCombo->setObjectName(u"quickAddCondition"_qs);
    m_condCombo->addItem(QString(), int(BrickLink::Condition::New));
    m_condCombo->addItem(QString(), int(BrickLink::Condition::Used));
    m_condCombo->setMinimumWidth(66);

    const int savedCond = Config::inst()->value(u"MainWindow/QuickAddBar/Condition"_qs,
                                                int(BrickLink::Condition::New)).toInt();
    const int condIdx = m_condCombo->findData(savedCond);
    m_condCombo->setCurrentIndex(condIdx >= 0 ? condIdx : 0);

    m_mergeCheck = new QCheckBox(this);
    m_mergeCheck->setObjectName(u"quickAddMerge"_qs);
    m_mergeCheck->setChecked(Config::inst()->value(u"MainWindow/QuickAddBar/Merge"_qs, true).toBool());

    m_addButton = new QPushButton(this);
    m_addButton->setObjectName(u"quickAddButton"_qs);
    m_addButton->setIcon(QIcon::fromTheme(u"vcs-added"_qs));
    m_addButton->setAutoDefault(false);
    m_addButton->setDefault(false);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(u"quickAddStatus"_qs);
    m_statusLabel->setVisible(false);
    QFont statusFont = m_statusLabel->font();
    statusFont.setBold(true);
    statusFont.setPointSizeF(std::max(8.0, statusFont.pointSizeF() - 0.5));
    m_statusLabel->setFont(statusFont);
    const bool isDark = palette().color(QPalette::Window).lightness() < 128;
    m_statusLabel->setStyleSheet(isDark
            ? u"QLabel#quickAddStatus { color: #4ade80; padding: 0 4px; }"_qs
            : u"QLabel#quickAddStatus { color: #1a7f37; padding: 0 4px; }"_qs);

    m_statusTimer = new QTimer(this);
    m_statusTimer->setSingleShot(true);
    m_statusTimer->setInterval(3500);
    connect(m_statusTimer, &QTimer::timeout, this, [this]() {
        m_statusLabel->clear();
        m_statusLabel->setVisible(false);
    });

    m_rightDivider = new QFrame(this);
    m_rightDivider->setFrameShape(QFrame::VLine);
    m_rightDivider->setFrameShadow(QFrame::Sunken);

    m_addDockButton = new QToolButton(this);
    m_addDockButton->setObjectName(u"quickAddDockToggle"_qs);
    m_addDockButton->setCheckable(true);
    m_addDockButton->setAutoRaise(true);
    m_addDockButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_addDockButton->setIcon(QIcon::fromTheme(u"edit-additems"_qs));

    m_scanButton = new QToolButton(this);
    m_scanButton->setObjectName(u"quickAddScanButton"_qs);
    m_scanButton->setAutoRaise(true);
    m_scanButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_scanButton->setIcon(QIcon::fromTheme(u"camera-photo"_qs));

    layout->addWidget(m_drawerEdit, 0);
    layout->addWidget(m_newDrawerButton, 0);
    layout->addWidget(m_drawerDivider, 0);
    auto *searchWrap = new QHBoxLayout();
    searchWrap->setContentsMargins(0, 0, 0, 0);
    searchWrap->setSpacing(2);
    searchWrap->addWidget(m_searchEdit, 1);
    searchWrap->addWidget(m_recentDropdownBtn, 0);
    layout->addLayout(searchWrap, 4);
    layout->addWidget(m_colorCombo, 1);
    layout->addWidget(m_qtySpin, 0);
    layout->addWidget(m_condCombo, 0);
    layout->addWidget(m_mergeCheck, 0);
    layout->addWidget(m_addButton, 0);
    layout->addWidget(m_statusLabel, 0);
    layout->addWidget(m_rightDivider, 0);
    layout->addWidget(m_addDockButton, 0);
    layout->addWidget(m_scanButton, 0);
#if defined(BS_HAS_PHONE_CAMERA)
    m_phoneButton = new QToolButton(this);
    m_phoneButton->setObjectName(u"quickAddPhoneButton"_qs);
    m_phoneButton->setAutoRaise(true);
    m_phoneButton->setCheckable(true);
    m_phoneButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_phoneButton->setIcon(QIcon::fromTheme(u"phone-camera"_qs));
    layout->addWidget(m_phoneButton, 0);
    connect(m_phoneButton, &QToolButton::clicked, this, &QuickAddBar::showPhoneCamera);
#endif

    m_lastColorId = Config::inst()->value(u"MainWindow/QuickAddBar/ColorId"_qs, 11u).toUInt();
    m_autoAddOnScan = Config::inst()->value(u"MainWindow/QuickAddBar/AutoAddOnScan"_qs, false).toBool();

    connect(m_searchEdit, &QLineEdit::textEdited, this, [this]() {
        if (m_updatingSearchText)
            return;
        m_currentItem = nullptr;
        updateAddEnabled();
        m_searchTimer->start();
    });
    connect(m_searchTimer, &QTimer::timeout, this, &QuickAddBar::updateSuggestions);
    connect(m_completer, qOverload<const QModelIndex &>(&QCompleter::activated),
            this, &QuickAddBar::onCompletionActivated);
    connect(m_addButton, &QPushButton::clicked, this, &QuickAddBar::onAddClicked);

    connect(m_colorCombo, &QComboBox::activated, this, [this](int idx) {
        const QString action = m_colorCombo->itemData(idx, ColorActionRole).toString();
        if (action == u"showAll"_qs || action == u"showKnown"_qs) {
            const uint keep = m_lastColorId;
            m_quickAddShowAllColors = (action == u"showAll"_qs);
            populateColorsForItem(m_currentItem);
            const int keepIdx = m_colorCombo->findData(keep, ColorIdRole);
            if (keepIdx >= 0)
                m_colorCombo->setCurrentIndex(keepIdx);
            m_colorCombo->showPopup();
            return;
        }
        const QVariant v = m_colorCombo->itemData(idx, ColorIdRole);
        if (v.isValid() && m_currentItem && (m_compactCockpitMode || (m_view && m_view->isCockpitMode()))) {
            if (const auto *col = BrickLink::core()->color(v.toUInt())) {
                if (View::colorSetCount(m_currentItem, col) == 0)
                    View::noteObservedColor(m_currentItem, col);
            }
        }
    });
    connect(m_colorCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0) {
            if (!m_colorCombo->itemData(idx, ColorActionRole).toString().isEmpty())
                return;
            const QVariant v = m_colorCombo->itemData(idx, ColorIdRole);
            if (v.isValid())
                m_lastColorId = v.toUInt();
            hideHoverPreview();
        }
    });
    connect(m_condCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            Config::inst()->setValue(u"MainWindow/QuickAddBar/Condition"_qs, m_condCombo->itemData(idx).toInt());
    });
    connect(m_mergeCheck, &QCheckBox::toggled, this, [](bool checked) {
        Config::inst()->setValue(u"MainWindow/QuickAddBar/Merge"_qs, checked);
    });

    connect(m_drawerEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_view)
            m_view->setActiveDrawer(text);
    });
    connect(m_newDrawerButton, &QToolButton::clicked, this, &QuickAddBar::promptNewDrawer);
    connect(m_addDockButton, &QToolButton::clicked, this, &QuickAddBar::toggleAddItemsRequested);
    connect(m_scanButton, &QToolButton::clicked, this, &QuickAddBar::multiPartScanRequested);
    if (!MultiPartScanEnabled)
        m_scanButton->hide();

    m_resetGuard = new DatabaseResetGuard(this, [this]() { dropDatabasePointers(); },
                                          [this]() { restoreDatabasePointers(); });

    populateColorsForItem(nullptr);
    languageChange();
    updateAddEnabled();
}

bool QuickAddBar::isDatabaseResetting() const
{
    return m_resetGuard && m_resetGuard->isResetting();
}

void QuickAddBar::dropDatabasePointers()
{
    m_savedCurrentItem = SavedItem(m_currentItem);

    m_searchTimer->stop();
    dismissSuggestions();
    m_currentItem = nullptr;
    m_completerModel->clear();
    populateColorsForItem(nullptr); // only clears the combo box while resetting
    clearScanCandidates();
    updateAddEnabled();
}

void QuickAddBar::restoreDatabasePointers()
{
    const uint colorId = m_lastColorId;

    m_currentItem = std::exchange(m_savedCurrentItem, { }).resolve();
    populateColorsForItem(m_currentItem);
    selectColor(BrickLink::core()->color(colorId));
    updateAddEnabled();
}

QuickAddBar::~QuickAddBar()
{
    delete m_hoverPreview;
    Config::inst()->setValue(u"MainWindow/QuickAddBar/ColorId"_qs, m_lastColorId);
}

void QuickAddBar::attach(View *view)
{
    for (const auto &conn : std::as_const(m_modelConns))
        disconnect(conn);
    m_modelConns.clear();

    if (m_view)
        disconnect(m_view, &View::activeDrawerChanged, this, nullptr);

    m_view = view;
    m_lastScanWasAutoAdded = false;
    if (m_view && m_view->model()) {
        auto clearLot = [this]() { m_lastScanWasAutoAdded = false; };
        m_modelConns.append(connect(m_view->model(), &QAbstractItemModel::rowsRemoved, this, clearLot));
        m_modelConns.append(connect(m_view->model(), &QAbstractItemModel::modelReset, this, clearLot));
    }
    if (m_view) {
        m_drawerEdit->setText(m_view->activeDrawer());
        auto syncDrawerVis = [this](bool on) {
            if (m_drawerEdit)
                m_drawerEdit->setVisible(on);
            if (m_newDrawerButton)
                m_newDrawerButton->setVisible(on);
        };
        syncDrawerVis(m_view->isDrawerModeEnabled());
        connect(m_view, &View::drawerModeChanged, this, syncDrawerVis);
        connect(m_view, &View::activeDrawerChanged, this, [this](const QString &drawer) {
            if (m_drawerEdit->text().trimmed() != drawer)
                m_drawerEdit->setText(drawer);
#if defined(BS_HAS_PHONE_CAMERA)
            if (m_phoneCamera)
                m_phoneCamera->setActiveDrawer(drawer);
#if defined(BS_HAS_PHONE_RELAY)
            if (m_phoneRelay)
                m_phoneRelay->setActiveDrawer(drawer);
#endif
#endif
        });
    } else {
        m_drawerEdit->clear();
    }

    if (m_colorCombo->count() == 0)
        populateColorsForItem(m_currentItem);
    updateAddEnabled();
}

QString QuickAddBar::activeDrawer() const
{
    return m_view ? m_view->activeDrawer() : m_drawerEdit->text().trimmed();
}

void QuickAddBar::setActiveDrawer(const QString &drawer)
{
    const QString trimmed = drawer.trimmed();
    m_drawerEdit->setText(trimmed);
    if (m_view)
        m_view->setActiveDrawer(trimmed);
}

void QuickAddBar::applyScannedDrawer(const QString &code)
{
#if defined(BS_HAS_PHONE_CAMERA)
    handlePhoneDrawerCode(code);
#else
    const QString trimmed = code.trimmed();
    if (trimmed.isEmpty())
        return;
    setActiveDrawer(trimmed);
    if (m_view && m_view->hasDrawerFilter())
        m_view->setDrawerFilter(trimmed);
    showScanMessage(tr("Drawer set: %1").arg(trimmed));
#endif
}

void QuickAddBar::promptNewDrawer()
{
    const QString current = activeDrawer();
    const QString suggested = View::suggestNextDrawer(current);
    const QString next = verifyDrawerCode(suggested, tr("Start New Drawer"));
    if (next.isNull())
        return;

    const QString trimmed = next.trimmed();
    setActiveDrawer(trimmed);
    if (m_view && m_view->isCockpitMode() && !trimmed.isEmpty())
        m_view->setDrawerFilter(trimmed);
    m_statusIsError = false;
    if (!trimmed.isEmpty())
        showStatus(tr("Drawer: %1").arg(trimmed), 4000);
    else
        showStatus(tr("Drawer cleared"), 3000);
    focusSearch();
}

void QuickAddBar::focusSearch()
{
    m_searchEdit->setFocus(Qt::ShortcutFocusReason);
    m_searchEdit->selectAll();
}

void QuickAddBar::setAddItemsDockVisible(bool visible)
{
    if (m_addDockButton->isChecked() != visible)
        m_addDockButton->setChecked(visible);
}

const BrickLink::Color *QuickAddBar::currentColor() const
{
    if (m_currentItem && (!m_currentItem->itemType() || !m_currentItem->itemType()->hasColors()))
        return BrickLink::core()->color(0);

    const int idx = m_colorCombo->currentIndex();
    if (idx >= 0) {
        const QVariant v = m_colorCombo->itemData(idx, ColorIdRole);
        if (v.isValid()) {
            if (const auto *col = BrickLink::core()->color(v.toUInt()))
                return col;
        }
    }
    return BrickLink::core()->color(0);
}

void QuickAddBar::selectItem(const BrickLink::Item *item)
{
    ADD_PERF("quickadd_select");
    if (isDatabaseResetting())
        item = nullptr;
    m_currentItem = item;
    m_updatingSearchText = true;
    if (item)
        m_searchEdit->setText(formatSuggestionLabel(item));
    else
        m_searchEdit->clear();
    m_updatingSearchText = false;

    m_quickAddShowAllColors = false;
    populateColorsForItem(item);
    updateAddEnabled();
    hideHoverPreview();
}

void QuickAddBar::selectColor(const BrickLink::Color *color)
{
    if (!color)
        return;
    const int idx = m_colorCombo->findData(color->id(), ColorIdRole);
    if (idx >= 0) {
        m_colorCombo->setCurrentIndex(idx);
        m_lastColorId = color->id();
    }
}

void QuickAddBar::setQuantity(int qty)
{
    m_qtySpin->setValue(qty);
}

void QuickAddBar::setCondition(BrickLink::Condition cond)
{
    const int idx = m_condCombo->findData(int(cond));
    if (idx >= 0)
        m_condCombo->setCurrentIndex(idx);
}

void QuickAddBar::setMergeEnabled(bool merge)
{
    m_mergeCheck->setChecked(merge);
}

QVector<const BrickLink::Item *> QuickAddBar::rankItems(const QString &query, int maxResults)
{
    QVector<const BrickLink::Item *> result;
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty() || maxResults <= 0 || !BrickLink::core())
        return result;

    const QByteArray qLatin = trimmed.toLatin1().toLower();
    const QString qLower = trimmed.toLower();

    struct ScoredItem {
        const BrickLink::Item *item;
        int score;
    };

    std::vector<ScoredItem> matches;
    matches.reserve(64);

    const auto &allItems = BrickLink::core()->items();
    for (const auto &it : allItems) {
        const QByteArray idLower = it.id().toLower();
        const bool isPart = (it.itemTypeId() == 'P');
        int score = 0;

        if (idLower == qLatin) {
            score = isPart ? 1000 : 900;
        } else if (!qLatin.isEmpty() && idLower.startsWith(qLatin)) {
            score = (isPart ? 750 : 650) - std::min(100, static_cast<int>(idLower.size() - qLatin.size()));
        } else if (!qLatin.isEmpty() && idLower.contains(qLatin)) {
            score = isPart ? 500 : 420;
        } else {
            const QString name = it.name();
            const qsizetype pos = name.indexOf(qLower, 0, Qt::CaseInsensitive);
            if (pos == 0) {
                score = isPart ? 380 : 310;
            } else if (pos > 0) {
                score = (isPart ? 250 : 180) - std::min(60, static_cast<int>(pos));
            }
        }

        if (score > 0)
            matches.push_back({ &it, score });
    }

    const size_t limit = std::min(static_cast<size_t>(maxResults), matches.size());
    std::partial_sort(matches.begin(), matches.begin() + static_cast<std::ptrdiff_t>(limit), matches.end(),
                      [](const ScoredItem &a, const ScoredItem &b) {
        if (a.score != b.score)
            return a.score > b.score;
        return a.item->id() < b.item->id();
    });

    result.reserve(static_cast<qsizetype>(limit));
    for (size_t i = 0; i < limit; ++i)
        result.append(matches[i].item);
    return result;
}

void QuickAddBar::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) {
        languageChange();
    } else if (e->type() == QEvent::ApplicationPaletteChange && m_compactCockpitMode) {
        m_compactCockpitMode = false;
        setCompactCockpitMode(true);
    }
    QFrame::changeEvent(e);
}

void QuickAddBar::dismissSuggestions()
{
    if (m_completer && m_completer->popup() && m_completer->popup()->isVisible())
        m_completer->popup()->hide();
    hideHoverPreview();
}

bool QuickAddBar::eventFilter(QObject *watched, QEvent *event)
{
    // v2.5.4: application-wide guard while the suggestion/Recent popup is open. Never consumes
    // the event, so the click that closes the popup still reaches its target (e.g. + Add).
    if (m_popupGuardActive && m_completer && m_completer->popup()) {
        auto *popup = m_completer->popup();
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick: {
            auto *w = qobject_cast<QWidget *>(watched);
            const bool inPopup = w && ((w == popup) || popup->isAncestorOf(w));
            const bool inEdit = w && ((w == m_searchEdit) || m_searchEdit->isAncestorOf(w));
            const bool inDrop = w && m_recentDropdownBtn && ((w == m_recentDropdownBtn) || m_recentDropdownBtn->isAncestorOf(w));
            if (w && !inPopup && !inEdit && !inDrop)
                dismissSuggestions();
            break;
        }
        case QEvent::NonClientAreaMouseButtonPress:
        case QEvent::ApplicationDeactivate:
            dismissSuggestions();
            break;
        case QEvent::WindowDeactivate:
            if (watched == popup || watched == window())
                dismissSuggestions();
            break;
        case QEvent::KeyPress:
            if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
                dismissSuggestions();
            break;
        default:
            break;
        }
    }
    if (m_completer && m_completer->popup() && (watched == m_completer->popup() || watched == m_completer->popup()->viewport())) {
        if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            const QModelIndex idx = m_completer->popup()->indexAt(me->pos());
            if (idx.isValid()) {
                const QByteArray fullId = idx.data(ItemFullIdRole).toByteArray();
                if (fullId.size() >= 2) {
                    if (const auto *it = BrickLink::core()->item(fullId.at(0), fullId.mid(1))) {
                        const uint colorId = idx.data(Qt::UserRole + 2).toUInt();
                        const auto *col = colorId ? BrickLink::core()->color(colorId) : it->defaultColor();
                        showHoverPreview(it, col, m_completer->popup()->viewport()->mapToGlobal(me->pos()));
                    }
                }
            } else {
                hideHoverPreview();
            }
        } else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) {
            hideHoverPreview();
        }
        if (watched == m_completer->popup() && event->type() == QEvent::Show && !m_popupGuardActive) {
            qApp->installEventFilter(this);
            m_popupGuardActive = true;
        }
        if (watched == m_completer->popup() && event->type() == QEvent::Hide && m_popupGuardActive) {
            qApp->removeEventFilter(this);
            m_popupGuardActive = false;
        }
    }
    if (watched == m_searchEdit) {
        if (event->type() == QEvent::Enter && m_currentItem
            && !(m_completer->popup() && m_completer->popup()->isVisible())) {
            showHoverPreview(m_currentItem, currentColor(), m_searchEdit->mapToGlobal(QPoint(m_searchEdit->width(), m_searchEdit->height())));
        } else if (event->type() == QEvent::Leave) {
            if (!(m_completer->popup() && m_completer->popup()->isVisible()))
                hideHoverPreview();
        }
    }
    // v2.5.4: the Recent dropdown only opens on an explicit user action: a click in the
    // search box, or focus arriving by mouse, shortcut or Tab. Programmatic focus
    // (OtherFocusReason, e.g. after a webcam/phone scan adds a part) must never open it.
    if (watched == m_searchEdit && m_searchEdit->text().trimmed().isEmpty()) {
        bool explicitOpen = false;
        if (event->type() == QEvent::MouseButtonPress) {
            explicitOpen = (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton);
        } else if (event->type() == QEvent::FocusIn) {
            const auto reason = static_cast<QFocusEvent *>(event)->reason();
            explicitOpen = (reason == Qt::MouseFocusReason) || (reason == Qt::ShortcutFocusReason)
                           || (reason == Qt::TabFocusReason) || (reason == Qt::BacktabFocusReason);
        }
        if (explicitOpen)
            QTimer::singleShot(0, this, [this]() { showQuickAddHistory(); });
    }
    if (watched == m_searchEdit && event->type() == QEvent::FocusOut) {
        const auto reason = static_cast<QFocusEvent *>(event)->reason();
        QTimer::singleShot(0, this, [this, reason]() {
            if (!m_completer || !m_completer->popup() || !m_completer->popup()->isVisible())
                return;
            QWidget *fw = QApplication::focusWidget();
            const bool inPopup = fw && (fw == m_completer->popup() || m_completer->popup()->isAncestorOf(fw));
            if (reason == Qt::ActiveWindowFocusReason)
                return; // handled by WindowDeactivate
            if (!m_searchEdit->hasFocus() && !inPopup)
                dismissSuggestions();
        });
    }
    if (event->type() == QEvent::Wheel && ((watched == m_qtySpin) || (watched == m_colorCombo) || (m_qtySpin && m_qtySpin->isAncestorOf(qobject_cast<QWidget *>(watched))) || (m_colorCombo && m_colorCombo->isAncestorOf(qobject_cast<QWidget *>(watched))))) {
        auto *we = static_cast<QWheelEvent *>(event);
        // An open dropdown scrolls; its wheel events must not change the selected color.
        auto *wheelWidget = qobject_cast<QWidget *>(watched);
        if (QApplication::activePopupWidget()
            || (m_colorCombo && m_colorCombo->view() && wheelWidget
                && (wheelWidget == m_colorCombo->view() || m_colorCombo->view()->isAncestorOf(wheelWidget)
                    || wheelWidget == m_colorCombo->view()->window())))
            return QFrame::eventFilter(watched, event);
        const bool qtyFocused = m_qtySpin && (m_qtySpin->hasFocus() || m_qtySpin->isAncestorOf(QApplication::focusWidget()));
        const bool colorFocused = m_colorCombo && (m_colorCombo->hasFocus() || m_colorCombo->isAncestorOf(QApplication::focusWidget()));
        const bool onQty = (watched == m_qtySpin) || (m_qtySpin && m_qtySpin->isAncestorOf(qobject_cast<QWidget *>(watched)));
        const bool onColor = (watched == m_colorCombo) || (m_colorCombo && m_colorCombo->isAncestorOf(qobject_cast<QWidget *>(watched)));
        if ((onQty && !qtyFocused) || (onColor && !colorFocused))
            return QFrame::eventFilter(watched, event);
        int dy = we->angleDelta().y();
        if (dy == 0)
            dy = we->pixelDelta().y();
        if (dy == 0)
            return true;
        if (onQty) {
            m_qtySpin->setProperty("quickAddWheelQty", true);
            m_qtySpin->stepBy(dy > 0 ? 1 : -1);
            return true;
        }
        if (onColor && m_colorCombo->isEnabled()) {
            QVector<int> rows;
            for (int i = 0; i < m_colorCombo->count(); ++i) {
                if (!m_colorCombo->itemData(i, ColorActionRole).toString().isEmpty())
                    continue;
                if (m_colorCombo->itemText(i).isEmpty() && !m_colorCombo->itemData(i, ColorIdRole).isValid())
                    continue;
                if (!m_colorCombo->itemData(i, ColorIdRole).isValid())
                    continue;
                rows.append(i);
            }
            if (rows.isEmpty())
                return true;
            const int recommended = rows.constFirst();
            const int cur = m_colorCombo->currentIndex();
            int pos = rows.indexOf(cur);
            int next = recommended;
            if (cur == recommended || m_colorCombo->property("quickAddColorWheelStarted").toBool()) {
                if (pos < 0)
                    pos = 0;
                pos += (dy > 0 ? -1 : 1); // wheel down moves downward
                if (pos < 0)
                    pos = rows.size() - 1;
                if (pos >= rows.size())
                    pos = 0;
                next = rows.at(pos);
            }
            m_colorCombo->setProperty("quickAddColorWheelStarted", true);
            m_colorCombo->setCurrentIndex(next);
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress) {
        auto *down = static_cast<QKeyEvent *>(event);
        if (watched == m_searchEdit && down->key() == Qt::Key_Down && m_searchEdit->text().trimmed().isEmpty()
            && !(m_completer->popup() && m_completer->popup()->isVisible())) {
            showQuickAddHistory();
            return true;
        }
        auto *ke = static_cast<QKeyEvent *>(event);
        const bool isEnter = (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter);
        if (watched == m_searchEdit && isEnter) {
            if (m_completer->popup() && m_completer->popup()->isVisible()) {
                const QModelIndex cur = m_completer->popup()->currentIndex();
                if (cur.isValid()) {
                    onCompletionActivated(cur);
                    m_completer->popup()->hide();
                }
            }
            onAddClicked();
            return true;
        }
        if (watched == m_qtySpin && isEnter) {
            onAddClicked();
            return true;
        }
        // After Quick-Add, focus stays in the cleared search box. With a row selected,
        // Del and Ctrl+Z should still act on the document when the search box is empty.
        if (watched == m_searchEdit && m_view && m_view->isCockpitMode() && m_searchEdit->text().isEmpty()
            && !m_view->selectedLots().isEmpty()) {
            if (ke->key() == Qt::Key_Delete && ke->modifiers() == Qt::NoModifier) {
                if (m_view->softDeleteSelectedLots())
                    return true;
            }
            if (ke->matches(QKeySequence::Undo)) {
                if (auto *a = ActionManager::inst()->qAction("edit_undo")) {
                    if (a->isEnabled())
                        a->trigger();
                    return true;
                }
            }
            if (ke->matches(QKeySequence::Redo)) {
                if (auto *a = ActionManager::inst()->qAction("edit_redo")) {
                    if (a->isEnabled())
                        a->trigger();
                    return true;
                }
            }
        }
    }
    return QFrame::eventFilter(watched, event);
}

void QuickAddBar::languageChange()
{
    m_drawerEdit->setPlaceholderText(tr("Drawer..."));
    m_drawerEdit->setToolTip(tr("Active drawer for this file (auto-fills Remarks on every added part)"));
    m_newDrawerButton->setText(tr("New Drawer"));
    m_newDrawerButton->setToolTip(tr("Start a new drawer (auto-fills Remarks)"));
    m_searchEdit->setPlaceholderText(tr("Quick add: type part # or name (e.g. 3001)..."));
    m_searchEdit->setToolTip(tr("Type a part ID or name and press Enter to add directly to the list"));
    m_colorCombo->setToolTip(tr("Color (known colors for the selected item are listed first)"));
    m_qtySpin->setPrefix(tr("Qty: "));
    m_qtySpin->setToolTip(tr("Quantity to add"));
    m_condCombo->setItemText(0, tr("New"));
    m_condCombo->setItemText(1, tr("Used"));
    m_condCombo->setToolTip(tr("Condition"));
    m_mergeCheck->setText(tr("Merge"));
    m_mergeCheck->setToolTip(tr("Consolidate with an existing matching lot if present"));
    m_addButton->setText(tr("Add"));
    m_addButton->setToolTip(tr("Add item to current document (Enter)"));
    m_addDockButton->setText(tr("Add Items"));
    m_addDockButton->setToolTip(tr("Show or hide the dockable Add Items panel"));
    m_scanButton->setText(tr("Multi-Part"));
    m_scanButton->setToolTip(tr("Open the Multi-Part Scanner panel"));
#if defined(BS_HAS_PHONE_CAMERA)
    m_phoneButton->setText(tr("Phone"));
    m_phoneButton->setToolTip(isPhoneCameraRunning()
            ? tr("Phone Camera (running — click to show the QR code or disconnect)")
            : tr("Scan a single part with your phone camera (shows a QR code)"));
#endif
}

void QuickAddBar::populateColorsForItem(const BrickLink::Item *item)
{
    ADD_PERF("quickadd_colors");
    const uint preferredColorId = m_lastColorId;
    const bool cockpit = m_compactCockpitMode || (m_view && m_view->isCockpitMode());

    m_colorCombo->setProperty("quickAddColorWheelStarted", false);
    m_colorCombo->blockSignals(true);
    m_colorCombo->clear();

    if (!BrickLink::core() || BrickLink::core()->colors().empty() || isDatabaseResetting()) {
        m_colorCombo->setEnabled(false);
        m_colorCombo->blockSignals(false);
        return;
    }

    if (item && (!item->itemType() || !item->itemType()->hasColors())) {
        if (const auto *na = BrickLink::core()->color(0)) {
            m_colorCombo->addItem(colorSwatchIcon(na), na->name());
            m_colorCombo->setItemData(0, na->id(), ColorIdRole);
        }
        m_colorCombo->setCurrentIndex(0);
        m_colorCombo->setEnabled(false);
        m_colorCombo->blockSignals(false);
        return;
    }

    m_colorCombo->setEnabled(true);

    auto setCount = [](const BrickLink::Item *it, const BrickLink::Color *c) {
        return View::colorSetCount(it, c);
    };
    auto setsLabel = [](int cnt) -> QString {
        if (cnt == 1)
            return QStringLiteral("1 set");
        return QString::number(cnt) + QStringLiteral(" sets"); // fixed below
    };

    if (!cockpit || !item) {
        QVector<const BrickLink::Color *> known;
        if (item) {
            known = item->knownColors();
            std::sort(known.begin(), known.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
                return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
            });
        }

        QVector<const BrickLink::Color *> others;
        const auto &allColors = BrickLink::core()->colors();
        others.reserve(static_cast<qsizetype>(allColors.size()));
        for (const auto &c : allColors) {
            if (!known.contains(&c))
                others.append(&c);
        }
        std::sort(others.begin(), others.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });

        for (const auto *c : std::as_const(known)) {
            const int row = m_colorCombo->count();
            m_colorCombo->addItem(colorSwatchIcon(c), c->name());
            m_colorCombo->setItemData(row, c->id(), ColorIdRole);
        }
        if (!known.isEmpty() && !others.isEmpty())
            m_colorCombo->insertSeparator(m_colorCombo->count());
        for (const auto *c : std::as_const(others)) {
            const int row = m_colorCombo->count();
            m_colorCombo->addItem(colorSwatchIcon(c), c->name());
            m_colorCombo->setItemData(row, c->id(), ColorIdRole);
        }

        int targetIdx = m_colorCombo->findData(preferredColorId, ColorIdRole);
        if (targetIdx < 0 && item && item->defaultColor())
            targetIdx = m_colorCombo->findData(item->defaultColor()->id(), ColorIdRole);
        if (targetIdx < 0 && m_colorCombo->count() > 0)
            targetIdx = 0;
        if (targetIdx >= 0)
            m_colorCombo->setCurrentIndex(targetIdx);
        m_colorCombo->blockSignals(false);
        return;
    }

    // Cockpit: known (>0 sets) plus locally observed custom colors, most common first.
    struct Row { const BrickLink::Color *col; int sets; bool custom; };
    QVector<Row> knownRows;
    const auto appears = item->appearsIn();
    const bool usesNA = View::itemUsesNotApplicableColor(item);
    for (auto it = appears.cbegin(); it != appears.cend(); ++it) {
        if (!it.key() || (it.key()->id() == 0 && !usesNA))
            continue;
        const int cnt = static_cast<int>(it.value().size());
        if (cnt > 0)
            knownRows.append(Row { it.key(), cnt, false });
    }
    for (const auto *obs : View::observedColorsForItem(item)) {
        bool present = false;
        for (const auto &r : knownRows) {
            if (r.col == obs) { present = true; break; }
        }
        if (!present)
            knownRows.append(Row { obs, setCount(item, obs), true });
    }
    std::sort(knownRows.begin(), knownRows.end(), [](const Row &a, const Row &b) {
        if (a.sets != b.sets)
            return a.sets > b.sets;
        return a.col->name().compare(b.col->name(), Qt::CaseInsensitive) < 0;
    });

    auto addColorRow = [&](const BrickLink::Color *c, int sets, bool custom) {
        const int row = m_colorCombo->count();
        QString label = c->name();
        if (sets > 0)
            label += u" ("_qs + setsLabel(sets) + u")"_qs;
        else if (custom)
            label += u" (★ Custom)"_qs;
        else
            label += u" (unrecorded)"_qs;
        m_colorCombo->addItem(colorSwatchIcon(c), label);
        m_colorCombo->setItemData(row, c->id(), ColorIdRole);
    };

    if (m_quickAddShowAllColors) {
        const int knownRow = m_colorCombo->count();
        m_colorCombo->addItem(tr("Show known colors only"));
        m_colorCombo->setItemData(knownRow, QStringLiteral("showKnown"), ColorActionRole);
        m_colorCombo->insertSeparator(m_colorCombo->count());
    }

    if (usesNA) {
        if (const auto *na = BrickLink::core()->color(0)) {
            bool present = false;
            for (const auto &r : knownRows) {
                if (r.col == na) { present = true; break; }
            }
            if (!present)
                knownRows.prepend(Row { na, setCount(item, na), false });
        }
    }

    for (const auto &r : std::as_const(knownRows))
        addColorRow(r.col, r.sets, r.custom);

    if (m_quickAddShowAllColors) {
        QVector<const BrickLink::Color *> others;
        for (const auto &c : BrickLink::core()->colors()) {
            bool present = false;
            for (const auto &r : knownRows) {
                if (r.col == &c) { present = true; break; }
            }
            if (!present)
                others.append(&c);
        }
        std::sort(others.begin(), others.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        if (!others.isEmpty())
            m_colorCombo->insertSeparator(m_colorCombo->count());
        for (const auto *c : std::as_const(others))
            addColorRow(c, 0, false);
    } else if (!knownRows.isEmpty()) {
        m_colorCombo->insertSeparator(m_colorCombo->count());
        const int allRow = m_colorCombo->count();
        m_colorCombo->addItem(tr("Show all colors…"));
        m_colorCombo->setItemData(allRow, QStringLiteral("showAll"), ColorActionRole);
    } else {
        // No known colors: show everything so the dropdown is never empty.
        for (const auto &c : BrickLink::core()->colors())
            addColorRow(&c, 0, false);
    }

    int targetIdx = -1;
    const BrickLink::Color *locked = (m_view && m_view->isColorLockEnabled()) ? m_view->lockedColor() : nullptr;
    if (usesNA) {
        bool onlyNA = true;
        for (const auto &r : knownRows) {
            if (r.col && r.col->id() != 0 && !r.custom) { onlyNA = false; break; }
        }
        if (onlyNA)
            targetIdx = m_colorCombo->findData(0u, ColorIdRole);
    }
    if (targetIdx < 0 && locked)
        targetIdx = m_colorCombo->findData(locked->id(), ColorIdRole);
    if (targetIdx < 0 && !knownRows.isEmpty())
        targetIdx = m_colorCombo->findData(knownRows.constFirst().col->id(), ColorIdRole);
    if (targetIdx < 0)
        targetIdx = m_colorCombo->findData(preferredColorId, ColorIdRole);
    if (targetIdx < 0 && item->defaultColor())
        targetIdx = m_colorCombo->findData(item->defaultColor()->id(), ColorIdRole);
    if (targetIdx < 0) {
        for (int i = 0; i < m_colorCombo->count(); ++i) {
            if (m_colorCombo->itemData(i, ColorIdRole).isValid()) {
                targetIdx = i;
                break;
            }
        }
    }
    if (targetIdx >= 0) {
        m_colorCombo->setCurrentIndex(targetIdx);
        const QVariant v = m_colorCombo->itemData(targetIdx, ColorIdRole);
        if (v.isValid())
            m_lastColorId = v.toUInt();
    }
    m_colorCombo->blockSignals(false);
}

void QuickAddBar::updateSuggestions()
{
    const QString text = m_searchEdit->text().trimmed();
    m_completerModel->clear();
    if (isDatabaseResetting())
        return;

    if (text.isEmpty()) {
        m_currentItem = nullptr;
        updateAddEnabled();
        return;
    }

    const auto ranked = rankItems(text, 20);
    for (const auto *it : ranked) {
        auto *rowItem = new QStandardItem(formatSuggestionLabel(it));
        rowItem->setData(it->itemTypeAndId(), ItemFullIdRole);
        const BrickLink::Color *thumbColor = it->defaultColor();
        rowItem->setIcon(itemThumbnailIcon(it, thumbColor));
        m_completerModel->appendRow(rowItem);
    }

    // Auto-select exact ID match in the background so Enter works immediately
    const QByteArray qLower = text.toLatin1().toLower();
    if (!ranked.isEmpty() && ranked.first()->id().toLower() == qLower) {
        m_currentItem = ranked.first();
        populateColorsForItem(m_currentItem);
    }

    updateAddEnabled();

    if (!ranked.isEmpty() && m_searchEdit->hasFocus())
        m_completer->complete();
}

void QuickAddBar::onCompletionActivated(const QModelIndex &index)
{
    const QByteArray fullId = index.data(ItemFullIdRole).toByteArray();
    if (fullId.size() < 2)
        return;
    if (const auto *it = BrickLink::core()->item(fullId.at(0), fullId.mid(1))) {
        selectItem(it);
        const uint colorId = index.data(Qt::UserRole + 2).toUInt();
        if (m_showingQuickAddHistory && colorId != 0) {
            if (const auto *col = BrickLink::core()->color(colorId))
                selectColor(col);
        }
        m_showingQuickAddHistory = false;
    }
}

const BrickLink::Item *QuickAddBar::resolveCurrentInput()
{
    if (m_currentItem)
        return m_currentItem;
    if (isDatabaseResetting())
        return nullptr;

    const QString text = m_searchEdit->text().trimmed();
    if (text.isEmpty())
        return nullptr;

    // If user typed "3001 — Brick 2 x 4", extract leading token before " — "
    const qsizetype sepIdx = text.indexOf(u" — "_qs);
    const QString lookup = (sepIdx > 0) ? text.left(sepIdx).trimmed() : text;

    const auto ranked = rankItems(lookup, 1);
    if (!ranked.isEmpty()) {
        m_currentItem = ranked.first();
        populateColorsForItem(m_currentItem);
        return m_currentItem;
    }
    return nullptr;
}

bool QuickAddBar::addCurrentItem(const QString &scanDrawer, const BrickLink::Color *forcedColor,
                                 int boxCount, const QString &boxNote)
{
    AddPerf::Root addPerfRoot;
    if (!m_view || !m_view->model())
        return false;

    const BrickLink::Item *item = resolveCurrentInput();
    if (!item)
        return false;

    const BrickLink::Color *color = forcedColor ? forcedColor : currentColor();
    auto *lot = new BrickLink::Lot(item, color);
    // A verified multi-part box is one lot change, so one undo removes all of it.
    lot->setQuantity(boxCount > 1 ? boxCount : (!boxNote.isEmpty() ? 1 : m_qtySpin->value()));
    lot->setCondition(static_cast<BrickLink::Condition>(m_condCombo->currentData().toInt()));
    if (lot->itemType() && lot->itemType()->hasSubConditions())
        lot->setSubCondition(BrickLink::SubCondition::Complete);

    const int qty = lot->quantity();
    const QString itemId = QString::fromLatin1(item->id());
    const QString colorName = color ? color->name() : QString();

    if (!m_view || m_view->isDrawerModeEnabled()) {
        const QString drawer = scanDrawer.isEmpty() ? m_drawerEdit->text().trimmed() : scanDrawer;
        if (!drawer.isEmpty())
            lot->setRemarks(drawer);
    }

    // This may open the drawer prompt: anything can happen in there, including a change of m_view
    const QPointer<View> view = m_view;
    if (!view->addLotWithDrawer(lot, m_mergeCheck->isChecked()) || !view)
        return false; // cancelled by the Cockpit empty-drawer guard

    // Preserve Brickognize scan candidates & recommended color even when Auto-Add is OFF
    if (!m_lastCandidates.isEmpty()) {
        if (auto *addedLot = view->lastAddedLot()) {
            bool matchesScan = false;
            for (const auto &c : std::as_const(m_lastCandidates)) {
                if (c.item == item) {
                    matchesScan = true;
                    break;
                }
            }
            if (matchesScan) {
                QVector<View::LotScanCandidate> viewCands;
                viewCands.reserve(m_lastCandidates.size());
                for (const auto &c : std::as_const(m_lastCandidates))
                    viewCands.append(View::LotScanCandidate { c.item, c.color, c.score });
                view->setLotScanCandidates(addedLot, viewCands, m_lastScanPhoto);
            }
        }
    }

    const QString fullMsg = (!colorName.isEmpty() && color && color->id() != 0)
            ? tr("Added %1× %2 (%3)").arg(qty).arg(itemId, colorName)
            : tr("Added %1× %2").arg(qty).arg(itemId);
    if (boxNote.isEmpty()) {
        m_statusLabel->setToolTip(fullMsg);
        m_statusIsError = false;
        showStatus(tr("✓ %1× %2").arg(qty).arg(itemId));
    } else {
        m_statusLabel->setToolTip(fullMsg + u" — "_qs + boxNote);
        m_statusIsError = false;
        showStatus(tr("✓ %1× %2").arg(qty).arg(itemId) + u" — "_qs + boxNote);
    }

    rememberQuickAddHistory(item, color);

    if (m_view && m_view->isCockpitMode()) {
        m_searchEdit->clear();
        m_currentItem = nullptr;
        updateAddEnabled();
        if (!PhoneAddFeedback::keepFocus)
            m_searchEdit->setFocus();
    } else if (!PhoneAddFeedback::keepFocus) {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    }
    return true;
}

void QuickAddBar::onAddClicked()
{
    addCurrentItem();
}

void QuickAddBar::updateAddEnabled()
{
    const bool hasDoc = (m_view && m_view->model());
    const bool hasInput = (m_currentItem != nullptr) || !m_searchEdit->text().trimmed().isEmpty();
    m_addButton->setEnabled(hasDoc && hasInput);
}

void QuickAddBar::showStatus(const QString &text, int durationMs)
{
    m_statusLabel->setText(text);
    const bool suppressForRunnerUp = m_compactCockpitMode && !m_statusIsError
            && (!m_lastCandidates.isEmpty() || PhoneAddFeedback::active);
    m_statusLabel->setVisible(!text.isEmpty() && !suppressForRunnerUp);
    const bool isDark = palette().color(QPalette::Window).lightness() < 128;
    if (m_statusIsError) {
        m_statusLabel->setStyleSheet(isDark
                ? u"QLabel#quickAddStatus { color: #f87171; padding: 0 4px; }"_qs
                : u"QLabel#quickAddStatus { color: #b42318; padding: 0 4px; }"_qs);
    } else {
        m_statusLabel->setStyleSheet(isDark
                ? u"QLabel#quickAddStatus { color: #4ade80; padding: 0 4px; }"_qs
                : u"QLabel#quickAddStatus { color: #1a7f37; padding: 0 4px; }"_qs);
    }
    m_statusTimer->start(durationMs);
}

void QuickAddBar::showScanMessage(const QString &text, bool error)
{
    m_statusIsError = error;
    m_statusLabel->setToolTip(text);
    showStatus(text, error ? 6000 : 12000);
}

void QuickAddBar::setAutoAddOnScan(bool enabled)
{
    if (m_autoAddOnScan == enabled)
        return;
    m_autoAddOnScan = enabled;
    Config::inst()->setValue(u"MainWindow/QuickAddBar/AutoAddOnScan"_qs, enabled);
    emit autoAddOnScanChanged(enabled);
    if (m_phoneCamera)
        m_phoneCamera->setAutoAddEnabled(enabled);
}

BrickLink::Lot *QuickAddBar::lastAutoAddedLot() const
{
    return (m_view && m_lastScanWasAutoAdded) ? m_view->lastPhoneScanLot() : nullptr;
}

bool QuickAddBar::hasAutoAddedLot() const
{
    return lastAutoAddedLot() != nullptr;
}

void QuickAddBar::setCompactCockpitMode(bool compact)
{
    if (m_compactCockpitMode == compact)
        return;
    m_compactCockpitMode = compact;
    if (m_drawerEdit)
        m_drawerEdit->setVisible(!compact);
    if (m_newDrawerButton)
        m_newDrawerButton->setVisible(!compact);
    if (m_drawerDivider)
        m_drawerDivider->setVisible(!compact);
    if (m_rightDivider)
        m_rightDivider->setVisible(!compact);
    if (m_addDockButton)
        m_addDockButton->setVisible(!compact);
    if (m_scanButton)
        m_scanButton->setVisible(MultiPartScanEnabled && !compact);
#if defined(BS_HAS_PHONE_CAMERA)
    if (m_phoneButton)
        m_phoneButton->setVisible(!compact);
#endif
    if (compact) {
        setMinimumWidth(0);
        if (m_searchEdit)
            m_searchEdit->setMinimumWidth(80);
        if (m_colorCombo)
            m_colorCombo->setMinimumWidth(90);
        const bool isDark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        setStyleSheet(isDark
            ? u"QFrame#QuickAddBar { background: #1F2630; border-bottom: 1px solid #2D3748; } "
              "QPushButton#quickAddButton { background: #0B556E; color: #FFFFFF; border: none; border-radius: 6px; padding: 5px 14px; font-weight: 600; } "
              "QPushButton#quickAddButton:hover { background: #0F6A88; }"_qs
            : u"QFrame#QuickAddBar { background: #FFFFFF; border-bottom: 1px solid #DCE3EA; } "
              "QPushButton#quickAddButton { background: #033D4F; color: #FFFFFF; border: none; border-radius: 6px; padding: 5px 14px; font-weight: 600; } "
              "QPushButton#quickAddButton:hover { background: #055068; }"_qs);
        if (m_addButton)
            m_addButton->setIcon(QIcon());
        if (m_statusLabel && !m_lastCandidates.isEmpty())
            m_statusLabel->setVisible(false);
    } else {
        setStyleSheet(u"QFrame#QuickAddBar { border-bottom: 1px solid palette(mid); }"_qs);
        if (m_addButton)
            m_addButton->setIcon(QIcon::fromTheme(u"vcs-added"_qs));
    }
}

void QuickAddBar::clearScanCandidates()
{
    m_lastCandidates.clear();
    m_lastScanPhoto = QImage();
    m_activeCandidateIndex = -1;
    m_lastScanWasAutoAdded = false;
    emit scanCandidatesChanged();
}

void QuickAddBar::showNextScanChoice()
{
    const auto dialogs = findChildren<QDialog *>(u"ScanConfidencePick"_qs, Qt::FindDirectChildrenOnly);
    QDialog *next = nullptr;
    for (auto *d : dialogs) {
        if (d->property("scanChoiceDone").toBool())
            continue;
        if (d->isVisible())
            return;
        if (!next)
            next = d;
    }
    if (next) {
        next->show();
        next->raise();
    }
}

void QuickAddBar::holdScanForChoice(const QVector<ScanCandidate> &candidates, const QImage &photo,
                                    const View::ScanTarget &target, const QJsonObject &phoneScan)
{
    struct HeldCandidate {
        SavedItem item;
        SavedColor color;
        double score;
    };
    auto held = std::make_shared<QVector<HeldCandidate>>();
    const QString scanLog = ScanScores::state().current;
    if (auto *entry = ScanScores::find(scanLog)) {
        entry->action = u"pick"_qs;
        ScanScores::write(*entry);
    }
    double topScore = 0.0;
    for (const auto &c : candidates) {
        if (c.item && std::isfinite(c.score))
            topScore = std::max(topScore, c.score);
    }
    auto *dialog = new QDialog(this);
    dialog->setObjectName(u"ScanConfidencePick"_qs);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::NonModal);
    if (!phoneScan.isEmpty())
        dialog->setAttribute(Qt::WA_ShowWithoutActivating);
    dialog->setWindowTitle(tr("Choose the scanned part"));

    auto *layout = new QVBoxLayout(dialog);
    auto *heading = new QLabel(tr("Top match: %1. The auto-add threshold is %2%. Nothing was added. Choose the correct part to add it.")
                               .arg(ScanScores::percent(topScore)).arg(ScanScores::thresholdPercent()), dialog);
    heading->setObjectName(u"ScanConfidencePickScore"_qs);
    heading->setWordWrap(true);
    layout->addWidget(heading);

    if (!photo.isNull()) {
        auto *picture = new QLabel(dialog);
        picture->setAlignment(Qt::AlignCenter);
        picture->setPixmap(QPixmap::fromImage(photo.scaled(240, 140, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        layout->addWidget(picture);
    }

    auto *list = new QListWidget(dialog);
    list->setObjectName(u"ScanConfidencePickList"_qs);
    list->setIconSize(QSize(36, 36));
    layout->addWidget(list);

    const BrickLink::Item *first = nullptr;
    double firstScore = 0.0;
    for (const auto &c : candidates) {
        if (!c.item)
            continue;
        if (!first) {
            first = c.item;
            firstScore = c.score;
        }
        bool duplicate = false;
        for (const auto &h : std::as_const(*held)) {
            if (h.item.resolve() == c.item && h.color.resolve() == c.color)
                duplicate = true;
        }
        if (duplicate || held->size() >= 16)
            continue;
        held->append({ SavedItem(c.item), SavedColor(c.color), c.score });
        QString text = u"%1 — %2 (%3%)"_qs.arg(QString::fromLatin1(c.item->id()), QString(c.item->name()))
                           .arg(qBound(0, qRound(c.score * 100.0), 100));
        if (c.color && c.color->id() != 0)
            text += u" · "_qs + QString(c.color->name());
        auto *row = new QListWidgetItem(itemThumbnailIcon(c.item, c.color), text, list);
        row->setSizeHint(QSize(360, 44));
    }
    list->setCurrentRow(0);
    list->setMinimumSize(360, qMin(5, qMax(1, list->count())) * 46 + 8);

    auto *selectedPicture = new QLabel(dialog);
    selectedPicture->setObjectName(u"ScanConfidencePickPicture"_qs);
    selectedPicture->setFixedHeight(110);
    selectedPicture->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    selectedPicture->setAlignment(Qt::AlignCenter);
    selectedPicture->setCursor(Qt::PointingHandCursor);
    selectedPicture->setToolTip(tr("Click to switch between 2D and 3D"));
    layout->addWidget(selectedPicture);
    auto showSelected = [this, list, held, selectedPicture](int row) {
        if (isDatabaseResetting() || row < 0 || row >= held->size())
            return;
        const auto *it = held->at(row).item.resolve();
        const auto *co = held->at(row).color.resolve();
        PictureWidget::attachInline3D(selectedPicture, it, co);
        selectedPicture->clear();
        if (it && BrickLink::core() && BrickLink::core()->pictureCache()) {
            if (auto pic = BrickLink::core()->pictureCache()->picture(it, co, true);
                pic && pic->isValid() && !pic->image().isNull())
                selectedPicture->setPixmap(QPixmap::fromImage(
                    pic->image().scaled(180, 106, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        }
        if (selectedPicture->pixmap().isNull() && it)
            selectedPicture->setText(QString::fromLatin1(it->id()));
    };
    connect(list, &QListWidget::currentRowChanged, dialog, showSelected);
    showSelected(0);

    auto *buttons = new QDialogButtonBox(dialog);
    auto *add = buttons->addButton(tr("Add selected part"), QDialogButtonBox::AcceptRole);
    add->setObjectName(u"ScanConfidencePickAdd"_qs);
    auto *discard = buttons->addButton(tr("Discard scan"), QDialogButtonBox::RejectRole);
    discard->setObjectName(u"ScanConfidencePickDiscard"_qs);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(list, &QListWidget::itemClicked, dialog, [dialog](QListWidgetItem *) { dialog->accept(); });

    connect(dialog, &QDialog::finished, this, [this, dialog, list, held, photo, target, phoneScan, scanLog](int result) {
        if (dialog->property("scanChoiceDone").toBool())
            return;
        ScanScores::Scope scanLogScope(scanLog);
        dialog->setProperty("scanChoiceDone", true);
        dialog->hide();
        QPointer<QuickAddBar> self(this);
        const int index = list->currentRow();
        if (result == QDialog::Accepted && index >= 0 && index < held->size()) {
            if (isDatabaseResetting()) {
                showScanMessage(tr("Database update in progress — try again"), true);
            } else {
                const auto &h = held->at(index);
                const auto *item = h.item.resolve();
                if (item) {
                    ScanScores::choose(scanLog, item, h.color.resolve());
                    ScanCandidate chosen { item, h.color.resolve(), h.score };
                    QVector<ScanCandidate> selected { chosen };
                    for (int i = 0; i < held->size(); ++i) {
                        if (i == index)
                            continue;
                        const auto &other = held->at(i);
                        if (const auto *oi = other.item.resolve())
                            selected.append(ScanCandidate { oi, other.color.resolve(), other.score, true });
                    }
                    applyScannedCandidates(selected, photo, target, phoneScan, true);
                } else {
                    showScanMessage(tr("The selected part is no longer available — scan again"), true);
                }
            }
        }
        if (self)
            QTimer::singleShot(0, this, &QuickAddBar::showNextScanChoice);
    });

    connect(dialog, &QDialog::rejected, dialog, [scanLog]() {
        ScanScores::decision(scanLog, u"discarded"_qs);
    });

    const QString message = tr("Not added — choose the scanned part (%1%)")
                                .arg(qBound(0, qRound(firstScore * 100.0), 100));
    showScanMessage(message);
#if defined(BS_HAS_PHONE_CAMERA)
    if (!phoneScan.isEmpty()) {
        QJsonObject fb {
            { u"status"_qs, u"variant"_qs },
            { u"cue"_qs, tr("Choose the part in BrickStore") },
            { u"itemId"_qs, QString() },
            { u"itemName"_qs, tr("Not added — choose the part in BrickStore") },
            { u"phoneScanId"_qs, phoneScan.value(u"phoneScanId"_qs).toInt() },
            { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
        };
        if (phoneScan.contains(u"clientScan"_qs))
            fb.insert(u"clientScan"_qs, phoneScan.value(u"clientScan"_qs));
        pushPhoneFeedback(fb);
    }
#endif
    showNextScanChoice();
}

double QuickAddBar::AutoAddMinimumScore()
{
    return ScanScores::threshold();
}

void QuickAddBar::applyScannedCandidates(const QVector<ScanCandidate> &candidates, const QImage &photo,
                                         const View::ScanTarget &target, const QJsonObject &phoneScan, bool chosenCandidate,
                                         int boxCount, const QString &boxNote, bool confirmedPick)
{
    AddPerf::Root addPerfRoot;
    int effectiveBoxCount = std::max(1, boxCount);
    QString effectiveBoxNote = boxNote;
    QString scanLog = ScanScores::state().current;
    if (scanLog.isEmpty()) {
        scanLog = ScanScores::begin(candidates,
                                    phoneScan.isEmpty() ? u"scanner"_qs : u"phone"_qs,
                                    chosenCandidate ? u"pick"_qs : u"scan"_qs);
    }
    ScanScores::Scope scanLogScope(scanLog);
    if (isDatabaseResetting()) {
        showScanMessage(tr("Database update in progress — try again"), true);
        return;
    }

    if (View::isDrawerPromptOpen()) {
        const auto waitFor = target.isBound() ? target : View::ScanTarget(m_view);
        const auto generation = BrickLink::Database::generation();
        View::runAfterDrawerPrompt(this, [=, this]() {
            if (generation == BrickLink::Database::generation()) // otherwise the pointers are stale
            {
                    ScanScores::Scope deferredLog(scanLog);
                    applyScannedCandidates(candidates, photo, waitFor, phoneScan, chosenCandidate, effectiveBoxCount, effectiveBoxNote, confirmedPick);
                }
        });
        return;
    }
    if (!target.matches(m_view)) {
        ScanScores::decision(scanLog, u"not_added"_qs);
        showScanMessage(tr("The scan was for another document — scan again"), true);
        return;
    }

    QVector<ScanCandidate> valid;
    QVector<ScanCandidate> phoneExtras;
    valid.reserve(candidates.size());
    for (const auto &c : candidates) {
        if (c.item) {
            if (c.phoneExtra)
                phoneExtras.append(c);
            else
                valid.append(c);
        }
    }

    if (valid.isEmpty()) {
        m_lastCandidates.clear();
        m_activeCandidateIndex = -1;
        m_lastScanWasAutoAdded = false;
        showScanMessage(tr("No match — try again"), true);
        if (m_view && m_view->isCockpitMode())
            View::playFeedbackTone(View::FeedbackTone::NotRecognized);
        emit scanCandidatesChanged();
        return;
    }

    // Phone scans always add the top match. Users correct them on the phone or in the table.
    if (phoneScan.isEmpty() && m_autoAddOnScan && !chosenCandidate && m_view && m_view->model()
            && !(valid.constFirst().score >= AutoAddMinimumScore())) {
        const View::ScanTarget bound = target.isBound() ? target : View::ScanTarget(m_view);
        holdScanForChoice(candidates, photo, bound, phoneScan);
        return;
    }

    m_lastCandidates = valid;
    if (!photo.isNull())
        m_lastScanPhoto = photo;
    m_activeCandidateIndex = 0;
    m_lastScanWasAutoAdded = false;

    // Copies, because m_lastCandidates can change while the drawer prompt is open
    const ScanCandidate best = valid.constFirst();
    const QImage scanPhoto = m_lastScanPhoto;
    const QPointer<View> view = m_view;
    const bool fromPhone = !phoneScan.isEmpty();
    // Automatic phone scans must keep the user's keyboard focus where it was.
    const bool keepFocus = fromPhone && !chosenCandidate;
    PhoneAddFeedback::Scope phoneFeedback(fromPhone, fromPhone);
    DesktopScanSound::Scope scanFeedback(!fromPhone);
    phoneFeedback.setKeepFocus(keepFocus);
    selectItem(best.item);
    emit partScanned(best.item, best.color);

    const bool hasColors = best.item->itemType() && best.item->itemType()->hasColors();
    if (hasColors) {
        const bool autoColor = m_view && m_view->isAutoApplyColorEnabled();
        if (autoColor && best.color && (best.color->id() != 0) && BrickLink::core()->color(best.color->id()))
            selectColor(best.color);
        else if (!best.item->knownColors().contains(currentColor()) && !best.item->knownColors().isEmpty())
            selectColor(best.item->knownColors().constFirst());
    }
    if (View::itemUsesNotApplicableColor(best.item)) {
        bool onlyNA = true;
        for (const auto *kc : best.item->knownColors()) {
            if (kc && kc->id() != 0) { onlyNA = false; break; }
        }
        if (onlyNA || !best.item->itemType() || !best.item->itemType()->hasColors())
            selectColor(BrickLink::core()->color(0));
    }

    const QString itemId = QString::fromLatin1(best.item->id());
    const int pct = qBound(0, qRound(best.score * 100.0), 100);
    const auto *col = currentColor();

    if ((m_autoAddOnScan || chosenCandidate) && m_view && m_view->model()) {
        // An explicitly chosen candidate keeps the color it was shown in.
        const BrickLink::Color *chosenColor = nullptr;
        if (chosenCandidate && hasColors && best.color && best.color->id() != 0
                && !m_view->isColorLockEnabled()
                && !(View::itemUsesNotApplicableColor(best.item) && col && col->id() == 0))
            chosenColor = BrickLink::core()->color(best.color->id());
        if (view->property("FlyUpListener").toBool() && view->isCockpitMode() && ScanFlyUp::enabled())
            view->setProperty("FlyUpPreparing", QDateTime::currentMSecsSinceEpoch());
        const bool phoneNeedsCheck = fromPhone && !chosenCandidate && m_autoAddOnScan
                && !(best.score >= AutoAddMinimumScore());
        int quantityToAdd = effectiveBoxCount;
        QString noteToShow = effectiveBoxNote;
        if (quantityToAdd > 1) {
            const auto *actualColor = chosenColor ? chosenColor : currentColor();
            const bool userConfirmed = chosenCandidate && confirmedPick;
            if ((!userConfirmed && (!m_autoAddOnScan || !(best.score >= AutoAddMinimumScore())))
                    || (best.color && actualColor != best.color)) {
                const QString reason = !userConfirmed && !m_autoAddOnScan
                        ? tr("automatic adding is off")
                        : !userConfirmed && !(best.score >= AutoAddMinimumScore())
                        ? tr("the match is below the automatic adding threshold")
                        : tr("the selected color differs");
                noteToShow = tr("%1 seen, added 1 because %2").arg(quantityToAdd).arg(reason);
                if (const auto *entry = ScanScores::find(scanLog)) {
                    const QString diagnostic = entry->boxDiagnostic;
                    ScanScores::boxDecision(scanLog, diagnostic, QStringLiteral("single_add_fallback"));
                }
                quantityToAdd = 1;
            }
        }
        view->setProperty("PendingBoxScanCount", quantityToAdd);
        view->setProperty("PendingBoxScanNote", noteToShow);
        const bool added = addCurrentItem(target.drawer(), chosenColor, quantityToAdd, noteToShow);
        if (view) {
            view->setProperty("PendingBoxScanCount", QVariant());
            view->setProperty("PendingBoxScanNote", QVariant());
        }
        if (quantityToAdd != effectiveBoxCount) {
            effectiveBoxCount = quantityToAdd;
            effectiveBoxNote = noteToShow;
        }
        if (!view || (view != m_view))
            return; // the document was switched or closed while the drawer prompt was open
        if (added) {
            BrickLink::Lot *addedLot = view->lastAddedLot();
            m_lastScanWasAutoAdded = (addedLot != nullptr);
            view->setLastPhoneScanLot(addedLot, view->lastAddMergedQuantity());
            if (addedLot) {
                if (auto *entry = ScanScores::find(scanLog)) {
                    if (!chosenCandidate) {
                        // The configured color settings can differ from the camera's color;
                        // only a later user edit counts as a change.
                        entry->action = u"auto_added"_qs;
                        entry->selectedPart = ScanScores::partId(addedLot->item());
                        entry->selectedColor = ScanScores::colorId(addedLot->color());
                        entry->outcome = u"accepted"_qs;
                        ScanScores::write(*entry);
                    } else if (entry->outcome == u"pending"_qs) {
                        ScanScores::choose(scanLog, addedLot->item(), addedLot->color());
                    }
                    ScanScores::attach(scanLog, view->model(), addedLot);
                }
                if (phoneNeedsCheck) {
                    if (auto *entry = ScanScores::find(scanLog)) {
                        entry->needsCheck = true;
                        entry->outcome = u"added_check_it"_qs;
                        ScanScores::write(*entry);
                    }
                }
                QVector<View::LotScanCandidate> viewCands;
                viewCands.reserve(valid.size());
                for (const auto &c : std::as_const(valid))
                    viewCands.append(View::LotScanCandidate { c.item, c.color, c.score });
                view->setLotScanCandidates(addedLot, viewCands, scanPhoto);
                const double secondScore = (valid.size() >= 2) ? valid.at(1).score : 0.0;
                if (view->isCockpitMode()) {
                    bool checkSound = view->shouldPlayVariantOrLowConfidenceCue(addedLot, best.score, secondScore);
                    if (!fromPhone) {
                        // A confident desktop add or an explicit pick uses the normal added sound.
                        // Catalog mold variants alone do not make such an add uncertain.
                        checkSound = !effectiveBoxNote.isEmpty()
                                || (!chosenCandidate && (best.score < AutoAddMinimumScore()
                                    || (secondScore > 0.0 && best.score - secondScore <= 0.10)));
                    }
                    if (checkSound) {
                        View::playFeedbackTone(View::FeedbackTone::VariantOrLowConfidence);
                    } else if (const auto *it = addedLot->item()) {
                        const auto *c = view->suggestedColorForLot(addedLot);
                        if (!c)
                            c = addedLot->color();
                        if (c && c->id() != 0) {
                            const int setCnt = static_cast<int>(it->appearsIn().value(c).size());
                            if (setCnt >= 1 && setCnt <= 5)
                                View::playFeedbackTone(View::FeedbackTone::RareColor);
                        }
                    }
                }
                if (m_phoneCamera) {
                    const bool isVar = view->shouldPlayVariantOrLowConfidenceCue(addedLot, best.score, secondScore);
                    const auto *lotCol = addedLot->color();
                    QString cue = (view->lastAddMergedQuantity() > 0)
                            ? u"Quantity increased"_qs : u"New part added"_qs;
                    if (phoneNeedsCheck) {
                        cue += u" · Added, check it"_qs;
                    } else if (isVar) {
                        cue += u" · Needs double check"_qs;
                    } else if (const auto *it = addedLot->item()) {
                        const auto *c = view->suggestedColorForLot(addedLot);
                        if (!c)
                            c = addedLot->color();
                        if (c && c->id() != 0) {
                            const int setCnt = static_cast<int>(it->appearsIn().value(c).size());
                            if (setCnt >= 1 && setCnt <= 5)
                                cue += u" · Rare color"_qs;
                        }
                    }
                    const bool deferPhoneDetails = phoneScan.contains(u"clientScan"_qs);
                    if (!deferPhoneDetails) {
                    QImage shown;
                    if (addedLot->item() && BrickLink::core() && BrickLink::core()->pictureCache()) {
                        if (auto pic = BrickLink::core()->pictureCache()->picture(addedLot->item(), addedLot->color(), true);
                            pic && pic->isValid() && !pic->image().isNull()) {
                            shown = pic->image();
                        }
                    }
                    const bool bannerCatalog = !shown.isNull();
                    if (shown.isNull())
                        shown = scanPhoto;
                    QByteArray jpeg;
                    if (!shown.isNull()) {
                        QBuffer buf(&jpeg);
                        buf.open(QIODevice::WriteOnly);
                        shown.scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                            .save(&buf, "JPEG", 82);
                    }
                    m_phoneCamera->setLastScanImage(jpeg, bannerCatalog);
                    } else {
                        m_phoneCamera->setLastScanImage({}, false);
                    }
                    QVector<QByteArray> candThumbs;
                    bool showCands = false;
                    // Add the extra recognition alternatives to the shared desktop list after
                    // recording the original warning, so phone and desktop show the same items.
                    if (!phoneExtras.isEmpty()) {
                        auto shared = viewCands;
                        for (const auto &extra : std::as_const(phoneExtras))
                            shared.append(View::LotScanCandidate { extra.item, extra.color, extra.score });
                        view->setLotScanCandidates(addedLot, shared, scanPhoto);
                    }
                    const auto catalogAlternates = view->alternateItemsForLot(addedLot);
                    QVector<ScanCandidate> phoneCands;
                    int phoneActive = 0;
                    for (const auto *alternate : catalogAlternates) {
                        if (!alternate)
                            continue;
                        ScanCandidate candidate { alternate, lotCol, 0.0 };
                        bool recognized = false;
                        for (const auto &c : std::as_const(valid)) {
                            if (c.item == alternate) {
                                candidate = c;
                                recognized = true;
                                break;
                            }
                        }
                        if (!recognized) {
                            for (const auto &c : std::as_const(phoneExtras)) {
                                if (c.item == alternate) {
                                    candidate = c;
                                    break;
                                }
                            }
                        }
                        if (alternate == addedLot->item())
                            phoneActive = static_cast<int>(phoneCands.size());
                        phoneCands.append(candidate);
                    }
                    m_lastCandidates = phoneCands;
                    m_activeCandidateIndex = phoneActive;
                    QVector<const BrickLink::Item *> directAlternates;
                    for (const auto *rm : best.item->relationshipMatches()) {
                        if (rm) {
                            for (const auto *alternate : rm->items()) {
                                if (alternate && alternate != best.item && !directAlternates.contains(alternate))
                                    directAlternates.append(alternate);
                            }
                        }
                    }
                    QString checkReason;
                    if (isVar) {
                        if (best.score < 0.70) {
                            checkReason = u"Check: low match %1%"_qs.arg(qBound(0, qRound(best.score * 100.0), 100));
                        } else if (secondScore > 0.0 && (best.score - secondScore) <= 0.10) {
                            const auto *other = valid.at(1).item;
                            checkReason = u"Check: close match "_qs + QString::fromLatin1(other->id()) + u" "_qs + other->name();
                        } else {
                            auto reasonAlternates = directAlternates;
                            reasonAlternates += catalogAlternates;
                            const BrickLink::Item *similar = nullptr;
                            for (const auto *alternate : std::as_const(reasonAlternates)) {
                                if (alternate && alternate != addedLot->item()) {
                                    similar = alternate;
                                    break;
                                }
                            }
                            if (similar)
                                checkReason = u"Check: %1 alternates, like %2 "_qs
                                    .arg(catalogAlternates.size() - 1)
                                    .arg(QString::fromLatin1(similar->id())) + similar->name();
                        }
                    }
                    const QJsonArray candList = phoneCandidateList(phoneCands, phoneActive, candThumbs, showCands, lotCol, !deferPhoneDetails);
                    m_phoneCamera->setCandidateImages(candThumbs);
                    {
                        // Catalog pictures may still be downloading; refresh the chip pictures a few times.
                        static int phoneCandGen = 0;
                        const int gen = ++phoneCandGen;
                        QVector<std::pair<const BrickLink::Item *, const BrickLink::Color *>> picList;
                        auto bannerPics = QVector<std::pair<const BrickLink::Item *, const BrickLink::Color *>>();
                        for (int ci = 0; ci < static_cast<int>(phoneCands.size()); ++ci) {
                            picList.append({ phoneCands.at(ci).item, View::variantPictureColor(phoneCands.at(ci).item, lotCol) });
                            bannerPics.append({ phoneCands.at(ci).item, phoneCands.at(ci).color ? phoneCands.at(ci).color : lotCol });
                        }
                        if (!bannerPics.isEmpty() && bannerPics.at(phoneActive).first == addedLot->item())
                            bannerPics[phoneActive] = { addedLot->item(), addedLot->color() };
                        const auto databaseGeneration = BrickLink::Database::generation();
                        const QList<int> delays = deferPhoneDetails ? QList<int>{ 0, 700, 1800, 4000, 8000 }
                                                                   : QList<int>{ 700, 1800, 4000, 8000 };
                        for (int delay : delays) {
                            QTimer::singleShot(delay, this, [this, gen, picList, bannerPics, databaseGeneration, scanPhoto, deferPhoneDetails, phoneActive, delay]() {
                                if (databaseGeneration != BrickLink::Database::generation() || isDatabaseResetting())
                                    return;
                                if (gen != phoneCandGen || !m_phoneCamera)
                                    return;
                                QVector<QByteArray> thumbs;
                                for (const auto &pc : picList)
                                    thumbs.append(pc.first ? phoneCandidateThumb(pc.first, pc.second) : QByteArray());
                                m_phoneCamera->setCandidateImages(thumbs);
                                const QJsonObject fb = m_phoneCamera->lastScanFeedback();
                                if (deferPhoneDetails && delay == 0 && phoneActive >= 0
                                    && phoneActive < bannerPics.size()
                                    && fb.value(u"activeCandidate"_qs).toInt() == phoneActive
                                    && !fb.value(u"preliminary"_qs).toBool()) {
                                    QImage shown;
                                    const auto *item = bannerPics.at(phoneActive).first;
                                    const auto *color = bannerPics.at(phoneActive).second;
                                    if (item && fb.value(u"itemId"_qs).toString() == QString::fromLatin1(item->id())) {
                                        const BrickLink::Lot *lot = m_view ? m_view->lastPhoneScanLot() : nullptr;
                                        if (lot && lot->item() == item)
                                            color = lot->color();
                                        if (BrickLink::core() && BrickLink::core()->pictureCache()) {
                                            if (auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
                                                pic && pic->isValid() && !pic->image().isNull())
                                                shown = pic->image();
                                        }
                                        const bool catalog = !shown.isNull();
                                        if (shown.isNull())
                                            shown = scanPhoto;
                                        if (!shown.isNull())
                                            m_phoneCamera->setLastScanImage(encodePhonePicture(shown, 160, 82), catalog);
                                    }
                                }
                                const QString fbStatus = fb.value(u"status"_qs).toString();
                                const int active = fb.value(u"activeCandidate"_qs).toInt();
                                if ((fbStatus == u"matched"_qs || fbStatus == u"variant"_qs)
                                    && !m_phoneCamera->lastScanImageIsCatalog()
                                    && active >= 0 && active < bannerPics.size()) {
                                    const BrickLink::Item *item = bannerPics.at(active).first;
                                    const BrickLink::Color *color = bannerPics.at(active).second;
                                    const BrickLink::Lot *lot = m_view ? m_view->lastPhoneScanLot() : nullptr;
                                    if (lot && lot->item() == item)
                                        color = lot->color();
                                    if (item && fb.value(u"itemId"_qs).toString() == QString::fromLatin1(item->id())) {
                                        const QByteArray catalog = phoneBannerCatalog(item, color);
                                        if (!catalog.isEmpty())
                                            m_phoneCamera->setLastScanImage(catalog, true);
                                    }
                                }
                            });
                        }
                    }
                    const QString drawerWarn = drawerLookAlikeWarning(addedLot);
                    QJsonObject finalPhoneFeedback({
                        { u"candidates"_qs, candList },
                        { u"showCandidates"_qs, showCands || (isVar && candList.size() >= 2) },
                        { u"variantWarning"_qs, isVar },
                        { u"boundingBox"_qs, phoneScan.value(u"boundingBox"_qs) },
                        { u"phoneScanId"_qs, phoneScan.value(u"phoneScanId"_qs).toInt() },
                        { u"activeCandidate"_qs, phoneActive },
                        { u"status"_qs, isVar ? u"variant"_qs : u"matched"_qs },
                        { u"cue"_qs, cue },
                        { u"itemId"_qs, QString::fromLatin1(best.item->id()) },
                        { u"itemName"_qs, best.item->name() },
                        { u"colorName"_qs, (lotCol && lotCol->id() != 0 && best.item->itemType() && best.item->itemType()->hasColors()) ? lotCol->name() : QString() },
                        { u"colorHex"_qs, lotCol ? lotCol->color().name() : u"#475569"_qs },
                        { u"confidence"_qs, best.score },
                        { u"qty"_qs, addedLot->quantity() },
                        { u"drawerLookAlike"_qs, drawerWarn },
                        { u"activeDrawer"_qs, view->activeDrawer() },
                    });
                    if (deferPhoneDetails)
                        finalPhoneFeedback.insert(u"clientScan"_qs, phoneScan.value(u"clientScan"_qs));
                    pushPhoneFeedback(finalPhoneFeedback);
                    if (!drawerWarn.isEmpty() && view->isCockpitMode() && !isVar)
                        View::playFeedbackTone(View::FeedbackTone::VariantOrLowConfidence);
                    publishPhoneColorSync();
                }
            }
            QString msg = (best.score > 0.0)
                    ? tr("Auto-added %1 (%2%)").arg(itemId).arg(pct)
                    : tr("Auto-added %1").arg(itemId);
            if (effectiveBoxCount > 1)
                msg += tr(" ×%1").arg(effectiveBoxCount);
            if (!effectiveBoxNote.isEmpty())
                msg += u" — "_qs + effectiveBoxNote;
            if (phoneNeedsCheck)
                msg += tr(" — added, check it");
            if (hasColors && col && (col->id() != 0))
                msg += u" "_qs + col->name();
            m_statusLabel->setToolTip(tr("%1 — %2. Click a runner-up or press Ctrl+Alt+N to swap.").arg(msg, best.item->name()));
            m_statusIsError = false;
            showStatus(msg, 10000);
        }
    } else {
        QString msg = (best.score > 0.0) ? tr("Scanned: %1 (%2%)").arg(itemId).arg(pct)
                                         : tr("Scanned: %1").arg(itemId);
        if (hasColors && col && (col->id() != 0))
            msg += u" "_qs + col->name();
        m_statusLabel->setToolTip(tr("%1 — %2. Press Enter to add.").arg(msg, best.item->name()));
        m_statusIsError = false;
        showStatus(msg + tr(" — Enter to add"), 12000);
    }

    if (!keepFocus) {
        m_searchEdit->setFocus(Qt::OtherFocusReason);
        m_searchEdit->selectAll();
    } else if (m_searchEdit->hasFocus()) {
        m_searchEdit->selectAll();
    }
    if (m_completer->popup())
        m_completer->popup()->hide();

    setProperty("LastBoxScanCount", effectiveBoxCount);
    setProperty("LastBoxScanNote", effectiveBoxNote);
    emit cameraScanRecorded(best.item, col ? col : best.color, scanPhoto, best.score, lastAutoAddedLot());
    emit scanCandidatesChanged();
}

bool QuickAddBar::swapLastAddedToCandidate(int index)
{
    if (index < 0 || index >= m_lastCandidates.size())
        return false;

    const ScanCandidate cand = m_lastCandidates.at(index);
    if (!cand.item)
        return false;

    m_activeCandidateIndex = index;
    selectItem(cand.item);

    const bool hasColors = cand.item->itemType() && cand.item->itemType()->hasColors();
    if (hasColors) {
        if (cand.color && (cand.color->id() != 0))
            selectColor(cand.color);
        else if (!cand.item->knownColors().contains(currentColor()) && !cand.item->knownColors().isEmpty())
            selectColor(cand.item->knownColors().constFirst());
    }

    const QString itemId = QString::fromLatin1(cand.item->id());
    if (const auto *addedLot = lastAutoAddedLot()) {
        const BrickLink::Color *color = addedLot->color();
        if (!hasColors)
            color = BrickLink::core()->color(0);
        else if (cand.color && (cand.color->id() != 0))
            color = cand.color;
        // Only affects the scanned pieces, even if they were merged into an existing lot
        m_view->changeLastPhoneScanLot(cand.item, color);
        m_statusIsError = false;
        showStatus(tr("Swapped in-place → %1 (#%2)").arg(itemId).arg(index + 1), 8000);
    } else {
        m_statusIsError = false;
        showStatus(tr("Selected #%1: %2").arg(index + 1).arg(itemId), 8000);
    }

    emit scanCandidatesChanged();
    return true;
}

bool QuickAddBar::cycleNextMatch()
{
    if (m_lastCandidates.size() < 2)
        return false;
    const int nextIndex = (m_activeCandidateIndex + 1) % m_lastCandidates.size();
    return swapLastAddedToCandidate(nextIndex);
}

void QuickAddBar::applyScannedMatch(const BrickLink::Item *item, const BrickLink::Color *color, double score)
{
    if (!item) {
        applyScannedCandidates({});
        return;
    }
    applyScannedCandidates({ ScanCandidate { item, color, score } });
}

#if defined(BS_HAS_PHONE_CAMERA)

bool QuickAddBar::isPhoneCameraRunning() const
{
    const bool localOn = m_phoneCamera && m_phoneCamera->isListening();
#if defined(BS_HAS_PHONE_RELAY)
    const bool relayOn = m_phoneRelay && m_phoneRelay->isConnected();
    return localOn || relayOn;
#else
    return localOn;
#endif
}

bool QuickAddBar::isPhoneRelayMode() const
{
    return Config::inst()->value(u"MainWindow/SortingCockpit/PhoneConnectionMode"_qs, u"local"_qs).toString()
        == u"relay"_qs;
}

void QuickAddBar::setPhoneRelayMode(bool relay)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/PhoneConnectionMode"_qs,
                             relay ? u"relay"_qs : u"local"_qs);
    syncPhoneRelayConnection();
    emit phoneRelayStateChanged();
}

QString QuickAddBar::phoneRelayUrl() const
{
    // Built-in default relay (baked in for v2.9). A blank saved value also means "use default".
    const QString saved = Config::inst()->value(u"MainWindow/SortingCockpit/PhoneRelayUrl"_qs,
                                                defaultPhoneRelayUrl()).toString().trimmed();
    return saved.isEmpty() ? defaultPhoneRelayUrl() : saved;
}

void QuickAddBar::setPhoneRelayUrl(const QString &url)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/PhoneRelayUrl"_qs, url.trimmed());
    if (isPhoneRelayMode())
        syncPhoneRelayConnection();
    emit phoneRelayStateChanged();
}

bool QuickAddBar::isPhoneRelayActive() const
{
#if defined(BS_HAS_PHONE_RELAY)
    return isPhoneRelayMode() && m_phoneRelay && m_phoneRelay->isConnected();
#else
    return false;
#endif
}

QString QuickAddBar::phoneRelayStatusText() const
{
    if (!isPhoneRelayMode())
        return tr("Local Wi-Fi mode");
#if defined(BS_HAS_PHONE_RELAY)
    if (phoneRelayUrl().isEmpty())
        return tr("No Relay URL set — using Local Wi-Fi");
    if (m_phoneRelay && !m_phoneRelay->statusMessage().isEmpty())
        return m_phoneRelay->statusMessage();
    return tr("Connecting to Cloud Relay…");
#else
    return tr("Cloud Relay unavailable — using Local Wi-Fi");
#endif
}

QString QuickAddBar::phoneSessionUrl() const
{
#if defined(BS_HAS_PHONE_RELAY)
    if (isPhoneRelayActive())
        return m_phoneRelay->pairingUrl().toString();
#endif
    return (m_phoneCamera && m_phoneCamera->isListening()) ? m_phoneCamera->url().toString() : QString();
}

QImage QuickAddBar::phoneSessionQrImage(int size) const
{
#if defined(BS_HAS_PHONE_RELAY)
    if (isPhoneRelayActive())
        return m_phoneRelay->qrImage(size);
#endif
    if (m_phoneCamera && m_phoneCamera->isListening())
        return m_phoneCamera->qrImage(size);
    return {};
}


static QString phoneDrawerCue(const View *view)
{
    if (!view || view->activeDrawer().isEmpty())
        return u"Drawer switched"_qs;
    const QString trimmed = view->activeDrawer().trimmed();
    if (view->model()) {
        for (const BrickLink::Lot *lot : view->model()->lots()) {
            if (lot && lot->status() != BrickLink::Status::Exclude
                && lot->remarks().trimmed().compare(trimmed, Qt::CaseInsensitive) == 0)
                return u"Drawer switched"_qs;
        }
    }
    return u"New drawer"_qs;
}


#if defined(BS_HAS_PHONE_CAMERA)
// Small catalog picture (JPEG) for one phone "other matches" chip. Empty if not cached yet.
static QByteArray encodePhonePicture(const QImage &image, int size, int quality)
{
    static QHash<QString, QByteArray> cache;
    const QString key = QString::number(image.cacheKey()) + u':' + QString::number(size);
    const auto found = cache.constFind(key);
    if (found != cache.cend())
        return found.value();
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    buf.open(QIODevice::WriteOnly);
    const QImage scaled = (image.width() > size || image.height() > size)
        ? image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation) : image;
    scaled.save(&buf, "JPEG", quality);
    if (cache.size() >= 256)
        cache.clear();
    cache.insert(key, jpeg);
    return jpeg;
}

static QByteArray phoneCandidateThumb(const BrickLink::Item *item, const BrickLink::Color *color)
{
    QByteArray jpeg;
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return jpeg;
    const auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
    if (!pic || !pic->isValid() || pic->image().isNull())
        return jpeg;
    return encodePhonePicture(pic->image(), 96, 78);
}

static QByteArray phoneBannerCatalog(const BrickLink::Item *item, const BrickLink::Color *color)
{
    QByteArray jpeg;
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return jpeg;
    const auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
    if (!pic || !pic->isValid() || pic->image().isNull())
        return jpeg;
    return encodePhonePicture(pic->image(), 160, 82);
}

// Candidates for the phone chips (recognition matches, then catalog variants), plus whether to show the chips.
static QJsonArray phoneCandidateList(const QVector<QuickAddBar::ScanCandidate> &cands, int activeIndex,
                                     QVector<QByteArray> &thumbs, bool &show, const BrickLink::Color *lotColor,
                                     bool loadThumbs)
{
    QJsonArray arr;
    thumbs.clear();
    const int n = static_cast<int>(cands.size());
    for (int i = 0; i < n; ++i) {
        const auto &c = cands.at(i);
        if (!c.item) {
            thumbs.append(QByteArray());
            continue;
        }
        thumbs.append(loadThumbs ? phoneCandidateThumb(c.item, View::variantPictureColor(c.item, lotColor))
                                 : QByteArray());
        arr.append(QJsonObject {
            { u"index"_qs, i },
            { u"itemId"_qs, QString::fromLatin1(c.item->id()) },
            { u"itemName"_qs, c.item->name() },
            { u"score"_qs, c.score },
            { u"img"_qs, true }, // phone retries until the catalog picture is ready
        });
    }
    Q_UNUSED(activeIndex);
    // Show the chips whenever there is another match. A single candidate has nothing to switch to.
    show = (arr.size() >= 2);
    return arr;
}

// Current document totals for the phone counter. Counts and quantities only, never values or costs.
static void phoneDocCounts(const View *view, QJsonObject &obj)
{
    int lots = 0, pcs = 0;
    if (view && view->model()) {
        for (const BrickLink::Lot *lot : view->model()->lots()) {
            if (!lot || lot->status() == BrickLink::Status::Exclude)
                continue;
            ++lots;
            pcs += std::max(0, lot->quantity());
        }
    }
    obj.insert(u"docLots"_qs, lots);
    obj.insert(u"docPcs"_qs, pcs);
}
#endif

static QString phoneColorAbbrev(const BrickLink::Color *color)
{
    if (!color || color->id() == 0)
        return { };
    static const QHash<QString, QString> abbr {
        { u"white"_qs, u"wht"_qs }, { u"black"_qs, u"blk"_qs }, { u"red"_qs, u"red"_qs },
        { u"light bluish gray"_qs, u"lbg"_qs }, { u"dark bluish gray"_qs, u"dbg"_qs },
        { u"tan"_qs, u"tan"_qs }, { u"dark tan"_qs, u"dtn"_qs }, { u"reddish brown"_qs, u"rbr"_qs },
        { u"brown"_qs, u"brn"_qs }, { u"dark brown"_qs, u"dbr"_qs }, { u"yellow"_qs, u"yel"_qs },
        { u"orange"_qs, u"org"_qs }, { u"dark orange"_qs, u"dor"_qs }, { u"green"_qs, u"grn"_qs },
        { u"dark green"_qs, u"dgr"_qs }, { u"light green"_qs, u"lgn"_qs }, { u"bright green"_qs, u"bgr"_qs },
        { u"sand green"_qs, u"sgr"_qs }, { u"olive green"_qs, u"olv"_qs }, { u"blue"_qs, u"blu"_qs },
        { u"dark blue"_qs, u"dbl"_qs }, { u"light blue"_qs, u"lbl"_qs }, { u"medium blue"_qs, u"mbl"_qs },
        { u"sand blue"_qs, u"sbl"_qs }, { u"dark red"_qs, u"drd"_qs }, { u"pink"_qs, u"pnk"_qs },
        { u"purple"_qs, u"pur"_qs }, { u"lime"_qs, u"lim"_qs }, { u"light gray"_qs, u"lgy"_qs },
        { u"dark gray"_qs, u"dgy"_qs }, { u"trans-clear"_qs, u"tcl"_qs }, { u"trans-red"_qs, u"trd"_qs },
        { u"trans-blue"_qs, u"tbl"_qs }, { u"trans-yellow"_qs, u"tyl"_qs }, { u"dark azure"_qs, u"daz"_qs },
        { u"medium azure"_qs, u"maz"_qs }, { u"light aqua"_qs, u"laq"_qs },
    };
    const QString name = color->name().toLower().replace(u"grey"_qs, u"gray"_qs).trimmed();
    if (abbr.contains(name))
        return abbr.value(name);
    if (name.startsWith(u"trans-"_qs)) {
        QString rest = name.mid(6);
        rest.removeIf([](QChar ch) { return !ch.isLetterOrNumber(); });
        return u"t"_qs + rest.left(2);
    }
    QString letters;
    const QStringList words = name.split(u' ', Qt::SkipEmptyParts);
    if (words.size() == 1)
        return words.first().left(3);
    for (const QString &w : words)
        letters += w.left(1);
    letters = letters.left(3);
    if (letters.size() < 3 && !words.isEmpty())
        letters += words.last().mid(1, 3 - letters.size());
    return letters;
}

void QuickAddBar::publishPhoneInventory(bool details)
{
    ADD_PERF("phone_inventory");
#if defined(BS_HAS_PHONE_CAMERA)
    if (!m_phoneCamera)
        return;
    QJsonObject inv;
    QVector<QByteArray> images;
    const BrickLink::Lot *lot = m_view ? m_view->lastPhoneScanLot() : nullptr;
    const QJsonObject fb = m_phoneCamera->lastScanFeedback();
    const QString status = fb.value(u"status"_qs).toString();
    const bool scanShown = (status == u"matched"_qs || status == u"variant"_qs);
    bool has = false;
    if (lot && lot->item() && scanShown
        && fb.value(u"itemId"_qs).toString() == QString::fromLatin1(lot->item()->id())) {
        const BrickLink::Item *item = lot->item();
        if (!details) {
            for (const auto &comp : item->consistsOf()) {
                if (!comp.isAlternate() && comp.item()) {
                    has = true;
                    break;
                }
            }
            inv.insert(u"hasInventory"_qs, has);
            m_phoneCamera->setPhoneInventory(inv, {});
            return;
        }
        QJsonArray parts;
        double total = 0.0;
        bool pending = false;
        auto *cache = BrickLink::core() ? BrickLink::core()->priceGuideCache() : nullptr;
        for (const auto &comp : item->consistsOf()) {
            if (comp.isAlternate() || !comp.item())
                continue;
            const BrickLink::Item *ci = comp.item();
            const BrickLink::Color *cc = comp.color();
            const int qty = std::max(1, comp.quantity());
            const double unit = m_view->priceGuideValueFor(ci, cc, lot->condition());
            bool waiting = false;
            if (unit <= 0.0 && cache) {
                const auto pg = cache->priceGuide(ci, cc);
                const auto st = pg ? pg->updateStatus() : BrickLink::UpdateStatus::UpdateFailed;
                waiting = (st == BrickLink::UpdateStatus::Loading || st == BrickLink::UpdateStatus::Updating);
            }
            QJsonObject row {
                { u"index"_qs, parts.size() },
                { u"itemId"_qs, QString::fromLatin1(ci->id()) },
                { u"itemName"_qs, ci->name() },
                { u"colorName"_qs, (cc && cc->id() != 0) ? cc->name() : QString() },
                { u"colorHex"_qs, cc ? cc->color().name() : u"#475569"_qs },
                { u"qty"_qs, qty },
                { u"pending"_qs, waiting },
            };
            if (unit > 0.0) {
                row.insert(u"unitPrice"_qs, unit);
                row.insert(u"linePrice"_qs, unit * qty);
                total += unit * qty;
            }
            if (waiting)
                pending = true;
            parts.append(row);
            images.append(phoneCandidateThumb(ci, cc));
        }
        has = !parts.isEmpty();
        if (has) {
            inv.insert(u"itemId"_qs, QString::fromLatin1(item->id()));
            inv.insert(u"itemName"_qs, item->name());
            inv.insert(u"parts"_qs, parts);
            inv.insert(u"total"_qs, total);
            inv.insert(u"pending"_qs, pending);
            inv.insert(u"currency"_qs, m_view->model() ? m_view->model()->currencyCode() : QString());
        }
    }
    inv.insert(u"hasInventory"_qs, has);
    m_phoneCamera->setPhoneInventory(inv, images);
#endif
}

QString QuickAddBar::drawerLookAlikeWarning(const BrickLink::Lot *lot) const
{
    if (!lot || !lot->item() || !m_view || !m_view->model())
        return { };
    const QString drawer = lot->remarks().trimmed();
    const auto lookAlikes = View::lookAlikeColorSets();
    for (const BrickLink::Lot *other : m_view->model()->lots()) {
        if (!other || other == lot || !other->item() || other->status() == BrickLink::Status::Exclude)
            continue;
        if (other->remarks().trimmed().compare(drawer, Qt::CaseInsensitive) != 0)
            continue;
        bool conflict = false;
        if (other->item() == lot->item()) {
            if (other->color() && lot->color() && other->color() != lot->color()) {
                for (const auto &set : lookAlikes) {
                    if (set.contains(other->color()->id()) && set.contains(lot->color()->id())) {
                        conflict = true;
                        break;
                    }
                }
            }
        } else if (m_view->alternateItemsForLot(other).contains(lot->item())) {
            conflict = true;
        }
        if (!conflict)
            continue;
        QString line = u"drawer has "_qs + QString::fromLatin1(other->item()->id());
        const QString ab = phoneColorAbbrev(other->color());
        if (!ab.isEmpty())
            line += u" in "_qs + ab;
        return line;
    }
    return { };
}

void QuickAddBar::pushPhoneFeedback(const QJsonObject &obj)
{
    ADD_PERF("phone_feedback");
    if (m_phoneCamera)
        m_phoneCamera->setLastScanFeedback(obj);
#if defined(BS_HAS_PHONE_RELAY)
    if (m_phoneRelay && m_phoneRelay->isConnected())
        m_phoneRelay->sendResultJson(obj);
#endif
}

void QuickAddBar::handlePhoneDrawerCode(const QString &code)
{
    const QString trimmed = code.trimmed();
    if (!trimmed.isEmpty()) {
        setActiveDrawer(trimmed);
        if (m_view && m_view->hasDrawerFilter())
            m_view->setDrawerFilter(trimmed); // otherwise new scans end up in hidden rows
        showScanMessage(tr("Drawer set: %1").arg(trimmed));
    }
    if (m_view) {
        if (m_phoneCamera)
            m_phoneCamera->setActiveDrawer(m_view->activeDrawer());
#if defined(BS_HAS_PHONE_RELAY)
        if (m_phoneRelay)
            m_phoneRelay->setActiveDrawer(m_view->activeDrawer());
#endif
        pushPhoneFeedback({
            { u"status"_qs, u"drawer"_qs },
            { u"cue"_qs, phoneDrawerCue(m_view) },
            { u"activeDrawer"_qs, m_view->activeDrawer() },
        });
    }
}

void QuickAddBar::handlePhoneAction(const QString &action, int colorId)
{
    if (!m_view)
        return;
    if (action == u"set_color"_qs) {
        const BrickLink::Lot *lot = m_view->lastPhoneScanLot();
        const auto *col = (colorId >= 0) ? BrickLink::core()->color(uint(colorId)) : nullptr;
        const bool applied = lot && col && m_view->changeLastPhoneScanLot(lot->item(), col);
        if (applied)
            m_view->noteRecentColor(col);
#if defined(BS_HAS_PHONE_CAMERA)
        if (applied && col && m_phoneCamera) {
            const BrickLink::Lot *changed = m_view->lastPhoneScanLot();
            if (changed && changed->item()) {
                const BrickLink::Item *item = changed->item();
                const QByteArray catalog = phoneBannerCatalog(item, col);
                if (!catalog.isEmpty()) {
                    m_phoneCamera->setLastScanImage(catalog, true);
                } else {
                    QByteArray jpeg;
                    if (!m_lastScanPhoto.isNull()) {
                        QBuffer buf(&jpeg);
                        buf.open(QIODevice::WriteOnly);
                        m_lastScanPhoto.scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&buf, "JPEG", 82);
                    }
                    m_phoneCamera->setLastScanImage(jpeg, false);
                    for (int delay : { 700, 1800, 4000, 8000 }) {
                        QTimer::singleShot(delay, this, [this, item, col]() {
                            if (!m_phoneCamera || !m_view || m_phoneCamera->lastScanImageIsCatalog())
                                return;
                            const BrickLink::Lot *current = m_view->lastPhoneScanLot();
                            if (!current || current->item() != item || current->color() != col)
                                return;
                            const QByteArray ready = phoneBannerCatalog(item, col);
                            if (!ready.isEmpty())
                                m_phoneCamera->setLastScanImage(ready, true);
                        });
                    }
                }
            }
        }
#endif
        QString banner;
        if (applied && col)
            banner = tr("Color set: %1").arg(col->name());
        else
            banner = tr("No scanned part to recolor");
        publishPhoneColorSync(applied, banner);
        return;
    }
    if (action == u"pick_candidate"_qs) {
#if defined(BS_HAS_PHONE_CAMERA)
        // Replace the last added part with the chosen runner-up (same in-place swap as the desktop).
        const bool swapped = (colorId > 0) && m_lastScanWasAutoAdded && swapLastAddedToCandidate(colorId);
        if (m_phoneCamera) {
            QJsonObject fb = m_phoneCamera->lastScanFeedback();
            fb.remove(u"seq"_qs);
            const BrickLink::Lot *lot = m_view->lastPhoneScanLot();
            if (swapped && lot && lot->item()) {
                const auto *lotCol = lot->color();
                fb.insert(u"status"_qs, u"matched"_qs);
                fb.insert(u"cue"_qs, u"Match changed"_qs);
                fb.insert(u"itemId"_qs, QString::fromLatin1(lot->item()->id()));
                fb.insert(u"itemName"_qs, lot->item()->name());
                fb.insert(u"colorName"_qs, (lotCol && lotCol->id() != 0 && lot->item()->itemType() && lot->item()->itemType()->hasColors()) ? lotCol->name() : QString());
                fb.insert(u"colorHex"_qs, lotCol ? lotCol->color().name() : u"#475569"_qs);
                fb.insert(u"qty"_qs, lot->quantity());
                fb.remove(u"confidence"_qs);
                fb.remove(u"checkReason"_qs);
                QImage shown;
                if (BrickLink::core() && BrickLink::core()->pictureCache()) {
                    if (auto pic = BrickLink::core()->pictureCache()->picture(lot->item(), lotCol, true);
                        pic && pic->isValid() && !pic->image().isNull())
                        shown = pic->image();
                }
                const bool bannerCatalog = !shown.isNull();
                if (shown.isNull())
                    shown = m_lastScanPhoto;
                QByteArray jpeg;
                if (!shown.isNull()) {
                    QBuffer buf(&jpeg);
                    buf.open(QIODevice::WriteOnly);
                    shown.scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&buf, "JPEG", 82);
                }
                m_phoneCamera->setLastScanImage(jpeg, bannerCatalog);
                if (!bannerCatalog) {
                    const BrickLink::Item *item = lot->item();
                    const BrickLink::Color *color = lotCol;
                    for (int delay : { 700, 1800, 4000, 8000 }) {
                        QTimer::singleShot(delay, this, [this, item, color, swappedIndex = colorId]() {
                            if (!m_phoneCamera || m_phoneCamera->lastScanImageIsCatalog())
                                return;
                            const QJsonObject current = m_phoneCamera->lastScanFeedback();
                            const QString status = current.value(u"status"_qs).toString();
                            if (status != u"matched"_qs && status != u"variant"_qs)
                                return;
                            if (current.value(u"activeCandidate"_qs).toInt() != swappedIndex
                                || current.value(u"itemId"_qs).toString() != QString::fromLatin1(item->id()))
                                return;
                            const QByteArray catalog = phoneBannerCatalog(item, color);
                            if (!catalog.isEmpty())
                                m_phoneCamera->setLastScanImage(catalog, true);
                        });
                    }
                }
            }
            fb.insert(u"activeCandidate"_qs, m_activeCandidateIndex);
            fb.insert(u"activeDrawer"_qs, m_view->activeDrawer());
            if (!swapped)
                fb.insert(u"pickFailed"_qs, true);
            else
                fb.remove(u"pickFailed"_qs);
            m_phoneCamera->setLastScanFeedback(fb);
            publishPhoneColorSync();
        }
#endif
        return;
    }
    if (action == u"plus1"_qs) {
        if (m_view->selectedLots().isEmpty())
            m_view->stepLotQuantity(m_view->lastPhoneScanLot(), 1);
        else
            m_view->stepSelectedLotQuantity(1);
        publishPhoneColorSync(); // refresh the phone document counter
    } else if (action == u"undo"_qs) {
        if (auto *a = ActionManager::inst()->qAction("edit_undo"))
            a->trigger();
        publishPhoneColorSync(); // refresh the phone document counter
    } else if (action == u"nextDrawer"_qs) {
        const QString nextDr = View::suggestNextDrawer(m_view->activeDrawer());
        if (!nextDr.isEmpty()) {
            setActiveDrawer(nextDr);
            if (m_view->hasDrawerFilter())
                m_view->setDrawerFilter(nextDr);
            if (m_phoneCamera)
                m_phoneCamera->setActiveDrawer(nextDr);
#if defined(BS_HAS_PHONE_RELAY)
            if (m_phoneRelay)
                m_phoneRelay->setActiveDrawer(nextDr);
#endif
            pushPhoneFeedback({
                { u"status"_qs, u"drawer"_qs },
                { u"cue"_qs, phoneDrawerCue(m_view) },
                { u"activeDrawer"_qs, nextDr },
            });
        }
    }
}

void QuickAddBar::syncPhoneRelayConnection()
{
#if defined(BS_HAS_PHONE_RELAY)
    if (!isPhoneRelayMode()) {
        if (m_phoneRelay)
            m_phoneRelay->stop();
        return;
    }
    if (!m_phoneRelay) {
        m_phoneRelay = new Scanner::PhoneCameraRelayClient(this);
        connect(m_phoneRelay, &Scanner::PhoneCameraRelayClient::statusChanged, this,
                [this](Scanner::PhoneCameraRelayClient::Status, const QString &) {
            emit phoneRelayStateChanged();
        });
        {
            // The existing relay does not send a phone id. Keep one desktop record per relay,
            // rather than per temporary pairing room, so a new pairing can restore it.
            auto inspector = std::make_shared<QPointer<CockpitInspectorWidget>>();
            auto *relay = m_phoneRelay;
            auto *memory = new PhoneSessionMemory(relay,
                [this]() -> View * { return m_view.data(); },
                [inspector]() -> CockpitInspectorWidget * {
                    if (!*inspector)
                        *inspector = findPhoneSessionInspector();
                    return inspector->data();
                },
                [this, relay](const QString &drawer) {
                    relay->setActiveDrawer(drawer);
#if defined(BS_HAS_PHONE_CAMERA)
                    if (m_phoneCamera)
                        m_phoneCamera->setActiveDrawer(drawer);
#endif
                });
            connect(relay, &Scanner::PhoneCameraRelayClient::phoneConnectedChanged, memory,
                    [memory, relay, this](bool connected) {
                const QString key = PhoneSessionMemory::hash(u"relay:"_qs + phoneRelayUrl());
                if (connected) {
                    memory->handle(u"connect"_qs, key);
                    relay->sendResultJson({ { u"type"_qs, u"session"_qs },
                                            { u"session"_qs, memory->handle(u"get"_qs, key) } });
                } else {
                    memory->handle(u"disconnect"_qs, key);
                }
            });
        }
        connect(m_phoneRelay, &Scanner::PhoneCameraRelayClient::phoneConnectedChanged, this,
                [this](bool connected) {
            m_phoneConnected = connected;
            if (connected) {
                setPhoneStatus(tr("Phone connected (Cloud Relay) — keep scanning"));
                showScanMessage(tr("Phone connected (Relay)"));
            }
            emit phoneRelayStateChanged();
        });
        connect(m_phoneRelay, &Scanner::PhoneCameraRelayClient::imageReceived,
                this, &QuickAddBar::scanPhoneImage);
        connect(m_phoneRelay, &Scanner::PhoneCameraRelayClient::drawerCodeReceived,
                this, &QuickAddBar::handlePhoneDrawerCode);
        connect(m_phoneRelay, &Scanner::PhoneCameraRelayClient::actionRequested,
                this, &QuickAddBar::handlePhoneAction);
    }
    if (m_view)
        m_phoneRelay->setActiveDrawer(m_view->activeDrawer());
    m_phoneRelay->start(phoneRelayUrl());
#endif
}

bool QuickAddBar::startPhoneCameraServer()
{
    if (!m_phoneCamera) {
        m_phoneCamera = new Scanner::PhoneCameraServer(this);
        {
            auto *server = m_phoneCamera;
            auto inspector = std::make_shared<QPointer<CockpitInspectorWidget>>();
            auto *memory = new PhoneSessionMemory(server,
                [this]() -> View * { return m_view.data(); },
                [inspector]() -> CockpitInspectorWidget * {
                    if (!*inspector)
                        *inspector = findPhoneSessionInspector();
                    return inspector->data();
                },
                [this, server](const QString &drawer) {
                    server->setActiveDrawer(drawer);
#if defined(BS_HAS_PHONE_RELAY)
                    if (m_phoneRelay)
                        m_phoneRelay->setActiveDrawer(drawer);
#endif
                });
            QPointer<PhoneSessionMemory> guarded(memory);
            server->setSessionHandler([guarded](const QString &op, const QString &key, const QJsonObject &patch) {
                return guarded ? guarded->handle(op, key, patch) : QJsonObject();
            });
        }
        m_phoneCamera->enableFastPhoneScans([this]() {
            if (!isDatabaseResetting())
                publishPhoneInventory(true);
        });
        m_phoneCamera->setAutoAddEnabled(m_autoAddOnScan);

        connect(m_phoneCamera, &Scanner::PhoneCameraServer::clientConnected, this, [this]() {
            m_phoneConnected = true;
            if (m_phoneScanIds.isEmpty()) {
                setPhoneStatus(tr("Phone connected — you can close this window and keep scanning"));
                showScanMessage(tr("Phone connected"));
            }
        });
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::imageReceived,
                this, &QuickAddBar::scanPhoneImage);
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::imageWithFallbackReceived,
                this, &QuickAddBar::scanPhoneImageWithFallback);
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::clientImageReceived,
                this, &QuickAddBar::handlePhoneClientImage);
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::fullFrameReceived,
                this, &QuickAddBar::handlePhoneFullFrame);
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::stillPhotoReceived,
                this, [this](const QImage &image) {
                    if (image.isNull())
                        return;
                    setPhoneStatus(tr("Photo received - scan it in the Photo tab"));
                    showScanMessage(tr("Photo received"));
                    emit phoneStillPhotoReceived(image);
                });
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::drawerCodeReceived,
                this, &QuickAddBar::handlePhoneDrawerCode);
        if (m_view) {
            connect(m_view, &View::colorLockChanged, this, [this](bool, const BrickLink::Color *) {
                publishPhoneColorSync();
            });
        }
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::documentCountsRequested, this, [this]() {
            publishPhoneInventory(false);
            QJsonObject counts;
            phoneDocCounts(m_view, counts);
            m_phoneCamera->setDocumentCounts(counts.value(u"docLots"_qs).toInt(), counts.value(u"docPcs"_qs).toInt());
            const BrickLink::Lot *lot = m_view ? m_view->lastPhoneScanLot() : nullptr;
            const QJsonObject fb = m_phoneCamera->lastScanFeedback();
            if (lot && lot->item() && m_view->model()
                && fb.value(u"itemId"_qs).toString() == QString::fromLatin1(lot->item()->id()))
                m_phoneCamera->setPhoneLotPrice(lot->price(), m_view->model()->currencyCode());
            else
                m_phoneCamera->setPhoneLotPrice(0, QString());
        });
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::actionRequested,
                this, &QuickAddBar::handlePhoneAction);
        connect(Scanner::core(), &Scanner::Core::detailedScanFinished, this,
                [this](uint scanId, const Scanner::Core::DetailedScanResult &result) {
            if (!m_phoneScanIds.remove(scanId))
                return;
            const QImage scannedPhoto = m_phoneScanImages.take(scanId);
            const View::ScanTarget target = m_phoneScanTargets.take(scanId);
            const QImage fullFrame = m_phoneScanFallbacks.take(scanId);
            const bool fullFrameRetry = m_phoneScanRetried.remove(scanId);
            const QString clientScan = m_phoneScanClients.take(scanId);
            QElapsedTimer resultTimer;
            resultTimer.start();
            if (result.items.isEmpty() || !result.items.constFirst().item) {
                if (m_deferredPhoneScans.remove(scanId) && !fullFrameRetry && !clientScan.isEmpty()) {
                    m_phoneFullFrameWaits.insert(clientScan, PhoneFullFrameWait { scannedPhoto, target, false });
                    m_phoneCamera->requestPhoneFullFrame(clientScan, false);
                    QTimer::singleShot(30000, this, [this, clientScan]() {
                        if (m_phoneFullFrameWaits.contains(clientScan))
                            handlePhoneFullFrame(clientScan, {});
                    });
                    return;
                }
                if (!fullFrame.isNull() && !fullFrameRetry) {
                    const uint retryId = Scanner::core()->scanDetailed(fullFrame, nullptr, true, QByteArray(), true);
                    if (retryId) {
                        m_phoneScanIds.insert(retryId);
                        m_phoneScanImages.insert(retryId, fullFrame);
                        m_phoneScanTargets.insert(retryId, target);
                        m_phoneScanRetried.insert(retryId);
                        if (!clientScan.isEmpty())
                            m_phoneScanClients.insert(retryId, clientScan);
                        return;
                    }
                }
                ScanScores::begin(QVector<ScanCandidate>(), u"phone"_qs, u"not_recognized"_qs);
                setPhoneStatus(tr("No matching item found - try again."), true);
                showScanMessage(tr("No match — try again"), true);
                if (m_view && m_view->isCockpitMode())
                    View::playFeedbackTone(View::FeedbackTone::NotRecognized);
                QJsonObject fb {
                    { u"status"_qs, u"nomatch"_qs },
                    { u"cue"_qs, u"Not recognized"_qs },
                    { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
                };
                if (!clientScan.isEmpty())
                    fb.insert(u"clientScan"_qs, clientScan);
                pushPhoneFeedback(fb);
                return;
            }
            m_deferredPhoneScans.remove(scanId);
            const auto &best = result.items.constFirst();
            if (!clientScan.isEmpty() && m_phoneCamera) {
                // Send the identification before desktop updates, pictures, prices and alternatives.
                m_phoneCamera->setLastScanImage({}, false);
                m_phoneCamera->setLastScanFeedback(QJsonObject {
                    { u"status"_qs, u"matched"_qs },
                    { u"preliminary"_qs, true },
                    { u"itemId"_qs, detachedFromDatabase(QString::fromLatin1(best.item->id())) },
                    { u"itemName"_qs, detachedFromDatabase(best.item->name()) },
                    { u"phoneScanId"_qs, int(scanId) },
                    { u"clientScan"_qs, clientScan },
                });
            }
            const BrickLink::Color *color = nullptr;
            if (!result.colors.isEmpty())
                color = result.colors.constFirst().color;
            QVector<ScanCandidate> candidates;
            const int maxCands = std::min(5, static_cast<int>(result.items.size()));
            candidates.reserve(maxCands);
            for (int i = 0; i < maxCands; ++i) {
                if (result.items.at(i).item)
                    candidates.append(ScanCandidate { result.items.at(i).item, color, result.items.at(i).score });
            }
            // Fill up to three recognition alternatives, skipping unresolved and duplicate items.
            auto contains = [&candidates](const BrickLink::Item *item) {
                for (const auto &c : std::as_const(candidates))
                    if (c.item == item)
                        return true;
                return false;
            };
            auto appendExtra = [&](const QVector<Scanner::Core::DetailedItemMatch> &items, int from) {
                for (int i = from; i < items.size(); ++i) {
                    QSet<const BrickLink::Item *> unique;
                    for (const auto &candidate : std::as_const(candidates))
                        unique.insert(candidate.item);
                    if (unique.size() >= 4)
                        break;
                    const auto &m = items.at(i);
                    if (m.item && !contains(m.item))
                        candidates.append(ScanCandidate { m.item, color, m.score, true });
                }
            };
            appendExtra(result.items, maxCands);
            appendExtra(result.extraAlternates, 0);
            QJsonObject phoneScan {
                { u"phoneScanId"_qs, int(scanId) },
                { u"fullFrameRetry"_qs, fullFrameRetry },
                { u"boundingBox"_qs, QJsonValue(QJsonValue::Null) },
            };
            {
                const auto &bb = result.boundingBox;
                const double baseW = bb.imageSize.width() > 0 ? bb.imageSize.width() : double(scannedPhoto.width());
                const double baseH = bb.imageSize.height() > 0 ? bb.imageSize.height() : double(scannedPhoto.height());
                if (bb.isValid() && baseW > 0 && baseH > 0) {
                    const QRectF n = QRectF(bb.rect.x() / baseW, bb.rect.y() / baseH,
                                            bb.rect.width() / baseW, bb.rect.height() / baseH)
                                         .intersected(QRectF(0, 0, 1, 1));
                    if (!n.isEmpty()) {
                        phoneScan.insert(u"boundingBox"_qs, QJsonObject {
                            { u"left"_qs, n.left() },
                            { u"top"_qs, n.top() },
                            { u"right"_qs, n.right() },
                            { u"bottom"_qs, n.bottom() },
                            { u"imageWidth"_qs, scannedPhoto.width() },
                            { u"imageHeight"_qs, scannedPhoto.height() },
                        });
                    }
                }
            }
            if (!clientScan.isEmpty())
                phoneScan.insert(u"clientScan"_qs, clientScan);
            applyScannedCandidates(candidates, Scanner::Core::cropPhotoToBoundingBox(scannedPhoto, result.boundingBox),
                                   target, phoneScan);
            if (!clientScan.isEmpty() && m_phoneCamera) {
                qCInfo(LogScanner) << "Phone scan" << scanId << "desktop result processing"
                                   << resultTimer.elapsed() << "ms";
                m_phoneCamera->finishPhoneClient(clientScan);
            }
            if (m_autoAddOnScan && !(best.score >= AutoAddMinimumScore()))
                setPhoneStatus(tr("Last scan: %1 (%2) — added, check it").arg(best.item->name(),
                                                                          QString::fromLatin1(best.item->id())));
            else
                setPhoneStatus(tr("Last scan: %1 (%2)").arg(best.item->name(),
                                                           QString::fromLatin1(best.item->id())));
            // Do not activate the window or move focus when a phone scan finishes.
        });
        connect(Scanner::core(), &Scanner::Core::detailedScanFailed, this,
                [this](uint scanId, const QString &error) {
            if (!m_phoneScanIds.remove(scanId))
                return;
            m_phoneScanImages.remove(scanId);
            m_phoneScanTargets.remove(scanId);
            m_phoneScanFallbacks.remove(scanId);
            m_phoneScanRetried.remove(scanId);
            m_deferredPhoneScans.remove(scanId);
            const QString clientScan = m_phoneScanClients.take(scanId);
            setPhoneStatus(tr("An error occurred:") + u' ' + error, true);
            showScanMessage(tr("Scan failed"), true);
            if (m_view && m_view->isCockpitMode())
                View::playFeedbackTone(View::FeedbackTone::NotRecognized);
            m_statusLabel->setToolTip(error);
            QJsonObject fb {
                { u"status"_qs, u"nomatch"_qs },
                { u"cue"_qs, u"Not recognized"_qs },
                { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
            };
            if (!clientScan.isEmpty())
                fb.insert(u"clientScan"_qs, clientScan);
            pushPhoneFeedback(fb);
        });
    }

    publishPhoneColorSync();
    const bool started = m_phoneCamera->start();
    if (m_view)
        m_phoneCamera->setActiveDrawer(m_view->activeDrawer());
    if (isPhoneRelayMode())
        syncPhoneRelayConnection();
    if (started) {
        if (m_phoneStatus.isEmpty()) {
            setPhoneStatus(m_phoneConnected
                           ? tr("Phone connected — you can close this window and keep scanning")
                           : tr("Scan with your phone's camera to connect"));
        }
    } else {
        setPhoneStatus(tr("Could not start the phone camera server:") + u' '
                       + m_phoneCamera->lastError(), true);
    }
    if (m_phoneButton)
        m_phoneButton->setChecked(isPhoneCameraRunning());
    languageChange();
    return started;
}

void QuickAddBar::showPhoneCamera()
{
    const bool started = startPhoneCameraServer();
    if (!m_phoneCameraDialog) {
        m_phoneCameraDialog = new PhoneCameraDialog(window());
        connect(m_phoneCameraDialog, &PhoneCameraDialog::disconnectRequested,
                this, &QuickAddBar::stopPhoneCamera);
    }

    if (started) {
        m_phoneCameraDialog->setSessionUrl(m_phoneCamera->url());
        if (m_phoneStatus.isEmpty()) {
            setPhoneStatus(m_phoneConnected
                           ? tr("Phone connected — you can close this window and keep scanning")
                           : tr("Scan with your phone's camera to connect"));
        } else {
            m_phoneCameraDialog->setStatus(m_phoneStatus, m_phoneStatusError);
        }
    } else {
        m_phoneCameraDialog->setSessionUrl({ });
        setPhoneStatus(tr("Could not start the phone camera server:") + u' '
                       + m_phoneCamera->lastError(), true);
    }
    m_phoneButton->setChecked(isPhoneCameraRunning());
    languageChange();

    m_phoneCameraDialog->show();
    m_phoneCameraDialog->raise();
    m_phoneCameraDialog->activateWindow();
}

void QuickAddBar::stopPhoneCamera()
{
    if (m_phoneCamera)
        m_phoneCamera->stop();
#if defined(BS_HAS_PHONE_RELAY)
    if (m_phoneRelay)
        m_phoneRelay->stop();
#endif
    m_phoneScanIds.clear();
    m_phoneScanImages.clear();
    m_phoneScanTargets.clear();
    m_phoneScanFallbacks.clear();
    m_phoneScanRetried.clear();
    m_phoneScanClients.clear();
    m_deferredPhoneScans.clear();
    m_phoneFullFrameWaits.clear();
    m_phoneConnected = false;
    m_phoneStatus.clear();
    m_phoneStatusError = false;
    if (m_phoneCameraDialog) {
        m_phoneCameraDialog->setSessionUrl({ });
        m_phoneCameraDialog->hide();
    }
    m_phoneButton->setChecked(false);
    languageChange();
    emit phoneCameraStateChanged(false, false, QString(), false);
}

void QuickAddBar::scanPhoneImage(const QImage &image)
{
    scanPhoneImageWithFallback(image, QImage());
}

void QuickAddBar::scanPhoneImageWithFallback(const QImage &image, const QImage &fullFrame)
{
    const QString clientScan = std::exchange(m_incomingPhoneClient, QString());
    const bool deferred = std::exchange(m_incomingPhoneDeferred, false);
    if (!isPhoneCameraRunning()) {
        if (m_phoneCamera)
            m_phoneCamera->finishPhoneClient(clientScan);
        return;
    }

    if (deferred && m_view && m_view->isCockpitMode()) {
        for (QWidget *widget : QApplication::allWidgets()) {
            auto *cockpit = qobject_cast<CockpitInspectorWidget *>(widget);
            if (cockpit && cockpit->currentTab() == CockpitInspectorWidget::TabScan
                && cockpit->scanSource() == CockpitInspectorWidget::SourceMultiPart) {
                m_phoneFullFrameWaits.insert(clientScan,
                    PhoneFullFrameWait { image, View::ScanTarget(m_view), true });
                m_phoneCamera->requestPhoneFullFrame(clientScan, true);
                QTimer::singleShot(30000, this, [this, clientScan]() {
                    if (m_phoneFullFrameWaits.contains(clientScan))
                        handlePhoneFullFrame(clientScan, {});
                });
                return;
            }
        }
    }

    bool handled = false;
    emit phonePhotoReceived(fullFrame.isNull() ? image : fullFrame, &handled);
    if (handled) {
        if (m_phoneCamera)
            m_phoneCamera->finishPhoneClient(clientScan);
        setPhoneStatus(tr("Photo received - scan it in the Photo tab"));
        showScanMessage(tr("Photo received"));
        return;
    }

    const uint scanId = Scanner::core()->scanDetailed(image, nullptr, true, QByteArray(), true);
    if (!scanId) {
        if (m_phoneCamera)
            m_phoneCamera->finishPhoneClient(clientScan);
        setPhoneStatus(tr("Scanning failed"), true);
        showScanMessage(tr("Scanning failed"), true);
        return;
    }
    m_phoneScanIds.insert(scanId);
    if (!clientScan.isEmpty()) {
        m_phoneScanClients.insert(scanId, clientScan);
        if (deferred)
            m_deferredPhoneScans.insert(scanId);
    }
    m_phoneScanImages.insert(scanId, image);
    m_phoneScanTargets.insert(scanId, View::ScanTarget(m_view));
    if (!fullFrame.isNull())
        m_phoneScanFallbacks.insert(scanId, fullFrame);
    setPhoneStatus(tr("Identifying part..."));
    if (!m_compactCockpitMode)
        showScanMessage(tr("Identifying part..."));
}

void QuickAddBar::handlePhoneClientImage(const QImage &image, const QImage &fullFrame,
                                         const QString &clientScan, bool deferred)
{
    m_incomingPhoneClient = clientScan;
    m_incomingPhoneDeferred = deferred;
    scanPhoneImageWithFallback(image, fullFrame);
}

void QuickAddBar::handlePhoneFullFrame(const QString &clientScan, const QImage &image)
{
    if (!m_phoneCamera || !m_phoneFullFrameWaits.contains(clientScan))
        return;
    const PhoneFullFrameWait waiting = m_phoneFullFrameWaits.take(clientScan);
    if (waiting.multipart && !image.isNull()) {
        bool handled = false;
        emit phonePhotoReceived(image, &handled);
        if (handled) {
            setPhoneStatus(tr("Photo received - scan it in the Photo tab"));
            showScanMessage(tr("Photo received"));
        } else if (waiting.target.matches(m_view)) {
            // The desktop left multi-part mode while the full frame was being uploaded.
            m_incomingPhoneClient = clientScan;
            scanPhoneImageWithFallback(waiting.crop, image);
            return;
        }
        m_phoneCamera->finishPhoneClient(clientScan);
        return;
    }
    if (!waiting.multipart && !image.isNull()) {
        const uint retryId = Scanner::core()->scanDetailed(image, nullptr, true, QByteArray(), true);
        if (retryId) {
            m_phoneScanIds.insert(retryId);
            m_phoneScanImages.insert(retryId, image);
            m_phoneScanTargets.insert(retryId, waiting.target);
            m_phoneScanRetried.insert(retryId);
            m_phoneScanClients.insert(retryId, clientScan);
            return;
        }
    }
    setPhoneStatus(tr("No matching item found - try again."), true);
    showScanMessage(tr("No match — try again"), true);
    pushPhoneFeedback({
        { u"status"_qs, u"nomatch"_qs },
        { u"cue"_qs, u"Not recognized"_qs },
        { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
        { u"clientScan"_qs, clientScan },
    });
}

void QuickAddBar::setPhoneStatus(const QString &text, bool error)
{
    m_phoneStatus = text;
    m_phoneStatusError = error;
    if (m_phoneCameraDialog)
        m_phoneCameraDialog->setStatus(text, error);
    emit phoneCameraStateChanged(isPhoneCameraRunning(), m_phoneConnected, m_phoneStatus, m_phoneStatusError);
}

#endif // BS_HAS_PHONE_CAMERA


QString QuickAddBar::verifyDrawerCode(const QString &proposed, const QString &title)
{
    if (!m_interactiveDrawerVerify)
        return proposed;

    QDialog dlg(window());
    dlg.setWindowTitle(title);
    auto *lay = new QVBoxLayout(&dlg);
    auto *msg = new QLabel(tr("Check the drawer code, fix it if needed, then press Enter or Confirm."), &dlg);
    msg->setWordWrap(true);
    lay->addWidget(msg);
    auto *edit = new QLineEdit(proposed, &dlg);
    edit->setAccessibleName(tr("Drawer code"));
    edit->selectAll();
    lay->addWidget(edit);
    if (m_view && m_view->isCockpitMode() && View::drawerScannerFactory()) {
        View::drawerScannerFactory()(&dlg, lay, -1, [edit, &dlg](const QString &code) {
            edit->setText(code);
            dlg.accept();
        });
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
    auto *okBtn = buttons->addButton(tr("Confirm"), QDialogButtonBox::AcceptRole);
    okBtn->setDefault(true);
    lay->addWidget(buttons);
    connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    edit->setFocus();
    if (dlg.exec() != QDialog::Accepted)
        return QString();
    return edit->text().trimmed();
}

void QuickAddBar::publishPhoneColorSync(bool ok, const QString &bannerText)
{
#if defined(BS_HAS_PHONE_CAMERA)
    if (!m_phoneCamera)
        return;
    QJsonObject sync;
    sync.insert(u"ok"_qs, ok);
    const BrickLink::Lot *lot = m_view ? m_view->lastPhoneScanLot() : nullptr;

    QJsonArray tops;
    if (lot && lot->item()) {
        // Same order as the desktop Colors list: recommended, pinned, then known colors by set count.
        const BrickLink::Item *item = lot->item();
        QVector<const BrickLink::Color *> known;
        const auto appears = item->appearsIn();
        for (auto it = appears.cbegin(); it != appears.cend(); ++it) {
            if (it.key() && it.key()->id() != 0 && static_cast<int>(it.value().size()) > 0)
                known.append(it.key());
        }
        if (View::itemUsesNotApplicableColor(item)) {
            if (const auto *na = BrickLink::core()->color(0); na && !known.contains(na))
                known.append(na);
        }
        for (const auto *obs : View::observedColorsForItem(item)) {
            if (obs && !known.contains(obs))
                known.append(obs);
        }
        const bool showAll = known.isEmpty()
            || Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, false).toBool();
        QVector<const BrickLink::Color *> source = known;
        if (showAll) {
            source.clear();
            for (const auto &c : BrickLink::core()->colors())
                source.append(&c);
        }
        const auto *suggested = m_view ? m_view->suggestedColorForLot(lot) : nullptr;
        QVector<const BrickLink::Color *> ordered;
        if (suggested && (suggested->id() != 0 || known.contains(suggested)) && (showAll || known.contains(suggested)))
            ordered.append(suggested);
        const QSet<uint> pinned = Config::inst()->pinnedColorIds();
        for (uint pid : pinned) {
            if (const auto *c = BrickLink::core()->color(pid)) {
                if ((showAll || known.contains(c)) && !ordered.contains(c))
                    ordered.append(c);
            }
        }
        QVector<const BrickLink::Color *> rest;
        for (const auto *c : source) {
            if (c && !ordered.contains(c))
                rest.append(c);
        }
        QHash<const BrickLink::Color *, int> colorCounts;
        for (auto it = appears.cbegin(); it != appears.cend(); ++it)
            colorCounts.insert(it.key(), static_cast<int>(it.value().size()));
        std::sort(rest.begin(), rest.end(), [&colorCounts](const BrickLink::Color *a, const BrickLink::Color *b) {
            const int ca = colorCounts.value(a);
            const int cb = colorCounts.value(b);
            if (ca != cb)
                return ca > cb;
            return a->name() < b->name();
        });
        ordered.append(rest);
        QJsonArray allCols;
        for (const auto *c : std::as_const(ordered)) {
            if (!c)
                continue;
            allCols.append(QJsonObject {
                { u"id"_qs, int(c->id()) },
                { u"name"_qs, c->name() },
                { u"shortName"_qs, View::colorShortName(c) },
                { u"hex"_qs, c->color().name() },
                { u"sets"_qs, colorCounts.value(c) },
            });
        }
        bool colorless = !item->itemType() || !item->itemType()->hasColors();
        if (!colorless && View::itemUsesNotApplicableColor(item)
            && (!lot->color() || lot->color()->id() == 0)) {
            colorless = true;
            for (const auto *c : known) {
                if (c && c->id() != 0) { colorless = false; break; }
            }
        }
        sync.insert(u"colorless"_qs, colorless);
        if (colorless) {
            ordered.clear();
            allCols = QJsonArray();
        }
        sync.insert(u"allColors"_qs, allCols);
        if (ordered.size() > 4)
            ordered.resize(4);
        for (const auto *c : ordered) {
            if (!c)
                continue;
            tops.append(QJsonObject {
                { u"id"_qs, int(c->id()) },
                { u"name"_qs, c->name() },
                { u"shortName"_qs, View::colorShortName(c) },
                { u"hex"_qs, c->color().name() },
            });
        }
        if (lot->color() && lot->color()->id() != 0) {
            sync.insert(u"colorId"_qs, int(lot->color()->id()));
            sync.insert(u"colorName"_qs, lot->color()->name());
            sync.insert(u"colorHex"_qs, lot->color()->color().name());
        }
    }
    sync.insert(u"topColors"_qs, tops);
    if (m_view && m_view->isColorLockEnabled() && m_view->lockedColor()) {
        const auto *lc = m_view->lockedColor();
        sync.insert(u"lockedColor"_qs, QJsonObject {
            { u"id"_qs, int(lc->id()) },
            { u"shortName"_qs, View::colorShortName(lc) },
            { u"name"_qs, lc->name() },
        });
    } else {
        sync.insert(u"lockedColor"_qs, QJsonValue::Null);
    }
    if (!bannerText.isEmpty())
        sync.insert(u"bannerText"_qs, bannerText);
    phoneDocCounts(m_view, sync);
    m_phoneCamera->setColorSync(sync);
#else
    Q_UNUSED(ok)
    Q_UNUSED(bannerText)
#endif
}


void QuickAddBar::rememberQuickAddHistory(const BrickLink::Item *item, const BrickLink::Color *color)
{
    ADD_PERF("quickadd_history");
    if (!item)
        return;
    const QString entry = QString(QChar::fromLatin1(item->itemTypeId())) + u":"_qs
        + QString::fromLatin1(item->id()) + u":"_qs
        + QString::number(color ? color->id() : 0);
    QStringList hist = Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs).toStringList();
    hist.removeAll(entry);
    // Also drop older entries for the same item so the latest color wins.
    const QString prefix = QString(QChar::fromLatin1(item->itemTypeId())) + u":"_qs + QString::fromLatin1(item->id()) + u":"_qs;
    for (int i = hist.size() - 1; i >= 0; --i) {
        if (hist.at(i).startsWith(prefix))
            hist.removeAt(i);
    }
    hist.prepend(entry);
    while (hist.size() > 20)
        hist.removeLast();
    Config::inst()->setValue(u"MainWindow/SortingCockpit/QuickAddHistory"_qs, hist);

    bool fromCamera = false;
    for (const auto &c : std::as_const(m_lastCandidates)) {
        if (c.item == item) {
            fromCamera = true;
            break;
        }
    }
    if (!fromCamera)
        emit manualRecentAdded(item, color);
}

void QuickAddBar::toggleRecentDropdown()
{
    if (!m_completer || !m_completer->popup())
        return;
    if (m_completer->popup()->isVisible() && m_showingQuickAddHistory) {
        dismissSuggestions();
        return;
    }
    showQuickAddHistory(true);
}

void QuickAddBar::showQuickAddHistory(bool force)
{
    if (!m_searchEdit || (!force && !m_searchEdit->text().trimmed().isEmpty()) || !BrickLink::core()
            || isDatabaseResetting())
        return;
    if (force && m_searchTimer)
        m_searchTimer->stop();
    const QStringList hist = Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs).toStringList();
    m_completerModel->clear();
    m_showingQuickAddHistory = false;
    for (const QString &entry : hist) {
        const QStringList parts = entry.split(u':');
        if (parts.size() != 3 || parts.at(0).isEmpty())
            continue;
        const auto *item = BrickLink::core()->item(parts.at(0).at(0).toLatin1(), parts.at(1).toLatin1());
        if (!item)
            continue;
        const auto *color = BrickLink::core()->color(parts.at(2).toUInt());
        QString label = u"Recent  "_qs + formatSuggestionLabel(item);
        if (color && color->id() != 0)
            label += u"  · "_qs + color->name();
        auto *rowItem = new QStandardItem(label);
        rowItem->setData(item->itemTypeAndId(), ItemFullIdRole);
        rowItem->setData(color ? color->id() : 0u, Qt::UserRole + 2);
        rowItem->setIcon(itemThumbnailIcon(item, color ? color : item->defaultColor()));
        m_completerModel->appendRow(rowItem);
        m_showingQuickAddHistory = true;
    }
    if (m_showingQuickAddHistory && (force || m_searchEdit->hasFocus())) {
        if (force && !m_searchEdit->hasFocus())
            m_searchEdit->setFocus(Qt::MouseFocusReason);
        m_completer->setCompletionPrefix(QString());
        m_completer->complete();
    }
}


QIcon QuickAddBar::itemThumbnailIcon(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return colorSwatchIcon(color);
    if (auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
        pic && pic->isValid() && !pic->image().isNull()) {
        return QIcon(QPixmap::fromImage(pic->image().scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
    return colorSwatchIcon(color);
}


void QuickAddBar::hideHoverPreview()
{
    if (m_hoverPreview)
        m_hoverPreview->hide();
    m_hoverItem = nullptr;
    m_hoverColor = nullptr;
}

void QuickAddBar::showHoverPreview(const BrickLink::Item *item, const BrickLink::Color *color, const QPoint &globalPos)
{
    if (!item || isDatabaseResetting())
        return;
    if (!m_hoverPreview) {
        m_hoverPreview = new QFrame(nullptr, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                                             | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
        m_hoverPreview->setObjectName(u"QuickAddHoverPreview"_qs);
        m_hoverPreview->setAttribute(Qt::WA_ShowWithoutActivating);
        m_hoverPreview->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_hoverPreview->setFocusPolicy(Qt::NoFocus);
        m_hoverPreview->setStyleSheet(u"QFrame#QuickAddHoverPreview { background: #161b22; border: 1px solid #388bfd; border-radius: 8px; } QLabel { color: #e6edf3; background: transparent; }"_qs);
        auto *lay = new QVBoxLayout(m_hoverPreview);
        lay->setContentsMargins(8, 8, 8, 8);
        lay->setSpacing(6);
        m_hoverImage = new QLabel(m_hoverPreview);
        m_hoverImage->setFixedSize(160, 160);
        m_hoverImage->setAlignment(Qt::AlignCenter);
        m_hoverText = new QLabel(m_hoverPreview);
        m_hoverText->setWordWrap(true);
        m_hoverText->setFixedWidth(160);
        lay->addWidget(m_hoverImage, 0, Qt::AlignCenter);
        lay->addWidget(m_hoverText);
    }
    m_hoverItem = item;
    m_hoverColor = color;
    QPixmap pm;
    if (BrickLink::core() && BrickLink::core()->pictureCache()) {
        if (auto pic = BrickLink::core()->pictureCache()->picture(item, color, true);
            pic && pic->isValid() && !pic->image().isNull()) {
            pm = QPixmap::fromImage(pic->image().scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    }
    if (pm.isNull())
        m_hoverImage->setText(tr("Loading…"));
    else {
        m_hoverImage->setPixmap(pm);
        m_hoverImage->setText(QString());
    }
    QString text = QString::fromLatin1(item->id()) + u" — "_qs + item->name();
    if (color && color->id() != 0)
        text += u"\n"_qs + color->name();
    m_hoverText->setText(text);
    m_hoverPreview->adjustSize();
    const QSize card = m_hoverPreview->size();

    QScreen *screen = QGuiApplication::screenAt(globalPos);
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect sg = screen ? screen->availableGeometry() : QRect(globalPos, QSize(1440, 900));

    auto *popup = (m_completer && m_completer->popup() && m_completer->popup()->isVisible()) ? m_completer->popup() : nullptr;
    QPoint pos;
    if (popup) {
        // Place the card strictly outside the dropdown: right side first, then left, then clamp.
        const QRect popupRect(popup->mapToGlobal(QPoint(0, 0)), popup->size());
        int rowTop = globalPos.y();
        const QPoint vpPos = popup->viewport()->mapFromGlobal(globalPos);
        const QModelIndex idx = popup->indexAt(vpPos);
        if (idx.isValid())
            rowTop = popup->viewport()->mapToGlobal(popup->visualRect(idx).topLeft()).y();
        int x = popupRect.right() + 10;
        if (x + card.width() > sg.right() - 8) {
            const int leftX = popupRect.left() - card.width() - 10;
            if (leftX >= sg.left() + 8)
                x = leftX;
            else
                x = std::clamp(x, sg.left() + 8, std::max(sg.left() + 8, sg.right() - 8 - card.width()));
        }
        const int y = std::clamp(rowTop, sg.top() + 8, std::max(sg.top() + 8, sg.bottom() - 8 - card.height()));
        pos = QPoint(x, y);
    } else {
        int x = globalPos.x() + 18;
        if (x + card.width() > sg.right() - 8)
            x = globalPos.x() - card.width() - 18;
        x = std::clamp(x, sg.left() + 8, std::max(sg.left() + 8, sg.right() - 8 - card.width()));
        const int y = std::clamp(globalPos.y() + 12, sg.top() + 8, std::max(sg.top() + 8, sg.bottom() - 8 - card.height()));
        pos = QPoint(x, y);
    }
    m_hoverPreview->move(pos);
    m_hoverPreview->show();
    m_hoverPreview->raise();
}
