// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only
#include "utility/addperf.h"

#include <algorithm>

#include <QDebug>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <QLoggingCategory>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QHttpMultiPart>
#include <QBuffer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

#include "bricklink/core.h"
#include "bricklink/item.h"
#include "core.h"

Q_LOGGING_CATEGORY(LogScanner, "scanner")

namespace Scanner {

namespace {

QString formatBrickognize422Error(const QByteArray &body)
{
    const auto json = QJsonDocument::fromJson(body);
    const auto jsonDetails = json[u"detail"_qs].toArray();
    QStringList errorStrings;
    errorStrings.reserve(jsonDetails.size());
    for (const auto jsonDetail : jsonDetails) {
        QString str = jsonDetail[u"msg"_qs].toString() + u" (type: "
                      + jsonDetail[u"type"_qs].toString() + u")";
        const auto locs = jsonDetail[u"loc"_qs].toArray();
        if (!locs.isEmpty()) {
            QStringList locList;
            locList.reserve(locs.size());
            for (const auto loc : locs)
                locList << loc.toVariant().toString();
            str = str + u" at [" + locList.join(u", ") + u']';
        }
        errorStrings << str;
    }
    return u"Brickognize failed: "_qs + errorStrings.join(u", ");
}

char brickognizeTypeToItemTypeId(const QString &type)
{
    if (type == u"part")
        return 'P';
    if (type == u"set")
        return 'S';
    if (type == u"fig")
        return 'M';
    return 0;
}

const BrickLink::Item *resolveBrickLinkItem(char itemTypeId, const QString &itemId)
{
    if (auto *item = BrickLink::core()->item(itemTypeId, itemId.toLatin1()))
        return item;

    auto *inc = new BrickLink::Incomplete;
    inc->m_item_id = itemId.toLatin1();
    inc->m_itemtype_id = itemTypeId;
    BrickLink::Lot lot;
    lot.setIncomplete(inc);
    const auto lastMonth = QDateTime::currentDateTime().addMonths(-3);

    if (BrickLink::core()->resolveIncomplete(&lot, 0, lastMonth)
            != BrickLink::Core::ResolveResult::Fail) {
        return lot.item();
    }
    return nullptr;
}

constexpr int RecognitionTimeoutMs = 20000;

QString networkErrorText(const QNetworkReply *reply)
{
    if (reply->error() == QNetworkReply::OperationCanceledError
            || reply->error() == QNetworkReply::TimeoutError)
        return Core::tr("The recognition service did not answer in time. Please try again.");
    return reply->errorString();
}

QNetworkReply *postBrickognizeImage(QNetworkAccessManager *nam, const QUrl &url,
                                    const QImage &image, int preferredImageSize,
                                    bool avoidUpscaling = false)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    const QImage prepared = avoidUpscaling && image.width() <= preferredImageSize
            && image.height() <= preferredImageSize
        ? image
        : image.scaled({ preferredImageSize, preferredImageSize }, Qt::KeepAspectRatio);
    prepared.save(&buffer, "JPG");
    buffer.close();

    QNetworkRequest req(url);
    const QString ua = QCoreApplication::applicationName() + u'/' + QCoreApplication::applicationVersion();
    req.setHeader(QNetworkRequest::UserAgentHeader, ua);
    req.setRawHeader("Accept", "application/json");
    // give up if nothing is sent or received for this long (Qt has no limit by default)
    req.setTransferTimeout(RecognitionTimeoutMs);

    auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart imagePart;
    imagePart.setHeader(QNetworkRequest::ContentTypeHeader, u"image/jpg"_qs);
    imagePart.setHeader(QNetworkRequest::ContentLengthHeader, data.size());
    imagePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                        u"form-data; name=\"query_image\"; filename=\"capture.jpg\""_qs);
    imagePart.setBody(data);
    multiPart->append(imagePart);

    QNetworkReply *reply = nam->post(req, multiPart);
    multiPart->setParent(reply);
    return reply;
}

} // namespace

class CorePrivate
{
public:
    QNetworkAccessManager *nam = nullptr;
    QByteArray defaultBackendId;
    QVector<Core::Backend> availableBackends;

    QHash<QByteArray, bool> scanning;
    uint nextId = 0;
};


Core *Core::s_inst = nullptr;

Core *Core::inst()
{
    if (!s_inst)
        s_inst = new Core();
    return s_inst;
}

Core::~Core()
{
    s_inst = nullptr;
}

Core::Core()
    : QObject()
    , d(new CorePrivate)
{
    d->nam = new QNetworkAccessManager(this);

    d->availableBackends = {
        { "brickognize", u"Brickognize.com"_qs, "PSM", 1024 }
    };
    d->defaultBackendId = d->availableBackends.constFirst().id;
}

Core::DetailedScanResult Core::parseBrickognizeDetailedJson(const QByteArray &jsonData,
                                                            bool resolveBrickLink)
{
    DetailedScanResult result;
    const auto doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject())
        return result;

    const QJsonObject root = doc.object();

    // Parse items[]
    const auto jsonItems = root.value(u"items"_qs).toArray();
    result.items.reserve(jsonItems.size());
    for (const auto &val : jsonItems) {
        const QJsonObject obj = val.toObject();
        DetailedItemMatch match;
        match.rawId = obj.value(u"id"_qs).toString();
        match.rawName = obj.value(u"name"_qs).toString();
        match.rawType = obj.value(u"type"_qs).toString();
        match.score = obj.value(u"score"_qs).toDouble();

        if (resolveBrickLink && !match.rawId.isEmpty()) {
            const char itemTypeId = brickognizeTypeToItemTypeId(match.rawType);
            match.item = resolveBrickLinkItem(itemTypeId, match.rawId);
            if (!match.item) {
                qCWarning(LogScanner) << "Brickognize returned an unresolved match! type:"
                                      << match.rawType << "id:" << match.rawId;
            }
        }
        result.items.append(std::move(match));
    }
    std::sort(result.items.begin(), result.items.end(), [](const auto &a, const auto &b) {
        return a.score > b.score;
    });

    // Parse colors[]
    const auto jsonColors = root.value(u"colors"_qs).toArray();
    result.colors.reserve(jsonColors.size());
    for (const auto &val : jsonColors) {
        const QJsonObject obj = val.toObject();
        DetailedColorMatch match;
        match.rawId = obj.value(u"id"_qs).toVariant().toString();
        match.rawName = obj.value(u"name"_qs).toString();
        match.score = obj.value(u"score"_qs).toDouble();

        if (resolveBrickLink) {
            bool ok = false;
            const uint colorId = match.rawId.toUInt(&ok);
            if (ok)
                match.color = BrickLink::core()->color(colorId);
            if (!match.color && !match.rawName.isEmpty())
                match.color = BrickLink::core()->colorFromName(match.rawName);
        }
        result.colors.append(std::move(match));
    }
    std::sort(result.colors.begin(), result.colors.end(), [](const auto &a, const auto &b) {
        return a.score > b.score;
    });

    // Parse bounding_box
    const QJsonValue bbVal = root.value(u"bounding_box"_qs);
    if (bbVal.isObject()) {
        const QJsonObject bb = bbVal.toObject();
        const double left = bb.value(u"left"_qs).toDouble();
        const double upper = bb.value(u"upper"_qs).toDouble();
        const double right = bb.value(u"right"_qs).toDouble();
        const double lower = bb.value(u"lower"_qs).toDouble();
        result.boundingBox.rect = QRectF(QPointF(left, upper), QPointF(right, lower)).normalized();
        result.boundingBox.score = bb.value(u"score"_qs).toDouble();
        result.boundingBox.imageSize = QSizeF(bb.value(u"image_width"_qs).toDouble(),
                                              bb.value(u"image_height"_qs).toDouble());
    }

    return result;
}

QByteArrayList Core::availableBackendIds() const
{
    QByteArrayList result;
    result.reserve(d->availableBackends.size());
    for (const auto &b : std::as_const(d->availableBackends))
        result << b.id;
    return result;
}

void Core::setDefaultBackendId(const QByteArray &id)
{
    if (backendFromId(id))
        d->defaultBackendId = id;
}

QByteArray Core::defaultBackendId() const
{
    return d->defaultBackendId;
}

const Core::Backend *Core::backendFromId(const QByteArray &id) const
{
    for (const auto &b : std::as_const(d->availableBackends)) {
        if (b.id == id)
            return &b;
    }
    return nullptr;
}

uint Core::scan(const QImage &image, const BrickLink::ItemType *filter, const QByteArray &backendId)
{
    auto *backend = backendFromId(backendId.isEmpty() ? defaultBackendId() : backendId);
    if (!backend)
        return 0;

    if (d->scanning.contains(backend->id)) {
        qCCritical(LogScanner) << "Called scan while another scan is still is progress";
        return 0;
    }

    char itemTypeId = filter ? filter->id() : char(0);
    if (itemTypeId && !backend->itemTypeFilter.contains(itemTypeId)) {
        qCWarning(LogScanner) << "Backend can not filter on the request item-type" << itemTypeId;
        itemTypeId = 0;
    }

    d->scanning[backend->id] = true;

    uint scanId = ++d->nextId;
    if (!scanId) // overflow
        scanId = ++d->nextId;

    if (backend->id == "brickognize") {
        QString path = u"/predict/"_qs;

        if (itemTypeId == 'P')
            path.append(u"parts/");
        else if (itemTypeId == 'M')
            path.append(u"figs/");
        else if (itemTypeId == 'S')
            path.append(u"sets/");

        const QUrl url(u"https://api.brickognize.com"_qs + path);
        QNetworkReply *reply = postBrickognizeImage(d->nam, url, image, backend->preferredImageSize);

        connect(reply, &QNetworkReply::finished, this, [this, reply, scanId, resolvedBackendId = backend->id]() {
            const auto statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toUInt();

            if (!statusCode) {
                emit scanFailed(scanId, networkErrorText(reply));
            } else if (statusCode == 422) {
                emit scanFailed(scanId, formatBrickognize422Error(reply->readAll()));
            } else if (statusCode != 200) {
                emit scanFailed(scanId, u"Brickognize returned an invalid status code: "_qs
                                            + QString::number(statusCode));
            } else {
                const auto detailed = parseBrickognizeDetailedJson(reply->readAll(), true);
                QVector<Result> itemsAndScores;
                itemsAndScores.reserve(detailed.items.size());
                for (const auto &m : detailed.items) {
                    if (m.item)
                        itemsAndScores.emplace_back(m.item, m.score);
                }
                emit scanFinished(scanId, itemsAndScores);
            }
            d->scanning.remove(resolvedBackendId);
            reply->deleteLater();
        });
    }

    return scanId;
}

uint Core::scanDetailed(const QImage &image, const BrickLink::ItemType *filter,
                        bool predictColor, const QByteArray &backendId, bool includeExtraAlternates)
{
    auto *backend = backendFromId(backendId.isEmpty() ? defaultBackendId() : backendId);
    if (!backend || image.isNull())
        return 0;

    char itemTypeId = filter ? filter->id() : char(0);
    if (itemTypeId && !backend->itemTypeFilter.contains(itemTypeId)) {
        qCWarning(LogScanner) << "Backend can not filter on the request item-type" << itemTypeId;
        itemTypeId = 0;
    }

    uint scanId = ++d->nextId;
    if (!scanId) // overflow
        scanId = ++d->nextId;

    if (backend->id == "brickognize") {
        QString path = u"/predict/"_qs;

        if (itemTypeId == 'P')
            path.append(u"parts/");
        else if (itemTypeId == 'M')
            path.append(u"figs/");
        else if (itemTypeId == 'S')
            path.append(u"sets/");

        QUrl url(u"https://api.brickognize.com"_qs + path);
        if (predictColor)
            url.setQuery(u"predict_color=true"_qs);
        if (includeExtraAlternates) {
            QString query = url.query();
            if (!query.isEmpty())
                query += u"&"_qs;
            query += u"top_k_items=10&min_similarity_items=0"_qs;
            url.setQuery(query);
        }

        QElapsedTimer timer;
        timer.start();
        QNetworkReply *reply = postBrickognizeImage(d->nam, url, image, backend->preferredImageSize,
                                                    includeExtraAlternates);
        const qint64 prepareMs = timer.elapsed();

        connect(reply, &QNetworkReply::finished, this, [this, reply, scanId, includeExtraAlternates, timer, prepareMs]() {
            if (includeExtraAlternates)
                qCInfo(LogScanner) << "Phone recognition" << scanId << "prepare" << prepareMs
                                   << "ms, request" << timer.elapsed() << "ms";
            const auto statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toUInt();

            if (!statusCode) {
                emit detailedScanFailed(scanId, networkErrorText(reply));
            } else if (statusCode == 422) {
                emit detailedScanFailed(scanId, formatBrickognize422Error(reply->readAll()));
            } else if (statusCode != 200) {
                emit detailedScanFailed(scanId, u"Brickognize returned an invalid status code: "_qs
                                                    + QString::number(statusCode));
            } else {
                auto detailed = parseBrickognizeDetailedJson(reply->readAll(), true);
                if (includeExtraAlternates) {
                    // Preserve the service's previous default threshold for automatic identification.
                    QVector<DetailedItemMatch> primary;
                    for (const auto &item : std::as_const(detailed.items)) {
                        if (item.score >= 0.5)
                            primary.append(item);
                        else
                            detailed.extraAlternates.append(item);
                    }
                    detailed.items = primary;
                }
                emit detailedScanFinished(scanId, detailed);
            }
            reply->deleteLater();
        });
    }

    return scanId;
}

QString Core::Backend::icon() const
{
    return u":/Scanner/service_"_qs + QString::fromLatin1(id);
}


QImage Core::cropPhotoToBoundingBox(const QImage &photo, const BoundingBox &bb, double padding)
{
    ADD_PERF("crop");
    if (photo.isNull() || !bb.isValid())
        return photo;
    const double baseW = (bb.imageSize.width() > 0.0) ? bb.imageSize.width() : double(photo.width());
    const double baseH = (bb.imageSize.height() > 0.0) ? bb.imageSize.height() : double(photo.height());
    const double sx = double(photo.width()) / baseW;
    const double sy = double(photo.height()) / baseH;
    QRectF r(bb.rect.x() * sx, bb.rect.y() * sy, bb.rect.width() * sx, bb.rect.height() * sy);
    if (!r.isValid() || r.width() < 1.0 || r.height() < 1.0)
        return photo;
    const double pad = std::max(0.0, padding);
    r.adjust(-r.width() * pad, -r.height() * pad, r.width() * pad, r.height() * pad);
    const QRect crop = r.toAlignedRect().intersected(photo.rect());
    if (crop.width() < 2 || crop.height() < 2)
        return photo;
    return photo.copy(crop);
}

} // namespace Scanner

#include "moc_core.cpp"

