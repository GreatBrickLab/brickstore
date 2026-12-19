// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <vector>

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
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

namespace {

constexpr int ItemFullIdRole = Qt::UserRole + 1;
constexpr int ColorIdRole = Qt::UserRole + 1;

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

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"quickAddSearch"_qs);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(180);
    m_searchEdit->installEventFilter(this);

    m_completerModel = new QStandardItemModel(this);
    m_completer = new QCompleter(m_completerModel, this);
    m_completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setMaxVisibleItems(12);
    m_completer->popup()->setMinimumWidth(360);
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

    auto *divider = new QFrame(this);
    divider->setFrameShape(QFrame::VLine);
    divider->setFrameShadow(QFrame::Sunken);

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

    layout->addWidget(m_searchEdit, 4);
    layout->addWidget(m_colorCombo, 1);
    layout->addWidget(m_qtySpin, 0);
    layout->addWidget(m_condCombo, 0);
    layout->addWidget(m_mergeCheck, 0);
    layout->addWidget(m_addButton, 0);
    layout->addWidget(m_statusLabel, 0);
    layout->addWidget(divider, 0);
    layout->addWidget(m_addDockButton, 0);
    layout->addWidget(m_scanButton, 0);

    m_lastColorId = Config::inst()->value(u"MainWindow/QuickAddBar/ColorId"_qs, 11u).toUInt();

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

    connect(m_colorCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0) {
            const QVariant v = m_colorCombo->itemData(idx, ColorIdRole);
            if (v.isValid())
                m_lastColorId = v.toUInt();
        }
    });
    connect(m_condCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0)
            Config::inst()->setValue(u"MainWindow/QuickAddBar/Condition"_qs, m_condCombo->itemData(idx).toInt());
    });
    connect(m_mergeCheck, &QCheckBox::toggled, this, [](bool checked) {
        Config::inst()->setValue(u"MainWindow/QuickAddBar/Merge"_qs, checked);
    });

    connect(m_addDockButton, &QToolButton::clicked, this, &QuickAddBar::toggleAddItemsRequested);
    connect(m_scanButton, &QToolButton::clicked, this, &QuickAddBar::multiPartScanRequested);

    populateColorsForItem(nullptr);
    languageChange();
    updateAddEnabled();
}

QuickAddBar::~QuickAddBar()
{
    Config::inst()->setValue(u"MainWindow/QuickAddBar/ColorId"_qs, m_lastColorId);
}

void QuickAddBar::attach(View *view)
{
    m_view = view;
    if (m_colorCombo->count() == 0)
        populateColorsForItem(m_currentItem);
    updateAddEnabled();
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
    m_currentItem = item;
    m_updatingSearchText = true;
    if (item)
        m_searchEdit->setText(formatSuggestionLabel(item));
    else
        m_searchEdit->clear();
    m_updatingSearchText = false;

    populateColorsForItem(item);
    updateAddEnabled();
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
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    QFrame::changeEvent(e);
}

bool QuickAddBar::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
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
    }
    return QFrame::eventFilter(watched, event);
}

void QuickAddBar::languageChange()
{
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
    m_scanButton->setText(tr("Scan"));
    m_scanButton->setToolTip(tr("Open Multi-Part Scanner"));
}

void QuickAddBar::populateColorsForItem(const BrickLink::Item *item)
{
    const uint preferredColorId = m_lastColorId;

    m_colorCombo->blockSignals(true);
    m_colorCombo->clear();

    if (!BrickLink::core() || BrickLink::core()->colors().empty()) {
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
        if (c.id() == 0)
            continue;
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
}

void QuickAddBar::updateSuggestions()
{
    const QString text = m_searchEdit->text().trimmed();
    m_completerModel->clear();

    if (text.isEmpty()) {
        m_currentItem = nullptr;
        updateAddEnabled();
        return;
    }

    const auto ranked = rankItems(text, 20);
    for (const auto *it : ranked) {
        auto *rowItem = new QStandardItem(formatSuggestionLabel(it));
        rowItem->setData(it->itemTypeAndId(), ItemFullIdRole);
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
    if (const auto *it = BrickLink::core()->item(fullId.at(0), fullId.mid(1)))
        selectItem(it);
}

const BrickLink::Item *QuickAddBar::resolveCurrentInput()
{
    if (m_currentItem)
        return m_currentItem;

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

bool QuickAddBar::addCurrentItem()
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

    const auto mode = m_mergeCheck->isChecked()
            ? DocumentModel::AddLotMode::ConsolidateWithExisting
            : DocumentModel::AddLotMode::AddAsNew;

    m_view->model()->addLots({ lot }, mode)
            .then([view = m_view](int lastAddedRow) {
        if (view && lastAddedRow >= 0)
            view->setLatestRow(lastAddedRow);
    });

    const QString fullMsg = (!colorName.isEmpty() && color && color->id() != 0)
            ? tr("Added %1× %2 (%3)").arg(qty).arg(itemId, colorName)
            : tr("Added %1× %2").arg(qty).arg(itemId);
    m_statusLabel->setToolTip(fullMsg);
    showStatus(tr("✓ %1× %2").arg(qty).arg(itemId));

    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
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

void QuickAddBar::showStatus(const QString &text)
{
    m_statusLabel->setText(text);
    m_statusLabel->setVisible(!text.isEmpty());
    m_statusTimer->start();
}
