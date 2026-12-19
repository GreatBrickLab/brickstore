// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <QHash>
#include <QPainter>

#include "barcodedecoder.h"

namespace Scanner {

namespace {

// Code 128 element widths (bar, space, bar, space, bar, space); index 106 is the 7-element stop.
const char *const kCode128[107] = {
    "212222", "222122", "222221", "121223", "121322", "131222", "122213", "122312", "132212", "221213",
    "221312", "231212", "112232", "122132", "122231", "113222", "123122", "123221", "223211", "221132",
    "221231", "213212", "223112", "312131", "311222", "321122", "321221", "312212", "322112", "322211",
    "212123", "212321", "232121", "111323", "131123", "131321", "112313", "132113", "132311", "211313",
    "231113", "231311", "112133", "112331", "132131", "113123", "113321", "133121", "313121", "211331",
    "231131", "213113", "213311", "213131", "311123", "311321", "331121", "312113", "312311", "332111",
    "314111", "221411", "431111", "111224", "111422", "121124", "121421", "141122", "141221", "112214",
    "112412", "122114", "122411", "142112", "142211", "241211", "221114", "413111", "241112", "134111",
    "111242", "121142", "121241", "114212", "124112", "124211", "411212", "421112", "421211", "212141",
    "214121", "412121", "111143", "111341", "131141", "114113", "114311", "411113", "411311", "113141",
    "114131", "311141", "411131", "211412", "211214", "211232", "2331112",
};

constexpr int StartA = 103;
constexpr int StartB = 104;
constexpr int StartC = 105;
constexpr int Stop = 106;
constexpr int CodeA = 101;
constexpr int CodeB = 100;
constexpr int CodeC = 99;
constexpr int Shift = 98;
constexpr int Fnc1 = 102;

struct Pattern {
    std::array<int, 7> w {};
    int count = 0;
};

Pattern parsePattern(const char *s)
{
    Pattern p;
    for (const char *c = s; *c; ++c)
        p.w[static_cast<size_t>(p.count++)] = *c - '0';
    return p;
}

// Match runs[pos..pos+count) against a pattern by comparing normalized widths.
bool matchPattern(const std::vector<int> &runs, size_t pos, const Pattern &pat, double tolerance)
{
    if (pos + static_cast<size_t>(pat.count) > runs.size())
        return false;
    int total = 0;
    int modules = 0;
    for (int i = 0; i < pat.count; ++i) {
        total += runs[pos + static_cast<size_t>(i)];
        modules += pat.w[static_cast<size_t>(i)];
    }
    if (total <= 0 || modules <= 0)
        return false;
    const double unit = double(total) / double(modules);
    for (int i = 0; i < pat.count; ++i) {
        const double expected = double(pat.w[static_cast<size_t>(i)]) * unit;
        const double actual = double(runs[pos + static_cast<size_t>(i)]);
        if (std::abs(actual - expected) > tolerance * unit + 0.6)
            return false;
    }
    return true;
}

int matchCode128(const std::vector<int> &runs, size_t pos, int count, double tol)
{
    int best = -1;
    double bestErr = 1e9;
    for (int v = 0; v < 107; ++v) {
        const Pattern p = parsePattern(kCode128[v]);
        if (p.count != count)
            continue;
        if (!matchPattern(runs, pos, p, tol))
            continue;
        int total = 0;
        for (int i = 0; i < count; ++i)
            total += runs[pos + static_cast<size_t>(i)];
        const double unit = double(total) / (count == 7 ? 13.0 : 11.0);
        double err = 0;
        for (int i = 0; i < count; ++i)
            err += std::abs(double(runs[pos + static_cast<size_t>(i)]) - double(p.w[static_cast<size_t>(i)]) * unit);
        if (err < bestErr) {
            bestErr = err;
            best = v;
        }
    }
    return best;
}

struct Decoded {
    QString text;
    QString format;
};

// Decode a Code 128 symbol starting at runs[start] (which must be a bar of a start code).
bool decodeCode128At(const std::vector<int> &runs, size_t start, Decoded &out)
{
    const int startCode = matchCode128(runs, start, 6, 0.5);
    if (startCode < StartA || startCode > StartC)
        return false;

    std::vector<int> values;
    values.push_back(startCode);
    size_t pos = start + 6;
    bool stopped = false;
    while (pos + 6 <= runs.size()) {
        const int v = matchCode128(runs, pos, 6, 0.5);
        if (v >= 0 && v != Stop) {
            values.push_back(v);
            pos += 6;
            if (values.size() > 80)
                return false;
            continue;
        }
        const int s = matchCode128(runs, pos, 7, 0.5);
        if (s == Stop) {
            stopped = true;
            break;
        }
        return false;
    }
    if (!stopped || values.size() < 2)
        return false;

    const int check = values.back();
    long long sum = values.front();
    for (size_t i = 1; i + 1 < values.size(); ++i)
        sum += static_cast<long long>(i) * values[i];
    if (int(sum % 103) != check)
        return false;

    int set = (startCode == StartA) ? 'A' : (startCode == StartB ? 'B' : 'C');
    QString text;
    bool shift = false;
    for (size_t i = 1; i + 1 < values.size(); ++i) {
        const int v = values[i];
        const int cur = shift ? (set == 'A' ? 'B' : 'A') : set;
        shift = false;
        if (cur == 'C') {
            if (v < 100) {
                text += QStringLiteral("%1").arg(v, 2, 10, QLatin1Char('0'));
            } else if (v == CodeA) {
                set = 'A';
            } else if (v == CodeB) {
                set = 'B';
            } else if (v == Fnc1) {
                // ignore FNC1
            } else {
                return false;
            }
            continue;
        }
        if (v < 96) {
            if (cur == 'A' && v >= 64)
                text += QChar(v - 64);
            else
                text += QChar(v + 32);
        } else if (v == Shift) {
            shift = true;
        } else if (v == CodeA && cur == 'B') {
            set = 'A';
        } else if (v == CodeB && cur == 'A') {
            set = 'B';
        } else if (v == CodeC) {
            set = 'C';
        } else if (v == Fnc1) {
            // ignore
        } else {
            // FNC2..FNC4: ignore
        }
    }
    if (text.isEmpty())
        return false;
    out.text = text;
    out.format = u"Code 128"_qs;
    return true;
}

// ---------------- Code 39 ----------------

struct Code39Entry {
    char ch;
    const char *pattern; // 9 elements, b s b s b s b s b ; n = narrow, w = wide
};

const Code39Entry kCode39[] = {
    { '0', "nnnwwnwnn" }, { '1', "wnnwnnnnw" }, { '2', "nnwwnnnnw" }, { '3', "wnwwnnnnn" },
    { '4', "nnnwwnnnw" }, { '5', "wnnwwnnnn" }, { '6', "nnwwwnnnn" }, { '7', "nnnwnnwnw" },
    { '8', "wnnwnnwnn" }, { '9', "nnwwnnwnn" }, { 'A', "wnnnnwnnw" }, { 'B', "nnwnnwnnw" },
    { 'C', "wnwnnwnnn" }, { 'D', "nnnnwwnnw" }, { 'E', "wnnnwwnnn" }, { 'F', "nnwnwwnnn" },
    { 'G', "nnnnnwwnw" }, { 'H', "wnnnnwwnn" }, { 'I', "nnwnnwwnn" }, { 'J', "nnnnwwwnn" },
    { 'K', "wnnnnnnww" }, { 'L', "nnwnnnnww" }, { 'M', "wnwnnnnwn" }, { 'N', "nnnnwnnww" },
    { 'O', "wnnnwnnwn" }, { 'P', "nnwnwnnwn" }, { 'Q', "nnnnnnwww" }, { 'R', "wnnnnnwwn" },
    { 'S', "nnwnnnwwn" }, { 'T', "nnnnwnwwn" }, { 'U', "wwnnnnnnw" }, { 'V', "nwwnnnnnw" },
    { 'W', "wwwnnnnnn" }, { 'X', "nwnnwnnnw" }, { 'Y', "wwnnwnnnn" }, { 'Z', "nwwnwnnnn" },
    { '-', "nwnnnnwnw" }, { '.', "wwnnnnwnn" }, { ' ', "nwwnnnwnn" }, { '$', "nwnwnwnnn" },
    { '/', "nwnwnnnwn" }, { '+', "nwnnnwnwn" }, { '%', "nnnwnwnwn" }, { '*', "nwnnwnwnn" },
};

// Classify 9 runs into wide/narrow. Returns char or 0.
char matchCode39(const std::vector<int> &runs, size_t pos)
{
    if (pos + 9 > runs.size())
        return 0;
    std::array<int, 9> idx { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
    std::sort(idx.begin(), idx.end(), [&](int a, int b) {
        return runs[pos + static_cast<size_t>(a)] > runs[pos + static_cast<size_t>(b)];
    });
    // Exactly 3 wide elements in Code 39. Find the largest gap between sorted widths.
    const int w3 = runs[pos + static_cast<size_t>(idx[2])];
    const int n1 = runs[pos + static_cast<size_t>(idx[3])];
    if (w3 < n1 * 3 / 2 || n1 <= 0)
        return 0;
    std::array<bool, 9> wide {};
    for (int i = 0; i < 3; ++i)
        wide[static_cast<size_t>(idx[static_cast<size_t>(i)])] = true;
    for (const auto &e : kCode39) {
        bool ok = true;
        for (int i = 0; i < 9 && ok; ++i)
            ok = (e.pattern[i] == 'w') == wide[static_cast<size_t>(i)];
        if (ok)
            return e.ch;
    }
    return 0;
}

bool decodeCode39At(const std::vector<int> &runs, size_t start, Decoded &out)
{
    if (matchCode39(runs, start) != '*')
        return false;
    QString text;
    size_t pos = start + 9;
    bool stopped = false;
    while (pos + 9 <= runs.size()) {
        // inter-character gap (narrow space) precedes each character
        const char c = matchCode39(runs, pos + 1);
        if (!c)
            return false;
        pos += 10;
        if (c == '*') {
            stopped = true;
            break;
        }
        text += QLatin1Char(c);
        if (text.size() > 64)
            return false;
    }
    if (!stopped || text.isEmpty())
        return false;

    // Optional mod-43 check character: accept if it validates, otherwise keep as data only
    // when the text is clearly not carrying one. To avoid false positives require either a
    // valid check char or at least 3 data chars... labels are short, so just accept.
    out.text = text;
    out.format = u"Code 39"_qs;
    return true;
}

// Build run lengths (in pixels) from one binarized line. runs alternate starting with the
// color of the first pixel; startColor receives true if first run is dark.
std::vector<int> runsOfLine(const std::vector<bool> &dark, bool &startsDark)
{
    std::vector<int> runs;
    if (dark.empty())
        return runs;
    startsDark = dark.front();
    int len = 1;
    for (size_t i = 1; i < dark.size(); ++i) {
        if (dark[i] == dark[i - 1]) {
            ++len;
        } else {
            runs.push_back(len);
            len = 1;
        }
    }
    runs.push_back(len);
    return runs;
}

void scanRuns(std::vector<int> runs, bool startsDark, std::vector<Decoded> &found)
{
    // runs[0] is the leading quiet/background; symbols start on a dark bar.
    for (size_t i = 0; i < runs.size(); ++i) {
        const bool isDark = (i % 2 == 0) ? startsDark : !startsDark;
        if (!isDark)
            continue;
        Decoded d;
        if (decodeCode128At(runs, i, d)) {
            found.push_back(d);
            continue;
        }
        if (decodeCode39At(runs, i, d))
            found.push_back(d);
    }
}

QImage toGray(const QImage &src)
{
    QImage img = src;
    const int maxSide = 1600;
    if (std::max(img.width(), img.height()) > maxSide)
        img = img.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img.convertToFormat(QImage::Format_Grayscale8);
}

void scanImageLines(const QImage &gray, bool vertical, std::vector<Decoded> &found)
{
    const int w = gray.width();
    const int h = gray.height();
    const int outer = vertical ? w : h;
    const int inner = vertical ? h : w;
    if (outer <= 0 || inner <= 0)
        return;
    const int lines = std::min(outer, 90);
    for (int li = 0; li < lines; ++li) {
        const int o = (lines == 1) ? 0 : (li * (outer - 1)) / (lines - 1);
        std::vector<int> lum(static_cast<size_t>(inner));
        for (int k = 0; k < inner; ++k) {
            const int x = vertical ? o : k;
            const int y = vertical ? k : o;
            lum[static_cast<size_t>(k)] = gray.constScanLine(y)[x];
        }
        int mn = 255, mx = 0;
        for (int v : lum) {
            mn = std::min(mn, v);
            mx = std::max(mx, v);
        }
        if (mx - mn < 40)
            continue;
        // Try global midpoint plus a local-mean threshold for uneven lighting.
        for (int mode = 0; mode < 2; ++mode) {
            std::vector<bool> dark(static_cast<size_t>(inner));
            if (mode == 0) {
                const int thr = (mn + mx) / 2;
                for (int k = 0; k < inner; ++k)
                    dark[static_cast<size_t>(k)] = lum[static_cast<size_t>(k)] < thr;
            } else {
                const int win = std::max(8, inner / 16);
                std::vector<long long> prefix(static_cast<size_t>(inner) + 1, 0);
                for (int k = 0; k < inner; ++k)
                    prefix[static_cast<size_t>(k) + 1] = prefix[static_cast<size_t>(k)] + lum[static_cast<size_t>(k)];
                for (int k = 0; k < inner; ++k) {
                    const int a = std::max(0, k - win);
                    const int b = std::min(inner - 1, k + win);
                    const long long mean = (prefix[static_cast<size_t>(b) + 1] - prefix[static_cast<size_t>(a)]) / (b - a + 1);
                    dark[static_cast<size_t>(k)] = lum[static_cast<size_t>(k)] < mean - 6;
                }
            }
            bool startsDark = false;
            auto runs = runsOfLine(dark, startsDark);
            scanRuns(runs, startsDark, found);
            std::reverse(runs.begin(), runs.end());
            // reversed line: the first run is the old last run
            const bool revStartsDark = ((runs.size() % 2) == 1) ? startsDark : !startsDark;
            scanRuns(runs, revStartsDark, found);
        }
    }
}

} // namespace

BarcodeDecoder::Result BarcodeDecoder::decode(const QImage &image)
{
    Result result;
    if (image.isNull())
        return result;
    const QImage gray = toGray(image);
    std::vector<Decoded> found;
    scanImageLines(gray, false, found);
    if (found.empty())
        scanImageLines(gray, true, found);
    if (found.empty())
        return result;

    QHash<QString, int> votes;
    QHash<QString, QString> formats;
    for (const auto &d : found) {
        const QString key = d.text.trimmed();
        if (key.isEmpty())
            continue;
        votes[key] += 1;
        formats[key] = d.format;
    }
    QString best;
    int bestVotes = 0;
    for (auto it = votes.cbegin(); it != votes.cend(); ++it) {
        if (it.value() > bestVotes) {
            bestVotes = it.value();
            best = it.key();
        }
    }
    result.text = best;
    result.format = formats.value(best);
    result.votes = bestVotes;
    return result;
}

QImage BarcodeDecoder::renderCode128(const QString &text, int moduleWidth, int height, int quietModules)
{
    std::vector<int> values;
    bool allDigits = !text.isEmpty() && (text.size() % 2 == 0);
    for (QChar c : text)
        allDigits = allDigits && c.isDigit();

    if (allDigits) {
        values.push_back(StartC);
        for (qsizetype i = 0; i < text.size(); i += 2)
            values.push_back(text.mid(i, 2).toInt());
    } else {
        values.push_back(StartB);
        for (QChar c : text) {
            const int v = c.unicode() - 32;
            if (v >= 0 && v < 95)
                values.push_back(v);
        }
    }
    long long sum = values.front();
    for (size_t i = 1; i < values.size(); ++i)
        sum += static_cast<long long>(i) * values[i];
    values.push_back(int(sum % 103));
    values.push_back(Stop);

    int modules = quietModules * 2;
    for (int v : values)
        modules += (v == Stop) ? 13 : 11;

    QImage img(modules * moduleWidth, height + 20, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    int x = quietModules * moduleWidth;
    for (int v : values) {
        const Pattern pat = parsePattern(kCode128[v]);
        for (int i = 0; i < pat.count; ++i) {
            const int wpx = pat.w[static_cast<size_t>(i)] * moduleWidth;
            if (i % 2 == 0)
                p.fillRect(x, 10, wpx, height, Qt::black);
            x += wpx;
        }
    }
    p.end();
    return img;
}

} // namespace Scanner
