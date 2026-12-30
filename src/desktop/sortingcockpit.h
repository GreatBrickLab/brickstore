#include <functional>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <memory>

#include <QFrame>
#include <QHash>
#include <QImage>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "bricklink/global.h"
#include "scanner/core.h"
#include "desktop/databaseresetguard.h"
#include "desktop/view.h"

QT_FORWARD_DECLARE_CLASS(QBoxLayout)
QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QKeySequenceEdit)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QHBoxLayout)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QListWidget)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QSpinBox)
QT_FORWARD_DECLARE_CLASS(QStackedWidget)
QT_FORWARD_DECLARE_CLASS(QVideoSink)
class CatalogSidebarWidget;
class PictureWidget;
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QVideoFrame)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QVBoxLayout)

#if defined(BS_HAS_QT_MULTIMEDIA)
QT_FORWARD_DECLARE_CLASS(QCamera)
QT_FORWARD_DECLARE_CLASS(QImageCapture)
QT_FORWARD_DECLARE_CLASS(QMediaCaptureSession)
QT_FORWARD_DECLARE_CLASS(QMediaDevices)
QT_FORWARD_DECLARE_CLASS(QSlider)
class WebcamPreviewWidget;
#endif

class DocumentModel;
class QuickAddBar;
class View;

struct CockpitAnalytics
{
    struct DrawerStat {
        QString key;         // "__EMPTY__" for no drawer, else trimmed remarks
        QString label;       // "(No Drawer)" or drawer code
        int lots = 0;
        int pieces = 0;
        double weightGrams = 0.0;
        double value = 0.0;
        int unpricedLots = 0;
    };

    struct SplitLotWarning {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        QStringList drawers;
        int totalPieces = 0;
    };

    int totalLots = 0;
    int totalPieces = 0;
    double totalWeightGrams = 0.0;
    double totalValue = 0.0;
    int unpricedLots = 0;
    QVector<DrawerStat> drawers;
    QVector<SplitLotWarning> splitLots;

    double totalWeightOz() const { return totalWeightGrams / 28.349523125; }

    static CockpitAnalytics compute(const DocumentModel *model, const QString &activeDrawer = {}, const QStringList &knownDrawers = {});
};

class DrawerRailWidget : public QFrame
{
    Q_OBJECT
public:
    explicit DrawerRailWidget(QWidget *parent = nullptr);

    void attach(View *view);
    void refresh();
    void scheduleRefresh();
    void applyTheme();
    void setHorizontalMode(bool horizontal);
    bool isHorizontalMode() const { return m_horizontalMode; }

    QPushButton *newDrawerButton() const { return m_newDrawerBtn; }
    QPushButton *drawerRowButton(const QString &drawerKey) const;

signals:
    void newDrawerRequested();
    void partDroppedOnDrawer(const BrickLink::Item *item, const BrickLink::Color *color,
                             const QString &drawerKey);

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void disconnectModel();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QVector<QMetaObject::Connection> m_modelConns;
    bool m_refreshPending = false;
    bool m_applyingTheme = false;
    int m_lastThemeDark = -1;

    QFrame *m_activeCard = nullptr;
    QLabel *m_activeDrawerPill = nullptr;
    QLabel *m_activeDrawerCount = nullptr;
    QPushButton *m_newDrawerBtn = nullptr;

    QBoxLayout *m_rootLayout = nullptr;
    QLabel *m_listHeader = nullptr;
    QLabel *m_dropHint = nullptr;
    QScrollArea *m_listScroll = nullptr;
    QWidget *m_listContainer = nullptr;
    QBoxLayout *m_listLayout = nullptr;
    bool m_horizontalMode = false;
    QHash<QString, QPushButton *> m_drawerButtons;
};

class CockpitTopBar : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitTopBar(QWidget *parent = nullptr);

    void attach(View *view, QuickAddBar *quickAddBar);
    void refreshSummary();
    void scheduleRefreshSummary();
    void applyTheme();
    void setInspectorOpen(bool open);
    void setQuickAddExpanded(bool expanded);
    bool isQuickAddExpanded() const;

    void showPhoneQrPopover();
    void dismissPhoneQrPopover();

    QToolButton *quickAddToggleButton() const { return m_quickAddToggleBtn; }
    QToolButton *columnsButton() const { return m_columnsBtn; }
    QToolButton *phoneQrButton() const { return m_phoneQrBtn; }
    QToolButton *autoAddButton() const { return m_autoAddBtn; }
    QToolButton *layoutsButton() const { return m_layoutsBtn; }
    QToolButton *panelsButton() const { return m_panelsBtn; }
    QToolButton *optionsButton() const { return m_optionsBtn; }
    QToolButton *helpButton() const { return m_helpBtn; }
    QToolButton *inspectorButton() const { return m_inspectorBtn; }
    QToolButton *classicViewButton() const { return m_classicViewBtn; }
    QFrame *welcomeStrip() const { return m_welcomeStrip; }
    QFrame *phoneQrPopover() const { return m_phoneQrPopover; }
    void dismissWelcomeStrip();
    bool isWelcomeStripDismissed() const;
    void setHelpModeActive(bool active);

    static QString windowsFirewallRuleCommand(const QString &exePath);
    // Full elevated cmd.exe argument string: delete any old rule, then add the Private rule.
    static QString windowsFirewallElevatedArguments(const QString &exePath);
    // Launches the elevated (UAC) firewall command asynchronously. Safe on every platform
    // (no-op outside Windows) and never touches the Phone QR popup.
    void requestWindowsFirewallRule();
    int firewallLaunchCount() const { return m_firewallLaunchCount; }
    void setFirewallLauncherForTest(std::function<void(const QString &)> launcher)
    { m_firewallLauncherForTest = std::move(launcher); }
    static bool isLightPalette(const QPalette &pal);

signals:
    void quickAddToggled(bool expanded);
    void inspectorToggled(bool open);
    void helpModeToggled(bool active);
    void startTourRequested();
    void classicViewRequested();

protected:
    void changeEvent(QEvent *e) override;

private:
    void disconnectModel();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QPointer<QuickAddBar> m_quickAddBar;
    QVector<QMetaObject::Connection> m_modelConns;
    bool m_summaryPending = false;
    bool m_applyingTheme = false;
    int m_lastThemeDark = -1;

    QFrame *m_headerBar = nullptr;
    QFrame *m_welcomeStrip = nullptr;
    QLabel *m_brandBadge = nullptr;
    QLineEdit *m_docTitleEdit = nullptr;
    QToolButton *m_quickAddToggleBtn = nullptr;
    QToolButton *m_columnsBtn = nullptr;
    QToolButton *m_phoneQrBtn = nullptr;
    QToolButton *m_autoAddBtn = nullptr;
    QPointer<QFrame> m_phoneQrPopover;
    int m_firewallLaunchCount = 0;
    std::function<void(const QString &)> m_firewallLauncherForTest;
    QLabel *m_summaryPill = nullptr;
    QToolButton *m_layoutsBtn = nullptr;
    QToolButton *m_panelsBtn = nullptr;
    QToolButton *m_optionsBtn = nullptr;
    QToolButton *m_helpBtn = nullptr;
    QToolButton *m_inspectorBtn = nullptr;
    QToolButton *m_classicViewBtn = nullptr;
};

class CockpitTableActionStrip : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitTableActionStrip(QWidget *parent = nullptr);

    void attach(View *view, QuickAddBar *quickAddBar);
    void applyTheme();
    void refreshState();
    BrickLink::Condition stickyCondition() const { return m_stickyCondition; }
    void setStickyCondition(BrickLink::Condition cond);
    void showFlashBadge(const QString &text);
    void refreshColorLockBar();
    void openDrawerPopup();

    QLabel *drawerChipLabel() const { return m_drawerChip; }
    QToolButton *conditionButton() const { return m_condBtn; }
    QToolButton *autoPriceButton() const { return m_autoPriceBtn; }
    QToolButton *muteButton() const { return m_muteBtn; }
    QSlider *zoomSlider() const { return m_zoomSlider; }
    QSlider *textSizeSlider() const { return m_textSizeSlider; }
    QLabel *flashBadgeLabel() const { return m_flashBadge; }

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void disconnectModel();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QPointer<QuickAddBar> m_quickAddBar;
    QVector<QMetaObject::Connection> m_modelConns;
    bool m_applyingTheme = false;
    int m_lastThemeDark = -1;
    BrickLink::Condition m_stickyCondition = BrickLink::Condition::Used;

    QLabel *m_drawerChip = nullptr;
    QToolButton *m_condBtn = nullptr;
    QToolButton *m_autoPriceBtn = nullptr;
    QToolButton *m_muteBtn = nullptr;
    QSlider *m_zoomSlider = nullptr;
    QLabel *m_zoomValueLabel = nullptr;
    QSlider *m_textSizeSlider = nullptr;
    QLabel *m_textSizeValueLabel = nullptr;
    QLabel *m_flashBadge = nullptr;
    QFrame *m_colorLockBar = nullptr;
    QLabel *m_colorLockLabel = nullptr;
    QToolButton *m_colorLockUnlock = nullptr;
    QToolButton *m_colorLockDismiss = nullptr;
    bool m_colorLockDismissed = false;
    QTimer *m_flashBadgeTimer = nullptr;
};

class CockpitShutterWidget : public QWidget
{
    Q_OBJECT
public:
    enum Status {
        Idle = 0,
        Live = 1,
        Scanning = 2,
    };

    explicit CockpitShutterWidget(QWidget *parent = nullptr);

    void setLiveFrame(const QImage &frame);
    void setStatus(Status status, const QString &text = {});
    void triggerFlash();
    Status status() const { return m_status; }

    QKeySequence hotkey() const { return m_hotkey; }
    void setHotkey(const QKeySequence &seq, bool persist = true);
    QToolButton *hotkeyButton() const { return m_hotkeyBtn; }
    void openHotkeyPopover();

    // v2.9 Camera switcher pill (top-left, never triggers snap)
    void setAvailableCameras(const QVector<QPair<QByteArray, QString>> &cameras, const QByteArray &activeId);
    QByteArray activeCameraId() const { return m_activeCameraId; }
    const QVector<QPair<QByteArray, QString>> &availableCameras() const { return m_cameras; }
    QToolButton *cameraButton() const { return m_cameraBtn; }
    QMenu *cameraMenu() const { return m_cameraMenu; }

signals:
    void snapRequested();
    void hotkeyChanged(const QKeySequence &seq);
    void cameraSelected(const QByteArray &deviceId);
    void stopCameraRequested();
    void showFullScannerRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void updateHotkeyBadge();
    void updateCameraBadge();
    void rebuildCameraMenu();

    QImage m_liveFrame;
    Status m_status = Idle;
    QString m_statusText;
    bool m_hovered = false;
    bool m_flashing = false;
    QTimer *m_flashTimer = nullptr;
    QKeySequence m_hotkey;
    QToolButton *m_hotkeyBtn = nullptr;
    QFrame *m_hotkeyPopover = nullptr;
    QKeySequenceEdit *m_hotkeyEdit = nullptr;
    QToolButton *m_cameraBtn = nullptr;
    QMenu *m_cameraMenu = nullptr;
    QVector<QPair<QByteArray, QString>> m_cameras;
    QByteArray m_activeCameraId;
};

namespace Scanner { class PhoneCameraServer; }

class CockpitInspectorWidget : public QFrame
{
    Q_OBJECT
public:
    enum Tab {
        TabScan = 0,
        TabAnalytics = 1,
        TabCatalog = 2,
    };

    enum ScanSource {
        SourceWebcam = 0,
        SourcePhone = 1,
        SourcePhoto = 2,
        SourceMultiPart = SourcePhoto, // older layouts and tests use this name
    };

    explicit CockpitInspectorWidget(QWidget *parent = nullptr);
    ~CockpitInspectorWidget() override;

    void attach(View *view, QuickAddBar *quickAddBar);
    void setCurrentTab(Tab tab);
    Tab currentTab() const;
    void setScanSource(ScanSource source);
    ScanSource scanSource() const;

    void refreshAnalytics();
    void scheduleRefreshAnalytics();
    void refreshScanTab();
    void refreshCatalogTab();
    void applyTheme();

    // Built-in Catalog helpers (also used in tests)
    void setCatalogSearch(const QString &query);
    bool addSelectedCatalogItem();
    int catalogResultCount() const;

    // Built-in Multi-Part Mat helper (also used in tests)
    int processMultiPartImage(const QImage &image);
    // Regression check: shows the unsure webcam part pick with two candidates, clicks choice
    // 'clickIndex' through the window (so application event filters see the QWindow press),
    // and reports whether exactly that candidate was added and no new scan started.
    bool testWebcamChoiceClick(int clickIndex, QString *report);
    bool testScannerGestures(QString *report);
    bool testScannerAutoAddPolish(QString *report);
    bool testScannerPopupDrag(QString *report);
    bool testScannerPersistentPopup(QString *report);
    QString testScannerRoundA(const QString &action, bool fill = false);
    static bool testWebcamTeardown();
    // Shows a still picture in the Photo tab.
    void showStillPhoto(const QImage &photo);
    QImage stillPhoto() const;
    // Adds a "Scan a Drawer" button and a hidden live webcam view to a drawer prompt.
    static void addDrawerScanner(QWidget *host, QVBoxLayout *layout, int index, bool startNow,
                                 std::function<void(const QString &)> onCode);
    static QString cleanDrawerLabel(const QString &code);
    bool openWebcamForDrawer();
    void closeWebcamForDrawer();
    QImage webcamFrameForDrawer() const;
    QString webcamStatusForDrawer() const;
    void showDrawerScanConfirmation(const QString &code);
    int multiPartDetectedCount() const { return static_cast<int>(m_mpParts.size()); }

    // Standalone dockable panel widgets (hosted in QDockWidgets inside Cockpit QMainWindow)
    QWidget *scannerPanel() const { return m_scannerPanel; }
    QWidget *viewer3DPanel() const { return m_viewer3DPanel; }
    QWidget *variantsPanel() const { return m_variantsPanel; }
    QWidget *analyticsPanel() const { return m_analyticsPanel; }
    QWidget *catalogPanel() const { return m_catalogPanel; }
    CatalogSidebarWidget *catalogSidebar() const { return m_catalogSidebar; }
    QWidget *webcamPanel() const { return m_webcamPanel; }
    CockpitShutterWidget *shutterPanel() const { return m_shutterWidget; }
    void triggerShutterSnap();
    // What the shutter needs from the camera. Tests replace this, as they don't have a camera.
    struct ShutterCamera {
        std::function<bool()> isOpen;
        std::function<bool()> isReady;
        std::function<bool()> isAvailable; // a camera could be opened
        std::function<void()> open;
        std::function<void()> capture;
    };
    ShutterCamera shutterCamera() const { return m_shutterCamera; }
    void setShutterCameraForTesting(const ShutterCamera &camera) { m_shutterCamera = camera; }
    void onShutterCameraReady(bool ready);
    void onShutterCaptureFailed(const QString &error);
    void setShutterTimeout(int msec);
    void selectWebcamById(const QByteArray &deviceId, bool startIfIdle = true);
    void syncShutterCameraList();
    void setScannerHorizontalMode(bool horizontal);
    void setVariantsHorizontalMode(bool horizontal);

    QToolButton *autoAddButton() const { return m_autoAddBtn; }
    QPushButton *phoneStatusButton() const { return m_phoneStatusBtn; }
    PictureWidget *pictureWidget() const { return m_pictureWidget; }
    bool isPreviewingVariant() const { return m_previewVariant != nullptr; }
    bool confirmPreviewSwap();

signals:
    void connectPhoneRequested();
    void openClassicCatalogRequested();
    void showInCatalogRequested(const BrickLink::Item *item);
    void showFullScannerRequested();
    void recentScanRecorded(const BrickLink::Item *item, const BrickLink::Color *color,
                            const QImage &photo, double confidence, BrickLink::Lot *lot);
    void catalogQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color);
    void panelActivationRequested(Tab tab);

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Scanner::PhoneCameraServer *ensureScannerPhoneServer();
    void showScannerPhoneImage(const QImage &image, bool live);
    QImage m_scannerPhoneLiveFrame;
    void swapStickyToItem(const BrickLink::Item *alt);
    struct MultiPartEntry {
        uint id = 0; // unique, because the indexes change with each new photo
        View::ScanTarget target;
        QRect box;
        QImage crop;
        uint scanId = 0;
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        double score = 0.0;
        QVector<View::LotScanCandidate> candidates;
        bool autoAdded = false;
        bool handled = false;
    };

    // Database updates: no Item, Color or Lot pointer may survive those
    bool isDatabaseResetting() const;
    void dropDatabasePointers();
    void restoreDatabasePointers();

    void disconnectModel();
    QWidget *buildAnalyticsPage();
    QWidget *buildScanPage();
    QWidget *buildCatalogPage();

    // Catalog internals
    void updateCatalogResults();
    void populateCatalogColors(const BrickLink::Item *item);
    void onCatalogSelectionChanged();

    // Scan / Webcam / Phone / Multi-Part internals
    void updatePhonePanel();
    void fitScanSourceStack();
    void loadPhotoFromDisk();
    void pastePhotoFromClipboard();
    void applyPhotoMode();
    void updateMultiPartPreview();
    void rebuildMultiPartCards();
    void addMultiPartEntry(uint entryId, bool isAutoAdd);
    void onDetailedScanFinished(uint scanId, const Scanner::Core::DetailedScanResult &result);
    void onDetailedScanFailed(uint scanId, const QString &error);
#if defined(BS_HAS_QT_MULTIMEDIA)
    void refreshWebcamDevices();
    void startWebcam();
    void stopWebcam();
    void captureWebcamFrame(bool multiPartMode, bool cropToGuide = false);
    bool scanStillPhoto(bool point, const QPointF &location, const QRectF &area);
    void startPreviewScan(const QImage &img, bool cropToGuide, bool pointCapture, bool still);
    void updateWebcamScanTimeout();
    QTimer *m_webcamScanTimeout = nullptr;
    qint64 m_webcamCaptureDeadline = 0;
    int m_webcamCaptureId = -1;
    QVector<int> m_expiredWebcamCaptures;
#endif

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QPointer<QuickAddBar> m_quickAddBar;
    QVector<QMetaObject::Connection> m_modelConns;
    bool m_analyticsPending = false;
    bool m_applyingTheme = false;
    int m_lastThemeDark = -1;

    QFrame *m_tabHeader = nullptr;
    QButtonGroup *m_tabGroup = nullptr;
    QToolButton *m_tabAnalyticsBtn = nullptr;
    QToolButton *m_tabScanBtn = nullptr;
    QToolButton *m_tabCatalogBtn = nullptr;
    QStackedWidget *m_stack = nullptr;

    // Analytics tab widgets
    QLabel *m_kpiLotsVal = nullptr;
    QLabel *m_kpiPiecesVal = nullptr;
    QLabel *m_kpiWeightVal = nullptr;
    QLabel *m_kpiValueVal = nullptr;
    QLabel *m_kpiValueSub = nullptr;
    QVBoxLayout *m_drawerBarsLayout = nullptr;
    QWidget *m_drawerBarsHost = nullptr;
    QLabel *m_splitHeaderLabel = nullptr;
    QVBoxLayout *m_splitListLayout = nullptr;
    QWidget *m_splitListHost = nullptr;

    // Scan tab widgets
    QButtonGroup *m_scanSourceGroup = nullptr;
    QToolButton *m_srcWebcamBtn = nullptr;
    QToolButton *m_srcPhoneBtn = nullptr;
    QToolButton *m_srcPhotoBtn = nullptr;
    ScanSource m_scanSource = SourcePhone;
    QToolButton *m_loadPhotoBtn = nullptr;
    QStackedWidget *m_scanSourceStack = nullptr;

    // Scan -> Webcam
    QComboBox *m_webcamCombo = nullptr;
    bool m_destroying = false;
    QPushButton *m_webcamToggleBtn = nullptr;
    QWidget *m_photoControls = nullptr;
    QToolButton *m_scannerHelpBtn = nullptr;
    QWidget *m_scannerHelpPanel = nullptr;
    QToolButton *m_autoSnapBtn = nullptr;
    QVideoSink *m_videoSink = nullptr;
    QVector<quint8> m_autoSnapPrevFrame;
    QVector<quint8> m_autoSnapStillFrame;
    bool m_autoSnapEnabled = false;
    bool m_autoSnapMotionSeen = false;
    bool m_autoSnapArmed = true;
    qint64 m_autoSnapStillSince = 0;
    void handleAutoSnapFrame(const QVideoFrame &frame);
    QLabel *m_webcamStatusLabel = nullptr;
#if defined(BS_HAS_QT_MULTIMEDIA)
    WebcamPreviewWidget *m_webcamPreview = nullptr;
    QPointer<QLabel> m_webcamPointHint;
    QString m_webcamPointHintItem;
    void finishWebcamPointHint();
    bool m_nextCaptureCropToGuide = false;
    bool m_webcamPointCapturing = false;
    QPointF m_webcamPoint;
    double m_webcamPointScale = 0.62;
    QRectF m_webcamPointArea;
    // Webcam camera controls (only the ones the selected camera supports are shown)
    QToolButton *m_webcamLockBtn = nullptr;
    void unlockWebcamSettings();
    QWidget *m_webcamControlsPanel = nullptr;
    QWidget *m_webcamZoomRow = nullptr;
    QSlider *m_webcamZoomSlider = nullptr;
    QWidget *m_webcamFocusRow = nullptr;
    QComboBox *m_webcamFocusCombo = nullptr;
    QSlider *m_webcamFocusSlider = nullptr;
    QWidget *m_webcamExposureRow = nullptr;
    QSlider *m_webcamExposureSlider = nullptr;
    QWidget *m_webcamWbRow = nullptr;
    QComboBox *m_webcamWbCombo = nullptr;
    QLabel *m_webcamControlsNote = nullptr;
    void updateWebcamControls();
    void resetWebcamControls();
    QMediaDevices *m_mediaDevices = nullptr;
    QMediaCaptureSession *m_captureSession = nullptr;
    QImageCapture *m_imageCapture = nullptr;
    std::unique_ptr<QCamera> m_camera;
    bool m_cameraPermissionOk = false;
    bool m_nextCaptureIsMultiPart = false;
    struct BoxRecognition {
        SavedItem item;
        SavedColor color;
        SavedColor recognizedColor {};
        double score = 0;
        QColor photoColor;
        bool done = false;
    };
    struct BoxCropInfo {
        int width = 0;
        int height = 0;
        bool padded = false;
        bool upscaled = false;
        int foregroundPixels = 0;
    };
    struct BoxBatch {
        Scanner::Core::DetailedScanResult original;
        QVector<BoxCropInfo> cropInfo;
        // BrickLink pointers are valid only for the database generation that started the batch.
        quint32 generation = 0;
        QVector<BoxRecognition> recognitions;
        QVector<uint> requests;
        QHash<uint, int> requestIndex;
        QVector<int> blobGroups;
        int count = 0;
        int guard = 0;
        int splitParts = -1;
        bool relaxedConfidence = false;
        double combinedConfidence = -1;
        bool timedOut = false;
        bool reused = false;
        bool failedRequest = false;
    };
    struct SingleScan {
        QImage photo;
        View::ScanTarget target;
        QImage fullFrame;      // set when photo is a guide crop; retried if the crop is not recognized
        bool retried = false;  // true for the full-frame retry itself
        bool point = false;    // Point mode: crop only, never retry the full frame
        qint64 deadlineMs = 0;
        bool webcam = false;
        QPointF location { 0.5, 0.5 };
        quint64 stillGen = 0;
        QRectF scanArea { };
        QString scoreLog {};
        QImage boxPhoto {};
        bool boxAnalyzed = false;
        int boxAddCount = 1;
        QString boxNote {};
        SavedItem boxItem {};
        SavedColor boxColor {};
        bool boxColorUncertain = false;
        std::shared_ptr<BoxBatch> boxBatch {};
        QString boxDiagnostic {};
        QString boxDecision {};
        int boxPickCount = 1;
        SavedItem boxPickItem {};
        SavedColor boxPickColor {};
        bool boxConfirmedPick = false;
    };
    struct WebcamScanCandidate {
        SavedItem item;
        SavedColor color;
        double score = 0.0;
    };
    QString applyWebcamScanResult(const SingleScan &scan, const QVector<WebcamScanCandidate> &candidates,
                                  const QImage &cropPhoto, bool chosen);
    QHash<uint, SingleScan> m_singleWebcamScans;
    bool beginBoxAnalysis(SingleScan &scan, const Scanner::Core::DetailedScanResult &result);
    void finishBoxRequest(uint scanId, const Scanner::Core::DetailedScanResult &result);
    void completeBoxScan(SingleScan scan);
    void resumeBoxScan(SingleScan scan);
    SingleScan m_completedBoxScan;
    std::function<uint(const QImage &)> m_boxRecognizerForTesting;
#endif

    // Scan -> Phone
    QWidget *m_scannerPanel = nullptr;
    QWidget *m_viewer3DPanel = nullptr;
    QWidget *m_variantsPanel = nullptr;
    QWidget *m_analyticsPanel = nullptr;
    QWidget *m_catalogPanel = nullptr;
    QWidget *m_webcamPanel = nullptr;
    CockpitShutterWidget *m_shutterWidget = nullptr;
    qint64 m_lastShutterFrameMs = 0;
    bool m_pendingShutterSnap = false; // waiting for the camera to get ready
    ShutterCamera m_shutterCamera;
    QTimer *m_shutterTimeout = nullptr;
    void initShutterCamera();
    void captureShutterFrame();
    void resetShutterBadge();
    QBoxLayout *m_scannerPageLayout = nullptr;
    QWidget *m_scannerControlsPanel = nullptr;
    QBoxLayout *m_variantsPageLayout = nullptr;
    Tab m_activeTab = TabScan;
    QToolButton *m_autoAddBtn = nullptr;
    QPushButton *m_phoneStatusBtn = nullptr;
    QLabel *m_phoneStatusBadge = nullptr;
    QLabel *m_phoneStatusDetail = nullptr;
    QLabel *m_phoneQrLabel = nullptr;
    QPushButton *m_phoneStartToggleBtn = nullptr;
    QPushButton *m_phoneDisconnectBtn = nullptr;
    bool m_phoneQrExpanded = true;

    // Scan -> Multi-Part Mat
    QImage m_mpSourcePhoto;
    QVector<MultiPartEntry> m_mpParts;
    uint m_lastMpEntryId = 0;
    QLabel *m_mpPreviewLabel = nullptr;
    QLabel *m_mpStatusLabel = nullptr;
    QWidget *m_mpCardsHost = nullptr;
    QVBoxLayout *m_mpCardsLayout = nullptr;

    // Scan -> Captured Photo + Active Variant Comparison + Candidates
    QFrame *m_compareCard = nullptr;
    QLabel *m_capturedPhotoLabel = nullptr;
    QLabel *m_variantThumbLabel = nullptr;
    QLabel *m_variantTitleLabel = nullptr;
    QLabel *m_variantSubLabel = nullptr;
    QToolButton *m_variantCategoryChip = nullptr;
    const BrickLink::Item *m_variantCurrentItem = nullptr;
    QVBoxLayout *m_candidatesLayout = nullptr;
    QWidget *m_candidatesHost = nullptr;

    // Row-sticky scan panel
    QLabel *m_compareHeading = nullptr;
    QToolButton *m_rowDeleteBtn = nullptr;
    QToolButton *m_rowCondBtn = nullptr;
    QToolButton *m_rowQtyMinusBtn = nullptr;
    QToolButton *m_rowQtyPlusBtn = nullptr;
    QLabel *m_rowQtyLabel = nullptr;
    QLabel *m_suggestedColorChip = nullptr;
    QLabel *m_candidatesHeading = nullptr;
    QWidget *m_colorSwatchHost = nullptr;
    BrickLink::Lot *m_stickyLot = nullptr;
    PictureWidget *m_pictureWidget = nullptr;
    QPushButton *m_swapPreviewBtn = nullptr;
    const BrickLink::Item *m_previewVariant = nullptr;
    QHash<QToolButton *, const BrickLink::Item *> m_variantTiles;
    QPoint m_variantDragStartPos;
    QPointer<QToolButton> m_variantDragTile;
    CatalogSidebarWidget *m_catalogSidebar = nullptr;

    // Catalog tab widgets
    QLineEdit *m_catSearchEdit = nullptr;
    QTimer *m_catSearchTimer = nullptr;
    QComboBox *m_catTypeCombo = nullptr;
    QComboBox *m_catCategoryCombo = nullptr;
    QListWidget *m_catResultList = nullptr;
    QComboBox *m_catColorCombo = nullptr;
    QComboBox *m_catCondCombo = nullptr;
    QSpinBox *m_catQtySpin = nullptr;
    QPushButton *m_catAddBtn = nullptr;
    QLabel *m_catStatusLabel = nullptr;
    QPushButton *m_openClassicCatalogBtn = nullptr;
    const BrickLink::Item *m_catSelectedItem = nullptr;
    QVector<const BrickLink::Item *> m_catResults;

    struct SavedCandidate {
        SavedItem item;
        SavedColor color;
        double score = 0.0;
    };
    struct SavedMultiPart {
        SavedItem item;
        SavedColor color;
        QVector<SavedCandidate> candidates;
    };
    QVector<SavedMultiPart> m_savedMpParts; // same indexes as m_mpParts
    DatabaseResetGuard *m_resetGuard = nullptr;
};
