#if defined(BS_HAS_QT_MULTIMEDIA)
#  include <QtMultimedia/QAudioFormat>
#endif
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

#include "view.h"

// v2.5.7: 31 built-in Sorting Cockpit sounds, all real CC0 1.0 WAV recordings by Kenney
// (bundled as :/cockpit-sounds/<id>.wav, 48000 Hz mono 16-bit). No synthesized tones.
// Per-action choices are a built-in id, "none" or "custom:<path>".
namespace CockpitSounds {

// Decoded audio: mono float samples at their own sample rate.
struct Clip {
    QVector<float> samples;
    int sampleRate = 0;
    bool isEmpty() const { return samples.isEmpty() || sampleRate <= 0; }
};

struct SoundInfo {
    QString id;
    QString name;
    QString category;
};

struct ActionInfo {
    View::FeedbackTone tone;
    QString key;      // config key under MainWindow/SortingCockpit/FeedbackSounds/
    QString name;     // plain-English action name
    QString hint;     // short trigger hint
    QString defaultSound;
};

enum class Preset { WarmStudio, WarehouseClear, SubtleMinimal };

const QVector<SoundInfo> &library();
const QVector<ActionInfo> &actions();
bool isBuiltIn(const QString &id);
QString soundName(const QString &choice);
// Maps a v2.5.5/v2.5.6 synthesized sound id to the closest CC0 WAV id (unchanged otherwise).
QString mapLegacySoundId(const QString &id);
// Resource path of a built-in sound, e.g. ":/cockpit-sounds/confirmation_chime.wav".
QString resourcePath(const QString &id);

// Decoded built-in sound (empty if unknown).
Clip builtInClip(const QString &id);
// Loads a WAV file or resource (8/16/24/32-bit PCM or 32/64-bit IEEE float, mono/stereo,
// any sample rate 4000-192000 Hz), downmixed to mono. Empty on failure.
Clip loadWav(const QString &path, QString *error = nullptr);
// 48000 Hz mono 16-bit PCM of a built-in sound (kept for callers that want raw PCM).
QByteArray builtInPcm(const QString &id);
QByteArray clipToPcm(const Clip &clip);
// Clip for a stored choice ("none" -> empty; missing custom file -> action default).
Clip clipForChoice(const QString &choice, View::FeedbackTone tone);
Clip applyVolume(const Clip &clip, int volumePercent);

int masterVolume();
void setMasterVolume(int percent);
QString defaultSoundFor(View::FeedbackTone tone);
QString soundFor(View::FeedbackTone tone);
void setSoundFor(View::FeedbackTone tone, const QString &choice);
void applyPreset(Preset preset);

// Plays a choice at the master volume (respects the same test/offscreen guards as playFeedbackTone).
void preview(const QString &choice, View::FeedbackTone tone = View::FeedbackTone::NewPart);
void playClip(const Clip &clip);

#if defined(BS_HAS_QT_MULTIMEDIA)
// Converts a mono clip at its own sample rate into the output device's format
// (linear resample to targetFmt.sampleRate(), duplicate to every channel, encode as
// Float/Int16/Int32/UInt8) and appends ~80 ms of trailing silence. Empty on empty/invalid input.
QByteArray convertClipToFormat(const Clip &clip, const QAudioFormat &targetFmt);
// v2.5.6 compatibility: input is 22050 Hz mono Int16 PCM.
QByteArray convertMono22050ToFormat(const QByteArray &mono22050Int16, const QAudioFormat &targetFmt);
#endif

} // namespace CockpitSounds
