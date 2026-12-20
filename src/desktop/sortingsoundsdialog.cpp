#include <QFrame>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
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

    auto *presets = new QHBoxLayout();
    presets->addWidget(new QLabel(tr("Presets:"), this));
    const QStringList presetNames = { tr("Warm Studio"), tr("Warehouse Clear"), tr("Subtle Minimal"), tr("Reset Defaults") };
    for (int i = 0; i < presetNames.size(); ++i) {
        auto *b = new QPushButton(presetNames.at(i), this);
        b->setObjectName(u"SoundsPreset%1"_qs.arg(i));
        connect(b, &QPushButton::clicked, this, [this, i]() { applyPresetByIndex(i); });
        presets->addWidget(b);
    }
    presets->addStretch(1);
    root->addLayout(presets);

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
    grid->addWidget(bold(tr("Test")), 0, 2);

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
            combo->addItem(s.name + u"  ("_qs + s.category + u")"_qs, s.id);
        combo->addItem(tr("Silent (Off)"), u"none"_qs);
        combo->addItem(tr("Custom WAV…"), kCustomTag);
        combo->setMinimumWidth(260);
        m_combos.append(combo);
        grid->addWidget(combo, row + 1, 1);

        auto *test = new QToolButton(this);
        test->setObjectName(u"SoundsTest_"_qs + a.key);
        test->setText(u"▶"_qs);
        test->setToolTip(tr("Play this action's sound"));
        connect(test, &QToolButton::clicked, this, [a]() {
            CockpitSounds::preview(CockpitSounds::soundFor(a.tone), a.tone);
        });
        grid->addWidget(test, row + 1, 2);

        auto *imp = new QToolButton(this);
        imp->setObjectName(u"SoundsImport_"_qs + a.key);
        imp->setText(tr("Import…"));
        imp->setToolTip(tr("Choose a WAV file for this action"));
        connect(imp, &QToolButton::clicked, this, [this, row]() { chooseCustomWav(row); });
        grid->addWidget(imp, row + 1, 3);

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
            CockpitSounds::setSoundFor(tone, id);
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
    resize(640, 560);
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
            QPushButton:hover, QToolButton:hover { border-color: #388bfd; }
        )"_qs);
    } else {
        setStyleSheet(uR"(
            QDialog#SortingSoundsDialog { background: #ffffff; color: #0f172a; }
            QLabel { color: #0f172a; }
            QLabel#SoundsHint { color: #64748b; font-size: 11px; }
            QComboBox, QPushButton, QToolButton { background: #f6f8fa; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 4px; padding: 3px 8px; }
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
        // Show the chosen file name in a dedicated entry placed before "Custom WAV…".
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
    const auto &acts = CockpitSounds::actions();
    for (int row = 0; row < m_combos.size(); ++row)
        setRowChoice(row, CockpitSounds::soundFor(acts.at(row).tone));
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
    CockpitSounds::setSoundFor(tone, choice);
    m_loading = true;
    setRowChoice(row, choice);
    m_loading = false;
    CockpitSounds::preview(choice, tone);
}

void SortingSoundsDialog::applyPresetByIndex(int preset)
{
    CockpitSounds::applyPreset(preset == 1 ? CockpitSounds::Preset::WarehouseClear
                               : preset == 2 ? CockpitSounds::Preset::SubtleMinimal
                                             : CockpitSounds::Preset::WarmStudio);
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
