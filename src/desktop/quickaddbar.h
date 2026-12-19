// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QPointer>
#include <QVector>

#include "bricklink/global.h"

QT_FORWARD_DECLARE_CLASS(QCheckBox)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QCompleter)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QSpinBox)
QT_FORWARD_DECLARE_CLASS(QStandardItemModel)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QToolButton)

class View;

class QuickAddBar : public QFrame
{
    Q_OBJECT
public:
    explicit QuickAddBar(QWidget *parent = nullptr);
    ~QuickAddBar() override;

    void attach(View *view);
    void focusSearch();
    void setAddItemsDockVisible(bool visible);

    const BrickLink::Item *currentItem() const { return m_currentItem; }
    const BrickLink::Color *currentColor() const;

    void selectItem(const BrickLink::Item *item);
    void selectColor(const BrickLink::Color *color);
    void setQuantity(int qty);
    void setCondition(BrickLink::Condition cond);
    void setMergeEnabled(bool merge);

    bool addCurrentItem();

    QLineEdit *searchEdit() const { return m_searchEdit; }
    QComboBox *colorCombo() const { return m_colorCombo; }
    QSpinBox *qtySpin() const { return m_qtySpin; }
    QComboBox *conditionCombo() const { return m_condCombo; }
    QCheckBox *mergeCheck() const { return m_mergeCheck; }
    QPushButton *addButton() const { return m_addButton; }
    QLabel *statusLabel() const { return m_statusLabel; }

    static QVector<const BrickLink::Item *> rankItems(const QString &query, int maxResults = 20);

signals:
    void toggleAddItemsRequested();
    void multiPartScanRequested();

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void updateSuggestions();
    void onCompletionActivated(const QModelIndex &index);
    void onAddClicked();

private:
    void languageChange();
    void populateColorsForItem(const BrickLink::Item *item);
    void updateAddEnabled();
    void showStatus(const QString &text);
    const BrickLink::Item *resolveCurrentInput();

    QPointer<View> m_view;
    const BrickLink::Item *m_currentItem = nullptr;
    uint m_lastColorId = 11; // Black default

    QLineEdit *m_searchEdit = nullptr;
    QStandardItemModel *m_completerModel = nullptr;
    QCompleter *m_completer = nullptr;
    QTimer *m_searchTimer = nullptr;

    QComboBox *m_colorCombo = nullptr;
    QSpinBox *m_qtySpin = nullptr;
    QComboBox *m_condCombo = nullptr;
    QCheckBox *m_mergeCheck = nullptr;
    QPushButton *m_addButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_statusTimer = nullptr;

    QToolButton *m_addDockButton = nullptr;
    QToolButton *m_scanButton = nullptr;

    bool m_updatingSearchText = false;
};
