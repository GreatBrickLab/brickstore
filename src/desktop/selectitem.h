#include <QModelIndex>
// Copyright (C) 2004-2026 Robert Griebl

// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QImage>
#include <QVector>

#include "bricklink/global.h"

QT_FORWARD_DECLARE_CLASS(QStringListModel)


class SelectItemPrivate;

// Set to true to show the catalog picker webcam and phone camera buttons in Sorting Cockpit too.
// Both buttons are always available in Classic view.
constexpr bool SelectItemScanButtonsInCockpitEnabled = false;

class SelectItem : public QWidget
{
    Q_OBJECT
    friend class TestInlineAdd;
public:
    SelectItem(QWidget *parent = nullptr);
    ~SelectItem() override;

    bool hasExcludeWithoutInventoryFilter() const;
    void setExcludeWithoutInventoryFilter(bool b);

    const BrickLink::Color *colorFilter() const;
    void setColorFilter(const BrickLink::Color *color);

    QSize sizeHint() const override;

    const BrickLink::Category *currentCategory() const;
    const BrickLink::ItemType *currentItemType() const;
    const BrickLink::Item *currentItem() const;

    void setCurrentCategory(const BrickLink::Category *cat);
    bool setCurrentItemType(const BrickLink::ItemType *it);
    bool setCurrentItem(const BrickLink::Item *item, bool force_items_category = false);

    void updateScanButtonsForMode();
    static void updateAllScanButtonsForMode();
    double zoomFactor() const;
    void setZoomFactor(double zoom);

    void clearFilter();
    // Selects this item in its own item type and category and scrolls to it.
    void selectItemInCategory(const BrickLink::Item *item);
    void scrollToSelectedItem() { ensureSelectionVisible(); }
    void setFilterFavoritesModel(QStringListModel *model);

    QByteArray saveState() const;
    bool restoreState(const QByteArray &ba);
    static QByteArray defaultState();

signals:
    void hasColors(bool);
    void hasSubConditions(bool);
    void itemSelected(const BrickLink::Item *, bool confirmed);
    void showInColor(const BrickLink::Color *color);

public slots:
    void itemConfirmed();

protected slots:
    void applyFilter();
    void languageChange();
    void showContextMenu(const QPoint &);
    void setViewMode(int);

protected:
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void changeEvent(QEvent *e) override;

private:
    void init();
    void ensureSelectionVisible();
    void alignItemListToRows(const QModelIndex &idx);
    void sortItems(int section, Qt::SortOrder order);
    void scanItemInternal();
    void applyScannedItems(const QVector<const BrickLink::Item *> &items);
#if defined(BS_HAS_PHONE_CAMERA)
    void showPhoneCamera();
    void stopPhoneCamera();
    void scanPhoneImage(const QImage &image);
    void setPhoneStatus(const QString &text, bool error = false);
    void updatePhoneScanButton();
#endif

protected:
    std::unique_ptr<SelectItemPrivate> d;
};
