// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <cmath>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

#include "cockpitsounds.h"
#include "sortingsoundsdialog.h"
#include "view.h"

namespace {
const QString kCustomTag = QStringLiteral("__custom__");
}

SortingSoundsDialog::SortingSoundsDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(u"SortingSoundsDialog"_qs);
    setWindowTitle(tr("Sorting Sounds"));
    setModal(false);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    auto *top = new QHBoxLayout();
    m_enable = new QCheckBox(tr("Enable sounds"), this);
    m_enable->setObjectName(u"SoundsEnableCheck"_qs);
    top->addWidget(m_enable);
    top->addSpacing(16);
    top->addWidget(new QLabel(tr("Master volume"), this));
    m_volume = new QSlider(Qt::Horizontal, this);
    m_volume->setObjectName(u"SoundsVolumeSlider"_qs);
    m_volume->setRange(0, 100);
    m_volume->setMinimumWidth(180);
    top->addWidget(m_volume, 1);
    m_volumeLabel = new QLabel(this);
    m_volumeLabel->setObjectName(u"SoundsVolumeLabel"_qs);
    m_volumeLabel->setMinimumWidth(44);
    top->addWidget(m_volumeLabel);
    root->addLayout(top);

    auto *themeRow = new QHBoxLayout();
    themeRow->addWidget(new QLabel(tr("Sound Theme:"), this));
    m_themeCombo = new QComboBox(this);
    m_themeCombo->setObjectName(u"SoundsThemeCombo"_qs);
    for (const auto &t : CockpitSounds::themes()) {
        m_themeCombo->addItem(t.name, int(t.theme));
        m_themeCombo->setItemData(m_themeCombo->count() - 1, t.description, Qt::ToolTipRole);
    }
    m_themeCombo->setMinimumWidth(190);
    connect(m_themeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_loading && idx >= 0)
            applyThemeByIndex(idx);
    });
    themeRow->addWidget(m_themeCombo);

    m_testFullRunBtn = new QPushButton(tr("▶ Test Full Run"), this);
    m_testFullRunBtn->setObjectName(u"SoundsTestFullRunBtn"_qs);
    m_testFullRunBtn->setToolTip(tr("Play a short demo: New Part → +1 → Double-Check → Not Recognized → Rare Color"));
    connect(m_testFullRunBtn, &QPushButton::clicked, this, []() {
        CockpitSounds::playDemoSequence();
    });
    themeRow->addWidget(m_testFullRunBtn);

    auto *resetBtn = new QPushButton(tr("Reset Defaults"), this);
    resetBtn->setObjectName(u"SoundsResetBtn"_qs);
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        CockpitSounds::setMasterVolume(80);
        applyThemeByIndex(0);
    });
    themeRow->addWidget(resetBtn);
    themeRow->addStretch(1);
    root->addLayout(themeRow);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);
    auto bold = [this](const QString &t) {
        auto *l = new QLabel(t, this);
        QFont f = l->font();
        f.setBold(true);
        l->setFont(f);
        return l;
    };
    grid->addWidget(bold(tr("Action")), 0, 0);
    grid->addWidget(bold(tr("Sound")), 0, 1);
    grid->addWidget(bold(tr("Piper")), 0, 2);
    grid->addWidget(bold(tr("Spoken words")), 0, 3);
    grid->addWidget(bold(tr("Voice")), 0, 4);
    grid->addWidget(bold(tr("Pitch")), 0, 5);
    grid->addWidget(bold(tr("Length")), 0, 6);
    grid->addWidget(bold(tr("Test")), 0, 7);

    const auto &acts = CockpitSounds::actions();
    for (int row = 0; row < acts.size(); ++row) {
        const auto &a = acts.at(row);
        auto *nameBox = new QWidget(this);
        auto *nl = new QVBoxLayout(nameBox);
        nl->setContentsMargins(0, 0, 0, 0);
        nl->setSpacing(0);
        nl->addWidget(new QLabel(a.name, nameBox));
        auto *hint = new QLabel(a.hint, nameBox);
        hint->setObjectName(u"SoundsHint"_qs);
        nl->addWidget(hint);
        grid->addWidget(nameBox, row + 1, 0);

        auto *combo = new QComboBox(this);
        combo->setObjectName(u"SoundsCombo_"_qs + a.key);
        for (const auto &s : CockpitSounds::library())
            combo->addItem(s.category + u" — "_qs + s.name, s.id);
        combo->addItem(tr("Silent (Off)"), u"none"_qs);
        combo->addItem(tr("Custom WAV…"), kCustomTag);
        combo->setMinimumWidth(260);
        m_combos.append(combo);
        grid->addWidget(combo, row + 1, 1);

        auto *piperCheck = new QCheckBox(this);
        piperCheck->setObjectName(u"SoundsPiper_"_qs + a.key);
        piperCheck->setToolTip(tr("Use Piper speech for this action"));
        piperCheck->setAccessibleName(tr("Piper speech"));
        m_piperChecks.append(piperCheck);
        grid->addWidget(piperCheck, row + 1, 2, Qt::AlignCenter);

        auto *test = new QToolButton(this);
        test->setObjectName(u"SoundsTest_"_qs + a.key);
        test->setText(u"▶"_qs);
        test->setToolTip(tr("Play this action's sound"));
        connect(test, &QToolButton::clicked, this, [a]() {
            CockpitSounds::preview(CockpitSounds::soundFor(a.tone), a.tone);
        });
        auto *phrase = new QLineEdit(this);
        phrase->setObjectName(u"SoundsPhrase_"_qs + a.key);
        phrase->setPlaceholderText(tr("Words to speak"));
        phrase->setMinimumWidth(120);
        m_phrases.append(phrase);
        grid->addWidget(phrase, row + 1, 3);

        auto *voice = new QComboBox(this);
        voice->setObjectName(u"SoundsVoice_"_qs + a.key);
        for (const QString &id : CockpitSounds::piperVoices()) {
            QString label = id;
            if (id.contains(u"lessac"_qs)) label = tr("Lessac");
            else if (id.contains(u"amy"_qs)) label = tr("Amy");
            else if (id.contains(u"ryan"_qs)) label = tr("Ryan");
            voice->addItem(label, id);
        }
        m_voices.append(voice);
        grid->addWidget(voice, row + 1, 4);

        auto *pitch = new QSlider(Qt::Horizontal, this);
        pitch->setObjectName(u"SoundsPitch_"_qs + a.key);
        pitch->setRange(50, 200);
        pitch->setMinimumWidth(80);
        m_pitches.append(pitch);
        grid->addWidget(pitch, row + 1, 5);

        auto *length = new QSlider(Qt::Horizontal, this);
        length->setObjectName(u"SoundsLength_"_qs + a.key);
        length->setRange(50, 200);
        length->setMinimumWidth(80);
        m_lengths.append(length);
        grid->addWidget(length, row + 1, 6);

        grid->addWidget(test, row + 1, 7);

        auto *imp = new QToolButton(this);
        imp->setObjectName(u"SoundsImport_"_qs + a.key);
        imp->setText(tr("Import…"));
        imp->setToolTip(tr("Choose a WAV file for this action"));
        connect(imp, &QToolButton::clicked, this, [this, row]() { chooseCustomWav(row); });
        grid->addWidget(imp, row + 1, 8);

        const auto tone = a.tone;
        connect(phrase, &QLineEdit::editingFinished, this, [this, row, tone]() {
            if (m_loading)
                return;
            CockpitSounds::setPiperPhrase(tone, m_phrases.at(row)->text());
            if (CockpitSounds::soundFor(tone) == u"piper"_qs)
                CockpitSounds::preview(u"piper"_qs, tone);
        });
        connect(voice, &QComboBox::currentIndexChanged, this, [this, row, tone](int) {
            if (m_loading)
                return;
            CockpitSounds::setPiperVoice(tone, m_voices.at(row)->currentData().toString());
            if (CockpitSounds::soundFor(tone) == u"piper"_qs)
                CockpitSounds::preview(u"piper"_qs, tone);
        });
        connect(pitch, &QSlider::sliderReleased, this, [this, row, tone]() {
            if (m_loading)
                return;
            CockpitSounds::setPiperPitch(tone, m_pitches.at(row)->value() / 100.0);
            if (CockpitSounds::soundFor(tone) == u"piper"_qs)
                CockpitSounds::preview(u"piper"_qs, tone);
        });
        connect(length, &QSlider::sliderReleased, this, [this, row, tone]() {
            if (m_loading)
                return;
            CockpitSounds::setPiperLength(tone, m_lengths.at(row)->value() / 100.0);
            if (CockpitSounds::soundFor(tone) == u"piper"_qs)
                CockpitSounds::preview(u"piper"_qs, tone);
        });
        connect(pitch, &QSlider::valueChanged, this, [this, row, tone](int v) {
            if (!m_loading)
                CockpitSounds::setPiperPitch(tone, v / 100.0);
        });
        connect(length, &QSlider::valueChanged, this, [this, row, tone](int v) {
            if (!m_loading)
                CockpitSounds::setPiperLength(tone, v / 100.0);
        });

        connect(piperCheck, &QCheckBox::toggled, this, [this, row](bool on) {
            if (m_loading)
                return;
            const auto tone = CockpitSounds::actions().at(row).tone;
            if (on) {
                const QString current = CockpitSounds::soundFor(tone);
                if (current != u"piper"_qs)
                    CockpitSounds::setPiperPreviousSound(tone, current);
                CockpitSounds::setSoundFor(tone, u"piper"_qs);
                CockpitSounds::preview(u"piper"_qs, tone);
            } else {
                const QString previous = CockpitSounds::piperPreviousSound(tone);
                CockpitSounds::setSoundFor(tone, previous);
                m_loading = true;
                setRowChoice(row, previous);
                m_loading = false;
                CockpitSounds::preview(previous, tone);
            }
        });

        connect(combo, &QComboBox::currentIndexChanged, this, [this, row](int) {
            if (m_loading)
                return;
            auto *c = m_combos.at(row);
            const QString id = c->currentData().toString();
            if (id == kCustomTag) {
                chooseCustomWav(row);
                return;
            }
            const auto tone = CockpitSounds::actions().at(row).tone;
            CockpitSounds::setPiperPreviousSound(tone, id);
            CockpitSounds::setSoundFor(tone, id);
            if (row < m_piperChecks.size() && m_piperChecks.at(row)->isChecked()) {
                m_loading = true;
                m_piperChecks.at(row)->setChecked(false);
                m_loading = false;
            }
            CockpitSounds::preview(id, tone);
        });
    }
    grid->setColumnStretch(1, 1);
    root->addLayout(grid);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    root->addWidget(buttons);

    connect(m_enable, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_loading)
            View::setAudioMuted(!on);
    });
    connect(m_volume, &QSlider::valueChanged, this, [this](int v) {
        m_volumeLabel->setText(tr("%1%").arg(v));
        if (!m_loading)
            CockpitSounds::setMasterVolume(v);
    });
    connect(m_volume, &QSlider::sliderReleased, this, [this]() {
        CockpitSounds::preview(CockpitSounds::soundFor(View::FeedbackTone::NewPart));
    });

    applyTheme();
    reloadFromConfig();
    resize(1180, 620);
}

void SortingSoundsDialog::applyTheme()
{
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    if (dark) {
        setStyleSheet(uR"(
            QDialog#SortingSoundsDialog { background: #1b1f24; color: #e6edf3; }
            QLabel { color: #e6edf3; }
            QLabel#SoundsHint { color: #9aa4af; font-size: 11px; }
            QCheckBox { color: #e6edf3; }
            QComboBox, QPushButton, QToolButton { background: #22272e; color: #e6edf3; border: 1px solid #3a424c; border-radius: 4px; padding: 3px 8px; }
            QComboBox QAbstractItemView { background: #22272e; color: #e6edf3; selection-background-color: #0b5b75; }
            QComboBox::drop-down { border: none; width: 0px; }
            QComboBox::down-arrow { image: none; width: 0px; height: 0px; }
            QPushButton:hover, QToolButton:hover { border-color: #388bfd; }
        )"_qs);
    } else {
        setStyleSheet(uR"(
            QDialog#SortingSoundsDialog { background: #ffffff; color: #0f172a; }
            QLabel { color: #0f172a; }
            QLabel#SoundsHint { color: #64748b; font-size: 11px; }
            QComboBox, QPushButton, QToolButton { background: #f6f8fa; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 4px; padding: 3px 8px; }
            QComboBox::drop-down { border: none; width: 0px; }
            QComboBox::down-arrow { image: none; width: 0px; height: 0px; }
            QPushButton:hover, QToolButton:hover { border-color: #2563eb; }
        )"_qs);
    }
}

void SortingSoundsDialog::setRowChoice(int row, const QString &choice)
{
    auto *c = m_combos.at(row);
    int idx = c->findData(choice);
    if (choice.startsWith(u"custom:"_qs)) {
        const QString path = choice.mid(7);
        const int customIdx = c->findData(kCustomTag);
        const QString label = tr("Custom: %1").arg(QFileInfo(path).fileName());
        if (customIdx > 0 && c->itemData(customIdx - 1).toString().startsWith(u"custom:"_qs))
            c->setItemText(customIdx - 1, label), c->setItemData(customIdx - 1, choice);
        else
            c->insertItem(customIdx, label, choice);
        idx = c->findData(choice);
    }
    if (idx < 0)
        idx = c->findData(CockpitSounds::actions().at(row).defaultSound);
    c->setCurrentIndex(idx);
}

void SortingSoundsDialog::reloadFromConfig()
{
    m_loading = true;
    m_enable->setChecked(!View::isAudioMuted());
    m_volume->setValue(CockpitSounds::masterVolume());
    m_volumeLabel->setText(tr("%1%").arg(m_volume->value()));
    if (m_themeCombo) {
        const int ti = m_themeCombo->findData(int(CockpitSounds::currentTheme()));
        if (ti >= 0)
            m_themeCombo->setCurrentIndex(ti);
    }
    const auto &acts = CockpitSounds::actions();
    for (int row = 0; row < m_combos.size(); ++row) {
        const auto tone = acts.at(row).tone;
        const QString choice = CockpitSounds::soundFor(tone);
        const bool piperOn = choice == u"piper"_qs;
        setRowChoice(row, piperOn ? CockpitSounds::piperPreviousSound(tone) : choice);
        if (row < m_piperChecks.size())
            m_piperChecks.at(row)->setChecked(piperOn);
        if (row < m_phrases.size())
            m_phrases.at(row)->setText(CockpitSounds::piperPhrase(tone));
        if (row < m_voices.size()) {
            const int vi = m_voices.at(row)->findData(CockpitSounds::piperVoice(tone));
            if (vi >= 0)
                m_voices.at(row)->setCurrentIndex(vi);
        }
        if (row < m_pitches.size())
            m_pitches.at(row)->setValue(int(std::lround(CockpitSounds::piperPitch(tone) * 100.0)));
        if (row < m_lengths.size())
            m_lengths.at(row)->setValue(int(std::lround(CockpitSounds::piperLength(tone) * 100.0)));
    }
    m_loading = false;
}

void SortingSoundsDialog::chooseCustomWav(int row)
{
    const auto tone = CockpitSounds::actions().at(row).tone;
    const QString path = QFileDialog::getOpenFileName(this, tr("Choose a WAV sound"), QString(),
                                                      tr("WAV sound files (*.wav)"));
    if (path.isEmpty()) {
        m_loading = true;
        setRowChoice(row, CockpitSounds::soundFor(tone));
        m_loading = false;
        return;
    }
    const QString choice = u"custom:"_qs + path;
    CockpitSounds::setPiperPreviousSound(tone, choice);
    CockpitSounds::setSoundFor(tone, choice);
    if (row < m_piperChecks.size()) {
        m_loading = true;
        m_piperChecks.at(row)->setChecked(false);
        m_loading = false;
    }
    m_loading = true;
    setRowChoice(row, choice);
    m_loading = false;
    CockpitSounds::preview(choice, tone);
}

void SortingSoundsDialog::applyThemeByIndex(int index)
{
    const auto &all = CockpitSounds::themes();
    const auto theme = (index >= 0 && index < all.size()) ? all.at(index).theme : CockpitSounds::Theme::ClaudeStudio;
    CockpitSounds::applyTheme(theme);
    if (View::isAudioMuted())
        View::setAudioMuted(false);
    reloadFromConfig();
    CockpitSounds::preview(CockpitSounds::soundFor(View::FeedbackTone::NewPart));
}

void SortingSoundsDialog::showDialog(QWidget *parent)
{
    static QPointer<SortingSoundsDialog> dlg;
    if (!dlg)
        dlg = new SortingSoundsDialog(parent ? parent->window() : nullptr);
    dlg->reloadFromConfig();
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

#include "moc_sortingsoundsdialog.cpp"
