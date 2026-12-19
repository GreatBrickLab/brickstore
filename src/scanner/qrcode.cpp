// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QByteArray>
#include <QVector>
#include <QtGlobal>

#include <algorithm>
#include <limits>
#include <utility>
#include <array>

#include "qrcode.h"


namespace Scanner {

namespace {

// Error correction level M, versions 1-10: { total codewords, data codewords } per block
constexpr std::array<std::array<std::pair<int, int>, 5>, 10> BlocksM {{
    {{ { 26, 16 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }},
    {{ { 44, 28 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }},
    {{ { 70, 44 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }},
    {{ { 50, 32 }, { 50, 32 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }},
    {{ { 67, 43 }, { 67, 43 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }},
    {{ { 43, 27 }, { 43, 27 }, { 43, 27 }, { 43, 27 }, { 0, 0 } }},
    {{ { 49, 31 }, { 49, 31 }, { 49, 31 }, { 49, 31 }, { 0, 0 } }},
    {{ { 60, 38 }, { 60, 38 }, { 61, 39 }, { 61, 39 }, { 0, 0 } }},
    {{ { 58, 36 }, { 58, 36 }, { 58, 36 }, { 59, 37 }, { 59, 37 } }},
    {{ { 69, 43 }, { 69, 43 }, { 69, 43 }, { 69, 43 }, { 70, 44 } }},
}};

constexpr std::array<std::array<int, 3>, 10> AlignmentPositions {{
    {{ 0, 0, 0 }}, {{ 6, 18, 0 }}, {{ 6, 22, 0 }}, {{ 6, 26, 0 }}, {{ 6, 30, 0 }},
    {{ 6, 34, 0 }}, {{ 6, 22, 38 }}, {{ 6, 24, 42 }}, {{ 6, 26, 46 }}, {{ 6, 28, 50 }},
}};

struct Block { int total; int data; };

QVector<Block> blocksFor(int version)
{
    QVector<Block> blocks;
    for (const auto &[total, data] : BlocksM[size_t(version - 1)]) {
        if (total)
            blocks.append({ total, data });
    }
    return blocks;
}

int dataCodewords(int version)
{
    int n = 0;
    for (const auto &b : blocksFor(version))
        n += b.data;
    return n;
}

// --- Galois field GF(256) ---

struct GaloisField
{
    std::array<quint8, 512> exp { };
    std::array<quint8, 256> log { };

    GaloisField()
    {
        int x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[size_t(i)] = quint8(x);
            log[size_t(x)] = quint8(i);
            x <<= 1;
            if (x & 0x100)
                x ^= 0x11d;
        }
        for (int i = 255; i < 512; ++i)
            exp[size_t(i)] = exp[size_t(i - 255)];
    }

    quint8 mul(quint8 a, quint8 b) const
    {
        if (!a || !b)
            return 0;
        return exp[size_t(log[a] + log[b])];
    }
};

const GaloisField &gf()
{
    static const GaloisField f;
    return f;
}

QVector<quint8> rsGenerator(int degree)
{
    QVector<quint8> poly { 1 };
    for (int i = 0; i < degree; ++i) {
        QVector<quint8> next(poly.size() + 1, 0);
        for (int j = 0; j < poly.size(); ++j) {
            next[j] ^= poly[j];
            next[j + 1] ^= gf().mul(poly[j], gf().exp[size_t(i)]);
        }
        poly = next;
    }
    return poly;
}

QVector<quint8> rsRemainder(const QVector<quint8> &data, int degree)
{
    const auto gen = rsGenerator(degree);
    QVector<quint8> rem(degree, 0);
    for (quint8 b : data) {
        quint8 factor = b ^ rem[0];
        rem.removeFirst();
        rem.append(0);
        for (int i = 0; i < degree; ++i)
            rem[i] ^= gf().mul(gen[i + 1], factor);
    }
    return rem;
}

// --- bit buffer ---

class BitBuffer
{
public:
    void append(quint32 value, int bits)
    {
        for (int i = bits - 1; i >= 0; --i) {
            if ((m_bits & 7) == 0)
                m_bytes.append(char(0));
            if ((value >> i) & 1)
                m_bytes[m_bytes.size() - 1] = char(quint8(m_bytes.back()) | quint8(0x80 >> (m_bits & 7)));
            ++m_bits;
        }
    }
    int size() const { return m_bits; }
    const QByteArray &bytes() const { return m_bytes; }

private:
    QByteArray m_bytes;
    int m_bits = 0;
};

// --- matrix ---

class Matrix
{
public:
    explicit Matrix(int version)
        : m_version(version)
        , m_size(17 + 4 * version)
        , m_modules(m_size * m_size, 0)
        , m_function(m_size * m_size, 0)
    { }

    int size() const { return m_size; }
    bool get(int x, int y) const { return m_modules[y * m_size + x] != 0; }
    void set(int x, int y, bool dark) { m_modules[y * m_size + x] = dark ? 1 : 0; }
    bool isFunction(int x, int y) const { return m_function[y * m_size + x] != 0; }
    void setFunction(int x, int y, bool dark)
    {
        set(x, y, dark);
        m_function[y * m_size + x] = 1;
    }

    void drawFunctionPatterns()
    {
        for (int i = 0; i < m_size; ++i) {
            setFunction(6, i, (i % 2) == 0);
            setFunction(i, 6, (i % 2) == 0);
        }
        drawFinder(3, 3);
        drawFinder(m_size - 4, 3);
        drawFinder(3, m_size - 4);

        const auto &pos = AlignmentPositions[size_t(m_version - 1)];
        int n = 0;
        while ((n < 3) && ((n == 0) || pos[size_t(n)]))
            ++n;
        if (m_version == 1)
            n = 0;
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                bool corner = ((i == 0) && (j == 0)) || ((i == 0) && (j == n - 1))
                              || ((i == n - 1) && (j == 0));
                if (!corner)
                    drawAlignment(pos[size_t(i)], pos[size_t(j)]);
            }
        }

        drawFormatBits(0);
        drawVersionBits();
    }

    void drawFormatBits(int mask)
    {
        int data = (0b00 << 3) | mask; // level M
        int rem = data;
        for (int i = 0; i < 10; ++i)
            rem = (rem << 1) ^ (((rem >> 9) & 1) * 0x537);
        int bits = ((data << 10) | rem) ^ 0x5412;
        auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };

        for (int i = 0; i <= 5; ++i)
            setFunction(8, i, bit(i));
        setFunction(8, 7, bit(6));
        setFunction(8, 8, bit(7));
        setFunction(7, 8, bit(8));
        for (int i = 9; i < 15; ++i)
            setFunction(14 - i, 8, bit(i));

        for (int i = 0; i < 8; ++i)
            setFunction(m_size - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; ++i)
            setFunction(8, m_size - 15 + i, bit(i));
        setFunction(8, m_size - 8, true);
    }

    void drawCodewords(const QVector<quint8> &codewords)
    {
        int i = 0; // bit index
        const int totalBits = int(codewords.size()) * 8;
        for (int right = m_size - 1; right >= 1; right -= 2) {
            if (right == 6)
                right = 5;
            for (int vert = 0; vert < m_size; ++vert) {
                for (int j = 0; j < 2; ++j) {
                    int x = right - j;
                    bool upward = ((right + 1) & 2) == 0;
                    int y = upward ? m_size - 1 - vert : vert;
                    if (!isFunction(x, y) && (i < totalBits)) {
                        set(x, y, ((codewords[i >> 3] >> (7 - (i & 7))) & 1) != 0);
                        ++i;
                    }
                }
            }
        }
    }

    void applyMask(int mask)
    {
        for (int y = 0; y < m_size; ++y) {
            for (int x = 0; x < m_size; ++x) {
                if (isFunction(x, y))
                    continue;
                bool invert = false;
                switch (mask) {
                case 0: invert = ((x + y) % 2) == 0; break;
                case 1: invert = (y % 2) == 0; break;
                case 2: invert = (x % 3) == 0; break;
                case 3: invert = ((x + y) % 3) == 0; break;
                case 4: invert = (((y / 2) + (x / 3)) % 2) == 0; break;
                case 5: invert = (((x * y) % 2) + ((x * y) % 3)) == 0; break;
                case 6: invert = ((((x * y) % 2) + ((x * y) % 3)) % 2) == 0; break;
                case 7: invert = ((((x + y) % 2) + ((x * y) % 3)) % 2) == 0; break;
                }
                if (invert)
                    set(x, y, !get(x, y));
            }
        }
    }

    int penalty() const
    {
        int result = 0;
        // rules 1 and 3, rows and columns
        for (int dir = 0; dir < 2; ++dir) {
            for (int a = 0; a < m_size; ++a) {
                int runColor = -1;
                int runLen = 0;
                std::array<int, 7> history { };
                auto at = [&](int b) { return dir == 0 ? get(b, a) : get(a, b); };
                auto addHistory = [&](int len) {
                    if (history[0] == 0)
                        len += m_size; // light border before the first run
                    for (int k = 6; k > 0; --k)
                        history[size_t(k)] = history[size_t(k - 1)];
                    history[0] = len;
                };
                auto countPatterns = [&]() {
                    bool core = (history[1] == history[3]) && (history[3] == history[5])
                                && (history[2] == history[1] * 3);
                    int n = 0;
                    if (core && (history[0] >= history[1] * 4) && (history[6] >= history[1]))
                        ++n;
                    if (core && (history[6] >= history[1] * 4) && (history[0] >= history[1]))
                        ++n;
                    return n;
                };
                for (int b = 0; b < m_size; ++b) {
                    int c = at(b) ? 1 : 0;
                    if (c == runColor) {
                        ++runLen;
                        if (runLen == 5)
                            result += 3;
                        else if (runLen > 5)
                            result += 1;
                    } else {
                        if (runColor >= 0) {
                            addHistory(runLen);
                            if (runColor == 0)
                                result += countPatterns() * 40;
                        }
                        runColor = c;
                        runLen = 1;
                    }
                }
                // terminate the last run
                if (runColor == 1) {
                    addHistory(runLen);
                    runLen = 0;
                    runColor = 0;
                }
                addHistory(runLen + m_size);
                result += countPatterns() * 40;
            }
        }
        // rule 2
        for (int y = 0; y < m_size - 1; ++y) {
            for (int x = 0; x < m_size - 1; ++x) {
                bool c = get(x, y);
                if ((c == get(x + 1, y)) && (c == get(x, y + 1)) && (c == get(x + 1, y + 1)))
                    result += 3;
            }
        }
        // rule 4
        int dark = 0;
        for (int i = 0; i < m_size * m_size; ++i)
            dark += m_modules[i];
        int total = m_size * m_size;
        int k = (std::abs(dark * 20 - total * 10) + total - 1) / total - 1;
        result += k * 10;
        return result;
    }

private:
    void drawFinder(int cx, int cy)
    {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                int x = cx + dx, y = cy + dy;
                if ((x < 0) || (x >= m_size) || (y < 0) || (y >= m_size))
                    continue;
                int dist = std::max(std::abs(dx), std::abs(dy));
                setFunction(x, y, (dist != 2) && (dist != 4));
            }
        }
    }

    void drawAlignment(int cx, int cy)
    {
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx)
                setFunction(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    }

    void drawVersionBits()
    {
        if (m_version < 7)
            return;
        int rem = m_version;
        for (int i = 0; i < 12; ++i)
            rem = (rem << 1) ^ (((rem >> 11) & 1) * 0x1f25);
        int bits = (m_version << 12) | rem;
        for (int i = 0; i < 18; ++i) {
            bool bit = ((bits >> i) & 1) != 0;
            int a = m_size - 11 + i % 3;
            int b = i / 3;
            setFunction(a, b, bit);
            setFunction(b, a, bit);
        }
    }

    int m_version;
    int m_size;
    QVector<quint8> m_modules;
    QVector<quint8> m_function;
};

} // namespace


QImage qrCodeImage(const QString &text, int size)
{
    const QByteArray data = text.toUtf8();

    int version = 0;
    for (int v = 1; v <= 10; ++v) {
        int countBits = (v <= 9) ? 8 : 16;
        if (4 + countBits + data.size() * 8 <= dataCodewords(v) * 8) {
            version = v;
            break;
        }
    }
    if (!version)
        return { };

    BitBuffer bb;
    bb.append(0b0100, 4);
    bb.append(quint32(data.size()), (version <= 9) ? 8 : 16);
    for (char c : data)
        bb.append(quint8(c), 8);

    const int capacityBits = dataCodewords(version) * 8;
    bb.append(0, std::min(4, capacityBits - bb.size()));
    bb.append(0, (8 - bb.size() % 8) % 8);
    for (quint8 pad = 0xec; bb.size() < capacityBits; pad ^= (0xec ^ 0x11))
        bb.append(pad, 8);

    QVector<quint8> dataCw;
    for (char c : bb.bytes())
        dataCw.append(quint8(c));

    // split into blocks and compute error correction
    const auto blocks = blocksFor(version);
    QVector<QVector<quint8>> dataBlocks, ecBlocks;
    int offset = 0;
    int ecLen = blocks.first().total - blocks.first().data;
    for (const auto &b : blocks) {
        QVector<quint8> d = dataCw.mid(offset, b.data);
        offset += b.data;
        dataBlocks.append(d);
        ecBlocks.append(rsRemainder(d, b.total - b.data));
    }
    QVector<quint8> all;
    int maxData = 0;
    for (const auto &d : dataBlocks)
        maxData = std::max(maxData, int(d.size()));
    for (int i = 0; i < maxData; ++i) {
        for (const auto &d : dataBlocks) {
            if (i < d.size())
                all.append(d[i]);
        }
    }
    for (int i = 0; i < ecLen; ++i) {
        for (const auto &e : ecBlocks)
            all.append(e[i]);
    }

    Matrix m(version);
    m.drawFunctionPatterns();
    m.drawCodewords(all);

    int bestMask = 0;
    int bestPenalty = std::numeric_limits<int>::max();
    for (int mask = 0; mask < 8; ++mask) {
        m.applyMask(mask);
        m.drawFormatBits(mask);
        int p = m.penalty();
        if (p < bestPenalty) {
            bestPenalty = p;
            bestMask = mask;
        }
        m.applyMask(mask); // undo
    }
    m.applyMask(bestMask);
    m.drawFormatBits(bestMask);

    const int quiet = 4;
    const int modules = m.size() + 2 * quiet;
    const int scale = std::max(1, size / modules);
    QImage img(modules * scale, modules * scale, QImage::Format_RGB32);
    img.fill(Qt::white);
    for (int y = 0; y < m.size(); ++y) {
        for (int x = 0; x < m.size(); ++x) {
            if (!m.get(x, y))
                continue;
            for (int dy = 0; dy < scale; ++dy) {
                auto *line = reinterpret_cast<QRgb *>(img.scanLine((y + quiet) * scale + dy));
                for (int dx = 0; dx < scale; ++dx)
                    line[(x + quiet) * scale + dx] = qRgb(0, 0, 0);
            }
        }
    }
    return img;
}

} // namespace Scanner
