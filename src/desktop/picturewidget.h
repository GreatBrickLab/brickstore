// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QIcon>
#include <QImage>
#include <QStackedLayout>
#include <functional>

#include <QCoro/QCoroTask>

#include "bricklink/global.h"

namespace LDraw {
class Part;
class RenderWidget;
}
QT_FORWARD_DECLARE_CLASS(QDialog)
QT_FORWARD_DECLARE_CLASS(QPainter)
QT_FORWARD_DECLARE_CLASS(QAbstractButton)
QT_FORWARD_DECLARE_CLASS(QWheelEvent)
QT_FORWARD_DECLARE_CLASS(QTableView)
QT_FORWARD_DECLARE_CLASS(QAction)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QMenu)
QT_FORWARD_DECLARE_CLASS(QStackedLayout)


class PictureWidget : public QFrame
{
    Q_OBJECT

public:
    PictureWidget(QWidget *parent = nullptr);
    ~PictureWidget() override;

    void setItemAndColor(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);

    static void attach3DView(QWidget *picture, const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
    static void attach3DView(QWidget *picture, const BrickLink::Item *item, const BrickLink::Color *color,
                             QWidget *buttonHost);
    // True only after the library has confirmed that this part has an LDraw model.
    static bool has3DModel(const BrickLink::Item *item);
    static void bind3DToggle(QAbstractButton *button, const BrickLink::Item *item, bool availableHardware = true);
    static void watch3DModels(QObject *owner, std::function<void()> callback);
    static QRect corner3DRect(const QRect &cell, int leftInset = 0);
    static void paintCorner3D(QPainter *p, const QRect &r);
    static void attach3DTable(QTableView *table, std::function<QRect(const QModelIndex &)> variantBadge,
                              std::function<void(const QModelIndex &)> showVariants,
                              std::function<int(const QModelIndex &)> variantCount = {});

    // In-place 3D view for popups. The overlay is positioned over the picture without entering a layout.
    static QWidget *showInline3D(QWidget *host, const QRect &area, const BrickLink::Item *item,
                                 const BrickLink::Color *color, std::function<void()> closed = {});
    static QWidget *inline3D(const QWidget *host);
    static void recolorInline3D(QWidget *host, const BrickLink::Color *color);
    static void setInline3DColorWheel(QWidget *host, std::function<bool(QWheelEvent *)> callback);
    static bool hasInline3D(const QWidget *host);
    static void closeInline3D(QWidget *host, bool notify = true);
    static void attachInline3D(QWidget *picture, const BrickLink::Item *item,
                               const BrickLink::Color *color = nullptr,
                               std::function<QRect()> area = {});

    bool prefer3D() const;
    void setPrefer3D(bool b);

signals:
    void prefer3DChosen(bool prefer3D);

protected slots:
    void showImage();
    void stackSwitch();
    void languageChange();
    void paletteChange();

protected:
    void changeEvent(QEvent *e) override;
    bool event(QEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void updateButtons();

    QCoro::Task<> screenshot3D();
    QCoro::Task<> saveImage(QImage img);

    const BrickLink::Item * m_item = nullptr;
    const BrickLink::Color *m_color = nullptr;
    BrickLink::PictureRef m_pic;
    QLabel *w_text = nullptr;
    QLabel *w_image = nullptr;
    QImage m_image;
    bool m_prefer3D = true;
    bool m_supports3D = true;
    LDraw::RenderWidget *w_ldraw = nullptr;
    QToolButton *w_2d = nullptr;
    QToolButton *w_3d = nullptr;
    QToolButton *w_reloadRescale = nullptr;
    QIcon m_rescaleIcon;
    QIcon m_reloadIcon;
    QMenu *m_contextMenu = nullptr;
    QStackedLayout *w_stackLayout;
    QSize m_currentImageSize;

    QAction *m_renderSettings;
    QAction *m_screenshot3D;
    QAction *m_copyImage;
    QAction *m_saveImageAs;
    QAction *m_blCatalog;
    QAction *m_blPriceGuide;
    QAction *m_blLotsForSale;
};
