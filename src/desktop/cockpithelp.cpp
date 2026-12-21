// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QApplication>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>

#include "cockpithelp.h"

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

void CockpitHelpHighlightOverlay::highlightTarget(QWidget *target)
{
    if (!target || !parentWidget() || !target->isVisible()) {
        clearHighlight();
        return;
    }
    setGeometry(parentWidget()->rect());
    const QPoint topLeft = parentWidget()->mapFromGlobal(target->mapToGlobal(QPoint(0, 0)));
    m_targetRect = QRect(topLeft, target->size()).adjusted(1, 1, -1, -1);
    show();
    raise();
    update();
}

void CockpitHelpHighlightOverlay::clearHighlight()
{
    m_targetRect = QRect();
    hide();
}

void CockpitHelpHighlightOverlay::paintEvent(QPaintEvent *)
{
    if (!m_targetRect.isValid())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(QColor(238, 172, 40, 26));
    p.setPen(QPen(QColor(u"#EEAC28"_qs), 2.5));
    p.drawRoundedRect(QRectF(m_targetRect), 7.0, 7.0);
}

// ============================================================================
// CockpitHelpCard
// ============================================================================

CockpitHelpCard::CockpitHelpCard(QWidget *parent)
    : QFrame(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setObjectName(u"CockpitHelpCard"_qs);
    setFrameShape(QFrame::StyledPanel);
    setFixedWidth(340);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(7);

    auto *hdr = new QHBoxLayout();
    hdr->setContentsMargins(0, 0, 0, 0);
    hdr->setSpacing(6);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName(u"CockpitHelpTitle"_qs);
    m_titleLabel->setWordWrap(true);
    hdr->addWidget(m_titleLabel, 1);

    m_stepLabel = new QLabel(this);
    m_stepLabel->setObjectName(u"CockpitHelpStep"_qs);
    m_stepLabel->setVisible(false);
    hdr->addWidget(m_stepLabel, 0);

    m_closeBtn = new QToolButton(this);
    m_closeBtn->setObjectName(u"CockpitHelpCloseBtn"_qs);
    m_closeBtn->setText(u"×"_qs);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_closeBtn->setToolTip(tr("Exit Help Mode (Esc)"));
    connect(m_closeBtn, &QToolButton::clicked, this, &CockpitHelpCard::closeHelpRequested);
    hdr->addWidget(m_closeBtn, 0);
    lay->addLayout(hdr);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName(u"CockpitHelpSummary"_qs);
    m_summaryLabel->setWordWrap(true);
    lay->addWidget(m_summaryLabel);

    m_tipLabel = new QLabel(this);
    m_tipLabel->setObjectName(u"CockpitHelpTip"_qs);
    m_tipLabel->setWordWrap(true);
    lay->addWidget(m_tipLabel);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(u"CockpitHelpSearchEdit"_qs);
    m_searchEdit->setPlaceholderText(tr("Ask about this… (e.g. color, drawer, variant, sound, layout)"));
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &CockpitHelpCard::searchQueryChanged);
    lay->addWidget(m_searchEdit);

    m_resultsList = new QListWidget(this);
    m_resultsList->setObjectName(u"CockpitHelpSearchResults"_qs);
    m_resultsList->setMaximumHeight(120);
    m_resultsList->setVisible(false);
    connect(m_resultsList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item)
            return;
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty())
            emit entrySelected(id);
    });
    lay->addWidget(m_resultsList);

    auto *foot = new QHBoxLayout();
    foot->setContentsMargins(0, 2, 0, 0);
    foot->setSpacing(6);

    m_tourBtn = new QPushButton(tr("60-sec Guided Tour →"), this);
    m_tourBtn->setObjectName(u"CockpitHelpTourBtn"_qs);
    m_tourBtn->setCursor(Qt::PointingHandCursor);
    m_tourBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(m_tourBtn, &QPushButton::clicked, this, &CockpitHelpCard::startTourRequested);
    foot->addWidget(m_tourBtn, 0);

    m_tourNextBtn = new QPushButton(tr("Next →"), this);
    m_tourNextBtn->setObjectName(u"CockpitHelpTourNextBtn"_qs);
    m_tourNextBtn->setCursor(Qt::PointingHandCursor);
    m_tourNextBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_tourNextBtn->setVisible(false);
    connect(m_tourNextBtn, &QPushButton::clicked, this, &CockpitHelpCard::nextTourStepRequested);
    foot->addWidget(m_tourNextBtn, 0);

    m_tourDoneBtn = new QPushButton(tr("Done"), this);
    m_tourDoneBtn->setObjectName(u"CockpitHelpTourDoneBtn"_qs);
    m_tourDoneBtn->setCursor(Qt::PointingHandCursor);
    m_tourDoneBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_tourDoneBtn->setVisible(false);
    connect(m_tourDoneBtn, &QPushButton::clicked, this, &CockpitHelpCard::endTourRequested);
    foot->addWidget(m_tourDoneBtn, 0);

    foot->addStretch(1);
    lay->addLayout(foot);

    applyTheme();
}

void CockpitHelpCard::applyTheme()
{
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const QString bg     = dark ? u"#161b22"_qs : u"#ffffff"_qs;
    const QString tipBg  = dark ? u"#1f2630"_qs : u"#f1f5f9"_qs;
    const QString border = u"#EEAC28"_qs;
    const QString mutedB = dark ? u"#30363d"_qs : u"#cbd5e1"_qs;
    const QString text   = dark ? u"#e6edf3"_qs : u"#0f172a"_qs;
    const QString muted  = dark ? u"#9ba6b2"_qs : u"#475569"_qs;
    const QString teal   = u"#1a7f8a"_qs;

    setStyleSheet(QStringLiteral(R"(
        QFrame#CockpitHelpCard { background: %1; color: %5; border: 2px solid %3; border-radius: 10px; }
        QLabel#CockpitHelpTitle { color: %5; font-size: 13px; font-weight: 800; }
        QLabel#CockpitHelpStep { color: %3; font-size: 11px; font-weight: 700; }
        QLabel#CockpitHelpSummary { color: %5; font-size: 12px; }
        QLabel#CockpitHelpTip { background: %2; color: %6; border-left: 3px solid %3; border-radius: 4px; padding: 6px 8px; font-size: 11px; }
        QLineEdit#CockpitHelpSearchEdit { background: %2; color: %5; border: 1px solid %4; border-radius: 6px; padding: 5px 8px; font-size: 11px; }
        QLineEdit#CockpitHelpSearchEdit:focus { border-color: %3; }
        QListWidget#CockpitHelpSearchResults { background: %2; color: %5; border: 1px solid %4; border-radius: 6px; font-size: 11px; }
        QListWidget#CockpitHelpSearchResults::item { padding: 4px 6px; }
        QListWidget#CockpitHelpSearchResults::item:hover, QListWidget#CockpitHelpSearchResults::item:selected { background: %7; color: #ffffff; }
        QPushButton#CockpitHelpTourBtn, QPushButton#CockpitHelpTourNextBtn { background: %7; color: #ffffff; border: none; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: 700; }
        QPushButton#CockpitHelpTourDoneBtn, QToolButton#CockpitHelpCloseBtn { background: %2; color: %5; border: 1px solid %4; border-radius: 6px; padding: 4px 8px; font-size: 11px; font-weight: 600; }
    )").arg(bg, tipBg, border, mutedB, text, muted, teal));
}

void CockpitHelpCard::showEntry(const CockpitHelpEntry &entry, const QPoint &globalAnchor,
                                int tourStep, int tourTotal)
{
    applyTheme();
    m_titleLabel->setText(entry.title);
    m_summaryLabel->setText(entry.summary);
    m_tipLabel->setText(tr("Pro Tip: %1").arg(entry.proTip));
    m_tipLabel->setVisible(!entry.proTip.isEmpty());

    const bool inTour = (tourStep >= 0 && tourTotal > 0);
    m_stepLabel->setVisible(inTour);
    if (inTour)
        m_stepLabel->setText(tr("Step %1 of %2").arg(tourStep + 1).arg(tourTotal));
    m_tourBtn->setVisible(!inTour);
    m_tourNextBtn->setVisible(inTour && (tourStep + 1 < tourTotal));
    m_tourDoneBtn->setVisible(inTour);

    adjustSize();
    QPoint pos = globalAnchor + QPoint(12, 12);
    if (QScreen *scr = QApplication::screenAt(globalAnchor)) {
        const QRect avail = scr->availableGeometry();
        if (pos.x() + width() > avail.right() - 8)
            pos.setX(std::max(avail.left() + 8, globalAnchor.x() - width() - 12));
        if (pos.y() + height() > avail.bottom() - 8)
            pos.setY(std::max(avail.top() + 8, avail.bottom() - height() - 8));
    }
    move(pos);
    show();
    raise();
}

void CockpitHelpCard::setSearchResults(const QVector<CockpitHelpEntry> &results)
{
    m_resultsList->clear();
    for (const auto &e : results) {
        auto *it = new QListWidgetItem(e.title + u" — "_qs + e.summary.left(54));
        it->setData(Qt::UserRole, e.id);
        m_resultsList->addItem(it);
    }
    m_resultsList->setVisible(!results.isEmpty());
    adjustSize();
}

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
}

CockpitHelpController::~CockpitHelpController()
{
    setActive(false);
}

void CockpitHelpController::populateEntries()
{
    m_entries = {
        {
            u"catalog"_qs,
            tr("Visual Catalog"),
            tr("Browse parts, minifigs, and sets as fast photo cards. Click + or double-click to add directly to your active drawer."),
            tr("Drag any part onto a drawer in Drawers, or right-click any row in your list → Show in Catalog."),
            { u"catalog"_qs, u"search"_qs, u"drag"_qs, u"part"_qs, u"photo"_qs, u"browse"_qs, u"shelf"_qs },
            { u"CatalogSidebarWidget"_qs, u"CockpitDockCatalog"_qs, u"CockpitCatalogList"_qs, u"CockpitCatalogSearch"_qs }
        },
        {
            u"catalog_options"_qs,
            tr("Catalog View & Scan Options (⚙)"),
            tr("Switch item types (Parts, Minifigs, Sets, All), change sort order, resize thumbnails from 40–128 px, toggle Photo-only or List view, and pick how Catalog reacts to camera scans."),
            tr("Use Photo-only + large thumbnails when browsing shapes visually, and dock Catalog at the Bottom for a wide horizontal shelf."),
            { u"options"_qs, u"gear"_qs, u"sort"_qs, u"size"_qs, u"grid"_qs, u"list"_qs, u"scan"_qs, u"photo"_qs },
            { u"CatalogOptionsBtn"_qs, u"CatalogOptionsPopover"_qs, u"CatalogSortCombo"_qs, u"CatalogPhotoSizeSlider"_qs, u"CatalogScanModeCombo"_qs }
        },
        {
            u"quick_color"_qs,
            tr("Catalog Quick Color"),
            tr("Preview Catalog photos in a specific BrickLink color and automatically use that color when dragging or clicking + to add parts."),
            tr("Click 'Any' to return to each part's default color, or click the color chip to search all BrickLink colors."),
            { u"color"_qs, u"swatch"_qs, u"quick"_qs, u"any"_qs, u"catalog"_qs },
            { u"CatalogQuickColorBar"_qs, u"CatalogActiveColorBtn"_qs, u"CatalogColorAnyBtn"_qs }
        },
        {
            u"color_sync"_qs,
            tr("Color Sync (⇄)"),
            tr("Keeps Catalog's Quick Color, Smart Colors sidebar, and Quick-Add synchronized automatically so picking a color once updates everywhere."),
            tr("Turn ⇄ off when you want to browse Catalog in one color while editing a different color in your parts table."),
            { u"sync"_qs, u"color"_qs, u"link"_qs },
            { u"CatalogColorSyncBtn"_qs }
        },
        {
            u"layouts"_qs,
            tr("1-Click Workspace Layouts"),
            tr("Instantly rearrange docks for your workflow—Desk Webcam & Catalog, Part-Out & Color Cleanup, Eyes-Off Phone Sorting, Flat Catalog, or Wide Bottom Shelf."),
            tr("Arrange docks any way you like—including directly below the parts list—then choose Save Current Layout… to keep it."),
            { u"layout"_qs, u"preset"_qs, u"workspace"_qs, u"dock"_qs, u"bottom"_qs, u"save"_qs },
            { u"CockpitLayoutsBtn"_qs, u"CockpitLayoutsMenu"_qs }
        },
        {
            u"panels"_qs,
            tr("Panels Menu"),
            tr("Show or hide any dockable panel (Catalog, Colors, Drawers, Scanner, Shutter, Variants, 3D Viewer, Comes In, Analytics) and toggle Drawer Mode or Remark Lock."),
            tr("Drag any panel's title bar to the Top or Bottom of the parts list to switch it into a compact horizontal strip."),
            { u"panel"_qs, u"dock"_qs, u"show"_qs, u"hide"_qs, u"drawer mode"_qs, u"remark"_qs },
            { u"CockpitPanelsBtn"_qs, u"CockpitPanelsMenu"_qs }
        },
        {
            u"sounds"_qs,
            tr("Sorting Sounds & Themes"),
            tr("Play subtle audio feedback for new parts, duplicates, drawer changes, and errors—ideal for eyes-off sorting."),
            tr("Switch between 4 built-in sound themes, mute with one click, or open Customize Sounds… to assign your own WAV files."),
            { u"sound"_qs, u"audio"_qs, u"mute"_qs, u"theme"_qs, u"wav"_qs, u"volume"_qs },
            { u"CockpitSoundsMenuBtn"_qs, u"CockpitSoundsMenu"_qs }
        },
        {
            u"phone_qr"_qs,
            tr("Phone Camera QR"),
            tr("Pair your phone browser over local Wi-Fi to snap parts and send matches straight into BrickStore."),
            tr("Works great with Eyes-Off Phone Sorting layout and Auto-Add ON."),
            { u"phone"_qs, u"qr"_qs, u"mobile"_qs, u"camera"_qs, u"wifi"_qs },
            { u"CockpitPhoneQrBtn"_qs }
        },
        {
            u"auto_add"_qs,
            tr("Auto-Add on Scan"),
            tr("When ON, the #1 Brickognize camera match is added automatically to your active drawer without extra clicks."),
            tr("Turn Auto-Add OFF when sorting tricky look-alike parts so you can inspect candidates first."),
            { u"auto"_qs, u"add"_qs, u"scan"_qs, u"automatic"_qs },
            { u"CockpitTopAutoAddBtn"_qs, u"CockpitAutoAddBtn"_qs }
        },
        {
            u"columns"_qs,
            tr("Columns Layout"),
            tr("Load saved table column layouts to show or hide fields like Price, Weight, Remarks, or Comments."),
            tr("Keep your sorting layout minimal so part photos and remarks stay easy to read."),
            { u"column"_qs, u"table"_qs, u"fields"_qs },
            { u"CockpitColumnsBtn"_qs }
        },
        {
            u"inspector"_qs,
            tr("Inspector & Variants"),
            tr("Compare your scanned photo against the active part, adjust quantity or condition, and swap to mold variants or Brickognize alternates."),
            tr("Click the category chip below the part name to jump straight to that category and nearby part numbers in Catalog."),
            { u"inspector"_qs, u"variant"_qs, u"candidate"_qs, u"alternate"_qs, u"photo"_qs, u"3d"_qs },
            { u"CockpitInspectorBtn"_qs, u"CockpitDockVariants"_qs, u"CockpitDock3DViewer"_qs, u"CockpitVariantCategoryChip"_qs }
        },
        {
            u"drawers"_qs,
            tr("Drawers Rail"),
            tr("Track which physical drawer or bin you are filling. Clicking a drawer filters your list; dragging a part onto a drawer assigns it right away."),
            tr("Sorting flat without drawers? Toggle Drawer Mode OFF in Panels ▾ or pick the Flat Catalog layout."),
            { u"drawer"_qs, u"bin"_qs, u"remark"_qs, u"filter"_qs, u"drag"_qs },
            { u"CockpitDockDrawers"_qs, u"CockpitDrawerRail"_qs, u"CockpitStripDrawerPill"_qs }
        },
        {
            u"colors"_qs,
            tr("Smart Colors Sidebar"),
            tr("Pick part colors using Known-color filtering, camera photo matches, Look-Alike Era Compare, recent chips, and shorthand typing (like lbg, dbg, rb)."),
            tr("Dock Colors at the Bottom below the parts table for a sleek single-row horizontal color strip."),
            { u"color"_qs, u"smart"_qs, u"wheel"_qs, u"shorthand"_qs, u"era"_qs, u"lock"_qs },
            { u"CockpitDockColors"_qs, u"CockpitColorPickerWidget"_qs, u"CockpitColorHorizStrip"_qs }
        },
        {
            u"scanner"_qs,
            tr("Webcam & Phone Scanner"),
            tr("Capture parts with a USB webcam, paired phone, multi-part mat, or disk photo and identify them via Brickognize."),
            tr("Need more screen space? Open the mini Shutter panel and close the big Scanner dock—your camera stays live!"),
            { u"scanner"_qs, u"webcam"_qs, u"camera"_qs, u"snap"_qs, u"multi"_qs, u"mat"_qs },
            { u"CockpitDockScanner"_qs, u"CockpitScannerPanel"_qs }
        },
        {
            u"shutter"_qs,
            tr("Resizable Live Camera Shutter"),
            tr("A compact, resizable live camera preview button that works docked or floating—even when the full Scanner dock is closed. Click the preview to snap a part."),
            tr("Click the hotkey pill in the top-right corner (default F9) to set any custom keyboard shortcut for instant hands-free snapping."),
            { u"shutter"_qs, u"hotkey"_qs, u"shortcut"_qs, u"f9"_qs, u"camera"_qs, u"snap"_qs, u"floating"_qs, u"button"_qs },
            { u"CockpitDockShutter"_qs, u"CockpitShutterWidget"_qs, u"CockpitShutterHotkeyBtn"_qs }
        },
        {
            u"comes_in"_qs,
            tr("Comes In (Appears In Sets)"),
            tr("See which sets include the selected part and color, and drag parts directly from set inventories into your list."),
            tr("Great for verifying rare colors or identifying an unfamiliar part by the sets it came in."),
            { u"comes in"_qs, u"sets"_qs, u"appears"_qs, u"inventory"_qs },
            { u"CockpitDockComesIn"_qs, u"CockpitComesInWidget"_qs }
        },
        {
            u"variants_badge"_qs,
            tr("Parts Table & +N Variants Badge"),
            tr("Your live sorting list. Rows with mold variants show a clickable +N badge on the picture cell—click it to open Variants and swap cleanly."),
            tr("Hover any Description cell to reveal the ⊞ See similar button, which jumps Catalog to that part's category and nearby part numbers."),
            { u"table"_qs, u"variant"_qs, u"badge"_qs, u"row"_qs, u"list"_qs, u"similar"_qs },
            { u"TableView"_qs, u"View"_qs }
        },
        {
            u"see_similar"_qs,
            tr("See Similar (⊞) Button"),
            tr("Hovering a row's Description cell reveals a compact ⊞ button that jumps Catalog straight to that part's category and nearby part numbers."),
            tr("You can also right-click any row and choose 'Show in Catalog (Category & Nearby)'."),
            { u"similar"_qs, u"nearby"_qs, u"category"_qs, u"jump"_qs },
            { u"CatalogJumpBanner"_qs }
        },
        {
            u"zoom_text"_qs,
            tr("Zoom & Text Size Sliders"),
            tr("Scale table row height and part thumbnails (75%–220%) independently from table font size (8pt–16pt)."),
            tr("Crank Zoom up when visually matching small prints and turn Text down to fit more columns."),
            { u"zoom"_qs, u"text"_qs, u"font"_qs, u"size"_qs, u"slider"_qs },
            { u"CockpitZoomSlider"_qs, u"CockpitTextSizeSlider"_qs }
        },
        {
            u"classic"_qs,
            tr("Return to Classic BrickStore"),
            tr("Switches back to the traditional BrickStore toolbar and dock layout at any time (Ctrl+Shift+K)."),
            tr("Your Sorting Cockpit layout and settings are saved automatically when you switch back and forth."),
            { u"classic"_qs, u"exit"_qs, u"mode"_qs, u"switch"_qs },
            { u"CockpitClassicBtn"_qs }
        },
    };
}

void CockpitHelpController::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    m_tourStep = -1;

    if (m_active) {
        if (m_mainWindow) {
            if (!m_overlay)
                m_overlay = new CockpitHelpHighlightOverlay(m_mainWindow);
            if (!m_card) {
                m_card = new CockpitHelpCard(m_mainWindow);
                connect(m_card, &CockpitHelpCard::searchQueryChanged, this, [this](const QString &q) {
                    if (m_card)
                        m_card->setSearchResults(q.trimmed().isEmpty() ? QVector<CockpitHelpEntry>{} : searchEntries(q));
                });
                connect(m_card, &CockpitHelpCard::entrySelected, this, [this](const QString &id) {
                    m_tourStep = -1;
                    focusEntry(id, -1);
                });
                connect(m_card, &CockpitHelpCard::startTourRequested, this, &CockpitHelpController::startGuidedTour);
                connect(m_card, &CockpitHelpCard::nextTourStepRequested, this, &CockpitHelpController::advanceGuidedTour);
                connect(m_card, &CockpitHelpCard::endTourRequested, this, &CockpitHelpController::endGuidedTour);
                connect(m_card, &CockpitHelpCard::closeHelpRequested, this, [this]() { setActive(false); });
            }
            m_mainWindow->setCursor(Qt::WhatsThisCursor);
        }
        qApp->installEventFilter(this);
    } else {
        qApp->removeEventFilter(this);
        if (m_mainWindow)
            m_mainWindow->unsetCursor();
        if (m_overlay)
            m_overlay->clearHighlight();
        if (m_card)
            m_card->hide();
    }
    emit activeChanged(m_active);
}

const CockpitHelpEntry *CockpitHelpController::lookupEntryById(const QString &id) const
{
    for (const auto &e : m_entries) {
        if (e.id == id)
            return &e;
    }
    return nullptr;
}

const CockpitHelpEntry *CockpitHelpController::lookupEntryForWidget(QWidget *widget) const
{
    for (QWidget *cur = widget; cur; cur = cur->parentWidget()) {
        const QString obj = cur->objectName();
        if (!obj.isEmpty()) {
            for (const auto &e : m_entries) {
                if (e.objectNames.contains(obj))
                    return &e;
            }
            if (obj.startsWith(u"CatalogSwatch_"_qs))
                return lookupEntryById(u"quick_color"_qs);
            if (obj.startsWith(u"CockpitHorizSwatch_"_qs) || obj.startsWith(u"CockpitQuickSwatch_"_qs)
                || obj.startsWith(u"CockpitColor"_qs))
                return lookupEntryById(u"colors"_qs);
        }
    }
    return lookupEntryById(u"variants_badge"_qs);
}

QVector<CockpitHelpEntry> CockpitHelpController::searchEntries(const QString &query) const
{
    const QString q = query.trimmed().toLower();
    if (q.isEmpty())
        return {};
    const QStringList tokens = q.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QVector<CockpitHelpEntry> out;
    for (const auto &e : m_entries) {
        const QString hay = (e.title + u' ' + e.summary + u' ' + e.proTip + u' ' + e.keywords.join(u' ')).toLower();
        bool allMatch = true;
        for (const QString &tok : tokens) {
            if (!hay.contains(tok)) {
                allMatch = false;
                break;
            }
        }
        if (allMatch)
            out.append(e);
    }
    return out;
}

QWidget *CockpitHelpController::findWidgetForEntry(const CockpitHelpEntry &entry) const
{
    if (!m_mainWindow)
        return nullptr;
    for (const QString &obj : entry.objectNames) {
        if (auto *w = m_mainWindow->findChild<QWidget *>(obj)) {
            if (auto *dock = qobject_cast<QDockWidget *>(w)) {
                if (!dock->isVisible())
                    dock->setVisible(true);
                dock->raise();
            }
            if (w->isVisible())
                return w;
        }
    }
    return m_mainWindow;
}

void CockpitHelpController::focusEntry(const QString &entryId, int tourStep)
{
    const auto *entry = lookupEntryById(entryId);
    if (!entry || !m_mainWindow)
        return;
    if (!m_active)
        setActive(true);
    QWidget *target = findWidgetForEntry(*entry);
    if (m_overlay && target)
        m_overlay->highlightTarget(target);
    const QPoint anchor = target
        ? target->mapToGlobal(QPoint(target->width() / 2, std::min(target->height(), 40)))
        : m_mainWindow->mapToGlobal(m_mainWindow->rect().center());
    if (m_card)
        m_card->showEntry(*entry, anchor, tourStep, int(m_tourEntryIds.size()));
}

void CockpitHelpController::startGuidedTour()
{
    if (m_tourEntryIds.isEmpty())
        return;
    m_tourStep = 0;
    focusEntry(m_tourEntryIds.at(0), m_tourStep);
}

void CockpitHelpController::advanceGuidedTour()
{
    if (m_tourStep < 0) {
        startGuidedTour();
        return;
    }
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

bool CockpitHelpController::isHelpUiWidget(QWidget *w) const
{
    for (QWidget *cur = w; cur; cur = cur->parentWidget()) {
        if (cur == m_card || cur == m_overlay)
            return true;
        if (cur->objectName() == u"CockpitHelpBtn"_qs)
            return true;
    }
    return false;
}

bool CockpitHelpController::isInsideMainWindow(QWidget *w) const
{
    if (!w || !m_mainWindow)
        return false;
    for (QWidget *cur = w; cur; cur = cur->parentWidget()) {
        if (cur == m_mainWindow)
            return true;
    }
    return false;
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
        return false;
    }

    auto *w = qobject_cast<QWidget *>(watched);
    if (!w || isHelpUiWidget(w) || !isInsideMainWindow(w))
        return false;

    if (event->type() == QEvent::MouseMove || event->type() == QEvent::HoverMove) {
        if (m_overlay)
            m_overlay->highlightTarget(w);
        return false;
    }

    if (event->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton) {
            m_tourStep = -1;
            const auto *entry = lookupEntryForWidget(w);
            if (m_overlay)
                m_overlay->highlightTarget(w);
            if (m_card && entry)
                m_card->showEntry(*entry, me->globalPosition().toPoint(), -1, 0);
            return true; // swallow click so normal button action does NOT fire
        }
    }

    if (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonDblClick) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton)
            return true;
    }

    return false;
}
