// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QButtonGroup>
#include <QComboBox>
#include <QLabel>
#include <QProgressBar>
#include <QToolButton>
#include <QFormLayout>
#include <QStackedLayout>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QPixmap>
#include <algorithm>
#include <QMediaDevices>
#include <QCameraDevice>
#include <QQmlApplicationEngine>

#include "bricklink/core.h"
#include "bricklink/item.h"
#include <common/application.h>
#include "common/config.h"
#include "scanner/core.h"
#include "scanner/capture.h"
#include "scanner/camerapreviewwidget.h"
#if defined(BS_HAS_PHONE_CAMERA)
#  include "scanner/phonecamera.h"
#endif
#include "itemscannerdialog.h"

#if defined(BS_HAS_PHONE_CAMERA)
static const QByteArray PhoneCameraId = QByteArrayLiteral("x-brickstore-phone-camera");
#endif

using namespace std::chrono_literals;


ItemScannerDialog::ItemScannerDialog(QWidget *parent)
    : QDialog(parent)
    , m_mediaDevices(new QMediaDevices(this))
    , m_capture(new Scanner::Capture(this))
{
    setSizeGripEnabled(true);

    m_selectCamera = new QComboBox(this);
    m_selectCamera->setFocusPolicy(Qt::NoFocus);
    connect(m_mediaDevices, &QMediaDevices::videoInputsChanged,
            this, &ItemScannerDialog::updateCameraDevices);

    m_selectBackend = new QComboBox(this);
    m_selectBackend->setFocusPolicy(Qt::NoFocus);

    m_selectItemType = new QButtonGroup(this);
    auto *itemTypesWidget = new QWidget(this);
    itemTypesWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *itemTypesLayout = new QHBoxLayout(itemTypesWidget);
    itemTypesLayout->setContentsMargins(0, 0, 0, 0);
    itemTypesLayout->setSpacing(2);

    auto createTypeButton = [&, this](const BrickLink::ItemType *itt) {
        auto *b = new QToolButton(this);
        b->setFocusPolicy(Qt::NoFocus);
        b->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Preferred);
        b->setProperty("iconScaling", true);
        b->setCheckable(true);
        b->setChecked(!itt);
        b->setText(itt ? itt->name() : tr("Any"));
        m_selectItemType->addButton(b, itt ? itt->id() : '*');
        itemTypesLayout->addWidget(b, 1);
    };

    createTypeButton(nullptr);
    for (const auto &itt : BrickLink::core()->itemTypes())
        createTypeButton(&itt);

    m_cameraPreviewWidget = new Scanner::CameraPreviewWidget(Application::inst()->qmlEngine(), this);
    setFocusProxy(m_cameraPreviewWidget);
    m_cameraPreviewWidget->setFocus();
    m_capture->setVideoOutput(m_cameraPreviewWidget->videoOutput());
    m_capture->trackWindowVisibility(this);

    connect(m_cameraPreviewWidget, &Scanner::CameraPreviewWidget::clicked,
            m_capture, &Scanner::Capture::captureAndScan);
    connect(m_capture, &Scanner::Capture::cameraActiveChanged,
            m_cameraPreviewWidget, &Scanner::CameraPreviewWidget::setActive);

#if defined(BS_HAS_PHONE_CAMERA)
    m_phoneCamera = new Scanner::PhoneCameraServer(this);

    m_phonePanel = new QWidget(this);
    auto *phoneLayout = new QVBoxLayout(m_phonePanel);
    m_phoneQr = new QLabel(m_phonePanel);
    m_phoneQr->setAlignment(Qt::AlignCenter);
    m_phoneQr->setMinimumSize(240, 240);
    m_phoneQr->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_phoneUrl = new QLabel(m_phonePanel);
    m_phoneUrl->setAlignment(Qt::AlignCenter);
    m_phoneUrl->setTextFormat(Qt::RichText);
    m_phoneUrl->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_phoneUrl->setOpenExternalLinks(true);
    m_phoneUrl->setWordWrap(true);
    m_phoneHint = new QLabel(m_phonePanel);
    m_phoneHint->setAlignment(Qt::AlignCenter);
    m_phoneHint->setWordWrap(true);
    m_phoneNewCode = new QToolButton(m_phonePanel);
    m_phoneNewCode->setFocusPolicy(Qt::NoFocus);
    connect(m_phoneNewCode, &QToolButton::clicked, this, [this]() {
        if (m_phoneCamera->isListening()) {
            m_phoneCamera->newSessionToken();
            m_phoneScanId = 0;
            m_phoneScanning = false;
            m_bottomStack->setCurrentWidget(m_status);
            setPhoneStatus(tr("New session code created. Scan the new QR code with your phone."));
            updatePhonePanel();
        }
    });
    phoneLayout->addWidget(m_phoneQr, 10);
    phoneLayout->addWidget(m_phoneUrl);
    phoneLayout->addWidget(m_phoneHint);
    phoneLayout->addWidget(m_phoneNewCode, 0, Qt::AlignCenter);

    connect(m_phoneCamera, &Scanner::PhoneCameraServer::clientConnected, this, [this]() {
        if (!m_phoneScanning)
            setPhoneStatus(tr("Phone connected. Take a photo of the part."));
    });
    connect(m_phoneCamera, &Scanner::PhoneCameraServer::imageReceived,
            this, &ItemScannerDialog::scanPhoneImage);
    connect(Scanner::core(), &Scanner::Core::scanFinished, this,
            [this](uint scanId, const QVector<Scanner::Core::Result> &itemsAndScores) {
        if (!m_phoneScanId || (scanId != m_phoneScanId))
            return;
        m_phoneScanId = 0;
        m_phoneScanning = false;
        m_progress->setRange(0, 100);
        m_bottomStack->setCurrentWidget(m_status);
        updatePhonePanel();

        QVector<const BrickLink::Item *> items;
        items.reserve(itemsAndScores.size());
        for (const auto &is : itemsAndScores)
            items << is.item;

        if (items.isEmpty()) {
            setPhoneStatus(tr("No matching item found - try again."), true);
        } else {
            setPhoneStatus(tr("Sent to BrickStore! Take another."));
            emit itemsScanned(items);
            // Keep the dialog open after a phone scan, even when it is not pinned:
            // closing it would stop the phone camera server, so the phone would
            // lose its pairing and need a new QR code for every part.
            // The server still stops in hideEvent() when the user closes the window.
        }
    });
    connect(Scanner::core(), &Scanner::Core::scanFailed, this,
            [this](uint scanId, const QString &error) {
        if (!m_phoneScanId || (scanId != m_phoneScanId))
            return;
        m_phoneScanId = 0;
        m_phoneScanning = false;
        m_progress->setRange(0, 100);
        m_bottomStack->setCurrentWidget(m_status);
        updatePhonePanel();
        setPhoneStatus(tr("An error occurred:") + u' ' + error, true);
    });
#endif

    m_progress = new QProgressBar(this);
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 100);
    connect(m_capture, &Scanner::Capture::progressChanged,
            m_progress, &QProgressBar::setValue);

    m_status = new QLabel(this);
    QPalette pal = m_status->palette();
    pal.setColor(QPalette::Text, pal.color(QPalette::Active, QPalette::Text));
    m_status->setPalette(pal);
    m_status->setTextFormat(Qt::RichText);
    m_status->setAlignment(Qt::AlignCenter);

    m_pinWindow = new QToolButton(this);
    m_pinWindow->setFocusPolicy(Qt::NoFocus);
    m_pinWindow->setCheckable(true);
    m_pinWindow->setProperty("iconScaling", true);

    auto updatePinIcon = [this]() {
        bool b = m_pinWindow->isChecked();
        m_pinWindow->setIcon(QIcon::fromTheme(b ? u"window-unpin"_qs : u"window-pin"_qs));
    };
    connect(m_pinWindow, &QToolButton::toggled, this, updatePinIcon);
    updatePinIcon();

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    form->addRow(m_labelCamera = new QLabel(this), m_selectCamera);
    form->addRow(m_labelBackend = new QLabel(this), m_selectBackend);
    form->addRow(m_labelItemType = new QLabel(this), itemTypesWidget);
    layout->addLayout(form);
#if defined(BS_HAS_PHONE_CAMERA)
    m_previewStack = new QStackedLayout();
    m_previewStack->setContentsMargins(0, 0, 0, 0);
    m_previewStack->addWidget(m_cameraPreviewWidget);
    m_previewStack->addWidget(m_phonePanel);
    layout->addLayout(m_previewStack, 100);
#else
    layout->addWidget(m_cameraPreviewWidget, 100);
#endif
    m_bottomStack = new QStackedLayout();
    m_bottomStack->setContentsMargins(0, 0, 0, 0);
    m_bottomStack->addWidget(m_status);
    m_bottomStack->addWidget(m_progress);
    auto *bottomLayout = new QHBoxLayout();
    bottomLayout->addWidget(m_pinWindow);
    bottomLayout->addLayout(m_bottomStack, 1);
    layout->addLayout(bottomLayout, 0);

    updateCameraDevices();

    const QByteArrayList backendIds = Scanner::core()->availableBackendIds();
    for (const QByteArray &backendId : backendIds) {
        const auto *backend = Scanner::core()->backendFromId(backendId);
        m_selectBackend->addItem(QIcon(backend->icon()), backend->name, backendId);
    }

    m_selectCamera->setCurrentIndex(-1);
    connect(m_selectCamera, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
#if defined(BS_HAS_PHONE_CAMERA)
        if (isPhoneCameraSelected()) {
            setPhoneCameraActive(true);
            return;
        }
        setPhoneCameraActive(false);
#endif
        if (index >= 0)
            m_capture->setCurrentCameraId(m_selectCamera->itemData(index).toByteArray());
    });
    m_selectBackend->setCurrentIndex(-1);
    connect(m_selectBackend, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (index >= 0)
            m_capture->setCurrentBackendId(m_selectBackend->itemData(index).toByteArray());
    });
    connect(m_selectItemType, &QButtonGroup::idClicked,
            this, [this](int id) {
        m_capture->setCurrentItemTypeFilter(BrickLink::core()->itemType(char(id)));
    });

    //TODO: move default ids to Capture?
    const QByteArray cameraId = Config::inst()->value(u"MainWindow/ItemScannerDialog/CameraId"_qs).toByteArray();
    int cameraIndex = m_selectCamera->findData(cameraId);
    m_selectCamera->setCurrentIndex(cameraIndex < 0 ? 0 : cameraIndex);

    const QByteArray backendId = Config::inst()->value(u"MainWindow/ItemScannerDialog/BackendId"_qs).toByteArray();
    int backendIndex = m_selectBackend->findData(backendId);
    m_selectBackend->setCurrentIndex(backendIndex < 0 ? 0 : backendIndex);

    languageChange();

    restoreGeometry(Config::inst()->value(u"MainWindow/ItemScannerDialog/Geometry"_qs).toByteArray());

    // QtMM bug: the camera preview is most likely just black without this
    QMetaObject::invokeMethod(this, [this]() {
          m_cameraPreviewWidget->resize(m_cameraPreviewWidget->size() + QSize(1, 1));
        }, Qt::QueuedConnection);

    m_pinWindow->setChecked(Config::inst()->value(u"MainWindow/ItemScannerDialog/Pinned"_qs, false).toBool());

    updateItemTypeFilters();
    connect(m_capture, &Scanner::Capture::supportedItemTypeFiltersChanged,
            this, &ItemScannerDialog::updateItemTypeFilters);
    connect(m_capture, &Scanner::Capture::currentItemTypeFilterChanged,
            this, &ItemScannerDialog::updateItemTypeFilters);

    connect(m_capture, &Scanner::Capture::stateChanged,
            this, [this](Scanner::Capture::State newState) {
        updateStatusText();

        if (newState == Scanner::Capture::State::Scanning)
            m_bottomStack->setCurrentWidget(m_progress);
        else
            m_bottomStack->setCurrentWidget(m_status);
    });

    connect(m_capture, &Scanner::Capture::captureAndScanFinished,
            this, [this](const QVector<const BrickLink::Item *> &items) {
        emit itemsScanned(items);
        if (!m_pinWindow->isChecked())
            accept();
    });
}

ItemScannerDialog::~ItemScannerDialog()
{
    Config::inst()->setValue(u"MainWindow/ItemScannerDialog/Geometry"_qs, saveGeometry());
    Config::inst()->setValue(u"MainWindow/ItemScannerDialog/CameraId"_qs, m_selectCamera->currentData().toByteArray());
    Config::inst()->setValue(u"MainWindow/ItemScannerDialog/BackendId"_qs, m_selectBackend->currentData().toByteArray());
    Config::inst()->setValue(u"MainWindow/ItemScannerDialog/Pinned"_qs, m_pinWindow->isChecked());
}

void ItemScannerDialog::checkSystemPermissions(QObject *context, const std::function<void(bool)> &callback)
{
    Scanner::Capture::checkSystemPermissions(context, callback);
}

void ItemScannerDialog::setItemType(const BrickLink::ItemType *itemType)
{
    m_capture->setCurrentItemTypeFilter(itemType);
}

#if defined(BS_HAS_PHONE_CAMERA)
void ItemScannerDialog::selectPhoneCamera()
{
    int phoneIndex = m_selectCamera->findData(PhoneCameraId);
    if (phoneIndex < 0)
        return;
    if (m_selectCamera->currentIndex() != phoneIndex) {
        // emits currentIndexChanged, which starts the phone camera server
        m_selectCamera->setCurrentIndex(phoneIndex);
    } else if (isVisible()) {
        setPhoneCameraActive(true);
    }
}
#endif

void ItemScannerDialog::updateCameraDevices()
{
    const auto allCameraDevices = QMediaDevices::videoInputs();

    const QByteArray oldCameraId = m_selectCamera->currentData().toByteArray();
    int newCurrentIndex = -1;

    {
        // Repopulating emits currentIndexChanged all by itself - adding the first item to an
        // empty combo box makes it the current one - which would switch cameras behind the
        // user's back whenever a device is plugged in or removed.
        const QSignalBlocker blocker(m_selectCamera);
        m_selectCamera->clear();

        const auto camIcon = QIcon::fromTheme(u"camera-photo"_qs);
        for (const auto &cameraDevice : allCameraDevices) {
            m_selectCamera->addItem(camIcon, cameraDevice.description(), cameraDevice.id());
            if (cameraDevice.id() == oldCameraId)
                newCurrentIndex = m_selectCamera->count() - 1;
        }
        if ((newCurrentIndex < 0) && !allCameraDevices.isEmpty())
            newCurrentIndex = 0;
        m_selectCamera->setCurrentIndex(newCurrentIndex);
    }
    m_capture->setCurrentCameraId(m_selectCamera->currentData().toByteArray());

#if defined(BS_HAS_PHONE_CAMERA)
    {
        const QSignalBlocker blocker(m_selectCamera);
        m_selectCamera->insertSeparator(m_selectCamera->count());
        m_selectCamera->addItem(QIcon::fromTheme(u"phone-camera"_qs, QIcon::fromTheme(u"camera-photo"_qs)),
                                tr("Phone Camera (Wi-Fi / QR)"), PhoneCameraId);
        if (oldCameraId == PhoneCameraId)
            m_selectCamera->setCurrentIndex(m_selectCamera->count() - 1);
    }
    if (isPhoneCameraSelected()) {
        setEnabled(true);
        setPhoneCameraActive(isVisible());
        updateStatusText();
        return;
    }
    setPhoneCameraActive(false);
#endif

    setEnabled(!allCameraDevices.isEmpty());
    updateStatusText();
}

void ItemScannerDialog::updateItemTypeFilters()
{
    const auto supportedItemTypes = m_capture->supportedItemTypeFilters();
    const auto *currentItemType = m_capture->currentItemTypeFilter();

    QAbstractButton *first = nullptr;
    bool checkedAny = false;

    const auto buttons = m_selectItemType->buttons();
    for (auto *b : buttons) {
        int id = m_selectItemType->id(b);
        const auto itt = BrickLink::core()->itemType(char(id));
        bool supported = !itt || supportedItemTypes.contains(itt);
        bool checked = supported && (itt == currentItemType);
        b->setVisible(supported);
        b->setChecked(checked);
        checkedAny = checkedAny || checked;
        if (!first && supported)
            first = b;
    }
    if (!checkedAny && first)
        first->setChecked(true);
}

void ItemScannerDialog::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    QDialog::changeEvent(e);
}

void ItemScannerDialog::keyPressEvent(QKeyEvent *e)
{
#if defined(BS_HAS_PHONE_CAMERA)
    if (isPhoneCameraSelected()) {
        QDialog::keyPressEvent(e);
        return;
    }
#endif
    if (e->key() == Qt::Key_Space)
        m_capture->captureAndScan();
    QDialog::keyPressEvent(e);
}

void ItemScannerDialog::languageChange()
{
    setWindowTitle(tr("Item Scanner"));
    updateStatusText();

    m_labelCamera->setText(tr("Camera"));
#if defined(BS_HAS_PHONE_CAMERA)
    m_phoneHint->setText(tr("Scan QR with your phone on the same Wi-Fi to snap parts"));
    m_phoneNewCode->setText(tr("New Session Code"));
    int phoneIndex = m_selectCamera->findData(PhoneCameraId);
    if (phoneIndex >= 0) {
        const QSignalBlocker blocker(m_selectCamera);
        m_selectCamera->setItemText(phoneIndex, tr("Phone Camera (Wi-Fi / QR)"));
    }
#endif
    m_labelBackend->setText(tr("Service"));
    m_labelItemType->setText(tr("Item type"));

    m_pinWindow->setToolTip(tr("Keep this window open"));
}

void ItemScannerDialog::updateStatusText()
{
#if defined(BS_HAS_PHONE_CAMERA)
    if (isPhoneCameraSelected()) {
        if (m_phoneStatusError)
            m_status->setText(u"<b>"_qs + m_phoneStatus.toHtmlEscaped() + u"</b>");
        else
            m_status->setText(m_phoneStatus.toHtmlEscaped());
        return;
    }
#endif
    switch (m_capture->state()) {
    case Scanner::Capture::State::Idle:
        if (m_selectCamera->count())
            m_status->setText(tr("Click into the camera preview or press Space to capture an image."));
        else
            m_status->setText(u"<b>" + tr("There is no camera connected to this computer.") + u"</b>");
        break;
    case Scanner::Capture::State::NoMatch:
        m_status->setText(u"<b>" + tr("No matching item found - try again.") + u"</b>");
        break;
    case Scanner::Capture::State::Error:
        m_status->setText(u"<b>"_qs + tr("An error occurred:") + u"</b><br>" + m_capture->lastError());
        break;
    default:
        break;
    }
}


void ItemScannerDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
#if defined(BS_HAS_PHONE_CAMERA)
    if (isPhoneCameraSelected())
        setPhoneCameraActive(true);
#endif
}

void ItemScannerDialog::hideEvent(QHideEvent *e)
{
#if defined(BS_HAS_PHONE_CAMERA)
    setPhoneCameraActive(false);
#endif
    QDialog::hideEvent(e);
}

#if defined(BS_HAS_PHONE_CAMERA)

bool ItemScannerDialog::isPhoneCameraSelected() const
{
    return m_selectCamera->currentData().toByteArray() == PhoneCameraId;
}

void ItemScannerDialog::setPhoneCameraActive(bool active)
{
    if (active && isPhoneCameraSelected()) {
        // an empty id releases the local webcam
        m_capture->setCurrentCameraId({ });
        m_previewStack->setCurrentWidget(m_phonePanel);

        if (!m_phoneCamera->isListening()) {
            if (m_phoneCamera->start())
                setPhoneStatus(tr("Scan QR with your phone on the same Wi-Fi to snap parts"));
            else
                setPhoneStatus(tr("Could not start the phone camera server:") + u' '
                               + m_phoneCamera->lastError(), true);
        }
        updatePhonePanel();
    } else {
        m_phoneCamera->stop();
        m_phoneScanId = 0;
        if (m_phoneScanning) {
            m_phoneScanning = false;
            m_progress->setRange(0, 100);
            m_bottomStack->setCurrentWidget(m_status);
        }
        m_previewStack->setCurrentWidget(m_cameraPreviewWidget);
    }
    updateStatusText();
}

void ItemScannerDialog::updatePhonePanel()
{
    if (m_phoneCamera->isListening()) {
        m_phoneQrImage = m_phoneCamera->qrImage(600);
        const QString url = m_phoneCamera->url().toString();
        m_phoneUrl->setText(u"<a href=\""_qs + url.toHtmlEscaped() + u"\">" + url.toHtmlEscaped()
                            + u"</a>");
        m_phoneNewCode->setEnabled(true);
    } else {
        m_phoneQrImage = { };
        m_phoneUrl->clear();
        m_phoneNewCode->setEnabled(false);
    }
    if (m_phoneQrImage.isNull()) {
        m_phoneQr->clear();
    } else {
        QSize target = m_phoneQr->size();
        int side = std::max(1, std::min(target.width(), target.height()));
        m_phoneQr->setPixmap(QPixmap::fromImage(m_phoneQrImage).scaled(side, side, Qt::KeepAspectRatio,
                                                                      Qt::FastTransformation));
    }
}

void ItemScannerDialog::scanPhoneImage(const QImage &image)
{
    if (!m_phoneCamera->isListening())
        return;

    // show the received photo instead of the QR code while it is being scanned
    QSize target = m_phoneQr->size();
    m_phoneQr->setPixmap(QPixmap::fromImage(image).scaled(target, Qt::KeepAspectRatio,
                                                         Qt::SmoothTransformation));

    m_phoneScanning = true;
    setPhoneStatus(tr("Scanning phone photo..."));
    m_progress->setRange(0, 0); // busy indicator
    m_bottomStack->setCurrentWidget(m_progress);

    m_phoneScanId = Scanner::core()->scan(image, m_capture->currentItemTypeFilter(),
                                          m_capture->currentBackendId());
    if (!m_phoneScanId) {
        m_phoneScanning = false;
        m_progress->setRange(0, 100);
        m_bottomStack->setCurrentWidget(m_status);
        setPhoneStatus(tr("Scanning failed"), true);
        updatePhonePanel();
    }
}

void ItemScannerDialog::setPhoneStatus(const QString &text, bool error)
{
    m_phoneStatus = text;
    m_phoneStatusError = error;
    updateStatusText();
}

#endif // BS_HAS_PHONE_CAMERA

#include "moc_itemscannerdialog.cpp"
