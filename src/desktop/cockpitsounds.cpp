#include <cstring>
#include <cmath>
#include <QFrame>
#include <QPointer>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>
#include <vector>

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>
#include <QPointer>

#if defined(BS_HAS_QT_MULTIMEDIA)
#  include <QAudioSink>
#  include <QBuffer>
#  include <QMediaDevices>
#endif

#include "common/config.h"
#include "cockpitsounds.h"

namespace CockpitSounds {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRate = 22050;

enum class Wave { Sine, Square, Saw, Triangle };

double osc(Wave w, double phase)
{
    const double p = phase - std::floor(phase); // 0..1
    switch (w) {
    case Wave::Sine: return std::sin(2.0 * kPi * p);
    case Wave::Square: return p < 0.5 ? 1.0 : -1.0;
    case Wave::Saw: return 2.0 * p - 1.0;
    case Wave::Triangle: return p < 0.5 ? (4.0 * p - 1.0) : (3.0 - 4.0 * p);
    }
    return 0.0;
}

struct Buf {
    std::vector<float> s;
    explicit Buf(int ms = 0) : s(size_t(std::max(0, kRate * ms / 1000)), 0.0f) { }
};

// Adds a note starting at startMs. freqEnd != freqStart gives a sweep.
void note(Buf &b, double startMs, double durMs, double f0, double f1, Wave w, double amp,
          double decayRate, double attackMs = 3.0, double h2 = 0.0, double h3 = 0.0)
{
    const int start = int(kRate * startMs / 1000.0);
    const int n = std::max(1, int(kRate * durMs / 1000.0));
    if (start + n > int(b.s.size()))
        b.s.resize(size_t(start + n), 0.0f);
    const double attack = std::max(1.0, kRate * attackMs / 1000.0);
    const double release = std::max(1.0, kRate * 0.006);
    double phase = 0.0;
    for (int i = 0; i < n; ++i) {
        const double t = double(i) / double(n);
        const double f = f0 + (f1 - f0) * t;
        phase += f / double(kRate);
        double env = std::exp(-decayRate * double(i) / double(kRate));
        env *= std::min(1.0, i / attack);
        env *= std::min(1.0, (n - 1 - i) / release);
        double v = osc(w, phase) + h2 * osc(w, 2.0 * phase) + h3 * osc(w, 3.0 * phase);
        b.s[size_t(start + i)] += float(v * env * amp);
    }
}

// Bell-like tone with an inharmonic partial.
void bell(Buf &b, double startMs, double durMs, double f, double amp, double decayRate)
{
    note(b, startMs, durMs, f, f, Wave::Sine, amp, decayRate, 2.0);
    note(b, startMs, durMs, f * 2.76, f * 2.76, Wave::Sine, amp * 0.35, decayRate * 1.8, 1.0);
    note(b, startMs, durMs, f * 5.4, f * 5.4, Wave::Sine, amp * 0.12, decayRate * 3.0, 1.0);
}

void noiseBurst(Buf &b, double startMs, double durMs, double amp, double decayRate)
{
    const int start = int(kRate * startMs / 1000.0);
    const int n = std::max(1, int(kRate * durMs / 1000.0));
    if (start + n > int(b.s.size()))
        b.s.resize(size_t(start + n), 0.0f);
    quint32 seed = 22222;
    for (int i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const double r = (double(seed >> 8) / double(1 << 24)) * 2.0 - 1.0;
        const double env = std::exp(-decayRate * double(i) / double(kRate));
        b.s[size_t(start + i)] += float(r * env * amp);
    }
}

QByteArray finish(const Buf &b, double targetPeak)
{
    float peak = 0.0f;
    for (float v : b.s)
        peak = std::max(peak, std::abs(v));
    const double scale = peak > 0.0001f ? targetPeak / double(peak) : 0.0;
    QByteArray out(int(b.s.size() * sizeof(qint16)), Qt::Uninitialized);
    auto *dst = reinterpret_cast<qint16 *>(out.data());
    for (size_t i = 0; i < b.s.size(); ++i)
        dst[i] = qint16(std::clamp(double(b.s[i]) * scale * 32767.0, -32767.0, 32767.0));
    return out;
}

// Simple linear resample to kRate and downmix to mono.
QByteArray toMono22050(const std::vector<float> &in, int channels, int rate)
{
    if (in.empty() || channels < 1 || rate < 1)
        return { };
    const size_t frames = in.size() / size_t(channels);
    std::vector<float> mono(frames);
    for (size_t f = 0; f < frames; ++f) {
        float acc = 0.0f;
        for (int c = 0; c < channels; ++c)
            acc += in[f * size_t(channels) + size_t(c)];
        mono[f] = acc / float(channels);
    }
    const size_t outFrames = std::max<size_t>(1, size_t(double(frames) * double(kRate) / double(rate)));
    Buf b;
    b.s.resize(outFrames);
    for (size_t i = 0; i < outFrames; ++i) {
        const double src = double(i) * double(rate) / double(kRate);
        const size_t i0 = std::min(frames - 1, size_t(src));
        const size_t i1 = std::min(frames - 1, i0 + 1);
        const double frac = src - double(i0);
        b.s[i] = float(mono[i0] * (1.0 - frac) + mono[i1] * frac);
    }
    // Keep original loudness but guard against clipping.
    float peak = 0.0f;
    for (float v : b.s)
        peak = std::max(peak, std::abs(v));
    return finish(b, peak > 1.0f ? 0.98 : double(peak));
}

quint16 rd16(const QByteArray &d, int o) { return quint16(quint8(d[o]) | (quint8(d[o + 1]) << 8)); }
quint32 rd32(const QByteArray &d, int o)
{
    return quint32(quint8(d[o])) | (quint32(quint8(d[o + 1])) << 8) | (quint32(quint8(d[o + 2])) << 16)
           | (quint32(quint8(d[o + 3])) << 24);
}

QString actionKeyPath(const QString &key)
{
    return u"MainWindow/SortingCockpit/FeedbackSounds/"_qs + key;
}

} // namespace

const QVector<SoundInfo> &library()
{
    static const QVector<SoundInfo> lib = {
        { u"coin_chime"_qs,         QStringLiteral("Coin Chime"),           QStringLiteral("Coins & registers") },
        { u"double_coin"_qs,        QStringLiteral("Double Coin"),          QStringLiteral("Coins & registers") },
        { u"cash_register"_qs,      QStringLiteral("Cash Register"),        QStringLiteral("Coins & registers") },
        { u"barcode_beep"_qs,       QStringLiteral("Barcode Scanner"),      QStringLiteral("Scanner beeps") },
        { u"barcode_double"_qs,     QStringLiteral("Double Beep"),          QStringLiteral("Scanner beeps") },
        { u"crystal_ping"_qs,       QStringLiteral("Crystal Ping"),         QStringLiteral("Bells & chimes") },
        { u"bright_bell"_qs,        QStringLiteral("Bright Bell"),          QStringLiteral("Bells & chimes") },
        { u"marimba_up"_qs,         QStringLiteral("Marimba Up"),           QStringLiteral("Mallets") },
        { u"marimba_down"_qs,       QStringLiteral("Marimba Down"),         QStringLiteral("Mallets") },
        { u"woodblock"_qs,          QStringLiteral("Woodblock Tap"),        QStringLiteral("Percussion") },
        { u"soft_click"_qs,         QStringLiteral("Crisp Click"),          QStringLiteral("Percussion") },
        { u"pop_bubble"_qs,         QStringLiteral("Bubble Pop"),           QStringLiteral("Percussion") },
        { u"power_up"_qs,           QStringLiteral("Arcade Power-Up"),      QStringLiteral("Arcade") },
        { u"level_up"_qs,           QStringLiteral("Level Up Fanfare"),     QStringLiteral("Arcade") },
        { u"sparkle_chime"_qs,      QStringLiteral("Treasure Sparkle"),     QStringLiteral("Bells & chimes") },
        { u"harp_gliss"_qs,         QStringLiteral("Harp Shimmer"),         QStringLiteral("Bells & chimes") },
        { u"double_check_alert"_qs, QStringLiteral("Double-Check Alert"),   QStringLiteral("Alerts") },
        { u"sonar_ping"_qs,         QStringLiteral("Sonar Ping"),           QStringLiteral("Alerts") },
        { u"caution_chirp"_qs,      QStringLiteral("Caution Double-Chirp"), QStringLiteral("Alerts") },
        { u"brass_horn"_qs,         QStringLiteral("Attention Horn"),       QStringLiteral("Alerts") },
        { u"doorbell"_qs,           QStringLiteral("Two-Tone Doorbell"),    QStringLiteral("Bells & chimes") },
        { u"error_buzz"_qs,         QStringLiteral("Error Buzz"),           QStringLiteral("Errors") },
        { u"double_honk"_qs,        QStringLiteral("Double Honk"),          QStringLiteral("Errors") },
        { u"sad_slide"_qs,          QStringLiteral("Downward Slide"),       QStringLiteral("Arcade") },
        { u"undo_chirp"_qs,         QStringLiteral("Undo Chirp"),           QStringLiteral("Arcade") },
        { u"laser_zap"_qs,          QStringLiteral("Laser Zap"),            QStringLiteral("Arcade") },
        { u"retro_jump"_qs,         QStringLiteral("Retro Jump"),           QStringLiteral("Arcade") },
        { u"tri_chime"_qs,          QStringLiteral("Tri-Tone Chime"),       QStringLiteral("Bells & chimes") },
        { u"gong_mini"_qs,          QStringLiteral("Mini Gong"),            QStringLiteral("Bells & chimes") },
        { u"classic_sine"_qs,       QStringLiteral("Subtle Sine"),          QStringLiteral("Classic") },
    };
    return lib;
}

const QVector<ActionInfo> &actions()
{
    static const QVector<ActionInfo> a = {
        { View::FeedbackTone::NewPart,                u"NewPart"_qs,                QStringLiteral("New part added"),        QStringLiteral("A scan or Quick-Add adds a new lot"),      u"coin_chime"_qs },
        { View::FeedbackTone::MergedPart,             u"MergedPart"_qs,             QStringLiteral("Quantity increased"),     QStringLiteral("An added part merges into an existing lot"), u"double_coin"_qs },
        { View::FeedbackTone::VariantOrLowConfidence, u"VariantOrLowConfidence"_qs, QStringLiteral("Needs double-check"),     QStringLiteral("Look-alike or low-confidence scan match"),  u"double_check_alert"_qs },
        { View::FeedbackTone::NotRecognized,          u"NotRecognized"_qs,          QStringLiteral("Not recognized"),         QStringLiteral("A scan or entry found no match"),           u"error_buzz"_qs },
        { View::FeedbackTone::NewDrawer,              u"NewDrawer"_qs,              QStringLiteral("New drawer"),             QStringLiteral("A new drawer becomes the active drawer"),   u"power_up"_qs },
        { View::FeedbackTone::DrawerSwitched,         u"DrawerSwitched"_qs,         QStringLiteral("Drawer switched"),        QStringLiteral("The active drawer changes"),               u"woodblock"_qs },
        { View::FeedbackTone::RowDeleted,             u"RowDeleted"_qs,             QStringLiteral("Row deleted"),            QStringLiteral("A lot is deleted"),                         u"sad_slide"_qs },
        { View::FeedbackTone::RowUndone,              u"RowUndone"_qs,              QStringLiteral("Row restored"),           QStringLiteral("A deleted lot is undone or restored"),      u"undo_chirp"_qs },
        { View::FeedbackTone::RareColor,              u"RareColor"_qs,              QStringLiteral("Rare color"),             QStringLiteral("A scan adds a part in a rare color"),       u"sparkle_chime"_qs },
    };
    return a;
}

bool isBuiltIn(const QString &id)
{
    for (const auto &s : library()) {
        if (s.id == id)
            return true;
    }
    return false;
}

QString soundName(const QString &choice)
{
    if (choice == u"none"_qs)
        return QStringLiteral("Silent (Off)");
    if (choice.startsWith(u"custom:"_qs))
        return QStringLiteral("Custom WAV");
    for (const auto &s : library()) {
        if (s.id == choice)
            return s.name;
    }
    return choice;
}

QByteArray synthesize(const QString &id, int sampleRate)
{
    Buf b;
    double peak = 0.84;
    if (id == u"coin_chime"_qs) {
        note(b, 0, 80, 987.77, 987.77, Wave::Square, 0.6, 4.0, 2.0);
        note(b, 80, 420, 1318.51, 1318.51, Wave::Square, 0.6, 5.0, 2.0);
    } else if (id == u"double_coin"_qs) {
        note(b, 0, 70, 987.77, 987.77, Wave::Square, 0.6, 5.0, 2.0);
        note(b, 70, 160, 1318.51, 1318.51, Wave::Square, 0.6, 7.0, 2.0);
        note(b, 250, 70, 987.77, 987.77, Wave::Square, 0.6, 5.0, 2.0);
        note(b, 320, 380, 1318.51, 1318.51, Wave::Square, 0.6, 5.0, 2.0);
    } else if (id == u"cash_register"_qs) {
        noiseBurst(b, 0, 40, 0.7, 60.0);
        note(b, 20, 90, 220.0, 180.0, Wave::Square, 0.4, 20.0, 1.0);
        bell(b, 110, 600, 1567.98, 0.8, 4.0);
        bell(b, 200, 520, 2093.0, 0.6, 4.5);
    } else if (id == u"barcode_beep"_qs) {
        note(b, 0, 120, 2600.0, 2600.0, Wave::Square, 0.6, 0.5, 1.0);
    } else if (id == u"barcode_double"_qs) {
        note(b, 0, 80, 2600.0, 2600.0, Wave::Square, 0.6, 0.5, 1.0);
        note(b, 140, 80, 2600.0, 2600.0, Wave::Square, 0.6, 0.5, 1.0);
    } else if (id == u"crystal_ping"_qs) {
        note(b, 0, 700, 3135.96, 3135.96, Wave::Sine, 0.8, 4.5, 1.0);
        note(b, 0, 700, 6271.9, 6271.9, Wave::Sine, 0.2, 9.0, 1.0);
        note(b, 0, 700, 4700.0, 4700.0, Wave::Sine, 0.15, 7.0, 1.0);
    } else if (id == u"bright_bell"_qs) {
        bell(b, 0, 800, 1318.51, 0.8, 3.5);
    } else if (id == u"marimba_up"_qs) {
        note(b, 0, 160, 523.25, 523.25, Wave::Sine, 0.9, 14.0, 1.0, 0.0, 0.25);
        note(b, 110, 160, 659.25, 659.25, Wave::Sine, 0.9, 14.0, 1.0, 0.0, 0.25);
        note(b, 220, 300, 783.99, 783.99, Wave::Sine, 0.9, 9.0, 1.0, 0.0, 0.25);
    } else if (id == u"marimba_down"_qs) {
        note(b, 0, 160, 783.99, 783.99, Wave::Sine, 0.9, 14.0, 1.0, 0.0, 0.25);
        note(b, 110, 160, 659.25, 659.25, Wave::Sine, 0.9, 14.0, 1.0, 0.0, 0.25);
        note(b, 220, 300, 523.25, 523.25, Wave::Sine, 0.9, 9.0, 1.0, 0.0, 0.25);
    } else if (id == u"woodblock"_qs) {
        note(b, 0, 90, 820.0, 700.0, Wave::Sine, 0.9, 45.0, 0.5, 0.0, 0.3);
        note(b, 0, 90, 1970.0, 1970.0, Wave::Sine, 0.3, 80.0, 0.5);
    } else if (id == u"soft_click"_qs) {
        noiseBurst(b, 0, 25, 0.8, 160.0);
        note(b, 0, 30, 1800.0, 1400.0, Wave::Triangle, 0.6, 90.0, 0.3);
    } else if (id == u"pop_bubble"_qs) {
        note(b, 0, 90, 400.0, 1300.0, Wave::Sine, 0.9, 18.0, 1.0);
    } else if (id == u"power_up"_qs) {
        const double f[] = { 392.0, 523.25, 659.25, 783.99, 1046.5 };
        for (int i = 0; i < 5; ++i)
            note(b, i * 71, (i == 4) ? 307 : 71, f[i], f[i], Wave::Square, 0.5, 2.0, 2.0);
    } else if (id == u"level_up"_qs) {
        note(b, 0, 142, 523.25, 523.25, Wave::Square, 0.4, 1.0, 2.0);
        note(b, 142, 142, 659.25, 659.25, Wave::Square, 0.4, 1.0, 2.0);
        note(b, 283, 496, 783.99, 783.99, Wave::Square, 0.35, 2.0, 2.0);
        note(b, 283, 496, 1046.5, 1046.5, Wave::Square, 0.3, 2.0, 2.0);
        note(b, 283, 496, 1318.51, 1318.51, Wave::Saw, 0.15, 2.0, 2.0);
    } else if (id == u"sparkle_chime"_qs) {
        const double f[] = { 1567.98, 2093.0, 2637.02, 3135.96, 2637.02, 3520.0 };
        for (int i = 0; i < 6; ++i)
            note(b, i * 53, 307, f[i], f[i], Wave::Sine, 0.7, 9.0, 1.0, 0.2);
    } else if (id == u"harp_gliss"_qs) {
        const double f[] = { 523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.66, 1318.51 };
        for (int i = 0; i < 8; ++i)
            note(b, i * 47, 448, f[i], f[i], Wave::Triangle, 0.7, 5.0, 2.0);
    } else if (id == u"double_check_alert"_qs) {
        // Three rising pulses, a pause, then two high alarm blips: clearly not a coin.
        note(b, 0, 106, 880.0, 880.0, Wave::Square, 0.5, 1.0, 2.0);
        note(b, 142, 106, 1174.66, 1174.66, Wave::Square, 0.5, 1.0, 2.0);
        note(b, 283, 130, 880.0, 880.0, Wave::Square, 0.5, 1.0, 2.0);
        note(b, 507, 83, 1760.0, 1760.0, Wave::Saw, 0.45, 1.0, 1.0);
        note(b, 625, 142, 1760.0, 1760.0, Wave::Saw, 0.45, 1.0, 1.0);
    } else if (id == u"sonar_ping"_qs) {
        note(b, 0, 900, 1200.0, 1180.0, Wave::Sine, 0.9, 3.0, 2.0);
        note(b, 380, 600, 1200.0, 1180.0, Wave::Sine, 0.3, 4.0, 2.0);
    } else if (id == u"caution_chirp"_qs) {
        note(b, 0, 110, 1400.0, 2100.0, Wave::Triangle, 0.9, 2.0, 2.0);
        note(b, 170, 110, 1400.0, 2100.0, Wave::Triangle, 0.9, 2.0, 2.0);
    } else if (id == u"brass_horn"_qs) {
        note(b, 0, 450, 233.08, 233.08, Wave::Saw, 0.6, 0.6, 25.0);
        note(b, 0, 450, 293.66, 293.66, Wave::Saw, 0.5, 0.6, 25.0);
        note(b, 0, 450, 349.23, 349.23, Wave::Saw, 0.4, 0.6, 25.0);
    } else if (id == u"doorbell"_qs) {
        bell(b, 0, 450, 659.25, 0.8, 4.0);
        bell(b, 380, 700, 523.25, 0.8, 3.0);
    } else if (id == u"error_buzz"_qs) {
        note(b, 0, 150, 150.0, 140.0, Wave::Square, 0.6, 0.5, 2.0);
        note(b, 190, 220, 130.0, 110.0, Wave::Square, 0.6, 0.5, 2.0);
    } else if (id == u"double_honk"_qs) {
        note(b, 0, 160, 370.0, 360.0, Wave::Saw, 0.6, 0.5, 5.0, 0.3);
        note(b, 0, 160, 466.16, 455.0, Wave::Saw, 0.4, 0.5, 5.0);
        note(b, 230, 200, 370.0, 360.0, Wave::Saw, 0.6, 0.5, 5.0, 0.3);
        note(b, 230, 200, 466.16, 455.0, Wave::Saw, 0.4, 0.5, 5.0);
    } else if (id == u"sad_slide"_qs) {
        note(b, 0, 420, 900.0, 220.0, Wave::Triangle, 0.9, 1.5, 3.0);
    } else if (id == u"undo_chirp"_qs) {
        note(b, 0, 160, 400.0, 1400.0, Wave::Sine, 0.9, 3.0, 2.0, 0.15);
    } else if (id == u"laser_zap"_qs) {
        note(b, 0, 260, 3200.0, 200.0, Wave::Saw, 0.7, 3.0, 1.0);
    } else if (id == u"retro_jump"_qs) {
        note(b, 0, 200, 300.0, 1200.0, Wave::Square, 0.5, 2.0, 2.0);
    } else if (id == u"tri_chime"_qs) {
        note(b, 0, 260, 1046.5, 1046.5, Wave::Sine, 0.8, 5.0, 2.0, 0.2);
        note(b, 150, 260, 1318.51, 1318.51, Wave::Sine, 0.8, 5.0, 2.0, 0.2);
        note(b, 300, 450, 1567.98, 1567.98, Wave::Sine, 0.8, 4.0, 2.0, 0.2);
    } else if (id == u"gong_mini"_qs) {
        bell(b, 0, 1100, 196.0, 0.9, 2.0);
        note(b, 0, 1100, 293.0, 293.0, Wave::Sine, 0.3, 2.5, 3.0);
    } else if (id == u"classic_sine"_qs) {
        note(b, 0, 120, 1046.5, 1046.5, Wave::Sine, 0.8, 8.0, 6.0);
        peak = 0.72;
    } else {
        return { };
    }
    QByteArray pcm = finish(b, peak);
    if (sampleRate != kRate && sampleRate > 0 && !pcm.isEmpty()) {
        const auto *src = reinterpret_cast<const qint16 *>(pcm.constData());
        std::vector<float> samplesIn(size_t(pcm.size() / 2));
        for (size_t i = 0; i < samplesIn.size(); ++i)
            samplesIn[i] = float(src[i]) / 32767.0f;
        // reuse converter: treat as mono at kRate, output at sampleRate
        const size_t frames = samplesIn.size();
        const size_t outFrames = std::max<size_t>(1, size_t(double(frames) * double(sampleRate) / double(kRate)));
        QByteArray out(int(outFrames * 2), Qt::Uninitialized);
        auto *dst = reinterpret_cast<qint16 *>(out.data());
        for (size_t i = 0; i < outFrames; ++i) {
            const double sp = double(i) * double(kRate) / double(sampleRate);
            const size_t i0 = std::min(frames - 1, size_t(sp));
            const size_t i1 = std::min(frames - 1, i0 + 1);
            const double frac = sp - double(i0);
            dst[i] = qint16(std::clamp((double(samplesIn[i0]) * (1.0 - frac) + double(samplesIn[i1]) * frac) * 32767.0, -32767.0, 32767.0));
        }
        return out;
    }
    return pcm;
}

QByteArray loadWav(const QString &path, QString *error)
{
    auto fail = [&](const char *msg) { if (error) *error = QString::fromLatin1(msg); return QByteArray(); };
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly))
        return fail("cannot open file");
    const QByteArray d = f.read(64 * 1024 * 1024);
    if (d.size() < 44 || d.mid(0, 4) != "RIFF" || d.mid(8, 4) != "WAVE")
        return fail("not a WAV file");
    int fmt = 0, channels = 0, rate = 0, bits = 0;
    int dataOff = -1, dataLen = 0;
    int pos = 12;
    while (pos + 8 <= d.size()) {
        const QByteArray id = d.mid(pos, 4);
        const quint32 len = rd32(d, pos + 4);
        const int body = pos + 8;
        if (id == "fmt " && body + 16 <= d.size()) {
            fmt = rd16(d, body);
            channels = rd16(d, body + 2);
            rate = int(rd32(d, body + 4));
            bits = rd16(d, body + 14);
            if (fmt == 0xFFFE && body + 26 <= d.size())
                fmt = rd16(d, body + 24); // WAVE_FORMAT_EXTENSIBLE sub-format
        } else if (id == "data") {
            dataOff = body;
            dataLen = int(std::min<qint64>(len, d.size() - body));
        }
        pos = body + int(len) + int(len & 1);
    }
    if (fmt != 1 || dataOff < 0 || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) || rate < 4000 || rate > 192000)
        return fail("unsupported WAV format (need PCM 8/16-bit mono/stereo)");
    const int bytes = bits / 8;
    const int count = dataLen / bytes;
    if (count < channels)
        return fail("empty WAV data");
    std::vector<float> wavIn { }; wavIn.resize(size_t(count));
    for (int i = 0; i < count; ++i) {
        if (bits == 8)
            wavIn[size_t(i)] = (float(quint8(d[dataOff + i])) - 128.0f) / 128.0f;
        else
            wavIn[size_t(i)] = float(qint16(rd16(d, dataOff + i * 2))) / 32768.0f;
    }
    if (error)
        error->clear();
    return toMono22050(wavIn, channels, rate);
}

int masterVolume()
{
    return std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/FeedbackVolume"_qs, 80).toInt(), 0, 100);
}

void setMasterVolume(int percent)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/FeedbackVolume"_qs, std::clamp(percent, 0, 100));
}

QString defaultSoundFor(View::FeedbackTone tone)
{
    for (const auto &a : actions()) {
        if (a.tone == tone)
            return a.defaultSound;
    }
    return u"coin_chime"_qs;
}

QString soundFor(View::FeedbackTone tone)
{
    for (const auto &a : actions()) {
        if (a.tone == tone) {
            const QString v = Config::inst()->value(actionKeyPath(a.key)).toString();
            if (v.isEmpty())
                return a.defaultSound;
            if (v == u"none"_qs || isBuiltIn(v) || v.startsWith(u"custom:"_qs))
                return v;
            return a.defaultSound;
        }
    }
    return u"coin_chime"_qs;
}

void setSoundFor(View::FeedbackTone tone, const QString &choice)
{
    for (const auto &a : actions()) {
        if (a.tone == tone) {
            Config::inst()->setValue(actionKeyPath(a.key), choice);
            return;
        }
    }
}

void applyPreset(Preset preset)
{
    using T = View::FeedbackTone;
    if (preset == Preset::ArcadeCoin) {
        for (const auto &a : actions())
            setSoundFor(a.tone, a.defaultSound);
        setMasterVolume(80);
    } else if (preset == Preset::WarehouseLoud) {
        setSoundFor(T::NewPart, u"barcode_beep"_qs);
        setSoundFor(T::MergedPart, u"barcode_double"_qs);
        setSoundFor(T::VariantOrLowConfidence, u"brass_horn"_qs);
        setSoundFor(T::NotRecognized, u"double_honk"_qs);
        setSoundFor(T::NewDrawer, u"cash_register"_qs);
        setSoundFor(T::DrawerSwitched, u"bright_bell"_qs);
        setSoundFor(T::RowDeleted, u"caution_chirp"_qs);
        setSoundFor(T::RowUndone, u"barcode_double"_qs);
        setSoundFor(T::RareColor, u"cash_register"_qs);
        setMasterVolume(95);
    } else {
        setSoundFor(T::NewPart, u"soft_click"_qs);
        setSoundFor(T::MergedPart, u"classic_sine"_qs);
        setSoundFor(T::VariantOrLowConfidence, u"marimba_down"_qs);
        setSoundFor(T::NotRecognized, u"marimba_down"_qs);
        setSoundFor(T::NewDrawer, u"marimba_up"_qs);
        setSoundFor(T::DrawerSwitched, u"soft_click"_qs);
        setSoundFor(T::RowDeleted, u"classic_sine"_qs);
        setSoundFor(T::RowUndone, u"marimba_up"_qs);
        setSoundFor(T::RareColor, u"tri_chime"_qs);
        setMasterVolume(45);
    }
}

QByteArray pcmForChoice(const QString &choice, View::FeedbackTone tone)
{
    if (choice == u"none"_qs)
        return { };
    if (choice.startsWith(u"custom:"_qs)) {
        const QByteArray pcm = loadWav(choice.mid(7));
        if (!pcm.isEmpty())
            return pcm;
        return synthesize(defaultSoundFor(tone));
    }
    if (isBuiltIn(choice))
        return synthesize(choice);
    return synthesize(defaultSoundFor(tone));
}

QByteArray applyVolume(const QByteArray &pcm, int volumePercent)
{
    const int vol = std::clamp(volumePercent, 0, 100);
    if (vol == 100)
        return pcm;
    QByteArray out = pcm;
    auto *dst = reinterpret_cast<qint16 *>(out.data());
    const int n = out.size() / 2;
    for (int i = 0; i < n; ++i)
        dst[i] = qint16(int(dst[i]) * vol / 100);
    return out;
}

#if defined(BS_HAS_QT_MULTIMEDIA)
QByteArray convertMono22050ToFormat(const QByteArray &mono22050Int16, const QAudioFormat &targetFmt)
{
    const int inFrames = mono22050Int16.size() / 2;
    const int channels = targetFmt.channelCount();
    const int rate = targetFmt.sampleRate();
    const int bps = targetFmt.bytesPerSample();
    if (inFrames <= 0 || channels <= 0 || rate <= 0 || bps <= 0 || !targetFmt.isValid())
        return { };
    const auto sf = targetFmt.sampleFormat();
    if (sf != QAudioFormat::Float && sf != QAudioFormat::Int16 && sf != QAudioFormat::Int32 && sf != QAudioFormat::UInt8)
        return { };

    const auto *src = reinterpret_cast<const qint16 *>(mono22050Int16.constData());
    const qint64 outFrames = std::max<qint64>(1, qRound64(double(inFrames) * double(rate) / double(kRate)));
    const qint64 tailFrames = qRound64(double(rate) * 0.080);
    QByteArray out;
    out.resize(qsizetype((outFrames + tailFrames) * channels * bps));
    char *dst = out.data();

    auto encode = [&](double v) {
        v = std::clamp(v, -1.0, 1.0);
        switch (sf) {
        case QAudioFormat::Float: {
            const float f = float(v);
            std::memcpy(dst, &f, sizeof(f));
            break;
        }
        case QAudioFormat::Int16: {
            const qint16 s = qint16(std::lround(v * 32767.0));
            std::memcpy(dst, &s, sizeof(s));
            break;
        }
        case QAudioFormat::Int32: {
            const qint32 s = qint32(std::llround(v * 2147483647.0));
            std::memcpy(dst, &s, sizeof(s));
            break;
        }
        case QAudioFormat::UInt8: {
            dst[0] = char(quint8(std::clamp(std::lround(v * 127.0) + 128, 0L, 255L)));
            break;
        }
        default:
            break;
        }
        dst += bps;
    };

    for (qint64 i = 0; i < outFrames; ++i) {
        const double sp = double(i) * double(kRate) / double(rate);
        const qint64 i0 = std::min<qint64>(inFrames - 1, qint64(sp));
        const qint64 i1 = std::min<qint64>(inFrames - 1, i0 + 1);
        const double frac = sp - double(i0);
        const double v = (double(src[i0]) * (1.0 - frac) + double(src[i1]) * frac) / 32767.0;
        for (int c = 0; c < channels; ++c)
            encode(v);
    }
    for (qint64 i = 0; i < tailFrames * channels; ++i)
        encode(0.0);
    return out;
}

#endif

void playPcm(const QByteArray &pcm)
{
    if (pcm.isEmpty())
        return;
    if (qEnvironmentVariableIsSet("BS_DISABLE_AUDIO")
        || QCoreApplication::applicationName().contains(u"tst_"_qs)
        || QGuiApplication::platformName() == u"offscreen"_qs) {
        return;
    }
#if defined(BS_HAS_QT_MULTIMEDIA)
    const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (dev.isNull())
        return;

    // v2.5.6: play in the device's own preferred format. Feeding 22050 Hz mono into a
    // 48 kHz stereo WASAPI stream made every sound play too fast and high-pitched.
    QAudioFormat fmt = dev.preferredFormat();
    const auto supported = [](const QAudioFormat &f) {
        const auto s = f.sampleFormat();
        return f.isValid() && f.sampleRate() > 0 && f.channelCount() > 0
               && (s == QAudioFormat::Float || s == QAudioFormat::Int16 || s == QAudioFormat::Int32 || s == QAudioFormat::UInt8);
    };
    if (!supported(fmt) || !dev.isFormatSupported(fmt)) {
        QAudioFormat f48;
        f48.setSampleRate(48000);
        f48.setChannelCount(2);
        f48.setSampleFormat(QAudioFormat::Int16);
        QAudioFormat f22;
        f22.setSampleRate(kRate);
        f22.setChannelCount(1);
        f22.setSampleFormat(QAudioFormat::Int16);
        if (dev.isFormatSupported(f48))
            fmt = f48;
        else if (dev.isFormatSupported(f22))
            fmt = f22;
        else
            return;
    }
    const QByteArray out = convertMono22050ToFormat(pcm, fmt);
    if (out.isEmpty())
        return;

    static QPointer<QAudioSink> s_sink;
    if (s_sink) {
        s_sink->disconnect();
        s_sink->stop();
        s_sink->deleteLater();
        s_sink = nullptr;
    }
    auto *sink = new QAudioSink(dev, fmt, qApp);
    s_sink = sink;
    auto *buf = new QBuffer(sink);
    buf->setData(out);
    buf->open(QIODevice::ReadOnly);
    QObject::connect(sink, &QAudioSink::stateChanged, sink, [sink](QAudio::State st) {
        if (st == QAudio::IdleState || st == QAudio::StoppedState) {
            if (s_sink == sink)
                s_sink = nullptr;
            sink->deleteLater();
        }
    });
    sink->start(buf);
#else
    Q_UNUSED(pcm)
#endif
}

void preview(const QString &choice, View::FeedbackTone tone)
{
    playPcm(applyVolume(pcmForChoice(choice, tone), masterVolume()));
}

} // namespace CockpitSounds
