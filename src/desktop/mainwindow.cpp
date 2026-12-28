#include <QMouseEvent>
#include <QTreeView>
#include <QDropEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QDrag>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <array>

#include <QUndoStack>
#include <QAction>
#include <QCloseEvent>
#include <QMetaObject>
#include <QMenuBar>
#include <QToolBar>
#include <QTimer>
#include <QLabel>
#include <QToolButton>
#include <QDockWidget>
#include <QShortcut>
#include <QFont>
#include <QStyle>
#include <QWidgetAction>
#include <QSplitter>
#include <QListWidget>
#if defined(Q_OS_WINDOWS)
#  include <qtwinextras/qwintaskbarbutton.h>
#  include <qtwinextras/qwintaskbarprogress.h>
#endif

#include <QCoro/QCoroSignal>

#include "bricklink/core.h"
#include "common/actionmanager.h"
#include "common/announcements.h"
#include "common/application.h"
#include "common/checkforupdates.h"
#include "common/config.h"
#include "common/document.h"
#include "common/documentio.h"
#include "common/documentmodel.h"
#include "common/eventfilter.h"
#include "common/onlinestate.h"
#include "common/script.h"
#include "common/scriptmanager.h"
#include "common/systeminfo.h"
#include "common/uihelpers.h"
#include "common/undo.h"
#include "utility/exception.h"

#include "checkforupdatesdialog.h"
#include "desktopapplication.h"
#include "desktopuihelpers.h"
#include "developerconsole.h"
#include "mainwindow.h"
#include "sortingsoundsdialog.h"
#include "mainwindow_p.h"
#include "progresscircle.h"
#include "quickaddbar.h"
#include <QPainter>
#include "catalogsidebarwidget.h"
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QSysInfo>
#include <QUrlQuery>
#include <QShortcut>
#include "cockpithelp.h"
#include "cockpitbottomshelf.h"
#include "sortingcockpit.h"
#include "rendersettingsdialog.h"
#include "taskwidgets.h"
#include "view.h"
#include "viewpane.h"
#include "welcomewidget.h"

#include "aboutdialog.h"
#include "additemdialog.h"
#include "multipartscannerdialog.h"
#include "announcementsdialog.h"
#include "importcartdialog.h"
#include "importinventorydialog.h"
#include "importorderdialog.h"
#include "importwantedlistdialog.h"
#include "managecolumnlayoutsdialog.h"
#include "settingsdialog.h"
#include "systeminfodialog.h"
#include "consolidatedialog.h"
#include "csvimportdialog.h"


using namespace std::chrono_literals;


enum {
    DockStateVersion = 5 // increase if you change the dock/toolbar setup
};


MainWindow *MainWindow::s_inst = nullptr;

MainWindow *MainWindow::inst()
{
    if (s_inst == reinterpret_cast<MainWindow *>(-1)) // destructed
        return nullptr;

    if (!s_inst)
        (new MainWindow())->setAttribute(Qt::WA_DeleteOnClose);
    return s_inst;
}

void MainWindow::show()
{
    QMetaObject::invokeMethod(this, [this]() {
        bool doNotRestoreGeometry = false;

        if (SystemInfo::inst()->value(u"windows.tabletmode"_qs).toBool()) {
            // in tablet mode, the window is auto-maximized, but the geometry restore prevents that
            // (as in: we end up in a weird state)
            doNotRestoreGeometry = true;

            // if we don't do this, we get force maximized by Windows after showing and this messes
            // up the dock widget layout
            setWindowState(Qt::WindowMaximized);
        }

        auto geo = Config::inst()->value(u"MainWindow/Layout/Geometry"_qs).toByteArray();
        if (!doNotRestoreGeometry)
            restoreGeometry(geo);

        auto state = Config::inst()->value(u"MainWindow/Layout/State"_qs).toByteArray();
        if (state.isEmpty() || !restoreState(state, DockStateVersion))
            m_toolbar->show();

        QMainWindow::show();

#if defined(Q_OS_MACOS)
        MainWindow::inst()->raise();
#endif
        emit shown();
    }, Qt::QueuedConnection);
}

QCoro::Task<> MainWindow::shutdown()
{
    QStringList files = DocumentList::inst()->allFiles();

    if (co_await Application::inst()->closeAllDocuments()) {
        Config::inst()->setValue(u"MainWindow/LastSessionDocuments"_qs, files);
        Config::inst()->setValue(u"MainWindow/Filter"_qs, m_favoriteFilters->stringList());

#if defined(Q_OS_MACOS)
        // from QtCreator:
        // On OS X applications usually do not restore their full screen state.
        // To be able to restore the correct non-full screen geometry, we have to put
        // the window out of full screen before saving the geometry.
        // Works around QTBUG-45241

        if (isFullScreen())
            setWindowState(windowState() & ~Qt::WindowFullScreen);
#endif

        Config::inst()->setValue(u"MainWindow/Layout/Geometry"_qs, saveGeometry());
        if (m_sortingCockpitMode && m_cockpitMainWindow)
            Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));
        Config::inst()->setValue(u"MainWindow/Layout/State"_qs,
                                 (m_sortingCockpitMode && !m_savedClassicState.isEmpty())
                                     ? m_savedClassicState
                                     : saveState(DockStateVersion));

        qApp->exit();
    }
}


// v2.5.3: drag items from the Cockpit "Comes In" panel onto the lot table, and route its
// "Add Item..." action to a direct add into the active drawer while in Sorting Cockpit mode.
class CockpitTableDropOverlay : public QWidget
{
public:
    explicit CockpitTableDropOverlay(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(u"CockpitTableDropOverlay"_qs);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }

    void setLabel(const QString &label)
    {
        if (m_label != label) {
            m_label = label;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        const QColor wash = dark ? QColor(26, 127, 138, 36) : QColor(26, 127, 138, 28);
        const QColor accent = QColor(u"#EEAC28"_qs);

        const QRectF frame = QRectF(rect()).adjusted(6.0, 6.0, -6.0, -6.0);
        p.setBrush(wash);
        QPen pen(accent, 2.5, Qt::DashLine);
        pen.setDashPattern({ 6.0, 4.0 });
        p.setPen(pen);
        p.drawRoundedRect(frame, 10.0, 10.0);

        if (!m_label.isEmpty()) {
            QFont f = font();
            f.setPointSize(11);
            f.setBold(true);
            p.setFont(f);
            const QFontMetrics fm(f);
            const int pw = fm.horizontalAdvance(m_label) + 32;
            const int ph = fm.height() + 16;
            const QRectF pill((width() - pw) / 2.0, (height() - ph) / 2.0, pw, ph);
            p.setPen(QPen(accent, 1.8));
            p.setBrush(dark ? QColor(22, 27, 34, 238) : QColor(255, 255, 255, 242));
            p.drawRoundedRect(pill, ph / 2.0, ph / 2.0);
            p.setPen(dark ? QColor(u"#f0f6fc"_qs) : QColor(u"#0f172a"_qs));
            p.drawText(pill, Qt::AlignCenter, m_label);
        }
    }

private:
    QString m_label;
};

class ComesInDragDropFilter : public QObject
{
public:
    static constexpr const char *MimeType = "application/x-brickstore-comesin-item";

    explicit ComesInDragDropFilter(MainWindow *mw)
        : QObject(mw)
        , m_mw(mw)
    { }

    void watchComesIn(TaskInventoryWidget *comesIn)
    {
        m_comesIn = comesIn;
        if (!comesIn)
            return;
        for (auto *tv : comesIn->findChildren<QTreeView *>()) {
            tv->viewport()->installEventFilter(this);
            tv->viewport()->setCursor(Qt::OpenHandCursor);
            m_trees.append(tv);
        }
        m_addAction = comesIn->findChild<QAction *>(u"comesInAddItem"_qs);
        // languageChange() resets the text to "Add Item...", so re-apply the Cockpit label afterwards.
        comesIn->installEventFilter(this);
    }

    void watchView(View *view)
    {
        if (!view || !view->tableView())
            return;
        auto *vp = view->tableView()->viewport();
        if (m_viewports.contains(vp))
            return;
        vp->setAcceptDrops(true);
        vp->installEventFilter(this);
        m_viewports.append(vp);
        m_viewportViews.insert(vp, view);
    }

    void updateAddActionLabel()
    {
        if (!m_addAction)
            return;
        if (m_classicAddText.isNull())
            m_classicAddText = m_addAction->text();
        m_addAction->setText(m_mw->isSortingCockpitMode() ? QObject::tr("Add to Active Drawer") : m_classicAddText);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (m_comesIn && (watched == m_comesIn) && (event->type() == QEvent::LanguageChange)) {
            QTimer::singleShot(0, this, [this]() { updateAddActionLabel(); });
            return QObject::eventFilter(watched, event);
        }
        auto *w = qobject_cast<QWidget *>(watched);
        if (!w)
            return QObject::eventFilter(watched, event);

        const bool fromComesIn = std::any_of(m_trees.cbegin(), m_trees.cend(), [w](QTreeView *tv) {
            return tv && tv->viewport() == w;
        });
        if (fromComesIn && m_mw->isSortingCockpitMode()) {
            if (event->type() == QEvent::MouseButtonPress) {
                auto *me = static_cast<QMouseEvent *>(event);
                m_pressPos = me->pos();
                m_pressValid = (me->button() == Qt::LeftButton);
            } else if (event->type() == QEvent::MouseMove && m_pressValid) {
                auto *me = static_cast<QMouseEvent *>(event);
                if ((me->buttons() & Qt::LeftButton)
                    && (me->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
                    m_pressValid = false;
                    startDrag(w);
                    return true;
                }
            } else if (event->type() == QEvent::MouseButtonRelease) {
                m_pressValid = false;
            }
            return QObject::eventFilter(watched, event);
        }

        if (m_viewports.contains(w) && m_mw->isSortingCockpitMode()) {
            switch (event->type()) {
            case QEvent::DragEnter:
            case QEvent::DragMove: {
                auto *de = static_cast<QDragMoveEvent *>(event);
                if (CockpitItemDrag::hasPayload(de->mimeData())) {
                    de->setDropAction(Qt::CopyAction);
                    de->accept();
                    showOverlay(w);
                    return true;
                }
                break;
            }
            case QEvent::DragLeave:
                hideOverlay(w);
                return true;
            case QEvent::Drop: {
                auto *de = static_cast<QDropEvent *>(event);
                hideOverlay(w);
                const auto payload = CockpitItemDrag::decode(de->mimeData());
                if (payload.isValid()) {
                    if (addItem(payload.item, payload.color)) {
                        de->setDropAction(Qt::CopyAction);
                        de->accept();
                        return true;
                    }
                    de->ignore();
                    return true;
                }
                break;
            }
            default:
                break;
            }
        }
        return QObject::eventFilter(watched, event);
    }

public:
    BrickLink::Lot *addItem(const BrickLink::Item *item, const BrickLink::Color *color)
    {
        return addItemToDrawer(item, color, QString());
    }

    BrickLink::Lot *addItemToDrawer(const BrickLink::Item *item, const BrickLink::Color *color,
                                    const QString &targetDrawer)
    {
        View *view = m_mw->activeView();
        if (!view || !item)
            return nullptr;
        BrickLink::Condition cond = BrickLink::Condition::Used;
        if (m_mw->quickAddBar() && m_mw->quickAddBar()->conditionCombo()) {
            cond = static_cast<BrickLink::Condition>(m_mw->quickAddBar()->conditionCombo()->currentData().toInt());
        }
        BrickLink::Lot *lot = view->addComesInItem(item, color, cond, targetDrawer);
        if (lot) {
            const QModelIndex idx = view->model()->index(lot);
            if (idx.isValid()) {
                view->tableView()->setCurrentIndex(idx);
                view->tableView()->scrollTo(idx);
            }
        }
        return lot;
    }

private:
    void showOverlay(QWidget *vp)
    {
        CockpitTableDropOverlay *ov = m_overlays.value(vp).data();
        if (!ov) {
            ov = new CockpitTableDropOverlay(vp);
            m_overlays.insert(vp, ov);
        }
        View *view = m_viewportViews.value(vp, nullptr);
        const QString dr = view ? view->activeDrawer().trimmed() : QString();
        ov->setLabel(dr.isEmpty() ? QObject::tr("Drop to add to list")
                                  : QObject::tr("Drop to add to %1").arg(dr));
        ov->setGeometry(vp->rect());
        ov->show();
        ov->raise();
    }

    void hideOverlay(QWidget *vp)
    {
        if (CockpitTableDropOverlay *ov = m_overlays.value(vp).data())
            ov->hide();
    }

    void startDrag(QWidget *viewport)
    {
        if (!m_comesIn)
            return;
        const auto sel = m_comesIn->selected();
        if (!sel.m_item)
            return;
        const QByteArray payload = CockpitItemDrag::encode(sel.m_item, sel.m_color);
        auto *mime = new QMimeData();
        mime->setData(QLatin1String(CockpitItemDrag::MimeType), payload);
        mime->setData(QLatin1String(MimeType), payload);
        mime->setText(QString::fromLatin1(sel.m_item->id()));
        auto *drag = new QDrag(viewport);
        drag->setMimeData(mime);
        const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        const QPixmap pm = CockpitItemDrag::buildDragPixmap(sel.m_item, sel.m_color, dark);
        if (!pm.isNull()) {
            drag->setPixmap(pm);
            drag->setHotSpot(QPoint(24, 26));
        }
        drag->exec(Qt::CopyAction);
    }

    MainWindow *m_mw;
    QPointer<TaskInventoryWidget> m_comesIn;
    QVector<QPointer<QTreeView>> m_trees;
    QVector<QPointer<QWidget>> m_viewports;
    QHash<QWidget *, QPointer<View>> m_viewportViews;
    QHash<QWidget *, QPointer<CockpitTableDropOverlay>> m_overlays;
    QAction *m_addAction = nullptr;
    QString m_classicAddText;
    QPoint m_pressPos;
    bool m_pressValid = false;
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_favoriteFilters(new QStringListModel(this))
{
    s_inst = this;

    DesktopUIHelpers::setDefaultParent(this);

    m_progress = nullptr;

    // keep QTBUG-39781 in mind: we cannot use QOpenGLWidget directly
    setUnifiedTitleAndToolBarOnMac(true);

    setDocumentMode(true);
    setAcceptDrops(true);

    connect(Application::inst(), &Application::showSettings,
            this, &MainWindow::showSettings);
    connect(Application::inst(), &Application::show3DSettings,
            this, &MainWindow::show3DSettings);
    connect(Application::inst(), &Application::showDeveloperConsole,
            this, [this]() {
        if (auto *dc = DesktopApplication::inst()->developerConsole()) {
            if (dc->parentWidget() != this)
                dc->setParent(this, dc->windowFlags());
            if (dc->isVisible()) {
                dc->raise();
                dc->activateWindow();
            } else {
                dc->show();
            }
        }
    });

    // vvv increase DockStateVersion if you change the dock/toolbar setup

    m_toolbar = new QToolBar(this);
    m_toolbar->setObjectName(u"toolbar"_qs);
    m_toolbar->setMovable(false);

    connect(m_toolbar, &QToolBar::visibilityChanged,
            this, [this]() {
        // we may get this callback after ~MainWindow
        if (!qobject_cast<MainWindow *>(this)) // clazy:exclude=unneeded-cast
            return;
        if (m_welcomeWidget->isVisibleTo(this))
            repositionHomeWidget();
    });

    createActions();
    setupMenuBar();
    setupToolBar();
    addToolBar(m_toolbar);
    setupDockWidgets();

    createCentralWidget();

    languageChange();

    connect(OnlineState::inst(), &OnlineState::onlineStateChanged,
            m_progress, &ProgressCircle::setOnlineState);
    m_progress->setOnlineState(OnlineState::inst()->isOnline());

    bool showInputErrors = Config::inst()->showInputErrors();
    ActionManager::inst()->qAction("view_show_input_errors")->setChecked(showInputErrors);
    ActionManager::inst()->qAction("view_goto_next_input_error")->setEnabled(showInputErrors);
    bool showDiffIndicators = Config::inst()->showDifferenceIndicators();
    ActionManager::inst()->qAction("view_show_diff_indicators")->setChecked(showDiffIndicators);
    ActionManager::inst()->qAction("view_goto_next_diff")->setEnabled(showDiffIndicators);

    connect(BrickLink::core(), &BrickLink::Core::transferProgress,
            this, &MainWindow::transferProgressUpdate);

    m_favoriteFilters->setStringList(Config::inst()->value(u"MainWindow/Filter"_qs).toStringList());

    connectView(nullptr);

    m_defaultDockState = saveState();

#if defined(Q_OS_WINDOWS)
    new EventFilter(this, { QEvent::Show }, [this](QObject *, QEvent *) -> EventFilter::Result {
        auto winTaskbarButton = new QWinTaskbarButton(this);
        winTaskbarButton->setWindow(windowHandle());

        connect(BrickLink::core(), &BrickLink::Core::transferProgress, this, [winTaskbarButton](int p, int t) {
            QWinTaskbarProgress *progress = winTaskbarButton->progress();
            if (p == t) {
                progress->reset();
            } else {
                if (progress->maximum() != t)
                    progress->setMaximum(t);
                progress->setValue(p);
            }
            progress->setVisible(p != t);
        });
        return EventFilter::ContinueEventProcessing | EventFilter::DeleteEventFilter;
    });
#endif

    menuBar()->show();

    ActionManager::inst()->qAction("view_fullscreen")->setChecked(windowState() & Qt::WindowFullScreen);

    connect(Application::inst()->announcements(), &Announcements::newAnnouncements,
            this, [this]() {
        AnnouncementsDialog::showNewAnnouncements(Application::inst()->announcements(), this);
    });

    m_checkForUpdatesDialog = new CheckForUpdatesDialog(this);
    connect(CheckForUpdates::inst(), &CheckForUpdates::versionCanBeUpdated,
            m_checkForUpdatesDialog, &CheckForUpdatesDialog::showVersionChanges);

    // updates come through the Store when packaged - a manual check would be a no-op
    if (CheckForUpdates::inst()->mode() == CheckForUpdates::Mode::NotifyAfterUpdate)
        ActionManager::inst()->qAction("check_for_updates")->setVisible(false);

    setupScripts();

    connect(DocumentList::inst(), &DocumentList::documentAdded,
            this, [this](Document *document) {
        // active pane? if not -> create one
        Q_ASSERT(m_activeViewPane);
        goHome(false);
        m_activeViewPane->activateDocument(document);
        enforceModeChrome();
        QTimer::singleShot(0, this, [this]() { enforceModeChrome(); });

        connect(document, &Document::requestActivation,
                this, [this]() {
            Q_ASSERT(m_activeViewPane);
            if (auto *doc = qobject_cast<Document *>(sender())) {
                goHome(false);
                m_activeViewPane->activateDocument(doc);
                enforceModeChrome();
                QTimer::singleShot(0, this, [this]() { enforceModeChrome(); });
            }
        });
    });
    connect(DocumentList::inst(), &DocumentList::documentRemoved,
            this, [this](Document *) {
        if (DocumentList::inst()->count() == 0)
            goHome(true);
    });

    connect(Config::inst(), &Config::toolBarActionsChanged,
            this, &MainWindow::setupToolBar);

    DocumentModel::setConsolidateFunction([](DocumentModel *model, QVector<DocumentModel::Consolidate> &list, bool addItems) -> QCoro::Task<bool> {
        auto *doc = DocumentList::inst()->documentForModel(model);

        if (!doc || !MainWindow::inst())
            co_return false;

        emit doc->requestActivation();

        auto *view = MainWindow::inst()->activeView();
        if (!view || (view->document() != doc))
            co_return false;

        QPointer<ConsolidateDialog> dlg = new ConsolidateDialog(view, list, addItems);
        dlg->setWindowModality(Qt::ApplicationModal);
        dlg->show();

        int result = co_await qCoro(dlg.get(), &QDialog::finished);
        if (!dlg)
            co_return false;
        dlg->deleteLater();
        co_return (result == QDialog::Accepted);
    });

    goHome(true);
}

void MainWindow::setupScripts()
{
    auto reloadScripts = [this](const QVector<Script *> &scripts) {
        QList<QAction *> extrasActions;

        for (auto script : scripts) {
            const auto extensionActions = script->extensionActions();
            for (auto extensionAction : extensionActions) {
                auto action = new QAction(extensionAction->text(), extensionAction);
                if (extensionAction->location() == ExtensionScriptAction::Location::ContextMenu)
                    m_extensionContextActions.append(action);
                else
                    extrasActions.append(action);

                connect(action, &QAction::triggered, extensionAction, [extensionAction]() {
                    try {
                        extensionAction->executeAction();
                    } catch (const Exception &e) {
                        UIHelpers::warning(e.errorString());
                    }
                });
            }
            const auto printingActions = script->printingActions();
            for (auto printingAction : printingActions) {
                auto action = new QAction(printingAction->text(), printingAction);
                extrasActions.append(action);

                connect(action, &QAction::triggered, printingAction, [this, printingAction]() {
                    if (m_activeView)
                        m_activeView->printScriptAction(printingAction);
                });
            }
        }

        if (!extrasActions.isEmpty()) {
            auto actions = m_extrasMenu->actions();
            QAction *position = actions.at(actions.size() - 2);
            m_extrasMenu->insertActions(position, extrasActions);
        }
    };

    connect(ScriptManager::inst(), &ScriptManager::aboutToReload,
            this, [this]() {
        auto actions = m_extrasMenu->actions();
        bool deleteRest = false;
        for (QAction *a : std::as_const(actions)) {
            if (a->objectName() == u"scripts-start")
                deleteRest = true;
            else if (a->objectName() == u"scripts-end")
                break;
            else if (deleteRest)
                m_extrasMenu->removeAction(a);
        }
        m_extensionContextActions.clear();
    });
    connect(ScriptManager::inst(), &ScriptManager::reloaded,
            this, [reloadScripts]() {
        reloadScripts(ScriptManager::inst()->scripts());
    });
    reloadScripts(ScriptManager::inst()->scripts());
}

void MainWindow::languageChange()
{
    m_toolbar->setWindowTitle(tr("Toolbar"));

    for (QDockWidget *dock : std::as_const(m_dock_widgets)) {
        QString name = dock->objectName();

        if (name == u"dock_info")
            dock->setWindowTitle(tr("Info"));
        if (name == u"dock_priceguide")
            dock->setWindowTitle(tr("Price Guide"));
        if (name == u"dock_appearsin")
            dock->setWindowTitle(tr("Item Inventory"));
        if (name == u"dock_opendocuments")
            dock->setWindowTitle(tr("Open Documents"));
        if (name == u"dock_recentdocuments")
            dock->setWindowTitle(tr("Recent Documents"));
        if (name == u"dock_additems")
            dock->setWindowTitle(tr("Add Items"));
        if (name == u"dock_multipartscan")
            dock->setWindowTitle(tr("Multi-Part Scan"));
    }
    if (m_progress) {
        m_progress->setToolTipTemplates(tr("Offline"),
                                        tr("No outstanding jobs"),
                                        tr("Downloading...<br><b>%p%</b> finished<br>(%v of %m)"));
    }
}

MainWindow::~MainWindow()
{
    closeAllDialogs();

    s_inst = reinterpret_cast<MainWindow *>(-1);

    // we have to break a connection loop here to prevent a crash: if we didn't do this, then
    // the ViewPane's d'tors would be called AFTER "this" is not a MainWindow anymore, but the
    // deletedViewPane() callback wants to update members of "this".
    for (const auto *vp : std::as_const(m_allViewPanes))
        vp->disconnect();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
    }
}

void MainWindow::dropEvent(QDropEvent *e)
{
    const auto urls = e->mimeData()->urls();
    for (const QUrl &u : urls)
        Document::load(u.toLocalFile());

    e->setDropAction(Qt::CopyAction);
    e->accept();
}

void MainWindow::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange)
        languageChange();
    QMainWindow::changeEvent(e);
}

void MainWindow::createCentralWidget()
{
    auto *centralContainer = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(centralContainer);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_cockpitTopBar = new CockpitTopBar(centralContainer);
    m_cockpitTopBar->setVisible(false);

    // Embedded QMainWindow hosting all 6 independent dockable Sorting Cockpit panels
    // around the center Parts Table. In Classic mode all 6 docks stay hidden.
    m_cockpitMainWindow = new QMainWindow(centralContainer);
    m_cockpitMainWindow->setObjectName(u"CockpitMainWindow"_qs);
    m_cockpitMainWindow->setWindowFlags(Qt::Widget);
    m_cockpitMainWindow->setDockNestingEnabled(true);
    m_cockpitMainWindow->setDockOptions(QMainWindow::AllowNestedDocks
                                        | QMainWindow::AllowTabbedDocks
                                        | QMainWindow::AnimatedDocks);

    auto *centerColumn = new QWidget(m_cockpitMainWindow);
    centerColumn->setMinimumWidth(180);
    auto *centerLayout = new QVBoxLayout(centerColumn);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(0);

    m_tableActionStrip = new CockpitTableActionStrip(centerColumn);
    m_tableActionStrip->setVisible(false);

    m_quickAddBar = new QuickAddBar(centerColumn);
    m_quickAddBarUserVisible = Config::inst()->value(u"MainWindow/QuickAddBar/Visible"_qs, true).toBool();
    m_quickAddBar->setVisible(false);
    m_quickAddBar->setEnabled(false);

    connect(m_quickAddBar, &QuickAddBar::toggleAddItemsRequested, this, [this]() {
        if (!m_add_dock)
            return;
        if (m_add_dock->isVisible())
            m_add_dock->hide();
        else
            showAddItemDialog();
    });
    connect(m_quickAddBar, &QuickAddBar::multiPartScanRequested, this, [this]() {
        showMultiPartScannerDialog();
    });
    if (m_add_dock) {
        connect(m_add_dock, &QDockWidget::visibilityChanged,
                m_quickAddBar, &QuickAddBar::setAddItemsDockVisible);
        m_quickAddBar->setAddItemsDockVisible(m_add_dock->isVisible());
    }

    auto *rootSplitter = new QSplitter(centerColumn);
    rootSplitter->setObjectName(u"RootSplitter"_qs);
    auto *vp = createViewPane(nullptr, this);
    rootSplitter->addWidget(vp);

    centerLayout->addWidget(m_tableActionStrip, 0);
    centerLayout->addWidget(m_quickAddBar, 0);
    centerLayout->addWidget(rootSplitter, 1);

    m_cockpitMainWindow->setCentralWidget(centerColumn);

    m_drawerRail = new DrawerRailWidget(nullptr);
    m_cockpitInspector = new CockpitInspectorWidget(this);
    m_cockpitInspector->setVisible(false);

    // v2.8: Left & Right sidebars span full height so Top/Bottom docks slot directly
    // above/below the parts list inside the center column!
    m_cockpitMainWindow->setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);

    auto makeCockpitDock = [this](const QString &title, const QString &objName, QWidget *content) -> QDockWidget * {
        auto *dock = new QDockWidget(title, m_cockpitMainWindow);
        dock->setObjectName(objName);
        dock->setFeatures(QDockWidget::DockWidgetMovable
                          | QDockWidget::DockWidgetFloatable
                          | QDockWidget::DockWidgetClosable);
        dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        dock->setWidget(content);
        dock->setVisible(false);
        connect(dock, &QDockWidget::dockLocationChanged, this, [this, dock](Qt::DockWidgetArea) {
            updateCockpitDockOrientation(dock);
        });
        connect(dock, &QDockWidget::topLevelChanged, this, [this, dock](bool) {
            updateCockpitDockOrientation(dock);
        });
        struct CockpitDockResizeFilter : public QObject {
            std::function<void()> onResize;
            CockpitDockResizeFilter(QObject *parent, std::function<void()> cb)
                : QObject(parent), onResize(std::move(cb)) {}
            bool eventFilter(QObject *watched, QEvent *event) override {
                if (event->type() == QEvent::Resize && onResize)
                    onResize();
                return QObject::eventFilter(watched, event);
            }
        };
        dock->installEventFilter(new CockpitDockResizeFilter(dock, [this, dock]() {
            if (dock->isFloating())
                updateCockpitDockOrientation(dock);
        }));
        m_cockpitDocks.append(dock);
        return dock;
    };

    m_colorPickerWidget = new CockpitColorPickerWidget(m_cockpitMainWindow);
    m_colorPickerWidget->setCloseOnPick(false);

    m_dockDrawers   = makeCockpitDock(tr("Drawers"),   u"CockpitDockDrawers"_qs,   m_drawerRail);
    m_dockColors    = makeCockpitDock(tr("Colors"),    u"CockpitDockColors"_qs,    m_colorPickerWidget);
    m_dockScanner   = makeCockpitDock(tr("Scanner"),   u"CockpitDockScanner"_qs,   m_cockpitInspector->scannerPanel());
    m_dockShutter   = makeCockpitDock(tr("Shutter"),   u"CockpitDockShutter"_qs,   m_cockpitInspector->shutterPanel());
    m_dockWebcam    = makeCockpitDock(tr("Webcam"),    u"CockpitDockWebcam"_qs,    m_cockpitInspector->webcamPanel());
    m_dockViewer3D  = makeCockpitDock(tr("3D Viewer"), u"CockpitDock3DViewer"_qs,  m_cockpitInspector->viewer3DPanel());
    m_dockVariants  = makeCockpitDock(tr("Variants"),  u"CockpitDockVariants"_qs,  m_cockpitInspector->variantsPanel());
    m_dockAnalytics = makeCockpitDock(tr("Analytics"), u"CockpitDockAnalytics"_qs, m_cockpitInspector->analyticsPanel());
    m_dockCatalog   = makeCockpitDock(tr("Catalog"),   u"CockpitDockCatalog"_qs,   m_cockpitInspector->catalogPanel());
    // "Comes In" uses the same TaskInventoryWidget as Classic view; it follows the active document/selection.
    m_cockpitComesInWidget = new TaskInventoryWidget(m_cockpitMainWindow);
    m_dockComesIn = makeCockpitDock(tr("Comes In"), u"CockpitDockComesIn"_qs, m_cockpitComesInWidget);
    m_comesInDragDrop = new ComesInDragDropFilter(this);
    m_comesInDragDrop->watchComesIn(m_cockpitComesInWidget);
    m_comesInDragDrop->updateAddActionLabel();

    m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockDrawers);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockColors);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockScanner);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockShutter);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockWebcam);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockViewer3D);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockVariants);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockAnalytics);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockCatalog);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockComesIn);
    m_dockComesIn->setVisible(false);

    // v2.9 Unified Bottom Shelf Suite (Set/Fig, Fig Rebuilder, Variants, Recent Scans, Drawers, Colors)
    m_bottomShelf = new CockpitBottomShelfWidget(m_cockpitMainWindow);
    m_dockBottomShelf = makeCockpitDock(tr("Bottom Shelf"), u"CockpitDockBottomShelf"_qs, m_bottomShelf);
    m_cockpitMainWindow->addDockWidget(Qt::BottomDockWidgetArea, m_dockBottomShelf);
    m_dockBottomShelf->setVisible(false);

    m_recentScansPanel = new CockpitRecentScansPanel(m_cockpitMainWindow);
    m_dockRecentScans = makeCockpitDock(tr("Recent Scans"), u"CockpitDockRecentScans"_qs, m_recentScansPanel);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockRecentScans);
    m_dockRecentScans->setVisible(false);
    connect(m_bottomShelf, &CockpitBottomShelfWidget::recentScansChanged, this, [this]() {
        if (m_recentScansPanel && m_bottomShelf)
            m_recentScansPanel->setScans(m_bottomShelf->recentScans());
    });
    m_bottomShelf->loadManualRecentHistory();
    if (m_recentScansPanel)
        m_recentScansPanel->setScans(m_bottomShelf->recentScans());
    connect(m_recentScansPanel, &CockpitRecentScansPanel::selectLotRequested, this, [this](BrickLink::Lot *lot) {
        if (!m_activeView || !m_activeView->model() || !lot)
            return;
        const QModelIndex idx = m_activeView->model()->index(lot);
        if (idx.isValid() && m_activeView->tableView())
            m_activeView->tableView()->selectRow(idx.row());
    });

    m_figRebuilderPanel = new CockpitFigRebuilderPanel(m_cockpitMainWindow);
    m_dockFigRebuilder = makeCockpitDock(tr("Fig Rebuilder"), u"CockpitDockFigRebuilder"_qs, m_figRebuilderPanel);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockFigRebuilder);
    m_dockFigRebuilder->setVisible(false);

    m_setFigPanel = new CockpitSetFigPanel(m_cockpitMainWindow);
    m_dockSetFig = makeCockpitDock(tr("Set/Fig"), u"CockpitDockSetFig"_qs, m_setFigPanel);
    m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockSetFig);
    m_dockSetFig->setVisible(false);

    auto syncShelfPanels = [this]() {
        if (!m_bottomShelf)
            return;
        if (m_figRebuilderPanel)
            m_figRebuilderPanel->setContext(m_bottomShelf->contextItem(), m_bottomShelf->contextColor());
        if (m_setFigPanel)
            m_setFigPanel->setContext(m_bottomShelf->contextItem(), m_bottomShelf->contextColor());
    };
    connect(m_bottomShelf, &CockpitBottomShelfWidget::contextChanged, this, syncShelfPanels);
    connect(m_figRebuilderPanel, &CockpitFigRebuilderPanel::showFigPartsRequested, this, [this](const BrickLink::Item *fig) {
        if (!fig || !m_setFigPanel)
            return;
        m_setFigPanel->openSetOrFig(fig);
        if (m_dockSetFig) {
            m_dockSetFig->setVisible(true);
            m_dockSetFig->raise();
        }
    });

    // Build Panels menu on the Slim Top Bar
    m_cockpitPanelsMenu = new QMenu(m_cockpitTopBar);
    m_cockpitPanelsMenu->setObjectName(u"CockpitPanelsMenu"_qs);
    for (QDockWidget *dock : std::as_const(m_cockpitDocks))
        m_cockpitPanelsMenu->addAction(dock->toggleViewAction());
    // Layout presets, sorting options, and saved layouts live in Layouts, not Panels.
    auto *drawerModeAct = new QAction(tr("Drawer Mode"), this);
    drawerModeAct->setObjectName(u"CockpitOptionDrawerMode"_qs);
    drawerModeAct->setCheckable(true);
    drawerModeAct->setChecked(Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool());
    connect(drawerModeAct, &QAction::toggled, this, [this](bool on) {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, on);
        if (m_activeView)
            m_activeView->setDrawerModeEnabled(on);
        if (m_dockDrawers && m_sortingCockpitMode)
            m_dockDrawers->setVisible(on);
    });
    auto *remarkLockAct = new QAction(tr("Remark Lock (Keep Existing Remarks)"), this);
    remarkLockAct->setObjectName(u"CockpitOptionRemarkLock"_qs);
    remarkLockAct->setCheckable(true);
    remarkLockAct->setChecked(Config::inst()->value(u"MainWindow/SortingCockpit/RemarkLock"_qs, false).toBool());
    connect(remarkLockAct, &QAction::toggled, this, [this](bool on) {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/RemarkLock"_qs, on);
        if (m_activeView)
            m_activeView->setRemarkLockEnabled(on);
    });
    auto *autoColorAct = new QAction(tr("Auto-Apply Brickognize Color"), this);
    autoColorAct->setObjectName(u"CockpitOptionAutoApplyColor"_qs);
    autoColorAct->setCheckable(true);
    autoColorAct->setChecked(Config::inst()->value(u"MainWindow/SortingCockpit/AutoApplyBrickognizeColor"_qs, false).toBool());
    connect(autoColorAct, &QAction::toggled, this, [this](bool on) {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoApplyBrickognizeColor"_qs, on);
        if (m_activeView)
            m_activeView->setAutoApplyColorEnabled(on);
    });
    auto *soundsAct = new QAction(tr("Customize Sounds…"), this);
    soundsAct->setObjectName(u"CockpitPanelsCustomizeSounds"_qs);
    connect(soundsAct, &QAction::triggered, this, [this]() { SortingSoundsDialog::showDialog(this); });
    if (auto *pb = m_cockpitTopBar->panelsButton())
        pb->setMenu(m_cockpitPanelsMenu);

    m_cockpitDrawerModeAct = drawerModeAct;
    m_cockpitRemarkLockAct = remarkLockAct;
    m_cockpitAutoColorAct = autoColorAct;
    m_cockpitSoundsAct = soundsAct;

    // v2.8: 1-Click Auto-Layout Plans menu (Layouts ▾)
    m_cockpitLayoutsMenu = new QMenu(m_cockpitTopBar);
    m_cockpitLayoutsMenu->setObjectName(u"CockpitLayoutsMenu"_qs);

    // Leave popup menus unstyled so macOS draws them as native menus.
    m_cockpitOptionsMenu = new QMenu(m_cockpitTopBar);
    m_cockpitOptionsMenu->setObjectName(u"CockpitOptionsMenu"_qs);
    m_cockpitOptionsMenu->addAction(m_cockpitDrawerModeAct);
    m_cockpitOptionsMenu->addAction(m_cockpitRemarkLockAct);
    m_cockpitOptionsMenu->addAction(m_cockpitAutoColorAct);
    auto *autoPriceAct = new QAction(tr("Auto-Price"), this);
    autoPriceAct->setObjectName(u"CockpitOptionAutoPrice"_qs);
    autoPriceAct->setCheckable(true);
    autoPriceAct->setChecked(Config::inst()->value(u"MainWindow/SortingCockpit/AutoPrice"_qs, true).toBool());
    connect(autoPriceAct, &QAction::toggled, this, [this](bool on) {
        if (m_activeView)
            m_activeView->setAutoPriceEnabled(on);
        else
            Config::inst()->setValue(u"MainWindow/SortingCockpit/AutoPrice"_qs, on);
    });
    m_cockpitOptionsMenu->addAction(autoPriceAct);
    auto *autoAddAct = new QAction(tr("Auto-Add"), this);
    autoAddAct->setObjectName(u"CockpitOptionAutoAdd"_qs);
    autoAddAct->setCheckable(true);
    autoAddAct->setToolTip(tr("Automatically add recognized phone scans to the active drawer"));
    connect(autoAddAct, &QAction::toggled, this, [this](bool on) {
        if (m_cockpitTopBar && m_cockpitTopBar->autoAddButton()
                && m_cockpitTopBar->autoAddButton()->isChecked() != on)
            m_cockpitTopBar->autoAddButton()->setChecked(on);
    });
    m_cockpitOptionsMenu->addAction(autoAddAct);
    m_cockpitOptionsMenu->addSeparator();
    m_cockpitOptionsMenu->addAction(m_cockpitSoundsAct);
    connect(m_cockpitOptionsMenu, &QMenu::aboutToShow, this, [this, autoPriceAct, autoAddAct]() {
        if (m_activeView && m_cockpitDrawerModeAct) {
            const QSignalBlocker b1(m_cockpitDrawerModeAct), b2(m_cockpitRemarkLockAct), b3(m_cockpitAutoColorAct);
            m_cockpitDrawerModeAct->setChecked(m_activeView->isDrawerModeEnabled());
            m_cockpitRemarkLockAct->setChecked(m_activeView->isRemarkLockEnabled());
            m_cockpitAutoColorAct->setChecked(m_activeView->isAutoApplyColorEnabled());
        }
        if (autoPriceAct) {
            const QSignalBlocker b(autoPriceAct);
            if (m_activeView)
                autoPriceAct->setChecked(m_activeView->isAutoPriceEnabled());
            else
                autoPriceAct->setChecked(Config::inst()->value(u"MainWindow/SortingCockpit/AutoPrice"_qs, true).toBool());
        }
        if (autoAddAct) {
            const QSignalBlocker b(autoAddAct);
            if (m_cockpitTopBar && m_cockpitTopBar->autoAddButton())
                autoAddAct->setChecked(m_cockpitTopBar->autoAddButton()->isChecked());
            else
                autoAddAct->setChecked(Config::inst()->value(u"MainWindow/QuickAddBar/AutoAddOnScan"_qs, false).toBool());
        }
    });
    if (m_cockpitTopBar->optionsButton())
        m_cockpitTopBar->optionsButton()->setMenu(m_cockpitOptionsMenu);

    connect(m_cockpitLayoutsMenu, &QMenu::aboutToShow, this, [this]() {
        rebuildCockpitLayoutsMenu();
    });
    rebuildCockpitLayoutsMenu();
    if (m_cockpitTopBar->layoutsButton())
        m_cockpitTopBar->layoutsButton()->setMenu(m_cockpitLayoutsMenu);

    if (auto *helpBtn = m_cockpitTopBar->helpButton()) {
        helpBtn->setCheckable(false);
        helpBtn->setPopupMode(QToolButton::InstantPopup);
        helpBtn->setToolTip(tr("Help, bug reports, and ideas"));
        auto *helpMenu = new QMenu(helpBtn);
        helpMenu->setObjectName(u"CockpitHelpMenu"_qs);
        auto *helpModeAct = helpMenu->addAction(tr("Click-to-Explain Help Mode"));
        helpModeAct->setObjectName(u"CockpitHelpModeAction"_qs);
        helpModeAct->setCheckable(true);
        connect(helpModeAct, &QAction::triggered, this, [this]() {
            if (m_cockpitHelp)
                m_cockpitHelp->setActive(!m_cockpitHelp->isActive());
        });
        connect(helpMenu, &QMenu::aboutToShow, this, [this, helpModeAct]() {
            const QSignalBlocker b(helpModeAct);
            helpModeAct->setChecked(m_cockpitHelp && m_cockpitHelp->isActive());
        });
        helpMenu->addSeparator();
        auto *bugAct = helpMenu->addAction(tr("Report Bug / Feedback (GitHub) ↗"));
        bugAct->setObjectName(u"CockpitFeedbackBugAction"_qs);
        connect(bugAct, &QAction::triggered, this, []() {
            QDesktopServices::openUrl(MainWindow::feedbackBugReportUrl());
        });
        auto *ideaAct = helpMenu->addAction(tr("Share Idea or Layout (GitHub) ↗"));
        ideaAct->setObjectName(u"CockpitFeedbackIdeaAction"_qs);
        connect(ideaAct, &QAction::triggered, this, []() {
            QDesktopServices::openUrl(MainWindow::feedbackDiscussionsUrl());
        });
        auto *emailAct = helpMenu->addAction(tr("Email Idea (No GitHub) ↗"));
        emailAct->setObjectName(u"CockpitFeedbackEmailAction"_qs);
        connect(emailAct, &QAction::triggered, this, []() {
            QDesktopServices::openUrl(MainWindow::feedbackEmailUrl());
        });
        helpBtn->setMenu(helpMenu);
        helpBtn->setStyleSheet(u"QToolButton::menu-indicator { image: none; width: 0px; }"_qs);
    }

    // v2.8: Global window shortcut for Resizable Live Camera Shutter (default F9)
    if (auto *shutter = m_cockpitInspector->shutterPanel()) {
        m_shutterShortcut = new QShortcut(shutter->hotkey(), this);
        m_shutterShortcut->setContext(Qt::WindowShortcut);
        connect(m_shutterShortcut, &QShortcut::activated, this, [this]() {
            if (m_sortingCockpitMode && m_cockpitInspector)
                m_cockpitInspector->triggerShutterSnap();
        });
        connect(shutter, &CockpitShutterWidget::hotkeyChanged, this, [this](const QKeySequence &seq) {
            if (m_shutterShortcut)
                m_shutterShortcut->setKey(seq);
        });
    }

    // v2.8: ? Click-to-Explain In-App Help Mode + F1 / Shift+F1 shortcuts
    m_cockpitHelp = new CockpitHelpController(this, this);
    connect(m_cockpitTopBar, &CockpitTopBar::helpModeToggled, m_cockpitHelp, &CockpitHelpController::setActive);
    connect(m_cockpitTopBar, &CockpitTopBar::startTourRequested, m_cockpitHelp, &CockpitHelpController::startGuidedTour);
    connect(m_cockpitHelp, &CockpitHelpController::activeChanged, m_cockpitTopBar, &CockpitTopBar::setHelpModeActive);
    auto *f1Short = new QShortcut(QKeySequence(Qt::Key_F1), this);
    f1Short->setContext(Qt::WindowShortcut);
    connect(f1Short, &QShortcut::activated, this, [this]() {
        if (m_sortingCockpitMode && m_cockpitHelp)
            m_cockpitHelp->setActive(!m_cockpitHelp->isActive());
    });
    auto *sf1Short = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F1), this);
    sf1Short->setContext(Qt::WindowShortcut);
    connect(sf1Short, &QShortcut::activated, this, [this]() {
        if (m_sortingCockpitMode && m_cockpitHelp)
            m_cockpitHelp->setActive(!m_cockpitHelp->isActive());
    });

    centralLayout->addWidget(m_cockpitTopBar, 0);
    centralLayout->addWidget(m_cockpitMainWindow, 1);

    connect(m_drawerRail, &DrawerRailWidget::newDrawerRequested, this, [this]() {
        if (m_quickAddBar)
            m_quickAddBar->promptNewDrawer();
    });
    connect(m_drawerRail, &DrawerRailWidget::partDroppedOnDrawer, this,
            [this](const BrickLink::Item *item, const BrickLink::Color *color, const QString &drawerKey) {
                if (m_comesInDragDrop)
                    m_comesInDragDrop->addItemToDrawer(item, color, drawerKey);
            });
    connect(m_cockpitInspector, &CockpitInspectorWidget::catalogQuickAddRequested, this,
            [this](const BrickLink::Item *item, const BrickLink::Color *color) {
                if (m_comesInDragDrop)
                    m_comesInDragDrop->addItem(item, color);
            });
    connect(m_cockpitTopBar, &CockpitTopBar::quickAddToggled, this, [this](bool expanded) {
        setCockpitQuickAddExpanded(expanded);
    });
    auto *quickAddShortcut = new QShortcut(QKeySequence(u"Ctrl+K"_qs), centralContainer);
    connect(quickAddShortcut, &QShortcut::activated, this, [this]() {
        if (m_sortingCockpitMode)
            setCockpitQuickAddExpanded(!m_cockpitQuickAddExpanded);
    });
    connect(m_cockpitTopBar, &CockpitTopBar::inspectorToggled, this, [this](bool open) {
        m_cockpitInspectorVisible = open;
        if (m_sortingCockpitMode) {
            if (m_dockScanner)
                m_dockScanner->setVisible(open);
            if (m_dockViewer3D)
                m_dockViewer3D->setVisible(open);
            if (m_dockVariants)
                m_dockVariants->setVisible(open);
            clampToAvailableScreenGeometry();
        }
    });
    connect(m_cockpitTopBar, &CockpitTopBar::classicViewRequested, this, [this]() {
        setSortingCockpitMode(false);
    });
    connect(m_cockpitInspector, &CockpitInspectorWidget::connectPhoneRequested, this, [this]() {
#if defined(BS_HAS_PHONE_CAMERA)
        if (m_quickAddBar)
            m_quickAddBar->startPhoneCameraServer();
#endif
    });
    connect(m_cockpitInspector, &CockpitInspectorWidget::panelActivationRequested, this, [this](CockpitInspectorWidget::Tab tab) {
        if (!m_sortingCockpitMode)
            return;
        if (tab == CockpitInspectorWidget::TabAnalytics && m_dockAnalytics) {
            m_dockAnalytics->setVisible(true);
            m_dockAnalytics->raise();
        } else if (tab == CockpitInspectorWidget::TabCatalog && m_dockCatalog) {
            m_dockCatalog->setVisible(true);
            m_dockCatalog->raise();
        } else if (tab == CockpitInspectorWidget::TabScan) {
            if (m_dockScanner) { m_dockScanner->setVisible(true); m_dockScanner->raise(); }
            if (m_dockViewer3D) { m_dockViewer3D->setVisible(true); m_dockViewer3D->raise(); }
            if (m_dockVariants) { m_dockVariants->setVisible(true); m_dockVariants->raise(); }
        }
    });
    connect(m_cockpitInspector, &CockpitInspectorWidget::showInCatalogRequested, this, [this](const BrickLink::Item *item) {
        if (!item || !m_cockpitInspector || !m_cockpitInspector->catalogSidebar())
            return;
        if (m_dockCatalog) {
            m_dockCatalog->setVisible(true);
            m_dockCatalog->raise();
        }
        m_cockpitInspector->catalogSidebar()->jumpToItem(item);
    });
    if (m_quickAddBar && m_cockpitInspector->catalogSidebar()) {
        connect(m_quickAddBar, &QuickAddBar::partScanned, this,
                [this](const BrickLink::Item *item, const BrickLink::Color *color) {
            if (m_cockpitInspector && m_cockpitInspector->catalogSidebar())
                m_cockpitInspector->catalogSidebar()->notifyScannedPart(item, color);
        });
    }
    if (m_colorPickerWidget && m_cockpitInspector->catalogSidebar()) {
        auto *catSide = m_cockpitInspector->catalogSidebar();
        connect(m_colorPickerWidget, &CockpitColorPickerWidget::colorPicked, this,
                [catSide](const BrickLink::Color *color) {
            if (catSide && catSide->isColorSyncEnabled())
                catSide->setSelectedColor(color, true);
        });
        connect(catSide, &CatalogSidebarWidget::selectedColorChanged, this,
                [this, catSide](const BrickLink::Color *color) {
            if (!catSide->isColorSyncEnabled())
                return;
            if (color) {
                if (m_quickAddBar)
                    m_quickAddBar->selectColor(color);
                if (m_activeView)
                    m_activeView->noteRecentColor(color);
                if (m_colorPickerWidget)
                    m_colorPickerWidget->refreshSmartSections();
            }
        });
    }
    auto addEntriesToActiveView = [this](const QVector<CatalogSidebarModel::SetPartEntry> &entries,
                                         bool replaceSelectedSet,
                                         const BrickLink::Item *sourceSet) {
        if (!m_activeView || !m_activeView->model() || entries.isEmpty())
            return;
        auto *model = m_activeView->model();
        const bool drawerOn = Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool();
        const QString remarks = drawerOn ? m_activeView->activeDrawer() : QString();
        const auto cond = m_tableActionStrip ? m_tableActionStrip->stickyCondition() : BrickLink::Condition::Used;

        // Only ever replace a selected set lot: other lots of the same set are not ours to remove
        BrickLink::Lot *lotToRemove = nullptr;
        if (replaceSelectedSet && sourceSet) {
            const auto sel = m_activeView->selectedLots();
            for (auto *sl : sel) {
                if (sl && sl->item() == sourceSet) {
                    lotToRemove = sl;
                    break;
                }
            }
            if (!lotToRemove && m_quickAddBar)
                m_quickAddBar->showScanMessage(tr("%1 is not selected in the document — nothing was replaced")
                                                   .arg(QString::fromLatin1(sourceSet->id())));
        }
        const int multiplier = lotToRemove ? lotToRemove->quantity() : 1;
        if (multiplier <= 0) {
            if (m_quickAddBar)
                m_quickAddBar->showScanMessage(tr("The quantity of %1 is 0 — nothing to part out")
                                                   .arg(QString::fromLatin1(sourceSet->id())));
            return;
        }

        model->beginMacro(sourceSet
                              ? tr("Part out %1").arg(QString::fromLatin1(sourceSet->id()))
                              : tr("Add selected parts"));
        BrickLink::LotList toAdd;
        toAdd.reserve(entries.size());
        for (const auto &e : entries) {
            if (!e.item)
                continue;
            const auto *col = e.color ? e.color : e.item->defaultColor();
            auto *lot = new BrickLink::Lot(e.item, col);
            lot->setQuantity(std::max(1, e.quantity) * multiplier);
            lot->setCondition(cond);
            if (e.isExtra)
                lot->setStatus(BrickLink::Status::Extra);
            if (!remarks.isEmpty())
                lot->setRemarks(remarks);
            toAdd.append(lot);
        }
        if (!toAdd.isEmpty())
            model->addLots(std::move(toAdd), DocumentModel::AddLotMode::AddAsNew);
        if (lotToRemove)
            model->removeLot(lotToRemove);
        model->endMacro(tr("Added %1 lot(s)").arg(entries.size()));
    };

    auto quickAddWithQty = [this](const BrickLink::Item *item, const BrickLink::Color *color, int quantity) {
        if (!item || !m_activeView || !m_activeView->model())
            return;
        const bool drawerOn = Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool();
        const QString remarks = drawerOn ? m_activeView->activeDrawer() : QString();
        const auto cond = m_tableActionStrip ? m_tableActionStrip->stickyCondition() : BrickLink::Condition::Used;
        auto *lot = new BrickLink::Lot(item, color ? color : item->defaultColor());
        lot->setQuantity(std::max(1, quantity));
        lot->setCondition(cond);
        if (!remarks.isEmpty())
            lot->setRemarks(remarks);
        m_activeView->applyColorLockBeforeAdd(lot);
        m_activeView->model()->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
    };

    if (auto *catSide = m_cockpitInspector->catalogSidebar()) {
        connect(catSide, &CatalogSidebarWidget::itemQuickAddWithQtyRequested, this,
                [quickAddWithQty](const BrickLink::Item *item, const BrickLink::Color *color, int qty) {
            if (qty > 1)
                quickAddWithQty(item, color, qty);
        });
        connect(catSide, &CatalogSidebarWidget::addInventoryEntriesRequested, this, addEntriesToActiveView);
    }

    if (m_figRebuilderPanel) {
        connect(m_figRebuilderPanel, &CockpitFigRebuilderPanel::itemQuickAddRequested, this, quickAddWithQty);
    }
    if (m_setFigPanel) {
        connect(m_setFigPanel, &CockpitSetFigPanel::itemQuickAddRequested, this, quickAddWithQty);
        connect(m_setFigPanel, &CockpitSetFigPanel::addInventoryEntriesRequested, this, addEntriesToActiveView);
    }
    if (m_bottomShelf) {
        connect(m_bottomShelf, &CockpitBottomShelfWidget::itemQuickAddRequested, this, quickAddWithQty);
        connect(m_bottomShelf, &CockpitBottomShelfWidget::addInventoryEntriesRequested, this, addEntriesToActiveView);
        connect(m_bottomShelf, &CockpitBottomShelfWidget::variantSwapRequested, this,
                [this](BrickLink::Lot *lot, const BrickLink::Item *newItem) {
            if (!lot || !newItem || !m_activeView || !m_activeView->model())
                return;
            if (!m_activeView->model()->index(lot).isValid())
                return;
            BrickLink::Lot updated(*lot);
            updated.setItem(newItem);
            m_activeView->model()->changeLot(lot, updated);
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::drawerSelected, this, [this](const QString &drawerName) {
            if (m_activeView)
                m_activeView->setActiveDrawer(drawerName);
            if (m_quickAddBar)
                m_quickAddBar->setActiveDrawer(drawerName);
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::itemDroppedOnDrawer, this,
                [this](const BrickLink::Item *item, const BrickLink::Color *color, const QString &drawerName) {
            if (m_comesInDragDrop)
                m_comesInDragDrop->addItemToDrawer(item, color, drawerName);
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::colorPickedForLot, this,
                [this](BrickLink::Lot *lot, const BrickLink::Color *color) {
            if (m_activeView && lot && color)
                m_activeView->applyColorToLot(lot, color);
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::selectLotRequested, this, [this](BrickLink::Lot *lot) {
            if (!m_activeView || !m_activeView->model() || !lot)
                return;
            const QModelIndex idx = m_activeView->model()->index(lot);
            if (idx.isValid() && m_activeView->tableView())
                m_activeView->tableView()->selectRow(idx.row());
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::deleteLotRequested, this, [this](BrickLink::Lot *lot) {
            if (m_activeView && m_activeView->model() && lot && m_activeView->model()->index(lot).isValid())
                m_activeView->model()->removeLot(lot);
        });
        connect(m_bottomShelf, &CockpitBottomShelfWidget::undoRequested, this, []() {
            if (auto *a = ActionManager::inst()->qAction("edit_undo")) {
                if (a->isEnabled())
                    a->trigger();
            }
        });
    }

    connect(m_cockpitInspector, &CockpitInspectorWidget::showFullScannerRequested, this, [this]() {
        if (m_dockScanner) {
            m_dockScanner->setVisible(true);
            m_dockScanner->raise();
        }
    });
    connect(m_cockpitInspector, &CockpitInspectorWidget::recentScanRecorded, this,
            [this](const BrickLink::Item *item, const BrickLink::Color *color,
                   const QImage &photo, double confidence, BrickLink::Lot *lot) {
        if (m_bottomShelf)
            m_bottomShelf->recordRecentScan({ item, color, photo, confidence, lot });
    });

    if (m_quickAddBar) {
        connect(m_quickAddBar, &QuickAddBar::cameraScanRecorded, this,
                [this](const BrickLink::Item *item, const BrickLink::Color *color,
                       const QImage &photo, double confidence, BrickLink::Lot *lot) {
            if (m_bottomShelf)
                m_bottomShelf->recordRecentScan({ item, color, photo, confidence, lot });
        });
        connect(m_quickAddBar, &QuickAddBar::manualRecentAdded, this,
                [this](const BrickLink::Item *item, const BrickLink::Color *color) {
            if (m_bottomShelf)
                m_bottomShelf->recordManualRecent(item, color);
        });
    }

    connect(m_cockpitInspector, &CockpitInspectorWidget::openClassicCatalogRequested, this, [this]() {
        if (!m_add_dock || !m_add_dialog)
            return;
        m_add_dialog->attach(m_activeView);
        m_add_dock->setFloating(true);
        m_add_dock->resize(680, 520);
        m_add_dock->show();
        m_add_dock->raise();
        m_add_dock->activateWindow();
    });

    setCentralWidget(centralContainer);
    setActiveViewPane(vp);

    if (auto *qaAction = ActionManager::inst()->qAction("view_quickadd"))
        qaAction->setChecked(m_quickAddBarUserVisible);

    connect(qApp, &QApplication::focusChanged,
            this, [this](QWidget *, QWidget *now) {
        for ( ; now; now = now->parentWidget()) {
            if (auto vpl = qobject_cast<ViewPane *>(now)) {
                if (vpl->activeView()) {
                    if (m_goHome->isChecked())
                        goHome(false);
                    setActiveViewPane(vpl);
                    break;
                }
            }
        }
    });

    m_welcomeWidget = new WelcomeWidget(this);
    m_welcomeWidget->setAutoFillBackground(true);
}

void MainWindow::setActiveViewPane(ViewPane *newActive)
{
    if (m_activeViewPane == newActive)
        return;

    if (m_activeViewPane)
        m_activeViewPane->setActive(false);
    m_activeViewPane = newActive;
    if (m_activeViewPane)
        m_activeViewPane->setActive(true);
}

ViewPane *MainWindow::createViewPane(Document *activeDocument, QWidget *window)
{
    Q_ASSERT(window);

    auto vp = new ViewPane([this](Document *doc, QWidget *win) { return createViewPane(doc, win); },
                           activeDocument);

    vp->setFilterFavoritesModel(m_favoriteFilters);

    connect(vp, &ViewPane::viewActivated,
            this, [this, vp](View *view) {
        setActiveViewPane(vp);
        connectView(view);
    });

    m_allViewPanes.insert(window, vp);

    // QObject destroyed is too late, because ViewPane is just an QObject at this point then
    connect(vp, &ViewPane::beingDestroyed,
            this, [this, window, vp]() {

        // vp is just a QObject at this point!
        m_allViewPanes.remove(window, vp);

        if (m_activeViewPane == vp) {
            // try the current window first
            ViewPane *newActive = m_allViewPanes.value(window);

            if (!newActive) {
                // we need to find another pane to transfer the active state
                for (const auto &check : std::as_const(m_allViewPanes)) {
                    if (check != vp) {
                        newActive = check;
                        break;
                    }
                }
            }
            setActiveViewPane(newActive);
        }
    });

    setActiveViewPane(vp);
    return vp;
}

QDockWidget *MainWindow::createDock(QWidget *widget, const char *name)
{
    auto *dock = new QDockWidget(QString(), this);
    dock->setObjectName(QString::fromLatin1(name));
    dock->setFeatures(QDockWidget::DockWidgetClosable
                      | QDockWidget::DockWidgetMovable
                      | QDockWidget::DockWidgetFloatable);
    dock->setTitleBarWidget(new FancyDockTitleBar(dock));
    dock->setAllowedAreas(Qt::AllDockWidgetAreas);
    dock->setWidget(widget);
    m_dock_widgets.append(dock);
    return dock;
}

void MainWindow::goHome(bool home)
{
    if (home) {
        repositionHomeWidget();
        m_welcomeWidget->fadeIn();
        m_welcomeWidget->setFocus();
        connectView(nullptr);
    } else {
        m_welcomeWidget->fadeOut();
        if (View *v = m_activeViewPane ? m_activeViewPane->activeView() : nullptr) {
            v->setFocus();
            connectView(v);
        }
    }
    m_goHome->setIcon(QIcon::fromTheme(home ? u"go-previous"_qs : u"go-home"_qs));
    m_goHome->setChecked(home);
    m_goHome->setEnabled(DocumentList::inst()->count() > 0);
}

void MainWindow::repositionHomeWidget()
{
    QRect r = rect();
    if (menuBar() && menuBar()->isVisibleTo(this))
        r.setTop(r.top() + menuBar()->height());
    if (m_toolbar->isVisibleTo(this))
        r.setTop(r.top() + m_toolbar->height());

    m_welcomeWidget->setGeometry(r);
    m_welcomeWidget->raise();
}

void MainWindow::setupMenuBar()
{
    ActionManager *am = ActionManager::inst();

    auto *viewDocksMenu = am->qAction("view_docks")->menu();
    connect(viewDocksMenu, &QMenu::aboutToShow,
            this, [this, viewDocksMenu]() {
        viewDocksMenu->clear();
        for (QDockWidget *dock : std::as_const(m_dock_widgets))
            viewDocksMenu->addAction(dock->toggleViewAction());
    });

    setupMenu("document_import", {
                  "document_import_bl_inv",
                  "-",
                  "document_import_bl_store_inv",
                  "document_import_bl_order",
                  "document_import_bl_cart",
                  "document_import_bl_wanted",
                  "-",
                  "document_import_ldraw_model",
                  "document_import_bl_xml",
                  "document_import_csv",
              });

    setupMenu("document_export", {
                  "document_export_bl_xml",
                  "-",
                  "document_export_bl_xml_clip",
                  "document_export_bl_update_clip",
                  "document_export_bl_invreq_clip",
                  "document_export_bl_wantedlist_clip",
              });

    setupMenu("edit_status", {
                  "edit_status_include",
                  "edit_status_exclude",
                  "edit_status_extra",
                  "-",
                  "edit_status_toggle",
              });

    setupMenu("edit_cond", {
                  "edit_cond_new",
                  "edit_cond_used",
                  "-",
                  "edit_subcond_none",
                  "edit_subcond_sealed",
                  "edit_subcond_complete",
                  "edit_subcond_incomplete",
              });

    setupMenu("edit_qty", {
                  "edit_qty_set",
                  "edit_qty_multiply",
                  "edit_qty_divide",
              });

    setupMenu("edit_price", {
                  "edit_price_set",
                  "edit_price_inc_dec",
                  "edit_price_to_priceguide",
                  "edit_price_round",
                  "-",
                  "edit_tierprice_relative",
              });

    setupMenu("edit_cost", {
                  "edit_cost_set",
                  "edit_cost_inc_dec",
                  "edit_cost_round",
                  "edit_cost_spread_price",
                  "edit_cost_spread_weight",
              });

    setupMenu("edit_comment", {
                  "edit_comment_set",
                  "edit_comment_clear",
                  "-",
                  "edit_comment_add",
                  "edit_comment_rem",
              });

    setupMenu("edit_remark", {
                  "edit_remark_set",
                  "edit_remark_clear",
                  "-",
                  "edit_remark_add",
                  "edit_remark_rem",
              });

    setupMenu("edit_retain", {
                  "edit_retain_yes",
                  "edit_retain_no",
                  "-",
                  "edit_retain_toggle",
              });

    setupMenu("edit_stockroom", {
                  "edit_stockroom_no",
                  "edit_stockroom_a",
                  "edit_stockroom_b",
                  "edit_stockroom_c",
              });

    setupMenu("edit_marker", {
                  "edit_marker_text",
                  "edit_marker_color",
                  "-",
                  "edit_marker_clear",
              });

    setupMenu("menu_file", {
                  "document_new",
                  "document_open",
                  "document_open_recent",
                  "-",
                  "document_save",
                  "document_save_as",
                  "document_save_all",
                  "-",
                  "document_import",
                  "document_export",
                            "-",
                  "document_print",
                  //#if !defined(Q_OS_MACOS)
                  "document_print_pdf",
                  //#endif
                  "-",
                  "document_close",
                  "-",
                  "application_exit"
              });

    setupMenu("menu_edit", {
                  "edit_undo",
                  "edit_redo",
                  "-",
                  "edit_cut",
                  "edit_copy",
                  "edit_paste",
                  "edit_paste_silent",
                  "edit_duplicate",
                  "edit_delete",
                  "-",
                  "edit_select_all",
                  "edit_select_none",
                  "-",
                  "edit_additems",
                  "edit_multipart_scan",
                  "edit_subtractitems",
                  "edit_mergeitems",
                  "edit_partoutitems",
                  "-",
                  "edit_item",
                  "edit_color",
                  "edit_status",
                  "edit_cond",
                  "edit_qty",
                  "edit_price",
                  "edit_cost",
                  "edit_bulk",
                  "edit_sale",
                  "edit_comment",
                  "edit_remark",
                  "edit_retain",
                  "edit_stockroom",
                  "edit_reserved",
                  "edit_marker",
                  "-",
                  "edit_copy_fields",
                  "-",
                  "bricklink_catalog",
                  "bricklink_priceguide",
                  "bricklink_lotsforsale",
                  "bricklink_myinventory"
              });

    setupMenu("menu_view", {
                  "view_sorting_cockpit",
                  "-",
                  "view_toolbar",
                  "view_docks",
                  "view_quickadd",
                  "-",
                  "view_fullscreen",
                  "-",
                  "view_row_height_inc",
                  "view_row_height_dec",
                  "view_row_height_reset",
                  "-",
                  "view_show_input_errors",
                  "view_goto_next_input_error",
                  "-",
                  "view_show_diff_indicators",
                  "view_reset_diff_mode",
                  "view_goto_next_diff",
                  "-",
                  "view_filter",
                  "-",
                  "view_column_layout_save",
                  "view_column_layout_manage",
                  "view_column_layout_load"
              });

    m_extrasMenu = setupMenu("menu_extras", {
                                 "update_database",
                                 "-",
                                 "configure",
                                 "3d_settings",
                                 "-",
                                 "developer_console",
                                 "-",
                                 "-scripts-start",
                                 "-scripts-end",
                                 "reload_scripts",
                             });
    setupMenu("menu_help", {
                  "help_extensions",
                  "-",
                  "check_for_updates",
                  "-",
                  "help_reportbug",
                  "help_announcements",
                  "help_releasenotes",
                  "-",
                  "help_systeminfo",
#if !defined(Q_OS_MACOS) // this should be collapsed, but isn't
                  "-",
#endif
                  "help_about"
              });

    auto loadColumnLayoutMenuAction = am->qAction("view_column_layout_load");
    m_loadColumnLayoutMenu = new LoadColumnLayoutMenuAdapter(loadColumnLayoutMenuAction->menu());

    menuBar()->addAction(am->qAction("menu_file"));
    menuBar()->addAction(am->qAction("menu_edit"));

    menuBar()->addAction(am->qAction("menu_view"));
    menuBar()->addAction(am->qAction("menu_extras"));

    auto windowMenuAction = am->qAction("menu_window");
    (void) new WindowMenuAdapter(this, windowMenuAction->menu(), true);
    menuBar()->addAction(windowMenuAction);

    menuBar()->addAction(am->qAction("menu_help"));
}

bool MainWindow::setupToolBar()
{
    if (!m_toolbar)
        return false;
    m_toolbar->clear();

    QStringList actionNames = toolBarActionNames();
    if (actionNames.isEmpty())
        actionNames = defaultToolBarActionNames();

    if (!actionNames.contains(u"view_sorting_cockpit"_qs))
        actionNames.append(u"view_sorting_cockpit"_qs);
    actionNames = QStringList { u"go_home"_qs, u"-"_qs } + actionNames
            + QStringList { u"<>"_qs, u"widget_mcp_status"_qs, u"widget_progress"_qs, u"|"_qs };

    for (const QString &an : std::as_const(actionNames)) {
        if (an == u"-") {
            m_toolbar->addSeparator()->setObjectName(an);
        } else if (an == u"|") {
            auto *spacer = new QWidget();
            spacer->setObjectName(an);
            int sp = 2 * style()->pixelMetric(QStyle::PM_ToolBarSeparatorExtent);
            spacer->setFixedSize(sp, sp);
            m_toolbar->addWidget(spacer);
        } else if (an == u"<>") {
            auto *spacer = new QWidget();
            spacer->setObjectName(an);
            int sp = 2 * style()->pixelMetric(QStyle::PM_ToolBarSeparatorExtent);
            spacer->setMinimumSize(sp, sp);
            spacer->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
            m_toolbar->addWidget(spacer);
        } else if (an == u"edit_filter_focus") {
            // the old filter control - ignore
        } else if (an == u"widget_mcp_status") {
#if defined(BS_MCP_SERVER)
            m_toolbar->addAction(m_mcpStatusAction);
#endif
        } else if (an == u"widget_progress") {
            m_toolbar->addAction(m_progressAction);
        } else if (QAction *a = ActionManager::inst()->qAction(an.toLatin1().constData())) {
            m_toolbar->addAction(a);

            // workaround for Qt bug: can't set the popup mode on a QAction
            QToolButton *tb;
            if (a->menu() && (tb = qobject_cast<QToolButton *>(m_toolbar->widgetForAction(a))))
                tb->setPopupMode(QToolButton::InstantPopup);
        } else {
            qWarning() << "Couldn't find action" << an;
        }
    }
    return true;
}

void MainWindow::setupDockWidgets()
{
    // vvv increase DockStateVersion if you change the dock/toolbar setup

    setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
    setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);

    setDockOptions(AnimatedDocks | AllowNestedDocks | AllowTabbedDocks);

    auto dockInfo = createDock(new TaskInfoWidget(this), "dock_info");
    auto dockOpen = createDock(new TaskOpenDocumentsWidget(this), "dock_opendocuments");
    auto dockRecent = createDock(new TaskRecentDocumentsWidget(this), "dock_recentdocuments");
    auto dockInventory = createDock(new TaskInventoryWidget(this), "dock_appearsin");
    auto dockPriceGuide = createDock(new TaskPriceGuideWidget(this), "dock_priceguide");

    addDockWidget(Qt::LeftDockWidgetArea, dockInfo);
    addDockWidget(Qt::LeftDockWidgetArea, dockOpen);
    addDockWidget(Qt::LeftDockWidgetArea, dockRecent);
    addDockWidget(Qt::LeftDockWidgetArea, dockInventory);
    addDockWidget(Qt::LeftDockWidgetArea, dockPriceGuide);
    tabifyDockWidget(dockRecent, dockOpen);
    tabifyDockWidget(dockOpen, dockInfo);
    tabifyDockWidget(dockInventory, dockPriceGuide);

    m_add_dialog = new AddItemDialog(this, Qt::Widget);
    m_add_dialog->setObjectName(u"additems"_qs);
    m_add_dock = createDock(m_add_dialog, "dock_additems");
    addDockWidget(Qt::RightDockWidgetArea, m_add_dock);
    m_add_dialog->setDockedMode(true);
    m_add_dialog->setDockOrientation(Qt::Vertical);
    m_add_dock->hide();

    connect(m_add_dock, &QDockWidget::topLevelChanged, this, [this](bool floating) {
        if (m_add_dialog)
            m_add_dialog->setDockedMode(!floating);
    });
    connect(m_add_dock, &QDockWidget::dockLocationChanged, this, [this](Qt::DockWidgetArea area) {
        if (!m_add_dialog)
            return;
        const bool isHorizontalStrip = (area == Qt::BottomDockWidgetArea || area == Qt::TopDockWidgetArea);
        m_add_dialog->setDockOrientation(isHorizontalStrip ? Qt::Horizontal : Qt::Vertical);
    });
    connect(m_add_dock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible && m_add_dialog)
            m_add_dialog->attach(m_activeView);
    });

    m_multipart_dialog = new MultiPartScannerDialog(this, Qt::Widget);
    m_multipart_dialog->setObjectName(u"multipartscanner"_qs);
    m_multipart_dock = createDock(m_multipart_dialog, "dock_multipartscan");
    addDockWidget(Qt::RightDockWidgetArea, m_multipart_dock);
    tabifyDockWidget(m_add_dock, m_multipart_dock);
    m_multipart_dialog->setDockedMode(true);
    m_multipart_dialog->setDockOrientation(Qt::Vertical);
    m_multipart_dock->hide();

    connect(m_multipart_dock, &QDockWidget::topLevelChanged, this, [this](bool floating) {
        if (!m_multipart_dialog)
            return;
        m_multipart_dialog->setDockedMode(!floating);
        if (floating)
            m_multipart_dialog->setDockOrientation(Qt::Horizontal);
    });
    connect(m_multipart_dock, &QDockWidget::dockLocationChanged, this, [this](Qt::DockWidgetArea area) {
        if (!m_multipart_dialog)
            return;
        const bool isHorizontalStrip = (area == Qt::BottomDockWidgetArea || area == Qt::TopDockWidgetArea);
        m_multipart_dialog->setDockOrientation(isHorizontalStrip ? Qt::Horizontal : Qt::Vertical);
    });
    connect(m_multipart_dock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible && m_multipart_dialog)
            m_multipart_dialog->attach(m_activeView);
    });
}

QMenu *MainWindow::setupMenu(const QByteArray &name, const QVector<QByteArray> &a_names)
{
    if (a_names.isEmpty())
        return nullptr;

    QAction *menuAction = ActionManager::inst()->qAction(name);
    QMenu *menu = menuAction ? menuAction->menu() : nullptr;
    if (!menuAction || !menu)
        return nullptr;

    for (const QByteArray &an : a_names) {
        if (an.startsWith("-")) {
            auto *a = menu->addSeparator();
            if (an.length() > 1)
                a->setObjectName(QString::fromLatin1(an.mid(1)));
        } else if (QAction *a = ActionManager::inst()->qAction(an.constData())) {
            menu->addAction(a);
        } else  {
            qWarning("Couldn't find action '%s' when creating menu '%s'",
                     an.constData(), name.constData());
        }
    }
    return menu;
}

void MainWindow::createActions()
{
    ActionManager *am = ActionManager::inst();

    am->createAll([this](const ActionManager::Action *aa) -> QAction * {
        if (aa->isRecentFiles()) {
            return (new RecentMenu(this))->menuAction();
        } else if (aa->isMenu()) {
            auto m = new QMenu(this);
            return m->menuAction();
        } else if (aa->isUndo()) {
            return UndoAction::create(UndoAction::Undo, Application::inst()->undoGroup(), this);
        } else if (aa->isRedo()) {
            return UndoAction::create(UndoAction::Redo, Application::inst()->undoGroup(), this);
        } else if (aa->name() == QByteArray("view_toolbar")) {
            return m_toolbar->toggleViewAction();
        } else {
            return new QAction(this);
        }
    });

    ActionManager::ActionTable actionTable = {
        { "go_home", [this](bool b) { goHome(b); } },
        { "document_save_all", [this](bool) -> QCoro::Task<> {
             // this is a member function because of GCC-10 bug #96517
             co_await saveAllDocuments();
        } },
        { "document_import_bl_inv", [this](bool) {
              if (!m_importinventory_dialog)
                  m_importinventory_dialog = new ImportInventoryDialog(this);
              m_importinventory_dialog->show();
          } },
        { "document_import_bl_order", [this](bool) {
              if (!m_importorder_dialog)
                  m_importorder_dialog = new ImportOrderDialog(this);
              m_importorder_dialog->show();
          } },
        { "document_import_bl_cart", [this](bool) -> QCoro::Task<> {
              if (!co_await Application::inst()->checkBrickLinkLogin())
                  co_return;

              if (!m_importcart_dialog)
                  m_importcart_dialog = new ImportCartDialog(this);
              m_importcart_dialog->show();
          } },
        { "document_import_bl_wanted", [this](bool) -> QCoro::Task<> {
              if (!co_await Application::inst()->checkBrickLinkLogin())
                  co_return;

              if (!m_importwanted_dialog)
                  m_importwanted_dialog = new ImportWantedListDialog(this);
              m_importwanted_dialog->show();
          } },
        { "document_import_csv", [this](bool) -> QCoro::Task<> {
              static const QList<QPair<QString, QStringList>> filters = {
                  { tr("CSV / Text files"), { u"csv"_qs, u"tsv"_qs, u"txt"_qs } }
              };
              auto fn = co_await UIHelpers::getOpenFileName(filters, tr("Import File"));
              if (!fn)
                  co_return;

              CsvImportDialog dlg(*fn, this);
              if (dlg.exec() != QDialog::Accepted)
                  co_return;

              QString error;
              try {
                  DocumentIO::loadCSV(dlg.fileName(), dlg.mapping(), dlg.delimiter(),
                                      dlg.quote(), dlg.encoding(), dlg.options());
              } catch (const Exception &e) {
                  error = e.errorString(); // co_await is not allowed inside a catch handler
              }
              if (!error.isEmpty())
                  co_await UIHelpers::warning(error);
          } },
        { "application_exit", [this](bool) { close(); } },
        { "edit_additems", [this](bool) {
              showAddItemDialog();
          } },
        { "edit_multipart_scan", [this](bool) {
              showMultiPartScannerDialog();
          } },
        { "view_quickadd", [this](bool show) {
              m_quickAddBarUserVisible = show;
              Config::inst()->setValue(u"MainWindow/QuickAddBar/Visible"_qs, show);
              if (m_quickAddBar) {
                  const bool hasDoc = (m_activeView != nullptr);
                  if (m_sortingCockpitMode)
                      setCockpitQuickAddExpanded(show);
                  else
                      m_quickAddBar->setVisible(show && hasDoc);
                  if (show && hasDoc)
                      m_quickAddBar->focusSearch();
              }
          } },
        { "view_sorting_cockpit", [this](bool enabled) {
              setSortingCockpitMode(enabled);
          } },
        { "quickadd_confirm", [this](bool) {
              if (m_quickAddBar && m_activeView)
                  m_quickAddBar->addCurrentItem();
          } },
        { "quickadd_next_match", [this](bool) {
              if (m_quickAddBar && m_activeView)
                  m_quickAddBar->cycleNextMatch();
          } },
        { "quickadd_new_drawer", [this](bool) {
              if (m_quickAddBar && m_activeView)
                  m_quickAddBar->promptNewDrawer();
          } },
        { "view_fullscreen", [this](bool fullScreen) {
              setWindowState(windowState().setFlag(Qt::WindowFullScreen, fullScreen));
          } },
        { "view_row_height_inc", [](bool) {
              // round up to 10% and add 10%
              Config::inst()->setRowHeightPercent((((Config::inst()->rowHeightPercent() + 5) / 10) + 1) * 10);
          } },
        { "view_row_height_dec", [](bool) {
              // round down to 10% and subtract 10%
              Config::inst()->setRowHeightPercent((((Config::inst()->rowHeightPercent()) / 10) - 1) * 10);
          } },
        { "view_row_height_reset", [](bool) {
              Config::inst()->setRowHeightPercent(100);
          } },
        { "update_database", [](bool) { Application::inst()->updateDatabase(); } },
        { "help_about", [this](bool) {
              auto *dlg = new AboutDialog(this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->setAttribute(Qt::WA_DeleteOnClose);
              dlg->show();
          } },
        { "help_systeminfo", [this](bool) {
              auto *dlg = new SystemInfoDialog(this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->setAttribute(Qt::WA_DeleteOnClose);
              dlg->show();
          } },
        { "check_for_updates", [](bool) { CheckForUpdates::inst()->check(false /*not silent*/); } },
        { "view_filter", [this](bool) {
              if (m_activeViewPane)
                  m_activeViewPane->focusFilter();
          } },
        { "view_column_layout_manage", [this](bool) {
              auto *dlg = new ManageColumnLayoutsDialog(this);
              dlg->setWindowModality(Qt::ApplicationModal);
              dlg->setAttribute(Qt::WA_DeleteOnClose);
              dlg->show();
          } },
        { "reload_scripts", [](bool) { ScriptManager::inst()->reload(); } },
    };

    am->connectActionTable(actionTable);

    m_goHome = am->qAction("go_home");
    m_goHome->setEnabled(false);
    am->qAction("edit_additems")->setShortcutContext(Qt::ApplicationShortcut);

    m_progress = new ProgressCircle();
    m_progress->setIcon(QIcon(u":/assets/generated-app-icons/brickstore.png"_qs));
    m_progress->setColor({ 0x4b, 0xa2, 0xd8 });

    connect(m_progress, &ProgressCircle::cancelAll,
            BrickLink::core(), &BrickLink::Core::cancelTransfers);

    m_progressAction = new QWidgetAction(this);
    m_progressAction->setDefaultWidget(m_progress);

#if defined(BS_MCP_SERVER)
    m_mcpStatusAction = new QAction(this);
    m_mcpStatusAction->setIcon(QIcon(u":/assets/icons/preferences/ai.png"_qs));
    m_mcpStatusAction->setText(tr("MCP Server"));
    connect(m_mcpStatusAction, &QAction::triggered,
            this, [this]() { showSettings(u"ai"_qs); });

    auto updateMcpStatus = [this](quint16 port) {
        m_mcpStatusAction->setVisible(port != 0);
        m_mcpStatusAction->setToolTip(tr("The MCP server is listening on port %1").arg(port));
    };
    connect(Application::inst(), &Application::mcpServerStateChanged,
            this, updateMcpStatus);
    updateMcpStatus(Application::inst()->mcpServerPort());
#endif
}

QList<QAction *> MainWindow::contextMenuActions() const
{
    static const std::array contextActions =  {
        "edit_cut",
        "edit_copy",
        "edit_paste",
        "edit_paste_silent",
        "edit_duplicate",
        "edit_delete",
        "-",
        "edit_select_all",
        "edit_select_none",
        "-",
        "edit_filter_from_selection",
        "-",
        "edit_mergeitems",
        "edit_partoutitems",
        "-",
        "bricklink_catalog",
        "bricklink_priceguide",
        "bricklink_lotsforsale",
        "bricklink_myinventory"
    };
    static QList<QAction *> actions;
    if (actions.isEmpty()) {
        actions.reserve(contextActions.size());
        for (const auto &an : contextActions)
            actions << ((an == QByteArray("-")) ? nullptr : ActionManager::inst()->qAction(an));
    }

    QList<QAction *> result = actions;
    if (!m_extensionContextActions.isEmpty()) {
        result.append(nullptr);
        result.append(m_extensionContextActions);
    }

    return result;
}

QStringList MainWindow::toolBarActionNames() const
{
    const QStringList actionNames = Config::inst()->toolBarActions();
    return actionNames.isEmpty() ? defaultToolBarActionNames() : actionNames;
}

QStringList MainWindow::defaultToolBarActionNames() const
{
    static const QStringList actionNames = {
        u"document_new"_qs,
        u"document_open"_qs,
        u"document_save"_qs,
        u"document_print"_qs,
        u"-"_qs,
        u"document_import"_qs,
        u"document_export"_qs,
        u"-"_qs,
        u"edit_undo"_qs,
        u"edit_redo"_qs,
        u"-"_qs,
        u"edit_cut"_qs,
        u"edit_copy"_qs,
        u"edit_paste"_qs,
        u"edit_delete"_qs,
        u"-"_qs,
        u"edit_additems"_qs,
        u"edit_multipart_scan"_qs,
        u"edit_subtractitems"_qs,
        u"edit_mergeitems"_qs,
        u"edit_partoutitems"_qs,
        u"-"_qs,
        u"edit_price_to_priceguide"_qs,
        u"edit_price_inc_dec"_qs,
        u"-"_qs,
        u"view_column_layout_load"_qs,
        u"-"_qs,
        u"view_sorting_cockpit"_qs,
    };
    return actionNames;
}

QDockWidget *MainWindow::cockpitDock(const QString &objectName) const
{
    for (QDockWidget *d : m_cockpitDocks) {
        if (d && d->objectName() == objectName)
            return d;
    }
    return nullptr;
}

void MainWindow::setCockpitQuickAddExpanded(bool expanded)
{
    m_cockpitQuickAddExpanded = expanded;
    if (m_cockpitTopBar)
        m_cockpitTopBar->setQuickAddExpanded(expanded);
    if (m_quickAddBar && m_sortingCockpitMode) {
        const bool hasDoc = (m_activeView != nullptr);
        m_quickAddBar->setVisible(hasDoc && expanded);
        if (expanded && hasDoc)
            m_quickAddBar->focusSearch();
    }
}

void MainWindow::updateCockpitDockOrientation(QDockWidget *dock)
{
    if (!dock || !m_cockpitMainWindow)
        return;
    bool horiz = false;
    if (dock->isFloating()) {
        horiz = (dock->width() > int(dock->height() * 1.45) && dock->width() >= 420);
    } else {
        const auto area = m_cockpitMainWindow->dockWidgetArea(dock);
        horiz = (area == Qt::TopDockWidgetArea || area == Qt::BottomDockWidgetArea);
    }
    if (dock == m_dockCatalog && m_cockpitInspector && m_cockpitInspector->catalogSidebar())
        m_cockpitInspector->catalogSidebar()->updateScrollModeForSize();
    else if (dock == m_dockColors && m_colorPickerWidget)
        m_colorPickerWidget->setHorizontalMode(horiz);
    else if (dock == m_dockDrawers && m_drawerRail)
        m_drawerRail->setHorizontalMode(horiz);
    else if (dock == m_dockScanner && m_cockpitInspector)
        m_cockpitInspector->setScannerHorizontalMode(horiz);
    else if (dock == m_dockVariants && m_cockpitInspector)
        m_cockpitInspector->setVariantsHorizontalMode(horiz);
}

void MainWindow::rebuildCockpitLayoutsMenu()
{
    if (!m_cockpitLayoutsMenu)
        return;
    m_cockpitLayoutsMenu->clear();

    auto addPreset = [this](const QString &label, const QString &objName, CockpitLayoutPreset p) {
        auto *act = m_cockpitLayoutsMenu->addAction(label);
        act->setObjectName(objName);
        connect(act, &QAction::triggered, this, [this, p]() { applyCockpitLayoutPreset(p); });
        return act;
    };

    addPreset(tr("1. Eyes-Off Phone Sorting (Minimal)"),   u"CockpitLayoutPreset_PhoneSortingMinimal"_qs,  CockpitLayoutPreset::PhoneSortingMinimal);
    addPreset(tr("2. Desk Webcam & Catalog"),              u"CockpitLayoutPreset_DeskWebcamCatalog"_qs,    CockpitLayoutPreset::DeskWebcamCatalog);
    addPreset(tr("3. Part-Out & Color Cleanup"),           u"CockpitLayoutPreset_PartOutColorCleanup"_qs,  CockpitLayoutPreset::PartOutColorCleanup);
    addPreset(tr("4. Flat Catalog (No Drawers)"),          u"CockpitLayoutPreset_FlatCatalogNoDrawers"_qs, CockpitLayoutPreset::FlatCatalogNoDrawers);
    addPreset(tr("5. Wide Visual Catalog (Bottom Shelf)"), u"CockpitLayoutPreset_WideVisualCatalog"_qs,    CockpitLayoutPreset::WideVisualCatalog);
    addPreset(tr("6. Bottom Shelf Studio"),                u"CockpitLayoutPreset_BottomShelfStudio"_qs,    CockpitLayoutPreset::BottomShelfStudio);

    m_cockpitLayoutsMenu->addSeparator();
    auto *presetFast = m_cockpitLayoutsMenu->addAction(tr("Preset: Fast Sort"));
    auto *presetCompact = m_cockpitLayoutsMenu->addAction(tr("Preset: Compact / Split-Screen"));
    auto *presetFull = m_cockpitLayoutsMenu->addAction(tr("Preset: Full"));
    connect(presetFast, &QAction::triggered, this, [this]() { applyCockpitLayoutPreset(CockpitLayoutPreset::FastSort); });
    connect(presetCompact, &QAction::triggered, this, [this]() { applyCockpitLayoutPreset(CockpitLayoutPreset::CompactSplit); });
    connect(presetFull, &QAction::triggered, this, [this]() { applyCockpitLayoutPreset(CockpitLayoutPreset::Full); });

    m_cockpitLayoutsMenu->addSeparator();
    auto *saveMine = m_cockpitLayoutsMenu->addAction(tr("Save My Layout"));
    connect(saveMine, &QAction::triggered, this, &MainWindow::saveCustomCockpitLayout);
    auto *restoreMine = m_cockpitLayoutsMenu->addAction(tr("Restore My Layout"));
    connect(restoreMine, &QAction::triggered, this, &MainWindow::restoreCustomCockpitLayout);

    auto *saveAct = m_cockpitLayoutsMenu->addAction(tr("Save Current Layout…"));
    saveAct->setObjectName(u"CockpitLayoutSaveAction"_qs);
    connect(saveAct, &QAction::triggered, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save Sorting Cockpit Layout"),
                                                   tr("Layout name:"), QLineEdit::Normal, {}, &ok).trimmed();
        if (ok && !name.isEmpty())
            saveNamedCockpitLayout(name);
    });

    const QStringList saved = savedCockpitLayoutNames();
    if (!saved.isEmpty()) {
        m_cockpitLayoutsMenu->addSeparator();
        for (const QString &nm : saved) {
            auto *act = m_cockpitLayoutsMenu->addAction(nm);
            act->setObjectName(u"CockpitSavedLayout_"_qs + nm);
            connect(act, &QAction::triggered, this, [this, nm]() { applyNamedCockpitLayout(nm); });
        }
        auto *delMenu = m_cockpitLayoutsMenu->addMenu(tr("Delete Saved Layout"));
        for (const QString &nm : saved) {
            auto *da = delMenu->addAction(nm);
            connect(da, &QAction::triggered, this, [this, nm]() { deleteNamedCockpitLayout(nm); });
        }
    }

    m_cockpitLayoutsMenu->addSeparator();
    auto *exportFileAct = m_cockpitLayoutsMenu->addAction(tr("Export Layout to File…"));
    exportFileAct->setObjectName(u"CockpitLayoutExportFileAction"_qs);
    connect(exportFileAct, &QAction::triggered, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Export Layout"),
                                                   tr("Layout name:"), QLineEdit::Normal,
                                                   tr("My Sorting Layout"), &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Export Sorting Cockpit Layout"),
            name.toLower().replace(u' ', u'-') + u".bslayout.json"_qs,
            tr("BrickStore Layout (*.bslayout.json);;JSON (*.json)"));
        if (path.isEmpty())
            return;
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(exportCockpitLayoutJson(name));
            f.close();
            if (statusBar())
                statusBar()->showMessage(tr("Exported layout to %1").arg(path), 3500);
        } else {
            QMessageBox::warning(this, tr("Export Failed"),
                                 tr("Could not write layout file: %1").arg(f.errorString()));
        }
    });

    auto *copyCodeAct = m_cockpitLayoutsMenu->addAction(tr("Copy Layout Code"));
    copyCodeAct->setObjectName(u"CockpitLayoutCopyCodeAction"_qs);
    connect(copyCodeAct, &QAction::triggered, this, [this]() {
        const QByteArray json = exportCockpitLayoutJson(tr("My Sorting Layout"));
        if (auto *cb = QApplication::clipboard())
            cb->setText(QString::fromUtf8(json));
        if (statusBar())
            statusBar()->showMessage(tr("Copied portable .bslayout.json code to clipboard!"), 3500);
    });

    auto *importFileAct = m_cockpitLayoutsMenu->addAction(tr("Import Layout from File…"));
    importFileAct->setObjectName(u"CockpitLayoutImportFileAction"_qs);
    connect(importFileAct, &QAction::triggered, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Import Sorting Cockpit Layout"), {},
            tr("BrickStore Layout (*.bslayout.json *.json)"));
        if (path.isEmpty())
            return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, tr("Import Failed"),
                                 tr("Could not open layout file: %1").arg(f.errorString()));
            return;
        }
        QString err;
        if (!importCockpitLayoutJson(f.readAll(), &err, true)) {
            QMessageBox::warning(this, tr("Invalid Layout File"), err);
        } else if (statusBar()) {
            statusBar()->showMessage(tr("Imported layout from %1").arg(path), 3500);
        }
    });

    auto *pasteCodeAct = m_cockpitLayoutsMenu->addAction(tr("Paste Layout Code…"));
    pasteCodeAct->setObjectName(u"CockpitLayoutPasteCodeAction"_qs);
    connect(pasteCodeAct, &QAction::triggered, this, [this]() {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Paste Portable Layout Code (.bslayout.json)"));
        dlg.resize(520, 340);
        auto *lay = new QVBoxLayout(&dlg);
        lay->addWidget(new QLabel(tr("Paste a .bslayout.json snippet from a friend or the Great Brick Lab Layout Studio:"), &dlg));
        auto *edit = new QPlainTextEdit(&dlg);
        edit->setPlaceholderText(u"{ \"schemaVersion\": 1, \"name\": \"...\", \"docks\": { ... } }"_qs);
        if (auto *cb = QApplication::clipboard()) {
            const QString clip = cb->text().trimmed();
            if (clip.startsWith(u'{') && clip.contains(u"schemaVersion"_qs))
                edit->setPlainText(clip);
        }
        lay->addWidget(edit, 1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        bb->button(QDialogButtonBox::Ok)->setText(tr("Apply && Save Layout"));
        connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        lay->addWidget(bb);
        if (dlg.exec() == QDialog::Accepted) {
            QString err;
            if (!importCockpitLayoutJson(edit->toPlainText().toUtf8(), &err, true)) {
                QMessageBox::warning(this, tr("Invalid Layout Code"), err);
            } else if (statusBar()) {
                statusBar()->showMessage(tr("Applied pasted layout!"), 3500);
            }
        }
    });

    auto *hubAct = m_cockpitLayoutsMenu->addAction(tr("Browse && Share Layouts Online ↗"));
    hubAct->setObjectName(u"CockpitLayoutBrowseOnlineAction"_qs);
    connect(hubAct, &QAction::triggered, this, []() {
        QDesktopServices::openUrl(MainWindow::layoutsHubUrl());
    });

}

QUrl MainWindow::feedbackBugReportUrl()
{
    QUrl url(u"https://github.com/GreatBrickLab/brickstore/issues/new"_qs);
    QUrlQuery q;
    q.addQueryItem(u"template"_qs, u"bug_report.yml"_qs);
    q.addQueryItem(u"title"_qs, u"[v2.9 Bug] "_qs);
    q.addQueryItem(u"version"_qs, u"Sorting Cockpit v2.9"_qs);
    q.addQueryItem(u"os"_qs, QSysInfo::prettyProductName() + u" ("_qs + QSysInfo::currentCpuArchitecture() + u")"_qs);
    url.setQuery(q);
    return url;
}

QUrl MainWindow::feedbackDiscussionsUrl()
{
    return QUrl(u"https://github.com/GreatBrickLab/brickstore/discussions"_qs);
}

QString MainWindow::feedbackEmailAddress()
{
    return u"chrisjames+brickstore@mail.grokbot.com"_qs;
}

QUrl MainWindow::feedbackEmailUrl()
{
    QUrl url(u"mailto:"_qs + feedbackEmailAddress());
    QUrlQuery q;
    q.addQueryItem(u"subject"_qs, u"BrickStore Sorting Cockpit Idea (v2.9)"_qs);
    url.setQuery(q);
    return url;
}

QUrl MainWindow::layoutsHubUrl()
{
    return QUrl(u"https://greatbricklab.github.io/brickstore/hub/"_qs);
}

QString MainWindow::bottomShelfModeKey() const
{
    if (!m_bottomShelf)
        return u"set_fig"_qs;
    switch (m_bottomShelf->mode()) {
    case CockpitBottomShelfWidget::ModeSetFig:       return u"set_fig"_qs;
    case CockpitBottomShelfWidget::ModeFigRebuilder: return u"fig_rebuilder"_qs;
    case CockpitBottomShelfWidget::ModeVariants:     return u"variants"_qs;
    case CockpitBottomShelfWidget::ModeRecentScans:  return u"recent_scans"_qs;
    case CockpitBottomShelfWidget::ModeDrawers:      return u"drawers"_qs;
    case CockpitBottomShelfWidget::ModeColors:       return u"colors"_qs;
    }
    return u"set_fig"_qs;
}

void MainWindow::setBottomShelfModeByKey(const QString &key)
{
    if (!m_bottomShelf)
        return;
    const QString k = key.trimmed().toLower();
    if (k == u"fig_rebuilder"_qs)
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeFigRebuilder);
    else if (k == u"variants"_qs)
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeVariants);
    else if (k == u"recent_scans"_qs)
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeRecentScans);
    else if (k == u"drawers"_qs)
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeDrawers);
    else if (k == u"colors"_qs)
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeColors);
    else
        m_bottomShelf->setMode(CockpitBottomShelfWidget::ModeSetFig);
}

QByteArray MainWindow::exportCockpitLayoutJson(const QString &name,
                                               const QString &author,
                                               const QString &description,
                                               const QStringList &tags) const
{
    QJsonObject root;
    root.insert(u"schemaVersion"_qs, 1);
    root.insert(u"name"_qs, name.trimmed().isEmpty() ? u"Custom Layout"_qs : name.trimmed());
    root.insert(u"author"_qs, author.trimmed().isEmpty() ? u"BrickStore User"_qs : author.trimmed());
    root.insert(u"description"_qs, description.trimmed());

    QJsonArray tagArr;
    for (const QString &t : tags) {
        if (!t.trimmed().isEmpty())
            tagArr.append(t.trimmed());
    }
    root.insert(u"tags"_qs, tagArr);
    root.insert(u"drawerMode"_qs,
                Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool());
    root.insert(u"bottomShelfTab"_qs, bottomShelfModeKey());

    auto dockKeyFor = [this](QDockWidget *d) -> QString {
        if (d == m_dockCatalog)     return u"catalog"_qs;
        if (d == m_dockBottomShelf) return u"bottom_shelf"_qs;
        if (d == m_dockShutter)     return u"shutter"_qs;
        if (d == m_dockScanner)     return u"scanner"_qs;
        if (d == m_dockColors)      return u"colors"_qs;
        if (d == m_dockDrawers)     return u"drawers"_qs;
        if (d == m_dockViewer3D)    return u"viewer_3d"_qs;
        if (d == m_dockVariants)    return u"variants"_qs;
        if (d == m_dockAnalytics)   return u"analytics"_qs;
        if (d == m_dockComesIn)     return u"comes_in"_qs;
        if (d == m_dockWebcam)      return u"webcam"_qs;
        return {};
    };

    QJsonArray leftArr, rightArr, topArr, bottomArr, floatArr;
    if (m_cockpitMainWindow) {
        for (QDockWidget *d : std::as_const(m_cockpitDocks)) {
            if (!d || !d->isVisible())
                continue;
            const QString key = dockKeyFor(d);
            if (key.isEmpty())
                continue;
            if (d->isFloating()) {
                floatArr.append(key);
            } else {
                const Qt::DockWidgetArea area = m_cockpitMainWindow->dockWidgetArea(d);
                if (area == Qt::LeftDockWidgetArea)        leftArr.append(key);
                else if (area == Qt::RightDockWidgetArea)  rightArr.append(key);
                else if (area == Qt::TopDockWidgetArea)    topArr.append(key);
                else if (area == Qt::BottomDockWidgetArea) bottomArr.append(key);
            }
        }
        root.insert(u"qtStateBase64"_qs,
                    QString::fromLatin1(m_cockpitMainWindow->saveState(1).toBase64()));
    }

    QJsonObject docksObj;
    docksObj.insert(u"left"_qs, leftArr);
    docksObj.insert(u"right"_qs, rightArr);
    docksObj.insert(u"top"_qs, topArr);
    docksObj.insert(u"bottom"_qs, bottomArr);
    docksObj.insert(u"floating"_qs, floatArr);
    root.insert(u"docks"_qs, docksObj);

    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool MainWindow::importCockpitLayoutJson(const QByteArray &jsonBytes,
                                         QString *errorMsg,
                                         bool saveAsNamed)
{
    if (!m_cockpitMainWindow) {
        if (errorMsg)
            *errorMsg = tr("Sorting Cockpit is not initialized.");
        return false;
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorMsg)
            *errorMsg = tr("Invalid JSON layout: %1").arg(parseErr.errorString());
        return false;
    }

    const QJsonObject root = doc.object();
    const int schema = root.value(u"schemaVersion"_qs).toInt(0);
    if (schema != 1) {
        if (errorMsg)
            *errorMsg = tr("Unsupported layout schemaVersion (%1). Expected 1.").arg(schema);
        return false;
    }

    const bool drawerOn = root.value(u"drawerMode"_qs).toBool(true);
    Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, drawerOn);
    if (m_activeView)
        m_activeView->setDrawerModeEnabled(drawerOn);
    if (m_cockpitDrawerModeAct) {
        const QSignalBlocker b(m_cockpitDrawerModeAct);
        m_cockpitDrawerModeAct->setChecked(drawerOn);
    }

    if (root.contains(u"bottomShelfTab"_qs))
        setBottomShelfModeByKey(root.value(u"bottomShelfTab"_qs).toString());

    auto dockForKey = [this](const QString &k) -> QDockWidget * {
        const QString key = k.trimmed().toLower();
        if (key == u"catalog"_qs)      return m_dockCatalog;
        if (key == u"bottom_shelf"_qs) return m_dockBottomShelf;
        if (key == u"shutter"_qs)      return m_dockShutter;
        if (key == u"scanner"_qs)      return m_dockScanner;
        if (key == u"colors"_qs)       return m_dockColors;
        if (key == u"drawers"_qs)      return m_dockDrawers;
        if (key == u"viewer_3d"_qs || key == u"inspector"_qs) return m_dockViewer3D;
        if (key == u"variants"_qs)     return m_dockVariants;
        if (key == u"analytics"_qs)    return m_dockAnalytics;
        if (key == u"comes_in"_qs)     return m_dockComesIn;
        if (key == u"webcam"_qs)       return m_dockWebcam;
        return nullptr;
    };

    const QJsonObject docksObj = root.value(u"docks"_qs).toObject();
    const QByteArray qtState = QByteArray::fromBase64(root.value(u"qtStateBase64"_qs).toString().toLatin1());

    if (!docksObj.isEmpty()) {
        for (QDockWidget *d : std::as_const(m_cockpitDocks)) {
            if (d) {
                d->setFloating(false);
                d->setVisible(false);
            }
        }
        auto placeArea = [this, &dockForKey](const QJsonArray &arr, Qt::DockWidgetArea area, Qt::Orientation splitOrient) {
            QDockWidget *prev = nullptr;
            for (const QJsonValue &v : arr) {
                QDockWidget *d = dockForKey(v.toString());
                if (!d)
                    continue;
                m_cockpitMainWindow->addDockWidget(area, d);
                if (prev && prev != d)
                    m_cockpitMainWindow->splitDockWidget(prev, d, splitOrient);
                d->setFloating(false);
                d->setVisible(true);
                prev = d;
            }
        };
        placeArea(docksObj.value(u"left"_qs).toArray(),   Qt::LeftDockWidgetArea,   Qt::Vertical);
        placeArea(docksObj.value(u"right"_qs).toArray(),  Qt::RightDockWidgetArea,  Qt::Vertical);
        placeArea(docksObj.value(u"top"_qs).toArray(),    Qt::TopDockWidgetArea,    Qt::Horizontal);
        placeArea(docksObj.value(u"bottom"_qs).toArray(), Qt::BottomDockWidgetArea, Qt::Horizontal);

        const QJsonArray floatArr = docksObj.value(u"floating"_qs).toArray();
        for (const QJsonValue &v : floatArr) {
            if (QDockWidget *d = dockForKey(v.toString())) {
                d->setFloating(true);
                d->setVisible(true);
            }
        }
    }

    // If qtStateBase64 is present (same-screen restore), apply it for exact split sizes
    if (!qtState.isEmpty())
        m_cockpitMainWindow->restoreState(qtState, 1);

    m_cockpitMainWindow->setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    for (QDockWidget *d : std::as_const(m_cockpitDocks))
        updateCockpitDockOrientation(d);

    if (m_sortingCockpitMode)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));

    const QString name = root.value(u"name"_qs).toString().trimmed();
    if (saveAsNamed && !name.isEmpty())
        saveNamedCockpitLayout(name);

    return true;
}

QStringList MainWindow::savedCockpitLayoutNames() const
{
    return Config::inst()->value(u"MainWindow/SortingCockpit/CustomLayouts/Names"_qs).toStringList();
}

void MainWindow::saveNamedCockpitLayout(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !m_cockpitMainWindow)
        return;
    const QString keyPrefix = u"MainWindow/SortingCockpit/CustomLayouts/"_qs + trimmed + u"/"_qs;
    Config::inst()->setValue(keyPrefix + u"DockState"_qs, m_cockpitMainWindow->saveState(1));
    Config::inst()->setValue(keyPrefix + u"DrawerMode"_qs,
                             Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool());
    QStringList visible;
    for (QDockWidget *d : std::as_const(m_cockpitDocks)) {
        if (d && d->isVisible())
            visible.append(d->objectName());
    }
    Config::inst()->setValue(keyPrefix + u"VisibleDocks"_qs, visible);

    QStringList names = savedCockpitLayoutNames();
    if (!names.contains(trimmed)) {
        names.append(trimmed);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/CustomLayouts/Names"_qs, names);
    }
    rebuildCockpitLayoutsMenu();
}

bool MainWindow::applyNamedCockpitLayout(const QString &name)
{
    if (!m_cockpitMainWindow)
        return false;
    const QString keyPrefix = u"MainWindow/SortingCockpit/CustomLayouts/"_qs + name.trimmed() + u"/"_qs;
    const QByteArray st = Config::inst()->value(keyPrefix + u"DockState"_qs).toByteArray();
    if (st.isEmpty())
        return false;
    const bool drawerOn = Config::inst()->value(keyPrefix + u"DrawerMode"_qs, true).toBool();
    Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, drawerOn);
    if (m_activeView)
        m_activeView->setDrawerModeEnabled(drawerOn);
    if (m_cockpitDrawerModeAct) {
        const QSignalBlocker b(m_cockpitDrawerModeAct);
        m_cockpitDrawerModeAct->setChecked(drawerOn);
    }
    const bool ok = m_cockpitMainWindow->restoreState(st, 1);
    m_cockpitMainWindow->setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    for (QDockWidget *d : std::as_const(m_cockpitDocks))
        updateCockpitDockOrientation(d);
    if (ok && m_sortingCockpitMode)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));
    return ok;
}

void MainWindow::deleteNamedCockpitLayout(const QString &name)
{
    const QString trimmed = name.trimmed();
    QStringList names = savedCockpitLayoutNames();
    names.removeAll(trimmed);
    Config::inst()->setValue(u"MainWindow/SortingCockpit/CustomLayouts/Names"_qs, names);
    const QString keyPrefix = u"MainWindow/SortingCockpit/CustomLayouts/"_qs + trimmed + u"/"_qs;
    Config::inst()->remove(keyPrefix + u"DockState"_qs);
    Config::inst()->remove(keyPrefix + u"DrawerMode"_qs);
    Config::inst()->remove(keyPrefix + u"VisibleDocks"_qs);
    rebuildCockpitLayoutsMenu();
}

void MainWindow::applyCockpitLayoutPreset(CockpitLayoutPreset preset)
{
    if (!m_cockpitMainWindow)
        return;

    for (QDockWidget *d : std::as_const(m_cockpitDocks)) {
        if (d) {
            d->setFloating(false);
            d->setVisible(false);
        }
    }

    auto setDrawerMode = [this](bool on) {
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, on);
        if (m_activeView)
            m_activeView->setDrawerModeEnabled(on);
        if (m_cockpitDrawerModeAct) {
            const QSignalBlocker b(m_cockpitDrawerModeAct);
            m_cockpitDrawerModeAct->setChecked(on);
        }
    };

    switch (preset) {
    case CockpitLayoutPreset::FastSort:
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockDrawers);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockViewer3D);
        m_cockpitMainWindow->splitDockWidget(m_dockViewer3D, m_dockVariants, Qt::Vertical);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockColors);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockScanner);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockShutter);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockWebcam);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockAnalytics);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockCatalog);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockComesIn);
        m_dockDrawers->setVisible(Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool());
        m_dockViewer3D->setVisible(true);
        m_dockVariants->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockDrawers }, { 210 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockViewer3D, m_dockVariants }, { 340, 340 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockViewer3D, m_dockVariants }, { 285, 310 }, Qt::Vertical);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::CompactSplit:
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockVariants);
        m_dockVariants->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockVariants }, { 300 }, Qt::Horizontal);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::Full:
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockDrawers);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockScanner);
        m_cockpitMainWindow->splitDockWidget(m_dockScanner, m_dockViewer3D, Qt::Vertical);
        m_cockpitMainWindow->splitDockWidget(m_dockViewer3D, m_dockVariants, Qt::Vertical);
        m_cockpitMainWindow->tabifyDockWidget(m_dockVariants, m_dockAnalytics);
        m_cockpitMainWindow->tabifyDockWidget(m_dockAnalytics, m_dockCatalog);
        for (QDockWidget *d : std::as_const(m_cockpitDocks)) {
            if (d)
                d->setVisible(d != m_dockWebcam && d != m_dockShutter && d != m_dockComesIn && d != m_dockBottomShelf);
        }
        m_dockVariants->raise();
        m_cockpitMainWindow->resizeDocks({ m_dockDrawers }, { 210 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockScanner, m_dockViewer3D, m_dockVariants }, { 340, 340, 340 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockScanner, m_dockViewer3D, m_dockVariants }, { 125, 255, 270 }, Qt::Vertical);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::PhoneSortingMinimal:
        setDrawerMode(true);
        View::setAudioMuted(false);
        if (m_tableActionStrip)
            m_tableActionStrip->refreshState();
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockDrawers);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockViewer3D);
        m_cockpitMainWindow->splitDockWidget(m_dockViewer3D, m_dockVariants, Qt::Vertical);
        m_dockDrawers->setVisible(true);
        m_dockViewer3D->setVisible(true);
        m_dockVariants->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockDrawers }, { 200 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockViewer3D, m_dockVariants }, { 290, 290 }, Qt::Horizontal);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::DeskWebcamCatalog:
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockCatalog);
        m_cockpitMainWindow->addDockWidget(Qt::BottomDockWidgetArea, m_dockColors);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockScanner);
        m_cockpitMainWindow->splitDockWidget(m_dockScanner, m_dockComesIn, Qt::Vertical);
        m_dockCatalog->setVisible(true);
        m_dockColors->setVisible(true);
        m_dockScanner->setVisible(true);
        m_dockComesIn->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockCatalog }, { 300 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockScanner, m_dockComesIn }, { 320, 320 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockScanner, m_dockComesIn }, { 290, 290 }, Qt::Vertical);
        m_cockpitMainWindow->resizeDocks({ m_dockColors }, { 145 }, Qt::Vertical);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::PartOutColorCleanup:
        setDrawerMode(true);
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockDrawers);
        m_cockpitMainWindow->addDockWidget(Qt::BottomDockWidgetArea, m_dockColors);
        m_cockpitMainWindow->splitDockWidget(m_dockColors, m_dockVariants, Qt::Horizontal);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockComesIn);
        m_dockDrawers->setVisible(true);
        m_dockColors->setVisible(true);
        m_dockVariants->setVisible(true);
        m_dockComesIn->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockDrawers }, { 200 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockComesIn }, { 300 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockColors, m_dockVariants }, { 220, 220 }, Qt::Vertical);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::FlatCatalogNoDrawers:
        setDrawerMode(false);
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockCatalog);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockColors);
        m_dockCatalog->setVisible(true);
        m_dockColors->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockCatalog }, { 310 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockColors }, { 300 }, Qt::Horizontal);
        m_cockpitInspectorVisible = true;
        break;

    case CockpitLayoutPreset::WideVisualCatalog:
        m_cockpitMainWindow->addDockWidget(Qt::BottomDockWidgetArea, m_dockCatalog);
        m_dockCatalog->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockCatalog }, { 260 }, Qt::Vertical);
        m_cockpitInspectorVisible = false;
        break;

    case CockpitLayoutPreset::BottomShelfStudio:
        m_cockpitMainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dockCatalog);
        m_cockpitMainWindow->addDockWidget(Qt::BottomDockWidgetArea, m_dockBottomShelf);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockShutter);
        m_cockpitMainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dockComesIn);
        m_cockpitMainWindow->splitDockWidget(m_dockShutter, m_dockComesIn, Qt::Vertical);
        m_dockCatalog->setVisible(true);
        m_dockBottomShelf->setVisible(true);
        m_dockShutter->setVisible(true);
        m_dockComesIn->setVisible(true);
        m_cockpitMainWindow->resizeDocks({ m_dockCatalog }, { 290 }, Qt::Horizontal);
        m_cockpitMainWindow->resizeDocks({ m_dockBottomShelf }, { 220 }, Qt::Vertical);
        m_cockpitMainWindow->resizeDocks({ m_dockShutter }, { 290 }, Qt::Horizontal);
        m_cockpitInspectorVisible = true;
        break;
    }

    for (QDockWidget *d : std::as_const(m_cockpitDocks))
        updateCockpitDockOrientation(d);

    if (m_cockpitTopBar)
        m_cockpitTopBar->setInspectorOpen(m_cockpitInspectorVisible);
    if (m_sortingCockpitMode)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));
}

void MainWindow::saveCustomCockpitLayout()
{
    if (m_cockpitMainWindow)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/UserDockState"_qs, m_cockpitMainWindow->saveState(1));
}

bool MainWindow::restoreCustomCockpitLayout()
{
    if (!m_cockpitMainWindow)
        return false;
    const QByteArray st = Config::inst()->value(u"MainWindow/SortingCockpit/UserDockState"_qs).toByteArray();
    if (st.isEmpty())
        return false;
    const bool ok = m_cockpitMainWindow->restoreState(st, 1);
    m_cockpitMainWindow->setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
    m_cockpitMainWindow->setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    if (ok && m_sortingCockpitMode)
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));
    return ok;
}

void MainWindow::setSortingCockpitMode(bool enabled)
{
    if (m_sortingCockpitMode == enabled) {
        if (auto *a = ActionManager::inst()->qAction("view_sorting_cockpit")) {
            if (a->isChecked() != enabled) {
                a->blockSignals(true);
                a->setChecked(enabled);
                a->blockSignals(false);
            }
        }
        return;
    }

    m_sortingCockpitMode = enabled;
    if (auto *a = ActionManager::inst()->qAction("view_sorting_cockpit")) {
        a->blockSignals(true);
        a->setChecked(enabled);
        a->blockSignals(false);
    }

    if (enabled) {
        m_savedClassicState = saveState(DockStateVersion);
        m_savedClassicToolbarVisible = m_toolbar ? m_toolbar->isVisible() : true;
        m_savedClassicQuickAddVisible = m_quickAddBarUserVisible;

        if (m_toolbar)
            m_toolbar->hide();
        for (QDockWidget *dock : std::as_const(m_dock_widgets)) {
            if (dock)
                dock->hide();
        }

        if (m_cockpitTopBar) {
            m_cockpitTopBar->applyTheme();
            m_cockpitTopBar->setVisible(true);
            m_cockpitTopBar->setInspectorOpen(m_cockpitInspectorVisible);
            m_cockpitTopBar->refreshSummary();
        }
        if (m_tableActionStrip) {
            m_tableActionStrip->applyTheme();
            m_tableActionStrip->setVisible(true);
            m_tableActionStrip->refreshState();
        }
        if (m_drawerRail) {
            m_drawerRail->applyTheme();
            m_drawerRail->refresh();
        }
        if (m_cockpitInspector) {
            m_cockpitInspector->applyTheme();
            m_cockpitInspector->refreshAnalytics();
            m_cockpitInspector->refreshScanTab();
        }
        if (m_quickAddBar) {
            m_quickAddBar->setCompactCockpitMode(false);
            m_quickAddBar->setCompactCockpitMode(true);
            if (m_tableActionStrip)
                m_quickAddBar->setCondition(m_tableActionStrip->stickyCondition());
            // Collapsed by default in Cockpit mode to maximize visible table rows (+ Add / Ctrl+K expands)
            setCockpitQuickAddExpanded(false);
        }
        for (auto *vp : std::as_const(m_allViewPanes)) {
            if (vp)
                vp->setCockpitMode(true);
        }
        if (m_activeView) {
            m_activeView->setGroupControlBarHidden(true);
            m_activeView->setCockpitMode(true);
        }

        // Restore saved Cockpit dock layout or apply Fast Sort preset
        const QByteArray savedDockState = Config::inst()->value(u"MainWindow/SortingCockpit/DockState"_qs).toByteArray();
        if (!savedDockState.isEmpty() && m_cockpitMainWindow && m_cockpitMainWindow->restoreState(savedDockState, 1)) {
            m_cockpitMainWindow->setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
            m_cockpitMainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
            m_cockpitMainWindow->setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
            m_cockpitMainWindow->setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
            for (QDockWidget *d : std::as_const(m_cockpitDocks))
                updateCockpitDockOrientation(d);
            if (!Config::inst()->value(u"MainWindow/SortingCockpit/IndependentShelfPanelsIntroduced"_qs, false).toBool()) {
                for (QDockWidget *d : { m_dockRecentScans, m_dockFigRebuilder, m_dockSetFig }) {
                    if (d) {
                        d->setVisible(true);
                        d->raise();
                    }
                }
                Config::inst()->setValue(u"MainWindow/SortingCockpit/IndependentShelfPanelsIntroduced"_qs, true);
            }
            // Ensure at least one dock is visible if saved state was valid
        } else {
            applyCockpitLayoutPreset(CockpitLayoutPreset::FastSort);
        }
        clampToAvailableScreenGeometry();
    } else {
        if (m_cockpitMainWindow)
            Config::inst()->setValue(u"MainWindow/SortingCockpit/DockState"_qs, m_cockpitMainWindow->saveState(1));

        if (m_cockpitHelp)
            m_cockpitHelp->setActive(false);
        if (m_cockpitTopBar)
            m_cockpitTopBar->setVisible(false);
        if (m_tableActionStrip)
            m_tableActionStrip->setVisible(false);
        for (QDockWidget *dock : std::as_const(m_cockpitDocks)) {
            if (dock)
                dock->setVisible(false);
        }

        for (auto *vp : std::as_const(m_allViewPanes)) {
            if (vp)
                vp->setCockpitMode(false);
        }
        if (m_quickAddBar) {
            m_quickAddBar->setCompactCockpitMode(false);
            m_quickAddBar->setVisible((m_activeView != nullptr) && m_savedClassicQuickAddVisible);
        }
        if (m_activeView) {
            m_activeView->setGroupControlBarHidden(false);
            m_activeView->setCockpitMode(false);
            m_activeView->clearDrawerFilter();
        }

        if (!m_savedClassicState.isEmpty())
            restoreState(m_savedClassicState, DockStateVersion);
        if (m_toolbar)
            m_toolbar->setVisible(m_savedClassicToolbarVisible);
    }

    enforceModeChrome();
    QTimer::singleShot(0, this, [this]() { enforceModeChrome(); });
    repositionHomeWidget();
}

void MainWindow::clampToAvailableScreenGeometry()
{
    if (isMaximized() || isFullScreen())
        return;
    QScreen *scr = screen();
    if (!scr)
        scr = QGuiApplication::primaryScreen();
    if (!scr)
        return;
    const QRect avail = scr->availableGeometry();
    if (!avail.isValid())
        return;

    QRect g = frameGeometry();
    bool changed = false;
    if (g.width() > avail.width()) {
        g.setWidth(avail.width());
        changed = true;
    }
    if (g.height() > avail.height()) {
        g.setHeight(avail.height());
        changed = true;
    }
    if (g.right() > avail.right()) {
        g.moveRight(avail.right());
        changed = true;
    }
    if (g.bottom() > avail.bottom()) {
        g.moveBottom(avail.bottom());
        changed = true;
    }
    if (g.left() < avail.left()) {
        g.moveLeft(avail.left());
        changed = true;
    }
    if (g.top() < avail.top()) {
        g.moveTop(avail.top());
        changed = true;
    }
    const bool tooBig = (g.width() > avail.width() || g.height() > avail.height()
                         || width() > avail.width() || height() > avail.height());
    if (tooBig) {
        const QSize frameDelta = frameGeometry().size() - geometry().size();
        const int targetW = std::min(avail.width(), std::max(640, g.width() - std::max(0, frameDelta.width())));
        const int targetH = std::min(avail.height(), std::max(480, g.height() - std::max(0, frameDelta.height())));
        resize(targetW, targetH);
    }
    if (changed)
        move(g.topLeft());
}

View *MainWindow::activeView() const
{
    return m_activeView;
}

void MainWindow::setActiveView(View *view)
{
    if (!m_activeViewPane || !view || !view->document())
        return;
    m_activeViewPane->activateDocument(view->document());
}

void MainWindow::connectView(View *view)
{
    if (view && view == m_activeView)
        return;

    if (m_activeView) {
        Document *document = m_activeView->document();

        m_activeView->setGroupControlBarHidden(false);
        m_activeView->setCockpitMode(false);
        m_activeView->setActive(false);

        disconnect(m_activeView.data(), &View::windowTitleChanged,
                   this, &MainWindow::titleUpdate);
        disconnect(document->model(), &DocumentModel::modificationChanged,
                   this, &QWidget::setWindowModified);
        disconnect(document, &Document::blockingOperationActiveChanged,
                   this, &MainWindow::blockUpdate);
        disconnect(m_loadColumnLayoutMenu, &LoadColumnLayoutMenuAdapter::load,
                   document, &Document::setColumnLayoutFromId);
        disconnect(m_activeView.data(), &View::confirmPreviewSwapRequested, this, nullptr);

        m_activeView = nullptr;
    }

    if (view) {
        Document *document = view->document();

        view->setActive(true);

        connect(view, &View::windowTitleChanged,
                this, &MainWindow::titleUpdate);
        connect(document->model(), &DocumentModel::modificationChanged,
                this, &QWidget::setWindowModified);
        connect(document, &Document::blockingOperationActiveChanged,
                this, &MainWindow::blockUpdate);
        connect(m_loadColumnLayoutMenu, &LoadColumnLayoutMenuAdapter::load,
                document, &Document::setColumnLayoutFromId);
        connect(m_loadColumnLayoutMenu, &LoadColumnLayoutMenuAdapter::load,
                view, [this](const QString &id) {
                    if (m_sortingCockpitMode)
                        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColumnLayoutId"_qs, id);
                });
        connect(view, &View::confirmPreviewSwapRequested, this, [this](bool *handled) {
            if (handled && m_cockpitInspector)
                *handled = m_cockpitInspector->confirmPreviewSwap();
        });

        m_activeView = view;
    }
    ActionManager::inst()->setActiveDocument(m_activeView ? m_activeView->document() : nullptr);

    if (m_activeView) {
        m_activeView->setGroupControlBarHidden(m_sortingCockpitMode);
        m_activeView->setCockpitMode(m_sortingCockpitMode);
    }
    if (m_comesInDragDrop && m_activeView)
        m_comesInDragDrop->watchView(m_activeView);

    if (m_quickAddBar) {
        m_quickAddBar->attach(m_activeView);
        const bool hasDoc = (m_activeView != nullptr);
        m_quickAddBar->setEnabled(hasDoc);
        m_quickAddBar->setVisible(hasDoc && (m_sortingCockpitMode ? m_cockpitQuickAddExpanded : m_quickAddBarUserVisible));
    }
    if (m_drawerRail)
        m_drawerRail->attach(m_activeView);
    if (m_cockpitTopBar)
        m_cockpitTopBar->attach(m_activeView, m_quickAddBar);
    if (m_tableActionStrip)
        m_tableActionStrip->attach(m_activeView, m_quickAddBar);
    if (m_cockpitInspector)
        m_cockpitInspector->attach(m_activeView, m_quickAddBar);

    for (const auto &c : std::as_const(m_colorPickerViewConns))
        disconnect(c);
    m_colorPickerViewConns.clear();
    if (m_colorPickerWidget) {
        auto syncColorsDock = [this]() {
            if (!m_colorPickerWidget)
                return;
            BrickLink::Lot *target = nullptr;
            if (m_activeView) {
                const auto sel = m_activeView->selectedLots();
                if (!sel.isEmpty())
                    target = sel.constFirst(); // no selection -> no target: clicks must not change row 0
            }
            m_colorPickerWidget->setTarget(m_activeView, target);
            if (m_bottomShelf) {
                m_bottomShelf->attachView(m_activeView);
                m_bottomShelf->setActiveLot(target);
            }
            if (m_cockpitInspector && m_cockpitInspector->catalogSidebar())
                m_cockpitInspector->catalogSidebar()->setContextItem(target ? target->item() : nullptr);
        };
        if (m_activeView) {
            m_colorPickerViewConns.append(connect(m_activeView, &View::lotScanMetaChanged, this, [syncColorsDock](const BrickLink::Lot *) {
                syncColorsDock();
            }));
            m_colorPickerViewConns.append(connect(m_activeView, &View::showInCatalogRequested, this, [this](const BrickLink::Item *item) {
                if (!item || !m_cockpitInspector || !m_cockpitInspector->catalogSidebar())
                    return;
                if (m_dockCatalog) {
                    m_dockCatalog->setVisible(true);
                    m_dockCatalog->raise();
                }
                m_cockpitInspector->catalogSidebar()->jumpToItem(item);
            }));
            m_colorPickerViewConns.append(connect(m_activeView, &View::recentColorsChanged, this, [this]() {
                if (m_colorPickerWidget)
                    m_colorPickerWidget->refreshSmartSections();
            }));
            m_colorPickerViewConns.append(connect(m_activeView, &View::colorLockChanged, this, [this](bool, const BrickLink::Color *) {
                if (m_colorPickerWidget)
                    m_colorPickerWidget->refreshSmartSections();
            }));
            m_colorPickerViewConns.append(connect(m_activeView, &View::colorSearchRequested, this, [this]() {
                if (!m_sortingCockpitMode || !m_colorPickerWidget)
                    return;
                if (m_dockColors && m_dockColors->isVisible()) {
                    m_dockColors->raise();
                    m_colorPickerWidget->focusColorSearch();
                    return;
                }
                if (!m_activeView || !m_activeView->tableView())
                    return;
                const QModelIndex idx = m_activeView->tableView()->currentIndex();
                if (idx.isValid())
                    m_activeView->showQuickColorPopup(idx);
                if (auto *popup = m_activeView->findChild<QWidget *>(u"CockpitColorWheelPopup"_qs)) {
                    if (auto *picker = popup->findChild<CockpitColorPickerWidget *>())
                        picker->focusColorSearch();
                }
            }));
            if (m_activeView->tableView() && m_activeView->tableView()->selectionModel()) {
                m_colorPickerViewConns.append(connect(m_activeView->tableView()->selectionModel(),
                    &QItemSelectionModel::selectionChanged, this, [syncColorsDock]() { syncColorsDock(); }));
            }
            if (m_activeView->model()) {
                m_colorPickerViewConns.append(connect(m_activeView->model(), &QAbstractItemModel::dataChanged,
                    this, [syncColorsDock]() { syncColorsDock(); }));
            }
        }
        syncColorsDock();
    }
    if (m_add_dialog) {
        m_add_dialog->attach(m_activeView);
        if (!m_activeView && m_add_dock)
            m_add_dock->hide();
    }
    if (m_multipart_dialog) {
        m_multipart_dialog->attach(m_activeView);
        if (!m_activeView && m_multipart_dock)
            m_multipart_dock->hide();
    }

    blockUpdate(m_activeView ? m_activeView->document()->isBlockingOperationActive() : false);
    titleUpdate();
    setWindowModified(m_activeView ? m_activeView->document()->model()->isModified() : false);

    emit documentActivated(m_activeView ? m_activeView->document() : nullptr);
    enforceModeChrome();
}

// v2.5.3: keep the window chrome consistent with the current mode whenever a document/view
// becomes active (e.g. Part Out Item... -> Import creates a new document) or the mode toggles.
void MainWindow::enforceModeChrome()
{
    if (menuBar() && !menuBar()->isVisible())
        menuBar()->setVisible(true);
    if (m_sortingCockpitMode) {
        if (m_cockpitTopBar && !m_cockpitTopBar->isVisible())
            m_cockpitTopBar->setVisible(true);
        if (m_tableActionStrip && !m_tableActionStrip->isVisible())
            m_tableActionStrip->setVisible(true);
        if (m_toolbar && m_toolbar->isVisible())
            m_toolbar->hide();
        if (m_activeView) {
            if (!m_activeView->isCockpitMode())
                m_activeView->setCockpitMode(true);
            m_activeView->setGroupControlBarHidden(true);
        }
    } else {
        if (m_cockpitTopBar && m_cockpitTopBar->isVisible())
            m_cockpitTopBar->setVisible(false);
        if (m_toolbar && !m_savedClassicState.isEmpty() && (m_toolbar->isVisible() != m_savedClassicToolbarVisible))
            m_toolbar->setVisible(m_savedClassicToolbarVisible);
        if (m_activeView && m_activeView->isCockpitMode())
            m_activeView->setCockpitMode(false);
    }
    if (m_comesInDragDrop)
        m_comesInDragDrop->updateAddActionLabel();
}

QMenu *MainWindow::createPopupMenu()
{
    auto menu = QMainWindow::createPopupMenu();
    if (menu) {
        menu->addAction(tr("Customize Toolbar..."), this, [this]() {
            showSettings(u"toolbar"_qs);
        });
        menu->addSeparator();
        menu->addAction(tr("Reset Info Docks layout"), this, [this]() {
            restoreState(m_defaultDockState);
            // somehow the width ends up being too wide, so we try to squeeze the dock
            resizeDocks({ m_dock_widgets.at(0) }, { 20 }, Qt::Horizontal);
        });
    }
    return menu;
}

AddItemDialog *MainWindow::addItemDialog() const
{
    return m_add_dialog;
}

void MainWindow::showAddItemDialog(const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (m_sortingCockpitMode && m_cockpitInspector) {
        m_cockpitInspectorVisible = true;
        m_cockpitInspector->setVisible(true);
        m_cockpitInspector->setCurrentTab(CockpitInspectorWidget::TabCatalog);
        if (m_cockpitTopBar)
            m_cockpitTopBar->setInspectorOpen(true);
        if (item)
            m_cockpitInspector->setCatalogSearch(QString::fromLatin1(item->id()));
        clampToAvailableScreenGeometry();
        return;
    }
    if (!m_add_dock || !m_add_dialog)
        return;

    m_add_dialog->attach(m_activeView);

    if (!m_add_dock->isVisible())
        m_add_dock->show();
    if (m_add_dock->isMinimized())
        m_add_dock->setWindowState(m_add_dock->windowState() & ~Qt::WindowMinimized);
    m_add_dock->raise();
    if (m_add_dock->isFloating())
        m_add_dock->activateWindow();

    if (item) {
        QMetaObject::invokeMethod(m_add_dialog.get(), [this, item, color]() {
            if (m_add_dialog)
                m_add_dialog->goToItem(item, color);
        }, Qt::QueuedConnection);
    } else {
        m_add_dialog->focusSearch();
    }
}

MultiPartScannerDialog *MainWindow::multiPartScannerDialog() const
{
    return m_multipart_dialog;
}

void MainWindow::showMultiPartScannerDialog()
{
    if (m_sortingCockpitMode && m_cockpitInspector) {
        m_cockpitInspectorVisible = true;
        m_cockpitInspector->setVisible(true);
        m_cockpitInspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        m_cockpitInspector->setScanSource(CockpitInspectorWidget::SourceMultiPart);
        if (m_cockpitTopBar)
            m_cockpitTopBar->setInspectorOpen(true);
        clampToAvailableScreenGeometry();
        return;
    }
    if (!m_multipart_dock || !m_multipart_dialog)
        return;

    m_multipart_dialog->attach(m_activeView);

    m_multipart_dialog->show();
    if (!m_multipart_dock->isVisible())
        m_multipart_dock->show();
    if (m_multipart_dock->isMinimized())
        m_multipart_dock->setWindowState(m_multipart_dock->windowState() & ~Qt::WindowMinimized);
    // raise() also brings this dock's tab to the front when it is tabbed with Add Items
    m_multipart_dock->raise();
    if (m_multipart_dock->isFloating())
        m_multipart_dock->activateWindow();
}

void MainWindow::blockUpdate(bool blocked)
{
    static QUndoStack blockStack;

    if (m_activeView)
        Application::inst()->undoGroup()->setActiveStack(blocked ? &blockStack : m_activeView->model()->undoStack());
}

void MainWindow::titleUpdate()
{
    QString title = QApplication::applicationName();
    QString file;

    if (m_activeView) {
        title = m_activeView->windowTitle() + u" \u2014 " + title;
        file = m_activeView->document()->filePath();
    }
    setWindowTitle(title);
    setWindowFilePath(file);
}

void MainWindow::transferProgressUpdate(int p, int t)
{
    if (!m_progress)
        return;

    if (p == t) {
        m_progress->reset();
    } else {
        if (m_progress->maximum() != t)
            m_progress->setMaximum(t);
        m_progress->setValue(p);
    }
}

void MainWindow::showSettings(const QString &page)
{
    auto *dlg = new SettingsDialog(page, this);
    dlg->setWindowModality(Qt::ApplicationModal);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

void MainWindow::show3DSettings()
{
    RenderSettingsDialog::inst()->show();
}

QCoro::Task<> MainWindow::saveAllDocuments()
{
    auto oldView = m_activeView;
    auto oldViewPane = m_activeViewPane;
    const auto docs = DocumentList::inst()->documents();

    for (const auto doc : docs) {
        if (doc->model()->isModified()) {
            if (doc->filePath().isEmpty()) {
                QVector<ViewPane *> possibleVPs;
                for (const auto &vp : std::as_const(m_allViewPanes)) {
                    if (vp->viewForDocument(doc))
                        possibleVPs << vp;
                }
                if (!possibleVPs.contains(m_activeViewPane)) {
                    Q_ASSERT(!possibleVPs.isEmpty());
                    setActiveViewPane(possibleVPs.constFirst());
                }
                m_activeViewPane->activateDocument(doc);
            }

            co_await doc->save(false /* saveas */);

            if (m_activeViewPane != oldViewPane) {
                setActiveViewPane(oldViewPane);
            }
        }
    }
    if (m_activeView != oldView)
        setActiveView(oldView);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    e->ignore();
    QMetaObject::invokeMethod(this, &MainWindow::shutdown, Qt::QueuedConnection);
}

void MainWindow::resizeEvent(QResizeEvent *e)
{
    repositionHomeWidget();
    QMainWindow::resizeEvent(e);
}

void MainWindow::closeAllDialogs()
{
    if (m_add_dock)
        m_add_dock->hide();
    if (m_multipart_dock)
        m_multipart_dock->hide();
    delete m_importinventory_dialog;
    delete m_importorder_dialog;
    delete m_importcart_dialog;
    delete m_importwanted_dialog;
}


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////


QWidget *UndoAction::createWidget(QWidget *parent)
{
    if (auto *tb = qobject_cast<QToolBar *>(parent)) {
        // straight from QToolBar
        auto *button = new QToolButton(tb);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setIconSize(tb->iconSize());
        button->setToolButtonStyle(tb->toolButtonStyle());
        connect(tb, &QToolBar::iconSizeChanged,
                button, &QToolButton::setIconSize);
        connect(tb, &QToolBar::toolButtonStyleChanged,
                button, &QToolButton::setToolButtonStyle);
        button->setDefaultAction(this);

        auto menu = new QMenu(button);
        button->setMenu(menu);
        button->setPopupMode(QToolButton::MenuButtonPopup);

        // we need a margin - otherwise the list will paint over the menu's border
        auto *w = new QWidget();
        auto *l = new QVBoxLayout(w);
        int fw = menu->style()->pixelMetric(QStyle::PM_DefaultFrameWidth);
        l->setContentsMargins(fw, fw, fw, fw);

        auto list = new QListWidget();
        list->setFrameShape(QFrame::NoFrame);
        list->setSelectionMode(QAbstractItemView::MultiSelection);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setMouseTracking(true);
        list->setResizeMode(QListView::Adjust);
        auto pal = QApplication::palette(menu);
        list->setPalette(pal);

        auto label = new QLabel();
        label->setAlignment(Qt::AlignCenter);
        label->setPalette(pal);

        l->addWidget(list);
        l->addWidget(label);
        auto *widgetaction = new QWidgetAction(this);
        widgetaction->setDefaultWidget(w);
        menu->addAction(widgetaction);

        menu->setFocusProxy(list);

        connect(list, &QListWidget::itemEntered, this, [list](QListWidgetItem *item) {
            if (list->currentItem() != item)
                list->setCurrentItem(item);
        });

        connect(list, &QListWidget::currentItemChanged, this, [this, list, label](QListWidgetItem *item) {
            if (item) {
                int currentIndex = list->row(item);
                for (int i = 0; i < list->count(); i++)
                    list->item(i)->setSelected(i <= currentIndex);
                label->setText(listLabel(currentIndex + 1));
            }
        });

        connect(list, &QListWidget::itemClicked, list, &QListWidget::itemActivated);
        connect(list, &QListWidget::itemActivated, this, [this, list, menu](QListWidgetItem *item) {
            if (item) {
                menu->close();
                emit multipleTriggered(list->row(item) + 1);
            }
        });

        connect(menu, &QMenu::aboutToShow, this, [this, list, label]() {
            list->clear();

            if (m_undoStack) {
                int maxw = 0;
                QFontMetrics fm = list->fontMetrics();
                const auto style = list->style();

                const QStringList dl = descriptionList(m_undoStack);
                for (const auto &desc : dl) {
                    (void) new QListWidgetItem(desc, list);
                    maxw = std::max(maxw, fm.horizontalAdvance(desc));
                }

                list->setMinimumWidth(maxw
                                        + style->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, list)
                                        + 2 * style->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, list)
                                        + 2 * (style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, list) + 1));

                if (list->count()) {
                    list->setCurrentItem(list->item(0));
                    list->setFocus();
                }
            }

            // we cannot resize the menu dynamically, so we need to set a minimum width now
            const auto fm = label->fontMetrics();
            label->setMinimumWidth(std::max(fm.horizontalAdvance(listLabel(1)),
                                              fm.horizontalAdvance(listLabel(100000)))
                                     + 2 * label->style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing));
        });

        new EventFilter(button, { QEvent::LanguageChange }, [this](QObject *, QEvent *) {
            if (m_undoStack)
                setDescription(m_type == Undo ? m_undoStack->undoText() : m_undoStack->redoText());
            return EventFilter::ContinueEventProcessing;
        });
        return button;
    }
    return nullptr;
}



#include "moc_mainwindow.cpp"
#include "moc_mainwindow_p.cpp"
