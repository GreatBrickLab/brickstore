// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QColor>
#include <QImage>
#include <QRect>
#include <QVector>
#include <algorithm>

namespace Scanner {

// Pure C++/Qt clean-mat part segmenter for splitting multiple separated bricks out of a single
// photo. Estimates the mat background color from the image border (supporting both light and dark
// mats), thresholds foreground pixels adaptively, cleans noise/specular highlights with 3x3
// morphology, extracts connected components, and returns padded full-resolution bounding boxes in
// reading order (top-to-bottom rows, left-to-right).
class MultiPartSegmenter
{
public:
    struct Options {
        double sensitivity = 0.5;        // 0.0 (stricter) to 1.0 (more sensitive)
        double minAreaFraction = 0.0012; // 0.12% of working image area
        double maxAreaFraction = 0.75;   // 75% of working image area
        double paddingFraction = 0.15;   // 15% of max(w, h) added on each side
        int maxParts = 40;
        int maxWorkingDimension = 800;
        bool keepMask = false;
        bool greenBox = false; // account for webcam lighting, shadows, clutter and touching parts
        double maxThreshold = 0; // 0 keeps the unrestricted adaptive threshold
    };

    struct DetectedPart {
        QRect boundingBox;       // tight box in full-resolution image coordinates
        QRect paddedBox;         // padded & clamped box in full-resolution image coordinates
        double areaFraction = 0; // foreground pixel area / working image area
        int splitGroup = -1;     // same value for pieces cut from one connected blob
    };

    struct Result {
        QVector<DetectedPart> parts;
        QColor estimatedBackground;
        double thresholdUsed = 0;
        QImage cleanedMask;
        int ignoredBackgroundParts = 0;
        int splitParts = 0;
        QImage labels; // green-box mode only: RGB encodes part index + 1
        int labelAt(int x, int y, const QSize &sourceSize) const
        {
            if (labels.isNull() || sourceSize.isEmpty())
                return 0;
            const int lx = std::clamp(x * labels.width() / sourceSize.width(), 0, labels.width() - 1);
            const int ly = std::clamp(y * labels.height() / sourceSize.height(), 0, labels.height() - 1);
            return int(labels.pixel(lx, ly) & 0xffffffu);
        }
    };

    static Result segment(const QImage &source);
    static Result segment(const QImage &source, const Options &options);
    static QVector<QImage> cropParts(const QImage &source, const QVector<DetectedPart> &parts);
};

} // namespace Scanner
