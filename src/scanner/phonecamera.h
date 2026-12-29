// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>
#include <QUrl>
#include <functional>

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

    // Desktop-side session memory. Operations are "connect", "get", "set" and "save".
    // The phone key is a hash; pairing tokens are never stored.
    using SessionHandler = std::function<QJsonObject(const QString &operation, const QString &phoneKey,
                                                     const QJsonObject &patch)>;
    void setSessionHandler(SessionHandler handler);

    // Active drawer (Remarks) shown on the phone page and set by drawer barcode scans.
    QString activeDrawer() const;
    void setActiveDrawer(const QString &drawer);

    // Push latest desktop recognition result back to the phone viewfinder (/api/last-scan).
    void setLastScanFeedback(const QJsonObject &feedback);
    QJsonObject lastScanFeedback() const;
    void setLastScanImage(const QByteArray &jpeg, bool catalog = false);
    bool lastScanImageIsCatalog() const;
    void setDocumentCounts(int lots, int pieces);
    void setPhoneLotPrice(double price, const QString &currency);
    // Small catalog pictures for the phone "other matches" chips, indexed like the candidates list.
    void setCandidateImages(const QVector<QByteArray> &jpegs);
    // Read-only catalog inventory (part-out list) of the last scanned item, for the phone Parts sheet.
    void setPhoneInventory(const QJsonObject &inventory, const QVector<QByteArray> &jpegs);

    // Opt-in fast path for the single-part desktop scanner. Other phone servers keep
    // the original upload protocol.
    void enableFastPhoneScans(std::function<void()> inventoryLoader);
    void requestPhoneFullFrame(const QString &clientScan, bool multipart);
    void finishPhoneClient(const QString &clientScan);

    // v2.5 color sync shared by /upload, /status, /api/last-scan and set_color.
    void setColorSync(const QJsonObject &sync);
    QJsonObject colorSync() const;

    // release/v2.9: versioned local camera API (/api/v1/status, /api/v1/snap) for a future
    // companion app, plus a UDP LAN discovery responder (port 45829) that only tells apps
    // where BrickStore is - never the pairing token.
    void setAutoAddEnabled(bool on);
    bool autoAddEnabled() const;
    bool isDiscoveryActive() const;
    quint16 discoveryPort() const;
    static quint16 defaultDiscoveryPort();
    // Pure helpers (unit-testable): build the discovery reply, and pull the image bytes out
    // of a raw JPEG body or a multipart/form-data body.
    QByteArray discoveryReply() const;
    static QByteArray imageBytesFromBody(const QByteArray &body, const QByteArray &contentType);

signals:
    void imageReceived(const QImage &image);
    void imageWithFallbackReceived(const QImage &image, const QImage &fullFrame);
    void clientImageReceived(const QImage &image, const QImage &fullFrame,
                             const QString &clientScan, bool deferred);
    void fullFrameReceived(const QString &clientScan, const QImage &image);
    // A full-size still sent by the phone's Send Photo button.
    void stillPhotoReceived(const QImage &image);
    // Live preview frame; never triggers recognition by itself.
    void liveFrameReceived(const QImage &image);
    void clientConnected();
    void documentCountsRequested();
    // A drawer code arrived from the phone (barcode scan or manual entry). The desktop
    // decides whether to accept it (after the verify prompt) and calls setActiveDrawer().
    void drawerCodeReceived(const QString &code);
    void activeDrawerChanged(const QString &drawer);
    void actionRequested(const QString &action, int colorId = -1);

private:
    std::unique_ptr<PhoneCameraServerPrivate> d;
};

} // namespace Scanner
