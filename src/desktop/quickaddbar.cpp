#include <QFocusEvent>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QCompleter>
#include <QDialog>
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
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTimer>
#include <QToolButton>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/item.h"
#include "bricklink/itemtype.h"
#include "bricklink/lot.h"
#include "common/config.h"
#include "common/documentmodel.h"
#include "view.h"
#include "quickaddbar.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/core.h"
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
    const uint preferredColorId = m_lastColorId;
    const bool cockpit = m_compactCockpitMode || (m_view && m_view->isCockpitMode());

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

bool QuickAddBar::addCurrentItem(const QString &scanDrawer)
{
    if (!m_view || !m_view->model())
        return false;

    const BrickLink::Item *item = resolveCurrentInput();
    if (!item)
        return false;

    const BrickLink::Color *color = currentColor();
    auto *lot = new BrickLink::Lot(item, color);
    lot->setQuantity(m_qtySpin->value());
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
    m_statusLabel->setToolTip(fullMsg);
    m_statusIsError = false;
    showStatus(tr("✓ %1× %2").arg(qty).arg(itemId));

    rememberQuickAddHistory(item, color);

    if (m_view && m_view->isCockpitMode()) {
        m_searchEdit->clear();
        m_currentItem = nullptr;
        updateAddEnabled();
        m_searchEdit->setFocus();
    } else {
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
    const bool suppressForRunnerUp = m_compactCockpitMode && !m_lastCandidates.isEmpty() && !m_statusIsError;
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
        m_scanButton->setVisible(!compact);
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

void QuickAddBar::applyScannedCandidates(const QVector<ScanCandidate> &candidates, const QImage &photo,
                                         const View::ScanTarget &target)
{
    if (isDatabaseResetting()) {
        showScanMessage(tr("Database update in progress — try again"), true);
        return;
    }

    if (View::isDrawerPromptOpen()) {
        const auto waitFor = target.isBound() ? target : View::ScanTarget(m_view);
        const auto generation = BrickLink::Database::generation();
        View::runAfterDrawerPrompt(this, [=, this]() {
            if (generation == BrickLink::Database::generation()) // otherwise the pointers are stale
                applyScannedCandidates(candidates, photo, waitFor);
        });
        return;
    }
    if (!target.matches(m_view)) {
        showScanMessage(tr("The scan was for another document — scan again"), true);
        return;
    }

    QVector<ScanCandidate> valid;
    valid.reserve(candidates.size());
    for (const auto &c : candidates) {
        if (c.item)
            valid.append(c);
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

    m_lastCandidates = valid;
    if (!photo.isNull())
        m_lastScanPhoto = photo;
    m_activeCandidateIndex = 0;
    m_lastScanWasAutoAdded = false;

    // Copies, because m_lastCandidates can change while the drawer prompt is open
    const ScanCandidate best = valid.constFirst();
    const QImage scanPhoto = m_lastScanPhoto;
    const QPointer<View> view = m_view;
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

    if (m_autoAddOnScan && m_view && m_view->model()) {
        const bool added = addCurrentItem(target.drawer());
        if (!view || (view != m_view))
            return; // the document was switched or closed while the drawer prompt was open
        if (added) {
            BrickLink::Lot *addedLot = view->lastAddedLot();
            m_lastScanWasAutoAdded = (addedLot != nullptr);
            view->setLastPhoneScanLot(addedLot, view->lastAddMergedQuantity());
            if (addedLot) {
                QVector<View::LotScanCandidate> viewCands;
                viewCands.reserve(valid.size());
                for (const auto &c : std::as_const(valid))
                    viewCands.append(View::LotScanCandidate { c.item, c.color, c.score });
                view->setLotScanCandidates(addedLot, viewCands, scanPhoto);
                const double secondScore = (valid.size() >= 2) ? valid.at(1).score : 0.0;
                if (view->isCockpitMode()) {
                    if (view->shouldPlayVariantOrLowConfidenceCue(addedLot, best.score, secondScore)) {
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
                    if (isVar) {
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
                    pushPhoneFeedback({
                        { u"status"_qs, isVar ? u"variant"_qs : u"matched"_qs },
                        { u"cue"_qs, cue },
                        { u"itemId"_qs, QString::fromLatin1(best.item->id()) },
                        { u"itemName"_qs, best.item->name() },
                        { u"colorName"_qs, lotCol ? lotCol->name() : QString() },
                        { u"colorHex"_qs, lotCol ? lotCol->color().name() : u"#475569"_qs },
                        { u"confidence"_qs, best.score },
                        { u"qty"_qs, addedLot->quantity() },
                        { u"activeDrawer"_qs, view->activeDrawer() },
                    });
                    publishPhoneColorSync();
                }
            }
            QString msg = (best.score > 0.0)
                    ? tr("Auto-added %1 (%2%)").arg(itemId).arg(pct)
                    : tr("Auto-added %1").arg(itemId);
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

    m_searchEdit->setFocus(Qt::OtherFocusReason);
    m_searchEdit->selectAll();
    if (m_completer->popup())
        m_completer->popup()->hide();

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

void QuickAddBar::pushPhoneFeedback(const QJsonObject &obj)
{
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
        QString banner;
        if (applied && col)
            banner = tr("Color set: %1").arg(col->name());
        else
            banner = tr("No scanned part to recolor");
        publishPhoneColorSync(applied, banner);
        return;
    }
    if (action == u"plus1"_qs) {
        if (m_view->selectedLots().isEmpty())
            m_view->stepLotQuantity(m_view->lastPhoneScanLot(), 1);
        else
            m_view->stepSelectedLotQuantity(1);
    } else if (action == u"undo"_qs) {
        if (auto *a = ActionManager::inst()->qAction("edit_undo"))
            a->trigger();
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
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::drawerCodeReceived,
                this, &QuickAddBar::handlePhoneDrawerCode);
        if (m_view) {
            connect(m_view, &View::colorLockChanged, this, [this](bool, const BrickLink::Color *) {
                publishPhoneColorSync();
            });
        }
        connect(m_phoneCamera, &Scanner::PhoneCameraServer::actionRequested,
                this, &QuickAddBar::handlePhoneAction);
        connect(Scanner::core(), &Scanner::Core::detailedScanFinished, this,
                [this](uint scanId, const Scanner::Core::DetailedScanResult &result) {
            if (!m_phoneScanIds.remove(scanId))
                return;
            const QImage scannedPhoto = m_phoneScanImages.take(scanId);
            const View::ScanTarget target = m_phoneScanTargets.take(scanId);
            if (result.items.isEmpty() || !result.items.constFirst().item) {
                setPhoneStatus(tr("No matching item found - try again."), true);
                showScanMessage(tr("No match — try again"), true);
                if (m_view && m_view->isCockpitMode())
                    View::playFeedbackTone(View::FeedbackTone::NotRecognized);
                pushPhoneFeedback({
                    { u"status"_qs, u"nomatch"_qs },
                    { u"cue"_qs, u"Not recognized"_qs },
                    { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
                });
                return;
            }
            const auto &best = result.items.constFirst();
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
            applyScannedCandidates(candidates, Scanner::Core::cropPhotoToBoundingBox(scannedPhoto, result.boundingBox),
                                   target);
            setPhoneStatus(tr("Last scan: %1 (%2)").arg(best.item->name(),
                                                       QString::fromLatin1(best.item->id())));
            if (View::isDrawerPromptOpen())
                return; // don't steal the focus from the prompt
            if (window())
                window()->activateWindow();
            m_searchEdit->setFocus(Qt::OtherFocusReason);
        });
        connect(Scanner::core(), &Scanner::Core::detailedScanFailed, this,
                [this](uint scanId, const QString &error) {
            if (!m_phoneScanIds.remove(scanId))
                return;
            m_phoneScanImages.remove(scanId);
            m_phoneScanTargets.remove(scanId);
            setPhoneStatus(tr("An error occurred:") + u' ' + error, true);
            showScanMessage(tr("Scan failed"), true);
            if (m_view && m_view->isCockpitMode())
                View::playFeedbackTone(View::FeedbackTone::NotRecognized);
            m_statusLabel->setToolTip(error);
            pushPhoneFeedback({
                { u"status"_qs, u"nomatch"_qs },
                { u"cue"_qs, u"Not recognized"_qs },
                { u"activeDrawer"_qs, m_view ? m_view->activeDrawer() : QString() },
            });
        });
    }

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
    if (!isPhoneCameraRunning())
        return;

    bool handled = false;
    emit phonePhotoReceived(image, &handled);
    if (handled) {
        setPhoneStatus(tr("Mat photo received - check the Multi-Part list"));
        showScanMessage(tr("Mat photo received"));
        return;
    }

    const uint scanId = Scanner::core()->scanDetailed(image, nullptr, true);
    if (!scanId) {
        setPhoneStatus(tr("Scanning failed"), true);
        showScanMessage(tr("Scanning failed"), true);
        return;
    }
    m_phoneScanIds.insert(scanId);
    m_phoneScanImages.insert(scanId, image);
    m_phoneScanTargets.insert(scanId, View::ScanTarget(m_view));
    setPhoneStatus(tr("Identifying part..."));
    showScanMessage(tr("Identifying part..."));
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
        const QImage photo = m_view ? m_view->photoPatchForLot(lot) : QImage();
        const auto colors = View::photoMatchTopColors(lot->item(), photo, 4);
        for (const auto *c : colors) {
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
    m_phoneCamera->setColorSync(sync);
#else
    Q_UNUSED(ok)
    Q_UNUSED(bannerText)
#endif
}


void QuickAddBar::rememberQuickAddHistory(const BrickLink::Item *item, const BrickLink::Color *color)
{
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
