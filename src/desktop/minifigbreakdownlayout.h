#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <QApplication>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QToolButton>
#include <QTimer>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QPointer>
#include "common/config.h"

class MinifigBreakdownLayout : public QObject
{
public:
    MinifigBreakdownLayout(QFrame *panel, QWidget *view, QScrollArea *scroll,
                           QWidget * /*host*/, QGridLayout *grid)
        : QObject(panel), m_panel(panel), m_view(view), m_scroll(scroll), m_grid(grid)
    {
        setObjectName(QStringLiteral("MinifigBreakdownLayout"));
    }

    QSlider *slider = nullptr;
    QList<QFrame *> rows;
    std::function<void()> close;
    std::function<void()> refresh;

    static QString settingKey() { return QStringLiteral("MainWindow/SortingCockpit/MinifigImageSize"); }
    static int savedSize() { return std::clamp(Config::inst()->value(settingKey(), 112).toInt(), 48, 240); }

    void install()
    {
        qApp->installEventFilter(this);
    }

    // Returns the screen available to this popup.
    QRect bounds() const
    {
        QScreen *screen = m_view ? m_view->screen() : QApplication::primaryScreen();
        return screen ? screen->availableGeometry().adjusted(8, 32, -8, -8) : QRect(0, 0, 1280, 800);
    }

    void fit()
    {
        if (m_fitting)
            return;
        m_fitting = true;
        const int image = savedSize();
        const QRect area = bounds();

        // Once open, only the content inside the scroll area changes.
        if (m_panel->property("placed").toBool()) {
            int columns = 1;
            for (int c = 0; c < m_grid->columnCount(); ++c) {
                if (m_grid->columnStretch(c) > 0)
                    columns = c + 1;
            }
            const int viewportW = std::max(1, m_scroll->width()
                - m_scroll->verticalScrollBar()->sizeHint().width() - 2 * m_scroll->frameWidth());
            const int actualRowW = std::max(1, (viewportW - (columns - 1) * m_grid->spacing()) / columns);
            for (auto *row : std::as_const(rows)) {
                auto *name = row->findChild<QLabel *>(QStringLiteral("CockpitMinifigPartName"));
                int used = 20;
                auto *lay = row->layout();
                for (int j = 0; j < lay->count(); ++j) {
                    auto *w = lay->itemAt(j)->widget();
                    if (w && w != name && !w->isHidden()) {
                        const int ww = w->maximumWidth() < 16777215 && w->maximumWidth() == w->minimumWidth()
                                ? w->maximumWidth() : w->sizeHint().width();
                        used += ww + lay->spacing();
                    }
                }
                if (name) {
                    const int nameW = std::max(std::max(40, name->minimumWidth()), actualRowW - used);
                    name->setMinimumHeight(std::max(name->fontMetrics().height() + 4, name->heightForWidth(nameW)));
                }
                lay->invalidate();
                row->setMinimumHeight(std::max(image + 24, lay->minimumSize().height()));
            }
            m_grid->invalidate();
            m_fitting = false;
            return;
        }

        int minRowW = 0;
        int rowH = image + 24;
        for (auto *row : std::as_const(rows)) {
            minRowW = std::max(minRowW, row->layout()->minimumSize().width() + 4);
        }
        const int preferredRowW = std::max(minRowW, image + 820);

        const auto margins = m_panel->layout()->contentsMargins();
        int chrome = margins.top() + margins.bottom() + 4;
        int controlsW = 0;
        for (int i = 0; i < m_panel->layout()->count(); ++i) {
            auto *item = m_panel->layout()->itemAt(i);
            if (item->widget() == m_scroll)
                continue;
            chrome += item->sizeHint().height() + m_panel->layout()->spacing();
            controlsW = std::max(controlsW, item->sizeHint().width());
        }

        const int count = std::max(1, int(rows.size()));
        int columns = 1;
        for (int candidate = 1; candidate <= 3; ++candidate) {
            columns = candidate;
            const int perColumn = (count + candidate - 1) / candidate;
            const int neededH = chrome + perColumn * rowH + (perColumn - 1) * m_grid->spacing() + 8;
            if (neededH <= area.height())
                break;
            if (candidate < 3 && (candidate + 1) * preferredRowW + 40 > area.width()) {
                // A smaller column is still usable if the minimum width fits.
                if ((candidate + 1) * minRowW + 40 > area.width())
                    break;
            }
        }

        for (int i = 0; i < m_grid->rowCount(); ++i)
            m_grid->setRowStretch(i, 0);
        while (QLayoutItem *item = m_grid->takeAt(0))
            delete item;
        for (int i = 0; i < 3; ++i) {
            m_grid->setColumnStretch(i, i < columns ? 1 : 0);
            m_grid->setRowStretch(i, 0);
        }
        const int perColumn = (count + columns - 1) / columns;
        for (int i = 0; i < rows.size(); ++i)
            m_grid->addWidget(rows.at(i), i % perColumn, i / perColumn);

        // Calculate wrapped text height at the intended width.
        int width = std::max(columns * preferredRowW + (columns - 1) * m_grid->spacing() + 32,
                             controlsW + margins.left() + margins.right() + 4);
        width = std::min(width, area.width());
        const int actualRowW = std::max(1, (width - 32 - (columns - 1) * m_grid->spacing()) / columns);
        for (auto *row : std::as_const(rows)) {
            auto *name = row->findChild<QLabel *>(QStringLiteral("CockpitMinifigPartName"));
            auto *id = row->findChild<QLabel *>(QStringLiteral("CockpitMinifigPartId"));
            if (name && id) {
                int used = 20;
                auto *lay = row->layout();
                for (int j = 0; j < lay->count(); ++j) {
                    auto *w = lay->itemAt(j)->widget();
                    if (w && w != name) {
                        int ww = w->maximumWidth() < 16777215 && w->maximumWidth() == w->minimumWidth()
                                ? w->maximumWidth() : w->sizeHint().width();
                        used += ww + lay->spacing();
                    }
                }
                const int nameW = std::max(100, actualRowW - used);
                name->setMinimumHeight(std::max(name->fontMetrics().height() + 4, name->heightForWidth(nameW)));
            }
            row->layout()->activate();
            const int h = std::max(image + 24, row->layout()->minimumSize().height());
            row->setMinimumHeight(h);
            rowH = std::max(rowH, h);
        }
        m_grid->setRowStretch(perColumn, 1);
        for (int r = 0; r < perColumn; ++r)
            m_grid->setRowStretch(r, 0);

        int heightNeeded = chrome + 8;
        for (int r = 0; r < perColumn; ++r) {
            int h = 0;
            for (int i = 0; i < rows.size(); ++i)
                if (i % perColumn == r)
                    h = std::max(h, rows.at(i)->minimumHeight());
            heightNeeded += h;
        }
        heightNeeded += (perColumn - 1) * m_grid->spacing();

        if (heightNeeded > area.height())
            width = std::min(area.width(), width + m_scroll->verticalScrollBar()->sizeHint().width());
        const QSize size(width, std::min(heightNeeded, area.height()));

        QPoint pos;
        if (m_panel->property("placed").toBool()) {
            pos = m_panel->pos();
        } else {
            const QRect host = m_view->window()->frameGeometry();
            pos = host.center() - QPoint(size.width() / 2, size.height() / 2);
        }
        pos.setX(std::clamp(pos.x(), area.left(), std::max(area.left(), area.right() - size.width() + 1)));
        pos.setY(std::clamp(pos.y(), area.top(), std::max(area.top(), area.bottom() - size.height() + 1)));

        m_panel->setMinimumSize(std::min(area.width(), 520), 260);
        m_panel->setGeometry(QRect(pos, size));
        m_panel->setProperty("placed", true);
        m_fitting = false;
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_panel)
            return false;
        if (watched == m_panel && event->type() == QEvent::Close) {
            event->ignore();
            if (close)
                QTimer::singleShot(0, this, [this]() { if (close) close(); });
            return true;
        }
        if (watched == m_view) {
            if (event->type() == QEvent::Hide && m_panel->isVisible()) {
                m_hiddenWithView = true;
                m_panel->hide();
            } else if (event->type() == QEvent::Show && m_hiddenWithView) {
                m_hiddenWithView = false;
                m_panel->show();
            }
        }
        if (event->type() != QEvent::Wheel && event->type() != QEvent::KeyPress)
            return false;
        auto *w = qobject_cast<QWidget *>(watched);
        if (!w || (w != m_panel && !m_panel->isAncestorOf(w)))
            return false;
        if (event->type() == QEvent::KeyPress) {
            if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
                if (close)
                    QTimer::singleShot(0, this, [this]() { if (close) close(); });
                return true;
            }
            return false;
        }
        auto *wheel = static_cast<QWheelEvent *>(event);
        if (!wheel->modifiers().testFlag(Qt::ControlModifier)
                && !wheel->modifiers().testFlag(Qt::MetaModifier))
            return false;
        const int delta = wheel->angleDelta().y() != 0 ? wheel->angleDelta().y()
                : (wheel->angleDelta().x() != 0 ? wheel->angleDelta().x() : wheel->pixelDelta().y());
        m_zoomAccum += delta;
        if (std::abs(m_zoomAccum) >= 60 && slider) {
            const int old = slider->value();
            int next = int(std::lround(old * (m_zoomAccum > 0 ? 1.1 : 1.0 / 1.1)));
            if (next == old)
                next += m_zoomAccum > 0 ? 1 : -1;
            m_zoomAccum = 0;
            slider->setValue(std::clamp(next, slider->minimum(), slider->maximum()));
        }
        wheel->accept();
        return true;
    }

private:
    QPointer<QFrame> m_panel;
    QPointer<QWidget> m_view;
    QScrollArea *m_scroll;
    QGridLayout *m_grid;
    bool m_fitting = false;
    bool m_hiddenWithView = false;
    int m_zoomAccum = 0;
};
