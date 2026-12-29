#include "desktop/shutterpanel.h"
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QApplication>
#include <QSet>
#include <QAbstractSpinBox>
#include <QCursor>
#include <QAbstractScrollArea>
#include <QSlider>
#include <QDockWidget>
#include <QComboBox>
#include <QAbstractButton>
#include <QTimer>
#include <QDesktopServices>
#include <QClipboard>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "desktop/cockpithelp.h"
#include "desktop/mainwindow.h"
#include "desktop/view.h"
#include "desktop/view_p.h"
#include "common/documentmodel.h"
#include <QTableView>
#include <QTabBar>
#include <QHeaderView>

// ============================================================================
// CockpitHelpHighlightOverlay
// ============================================================================

CockpitHelpHighlightOverlay::CockpitHelpHighlightOverlay(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(u"CockpitHelpHighlightOverlay"_qs);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    hide();
}

void CockpitHelpHighlightOverlay::setTargetRect(const QRect &rectInParent, const QString &label)
{
    m_targetRect = rectInParent;
    m_label = label;
    if (parentWidget())
        setGeometry(parentWidget()->rect());
    show();
    raise();
    update();
}

void CockpitHelpHighlightOverlay::clearTarget()
{
    m_targetRect = QRect();
    m_label.clear();
    if (m_allMode) {
        update();
        return;
    }
    hide();
}

void CockpitHelpHighlightOverlay::paintFocusedTarget(QPaintEvent *)
{
    if (!m_targetRect.isValid() || m_targetRect.isEmpty())
        return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(m_targetRect).adjusted(-2.0, -2.0, 2.0, 2.0);
    p.setPen(QPen(QColor(238, 172, 40, 90), 6.0));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r.adjusted(-1.0, -1.0, 1.0, 1.0), 9.0, 9.0);

    p.setPen(QPen(QColor(u"#EEAC28"_qs), 2.5));
    p.setBrush(QColor(238, 172, 40, 24));
    p.drawRoundedRect(r, 8.0, 8.0);

    if (!m_label.isEmpty()) {
        QFont f = font();
        f.setPointSize(9);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        const int pw = fm.horizontalAdvance(m_label) + 14;
        const int ph = fm.height() + 6;
        const int lx = std::clamp(int(r.left()), 6, std::max(6, width() - pw - 6));
        const int ly = (r.top() - ph - 4 >= 6) ? int(r.top() - ph - 4) : int(r.bottom() + 4);
        const QRect pill(lx, ly, pw, ph);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(u"#EEAC28"_qs));
        p.drawRoundedRect(pill, 5.0, 5.0);
        p.setPen(QColor(u"#111827"_qs));
        p.drawText(pill, Qt::AlignCenter, m_label);
    }
}

QString CockpitHelpHighlightOverlay::bannerText() const
{
    return tr("Help Mode — click any highlighted control or section · Press Esc or ? to exit");
}

void CockpitHelpHighlightOverlay::syncToParentGeometry()
{
    if (parentWidget() && geometry() != parentWidget()->rect())
        setGeometry(parentWidget()->rect());
}

void CockpitHelpHighlightOverlay::showAllTargets(const QVector<HighlightTarget> &sections,
                                                 const QVector<HighlightTarget> &controls)
{
    m_sections = sections;
    m_controls = controls;
    m_allMode = true;
    syncToParentGeometry();
    show();
    raise();
    update();
}

void CockpitHelpHighlightOverlay::setHoverTarget(const QRect &rect, const QString &title)
{
    if (m_hoverRect == rect && m_hoverTitle == title)
        return;
    m_hoverRect = rect;
    m_hoverTitle = title;
    update();
}

void CockpitHelpHighlightOverlay::clearHoverTarget()
{
    if (m_hoverRect.isNull() && m_hoverTitle.isEmpty())
        return;
    m_hoverRect = QRect();
    m_hoverTitle.clear();
    update();
}

void CockpitHelpHighlightOverlay::clearAllTargets()
{
    m_sections.clear();
    m_controls.clear();
    m_hoverRect = QRect();
    m_hoverTitle.clear();
    m_allMode = false;
    m_targetRect = QRect();
    m_label.clear();
    hide();
}

void CockpitHelpHighlightOverlay::paintEvent(QPaintEvent *pe)
{
    if (!m_allMode) {
        paintFocusedTarget(pe);
        return;
    }

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 1) Major sections: subtle dashed gold outline + tiny corner badge
    QFont badgeFont = font();
    badgeFont.setPointSizeF(std::max(7.0, badgeFont.pointSizeF() - 1.5));
    badgeFont.setBold(true);
    const QFontMetrics bfm(badgeFont);
    for (const HighlightTarget &s : std::as_const(m_sections)) {
        if (s.rect.isEmpty())
            continue;
        QPen pen(QColor(238, 172, 40, 115), 1.4, Qt::DashLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(s.rect).adjusted(1.5, 1.5, -1.5, -1.5), 6.0, 6.0);
        if (!s.label.isEmpty()) {
            const int bw = bfm.horizontalAdvance(s.label) + 10;
            const int bh = bfm.height() + 2;
            const QRect badge(s.rect.left() + 6, s.rect.top() + 3, bw, bh);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(238, 172, 40, 200));
            p.drawRoundedRect(badge, 4.0, 4.0);
            p.setFont(badgeFont);
            p.setPen(QColor(u"#111827"_qs));
            p.drawText(badge, Qt::AlignCenter, s.label);
        }
    }

    // 2) Interactive controls: soft gold tint + crisp 1.5 px gold border
    for (const HighlightTarget &c : std::as_const(m_controls)) {
        if (c.rect.isEmpty())
            continue;
        p.setPen(QPen(QColor(238, 172, 40, 166), 1.5));
        p.setBrush(QColor(238, 172, 40, 26));
        p.drawRoundedRect(QRectF(c.rect).adjusted(-1.0, -1.0, 1.0, 1.0), 4.0, 4.0);
    }

    // 3) Focused entry (clicked) — keep its ring visible too
    if (m_targetRect.isValid() && !m_targetRect.isEmpty() && m_targetRect != m_hoverRect) {
        const QRectF fr = QRectF(m_targetRect).adjusted(-2.0, -2.0, 2.0, 2.0);
        p.setPen(QPen(QColor(238, 172, 40, 90), 5.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(fr, 8.0, 8.0);
        p.setPen(QPen(QColor(u"#EEAC28"_qs), 2.5));
        p.drawRoundedRect(fr, 8.0, 8.0);
    }

    // 4) Hover spotlight: solid 3 px gold ring + brighter glow + title pill
    if (m_hoverRect.isValid() && !m_hoverRect.isEmpty()) {
        const QRectF hr = QRectF(m_hoverRect).adjusted(-2.0, -2.0, 2.0, 2.0);
        p.setPen(QPen(QColor(238, 172, 40, 56), 8.0));
        p.setBrush(QColor(238, 172, 40, 56));
        p.drawRoundedRect(hr.adjusted(-2.0, -2.0, 2.0, 2.0), 8.0, 8.0);
        p.setPen(QPen(QColor(u"#EEAC28"_qs), 3.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(hr, 7.0, 7.0);
        if (!m_hoverTitle.isEmpty())
            drawPill(p, m_hoverRect, m_hoverTitle, true);
    }

    // 5) Top-center banner pill
    {
        const QString banner = bannerText();
        QFont f = font();
        f.setPointSizeF(std::max(8.0, f.pointSizeF() - 0.5));
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        const int pw = std::min(width() - 12, fm.horizontalAdvance(banner) + 28);
        const int ph = fm.height() + 10;
        const QRect pill((width() - pw) / 2, 8, pw, ph);
        p.setPen(QPen(QColor(u"#EEAC28"_qs), 1.5));
        p.setBrush(QColor(17, 24, 39, 225));
        p.drawRoundedRect(pill, ph / 2.0, ph / 2.0);
        p.setPen(QColor(u"#FFE08A"_qs));
        p.drawText(pill, Qt::AlignCenter, fm.elidedText(banner, Qt::ElideRight, pw - 16));
    }
}

void CockpitHelpHighlightOverlay::drawPill(QPainter &p, const QRect &anchor, const QString &text, bool above) const
{
    QFont f = font();
    f.setPointSize(9);
    f.setBold(true);
    p.setFont(f);
    const QFontMetrics fm(f);
    const int pw = fm.horizontalAdvance(text) + 14;
    const int ph = fm.height() + 6;
    const int lx = std::clamp(anchor.left(), 6, std::max(6, width() - pw - 6));
    int ly = above ? anchor.top() - ph - 5 : anchor.bottom() + 5;
    if (ly < 34)
        ly = anchor.bottom() + 5;
    if (ly + ph > height() - 4)
        ly = std::max(4, anchor.top() - ph - 5);
    const QRect pill(lx, ly, pw, ph);
    p.setPen(QPen(QColor(u"#EEAC28"_qs), 1.0));
    p.setBrush(QColor(17, 24, 39, 235));
    p.drawRoundedRect(pill, 5.0, 5.0);
    p.setPen(QColor(u"#FFE08A"_qs));
    p.drawText(pill, Qt::AlignCenter, text);
}

// ============================================================================
// CockpitHelpCard
// ============================================================================

CockpitHelpCard::CockpitHelpCard(QWidget *parent)
    : QFrame(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setObjectName(u"CockpitHelpCard"_qs);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFixedWidth(410);
    setMaximumHeight(540);
    setMaximumHeight(575);
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(6);

    // Header row
    auto *hdr = new QHBoxLayout();
    hdr->setContentsMargins(0, 0, 0, 0);
    hdr->setSpacing(6);

    m_categoryBadge = new QLabel(this);
    m_categoryBadge->setObjectName(u"CockpitHelpCategoryBadge"_qs);
    m_categoryBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    hdr->addWidget(m_categoryBadge, 0);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName(u"CockpitHelpTitle"_qs);
    m_titleLabel->setWordWrap(true);
    hdr->addWidget(m_titleLabel, 1);

    m_stepLabel = new QLabel(this);
    m_stepLabel->setObjectName(u"CockpitHelpStep"_qs);
    m_stepLabel->setVisible(false);
    hdr->addWidget(m_stepLabel, 0);

    m_browseBtn = new QToolButton(this);
    m_browseBtn->setObjectName(u"CockpitHelpBrowseBtn"_qs);
    m_browseBtn->setProperty("helpPill", true);
    m_browseBtn->setCheckable(true);
    m_browseBtn->setText(tr("Browse All"));
    m_browseBtn->setToolTip(tr("Browse all help topics grouped by category"));
    m_browseBtn->setCursor(Qt::PointingHandCursor);
    connect(m_browseBtn, &QToolButton::toggled, this, &CockpitHelpCard::setBrowseMode);
    hdr->addWidget(m_browseBtn, 0);

    m_closeBtn = new QToolButton(this);
    m_closeBtn->setObjectName(u"CockpitHelpCloseBtn"_qs);
    m_closeBtn->setText(u"×"_qs);
    m_closeBtn->setFixedSize(22, 22);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setObjectName(u"CockpitHelpCloseBtn"_qs);
    connect(m_closeBtn, &QToolButton::clicked, this, &CockpitHelpCard::closeHelpRequested);
    hdr->addWidget(m_closeBtn, 0);
    lay->addLayout(hdr);

    // Body stack: Page 0 = Detail view, Page 1 = Browse All Topics
    m_bodyStack = new QStackedWidget(this);

    auto *detailPage = new QWidget(this);
    auto *detLay = new QVBoxLayout(detailPage);
    detLay->setContentsMargins(0, 0, 0, 0);
    detLay->setSpacing(6);

    m_summaryLabel = new QLabel(detailPage);
    m_summaryLabel->setObjectName(u"CockpitHelpSummary"_qs);
    m_summaryLabel->setWordWrap(true);
    detLay->addWidget(m_summaryLabel);

    m_howToLabel = new QLabel(detailPage);
    m_howToLabel->setObjectName(u"CockpitHelpHowTo"_qs);
    m_howToLabel->setWordWrap(true);
    detLay->addWidget(m_howToLabel);

    m_tipLabel = new QLabel(detailPage);
    m_tipLabel->setObjectName(u"CockpitHelpTip"_qs);
    m_tipLabel->setWordWrap(true);
    detLay->addWidget(m_tipLabel);

    m_relatedHost = new QWidget(detailPage);
    m_relatedHost->setObjectName(u"CockpitHelpRelatedHost"_qs);
    m_relatedLayout = new QHBoxLayout(m_relatedHost);
    m_relatedLayout->setContentsMargins(0, 0, 0, 0);
    m_relatedLayout->setSpacing(4);
    m_relatedHost->setVisible(false);
    detLay->addWidget(m_relatedHost);
    m_bodyStack->addWidget(detailPage);

    auto *browsePage = new QWidget(this);
    auto *brLay = new QVBoxLayout(browsePage);
    brLay->setContentsMargins(0, 0, 0, 0);
    brLay->setSpacing(5);

    auto *catScroll = new QScrollArea(browsePage);
    catScroll->setFrameShape(QFrame::NoFrame);
    catScroll->setWidgetResizable(true);
    catScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    catScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    catScroll->setFixedHeight(32);
    m_catPillsHost = new QWidget(catScroll);
    m_catPillsLayout = new QHBoxLayout(m_catPillsHost);
    m_catPillsLayout->setContentsMargins(0, 0, 0, 0);
    m_catPillsLayout->setSpacing(4);
    catScroll->setWidget(m_catPillsHost);
    brLay->addWidget(catScroll);

    m_browseList = new QListWidget(browsePage);
    m_browseList->setObjectName(u"CockpitHelpBrowseList"_qs);
    m_browseList->setMinimumHeight(190);
    m_browseList->setMaximumHeight(240);
    connect(m_browseList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item) {
            const QString id = item->data(Qt::UserRole).toString();
            setBrowseMode(false);
            emit searchResultPicked(id);
        }
    });
    brLay->addWidget(m_browseList, 1);
    m_bodyStack->addWidget(browsePage);
    lay->addWidget(m_bodyStack);

    // Search box ("Ask about this...")
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"CockpitHelpSearch"_qs);
    m_searchEdit->setPlaceholderText((ShutterPanelEnabled ? tr("Ask about this… (e.g. part out, shutter, fig, rare, color)") : tr("Ask about this… (e.g. part out, scanner, fig, rare, color)")));
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &CockpitHelpCard::searchQueryChanged);
    lay->addWidget(m_searchEdit);

    m_resultsList = new QListWidget(this);
    m_resultsList->setObjectName(u"CockpitHelpResults"_qs);
    m_resultsList->setMaximumHeight(110);
    m_resultsList->setVisible(false);
    connect(m_resultsList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item) {
            setBrowseMode(false);
            emit searchResultPicked(item->data(Qt::UserRole).toString());
        }
    });
    lay->addWidget(m_resultsList);

    // Bottom tour bar
    auto *foot = new QHBoxLayout();
    foot->setContentsMargins(0, 2, 0, 0);
    foot->setSpacing(6);

    m_tourBtn = new QPushButton(tr("60-sec Guided Tour →"), this);
    m_tourBtn->setObjectName(u"CockpitHelpTourBtn"_qs);
    m_tourBtn->setCursor(Qt::PointingHandCursor);
    connect(m_tourBtn, &QPushButton::clicked, this, &CockpitHelpCard::startTourRequested);
    foot->addWidget(m_tourBtn);

    m_tourNextBtn = new QPushButton(tr("Next →"), this);
    m_tourNextBtn->setObjectName(u"CockpitHelpTourNextBtn"_qs);
    m_tourNextBtn->setCursor(Qt::PointingHandCursor);
    m_tourNextBtn->setVisible(false);
    connect(m_tourNextBtn, &QPushButton::clicked, this, &CockpitHelpCard::nextTourStepRequested);
    foot->addWidget(m_tourNextBtn);

    m_tourDoneBtn = new QPushButton(tr("Done"), this);
    m_tourDoneBtn->setObjectName(u"CockpitHelpTourDoneBtn"_qs);
    m_tourDoneBtn->setCursor(Qt::PointingHandCursor);
    m_tourDoneBtn->setVisible(false);
    connect(m_tourDoneBtn, &QPushButton::clicked, this, &CockpitHelpCard::endTourRequested);
    foot->addWidget(m_tourDoneBtn);

    foot->addStretch(1);
    lay->addLayout(foot);

    // Feedback & Community footer
    auto *fbRow = new QHBoxLayout();
    fbRow->setContentsMargins(0, 4, 0, 0);
    fbRow->setSpacing(4);

    auto makeFbBtn = [this](const QString &txt, const QString &objName, const QString &tip) {
        auto *b = new QToolButton(this);
        b->setObjectName(objName);
        b->setProperty("helpPill", true);
        b->setText(txt);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        return b;
    };

    auto *bugBtn = makeFbBtn(tr("Report Bug ↗"), u"CockpitHelpBugBtn"_qs,
                             tr("Open a pre-filled GitHub Bug Report for Sorting Cockpit v2.9"));
    connect(bugBtn, &QToolButton::clicked, this, []() {
        QDesktopServices::openUrl(MainWindow::feedbackBugReportUrl());
    });
    auto *ideaBtn = makeFbBtn(tr("Share Idea ↗"), u"CockpitHelpIdeaBtn"_qs,
                              tr("Share ideas or custom layouts on GitHub Discussions"));
    connect(ideaBtn, &QToolButton::clicked, this, []() {
        QDesktopServices::openUrl(MainWindow::feedbackDiscussionsUrl());
    });
    auto *emailBtn = makeFbBtn(tr("Email Idea ↗"), u"CockpitHelpEmailBtn"_qs,
                               tr("Email Chris directly (no GitHub account needed)"));
    connect(emailBtn, &QToolButton::clicked, this, []() {
        QDesktopServices::openUrl(MainWindow::feedbackEmailUrl());
    });
    auto *copyEmailBtn = makeFbBtn(tr("Copy Email"), u"CockpitHelpCopyEmailBtn"_qs,
                                   tr("Copy %1 to clipboard").arg(MainWindow::feedbackEmailAddress()));
    connect(copyEmailBtn, &QToolButton::clicked, this, [copyEmailBtn]() {
        if (auto *cb = QApplication::clipboard())
            cb->setText(MainWindow::feedbackEmailAddress());
        copyEmailBtn->setText(tr("Copied!"));
        QTimer::singleShot(1400, copyEmailBtn, [copyEmailBtn]() { copyEmailBtn->setText(tr("Copy Email")); });
    });

    fbRow->addWidget(bugBtn);
    fbRow->addWidget(ideaBtn);
    fbRow->addWidget(emailBtn);
    fbRow->addWidget(copyEmailBtn);
    fbRow->addStretch(1);
    lay->addLayout(fbRow);

    applyTheme();
    showWelcome();
}

void CockpitHelpCard::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (!m_applyingTheme && event && event->type() == QEvent::PaletteChange)
        applyTheme();
}

void CockpitHelpCard::applyTheme()
{
    if (m_applyingTheme)
        return;
    m_applyingTheme = true;
    const bool isLight = palette().color(QPalette::Window).lightness() > 128;
    if (isLight) {
        setStyleSheet(
            u"QFrame#CockpitHelpCard { background: #ffffff; color: #1f2328; border: 1.5px solid #033D4F; border-radius: 10px; } "
            u"QLabel#CockpitHelpCategoryBadge { background: #e8f4f8; color: #033D4F; border: 1px solid #b6d8e4; border-radius: 4px; padding: 1px 6px; font-size: 10px; font-weight: 700; } "
            u"QLabel#CockpitHelpTitle { color: #033D4F; font-size: 14px; font-weight: 700; } "
            u"QLabel#CockpitHelpStep { color: #57606a; font-size: 11px; font-weight: 700; } "
            u"QLabel#CockpitHelpSummary { color: #1f2328; font-size: 12px; } "
            u"QLabel#CockpitHelpHowTo { color: #24292f; font-size: 11px; background: #f6f8fa; border: 1px solid #d0d7de; border-radius: 6px; padding: 6px 8px; } "
            u"QLabel#CockpitHelpTip { color: #7c4a03; font-size: 11px; background: #fff8e6; border: 1px solid #eab308; border-radius: 6px; padding: 6px 8px; } "
            u"QLineEdit#CockpitHelpSearch { background: #ffffff; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; padding: 4px 8px; font-size: 12px; } "
            u"QLineEdit#CockpitHelpSearch:focus { border-color: #033D4F; } "
            u"QListWidget { background: #ffffff; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; font-size: 11px; } "
            u"QListWidget::item { padding: 4px 6px; } "
            u"QListWidget::item:selected, QListWidget::item:hover { background: #e8f4f8; color: #033D4F; } "
            u"QPushButton { background: #f6f8fa; color: #1f2328; border: 1px solid #d0d7de; border-radius: 6px; padding: 4px 10px; font-size: 11px; font-weight: 600; } "
            u"QPushButton:hover { border-color: #033D4F; color: #033D4F; } "
            u"QPushButton#CockpitHelpTourBtn, QPushButton#CockpitHelpTourNextBtn { background: #EEAC28; color: #111827; border-color: #d4961a; font-weight: 700; } "
            u"QToolButton#CockpitHelpCloseBtn { background: transparent; color: #57606a; border: none; font-size: 14px; font-weight: 700; } "
            u"QToolButton#CockpitHelpCloseBtn:hover { color: #1f2328; } "
            u"QToolButton[helpPill=\"true\"] { background: #f6f8fa; color: #24292f; border: 1px solid #d0d7de; border-radius: 5px; padding: 2px 6px; font-size: 10px; font-weight: 600; } "
            u"QToolButton[helpPill=\"true\"]:hover { border-color: #033D4F; color: #033D4F; } "
            u"QToolButton[helpPill=\"true\"]:checked { background: #033D4F; color: #ffffff; border-color: #033D4F; }"_qs);
    } else {
        setStyleSheet(
            u"QFrame#CockpitHelpCard { background: #161b22; color: #e6edf3; border: 1.5px solid #EEAC28; border-radius: 10px; } "
            u"QLabel#CockpitHelpCategoryBadge { background: #1f2937; color: #79c0ff; border: 1px solid #30363d; border-radius: 4px; padding: 1px 6px; font-size: 10px; font-weight: 700; } "
            u"QLabel#CockpitHelpTitle { color: #EEAC28; font-size: 14px; font-weight: 700; } "
            u"QLabel#CockpitHelpStep { color: #8b949e; font-size: 11px; font-weight: 700; } "
            u"QLabel#CockpitHelpSummary { color: #e6edf3; font-size: 12px; } "
            u"QLabel#CockpitHelpHowTo { color: #c9d1d9; font-size: 11px; background: #0d1117; border: 1px solid #21262d; border-radius: 6px; padding: 6px 8px; } "
            u"QLabel#CockpitHelpTip { color: #fde68a; font-size: 11px; background: #261e0e; border: 1px solid #594418; border-radius: 6px; padding: 6px 8px; } "
            u"QLineEdit#CockpitHelpSearch { background: #0d1117; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; padding: 4px 8px; font-size: 12px; } "
            u"QLineEdit#CockpitHelpSearch:focus { border-color: #EEAC28; } "
            u"QListWidget { background: #0d1117; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; font-size: 11px; } "
            u"QListWidget::item { padding: 4px 6px; } "
            u"QListWidget::item:selected, QListWidget::item:hover { background: #21262d; color: #EEAC28; } "
            u"QPushButton { background: #21262d; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; padding: 4px 10px; font-size: 11px; font-weight: 600; } "
            u"QPushButton:hover { border-color: #EEAC28; color: #ffffff; } "
            u"QPushButton#CockpitHelpTourBtn, QPushButton#CockpitHelpTourNextBtn { background: #EEAC28; color: #111827; border-color: #EEAC28; font-weight: 700; } "
            u"QToolButton#CockpitHelpCloseBtn { background: transparent; color: #8b949e; border: none; font-size: 14px; font-weight: 700; } "
            u"QToolButton#CockpitHelpCloseBtn:hover { color: #ffffff; } "
            u"QToolButton[helpPill=\"true\"] { background: #21262d; color: #c9d1d9; border: 1px solid #30363d; border-radius: 5px; padding: 2px 6px; font-size: 10px; font-weight: 600; } "
            u"QToolButton[helpPill=\"true\"]:hover { border-color: #EEAC28; color: #ffffff; } "
            u"QToolButton[helpPill=\"true\"]:checked { background: #2b2416; color: #EEAC28; border-color: #EEAC28; }"_qs);
    }
    m_applyingTheme = false;
}

void CockpitHelpCard::setEntries(const QVector<CockpitHelpEntry> &allEntries)
{
    m_allEntries = allEntries;

    // Build category pills
    while (QLayoutItem *li = m_catPillsLayout->takeAt(0)) {
        if (QWidget *w = li->widget())
            w->deleteLater();
        delete li;
    }

    QStringList cats { tr("All") };
    for (const auto &e : m_allEntries) {
        if (!e.category.isEmpty() && !cats.contains(e.category))
            cats.append(e.category);
    }

    for (const QString &cat : cats) {
        auto *b = new QToolButton(m_catPillsHost);
        b->setProperty("helpPill", true);
        b->setCheckable(true);
        b->setText(cat);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        b->setChecked(cat == tr("All"));
        connect(b, &QToolButton::clicked, this, [this, cat]() {
            setBrowseCategory(cat == tr("All") ? QString() : cat);
        });
        m_catPillsLayout->addWidget(b);
    }
    m_catPillsLayout->addStretch(1);
    rebuildBrowseList();
}

void CockpitHelpCard::setBrowseMode(bool on)
{
    if (m_browseBtn) {
        const QSignalBlocker b(m_browseBtn);
        m_browseBtn->setChecked(on);
    }
    if (m_bodyStack)
        m_bodyStack->setCurrentIndex(on ? 1 : 0);
    if (on) {
        m_categoryBadge->setText(tr("All Topics (%1)").arg(m_allEntries.size()));
        m_titleLabel->setText(tr("Browse Sorting Cockpit Help"));
        rebuildBrowseList();
    }
    adjustSize();
}

bool CockpitHelpCard::isBrowseMode() const
{
    return m_bodyStack && m_bodyStack->currentIndex() == 1;
}

void CockpitHelpCard::setBrowseCategory(const QString &category)
{
    m_activeCategory = category;
    for (auto *b : m_catPillsHost->findChildren<QToolButton *>()) {
        const bool match = (category.isEmpty() && b->text() == tr("All")) || (b->text() == category);
        b->setChecked(match);
    }
    rebuildBrowseList();
}

void CockpitHelpCard::rebuildBrowseList()
{
    if (!m_browseList)
        return;
    m_browseList->clear();
    for (const auto &e : m_allEntries) {
        if (!m_activeCategory.isEmpty() && e.category != m_activeCategory)
            continue;
        auto *item = new QListWidgetItem(
            tr("[%1] %2 — %3").arg(e.category, e.title, e.summary.left(68)), m_browseList);
        item->setData(Qt::UserRole, e.id);
    }
}

void CockpitHelpCard::rebuildRelatedChips(const QStringList &relatedIds)
{
    while (QLayoutItem *li = m_relatedLayout->takeAt(0)) {
        if (QWidget *w = li->widget())
            w->deleteLater();
        delete li;
    }
    if (relatedIds.isEmpty()) {
        m_relatedHost->setVisible(false);
        return;
    }
    auto *lbl = new QLabel(tr("Related:"), m_relatedHost);
    lbl->setStyleSheet(u"color: #8b949e; font-size: 10px; font-weight: 700;"_qs);
    m_relatedLayout->addWidget(lbl);

    int added = 0;
    for (const QString &rid : relatedIds) {
        for (const auto &e : m_allEntries) {
            if (e.id == rid) {
                auto *chip = new QToolButton(m_relatedHost);
                chip->setObjectName(u"CockpitHelpRelated_%1"_qs.arg(rid));
                chip->setProperty("helpPill", true);
                chip->setText(e.title);
                chip->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
                chip->setCursor(Qt::PointingHandCursor);
                connect(chip, &QToolButton::clicked, this, [this, rid]() {
                    emit relatedTopicPicked(rid);
                });
                m_relatedLayout->addWidget(chip);
                ++added;
                break;
            }
        }
        if (added >= 3)
            break;
    }
    m_relatedLayout->addStretch(1);
    m_relatedHost->setVisible(added > 0);
}

void CockpitHelpCard::showEntry(const CockpitHelpEntry &entry, int tourStep, int tourTotal)
{
    m_currentEntryId = entry.id;
    setBrowseMode(false);
    m_categoryBadge->setText(entry.category.isEmpty() ? tr("Help") : entry.category);
    m_categoryBadge->setVisible(true);
    m_titleLabel->setText(entry.title);
    m_summaryLabel->setText(entry.summary);

    if (!entry.howToSteps.isEmpty()) {
        QStringList numbered;
        for (int i = 0; i < entry.howToSteps.size(); ++i)
            numbered.append(tr("%1. %2").arg(i + 1).arg(entry.howToSteps.at(i)));
        m_howToLabel->setText(tr("<b>How to use it:</b><br>%1").arg(numbered.join(u"<br>"_qs)));
        m_howToLabel->setVisible(true);
    } else {
        m_howToLabel->setVisible(false);
    }

    if (!entry.proTip.isEmpty()) {
        m_tipLabel->setText(tr("<b>Shortcuts & Pro Tip:</b> %1").arg(entry.proTip));
        m_tipLabel->setVisible(true);
    } else {
        m_tipLabel->setVisible(false);
    }

    rebuildRelatedChips(entry.relatedIds);

    const bool inTour = (tourStep >= 0 && tourTotal > 0);
    m_stepLabel->setVisible(inTour);
    if (inTour)
        m_stepLabel->setText(tr("%1 / %2").arg(tourStep + 1).arg(tourTotal));

    m_tourBtn->setVisible(!inTour);
    m_tourNextBtn->setVisible(inTour && (tourStep + 1 < tourTotal));
    m_tourDoneBtn->setVisible(inTour);
    adjustSize();
}

void CockpitHelpCard::showWelcome()
{
    m_currentEntryId.clear();
    setBrowseMode(false);
    m_categoryBadge->setText(tr("Interactive Guide"));
    m_categoryBadge->setVisible(true);
    m_titleLabel->setText(tr("Click anything to learn what it does"));
    m_summaryLabel->setText(tr("Hover or click any button, dock, slider, or panel in Sorting Cockpit to see step-by-step instructions and shortcuts."));
    m_howToLabel->setText(tr("<b>How to use Help Mode:</b><br>"
                             "1. Click any control on screen to inspect it.<br>"
                             "2. Click <b>Browse All</b> above to read all %1 topics by category.<br>"
                             "3. Type any question below to jump straight to that feature.")
                              .arg(m_allEntries.size()));
    m_howToLabel->setVisible(true);
    m_tipLabel->setText(tr("<b>Shortcuts:</b> Press <b>F1</b> anytime to toggle Help Mode, or <b>Esc</b> to close it."));
    m_tipLabel->setVisible(true);
    m_relatedHost->setVisible(false);
    m_stepLabel->setVisible(false);
    m_tourBtn->setVisible(true);
    m_tourNextBtn->setVisible(false);
    m_tourDoneBtn->setVisible(false);
    adjustSize();
}

QString CockpitHelpCard::currentTitle() const { return m_titleLabel ? m_titleLabel->text() : QString(); }
QString CockpitHelpCard::currentSummary() const { return m_summaryLabel ? m_summaryLabel->text() : QString(); }
QString CockpitHelpCard::currentHowTo() const { return m_howToLabel ? m_howToLabel->text() : QString(); }
QString CockpitHelpCard::currentTip() const { return m_tipLabel ? m_tipLabel->text() : QString(); }

// ============================================================================
// CockpitHelpController
// ============================================================================

CockpitHelpController::CockpitHelpController(QWidget *mainWindow, QObject *parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
{
    populateEntries();
    m_tourEntryIds = {
        u"catalog"_qs,
        u"variants_badge"_qs,
        u"layouts"_qs,
        u"sounds"_qs,
        u"scanner"_qs,
    };

    m_overlay = new CockpitHelpHighlightOverlay(mainWindow);
    m_card = new CockpitHelpCard(mainWindow);
    m_card->setEntries(m_entries);

    connect(m_card, &CockpitHelpCard::closeHelpRequested, this, [this]() { setActive(false); });
    connect(m_card, &CockpitHelpCard::startTourRequested, this, &CockpitHelpController::startGuidedTour);
    connect(m_card, &CockpitHelpCard::nextTourStepRequested, this, &CockpitHelpController::advanceGuidedTour);
    connect(m_card, &CockpitHelpCard::endTourRequested, this, &CockpitHelpController::endGuidedTour);
    connect(m_card, &CockpitHelpCard::relatedTopicPicked, this, [this](const QString &id) { focusEntry(id, -1); });
    connect(m_card, &CockpitHelpCard::searchResultPicked, this, [this](const QString &id) {
        if (m_card && m_card->resultsList())
            m_card->resultsList()->setVisible(false);
        focusEntry(id, -1);
    });
    connect(m_card, &CockpitHelpCard::searchQueryChanged, this, [this](const QString &query) {
        if (!m_card || !m_card->resultsList())
            return;
        auto *list = m_card->resultsList();
        list->clear();
        const QString q = query.trimmed();
        if (q.isEmpty()) {
            list->setVisible(false);
            m_card->adjustSize();
            return;
        }
        const auto matches = searchEntries(q);
        for (const auto &e : matches) {
            auto *item = new QListWidgetItem(tr("[%1] %2").arg(e.category, e.title), list);
            item->setData(Qt::UserRole, e.id);
        }
        list->setVisible(!matches.isEmpty());
        m_card->adjustSize();
        if (!matches.isEmpty())
            focusEntry(matches.constFirst().id, -1);
    });
}

CockpitHelpController::~CockpitHelpController()
{
    if (m_active && qApp)
        qApp->removeEventFilter(this);
}

QStringList CockpitHelpController::categories() const
{
    QStringList out;
    for (const auto &e : m_entries) {
        if (!e.category.isEmpty() && !out.contains(e.category))
            out.append(e.category);
    }
    return out;
}

void CockpitHelpController::populateEntries()
{
    const QString catScan   = tr("Scanning & Camera");
    const QString catCat    = tr("Catalog & Set Part-Out");
    const QString catShelf  = tr("Bottom Shelf");
    const QString catColor  = tr("Colors & Variants");
    const QString catDrawer = tr("Drawers & Inventory");
    const QString catLayout = tr("Layouts & Sounds");

    auto add = [this](const QString &id, const QString &cat, const QString &title,
                      const QString &summary, const QStringList &steps, const QString &tip,
                      const QStringList &related, const QStringList &kw, const QStringList &objs) {
        CockpitHelpEntry entry{ id, cat, title, summary, steps, tip, related, kw, objs };
        if (!ShutterPanelEnabled) {
            const QStringList removed { u"shutter"_qs, u"shutter_camera_switcher"_qs, u"shutter_hotkey"_qs };
            if (removed.contains(id))
                return;
            for (const auto &removedId : removed)
                entry.relatedIds.removeAll(removedId);
        }
        m_entries.append(entry);
    };

    // --- Scanning & Camera ---
    add(u"shutter"_qs, catScan, tr("Shutter (Live Preview Button)"),
        tr("A resizable live camera preview that doubles as a giant 1-click Snap button — works even when the full Scanner dock is closed."),
        { tr("Click anywhere on the live preview to snap and identify a part."),
          tr("Click the top-left camera pill (🎥 ▾) to switch cameras, stop the preview, or open the full Scanner."),
          tr("Click the top-right hotkey pill (default F9) to set any custom keyboard shortcut."),
          tr("Drag any corner or dock edge to resize from a tiny 84×64 button up to a big viewfinder.") },
        tr("When the camera is stopped, one click starts it and snaps automatically."),
        { u"scanner"_qs, u"bottom_shelf_recent_scans"_qs, u"auto_add"_qs },
        { u"shutter"_qs, u"snap"_qs, u"camera"_qs, u"webcam"_qs, u"switch camera"_qs, u"f9"_qs, u"hotkey"_qs, u"preview"_qs },
        { u"CockpitShutterWidget"_qs, u"CockpitDockShutter"_qs, u"CockpitShutterHotkeyBtn"_qs });

    add(u"scanner"_qs, catScan, tr("Scanner Panel (Cam · Phone · Photo)"),
        tr("Identifies physical parts using your USB webcam, phone camera over Wi-Fi, or a still photo."),
        { tr("Pick a source tab: Cam (USB webcam), Phone (Wi-Fi QR), or Photo (a still picture)."),
          tr("Click Start to open your webcam. Move the mouse over a part; the green box follows it. Click a part or paint over it and let go."),
          tr("Resize the box with the mouse wheel. Right-click the picture to undo the last add.") },
        tr("Click Help in the Scanner's top row for every scanner gesture."),
        { u"shutter"_qs, u"phone_qr"_qs, u"auto_add"_qs },
        { u"scanner"_qs, u"webcam"_qs, u"camera"_qs, u"brickognize"_qs, u"snap"_qs, u"box"_qs, u"point and click"_qs, u"paint"_qs, u"photo"_qs },
        { u"CockpitDockScanner"_qs, u"CockpitDockWebcam"_qs, u"CockpitWebcamPanel"_qs, u"CockpitOpenWebcamBtn"_qs, u"CockpitScannerPanel"_qs, u"CockpitWebcamToggleBtn"_qs, u"CockpitWebcamPreview"_qs, u"CockpitWebcamMode"_qs, u"ScannerTopHelp"_qs, u"ScannerTopFitFill"_qs });

    add(u"phone_qr"_qs, catScan, tr("Phone Camera QR"),
        tr("Pairs your iPhone or Android phone over local Wi-Fi as a wireless handheld part scanner and drawer barcode reader."),
        { tr("Click Phone to show the pairing QR code."),
          tr("Scan the QR with your phone's camera app to open the live mobile viewfinder."),
          tr("Tap the shutter on your phone — identified parts land directly in your BrickStore list.") },
        tr("Phone scans work hands-free with audio cues even when your computer monitor is across the room."),
        { u"scanner"_qs, u"sounds"_qs, u"layouts"_qs },
        { u"phone"_qs, u"qr"_qs, u"mobile"_qs, u"iphone"_qs, u"wireless"_qs, u"barcode"_qs },
        { u"CockpitPhoneQrBtn"_qs });

    add(u"auto_add"_qs, catScan, tr("Auto-Add Scans"),
        tr("Controls whether each camera snap immediately adds the #1 Brickognize match to your list or waits for manual confirmation."),
        { tr("Turn Auto-Add ON for high-speed sorting — matches of 90% or higher are added right away. Below 90%, choose the correct part."),
          tr("Turn Auto-Add OFF if you prefer to inspect matches before adding.") },
        tr("Even with Auto-Add ON, you can click the +N Variants badge or Bottom Shelf → Recent Scans to swap or undo in 1 click."),
        { u"shutter"_qs, u"variants_badge"_qs, u"bottom_shelf_recent_scans"_qs },
        { u"auto-add"_qs, u"autoadd"_qs, u"automatic"_qs, u"scan"_qs, u"confirm"_qs },
        { u"CockpitAutoAddBtn"_qs });

    add(u"viewer_3d"_qs, catScan, tr("2D / 3D Part Viewer"),
        tr("Shows a crisp high-resolution 2D photo or interactive 3D LDraw model of the selected part so you can check molds and undersides."),
        { tr("Select any row in your list to inspect its photo or rotatable 3D model."),
          tr("Drag inside the 3D view to spin the piece and verify stud markings or pin holes.") },
        tr("Toggle 2D/3D right inside the viewer panel whenever you're comparing two nearly identical molds."),
        { u"variants_badge"_qs, u"bottom_shelf_variants"_qs },
        { u"3d"_qs, u"viewer"_qs, u"picture"_qs, u"model"_qs, u"ldraw"_qs, u"rotate"_qs },
        { u"CockpitDock3DViewer"_qs, u"CockpitDockViewer3D"_qs, u"CockpitViewer3DPanel"_qs, u"CockpitPictureWidget"_qs });

    // --- Catalog & Set Part-Out ---
    add(u"catalog"_qs, catCat, tr("Visual Catalog Sidebar"),
        tr("Fast visual part browser with photo cards, Quick Color tinting, Category/Nearby jumps, and Set & Minifig Explorer."),
        { tr("Type a part number or keyword in Search — results update instantly."),
          tr("Click + on any card to add 1 piece, or drag a card straight onto your table or a Drawer chip."),
          tr("Dock Catalog at the Bottom to turn it into a wide single-row horizontal photo shelf.") },
        tr("Right-click any row in your parts list and choose 'Show in Catalog' to jump straight to similar pieces."),
        { u"catalog_options"_qs, u"set_explorer"_qs, u"catalog_color_sync"_qs },
        { u"catalog"_qs, u"search"_qs, u"browse"_qs, u"drag"_qs, u"drop"_qs, u"sidebar"_qs, u"photos"_qs },
        { u"CockpitDockCatalog"_qs, u"CockpitCatalogSidebar"_qs, u"CockpitCatalogList"_qs, u"CatalogSearchEdit"_qs });

    add(u"catalog_options"_qs, catCat, tr("Catalog Options (⚙ Popover)"),
        tr("Compact popover holding Item Type pills (Parts/Minifigs/Sets/All), Sort order, Photo Size slider (40–128 px), Photo-Only mode, Grid/List, and On-Scan behavior."),
        { tr("Click ⚙ next to the Catalog search bar to open all view settings."),
          tr("Slide Photo Size up to 128 px for large visual thumbnails or down to 40 px to pack more cards."),
          tr("Switch On Scan to Auto-Jump so every camera snap jumps Catalog to nearby parts.") },
        tr("Toggle Photo-Only mode for pure visual scanning when you recognize shapes faster than names."),
        { u"catalog"_qs, u"catalog_color_sync"_qs },
        { u"options"_qs, u"gear"_qs, u"photo size"_qs, u"slider"_qs, u"grid"_qs, u"list"_qs, u"sort"_qs, u"on scan"_qs },
        { u"CatalogOptionsBtn"_qs, u"CatalogOptionsPopover"_qs, u"CatalogPhotoSizeSlider"_qs });

    add(u"catalog_color_sync"_qs, catCat, tr("Catalog Quick Color & Sync (⇄)"),
        tr("Tints Catalog photos in your chosen color and adds parts in that exact color — optionally synced 2-way with Smart Colors and + Add."),
        { tr("Click any swatch pill (Black, LBG, DBG, White, Red, Blue…) or Color ▾ to preview parts in that color."),
          tr("Keep ⇄ Sync ON so picking a color in Catalog also updates Smart Colors and + Add."),
          tr("Click Any to reset thumbnails back to each part's default color.") },
        tr("Use Quick Color when sorting a color-sorted bin so every added piece lands with the right color automatically."),
        { u"catalog"_qs, u"smart_colors"_qs, u"auto_color"_qs },
        { u"quick color"_qs, u"sync"_qs, u"swatch"_qs, u"tint"_qs, u"color bar"_qs },
        { u"CatalogQuickColorBar"_qs, u"CatalogColorSyncBtn"_qs, u"CatalogActiveColorBtn"_qs });

    add(u"set_explorer"_qs, catCat, tr("Set & Minifig Explorer / Part-Out"),
        tr("Inspect every piece inside any Set or Minifig in its exact color, spot ★ Rare and Extra pieces, pick individual parts, or Part Out the whole set in 1 click."),
        { tr("Select any Set or Minifig in your list (or click one in Catalog) and click 'Inside <ItemId>'."),
          tr("Filter by All, Parts, Minifigs, Rare (1–3 sets), or Extras, and sort by Rarity, Qty ↓, Color, or Part #."),
          tr("Click + to add ×1, Shift+click (or click the ×N badge) to add full set quantity, or use Select → Add Selected."),
          tr("Click Part Out Set with inline Extras / Part Out Figs / Replace Set toggles — no blocking popups!") },
        tr("Also available horizontally in Bottom Shelf → Set/Fig so you can browse a set's pieces right under your parts list."),
        { u"bottom_shelf_setfig"_qs, u"bottom_shelf_fig_rebuilder"_qs, u"catalog"_qs },
        { u"set"_qs, u"minifig"_qs, u"part out"_qs, u"inside"_qs, u"rare"_qs, u"extra"_qs, u"inventory"_qs, u"consists"_qs },
        { u"CatalogSetExplorerBar"_qs, u"CatalogJumpInsideBtn"_qs, u"CatalogSetPartOutBtn"_qs, u"CatalogSetSelectBtn"_qs });

    add(u"see_similar"_qs, catCat, tr("See Similar / Nearby # & Category Jump"),
        tr("Jumps Catalog straight to parts in the same category and with nearby part numbers (e.g. 3020 → 3021, 3022, 3023)."),
        { tr("Click the ⊞ button on any row (or right-click → Show in Catalog)."),
          tr("Toggle between All Related, Nearby #, and Category in the jump banner."),
          tr("Click × on the banner to return to the full Catalog.") },
        tr("Great for finding a similar slope, bracket, or tile when a scan lands one mold off."),
        { u"catalog"_qs, u"variants_badge"_qs },
        { u"similar"_qs, u"nearby"_qs, u"category"_qs, u"jump"_qs, u"show in catalog"_qs },
        { u"CatalogJumpBanner"_qs, u"CatalogJumpNearbyBtn"_qs, u"CatalogJumpCatBtn"_qs });

    // --- Bottom Shelf ---
    add(u"bottom_shelf"_qs, catShelf, tr("Bottom Shelf Suite"),
        tr("A unified horizontal workspace docked under your parts list with 1-click tabs for Set/Fig, Fig Rebuilder, Variants, Recent Scans, Drawers, and Colors."),
        { tr("Open via Panels ▾ → Bottom Shelf or apply Layouts ▾ → Bottom Shelf Studio."),
          tr("Click any pill tab along the top of the shelf to switch tools without juggling extra windows."),
          tr("Scroll horizontally with your mouse wheel or scrollbar.") },
        tr("Bottom Shelf slots cleanly between your left and right sidebars so your side panels keep full height."),
        { u"bottom_shelf_setfig"_qs, u"bottom_shelf_fig_rebuilder"_qs, u"layouts"_qs },
        { u"bottom shelf"_qs, u"shelf"_qs, u"horizontal"_qs, u"tabs"_qs, u"studio"_qs },
        { u"CockpitDockBottomShelf"_qs, u"CockpitBottomShelfWidget"_qs });

    add(u"bottom_shelf_setfig"_qs, catShelf, tr("Bottom Shelf: Set / Fig Tab"),
        tr("Horizontal scrolling photo cards of every piece inside the selected Set or Minifig in exact colors, with ×Qty, Extra, and ★ Rare badges."),
        { tr("Select any Set or Minifig row in your list to load its pieces automatically."),
          tr("Click + to add ×1, click ×N (or Shift+click) for full set quantity, or drag a card onto a drawer."),
          tr("Use Part Out Set with inline Extras / Part Out Figs / Replace Set toggles for instant part-out.") },
        tr("Filter by Rare to immediately spot high-value exclusive prints and minifig accessories."),
        { u"set_explorer"_qs, u"bottom_shelf_fig_rebuilder"_qs },
        { u"set/fig"_qs, u"set"_qs, u"minifig"_qs, u"part out"_qs, u"rare"_qs, u"extra"_qs },
        { u"BottomShelfTab_SetFig"_qs, u"BottomShelfSetCatalog"_qs });

    add(u"bottom_shelf_fig_rebuilder"_qs, catShelf, tr("Bottom Shelf: Fig Rebuilder Tab"),
        tr("Shows every Minifig that uses your selected or scanned part, complete with mini-thumbnails of its sibling pieces (head, torso, legs, gear)."),
        { tr("Select or scan any minifig part (torso, head, legs, hair, helmet, weapon)."),
          tr("Inspect each matching Minifig card and its sibling pieces — your current part is outlined in gold."),
          tr("Click + Add Fig to add the complete minifig, or click Parts to explore its pieces in Set/Fig.") },
        tr("Invaluable when sorting mixed minifig bins — spot which legs and hair belong with a rare torso in seconds!"),
        { u"bottom_shelf_setfig"_qs, u"comes_in"_qs },
        { u"fig rebuilder"_qs, u"minifig"_qs, u"rebuilder"_qs, u"sibling"_qs, u"torso"_qs, u"head"_qs, u"legs"_qs, u"assemble"_qs },
        { u"BottomShelfTab_FigRebuilder"_qs, u"BottomShelfFigRebuilderStrip"_qs });

    add(u"bottom_shelf_variants"_qs, catShelf, tr("Bottom Shelf: Variants Tab"),
        tr("Fans out all mold and print alternates for your selected part as horizontal photo cards — click any card to swap the selected row immediately."),
        { tr("Select any row in your parts list."),
          tr("Click any variant card in the strip to swap the row's part ID without opening a popup.") },
        tr("Great when sorting decorated tiles, printed slopes, or subtle mold revisions (a/b/c)."),
        { u"variants_badge"_qs, u"viewer_3d"_qs },
        { u"variants"_qs, u"alternates"_qs, u"mold"_qs, u"print"_qs, u"swap"_qs },
        { u"BottomShelfTab_Variants"_qs, u"BottomShelfVariantsStrip"_qs });

    add(u"bottom_shelf_recent_scans"_qs, catShelf, tr("Bottom Shelf: Recent Scans Filmstrip"),
        tr("Horizontal filmstrip of your last 15 camera snaps showing match photos, part IDs, confidence %, and 1-click Row / Undo / Del buttons."),
        { (ShutterPanelEnabled ? tr("Scan parts rapidly with Shutter or Phone Camera.") : tr("Scan parts rapidly with Scanner or Phone Camera.")),
          tr("Glance at the filmstrip to audit recent matches without pausing."),
          tr("Click Row to jump to that lot, Undo to revert, or Del to remove a mis-scan.") },
        tr("Pairs with Auto-Add ON so you can scan fast and catch any low-confidence match right away."),
        { u"shutter"_qs, u"auto_add"_qs },
        { u"recent scans"_qs, u"filmstrip"_qs, u"audit"_qs, u"history"_qs, u"undo"_qs, u"confidence"_qs },
        { u"BottomShelfTab_RecentScans"_qs, u"BottomShelfRecentScansStrip"_qs });

    add(u"bottom_shelf_drawers"_qs, catShelf, tr("Bottom Shelf: Drawers Ribbon"),
        tr("Horizontal clickable chips for every drawer in your active file, showing a sample thumbnail and lot count."),
        { tr("Click any drawer chip to make it your Active Drawer."),
          tr("Drag any part card from Catalog or Set Explorer and drop it directly onto a drawer chip.") },
        tr("Saves left-sidebar space when you want Catalog on the left and Drawers along the bottom."),
        { u"drawers"_qs, u"drawer_mode"_qs },
        { u"drawer ribbon"_qs, u"bins"_qs, u"drop"_qs, u"remarks"_qs },
        { u"BottomShelfTab_Drawers"_qs, u"BottomShelfDrawersStrip"_qs });

    add(u"bottom_shelf_colors"_qs, catShelf, tr("Bottom Shelf: Colors Strip"),
        tr("Compact horizontal strip of known colors for the selected part — click any chip to apply that color immediately."),
        { tr("Select any row in your parts list."),
          tr("Click a color chip to recolor the selected lot in 1 click.") },
        tr("For Era Compare (old vs bluish gray) or the full color list, open the full Smart Colors dock."),
        { u"smart_colors"_qs, u"catalog_color_sync"_qs },
        { u"colors strip"_qs, u"swatch"_qs, u"recolor"_qs },
        { u"BottomShelfTab_Colors"_qs, u"BottomShelfColorsStrip"_qs });

    // --- Colors & Variants ---
    add(u"smart_colors"_qs, catColor, tr("Smart Colors Panel"),
        tr("Full color picker with Known vs All filter, a per-part color list, shorthand search (lbg, dbg, rbrn), Look-Alike Era Compare, and Batch Color Lock."),
        { tr("Use Known mode to see only colors this part actually exists in, or toggle All for every BrickLink color."),
          tr("Type shorthand like 'lbg', 'dbg', 'rb', or 'trans-blue' in the color search box and press Enter."),
          tr("When a gray/brown/blue/red part is selected, Look-Alike Era Compare shows old vs new shades side-by-side.") },
        tr("Click ⚙ in Smart Colors to customize Look-Alike Color Sets or toggle Photo Match and Era Compare."),
        { u"catalog_color_sync"_qs, u"auto_color"_qs, u"bottom_shelf_colors"_qs },
        { u"colors"_qs, u"smart colors"_qs, u"wheel"_qs, u"known"_qs, u"era"_qs, u"look-alike"_qs, u"shorthand"_qs, u"lbg"_qs, u"lock"_qs },
        { u"CockpitDockColors"_qs, u"CockpitColorPickerWidget"_qs, u"CockpitColorKnownAllBtn"_qs, u"CockpitEraCompareSection"_qs });

    add(u"variants_badge"_qs, catColor, tr("+N Variants Badge & Variants Panel"),
        tr("Shows how many mold or print alternates exist for a part (+2, +6, etc.) and lets you swap the row in 1 click."),
        { tr("Click any gold +N pill in the Item column to open the floating Variant Popout right next to the row."),
          tr("Or keep the Variants dock (or Bottom Shelf → Variants) open to see alternates live as you move down the list.") },
        tr("Use the mouse wheel over the Variant Popout to step through alternates rapidly."),
        { u"bottom_shelf_variants"_qs, u"see_similar"_qs, u"viewer_3d"_qs },
        { u"variants"_qs, u"badge"_qs, u"alternates"_qs, u"mold"_qs, u"popout"_qs, u"swap"_qs },
        { u"CockpitDockVariants"_qs, u"CockpitVariantsPanel"_qs });

    add(u"comes_in"_qs, catColor, tr("Comes In Panel"),
        tr("Lists every Set and Minifig that contains the selected part (filtered by its color) so you can verify rarity or drag a matching set/fig straight into your list."),
        { tr("Select any part row to see which Sets and Minifigs it appears in."),
          tr("Drag any Set or Minifig from Comes In onto your table to add it, or double-click to inspect.") },
        tr("Use Comes In alongside Set Explorer to identify mystery printed parts and verify rare minifig accessories."),
        { u"bottom_shelf_fig_rebuilder"_qs, u"set_explorer"_qs },
        { u"comes in"_qs, u"appears in"_qs, u"sets"_qs, u"rarity"_qs, u"mystery"_qs },
        { u"CockpitDockComesIn"_qs });

    add(u"auto_color"_qs, catColor, tr("Auto-Apply Color"),
        tr("Automatically applies the camera's #1 photo-matched color (or the part's only known color) when a scanned part is added."),
        { tr("Keep Auto Color ON when scanning under consistent lighting to skip manual color picking."),
          tr("Turn it OFF if you prefer every new scan to use your current Quick Color or default color.") },
        tr("Printed parts that only exist in 1 color automatically get that color even without a camera photo."),
        { u"smart_colors"_qs, u"catalog_color_sync"_qs },
        { u"auto color"_qs, u"photo match"_qs, u"automatic color"_qs },
        { u"CockpitAutoColorBtn"_qs });

    // --- Drawers & Inventory ---
    add(u"quick_add"_qs, catDrawer, tr("+ Add Search Bar (▾ Recent & × Clear)"),
        tr("Fast inline part entry bar with instant search, ▾ Recent items dropdown, × clear button, color picker, quantity, and condition."),
        { tr("Type a part number (e.g. 3001) or keyword and press Enter to add straight to your list."),
          tr("Click ▾ on the right of the search box to toggle your Recent items list WITHOUT clearing the text."),
          tr("Click × to clear the box and start a fresh search immediately.") },
        tr("When the search box is empty and a row is selected, Del deletes the row and Ctrl+Z undoes cleanly."),
        { u"drawer_mode"_qs, u"catalog"_qs, u"condition"_qs },
        { u"quick add"_qs, u"add"_qs, u"search"_qs, u"recent"_qs, u"dropdown"_qs, u"clear"_qs, u"arrow"_qs },
        { u"QuickAddBar"_qs, u"quickAddSearch"_qs, u"QuickAddRecentDropdownBtn"_qs });

    add(u"drawers"_qs, catDrawer, tr("Drawer Rail & Active Drawer"),
        tr("Groups your inventory by storage bin/drawer (stored in each lot's Remarks field) so you can sort cabinet-by-cabinet."),
        { tr("Click any drawer in the Drawer Rail to filter or tag newly added parts with that drawer."),
          tr("Click Next Drawer to step automatically from e.g. a0064e-1a → a0064e-1b."),
          tr("Drag any part card from Catalog or Set Explorer directly onto a drawer to add it to that bin.") },
        tr("Dock Drawers at the Top or Bottom (or use Bottom Shelf → Drawers) to view bins as a horizontal chip strip."),
        { u"drawer_mode"_qs, u"remark_lock"_qs, u"bottom_shelf_drawers"_qs },
        { u"drawers"_qs, u"rail"_qs, u"remarks"_qs, u"bin"_qs, u"cabinet"_qs, u"next drawer"_qs },
        { u"CockpitDockDrawers"_qs, u"CockpitDrawerRail"_qs });

    add(u"drawer_mode"_qs, catDrawer, tr("Drawer Mode Toggle"),
        tr("Turns drawer/bin tagging ON for warehouse sorting or OFF for flat cataloging (sets, orders, wanted lists without drawer codes)."),
        { tr("Leave Drawer Mode ON when sorting into physical bins so every added part gets the Active Drawer code."),
          tr("Turn Drawer Mode OFF to hide the Drawer Rail and leave Remarks blank.") },
        tr("The 'Flat Catalog (No Drawers)' preset in Layouts ▾ configures this automatically in 1 click."),
        { u"drawers"_qs, u"remark_lock"_qs, u"layouts"_qs },
        { u"drawer mode"_qs, u"flat"_qs, u"remarks"_qs, u"toggle"_qs },
        { u"CockpitDrawerModeBtn"_qs });

    add(u"remark_lock"_qs, catDrawer, tr("Remark Lock"),
        tr("Locks the Active Drawer / Remarks value so scanning a barcode or clicking another row won't accidentally change where new parts go."),
        { tr("Set your Active Drawer, then click Lock to freeze it while you sort a whole bin."),
          tr("Click Lock again to unlock when moving to the next drawer.") },
        tr("Pair Remark Lock with Batch Color Lock in Smart Colors when cataloging a single-color bin."),
        { u"drawers"_qs, u"drawer_mode"_qs, u"smart_colors"_qs },
        { u"remark lock"_qs, u"lock"_qs, u"freeze"_qs, u"drawer"_qs },
        { u"CockpitRemarkLockBtn"_qs });

    add(u"condition"_qs, catDrawer, tr("Used / New Sticky Condition"),
        tr("Sets the default condition (Used or New) for every part added via Scanner, Catalog, Set Explorer, or + Add."),
        { tr("Click Used or New in the table action strip before starting a batch."),
          tr("All newly added rows inherit that condition until you switch it.") },
        tr("Auto-Price automatically fetches the matching Used or New Price Guide value."),
        { u"auto_price"_qs, u"quick_add"_qs },
        { u"used"_qs, u"new"_qs, u"condition"_qs, u"sticky"_qs },
        { u"CockpitCondUsedBtn"_qs, u"CockpitCondNewBtn"_qs });

    add(u"auto_price"_qs, catDrawer, tr("Auto-Price (Price Guide)"),
        tr("Automatically fills in BrickLink Price Guide prices for every part you scan or add, using your chosen condition (Used/New)."),
        { tr("Toggle Auto-Price ON in the action strip so new rows price themselves in the background."),
          tr("Manual price edits are always preserved and never overwritten.") },
        tr("Keep Auto-Price ON during sorting so your .bsx file is upload-ready the moment you finish a cabinet."),
        { u"condition"_qs, u"analytics"_qs },
        { u"auto price"_qs, u"price"_qs, u"price guide"_qs, u"pricing"_qs },
        { u"CockpitAutoPriceBtn"_qs });

    add(u"zoom_text"_qs, catDrawer, tr("Row Zoom & Text Size Sliders"),
        tr("Independently scales row thumbnail height (Zoom) and table font size (Text) for comfortable viewing on any monitor or tablet."),
        { tr("Drag the Zoom slider to make part thumbnails larger for easy visual verification."),
          tr("Drag the Text slider to scale Item ID, Quantity, Color, and Price text across every column.") },
        tr("Settings are remembered automatically across sessions."),
        { u"columns"_qs, u"layouts"_qs },
        { u"zoom"_qs, u"text"_qs, u"font"_qs, u"slider"_qs, u"row height"_qs, u"size"_qs },
        { u"CockpitZoomSlider"_qs, u"CockpitTextSlider"_qs });

    add(u"columns"_qs, catDrawer, tr("Column Layouts"),
        tr("Switches which table columns are shown (e.g. Sorting Cockpit slim columns vs full BrickStore inventory columns)."),
        { tr("Click Columns in the action strip to pick a saved column preset."),
          tr("Drag column headers to reorder or resize as needed.") },
        tr("Sorting Cockpit keeps the table narrow and readable so your docks have plenty of room."),
        { u"zoom_text"_qs, u"layouts"_qs },
        { u"columns"_qs, u"table"_qs, u"headers"_qs, u"fields"_qs },
        { u"CockpitColumnsBtn"_qs });

    add(u"analytics"_qs, catDrawer, tr("Live .bsx Analytics Panel"),
        tr("Shows live counts of lots, total pieces, drawers, and sorting progress for your active document."),
        { tr("Open via Panels ▾ → Analytics to track session totals as you sort."),
          tr("Watch drawer counts update in real time with every scan or add.") },
        tr("Hide Analytics when you want maximum screen space for Catalog and Scanner."),
        { u"panels"_qs, u"drawers"_qs },
        { u"analytics"_qs, u"stats"_qs, u"totals"_qs, u"lots"_qs, u"pieces"_qs, u"bsx"_qs },
        { u"CockpitDockAnalytics"_qs });

    // --- Layouts & Sounds ---
    add(u"layouts"_qs, catLayout, tr("1-Click Layouts ▾ & Custom Saved Layouts"),
        tr("Instantly arranges all Cockpit docks for your exact workflow, and lets you save and restore your own named layouts."),
        { tr("Click Layouts ▾ in the top bar and pick a built-in plan: Eyes-Off Phone, PC Cam & Catalog, Part-Out & Color Cleanup, Flat Catalog, Wide Visual Catalog, or Bottom Shelf Studio."),
          tr("Arrange docks however you like, then click Save Layout As… to add a numbered layout, or Save Current Layout Over ▸ to replace an existing one."),
          tr("Rename or delete your own layouts from the Layouts menu. Use Reset to Default to bring back the original built-in layouts.") },
        tr("Docks automatically switch between vertical sidebars and horizontal bottom strips when you drag them to Top/Bottom!"),
        { u"panels"_qs, u"bottom_shelf"_qs, u"classic_mode"_qs },
        { u"layouts"_qs, u"presets"_qs, u"save layout"_qs, u"arrange"_qs, u"workspace"_qs, u"bottom shelf studio"_qs },
        { u"CockpitLayoutsBtn"_qs });

    add(u"panels"_qs, catLayout, tr("Panels ▾ Menu"),
        (ShutterPanelEnabled ? tr("Shows or hides any individual Sorting Cockpit dock (Drawers, Scanner, Shutter, 3D Viewer, Variants, Analytics, Catalog, Comes In, Colors, Bottom Shelf).") : tr("Shows or hides any individual Sorting Cockpit dock (Drawers, Scanner, 3D Viewer, Variants, Analytics, Catalog, Comes In, Colors, Bottom Shelf).")),
        { tr("Click Panels ▾ in the top bar and check or uncheck any dock."),
          tr("Drag any dock's title bar to dock Left, Right, Top, Bottom, tab-stack, or float it on a second monitor.") },
        tr("Every dock position and open/closed state is saved automatically when you exit."),
        { u"layouts"_qs, u"bottom_shelf"_qs, u"shutter"_qs },
        { u"panels"_qs, u"docks"_qs, u"show"_qs, u"hide"_qs, u"windows"_qs },
        { u"CockpitPanelsBtn"_qs });

    add(u"sounds"_qs, catLayout, tr("Sounds ▾ (4 Themes + Custom WAVs)"),
        tr("Plays crisp audio feedback for scans, adds, drawer switches, variant warnings, and errors — great for eyes-off sorting."),
        { tr("Click 🔊 Sound ▾ in the top bar to Mute/Unmute, switch between 4 built-in sound themes, or open Customize Sounds…"),
          tr("In Customize Sounds, pick from 40 bundled CC0 WAVs, adjust master volume, or import your own .wav file per action.") },
        tr("The Variant/Low-Confidence double-tone alerts you immediately when a camera scan needs a quick look."),
        { u"phone_qr"_qs, u"auto_add"_qs },
        { u"sound"_qs, u"audio"_qs, u"mute"_qs, u"wav"_qs, u"theme"_qs, u"beep"_qs, u"volume"_qs },
        { u"CockpitSoundsMenuBtn"_qs });

    add(u"help_mode"_qs, catLayout, tr("? Click-to-Explain Help Mode"),
        tr("Interactive in-app guide: click any button or panel to learn it, search any question, browse all topics by category, or run the 60-sec Guided Tour."),
        { tr("Click ? in the top bar (or press F1) to enter Help Mode."),
          tr("Click any control on screen, or click Browse All inside the card to explore every feature."),
          tr("Press Esc or click ? again to exit Help Mode.") },
        tr("You can type plain-English questions like 'part out', 'switch camera', or 'rare' in the search box."),
        { u"layouts"_qs, u"set_explorer"_qs, u"bottom_shelf"_qs },
        { u"help"_qs, u"guide"_qs, u"tour"_qs, u"f1"_qs, u"learn"_qs, u"manual"_qs },
        { u"CockpitHelpBtn"_qs });

    add(u"inspector_toggle"_qs, catLayout, tr("Inspector Toggle"),
        tr("Quickly shows or hides the right-side Inspector docks (Scanner, 3D Viewer, Variants, Catalog) to expand your parts table."),
        { tr("Click Inspector in the top bar to toggle your right-hand panels on or off.") },
        tr("Use this whenever you need extra horizontal room to review wide columns."),
        { u"panels"_qs, u"layouts"_qs },
        { u"inspector"_qs, u"sidebar"_qs, u"toggle"_qs },
        { u"CockpitInspectorBtn"_qs });

    add(u"classic_mode"_qs, catLayout, tr("← Classic BrickStore Mode"),
        tr("Switches seamlessly back to classic BrickStore menus, toolbars, and dialogs without losing your open document or unsaved work."),
        { tr("Click ← Classic in the top bar anytime you need a classic BrickStore tool."),
          tr("Click Sorting Cockpit in the toolbar to return to your exact saved Cockpit layout.") },
        tr("Your document, undo stack, and Sorting Cockpit layout all stay intact when switching modes."),
        { u"layouts"_qs, u"panels"_qs },
        { u"classic"_qs, u"exit"_qs, u"switch"_qs, u"normal"_qs },
        { u"CockpitExitBtn"_qs, u"CockpitClassicViewBtn"_qs });

    const QString catTable = tr("Parts Table & Columns");

    add(u"brand_title"_qs, catLayout, tr("Sorting Cockpit Header & Live Totals"),
        tr("Shows the Sorting Cockpit v2.9 badge, your active .bsx document title, and live lot/piece/weight totals."),
        {
            tr("Click the document title to rename your .bsx file inline without leaving Sorting Cockpit."),
            tr("Watch the live summary pill (lots · pcs · oz) update automatically as you scan or add parts."),
            tr("Use the buttons across the top bar to toggle + Add, Columns, Phone QR, Auto-Add, Layouts, Panels, and ? Help.")
        },
        tr("Pro Tip: Open the Analytics panel (Panels ▾) for a full breakdown by drawer, category, and split-lot warnings."),
        { u"analytics"_qs, u"layouts"_qs, u"panels"_qs },
        { u"title"_qs, u"summary"_qs, u"total"_qs, u"weight"_qs, u"header"_qs, u"v2.9"_qs },
        { u"CockpitBrandBadge"_qs, u"CockpitDocTitleEdit"_qs, u"CockpitSummaryPill"_qs, u"CockpitHeaderBar"_qs });

    add(u"welcome_strip"_qs, catLayout, tr("First-Run Welcome Strip"),
        tr("A one-time quick-start banner offering a 60-second Guided Tour of the Sorting Cockpit."),
        {
            tr("Click Start Tour to walk through the 5 most-used Sorting Cockpit controls with live highlights."),
            tr("Click × to dismiss the banner permanently (saved in your BrickStore preferences).")
        },
        tr("Pro Tip: You can re-run the 60-sec Guided Tour anytime from the ? Help card."),
        { u"help_mode"_qs, u"layouts"_qs },
        { u"welcome"_qs, u"tour"_qs, u"onboarding"_qs, u"first run"_qs },
        { u"CockpitWelcomeStrip"_qs, u"CockpitWelcomeLabel"_qs, u"CockpitWelcomeTourBtn"_qs, u"CockpitWelcomeDismissBtn"_qs });

    add(u"shutter_camera_switcher"_qs, catScan, tr("Shutter Camera Switcher (🎥 ▾)"),
        tr("Compact top-left pill on the Shutter live preview that lets you switch webcams without opening the full Scanner."),
        {
            tr("Click 🎥 ▾ in the top-left corner of Shutter to list all connected system cameras (active one is checked)."),
            tr("Pick any camera to switch immediately — Shutter and Scanner stay 100% synced."),
            tr("Use Stop Camera to turn off the webcam, or Show Full Scanner to open the full Scanner dock.")
        },
        tr("Pro Tip: Clicking 🎥 ▾ never triggers an accidental photo snap, even when Shutter is shrunk to 84×64."),
        { u"shutter"_qs, u"scanner"_qs, u"shutter_hotkey"_qs },
        { u"camera"_qs, u"webcam"_qs, u"switch"_qs, u"shutter"_qs, u"pill"_qs },
        { u"CockpitShutterCameraBtn"_qs, u"CockpitShutterCameraMenu"_qs });

    add(u"shutter_hotkey"_qs, catScan, tr("Shutter Hotkey Pill (F9) & Status"),
        tr("Shows and customizes the global keyboard shortcut that triggers a Shutter snap from anywhere in BrickStore."),
        {
            tr("Press F9 (default) anytime in Sorting Cockpit to snap a photo without moving your mouse."),
            tr("Click the F9 pill in the top-right corner of Shutter to record any custom shortcut key."),
            tr("Watch the bottom status badge for the latest identified part number and confidence.")
        },
        tr("Pro Tip: Pair F9 (or a USB foot pedal mapped to F9) with Auto-Add: ON for true hands-free sorting."),
        { u"shutter"_qs, u"auto_add"_qs, u"sounds"_qs },
        { u"hotkey"_qs, u"f9"_qs, u"shortcut"_qs, u"foot pedal"_qs, u"status"_qs },
        { u"CockpitShutterHotkeyBtn"_qs, u"CockpitShutterStatusLabel"_qs });

    add(u"scanner_tabs"_qs, catScan, tr("Scanner Controls (Cam · Phone · Photo)"),
        tr("Choose your source, start/stop the webcam, or open a still photo."),
        {
            tr("Pick Cam for USB/built-in webcams, Phone for your iPhone/Android over Wi-Fi, or Photo for a still picture."),
            tr("Use the camera dropdown + Start/Stop to select and toggle your webcam."),
            tr("The green box follows your mouse. Click a part or paint over it to scan. Resize the box with the mouse wheel.")
    },
        tr("Use the Scanner's Cam, Phone, and Photo tabs to switch between scanning sources."),
        { u"scanner"_qs, u"shutter"_qs, u"phone_qr"_qs },
        { u"cam"_qs, u"phone"_qs, u"photo"_qs, u"snap"_qs, u"box"_qs, u"point and click"_qs, u"webcam"_qs },
        { u"CockpitWebcamCombo"_qs, u"CockpitWebcamStartBtn"_qs, u"CockpitWebcamCenter"_qs, u"CockpitWebcamPoint"_qs,
          u"CockpitPhotoUploadBtn"_qs, u"CockpitScannerSourceBar"_qs });

    add(u"phone_qr_firewall"_qs, catScan, tr("Phone QR Popover & Wi-Fi Firewall Helper"),
        tr("Connect your phone camera over local Wi-Fi in seconds — includes first-time HTTPS and Windows Firewall helpers."),
        {
            tr("Scan the QR code with your phone's built-in Camera app (both devices must be on the same Wi-Fi)."),
            tr("First time on your phone: tap Advanced → Proceed / Visit site so Safari or Chrome allows camera access."),
            tr("On Windows, click Allow on Wi-Fi (Firewall) once and approve the UAC prompt if your phone cannot reach the page.")
        },
        tr("Pro Tip: Set your Windows Wi-Fi network profile to Private so the firewall rule applies automatically."),
        { u"phone_qr"_qs, u"scanner"_qs, u"auto_add"_qs },
        { u"firewall"_qs, u"wifi"_qs, u"qr"_qs, u"https"_qs, u"certificate"_qs, u"uac"_qs },
        { u"CockpitPhoneQrPopover"_qs, u"CockpitPhoneQrTipLabel"_qs, u"CockpitPhoneQrWifiNote"_qs,
          u"CockpitPhoneQrFirewallBtn"_qs, u"CockpitPhoneQrUrlEdit"_qs, u"CockpitPhoneQrCopyBtn"_qs });

    add(u"quick_add_fields"_qs, catDrawer, tr("+ Add Bar Fields (Color, Qty, Cond, Drawer, Merge)"),
        tr("Set the exact color, quantity, condition, drawer code, and merge rule before adding a part from the + Add bar."),
        {
            tr("Type a part number or name in Search, or click ▾ to pick from recent parts without clearing your text."),
            tr("Pick Color, Condition (Used/New), Quantity, and Drawer/Remark — or click + New Drawer to start a fresh bin."),
            tr("Check Merge to combine duplicate part+color+drawer lots automatically, then press Enter or click + Add.")
        },
        tr("Pro Tip: Press Tab to hop cleanly across Search → Color → Qty → Add without touching the mouse."),
        { u"quick_add"_qs, u"drawers"_qs, u"condition"_qs },
        { u"color"_qs, u"qty"_qs, u"quantity"_qs, u"drawer"_qs, u"merge"_qs, u"quickadd"_qs },
        { u"quickAddDrawer"_qs, u"quickAddNewDrawer"_qs, u"quickAddColor"_qs, u"quickAddQty"_qs,
          u"quickAddCondition"_qs, u"quickAddMerge"_qs, u"quickAddButton"_qs, u"quickAddScanButton"_qs,
          u"quickAddPhoneButton"_qs, u"quickAddDockToggle"_qs });

    add(u"catalog_search"_qs, catCat, tr("Catalog Search Box & Footer"),
        tr("Instant filter over 100,000+ BrickLink parts, minifigs, and sets right inside the Visual Catalog."),
        {
            tr("Type a part number (3001), keyword (slope 2x2), or set number (75192-1) to filter immediately."),
            tr("Click × inside the search box to clear your filter back to popular items."),
            tr("Use Classic ↗ in the footer if you ever want the full classic Add Item dialog.")
        },
        tr("Pro Tip: Combine Catalog Search with the Quick Color strip right below to preview parts in exact color."),
        { u"catalog"_qs, u"catalog_options"_qs, u"catalog_color_sync"_qs },
        { u"search"_qs, u"filter"_qs, u"clear"_qs, u"classic"_qs, u"footer"_qs },
        { u"CatalogSearchEdit"_qs, u"CatalogSearchClearBtn"_qs, u"CatalogFooterWidget"_qs,
          u"CatalogCountLabel"_qs, u"CatalogClassicLink"_qs });

    add(u"catalog_scan_mode"_qs, catCat, tr("Catalog On-Scan Mode & Pinned Recent Scans"),
        tr("Controls how the Visual Catalog reacts automatically whenever your camera identifies a part."),
        {
            tr("Open ⚙ Options and set On Scan to Nearby # (mold/print siblings), Category, or Off."),
            tr("Your most recent camera scan stays pinned at the top of Catalog with 1-click Nearby # and + Add buttons."),
            tr("Click any recent scan chip to jump back to that scanned part's neighborhood.")
        },
        tr("Pro Tip: Nearby # mode is ideal when sorting mixed prints or stickers that share the same base part number."),
        { u"catalog"_qs, u"see_similar"_qs, u"scanner"_qs },
        { u"on scan"_qs, u"pinned"_qs, u"recent"_qs, u"nearby"_qs, u"jump"_qs },
        { u"CatalogScanModeCombo"_qs, u"CatalogScanLabel"_qs, u"CatalogPinnedScanCard"_qs,
          u"CatalogPinnedNearbyBtn"_qs, u"CatalogPinnedAddBtn"_qs, u"CatalogRecentScansBar"_qs, u"CatalogRecentChip"_qs });

    add(u"set_explorer_filters"_qs, catCat, tr("Set Explorer Filters, Sort & Multi-Select"),
        tr("Filter and multi-select parts inside any Set or Minifig right in the Catalog or Bottom Shelf."),
        {
            tr("Click All, Parts, Minifigs, Rare (1–3 sets), or Extras to narrow the set's inventory instantly."),
            tr("Sort by Rarity, Qty ↓, Color, or Part # to pull high-value rare pieces first."),
            tr("Toggle Select, click the pieces you found, then click Add Selected to add them in exact set color.")
        },
        tr("Pro Tip: Click a card's + button to add ×1, or Shift+click (or click its ×Qty badge) to add the full set quantity."),
        { u"set_explorer"_qs, u"set_explorer_partout"_qs, u"bottom_shelf_setfig"_qs },
        { u"rare"_qs, u"extras"_qs, u"minifigs"_qs, u"select"_qs, u"sort"_qs, u"filter"_qs },
        { u"CatalogSetExplorerBar"_qs, u"CatalogSetTitleLabel"_qs, u"CatalogSetSelectBtn"_qs,
          u"CatalogSetAddSelectedBtn"_qs, u"CatalogSetExitBtn"_qs, u"CatalogSetSortCombo"_qs, u"CatalogSetFilter"_qs });

    add(u"set_explorer_partout"_qs, catCat, tr("Inline Part Out Set & Options"),
        tr("Part out an entire Set or Minifig directly into your active .bsx document without a blocking popup."),
        {
            tr("Check Extras to include spare parts, and Part Out Figs to break included minifigs into individual pieces."),
            tr("Check Replace Set to automatically remove the parent Set row when parting it out."),
            tr("Click Part Out Set to insert every piece in exact BrickLink color with full Undo support.")
        },
        tr("Pro Tip: Made a mistake? Press Ctrl+Z to undo an entire Part Out in a single step."),
        { u"set_explorer"_qs, u"set_explorer_filters"_qs, u"bottom_shelf_setfig"_qs },
        { u"part out"_qs, u"partout"_qs, u"extras"_qs, u"replace"_qs, u"figs"_qs },
        { u"CatalogSetPartOutBtn"_qs, u"CatalogPartOutExtrasChk"_qs, u"CatalogPartOutFigsChk"_qs, u"CatalogPartOutReplaceChk"_qs });

    add(u"smart_colors_modes"_qs, catColor, tr("Smart Colors List, Known vs All & Era Compare"),
        tr("Pick from the part's color list, filter to Known (>0 sets) colors, and compare look-alikes."),
        {
            tr("Click a color in the list, or scroll the mouse wheel over a row's Color cell to step through colors."),
            tr("Keep Known (>0 sets) ON so BrickStore hides impossible colors for the selected part."),
            tr("Use Era Compare cards (e.g. Old vs New Gray, Dark Bluish Gray vs Black) and Custom Look-Alike Sets to nail tricky shades.")
        },
        tr("Pro Tip: Turn on ⇄ Sync in the Catalog sidebar so picking a color here updates Catalog photos too."),
        { u"smart_colors"_qs, u"catalog_color_sync"_qs, u"auto_color"_qs },
        { u"wheel"_qs, u"scroll"_qs, u"list"_qs, u"known"_qs, u"era"_qs, u"look-alike"_qs, u"gray"_qs },
        { u"CockpitColorMode"_qs, u"CockpitColorKnownToggle"_qs, u"CockpitColorEraCompare"_qs,
          u"CockpitColorCustomSets"_qs, u"CockpitColorCameraMatch"_qs, u"CockpitColorPicker"_qs });

    add(u"drawers_controls"_qs, catDrawer, tr("Drawer Rail Controls (+ New Drawer & Drag-Drop)"),
        tr("Create new drawer/bin codes, switch your active sorting drawer, or drop parts directly onto any drawer."),
        {
            tr("Click + New Drawer to start a new bin code (such as A0064 or B12) and make it active."),
            tr("Click any drawer row to filter the parts table to that drawer (when Drawer Mode is ON)."),
            tr("Drag any part from Catalog, Comes In, or the Parts Table onto a drawer row to assign it immediately.")
        },
        tr("Pro Tip: Combine with Remark Lock so every newly scanned part automatically gets your active drawer code."),
        { u"drawers"_qs, u"drawer_mode"_qs, u"remark_lock"_qs },
        { u"new drawer"_qs, u"bin"_qs, u"drag"_qs, u"drop"_qs, u"rail"_qs },
        { u"DrawerRailNewBtn"_qs, u"DrawerRailSearch"_qs, u"DrawerRailRow"_qs, u"DrawerRailActiveCard"_qs });

    add(u"table_action_strip"_qs, catDrawer, tr("Cockpit Action Sub-Bar"),
        tr("Quick strip above the parts table for sticky Used/New condition, Auto-Price, Sounds, and Zoom/Text sliders."),
        {
            tr("Toggle Used/New to set the default condition for every scanned or quick-added part."),
            tr("Toggle Auto-Price to automatically fill BrickLink Price Guide values as parts arrive."),
            tr("Drag Zoom and Text sliders to make thumbnails and fonts larger for eyes-off sorting across the desk.")
        },
        tr("Pro Tip: Click 🔊 Sound ▾ to switch between 4 audio themes, mute, or import your own custom WAV chimes."),
        { u"condition"_qs, u"auto_price"_qs, u"sounds"_qs, u"zoom_text"_qs },
        { u"action strip"_qs, u"sub-bar"_qs, u"toolbar"_qs, u"zoom"_qs, u"text"_qs },
        { u"CockpitTableActionStrip"_qs, u"CockpitZoomSlider"_qs, u"CockpitTextSlider"_qs });

    add(u"parts_table"_qs, catTable, tr("Main Parts Table (Sorting Cockpit)"),
        tr("Your active .bsx inventory table — enhanced with inline editing, +N variant popouts, ⊞ See Similar, and drag-to-drawer."),
        {
            tr("Click any row to inspect it across Smart Colors, Variants, Comes In, and the Bottom Shelf."),
            tr("Click a column header to sort; right-click any row and pick Show in Catalog to jump straight to similar parts."),
            tr("Drag rows onto any Drawer in the Drawer Rail or Bottom Shelf Drawers tab to re-bin them.")
        },
        tr("Pro Tip: Hover or click any column header in ? Help mode to learn that specific column's Sorting Cockpit tricks."),
        { u"col_picture"_qs, u"col_description"_qs, u"col_remarks"_qs },
        { u"table"_qs, u"grid"_qs, u"rows"_qs, u"lots"_qs, u"inventory"_qs, u"right-click"_qs },
        { u"CockpitPartsTable"_qs });

    add(u"col_picture"_qs, catTable, tr("Image Column (+N Variant Popout & Wheel Step)"),
        tr("Displays each lot's photo in its exact BrickLink color — plus a clickable +N badge when mold or print variants exist."),
        {
            tr("Click a picture to select its row. If the part has a 3D model, click the 3D button in the upper-left corner of its picture to rotate and zoom it. Double-click a picture to change the part. Click its +N badge to open the picture-only Variant Popout."),
            tr("Scroll your mouse wheel over the popout to step through alternate molds/prints and click to swap in place."),
            tr("Use the Zoom slider in the sub-bar to scale row photos from compact to extra-large.")
        },
        tr("Pro Tip: Works great for swapping decorated tiles, minifigure heads, and older vs newer mold variations."),
        { u"variants_badge"_qs, u"bottom_shelf_variants"_qs, u"zoom_text"_qs },
        { u"image"_qs, u"picture"_qs, u"photo"_qs, u"thumbnail"_qs, u"+n"_qs, u"variant"_qs, u"column"_qs },
        {});

    add(u"col_description"_qs, catTable, tr("Description & Part # Column (⊞ See Similar)"),
        tr("Shows the BrickLink part number and full description, with a 1-click ⊞ button to browse similar parts in Catalog."),
        {
            tr("Click the ⊞ button on any row to jump the Visual Catalog to nearby part numbers and category siblings."),
            tr("Right-click a row and choose Show in Catalog to inspect related molds or Explore Inside a Set/Minifig."),
            tr("Click the column header to sort alphabetically by description or numerically by part ID.")
        },
        tr("Pro Tip: When you select a Set or Minifig row, Catalog offers an Inside <ItemId> button to explore its parts."),
        { u"see_similar"_qs, u"set_explorer"_qs, u"catalog"_qs },
        { u"description"_qs, u"part"_qs, u"item"_qs, u"similar"_qs, u"column"_qs },
        {});

    add(u"col_color"_qs, catTable, tr("Color Column"),
        tr("Shows each lot's assigned BrickLink color swatch and name."),
        {
            tr("Select one or more rows and click any swatch in Smart Colors or Bottom Shelf → Colors to recolor immediately."),
            tr("Double-click the Color cell to open BrickStore's classic color picker if you prefer typing a color name.")
        },
        tr("Pro Tip: Turn on Auto-Apply Color when scanning a sorted single-color pile so every scan gets that color."),
        { u"smart_colors"_qs, u"bottom_shelf_colors"_qs, u"auto_color"_qs },
        { u"color"_qs, u"swatch"_qs, u"recolor"_qs, u"column"_qs },
        {});

    add(u"col_condition"_qs, catTable, tr("Condition Column (Used / New)"),
        tr("Shows whether each lot is Used (U) or New (N)."),
        {
            tr("Use the sticky Used / New toggle in the action sub-bar to control the default condition for incoming scans."),
            tr("Double-click any row's Condition cell to flip that specific lot between Used and New.")
        },
        tr("Pro Tip: Your sticky Used/New setting stays active across camera scans, Catalog adds, and + Add bar entries."),
        { u"condition"_qs, u"table_action_strip"_qs },
        { u"condition"_qs, u"used"_qs, u"new"_qs, u"column"_qs },
        {});

    add(u"col_quantity"_qs, catTable, tr("Quantity Column (Qty)"),
        tr("Tracks how many pieces of each part+color+drawer lot are in your document."),
        {
            tr("Double-click a Qty cell to type an exact count, or select a row and press + / - to nudge quantity."),
            tr("With Merge enabled, scanning the same part+color in the same drawer increments Qty automatically.")
        },
        tr("Pro Tip: Watch the live piece count in the Top Bar summary pill update on every change."),
        { u"quick_add_fields"_qs, u"brand_title"_qs },
        { u"qty"_qs, u"quantity"_qs, u"count"_qs, u"merge"_qs, u"column"_qs },
        {});

    add(u"col_remarks"_qs, catTable, tr("Remarks / Drawer Column"),
        tr("Stores your physical drawer or bin location (e.g. A0064) — powering Drawer Mode and Drawer Rail filtering."),
        {
            tr("Enable Drawer Mode so clicking a drawer in the Drawer Rail filters this column automatically."),
            tr("Enable Remark Lock so new scans inherit your active drawer code without retyping."),
            tr("Drag any row onto a drawer chip to move its Remarks value in one motion.")
        },
        tr("Pro Tip: Open Analytics (Panels ▾) to spot split lots — identical parts accidentally spread across two drawers."),
        { u"drawers"_qs, u"drawer_mode"_qs, u"remark_lock"_qs },
        { u"remarks"_qs, u"drawer"_qs, u"location"_qs, u"bin"_qs, u"column"_qs },
        {});

    add(u"col_price"_qs, catTable, tr("Price & Total Column (Auto-Price)"),
        tr("Displays each lot's unit price and extended total value from the BrickLink Price Guide."),
        {
            tr("Turn on Auto-Price in the action sub-bar so newly scanned or added lots automatically fetch Price Guide pricing."),
            tr("Click the Price header to sort highest-value parts to the top for quick verification.")
        },
        tr("Pro Tip: Use Set Explorer sorted by Rarity + Price to pull the highest-value pieces from a set first."),
        { u"auto_price"_qs, u"set_explorer_filters"_qs },
        { u"price"_qs, u"total"_qs, u"cost"_qs, u"value"_qs, u"guide"_qs, u"column"_qs },
        {});

    add(u"col_status"_qs, catTable, tr("Status Column (Quick × Remove & Flags)"),
        tr("Shows each lot's BrickStore status (Include, Exclude, Extra) plus a quick × remove action in Sorting Cockpit."),
        {
            tr("Click the status icon to cycle Include / Exclude / Extra, or use the quick remove control on mis-scans."),
            tr("Press Ctrl+Z anytime to undo an accidental removal or status change.")
        },
        tr("Pro Tip: You can also Undo or Delete recent scans directly from Bottom Shelf → Recent Scans."),
        { u"bottom_shelf_recent_scans"_qs, u"parts_table"_qs },
        { u"status"_qs, u"remove"_qs, u"delete"_qs, u"include"_qs, u"exclude"_qs, u"column"_qs },
        {});

    add(u"col_category"_qs, catTable, tr("Category & Item Type Column"),
        tr("Shows the BrickLink category (e.g. Brick, Plate, Slope, Minifigure) and item type."),
        {
            tr("Click the header to group your document by BrickLink category."),
            tr("Use Show in Catalog → Category to browse every sibling part in the same category.")
        },
        tr("Pro Tip: Click the Category chip inside the Inspector panel to jump Catalog to that category in one click."),
        { u"catalog"_qs, u"see_similar"_qs },
        { u"category"_qs, u"type"_qs, u"group"_qs, u"column"_qs },
        {});

    add(u"col_weight"_qs, catTable, tr("Weight Column"),
        tr("Displays BrickLink catalog weight per lot so you can check shipping weight and totals."),
        {
            tr("Watch total document weight in ounces right inside the Top Bar summary pill."),
            tr("Open the Analytics dock to view total weight in both grams and ounces.")
        },
        tr("Pro Tip: Click the Weight header to quickly spot heavy assemblies or missing-weight items."),
        { u"analytics"_qs, u"brand_title"_qs },
        { u"weight"_qs, u"grams"_qs, u"ounces"_qs, u"oz"_qs, u"column"_qs },
        {});

    add(u"view_pane_bar"_qs, catTable, tr("Document & Filter Bar (Above Table)"),
        tr("Switch open .bsx documents, filter rows, or split the table view right above the Parts Table."),
        {
            tr("Use the document dropdown to switch between multiple open .bsx files."),
            tr("Use the view buttons beside it to filter, split-pane, or adjust the active table view.")
        },
        tr("Pro Tip: Your Sorting Cockpit docks automatically follow whichever open .bsx document you switch to."),
        { u"parts_table"_qs, u"brand_title"_qs },
        { u"document"_qs, u"switch"_qs, u"split"_qs, u"pane"_qs, u"filter"_qs },
        { u"ViewPane"_qs });
}

const CockpitHelpEntry *CockpitHelpController::lookupEntryById(const QString &id) const
{
    for (const auto &e : m_entries) {
        if (e.id == id)
            return &e;
    }
    return nullptr;
}

const CockpitHelpEntry *CockpitHelpController::lookupEntryForTableColumn(int logicalColumn) const
{
    switch (logicalColumn) {
    case DocumentModel::Picture:
        return lookupEntryById(u"col_picture"_qs);
    case DocumentModel::PartNo:
    case DocumentModel::Description:
        return lookupEntryById(u"col_description"_qs);
    case DocumentModel::Color:
        return lookupEntryById(u"col_color"_qs);
    case DocumentModel::Condition:
        return lookupEntryById(u"col_condition"_qs);
    case DocumentModel::Quantity:
    case DocumentModel::QuantityDiff:
    case DocumentModel::QuantityOrig:
        return lookupEntryById(u"col_quantity"_qs);
    case DocumentModel::Remarks:
    case DocumentModel::Comments:
        return lookupEntryById(u"col_remarks"_qs);
    case DocumentModel::Price:
    case DocumentModel::PriceDiff:
    case DocumentModel::PriceOrig:
    case DocumentModel::Total:
    case DocumentModel::Cost:
        return lookupEntryById(u"col_price"_qs);
    case DocumentModel::Status:
    case DocumentModel::Index:
        return lookupEntryById(u"col_status"_qs);
    case DocumentModel::Category:
    case DocumentModel::ItemType:
        return lookupEntryById(u"col_category"_qs);
    case DocumentModel::Weight:
    case DocumentModel::TotalWeight:
        return lookupEntryById(u"col_weight"_qs);
    default:
        return lookupEntryById(u"parts_table"_qs);
    }
}

QString CockpitHelpController::resolveHelpId(QWidget *widget, const QPoint &localPos) const
{
    if (!widget)
        return {};

    // 1) QHeaderView (or its viewport) -> exact table column help entry
    QHeaderView *hdr = qobject_cast<QHeaderView *>(widget);
    QPoint hdrPos = localPos;
    if (!hdr && widget->parentWidget()) {
        if (auto *ph = qobject_cast<QHeaderView *>(widget->parentWidget())) {
            hdr = ph;
            hdrPos = widget->mapTo(ph, localPos);
        }
    }
    if (hdr && hdr->orientation() == Qt::Horizontal) {
        const int col = hdr->logicalIndexAt(hdrPos);
        if (const auto *ce = lookupEntryForTableColumn(col >= 0 ? col : 0))
            return ce->id;
        return u"parts_table"_qs;
    }

    // 2) QTabBar -> check clicked tab text for known Cockpit docks/modes
    if (auto *tb = qobject_cast<QTabBar *>(widget)) {
        const int idx = localPos.isNull() ? tb->currentIndex() : tb->tabAt(localPos);
        const QString txt = (idx >= 0 ? tb->tabText(idx) : QString()).toLower();
        if (txt.contains(u"catalog"_qs))      return u"catalog"_qs;
        if (txt.contains(u"bottom shelf"_qs)) return u"bottom_shelf"_qs;
        if (ShutterPanelEnabled && txt.contains(u"shutter"_qs)) return u"shutter"_qs;
        if (txt.contains(u"scanner"_qs))      return u"scanner"_qs;
        if (txt.contains(u"color"_qs))        return u"smart_colors"_qs;
        if (txt.contains(u"drawer"_qs))       return u"drawers"_qs;
        if (txt.contains(u"variant"_qs))      return u"variants_badge"_qs;
        if (txt.contains(u"comes in"_qs))     return u"comes_in"_qs;
        if (txt.contains(u"analytics"_qs))    return u"analytics"_qs;
        if (txt.contains(u"3d"_qs) || txt.contains(u"inspector"_qs)) return u"viewer_3d"_qs;
    }

    // 3) Walk up the widget hierarchy: explicit cockpitHelpId property first, then objectName
    for (QWidget *cur = widget; cur; cur = cur->parentWidget()) {
        const QString propId = cur->property("cockpitHelpId").toString();
        if (!propId.isEmpty() && lookupEntryById(propId))
            return propId;

        const QString on = cur->objectName();
        if (!on.isEmpty()) {
            for (const auto &e : m_entries) {
                for (const QString &target : e.objectNames) {
                    if (on == target || on.startsWith(target + u"_"_qs))
                        return e.id;
                }
            }
        }

        if (qobject_cast<QTableView *>(cur))
            return u"parts_table"_qs;
        if (cur->inherits("ViewPane"))
            return u"view_pane_bar"_qs;
    }
    return {};
}

const CockpitHelpEntry *CockpitHelpController::lookupEntryForWidget(QWidget *widget, const QPoint &localPos) const
{
    const QString id = resolveHelpId(widget, localPos);
    return id.isEmpty() ? nullptr : lookupEntryById(id);
}

QVector<CockpitHelpEntry> CockpitHelpController::searchEntries(const QString &query) const
{
    const QString q = query.trimmed().toLower();
    if (q.isEmpty())
        return m_entries;

    const QStringList tokens = q.split(u' ', Qt::SkipEmptyParts);
    struct Scored { int score; CockpitHelpEntry entry; };
    QVector<Scored> scored;

    for (const auto &e : m_entries) {
        const QString titleL = e.title.toLower();
        const QString catL = e.category.toLower();
        const QString sumL = e.summary.toLower();
        const QString stepsL = e.howToSteps.join(u' ').toLower();
        const QString tipL = e.proTip.toLower();
        const QString kwL = e.keywords.join(u' ').toLower();

        int s = 0;
        bool allMatch = true;
        for (const QString &t : tokens) {
            int ts = 0;
            if (titleL.contains(t)) ts += 10;
            if (kwL.contains(t))    ts += 8;
            if (catL.contains(t))   ts += 5;
            if (sumL.contains(t))   ts += 4;
            if (stepsL.contains(t)) ts += 3;
            if (tipL.contains(t))   ts += 2;
            if (ts == 0) {
                allMatch = false;
                break;
            }
            s += ts;
        }
        if (allMatch && s > 0)
            scored.append({ s, e });
    }

    std::stable_sort(scored.begin(), scored.end(), [](const Scored &a, const Scored &b) {
        return a.score > b.score;
    });

    QVector<CockpitHelpEntry> out;
    out.reserve(scored.size());
    for (const auto &sc : scored)
        out.append(sc.entry);
    return out;
}

QWidget *CockpitHelpController::findWidgetForEntry(const CockpitHelpEntry &entry) const
{
    if (!m_mainWindow)
        return nullptr;
    for (const QString &objName : entry.objectNames) {
        if (auto *w = m_mainWindow->findChild<QWidget *>(objName)) {
            if (w->isVisible())
                return w;
        }
    }
    for (const QString &objName : entry.objectNames) {
        if (auto *w = m_mainWindow->findChild<QWidget *>(objName))
            return w;
    }
    return nullptr;
}

bool CockpitHelpController::isHelpUiWidget(QWidget *w) const
{
    if (!w)
        return false;
    for (QWidget *cur = w; cur; cur = cur->parentWidget()) {
        if (cur == m_card || cur == m_overlay)
            return true;
    }
    return false;
}

bool CockpitHelpController::isInsideMainWindow(QWidget *w) const
{
    if (!w || !m_mainWindow)
        return false;
    return (w == m_mainWindow) || m_mainWindow->isAncestorOf(w);
}

QString CockpitHelpController::scannerInstructionsHtml()
{
    struct Group { QString title; QStringList lines; };
    const QString pasteKey = QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText);
    QString modKey = QKeySequence(Qt::CTRL | Qt::Key_A).toString(QKeySequence::NativeText).chopped(1);
    if (modKey.endsWith(u'+'))
        modKey.chop(1);
    const QVector<Group> groups {
        { QString(), {
            tr("Scroll to size the box; it's also your paintbrush."),
            tr("Shift + scroll to zoom; double-click to reset."),
            tr("Fit shows the whole picture; Fill fills the panel."),
            tr("Right-click to undo."),
            tr("Choose a numbered result by clicking it or pressing 1–N."),
            tr("Scroll over the result popup to change color."),
            tr("Drag a popup's corner, or %1 + scroll, to resize its pictures; T hides or shows text.").arg(modKey),
            tr("Drag a popup by its dotted grip or background to move it; double-click that grip or click Auto to restore automatic placement."),
            tr("Photo tab: Send Photo from the phone, open an image, or paste with %1.").arg(pasteKey),
            tr("Use Scan a Drawer to read a label, or click the drawer chip to set a drawer."),
        } },
    };
    QString html;
    for (const auto &g : groups) {
        html += u"<p style='margin:4px 0 0 0'>"_qs;
        if (!g.title.isEmpty())
            html += u"<b>"_qs + g.title.toHtmlEscaped() + u"</b>"_qs;
        for (int i = 0; i < g.lines.size(); ++i) {
            if (i > 0 || !g.title.isEmpty())
                html += u"<br>"_qs;
            html += u"&bull; "_qs + g.lines.at(i).toHtmlEscaped();
        }
        html += u"</p>"_qs;
    }
    return html;
}

void CockpitHelpController::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    m_tourStep = -1;

    if (m_active) {
        if (qApp)
            qApp->installEventFilter(this);
        if (m_mainWindow)
            m_mainWindow->installEventFilter(this);
        refreshAllTargetsOverlay();
        if (m_card && m_mainWindow) {
            m_card->showWelcome();
            const QPoint g = m_mainWindow->mapToGlobal(
                QPoint(std::max(16, m_mainWindow->width() - m_card->width() - 24), 56));
            m_card->move(g);
            m_card->show();
            m_card->raise();
        }
    } else {
        if (qApp)
            qApp->removeEventFilter(this);
        if (m_mainWindow)
            m_mainWindow->removeEventFilter(this);
        if (m_overlay)
            m_overlay->clearAllTargets();
        if (m_card)
            m_card->hide();
    }
    emit activeChanged(m_active);
}

void CockpitHelpController::focusEntry(const QString &entryId, int tourStep)
{
    const auto *entry = lookupEntryById(entryId);
    if (!entry || !m_card)
        return;

    m_card->showEntry(*entry, tourStep, (tourStep >= 0) ? int(m_tourEntryIds.size()) : 0);

    if (QWidget *target = findWidgetForEntry(*entry); target && target->isVisible() && m_mainWindow && m_overlay) {
        const QPoint topLeft = target->mapTo(m_mainWindow, QPoint(0, 0));
        const QRect rectInMw(topLeft, target->size());
        m_overlay->setTargetRect(rectInMw, entry->title);

        const QPoint targetGlobal = target->mapToGlobal(QPoint(0, 0));
        const QPoint mwGlobal = m_mainWindow->mapToGlobal(QPoint(0, 0));
        int cx = targetGlobal.x() + target->width() + 12;
        if (cx + m_card->width() > mwGlobal.x() + m_mainWindow->width() - 12)
            cx = targetGlobal.x() - m_card->width() - 12;
        if (cx < mwGlobal.x() + 12)
            cx = mwGlobal.x() + std::max(12, (m_mainWindow->width() - m_card->width()) / 2);
        int cy = std::clamp(targetGlobal.y(), mwGlobal.y() + 48,
                            std::max(mwGlobal.y() + 48, mwGlobal.y() + m_mainWindow->height() - m_card->height() - 16));
        m_card->move(cx, cy);
    } else if (m_overlay) {
        m_overlay->clearTarget();
    }
    if (m_overlay && m_overlay->isAllTargetsMode()) {
        m_overlay->syncToParentGeometry();
        m_overlay->show();
        m_overlay->raise();
    }
    m_card->show();
    m_card->raise();
}

void CockpitHelpController::startGuidedTour()
{
    if (!m_active)
        setActive(true);
    m_tourStep = 0;
    if (!m_tourEntryIds.isEmpty())
        focusEntry(m_tourEntryIds.at(0), 0);
}

void CockpitHelpController::advanceGuidedTour()
{
    if (m_tourStep < 0)
        return;
    ++m_tourStep;
    if (m_tourStep >= m_tourEntryIds.size()) {
        endGuidedTour();
        return;
    }
    focusEntry(m_tourEntryIds.at(m_tourStep), m_tourStep);
}

void CockpitHelpController::endGuidedTour()
{
    m_tourStep = -1;
    setActive(false);
}


static QRect cockpitVisibleRectIn(QWidget *w, QWidget *root, const QRect &localRect)
{
    if (!w || !root || !w->isVisible() || localRect.isEmpty())
        return {};
    QRect r(w->mapTo(root, localRect.topLeft()), localRect.size());
    r = r.intersected(root->rect());
    for (QWidget *p = w->parentWidget(); p && p != root; p = p->parentWidget()) {
        if (!p->isVisible())
            return {};
        QRect pr(p->mapTo(root, QPoint(0, 0)), p->size());
        if (auto *sa = qobject_cast<QAbstractScrollArea *>(p->parentWidget())) {
            if (sa->viewport() == p)
                pr = QRect(p->mapTo(root, QPoint(0, 0)), p->size());
        }
        r = r.intersected(pr);
        if (r.isEmpty())
            return {};
    }
    return r;
}

static QString cockpitSectionBadge(QWidget *w)
{
    if (auto *d = qobject_cast<QDockWidget *>(w))
        return d->windowTitle();
    const QString on = w->objectName();
    if (on == u"CockpitTopBar"_qs || on == u"CockpitHeaderBar"_qs)
        return CockpitHelpHighlightOverlay::tr("Top Bar");
    if (on == u"CockpitTableActionStrip"_qs)
        return CockpitHelpHighlightOverlay::tr("Action Bar");
    if (on == u"QuickAddBar"_qs)
        return CockpitHelpHighlightOverlay::tr("+ Add Bar");
    if (on == u"CockpitWelcomeStrip"_qs)
        return CockpitHelpHighlightOverlay::tr("Welcome");
    return {};
}

void CockpitHelpController::refreshAllTargetsOverlay()
{
    if (!m_active || !m_overlay || !m_mainWindow)
        return;

    QVector<CockpitHelpHighlightOverlay::HighlightTarget> sections;
    QVector<CockpitHelpHighlightOverlay::HighlightTarget> controls;
    QSet<QWidget *> seen;

    auto addSection = [&](QWidget *w) {
        if (!w || seen.contains(w) || !w->isVisible())
            return;
        const QRect r = cockpitVisibleRectIn(w, m_mainWindow, w->rect());
        if (r.width() < 12 || r.height() < 12)
            return;
        seen.insert(w);
        sections.append({ r, cockpitSectionBadge(w) });
    };

    for (QDockWidget *d : m_mainWindow->findChildren<QDockWidget *>()) {
        if (d->objectName().startsWith(u"CockpitDock"_qs))
            addSection(d);
    }
    for (const QString &name : { u"CockpitTopBar"_qs, u"CockpitTableActionStrip"_qs,
                                 u"QuickAddBar"_qs, u"CockpitWelcomeStrip"_qs }) {
        for (QWidget *w : m_mainWindow->findChildren<QWidget *>(name))
            addSection(w);
    }
    if (auto *mw = qobject_cast<MainWindow *>(m_mainWindow.data())) {
        if (View *v = mw->activeView()) {
            if (auto *tv = v->tableView(); tv && tv->isVisible()) {
                const QRect r = cockpitVisibleRectIn(tv, m_mainWindow, tv->rect());
                if (!r.isEmpty())
                    sections.append({ r, tr("Parts Table") });
                if (auto *hdr = v->headerView(); hdr && hdr->isVisible() && hdr->orientation() == Qt::Horizontal) {
                    for (int i = 0; i < hdr->count(); ++i) {
                        if (hdr->isSectionHidden(i))
                            continue;
                        const int x = hdr->sectionViewportPosition(i);
                        const int sw = hdr->sectionSize(i);
                        if (sw <= 2)
                            continue;
                        QWidget *vp = hdr->viewport();
                        const QRect sec(x, 0, sw, vp->height());
                        const QRect r2 = cockpitVisibleRectIn(vp, m_mainWindow, sec.intersected(vp->rect()));
                        if (r2.width() < 4 || r2.isEmpty())
                            continue;
                        controls.append({ r2, {} });
                    }
                }
            }
        }
    }

    const auto widgets = m_mainWindow->findChildren<QWidget *>();
    for (QWidget *w : widgets) {
        if (!w->isVisible() || isHelpUiWidget(w))
            continue;
        const bool interactive = qobject_cast<QAbstractButton *>(w) || qobject_cast<QSlider *>(w)
            || qobject_cast<QComboBox *>(w) || qobject_cast<QLineEdit *>(w)
            || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QTabBar *>(w);
        if (!interactive)
            continue;
        // Skip line edits that live inside a combo/spin (the parent control is outlined instead)
        if (qobject_cast<QLineEdit *>(w) && w->parentWidget()
            && (qobject_cast<QComboBox *>(w->parentWidget()) || qobject_cast<QAbstractSpinBox *>(w->parentWidget())
                || qobject_cast<QComboBox *>(w->parentWidget()->parentWidget())))
            continue;
        if (!resolveHelpId(w).isEmpty() || qobject_cast<QDockWidget *>(w->parentWidget())) {
            const QRect r = cockpitVisibleRectIn(w, m_mainWindow, w->rect());
            if (r.width() < 4 || r.height() < 4)
                continue;
            controls.append({ r, {} });
        }
    }

    m_overlay->showAllTargets(sections, controls);
    if (m_card && m_card->isVisible())
        m_card->raise();
}

void CockpitHelpController::scheduleOverlayRefresh()
{
    if (!m_active || m_overlayRefreshPending)
        return;
    m_overlayRefreshPending = true;
    QTimer::singleShot(60, this, [this]() {
        m_overlayRefreshPending = false;
        refreshAllTargetsOverlay();
    });
}

void CockpitHelpController::updateHoverSpotlight(const QPoint &globalPos)
{
    if (!m_active || !m_overlay || !m_mainWindow)
        return;
    QWidget *w = QApplication::widgetAt(globalPos);
    if (!w || !isInsideMainWindow(w) || isHelpUiWidget(w)) {
        m_overlay->clearHoverTarget();
        return;
    }

    QHeaderView *hdr = qobject_cast<QHeaderView *>(w);
    QWidget *hdrVp = nullptr;
    if (!hdr && w->parentWidget() && (hdr = qobject_cast<QHeaderView *>(w->parentWidget())))
        hdrVp = w;
    if (hdr && hdr->orientation() == Qt::Horizontal) {
        QWidget *vp = hdr->viewport();
        const QPoint hp = vp->mapFromGlobal(globalPos);
        const int col = hdr->logicalIndexAt(hp);
        if (col >= 0) {
            const QRect sec(hdr->sectionViewportPosition(col), 0, hdr->sectionSize(col), vp->height());
            const QRect r = cockpitVisibleRectIn(vp, m_mainWindow, sec.intersected(vp->rect()));
            const auto *e = lookupEntryForTableColumn(col);
            if (!r.isEmpty() && e) {
                m_overlay->setHoverTarget(r, e->title);
                return;
            }
        }
        Q_UNUSED(hdrVp);
    }

    // Prefer the nearest interactive control, else the resolved section
    QWidget *target = nullptr;
    for (QWidget *cur = w; cur && cur != m_mainWindow; cur = cur->parentWidget()) {
        if (qobject_cast<QAbstractButton *>(cur) || qobject_cast<QSlider *>(cur)
            || qobject_cast<QComboBox *>(cur) || qobject_cast<QLineEdit *>(cur)
            || qobject_cast<QAbstractSpinBox *>(cur)) {
            target = cur;
            break;
        }
    }
    const auto *entry = lookupEntryForWidget(target ? target : w);
    if (!entry) {
        m_overlay->clearHoverTarget();
        return;
    }
    if (!target) {
        // section-level: use the dock / panel that owns this entry if visible, else the widget itself
        target = findWidgetForEntry(*entry);
        if (!target || !target->isVisible())
            target = w;
    }
    const QRect r = cockpitVisibleRectIn(target, m_mainWindow, target->rect());
    if (r.isEmpty()) {
        m_overlay->clearHoverTarget();
        return;
    }
    m_overlay->setHoverTarget(r, entry->title);
}

bool CockpitHelpController::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_active)
        return false;

    if (event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Escape) {
            setActive(false);
            return true;
        }
    }

    if (watched == m_mainWindow) {
        switch (event->type()) {
        case QEvent::Resize:
        case QEvent::Move:
        case QEvent::LayoutRequest:
        case QEvent::Show:
            if (m_overlay)
                m_overlay->syncToParentGeometry();
            scheduleOverlayRefresh();
            break;
        case QEvent::Hide:
            setActive(false);
            break;
        default:
            break;
        }
        return false;
    }

    switch (event->type()) {
    case QEvent::MouseMove: {
        auto *w = qobject_cast<QWidget *>(watched);
        auto *me = static_cast<QMouseEvent *>(event);
        if (w && me && isInsideMainWindow(w) && !isHelpUiWidget(w))
            updateHoverSpotlight(me->globalPosition().toPoint());
        break;
    }
    case QEvent::Leave:
        if (m_overlay && watched == QApplication::widgetAt(QCursor::pos()))
            m_overlay->clearHoverTarget();
        break;
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::Resize:
    case QEvent::Move:
        if (auto *w = qobject_cast<QWidget *>(watched); w && isInsideMainWindow(w) && !isHelpUiWidget(w))
            scheduleOverlayRefresh();
        break;
    default:
        break;
    }

    if (event->type() == QEvent::MouseButtonPress) {
        auto *w = qobject_cast<QWidget *>(watched);
        if (!w || isHelpUiWidget(w))
            return false;
        if (!isInsideMainWindow(w))
            return false;
        if (w->objectName() == u"CockpitHelpBtn"_qs) {
            setActive(false);
            return true;
        }
        auto *me = static_cast<QMouseEvent *>(event);
        const QPoint localPos = me ? me->position().toPoint() : QPoint();
        if (const auto *entry = lookupEntryForWidget(w, localPos)) {
            m_tourStep = -1;
            focusEntry(entry->id, -1);
            scheduleOverlayRefresh();
            return true;
        }
    }

    return false;
}
