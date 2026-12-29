// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <functional>
#include <optional>

#include <QWidget>
#include <QHash>
#include <QImage>
#include <QElapsedTimer>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include "common/actionmanager.h"
#include "common/documentmodel.h"
#include "common/eventfilter.h"

QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QProgressBar)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QPrinter)
QT_FORWARD_DECLARE_CLASS(QMenu)
QT_FORWARD_DECLARE_CLASS(QFrame)
QT_FORWARD_DECLARE_CLASS(QSizeGrip)
QT_FORWARD_DECLARE_CLASS(QHeaderView)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QVBoxLayout)

struct ColumnData;
class MainWindow;
class Document;
class TableView;
class DocumentDelegate;
class HeaderView;
class StatusBar;
class ColumnChangeWatcher;
class PrintingScriptAction;


class View : public QWidget
{
    Q_OBJECT

public:
    bool stepCockpitColorByWheel(const QModelIndex &index, int direction);
    View(Document *document, QWidget *parent = nullptr);
    ~View() override;

    Document *document() const { return m_document; }
    DocumentModel *model() const { return m_model; }

    const LotList &selectedLots() const;

    void printScriptAction(PrintingScriptAction *printingAction);

    void setActive(bool active);

    const QHeaderView *headerView() const;

    void setLatestRow(int row);

    double rowHeightFactor() const;
    void setRowHeightFactor(double factor);

    // Per-file active drawer (auto-fills Remarks on add)
    QString activeDrawer() const { return m_activeDrawer; }
    void setActiveDrawer(const QString &drawer);
    const QStringList &knownDrawers() const { return m_knownDrawers; }
    static QString suggestNextDrawer(const QString &previous);
    bool addLotWithDrawer(BrickLink::Lot *lot, bool merge);
    void revealAddedLot(BrickLink::Lot *lot);
    bool preserveViewWhileEditing() const;
    // Adds an item picked from the Comes In panel (drag & drop or Add to Active Drawer) into the active drawer.
    BrickLink::Lot *addComesInItem(const BrickLink::Item *item, const BrickLink::Color *color,
                                  BrickLink::Condition condition,
                                  const QString &targetDrawer = QString());
    BrickLink::Lot *lastAddedLot() const { return m_lastAddedLot; }
    // The quantity that the last addLotWithDrawer() merged into an existing lot, or 0 for a new lot.
    int lastAddMergedQuantity() const { return m_lastAddMergedQuantity; }

    // Cockpit "Empty Drawer" guardrail: asks once per document before adding with no drawer.
    bool allowEmptyDrawer() const { return m_allowEmptyDrawer; }
    void setAllowEmptyDrawer(bool allow) { m_allowEmptyDrawer = allow; }
    void setInteractiveEmptyDrawerPrompt(bool on) { m_interactiveEmptyDrawerPrompt = on; }
    bool confirmDrawerBeforeAdd();

    // The drawer prompt runs a nested event loop, so scans can finish while it is open. Those have
    // to wait: fn is called from the main event loop, once the prompt (of any View) is closed.
    static bool isDrawerPromptOpen();
    static void runAfterDrawerPrompt(QObject *context, const std::function<void()> &fn);

    // Remembers which View a scan was started for, so that a late result never ends up in the
    // document that happens to be active by then. Without a View, any document will do.
    // The drawer is remembered as well, as it can change while the scan is running.
    class ScanTarget
    {
    public:
        ScanTarget() = default;
        explicit ScanTarget(View *view)
            : m_view(view)
            , m_drawer(view ? view->activeDrawer() : QString())
            , m_bound(view != nullptr)
        { }
        QString drawer() const { return m_drawer; }
        bool isBound() const { return m_bound; }
        bool matches(const View *view) const { return !m_bound || (m_view && (m_view.data() == view)); }

    private:
        QPointer<View> m_view;
        QString m_drawer;
        bool m_bound = false;
    };

    TableView *tableView() const { return m_table; }
    void selectLot(BrickLink::Lot *lot);
    bool deleteLotUndoable(BrickLink::Lot *lot);
    bool deleteSelectedLotsUndoable();
    // Lot currently shown as the Selected Row (single selected row), or nullptr.
    BrickLink::Lot *selectedRowLot() const;
    // Brickognize alternates for the row, then BrickLink relationship (mold variant) items, deduplicated.
    QVector<const BrickLink::Item *> alternateItemsForLot(const BrickLink::Lot *lot) const;
    int variantCountForLot(const BrickLink::Lot *lot) const;
    static int variantCountForItem(const BrickLink::Item *item);
    const BrickLink::Color *suggestedColorForLot(const BrickLink::Lot *lot) const;
    // Color to request a variant thumbnail in: lotColor if the item came in it, else its default/first known color.
    static const BrickLink::Color *variantPictureColor(const BrickLink::Item *item, const BrickLink::Color *lotColor);
    bool hasLotScanMeta(const BrickLink::Lot *lot) const { return lot && m_lotScanMeta.contains(lot); }

    // Drawer filter (used by Sorting Cockpit Left Drawer Rail)
    void setDrawerFilter(const QString &drawer);
    void clearDrawerFilter();
    bool hasDrawerFilter() const { return m_drawerFilter.has_value(); }
    QString drawerFilter() const { return m_drawerFilter.value_or(QString()); }

    // Hide classic Group-By bar when Sorting Cockpit Left Drawer Rail is active
    void setGroupControlBarHidden(bool hidden);
    bool isGroupControlBarHidden() const { return m_groupControlBarHidden; }

    // Modernized Cockpit table presentation & single-click pickers
    struct LotScanCandidate {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        double score = 0.0;
    };
    struct LotScanMeta {
        QVector<LotScanCandidate> candidates;
        QImage capturedPhoto;
        const BrickLink::Color *suggestedColor = nullptr; // color suggested at scan time; never changed by edits
    };

    struct DeletedRowScan {
        const BrickLink::Lot *lot = nullptr;
        char itemTypeId = 'P';
        QByteArray itemId;
        uint colorId = 0;
        QString remarks;
        LotScanMeta meta;
    };

    LotScanMeta lotScanMeta(const BrickLink::Lot *lot) const { return lot ? m_lotScanMeta.value(lot) : LotScanMeta(); }

    void setCockpitMode(bool enabled);
    bool isCockpitMode() const { return m_cockpitMode; }
    void autoRestoreActiveDrawerFromModel();

    void setLargeThumbs(bool large);
    bool isLargeThumbs() const { return m_largeThumbs; }

    void setCockpitZoomFactor(double factor);
    double cockpitZoomFactor() const { return m_cockpitZoomFactor; }
    void setCockpitTextSizePt(int pt);
    int cockpitTextSizePt() const { return m_cockpitTextSizePt; }

    void setAutoPriceEnabled(bool enabled);
    bool isAutoPriceEnabled() const { return m_autoPriceEnabled; }

    enum class AutoPriceConditionMode {
        MatchLot = 0,
        ForceUsed = 1,
        ForceNew = 2,
    };
    BrickLink::Time autoPriceTime() const { return m_autoPriceTime; }
    BrickLink::Price autoPriceType() const { return m_autoPriceType; }
    AutoPriceConditionMode autoPriceConditionMode() const { return m_autoPriceConditionMode; }
    void setAutoPriceOption(BrickLink::Time time, BrickLink::Price price, AutoPriceConditionMode condMode);
    static BrickLink::Time savedAutoPriceTime();
    static BrickLink::Price savedAutoPriceType();
    static AutoPriceConditionMode savedAutoPriceConditionMode();

    // v2.6 Cockpit options (persisted in Config)
    void setDrawerModeEnabled(bool enabled);
    bool isDrawerModeEnabled() const { return m_drawerModeEnabled; }
    void setRemarkLockEnabled(bool enabled);
    bool isRemarkLockEnabled() const { return m_remarkLockEnabled; }
    void setAutoApplyColorEnabled(bool enabled);
    bool isAutoApplyColorEnabled() const { return m_autoApplyColorEnabled; }
    void updateRemarksHeaderTitle();
    void requestAutoPriceForLot(BrickLink::Lot *lot, bool allowOverwriteAuto = false);
    bool applyAutoPriceFromGuide(BrickLink::Lot *lot, const BrickLink::PriceGuide *pg,
                                 bool allowOverwriteAuto = false);
    bool isLotManuallyPriced(const BrickLink::Lot *lot) const { return lot && m_manualPriceLots.contains(lot); }
    using AutoPriceResolver = std::function<double(const BrickLink::Item *, const BrickLink::Color *, BrickLink::Condition)>;
    void setAutoPriceResolverForTesting(AutoPriceResolver resolver) { m_autoPriceResolverForTesting = std::move(resolver); }

    // v2.5 Smart Colors
    static const BrickLink::Color *resolveColorShorthand(const QString &text);
    static QString colorShortName(const BrickLink::Color *color);
    static QColor samplePhotoPatchColor(const QImage &photo);
    static double labDeltaE(const QColor &a, const QColor &b);
    static QVector<const BrickLink::Color *> photoMatchTopColors(const BrickLink::Item *item,
                                                                const QImage &photo, int count = 3);
    struct LookAlikePair {
        const BrickLink::Color *older = nullptr;
        const BrickLink::Color *newer = nullptr;
        int olderSets = 0;
        int newerSets = 0;
    };
    static QVector<LookAlikePair> lookAlikePairsForItem(const BrickLink::Item *item);
    // User-editable Look-Alike Sets (Config: MainWindow/SortingCockpit/LookAlikeColorSets, "9,86" per set).
    static QVector<QVector<uint>> defaultLookAlikeColorSets();
    static QVector<QVector<uint>> lookAlikeColorSets();
    static void setLookAlikeColorSets(const QVector<QVector<uint>> &sets);
    static void resetLookAlikeColorSets();
    static void refreshAllColorPickers();
    QImage photoPatchForLot(const BrickLink::Lot *lot) const;

    void setColorLock(bool locked, const BrickLink::Color *color = nullptr);
    using DrawerScannerFactory = std::function<void(QWidget *host, QVBoxLayout *layout, int index,
                                                    std::function<void(const QString &)> onCode)>;
    static void setDrawerScannerFactory(DrawerScannerFactory factory) { s_drawerScannerFactory = std::move(factory); }
    static const DrawerScannerFactory &drawerScannerFactory() { return s_drawerScannerFactory; }
    using DrawerApplier = std::function<void(View *view, const QString &code)>;
    static void setDrawerApplier(DrawerApplier applier) { s_drawerApplier = std::move(applier); }
    bool isColorLockEnabled() const { return m_colorLockEnabled && m_lockedColor; }
    const BrickLink::Color *lockedColor() const { return m_lockedColor; }
    // Recolors a lot that is about to be added, but isn't part of the document yet. This makes the
    // locked color part of the add itself, instead of needing a second undo command.
    void applyColorLockBeforeAdd(BrickLink::Lot *lot) const;
    void noteRecentColor(const BrickLink::Color *color);
    static QVector<uint> recentColorIds();
    void requestColorSearch();
    // The lot that holds the pieces of the last scan, or nullptr if they are gone (e.g. undone).
    // mergedQuantity is the scanned quantity, if the scan was merged into an already existing lot.
    BrickLink::Lot *lastPhoneScanLot() const;
    void setLastPhoneScanLot(BrickLink::Lot *lot, int mergedQuantity = 0);
    // Changes only the pieces of the last scan: if they were merged into an existing lot, they are
    // split off into a new lot first. This is always a single undo step.
    bool changeLastPhoneScanLot(const BrickLink::Item *item, const BrickLink::Color *color);
    bool applyColorToLot(BrickLink::Lot *lot, const BrickLink::Color *color);

    // v2.5 locally observed (unrecorded) part-color discoveries
    static void noteObservedColor(const BrickLink::Item *item, const BrickLink::Color *color);
    static bool isObservedColor(const BrickLink::Item *item, const BrickLink::Color *color);
    static QVector<const BrickLink::Color *> observedColorsForItem(const BrickLink::Item *item);
    static int colorSetCount(const BrickLink::Item *item, const BrickLink::Color *color);
    // True when color 0 "(Not Applicable)" is a valid color for the item (sticker sheets, items without colors).
    static bool itemUsesNotApplicableColor(const BrickLink::Item *item);

    void toggleMinifigBreakdown(BrickLink::Lot *lot);
    void closeMinifigBreakdown();
    // v2.5 interactive minifig breakdown
    BrickLink::Lot *addMinifigComponent(BrickLink::Lot *fig, const BrickLink::Item *item,
                                       const BrickLink::Color *color, int quantity);
    bool restorePartOutFig(BrickLink::Lot *fig);
    int partOutMinifig(BrickLink::Lot *fig, bool removeFig);
    double priceGuideValueFor(const BrickLink::Item *item, const BrickLink::Color *color,
                              BrickLink::Condition condition);
    const BrickLink::Lot *expandedMinifigLot() const { return m_expandedMinifigLot; }
    QWidget *minifigBreakdownPanel() const { return m_minifigBreakdownPanel; }

    bool softDeleteLot(BrickLink::Lot *lot);
    bool restoreSoftDeletedLot(BrickLink::Lot *lot);
    bool toggleSoftDeleteLot(BrickLink::Lot *lot);
    bool softDeleteSelectedLots();

    void applySortingCockpitColumnLayout();
    bool assignActiveDrawerToSelectedLots();
    bool stepSelectedLotQuantity(int delta);
    bool stepLotQuantity(BrickLink::Lot *lot, int delta);
    void flashLotRow(BrickLink::Lot *lot, const QString &badgeText = QString());
    void showQuickColorPopup(const QModelIndex &index);
    static QWidget *showScanColorPopup(View *view, QWidget *anchor, const BrickLink::Item *item,
                                       const BrickLink::Color *color, const QImage &photo,
                                       std::function<void(const BrickLink::Color *)> chosen);

    enum class FeedbackTone {
        NewPart = 0,
        MergedPart = 1,
        DrawerSwitched = 2,
        VariantOrLowConfidence = 3,
        NotRecognized = 4,
        NewDrawer = 5,
        RowDeleted = 6,
        RowUndone = 7,
        RareColor = 8,
        ScanAdded = NewPart,
        DuplicateMerged = MergedPart,
        NoMatch = NotRecognized,
    };
    static QByteArray feedbackSoundPcm(FeedbackTone tone, int sampleRate = 22050);
    static void playFeedbackTone(FeedbackTone tone);
    static int feedbackToneCount(FeedbackTone tone);
    static void resetFeedbackToneCounts();
    bool shouldPlayVariantOrLowConfidenceCue(const BrickLink::Lot *lot, double topScore, double secondScore = 0.0) const;
    static bool isAudioMuted();
    static void setAudioMuted(bool muted);

    void setLotScanCandidates(const BrickLink::Lot *lot,
                              const QVector<LotScanCandidate> &candidates,
                              const QImage &capturedPhoto = QImage());
    bool hasLotScanCandidates(const BrickLink::Lot *lot) const;
    bool swapLotToCandidate(BrickLink::Lot *lot, int candidateIndex);

    // Per-file collapsible column grouping
    enum class GroupBy {
        None = 0,
        Remarks,
        Color,
        Category,
        Condition,
        ItemType,
    };

    GroupBy groupBy() const { return m_groupBy; }
    void setGroupBy(GroupBy mode);
    void setGroupCollapsed(const QString &groupKey, bool collapsed);
    void toggleGroupCollapsed(const QString &groupKey);
    bool isGroupCollapsed(const QString &groupKey) const;
    void soloGroup(const QString &groupKey);
    void expandAllGroups();
    void collapseAllGroups();
    bool isTableRowHidden(int row) const;
    QStringList groupKeys() const { return m_groupOrder; }

signals:
    void currentColumnOrderChanged(const QVector<int> &newOrder);
    void activeDrawerChanged(const QString &drawer);
    void groupByChanged(View::GroupBy mode);
    void drawerFilterChanged(const QString &drawer, bool active);
    void lotAdded(BrickLink::Lot *lot);
    void lotScanMetaChanged(const BrickLink::Lot *lot);
    void lotSelectionChanged();
    void rowFlashed(BrickLink::Lot *lot, const QString &badgeText);
    void confirmPreviewSwapRequested(bool *handled);
    void largeThumbsChanged(bool large);
    void cockpitZoomChanged(double factor);
    void cockpitTextSizeChanged(int pt);
    void autoPriceChanged(bool enabled);
    void autoPriceOptionChanged();
    void drawerModeChanged(bool enabled);
    void showInCatalogRequested(const BrickLink::Item *item);
    void remarkLockChanged(bool enabled);
    void autoApplyColorChanged(bool enabled);
    void colorLockChanged(bool locked, const BrickLink::Color *color);
    void colorSearchRequested();
    void recentColorsChanged();
    void minifigBreakdownChanged(const BrickLink::Lot *lot);
    void lotScanMetaRestored(const BrickLink::Lot *lot);

protected:
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *e) override;
    EventFilter::Result zoomFilter(QObject *o, QEvent *e);

    void print(bool aspdf);

private slots:
    void ensureLatestVisible();
    void updateCaption();

    void contextMenu(const QPoint &pos);

private:
    void languageChange();
    void repositionBlockOverlay();
    void setupGroupingUi();
    void updateLayoutGeometry();
    void applyCockpitTableStyle();
    void applyColumnLayoutToHeader(const QVector<ColumnData> &columnData);
    void applyCockpitColumnLayoutFromId(const QString &layoutId);
    void showAlternatePartPopup(const QModelIndex &index, int delayedMs = 0);
    mutable QHash<const BrickLink::Lot *, QVector<const BrickLink::Item *>> m_altSeen;
    void pruneLotScanMeta();
    void rebuildGroups();
    void applyGroupRowVisibility();
    void deselectHiddenRows();
    QString groupKeyForLot(const BrickLink::Lot *lot) const;
    QString groupDisplayTitle(const QString &groupKey) const;
    QCoro::Task<> partOutItems();

    friend class ColumnCmd;

    bool printPages(QPrinter *prt, const LotList &lots, const QList<uint> &pages, double scaleFactor,
                    uint *maxPageCount, double *maxWidth);

private:
    Document *           m_document;  // ref counted
    DocumentModel *      m_model;     // owned by m_document
    TableView *          m_table;
    HeaderView *         m_header;
    ColumnChangeWatcher *m_ccw = nullptr;
    QMenu *              m_contextMenu = nullptr;
    DocumentDelegate *   m_delegate = nullptr;
    int                  m_hoveredRow = -1;
    int                  m_hoveredCol = -1;

    QSizeGrip *          m_sizeGrip;
    QFrame *             m_blockOverlay;
    QProgressBar *       m_blockProgress;
    QLabel *             m_blockTitle;
    QToolButton *        m_blockCancel;

    int                  m_latest_row;
    QTimer *             m_latest_timer;
    QLabel *             m_addedDrawerNote = nullptr;
    QTimer *             m_addedDrawerNoteTimer = nullptr;
    quint64              m_addedDrawerSequence = 0;

    QObject *            m_actionConnectionContext = nullptr;
    double               m_rowHeightFactor = 1.;

    ActionManager::ActionTable m_actionTable;

    QString              m_activeDrawer;
    QStringList          m_knownDrawers;
    bool                 m_drawerClearedByUser = false; // blocks the auto-restore from the lots
    std::optional<QString> m_drawerFilter;
    bool                 m_groupControlBarHidden = false;
    bool                 m_cockpitMode = false;
    QByteArray           m_savedClassicColumnState;
    bool                 m_largeThumbs = false;
    double               m_cockpitZoomFactor = 1.0;
    int                  m_cockpitTextSizePt = 10;
    bool                 m_autoPriceEnabled = true;
    BrickLink::Time      m_autoPriceTime = BrickLink::Time::PastSix;
    BrickLink::Price     m_autoPriceType = BrickLink::Price::Average;
    AutoPriceConditionMode m_autoPriceConditionMode = AutoPriceConditionMode::MatchLot;
    bool                 m_drawerModeEnabled = true;
    bool                 m_remarkLockEnabled = false;
    bool                 m_autoApplyColorEnabled = false;
    static inline DrawerScannerFactory s_drawerScannerFactory;
    static inline DrawerApplier s_drawerApplier;
    bool                 m_colorLockEnabled = false;
    QHash<BrickLink::Lot *, BrickLink::Lot *> m_minifigInsertAfter;
    struct PartOutLot {
        BrickLink::Lot *lot = nullptr;
        int addedQuantity = 0; // more pieces can get merged into the lot afterwards
    };
    QHash<BrickLink::Lot *, QVector<PartOutLot>> m_partOutAddedLots;
    const BrickLink::Color *m_lockedColor = nullptr;
    struct LastPhoneScan {
        BrickLink::Lot *lot = nullptr;        // the new lot, or the one that was split off later
        BrickLink::Lot *mergedInto = nullptr; // the existing lot, if the scan was merged
        int mergedQuantity = 0;               // scanned pieces in mergedInto
        int mergedTotal = 0;                  // quantity of mergedInto right after the scan
    };
    LastPhoneScan        m_lastPhoneScan;
    QSet<const BrickLink::Lot *> m_manualPriceLots;
    // All prices that were set automatically: undo and redo can bring back an older one
    QHash<const BrickLink::Lot *, QVector<double>> m_autoPrices;
    // The last known state of each lot, because dataChanged() doesn't tell which ones really changed
    struct PriceState {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        BrickLink::Condition condition = BrickLink::Condition::New;
        double price = 0;
        int changedBy = -1; // position of the undo command that asked for a (new) price

        bool hasSameKey(const PriceState &other) const
        {
            return (item == other.item) && (color == other.color) && (condition == other.condition);
        }
    };
    QHash<const BrickLink::Lot *, PriceState> m_priceStates;
    QString              m_priceStatesCurrency;
    struct ResolvedAutoPrice {
        PriceState pricedFor;
        QString currency;
        double unitPrice = 0;
        bool allowOverwriteAuto = false;
    };
    QHash<BrickLink::Lot *, ResolvedAutoPrice> m_resolvedAutoPrices;
    QTimer *             m_autoPriceTimer = nullptr;
    static PriceState priceStateOf(const BrickLink::Lot *lot);
    bool isAutoPrice(const BrickLink::Lot *lot, double price) const;
    void trackPriceChanges();
    void pushResolvedAutoPrices();
    struct PendingAutoPrice {
        std::shared_ptr<BrickLink::PriceGuide> pg;
        BrickLink::Lot *lot = nullptr;
        bool allowOverwriteAuto = false;
    };
    QVector<PendingAutoPrice> m_pendingAutoPrice;
    QMetaObject::Connection m_pgCacheConn;
    AutoPriceResolver    m_autoPriceResolverForTesting;
    const BrickLink::Lot *m_expandedMinifigLot = nullptr;
    QPointer<QFrame>     m_minifigBreakdownPanel;
    void repositionMinifigBreakdownPanel();
    void applyResolvedAutoPrice(BrickLink::Lot *lot, double unitPrice, bool allowOverwriteAuto);
    QFont                m_savedClassicTableFont;
    bool                 m_hasSavedClassicFont = false;
    const BrickLink::Lot *m_lastAltPopupLot = nullptr;
    QElapsedTimer        m_lastAltPopupClosed;
    QFrame *             m_flashOverlay = nullptr;
    QTimer *             m_flashTimer = nullptr;
    BrickLink::Lot *     m_flashLot = nullptr;
    int                  m_flashStep = 0;
    QHash<const BrickLink::Lot *, LotScanMeta> m_lotScanMeta;
    QVector<DeletedRowScan> m_deletedRowScans; // per-session archive so Ctrl+Z restores scan data
    int m_pendingDeleteRow = -1;
    void noteSelectionBeforeLayoutChange();
    QSet<const BrickLink::Lot *> m_lotsBeforeLayoutChange;
    int m_pendingDeleteRowCandidate = -1;
    void selectRowAfterDelete();
    BrickLink::Lot *     m_lastAddedLot = nullptr;
    int                  m_lastAddMergedQuantity = 0;
    bool                 m_allowEmptyDrawer = false;
    bool                 m_interactiveEmptyDrawerPrompt = true;
    GroupBy              m_groupBy = GroupBy::None;
    QSet<QString>        m_collapsedGroups;
    QStringList          m_groupOrder;

    QFrame *             m_groupControlBar = nullptr;
    QLabel *             m_groupByLabel = nullptr;
    QComboBox *          m_groupCombo = nullptr;
    QToolButton *        m_expandAllBtn = nullptr;
    QToolButton *        m_collapseAllBtn = nullptr;
    QLabel *             m_groupSummaryLabel = nullptr;
    QScrollArea *        m_groupListScroll = nullptr;
    QWidget *            m_groupListContainer = nullptr;
    QVBoxLayout *        m_groupListLayout = nullptr;
};

class CockpitColorPickerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CockpitColorPickerWidget(QWidget *parent = nullptr);
    ~CockpitColorPickerWidget() override;

    void setTarget(View *view, BrickLink::Lot *lot);
    void setDetachedTarget(View *view, const BrickLink::Item *item, const BrickLink::Color *color,
                           const QImage &photo, std::function<void(const BrickLink::Color *)> chosen);
    void setCloseOnPick(bool closeOnPick);
    void scrollToCurrentColor();
    void handleTypeToFilter(const QString &text);
    void focusColorSearch();
    bool applyPhotoMatchIndex(int index);
    void refreshSmartSections();
    void setHorizontalMode(bool horizontal);
    bool isHorizontalMode() const;
    void applyPanelTheme();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void changeEvent(QEvent *event) override;

signals:
    void colorPicked(const BrickLink::Color *color);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
