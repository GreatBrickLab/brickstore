#include "utility/addperf.h"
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


namespace {

struct BoxComponent {
    std::vector<int> pixels;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int splitGroup = -1;
};

double boxDist(QRgb a, QRgb b)
{
    const double r = qRed(a) - qRed(b), g = qGreen(a) - qGreen(b), bl = qBlue(a) - qBlue(b);
    return std::sqrt(r * r + g * g + bl * bl);
}

bool solve3(double a[3][4], double out[3])
{
    for (int c = 0; c < 3; ++c) {
        int p = c;
        for (int r = c + 1; r < 3; ++r)
            if (std::abs(a[r][c]) > std::abs(a[p][c]))
                p = r;
        if (std::abs(a[p][c]) < 1e-9)
            return false;
        if (p != c)
            for (int k = c; k < 4; ++k)
                std::swap(a[p][k], a[c][k]);
        const double d = a[c][c];
        for (int k = c; k < 4; ++k)
            a[c][k] /= d;
        for (int r = 0; r < 3; ++r) {
            if (r == c)
                continue;
            const double f = a[r][c];
            for (int k = c; k < 4; ++k)
                a[r][k] -= f * a[c][k];
        }
    }
    for (int i = 0; i < 3; ++i)
        out[i] = a[i][3];
    return true;
}

std::vector<BoxComponent> boxComponents(const std::vector<uint8_t> &mask, int w, int h)
{
    std::vector<BoxComponent> result;
    std::vector<uint8_t> seen(mask.size(), 0);
    for (int s = 0; s < w * h; ++s) {
        if (!mask[size_t(s)] || seen[size_t(s)])
            continue;
        BoxComponent c;
        c.x0 = c.x1 = s % w;
        c.y0 = c.y1 = s / w;
        c.pixels.push_back(s);
        seen[size_t(s)] = 1;
        for (size_t i = 0; i < c.pixels.size(); ++i) {
            const int p = c.pixels[i], x = p % w, y = p / w;
            c.x0 = std::min(c.x0, x); c.x1 = std::max(c.x1, x);
            c.y0 = std::min(c.y0, y); c.y1 = std::max(c.y1, y);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h)
                        continue;
                    const int n = ny * w + nx;
                    if (mask[size_t(n)] && !seen[size_t(n)]) {
                        seen[size_t(n)] = 1;
                        c.pixels.push_back(n);
                    }
                }
            }
        }
        result.push_back(std::move(c));
    }
    return result;
}

struct Split {
    bool valid = false;
    double score = 0;
    std::vector<uint8_t> side; // 1 = second side
};

// Find a seam that follows a narrow neck or a continuous boundary between touching parts.
Split findBoxSplit(const QImage &im, const BoxComponent &c, bool vertical)
{
    Split result;
    const int w = im.width();
    const int cw = vertical ? c.x1 - c.x0 + 1 : c.y1 - c.y0 + 1;
    const int ch = vertical ? c.y1 - c.y0 + 1 : c.x1 - c.x0 + 1;
    if (cw < 18 || ch < 10)
        return result;

    auto global = [&](int x, int y) {
        return vertical ? (c.y0 + y) * w + c.x0 + x
                        : (c.y0 + x) * w + c.x0 + y;
    };
    std::vector<uint8_t> local(size_t(cw * ch), 0);
    for (int p : c.pixels) {
        const int x = vertical ? p % w - c.x0 : p / w - c.y0;
        const int y = vertical ? p / w - c.y0 : p % w - c.x0;
        local[size_t(y * cw + x)] = 1;
    }
    auto at = [&](int x, int y) -> bool {
        return x >= 0 && y >= 0 && x < cw && y < ch && local[size_t(y * cw + x)];
    };
    auto pix = [&](int x, int y) -> QRgb {
        x = std::clamp(x, 0, cw - 1);
        y = std::clamp(y, 0, ch - 1);
        const int p = global(x, y);
        return im.pixel(p % w, p / w);
    };

    // Ordered costs over a local window let the seam follow a diagonal contact edge.
    std::vector<double> cost(size_t(cw * ch), 0);
    std::vector<double> seam(size_t(cw * ch), 0);
    for (int y = 0; y < ch; ++y) {
        for (int x = 1; x < cw; ++x) {
            const bool l = at(x - 1, y), r = at(x, y);
            if (!l && !r) {
                cost[size_t(y * cw + x)] = 0;
                seam[size_t(y * cw + x)] = 1;
                continue;
            }
            if (!l || !r) {
                cost[size_t(y * cw + x)] = 0.15;
                seam[size_t(y * cw + x)] = 1;
                continue;
            }
            double edge = 0;
            for (int d = -1; d <= 1; ++d) {
                const QRgb a = pix(x - 2 + d, y), b = pix(x + 1 + d, y);
                const QRgb m = pix(x + d, y);
                const double contrast = boxDist(a, b);
                const double la = (qRed(a) + qGreen(a) + qBlue(a)) / 3.0;
                const double lb = (qRed(b) + qGreen(b) + qBlue(b)) / 3.0;
                const double lm = (qRed(m) + qGreen(m) + qBlue(m)) / 3.0;
                const double dark = std::max(0.0, (la + lb) / 2.0 - lm);
                edge = std::max(edge, std::max(contrast, dark * 1.8));
            }
            const double e = std::clamp((edge - 25.0) / 85.0, 0.0, 1.0);
            cost[size_t(y * cw + x)] = 1.0 - 0.8 * e;
            seam[size_t(y * cw + x)] = e;
        }
    }

    std::vector<int> counts(size_t(cw), 0);
    std::vector<int> top(size_t(cw), ch), bottom(size_t(cw), -1);
    for (int x = 0; x < cw; ++x) {
        for (int y = 0; y < ch; ++y) {
            if (at(x, y)) {
                ++counts[size_t(x)];
                top[size_t(x)] = std::min(top[size_t(x)], y);
                bottom[size_t(x)] = y;
            }
        }
    }

    const int lo = std::max(3, int(cw * 0.28));
    const int hi = std::min(cw - 3, int(cw * 0.72));
    double best = 1e9;
    std::vector<int> bestPath;

    const int radius = std::max(4, int(std::min(cw, ch) * 0.30));
    for (int center = lo; center <= hi; center += 2) {
        const int xa = std::max(2, center - radius / 2);
        const int xb = std::min(cw - 2, center + radius / 2);
        // Restrict to a slanted band; use two candidate slants to follow perspective.
        for (int slant : { -1, 0, 1 }) {
            Q_UNUSED(xa);
            Q_UNUSED(xb);
            std::vector<double> dp(size_t(cw), 1e9), next(size_t(cw), 1e9);
            std::vector<int> parent(size_t(cw * ch), -1);
            for (int y = 0; y < ch; ++y) {
                std::fill(next.begin(), next.end(), 1e9);
                const int expected = center + int(std::lround(slant * 0.85 * (y - ch / 2.0)));
                const int band = std::max(3, cw / 18);
                for (int x = 2; x < cw - 2; ++x) {
                    if (std::abs(x - expected) > band)
                        continue;
                    double prev = 0;
                    int from = x;
                    if (y > 0) {
                        prev = 1e9;
                        for (int dx = -2; dx <= 2; ++dx) {
                            const int px = x + dx;
                            if (px < 2 || px >= cw - 2)
                                continue;
                            const double v = dp[size_t(px)] + 0.025 * std::abs(dx);
                            if (v < prev) {
                                prev = v;
                                from = px;
                            }
                        }
                    }
                    next[size_t(x)] = prev + cost[size_t(y * cw + x)];
                    parent[size_t(y * cw + x)] = from;
                }
                dp.swap(next);
            }
            int end = 2;
            for (int x = 2; x < cw - 2; ++x)
                if (dp[size_t(x)] < dp[size_t(end)])
                    end = x;
            const double value = dp[size_t(end)] / ch;
            if (value >= best || value >= 1e8)
                continue;

            std::vector<int> path(size_t(ch), end);
            for (int y = ch - 1; y > 0; --y)
                path[size_t(y - 1)] = parent[size_t(y * cw + path[size_t(y)])];

            // Require a visible indentation in the silhouette, or a gap; an internal
            // edge on a single brick (for example between its top and front) is not enough.
            const int reach = std::max(4, cw / 5);
            const int band = std::max(3, cw / 18);
            int notch = 0;
            const int cx = std::clamp(path[size_t(ch / 2)], 0, cw - 1);
            for (int x = std::max(1, cx - band); x <= std::min(cw - 2, cx + band); ++x) {
                int lt = ch, lb = -1, rt = ch, rb = -1;
                for (int k = 2; k <= reach; ++k) {
                    if (x - k >= 0 && counts[size_t(x - k)]) {
                        lt = std::min(lt, top[size_t(x - k)]);
                        lb = std::max(lb, bottom[size_t(x - k)]);
                    }
                    if (x + k < cw && counts[size_t(x + k)]) {
                        rt = std::min(rt, top[size_t(x + k)]);
                        rb = std::max(rb, bottom[size_t(x + k)]);
                    }
                }
                if (lb < 0 || rb < 0)
                    continue;
                const int upper = top[size_t(x)] - std::max(lt, rt);
                const int lower = std::min(lb, rb) - bottom[size_t(x)];
                notch = std::max(notch, std::max(0, upper) + std::max(0, lower));
            }

            int cutCount = 0, evidence = 0;
            std::vector<uint8_t> side(size_t(w * im.height()), 0);
            int leftArea = 0, rightArea = 0;
            for (int y = 0; y < ch; ++y) {
                const int x = path[size_t(y)];
                if (at(x - 1, y) || at(x, y)) {
                    ++cutCount;
                    if (seam[size_t(y * cw + x)] >= 0.25)
                        ++evidence;
                }
                for (int xx = 0; xx < cw; ++xx) {
                    if (!at(xx, y))
                        continue;
                    if (xx >= x) {
                        side[size_t(global(xx, y))] = 1;
                        ++rightArea;
                    } else {
                        ++leftArea;
                    }
                }
            }
            const int total = leftArea + rightArea;
            if (!total || std::min(leftArea, rightArea) < total * 0.28)
                continue;
            const double evidenceRatio = cutCount ? double(evidence) / cutCount : 0;
            const bool narrow = cutCount < ch * 0.48;
            const bool indented = notch >= std::max(3, int(ch * 0.10));
            if ((!indented && !narrow) || value > 0.55 || (evidenceRatio < 0.45 && !indented))
                continue;

            best = value;
            result.valid = true;
            result.score = 1.0 - value;
            result.side = std::move(side);
            bestPath = std::move(path);
        }
    }
    Q_UNUSED(bestPath);
    return result;
}

BoxComponent makeComponent(std::vector<int> pixels, int w)
{
    BoxComponent c;
    c.pixels = std::move(pixels);
    if (!c.pixels.empty()) {
        c.x0 = c.x1 = c.pixels.front() % w;
        c.y0 = c.y1 = c.pixels.front() / w;
        for (int p : c.pixels) {
            c.x0 = std::min(c.x0, p % w); c.x1 = std::max(c.x1, p % w);
            c.y0 = std::min(c.y0, p / w); c.y1 = std::max(c.y1, p / w);
        }
    }
    return c;
}

struct BoxShape {
    int w = 0, h = 0, area = 0;
    double cx = 0, cy = 0;
    std::vector<uint8_t> mask = std::vector<uint8_t>(32 * 32, 0);
    std::vector<double> lum = std::vector<double>(32 * 32, 0);
    double mean = 0;
};

BoxShape boxShape(const QImage &im, const BoxComponent &c)
{
    BoxShape b;
    b.w = c.x1 - c.x0 + 1;
    b.h = c.y1 - c.y0 + 1;
    b.area = int(c.pixels.size());
    const int w = im.width();
    std::vector<uint8_t> local(size_t(b.w * b.h), 0);
    for (int p : c.pixels) {
        const int x = p % w, y = p / w;
        b.cx += x; b.cy += y;
        local[size_t((y - c.y0) * b.w + x - c.x0)] = 1;
    }
    b.cx /= std::max(1, b.area);
    b.cy /= std::max(1, b.area);
    int n = 0;
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const int sx = std::min(b.w - 1, (2 * x + 1) * b.w / 64);
            const int sy = std::min(b.h - 1, (2 * y + 1) * b.h / 64);
            if (local[size_t(sy * b.w + sx)]) {
                const QRgb p = im.pixel(c.x0 + sx, c.y0 + sy);
                const int k = y * 32 + x;
                b.mask[size_t(k)] = 1;
                b.lum[size_t(k)] = (qRed(p) + qGreen(p) + qBlue(p)) / 3.0;
                b.mean += b.lum[size_t(k)];
                ++n;
            }
        }
    }
    b.mean /= std::max(1, n);
    return b;
}

// A cut is accepted only when both sides look like complete, repeated parts.
bool repeatedSplit(const QImage &im, const BoxComponent &left, const BoxComponent &right)
{
    if (left.pixels.empty() || right.pixels.empty())
        return false;
    const auto ratio = [](double a, double b) {
        return std::min(a, b) >= 0.80 * std::max(a, b);
    };
    if (!ratio(double(left.pixels.size()), double(right.pixels.size()))
            || !ratio(left.x1 - left.x0 + 1, right.x1 - right.x0 + 1)
            || !ratio(left.y1 - left.y0 + 1, right.y1 - right.y0 + 1))
        return false;
    const BoxShape a = boxShape(im, left), b = boxShape(im, right);
    const double separation = std::hypot((a.cx - b.cx) / ((a.w + b.w) * 0.5),
                                         (a.cy - b.cy) / ((a.h + b.h) * 0.5));
    if (separation < 0.86)
        return false;

    int intersection = 0, united = 0;
    double error = 0, product = 0, va = 0, vb = 0;
    const double scale = (a.mean + 8.0) / (b.mean + 8.0);
    for (int k = 0; k < 32 * 32; ++k) {
        const bool pa = a.mask[size_t(k)], pb = b.mask[size_t(k)];
        united += pa || pb;
        if (pa && pb) {
            ++intersection;
            error += std::abs(a.lum[size_t(k)] - b.lum[size_t(k)] * scale);
            const double x = a.lum[size_t(k)] - a.mean;
            const double y = b.lum[size_t(k)] - b.mean;
            product += x * y; va += x * x; vb += y * y;
        }
    }
    if (!intersection || double(intersection) / united < 0.85)
        return false;
    if (error / intersection > 25.0)
        return false;
    // Flat synthetic or plain parts have little texture; detailed parts must repeat it.
    const double da = std::sqrt(va / intersection), db = std::sqrt(vb / intersection);
    if (da > 8.0 && db > 8.0 && product / std::sqrt(va * vb) < 0.45)
        return false;

    // Reject a cut through a broad, continuous surface of one part.
    const int w = im.width(), h = im.height();
    std::vector<uint8_t> labels(size_t(w * h), 0);
    for (int p : left.pixels) labels[size_t(p)] = 1;
    for (int p : right.pixels) labels[size_t(p)] = 2;
    int contact = 0, continuous = 0;
    for (int p : left.pixels) {
        const int x = p % w, y = p / w;
        static constexpr int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        for (const auto &d : dirs) {
            const int nx = x + d[0], ny = y + d[1];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h || labels[size_t(ny * w + nx)] != 2)
                continue;
            ++contact;
            const int ax = std::clamp(x - 2 * d[0], 0, w - 1);
            const int ay = std::clamp(y - 2 * d[1], 0, h - 1);
            const int bx = std::clamp(nx + 2 * d[0], 0, w - 1);
            const int by = std::clamp(ny + 2 * d[1], 0, h - 1);
            const QRgb qa = im.pixel(ax, ay), qb = im.pixel(bx, by);
            const QRgb q1 = im.pixel(x, y), q2 = im.pixel(nx, ny);
            const double contrast = std::max(boxDist(qa, qb), boxDist(q1, q2));
            const double la = (qRed(qa) + qGreen(qa) + qBlue(qa)) / 3.0;
            const double lb = (qRed(qb) + qGreen(qb) + qBlue(qb)) / 3.0;
            const double l1 = (qRed(q1) + qGreen(q1) + qBlue(q1)) / 3.0;
            const double l2 = (qRed(q2) + qGreen(q2) + qBlue(q2)) / 3.0;
            const double dark = (la + lb) / 2.0 - std::min(l1, l2);
            if (contrast < 30.0 && dark < 15.0)
                ++continuous;
            break;
        }
    }
    const double extent = std::sqrt(double(std::min(a.area, b.area)));
    if (contact > extent * 1.5)
        return false;
    if (contact > 8 && continuous > contact * 0.55)
        return false;
    return true;
}

} // namespace


namespace {

Scanner::MultiPartSegmenter::Result greenBoxSegment(const QImage &source,
                                                   const Scanner::MultiPartSegmenter::Options &options)
{
    using Seg = Scanner::MultiPartSegmenter;
    Seg::Result out;
    if (source.isNull() || source.width() < 8 || source.height() < 8)
        return out;

    const int maxDim = std::clamp(options.maxWorkingDimension, 64, 500);
    QImage im;
    if (source.width() > maxDim || source.height() > maxDim)
        im = source.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGB32);
    else
        im = source.convertToFormat(QImage::Format_RGB32);
    const int w = im.width(), h = im.height();
    if (w < 8 || h < 8)
        return out;

    struct Sample { double u, v; QRgb p; };
    std::vector<Sample> border;
    const int bx = std::max(1, w / 25), by = std::max(1, h / 25);
    for (int y = 0; y < h; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            if (x < bx || y < by || x >= w - bx || y >= h - by)
                border.push_back({ double(x) / w - 0.5, double(y) / h - 0.5, line[x] });
        }
    }

    // Choose the dominant border color so a strip of clutter doesn't shift the background.
    std::vector<int> bins(512, 0);
    auto bin = [](QRgb p) { return (qRed(p) / 32) * 64 + (qGreen(p) / 32) * 8 + qBlue(p) / 32; };
    for (const auto &b : border)
        ++bins[size_t(bin(b.p))];
    int dominant = 0, dominantScore = -1;
    for (int i = 0; i < 512; ++i) {
        int score = 0;
        const int r = i / 64, g = (i / 8) % 8, b = i % 8;
        for (int dr = -1; dr <= 1; ++dr)
            for (int dg = -1; dg <= 1; ++dg)
                for (int db = -1; db <= 1; ++db) {
                    const int rr = r + dr, gg = g + dg, bb = b + db;
                    if (rr >= 0 && rr < 8 && gg >= 0 && gg < 8 && bb >= 0 && bb < 8)
                        score += bins[size_t(rr * 64 + gg * 8 + bb)];
                }
        if (score > dominantScore) {
            dominantScore = score;
            dominant = i;
        }
    }
    const QRgb seed = qRgb((dominant / 64) * 32 + 16, ((dominant / 8) % 8) * 32 + 16,
                           (dominant % 8) * 32 + 16);

    double plane[3][3] = {
        { 0, 0, double(qRed(seed)) },
        { 0, 0, double(qGreen(seed)) },
        { 0, 0, double(qBlue(seed)) }
    };
    for (int iter = 0; iter < 3; ++iter) {
        for (int ch = 0; ch < 3; ++ch) {
            double a[3][4] = {};
            for (const auto &b : border) {
                bool use = false;
                if (iter == 0) {
                    use = boxDist(b.p, seed) < 100;
                } else {
                    const QRgb predicted = qRgb(
                        std::clamp(int(plane[0][0] * b.u + plane[0][1] * b.v + plane[0][2]), 0, 255),
                        std::clamp(int(plane[1][0] * b.u + plane[1][1] * b.v + plane[1][2]), 0, 255),
                        std::clamp(int(plane[2][0] * b.u + plane[2][1] * b.v + plane[2][2]), 0, 255));
                    use = boxDist(b.p, predicted) < 65;
                }
                if (!use)
                    continue;
                const double v[3] = { b.u, b.v, 1.0 };
                const double val = ch == 0 ? qRed(b.p) : ch == 1 ? qGreen(b.p) : qBlue(b.p);
                for (int r = 0; r < 3; ++r) {
                    for (int c = 0; c < 3; ++c)
                        a[r][c] += v[r] * v[c];
                    a[r][3] += v[r] * val;
                }
            }
            double solved[3];
            if (solve3(a, solved))
                for (int k = 0; k < 3; ++k)
                    plane[ch][k] = solved[k];
        }
    }

    const QRgb bg = qRgb(std::clamp(int(std::lround(plane[0][2])), 0, 255),
                         std::clamp(int(std::lround(plane[1][2])), 0, 255),
                         std::clamp(int(std::lround(plane[2][2])), 0, 255));
    QImage corrected(w, h, QImage::Format_RGB32);
    QImage shadowFree(w, h, QImage::Format_RGB32);
    std::vector<uint8_t> shadow(size_t(w * h), 0);
    for (int y = 0; y < h; ++y) {
        const auto *src = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        auto *dst = reinterpret_cast<QRgb *>(corrected.scanLine(y));
        auto *clean = reinterpret_cast<QRgb *>(shadowFree.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const double u = double(x) / w - 0.5, v = double(y) / h - 0.5;
            const double lr = plane[0][0] * u + plane[0][1] * v + plane[0][2];
            const double lg = plane[1][0] * u + plane[1][1] * v + plane[1][2];
            const double lb = plane[2][0] * u + plane[2][1] * v + plane[2][2];
            const QRgb p = src[x];
            const QRgb c = qRgb(std::clamp(int(std::lround(qRed(p) - lr + qRed(bg))), 0, 255),
                                std::clamp(int(std::lround(qGreen(p) - lg + qGreen(bg))), 0, 255),
                                std::clamp(int(std::lround(qBlue(p) - lb + qBlue(bg))), 0, 255));
            dst[x] = c;

            const double norm = lr * lr + lg * lg + lb * lb;
            const double k = norm > 1 ? (qRed(p) * lr + qGreen(p) * lg + qBlue(p) * lb) / norm : 1;
            const double er = qRed(p) - k * lr, eg = qGreen(p) - k * lg, eb = qBlue(p) - k * lb;
            const double residual = std::sqrt(er * er + eg * eg + eb * eb);
            const bool isShadow = norm > 3 * 55 * 55 && k >= 0.48 && k <= 1.0 && residual < 20.0;
            shadow[size_t(y * w + x)] = isShadow ? 1 : 0;
            clean[x] = isShadow ? bg : c;
        }
    }

    Seg::Options inner = options;
    inner.greenBox = false;
    inner.maxThreshold = 72.0;
    inner.minAreaFraction = std::max(inner.minAreaFraction, 0.003);
    inner.maxAreaFraction = 0.90;
    inner.maxWorkingDimension = maxDim;
    inner.keepMask = true;

    // The corrected images have a uniform background color.
    Seg::Result base = Seg::segment(corrected, inner);
    Seg::Result cleared = Seg::segment(shadowFree, inner);

    auto foreground = [&](const QImage &, const Seg::Result &seg) {
        std::vector<uint8_t> mask(size_t(w * h), 0);
        if (seg.cleanedMask.size() == QSize(w, h)) {
            for (int y = 0; y < h; ++y)
                std::copy(seg.cleanedMask.constScanLine(y), seg.cleanedMask.constScanLine(y) + w,
                          mask.begin() + std::ptrdiff_t(y * w));
        }
        return mask;
    };
    auto baseMask = foreground(corrected, base);
    auto clearMask = foreground(shadowFree, cleared);

    auto select = [&](std::vector<BoxComponent> comps, bool reportIgnored, int *ignored) {
        std::vector<BoxComponent> kept;
        const int minPixels = std::max(16, int(w * h * inner.minAreaFraction));
        for (auto &c : comps) {
            const int area = int(c.pixels.size());
            if (area < minPixels)
                continue;
            int edges = 0;
            edges += c.x0 <= 1;
            edges += c.y0 <= 1;
            edges += c.x1 >= w - 2;
            edges += c.y1 >= h - 2;
            const int cw = c.x1 - c.x0 + 1, ch = c.y1 - c.y0 + 1;
            const double fill = double(area) / double(cw * ch);
            const bool spans = (cw >= w * 0.88 && (c.x0 <= 1 || c.x1 >= w - 2) && ch < h * 0.45)
                    || (ch >= h * 0.88 && (c.y0 <= 1 || c.y1 >= h - 2) && cw < w * 0.45);
            const bool borderStrip = edges > 0 && (
                    (c.y0 <= 1 && ch < h * 0.22 && cw > w * 0.55)
                    || (c.y1 >= h - 2 && ch < h * 0.30 && cw > w * 0.55)
                    || (c.x0 <= 1 && cw < w * 0.22 && ch > h * 0.55)
                    || (c.x1 >= w - 2 && cw < w * 0.22 && ch > h * 0.55));
            const bool edgeFragment = edges > 0 && area < w * h * 0.025
                    && ((c.y0 <= 1 || c.y1 >= h - 2 || c.x0 <= 1 || c.x1 >= w - 2));
            if (spans || borderStrip || edgeFragment || (edges >= 3) || (edges > 0 && fill < 0.18)) {
                if (ignored) ++*ignored;
                Q_UNUSED(reportIgnored);
                continue;
            }
            kept.push_back(std::move(c));
        }
        return kept;
    };

    // Keep only components retained by MultiPartSegmenter.
    auto regions = [&](const std::vector<uint8_t> &mask, const Seg::Result &seg) {
        std::vector<uint8_t> limited(mask.size(), 0);
        for (const auto &c : boxComponents(mask, w, h)) {
            for (const auto &p : seg.parts) {
                const QRect b = p.boundingBox;
                const QRect cb(c.x0, c.y0, c.x1 - c.x0 + 1, c.y1 - c.y0 + 1);
                if (b == cb) {
                    for (int px : c.pixels)
                        limited[size_t(px)] = 1;
                    break;
                }
            }
        }
        return limited;
    };

    int ignoredBase = 0, ignoredClear = 0;
    auto baseParts = select(boxComponents(regions(baseMask, base), w, h), true, &ignoredBase);

    // Preserve gray or dark objects whose whole body resembles a shadow.
    // Only remove shadow pixels that belong to a component with a substantial non-shadow core.
    auto mixed = clearMask;
    for (const auto &c : baseParts) {
        int core = 0;
        for (int p : c.pixels)
            if (!shadow[size_t(p)])
                ++core;
        if (core < int(c.pixels.size()) * 0.35) {
            for (int p : c.pixels)
                mixed[size_t(p)] = baseMask[size_t(p)];
        }
    }
    auto clearParts = select(boxComponents(mixed, w, h), true, &ignoredClear);

    std::vector<BoxComponent> parts;
    int ignored = 0;
    if (clearParts.size() > baseParts.size() && !clearParts.empty()) {
        parts = std::move(clearParts);
        ignored = ignoredClear;
    } else {
        parts = std::move(baseParts);
        ignored = ignoredBase;
    }

    // Drop small fragments and background specks relative to the main parts.
    int largest = 0;
    for (const auto &c : parts)
        largest = std::max(largest, int(c.pixels.size()));
    {
        std::vector<BoxComponent> kept;
        for (auto &c : parts) {
            if (int(c.pixels.size()) < largest * 0.18) {
                ++ignored;
                continue;
            }
            kept.push_back(std::move(c));
        }
        parts = std::move(kept);
    }

    // Remove flat strips of background that are cut off by the crop border.
    {
        std::vector<BoxComponent> kept;
        for (auto &c : parts) {
            const int cw = c.x1 - c.x0 + 1, ch = c.y1 - c.y0 + 1;
            const bool horizontal = (c.y0 <= 1 || c.y1 >= h - 2)
                    && ch <= h * 0.16 && cw >= ch * 3;
            const bool vertical = (c.x0 <= 1 || c.x1 >= w - 2)
                    && cw <= w * 0.16 && ch >= cw * 3;
            if (horizontal || vertical) {
                ++ignored;
                continue;
            }
            kept.push_back(std::move(c));
        }
        parts = std::move(kept);
    }

    // Recover fragments of a low-contrast part when weak foreground connects them.
    // Only merge existing components; leave clearly separated parts unchanged.
    if (parts.size() > 1) {
        const double threshold = base.thresholdUsed > 0 ? base.thresholdUsed : 31.0;
        const double weakThreshold = std::max(16.0, threshold * 0.48);
        std::vector<uint8_t> weak(size_t(w * h), 0);
        for (int y = 0; y < h; ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(corrected.constScanLine(y));
            for (int x = 0; x < w; ++x) {
                const size_t k = size_t(y * w + x);
                if (!shadow[k] && boxDist(line[x], bg) > weakThreshold)
                    weak[k] = 1;
            }
        }
        for (const auto &c : parts)
            for (int px : c.pixels)
                weak[size_t(px)] = 1;

        std::vector<int> owner(size_t(w * h), -1);
        for (size_t i = 0; i < parts.size(); ++i)
            for (int px : parts[i].pixels)
                owner[size_t(px)] = int(i);

        std::vector<uint8_t> merged(parts.size(), 0);
        std::vector<BoxComponent> next;
        for (const auto &region : boxComponents(weak, w, h)) {
            if (region.pixels.size() > size_t(w * h * 0.45))
                continue;
            std::vector<int> members;
            for (int px : region.pixels) {
                const int id = owner[size_t(px)];
                if (id >= 0 && std::find(members.begin(), members.end(), id) == members.end())
                    members.push_back(id);
            }
            if (members.size() < 2)
                continue;

            // Merge only nearby fragments whose own shapes are not complete copies.
            std::sort(members.begin(), members.end());
            int first = members.front();
            for (size_t m = 1; m < members.size(); ++m) {
                const int id = members[m];
                const BoxComponent &a = parts[size_t(first)];
                const BoxComponent &b = parts[size_t(id)];
                const int gapX = std::max({ 0, a.x0 - b.x1 - 1, b.x0 - a.x1 - 1 });
                const int gapY = std::max({ 0, a.y0 - b.y1 - 1, b.y0 - a.y1 - 1 });
                const double gap = std::hypot(gapX, gapY);
                const double size = std::min(std::max(a.x1-a.x0+1, a.y1-a.y0+1),
                                             std::max(b.x1-b.x0+1, b.y1-b.y0+1));
                if (gap > std::max(3.0, size * 0.35))
                    continue;
                if (repeatedSplit(im, a, b))
                    continue;
                std::vector<int> pixels = a.pixels;
                pixels.insert(pixels.end(), b.pixels.begin(), b.pixels.end());
                parts[size_t(first)] = makeComponent(std::move(pixels), w);
                merged[size_t(id)] = 1;
            }
        }
        if (std::find(merged.begin(), merged.end(), uint8_t(1)) != merged.end()) {
            for (size_t i = 0; i < parts.size(); ++i)
                if (!merged[i])
                    next.push_back(std::move(parts[i]));
            parts = std::move(next);
        }
    }

    // Split touching parts only when the resulting pieces are repeated, complete parts.
    int splitCount = 0;
    std::vector<int> origins(parts.size());
    for (size_t i = 0; i < parts.size(); ++i)
        origins[i] = int(i);
    for (size_t i = 0; i < parts.size() && parts.size() < 8 && splitCount < 6; ) {
        const BoxComponent c = parts[i];
        Split candidates[2] = { findBoxSplit(im, c, true), findBoxSplit(im, c, false) };
        if (!candidates[0].valid || (candidates[1].valid && candidates[1].score > candidates[0].score))
            std::swap(candidates[0], candidates[1]);
        bool didSplit = false;
        for (const Split &chosen : candidates) {
            if (!chosen.valid)
                continue;
            std::vector<int> left, right;
            for (int p : c.pixels)
                (chosen.side[size_t(p)] ? right : left).push_back(p);
            if (left.empty() || right.empty())
                continue;
            BoxComponent l = makeComponent(std::move(left), w);
            BoxComponent r = makeComponent(std::move(right), w);
            if (!repeatedSplit(im, l, r))
                continue;
            l.splitGroup = origins[i];
            r.splitGroup = origins[i];
            parts[i] = std::move(l);
            parts.insert(parts.begin() + std::ptrdiff_t(i + 1), std::move(r));
            origins.insert(origins.begin() + std::ptrdiff_t(i + 1), origins[i]);
            ++splitCount;
            didSplit = true;
            break;
        }
        if (!didSplit)
            ++i;
    }

    // Splitting can also break up a strip of background entering from the crop edge.
    {
        int maxArea = 0;
        for (const auto &c : parts)
            maxArea = std::max(maxArea, int(c.pixels.size()));
        std::vector<BoxComponent> kept;
        for (auto &c : parts) {
            const bool edge = c.x0 <= 1 || c.y0 <= 1 || c.x1 >= w - 2 || c.y1 >= h - 2;
            const int area = int(c.pixels.size());
            if (area < maxArea * 0.18 || (edge && area < maxArea * 0.30)) {
                ++ignored;
                continue;
            }
            kept.push_back(std::move(c));
        }
        parts = std::move(kept);
    }

    std::sort(parts.begin(), parts.end(), [w](const BoxComponent &a, const BoxComponent &b) {
        const int ay = a.y0 + a.y1, by2 = b.y0 + b.y1;
        Q_UNUSED(w);
        if (std::abs(ay - by2) > std::min(a.y1 - a.y0, b.y1 - b.y0))
            return ay < by2;
        return a.x0 < b.x0;
    });

    out.estimatedBackground = QColor(bg);
    out.thresholdUsed = base.thresholdUsed > 0 ? base.thresholdUsed : 31;
    out.labels = QImage(w, h, QImage::Format_RGB32);
    out.labels.fill(qRgb(0, 0, 0));
    out.ignoredBackgroundParts = ignored;
    out.splitParts = splitCount;

    const double sx = double(source.width()) / w, sy = double(source.height()) / h;
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto &c = parts[i];
        const int x0 = std::clamp(int(std::floor(c.x0 * sx)), 0, source.width() - 1);
        const int y0 = std::clamp(int(std::floor(c.y0 * sy)), 0, source.height() - 1);
        const int x1 = std::clamp(int(std::ceil((c.x1 + 1) * sx)) - 1, 0, source.width() - 1);
        const int y1 = std::clamp(int(std::ceil((c.y1 + 1) * sy)) - 1, 0, source.height() - 1);
        Seg::DetectedPart p;
        p.boundingBox = QRect(QPoint(x0, y0), QPoint(x1, y1));
        const int pad = int(std::lround(std::max(p.boundingBox.width(), p.boundingBox.height()) * options.paddingFraction));
        p.paddedBox = p.boundingBox.adjusted(-pad, -pad, pad, pad).intersected(source.rect());
        p.areaFraction = double(c.pixels.size()) / double(w * h);
        p.splitGroup = c.splitGroup;
        out.parts.append(p);
        const QRgb label = qRgb(0, int((i + 1) >> 8), int((i + 1) & 255));
        for (int px : c.pixels)
            out.labels.setPixel(px % w, px / w, label);
    }
    return out;
}

}

MultiPartSegmenter::Result MultiPartSegmenter::segment(const QImage &source)
{
    return segment(source, Options{});
}

MultiPartSegmenter::Result MultiPartSegmenter::segment(const QImage &source, const Options &options)
{
    ADD_PERF("segmentation");
    if (options.greenBox)
        return greenBoxSegment(source, options);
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
    const double limitedThreshold = options.maxThreshold > 0
            ? std::min(threshold, options.maxThreshold) : threshold;
    out.thresholdUsed = limitedThreshold;
    const double thresholdSq = limitedThreshold * limitedThreshold;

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
    if (options.keepMask) {
        out.cleanedMask = QImage(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y)
            std::copy(mask.begin() + std::ptrdiff_t(y * w), mask.begin() + std::ptrdiff_t((y + 1) * w),
                      out.cleanedMask.scanLine(y));
    }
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
