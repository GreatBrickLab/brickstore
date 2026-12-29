#include <QTimer>
#include <QStyle>
#include <QDataStream>
#include <QGuiApplication>
#include <QComboBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTreeView>
#include <QIcon>
#include <QPixmap>
#include "bricklink/color.h"
#include "bricklink/picture.h"
#include "selectcolor.h"
#include <QScreen>
#include <QWindow>
#include <algorithm>
#include "bricklink/itemtype.h"
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QPushButton>
#include <QToolButton>
#include <QAction>
#include <QDialogButtonBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QShortcut>
#include <QKeyEvent>
#include <QApplication>
#include <QAbstractItemView>
#include "desktop/databaseresetguard.h"

#include "bricklink/core.h"
#include "bricklink/item.h"
#include "common/config.h"
#include "desktopuihelpers.h"
#include "selectitemdialog.h"
#include "selectitem.h"


SelectItemDialog::SelectItemDialog(bool popupMode, QWidget *parent)
    : QDialog(parent)
    , m_popupMode(popupMode)
{
    if (popupMode)
        setWindowFlags(Qt::Tool | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);
    setWindowTitle(tr("Select Item"));

    setSizeGripEnabled(true);
    setModal(true);
    w_si = new SelectItem(this);
    w_si->setExcludeWithoutInventoryFilter(false);
    w_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    connect(w_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(w_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto vboxLayout = new QVBoxLayout(this);
    // The native window title already names this dialog.
    vboxLayout->setContentsMargins(8, 8, 8, 8);
    vboxLayout->setSpacing(6);
    w_si->setObjectName(u"SelectItemDialogContent"_qs);
    w_si->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    if (popupMode) {
        w_variantStrip = new QWidget(this);
        w_variantStrip->setObjectName(u"ChangePartVariants"_qs);
        auto *strip = new QHBoxLayout(w_variantStrip);
        strip->setContentsMargins(0, 0, 0, 0);
        strip->setSpacing(6);
        auto *label = new QLabel(tr("Variants"), w_variantStrip);
        strip->addWidget(label);
        w_variantScroll = new QScrollArea(w_variantStrip);
        w_variantScroll->setFrameShape(QFrame::NoFrame);
        w_variantScroll->setWidgetResizable(true);
        w_variantScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        w_variantScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        w_variantScroll->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        w_variantHost = new QWidget(w_variantScroll);
        w_variantLayout = new QHBoxLayout(w_variantHost);
        w_variantLayout->setContentsMargins(0, 0, 0, 0);
        w_variantLayout->setSpacing(4);
        w_variantLayout->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        w_variantScroll->setWidget(w_variantHost);
        const int tileH = 46 + fontMetrics().height();
        w_variantScroll->setFixedHeight(tileH + w_variantScroll->horizontalScrollBar()->sizeHint().height());
        strip->addWidget(w_variantScroll, 1);
        w_variantStrip->hide();
        vboxLayout->addWidget(w_variantStrip, 0);

        auto *content = new QHBoxLayout();
        content->setContentsMargins(0, 0, 0, 0);
        content->setSpacing(8);
        content->addWidget(w_si, 1);

        w_colorPane = new QWidget(this);
        w_colorPane->setObjectName(u"ChangePartColorPane"_qs);
        auto *colorLayout = new QVBoxLayout(w_colorPane);
        colorLayout->setContentsMargins(0, 0, 0, 0);
        colorLayout->setSpacing(4);
        auto *colorTitle = new QLabel(tr("Color"), w_colorPane);
        colorLayout->addWidget(colorTitle);
        w_color = new SelectColor({ SelectColor::Feature::ColorLock }, w_colorPane);
        w_color->setObjectName(u"ChangePartColor"_qs);
        w_color->restoreState(SelectColor::defaultState());
        if (auto *filter = w_color->findChild<QComboBox *>()) {
            filter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            filter->setMinimumContentsLength(8);
            filter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        }
        if (auto *tree = w_color->findChild<QTreeView *>()) {
            tree->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
            tree->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
            tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        }
        colorLayout->addWidget(w_color, 1);
        if (auto *combo = w_color->findChild<QComboBox *>()) {
            connect(combo, &QComboBox::currentIndexChanged,
                    this, [this]() { fitColorPane(); });
        }
        w_colorLabel = new QLabel(w_colorPane);
        w_colorLabel->setObjectName(u"ChangePartColorStatus"_qs);
        w_colorLabel->setTextFormat(Qt::PlainText);
        w_colorLabel->setWordWrap(true);
        w_colorLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        w_colorLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        w_colorLabel->setFixedHeight(3 * fontMetrics().lineSpacing() + 4);
        colorLayout->addWidget(w_colorLabel);
        w_colorPane->setMinimumWidth(0);
        fitColorPane();
        content->addWidget(w_colorPane, 0);
        w_colorPane->hide();
        vboxLayout->addLayout(content, 1);

        w_lockNotice = new QWidget(this);
        w_lockNotice->setObjectName(u"ChangePartColorLockNotice"_qs);
        auto *noticeLayout = new QHBoxLayout(w_lockNotice);
        noticeLayout->setContentsMargins(4, 0, 4, 0);
        w_lockNoticeText = new QLabel(w_lockNotice);
        w_lockNoticeText->setTextFormat(Qt::PlainText);
        w_lockNoticeText->setWordWrap(true);
        auto *unlock = new QPushButton(tr("Unlock color"), w_lockNotice);
        unlock->setObjectName(u"ChangePartUnlockColor"_qs);
        unlock->setAutoDefault(false);
        noticeLayout->addWidget(w_lockNoticeText, 1);
        noticeLayout->addWidget(unlock);
        vboxLayout->insertWidget(vboxLayout->indexOf(w_variantStrip) + 1, w_lockNotice);
        w_lockNotice->hide();
        connect(unlock, &QPushButton::clicked, this, [this]() { w_color->setColorLock(false); });

        connect(w_color, &SelectColor::colorLockChanged, this, [this](const BrickLink::Color *color) {
            if (m_updatingColors || !m_hasColorChoice)
                return;
            applySharedColorLock(color, true);
        });

        connect(w_color, &SelectColor::colorSelected, this, [this](const BrickLink::Color *color, bool confirmed) {
            if (m_updatingColors || !m_hasColorChoice)
                return;
            // Filtering out a color that the new part is not known in must keep that color.
            if (color) {
                m_color = SavedColor(color);
                updateColorLabel();
                refreshVariantPictures();
                if (w_color->colorLock() && w_si->colorFilter() != color)
                    applySharedColorLock(color, false);
                if (confirmed && w_buttons->button(QDialogButtonBox::Ok)->isEnabled())
                    w_buttons->button(QDialogButtonBox::Ok)->animateClick();
            }
        });
        connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                this, [this](const BrickLink::PictureRef &) {
            if (w_variantStrip->isVisible())
                refreshVariantPictures();
        });
        m_resetGuard = new DatabaseResetGuard(this, [this]() {
            // The embedded color selector must not retain item pointers across a database reset.
            if (m_hasColorChoice && w_color && !m_updatingColors) {
                m_updatingColors = true;
                w_si->setColorFilter(nullptr);
                w_color->setCurrentColorAndItem(nullptr, nullptr);
                m_updatingColors = false;
            }
            m_colorItem = SavedItem();
        }, [this]() {
            if (m_hasColorChoice) {
                m_updatingColors = true;
                const auto *it = m_hasPendingItem ? m_pendingItem.resolve() : w_si->currentItem();
                w_color->setCurrentColorAndItem(m_color.resolve(), it);
                m_colorItem = SavedItem(it);
                if (w_color->colorLock())
                    w_si->setColorFilter(m_color.resolve());
                m_updatingColors = false;
                updateColorLabel();
                refreshVariantPictures();
            }
        });
    } else {
        vboxLayout->addWidget(w_si, 1);
    }
    vboxLayout->addWidget(w_buttons, 0);

    auto ba = Config::inst()->value(u"MainWindow/ModifyItemDialog/SelectItem"_qs)
            .toByteArray();
    if (!w_si->restoreState(ba)) {
        w_si->restoreState(SelectItem::defaultState());
        w_si->setCurrentItemType(BrickLink::core()->itemType('P'));
    }

    connect(w_si, &SelectItem::itemSelected,
            this, &SelectItemDialog::checkItem);

    w_buttons->button(QDialogButtonBox::Ok)->setEnabled(false);

    if (popupMode)
        w_si->updateScanButtonsForMode();

    setFocusProxy(w_si);

    m_geometryConfigKey = popupMode ? u"MainWindow/ModifyItemPopup/Geometry"_qs
                                    : u"MainWindow/ModifyItemDialog/Geometry"_qs;

    if (!popupMode)
        restoreGeometry(Config::inst()->value(m_geometryConfigKey).toByteArray());
}

SelectItemDialog::~SelectItemDialog()
{
    if (!m_popupMode)
        Config::inst()->setValue(m_geometryConfigKey, saveGeometry());
    Config::inst()->setValue(u"MainWindow/ModifyItemDialog/SelectItem"_qs, w_si->saveState());
}

void SelectItemDialog::setItemType(const BrickLink::ItemType *itt)
{
    w_si->setCurrentItemType(itt);
}

void SelectItemDialog::setItem(const BrickLink::Item *item)
{
    if (m_popupMode) {
        const auto *type = w_si->currentItemType();
        const char typeId = item ? item->itemTypeId() : (type ? type->id() : 'P');
        setWindowTitle(typeId == 'P' ? tr("Change Part") : tr("Change Item"));
    }
    w_si->selectItemInCategory(item);
    m_pendingItem = item ? SavedItem(item) : SavedItem();
    m_hasPendingItem = item != nullptr;
    checkItem(w_si->currentItem(), false);
}

const BrickLink::Item *SelectItemDialog::item() const
{
    return w_si->currentItem();
}

void SelectItemDialog::checkItem(const BrickLink::Item *item, bool ok)
{
    refreshLotContext(item);
    bool b = item && (w_si->hasExcludeWithoutInventoryFilter() ? item->hasInventory() : true);

    QPushButton *p = w_buttons->button(QDialogButtonBox::Ok);
    p->setEnabled(b);

    if (b && ok)
        p->animateClick();
}

void SelectItemDialog::setPopupPosition(const QRect &pos)
{
    m_popupPos = pos; // we need to delay the positioning, because X11 doesn't know the frame size yet
    m_userMoved = false;
}

void SelectItemDialog::moveEvent(QMoveEvent *e)
{
    QDialog::moveEvent(e);
}

void SelectItemDialog::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
}

void SelectItemDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);

    updateScanButtons();
    if (m_popupMode) {
        activateWindow();
        w_si->setFocus();

        const QSize wanted = sizeHint();
        const QRect anchor = m_popupPos;
        m_userMoved = false;
        QMetaObject::invokeMethod(this, [this, wanted, anchor]() {
            if (!isVisible() || m_userMoved)
                return;
            QScreen *scr = windowHandle() ? windowHandle()->screen() : screen();
            if (!scr)
                scr = QGuiApplication::primaryScreen();
            if (!scr)
                return;
            const QRect avail = scr->availableGeometry();
            const int frameH = std::max(0, frameGeometry().height() - geometry().height());
            QSize size = wanted.boundedTo(QSize(avail.width() - 16, avail.height() - 16 - frameH));
            size = size.expandedTo(minimumSizeHint());
            resize(size);

            QPoint pos;
            if (anchor.isValid()) {
                pos = QPoint(anchor.x() + (anchor.width() - size.width()) / 2, anchor.y() + anchor.height());
                if (pos.y() + size.height() + frameH > avail.y() + avail.height())
                    pos.setY(anchor.y() - size.height() - frameH);
            } else if (parentWidget()) {
                pos = parentWidget()->window()->frameGeometry().center() - QPoint(size.width() / 2, size.height() / 2);
            } else {
                pos = avail.center() - QPoint(size.width() / 2, size.height() / 2);
            }
            pos.setX(std::clamp(pos.x(), avail.left(), std::max(avail.left(), avail.right() - size.width() + 1)));
            pos.setY(std::clamp(pos.y(), avail.top(),
                                std::max(avail.top(), avail.bottom() - size.height() - frameH + 1)));
            move(pos);
        });
        qApp->installEventFilter(this);
    }
    // The lists only know their real size once the dialog is laid out.
    QMetaObject::invokeMethod(this, [this]() {
        if (!isVisible())
            return;
        if (m_hasPendingItem) {
            const BrickLink::Item *pending = m_pendingItem.resolve();
            if (pending && w_si->currentItem() != pending)
                w_si->selectItemInCategory(pending);
            m_hasPendingItem = false;
        }
        w_si->scrollToSelectedItem();
        fitColorPane();
        updateScanButtons();
    }, Qt::QueuedConnection);
    // The popup is resized in another queued call; align the list after that layout pass.
    if (m_popupMode) {
        QTimer::singleShot(0, this, [this]() {
            layout()->activate();
            w_si->scrollToSelectedItem();
        });
    }
}

bool SelectItemDialog::eventFilter(QObject *watched, QEvent *e)
{
    if (m_popupMode && isVisible() && watched == windowHandle()
            && (e->type() == QEvent::NonClientAreaMouseButtonPress
                || e->type() == QEvent::MouseButtonPress)) {
        m_userMoved = true;
    }
    if (isVisible() && (e->type() == QEvent::KeyPress || e->type() == QEvent::ShortcutOverride)) {
        auto *key = static_cast<QKeyEvent *>(e);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier && !QApplication::activePopupWidget()) {
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && w->window() == this) {
                e->accept();
                if (e->type() == QEvent::KeyPress)
                    reject();
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, e);
}

void SelectItemDialog::hideEvent(QHideEvent *e)
{
    if (m_popupMode)
        qApp->removeEventFilter(this);
    QDialog::hideEvent(e);
}

QSize SelectItemDialog::sizeHint() const
{
    QSize s = QDialog::sizeHint();
    if (m_popupMode) {
        if (m_hasColorChoice)
            return QSize(std::clamp(s.width(), 900, 1220), std::clamp(s.height(), 480, 720));
        return QSize(std::clamp(s.width(), 640, 1000), std::clamp(s.height(), 420, 680));
    }
    return { s.rwidth() * 3 / 2, s.height() * 3 / 2 };
}

bool SelectItemDialog::colorChanged() const
{
    return m_hasColorChoice && m_color.resolve() != m_originalColor.resolve();
}

const BrickLink::Color *SelectItemDialog::color() const
{
    return m_hasColorChoice ? m_color.resolve() : nullptr;
}

void SelectItemDialog::setLotContext(const BrickLink::Color *color, const QVector<const BrickLink::Item *> &variants)
{
    if (!m_popupMode || !w_color)
        return;
    m_hasColorChoice = true;
    m_color = SavedColor(color);
    m_originalColor = SavedColor(color);
    m_colorItem = SavedItem();
    w_colorPane->show();

    while (QLayoutItem *entry = w_variantLayout->takeAt(0)) {
        if (QWidget *w = entry->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete entry;
    }
    m_variants.clear();
    if (variants.size() > 1) {
        const auto *current = w_si->currentItem();
        QVector<const BrickLink::Item *> ordered = variants;
        // Keep the lot's own item first so it is visible even when there are many variants.
        if (current && ordered.removeAll(current) > 0)
            ordered.prepend(current);
        for (const auto *variant : std::as_const(ordered)) {
            if (variant)
                m_variants.append(SavedItem(variant));
        }
    }
    for (int i = 0; i < m_variants.size(); ++i) {
        const auto *variant = m_variants.at(i).resolve();
        if (!variant)
            continue;
        auto *button = new QToolButton(w_variantHost);
        button->setObjectName(u"ChangePartVariant"_qs);
        button->setProperty("partId", QString::fromLatin1(variant->id()));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setCheckable(true);
        button->setText(QString::fromLatin1(variant->id()));
        button->setToolTip(QString::fromLatin1(variant->id()) + u"  "_qs + detachedFromDatabase(variant->name()));
        button->setAccessibleName(button->toolTip());
        button->setIconSize(QSize(40, 40));
        const QFontMetrics fm(button->font());
        const int w = std::max(64, fm.horizontalAdvance(button->text()) + 12);
        button->setFixedSize(w, 46 + fontMetrics().height());
        button->setStyleSheet(u"QToolButton { border: 1px solid palette(mid); border-radius: 4px; padding: 1px; }"
                              "QToolButton:hover { border: 1px solid #EEAC28; }"
                              "QToolButton:checked { border: 2px solid #EEAC28; }"_qs);
        const SavedItem saved(variant);
        connect(button, &QToolButton::clicked, this, [this, saved]() {
            const auto *it = saved.resolve();
            if (!it)
                return;
            m_hasPendingItem = false;
            w_si->selectItemInCategory(it);
            checkItem(w_si->currentItem(), false);
        });
        w_variantLayout->addWidget(button);
    }
    w_variantStrip->setVisible(m_variants.size() > 1);
    w_variantScroll->horizontalScrollBar()->setValue(0);

    m_updatingColors = true;
    if (auto *filter = w_color->findChild<QComboBox *>()) {
        const QSignalBlocker block(filter);
        filter->setCurrentIndex(0); // Known colors for each newly opened lot.
    }
    const auto *it = w_si->currentItem();
    w_color->setCurrentColorAndItem(color, it);
    m_colorItem = SavedItem(it);
    m_originalItem = SavedItem(w_si->currentItem());
    {
        const QByteArray saved = Config::inst()->value(u"MainWindow/AddItemDialog/SelectColor"_qs).toByteArray();
        bool locked = false;
        QDataStream ds(saved);
        QByteArray tag;
        qint32 version = 0;
        ds >> tag >> version;
        if (ds.status() == QDataStream::Ok && tag == QByteArray("SC") && version == 2 && !saved.isEmpty())
            locked = saved.at(saved.size() - 1) != 0;
        const auto *selected = m_color.resolve();
        if (!selected || selected->id() == 0
                || (it && it->itemType() && !it->itemType()->hasColors()))
            locked = false;
        if (locked && w_color->currentColor() != selected) {
            // Keep a saved lock even when this lot's color is not a known color of the part.
            if (auto *filter = w_color->findChild<QComboBox *>()) {
                const QSignalBlocker block(filter);
                filter->setCurrentIndex(filter->findData(-1));
            }
            w_color->setCurrentColorAndItem(selected, it);
        }
        w_color->setColorLock(locked && w_color->currentColor() != nullptr);
    }
    m_updatingColors = false;
    applySharedColorLock(w_color->colorLock() ? m_color.resolve() : nullptr, false);
    refreshLotContext(w_si->currentItem());
    refreshVariantPictures();
    fitColorPane();
    updateScanButtons();
}

void SelectItemDialog::updateScanButtons()
{
    if (w_si)
        w_si->updateScanButtonsForMode();
}

void SelectItemDialog::scrollListToCurrentItem()
{
    if (w_si)
        w_si->scrollToSelectedItem();
}

void SelectItemDialog::fitColorPane()
{
    if (!m_popupMode || !w_colorPane || !w_color)
        return;
    auto *tree = w_color->findChild<QTreeView *>();
    auto *lock = w_color->findChild<QToolButton *>(u"SelectColorLock"_qs);
    auto *filter = w_color->findChild<QComboBox *>();
    const QFontMetrics fm = fontMetrics();
    const int lockWidth = std::max(28, lock ? lock->sizeHint().width() : 28);
    const int comboWidth = std::max(100, (filter ? fm.horizontalAdvance(filter->currentText()) : 0) + 38);
    int contentWidth = 0;
    if (tree && tree->model()) {
        const int rows = tree->model()->rowCount();
        for (int row = 0; row < std::min(rows, 200); ++row) {
            for (int col = 0; col < tree->model()->columnCount(); ++col) {
                if (tree->isColumnHidden(col))
                    continue;
                if (col == 0)
                    contentWidth = std::max(contentWidth, tree->fontMetrics().horizontalAdvance(
                            tree->model()->index(row, col).data(Qt::DisplayRole).toString()) + 48);
            }
        }
        contentWidth += tree->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 8;
    }
    const int maximum = std::max(240, fm.averageCharWidth() * 30);
    const int minimum = std::max(150, comboWidth + lockWidth);
    w_colorPane->setFixedWidth(std::max(minimum, std::min(maximum, contentWidth)));
    if (lock)
        lock->show();
}

void SelectItemDialog::applySharedColorLock(const BrickLink::Color *color, bool save)
{
    w_si->setColorFilter(color);
    if (!color && !w_si->currentItem()) {
        if (const auto *original = m_originalItem.resolve())
            w_si->selectItemInCategory(original);
    }
    if (w_lockNotice) {
        w_lockNotice->setVisible(color != nullptr);
        if (color) {
            const auto *original = m_originalItem.resolve();
            const QString colorName = detachedFromDatabase(color->name());
            if (original && !original->knownColors().contains(color)) {
                w_lockNoticeText->setText(tr("Showing only items in %1. The current part, %2, is not listed in this color. Unlock to show all items.")
                                          .arg(colorName, QString::fromLatin1(original->id())));
            } else {
                w_lockNoticeText->setText(tr("Showing only items in %1.").arg(colorName));
            }
        }
    }
    if (save) {
        const QString key = u"MainWindow/AddItemDialog/SelectColor"_qs;
        QByteArray saved = Config::inst()->value(key).toByteArray();
        QDataStream ds(saved);
        QByteArray tag;
        qint32 version = 0;
        ds >> tag >> version;
        if (ds.status() == QDataStream::Ok && tag == QByteArray("SC") && version == 2) {
            saved[saved.size() - 1] = char(color ? 1 : 0);
        } else {
            saved = w_color->saveState();
        }
        Config::inst()->setValue(key, saved);
    }
    if (w_si)
        checkItem(w_si->currentItem(), false);
}

void SelectItemDialog::refreshLotContext(const BrickLink::Item *item)
{
    if (!m_hasColorChoice || !w_color || (m_resetGuard && m_resetGuard->isResetting()))
        return;
    if (m_colorItem.resolve() != item) {
        const bool wasLocked = w_color->colorLock();
        m_colorItem = SavedItem(item);
        m_updatingColors = true;
        w_color->setCurrentColorAndItem(m_color.resolve(), item);
        if (wasLocked) {
            const auto *color = m_color.resolve();
            if (color && w_color->currentColor() != color) {
                if (auto *filter = w_color->findChild<QComboBox *>()) {
                    const QSignalBlocker block(filter);
                    filter->setCurrentIndex(filter->findData(-1));
                }
                w_color->setCurrentColorAndItem(color, item);
            }
            w_color->setColorLock(true);
        }
        m_updatingColors = false;
        fitColorPane();
    }
    updateColorLabel();
    const auto buttons = w_variantHost->findChildren<QToolButton *>(u"ChangePartVariant"_qs);
    for (auto *b : buttons) {
        int index = w_variantLayout->indexOf(b);
        const auto *variant = index >= 0 && index < m_variants.size() ? m_variants.at(index).resolve() : nullptr;
        b->setChecked(item && variant == item);
        if (item && variant == item && isVisible())
            w_variantScroll->ensureWidgetVisible(b, 4, 0);
    }
}

void SelectItemDialog::updateColorLabel()
{
    if (!w_colorLabel || !m_hasColorChoice)
        return;
    const auto *color = m_color.resolve();
    const auto *item = m_colorItem.resolve();
    bool invalid = false;
    if (item) {
        if (item->itemType() && !item->itemType()->hasColors())
            invalid = color && color->id() != 0;
        else if (color) {
            const auto known = item->knownColors();
            invalid = !known.isEmpty() && !known.contains(color);
        }
    }
    if (!color) {
        w_colorLabel->setText(tr("No color selected"));
    } else if (invalid) {
        w_colorLabel->setText(tr("Warning: %1 is not a known color for this item. It will be kept.")
                              .arg(detachedFromDatabase(color->name())));
    } else {
        w_colorLabel->setText(tr("Selected: %1").arg(detachedFromDatabase(color->name())));
    }
    w_colorLabel->setProperty("invalidColor", invalid);
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    w_colorLabel->setStyleSheet(invalid
        ? (dark ? u"QLabel { color: #ffb74d; font-weight: bold; }"_qs
                : u"QLabel { color: #9a4b00; font-weight: bold; }"_qs)
        : QString());
}

void SelectItemDialog::refreshVariantPictures()
{
    if (!w_variantHost || (m_resetGuard && m_resetGuard->isResetting()))
        return;
    const auto *color = m_color.resolve();
    for (int i = 0; i < w_variantLayout->count() && i < m_variants.size(); ++i) {
        auto *button = qobject_cast<QToolButton *>(w_variantLayout->itemAt(i)->widget());
        const auto *item = m_variants.at(i).resolve();
        if (!button || !item)
            continue;
        const BrickLink::Color *picColor = color;
        if (item->itemType() && item->itemType()->hasColors()) {
            const auto known = item->knownColors();
            if (!known.isEmpty() && !known.contains(picColor))
                picColor = known.constFirst();
        }
        auto pic = BrickLink::core()->pictureCache()->picture(item, picColor, true);
        if (pic && pic->isValid() && !pic->image().isNull())
            button->setIcon(QIcon(QPixmap::fromImage(pic->image())));
    }
}

#include "moc_selectitemdialog.cpp"
