// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <functional>

#include <QVector>
#include <QDialog>
#include <QImage>

#include "bricklink/global.h"

QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QProgressBar)
QT_FORWARD_DECLARE_CLASS(QStackedLayout)
QT_FORWARD_DECLARE_CLASS(QMediaDevices)

namespace Scanner {
class CameraPreviewWidget;
class Capture;
class PhoneCameraServer;
}


class ItemScannerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ItemScannerDialog(QWidget *parent = nullptr);
    ~ItemScannerDialog() override;

    static void checkSystemPermissions(QObject *context, const std::function<void(bool)> &callback);

    void setItemType(const BrickLink::ItemType *itemType);
#if defined(BS_HAS_PHONE_CAMERA)
    void selectPhoneCamera();
#endif

signals:
    void itemsScanned(const QVector<const BrickLink::Item *> &items);

protected:
    void changeEvent(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void updateCameraDevices();
    void updateItemTypeFilters();
    void updateStatusText();
    void languageChange();
#if defined(BS_HAS_PHONE_CAMERA)
    bool isPhoneCameraSelected() const;
    void setPhoneCameraActive(bool active);
    void updatePhonePanel();
    void scanPhoneImage(const QImage &image);
    void setPhoneStatus(const QString &text, bool error = false);
#endif

    QComboBox *m_selectCamera;
    QComboBox *m_selectBackend;
    QButtonGroup *m_selectItemType;
    QLabel *m_labelCamera;
    QLabel *m_labelBackend;
    QLabel *m_labelItemType;
    Scanner::CameraPreviewWidget *m_cameraPreviewWidget;
    QLabel *m_status;
    QProgressBar *m_progress;
    QStackedLayout *m_bottomStack;
    QToolButton *m_pinWindow;

    QMediaDevices *m_mediaDevices;
    Scanner::Capture *m_capture;
#if defined(BS_HAS_PHONE_CAMERA)
    Scanner::PhoneCameraServer *m_phoneCamera = nullptr;
    QStackedLayout *m_previewStack = nullptr;
    QWidget *m_phonePanel = nullptr;
    QLabel *m_phoneQr = nullptr;
    QLabel *m_phoneUrl = nullptr;
    QLabel *m_phoneHint = nullptr;
    QToolButton *m_phoneNewCode = nullptr;
    QImage m_phoneQrImage;
    uint m_phoneScanId = 0;
    bool m_phoneScanning = false;
    QString m_phoneStatus;
    bool m_phoneStatusError = false;
#endif
};
