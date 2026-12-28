// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QButtonGroup>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QPalette>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "bricklink/core.h"
#include "bricklink/model.h"
#include "bricklink/picture.h"
#include "desktop/cockpitbottomshelf.h"
#include "desktop/flowlayout.h"
#include "desktop/view.h"
#include "common/config.h"

namespace {

class ShelfDrawerChip : public QToolButton
{
public:
    ShelfDrawerChip(const QString &drawer, QWidget *parent)
        : QToolButton(parent)
        , m_drawer(drawer)
    {
        setAcceptDrops(true);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }

    std::function<void(const BrickLink::Item *, const BrickLink::Color *, const QString &)> onDrop;

protected:
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (CockpitItemDrag::hasPayload(e->mimeData())) {
            e->acceptProposedAction();
            setProperty("dropHover", true);
            style()->unpolish(this);
            style()->polish(this);
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        setProperty("dropHover", false);
        style()->unpolish(this);
        style()->polish(this);
    }
    void dropEvent(QDropEvent *e) override
    {
        setProperty("dropHover", false);
        style()->unpolish(this);
        style()->polish(this);
        const auto payload = CockpitItemDrag::decode(e->mimeData());
        if (payload.isValid() && onDrop) {
            onDrop(payload.item, payload.color, m_drawer);
            e->acceptProposedAction();
        }
    }

private:
    QString m_drawer;
};

QIcon swatchIcon(const QColor &c, int sz = 14)
{
    QPixmap pm(sz, sz);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(c);
    p.setPen(QPen(QColor(0, 0, 0, 90), 1.0));
    p.drawRoundedRect(QRectF(0.5, 0.5, sz - 1.0, sz - 1.0), 3.0, 3.0);
    return QIcon(pm);
}

} // namespace

CockpitBottomShelfWidget::CockpitBottomShelfWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitBottomShelfWidget"_qs);
    setFrameShape(QFrame::NoFrame);
    setMinimumHeight(140);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 4, 6, 4);
    root->setSpacing(4);

    // Slim 1-row mode switcher along top edge (all QSizePolicy::Fixed pills)
    auto *bar = new QHBoxLayout();
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(4);

    m_tabGroup = new QButtonGroup(this);
    m_tabGroup->setExclusive(true);

    auto makeTab = [this](const QString &label, Mode m, const QString &objName, const QString &tip) {
        auto *b = new QToolButton(this);
        b->setObjectName(objName);
        b->setProperty("shelfTab", true);
        b->setCheckable(true);
        b->setText(label);
        b->setToolTip(tip);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        m_tabGroup->addButton(b, int(m));
        return b;
    };

    m_tabSetFig       = makeTab(tr("Set/Fig"),       ModeSetFig,       u"BottomShelfTab_SetFig"_qs,
                                tr("Visual inventory of every piece inside the selected Set or Minifig"));
    m_tabFigRebuilder = makeTab(tr("Fig Rebuilder"), ModeFigRebuilder, u"BottomShelfTab_FigRebuilder"_qs,
                                tr("Every Minifig using this part, with sibling pieces and + Add Fig"));
    m_tabVariants     = makeTab(tr("Variants"),      ModeVariants,     u"BottomShelfTab_Variants"_qs,
                                tr("Mold and print alternates for the selected part — 1-click swap"));
    m_tabRecentScans  = makeTab(tr("Recent Scans"),  ModeRecentScans,  u"BottomShelfTab_RecentScans"_qs,
                                tr("Filmstrip of the last 15 camera snaps with quick Select/Undo/Delete"));
    m_tabDrawers      = makeTab(tr("Drawers"),       ModeDrawers,      u"BottomShelfTab_Drawers"_qs,
                                tr("Active drawer ribbon — click to switch drawer or drop parts onto a bin"));
    m_tabColors       = makeTab(tr("Colors"),        ModeColors,       u"BottomShelfTab_Colors"_qs,
                                tr("Horizontal known-color swatches for the selected row"));

    m_tabSetFig->setChecked(true);
    bar->addWidget(m_tabColors);
    bar->addWidget(m_tabDrawers);
    bar->addWidget(m_tabFigRebuilder);
    bar->addWidget(m_tabRecentScans);
    bar->addWidget(m_tabSetFig);
    bar->addWidget(m_tabVariants);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(u"BottomShelfStatusLabel"_qs);
    bar->addSpacing(8);
    bar->addWidget(m_statusLabel, 1);
    root->addLayout(bar, 0);

    connect(m_tabGroup, &QButtonGroup::idClicked, this, [this](int id) {
        setMode(static_cast<Mode>(id));
    });

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(u"BottomShelfStack"_qs);
    root->addWidget(m_stack, 1);

    // 0: Set/Fig Explorer (horizontal CatalogSidebarWidget)
    m_setSubStack = new QStackedWidget(this);
    m_setEmptyLabel = new QLabel(tr("Select a Set or Minifig to explore every piece inside it in exact colors, filter Rare/Extras, or Part Out in 1 click."), this);
    m_setEmptyLabel->setAlignment(Qt::AlignCenter);
    m_setEmptyLabel->setWordWrap(true);
    m_setEmptyLabel->setStyleSheet(u"color: #8b949e; font-size: 12px; padding: 12px;"_qs);

    m_setCatalog = new CatalogSidebarWidget(this);
    m_setCatalog->setObjectName(u"BottomShelfSetCatalog"_qs);
    m_setCatalog->updateScrollModeForSize();
    connect(m_setCatalog, &CatalogSidebarWidget::itemQuickAddWithQtyRequested,
            this, &CockpitBottomShelfWidget::itemQuickAddRequested);
    connect(m_setCatalog, &CatalogSidebarWidget::addInventoryEntriesRequested,
            this, &CockpitBottomShelfWidget::addInventoryEntriesRequested);

    m_setPickPage = new QWidget(this);
    m_setPickPage->setObjectName(u"BottomShelfSetPickPage"_qs);
    auto *pickOuter = new QVBoxLayout(m_setPickPage);
    pickOuter->setContentsMargins(4, 4, 4, 4);
    pickOuter->setSpacing(4);
    m_setEmptyLabel->setParent(m_setPickPage);
    pickOuter->addWidget(m_setEmptyLabel);
    auto *pickScroll = new QScrollArea(m_setPickPage);
    pickScroll->setObjectName(u"BottomShelfSetPickStrip"_qs);
    pickScroll->setWidgetResizable(true);
    pickScroll->setFrameShape(QFrame::NoFrame);
    pickScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    pickScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *pickHost = new QWidget(pickScroll);
    m_setPickLayout = new QHBoxLayout(pickHost);
    m_setPickLayout->setContentsMargins(2, 2, 2, 2);
    m_setPickLayout->setSpacing(10);
    m_setPickLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    pickScroll->setWidget(pickHost);
    pickOuter->addWidget(pickScroll, 1);

    m_setSubStack->addWidget(m_setPickPage);
    m_setSubStack->addWidget(m_setCatalog);
    m_stack->addWidget(m_setSubStack);

    // 1: Fig Rebuilder
    m_stack->addWidget(makeHorizontalStrip(u"BottomShelfFigRebuilderStrip"_qs, &m_figContainer, &m_figLayout));
    // 2: Variants
    m_stack->addWidget(makeHorizontalStrip(u"BottomShelfVariantsStrip"_qs, &m_varContainer, &m_varLayout));
    // 3: Recent Scans
    m_stack->addWidget(makeHorizontalStrip(u"BottomShelfRecentScansStrip"_qs, &m_scansContainer, &m_scansLayout));
    // 4: Drawers
    m_stack->addWidget(makeHorizontalStrip(u"BottomShelfDrawersStrip"_qs, &m_drawersContainer, &m_drawersLayout));
    // 5: Colors — multi-row wrapping grid filling the bottom shelf
    {
        auto *scroll = new QScrollArea(this);
        scroll->setObjectName(u"BottomShelfColorsStrip"_qs);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setStyleSheet(u"QScrollArea { background: transparent; }"_qs);
        m_colorsContainer = new QWidget(scroll);
        m_colorsContainer->setStyleSheet(u"background: transparent;"_qs);
        m_colorsLayout = new FlowLayout(m_colorsContainer, FlowLayout::HorizontalFirst, 4, 6, 6);
        scroll->setWidget(m_colorsContainer);
        m_stack->addWidget(scroll);
    }

    // Has to be created after m_setCatalog: its own guard needs to run before this one
    m_resetGuard = new DatabaseResetGuard(this, [this]() { dropDatabasePointers(); },
                                          [this]() { restoreDatabasePointers(); });

    applyTheme();
    refreshAll();
}

bool CockpitBottomShelfWidget::isDatabaseResetting() const
{
    return m_resetGuard && m_resetGuard->isResetting();
}

void CockpitBottomShelfWidget::dropDatabasePointers()
{
    m_savedContextItem = SavedItem(m_contextItem);
    m_savedContextColor = SavedColor(m_contextColor);
    m_savedScans.clear();
    for (const auto &e : std::as_const(m_recentScans)) {
        SavedScan saved { SavedItem(e.item), SavedColor(e.color), e };
        saved.entry.item = nullptr;
        saved.entry.color = nullptr;
        saved.entry.lot = nullptr; // documents are closed for an update
        m_savedScans.append(saved);
    }

    m_contextItem = nullptr;
    m_contextColor = nullptr;
    m_activeLot = nullptr;
    m_recentScans.clear();
    emit contextChanged();
    emit recentScansChanged();

    for (QLayout *lay : std::initializer_list<QLayout *>{ m_figLayout, m_varLayout, m_scansLayout, m_drawersLayout, m_colorsLayout })
        clearLayout(lay);
    m_figCardCount = m_variantCardCount = m_drawerChipCount = m_colorChipCount = 0;
    m_setSubStack->setCurrentIndex(0);
    m_statusLabel->clear();
}

void CockpitBottomShelfWidget::restoreDatabasePointers()
{
    m_contextItem = std::exchange(m_savedContextItem, { }).resolve();
    m_contextColor = m_contextItem ? m_savedContextColor.resolve() : nullptr;
    m_savedContextColor = { };

    m_recentScans.clear();
    for (auto &saved : m_savedScans) {
        saved.entry.item = saved.item.resolve();
        saved.entry.color = saved.color.resolve();
        if (saved.entry.item)
            m_recentScans.append(saved.entry);
    }
    m_savedScans.clear();
    if (!m_recentScans.isEmpty())
        m_tabRecentScans->setText(tr("Recent Scans (%1)").arg(m_recentScans.size()));

    m_setSubStack->setCurrentIndex(m_setCatalog->isSetExplorerActive() ? 1 : 0);
    refreshAll();
    emit recentScansChanged();
    emit contextChanged();
}

QScrollArea *CockpitBottomShelfWidget::makeHorizontalStrip(const QString &objName,
                                                           QWidget **outContainer,
                                                           QHBoxLayout **outLayout)
{
    auto *sc = new QScrollArea(this);
    sc->setObjectName(objName);
    sc->setFrameShape(QFrame::NoFrame);
    sc->setWidgetResizable(true);
    sc->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    sc->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *cont = new QWidget(sc);
    cont->setStyleSheet(u"background: transparent;"_qs);
    auto *lay = new QHBoxLayout(cont);
    lay->setContentsMargins(2, 2, 2, 2);
    lay->setSpacing(6);
    sc->setWidget(cont);
    *outContainer = cont;
    *outLayout = lay;
    return sc;
}

void CockpitBottomShelfWidget::clearLayout(QLayout *lay)
{
    if (!lay)
        return;
    while (QLayoutItem *li = lay->takeAt(0)) {
        if (QWidget *w = li->widget())
            w->deleteLater();
        delete li;
    }
}

QPixmap CockpitBottomShelfWidget::itemThumb(const BrickLink::Item *item,
                                            const BrickLink::Color *color,
                                            int px) const
{
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return { };
    const BrickLink::Color *c = color ? color : item->defaultColor();
    if (auto pic = BrickLink::core()->pictureCache()->picture(item, c, true);
        pic && pic->isValid() && !pic->image().isNull()) {
        return QPixmap::fromImage(pic->image().scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    return { };
}

void CockpitBottomShelfWidget::attachView(View *view)
{
    if (m_view == view)
        return;
    m_view = view;
    m_activeLot = nullptr;
    if (!view) {
        m_contextItem = nullptr;
        m_contextColor = nullptr;
    }
    refreshAll();
    emit contextChanged();
}

void CockpitBottomShelfWidget::setActiveLot(BrickLink::Lot *lot)
{
    if (isDatabaseResetting())
        return;
    m_activeLot = lot;
    if (lot && lot->item()) {
        setContextItem(lot->item(), lot->color());
        m_contextFromLot = true;
    } else {
        // Without this, clicking on a variant would quick-add it, if no lot is selected
        if (std::exchange(m_contextFromLot, false)) {
            m_contextItem = nullptr;
            m_contextColor = nullptr;
        }
        refreshAll();
        emit contextChanged();
    }
}

void CockpitBottomShelfWidget::setContextItem(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (isDatabaseResetting())
        return;
    m_contextFromLot = false;
    m_contextItem = item;
    m_contextColor = color ? color : (item ? item->defaultColor() : nullptr);

    if (m_setCatalog && m_setSubStack) {
        if (item && !item->consistsOf().empty()) {
            m_setCatalog->openSetExplorer(item);
            m_setSubStack->setCurrentIndex(1);
        } else {
            m_setSubStack->setCurrentIndex(0);
        }
    }
    refreshAll();
    emit contextChanged();
}


void CockpitBottomShelfWidget::recordManualRecent(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (!item || isDatabaseResetting())
        return;
    RecentScanEntry stored;
    stored.item = item;
    stored.color = color;
    stored.fromCamera = false;
    for (int i = m_recentScans.size() - 1; i >= 0; --i) {
        if (m_recentScans.at(i).item == stored.item && m_recentScans.at(i).color == stored.color)
            m_recentScans.removeAt(i);
    }
    m_recentScans.prepend(stored);
    while (m_recentScans.size() > 20)
        m_recentScans.removeLast();
    if (m_tabRecentScans)
        m_tabRecentScans->setText(tr("Recent Scans (%1)").arg(m_recentScans.size()));
    rebuildRecentScans();
    emit recentScansChanged();
}

void CockpitBottomShelfWidget::loadManualRecentHistory()
{
    if (!BrickLink::core())
        return;
    const QStringList hist = Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs).toStringList();
    for (int i = hist.size() - 1; i >= 0; --i) {
        const QStringList parts = hist.at(i).split(u':');
        if (parts.size() != 3 || parts.at(0).isEmpty())
            continue;
        const auto *item = BrickLink::core()->item(parts.at(0).at(0).toLatin1(), parts.at(1).toLatin1());
        if (!item)
            continue;
        const auto *color = BrickLink::core()->color(parts.at(2).toUInt());
        recordManualRecent(item, color);
    }
}

void CockpitBottomShelfWidget::recordRecentScan(const RecentScanEntry &entry)
{
    if (!entry.item || isDatabaseResetting())
        return;
    RecentScanEntry stored = entry;
    stored.fromCamera = true;
    for (int i = m_recentScans.size() - 1; i >= 0; --i) {
        if (m_recentScans.at(i).item == stored.item && m_recentScans.at(i).color == stored.color)
            m_recentScans.removeAt(i);
    }
    m_recentScans.prepend(stored);
    while (m_recentScans.size() > 20)
        m_recentScans.removeLast();
    if (m_tabRecentScans)
        m_tabRecentScans->setText(tr("Recent Scans (%1)").arg(m_recentScans.size()));
    rebuildRecentScans();
    emit recentScansChanged();
}

void CockpitBottomShelfWidget::setMode(Mode mode)
{
    m_mode = mode;
    if (m_tabGroup) {
        if (auto *b = m_tabGroup->button(int(mode)))
            b->setChecked(true);
    }
    if (m_stack)
        m_stack->setCurrentIndex(int(mode));
    refreshAll();
}

void CockpitBottomShelfWidget::refreshAll()
{
    if (isDatabaseResetting())
        return;
    if (m_activeLot && !(m_view && m_view->model() && m_view->model()->index(m_activeLot).isValid()))
        m_activeLot = nullptr;
    rebuildFigRebuilder();
    rebuildVariants();
    rebuildRecentScans();
    rebuildDrawers();
    rebuildColors();
    rebuildSetPicks();

    if (m_statusLabel) {
        if (m_contextItem) {
            m_statusLabel->setText(tr("%1 — %2")
                                       .arg(QString::fromLatin1(m_contextItem->id()), m_contextItem->name()));
        } else {
            m_statusLabel->clear();
        }
    }
}


void CockpitBottomShelfWidget::rebuildSetPicks()
{
    if (!m_setPickLayout)
        return;
    clearLayout(m_setPickLayout);
    if (isDatabaseResetting())
        return;

    QVector<const BrickLink::Item *> parents;
    if (m_contextItem && m_contextItem->consistsOf().empty()) {
        const auto app = m_contextItem->appearsIn(m_contextColor);
        auto collectFrom = [&](const BrickLink::AppearsIn &ai) {
            for (auto it = ai.cbegin(); it != ai.cend(); ++it) {
                for (const auto &pair : it.value()) {
                    const BrickLink::Item *parentItem = pair.second;
                    if (!parentItem || parents.contains(parentItem))
                        continue;
                    const char t = parentItem->itemTypeId();
                    if (t == 'S' || t == 'M')
                        parents.append(parentItem);
                }
            }
        };
        collectFrom(app);
        if (parents.isEmpty() && m_contextColor)
            collectFrom(m_contextItem->appearsIn(nullptr));
    }

    if (m_setEmptyLabel) {
        if (!m_contextItem) {
            m_setEmptyLabel->setText(tr("Select a Set or Minifig to explore every piece inside it in exact colors, filter Rare/Extras, or Part Out in 1 click."));
            m_setEmptyLabel->setVisible(true);
        } else if (m_contextItem->consistsOf().empty() && parents.isEmpty()) {
            m_setEmptyLabel->setText(tr("This part is not listed inside a set or minifig."));
            m_setEmptyLabel->setVisible(true);
        } else if (m_contextItem->consistsOf().empty()) {
            m_setEmptyLabel->setText(tr("Sets and minifigs that include this part. Click one to see every piece inside it."));
            m_setEmptyLabel->setVisible(true);
        } else {
            m_setEmptyLabel->setVisible(false);
        }
    }

    const int limit = std::min<int>(int(parents.size()), 30);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Item *parentItem = parents.at(i);
        auto *btn = new QToolButton(m_setPickLayout->parentWidget());
        btn->setObjectName(u"BottomShelfSetPick_%1"_qs.arg(QString::fromLatin1(parentItem->id())));
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIcon(QIcon(itemThumb(parentItem, parentItem->defaultColor(), 72)));
        btn->setIconSize(QSize(72, 72));
        btn->setText(QString::fromLatin1(parentItem->id()));
        btn->setFixedSize(108, 112);
        btn->setStyleSheet(u"QToolButton { background: #1c2128; color: #e6edf3; border: 1px solid #30363d; border-radius: 8px; padding: 6px; font-size: 12px; font-weight: 700; }"
                           "QToolButton:hover { border-color: #EEAC28; color: #ffffff; }"_qs);
        btn->setToolTip(detachedFromDatabase(parentItem->name()));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(btn, &QToolButton::clicked, this, [this, saved = SavedItem(parentItem)]() {
            const auto *item = saved.resolve();
            if (item && m_setCatalog && m_setSubStack) {
                m_setCatalog->openSetExplorer(item);
                m_setSubStack->setCurrentIndex(1);
                setMode(ModeSetFig);
            }
        });
        m_setPickLayout->addWidget(btn, 0);
    }
    m_setPickLayout->addStretch(1);
}

void CockpitBottomShelfWidget::rebuildFigRebuilder()
{
    clearLayout(m_figLayout);
    m_figCardCount = 0;
    if (!m_figLayout || !m_figContainer)
        return;

    QVector<const BrickLink::Item *> figs;
    if (m_contextItem) {
        const auto app = m_contextItem->appearsIn(m_contextColor);
        auto collectFrom = [&](const BrickLink::AppearsIn &ai) {
            for (auto it = ai.cbegin(); it != ai.cend(); ++it) {
                for (const auto &pair : it.value()) {
                    const BrickLink::Item *parentItem = pair.second;
                    if (parentItem && parentItem->itemTypeId() == 'M' && !figs.contains(parentItem))
                        figs.append(parentItem);
                }
            }
        };
        collectFrom(app);
        if (figs.isEmpty() && m_contextColor)
            collectFrom(m_contextItem->appearsIn(nullptr));
    }

    if (figs.isEmpty()) {
        auto *lbl = new QLabel(tr("Select any minifig part (head, torso, legs, hair, gear) to see every Minifig it belongs to with sibling pieces."), m_figContainer);
        lbl->setStyleSheet(u"color: #8b949e; font-size: 12px; padding: 8px;"_qs);
        m_figLayout->addWidget(lbl);
        m_figLayout->addStretch(1);
        return;
    }

    const int limit = std::min<int>(int(figs.size()), 24);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Item *fig = figs.at(i);
        auto *card = new QFrame(m_figContainer);
        card->setObjectName(u"BottomShelfFigCard_%1"_qs.arg(QString::fromLatin1(fig->id())));
        card->setFixedWidth(248);
        card->setStyleSheet(
            u"QFrame { background: #1c2128; border: 1px solid #30363d; border-radius: 8px; }"
            "QFrame:hover { border-color: #EEAC28; }"_qs);
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(6, 5, 6, 5);
        cv->setSpacing(4);

        auto *top = new QHBoxLayout();
        top->setSpacing(6);
        auto *pic = new QLabel(card);
        pic->setFixedSize(88, 88);
        pic->setAlignment(Qt::AlignCenter);
        pic->setPixmap(itemThumb(fig, fig->defaultColor(), 84));
        top->addWidget(pic, 0);

        auto *info = new QVBoxLayout();
        info->setSpacing(1);
        auto *idLbl = new QLabel(QString::fromLatin1(fig->id()), card);
        idLbl->setStyleSheet(u"font-weight: 700; font-size: 13px; color: #e6edf3; border: none;"_qs);
        auto *nmLbl = new QLabel(detachedFromDatabase(fig->name()), card);
        nmLbl->setStyleSheet(u"font-size: 12px; color: #c9d1d9; border: none;"_qs);
        nmLbl->setWordWrap(false);
        info->addWidget(idLbl);
        info->addWidget(nmLbl);
        top->addLayout(info, 1);
        cv->addLayout(top);

        // Compact sibling mini-thumbnails
        auto *sibRow = new QHBoxLayout();
        sibRow->setSpacing(3);
        int sibCount = 0;
        for (const auto &co : fig->consistsOf()) {
            const BrickLink::Item *sub = co.item();
            if (!sub || sibCount >= 6)
                continue;
            auto *st = new QLabel(card);
            st->setFixedSize(36, 36);
            st->setAlignment(Qt::AlignCenter);
            st->setPixmap(itemThumb(sub, co.color() ? co.color() : sub->defaultColor(), 34));
            st->setToolTip(QStringLiteral("%1 — %2").arg(QString::fromLatin1(sub->id()), sub->name()));
            const bool isCurrent = (sub == m_contextItem);
            st->setStyleSheet(isCurrent
                ? u"background: #2b2416; border: 1.5px solid #EEAC28; border-radius: 4px;"_qs
                : u"background: #161b22; border: 1px solid #30363d; border-radius: 4px;"_qs);
            sibRow->addWidget(st, 0);
            ++sibCount;
        }
        sibRow->addStretch(1);
        cv->addLayout(sibRow);

        auto *btnRow = new QHBoxLayout();
        btnRow->setSpacing(4);
        auto *addBtn = new QToolButton(card);
        addBtn->setObjectName(u"BottomShelfAddFigBtn_%1"_qs.arg(QString::fromLatin1(fig->id())));
        addBtn->setText(tr("+ Add Fig"));
        addBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setStyleSheet(
            u"QToolButton { background: #EEAC28; color: #111827; border: none; border-radius: 5px; padding: 3px 8px; font-weight: 700; font-size: 10px; }"
            "QToolButton:hover { background: #f5bf49; }"_qs);
        connect(addBtn, &QToolButton::clicked, this, [this, saved = SavedItem(fig)]() {
            if (const auto *item = saved.resolve())
                emit itemQuickAddRequested(item, item->defaultColor(), 1);
        });

        auto *expBtn = new QToolButton(card);
        expBtn->setText(tr("Parts"));
        expBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        expBtn->setCursor(Qt::PointingHandCursor);
        expBtn->setStyleSheet(
            u"QToolButton { background: #21262d; color: #e6edf3; border: 1px solid #30363d; border-radius: 5px; padding: 3px 7px; font-size: 10px; }"
            "QToolButton:hover { border-color: #1a7f8a; }"_qs);
        connect(expBtn, &QToolButton::clicked, this, [this, saved = SavedItem(fig)]() {
            const auto *item = saved.resolve();
            if (item && m_setCatalog && m_setSubStack) {
                m_setCatalog->openSetExplorer(item);
                m_setSubStack->setCurrentIndex(1);
                setMode(ModeSetFig);
            }
        });
        btnRow->addWidget(addBtn);
        btnRow->addWidget(expBtn);
        btnRow->addStretch(1);
        cv->addLayout(btnRow);

        m_figLayout->addWidget(card, 0);
        ++m_figCardCount;
    }
    m_figLayout->addStretch(1);
}

void CockpitBottomShelfWidget::rebuildVariants()
{
    clearLayout(m_varLayout);
    m_variantCardCount = 0;
    if (!m_varLayout || !m_varContainer)
        return;

    QVector<const BrickLink::Item *> vars;
    if (m_view && m_activeLot) {
        vars = m_view->alternateItemsForLot(m_activeLot);
    } else if (m_contextItem && BrickLink::core()) {
        const QByteArray baseId = CatalogSidebarWidget::baseNumericPartId(m_contextItem->id());
        if (!baseId.isEmpty()) {
            for (const auto &it : BrickLink::core()->items()) {
                if (it.itemTypeId() == m_contextItem->itemTypeId()
                    && CatalogSidebarWidget::baseNumericPartId(it.id()) == baseId) {
                    vars.append(&it);
                    if (vars.size() >= 30)
                        break;
                }
            }
        }
    }

    if (vars.isEmpty()) {
        auto *lbl = new QLabel(tr("Select any row to fan out its mold and print variants here for 1-click swap."), m_varContainer);
        lbl->setStyleSheet(u"color: #8b949e; font-size: 12px; padding: 8px;"_qs);
        m_varLayout->addWidget(lbl);
        m_varLayout->addStretch(1);
        return;
    }

    const int limit = std::min<int>(int(vars.size()), 32);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Item *v = vars.at(i);
        const bool isCur = (m_activeLot && m_activeLot->item() == v) || (m_contextItem == v);
        auto *btn = new QToolButton(m_varContainer);
        btn->setObjectName(u"BottomShelfVariantCard_%1"_qs.arg(QString::fromLatin1(v->id())));
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIcon(QIcon(itemThumb(v, m_contextColor ? m_contextColor : v->defaultColor(), 56)));
        btn->setIconSize(QSize(56, 56));
        btn->setText(QString::fromLatin1(v->id()));
        btn->setToolTip(QStringLiteral("%1 — %2\n%3")
                            .arg(QString::fromLatin1(v->id()), v->name(),
                                 tr("Click to swap selected row to this variant")));
        btn->setFixedSize(96, 94);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(isCur
            ? u"QToolButton { background: #2b2416; color: #EEAC28; border: 1.5px solid #EEAC28; border-radius: 8px; padding: 4px; font-weight: 700; font-size: 10px; }"_qs
            : u"QToolButton { background: #1c2128; color: #e6edf3; border: 1px solid #30363d; border-radius: 8px; padding: 4px; font-size: 10px; }"
              "QToolButton:hover { border-color: #1a7f8a; }"_qs);
        connect(btn, &QToolButton::clicked, this, [this, saved = SavedItem(v)]() {
            const auto *item = saved.resolve();
            if (!item)
                return;
            if (m_activeLot)
                emit variantSwapRequested(m_activeLot, item);
            else
                emit itemQuickAddRequested(item, m_contextColor ? m_contextColor : item->defaultColor(), 1);
        });
        m_varLayout->addWidget(btn, 0);
        ++m_variantCardCount;
    }
    m_varLayout->addStretch(1);
}

void CockpitBottomShelfWidget::rebuildRecentScans()
{
    clearLayout(m_scansLayout);
    if (!m_scansLayout || !m_scansContainer)
        return;

    auto addFilter = [this](const QString &text, int filter) {
        auto *b = new QToolButton(m_scansContainer);
        b->setText(text);
        b->setCheckable(true);
        b->setChecked(m_recentFilter == filter);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 4px; padding: 2px 7px; font-size: 11px; }"
                         "QToolButton:checked { background: #033D4F; color: #ffffff; border-color: #033D4F; }"_qs);
        connect(b, &QToolButton::clicked, this, [this, filter]() {
            m_recentFilter = filter;
            rebuildRecentScans();
        });
        m_scansLayout->addWidget(b, 0);
    };
    addFilter(tr("All"), 0);
    addFilter(tr("Camera"), 1);
    addFilter(tr("Added"), 2);

    int shown = 0;
    for (int i = 0; i < m_recentScans.size(); ++i) {
        const auto &e = m_recentScans.at(i);
        if (!e.item)
            continue;
        if (m_recentFilter == 1 && !e.fromCamera)
            continue;
        if (m_recentFilter == 2 && e.fromCamera)
            continue;
        ++shown;
        auto *card = new QFrame(m_scansContainer);
        card->setObjectName(u"BottomShelfRecentScanCard_%1"_qs.arg(i));
        card->setFixedWidth(134);
        card->setStyleSheet(
            u"QFrame { background: #1c2128; border: 1px solid #30363d; border-radius: 8px; }"
            "QFrame:hover { border-color: #EEAC28; }"_qs);
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(5, 4, 5, 4);
        cv->setSpacing(3);

        auto *pic = new QLabel(card);
        pic->setFixedHeight(44);
        pic->setAlignment(Qt::AlignCenter);
        if (!e.photo.isNull())
            pic->setPixmap(QPixmap::fromImage(e.photo.scaled(116, 44, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        else
            pic->setPixmap(itemThumb(e.item, e.color, 42));
        cv->addWidget(pic);

        const QString pct = (e.confidence > 0.0) ? u" · %1%"_qs.arg(qRound(e.confidence * 100.0)) : QString();
        const QString src = e.fromCamera ? tr("Camera") : tr("Added");
        auto *idLbl = new QLabel(QString::fromLatin1(e.item->id()) + pct + u"\n"_qs + src, card);
        idLbl->setStyleSheet(u"font-weight: 700; font-size: 10px; color: #e6edf3; border: none;"_qs);
        cv->addWidget(idLbl);

        auto *actRow = new QHBoxLayout();
        actRow->setSpacing(3);
        auto makeMini = [card](const QString &txt, const QString &tip) {
            auto *b = new QToolButton(card);
            b->setText(txt);
            b->setToolTip(tip);
            b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet(
                u"QToolButton { background: #21262d; color: #c9d1d9; border: 1px solid #30363d; border-radius: 4px; padding: 1px 5px; font-size: 9px; } "
                u"QToolButton:hover { border-color: #EEAC28; color: #ffffff; }"_qs);
            return b;
        };
        auto *selBtn = makeMini(tr("Row"), tr("Select this scanned row"));
        connect(selBtn, &QToolButton::clicked, this, [this, lot = e.lot]() {
            if (lot)
                emit selectLotRequested(lot);
        });
        auto *undoBtn = makeMini(tr("Undo"), tr("Undo last action"));
        connect(undoBtn, &QToolButton::clicked, this, &CockpitBottomShelfWidget::undoRequested);
        auto *delBtn = makeMini(tr("Del"), tr("Delete this scanned row"));
        connect(delBtn, &QToolButton::clicked, this, [this, lot = e.lot]() {
            if (lot)
                emit deleteLotRequested(lot);
        });
        actRow->addWidget(selBtn);
        actRow->addWidget(undoBtn);
        actRow->addWidget(delBtn);
        actRow->addStretch(1);
        cv->addLayout(actRow);

        m_scansLayout->addWidget(card, 0);
    }
    if (shown == 0) {
        auto *lbl = new QLabel(tr("No recent items in this view yet."), m_scansContainer);
        lbl->setStyleSheet(u"color: #57606a; font-size: 12px; padding: 8px;"_qs);
        m_scansLayout->addWidget(lbl);
    }
    m_scansLayout->addStretch(1);
}

void CockpitBottomShelfWidget::rebuildDrawers()
{
    clearLayout(m_drawersLayout);
    m_drawerChipCount = 0;
    if (!m_drawersLayout || !m_drawersContainer)
        return;

    struct DrawerStat {
        QString name;
        int lots = 0;
        const BrickLink::Item *sampleItem = nullptr;
        const BrickLink::Color *sampleColor = nullptr;
    };
    QVector<DrawerStat> stats;
    QHash<QString, int> idxMap;
    QString activeDrawer;
    if (m_view) {
        activeDrawer = m_view->activeDrawer();
        if (m_view->model()) {
            for (const auto *l : m_view->model()->lots()) {
                if (!l)
                    continue;
                const QString d = l->remarks().trimmed();
                if (d.isEmpty())
                    continue;
                int idx = idxMap.value(d, -1);
                if (idx < 0) {
                    idx = int(stats.size());
                    idxMap.insert(d, idx);
                    stats.append({ d, 0, l->item(), l->color() });
                }
                stats[idx].lots += 1;
            }
        }
        for (const QString &known : m_view->knownDrawers()) {
            const QString k = known.trimmed();
            if (!k.isEmpty() && !idxMap.contains(k)) {
                idxMap.insert(k, int(stats.size()));
                stats.append({ k, 0, nullptr, nullptr });
            }
        }
        if (!activeDrawer.isEmpty() && !idxMap.contains(activeDrawer))
            stats.prepend({ activeDrawer, 0, nullptr, nullptr });
    }

    if (stats.isEmpty()) {
        auto *lbl = new QLabel(tr("No drawers in this file yet. Set an Active Drawer in the top bar or Quick-Add to populate the drawer ribbon."), m_drawersContainer);
        lbl->setStyleSheet(u"color: #8b949e; font-size: 12px; padding: 8px;"_qs);
        m_drawersLayout->addWidget(lbl);
        m_drawersLayout->addStretch(1);
        return;
    }

    for (const auto &st : std::as_const(stats)) {
        auto *chip = new ShelfDrawerChip(st.name, m_drawersContainer);
        chip->setObjectName(u"BottomShelfDrawerChip_%1"_qs.arg(st.name));
        chip->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        if (st.sampleItem) {
            chip->setIcon(QIcon(itemThumb(st.sampleItem, st.sampleColor, 26)));
            chip->setIconSize(QSize(24, 24));
        }
        chip->setText(tr("%1 (%2)").arg(st.name).arg(st.lots));
        const bool isActive = (st.name == activeDrawer);
        chip->setStyleSheet(isActive
            ? u"QToolButton { background: #2b2416; color: #EEAC28; border: 1.5px solid #EEAC28; border-radius: 7px; padding: 5px 10px; font-weight: 700; font-size: 11px; }"_qs
            : u"QToolButton { background: #1c2128; color: #e6edf3; border: 1px solid #30363d; border-radius: 7px; padding: 5px 10px; font-size: 11px; }"
              "QToolButton:hover, QToolButton[dropHover=\"true\"] { border-color: #EEAC28; background: #252c35; }"_qs);
        connect(chip, &QToolButton::clicked, this, [this, name = st.name]() {
            emit drawerSelected(name);
        });
        chip->onDrop = [this](const BrickLink::Item *it, const BrickLink::Color *col, const QString &drw) {
            emit itemDroppedOnDrawer(it, col, drw);
        };
        m_drawersLayout->addWidget(chip, 0);
        ++m_drawerChipCount;
    }
    m_drawersLayout->addStretch(1);
}

void CockpitBottomShelfWidget::rebuildColors()
{
    clearLayout(m_colorsLayout);
    m_colorChipCount = 0;
    if (!m_colorsLayout || !m_colorsContainer || !BrickLink::core())
        return;

    QVector<const BrickLink::Color *> cols;
    if (m_contextItem) {
        const auto known = m_contextItem->knownColors();
        for (const auto *c : known) {
            if (c && c->id() != 0)
                cols.append(c);
        }
    }
    if (cols.isEmpty()) {
        for (const auto &c : BrickLink::core()->colors()) {
            if (c.id() > 0 && !c.name().isEmpty())
                cols.append(&c);
        }
        std::sort(cols.begin(), cols.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
            return a->popularity() > b->popularity();
        });
    }

    const int limit = std::min<int>(int(cols.size()), 80);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Color *col = cols.at(i);
        auto *btn = new QToolButton(m_colorsContainer);
        btn->setObjectName(u"BottomShelfColorChip_%1"_qs.arg(col->id()));
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setIcon(swatchIcon(col->color(), 14));
        btn->setIconSize(QSize(14, 14));
        btn->setText(detachedFromDatabase(View::colorShortName(col)));
        btn->setToolTip(detachedFromDatabase(col->name()));
        btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        btn->setCursor(Qt::PointingHandCursor);
        const bool isCur = (m_activeLot && m_activeLot->color() == col);
        btn->setStyleSheet(isCur
            ? u"QToolButton { background: #12263a; color: #ffffff; border: 1.5px solid #EEAC28; border-radius: 6px; padding: 4px 8px; font-weight: 700; font-size: 11px; }"
              "QToolButton:hover { background: #12263a; color: #ffffff; }"_qs
            : u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 6px; padding: 4px 8px; font-size: 11px; font-weight: 600; }"
              "QToolButton:hover { background: #eaeef2; color: #1f2328; border-color: #1a7f8a; }"_qs);
        connect(btn, &QToolButton::clicked, this, [this, saved = SavedColor(col)]() {
            const auto *color = saved.resolve();
            if (color && m_activeLot)
                emit colorPickedForLot(m_activeLot, color);
        });
        m_colorsLayout->addWidget(btn);
        ++m_colorChipCount;
    }
}

void CockpitBottomShelfWidget::changeEvent(QEvent *e)
{
    QFrame::changeEvent(e);
    if (!m_applyingTheme && e && (e->type() == QEvent::PaletteChange || e->type() == QEvent::ApplicationPaletteChange))
        applyTheme();
}

void CockpitBottomShelfWidget::applyTheme()
{
    if (m_applyingTheme)
        return;
    m_applyingTheme = true;
    const bool isLight = palette().color(QPalette::Window).lightness() > 128;
    if (isLight) {
        setStyleSheet(
            u"QFrame#CockpitBottomShelfWidget { background: #f6f8fa; color: #1f2328; } "
            u"QToolButton[shelfTab=\"true\"] { background: #ffffff; color: #24292f; border: 1px solid #d0d7de; border-radius: 6px; padding: 3px 9px; font-size: 11px; font-weight: 600; } "
            u"QToolButton[shelfTab=\"true\"]:hover { border-color: #033D4F; color: #033D4F; } "
            u"QToolButton[shelfTab=\"true\"]:checked { background: #033D4F; color: #ffffff; border-color: #033D4F; } "
            u"QLabel#BottomShelfStatusLabel { color: #57606a; font-size: 11px; }"_qs);
    } else {
        setStyleSheet(
            u"QFrame#CockpitBottomShelfWidget { background: #0d1117; color: #e6edf3; } "
            u"QToolButton[shelfTab=\"true\"] { background: #161b22; color: #c9d1d9; border: 1px solid #30363d; border-radius: 6px; padding: 3px 9px; font-size: 11px; font-weight: 600; } "
            u"QToolButton[shelfTab=\"true\"]:hover { border-color: #1a7f8a; color: #ffffff; } "
            u"QToolButton[shelfTab=\"true\"]:checked { background: #2b2416; color: #EEAC28; border-color: #EEAC28; } "
            u"QLabel#BottomShelfStatusLabel { color: #8b949e; font-size: 11px; }"_qs);
    }
    if (m_setCatalog)
        m_setCatalog->applyTheme();
    m_applyingTheme = false;
}

CockpitRecentScansPanel::CockpitRecentScansPanel(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitRecentScansPanel"_qs);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 6, 6, 6);
    outer->setSpacing(6);
    auto *filterHost = new QWidget(this);
    m_filters = new QHBoxLayout(filterHost);
    m_filters->setContentsMargins(0, 0, 0, 0);
    m_filters->setSpacing(4);
    outer->addWidget(filterHost);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_container = new QWidget(scroll);
    m_list = new QVBoxLayout(m_container);
    m_list->setContentsMargins(0, 0, 0, 0);
    m_list->setSpacing(6);
    scroll->setWidget(m_container);
    outer->addWidget(scroll);
    rebuild();
}

void CockpitRecentScansPanel::setScans(const QVector<CockpitBottomShelfWidget::RecentScanEntry> &scans)
{
    m_scans = scans;
    rebuild();
}

void CockpitRecentScansPanel::rebuild()
{
    if (!m_list)
        return;
    while (QLayoutItem *li = m_list->takeAt(0)) {
        delete li->widget();
        delete li;
    }
    if (m_filters) {
        while (QLayoutItem *fi = m_filters->takeAt(0)) {
            delete fi->widget();
            delete fi;
        }
        auto addFilter = [this](const QString &text, int filter) {
            auto *b = new QToolButton(m_filters->parentWidget());
            b->setText(text);
            b->setCheckable(true);
            b->setChecked(m_filter == filter);
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet(u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 4px; padding: 2px 7px; font-size: 11px; }"
                             "QToolButton:checked { background: #033D4F; color: #ffffff; border-color: #033D4F; }"_qs);
            connect(b, &QToolButton::clicked, this, [this, filter]() {
                m_filter = filter;
                rebuild();
            });
            m_filters->addWidget(b);
        };
        addFilter(tr("All"), 0);
        addFilter(tr("Camera"), 1);
        addFilter(tr("Added"), 2);
        m_filters->addStretch(1);
    }

    int shown = 0;
    for (int i = 0; i < m_scans.size(); ++i) {
        const auto &e = m_scans.at(i);
        if (!e.item)
            continue;
        if (m_filter == 1 && !e.fromCamera)
            continue;
        if (m_filter == 2 && e.fromCamera)
            continue;
        ++shown;
        auto *row = new QFrame(m_container);
        row->setObjectName(u"RecentScansPanelRow_%1"_qs.arg(i));
        row->setStyleSheet(u"QFrame { background: #ffffff; border: 1px solid #d0d7de; border-radius: 6px; }"_qs);
        auto *hl = new QHBoxLayout(row);
        hl->setContentsMargins(6, 4, 6, 4);
        hl->setSpacing(8);
        auto *pic = new QLabel(row);
        pic->setFixedSize(42, 42);
        pic->setAlignment(Qt::AlignCenter);
        if (!e.photo.isNull()) {
            pic->setPixmap(QPixmap::fromImage(e.photo.scaled(42, 42, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        } else if (e.color) {
            pic->setPixmap(QPixmap::fromImage(e.color->sampleImage(28, 28)));
        }
        hl->addWidget(pic);
        QString text = QString::fromLatin1(e.item->id());
        if (!e.item->name().isEmpty())
            text += u"  "_qs + e.item->name();
        if (e.color)
            text += u"\n"_qs + e.color->name();
        text += u"\n"_qs + (e.fromCamera ? tr("Camera") : tr("Added"));
        auto *lbl = new QLabel(text, row);
        lbl->setWordWrap(true);
        lbl->setStyleSheet(u"QLabel { color: #1f2328; font-size: 12px; border: none; background: transparent; }"_qs);
        hl->addWidget(lbl, 1);
        auto *sel = new QToolButton(row);
        sel->setText(tr("Row"));
        sel->setToolTip(tr("Select this scanned row"));
        sel->setCursor(Qt::PointingHandCursor);
        sel->setStyleSheet(u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 4px; padding: 2px 7px; font-size: 11px; }"
                           "QToolButton:hover { background: #eaeef2; color: #1f2328; }"_qs);
        connect(sel, &QToolButton::clicked, this, [this, lot = e.lot]() {
            if (lot)
                emit selectLotRequested(lot);
        });
        hl->addWidget(sel);
        m_list->addWidget(row);
    }
    if (shown == 0) {
        auto *lbl = new QLabel(tr("No recent items in this view yet."), m_container);
        lbl->setStyleSheet(u"QLabel { color: #57606a; font-size: 12px; padding: 8px; }"_qs);
        m_list->addWidget(lbl);
    }
    m_list->addStretch(1);
}

static QPixmap panelThumb(const BrickLink::Item *item, const BrickLink::Color *color, int px)
{
    if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache())
        return { };
    const BrickLink::Color *c = color ? color : item->defaultColor();
    if (auto pic = BrickLink::core()->pictureCache()->picture(item, c, true);
        pic && pic->isValid() && !pic->image().isNull()) {
        return QPixmap::fromImage(pic->image().scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    return { };
}

CockpitFigRebuilderPanel::CockpitFigRebuilderPanel(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitFigRebuilderPanel"_qs);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 6, 6, 6);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_container = new QWidget(scroll);
    m_list = new QVBoxLayout(m_container);
    m_list->setContentsMargins(0, 0, 0, 0);
    m_list->setSpacing(6);
    scroll->setWidget(m_container);
    outer->addWidget(scroll);
    rebuild();
}

void CockpitFigRebuilderPanel::setContext(const BrickLink::Item *item, const BrickLink::Color *color)
{
    m_item = item;
    m_color = color;
    rebuild();
}

void CockpitFigRebuilderPanel::rebuild()
{
    if (!m_list)
        return;
    while (QLayoutItem *li = m_list->takeAt(0)) {
        delete li->widget();
        delete li;
    }
    QVector<const BrickLink::Item *> figs;
    if (m_item) {
        auto collectFrom = [&](const BrickLink::AppearsIn &ai) {
            for (auto it = ai.cbegin(); it != ai.cend(); ++it) {
                for (const auto &pair : it.value()) {
                    const BrickLink::Item *parentItem = pair.second;
                    if (parentItem && parentItem->itemTypeId() == 'M' && !figs.contains(parentItem))
                        figs.append(parentItem);
                }
            }
        };
        collectFrom(m_item->appearsIn(m_color));
        if (figs.isEmpty() && m_color)
            collectFrom(m_item->appearsIn(nullptr));
    }
    if (figs.isEmpty()) {
        auto *lbl = new QLabel(tr("Select any minifig part (head, torso, legs, hair, gear) to see every Minifig it belongs to with sibling pieces."), m_container);
        lbl->setWordWrap(true);
        lbl->setStyleSheet(u"QLabel { color: #57606a; font-size: 12px; padding: 8px; }"_qs);
        m_list->addWidget(lbl);
        m_list->addStretch(1);
        return;
    }
    const int limit = std::min<int>(int(figs.size()), 24);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Item *fig = figs.at(i);
        auto *card = new QFrame(m_container);
        card->setStyleSheet(u"QFrame { background: #ffffff; border: 1px solid #d0d7de; border-radius: 8px; }"_qs);
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(6, 5, 6, 5);
        auto *top = new QHBoxLayout();
        auto *pic = new QLabel(card);
        pic->setFixedSize(88, 88);
        pic->setAlignment(Qt::AlignCenter);
        pic->setPixmap(panelThumb(fig, fig->defaultColor(), 84));
        top->addWidget(pic);
        auto *info = new QVBoxLayout();
        auto *idLbl = new QLabel(QString::fromLatin1(fig->id()), card);
        idLbl->setStyleSheet(u"QLabel { font-weight: 700; font-size: 13px; color: #1f2328; border: none; background: transparent; }"_qs);
        auto *nmLbl = new QLabel(fig->name(), card);
        nmLbl->setWordWrap(true);
        nmLbl->setStyleSheet(u"QLabel { font-size: 12px; color: #1f2328; border: none; background: transparent; }"_qs);
        info->addWidget(idLbl);
        info->addWidget(nmLbl);
        top->addLayout(info, 1);
        cv->addLayout(top);

        auto *btnRow = new QHBoxLayout();
        auto *addBtn = new QToolButton(card);
        addBtn->setText(tr("+ Add Fig"));
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setStyleSheet(u"QToolButton { background: #EEAC28; color: #111827; border: none; border-radius: 5px; padding: 3px 8px; font-weight: 700; font-size: 10px; }"_qs);
        connect(addBtn, &QToolButton::clicked, this, [this, saved = SavedItem(fig)]() {
            if (const auto *item = saved.resolve())
                emit itemQuickAddRequested(item, item->defaultColor(), 1);
        });
        auto *expBtn = new QToolButton(card);
        expBtn->setText(tr("Parts"));
        expBtn->setCursor(Qt::PointingHandCursor);
        expBtn->setStyleSheet(u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #8c959f; border-radius: 5px; padding: 3px 7px; font-size: 10px; }"_qs);
        connect(expBtn, &QToolButton::clicked, this, [this, saved = SavedItem(fig)]() {
            if (const auto *item = saved.resolve())
                emit showFigPartsRequested(item);
        });
        btnRow->addWidget(addBtn);
        btnRow->addWidget(expBtn);
        btnRow->addStretch(1);
        cv->addLayout(btnRow);
        m_list->addWidget(card);
    }
    m_list->addStretch(1);
}

CockpitSetFigPanel::CockpitSetFigPanel(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"CockpitSetFigPanel"_qs);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 4, 4, 4);
    m_stack = new QStackedWidget(this);
    auto *pickPage = new QWidget(m_stack);
    auto *pickOuter = new QVBoxLayout(pickPage);
    pickOuter->setContentsMargins(4, 4, 4, 4);
    m_empty = new QLabel(pickPage);
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setStyleSheet(u"QLabel { color: #57606a; font-size: 12px; padding: 8px; }"_qs);
    pickOuter->addWidget(m_empty);
    auto *scroll = new QScrollArea(pickPage);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_pickHost = new QWidget(scroll);
    m_pickLayout = new QVBoxLayout(m_pickHost);
    m_pickLayout->setContentsMargins(2, 2, 2, 2);
    m_pickLayout->setSpacing(6);
    scroll->setWidget(m_pickHost);
    pickOuter->addWidget(scroll, 1);

    m_catalog = new CatalogSidebarWidget(m_stack);
    m_catalog->setObjectName(u"SetFigPanelCatalog"_qs);
    connect(m_catalog, &CatalogSidebarWidget::itemQuickAddWithQtyRequested,
            this, &CockpitSetFigPanel::itemQuickAddRequested);
    connect(m_catalog, &CatalogSidebarWidget::addInventoryEntriesRequested,
            this, &CockpitSetFigPanel::addInventoryEntriesRequested);

    m_stack->addWidget(pickPage);
    m_stack->addWidget(m_catalog);
    outer->addWidget(m_stack);
    rebuildPicks();
}

void CockpitSetFigPanel::setContext(const BrickLink::Item *item, const BrickLink::Color *color)
{
    m_item = item;
    m_color = color;
    if (item && !item->consistsOf().empty()) {
        m_catalog->openSetExplorer(item);
        m_stack->setCurrentIndex(1);
        return;
    }
    m_stack->setCurrentIndex(0);
    rebuildPicks();
}

void CockpitSetFigPanel::openSetOrFig(const BrickLink::Item *item)
{
    if (!item)
        return;
    m_catalog->openSetExplorer(item);
    m_stack->setCurrentIndex(1);
}

void CockpitSetFigPanel::rebuildPicks()
{
    if (!m_pickLayout)
        return;
    while (QLayoutItem *li = m_pickLayout->takeAt(0)) {
        delete li->widget();
        delete li;
    }
    QVector<const BrickLink::Item *> parents;
    if (m_item && m_item->consistsOf().empty()) {
        auto collectFrom = [&](const BrickLink::AppearsIn &ai) {
            for (auto it = ai.cbegin(); it != ai.cend(); ++it) {
                for (const auto &pair : it.value()) {
                    const BrickLink::Item *parentItem = pair.second;
                    if (!parentItem || parents.contains(parentItem))
                        continue;
                    const char t = parentItem->itemTypeId();
                    if (t == 'S' || t == 'M')
                        parents.append(parentItem);
                }
            }
        };
        collectFrom(m_item->appearsIn(m_color));
        if (parents.isEmpty() && m_color)
            collectFrom(m_item->appearsIn(nullptr));
    }
    if (!m_item)
        m_empty->setText(tr("Select a Set or Minifig to explore every piece inside it in exact colors, filter Rare/Extras, or Part Out in 1 click."));
    else if (m_item->consistsOf().empty() && parents.isEmpty())
        m_empty->setText(tr("This part is not listed inside a set or minifig."));
    else
        m_empty->setText(tr("Sets and minifigs that include this part. Click one to see every piece inside it."));
    m_empty->setVisible(true);

    const int limit = std::min<int>(int(parents.size()), 30);
    for (int i = 0; i < limit; ++i) {
        const BrickLink::Item *parentItem = parents.at(i);
        auto *btn = new QToolButton(m_pickHost);
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setIcon(QIcon(panelThumb(parentItem, parentItem->defaultColor(), 72)));
        btn->setIconSize(QSize(72, 72));
        btn->setText(QString::fromLatin1(parentItem->id()));
        btn->setToolTip(parentItem->name());
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(u"QToolButton { background: #ffffff; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; padding: 4px 8px; text-align: left; }"
                           "QToolButton:hover { background: #eaeef2; color: #1f2328; }"_qs);
        connect(btn, &QToolButton::clicked, this, [this, saved = SavedItem(parentItem)]() {
            if (const auto *item = saved.resolve())
                openSetOrFig(item);
        });
        m_pickLayout->addWidget(btn);
    }
    m_pickLayout->addStretch(1);
}
