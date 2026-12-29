// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QMainWindow>
#include <QMap>
#include <QAction>
#include <QStringList>
#include <QPointer>
#include <QVariantMap>

#include <QCoro/QCoroTask>

#include "bricklink/global.h"

QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QWidgetAction)
QT_FORWARD_DECLARE_CLASS(QSizeGrip)
QT_FORWARD_DECLARE_CLASS(QSplitter)
QT_FORWARD_DECLARE_CLASS(QStackedLayout)
QT_FORWARD_DECLARE_CLASS(QStringListModel)

class HistoryLineEdit;
class Workspace;
class ProgressCircle;
class View;
class Document;
class UndoGroup;
class TaskInfoWidget;
class TaskPriceGuideWidget;
class TaskLinksWidget;
class TaskInventoryWidget;
class ComesInDragDropFilter;
class DocumentModel;
class AddItemDialog;
class QuickAddBar;
class MultiPartScannerDialog;
class DrawerRailWidget;
class CockpitTopBar;
class CockpitColorPickerWidget;
QT_FORWARD_DECLARE_CLASS(QShortcut)
class CockpitHelpController;
class CockpitBottomShelfWidget;
class CockpitRecentScansPanel;
class CockpitFigRebuilderPanel;
class CockpitSetFigPanel;
class CockpitInspectorWidget;
class CockpitTableActionStrip;
class ScriptManager;
class ImportInventoryDialog;
class ImportOrderDialog;
class ImportCartDialog;
class ImportWantedListDialog;
class CheckForUpdates;
class CheckForUpdatesDialog;
class Announcements;
class DeveloperConsole;
class ViewPane;
class LoadColumnLayoutMenuAdapter;
class WelcomeWidget;


class MainWindow : public QMainWindow
{
    Q_OBJECT
private:
    MainWindow(QWidget *parent = nullptr);
    static MainWindow *s_inst;

public:
    ~MainWindow() override;
    static MainWindow *inst();

    void show();
    QCoro::Task<> shutdown();

    void closeAllDialogs();
    View *activeView() const;
    void setActiveView(View *view);

    QMenu *createPopupMenu() override;

    void showAddItemDialog(const BrickLink::Item *item = nullptr,
                            const BrickLink::Color *color = nullptr);
    void showMultiPartScannerDialog();

    QuickAddBar *quickAddBar() const { return m_quickAddBar; }
    QDockWidget *addItemsDock() const { return m_add_dock; }
    AddItemDialog *addItemDialog() const;
    const QVector<QDockWidget *> &dockWidgets() const { return m_dock_widgets; }
    QDockWidget *multiPartScanDock() const { return m_multipart_dock; }
    MultiPartScannerDialog *multiPartScannerDialog() const;

    void setSortingCockpitMode(bool enabled);
    void showDefaultCockpitScanner();
    void updateCockpitEmptyHint();
    bool isSortingCockpitMode() const { return m_sortingCockpitMode; }
    void clampToAvailableScreenGeometry();
    enum class CockpitLayoutPreset {
        FastSort = 0,
        CompactSplit = 1,
        Full = 2,
        PhoneSortingMinimal = 3,
        DeskWebcamCatalog = 4,
        PartOutColorCleanup = 5,
        FlatCatalogNoDrawers = 6,
        WideVisualCatalog = 7,
        BottomShelfStudio = 8,
    };

    DrawerRailWidget *drawerRail() const { return m_drawerRail; }
    CockpitTopBar *cockpitTopBar() const { return m_cockpitTopBar; }
    CockpitTableActionStrip *cockpitTableActionStrip() const { return m_tableActionStrip; }
    CockpitInspectorWidget *cockpitInspector() const { return m_cockpitInspector; }
    QDockWidget *cockpitColorsDock() const { return m_dockColors; }
    QDockWidget *cockpitWebcamDock() const { return m_dockWebcam; }
    QDockWidget *cockpitScannerDock() const { return m_dockScanner; }
    QDockWidget *cockpitShutterDock() const { return m_dockShutter; }
    QDockWidget *cockpitBottomShelfDock() const { return m_dockBottomShelf; }
    CockpitBottomShelfWidget *cockpitBottomShelfWidget() const { return m_bottomShelf; }
    CockpitHelpController *cockpitHelpController() const { return m_cockpitHelp; }
    CockpitColorPickerWidget *cockpitColorPickerWidget() const { return m_colorPickerWidget; }
    QMainWindow *cockpitMainWindow() const { return m_cockpitMainWindow; }
    QVector<QDockWidget *> cockpitDocks() const { return m_cockpitDocks; }
    QDockWidget *cockpitDock(const QString &objectName) const;

    void applyCockpitLayoutPreset(CockpitLayoutPreset preset);
    void saveCustomCockpitLayout();
    bool restoreCustomCockpitLayout();
    void saveNamedCockpitLayout(const QString &name);
    bool applyNamedCockpitLayout(const QString &name);
    void deleteNamedCockpitLayout(const QString &name);
    QStringList savedCockpitLayoutNames() const;

    // v2.9: Portable .bslayout.json export/import & community feedback links
    QByteArray exportCockpitLayoutJson(const QString &name = {},
                                       const QString &author = {},
                                       const QString &description = {},
                                       const QStringList &tags = {}) const;
    bool importCockpitLayoutJson(const QByteArray &jsonBytes,
                                 QString *errorMsg = nullptr,
                                 bool saveAsNamed = false);
    QString bottomShelfModeKey() const;
    void setBottomShelfModeByKey(const QString &key);
    static QUrl feedbackBugReportUrl();
    static QUrl feedbackDiscussionsUrl();
    static QUrl feedbackEmailUrl();
    static QString feedbackEmailAddress();
    static QUrl layoutsHubUrl();

    void setCockpitQuickAddExpanded(bool expanded);
    bool isCockpitQuickAddExpanded() const { return m_cockpitQuickAddExpanded; }

public slots:
    void blockUpdate(bool blocked);
    void titleUpdate();

signals:
    void shown();
    void documentActivated(Document *);

protected slots:
    void languageChange();

private slots:
    void connectView(View *w);
    void transferProgressUpdate(int p, int t);

    void showSettings(const QString &page = { });
    void show3DSettings();
    QCoro::Task<> saveAllDocuments();

    void goHome(bool home);
    void repositionHomeWidget();
    void enforceModeChrome();

protected:
   void dragEnterEvent(QDragEnterEvent *e) override;
   void dropEvent(QDropEvent *e) override;
   void changeEvent(QEvent *e) override;
   void closeEvent(QCloseEvent *e) override;
   void resizeEvent(QResizeEvent *e) override;

public:
    QList<QAction *> contextMenuActions() const;
    QStringList toolBarActionNames() const;
    QStringList defaultToolBarActionNames() const;

private:
    void createCentralWidget();
    void setupScripts();
    void createActions();
    QMenu *setupMenu(const QByteArray &, const QVector<QByteArray> &);
    void setupMenuBar();
    bool setupToolBar();
    void setupDockWidgets();
    QDockWidget *createDock(QWidget *widget, const char *name);
    void setActiveViewPane(ViewPane *newActive);
    ViewPane *createViewPane(Document *activeDocument, QWidget *window);

    Workspace *m_workspace;
    QList<QAction *> m_extensionContextActions;

    ProgressCircle *m_progress;
    QWidgetAction *m_progressAction;
#if defined(BS_MCP_SERVER)
    QAction *m_mcpStatusAction = nullptr;
#endif
    QToolBar *m_toolbar;
    QMenu *m_extrasMenu;
    LoadColumnLayoutMenuAdapter *m_loadColumnLayoutMenu;
    QVector<QDockWidget *> m_dock_widgets;
    QDockWidget *m_add_dock = nullptr;
    QPointer<AddItemDialog> m_add_dialog;
    QuickAddBar *m_quickAddBar = nullptr;
    bool m_quickAddBarUserVisible = true;
    bool m_sortingCockpitMode = false;
    bool m_cockpitInspectorVisible = true;
    bool m_savedClassicToolbarVisible = true;
    bool m_savedClassicQuickAddVisible = true;
    QByteArray m_savedClassicState;
    QMainWindow *m_cockpitMainWindow = nullptr;
    CockpitTopBar *m_cockpitTopBar = nullptr;
    CockpitTableActionStrip *m_tableActionStrip = nullptr;
    DrawerRailWidget *m_drawerRail = nullptr;
    CockpitInspectorWidget *m_cockpitInspector = nullptr;
    QDockWidget *m_dockDrawers = nullptr;
    QDockWidget *m_dockScanner = nullptr;
    QDockWidget *m_dockShutter = nullptr;
    QDockWidget *m_dockBottomShelf = nullptr;
    CockpitBottomShelfWidget *m_bottomShelf = nullptr;
    CockpitRecentScansPanel *m_recentScansPanel = nullptr;
    QDockWidget *m_dockRecentScans = nullptr;
    CockpitFigRebuilderPanel *m_figRebuilderPanel = nullptr;
    QDockWidget *m_dockFigRebuilder = nullptr;
    CockpitSetFigPanel *m_setFigPanel = nullptr;
    QDockWidget *m_dockSetFig = nullptr;
    QDockWidget *m_dockViewer3D = nullptr;
    QDockWidget *m_dockVariants = nullptr;
    QDockWidget *m_dockAnalytics = nullptr;
    QDockWidget *m_dockCatalog = nullptr;
    QDockWidget *m_dockComesIn = nullptr;
    TaskInventoryWidget *m_cockpitComesInWidget = nullptr;
    ComesInDragDropFilter *m_comesInDragDrop = nullptr;
    QDockWidget *m_dockColors = nullptr;
    QDockWidget *m_dockWebcam = nullptr;
    CockpitColorPickerWidget *m_colorPickerWidget = nullptr;
    QVector<QMetaObject::Connection> m_colorPickerViewConns;
    QVector<QDockWidget *> m_cockpitDocks;
    QMenu *m_cockpitPanelsMenu = nullptr;
    QMenu *m_cockpitMenuBarPanels = nullptr;
    QLabel *m_cockpitEmptyHint = nullptr;
    QLabel *m_cockpitHomeHint = nullptr;
    QAction *m_cockpitDrawerModeAct = nullptr;
    QAction *m_cockpitRemarkLockAct = nullptr;
    QAction *m_cockpitAutoColorAct = nullptr;
    QAction *m_cockpitSoundsAct = nullptr;
    QMenu *m_cockpitLayoutsMenu = nullptr;
    QMenu *m_cockpitOptionsMenu = nullptr;
    CockpitHelpController *m_cockpitHelp = nullptr;
    QShortcut *m_shutterShortcut = nullptr;
    void updateCockpitDockOrientation(QDockWidget *dock);
    void rebuildCockpitLayoutsMenu();
    QVariantMap captureCockpitLayout() const;
    bool restoreCockpitLayoutData(const QVariantMap &layoutData);
    void finishSavingCockpitLayout(const QString &name, bool saved = true);
    void applyDefaultCockpitLayoutPreset(CockpitLayoutPreset preset);
    bool m_cockpitQuickAddExpanded = false;
    QPointer<MultiPartScannerDialog> m_multipart_dialog;
    QDockWidget *m_multipart_dock = nullptr;
    QPointer<ImportInventoryDialog> m_importinventory_dialog;
    QPointer<ImportOrderDialog> m_importorder_dialog;
    QPointer<ImportCartDialog> m_importcart_dialog;
    QPointer<ImportWantedListDialog> m_importwanted_dialog;
    QPointer<CheckForUpdatesDialog> m_checkForUpdatesDialog;
    QPointer<Announcements> m_announcements;

    QAction *m_goHome = nullptr;

    QPointer<View> m_activeView;
    QPointer<ViewPane> m_activeViewPane;
    QMultiHash<QWidget *, ViewPane *> m_allViewPanes;

    WelcomeWidget *m_welcomeWidget;
    QStringListModel *m_favoriteFilters;
    QByteArray m_defaultDockState;

    friend class DocumentDelegate;
    friend class TestInlineAdd;
};
