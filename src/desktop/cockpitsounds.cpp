// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <algorithm>
#include <cmath>
#include <cstring>

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>
#include <QPointer>

#if defined(BS_HAS_QT_MULTIMEDIA)
#  include <QAudioSink>
#  include <QBuffer>
#  include <QMediaDevices>
#endif

#include <QFrame>
#include "common/config.h"
#include "cockpitsounds.h"

namespace CockpitSounds {

namespace {

constexpr int kInternalRate = 48000;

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

Clip parseWav(const QByteArray &d, QString *error)
{
    auto fail = [&](const char *msg) { if (error) *error = QString::fromLatin1(msg); return Clip(); };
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
    const bool pcm = (fmt == 1) && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
    const bool flt = (fmt == 3) && (bits == 32 || bits == 64);
    if (!(pcm || flt) || dataOff < 0 || channels < 1 || channels > 8 || rate < 4000 || rate > 192000)
        return fail("unsupported WAV format");
    const int bytes = bits / 8;
    const int frames = dataLen / (bytes * channels);
    if (frames < 1)
        return fail("empty WAV data");

    Clip clip;
    clip.sampleRate = rate;
    clip.samples.resize(frames);
    for (int f = 0; f < frames; ++f) {
        double acc = 0.0;
        for (int c = 0; c < channels; ++c) {
            const int o = dataOff + (f * channels + c) * bytes;
            double v = 0.0;
            if (pcm) {
                switch (bits) {
                case 8: v = (double(quint8(d[o])) - 128.0) / 128.0; break;
                case 16: v = double(qint16(rd16(d, o))) / 32768.0; break;
                case 24: {
                    qint32 s = qint32(quint8(d[o]) | (quint8(d[o + 1]) << 8) | (quint8(d[o + 2]) << 16));
                    if (s & 0x800000)
                        s -= 0x1000000;
                    v = double(s) / 8388608.0;
                    break;
                }
                case 32: v = double(qint32(rd32(d, o))) / 2147483648.0; break;
                default: break;
                }
            } else if (bits == 32) {
                float fv = 0.0f;
                const quint32 raw = rd32(d, o);
                std::memcpy(&fv, &raw, sizeof(fv));
                v = std::isfinite(fv) ? double(fv) : 0.0;
            } else {
                double dv = 0.0;
                quint64 raw = quint64(rd32(d, o)) | (quint64(rd32(d, o + 4)) << 32);
                std::memcpy(&dv, &raw, sizeof(dv));
                v = std::isfinite(dv) ? dv : 0.0;
            }
            acc += v;
        }
        clip.samples[f] = float(std::clamp(acc / double(channels), -1.0, 1.0));
    }
    if (error)
        error->clear();
    return clip;
}

} // namespace

const QVector<SoundInfo> &library()
{
    static const QVector<SoundInfo> lib = {
        { u"sc_new_part"_qs,        QStringLiteral("Claude — New Part"),          QStringLiteral("Sorting Cockpit") },
        { u"sc_merged_part"_qs,     QStringLiteral("Claude — Quantity +1"),       QStringLiteral("Sorting Cockpit") },
        { u"sc_double_check"_qs,    QStringLiteral("Claude — Double-Check Bell"), QStringLiteral("Sorting Cockpit") },
        { u"sc_not_recognized"_qs,  QStringLiteral("Claude — Not Recognized"),    QStringLiteral("Sorting Cockpit") },
        { u"sc_new_drawer"_qs,      QStringLiteral("Claude — New Drawer"),        QStringLiteral("Sorting Cockpit") },
        { u"sc_drawer_switched"_qs, QStringLiteral("Claude — Drawer Switch"),     QStringLiteral("Sorting Cockpit") },
        { u"sc_row_deleted"_qs,     QStringLiteral("Claude — Row Deleted"),       QStringLiteral("Sorting Cockpit") },
        { u"sc_row_undone"_qs,      QStringLiteral("Claude — Row Restored"),      QStringLiteral("Sorting Cockpit") },
        { u"sc_rare_color"_qs,      QStringLiteral("Claude — Rare Color"),        QStringLiteral("Sorting Cockpit") },
        { u"confirmation_chime"_qs, QStringLiteral("Confirmation Chime"),         QStringLiteral("Confirm") },
        { u"rising_confirm"_qs,     QStringLiteral("Rising Confirm"),     QStringLiteral("Confirm") },
        { u"soft_confirm"_qs,       QStringLiteral("Soft Confirm"),       QStringLiteral("Confirm") },
        { u"glass_ping"_qs,         QStringLiteral("Soft Glass Ping"),    QStringLiteral("Confirm") },
        { u"glass_tap"_qs,          QStringLiteral("Glass Tap"),          QStringLiteral("Confirm") },
        { u"pluck"_qs,              QStringLiteral("Plucked String"),     QStringLiteral("Confirm") },
        { u"warm_pop"_qs,           QStringLiteral("Warm Pop"),           QStringLiteral("Confirm") },
        { u"coin_clink"_qs,         QStringLiteral("Coin Clink"),         QStringLiteral("Confirm") },
        { u"chip_clack"_qs,         QStringLiteral("Chip Clack"),         QStringLiteral("Confirm") },
        { u"switch_snap"_qs,        QStringLiteral("Switch Snap"),        QStringLiteral("Confirm") },
        { u"select_tone"_qs,        QStringLiteral("Select Tone"),        QStringLiteral("Confirm") },
        { u"wood_tap"_qs,           QStringLiteral("Wood Tap"),           QStringLiteral("Confirm") },
        { u"question_chime"_qs,     QStringLiteral("Question Chime"),     QStringLiteral("Double-check") },
        { u"question_blip"_qs,      QStringLiteral("Question Blip"),      QStringLiteral("Double-check") },
        { u"two_tone_bell"_qs,      QStringLiteral("Two-Tone Bell"),      QStringLiteral("Double-check") },
        { u"three_tone_chime"_qs,   QStringLiteral("Three-Tone Chime"),   QStringLiteral("Double-check") },
        { u"bell_ding"_qs,          QStringLiteral("Bell Ding"),          QStringLiteral("Double-check") },
        { u"alert_descent"_qs,      QStringLiteral("Alert Descent"),      QStringLiteral("Double-check") },
        { u"soft_error"_qs,         QStringLiteral("Soft Error"),         QStringLiteral("Error") },
        { u"low_deny"_qs,           QStringLiteral("Low Deny"),           QStringLiteral("Error") },
        { u"error_drop"_qs,         QStringLiteral("Error Drop"),         QStringLiteral("Error") },
        { u"wrong_tone"_qs,         QStringLiteral("Wrong Tone"),         QStringLiteral("Error") },
        { u"power_up_chime"_qs,     QStringLiteral("Power-Up Chime"),     QStringLiteral("Special") },
        { u"level_fanfare"_qs,      QStringLiteral("Level Fanfare"),      QStringLiteral("Special") },
        { u"bright_rise"_qs,        QStringLiteral("Bright Rise"),        QStringLiteral("Special") },
        { u"open_drawer"_qs,        QStringLiteral("Open Drawer"),        QStringLiteral("Drawer & undo") },
        { u"close_drawer"_qs,       QStringLiteral("Close Drawer"),       QStringLiteral("Drawer & undo") },
        { u"undo_back"_qs,          QStringLiteral("Undo Swish"),         QStringLiteral("Drawer & undo") },
        { u"expand_rise"_qs,        QStringLiteral("Expand Rise"),        QStringLiteral("Drawer & undo") },
        { u"soft_drop"_qs,          QStringLiteral("Soft Drop"),          QStringLiteral("Drawer & undo") },
        { u"scratch"_qs,            QStringLiteral("Scratch"),            QStringLiteral("Drawer & undo") },
    };
    return lib;
}

const QVector<ActionInfo> &actions()
{
    static const QVector<ActionInfo> a = {
        { View::FeedbackTone::NewPart,                u"NewPart"_qs,                QStringLiteral("New part added"),    QStringLiteral("A scan or Quick-Add adds a new lot"),      u"sc_new_part"_qs },
        { View::FeedbackTone::MergedPart,             u"MergedPart"_qs,             QStringLiteral("Quantity increased"), QStringLiteral("An added part merges into an existing lot"), u"sc_merged_part"_qs },
        { View::FeedbackTone::VariantOrLowConfidence, u"VariantOrLowConfidence"_qs, QStringLiteral("Needs double-check"), QStringLiteral("Look-alike or low-confidence scan match"),  u"sc_double_check"_qs },
        { View::FeedbackTone::NotRecognized,          u"NotRecognized"_qs,          QStringLiteral("Not recognized"),     QStringLiteral("A scan or entry found no match"),           u"sc_not_recognized"_qs },
        { View::FeedbackTone::NewDrawer,              u"NewDrawer"_qs,              QStringLiteral("New drawer"),         QStringLiteral("A new drawer becomes the active drawer"),   u"sc_new_drawer"_qs },
        { View::FeedbackTone::DrawerSwitched,         u"DrawerSwitched"_qs,         QStringLiteral("Drawer switched"),    QStringLiteral("The active drawer changes"),                u"sc_drawer_switched"_qs },
        { View::FeedbackTone::RowDeleted,             u"RowDeleted"_qs,             QStringLiteral("Row deleted"),        QStringLiteral("A lot is deleted"),                         u"sc_row_deleted"_qs },
        { View::FeedbackTone::RowUndone,              u"RowUndone"_qs,              QStringLiteral("Row restored"),       QStringLiteral("A deleted lot is undone or restored"),      u"sc_row_undone"_qs },
        { View::FeedbackTone::RareColor,              u"RareColor"_qs,              QStringLiteral("Rare color"),         QStringLiteral("A scan adds a part in a rare color"),       u"sc_rare_color"_qs },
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

QString mapLegacySoundId(const QString &id)
{
    static const QVector<QPair<QString, QString>> legacy = {
        { u"coin_chime"_qs,         u"confirmation_chime"_qs },
        { u"double_coin"_qs,        u"rising_confirm"_qs },
        { u"cash_register"_qs,      u"coin_clink"_qs },
        { u"barcode_beep"_qs,       u"select_tone"_qs },
        { u"barcode_double"_qs,     u"rising_confirm"_qs },
        { u"crystal_ping"_qs,       u"glass_ping"_qs },
        { u"bright_bell"_qs,        u"bell_ding"_qs },
        { u"marimba_up"_qs,         u"bright_rise"_qs },
        { u"marimba_down"_qs,       u"alert_descent"_qs },
        { u"woodblock"_qs,          u"wood_tap"_qs },
        { u"soft_click"_qs,         u"glass_tap"_qs },
        { u"pop_bubble"_qs,         u"warm_pop"_qs },
        { u"power_up"_qs,           u"power_up_chime"_qs },
        { u"level_up"_qs,           u"level_fanfare"_qs },
        { u"sparkle_chime"_qs,      u"three_tone_chime"_qs },
        { u"harp_gliss"_qs,         u"glass_ping"_qs },
        { u"double_check_alert"_qs, u"question_chime"_qs },
        { u"sonar_ping"_qs,         u"bell_ding"_qs },
        { u"caution_chirp"_qs,      u"question_blip"_qs },
        { u"brass_horn"_qs,         u"two_tone_bell"_qs },
        { u"doorbell"_qs,           u"two_tone_bell"_qs },
        { u"error_buzz"_qs,         u"soft_error"_qs },
        { u"double_honk"_qs,        u"low_deny"_qs },
        { u"sad_slide"_qs,          u"soft_drop"_qs },
        { u"undo_chirp"_qs,         u"undo_back"_qs },
        { u"laser_zap"_qs,          u"alert_descent"_qs },
        { u"retro_jump"_qs,         u"bright_rise"_qs },
        { u"tri_chime"_qs,          u"three_tone_chime"_qs },
        { u"gong_mini"_qs,          u"bell_ding"_qs },
        { u"classic_sine"_qs,       u"soft_confirm"_qs },
    };
    for (const auto &p : legacy) {
        if (p.first == id)
            return p.second;
    }
    return id;
}

QString soundName(const QString &choice)
{
    if (choice == u"none"_qs)
        return QStringLiteral("Silent (Off)");
    if (choice.startsWith(u"custom:"_qs))
        return QStringLiteral("Custom WAV");
    const QString id = mapLegacySoundId(choice);
    for (const auto &s : library()) {
        if (s.id == id)
            return s.name;
    }
    return choice;
}

QString resourcePath(const QString &id)
{
    return u":/cockpit-sounds/"_qs + id + u".wav"_qs;
}

Clip loadWav(const QString &path, QString *error)
{
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = u"cannot open file"_qs;
        return { };
    }
    return parseWav(f.read(64 * 1024 * 1024), error);
}

Clip builtInClip(const QString &id)
{
    const QString mapped = mapLegacySoundId(id);
    if (!isBuiltIn(mapped))
        return { };
    return loadWav(resourcePath(mapped));
}

QByteArray builtInPcm(const QString &id)
{
    const Clip c = builtInClip(id);
    if (c.isEmpty())
        return { };
    // Linear resample to 48000 Hz mono 16-bit (no-op for the bundled 48 kHz files).
    const qsizetype n = std::max<qsizetype>(1, qRound64(double(c.samples.size()) * kInternalRate / c.sampleRate));
    QByteArray out(n * 2, Qt::Uninitialized);
    auto *dst = reinterpret_cast<qint16 *>(out.data());
    for (qsizetype i = 0; i < n; ++i) {
        const double sp = double(i) * c.sampleRate / kInternalRate;
        const qsizetype i0 = std::min<qsizetype>(c.samples.size() - 1, qsizetype(sp));
        const qsizetype i1 = std::min<qsizetype>(c.samples.size() - 1, i0 + 1);
        const double fr = sp - double(i0);
        const double v = c.samples[i0] * (1.0 - fr) + c.samples[i1] * fr;
        dst[i] = qint16(std::lround(std::clamp(v, -1.0, 1.0) * 32767.0));
    }
    return out;
}

QByteArray clipToPcm(const Clip &c)
{
    if (c.isEmpty())
        return { };
    const qsizetype n = std::max<qsizetype>(1, qRound64(double(c.samples.size()) * kInternalRate / c.sampleRate));
    QByteArray out(n * 2, Qt::Uninitialized);
    auto *dst = reinterpret_cast<qint16 *>(out.data());
    for (qsizetype i = 0; i < n; ++i) {
        const double sp = double(i) * c.sampleRate / kInternalRate;
        const qsizetype i0 = std::min<qsizetype>(c.samples.size() - 1, qsizetype(sp));
        const qsizetype i1 = std::min<qsizetype>(c.samples.size() - 1, i0 + 1);
        const double fr = sp - double(i0);
        const double v = c.samples[i0] * (1.0 - fr) + c.samples[i1] * fr;
        dst[i] = qint16(std::lround(std::clamp(v, -1.0, 1.0) * 32767.0));
    }
    return out;
}

QString defaultSoundFor(View::FeedbackTone tone)
{
    for (const auto &a : actions()) {
        if (a.tone == tone)
            return a.defaultSound;
    }
    return u"sc_new_part"_qs;
}

QString soundFor(View::FeedbackTone tone)
{
    for (const auto &a : actions()) {
        if (a.tone == tone) {
            const QString v = Config::inst()->value(actionKeyPath(a.key)).toString();
            if (v.isEmpty())
                return a.defaultSound;
            if (v == u"none"_qs || v.startsWith(u"custom:"_qs))
                return v;
            const QString mapped = mapLegacySoundId(v);
            if (isBuiltIn(mapped))
                return mapped;
            return a.defaultSound;
        }
    }
    return u"sc_new_part"_qs;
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
    if (preset == Preset::WarmStudio) {
        for (const auto &a : actions())
            setSoundFor(a.tone, a.defaultSound);
        setMasterVolume(80);
    } else if (preset == Preset::WarehouseClear) {
        setSoundFor(T::NewPart, u"select_tone"_qs);
        setSoundFor(T::MergedPart, u"three_tone_chime"_qs);
        setSoundFor(T::VariantOrLowConfidence, u"two_tone_bell"_qs);
        setSoundFor(T::NotRecognized, u"low_deny"_qs);
        setSoundFor(T::NewDrawer, u"power_up_chime"_qs);
        setSoundFor(T::DrawerSwitched, u"bell_ding"_qs);
        setSoundFor(T::RowDeleted, u"scratch"_qs);
        setSoundFor(T::RowUndone, u"bright_rise"_qs);
        setSoundFor(T::RareColor, u"level_fanfare"_qs);
        setMasterVolume(95);
    } else {
        setSoundFor(T::NewPart, u"glass_tap"_qs);
        setSoundFor(T::MergedPart, u"soft_confirm"_qs);
        setSoundFor(T::VariantOrLowConfidence, u"question_blip"_qs);
        setSoundFor(T::NotRecognized, u"error_drop"_qs);
        setSoundFor(T::NewDrawer, u"expand_rise"_qs);
        setSoundFor(T::DrawerSwitched, u"wood_tap"_qs);
        setSoundFor(T::RowDeleted, u"pluck"_qs);
        setSoundFor(T::RowUndone, u"warm_pop"_qs);
        setSoundFor(T::RareColor, u"glass_ping"_qs);
        setMasterVolume(45);
    }
}

Clip clipForChoice(const QString &choice, View::FeedbackTone tone)
{
    if (choice == u"none"_qs)
        return { };
    if (choice.startsWith(u"custom:"_qs)) {
        const Clip c = loadWav(choice.mid(7));
        if (!c.isEmpty())
            return c;
        return builtInClip(defaultSoundFor(tone));
    }
    const Clip c = builtInClip(choice);
    if (!c.isEmpty())
        return c;
    return builtInClip(defaultSoundFor(tone));
}

Clip applyVolume(const Clip &clip, int volumePercent)
{
    const double vol = std::clamp(volumePercent, 0, 100) / 100.0;
    if (vol >= 1.0)
        return clip;
    Clip out = clip;
    for (auto &s : out.samples)
        s = float(s * vol);
    return out;
}

int masterVolume()
{
    return std::clamp(Config::inst()->value(u"MainWindow/SortingCockpit/FeedbackVolume"_qs, 80).toInt(), 0, 100);
}

void setMasterVolume(int percent)
{
    Config::inst()->setValue(u"MainWindow/SortingCockpit/FeedbackVolume"_qs, std::clamp(percent, 0, 100));
}

#if defined(BS_HAS_QT_MULTIMEDIA)
QByteArray convertClipToFormat(const Clip &clip, const QAudioFormat &targetFmt)
{
    const qsizetype inFrames = clip.samples.size();
    const int channels = targetFmt.channelCount();
    const int rate = targetFmt.sampleRate();
    const int bps = targetFmt.bytesPerSample();
    if (inFrames <= 0 || clip.sampleRate <= 0 || channels <= 0 || rate <= 0 || bps <= 0 || !targetFmt.isValid())
        return { };
    const auto sf = targetFmt.sampleFormat();
    if (sf != QAudioFormat::Float && sf != QAudioFormat::Int16 && sf != QAudioFormat::Int32 && sf != QAudioFormat::UInt8)
        return { };

    const qint64 outFrames = std::max<qint64>(1, qRound64(double(inFrames) * double(rate) / double(clip.sampleRate)));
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
        const double sp = double(i) * double(clip.sampleRate) / double(rate);
        const qint64 i0 = std::min<qint64>(inFrames - 1, qint64(sp));
        const qint64 i1 = std::min<qint64>(inFrames - 1, i0 + 1);
        const double frac = sp - double(i0);
        const double v = double(clip.samples[i0]) * (1.0 - frac) + double(clip.samples[i1]) * frac;
        for (int c = 0; c < channels; ++c)
            encode(v);
    }
    for (qint64 i = 0; i < tailFrames * channels; ++i)
        encode(0.0);
    return out;
}

QByteArray convertMono22050ToFormat(const QByteArray &mono22050Int16, const QAudioFormat &targetFmt)
{
    Clip c;
    c.sampleRate = 22050;
    const qsizetype n = mono22050Int16.size() / 2;
    c.samples.resize(n);
    for (qsizetype i = 0; i < n; ++i)
        c.samples[i] = float(qint16(rd16(mono22050Int16, int(i * 2)))) / 32767.0f;
    return convertClipToFormat(c, targetFmt);
}
#endif

void playClip(const Clip &clip)
{
    if (clip.isEmpty())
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

    // Play in the device's own preferred format so nothing plays too fast or high-pitched.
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
        f22.setSampleRate(22050);
        f22.setChannelCount(1);
        f22.setSampleFormat(QAudioFormat::Int16);
        if (dev.isFormatSupported(f48))
            fmt = f48;
        else if (dev.isFormatSupported(f22))
            fmt = f22;
        else
            return;
    }
    const QByteArray out = convertClipToFormat(clip, fmt);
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
    Q_UNUSED(clip)
#endif
}

void preview(const QString &choice, View::FeedbackTone tone)
{
    playClip(applyVolume(clipForChoice(choice, tone), masterVolume()));
}

} // namespace CockpitSounds
