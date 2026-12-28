// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>

#include <QCamera>
#include <QCameraDevice>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QImageCapture>
#include <QLabel>
#include <QListWidget>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressBar>
#include <QQmlApplicationEngine>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSplitter>
#include <QDockWidget>
#include <QStandardPaths>
#include <QToolButton>
#include <QVBoxLayout>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/item.h"
#include "bricklink/itemtype.h"
#include "bricklink/lot.h"
#include "bricklink/picture.h"
#include "common/application.h"
#include "common/documentmodel.h"
#include "scanner/camerapreviewwidget.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/phonecamera.h"
#endif
#include "databaseresetguard.h"
#include "view.h"
#include "multipartscannerdialog.h"


// -----------------------------------------------------------------------------
// AnnotatedPhotoWidget: displays photo with color-coded numbered bounding boxes
// -----------------------------------------------------------------------------

class AnnotatedPhotoWidget : public QWidget
{
    Q_OBJECT

public:
    struct BoxOverlay {
        int index = 0;
        QRect rect;
        QColor color;
        QString label;
    };

    explicit AnnotatedPhotoWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(320, 260);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setPhoto(const QImage &photo)
    {
        m_photo = photo;
        m_overlays.clear();
        m_selectedIndex = -1;
        update();
    }

    void setOverlays(const QVector<BoxOverlay> &overlays)
    {
        m_overlays = overlays;
        update();
    }

    void setSelectedIndex(int partIndex)
    {
        m_selectedIndex = partIndex;
        update();
    }

signals:
    void boxClicked(int partIndex);

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), palette().color(QPalette::Base));

        if (m_photo.isNull()) {
            p.setPen(palette().color(QPalette::PlaceholderText));
            p.drawText(rect().adjusted(24, 24, -24, -24), Qt::AlignCenter | Qt::TextWordWrap,
                       tr("Take a photo with your phone or webcam, or click \"Load Image...\" to split and scan multiple parts on a clean mat."));
            return;
        }

        const QRect target = targetPhotoRect();
        p.drawImage(target, m_photo);

        const double scaleX = static_cast<double>(target.width()) / static_cast<double>(m_photo.width());
        const double scaleY = static_cast<double>(target.height()) / static_cast<double>(m_photo.height());

        QFont badgeFont = font();
        badgeFont.setBold(true);
        badgeFont.setPointSize(std::max(8, badgeFont.pointSize() - 1));
        p.setFont(badgeFont);
        const QFontMetrics fm(badgeFont);

        for (const auto &ov : std::as_const(m_overlays)) {
            const int rx = target.left() + static_cast<int>(std::round(static_cast<double>(ov.rect.left()) * scaleX));
            const int ry = target.top() + static_cast<int>(std::round(static_cast<double>(ov.rect.top()) * scaleY));
            const int rw = std::max(4, static_cast<int>(std::round(static_cast<double>(ov.rect.width()) * scaleX)));
            const int rh = std::max(4, static_cast<int>(std::round(static_cast<double>(ov.rect.height()) * scaleY)));
            const QRect boxRect(rx, ry, rw, rh);

            const bool isSelected = (ov.index == m_selectedIndex);
            if (isSelected) {
                QColor fillColor = ov.color;
                fillColor.setAlpha(45);
                p.fillRect(boxRect, fillColor);
                QPen haloPen(Qt::white, 6.0);
                p.setPen(haloPen);
                p.setBrush(Qt::NoBrush);
                p.drawRect(boxRect);
            }
            QPen pen(ov.color, isSelected ? 3.5 : 2.0);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(boxRect);

            const QString badge = ov.label.isEmpty() ? QStringLiteral("#%1").arg(ov.index) : ov.label;
            const QSize textSize = fm.size(Qt::TextSingleLine, badge);
            const QRect badgeRect(boxRect.left(), std::max(target.top(), boxRect.top() - textSize.height() - 4),
                                  textSize.width() + 8, textSize.height() + 4);
            p.fillRect(badgeRect, ov.color);
            p.setPen(Qt::white);
            p.drawText(badgeRect, Qt::AlignCenter, badge);
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_photo.isNull() || m_overlays.isEmpty()) {
            QWidget::mousePressEvent(e);
            return;
        }
        const QRect target = targetPhotoRect();
        if (!target.contains(e->pos())) {
            QWidget::mousePressEvent(e);
            return;
        }
        const double scaleX = static_cast<double>(m_photo.width()) / static_cast<double>(target.width());
        const double scaleY = static_cast<double>(m_photo.height()) / static_cast<double>(target.height());
        const QPoint imgPt(static_cast<int>(std::round(static_cast<double>(e->pos().x() - target.left()) * scaleX)),
                           static_cast<int>(std::round(static_cast<double>(e->pos().y() - target.top()) * scaleY)));

        for (const auto &ov : std::as_const(m_overlays)) {
            if (ov.rect.contains(imgPt)) {
                m_selectedIndex = ov.index;
                update();
                emit boxClicked(ov.index);
                return;
            }
        }
        QWidget::mousePressEvent(e);
    }

private:
    QRect targetPhotoRect() const
    {
        if (m_photo.isNull())
            return { };
        const QSize avail = rect().adjusted(8, 8, -8, -8).size();
        const QSize scaled = m_photo.size().scaled(avail, Qt::KeepAspectRatio);
        const int ox = (width() - scaled.width()) / 2;
        const int oy = (height() - scaled.height()) / 2;
        return QRect(QPoint(ox, oy), scaled);
    }

    QImage m_photo;
    QVector<BoxOverlay> m_overlays;
    int m_selectedIndex = -1;
};


// -----------------------------------------------------------------------------
// ReviewRowWidget: card for a single part needing review (< 80% or unresolved)
// -----------------------------------------------------------------------------

class ReviewRowWidget : public QFrame
{
    Q_OBJECT

public:
    ReviewRowWidget(int partIndex, const QImage &crop,
                    const Scanner::Core::DetailedScanResult &scanResult,
                    const QString &errorText, QWidget *parent = nullptr)
        : QFrame(parent)
        , m_partIndex(partIndex)
    {
        setFrameShape(QFrame::StyledPanel);
        setFrameShadow(QFrame::Plain);

        auto *outer = new QHBoxLayout(this);
        outer->setContentsMargins(6, 6, 6, 6);
        outer->setSpacing(8);

        // Cropped photo thumbnail
        auto *cropLabel = new QLabel(this);
        cropLabel->setFixedSize(64, 64);
        cropLabel->setAlignment(Qt::AlignCenter);
        cropLabel->setFrameShape(QFrame::Box);
        if (!crop.isNull()) {
            cropLabel->setPixmap(QPixmap::fromImage(
                crop.scaled(60, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        }
        outer->addWidget(cropLabel);

        // BrickLink candidate thumbnail
        m_blPicLabel = new QLabel(this);
        m_blPicLabel->setFixedSize(64, 64);
        m_blPicLabel->setAlignment(Qt::AlignCenter);
        m_blPicLabel->setFrameShape(QFrame::Box);
        m_blPicLabel->setText(tr("—"));
        outer->addWidget(m_blPicLabel);

        // Center column: header + candidate picker + color picker
        auto *mid = new QVBoxLayout();
        mid->setContentsMargins(0, 0, 0, 0);
        mid->setSpacing(4);

        auto *header = new QLabel(this);
        QFont hf = header->font();
        hf.setBold(true);
        header->setFont(hf);
        if (!errorText.isEmpty()) {
            header->setText(tr("Part #%1 — Scan error: %2").arg(partIndex).arg(errorText));
        } else if (scanResult.items.isEmpty()) {
            header->setText(tr("Part #%1 — No match found").arg(partIndex));
        } else {
            const double pct = scanResult.items.constFirst().score * 100.0;
            header->setText(tr("Part #%1 — Best match %2%").arg(partIndex).arg(QString::number(pct, 'f', 0)));
        }
        mid->addWidget(header);

        m_candidateCombo = new QComboBox(this);
        m_candidateCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_candidateCombo->setMinimumContentsLength(24);

        for (const auto &match : scanResult.items) {
            if (!match.item)
                continue;
            const QString label = QStringLiteral("%1 · %2 (%3%)")
                                      .arg(QString::fromLatin1(match.item->id()),
                                           match.item->name(),
                                           QString::number(match.score * 100.0, 'f', 0));
            m_candidateCombo->addItem(label, QVariant::fromValue(reinterpret_cast<quintptr>(match.item)));
        }
        if (m_candidateCombo->count() == 0) {
            m_candidateCombo->addItem(tr("No BrickLink match available"), QVariant::fromValue<quintptr>(0));
            m_candidateCombo->setEnabled(false);
        }
        mid->addWidget(m_candidateCombo);

        m_colorCombo = new QComboBox(this);
        m_colorCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        populateColors(scanResult);
        mid->addWidget(m_colorCombo);

        outer->addLayout(mid, 1);

        // Right column: Add / Skip buttons
        auto *btns = new QVBoxLayout();
        btns->setContentsMargins(0, 0, 0, 0);
        btns->setSpacing(4);

        m_addBtn = new QPushButton(tr("Add"), this);
        m_addBtn->setEnabled(selectedItem() != nullptr);
        m_skipBtn = new QPushButton(tr("Skip"), this);

        btns->addWidget(m_addBtn);
        btns->addWidget(m_skipBtn);
        btns->addStretch(1);
        outer->addLayout(btns);

        connect(m_candidateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) {
            m_addBtn->setEnabled(selectedItem() != nullptr);
            updateBrickLinkPicture();
        });
        connect(m_colorCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) {
            updateBrickLinkPicture();
        });
        connect(m_addBtn, &QPushButton::clicked, this, [this]() {
            if (const auto *item = selectedItem())
                emit addRequested(m_partIndex, item, selectedColor());
        });
        connect(m_skipBtn, &QPushButton::clicked, this, [this]() {
            emit skipRequested(m_partIndex);
        });

        if (BrickLink::core() && BrickLink::core()->pictureCache()) {
            connect(BrickLink::core()->pictureCache(), &BrickLink::PictureCache::pictureUpdated,
                    this, [this](const BrickLink::PictureRef &pic) {
                if (m_pic && m_pic == pic)
                    applyPicture();
            });
        }

        updateBrickLinkPicture();
    }

    int partIndex() const { return m_partIndex; }

    const BrickLink::Item *selectedItem() const
    {
        if (!m_candidateCombo || m_candidateCombo->currentIndex() < 0)
            return nullptr;
        const auto ptr = m_candidateCombo->currentData().value<quintptr>();
        return reinterpret_cast<const BrickLink::Item *>(ptr);
    }

    const BrickLink::Color *selectedColor() const
    {
        if (!m_colorCombo || m_colorCombo->currentIndex() < 0)
            return BrickLink::core() ? BrickLink::core()->color(0) : nullptr;
        const auto ptr = m_colorCombo->currentData().value<quintptr>();
        return reinterpret_cast<const BrickLink::Color *>(ptr);
    }

signals:
    void addRequested(int partIndex, const BrickLink::Item *item, const BrickLink::Color *color);
    void skipRequested(int partIndex);
    void selected(int partIndex);

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        emit selected(m_partIndex);
        QFrame::mousePressEvent(e);
    }

private:
    void populateColors(const Scanner::Core::DetailedScanResult &scanResult)
    {
        if (!BrickLink::core())
            return;

        QVector<const BrickLink::Color *> added;
        auto appendColor = [this, &added](const BrickLink::Color *col, const QString &suffix = { }) {
            if (!col || added.contains(col))
                return;
            added.append(col);
            const QImage swatch = col->sampleImage(14, 14);
            const QString label = suffix.isEmpty() ? col->name() : (col->name() + suffix);
            m_colorCombo->addItem(QIcon(QPixmap::fromImage(swatch)), label,
                                  QVariant::fromValue(reinterpret_cast<quintptr>(col)));
        };

        // Put predicted colors first with confidence percentage
        for (const auto &cm : scanResult.colors) {
            if (cm.color) {
                appendColor(cm.color, QStringLiteral(" (%1%)").arg(QString::number(cm.score * 100.0, 'f', 0)));
            }
        }

        // Ensure "Not Applicable" (id 0) is always available
        appendColor(BrickLink::core()->color(0));

        // Add remaining popular/solid colors sorted by name
        QVector<const BrickLink::Color *> allCols;
        const auto &dbColors = BrickLink::core()->colors();
        allCols.reserve(static_cast<qsizetype>(dbColors.size()));
        for (const auto &c : dbColors)
            allCols.append(&c);
        std::sort(allCols.begin(), allCols.end(), [](const BrickLink::Color *a, const BrickLink::Color *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        for (const auto *c : std::as_const(allCols))
            appendColor(c);

        // Select top predicted color if >= threshold, otherwise Not Applicable (0)
        int defaultIdx = 0;
        if (!scanResult.colors.isEmpty()
            && scanResult.colors.constFirst().color
            && scanResult.colors.constFirst().score >= MultiPartScannerDialog::ColorConfidenceThreshold) {
            defaultIdx = 0;
        } else {
            const auto *naCol = BrickLink::core()->color(0);
            const int naIdx = m_colorCombo->findData(QVariant::fromValue(reinterpret_cast<quintptr>(naCol)));
            if (naIdx >= 0)
                defaultIdx = naIdx;
        }
        m_colorCombo->setCurrentIndex(defaultIdx);
    }

    void updateBrickLinkPicture()
    {
        m_pic.reset();
        const auto *item = selectedItem();
        if (!item || !BrickLink::core() || !BrickLink::core()->pictureCache()) {
            m_blPicLabel->setPixmap({ });
            m_blPicLabel->setText(tr("—"));
            return;
        }
        const auto *col = selectedColor();
        if (!col || (item->itemType() && !item->itemType()->hasColors()))
            col = BrickLink::core()->color(0);

        m_pic = BrickLink::core()->pictureCache()->picture(item, col, true);
        applyPicture();
    }

    void applyPicture()
    {
        if (m_pic && m_pic->isValid() && !m_pic->image().isNull()) {
            m_blPicLabel->setText({ });
            m_blPicLabel->setPixmap(QPixmap::fromImage(
                m_pic->image().scaled(60, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        } else {
            m_blPicLabel->setPixmap({ });
            m_blPicLabel->setText(tr("..."));
        }
    }

    int m_partIndex = 0;
    QLabel *m_blPicLabel = nullptr;
    QComboBox *m_candidateCombo = nullptr;
    QComboBox *m_colorCombo = nullptr;
    QPushButton *m_addBtn = nullptr;
    QPushButton *m_skipBtn = nullptr;
    BrickLink::PictureRef m_pic;
};


// -----------------------------------------------------------------------------
// MultiPartScannerDialog
// -----------------------------------------------------------------------------

MultiPartScannerDialog::MultiPartScannerDialog(QWidget *parent, Qt::WindowFlags flags)
    : QWidget(parent, flags)
    , m_mediaDevices(new QMediaDevices(this))
{
    setWindowTitle(tr("Multi-Part Scan"));
    resize(1040, 700);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(8);

    // --- Top Input & Controls Bar ---
    auto *topBar = new QHBoxLayout();
    topBar->setSpacing(8);

    m_loadImageBtn = new QPushButton(QIcon::fromTheme(u"document-open"_qs), tr("Load Image..."), this);
    topBar->addWidget(m_loadImageBtn);

    m_phoneToggleBtn = new QToolButton(this);
    m_phoneToggleBtn->setCheckable(true);
    m_phoneToggleBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_phoneToggleBtn->setIcon(QIcon::fromTheme(u"phone-camera"_qs));
    m_phoneToggleBtn->setText(tr("Phone Camera"));
#if !defined(BS_HAS_PHONE_CAMERA)
    m_phoneToggleBtn->setEnabled(false);
    m_phoneToggleBtn->setToolTip(tr("Phone Camera support is not enabled in this build."));
#endif
    topBar->addWidget(m_phoneToggleBtn);

    m_webcamToggleBtn = new QToolButton(this);
    m_webcamToggleBtn->setCheckable(true);
    m_webcamToggleBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_webcamToggleBtn->setIcon(QIcon::fromTheme(u"camera-photo"_qs));
    m_webcamToggleBtn->setText(tr("Webcam"));
    topBar->addWidget(m_webcamToggleBtn);

    topBar->addStretch(1);

    auto *sensLabel = new QLabel(tr("Sensitivity:"), this);
    m_sensitivitySlider = new QSlider(Qt::Horizontal, this);
    m_sensitivitySlider->setRange(0, 100);
    m_sensitivitySlider->setValue(50);
    m_sensitivitySlider->setFixedWidth(130);
    m_sensitivityValue = new QLabel(u"50%"_qs, this);
    m_sensitivityValue->setMinimumWidth(34);

    m_rescanBtn = new QPushButton(tr("Re-scan Photo"), this);
    m_rescanBtn->setEnabled(false);

    topBar->addWidget(sensLabel);
    topBar->addWidget(m_sensitivitySlider);
    topBar->addWidget(m_sensitivityValue);
    topBar->addWidget(m_rescanBtn);
    rootLayout->addLayout(topBar);

    // --- Collapsible Phone Camera Panel ---
    m_phonePanel = new QFrame(this);
    static_cast<QFrame *>(m_phonePanel)->setFrameShape(QFrame::StyledPanel);
    auto *phoneLayout = new QHBoxLayout(m_phonePanel);
    phoneLayout->setContentsMargins(8, 6, 8, 6);
    m_phoneQrLabel = new QLabel(m_phonePanel);
    m_phoneQrLabel->setFixedSize(112, 112);
    m_phoneQrLabel->setAlignment(Qt::AlignCenter);
    phoneLayout->addWidget(m_phoneQrLabel);

    auto *phoneInfo = new QVBoxLayout();
    auto *phoneTitle = new QLabel(tr("Scan this QR code with your phone to send multi-part photos directly here:"), m_phonePanel);
    phoneTitle->setWordWrap(true);
    m_phoneUrlLabel = new QLabel(m_phonePanel);
    m_phoneUrlLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_phoneUrlLabel->setOpenExternalLinks(true);
    m_phoneStatusLabel = new QLabel(m_phonePanel);
    phoneInfo->addWidget(phoneTitle);
    phoneInfo->addWidget(m_phoneUrlLabel);
    phoneInfo->addWidget(m_phoneStatusLabel);
    auto *phoneActions = new QHBoxLayout();
    auto *hideQrBtn = new QPushButton(tr("Hide QR"), m_phonePanel);
    auto *disconnectPhoneBtn = new QPushButton(tr("Disconnect"), m_phonePanel);
    connect(hideQrBtn, &QPushButton::clicked, this, [this]() {
        m_phoneToggleBtn->setChecked(false);
    });
    connect(disconnectPhoneBtn, &QPushButton::clicked, this, [this]() {
#if defined(BS_HAS_PHONE_CAMERA)
        if (m_phoneServer)
            m_phoneServer->stop();
#endif
        m_phoneToggleBtn->setText(tr("Phone Camera"));
        m_phoneToggleBtn->setChecked(false);
        m_phonePanel->setVisible(false);
    });
    phoneActions->addWidget(hideQrBtn);
    phoneActions->addWidget(disconnectPhoneBtn);
    phoneActions->addStretch(1);
    phoneInfo->addLayout(phoneActions);
    phoneInfo->addStretch(1);
    phoneLayout->addLayout(phoneInfo, 1);
    m_phonePanel->setVisible(false);
    rootLayout->addWidget(m_phonePanel);

    // --- Collapsible Webcam Panel ---
    m_webcamPanel = new QFrame(this);
    static_cast<QFrame *>(m_webcamPanel)->setFrameShape(QFrame::StyledPanel);
    auto *camLayout = new QHBoxLayout(m_webcamPanel);
    camLayout->setContentsMargins(8, 6, 8, 6);

    if (Application::inst() && Application::inst()->qmlEngine()) {
        m_webcamPreview = new Scanner::CameraPreviewWidget(Application::inst()->qmlEngine(), m_webcamPanel);
        m_webcamPreview->setFixedSize(200, 130);
        camLayout->addWidget(m_webcamPreview);
    }

    auto *camControls = new QVBoxLayout();
    auto *camRow = new QHBoxLayout();
    m_webcamSelect = new QComboBox(m_webcamPanel);
    m_webcamCaptureBtn = new QPushButton(tr("Capture Photo"), m_webcamPanel);
    camRow->addWidget(new QLabel(tr("Camera:"), m_webcamPanel));
    camRow->addWidget(m_webcamSelect, 1);
    camRow->addWidget(m_webcamCaptureBtn);
    m_webcamStatusLabel = new QLabel(m_webcamPanel);
    camControls->addLayout(camRow);
    camControls->addWidget(m_webcamStatusLabel);
    camControls->addStretch(1);
    camLayout->addLayout(camControls, 1);
    m_webcamPanel->setVisible(false);
    rootLayout->addWidget(m_webcamPanel);

    // --- Main Horizontal Splitter ---
    m_splitter = new QSplitter(Qt::Horizontal, this);
    auto *splitter = m_splitter;
    m_photoWidget = new AnnotatedPhotoWidget(splitter);
    splitter->addWidget(m_photoWidget);

    auto *rightPane = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(4, 0, 0, 0);
    rightLayout->setSpacing(6);

    m_summaryLabel = new QLabel(tr("Ready — load or capture a photo of separated parts on a clean mat."), rightPane);
    m_summaryLabel->setWordWrap(true);
    QFont sf = m_summaryLabel->font();
    sf.setBold(true);
    m_summaryLabel->setFont(sf);
    rightLayout->addWidget(m_summaryLabel);

    m_progressBar = new QProgressBar(rightPane);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setVisible(false);
    rightLayout->addWidget(m_progressBar);

    auto *reviewHeader = new QHBoxLayout();
    auto *reviewTitle = new QLabel(tr("Needs Review (< 80% confidence)"), rightPane);
    QFont rtf = reviewTitle->font();
    rtf.setBold(true);
    reviewTitle->setFont(rtf);
    m_addAllReviewedBtn = new QPushButton(tr("Add All Reviewed"), rightPane);
    m_addAllReviewedBtn->setEnabled(false);
    reviewHeader->addWidget(reviewTitle);
    reviewHeader->addStretch(1);
    reviewHeader->addWidget(m_addAllReviewedBtn);
    rightLayout->addLayout(reviewHeader);

    m_reviewScroll = new QScrollArea(rightPane);
    m_reviewScroll->setWidgetResizable(true);
    m_reviewContainer = new QWidget(m_reviewScroll);
    m_reviewLayout = new QVBoxLayout(m_reviewContainer);
    m_reviewLayout->setContentsMargins(4, 4, 4, 4);
    m_reviewLayout->setSpacing(6);
    m_reviewEmptyLabel = new QLabel(tr("No parts waiting for review."), m_reviewContainer);
    m_reviewEmptyLabel->setAlignment(Qt::AlignCenter);
    m_reviewLayout->addWidget(m_reviewEmptyLabel);
    m_reviewLayout->addStretch(1);
    m_reviewScroll->setWidget(m_reviewContainer);
    rightLayout->addWidget(m_reviewScroll, 1);

    // Collapsible Auto-Added list
    m_autoAddedToggle = new QToolButton(rightPane);
    m_autoAddedToggle->setCheckable(true);
    m_autoAddedToggle->setChecked(false);
    m_autoAddedToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_autoAddedToggle->setArrowType(Qt::RightArrow);
    m_autoAddedToggle->setText(tr("Auto-Added (0)"));
    rightLayout->addWidget(m_autoAddedToggle);

    m_autoAddedList = new QListWidget(rightPane);
    m_autoAddedList->setMaximumHeight(160);
    m_autoAddedList->setVisible(false);
    rightLayout->addWidget(m_autoAddedList);

    splitter->addWidget(rightPane);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    rootLayout->addWidget(splitter, 1);

    // --- Signal Connections ---
    connect(m_loadImageBtn, &QPushButton::clicked, this, [this]() {
        const QString startDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Open Multi-Part Photo"), startDir,
            tr("Images (*.png *.jpg *.jpeg *.webp *.bmp);;All Files (*)"));
        if (!path.isEmpty())
            loadPhotoFromFile(path, true);
    });

    connect(m_phoneToggleBtn, &QToolButton::toggled, this, &MultiPartScannerDialog::togglePhoneCamera);
    connect(m_webcamToggleBtn, &QToolButton::toggled, this, &MultiPartScannerDialog::toggleWebcam);

    connect(m_sensitivitySlider, &QSlider::valueChanged, this, [this](int val) {
        m_sensitivityValue->setText(QStringLiteral("%1%").arg(val));
    });
    connect(m_rescanBtn, &QPushButton::clicked, this, [this]() {
        if (!m_sourcePhoto.isNull())
            runSegmentation(true);
    });

    connect(m_addAllReviewedBtn, &QPushButton::clicked, this, &MultiPartScannerDialog::addAllReviewed);

    connect(m_autoAddedToggle, &QToolButton::toggled, this, [this](bool expanded) {
        m_autoAddedToggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        m_autoAddedList->setVisible(expanded);
    });
    connect(m_autoAddedList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item)
            m_photoWidget->setSelectedIndex(item->data(Qt::UserRole).toInt());
    });
    connect(m_autoAddedList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *curr, QListWidgetItem *) {
        if (curr)
            m_photoWidget->setSelectedIndex(curr->data(Qt::UserRole).toInt());
    });

    connect(m_mediaDevices, &QMediaDevices::videoInputsChanged,
            this, &MultiPartScannerDialog::updateWebcamDevices);
    connect(m_webcamSelect, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
        if (m_webcamToggleBtn->isChecked())
            startWebcam();
    });
    connect(m_webcamCaptureBtn, &QPushButton::clicked,
            this, &MultiPartScannerDialog::captureFromWebcam);
    if (m_webcamPreview) {
        connect(m_webcamPreview, &Scanner::CameraPreviewWidget::clicked,
                this, &MultiPartScannerDialog::captureFromWebcam);
    }

    connect(m_photoWidget, &AnnotatedPhotoWidget::boxClicked, this, [this](int partIndex) {
        for (const auto &entry : std::as_const(m_parts)) {
            if (entry.index == partIndex && entry.reviewRow) {
                m_reviewScroll->ensureWidgetVisible(entry.reviewRow);
                break;
            }
        }
    });

    connect(Scanner::core(), &Scanner::Core::detailedScanFinished,
            this, &MultiPartScannerDialog::handleDetailedScanFinished);
    connect(Scanner::core(), &Scanner::Core::detailedScanFailed,
            this, &MultiPartScannerDialog::handleDetailedScanFailed);

    // The parts and their review rows hold Item and Color pointers into the database
    m_resetGuard = new DatabaseResetGuard(this, [this]() {
        ++m_scanGeneration;
        m_scanIdToPartIdx.clear();
        m_inFlightCount = 0;
        clearReviewList();
        m_parts.clear();
        m_autoAddedList->clear();
    }, [this]() { updateSummaryAndOverlay(); });

    updateWebcamDevices();
}

bool MultiPartScannerDialog::isDatabaseResetting() const
{
    return m_resetGuard && m_resetGuard->isResetting();
}

MultiPartScannerDialog::~MultiPartScannerDialog()
{
    ++m_scanGeneration;
    stopWebcam();
#if defined(BS_HAS_PHONE_CAMERA)
    if (m_phoneServer) {
        m_phoneServer->stop();
        delete m_phoneServer;
        m_phoneServer = nullptr;
    }
#endif
}

void MultiPartScannerDialog::setDockedMode(bool docked)
{
    m_dockedMode = docked;
    if (!docked && m_splitter)
        m_splitter->setOrientation(Qt::Horizontal);
}

void MultiPartScannerDialog::setDockOrientation(Qt::Orientation orientation)
{
    if (!m_splitter)
        return;
    // Docked left/right (narrow): photo on top, results below (Qt::Vertical).
    // Docked top/bottom or floating: photo left, results right (Qt::Horizontal).
    m_splitter->setOrientation(m_dockedMode ? orientation : Qt::Horizontal);
}

Qt::Orientation MultiPartScannerDialog::splitterOrientation() const
{
    return m_splitter ? m_splitter->orientation() : Qt::Horizontal;
}

void MultiPartScannerDialog::attach(View *view)
{
    m_view = view;
}

void MultiPartScannerDialog::closeEvent(QCloseEvent *e)
{
    if (auto *dock = qobject_cast<QDockWidget *>(parentWidget())) {
        // Embedded in a dock: just hide the dock and keep the phone connection alive.
        e->accept();
        dock->hide();
        emit closed();
        return;
    }
    ++m_scanGeneration;
    stopWebcam();
    if (m_webcamToggleBtn->isChecked())
        m_webcamToggleBtn->setChecked(false);
#if defined(BS_HAS_PHONE_CAMERA)
    if (m_phoneServer)
        m_phoneServer->stop();
    if (m_phoneToggleBtn->isChecked())
        m_phoneToggleBtn->setChecked(false);
#endif
    QWidget::closeEvent(e);
    emit closed();
}

void MultiPartScannerDialog::hideEvent(QHideEvent *e)
{
    stopWebcam();
    QWidget::hideEvent(e);
}

bool MultiPartScannerDialog::loadPhotoFromFile(const QString &filePath, bool autoScan)
{
    QImage img(filePath);
    if (img.isNull())
        return false;
    loadPhoto(img, autoScan);
    return true;
}

void MultiPartScannerDialog::loadPhoto(const QImage &photo, bool autoScan)
{
    if (photo.isNull())
        return;
    m_sourcePhoto = photo;
    m_photoTarget = View::ScanTarget(m_view);
    m_rescanBtn->setEnabled(true);
    m_photoWidget->setPhoto(m_sourcePhoto);
    runSegmentation(autoScan);
}

int MultiPartScannerDialog::detectedPartCount() const
{
    return static_cast<int>(m_parts.size());
}

int MultiPartScannerDialog::autoAddedCount() const
{
    int count = 0;
    for (const auto &entry : m_parts) {
        if (entry.status == PartStatus::AutoAdded)
            ++count;
    }
    return count;
}

int MultiPartScannerDialog::needsReviewCount() const
{
    int count = 0;
    for (const auto &entry : m_parts) {
        if (entry.status == PartStatus::NeedsReview || entry.status == PartStatus::Failed)
            ++count;
    }
    return count;
}

void MultiPartScannerDialog::runSegmentation(bool dispatchScans)
{
    ++m_scanGeneration;
    m_scanIdToPartIdx.clear();
    m_inFlightCount = 0;
    m_parts.clear();
    clearReviewList();
    m_autoAddedList->clear();

    if (m_sourcePhoto.isNull() || isDatabaseResetting()) {
        updateSummaryAndOverlay();
        return;
    }

    Scanner::MultiPartSegmenter::Options opts;
    opts.sensitivity = static_cast<double>(m_sensitivitySlider->value()) / 100.0;

    const auto seg = Scanner::MultiPartSegmenter::segment(m_sourcePhoto, opts);
    const auto crops = Scanner::MultiPartSegmenter::cropParts(m_sourcePhoto, seg.parts);

    m_parts.reserve(seg.parts.size());
    for (qsizetype i = 0; i < seg.parts.size(); ++i) {
        PartEntry entry;
        entry.index = static_cast<int>(i) + 1;
        entry.detected = seg.parts.at(i);
        entry.crop = (i < crops.size()) ? crops.at(i) : QImage();
        entry.status = PartStatus::Queued;
        m_parts.append(std::move(entry));
    }

    updateSummaryAndOverlay();
    if (dispatchScans && !m_parts.isEmpty())
        dispatchNextScans();
}

void MultiPartScannerDialog::dispatchNextScans()
{
    if (isDatabaseResetting())
        return;

    const BrickLink::ItemType *partType = BrickLink::core() ? BrickLink::core()->itemType('P') : nullptr;

    for (int i = 0; i < static_cast<int>(m_parts.size()) && m_inFlightCount < MaxConcurrentScans; ++i) {
        auto &entry = m_parts[i];
        if (entry.status != PartStatus::Queued)
            continue;

        const uint scanId = Scanner::core()->scanDetailed(entry.crop, partType, true);
        if (scanId == 0) {
            entry.status = PartStatus::Failed;
            entry.errorText = tr("Could not start scan request");
            continue;
        }
        entry.status = PartStatus::Scanning;
        entry.activeScanId = scanId;
        m_scanIdToPartIdx.insert(scanId, i);
        ++m_inFlightCount;
    }

    updateSummaryAndOverlay();
}

void MultiPartScannerDialog::handleDetailedScanFinished(uint scanId,
                                                        const Scanner::Core::DetailedScanResult &result)
{
    if (isDatabaseResetting() || !m_scanIdToPartIdx.contains(scanId))
        return;

    if (View::isDrawerPromptOpen()) {
        const auto databaseGeneration = BrickLink::Database::generation();
        View::runAfterDrawerPrompt(this, [this, scanId, result, databaseGeneration]() {
            if (databaseGeneration == BrickLink::Database::generation())
                handleDetailedScanFinished(scanId, result);
        });
        return;
    }

    const int partIdx = m_scanIdToPartIdx.take(scanId);
    if (m_inFlightCount > 0)
        --m_inFlightCount;

    if (partIdx < 0 || partIdx >= static_cast<int>(m_parts.size())) {
        dispatchNextScans();
        return;
    }

    m_parts[partIdx].activeScanId = 0;
    m_parts[partIdx].scanResult = result;

    const BrickLink::Item *topItem = nullptr;
    double topScore = 0.0;
    for (const auto &m : result.items) {
        if (m.item) {
            topItem = m.item;
            topScore = m.score;
            break;
        }
    }
    m_parts[partIdx].topScore = topScore;

    const BrickLink::Color *predColor = BrickLink::core() ? BrickLink::core()->color(0) : nullptr;
    if (!result.colors.isEmpty()
        && result.colors.constFirst().color
        && result.colors.constFirst().score >= ColorConfidenceThreshold) {
        predColor = result.colors.constFirst().color;
    }

    // A photo taken for another document is left for review
    if (topItem && topScore >= AutoAddThreshold && m_photoTarget.matches(m_view)) {
        const quint64 generation = m_scanGeneration;
        const bool added = addLotToDocument(topItem, predColor);
        // The drawer prompt runs an event loop: a new photo can have replaced all parts by now
        if (generation != m_scanGeneration || partIdx >= static_cast<int>(m_parts.size()))
            return;
        auto &entry = m_parts[partIdx];
        if (added) {
            entry.status = PartStatus::AutoAdded;
            entry.addedItem = topItem;
            entry.addedColor = predColor;

            const QString colorName = predColor ? predColor->name() : tr("Not Applicable");
            const QString rowText = QStringLiteral("#%1 · %2 · %3 · %4 (%5%)")
                                        .arg(entry.index)
                                        .arg(QString::fromLatin1(topItem->id()),
                                             topItem->name(),
                                             colorName,
                                             QString::number(topScore * 100.0, 'f', 0));
            auto *listItem = new QListWidgetItem(rowText, m_autoAddedList);
            listItem->setData(Qt::UserRole, entry.index);
            if (m_autoAddedList->count() == 1 && !m_autoAddedToggle->isChecked())
                m_autoAddedToggle->setChecked(true);
        } else {
            // No document or cancelled — route to review so nothing is silently lost
            entry.status = PartStatus::NeedsReview;
        }
    } else {
        m_parts[partIdx].status = PartStatus::NeedsReview;
    }

    rebuildReviewList();
    dispatchNextScans();
}

void MultiPartScannerDialog::handleDetailedScanFailed(uint scanId, const QString &error)
{
    const auto it = m_scanIdToPartIdx.find(scanId);
    if (it == m_scanIdToPartIdx.end())
        return;

    const int partIdx = it.value();
    m_scanIdToPartIdx.erase(it);
    if (m_inFlightCount > 0)
        --m_inFlightCount;

    if (partIdx >= 0 && partIdx < static_cast<int>(m_parts.size())) {
        auto &entry = m_parts[partIdx];
        entry.activeScanId = 0;
        entry.status = PartStatus::Failed;
        entry.errorText = error;
    }

    rebuildReviewList();
    dispatchNextScans();
}

void MultiPartScannerDialog::updateSummaryAndOverlay()
{
    const int total = static_cast<int>(m_parts.size());
    int autoAdded = 0;
    int needsReview = 0;
    int reviewedAdded = 0;
    int scanningOrQueued = 0;

    QVector<AnnotatedPhotoWidget::BoxOverlay> overlays;
    overlays.reserve(total);

    for (const auto &entry : std::as_const(m_parts)) {
        AnnotatedPhotoWidget::BoxOverlay ov;
        ov.index = entry.index;
        ov.rect = entry.detected.boundingBox;

        switch (entry.status) {
        case PartStatus::Queued:
        case PartStatus::Scanning:
            ov.color = QColor(0x80, 0x80, 0x80);
            ov.label = QStringLiteral("#%1").arg(entry.index);
            ++scanningOrQueued;
            break;
        case PartStatus::AutoAdded:
            ov.color = QColor(0x2e, 0xa0, 0x43);
            ov.label = QStringLiteral("#%1 %2%").arg(entry.index).arg(QString::number(entry.topScore * 100.0, 'f', 0));
            ++autoAdded;
            break;
        case PartStatus::ReviewedAdded:
            ov.color = QColor(0x2e, 0xa0, 0x43);
            ov.label = QStringLiteral("#%1 ✓").arg(entry.index);
            ++reviewedAdded;
            break;
        case PartStatus::NeedsReview:
            ov.color = QColor(0xd2, 0x99, 0x22);
            ov.label = QStringLiteral("#%1 ?").arg(entry.index);
            ++needsReview;
            break;
        case PartStatus::Failed:
            ov.color = QColor(0xcf, 0x22, 0x2e);
            ov.label = QStringLiteral("#%1 !").arg(entry.index);
            ++needsReview;
            break;
        case PartStatus::Skipped:
            ov.color = QColor(0x6e, 0x77, 0x81);
            ov.label = QStringLiteral("#%1 —").arg(entry.index);
            break;
        }
        overlays.append(std::move(ov));
    }

    m_photoWidget->setOverlays(overlays);

    if (m_sourcePhoto.isNull()) {
        m_summaryLabel->setText(tr("Ready — load or capture a photo of separated parts on a clean mat."));
        m_progressBar->setVisible(false);
    } else if (total == 0) {
        m_summaryLabel->setText(tr("Found 0 parts — try adjusting Sensitivity and clicking Re-scan Photo."));
        m_progressBar->setVisible(false);
    } else {
        QString text = tr("Found %1 parts · %2 auto-added (≥ 80%) · %3 needs review")
                           .arg(total)
                           .arg(autoAdded + reviewedAdded)
                           .arg(needsReview);
        if (scanningOrQueued > 0)
            text += tr(" · %1 scanning").arg(scanningOrQueued);
        m_summaryLabel->setText(text);

        const int done = total - scanningOrQueued;
        m_progressBar->setRange(0, total);
        m_progressBar->setValue(done);
        m_progressBar->setVisible(scanningOrQueued > 0);
    }

    m_autoAddedToggle->setText(tr("Auto-Added (%1)").arg(m_autoAddedList->count()));
}

void MultiPartScannerDialog::clearReviewList()
{
    for (auto &entry : m_parts) {
        if (entry.reviewRow) {
            m_reviewLayout->removeWidget(entry.reviewRow);
            entry.reviewRow->deleteLater();
            entry.reviewRow = nullptr;
        }
    }
    m_reviewEmptyLabel->setVisible(true);
    m_addAllReviewedBtn->setEnabled(false);
}

void MultiPartScannerDialog::rebuildReviewList()
{
    int visibleRows = 0;
    int addableRows = 0;

    for (int i = 0; i < static_cast<int>(m_parts.size()); ++i) {
        auto &entry = m_parts[i];
        const bool shouldShow = (entry.status == PartStatus::NeedsReview || entry.status == PartStatus::Failed);
        if (shouldShow) {
            if (!entry.reviewRow) {
                auto *row = new ReviewRowWidget(entry.index, entry.crop, entry.scanResult, entry.errorText, m_reviewContainer);
                connect(row, &ReviewRowWidget::addRequested, this,
                        [this, partIdx = i](int, const BrickLink::Item *item, const BrickLink::Color *color) {
                    addReviewPart(partIdx, item, color);
                });
                connect(row, &ReviewRowWidget::skipRequested, this,
                        [this, partIdx = i](int) {
                    skipReviewPart(partIdx);
                });
                connect(row, &ReviewRowWidget::selected, this,
                        [this](int partIdxNum) {
                    m_photoWidget->setSelectedIndex(partIdxNum);
                });
                // Insert before trailing stretch
                m_reviewLayout->insertWidget(m_reviewLayout->count() - 1, row);
                entry.reviewRow = row;
            }
            ++visibleRows;
            if (entry.reviewRow->selectedItem())
                ++addableRows;
        } else if (entry.reviewRow) {
            m_reviewLayout->removeWidget(entry.reviewRow);
            entry.reviewRow->deleteLater();
            entry.reviewRow = nullptr;
        }
    }

    m_reviewEmptyLabel->setVisible(visibleRows == 0);
    m_addAllReviewedBtn->setEnabled(addableRows > 0);
    updateSummaryAndOverlay();
}

void MultiPartScannerDialog::addReviewPart(int partIdx, const BrickLink::Item *item,
                                           const BrickLink::Color *color)
{
    if (partIdx < 0 || partIdx >= static_cast<int>(m_parts.size()) || !item)
        return;

    const quint64 generation = m_scanGeneration;
    if (View::isDrawerPromptOpen()) {
        View::runAfterDrawerPrompt(this, [=, this]() {
            if (generation == m_scanGeneration) // otherwise the part and the pointers are gone
                addReviewPart(partIdx, item, color);
        });
        return;
    }

    if (!addLotToDocument(item, color) || (generation != m_scanGeneration))
        return;

    auto &entry = m_parts[partIdx];
    entry.status = PartStatus::ReviewedAdded;
    entry.addedItem = item;
    entry.addedColor = color;
    rebuildReviewList();
}

void MultiPartScannerDialog::skipReviewPart(int partIdx)
{
    if (partIdx < 0 || partIdx >= static_cast<int>(m_parts.size()))
        return;

    m_parts[partIdx].status = PartStatus::Skipped;
    rebuildReviewList();
}

void MultiPartScannerDialog::addAllReviewed()
{
    if (View::isDrawerPromptOpen()) {
        View::runAfterDrawerPrompt(this, [this]() { addAllReviewed(); });
        return;
    }

    const quint64 generation = m_scanGeneration;
    for (int i = 0; i < static_cast<int>(m_parts.size()); ++i) {
        const auto &entry = m_parts.at(i);
        if ((entry.status != PartStatus::NeedsReview && entry.status != PartStatus::Failed)
                || !entry.reviewRow) {
            continue;
        }
        const auto *item = entry.reviewRow->selectedItem();
        if (!item)
            continue;
        const auto *color = entry.reviewRow->selectedColor();
        // This can open the drawer prompt: 'entry' is not safe to use afterwards
        const bool added = addLotToDocument(item, color);
        if (generation != m_scanGeneration)
            return; // the parts have been replaced in the meantime
        if (!added)
            break; // cancelled: don't ask again for every remaining part
        m_parts[i].status = PartStatus::ReviewedAdded;
        m_parts[i].addedItem = item;
        m_parts[i].addedColor = color;
    }
    rebuildReviewList();
}

bool MultiPartScannerDialog::addLotToDocument(const BrickLink::Item *item,
                                              const BrickLink::Color *color)
{
    if (!m_view || !m_view->model() || !item || isDatabaseResetting())
        return false;

    const BrickLink::Color *effectiveColor = color;
    if (!effectiveColor || (item->itemType() && !item->itemType()->hasColors()))
        effectiveColor = BrickLink::core() ? BrickLink::core()->color(0) : nullptr;

    auto *lot = new BrickLink::Lot(item, effectiveColor);
    lot->setQuantity(1);
    lot->setCondition(BrickLink::Condition::Used);
    lot->setStatus(BrickLink::Status::Include);
    // The drawer that was active when the photo arrived, not the one that is active by now
    if (m_view->isDrawerModeEnabled() && m_photoTarget.matches(m_view) && !m_photoTarget.drawer().isEmpty())
        lot->setRemarks(m_photoTarget.drawer());

    return m_view->addLotWithDrawer(lot, true);
}

void MultiPartScannerDialog::togglePhoneCamera(bool enabled)
{
#if defined(BS_HAS_PHONE_CAMERA)
    if (enabled) {
        const bool wasListening = m_phoneServer && m_phoneServer->isListening();
        if (!m_phoneServer) {
            m_phoneServer = new Scanner::PhoneCameraServer(this);
            connect(m_phoneServer, &Scanner::PhoneCameraServer::clientConnected, this, [this]() {
                m_phoneStatusLabel->setText(tr("Phone connected — snap a photo of your sorting mat."));
                m_phoneToggleBtn->setText(tr("Phone Connected"));
                // Auto-collapse the QR panel to free screen space while keeping the server alive.
                if (m_phoneToggleBtn->isChecked())
                    m_phoneToggleBtn->setChecked(false);
                else
                    m_phonePanel->setVisible(false);
            });
            connect(m_phoneServer, &Scanner::PhoneCameraServer::imageReceived, this, [this](const QImage &img) {
                m_phoneStatusLabel->setText(tr("Photo received from phone (%1×%2).").arg(img.width()).arg(img.height()));
                m_phoneToggleBtn->setText(tr("Phone Connected"));
                if (m_phonePanel->isVisible()) {
                    if (m_phoneToggleBtn->isChecked())
                        m_phoneToggleBtn->setChecked(false);
                    else
                        m_phonePanel->setVisible(false);
                }
                loadPhoto(img, true);
            });
        }
        if (!m_phoneServer->isListening()) {
            if (!m_phoneServer->start()) {
                m_phoneStatusLabel->setText(tr("Failed to start phone camera server: %1").arg(m_phoneServer->lastError()));
                m_phonePanel->setVisible(true);
                return;
            }
        }
        const QUrl sessionUrl = m_phoneServer->url();
        const QString urlStr = sessionUrl.toString();
        m_phoneQrImage = m_phoneServer->qrImage(224);
        m_phoneQrLabel->setPixmap(QPixmap::fromImage(
            m_phoneQrImage.scaled(108, 108, Qt::KeepAspectRatio, Qt::FastTransformation)));
        m_phoneUrlLabel->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(urlStr.toHtmlEscaped()));
        if (!wasListening) {
            m_phoneStatusLabel->setText(m_phoneServer->isHttps()
                ? tr("Listening over HTTPS — waiting for phone...")
                : tr("Listening over HTTP — waiting for phone..."));
        }
        m_phonePanel->setVisible(true);
    } else {
        // Hide the QR panel without stopping the server so the phone stays connected.
        m_phonePanel->setVisible(false);
    }
#else
    Q_UNUSED(enabled);
    m_phonePanel->setVisible(false);
#endif
}

void MultiPartScannerDialog::toggleWebcam(bool enabled)
{
    m_webcamPanel->setVisible(enabled);
    if (enabled) {
        updateWebcamDevices();
        startWebcam();
    } else {
        stopWebcam();
    }
}

void MultiPartScannerDialog::updateWebcamDevices()
{
    const QByteArray prevId = m_webcamSelect->currentData().toByteArray();
    m_webcamSelect->blockSignals(true);
    m_webcamSelect->clear();

    const auto inputs = QMediaDevices::videoInputs();
    for (const auto &dev : inputs)
        m_webcamSelect->addItem(dev.description(), dev.id());

    if (inputs.isEmpty()) {
        m_webcamSelect->addItem(tr("No webcam detected"), QByteArray());
        m_webcamSelect->setEnabled(false);
        m_webcamCaptureBtn->setEnabled(false);
        m_webcamStatusLabel->setText(tr("No webcam detected on this computer."));
    } else {
        m_webcamSelect->setEnabled(true);
        m_webcamCaptureBtn->setEnabled(true);
        const int idx = prevId.isEmpty() ? 0 : std::max(0, m_webcamSelect->findData(prevId));
        m_webcamSelect->setCurrentIndex(idx);
        m_webcamStatusLabel->setText(tr("Ready to capture from webcam."));
    }
    m_webcamSelect->blockSignals(false);
}

void MultiPartScannerDialog::startWebcam()
{
    stopWebcam();

    const QByteArray camId = m_webcamSelect->currentData().toByteArray();
    if (camId.isEmpty())
        return;

    QCameraDevice chosen;
    for (const auto &dev : QMediaDevices::videoInputs()) {
        if (dev.id() == camId) {
            chosen = dev;
            break;
        }
    }
    if (chosen.isNull())
        return;

    if (!m_captureSession) {
        m_captureSession = new QMediaCaptureSession(this);
        m_imageCapture = new QImageCapture(m_captureSession);
        m_captureSession->setImageCapture(m_imageCapture);
        if (m_webcamPreview)
            m_captureSession->setVideoOutput(m_webcamPreview->videoOutput());

        connect(m_imageCapture, &QImageCapture::imageCaptured,
                this, [this](int, const QImage &preview) {
            if (!preview.isNull()) {
                m_webcamStatusLabel->setText(tr("Captured %1×%2 photo.").arg(preview.width()).arg(preview.height()));
                loadPhoto(preview, true);
            }
        });
        connect(m_imageCapture, &QImageCapture::errorOccurred,
                this, [this](int, QImageCapture::Error, const QString &errorString) {
            m_webcamStatusLabel->setText(tr("Webcam capture error: %1").arg(errorString));
        });
    }

    m_camera = std::make_unique<QCamera>(chosen);
    m_captureSession->setCamera(m_camera.get());
    m_camera->start();
    if (m_webcamPreview)
        m_webcamPreview->setActive(true);
    m_webcamStatusLabel->setText(tr("Camera active — click Capture Photo."));
}

void MultiPartScannerDialog::stopWebcam()
{
    if (m_webcamPreview)
        m_webcamPreview->setActive(false);
    if (m_captureSession)
        m_captureSession->setCamera(nullptr);
    if (m_camera) {
        m_camera->stop();
        m_camera.reset();
    }
}

void MultiPartScannerDialog::captureFromWebcam()
{
    if (!m_camera || !m_imageCapture || !m_imageCapture->isReadyForCapture()) {
        m_webcamStatusLabel->setText(tr("Camera is not ready to capture yet."));
        return;
    }
    m_webcamStatusLabel->setText(tr("Capturing..."));
    m_imageCapture->capture();
}

#include "multipartscannerdialog.moc"
#include "moc_multipartscannerdialog.cpp"
