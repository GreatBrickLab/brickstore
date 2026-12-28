// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QAbstractListModel>
#include <QFrame>
#include <QListView>
#include <QPixmap>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QVector>

#include "bricklink/item.h"
#include "bricklink/color.h"
#include "desktop/databaseresetguard.h"

QT_FORWARD_DECLARE_CLASS(QBoxLayout)
QT_FORWARD_DECLARE_CLASS(QCheckBox)
QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QHBoxLayout)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QMimeData)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QSlider)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QToolButton)

namespace CockpitItemDrag {

inline constexpr const char *MimeType = "application/x-brickstore-cockpit-item";
inline constexpr const char *LegacyComesInMimeType = "application/x-brickstore-comesin-item";

struct Payload {
    const BrickLink::Item *item = nullptr;
    const BrickLink::Color *color = nullptr;
    bool isValid() const { return item != nullptr; }
};

QByteArray encode(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
Payload decode(const QMimeData *mime);
bool hasPayload(const QMimeData *mime);
QPixmap buildDragPixmap(const BrickLink::Item *item, const BrickLink::Color *color = nullptr, bool dark = true);
void startDrag(QWidget *source, const BrickLink::Item *item, const BrickLink::Color *color = nullptr);

} // namespace CockpitItemDrag

class CatalogSidebarModel : public QAbstractListModel
{
    Q_OBJECT
public:
    struct SetPartEntry {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        int quantity = 1;
        bool isExtra = false;
        int setCount = 0;
        bool isRare = false;
    };

    enum Roles {
        ItemPtrRole = Qt::UserRole + 1,
        ItemIdRole,
        ItemNameRole,
        SetCountRole,
        EntryColorRole,
        EntryQuantityRole,
        EntryIsExtraRole,
        EntryIsRareRole,
        EntryCheckedRole,
        InventoryModeRole,
    };

    explicit CatalogSidebarModel(QObject *parent = nullptr);

    void setMatches(QVector<const BrickLink::Item *> matches);
    void setInventoryEntries(QVector<SetPartEntry> entries);
    bool isInventoryMode() const { return m_inventoryMode; }
    const SetPartEntry *entryAt(int row) const;
    int totalMatchCount() const { return m_inventoryMode ? int(m_inventoryEntries.size()) : int(m_allMatches.size()); }
    const BrickLink::Item *itemAt(int row) const;
    int rowForItem(const BrickLink::Item *item) const;
    void ensureRowVisible(int row);

    void setChecked(int row, bool checked);
    void toggleChecked(int row);
    bool isChecked(int row) const;
    void clearChecked();
    int checkedCount() const { return int(m_checkedRows.size()); }
    QVector<SetPartEntry> checkedEntries() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

signals:
    void visibleCountChanged();
    void checkedCountChanged(int count);

private:
    static constexpr int kPageSize = 200;
    QVector<const BrickLink::Item *> m_allMatches;
    QVector<SetPartEntry> m_inventoryEntries;
    bool m_inventoryMode = false;
    QSet<int> m_checkedRows;
    int m_visibleCount = 0;
};

class CatalogSidebarDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit CatalogSidebarDelegate(QObject *parent = nullptr);

    void setGridMode(bool grid) { m_gridMode = grid; }
    bool isGridMode() const { return m_gridMode; }
    void setDarkMode(bool dark) { m_darkMode = dark; }
    void setCardWidth(int w) { m_cardWidth = w; }
    void setPhotoSize(int px) { m_photoSize = px; }
    int photoSize() const { return m_photoSize; }
    void setPhotoOnly(bool on) { m_photoOnly = on; }
    bool isPhotoOnly() const { return m_photoOnly; }
    void setColorOverride(const BrickLink::Color *color) { m_colorOverride = color; }
    const BrickLink::Color *colorOverride() const { return m_colorOverride; }
    void setHighlightedItem(const BrickLink::Item *item) { m_highlightedItem = item; }
    void setHoveredIndex(const QModelIndex &idx, bool onPlus);

    void setSelectMode(bool on) { m_selectMode = on; }
    bool isSelectMode() const { return m_selectMode; }

    int cardHeight() const;
    QRect plusButtonRect(const QRect &itemRect) const;
    QRect qtyBadgeRect(const QRect &itemRect) const;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

private:
    bool m_gridMode = true;
    bool m_darkMode = true;
    int m_cardWidth = 128;
    int m_photoSize = 64;
    bool m_photoOnly = false;
    const BrickLink::Color *m_colorOverride = nullptr;
    const BrickLink::Item *m_highlightedItem = nullptr;
    QPersistentModelIndex m_hoveredIndex;
    bool m_hoverOnPlus = false;
    bool m_selectMode = false;
};

class CatalogSidebarListView : public QListView
{
    Q_OBJECT
public:
    explicit CatalogSidebarListView(CatalogSidebarModel *model,
                                    CatalogSidebarDelegate *delegate,
                                    QWidget *parent = nullptr);

    void setGridMode(bool grid);
    bool isGridMode() const { return m_gridMode; }
    void setHorizontalStrip(bool horizontal);
    bool isHorizontalStrip() const { return m_horizontalStrip; }
    void setColorOverride(const BrickLink::Color *color) { m_colorOverride = color; }
    const BrickLink::Color *colorOverride() const { return m_colorOverride; }
    int columnCount() const { return m_columnCount; }
    void updateGridMetrics();

    void setSelectMode(bool on);
    bool isSelectMode() const { return m_selectMode; }

signals:
    void quickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color);
    void quickAddWithQtyRequested(const BrickLink::Item *item, const BrickLink::Color *color, int quantity);
    void itemClicked(const BrickLink::Item *item);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    const BrickLink::Color *effectiveColor(const BrickLink::Item *item, const QModelIndex &idx = QModelIndex()) const;

    CatalogSidebarModel *m_model = nullptr;
    CatalogSidebarDelegate *m_delegate = nullptr;
    const BrickLink::Color *m_colorOverride = nullptr;
    bool m_gridMode = true;
    bool m_horizontalStrip = false;
    int m_columnCount = 2;
    QPoint m_pressPos;
    QModelIndex m_pressIndex;
    bool m_pressOnPlus = false;
    bool m_pressOnQty = false;
    bool m_dragPending = false;
    bool m_selectMode = false;
};

class CatalogSidebarWidget : public QFrame
{
    Q_OBJECT
public:
    enum SortMode {
        SortPopular = 0,
        SortPartNo  = 1,
        SortName    = 2,
    };

    enum ScanMode {
        ScanRecentStrip = 0,
        ScanAutoJump    = 1,
        ScanPinnedCard  = 2,
    };

    enum JumpScope {
        JumpAllRelated = 0,
        JumpNearbyOnly = 1,
        JumpCategoryOnly = 2,
    };

    enum SetFilter {
        SetFilterAll = 0,
        SetFilterParts = 1,
        SetFilterMinifigs = 2,
        SetFilterRare = 3,
        SetFilterExtras = 4,
    };

    enum SetSort {
        SetSortRarity = 0,
        SetSortQtyDesc = 1,
        SetSortColor = 2,
        SetSortPartNo = 3,
    };

    explicit CatalogSidebarWidget(QWidget *parent = nullptr);

    static int setCountForItem(const BrickLink::Item *item);
    static QByteArray baseNumericPartId(const QByteArray &id);

    // Search & filters
    void setSearchQuery(const QString &query);
    QString searchQuery() const;
    void setItemTypeFilter(char typeId); // 'P', 'M', 'S', or 0 for All
    char itemTypeFilter() const { return m_typeFilter; }
    void setCategoryFilter(uint categoryId);
    uint categoryFilter() const { return m_categoryFilter; }

    // View options (persisted in QSettings)
    void setGridMode(bool grid);
    bool isGridMode() const;
    void setPhotoSize(int px);
    int photoSize() const { return m_photoSize; }
    void setPhotoOnly(bool on);
    bool isPhotoOnly() const { return m_photoOnly; }
    void setSortMode(SortMode mode);
    SortMode sortMode() const { return m_sortMode; }
    int columnCount() const;

    // Scanned part modes (persisted in QSettings)
    void setScanMode(ScanMode mode);
    ScanMode scanMode() const { return m_scanMode; }
    void notifyScannedPart(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
    int recentScanCount() const { return int(m_recentScans.size()); }

    // Quick Color + Smart Colors sync
    void setSelectedColor(const BrickLink::Color *color, bool fromSync = false);
    const BrickLink::Color *selectedColor() const { return m_selectedColor; }
    void setColorSyncEnabled(bool enabled);
    bool isColorSyncEnabled() const { return m_colorSyncEnabled; }

    // Fast jump to Category + Part-# neighbors
    void jumpToItem(const BrickLink::Item *item);
    void jumpToCategory(const BrickLink::Category *category, const BrickLink::Item *focusItem = nullptr);
    void setJumpScope(JumpScope scope);
    JumpScope jumpScope() const { return m_jumpScope; }
    void clearJumpFilter();
    bool isJumpFilterActive() const { return m_jumpSourceItem != nullptr || m_categoryFilter != 0; }
    const BrickLink::Item *jumpSourceItem() const { return m_jumpSourceItem; }

    // Set & Minifig Explorer / Interactive Part-Out (v2.9)
    static QVector<CatalogSidebarModel::SetPartEntry> collectInventory(const BrickLink::Item *setOrFig,
                                                                       bool includeExtras = true,
                                                                       bool expandMinifigs = false);
    void setContextItem(const BrickLink::Item *item);
    const BrickLink::Item *contextInventoryItem() const { return m_contextInventoryItem; }
    void openSetExplorer(const BrickLink::Item *setOrFig);
    void exitSetExplorer();
    bool isSetExplorerActive() const { return m_exploredItem != nullptr; }
    const BrickLink::Item *exploredItem() const { return m_exploredItem; }
    void setSetFilter(SetFilter filter);
    SetFilter setFilter() const { return m_setFilter; }
    void setSetSort(SetSort sort);
    SetSort setSort() const { return m_setSort; }
    void setSelectMode(bool on);
    bool isSelectMode() const { return m_selectMode; }
    void triggerPartOutSet();
    void triggerAddSelected();
    void setPartOutIncludeExtras(bool on);
    bool partOutIncludeExtras() const;
    void setPartOutExpandFigs(bool on);
    bool partOutExpandFigs() const;
    void setPartOutReplaceSet(bool on);
    bool partOutReplaceSet() const;
    QWidget *setExplorerBar() const { return m_setExplorerBar; }
    QToolButton *insideSetOfferButton() const { return m_jumpInsideBtn; }
    CatalogSidebarModel *model() const { return m_model; }

    // Results & programmatic API
    int resultCount() const;
    int totalMatchCount() const;
    const BrickLink::Item *selectedItem() const;
    bool triggerQuickAddSelected();
    void refreshResults();
    void applyTheme();
    void setHorizontalMode(bool horizontal);
    bool isHorizontalMode() const { return m_horizontalMode; }
    void updateScrollModeForSize();
    void openOptionsPopover();

    QLineEdit *searchEdit() const { return m_searchEdit; }
    QToolButton *optionsButton() const { return m_optionsBtn; }
    QWidget *optionsPopover() const { return m_optionsPopover; }
    QToolButton *viewModeButton() const { return m_viewModeBtn; }
    QSlider *photoSizeSlider() const { return m_photoSizeSlider; }
    QToolButton *photoOnlyButton() const { return m_photoOnlyBtn; }
    QComboBox *sortCombo() const { return m_sortCombo; }
    QComboBox *scanModeCombo() const { return m_scanModeCombo; }
    QToolButton *colorSyncButton() const { return m_colorSyncBtn; }
    QWidget *jumpBanner() const { return m_jumpBanner; }
    QWidget *recentScansBar() const { return m_recentScansBar; }
    QWidget *pinnedScanCard() const { return m_pinnedScanCard; }
    CatalogSidebarListView *listView() const { return m_listView; }

signals:
    void itemQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color);
    void itemQuickAddWithQtyRequested(const BrickLink::Item *item, const BrickLink::Color *color, int quantity);
    void addInventoryEntriesRequested(const QVector<CatalogSidebarModel::SetPartEntry> &entries,
                                      bool replaceSelectedSet,
                                      const BrickLink::Item *sourceSet);
    void exploredItemChanged(const BrickLink::Item *item);
    void selectedColorChanged(const BrickLink::Color *color);
    void openClassicCatalogRequested();

protected:
    void changeEvent(QEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct ScannedEntry {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
    };

    void updateCountLabel();
    void updateSearchClearIcon();
    void rebuildQuickColorBar();
    void rebuildRecentScansUi();
    void rebuildPinnedScanUi();
    void updateScanSectionVisibility();
    void updateJumpBannerUi();
    void updateSetExplorerUi();
    void refreshSetExplorerEntries();
    void openMoreColorsMenu();
    QString typePluralLabel() const;

    // Database updates: no Item or Color pointer may survive those
    bool isDatabaseResetting() const;
    void dropDatabasePointers();
    void restoreDatabasePointers();
    void updateColorSwatches();

    QLineEdit *m_searchEdit = nullptr;
    QTimer *m_searchTimer = nullptr;
    QButtonGroup *m_typeGroup = nullptr;
    QToolButton *m_typePartsBtn = nullptr;
    QToolButton *m_typeMinifigsBtn = nullptr;
    QToolButton *m_typeSetsBtn = nullptr;
    QToolButton *m_typeAllBtn = nullptr;

    // View options controls
    QSlider *m_photoSizeSlider = nullptr;
    QToolButton *m_photoOnlyBtn = nullptr;
    QComboBox *m_sortCombo = nullptr;
    QToolButton *m_viewModeBtn = nullptr;

    // Quick Color pill bar
    QFrame *m_colorBar = nullptr;
    QToolButton *m_activeColorBtn = nullptr;
    QToolButton *m_colorAnyBtn = nullptr;
    QToolButton *m_colorSyncBtn = nullptr;
    QVector<QToolButton *> m_swatchButtons;

    // On Scan mode selector + Recent Scans strip + Pinned top card
    QComboBox *m_scanModeCombo = nullptr;
    QFrame *m_recentScansBar = nullptr;
    QHBoxLayout *m_recentScansLayout = nullptr;
    QToolButton *m_seeNearbyBtn = nullptr;
    QFrame *m_pinnedScanCard = nullptr;
    QLabel *m_pinnedThumb = nullptr;
    QLabel *m_pinnedText = nullptr;
    QToolButton *m_pinnedAddBtn = nullptr;
    QToolButton *m_pinnedNearbyBtn = nullptr;
    QHash<QWidget *, ScannedEntry> m_scanDragTargets;
    QPoint m_scanDragStartPos;
    QPointer<QWidget> m_scanDragWidget;

    // Active Jump filter banner
    QFrame *m_jumpBanner = nullptr;
    QBoxLayout *m_jumpBannerLayout = nullptr;
    QLabel *m_jumpLabel = nullptr;
    QToolButton *m_jumpClearBtn = nullptr;
    QButtonGroup *m_jumpScopeGroup = nullptr;
    QToolButton *m_jumpAllBtn = nullptr;
    QToolButton *m_jumpNearbyBtn = nullptr;
    QToolButton *m_jumpCatBtn = nullptr;
    QToolButton *m_jumpInsideBtn = nullptr;

    // Set & Minifig Explorer bar (v2.9)
    QFrame *m_setExplorerBar = nullptr;
    QLabel *m_setTitleLabel = nullptr;
    QToolButton *m_setSelectBtn = nullptr;
    QToolButton *m_setAddSelectedBtn = nullptr;
    QToolButton *m_setPartOutBtn = nullptr;
    QToolButton *m_setExitBtn = nullptr;
    QButtonGroup *m_setFilterGroup = nullptr;
    QComboBox *m_setSortCombo = nullptr;
    QCheckBox *m_partOutExtrasChk = nullptr;
    QCheckBox *m_partOutFigsChk = nullptr;
    QCheckBox *m_partOutReplaceChk = nullptr;

    QBoxLayout *m_mainLayout = nullptr;
    QWidget *m_controlsPanel = nullptr;
    QBoxLayout *m_controlsLayout = nullptr;
    QBoxLayout *m_topControlsLayout = nullptr;
    QToolButton *m_optionsBtn = nullptr;
    QFrame *m_optionsPopover = nullptr;
    QLabel *m_photoSizeValueLabel = nullptr;
    QWidget *m_footerWidget = nullptr;
    QLabel *m_countLabel = nullptr;
    CatalogSidebarModel *m_model = nullptr;
    CatalogSidebarDelegate *m_delegate = nullptr;
    CatalogSidebarListView *m_listView = nullptr;
    QPushButton *m_classicBtn = nullptr;

    char m_typeFilter = 'P';
    bool m_horizontalMode = false;
    uint m_categoryFilter = 0;
    int m_photoSize = 64;
    bool m_photoOnly = false;
    SortMode m_sortMode = SortPopular;
    ScanMode m_scanMode = ScanRecentStrip;
    JumpScope m_jumpScope = JumpAllRelated;
    bool m_colorSyncEnabled = true;
    const BrickLink::Color *m_selectedColor = nullptr;
    const BrickLink::Item *m_jumpSourceItem = nullptr;
    const BrickLink::Item *m_contextInventoryItem = nullptr;
    const BrickLink::Item *m_exploredItem = nullptr;
    SetFilter m_setFilter = SetFilterAll;
    SetSort m_setSort = SetSortRarity;
    bool m_selectMode = false;
    QVector<ScannedEntry> m_recentScans;
    bool m_applyingTheme = false;

    struct SavedState {
        SavedColor selectedColor;
        SavedItem jumpSourceItem;
        SavedItem contextInventoryItem;
        SavedItem exploredItem;
        QVector<std::pair<SavedItem, SavedColor>> recentScans;
    };
    SavedState m_savedState;
    DatabaseResetGuard *m_resetGuard = nullptr;
};
