// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <memory>

#include <QWidget>
#include <QImage>
#include <QPointer>
#include <QVector>

#include "bricklink/global.h"
#include "bricklink/picture.h"
#include "scanner/core.h"
#include "scanner/multipartsegmenter.h"
#include "view.h"

QT_FORWARD_DECLARE_CLASS(QCamera)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QImageCapture)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QListWidget)
QT_FORWARD_DECLARE_CLASS(QMediaCaptureSession)
QT_FORWARD_DECLARE_CLASS(QMediaDevices)
QT_FORWARD_DECLARE_CLASS(QProgressBar)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QSlider)
QT_FORWARD_DECLARE_CLASS(QSplitter)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QVBoxLayout)

class DatabaseResetGuard;

namespace Scanner {
class CameraPreviewWidget;
#if defined(BS_HAS_PHONE_CAMERA)
class PhoneCameraServer;
#endif
}

class AnnotatedPhotoWidget;
class ReviewRowWidget;

class MultiPartScannerDialog : public QWidget
{
    Q_OBJECT

public:
    static constexpr double AutoAddThreshold = 0.80;
    static constexpr double ColorConfidenceThreshold = 0.35;
    static constexpr int MaxConcurrentScans = 4;

    explicit MultiPartScannerDialog(QWidget *parent = nullptr, Qt::WindowFlags flags = { });
    ~MultiPartScannerDialog() override;

    void attach(View *view);

    void loadPhoto(const QImage &photo, bool autoScan = true);
    bool loadPhotoFromFile(const QString &filePath, bool autoScan = true);

    int detectedPartCount() const;
    int autoAddedCount() const;
    int needsReviewCount() const;

    void setDockedMode(bool docked);
    bool isDockedMode() const { return m_dockedMode; }
    void setDockOrientation(Qt::Orientation orientation);
    Qt::Orientation splitterOrientation() const;

signals:
    void closed();

protected:
    void closeEvent(QCloseEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    enum class PartStatus {
        Queued,
        Scanning,
        AutoAdded,
        NeedsReview,
        ReviewedAdded,
        Skipped,
        Failed,
    };

    struct PartEntry {
        int index = 0; // 1-based display index
        Scanner::MultiPartSegmenter::DetectedPart detected;
        QImage crop;
        PartStatus status = PartStatus::Queued;
        uint activeScanId = 0;
        Scanner::Core::DetailedScanResult scanResult;
        QString errorText;
        const BrickLink::Item *addedItem = nullptr;
        const BrickLink::Color *addedColor = nullptr;
        double topScore = 0.0;
        QPointer<ReviewRowWidget> reviewRow;
    };

    void runSegmentation(bool dispatchScans);
    void dispatchNextScans();
    void handleDetailedScanFinished(uint scanId, const Scanner::Core::DetailedScanResult &result);
    void handleDetailedScanFailed(uint scanId, const QString &error);
    void updateSummaryAndOverlay();
    void rebuildReviewList();
    void clearReviewList();
    void addReviewPart(int partIdx, const BrickLink::Item *item, const BrickLink::Color *color);
    void skipReviewPart(int partIdx);
    void addAllReviewed();
    bool addLotToDocument(const BrickLink::Item *item, const BrickLink::Color *color);
    bool isDatabaseResetting() const;

    void togglePhoneCamera(bool enabled);
    void toggleWebcam(bool enabled);
    void updateWebcamDevices();
    void startWebcam();
    void stopWebcam();
    void captureFromWebcam();

    QPointer<View> m_view;
    QSplitter *m_splitter = nullptr;
    bool m_dockedMode = false;
    QImage m_sourcePhoto;
    QVector<PartEntry> m_parts;
    QHash<uint, int> m_scanIdToPartIdx;
    quint64 m_scanGeneration = 0;
    int m_inFlightCount = 0;
    View::ScanTarget m_photoTarget; // the view and drawer that the current photo was taken for
    DatabaseResetGuard *m_resetGuard = nullptr;

    // Top controls
    QPushButton *m_loadImageBtn = nullptr;
    QToolButton *m_phoneToggleBtn = nullptr;
    QToolButton *m_webcamToggleBtn = nullptr;
    QSlider *m_sensitivitySlider = nullptr;
    QLabel *m_sensitivityValue = nullptr;
    QPushButton *m_rescanBtn = nullptr;

    // Collapsible Phone Camera panel
    QWidget *m_phonePanel = nullptr;
    QLabel *m_phoneQrLabel = nullptr;
    QLabel *m_phoneUrlLabel = nullptr;
    QLabel *m_phoneStatusLabel = nullptr;
    QImage m_phoneQrImage;
#if defined(BS_HAS_PHONE_CAMERA)
    Scanner::PhoneCameraServer *m_phoneServer = nullptr;
#endif

    // Collapsible Webcam panel
    QWidget *m_webcamPanel = nullptr;
    QComboBox *m_webcamSelect = nullptr;
    QPushButton *m_webcamCaptureBtn = nullptr;
    QLabel *m_webcamStatusLabel = nullptr;
    Scanner::CameraPreviewWidget *m_webcamPreview = nullptr;
    QMediaDevices *m_mediaDevices = nullptr;
    QMediaCaptureSession *m_captureSession = nullptr;
    QImageCapture *m_imageCapture = nullptr;
    std::unique_ptr<QCamera> m_camera;

    // Left: annotated photo preview
    AnnotatedPhotoWidget *m_photoWidget = nullptr;

    // Right: summary + needs review + collapsible auto-added
    QLabel *m_summaryLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QPushButton *m_addAllReviewedBtn = nullptr;
    QScrollArea *m_reviewScroll = nullptr;
    QWidget *m_reviewContainer = nullptr;
    QVBoxLayout *m_reviewLayout = nullptr;
    QLabel *m_reviewEmptyLabel = nullptr;

    QToolButton *m_autoAddedToggle = nullptr;
    QListWidget *m_autoAddedList = nullptr;
};
