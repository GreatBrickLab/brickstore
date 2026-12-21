// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QTimer>
#include <QUrlQuery>
#include <QWebSocket>

#include "phonecamerarelay.h"
#include "qrcode.h"

namespace Scanner {

static constexpr int kMaxBinaryFrameBytes = 4 * 1024 * 1024;
static constexpr int kPingIntervalMs = 25'000;
static constexpr int kConnectTimeoutMs = 5'000;
static bool s_allowInsecureLoopbackForTest = false;

void PhoneCameraRelayClient::setAllowInsecureLoopbackForTest(bool allow)
{
    s_allowInsecureLoopbackForTest = allow;
}

bool PhoneCameraRelayClient::allowInsecureLoopbackForTest()
{
    return s_allowInsecureLoopbackForTest;
}

QString PhoneCameraRelayClient::generateRandomId(int len)
{
    static constexpr char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
    constexpr quint32 kAlphaLen = static_cast<quint32>(sizeof(kAlphabet) - 1);
    QString out;
    out.reserve(len);
    auto *rng = QRandomGenerator::system();
    for (int i = 0; i < len; ++i)
        out.append(QLatin1Char(kAlphabet[rng->bounded(kAlphaLen)]));
    return out;
}

static bool isLoopbackHost(const QString &host)
{
    const QString h = host.toLower();
    return h == u"127.0.0.1"_qs || h == u"localhost"_qs || h == u"::1"_qs;
}

static QUrl normalizeBaseUrl(const QString &raw)
{
    QString trimmed = raw.trimmed();
    while (trimmed.endsWith(QLatin1Char('/')))
        trimmed.chop(1);
    if (trimmed.isEmpty())
        return {};
    if (!trimmed.contains(u"://"_qs))
        trimmed.prepend(u"https://"_qs);
    const QUrl u(trimmed);
    if (!u.isValid() || u.host().isEmpty())
        return {};
    const QString scheme = u.scheme().toLower();
    if (scheme == u"https"_qs || scheme == u"wss"_qs)
        return u;
    if ((scheme == u"http"_qs || scheme == u"ws"_qs)
        && s_allowInsecureLoopbackForTest && isLoopbackHost(u.host())) {
        return u;
    }
    // M7: Reject plain http:// and ws:// URLs
    return {};
}

QUrl PhoneCameraRelayClient::buildDesktopWsUrl(const QString &relayBaseUrl,
                                               const QString &roomId)
{
    QUrl u = normalizeBaseUrl(relayBaseUrl);
    if (!u.isValid() || roomId.isEmpty())
        return {};
    const QString scheme = u.scheme().toLower();
    if (scheme == u"https"_qs || scheme == u"wss"_qs)
        u.setScheme(u"wss"_qs);
    else if (scheme == u"http"_qs || scheme == u"ws"_qs)
        u.setScheme(u"ws"_qs);
    else
        return {};

    QString basePath = u.path();
    while (basePath.endsWith(QLatin1Char('/')))
        basePath.chop(1);
    u.setPath(basePath + u"/ws/desktop/"_qs + roomId);
    u.setQuery(QString());
    return u;
}

QUrl PhoneCameraRelayClient::buildPairingUrl(const QString &relayBaseUrl,
                                             const QString &roomId,
                                             const QString &pairToken)
{
    QUrl u = normalizeBaseUrl(relayBaseUrl);
    if (!u.isValid() || roomId.isEmpty() || pairToken.isEmpty())
        return {};
    const QString scheme = u.scheme().toLower();
    if (scheme == u"https"_qs || scheme == u"wss"_qs)
        u.setScheme(u"https"_qs);
    else if (scheme == u"http"_qs || scheme == u"ws"_qs)
        u.setScheme(u"http"_qs);
    else
        return {};

    QString basePath = u.path();
    while (basePath.endsWith(QLatin1Char('/')))
        basePath.chop(1);
    u.setPath(basePath + u"/s/"_qs + roomId);

    QUrlQuery query;
    query.addQueryItem(u"k"_qs, pairToken);
    u.setQuery(query);
    return u;
}

PhoneCameraRelayClient::PhoneCameraRelayClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this))
    , m_pingTimer(new QTimer(this))
    , m_connectTimeoutTimer(new QTimer(this))
    , m_reconnectTimer(new QTimer(this))
{
    m_pingTimer->setInterval(kPingIntervalMs);
    connect(m_pingTimer, &QTimer::timeout, this, [this]() {
        if (m_socket->state() == QAbstractSocket::ConnectedState)
            m_socket->sendTextMessage(u"ping"_qs);
    });

    m_connectTimeoutTimer->setSingleShot(true);
    m_connectTimeoutTimer->setInterval(kConnectTimeoutMs);
    connect(m_connectTimeoutTimer, &QTimer::timeout, this, [this]() {
        if (m_status == Status::Connecting && !m_stopping) {
            m_socket->abort();
            setStatus(Status::FallbackToLocal, tr("Relay offline — using Local Wi-Fi"));
            scheduleReconnect();
        }
    });

    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, [this]() {
        if (!m_stopping && !m_relayBaseUrl.isEmpty())
            openSocket();
    });

    connect(m_socket, &QWebSocket::connected, this, [this]() {
        m_connectTimeoutTimer->stop();
        m_reconnectTimer->stop();
        m_reconnectAttempts = 0;
        m_pingTimer->start();
        setStatus(Status::Ready, tr("Relay ready — scan QR on any network"));
        if (!m_activeDrawer.isEmpty())
            sendResultJson({ { u"activeDrawer"_qs, m_activeDrawer } });
    });

    connect(m_socket, &QWebSocket::disconnected, this, [this]() {
        m_pingTimer->stop();
        m_connectTimeoutTimer->stop();
        const bool wasPhone = (m_status == Status::PhoneConnected);
        if (wasPhone)
            emit phoneConnectedChanged(false);
        if (m_stopping) {
            setStatus(Status::Disconnected, tr("Relay disconnected"));
        } else {
            setStatus(Status::FallbackToLocal, tr("Relay offline — using Local Wi-Fi"));
            scheduleReconnect();
        }
    });

    connect(m_socket, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_stopping)
            return;
        m_pingTimer->stop();
        m_connectTimeoutTimer->stop();
        setStatus(Status::FallbackToLocal, tr("Relay offline — using Local Wi-Fi"));
        scheduleReconnect();
    });

    connect(m_socket, &QWebSocket::binaryMessageReceived, this, [this](const QByteArray &data) {
        if (data.isEmpty() || data.size() > kMaxBinaryFrameBytes)
            return;
        const QImage img = QImage::fromData(data);
        if (!img.isNull())
            emit imageReceived(img);
    });

    connect(m_socket, &QWebSocket::textMessageReceived, this, [this](const QString &msg) {
        if (msg == u"pong"_qs || msg == u"ping"_qs)
            return;
        const QJsonDocument doc = QJsonDocument::fromJson(msg.toUtf8());
        if (!doc.isObject())
            return;
        const QJsonObject obj = doc.object();
        const QString type = obj.value(u"type"_qs).toString();
        if (type == u"phone_connected"_qs) {
            setStatus(Status::PhoneConnected, tr("Phone connected (Cloud Relay)"));
            emit phoneConnectedChanged(true);
            if (!m_activeDrawer.isEmpty())
                sendResultJson({ { u"activeDrawer"_qs, m_activeDrawer } });
            return;
        }
        if (type == u"phone_disconnected"_qs) {
            setStatus(Status::Ready, tr("Relay ready — scan QR on any network"));
            emit phoneConnectedChanged(false);
            return;
        }
        if (type == u"command"_qs) {
            const QString action = obj.value(u"action"_qs).toString();
            if (action == u"barcode"_qs) {
                const QString code = obj.value(u"code"_qs).toString().trimmed();
                if (!code.isEmpty())
                    emit drawerCodeReceived(code);
            } else if (action == u"plus_one"_qs || action == u"plus1"_qs) {
                emit actionRequested(u"plus1"_qs, -1);
            } else if (action == u"undo"_qs) {
                emit actionRequested(u"undo"_qs, -1);
            } else if (action == u"next_drawer"_qs || action == u"nextDrawer"_qs) {
                emit actionRequested(u"nextDrawer"_qs, -1);
            } else if (action == u"set_color"_qs) {
                emit actionRequested(u"set_color"_qs, obj.value(u"colorId"_qs).toInt(-1));
            }
        }
    });
}

PhoneCameraRelayClient::~PhoneCameraRelayClient()
{
    stop();
}

void PhoneCameraRelayClient::start(const QString &relayBaseUrl)
{
    const QString trimmed = relayBaseUrl.trimmed();
    if (trimmed.isEmpty()) {
        stop();
        setStatus(Status::FallbackToLocal, tr("No Relay URL set — using Local Wi-Fi"));
        return;
    }
    const QUrl testUrl = normalizeBaseUrl(trimmed);
    if (!testUrl.isValid()) {
        stop();
        setStatus(Status::FallbackToLocal, tr("Relay URL must use HTTPS — using Local Wi-Fi"));
        return;
    }

    m_stopping = false;
    m_relayBaseUrl = trimmed;
    if (m_roomId.isEmpty())
        m_roomId = generateRandomId(12);
    if (m_desktopKey.isEmpty())
        m_desktopKey = generateRandomId(24);
    if (m_token.isEmpty() || m_token == m_desktopKey) {
        do {
            m_token = generateRandomId(24);
        } while (m_token == m_desktopKey);
    }
    m_reconnectAttempts = 0;

    openSocket();
}

void PhoneCameraRelayClient::stop()
{
    m_stopping = true;
    m_pingTimer->stop();
    m_connectTimeoutTimer->stop();
    m_reconnectTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->close();
    // H1/H2: Rotate room & both secrets when session ends
    m_roomId.clear();
    m_desktopKey.clear();
    m_token.clear();
    const bool wasPhone = (m_status == Status::PhoneConnected);
    setStatus(Status::Disconnected, tr("Relay stopped"));
    if (wasPhone)
        emit phoneConnectedChanged(false);
}

QUrl PhoneCameraRelayClient::pairingUrl() const
{
    if (m_relayBaseUrl.isEmpty() || m_roomId.isEmpty() || m_token.isEmpty())
        return {};
    return buildPairingUrl(m_relayBaseUrl, m_roomId, m_token);
}

QImage PhoneCameraRelayClient::qrImage(int size) const
{
    const QUrl u = pairingUrl();
    if (!u.isValid())
        return {};
    return qrCodeImage(u.toString(), size);
}

void PhoneCameraRelayClient::setActiveDrawer(const QString &drawer)
{
    m_activeDrawer = drawer;
    if (isConnected())
        sendResultJson({ { u"activeDrawer"_qs, m_activeDrawer } });
}

void PhoneCameraRelayClient::sendResultJson(const QJsonObject &obj)
{
    if (!isConnected() || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->sendTextMessage(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}

void PhoneCameraRelayClient::setStatus(Status st, const QString &msg)
{
    if (m_status == st && m_statusMessage == msg)
        return;
    m_status = st;
    m_statusMessage = msg;
    emit statusChanged(m_status, m_statusMessage);
}

void PhoneCameraRelayClient::openSocket()
{
    const QUrl wsUrl = buildDesktopWsUrl(m_relayBaseUrl, m_roomId);
    if (!wsUrl.isValid()) {
        setStatus(Status::FallbackToLocal, tr("Relay URL must use HTTPS — using Local Wi-Fi"));
        return;
    }
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
    setStatus(Status::Connecting, tr("Connecting to Cloud Relay…"));
    m_connectTimeoutTimer->start();

    QNetworkRequest req(wsUrl);
    req.setRawHeader("X-BrickStore-Desktop-Key", m_desktopKey.toUtf8());
    req.setRawHeader("X-BrickStore-Pair-Token", m_token.toUtf8());
    m_socket->open(req);
}

void PhoneCameraRelayClient::scheduleReconnect()
{
    if (m_stopping || m_relayBaseUrl.isEmpty())
        return;
    ++m_reconnectAttempts;
    const int delayMs = std::min(30'000, 2'000 * (1 << std::min(m_reconnectAttempts - 1, 4)));
    m_reconnectTimer->start(delayMs);
}

} // namespace Scanner
