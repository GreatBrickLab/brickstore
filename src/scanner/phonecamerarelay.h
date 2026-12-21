// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QUrl>

class QTimer;
class QWebSocket;

namespace Scanner {

class PhoneCameraRelayClient : public QObject
{
    Q_OBJECT
public:
    enum class Status {
        Disconnected,
        Connecting,
        Ready,
        PhoneConnected,
        FallbackToLocal,
    };
    Q_ENUM(Status)

    explicit PhoneCameraRelayClient(QObject *parent = nullptr);
    ~PhoneCameraRelayClient() override;

    void start(const QString &relayBaseUrl);
    void stop();

    Status status() const { return m_status; }
    QString statusMessage() const { return m_statusMessage; }
    bool isConnected() const { return m_status == Status::Ready || m_status == Status::PhoneConnected; }
    bool isPhoneConnected() const { return m_status == Status::PhoneConnected; }

    QString relayBaseUrl() const { return m_relayBaseUrl; }
    QString roomId() const { return m_roomId; }
    QString token() const { return m_token; }

    QUrl pairingUrl() const;
    QImage qrImage(int size = 240) const;

    void setActiveDrawer(const QString &drawer);
    void sendResultJson(const QJsonObject &obj);

    static QUrl buildDesktopWsUrl(const QString &relayBaseUrl, const QString &roomId, const QString &token);
    static QUrl buildPairingUrl(const QString &relayBaseUrl, const QString &roomId, const QString &token);

signals:
    void statusChanged(Scanner::PhoneCameraRelayClient::Status status, const QString &message);
    void phoneConnectedChanged(bool connected);
    void imageReceived(const QImage &image);
    void drawerCodeReceived(const QString &code);
    void actionRequested(const QString &action, int colorId);

private:
    void setStatus(Status st, const QString &msg);
    void openSocket();
    void scheduleReconnect();
    static QString generateRandomId(int len);

    QWebSocket *m_socket = nullptr;
    QTimer *m_pingTimer = nullptr;
    QTimer *m_connectTimeoutTimer = nullptr;
    QTimer *m_reconnectTimer = nullptr;

    QString m_relayBaseUrl;
    QString m_roomId;
    QString m_token;
    QString m_activeDrawer;
    QString m_statusMessage;
    Status m_status = Status::Disconnected;
    int m_reconnectAttempts = 0;
    bool m_stopping = false;
};

} // namespace Scanner
