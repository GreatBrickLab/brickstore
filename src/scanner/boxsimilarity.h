#pragma once

#include <QImage>
#include <QColor>
#include <QTransform>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <vector>

#include "scanner/multipartsegmenter.h"

namespace Scanner::BoxSimilarity {

struct Blob {
    int width = 0;
    int height = 0;
    double area = 0;
    QColor color;
    QImage normalized;
    QImage crop;
    bool cropPadded = false;
    bool cropUpscaled = false;
    int foregroundPixels = 0;
};

inline double distance(QRgb a, QRgb b)
{
    const double r = qRed(a) - qRed(b), g = qGreen(a) - qGreen(b), bl = qBlue(a) - qBlue(b);
    return std::sqrt(r * r + g * g + bl * bl);
}

inline Blob describe(const QImage &source, const MultiPartSegmenter::Result &seg, int index)
{
    Blob b;
    const auto &part = seg.parts.at(index);
    const QRect tight = part.boundingBox;
    b.width = tight.width();
    b.height = tight.height();
    b.area = part.areaFraction;
    const QImage image = source.convertToFormat(QImage::Format_RGB32);
    const QRgb bg = seg.estimatedBackground.rgb();
    const double threshold = std::max(1.0, seg.thresholdUsed);

    auto foreground = [&](int x, int y, QRgb p) {
        if (!seg.labels.isNull())
            return seg.labelAt(x, y, image.size()) == index + 1;
        return distance(p, bg) > threshold;
    };

    // Sample the inside of the blob, away from edges, then drop a minority of
    // shadow and glare pixels so lighting does not rename the same catalog color.
    const int bw = std::max(1, tight.width());
    const int bh = std::max(1, tight.height());
    const int step = std::max(1, std::max(bw, bh) / 160);
    const int mw = (bw + step - 1) / step;
    const int mh = (bh + step - 1) / step;
    std::vector<char> fg(size_t(mw * mh), 0);
    std::vector<QRgb> pixels(size_t(mw * mh), 0);
    for (int iy = 0; iy < mh; ++iy) {
        const int y = std::min(tight.bottom(), tight.top() + iy * step);
        for (int ix = 0; ix < mw; ++ix) {
            const int x = std::min(tight.right(), tight.left() + ix * step);
            const QRgb p = image.pixel(x, y);
            const size_t at = size_t(iy * mw + ix);
            pixels[at] = p;
            fg[at] = foreground(x, y, p) ? 1 : 0;
        }
    }
    const int radius = std::clamp(std::min(mw, mh) / 10, 1, 4);
    auto inside = [&](int ix, int iy) {
        if (ix < 0 || iy < 0 || ix >= mw || iy >= mh)
            return false;
        return fg[size_t(iy * mw + ix)] != 0;
    };
    std::vector<QRgb> samples;
    std::vector<QRgb> interior;
    for (int iy = 0; iy < mh; ++iy) {
        for (int ix = 0; ix < mw; ++ix) {
            if (!inside(ix, iy))
                continue;
            const QRgb p = pixels[size_t(iy * mw + ix)];
            samples.push_back(p);
            if (inside(ix - radius, iy) && inside(ix + radius, iy)
                    && inside(ix, iy - radius) && inside(ix, iy + radius))
                interior.push_back(p);
        }
    }
    if (interior.size() >= 6)
        samples.swap(interior);
    if (!samples.empty()) {
        std::sort(samples.begin(), samples.end(), [](QRgb a, QRgb c) {
            return qGray(a) < qGray(c);
        });
        size_t lo = 0, hi = samples.size();
        if (samples.size() >= 8) {
            const size_t trim = samples.size() * 15 / 100;
            if (trim > 0 && samples.size() - 2 * trim >= 4) {
                lo = trim;
                hi = samples.size() - trim;
            }
        }
        std::vector<int> rs, gs, bs;
        rs.reserve(hi - lo);
        gs.reserve(hi - lo);
        bs.reserve(hi - lo);
        for (size_t i = lo; i < hi; ++i) {
            rs.push_back(qRed(samples[i]));
            gs.push_back(qGreen(samples[i]));
            bs.push_back(qBlue(samples[i]));
        }
        const size_t mid = rs.size() / 2;
        std::nth_element(rs.begin(), rs.begin() + mid, rs.end());
        std::nth_element(gs.begin(), gs.begin() + mid, gs.end());
        std::nth_element(bs.begin(), bs.begin() + mid, bs.end());
        b.color = QColor(rs[mid], gs[mid], bs[mid]);
    }

    b.normalized = QImage(32, 32, QImage::Format_ARGB32);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const int sx = std::min(tight.right(), tight.left() + (2 * x + 1) * tight.width() / 64);
            const int sy = std::min(tight.bottom(), tight.top() + (2 * y + 1) * tight.height() / 64);
            const QRgb p = image.pixel(sx, sy);
            b.normalized.setPixel(x, y, foreground(sx, sy, p) ? (p | 0xff000000u) : 0u);
        }
    }

    // Isolate this blob so neighboring parts inside the padding are not sent with it.
    const QRect padded = part.paddedBox.intersected(image.rect());
    b.cropPadded = padded != tight;
    b.crop = QImage(padded.size(), QImage::Format_RGB32);
    b.crop.fill(seg.estimatedBackground);
    for (int y = tight.top(); y <= tight.bottom(); ++y) {
        for (int x = tight.left(); x <= tight.right(); ++x) {
            const QRgb p = image.pixel(x, y);
            if (foreground(x, y, p)) {
                b.crop.setPixel(x - padded.left(), y - padded.top(), p);
                ++b.foregroundPixels;
            }
        }
    }
    if (!seg.labels.isNull() && !b.crop.isNull()
            && std::max(b.crop.width(), b.crop.height()) < 224) {
        b.cropUpscaled = true;
        const double factor = 224.0 / double(std::max(b.crop.width(), b.crop.height()));
        b.crop = b.crop.scaled(std::max(1, int(std::lround(b.crop.width() * factor))),
                               std::max(1, int(std::lround(b.crop.height() * factor))),
                               Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return b;
}

inline bool closeSize(int a, int b)
{
    return std::abs(a - b) <= std::max(2.0, 0.10 * std::max(a, b));
}

inline bool similar(const Blob &a, const Blob &b)
{
    if (!a.color.isValid() || !b.color.isValid())
        return false;
    if (distance(a.color.rgb(), b.color.rgb()) > 24.0) {
        // Allow a modest brightness change only when the hue remains the same.
        const double la = qGray(a.color.rgb()), lb = qGray(b.color.rgb());
        if (la < 25 || lb < 25 || distance(a.color.rgb(), b.color.rgb()) > 42.0)
            return false;
        const double ratio = la / lb;
        const QRgb scaled = qRgb(std::clamp(int(std::lround(b.color.red() * ratio)), 0, 255),
                                 std::clamp(int(std::lround(b.color.green() * ratio)), 0, 255),
                                 std::clamp(int(std::lround(b.color.blue() * ratio)), 0, 255));
        if (ratio < 0.78 || ratio > 1.28 || distance(a.color.rgb(), scaled) > 18.0)
            return false;
    }
    if (std::abs(a.area - b.area) > 0.16 * std::max(a.area, b.area))
        return false;

    for (int turn = 0; turn < 4; ++turn) {
        const int bw = turn % 2 ? b.height : b.width;
        const int bh = turn % 2 ? b.width : b.height;
        if (!closeSize(a.width, bw) || !closeSize(a.height, bh))
            continue;
        // QTransform::rotate uses multiple values; build a binary 32x32 rotation directly.
        int intersection = 0, united = 0;
        double colorDiff = 0;
        for (int y = 0; y < 32; ++y) {
            for (int x = 0; x < 32; ++x) {
                int bx = x, by = y;
                if (turn == 1) { bx = y; by = 31 - x; }
                else if (turn == 2) { bx = 31 - x; by = 31 - y; }
                else if (turn == 3) { bx = 31 - y; by = x; }
                const QRgb p = a.normalized.pixel(x, y);
                const QRgb q = b.normalized.pixel(bx, by);
                const bool pa = qAlpha(p) != 0, qa = qAlpha(q) != 0;
                if (pa || qa)
                    ++united;
                if (pa && qa) {
                    ++intersection;
                    const double ratio = double(qGray(a.color.rgb())) / double(std::max(1, qGray(b.color.rgb())));
                    const double r = std::clamp(ratio, 0.78, 1.28);
                    const QRgb adjusted = qRgb(std::clamp(int(std::lround(qRed(q) * r)), 0, 255),
                                               std::clamp(int(std::lround(qGreen(q) * r)), 0, 255),
                                               std::clamp(int(std::lround(qBlue(q) * r)), 0, 255));
                    colorDiff += std::min(distance(p, q), distance(p, adjusted));
                }
            }
        }
        if (united > 0 && double(intersection) / united >= 0.86
                && intersection > 0 && colorDiff / intersection <= 28.0)
            return true;
    }
    return false;
}

enum class CountGuard { Allowed, Size, Shape, Cut };

inline bool closeDimension(double a, double b)
{
    return a > 0 && b > 0 && std::min(a, b) >= 0.75 * std::max(a, b);
}

// Independent final check before adding several copies. A doubtful cut counts as one.
inline CountGuard countGuard(const QImage &source, const MultiPartSegmenter::Result &seg,
                             const QVector<Blob> &blobs)
{
    const int count = int(seg.parts.size());
    if (count < 2)
        return CountGuard::Allowed;
    if (blobs.size() != count || seg.labels.isNull())
        return CountGuard::Cut;

    const int w = seg.labels.width(), h = seg.labels.height();
    std::vector<int> labels(size_t(w * h), 0);
    std::vector<double> cx(size_t(count), 0), cy(size_t(count), 0);
    std::vector<int> areas(size_t(count), 0);
    for (int y = 0; y < h; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(seg.labels.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            const int l = int(line[x] & 0xffffffu);
            labels[size_t(y * w + x)] = l;
            if (l > 0 && l <= count) {
                cx[size_t(l - 1)] += x;
                cy[size_t(l - 1)] += y;
                ++areas[size_t(l - 1)];
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        if (!areas[size_t(i)])
            return CountGuard::Cut;
        cx[size_t(i)] /= areas[size_t(i)];
        cy[size_t(i)] /= areas[size_t(i)];
    }

    auto shapeIou = [](const Blob &a, const Blob &b) {
        double best = 0;
        for (int turn = 0; turn < 4; ++turn) {
            const int bw = turn % 2 ? b.height : b.width;
            const int bh = turn % 2 ? b.width : b.height;
            if (!closeDimension(a.width, bw) || !closeDimension(a.height, bh))
                continue;
            int intersection = 0, united = 0;
            for (int y = 0; y < 32; ++y) {
                for (int x = 0; x < 32; ++x) {
                    int bx = x, by = y;
                    if (turn == 1) { bx = y; by = 31 - x; }
                    else if (turn == 2) { bx = 31 - x; by = 31 - y; }
                    else if (turn == 3) { bx = 31 - y; by = x; }
                    const bool pa = qAlpha(a.normalized.pixel(x, y)) != 0;
                    const bool pb = qAlpha(b.normalized.pixel(bx, by)) != 0;
                    intersection += pa && pb;
                    united += pa || pb;
                }
            }
            if (united)
                best = std::max(best, double(intersection) / united);
        }
        return best;
    };

    CountGuard result = CountGuard::Allowed;
    for (int i = 0; i < count; ++i) {
        const Blob &a = blobs.at(i);
        for (int j = i + 1; j < count; ++j) {
            const Blob &b = blobs.at(j);
            const bool dimensions = (closeDimension(a.width, b.width) && closeDimension(a.height, b.height))
                    || (closeDimension(a.width, b.height) && closeDimension(a.height, b.width));
            if (!closeDimension(a.area, b.area) || !dimensions) {
                result = CountGuard::Size;
                continue;
            }
            const double fa = a.area / std::max(1, a.width * a.height);
            const double fb = b.area / std::max(1, b.width * b.height);
            if (!closeDimension(fa, fb) || shapeIou(a, b) < 0.75) {
                if (result == CountGuard::Allowed)
                    result = CountGuard::Shape;
            }

            int contact = 0, continuous = 0;
            const QRect ai = seg.parts.at(i).boundingBox.adjusted(-2, -2, 2, 2);
            const QRect bj = seg.parts.at(j).boundingBox.adjusted(-2, -2, 2, 2);
            const QRect overlap = ai.intersected(bj).intersected(source.rect());
            if (!overlap.isEmpty()) {
            const int xStart = std::clamp(overlap.left() * w / source.width(), 0, w - 1);
            const int xEnd = std::clamp((overlap.right() + 1) * w / source.width(), 0, w - 1);
            const int yStart = std::clamp(overlap.top() * h / source.height(), 0, h - 1);
            const int yEnd = std::clamp((overlap.bottom() + 1) * h / source.height(), 0, h - 1);
            for (int y = yStart; y <= yEnd; ++y) {
                for (int x = xStart; x <= xEnd; ++x) {
                    if (labels[size_t(y * w + x)] != i + 1)
                        continue;
                    static constexpr int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
                    for (const auto &d : dirs) {
                        const int nx = x + d[0], ny = y + d[1];
                        if (nx < 0 || ny < 0 || nx >= w || ny >= h
                                || labels[size_t(ny * w + nx)] != j + 1)
                            continue;
                        ++contact;
                        const auto sample = [&](int lx, int ly) {
                            lx = std::clamp(lx, 0, w - 1);
                            ly = std::clamp(ly, 0, h - 1);
                            const int sx = std::clamp(lx * source.width() / w, 0, source.width() - 1);
                            const int sy = std::clamp(ly * source.height() / h, 0, source.height() - 1);
                            return source.pixel(sx, sy);
                        };
                        if (distance(sample(x - 2*d[0], y - 2*d[1]), sample(nx + 2*d[0], ny + 2*d[1])) < 22.0
                                && distance(sample(x, y), sample(nx, ny)) < 22.0)
                            ++continuous;
                        break;
                    }
                }
            }
            }
            const int group = seg.parts.at(i).splitGroup;
            const bool cut = group >= 0 && group == seg.parts.at(j).splitGroup;
            if (cut || contact > 0) {
                const double sx = double(w) / std::max(1, source.width());
                const double sy = double(h) / std::max(1, source.height());
                const double aw = (a.width + b.width) * 0.5 * sx;
                const double ah = (a.height + b.height) * 0.5 * sy;
                const double separation = std::hypot((cx[size_t(i)] - cx[size_t(j)]) / std::max(1.0, aw),
                                                     (cy[size_t(i)] - cy[size_t(j)]) / std::max(1.0, ah));
                const double extent = std::sqrt(double(std::min(areas[size_t(i)], areas[size_t(j)])));
                // Touching parts are countable only at a small, visible boundary between two whole shapes.
                double cutIou = 0;
                int inter = 0, uni = 0;
                for (int y = 0; y < 32; ++y)
                    for (int x = 0; x < 32; ++x) {
                        const bool pa = qAlpha(a.normalized.pixel(x, y)) != 0;
                        const bool pb = qAlpha(b.normalized.pixel(x, y)) != 0;
                        inter += pa && pb;
                        uni += pa || pb;
                    }
                cutIou = uni ? double(inter) / uni : 0;
                if (separation < 0.85 || contact > extent * 1.5 || cutIou < 0.82
                        || (contact > 8 && continuous > contact * 0.55))
                    return CountGuard::Cut;
            }
        }
    }
    return result;
}

} // namespace Scanner::BoxSimilarity
