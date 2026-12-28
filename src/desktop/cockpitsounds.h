#if defined(BS_HAS_QT_MULTIMEDIA)
#  include <QtMultimedia/QAudioFormat>
#endif
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

#include "view.h"

// v2.6: 4 curated CC0 1.0 sound themes (36 bundled 48 kHz mono 16-bit WAV files at
// :/cockpit-sounds/<theme>/<action>.wav), per-action mix-and-match, custom WAV import,
// master volume, and full-run demo playback.
namespace CockpitSounds {

// Decoded audio: mono float samples at their own sample rate.
struct Clip {
    QVector<float> samples;
    int sampleRate = 0;
    bool isEmpty() const { return samples.isEmpty() || sampleRate <= 0; }
};

enum class Theme { ClaudeStudio, RetroArcade, CozyRpg, PinballWorkshop };

struct ThemeInfo {
    Theme theme;
    QString id;          // e.g. "claude_studio"
    QString name;        // e.g. "Claude Studio"
    QString description;
};

struct SoundInfo {
    QString id;          // e.g. "claude_studio/new_part"
    QString name;        // e.g. "New Part"
    QString category;    // theme display name, e.g. "Claude Studio"
};

struct ActionInfo {
    View::FeedbackTone tone;
    QString key;         // config key under MainWindow/SortingCockpit/FeedbackSounds/
    QString fileStem;    // WAV filename stem, e.g. "new_part"
    QString name;        // plain-English action name
    QString hint;        // short trigger hint
    QString defaultSound;// e.g. "claude_studio/new_part"
};

const QVector<ThemeInfo> &themes();
QString themeId(Theme theme);
Theme currentTheme();
void applyTheme(Theme theme);

const QVector<SoundInfo> &library();
const QVector<ActionInfo> &actions();
bool isBuiltIn(const QString &id);
QString soundName(const QString &choice);
// Maps any old saved sound id (v2.5.5-v2.5.8 Kenney or legacy ids) to the matching Claude Studio id.
QString mapLegacySoundId(const QString &id);
// Resource path of a built-in sound, e.g. ":/cockpit-sounds/claude_studio/new_part.wav".
QString resourcePath(const QString &id);

// Decoded built-in sound (empty if unknown).
Clip builtInClip(const QString &id);
// Loads a WAV file or resource (8/16/24/32-bit PCM or 32/64-bit IEEE float, mono/stereo,
// any sample rate 4000-192000 Hz), downmixed to mono. Empty on failure.
Clip loadWav(const QString &path, QString *error = nullptr);
// 48000 Hz mono 16-bit PCM of a built-in sound or clip.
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

// Plays a choice at the master volume (respects the same test/offscreen guards as playFeedbackTone).
void preview(const QString &choice, View::FeedbackTone tone = View::FeedbackTone::NewPart);
void playClip(const Clip &clip);
// Plays a short 5-step demo (New Part -> +1 -> Double-Check -> Not Recognized -> Rare Color).
void playDemoSequence();

// Piper spoken sorting sounds. Choice id "piper" plays a generated WAV for that action.
QString piperPhrase(View::FeedbackTone tone);
void setPiperPhrase(View::FeedbackTone tone, const QString &phrase);
QString piperVoice(View::FeedbackTone tone);
void setPiperVoice(View::FeedbackTone tone, const QString &voiceId);
double piperPitch(View::FeedbackTone tone);
void setPiperPitch(View::FeedbackTone tone, double pitch);
double piperLength(View::FeedbackTone tone);
void setPiperLength(View::FeedbackTone tone, double lengthScale);
QStringList piperVoices();
QString piperPreviousSound(View::FeedbackTone tone);
void setPiperPreviousSound(View::FeedbackTone tone, const QString &choice);


#if defined(BS_HAS_QT_MULTIMEDIA)
// Converts a mono clip at its own sample rate into the output device's format
// (linear resample to targetFmt.sampleRate(), duplicate to every channel, encode as
// Float/Int16/Int32/UInt8) and appends ~80 ms of trailing silence. Empty on empty/invalid input.
QByteArray convertClipToFormat(const Clip &clip, const QAudioFormat &targetFmt);
// Input is 22050 Hz mono Int16 PCM.
QByteArray convertMono22050ToFormat(const QByteArray &mono22050Int16, const QAudioFormat &targetFmt);
#endif

} // namespace CockpitSounds
