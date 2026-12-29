#include <QBuffer>
#include <QImageReader>
#include <QImage>
#pragma once

#include <QApplication>
#include <QIcon>
#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <QWidget>

// Light and dark variants of the original brick cockpit artwork.
// Source drawings: src/desktop/icons/cockpit-light.svg and cockpit-dark.svg.
inline QIcon brickCockpitIcon()
{
    class Engine : public QIconEngine
    {
    public:
        static const char *lightSvg() { return R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <path d="M4.5 15.5V11C4.5 5.8 7.6 2.5 12 2.5s7.5 3.3 7.5 8.5v4.5" fill="#d6edf7" stroke="#17212b" stroke-width="1.8" stroke-linejoin="round"/>
  <path d="M9.4 10.2a2.6 2.6 0 1 1 5.2 0c0 1.7-1 2.7-2.6 2.7s-2.6-1-2.6-2.7z" fill="#24313d"/>
  <path d="M8 15.5c.3-2.3 1.5-3.1 4-3.1s3.7.8 4 3.1" fill="#24313d" stroke="#24313d" stroke-width="1.2" stroke-linejoin="round"/>
  <path d="M4.5 15.2v-2h4.2v2M15.3 13.2h4.2v2" fill="#e8a917" stroke="#3b2a08" stroke-width="1.2"/>
  <rect x="2" y="15.2" width="20" height="6.3" rx="1.2" fill="#eeaa22" stroke="#2e2411" stroke-width="1.6"/>
  <path d="M2.8 18.3h18.4M12 15.6v5.3" fill="none" stroke="#684809" stroke-width="1.1"/>
</svg>)"; }
        static const char *darkSvg() { return R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <path d="M4.5 15.5V11C4.5 5.8 7.6 2.5 12 2.5s7.5 3.3 7.5 8.5v4.5" fill="#244b63" stroke="#eef4f8" stroke-width="1.8" stroke-linejoin="round"/>
  <path d="M9.4 10.2a2.6 2.6 0 1 1 5.2 0c0 1.7-1 2.7-2.6 2.7s-2.6-1-2.6-2.7z" fill="#f1f5f8"/>
  <path d="M8 15.5c.3-2.3 1.5-3.1 4-3.1s3.7.8 4 3.1" fill="#f1f5f8" stroke="#f1f5f8" stroke-width="1.2" stroke-linejoin="round"/>
  <path d="M4.5 15.2v-2h4.2v2M15.3 13.2h4.2v2" fill="#e8a917" stroke="#ffe08a" stroke-width="1.2"/>
  <rect x="2" y="15.2" width="20" height="6.3" rx="1.2" fill="#eeaa22" stroke="#ffdf91" stroke-width="1.6"/>
  <path d="M2.8 18.3h18.4M12 15.6v5.3" fill="none" stroke="#714b08" stroke-width="1.1"/>
</svg>)"; }

        void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
        {
            const bool dark = QIcon::themeName().contains(QStringLiteral("dark"))
                    || QApplication::palette().color(QPalette::Window).lightness() < 128;
            painter->save();
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            if (mode == QIcon::Disabled)
                painter->setOpacity(painter->opacity() * 0.4);
            const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
            painter->drawPixmap(rect, scaled(dark, (QSizeF(rect.size()) * dpr).toSize()));
            painter->restore();
        }

        QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
        {
            QPixmap pm(size);
            pm.fill(Qt::transparent);
            QPainter painter(&pm);
            paint(&painter, QRect(QPoint(0, 0), size), mode, state);
            return pm;
        }

        QIconEngine *clone() const override { return new Engine(*this); }

    private:
        static QPixmap scaled(bool dark, const QSize &size)
        {
            QByteArray data(dark ? darkSvg() : lightSvg());
            QBuffer buffer(&data);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer, "svg");
            reader.setScaledSize(size);
            QPixmap pm(size);
            pm.fill(Qt::transparent);
            QPainter painter(&pm);
            painter.drawImage(QRect(QPoint(0, 0), size), reader.read());
            return pm;
        }
    };
    return QIcon(new Engine);
}
