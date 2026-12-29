#include <QImage>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QObject>
#include <QRectF>
#include <QSizeF>
#include <QVector>
#include <QLoggingCategory>

#include "bricklink/global.h"

Q_DECLARE_LOGGING_CATEGORY(LogScanner)

namespace Scanner {

class CorePrivate;

class Core : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Core)

public:
    static Core *inst();
    ~Core() override;

    struct Backend {
        QByteArray id;
        QString    name;
        QByteArray itemTypeFilter; // "BCGIMOPS"
        int        preferredImageSize;
        QString    icon() const;
    };

    struct Result {
        // shouldn't be needed, but clang still lacks support for aggregate initialization
        Result(const BrickLink::Item *_item, double _score) : item(_item), score(_score) { }

        const BrickLink::Item *item = nullptr;
        double score = 0;
    };

    struct DetailedItemMatch {
        const BrickLink::Item *item = nullptr;
        double score = 0;
        QString rawId;
        QString rawName;
        QString rawType;
    };

    struct DetailedColorMatch {
        const BrickLink::Color *color = nullptr;
        double score = 0;
        QString rawId;
        QString rawName;
    };

    struct BoundingBox {
        QRectF rect;
        double score = 0;
        QSizeF imageSize;

        bool isValid() const { return rect.isValid() && !rect.isEmpty(); }
    };

    struct DetailedScanResult {
        QVector<DetailedItemMatch> items;
        QVector<DetailedItemMatch> extraAlternates;
        QVector<DetailedColorMatch> colors;
        BoundingBox boundingBox;
    };

    static DetailedScanResult parseBrickognizeDetailedJson(const QByteArray &jsonData,
                                                           bool resolveBrickLink = true);

    // v2.5.5: crops a scan photo to Brickognize's bounding box (scaled from bb.imageSize to the
    // photo's pixels when they differ) with ~9% padding, clamped to the image. Returns the
    // original photo when the box is missing/invalid or the crop would be degenerate.
    static QImage cropPhotoToBoundingBox(const QImage &photo, const BoundingBox &bb, double padding = 0.09);

    QByteArrayList availableBackendIds() const;
    void setDefaultBackendId(const QByteArray &id);
    QByteArray defaultBackendId() const;
    const Backend *backendFromId(const QByteArray &id) const;

    uint scan(const QImage &image, const BrickLink::ItemType *filter = nullptr,
              const QByteArray &backendId = { });

    // Supports multiple concurrent in-flight requests and optionally requests Brickognize color
    // prediction (predict_color=true) plus bounding box metadata.
    uint scanDetailed(const QImage &image, const BrickLink::ItemType *filter = nullptr,
                      bool predictColor = true, const QByteArray &backendId = { },
                      bool includeExtraAlternates = false);

signals:
    void scanFinished(uint id, const QVector<Scanner::Core::Result> &itemsAndScores);
    void scanFailed(uint id, const QString &error);

    void detailedScanFinished(uint id, const Scanner::Core::DetailedScanResult &result);
    void detailedScanFailed(uint id, const QString &error);

private:
    Core();
    static Core *s_inst;

    std::unique_ptr<CorePrivate> d;
};

inline Core *core() { return Core::inst(); }

} // namespace Scanner
