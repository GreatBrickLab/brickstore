// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QVector>
#include "bricklink/global.h"
#include "databaseresetguard.h"

QT_FORWARD_DECLARE_CLASS(QDialogButtonBox)
class SelectItem;
class SelectColor;
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QHBoxLayout)

class SelectItemDialog : public QDialog
{
    Q_OBJECT
public:
    SelectItemDialog(bool popupMode, QWidget *parent = nullptr);
    ~SelectItemDialog() override;

    void setItemType(const BrickLink::ItemType *);
    void setItem(const BrickLink::Item *);
    const BrickLink::Item *item() const;

    void setPopupPosition(const QRect &pos = QRect());

    void setLotContext(const BrickLink::Color *color, const QVector<const BrickLink::Item *> &variants);
    void updateScanButtons();
    void scrollListToCurrentItem();
    bool hasColorChoice() const { return m_hasColorChoice; }
    bool colorChanged() const;
    const BrickLink::Color *color() const;

protected:
    void moveEvent(QMoveEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *e) override;
    QSize sizeHint() const override;

private slots:
    void checkItem(const BrickLink::Item *, bool);

private:
    void refreshLotContext(const BrickLink::Item *item);
    void updateColorLabel();
    void refreshVariantPictures();
    void applySharedColorLock(const BrickLink::Color *color, bool save);
    void fitColorPane();

    bool m_popupMode = false;
    // only relevant when in popupMode and execAtPosition was called:
    QRect m_popupPos;
    bool m_userMoved = false;
    QString m_geometryConfigKey;
    SavedItem m_pendingItem;
    bool m_hasPendingItem = false;

    QDialogButtonBox *w_buttons;
    SelectItem *w_si;
    QWidget *w_colorPane = nullptr;
    SelectColor *w_color = nullptr;
    QLabel *w_colorLabel = nullptr;
    QWidget *w_variantStrip = nullptr;
    QScrollArea *w_variantScroll = nullptr;
    QWidget *w_variantHost = nullptr;
    QHBoxLayout *w_variantLayout = nullptr;
    QVector<SavedItem> m_variants;
    QWidget *w_lockNotice = nullptr;
    QLabel *w_lockNoticeText = nullptr;
    SavedItem m_originalItem;
    SavedColor m_color;
    SavedColor m_originalColor;
    SavedItem m_colorItem;
    bool m_hasColorChoice = false;
    bool m_updatingColors = false;
    DatabaseResetGuard *m_resetGuard = nullptr;
};
