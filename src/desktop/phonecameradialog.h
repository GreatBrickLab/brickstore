// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QImage>

QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QUrl)


// Small, non-modal window that only shows the QR code and URL for pairing a phone with the
// phone camera server, plus the current status. It does not own the server: closing it (Close
// button, window close button or Escape) just hides it, and the server keeps running.
class PhoneCameraDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PhoneCameraDialog(QWidget *parent = nullptr);

    // Shows the QR code for sessionUrl (an empty URL clears it, e.g. when the server is stopped).
    void setSessionUrl(const QUrl &sessionUrl);
    void setStatus(const QString &text, bool error = false);

signals:
    // The user pressed Disconnect: the owner should stop the phone camera server.
    void disconnectRequested();

protected:
    void changeEvent(QEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    void updateQrPixmap();
    void languageChange();

    QLabel *m_title;
    QLabel *m_qr;
    QLabel *m_url;
    QLabel *m_status;
    QPushButton *m_disconnect;
    QPushButton *m_close;
    QImage m_qrImage;
};
