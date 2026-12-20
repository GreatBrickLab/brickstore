// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QVector>

QT_FORWARD_DECLARE_CLASS(QCheckBox)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QSlider)

// v2.5.7: Sorting Sounds dialog (CC0 WAV library, per-row Import…) - master volume, preset packs and a per-action sound picker.
class SortingSoundsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SortingSoundsDialog(QWidget *parent = nullptr);

    static void showDialog(QWidget *parent);

    int actionRowCount() const { return m_combos.size(); }
    QComboBox *actionCombo(int row) const { return (row >= 0 && row < m_combos.size()) ? m_combos.at(row) : nullptr; }
    void reloadFromConfig();
    void applyPresetByIndex(int preset);

private:
    void applyTheme();
    void chooseCustomWav(int row);
    void setRowChoice(int row, const QString &choice);

    QCheckBox *m_enable = nullptr;
    QSlider *m_volume = nullptr;
    QLabel *m_volumeLabel = nullptr;
    QVector<QComboBox *> m_combos;
    bool m_loading = false;
};
