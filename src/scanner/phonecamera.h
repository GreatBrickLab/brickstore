// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>

#include <memory>


namespace Scanner {

class PhoneCameraServerPrivate;

// Lets a phone on the same local network act as the camera for the item scanner.
//
// start() opens a small local HTTPS server (using an ephemeral self-signed certificate for the
// LAN IP, falling back to plain HTTP if TLS is unavailable) on all IPv4 interfaces and a random
// port. The session URL (url()) contains a random token that is generated for every start. A
// phone that opens this URL (for example by scanning qrImage()) gets a live 1-tap camera page
// (with a file-input fallback). Each photo the phone sends is decoded and emitted via
// imageReceived().
class PhoneCameraServer : public QObject
{
    Q_OBJECT

public:
    explicit PhoneCameraServer(QObject *parent = nullptr);
    ~PhoneCameraServer() override;

    bool start();
    void stop();
    bool isListening() const;
    bool isHttps() const;

    // Creates a new session token. The URL handed out before stops working.
    void newSessionToken();

    QUrl url() const;
    QImage qrImage(int size) const;
    QString lastError() const;

signals:
    void imageReceived(const QImage &image);
    void clientConnected();

private:
    std::unique_ptr<PhoneCameraServerPrivate> d;
};

} // namespace Scanner
