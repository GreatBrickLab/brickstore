// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QMenu>
#include <QPointer>
#include <QScrollBar>
#include <QWheelEvent>
#include <QVariant>
#include <cmath>

// Routes wheel input over menus, popups and lists to scrolling only.
class ScrollOnlyWheelGuard : public QObject
{
public:
    explicit ScrollOnlyWheelGuard(QObject *parent) : QObject(parent) { }

    static void install()
    {
        static QPointer<ScrollOnlyWheelGuard> guard;
        if (!guard && qApp) {
            guard = new ScrollOnlyWheelGuard(qApp);
            qApp->installEventFilter(guard);
        }
    }

    static void scroll(QAbstractScrollArea *area, QWheelEvent *e)
    {
        QScrollBar *vertical = area->verticalScrollBar();
        QScrollBar *horizontal = area->horizontalScrollBar();
        const bool pixel = !e->pixelDelta().isNull();
        const QPoint delta = pixel ? e->pixelDelta() : e->angleDelta();
        int x = delta.x();
        int y = delta.y();
        QScrollBar *bar = nullptr;
        int amount = 0;
        const bool vWorks = vertical && vertical->maximum() > vertical->minimum();
        const bool hWorks = horizontal && horizontal->maximum() > horizontal->minimum();
        if (y != 0 && vWorks && !e->modifiers().testFlag(Qt::ShiftModifier)) {
            bar = vertical;
            amount = y;
        } else if ((x != 0 || y != 0) && hWorks) {
            bar = horizontal;
            amount = x != 0 ? x : y;
        } else if (y != 0 && vWorks) {
            bar = vertical;
            amount = y;
        }
        if (!bar)
            return;
        double step = amount;
        if (!pixel) {
            int lines = QApplication::wheelScrollLines();
            if (lines < 0)
                step = double(amount) / 120.0 * bar->pageStep();
            else {
                int unit = bar->singleStep();
                if (auto *view = qobject_cast<QAbstractItemView *>(area);
                    view && view->verticalScrollMode() == QAbstractItemView::ScrollPerPixel)
                    unit = std::max(unit, 20);
                step = double(amount) / 120.0 * std::max(1, lines) * unit;
            }
        }
        const double total = bar->property("wheelRemainder").toDouble() - step;
        const int whole = int(std::trunc(total));
        bar->setProperty("wheelRemainder", total - whole);
        bar->setValue(std::clamp(bar->value() + whole, bar->minimum(), bar->maximum()));
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Wheel)
            return false;
        auto *receiver = qobject_cast<QWidget *>(o);
        if (!receiver)
            return false;
        auto *wheel = static_cast<QWheelEvent *>(e);
        QWidget *target = receiver;

        if (QWidget *popup = QApplication::activePopupWidget(); popup && popup->isVisible()) {
            if (receiver != popup && !popup->isAncestorOf(receiver)) {
                const QPoint local = popup->mapFromGlobal(wheel->globalPosition().toPoint());
                if (!popup->rect().contains(local)) {
                    // Never pass a wheel event through an open popup to the window below.
                    e->accept();
                    return true;
                }
                target = popup->childAt(local);
                if (!target)
                    target = popup;
            }
        }

        QVector<QAbstractScrollArea *> areas;
        bool popupWindow = false;
        bool valueControl = false;
        for (QWidget *w = target; w; w = w->parentWidget()) {
            const QString name = w->objectName();
            if (w->property("Picture3DColorWheel").toBool()
                || w->property("ScanPictureColorWheel").toBool())
                return false;
            if (name == QLatin1String("Part3DInline") || name == QLatin1String("Part3DCornerLive")
                || w->inherits("LDraw::RenderWidget"))
                return false;
            if (qobject_cast<QMenu *>(w)) {
                // QMenu scrolls its own overflowing actions.
                if (w == receiver)
                    return false;
                QWheelEvent copy(w->mapFromGlobal(wheel->globalPosition()), wheel->globalPosition(),
                                 wheel->pixelDelta(), wheel->angleDelta(), wheel->buttons(),
                                 wheel->modifiers(), wheel->phase(), wheel->inverted());
                QCoreApplication::sendEvent(w, &copy);
                e->accept();
                return true;
            }
            if (w->property("BrickStoreDocumentTable").toBool()) {
                // The parts table keeps its own color and quantity wheel behavior.
                return false;
            }
            if (auto *bar = qobject_cast<QScrollBar *>(w); bar && w == target) {
                // Let the scrollbar scroll its own area.
                return false;
            }
            // The camera preview uses the wheel to resize its scan box or zoom.
            // Keep separate popups and any scroll areas inside the preview scrollable.
            if (w->property("BrickStoreCameraPreview").toBool() && areas.isEmpty() && !valueControl)
                return false;

            if (qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractSpinBox *>(w)
                || (qobject_cast<QAbstractSlider *>(w) && !qobject_cast<QScrollBar *>(w)))
                valueControl = true;

            if (auto *area = qobject_cast<QAbstractScrollArea *>(w)) {
                if (!qobject_cast<QAbstractSpinBox *>(w))
                    areas.append(area);
            }
            if (w->property("BrickStoreScrollOnly").toBool())
                popupWindow = true;
            if (w->isWindow()) {
                const auto type = w->windowType();
                if (type == Qt::Popup)
                    popupWindow = true;
                break;
            }
        }

        if (areas.isEmpty() && !popupWindow)
            return false;

        // Preserve the modifier-based zoom of lists outside popups, but plain wheel always scrolls.
        if (!popupWindow && !valueControl
            && (wheel->modifiers().testFlag(Qt::ControlModifier)
                || wheel->modifiers().testFlag(Qt::MetaModifier)))
            return false;

        if (!areas.isEmpty()) {
            QAbstractScrollArea *chosen = areas.first();
            const QPoint delta = !wheel->pixelDelta().isNull() ? wheel->pixelDelta() : wheel->angleDelta();
            for (auto *area : std::as_const(areas)) {
                QScrollBar *bar = area->verticalScrollBar();
                if (!bar)
                    continue;
                if ((delta.y() > 0 && bar->value() > bar->minimum())
                    || (delta.y() < 0 && bar->value() < bar->maximum())) {
                    chosen = area;
                    break;
                }
                QScrollBar *h = area->horizontalScrollBar();
                if (bar->maximum() == bar->minimum() && h && h->maximum() > h->minimum()) {
                    chosen = area;
                    break;
                }
            }
            // Don't move an outer area when an inner list reaches its end inside a popup.
            if (popupWindow) {
                auto *inner = areas.first();
                if ((inner->verticalScrollBar()->maximum() > inner->verticalScrollBar()->minimum())
                    || (inner->horizontalScrollBar()->maximum() > inner->horizontalScrollBar()->minimum()))
                    chosen = inner;
            }
            scroll(chosen, wheel);
        }
        e->accept();
        return true;
    }
};
