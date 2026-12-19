// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QBuffer>
#include <QHostAddress>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QImageReader>
#include <QNetworkInterface>
#include <QRandomGenerator>

#include <array>
#include <QTcpServer>

#include "phonecamera.h"
#include "qrcode.h"

using namespace Qt::StringLiterals;


namespace Scanner {

namespace {

constexpr qsizetype MaxUploadBytes = 15 * 1024 * 1024;
constexpr int MaxImagePixels = 80 * 1000 * 1000; // reject decompression bombs

QString makeToken()
{
    std::array<quint32, 4> words { };
    QRandomGenerator::system()->fillRange(words.data(), words.size());
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words.data()),
                                          qsizetype(words.size() * sizeof(quint32))).toHex());
}

// Picks the IPv4 address a phone on the same network is most likely able to reach.
QHostAddress lanAddress()
{
    QHostAddress best;
    int bestScore = -1;

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const auto &iface : interfaces) {
        const auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        const auto entries = iface.addressEntries();
        for (const auto &entry : entries) {
            const QHostAddress addr = entry.ip();
            if ((addr.protocol() != QAbstractSocket::IPv4Protocol) || addr.isLoopback()
                || addr.isLinkLocal()) {
                continue;
            }
            int score = addr.isPrivateUse() ? 2 : 1;
            if (flags.testFlag(QNetworkInterface::IsPointToPoint))
                score -= 1; // VPN tunnels etc.
            if (score > bestScore) {
                bestScore = score;
                best = addr;
            }
        }
    }
    return best.isNull() ? QHostAddress(QHostAddress::LocalHost) : best;
}

QByteArray pageHtml(const QString &token)
{
    QByteArray html = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>BrickStore Phone Camera</title>
<style>
body { font-family: -apple-system, system-ui, sans-serif; margin: 0; padding: 24px;
       text-align: center; background: #f4f4f4; color: #222; }
h1 { font-size: 1.4em; }
label.pick { display: block; margin: 24px auto; padding: 28px 16px; max-width: 420px;
             font-size: 1.4em; font-weight: 600; color: #fff; background: #2d6cdf;
             border-radius: 14px; cursor: pointer; }
label.pick.busy { background: #888; }
input[type=file] { position: absolute; width: 1px; height: 1px; opacity: 0; }
#status { font-size: 1.15em; margin-top: 16px; min-height: 1.5em; }
#status.error { color: #b00020; }
#preview { max-width: 90vw; max-height: 40vh; margin-top: 16px; border-radius: 8px; }
p.hint { color: #555; font-size: .95em; }
</style>
</head>
<body>
<h1>BrickStore Phone Camera</h1>
<p class="hint">Take a photo of the part. It is sent to BrickStore on your computer.</p>
<label class="pick" id="pick" for="photo">Take photo</label>
<input type="file" id="photo" accept="image/*" capture="environment">
<div id="status">Ready</div>
<img id="preview" alt="" hidden>
<script>
(function () {
  var token = "__TOKEN__";
  var input = document.getElementById("photo");
  var pick = document.getElementById("pick");
  var status = document.getElementById("status");
  var preview = document.getElementById("preview");
  var maxSide = 2000;

  function setStatus(text, error) {
    status.textContent = text;
    status.className = error ? "error" : "";
  }

  function send(blob) {
    setStatus("Uploading\u2026");
    pick.classList.add("busy");
    fetch("/s/" + token + "/upload", { method: "POST", body: blob,
                                       headers: { "Content-Type": "application/octet-stream" } })
      .then(function (r) {
        if (r.ok) {
          setStatus("Sent to BrickStore! Take another.");
        } else if (r.status === 403) {
          setStatus("This session code is no longer valid. Scan the QR code in BrickStore again.", true);
        } else {
          setStatus("BrickStore could not read this photo (" + r.status + "). Try again.", true);
        }
      })
      .catch(function () {
        setStatus("Could not reach BrickStore. Is the phone on the same Wi-Fi?", true);
      })
      .then(function () {
        pick.classList.remove("busy");
        input.value = "";
      });
  }

  function shrink(file, done) {
    var url = URL.createObjectURL(file);
    var img = new Image();
    img.onload = function () {
      var w = img.naturalWidth, h = img.naturalHeight;
      var scale = Math.min(1, maxSide / Math.max(w, h));
      if (scale === 1 && file.type === "image/jpeg" && file.size < 4 * 1024 * 1024) {
        URL.revokeObjectURL(url);
        done(file);
        return;
      }
      var canvas = document.createElement("canvas");
      canvas.width = Math.round(w * scale);
      canvas.height = Math.round(h * scale);
      canvas.getContext("2d").drawImage(img, 0, 0, canvas.width, canvas.height);
      URL.revokeObjectURL(url);
      canvas.toBlob(function (b) { done(b || file); }, "image/jpeg", 0.9);
    };
    img.onerror = function () { URL.revokeObjectURL(url); done(file); };
    img.src = url;
  }

  input.addEventListener("change", function () {
    var file = input.files && input.files[0];
    if (!file) return;
    if (preview.src) URL.revokeObjectURL(preview.src);
    preview.src = URL.createObjectURL(file);
    preview.hidden = false;
    shrink(file, send);
  });
})();
</script>
</body>
</html>
)HTML";
    html.replace("__TOKEN__", token.toLatin1());
    return html;
}

QHttpServerResponse jsonError(QHttpServerResponder::StatusCode code, const char *message)
{
    return QHttpServerResponse("application/json",
                               QByteArray("{\"ok\": false, \"error\": \"") + message + "\"}",
                               code);
}

} // namespace


class PhoneCameraServerPrivate
{
public:
    explicit PhoneCameraServerPrivate(PhoneCameraServer *q)
        : q(q)
    { }

    QHttpServerResponse handlePage(const QString &requestToken, const QHttpServerRequest &);
    QHttpServerResponse handleUpload(const QString &requestToken, const QHttpServerRequest &request);

    PhoneCameraServer *q;
    QHttpServer *http = nullptr;
    QTcpServer *tcp = nullptr;
    QString token;
    QHostAddress address;
    QString lastError;
};

QHttpServerResponse PhoneCameraServerPrivate::handlePage(const QString &requestToken,
                                                         const QHttpServerRequest &)
{
    if (this->token.isEmpty() || (requestToken != this->token))
        return QHttpServerResponse("text/plain; charset=utf-8",
                                   QByteArray("This session code is not valid. Scan the QR code in BrickStore again."),
                                   QHttpServerResponder::StatusCode::Forbidden);

    emit q->clientConnected();
    auto response = QHttpServerResponse("text/html; charset=utf-8", pageHtml(this->token));
    return response;
}

QHttpServerResponse PhoneCameraServerPrivate::handleUpload(const QString &requestToken,
                                                           const QHttpServerRequest &request)
{
    if (this->token.isEmpty() || (requestToken != this->token))
        return jsonError(QHttpServerResponder::StatusCode::Forbidden, "invalid session");

    const QByteArray body = request.body();
    if (body.size() > MaxUploadBytes)
        return jsonError(QHttpServerResponder::StatusCode::PayloadTooLarge, "image too large");
    if (body.isEmpty())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "empty body");

    QBuffer buffer;
    buffer.setData(body);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true); // apply EXIF orientation from phone cameras
    const QSize sz = reader.size();
    if (sz.isValid() && (qsizetype(sz.width()) * sz.height() > MaxImagePixels))
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "image too large");

    QImage image = reader.read();
    if (image.isNull())
        return jsonError(QHttpServerResponder::StatusCode::BadRequest, "not an image");

    emit q->imageReceived(image);
    return QHttpServerResponse("application/json", QByteArray("{\"ok\": true}"));
}

PhoneCameraServer::PhoneCameraServer(QObject *parent)
    : QObject(parent)
    , d(new PhoneCameraServerPrivate(this))
{ }

PhoneCameraServer::~PhoneCameraServer()
{
    stop();
}

bool PhoneCameraServer::start()
{
    if (isListening())
        return true;

    d->lastError.clear();
    d->http = new QHttpServer(this);
    d->tcp = new QTcpServer(this);

    if (!d->tcp->listen(QHostAddress::AnyIPv4, 0)) {
        d->lastError = d->tcp->errorString();
        stop();
        return false;
    }
    if (!d->http->bind(d->tcp)) {
        d->lastError = tr("Could not start the phone camera server.");
        stop();
        return false;
    }

    d->http->route(u"/s/<arg>"_s, QHttpServerRequest::Method::Get,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handlePage(token, request);
    });
    d->http->route(u"/s/<arg>/upload"_s, QHttpServerRequest::Method::Post,
                   [this](const QString &token, const QHttpServerRequest &request) {
        return d->handleUpload(token, request);
    });

    d->address = lanAddress();
    newSessionToken();
    return true;
}

void PhoneCameraServer::stop()
{
    // QHttpServer::bind() reparents the TCP server to the HTTP server, so deleting the HTTP
    // server also deletes the TCP server. Only delete the TCP server ourselves if it is not
    // owned by the HTTP server, otherwise this would be a double free (crash).
    QTcpServer *tcpServer = d->tcp;
    d->tcp = nullptr;
    if (d->http) {
        const bool ownedByHttp = tcpServer && (tcpServer->parent() == d->http);
        delete d->http;
        d->http = nullptr;
        if (ownedByHttp)
            tcpServer = nullptr;
    }
    if (tcpServer) {
        tcpServer->close();
        delete tcpServer;
    }
    d->token.clear();
}

bool PhoneCameraServer::isListening() const
{
    return d->tcp && d->tcp->isListening();
}

void PhoneCameraServer::newSessionToken()
{
    d->token = makeToken();
}

QUrl PhoneCameraServer::url() const
{
    if (!isListening())
        return { };
    QUrl url;
    url.setScheme(u"http"_s);
    url.setHost(d->address.toString());
    url.setPort(d->tcp->serverPort());
    url.setPath(u"/s/"_s + d->token);
    return url;
}

QImage PhoneCameraServer::qrImage(int size) const
{
    const QUrl u = url();
    return u.isEmpty() ? QImage() : qrCodeImage(u.toString(), size);
}

QString PhoneCameraServer::lastError() const
{
    return d->lastError;
}

} // namespace Scanner

#include "moc_phonecamera.cpp"
