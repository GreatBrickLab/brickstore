// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QVector>

QT_FORWARD_DECLARE_CLASS(QCheckBox)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QSlider)
QT_FORWARD_DECLARE_CLASS(QLineEdit)

// v2.6: Sorting Sounds dialog — 4 curated CC0 themes, Test Full Run demo, master volume,
// per-action mix-and-match dropdowns, Test buttons, and per-row custom WAV Import.
class SortingSoundsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SortingSoundsDialog(QWidget *parent = nullptr);

    static void showDialog(QWidget *parent);

    int actionRowCount() const { return m_combos.size(); }
    QComboBox *actionCombo(int row) const { return (row >= 0 && row < m_combos.size()) ? m_combos.at(row) : nullptr; }
    QComboBox *themeCombo() const { return m_themeCombo; }
    QPushButton *testFullRunButton() const { return m_testFullRunBtn; }
    void reloadFromConfig();
    void applyThemeByIndex(int index);

private:
    void applyTheme();
    void chooseCustomWav(int row);
    void setRowChoice(int row, const QString &choice);

    QCheckBox *m_enable = nullptr;
    QSlider *m_volume = nullptr;
    QLabel *m_volumeLabel = nullptr;
    QComboBox *m_themeCombo = nullptr;
    QPushButton *m_testFullRunBtn = nullptr;
    QVector<QComboBox *> m_combos;
    QVector<QCheckBox *> m_piperChecks;
    QVector<QLineEdit *> m_phrases;
    QVector<QComboBox *> m_voices;
    QVector<QSlider *> m_pitches;
    QVector<QSlider *> m_lengths;
    bool m_loading = false;
};
