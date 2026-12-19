// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QLabel>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QResizeEvent>
#include <QFont>
#include <QPixmap>
#include <QColor>
#include <QPalette>

#include "scanner/qrcode.h"
#include "phonecameradialog.h"


PhoneCameraDialog::PhoneCameraDialog(QWidget *parent)
    : QDialog(parent)
{
    setModal(false);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setSizeGripEnabled(false);

    m_title = new QLabel(this);
    m_title->setAlignment(Qt::AlignCenter);
    m_title->setWordWrap(true);
    QFont titleFont = m_title->font();
    titleFont.setBold(true);
    m_title->setFont(titleFont);

    m_qr = new QLabel(this);
    m_qr->setAlignment(Qt::AlignCenter);
    m_qr->setFixedSize(280, 280);

    m_url = new QLabel(this);
    m_url->setAlignment(Qt::AlignCenter);
    m_url->setTextFormat(Qt::RichText);
    m_url->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_url->setOpenExternalLinks(true);
    m_url->setWordWrap(true);

    m_httpsHint = new QLabel(this);
    m_httpsHint->setAlignment(Qt::AlignCenter);
    m_httpsHint->setWordWrap(true);
    QFont hintFont = m_httpsHint->font();
    hintFont.setPointSizeF(hintFont.pointSizeF() * 0.9);
    m_httpsHint->setFont(hintFont);
    QPalette hintPal = m_httpsHint->palette();
    hintPal.setColor(QPalette::WindowText, hintPal.color(QPalette::PlaceholderText));
    m_httpsHint->setPalette(hintPal);
    m_httpsHint->hide();

    m_status = new QLabel(this);
    m_status->setAlignment(Qt::AlignCenter);
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    m_status->setMinimumHeight(m_status->fontMetrics().lineSpacing() * 3);

    m_disconnect = new QPushButton(this);
    m_disconnect->setAutoDefault(false);
    connect(m_disconnect, &QPushButton::clicked, this, [this]() {
        emit disconnectRequested();
    });

    m_close = new QPushButton(this);
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::hide);

    auto *buttons = new QHBoxLayout();
    buttons->addWidget(m_disconnect);
    buttons->addStretch(1);
    buttons->addWidget(m_close);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_title);
    layout->addWidget(m_qr, 0, Qt::AlignCenter);
    layout->addWidget(m_url);
    layout->addWidget(m_httpsHint);
    layout->addWidget(m_status);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    languageChange();
}

void PhoneCameraDialog::setSessionUrl(const QUrl &sessionUrl)
{
    if (sessionUrl.isEmpty()) {
        m_qrImage = { };
        m_url->clear();
        m_httpsHint->hide();
    } else {
        const QString urlText = sessionUrl.toString();
        m_qrImage = Scanner::qrCodeImage(urlText, 560);
        m_url->setText(u"<a href=\""_qs + urlText.toHtmlEscaped() + u"\">" + urlText.toHtmlEscaped()
                       + u"</a>");
        m_httpsHint->setVisible(sessionUrl.scheme() == u"https"_qs);
    }
    updateQrPixmap();
}

void PhoneCameraDialog::setStatus(const QString &text, bool error)
{
    if (error) {
        QPalette pal = m_status->palette();
        pal.setColor(QPalette::WindowText, QColor(0xb0, 0x00, 0x20));
        m_status->setPalette(pal);
    } else {
        m_status->setPalette(QPalette());
    }
    m_status->setText(text);
}

void PhoneCameraDialog::updateQrPixmap()
{
    if (m_qrImage.isNull()) {
        m_qr->clear();
        return;
    }
    const qreal dpr = devicePixelRatioF();
    QPixmap pm = QPixmap::fromImage(m_qrImage).scaled(QSize(m_qr->size()) * dpr, Qt::KeepAspectRatio,
                                                     Qt::FastTransformation);
    pm.setDevicePixelRatio(dpr);
    m_qr->setPixmap(pm);
}

void PhoneCameraDialog::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    QDialog::changeEvent(e);
}

void PhoneCameraDialog::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    updateQrPixmap();
}

void PhoneCameraDialog::languageChange()
{
    setWindowTitle(tr("Phone Camera"));
    m_title->setText(tr("Scan this QR code with your phone's camera"));
    m_httpsHint->setText(tr("First time? Tap Show Details → Visit this website on your phone."));
    m_disconnect->setText(tr("Disconnect"));
    m_disconnect->setToolTip(tr("Stop the phone camera. The phone will need to scan a new QR code to connect again."));
    m_close->setText(tr("Close"));
    m_close->setToolTip(tr("Close this window. The phone camera keeps running in the background."));
}

#include "moc_phonecameradialog.cpp"
