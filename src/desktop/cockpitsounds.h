// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

#include "view.h"

// v2.5.5: 30 built-in synthesized Sorting Cockpit sounds, per-action choices
// (built-in id, "none" or "custom:<path>"), master volume and preset packs.
namespace CockpitSounds {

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

enum class Preset { ArcadeCoin, WarehouseLoud, SubtleClassic };

const QVector<SoundInfo> &library();
const QVector<ActionInfo> &actions();
bool isBuiltIn(const QString &id);
QString soundName(const QString &choice);

// 22050 Hz mono 16-bit PCM for a built-in sound id (empty if unknown).
QByteArray synthesize(const QString &id, int sampleRate = 22050);
// Loads a PCM WAV (8/16-bit, mono/stereo), converted to 22050 Hz mono 16-bit. Empty on failure.
QByteArray loadWav(const QString &path, QString *error = nullptr);
// PCM for a stored choice ("none" -> empty; missing custom file -> action default).
QByteArray pcmForChoice(const QString &choice, View::FeedbackTone tone);
QByteArray applyVolume(const QByteArray &pcm, int volumePercent);

int masterVolume();
void setMasterVolume(int percent);
QString defaultSoundFor(View::FeedbackTone tone);
QString soundFor(View::FeedbackTone tone);
void setSoundFor(View::FeedbackTone tone, const QString &choice);
void applyPreset(Preset preset);

// Plays a choice at the master volume (respects the same test/offscreen guards as playFeedbackTone).
void preview(const QString &choice, View::FeedbackTone tone = View::FeedbackTone::NewPart);
void playPcm(const QByteArray &pcm);

} // namespace CockpitSounds
