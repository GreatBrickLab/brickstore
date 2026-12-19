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
#include "desktop/view.h"

QT_FORWARD_DECLARE_CLASS(QButtonGroup)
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
QT_FORWARD_DECLARE_CLASS(QVideoWidget)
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

    static CockpitAnalytics compute(const DocumentModel *model, const QString &activeDrawer = {});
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

    QPushButton *newDrawerButton() const { return m_newDrawerBtn; }

signals:
    void newDrawerRequested();

protected:
    void changeEvent(QEvent *e) override;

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

    QScrollArea *m_listScroll = nullptr;
    QWidget *m_listContainer = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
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

    QToolButton *autoAddButton() const { return m_autoAddBtn; }
    QPushButton *phoneScanButton() const { return m_phoneScanBtn; }
    QToolButton *inspectorButton() const { return m_inspectorBtn; }
    QToolButton *classicViewButton() const { return m_classicViewBtn; }

signals:
    void phoneScanRequested();
    void inspectorToggled(bool open);
    void classicViewRequested();
    void undoRequested();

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
    QLabel *m_brandBadge = nullptr;
    QLineEdit *m_docTitleEdit = nullptr;
    QLabel *m_summaryPill = nullptr;
    QToolButton *m_autoAddBtn = nullptr;
    QPushButton *m_phoneScanBtn = nullptr;
    QToolButton *m_inspectorBtn = nullptr;
    QToolButton *m_classicViewBtn = nullptr;
    QToolButton *m_columnLayoutBtn = nullptr;
    QToolButton *m_deleteRowBtn = nullptr;


};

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
        SourceMultiPart = 2,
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
    int multiPartDetectedCount() const { return static_cast<int>(m_mpParts.size()); }

signals:
    void connectPhoneRequested();
    void openClassicCatalogRequested();

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void swapStickyToItem(const BrickLink::Item *alt);
    struct MultiPartEntry {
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
    void updateMultiPartPreview();
    void rebuildMultiPartCards();
    void onDetailedScanFinished(uint scanId, const Scanner::Core::DetailedScanResult &result);
    void onDetailedScanFailed(uint scanId, const QString &error);
#if defined(BS_HAS_QT_MULTIMEDIA)
    void refreshWebcamDevices();
    void startWebcam();
    void stopWebcam();
    void captureWebcamFrame(bool multiPartMode);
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
    QToolButton *m_srcMultiPartBtn = nullptr;
    QToolButton *m_loadPhotoBtn = nullptr;
    QStackedWidget *m_scanSourceStack = nullptr;

    // Scan -> Webcam
    QComboBox *m_webcamCombo = nullptr;
    QPushButton *m_webcamToggleBtn = nullptr;
    QPushButton *m_webcamSnapSingleBtn = nullptr;
    QPushButton *m_webcamSnapMatBtn = nullptr;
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
    QVideoWidget *m_videoWidget = nullptr;
    QMediaDevices *m_mediaDevices = nullptr;
    QMediaCaptureSession *m_captureSession = nullptr;
    QImageCapture *m_imageCapture = nullptr;
    std::unique_ptr<QCamera> m_camera;
    bool m_nextCaptureIsMultiPart = false;
    QHash<uint, QImage> m_singleWebcamScans;
#endif

    // Scan -> Phone
    QLabel *m_phoneStatusBadge = nullptr;
    QLabel *m_phoneStatusDetail = nullptr;
    QLabel *m_phoneQrLabel = nullptr;
    QPushButton *m_phoneStartToggleBtn = nullptr;
    QPushButton *m_phoneDisconnectBtn = nullptr;
    bool m_phoneQrExpanded = true;

    // Scan -> Multi-Part Mat
    QImage m_mpSourcePhoto;
    QVector<MultiPartEntry> m_mpParts;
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
};
