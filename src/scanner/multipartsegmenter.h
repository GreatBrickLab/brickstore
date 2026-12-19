// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QColor>
#include <QImage>
#include <QRect>
#include <QVector>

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
    };

    struct DetectedPart {
        QRect boundingBox;       // tight box in full-resolution image coordinates
        QRect paddedBox;         // padded & clamped box in full-resolution image coordinates
        double areaFraction = 0; // foreground pixel area / working image area
    };

    struct Result {
        QVector<DetectedPart> parts;
        QColor estimatedBackground;
        double thresholdUsed = 0;
    };

    static Result segment(const QImage &source);
    static Result segment(const QImage &source, const Options &options);
    static QVector<QImage> cropParts(const QImage &source, const QVector<DetectedPart> &parts);
};

} // namespace Scanner
