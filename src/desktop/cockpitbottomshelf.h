// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QImage>
#include <QPointer>
#include <QVector>

#include "bricklink/item.h"
#include "bricklink/color.h"
#include "desktop/catalogsidebarwidget.h"
#include "desktop/databaseresetguard.h"

QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QHBoxLayout)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QStackedWidget)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QVBoxLayout)

class FlowLayout;
class View;
namespace BrickLink { class Lot; }

class CockpitBottomShelfWidget : public QFrame
{
    Q_OBJECT
public:
    enum Mode {
        ModeSetFig = 0,
        ModeFigRebuilder = 1,
        ModeVariants = 2,
        ModeRecentScans = 3,
        ModeDrawers = 4,
        ModeColors = 5,
    };

    struct RecentScanEntry {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        QImage photo;
        double confidence = 0.0;
        BrickLink::Lot *lot = nullptr;
        bool fromCamera = true;
    };

    explicit CockpitBottomShelfWidget(QWidget *parent = nullptr);

    void attachView(View *view);
    void setActiveLot(BrickLink::Lot *lot);
    void setContextItem(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
    void recordRecentScan(const RecentScanEntry &entry);
    void recordManualRecent(const BrickLink::Item *item, const BrickLink::Color *color);
    void loadManualRecentHistory();
    void refreshAll();
    void applyTheme();

    void setMode(Mode mode);
    Mode mode() const { return m_mode; }

    CatalogSidebarWidget *setExplorerCatalog() const { return m_setCatalog; }
    int figRebuilderCardCount() const { return m_figCardCount; }
    int variantCardCount() const { return m_variantCardCount; }
    int recentScanCount() const { return int(m_recentScans.size()); }
    const QVector<RecentScanEntry> &recentScans() const { return m_recentScans; }
    const BrickLink::Item *contextItem() const { return m_contextItem; }
    const BrickLink::Color *contextColor() const { return m_contextColor; }
    int drawerChipCount() const { return m_drawerChipCount; }
    int colorChipCount() const { return m_colorChipCount; }

signals:
    void itemQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color, int quantity);
    void addInventoryEntriesRequested(const QVector<CatalogSidebarModel::SetPartEntry> &entries,
                                      bool replaceSelectedSet,
                                      const BrickLink::Item *sourceSet);
    void variantSwapRequested(BrickLink::Lot *lot, const BrickLink::Item *newItem);
    void drawerSelected(const QString &drawerName);
    void itemDroppedOnDrawer(const BrickLink::Item *item, const BrickLink::Color *color, const QString &drawerName);
    void colorPickedForLot(BrickLink::Lot *lot, const BrickLink::Color *color);
    void selectLotRequested(BrickLink::Lot *lot);
    void deleteLotRequested(BrickLink::Lot *lot);
    void undoRequested();
    void recentScansChanged();
    void contextChanged();

protected:
    void changeEvent(QEvent *e) override;

private:
    void rebuildFigRebuilder();
    void rebuildVariants();
    void rebuildRecentScans();
    void rebuildDrawers();
    void rebuildColors();
    void rebuildSetPicks();
    QScrollArea *makeHorizontalStrip(const QString &objName, QWidget **outContainer, QHBoxLayout **outLayout);
    void clearLayout(QLayout *lay);
    QPixmap itemThumb(const BrickLink::Item *item, const BrickLink::Color *color, int px) const;

    QPointer<View> m_view;
    BrickLink::Lot *m_activeLot = nullptr;
    const BrickLink::Item *m_contextItem = nullptr;
    const BrickLink::Color *m_contextColor = nullptr;
    bool m_contextFromLot = false; // the context has to go away with the selection
    Mode m_mode = ModeSetFig;
    bool m_applyingTheme = false;

    QButtonGroup *m_tabGroup = nullptr;
    QToolButton *m_tabSetFig = nullptr;
    QToolButton *m_tabFigRebuilder = nullptr;
    QToolButton *m_tabVariants = nullptr;
    QToolButton *m_tabRecentScans = nullptr;
    QToolButton *m_tabDrawers = nullptr;
    QToolButton *m_tabColors = nullptr;
    QLabel *m_statusLabel = nullptr;

    QStackedWidget *m_stack = nullptr;
    CatalogSidebarWidget *m_setCatalog = nullptr;
    QLabel *m_setEmptyLabel = nullptr;
    QWidget *m_setPickPage = nullptr;
    QHBoxLayout *m_setPickLayout = nullptr;
    QStackedWidget *m_setSubStack = nullptr;

    QWidget *m_figContainer = nullptr;
    QHBoxLayout *m_figLayout = nullptr;
    int m_figCardCount = 0;

    QWidget *m_varContainer = nullptr;
    QHBoxLayout *m_varLayout = nullptr;
    int m_variantCardCount = 0;

    QWidget *m_scansContainer = nullptr;
    QLayout *m_scansLayout = nullptr;
    QVector<RecentScanEntry> m_recentScans;
    int m_recentFilter = 0; // 0 all, 1 camera, 2 added
    char m_recentType = 0; // 0 all, P parts, M minifigs, S sets
    bool m_recentPhotoOnly = false;

    QWidget *m_drawersContainer = nullptr;
    QHBoxLayout *m_drawersLayout = nullptr;
    int m_drawerChipCount = 0;

    QWidget *m_colorsContainer = nullptr;
    FlowLayout *m_colorsLayout = nullptr;
    int m_colorChipCount = 0;

    // Database updates: no Item, Color or Lot pointer may survive those
    bool isDatabaseResetting() const;
    void dropDatabasePointers();
    void restoreDatabasePointers();

    struct SavedScan {
        SavedItem item;
        SavedColor color;
        RecentScanEntry entry;
    };
    SavedItem m_savedContextItem;
    SavedColor m_savedContextColor;
    QVector<SavedScan> m_savedScans;
    DatabaseResetGuard *m_resetGuard = nullptr;
};

class CockpitRecentScansPanel : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitRecentScansPanel(QWidget *parent = nullptr);
    void setScans(const QVector<CockpitBottomShelfWidget::RecentScanEntry> &scans);

signals:
    void selectLotRequested(BrickLink::Lot *lot);

private:
    void rebuild();
    QVBoxLayout *m_list = nullptr;
    QWidget *m_container = nullptr;
    QVector<CockpitBottomShelfWidget::RecentScanEntry> m_scans;
    int m_filter = 0; // 0 all, 1 camera, 2 added
    char m_typeFilter = 0;
    bool m_photoOnly = false;
    QLayout *m_cards = nullptr;
    QHBoxLayout *m_filters = nullptr;
};

class CockpitFigRebuilderPanel : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitFigRebuilderPanel(QWidget *parent = nullptr);
    void setContext(const BrickLink::Item *item, const BrickLink::Color *color);

signals:
    void itemQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color, int quantity);
    void showFigPartsRequested(const BrickLink::Item *fig);

private:
    void rebuild();
    QWidget *m_container = nullptr;
    QVBoxLayout *m_list = nullptr;
    const BrickLink::Item *m_item = nullptr;
    const BrickLink::Color *m_color = nullptr;
};

class CockpitSetFigPanel : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitSetFigPanel(QWidget *parent = nullptr);
    void setContext(const BrickLink::Item *item, const BrickLink::Color *color);
    void openSetOrFig(const BrickLink::Item *item);

signals:
    void itemQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color, int quantity);
    void addInventoryEntriesRequested(const QVector<CatalogSidebarModel::SetPartEntry> &entries,
                                      bool replaceSelectedSet,
                                      const BrickLink::Item *sourceSet);

private:
    void rebuildPicks();
    QStackedWidget *m_stack = nullptr;
    QLabel *m_empty = nullptr;
    QWidget *m_pickHost = nullptr;
    QVBoxLayout *m_pickLayout = nullptr;
    CatalogSidebarWidget *m_catalog = nullptr;
    const BrickLink::Item *m_item = nullptr;
    const BrickLink::Color *m_color = nullptr;
};
