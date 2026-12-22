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
    };

    explicit CockpitBottomShelfWidget(QWidget *parent = nullptr);

    void attachView(View *view);
    void setActiveLot(BrickLink::Lot *lot);
    void setContextItem(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
    void recordRecentScan(const RecentScanEntry &entry);
    void refreshAll();
    void applyTheme();

    void setMode(Mode mode);
    Mode mode() const { return m_mode; }

    CatalogSidebarWidget *setExplorerCatalog() const { return m_setCatalog; }
    int figRebuilderCardCount() const { return m_figCardCount; }
    int variantCardCount() const { return m_variantCardCount; }
    int recentScanCount() const { return int(m_recentScans.size()); }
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

protected:
    void changeEvent(QEvent *e) override;

private:
    void rebuildFigRebuilder();
    void rebuildVariants();
    void rebuildRecentScans();
    void rebuildDrawers();
    void rebuildColors();
    QScrollArea *makeHorizontalStrip(const QString &objName, QWidget **outContainer, QHBoxLayout **outLayout);
    void clearLayout(QHBoxLayout *lay);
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
    QStackedWidget *m_setSubStack = nullptr;

    QWidget *m_figContainer = nullptr;
    QHBoxLayout *m_figLayout = nullptr;
    int m_figCardCount = 0;

    QWidget *m_varContainer = nullptr;
    QHBoxLayout *m_varLayout = nullptr;
    int m_variantCardCount = 0;

    QWidget *m_scansContainer = nullptr;
    QHBoxLayout *m_scansLayout = nullptr;
    QVector<RecentScanEntry> m_recentScans;

    QWidget *m_drawersContainer = nullptr;
    QHBoxLayout *m_drawersLayout = nullptr;
    int m_drawerChipCount = 0;

    QWidget *m_colorsContainer = nullptr;
    QHBoxLayout *m_colorsLayout = nullptr;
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
