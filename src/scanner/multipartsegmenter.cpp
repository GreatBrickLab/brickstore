// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "multipartsegmenter.h"

namespace Scanner {

namespace {

int medianInt(std::vector<int> &values)
{
    if (values.empty())
        return 0;
    const size_t mid = values.size() / 2;
    std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid), values.end());
    return values[mid];
}

double medianDouble(std::vector<double> &values)
{
    if (values.empty())
        return 0.0;
    const size_t mid = values.size() / 2;
    std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid), values.end());
    return values[mid];
}

void erode3x3(const std::vector<uint8_t> &src, std::vector<uint8_t> &dst, int w, int h)
{
    dst.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    for (int y = 1; y < h - 1; ++y) {
        const size_t rowPrev = static_cast<size_t>(y - 1) * static_cast<size_t>(w);
        const size_t rowCurr = static_cast<size_t>(y) * static_cast<size_t>(w);
        const size_t rowNext = static_cast<size_t>(y + 1) * static_cast<size_t>(w);
        for (int x = 1; x < w - 1; ++x) {
            const size_t ux = static_cast<size_t>(x);
            const uint8_t allSet = static_cast<uint8_t>(
                src[rowPrev + ux - 1] & src[rowPrev + ux] & src[rowPrev + ux + 1] &
                src[rowCurr + ux - 1] & src[rowCurr + ux] & src[rowCurr + ux + 1] &
                src[rowNext + ux - 1] & src[rowNext + ux] & src[rowNext + ux + 1]);
            dst[rowCurr + ux] = allSet;
        }
    }
}

void dilate3x3(const std::vector<uint8_t> &src, std::vector<uint8_t> &dst, int w, int h)
{
    dst.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    for (int y = 0; y < h; ++y) {
        const int y0 = std::max(0, y - 1);
        const int y1 = std::min(h - 1, y + 1);
        const size_t rowOut = static_cast<size_t>(y) * static_cast<size_t>(w);
        for (int x = 0; x < w; ++x) {
            const int x0 = std::max(0, x - 1);
            const int x1 = std::min(w - 1, x + 1);
            uint8_t anySet = 0;
            for (int ny = y0; ny <= y1 && !anySet; ++ny) {
                const size_t rowN = static_cast<size_t>(ny) * static_cast<size_t>(w);
                for (int nx = x0; nx <= x1; ++nx) {
                    if (src[rowN + static_cast<size_t>(nx)]) {
                        anySet = 1;
                        break;
                    }
                }
            }
            dst[rowOut + static_cast<size_t>(x)] = anySet;
        }
    }
}

void sortReadingOrder(QVector<MultiPartSegmenter::DetectedPart> &parts)
{
    if (parts.size() <= 1)
        return;

    // Sort initially by vertical center
    std::sort(parts.begin(), parts.end(), [](const auto &a, const auto &b) {
        return a.boundingBox.center().y() < b.boundingBox.center().y();
    });

    // Group into horizontal rows where vertical centers are within 55% of the row's average height
    QVector<QVector<MultiPartSegmenter::DetectedPart>> rows;
    for (const auto &part : std::as_const(parts)) {
        const double cy = static_cast<double>(part.boundingBox.center().y());
        const double ph = static_cast<double>(std::max(1, part.boundingBox.height()));

        if (rows.isEmpty()) {
            rows.append({ part });
            continue;
        }

        auto &currentRow = rows.last();
        double sumCy = 0.0;
        double sumH = 0.0;
        for (const auto &rp : std::as_const(currentRow)) {
            sumCy += static_cast<double>(rp.boundingBox.center().y());
            sumH += static_cast<double>(std::max(1, rp.boundingBox.height()));
        }
        const double rowCount = static_cast<double>(currentRow.size());
        const double avgCy = sumCy / rowCount;
        const double avgH = sumH / rowCount;
        const double tolerance = 0.55 * std::max(avgH, ph);

        if (std::abs(cy - avgCy) <= tolerance) {
            currentRow.append(part);
        } else {
            rows.append({ part });
        }
    }

    parts.clear();
    for (auto &row : rows) {
        std::sort(row.begin(), row.end(), [](const auto &a, const auto &b) {
            return a.boundingBox.center().x() < b.boundingBox.center().x();
        });
        for (const auto &part : std::as_const(row))
            parts.append(part);
    }
}

} // namespace

MultiPartSegmenter::Result MultiPartSegmenter::segment(const QImage &source)
{
    return segment(source, Options{});
}

MultiPartSegmenter::Result MultiPartSegmenter::segment(const QImage &source, const Options &options)
{
    Result out;
    if (source.isNull() || source.width() < 8 || source.height() < 8)
        return out;

    const int maxDim = std::max(64, options.maxWorkingDimension);
    QImage work;
    if (source.width() > maxDim || source.height() > maxDim) {
        work = source.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGB32);
    } else {
        work = source.convertToFormat(QImage::Format_RGB32);
    }

    const int w = work.width();
    const int h = work.height();
    if (w < 8 || h < 8)
        return out;

    // 1. Estimate mat background color from the 5% border band around all 4 edges
    const int borderX = std::clamp(w / 20, 2, std::max(2, w / 4));
    const int borderY = std::clamp(h / 20, 2, std::max(2, h / 4));

    std::vector<int> borderR;
    std::vector<int> borderG;
    std::vector<int> borderB;
    const size_t estBorderCount = static_cast<size_t>(2 * borderY * w + 2 * borderX * h);
    borderR.reserve(estBorderCount);
    borderG.reserve(estBorderCount);
    borderB.reserve(estBorderCount);

    for (int y = 0; y < h; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(work.constScanLine(y));
        const bool isTopOrBottom = (y < borderY) || (y >= h - borderY);
        for (int x = 0; x < w; ++x) {
            if (!isTopOrBottom && x >= borderX && x < w - borderX)
                continue;
            const QRgb px = line[x];
            borderR.push_back(qRed(px));
            borderG.push_back(qGreen(px));
            borderB.push_back(qBlue(px));
        }
    }

    // Keep copies for distance computation before nth_element reorders them
    const std::vector<int> rawR = borderR;
    const std::vector<int> rawG = borderG;
    const std::vector<int> rawB = borderB;

    const int bgR = medianInt(borderR);
    const int bgG = medianInt(borderG);
    const int bgB = medianInt(borderB);
    out.estimatedBackground = QColor(bgR, bgG, bgB);

    // 2. Compute median distance and MAD on border pixels for adaptive thresholding
    std::vector<double> borderDists;
    borderDists.reserve(rawR.size());
    for (size_t i = 0; i < rawR.size(); ++i) {
        const double dr = static_cast<double>(rawR[i] - bgR);
        const double dg = static_cast<double>(rawG[i] - bgG);
        const double db = static_cast<double>(rawB[i] - bgB);
        borderDists.push_back(std::sqrt(dr * dr + dg * dg + db * db));
    }

    const double medDist = medianDouble(borderDists);
    std::vector<double> absDevs;
    absDevs.reserve(borderDists.size());
    for (double d : borderDists)
        absDevs.push_back(std::abs(d - medDist));
    const double mad = medianDouble(absDevs);

    const double sens = std::clamp(options.sensitivity, 0.0, 1.0);
    const double minFloor = 48.0 - 34.0 * sens; // 48 (sens=0) .. 31 (sens=0.5) .. 14 (sens=1.0)
    const double madMult = 7.5 - 4.5 * sens;    // 7.5 (sens=0) .. 5.25 (sens=0.5) .. 3.0 (sens=1.0)
    const double threshold = std::max(minFloor, medDist + madMult * std::max(mad, 1.0));
    const double thresholdSq = threshold * threshold;
    out.thresholdUsed = threshold;

    // 3. Build binary foreground mask
    const size_t totalPixels = static_cast<size_t>(w) * static_cast<size_t>(h);
    std::vector<uint8_t> mask(totalPixels, 0);
    for (int y = 0; y < h; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(work.constScanLine(y));
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(w);
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const double dr = static_cast<double>(qRed(px) - bgR);
            const double dg = static_cast<double>(qGreen(px) - bgG);
            const double db = static_cast<double>(qBlue(px) - bgB);
            if ((dr * dr + dg * dg + db * db) > thresholdSq)
                mask[rowOffset + static_cast<size_t>(x)] = 1;
        }
    }

    // 4. Morphological cleanup: 3x3 opening (noise removal) + 3x3 closing (bridge specular highlights)
    std::vector<uint8_t> tmp(totalPixels, 0);
    erode3x3(mask, tmp, w, h);
    dilate3x3(tmp, mask, w, h);
    dilate3x3(mask, tmp, w, h);
    erode3x3(tmp, mask, w, h);

    // 5. Connected-component labeling (8-connectivity BFS)
    std::vector<uint8_t> visited(totalPixels, 0);
    std::vector<int> queue;
    queue.reserve(1024);

    const double minAreaFrac = std::clamp(options.minAreaFraction, 0.0, 0.5);
    const double maxAreaFrac = std::clamp(options.maxAreaFraction, 0.05, 1.0);
    const int minPixels = std::max(16, static_cast<int>(std::round(minAreaFrac * static_cast<double>(totalPixels))));
    const int maxPixels = static_cast<int>(std::round(maxAreaFrac * static_cast<double>(totalPixels)));
    const double scaleX = static_cast<double>(source.width()) / static_cast<double>(w);
    const double scaleY = static_cast<double>(source.height()) / static_cast<double>(h);
    const double padFrac = std::clamp(options.paddingFraction, 0.0, 1.0);
    const QRect fullBounds = source.rect();

    static constexpr int kDx[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
    static constexpr int kDy[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };

    QVector<DetectedPart> detected;

    for (int sy = 0; sy < h; ++sy) {
        const size_t startRow = static_cast<size_t>(sy) * static_cast<size_t>(w);
        for (int sx = 0; sx < w; ++sx) {
            const size_t startIdx = startRow + static_cast<size_t>(sx);
            if (!mask[startIdx] || visited[startIdx])
                continue;

            visited[startIdx] = 1;
            queue.clear();
            queue.push_back(sy * w + sx);

            int minX = sx;
            int maxX = sx;
            int minY = sy;
            int maxY = sy;
            int count = 0;
            size_t head = 0;

            while (head < queue.size()) {
                const int cur = queue[head++];
                const int cy = cur / w;
                const int cx = cur % w;
                ++count;

                if (cx < minX) minX = cx;
                if (cx > maxX) maxX = cx;
                if (cy < minY) minY = cy;
                if (cy > maxY) maxY = cy;

                for (int dir = 0; dir < 8; ++dir) {
                    const int nx = cx + kDx[dir];
                    const int ny = cy + kDy[dir];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h)
                        continue;
                    const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                    if (mask[nIdx] && !visited[nIdx]) {
                        visited[nIdx] = 1;
                        queue.push_back(ny * w + nx);
                    }
                }
            }

            if (count < minPixels || count > maxPixels)
                continue;

            const int bw = maxX - minX + 1;
            const int bh = maxY - minY + 1;
            const double bboxFrac = static_cast<double>(bw * bh) / static_cast<double>(totalPixels);
            if (bboxFrac > maxAreaFrac)
                continue;

            // Reject frame-spanning background leaks touching all 4 edges
            if (minX == 0 && maxX == w - 1 && minY == 0 && maxY == h - 1)
                continue;

            // Map back to full-resolution coordinates
            const int fx0 = std::clamp(static_cast<int>(std::floor(static_cast<double>(minX) * scaleX)), 0, source.width() - 1);
            const int fy0 = std::clamp(static_cast<int>(std::floor(static_cast<double>(minY) * scaleY)), 0, source.height() - 1);
            const int fx1 = std::clamp(static_cast<int>(std::ceil(static_cast<double>(maxX + 1) * scaleX)) - 1, fx0, source.width() - 1);
            const int fy1 = std::clamp(static_cast<int>(std::ceil(static_cast<double>(maxY + 1) * scaleY)) - 1, fy0, source.height() - 1);

            const QRect tightBox(QPoint(fx0, fy0), QPoint(fx1, fy1));
            const int pad = static_cast<int>(std::round(static_cast<double>(std::max(tightBox.width(), tightBox.height())) * padFrac));
            const QRect padded = tightBox.adjusted(-pad, -pad, pad, pad).intersected(fullBounds);

            DetectedPart part;
            part.boundingBox = tightBox;
            part.paddedBox = padded;
            part.areaFraction = static_cast<double>(count) / static_cast<double>(totalPixels);
            detected.append(part);
        }
    }

    // Cap to maxParts largest components if needed, then sort in reading order
    const int maxParts = std::max(1, options.maxParts);
    if (detected.size() > maxParts) {
        std::sort(detected.begin(), detected.end(), [](const auto &a, const auto &b) {
            return a.areaFraction > b.areaFraction;
        });
        detected.resize(maxParts);
    }

    sortReadingOrder(detected);
    out.parts = std::move(detected);
    return out;
}

QVector<QImage> MultiPartSegmenter::cropParts(const QImage &source, const QVector<DetectedPart> &parts)
{
    QVector<QImage> crops;
    if (source.isNull() || parts.isEmpty())
        return crops;

    crops.reserve(parts.size());
    const QRect bounds = source.rect();
    for (const auto &part : parts) {
        const QRect r = part.paddedBox.intersected(bounds);
        crops.append(r.isValid() && !r.isEmpty() ? source.copy(r) : QImage());
    }
    return crops;
}

} // namespace Scanner
