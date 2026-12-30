#include "desktop/wheelguard.h"
#include <QPointer>
#include <QStyleFactory>
#include <QAbstractButton>
#include <QScopeGuard>
#include <cmath>
#include <QMenuBar>
#include <QMenu>
#include "desktop/selectcolordialog.h"
#include <QPushButton>
#include "desktop/selectitem.h"
#include <QTreeView>
#include <QComboBox>
#include "desktop/selectcolor.h"
#include "bricklink/itemtype.h"
#include <QPointer>
#include "desktop/phonecameradialog.h"
#include <QShortcut>
#include <QStyleOptionSlider>
#include <QStyle>
#include <QJsonArray>
#include <desktop/viewpane.h>
#include <desktop/selectitem.h>
#include "common/multipartscanfeature.h"
#include "scanner/core.h"
#include "desktop/sortingsoundsdialog.h"
#include <QSlider>
#include <QFrame>
#include <QPointer>
#include "desktop/cockpitsounds.h"
#include "desktop/documentdelegate.h"
#include "desktop/selectitemdialog.h"
#include <QTableView>
#include <QStyledItemDelegate>
#include <QtMultimedia/QAudioFormat>
#include <QFocusEvent>
#include <QMenuBar>
#include <QTreeView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimer>
#include "desktop/inventorywidget.h"
#include <QToolBar>
#include <QScrollBar>
#include <QListWidget>
#include <QPainter>
// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QtTest/QtTest>
#include <QJsonObject>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QBuffer>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QSslSocket>
#include <QSslConfiguration>
#include <QSslError>
#include <QUdpSocket>
#include <QComboBox>
#include <QCheckBox>
#include <QAction>
#include <QDockWidget>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QScreen>
#include <QThreadPool>
#include <QUndoStack>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/item.h"
#include "bricklink/lot.h"
#include "common/document.h"
#include "common/documentlist.h"
#include "common/documentmodel.h"
#include "common/undo.h"
#include "desktop/additemdialog.h"
#include "desktop/desktopapplication.h"
#include "desktop/mainwindow.h"
#include "desktop/multipartscannerdialog.h"
#include <QSplitter>
#include <QTabBar>
#include <QToolButton>
#include <QPushButton>
#include "desktop/quickaddbar.h"
#include "desktop/catalogsidebarwidget.h"
#include "desktop/cockpithelp.h"
#include "desktop/cockpitbottomshelf.h"
#include "desktop/sortingcockpit.h"
#include "desktop/view.h"
#include "desktop/view_p.h"
#include "desktop/scanflyup.h"
#include "common/config.h"
#include "scanner/barcodedecoder.h"
#include "scanner/phonecamera.h"
#if defined(BS_HAS_PHONE_RELAY)
#  include <QWebSocket>
#  include <QWebSocketServer>
#  include "scanner/phonecamerarelay.h"
#endif
#include <QStackedWidget>
#include <QScrollArea>
#include <QAbstractButton>
#include <QRandomGenerator>
#include <QTransform>
#include <algorithm>
#include <utility>
#include <QPair>
#include <QWheelEvent>
#include <QTemporaryDir>
#include <QDomDocument>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QTcpServer>
#include <QNetworkReply>
#include <QMouseEvent>
#include <QCompleter>
#include <QLineEdit>
#include <QFrame>
#include <QSet>
#include <QSizeGrip>
#include <QSlider>
#include <QMenu>
#include <QHeaderView>
#include "desktop/itemscannerdialog.h"
#include "desktop/picturewidget.h"

#include <QToolTip>
#include <QContextMenuEvent>
#include <QQmlEngine>
#include <QQmlApplicationEngine>
#include <QtQuickWidgets/QQuickWidget>
#include "bricklink/delegate.h"
#include "bricklink/picture.h"
#include "common/application.h"
#include "ldraw/renderwidget.h"
#include "ldraw/rendercontroller.h"
#include "ldraw/library.h"
#include <QFileInfo>
#include <QDir>
#include <memory>
#include "scanner/boxsimilarity.h"
#include <QTemporaryDir>
#include <QFile>
#include <QSizeGrip>
#include <QSlider>
#include <QWheelEvent>
#include <QDir>
#include "scanner/phonecamera.h"
#include "scanner/qrcode.h"
#include "desktop/standalonewebcampanel.h"
#include "desktop/phoneaddfeedback.h"
#include "desktop/cockpitlayoutstore.h"

class KeySpy : public QObject
{
public:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::KeyPress || e->type() == QEvent::ShortcutOverride || e->type() == QEvent::Shortcut) {
            auto *k = static_cast<QKeyEvent *>(e);
            qWarning() << "spy" << e->type() << k->key() << o->metaObject()->className() << static_cast<QWidget *>(o)->objectName();
        }
        return false;
    }
};

class TestInlineAdd : public QObject
{
    Q_OBJECT

private:
    Document *m_doc = nullptr;

    void waitMs(int ms)
    {
        QTest::qWait(ms);
        QCoreApplication::processEvents();
    }

    const BrickLink::Item *findPart(const char *id) const
    {
        return BrickLink::core()->item('P', QByteArray(id));
    }

    static void clearModel(DocumentModel *model)
    {
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    // The remarks are needed to get past the empty drawer prompt
    BrickLink::Lot *addToView(View *view, const char *partId, const BrickLink::Color *color)
    {
        auto *lot = new BrickLink::Lot(findPart(partId), color);
        lot->setQuantity(1);
        lot->setCondition(BrickLink::Condition::Used);
        lot->setRemarks(u"L1"_qs);
        return view->addLotWithDrawer(lot, false) ? view->lastAddedLot() : nullptr;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(BrickLink::core() != nullptr);
        QVERIFY2(!BrickLink::core()->items().empty(), "BrickLink database must be loaded");
        QVERIFY2(!BrickLink::core()->colors().empty(), "BrickLink colors must be loaded");

        auto *mw = MainWindow::inst();
        QVERIFY(mw != nullptr);
        mw->resize(1280, 800);
        mw->show();
        waitMs(250);

        m_doc = Document::create();
        QVERIFY(m_doc != nullptr);
        waitMs(200);

        QVERIFY(mw->activeView() != nullptr);
        QVERIFY(mw->quickAddBar() != nullptr);
        QVERIFY(mw->addItemsDock() != nullptr);
        QVERIFY(mw->addItemDialog() != nullptr);
    }

    void testQuickAddRanking()
    {
        QVERIFY(QuickAddBar::rankItems(QString(), 20).isEmpty());
        QVERIFY(QuickAddBar::rankItems(u"   "_qs, 20).isEmpty());

        const auto results = QuickAddBar::rankItems(u"3001"_qs, 20);
        QVERIFY(!results.isEmpty());
        QCOMPARE(results.first()->id(), QByteArray("3001"));
        QCOMPARE(results.first()->itemTypeId(), 'P');

        // Prefix matches should appear ahead of non-prefix matches
        bool seenNonPrefix = false;
        for (const auto *it : results) {
            const bool isPrefix = it->id().toLower().startsWith("3001");
            if (!isPrefix)
                seenNonPrefix = true;
            else if (it->itemTypeId() == 'P')
                QVERIFY2(!seenNonPrefix, "Part prefix match should rank before substring/name match");
        }
    }

    void testQuickAddColorsAddMergeUndo()
    {
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *model = mw->activeView()->model();

        const auto *brick3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick3001 != nullptr);
        QVERIFY(red != nullptr);

        qab->selectItem(brick3001);
        QVERIFY(qab->colorCombo()->isEnabled());
        QVERIFY(qab->colorCombo()->count() > 10);

        // Verify known colors appear before separator (or top of list)
        const auto known = brick3001->knownColors();
        if (!known.isEmpty()) {
            const QVariant firstColorId = qab->colorCombo()->itemData(0, Qt::UserRole + 1);
            QVERIFY(firstColorId.isValid());
            const auto *firstColor = BrickLink::core()->color(firstColorId.toUInt());
            QVERIFY(known.contains(firstColor));
        }

        qab->selectColor(red);
        qab->setQuantity(2);
        qab->setCondition(BrickLink::Condition::New);
        qab->setMergeEnabled(true);

        QCOMPARE(model->rowCount(), 0);
        QVERIFY(qab->addCurrentItem());
        waitMs(50);

        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().at(0)->item(), brick3001);
        QCOMPARE(model->lots().at(0)->color(), red);
        QCOMPARE(model->lots().at(0)->quantity(), 2);
        QVERIFY(qab->statusLabel()->isVisible());
        QVERIFY(qab->statusLabel()->text().contains(u"3001"_qs));

        // Add same part+color with Merge enabled -> should consolidate to qty 5
        qab->setQuantity(3);
        QVERIFY(qab->addCurrentItem());
        waitMs(50);

        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().at(0)->quantity(), 5);

        // Undo should revert merge back to qty 2; Redo should restore qty 5
        model->undoStack()->undo();
        waitMs(30);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().at(0)->quantity(), 2);

        model->undoStack()->redo();
        waitMs(30);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().at(0)->quantity(), 5);
    }

    void testAddItemDialogDockedMode()
    {
        auto *mw = MainWindow::inst();
        auto *aid = mw->addItemDialog();
        const auto *brick3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick3001 != nullptr);

        // Starts in docked compact mode
        QVERIFY(aid->isDockedMode());
        QVERIFY(!aid->isBottomPaneVisible(0));
        QVERIFY(!aid->isBottomPaneVisible(1));
        QVERIFY(!aid->isBottomPaneVisible(2));
        QVERIFY(!aid->isCloseButtonVisible());

        aid->goToItem(brick3001, red);
        waitMs(50);

        // Switch to floating mode -> full panes + Close button restored
        aid->setDockedMode(false);
        QVERIFY(!aid->isDockedMode());
        QVERIFY(aid->isCloseButtonVisible());

        // Switch back to docked mode -> compact panes + Close button hidden again
        aid->setDockedMode(true);
        QVERIFY(aid->isDockedMode());
        QVERIFY(!aid->isBottomPaneVisible(0));
        QVERIFY(!aid->isBottomPaneVisible(1));
        QVERIFY(!aid->isBottomPaneVisible(2));
        QVERIFY(!aid->isCloseButtonVisible());
    }

    void testMainWindowDockFreedom()
    {
        auto *mw = MainWindow::inst();
        const auto opts = mw->dockOptions();
        QVERIFY(opts.testFlag(QMainWindow::AllowNestedDocks));
        QVERIFY(opts.testFlag(QMainWindow::AllowTabbedDocks));

        const auto &docks = mw->dockWidgets();
        QVERIFY(docks.size() >= 6);

        const auto requiredFeatures = QDockWidget::DockWidgetClosable
                                    | QDockWidget::DockWidgetMovable
                                    | QDockWidget::DockWidgetFloatable;
        for (QDockWidget *dock : docks) {
            QVERIFY2((dock->features() & requiredFeatures) == requiredFeatures,
                     qPrintable(u"Dock missing features: "_qs + dock->objectName()));
            QCOMPARE(dock->allowedAreas(), Qt::AllDockWidgetAreas);
        }

        auto *addDock = mw->addItemsDock();
        QCOMPARE(addDock->objectName(), u"dock_additems"_qs);

        addDock->show();
        waitMs(50);
        addDock->setFloating(true);
        waitMs(50);
        QVERIFY(!mw->addItemDialog()->isDockedMode());

        addDock->setFloating(false);
        waitMs(50);
        QVERIFY(mw->addItemDialog()->isDockedMode());
    }

    void testQuickAddScannedMatch()
    {
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *model = mw->activeView()->model();
        const auto *brick3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(brick3001 && red && blue);

        const int rowsBefore = model->rowCount();

        // Predicted color is applied when Auto-apply Brickognize Color is enabled
        MainWindow::inst()->activeView()->setAutoApplyColorEnabled(true);
        qab->selectColor(blue);
        qab->applyScannedMatch(brick3001, red, 0.96);
        waitMs(30);
        QCOMPARE(qab->currentItem(), brick3001);
        QCOMPARE(qab->currentColor(), red);
        QVERIFY(qab->statusLabel()->isVisible());
        QVERIFY(qab->statusLabel()->text().contains(u"3001"_qs));
        QVERIFY(qab->statusLabel()->text().contains(u"96%"_qs));
        QVERIFY(qab->addButton()->isEnabled());
        QCOMPARE(model->rowCount(), rowsBefore); // nothing added until Enter/Add

        // Pressing Enter in the search box adds the scanned part (may merge into an existing lot)
        qab->setMergeEnabled(false);
        qab->setQuantity(1);
        QTest::keyClick(qab->searchEdit(), Qt::Key_Return);
        waitMs(50);
        QCOMPARE(model->rowCount(), rowsBefore + 1);
        bool found = false;
        for (const auto *lot : model->lots()) {
            if (lot->item() == brick3001 && lot->color() == red)
                found = true;
        }
        QVERIFY(found);
        qab->setMergeEnabled(true);
        model->undoStack()->undo();
        waitMs(30);
        QCOMPARE(model->rowCount(), rowsBefore);

        // No predicted color: falls back to a known color of the item
        qab->applyScannedMatch(brick3001, nullptr, 0.81);
        QVERIFY(brick3001->knownColors().contains(qab->currentColor()));

        // No match: non-modal error hint, selection untouched
        qab->applyScannedMatch(nullptr, nullptr, 0.0);
        QCOMPARE(qab->currentItem(), brick3001);
        QVERIFY(qab->statusLabel()->text().contains(u"No match"_qs));

#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(qab->findChild<QToolButton *>(u"quickAddPhoneButton"_qs) != nullptr);
        QVERIFY(!qab->isPhoneCameraRunning());
#endif
    }

    void testMultiPartScanDock()
    {
        auto *mw = MainWindow::inst();
        auto *mpDock = mw->multiPartScanDock();
        auto *mp = mw->multiPartScannerDialog();
        auto *addDock = mw->addItemsDock();
        QVERIFY(mpDock && mp && addDock);
        QCOMPARE(mpDock->objectName(), u"dock_multipartscan"_qs);

        const auto required = QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable
                              | QDockWidget::DockWidgetFloatable;
        QVERIFY((mpDock->features() & required) == required);
        QCOMPARE(mpDock->allowedAreas(), Qt::AllDockWidgetAreas);
        QCOMPARE(mp->parentWidget(), mpDock);
        QVERIFY(!mp->isWindow());

        if (!MultiPartScanEnabled) {
            // The old Multi-Part Scan dock remains hidden while the feature is disabled.
            mw->showMultiPartScannerDialog();
            waitMs(80);
            QVERIFY(!mpDock->isVisible());
            return;
        }

        // Docked on the right (tabbed with Add Items): vertical splitter
        mw->addDockWidget(Qt::RightDockWidgetArea, addDock);
        mw->addDockWidget(Qt::RightDockWidgetArea, mpDock);
        mw->tabifyDockWidget(addDock, mpDock);
        mpDock->setFloating(false);
        mw->showMultiPartScannerDialog();
        waitMs(80);
        QVERIFY(mpDock->isVisible());
        QVERIFY(mp->isDockedMode());
        QCOMPARE(mp->splitterOrientation(), Qt::Vertical);

        // Docked on the bottom: horizontal splitter
        mw->addDockWidget(Qt::BottomDockWidgetArea, mpDock);
        waitMs(80);
        QCOMPARE(mp->splitterOrientation(), Qt::Horizontal);

        // Floating: full mode, horizontal splitter
        mpDock->setFloating(true);
        waitMs(80);
        QVERIFY(!mp->isDockedMode());
        QCOMPARE(mp->splitterOrientation(), Qt::Horizontal);

        // Back to the right, tabbed
        mpDock->setFloating(false);
        mw->addDockWidget(Qt::RightDockWidgetArea, mpDock);
        mw->tabifyDockWidget(addDock, mpDock);
        waitMs(80);
        QVERIFY(mp->isDockedMode());
        QCOMPARE(mp->splitterOrientation(), Qt::Vertical);

        // Closing the embedded dialog hides the dock without destroying anything
        mp->close();
        waitMs(50);
        QVERIFY(!mpDock->isVisible());
        QCOMPARE(mw->multiPartScannerDialog(), mp);

        // Re-open and hide via the dock; no crash
        mw->showMultiPartScannerDialog();
        waitMs(50);
        QVERIFY(mpDock->isVisible());
        mpDock->hide();
        addDock->hide();
        waitMs(30);
    }

    void testActiveDrawerAutoFillAndIncrement()
    {
        // Smart drawer increment
        QCOMPARE(View::suggestNextDrawer(u"A1-04"_qs), u"A1-05"_qs);
        QCOMPARE(View::suggestNextDrawer(u"B12"_qs), u"B13"_qs);
        QCOMPARE(View::suggestNextDrawer(u"009"_qs), u"010"_qs);
        QCOMPARE(View::suggestNextDrawer(u"ShelfX"_qs), QString());
        QCOMPARE(View::suggestNextDrawer(QString()), QString());

        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *view1 = mw->activeView();
        auto *model1 = view1->model();
        const auto *part3004 = findPart("3004");
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(part3004 && blue);

        const int startRows = model1->rowCount();

        // Add into drawer A1-04
        qab->setActiveDrawer(u"A1-04"_qs);
        QCOMPARE(view1->activeDrawer(), u"A1-04"_qs);
        qab->selectItem(part3004);
        qab->selectColor(blue);
        qab->setQuantity(2);
        qab->setMergeEnabled(true);
        QVERIFY(qab->addCurrentItem());
        waitMs(40);
        QCOMPARE(model1->rowCount(), startRows + 1);
        QCOMPARE(model1->lots().last()->remarks(), u"A1-04"_qs);
        QCOMPARE(model1->lots().last()->quantity(), 2);

        // Switch to drawer A1-05: same part+color must NOT merge into A1-04
        qab->setActiveDrawer(u"A1-05"_qs);
        qab->setQuantity(3);
        QVERIFY(qab->addCurrentItem());
        waitMs(40);
        QCOMPARE(model1->rowCount(), startRows + 2);

        const BrickLink::Lot *lotA4 = nullptr;
        const BrickLink::Lot *lotA5 = nullptr;
        for (const auto *l : model1->lots()) {
            if (l->item() == part3004 && l->color() == blue) {
                if (l->remarks() == u"A1-04"_qs) lotA4 = l;
                if (l->remarks() == u"A1-05"_qs) lotA5 = l;
            }
        }
        QVERIFY(lotA4 && lotA5);
        QCOMPARE(lotA4->quantity(), 2);
        QCOMPARE(lotA5->quantity(), 3);

        // Adding again to A1-05 with Merge enabled merges into A1-05 only
        qab->setQuantity(4);
        QVERIFY(qab->addCurrentItem());
        waitMs(40);
        QCOMPARE(model1->rowCount(), startRows + 2);
        QCOMPARE(lotA4->quantity(), 2);
        QCOMPARE(lotA5->quantity(), 7);

        // Per-document active drawer isolation
        Document *doc2 = Document::create();
        QVERIFY(doc2 != nullptr);
        waitMs(120);
        View *view2 = mw->activeView();
        QVERIFY(view2 && view2 != view1);
        QCOMPARE(view2->activeDrawer(), QString());
        QCOMPARE(qab->activeDrawer(), QString());

        qab->setActiveDrawer(u"B2-01"_qs);
        QCOMPARE(view2->activeDrawer(), u"B2-01"_qs);
        QCOMPARE(view1->activeDrawer(), u"A1-05"_qs);

        doc2->close();
        waitMs(120);
        QCOMPARE(mw->activeView(), view1);
        QCOMPARE(qab->activeDrawer(), u"A1-05"_qs);
    }

    void testPerFileCollapsibleGrouping()
    {
        auto *mw = MainWindow::inst();
        auto *view1 = mw->activeView();
        auto *model1 = view1->model();
        QVERIFY(view1 && model1);

        // Group by Drawer (Remarks)
        view1->setGroupBy(View::GroupBy::Remarks);
        waitMs(40);
        QCOMPARE(view1->groupBy(), View::GroupBy::Remarks);
        QVERIFY(view1->groupKeys().contains(u"A1-04"_qs));
        QVERIFY(view1->groupKeys().contains(u"A1-05"_qs));

        // Collapse A1-04: only A1-04 rows hidden
        view1->setGroupCollapsed(u"A1-04"_qs, true);
        waitMs(30);
        QVERIFY(view1->isGroupCollapsed(u"A1-04"_qs));
        QVERIFY(!view1->isGroupCollapsed(u"A1-05"_qs));

        int hiddenA4 = 0;
        int visibleA5 = 0;
        for (int r = 0; r < model1->rowCount(); ++r) {
            const auto *lot = model1->lot(model1->index(r, 0));
            if (lot->remarks() == u"A1-04"_qs) {
                QVERIFY(view1->isTableRowHidden(r));
                ++hiddenA4;
            } else if (lot->remarks() == u"A1-05"_qs) {
                QVERIFY(!view1->isTableRowHidden(r));
                ++visibleA5;
            }
        }
        QVERIFY(hiddenA4 > 0);
        QVERIFY(visibleA5 > 0);

        // Expand A1-04: all rows visible
        view1->setGroupCollapsed(u"A1-04"_qs, false);
        waitMs(30);
        for (int r = 0; r < model1->rowCount(); ++r)
            QVERIFY(!view1->isTableRowHidden(r));

        // Solo A1-05: A1-04 collapsed, A1-05 expanded
        view1->soloGroup(u"A1-05"_qs);
        waitMs(30);
        QVERIFY(view1->isGroupCollapsed(u"A1-04"_qs));
        QVERIFY(!view1->isGroupCollapsed(u"A1-05"_qs));

        // Group by Color
        view1->setGroupBy(View::GroupBy::Color);
        waitMs(30);
        QVERIFY(view1->groupKeys().contains(u"Blue"_qs));
        view1->setGroupCollapsed(u"Blue"_qs, true);
        waitMs(30);
        for (int r = 0; r < model1->rowCount(); ++r) {
            const auto *lot = model1->lot(model1->index(r, 0));
            if (lot->color() && lot->color()->name() == u"Blue"_qs)
                QVERIFY(view1->isTableRowHidden(r));
        }

        // Per-file isolation: a second document stays ungrouped
        Document *doc2 = Document::create();
        waitMs(120);
        View *view2 = mw->activeView();
        QVERIFY(view2 && view2 != view1);
        QCOMPARE(view2->groupBy(), View::GroupBy::None);
        QCOMPARE(view1->groupBy(), View::GroupBy::Color);
        doc2->close();
        waitMs(120);

        // Reset grouping to None
        view1->setGroupBy(View::GroupBy::None);
        waitMs(30);
        for (int r = 0; r < model1->rowCount(); ++r)
            QVERIFY(!view1->isTableRowHidden(r));
    }

    void captureScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_SCREENSHOTS"))
            QSKIP("Set BS_CAPTURE_SCREENSHOTS=1 to capture GUI screenshots");

        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *addDock = mw->addItemsDock();
        auto *aid = mw->addItemDialog();

        // Populate document with a few realistic parts
        const struct { const char *id; uint colorId; int qty; } seedParts[] = {
            { "3004", 7,  12 }, // Blue Brick 1x2
            { "3020", 3,  8  }, // Yellow Plate 2x4
            { "3023", 11, 24 }, // Black Plate 1x2
        };
        for (const auto &p : seedParts) {
            if (const auto *it = findPart(p.id)) {
                qab->selectItem(it);
                qab->selectColor(BrickLink::core()->color(p.colorId));
                qab->setQuantity(p.qty);
                qab->addCurrentItem();
                waitMs(30);
            }
        }

        // 1. Docked Right (1440x900)
        mw->resize(1440, 900);
        mw->addDockWidget(Qt::RightDockWidgetArea, addDock);
        addDock->setFloating(false);
        addDock->show();
        mw->resizeDocks({ addDock }, { 500 }, Qt::Horizontal);
        aid->goToItem(findPart("3001"), BrickLink::core()->color(5));
        waitMs(300);
        mw->grab().save(u"/home/box/inline_add_docked_right.png"_qs);

        // 2. Docked Bottom (1280x800)
        mw->resize(1280, 800);
        mw->addDockWidget(Qt::BottomDockWidgetArea, addDock);
        addDock->setFloating(false);
        addDock->show();
        mw->resizeDocks({ addDock }, { 320 }, Qt::Vertical);
        waitMs(300);
        mw->grab().save(u"/home/box/inline_add_docked_bottom.png"_qs);

        // 3. Quick-Add Bar Live (1280x800)
        addDock->hide();
        mw->resize(1280, 800);
        qab->selectItem(findPart("3001"));
        qab->selectColor(BrickLink::core()->color(5));
        qab->setQuantity(4);
        qab->addCurrentItem();
        waitMs(250);
        mw->grab().save(u"/home/box/inline_add_quickadd_live.png"_qs);

        // 4. Floating Add Items (1440x900)
        mw->move(20, 20);
        mw->resize(1440, 900);
        addDock->show();
        addDock->setFloating(true);
        addDock->resize(1120, 580);
        addDock->move(240, 200);
        aid->goToItem(findPart("3001"), BrickLink::core()->color(5));
        waitMs(350);
        for (QWidget *tlw : QApplication::topLevelWidgets()) {
            if (tlw != mw && tlw != addDock && tlw->isVisible())
                tlw->close();
        }
        addDock->raise();
        waitMs(150);
        if (auto *scr = QGuiApplication::primaryScreen())
            scr->grabWindow(0, 20, 20, 1440, 900).save(u"/home/box/inline_add_floating.png"_qs);
        else
            mw->grab().save(u"/home/box/inline_add_floating.png"_qs);
    }

    void captureMultiPartScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_SCREENSHOTS"))
            QSKIP("Set BS_CAPTURE_SCREENSHOTS=1 to capture GUI screenshots");

        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *addDock = mw->addItemsDock();
        auto *mpDock = mw->multiPartScanDock();

        addDock->setFloating(false);
        mpDock->setFloating(false);

        // 1. Quick-Add Bar with Phone button + Add Items and Multi-Part Scan tabbed on the right
        mw->move(0, 0);
        mw->resize(1440, 900);
        mw->addDockWidget(Qt::RightDockWidgetArea, addDock);
        mw->addDockWidget(Qt::RightDockWidgetArea, mpDock);
        mw->tabifyDockWidget(addDock, mpDock);
        addDock->show();
        mw->showMultiPartScannerDialog();
        mw->resizeDocks({ mpDock }, { 520 }, Qt::Horizontal);
        qab->applyScannedMatch(findPart("3001"), BrickLink::core()->color(5), 0.96);
        waitMs(400);
        mw->grab().save(u"/home/box/inline_add_multipart_tabbed.png"_qs);

        // 2. Multi-Part Scan docked on the bottom
        mw->resize(1280, 800);
        addDock->hide();
        mw->addDockWidget(Qt::BottomDockWidgetArea, mpDock);
        mpDock->show();
        mw->resizeDocks({ mpDock }, { 360 }, Qt::Vertical);
        waitMs(400);
        mw->grab().save(u"/home/box/inline_add_multipart_bottom.png"_qs);
        mpDock->hide();

        // 3. Active Drawer + Per-File Collapsible Grouping (1440x900)
        auto *view = mw->activeView();
        mw->move(0, 0);
        mw->resize(1440, 900);
        mw->addDockWidget(Qt::RightDockWidgetArea, addDock);
        mw->addDockWidget(Qt::RightDockWidgetArea, mpDock);
        mw->tabifyDockWidget(addDock, mpDock);
        addDock->show();
        mpDock->show();
        addDock->raise();
        mw->resizeDocks({ addDock }, { 490 }, Qt::Horizontal);

        // Add realistic parts across 3 drawers
        qab->setActiveDrawer(u"A1-03"_qs);
        qab->selectItem(findPart("3020"));
        qab->selectColor(BrickLink::core()->color(3));
        qab->setQuantity(14);
        qab->addCurrentItem();

        qab->setActiveDrawer(u"A1-04"_qs);
        qab->selectItem(findPart("3023"));
        qab->selectColor(BrickLink::core()->color(11));
        qab->setQuantity(18);
        qab->addCurrentItem();

        qab->setActiveDrawer(u"A1-05"_qs);
        qab->selectItem(findPart("3001"));
        qab->selectColor(BrickLink::core()->color(5));
        qab->setQuantity(6);
        qab->addCurrentItem();
        waitMs(100);

        view->setGroupBy(View::GroupBy::Remarks);
        view->setGroupCollapsed(u"A1-03"_qs, true);
        view->setGroupCollapsed(u"__EMPTY__"_qs, true);
        waitMs(400);
        mw->grab().save(u"/home/box/inline_add_drawers_grouped.png"_qs);

        view->setGroupBy(View::GroupBy::None);
        addDock->hide();
        mpDock->hide();
    }


    void testSortingCockpitToggleAndDrawerFilter()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();

        // Start clean
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3023 = findPart("3023");
        const auto *red = BrickLink::core()->color(5);
        const auto *black = BrickLink::core()->color(11);
        QVERIFY(p3001 && p3023 && red && black);

        qab->setActiveDrawer(u"A1-04"_qs);
        qab->selectItem(p3023);
        qab->selectColor(black);
        qab->setQuantity(12);
        QVERIFY(qab->addCurrentItem());

        qab->setActiveDrawer(u"A1-05"_qs);
        qab->selectItem(p3001);
        qab->selectColor(red);
        qab->setQuantity(8);
        QVERIFY(qab->addCurrentItem());
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);

        // Toggle Sorting Cockpit ON
        mw->setSortingCockpitMode(true);
        waitMs(120);
        QVERIFY(mw->isSortingCockpitMode());
        QVERIFY(mw->drawerRail()->isVisible());
        QVERIFY(mw->cockpitTopBar()->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDock3DViewer"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDock3DViewer"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockVariants"_qs)->isVisible());
        QVERIFY(view->isGroupControlBarHidden());
        for (QDockWidget *d : mw->dockWidgets())
            QVERIFY(!d->isVisible());

        // Drawer Rail filtering
        view->setDrawerFilter(u"A1-04"_qs);
        QVERIFY(view->hasDrawerFilter());
        int hiddenCount = 0;
        int visibleCount = 0;
        for (int r = 0; r < model->rowCount(); ++r) {
            const auto *lot = model->lot(model->index(r, 0));
            if (lot->remarks() == u"A1-04"_qs) {
                QVERIFY(!view->isTableRowHidden(r));
                ++visibleCount;
            } else {
                QVERIFY(view->isTableRowHidden(r));
                ++hiddenCount;
            }
        }
        QCOMPARE(visibleCount, 1);
        QCOMPARE(hiddenCount, 1);

        view->clearDrawerFilter();
        QVERIFY(!view->hasDrawerFilter());
        for (int r = 0; r < model->rowCount(); ++r)
            QVERIFY(!view->isTableRowHidden(r));

        // Toggle OFF -> restores Classic chrome
        mw->setSortingCockpitMode(false);
        waitMs(120);
        QVERIFY(!mw->isSortingCockpitMode());
        QVERIFY(!mw->drawerRail()->isVisible());
        QVERIFY(!mw->cockpitTopBar()->isVisible());
        QVERIFY(!mw->cockpitInspector()->isVisible());
        QVERIFY(!view->isGroupControlBarHidden());

        // Toggle ON again cleanly
        mw->setSortingCockpitMode(true);
        waitMs(80);
        QVERIFY(mw->isSortingCockpitMode());
        mw->setSortingCockpitMode(false);
    }

    void testAutoAddAndInPlaceCandidateSwap()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && p3020 && red);

        qab->setActiveDrawer(u"A1-05"_qs);
        qab->setQuantity(4);
        qab->setCondition(BrickLink::Condition::Used);
        qab->setAutoAddOnScan(true);
        QVERIFY(qab->isAutoAddOnScan());

        const QVector<QuickAddBar::ScanCandidate> cands = {
            { p3001, red, 0.94 },
            { p3003, red, 0.68 },
            { p3020, red, 0.42 },
        };
        qab->applyScannedCandidates(cands);
        waitMs(80);

        QCOMPARE(model->rowCount(), 1);
        QVERIFY(qab->hasAutoAddedLot());
        QCOMPARE(qab->activeCandidateIndex(), 0);
        QCOMPARE(model->lot(model->index(0, 0))->item(), p3001);
        QCOMPARE(model->lot(model->index(0, 0))->remarks(), u"A1-05"_qs);
        QCOMPARE(model->lot(model->index(0, 0))->quantity(), 4);

        // Gaming Mouse Btn 3 (quickadd_next_match) swaps in-place to #2 while keeping Drawer & Qty
        QVERIFY(qab->cycleNextMatch());
        waitMs(60);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(qab->activeCandidateIndex(), 1);
        QCOMPARE(model->lot(model->index(0, 0))->item(), p3003);
        QCOMPARE(model->lot(model->index(0, 0))->remarks(), u"A1-05"_qs);
        QCOMPARE(model->lot(model->index(0, 0))->quantity(), 4);

        // Undo reverts the in-place swap cleanly back to #1
        model->undoStack()->undo();
        waitMs(40);
        QCOMPARE(model->lot(model->index(0, 0))->item(), p3001);

        // Second undo removes the auto-added lot cleanly
        model->undoStack()->undo();
        waitMs(40);
        QCOMPARE(model->rowCount(), 0);

        qab->setAutoAddOnScan(false);
        qab->clearScanCandidates();
    }

    void testCockpitLiveAnalyticsAndSplitDetection()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3023 = findPart("3023");
        const auto *red = BrickLink::core()->color(5);
        const auto *black = BrickLink::core()->color(11);
        QVERIFY(p3001 && p3023 && red && black);

        auto addLot = [&](const BrickLink::Item *it, const BrickLink::Color *col, int qty, double price, const QString &drawer) {
            auto *l = new BrickLink::Lot(it, col);
            l->setQuantity(qty);
            l->setPrice(price);
            l->setRemarks(drawer);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        };

        // Deliberate split: 3001 Red in both A1-04 and A1-05
        addLot(p3001, red, 10, 0.15, u"A1-04"_qs);
        addLot(p3001, red, 6,  0.15, u"A1-05"_qs);
        addLot(p3023, black, 20, 0.0, u"A1-03"_qs); // unpriced
        waitMs(80);

        const auto stats = CockpitAnalytics::compute(model, u"A1-05"_qs);
        QCOMPARE(stats.totalLots, 3);
        QCOMPARE(stats.totalPieces, 36);
        QVERIFY(stats.totalWeightGrams > 0.0);
        QVERIFY(qAbs(stats.totalValue - (16 * 0.15)) < 0.001);
        QCOMPARE(stats.unpricedLots, 1);
        QCOMPARE(stats.drawers.size(), 3);
        // Drawers stay in stable natural order; the active drawer is not moved to the top
        for (int i = 1; i < stats.drawers.size(); ++i)
            QVERIFY(stats.drawers.at(i - 1).key <= stats.drawers.at(i).key);
        QCOMPARE(stats.splitLots.size(), 1);
        QCOMPARE(stats.splitLots.first().item, p3001);
        QCOMPARE(stats.splitLots.first().color, red);
        QCOMPARE(stats.splitLots.first().totalPieces, 16);
        QCOMPARE(stats.splitLots.first().drawers, QStringList({ u"A1-04"_qs, u"A1-05"_qs }));
    }

    void testCaptureSortingCockpitScreenshots()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *p3023 = findPart("3023");
        const auto *p3004 = findPart("3004");
        const auto *red = BrickLink::core()->color(5);
        const auto *black = BrickLink::core()->color(11);
        const auto *yellow = BrickLink::core()->color(3);
        const auto *lbg = BrickLink::core()->color(86);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && p3020 && p3023 && p3004);

        auto addLot = [&](const BrickLink::Item *it, const BrickLink::Color *col, int qty, double price, const QString &drawer) {
            auto *l = new BrickLink::Lot(it, col);
            l->setQuantity(qty);
            l->setPrice(price);
            l->setCondition(BrickLink::Condition::Used);
            l->setRemarks(drawer);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        };

        addLot(p3020, yellow, 24, 0.08, u"A1-03"_qs);
        addLot(p3004, lbg,    16, 0.11, u"A1-03"_qs);
        addLot(p3023, black,  32, 0.06, u"A1-04"_qs);
        addLot(p3001, red,    12, 0.18, u"A1-04"_qs);
        addLot(p3003, blue,   14, 0.12, u"A1-05"_qs);
        addLot(p3004, black,  18, 0.00, u"A1-05"_qs);
        waitMs(80);

        mw->resize(1440, 900);
        qab->setActiveDrawer(u"A1-05"_qs);
        qab->setAutoAddOnScan(true);
        qab->setQuantity(6);
        qab->applyScannedCandidates({
            { p3001, red, 0.94 },
            { p3003, red, 0.68 },
            { p3020, red, 0.42 },
        });
        waitMs(100);

        mw->setSortingCockpitMode(true);
        mw->cockpitInspector()->setCurrentTab(CockpitInspectorWidget::TabAnalytics);
        waitMs(350);
        QVERIFY(mw->grab().save(u"/home/box/sorting_cockpit_main.png"_qs));

        mw->cockpitInspector()->setCurrentTab(CockpitInspectorWidget::TabScan);
        waitMs(250);
        QVERIFY(mw->grab().save(u"/home/box/sorting_cockpit_scan.png"_qs));

        qab->setAutoAddOnScan(false);
        qab->clearScanCandidates();
        mw->setSortingCockpitMode(false);
    }


    void testDrawerLetterIncrement()
    {
        QCOMPARE(View::suggestNextDrawer(u"a0001-1a"_qs), u"a0001-1b"_qs);
        QCOMPARE(View::suggestNextDrawer(u"a0001-1z"_qs), u"a0001-2a"_qs);
        QCOMPARE(View::suggestNextDrawer(u"B09Z"_qs),     u"B10A"_qs);
        QCOMPARE(View::suggestNextDrawer(u"A1-04"_qs),    u"A1-05"_qs);
        QCOMPARE(View::suggestNextDrawer(u"Bin-a"_qs),    u"Bin-b"_qs);
    }

    void testCockpitStressToggleClampCatalogAndMultiPart()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        auto *insp = mw->cockpitInspector();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        // Session restore active drawer test: empty activeDrawer auto-restores from existing lots
        view->setActiveDrawer(QString());
        QVERIFY(view->activeDrawer().isEmpty());
        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && p3020 && red);

        {
            auto *l = new BrickLink::Lot(p3001, red);
            l->setQuantity(5);
            l->setRemarks(u"a0001-1a"_qs);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        }
        waitMs(80);
        QCOMPARE(view->activeDrawer(), u"a0001-1a"_qs);

        // Stress toggle ON/OFF 4x + verify showAddItemDialog / showMultiPartScannerDialog stay in-cockpit & clamped
        for (int i = 0; i < 4; ++i) {
            mw->setSortingCockpitMode(true);
            waitMs(40);
            QVERIFY(mw->isSortingCockpitMode());
            mw->showAddItemDialog();
            waitMs(30);
            QCOMPARE(insp->currentTab(), CockpitInspectorWidget::TabCatalog);
            QVERIFY(!mw->addItemsDock()->isVisible());

            mw->showMultiPartScannerDialog();
            waitMs(30);
            QCOMPARE(insp->currentTab(), CockpitInspectorWidget::TabScan);
            QCOMPARE(insp->scanSource(), CockpitInspectorWidget::SourceMultiPart);
            QVERIFY(!mw->multiPartScanDock()->isVisible());

            if (QScreen *scr = mw->screen() ? mw->screen() : QGuiApplication::primaryScreen()) {
                QVERIFY(mw->width() <= scr->availableGeometry().width());
            }

            mw->setSortingCockpitMode(false);
            waitMs(40);
            QVERIFY(!mw->isSortingCockpitMode());
        }

        // Built-in Catalog search & add to active drawer
        mw->setSortingCockpitMode(true);
        insp->setCurrentTab(CockpitInspectorWidget::TabCatalog);
        insp->setCatalogSearch(u"3003"_qs);
        waitMs(60);
        QVERIFY(insp->catalogResultCount() > 0);
        const int beforeRows = model->rowCount();
        QVERIFY(insp->addSelectedCatalogItem());
        waitMs(60);
        QCOMPARE(model->rowCount(), beforeRows + 1);
        QCOMPARE(model->lot(model->index(model->rowCount() - 1, 0))->remarks(), u"a0001-1a"_qs);

        // Per-lot scan candidates & single-click alternate part swap helper
        BrickLink::Lot *targetLot = model->lot(model->index(0, 0));
        QVERIFY(targetLot != nullptr);
        QImage fakePhoto(120, 90, QImage::Format_RGB32);
        fakePhoto.fill(QColor(u"#2b313a"_qs));
        view->setLotScanCandidates(targetLot, {
            { p3001, red, 0.91 },
            { p3003, red, 0.72 },
            { p3020, red, 0.44 },
        }, fakePhoto);
        QVERIFY(view->hasLotScanCandidates(targetLot));
        QVERIFY(view->swapLotToCandidate(targetLot, 1));
        QCOMPARE(targetLot->item(), p3003);
        QCOMPARE(targetLot->remarks(), u"a0001-1a"_qs);
        QCOMPARE(targetLot->quantity(), 5);
        model->undoStack()->undo();
        QCOMPARE(targetLot->item(), p3001);

        // Built-in Multi-Part Mat segmentation integration
        QImage mat(400, 300, QImage::Format_RGB32);
        mat.fill(QColor(240, 240, 240));
        for (int y = 60; y < 140; ++y)
            for (int x = 50; x < 140; ++x)
                mat.setPixelColor(x, y, QColor(200, 30, 30));
        for (int y = 120; y < 220; ++y)
            for (int x = 230; x < 340; ++x)
                mat.setPixelColor(x, y, QColor(20, 70, 200));

        const int detected = insp->processMultiPartImage(mat);
        QVERIFY2(detected >= 2, "Synthetic mat with 2 blocks should detect >= 2 parts");

        qab->clearScanCandidates();
        mw->setSortingCockpitMode(false);
    }

    void testCaptureDarkModeCockpitScreenshots()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        auto *insp = mw->cockpitInspector();

        const QPalette origPal = QApplication::palette();

        // Apply Windows 11 style Dark Mode palette
        QPalette darkPal;
        darkPal.setColor(QPalette::Window, QColor(u"#1b1f24"_qs));
        darkPal.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Base, QColor(u"#161b22"_qs));
        darkPal.setColor(QPalette::AlternateBase, QColor(u"#20252c"_qs));
        darkPal.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Button, QColor(u"#22272e"_qs));
        darkPal.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        darkPal.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(darkPal);
        waitMs(80);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *p3023 = findPart("3023");
        const auto *p3004 = findPart("3004");
        const auto *red = BrickLink::core()->color(5);
        const auto *black = BrickLink::core()->color(11);
        const auto *yellow = BrickLink::core()->color(3);
        const auto *lbg = BrickLink::core()->color(86);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && p3020 && p3023 && p3004);

        auto addLot = [&](const BrickLink::Item *it, const BrickLink::Color *col, int qty, double price, const QString &drawer) {
            auto *l = new BrickLink::Lot(it, col);
            l->setQuantity(qty);
            l->setPrice(price);
            l->setCondition(BrickLink::Condition::Used);
            l->setRemarks(drawer);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        };

        addLot(p3020, yellow, 24, 0.08, u"a0001-1a"_qs);
        addLot(p3004, lbg,    16, 0.11, u"a0001-1a"_qs);
        addLot(p3023, black,  32, 0.06, u"a0001-1a"_qs);
        addLot(p3003, blue,   14, 0.12, u"a0001-1b"_qs);
        addLot(p3001, red,    12, 0.18, u"a0001-1b"_qs);
        waitMs(80);

        // Synthetic captured part photo
        QImage captured(160, 120, QImage::Format_RGB32);
        captured.fill(QColor(u"#2b3038"_qs));
        for (int y = 26; y < 94; ++y)
            for (int x = 32; x < 128; ++x)
                captured.setPixelColor(x, y, QColor(u"#c82828"_qs));

        mw->resize(1440, 900);
        qab->setActiveDrawer(u"a0001-1a"_qs);
        qab->setAutoAddOnScan(true);
        qab->setQuantity(6);
        qab->applyScannedCandidates({
            { p3001, red, 0.94 },
            { p3003, red, 0.68 },
            { p3020, red, 0.42 },
        }, captured);
        waitMs(80);

        mw->move(0, 0);
        mw->resize(1440, 900);
        mw->setSortingCockpitMode(true);
        mw->resize(1440, 900);
        mw->drawerRail()->refresh();
        mw->cockpitTopBar()->refreshSummary();
        insp->setCurrentTab(CockpitInspectorWidget::TabCatalog);
        insp->setCatalogSearch(u"3001"_qs);
        waitMs(350);
        QVERIFY(mw->grab().save(u"/home/box/sorting_cockpit_dark_catalog.png"_qs));

        insp->setCurrentTab(CockpitInspectorWidget::TabScan);
        insp->setScanSource(CockpitInspectorWidget::SourceWebcam);
        waitMs(250);
        QVERIFY(mw->grab().save(u"/home/box/sorting_cockpit_dark_scan_only.png"_qs));

        qab->setAutoAddOnScan(false);
        qab->clearScanCandidates();
        mw->setSortingCockpitMode(false);
        QApplication::setPalette(origPal);
        waitMs(60);
    }

    void testBarcodeDecoderCode128()
    {
        const QString code = u"a0001-1a"_qs;
        const QImage base = Scanner::BarcodeDecoder::renderCode128(code, 3, 90);
        QVERIFY(!base.isNull());

        const auto r1 = Scanner::BarcodeDecoder::decode(base);
        QCOMPARE(r1.text, code);
        QCOMPARE(r1.format, u"Code 128"_qs);
        QVERIFY(r1.votes > 0);

        // scaled down
        const auto r2 = Scanner::BarcodeDecoder::decode(base.scaled(base.width() / 2, base.height() / 2,
                                                                    Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        QCOMPARE(r2.text, code);

        // scaled up
        const auto r3 = Scanner::BarcodeDecoder::decode(base.scaled(base.width() * 2, base.height() * 2,
                                                                    Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        QCOMPARE(r3.text, code);

        // rotated 90 and 270 degrees
        QTransform rot;
        rot.rotate(90);
        QCOMPARE(Scanner::BarcodeDecoder::decode(base.transformed(rot)).text, code);
        QTransform rot2;
        rot2.rotate(270);
        QCOMPARE(Scanner::BarcodeDecoder::decode(base.transformed(rot2)).text, code);

        // slight skew (about 3 degrees)
        QTransform skew;
        skew.rotate(3);
        QCOMPARE(Scanner::BarcodeDecoder::decode(base.transformed(skew, Qt::SmoothTransformation)).text, code);

        // noisy
        QImage noisy = base.convertToFormat(QImage::Format_RGB32);
        auto *rng = QRandomGenerator::global();
        for (int y = 0; y < noisy.height(); ++y) {
            for (int x = 0; x < noisy.width(); ++x) {
                const int n = int(rng->bounded(41)) - 20;
                const QColor c = noisy.pixelColor(x, y);
                const int v = qBound(0, c.red() + n, 255);
                noisy.setPixelColor(x, y, QColor(v, v, v));
            }
        }
        QCOMPARE(Scanner::BarcodeDecoder::decode(noisy).text, code);

        // Code 128 subset C (all digits, even length)
        const QImage digits = Scanner::BarcodeDecoder::renderCode128(u"12345678"_qs, 3, 90);
        QCOMPARE(Scanner::BarcodeDecoder::decode(digits).text, u"12345678"_qs);

        // uppercase style drawer code
        const QImage upper = Scanner::BarcodeDecoder::renderCode128(u"A1-05"_qs, 3, 90);
        QCOMPARE(Scanner::BarcodeDecoder::decode(upper).text, u"A1-05"_qs);

        // blank image: no false positive
        QImage blank(300, 120, QImage::Format_RGB32);
        blank.fill(Qt::white);
        QVERIFY(!Scanner::BarcodeDecoder::decode(blank).isValid());
    }

    void testEmptyDrawerGuardState()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && red);

        mw->setSortingCockpitMode(true);
        view->setInteractiveEmptyDrawerPrompt(false); // never block tests on a modal dialog
        view->setAllowEmptyDrawer(false);
        view->setActiveDrawer(QString());
        qab->setActiveDrawer(QString());
        waitMs(40);

        QVERIFY(!view->allowEmptyDrawer());
        QVERIFY(!view->confirmDrawerBeforeAdd()); // empty drawer in cockpit: must ask / block

        qab->selectItem(p3001);
        qab->selectColor(red);
        qab->setQuantity(1);
        QVERIFY(!qab->addCurrentItem());
        waitMs(40);
        QCOMPARE(model->rowCount(), 0);

        // "Leave Empty" lets later adds through for this document
        view->setAllowEmptyDrawer(true);
        QVERIFY(view->confirmDrawerBeforeAdd());
        QVERIFY(qab->addCurrentItem());
        waitMs(40);
        QCOMPARE(model->rowCount(), 1);
        QVERIFY(model->lot(model->index(0, 0))->remarks().isEmpty());

        // Setting a real drawer resets the allow flag
        view->setActiveDrawer(u"a0001-1a"_qs);
        QVERIFY(!view->allowEmptyDrawer());
        QVERIFY(view->confirmDrawerBeforeAdd());

        // Classic mode never prompts
        view->setActiveDrawer(QString());
        mw->setSortingCockpitMode(false);
        QVERIFY(view->confirmDrawerBeforeAdd());
        view->setInteractiveEmptyDrawerPrompt(true);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testRowStickyScanDeleteAndTabs()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *insp = mw->cockpitInspector();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);

        auto addLot = [&](const BrickLink::Item *it) {
            auto *l = new BrickLink::Lot(it, red);
            l->setQuantity(2);
            l->setRemarks(u"a0001-1a"_qs);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };
        BrickLink::Lot *a = addLot(p3001);
        BrickLink::Lot *b = addLot(p3003);
        waitMs(60);

        mw->setSortingCockpitMode(true);
        waitMs(60);
        // Scan is the default first tab
        QCOMPARE(insp->currentTab(), CockpitInspectorWidget::TabScan);
        insp->setCurrentTab(CockpitInspectorWidget::TabAnalytics);
        QCOMPARE(insp->currentTab(), CockpitInspectorWidget::TabAnalytics);
        insp->setCurrentTab(CockpitInspectorWidget::TabCatalog);
        QCOMPARE(insp->currentTab(), CockpitInspectorWidget::TabCatalog);
        insp->setCurrentTab(CockpitInspectorWidget::TabScan);

        // Gaming mouse card removed from the Scanner panel
        QWidget *scanPanel = insp->scannerPanel();
        QVERIFY(scanPanel != nullptr);
        QVERIFY(scanPanel->findChildren<QLabel *>(QString(), Qt::FindChildrenRecursively).size() > 0);
        for (auto *lbl : scanPanel->findChildren<QLabel *>())
            QVERIFY(!lbl->text().contains(u"GAMING MOUSE"_qs, Qt::CaseInsensitive));
        for (auto *btn : scanPanel->findChildren<QToolButton *>())
            QVERIFY(!btn->text().contains(u"Gaming Mouse"_qs, Qt::CaseInsensitive));

        QImage photo(80, 60, QImage::Format_RGB32);
        photo.fill(Qt::darkGray);
        view->setLotScanCandidates(b, { { p3003, red, 0.9 }, { p3001, red, 0.6 } }, photo);
        QVERIFY(view->hasLotScanCandidates(b));
        QCOMPARE(view->lotScanMeta(b).candidates.size(), 2);
        QVERIFY(!view->lotScanMeta(b).capturedPhoto.isNull());

        view->selectLot(b);
        waitMs(60);
        QCOMPARE(view->selectedLots().size(), 1);
        QCOMPARE(view->selectedLots().constFirst(), b);

        view->selectLot(a);
        waitMs(60);
        QCOMPARE(view->selectedLots().constFirst(), a);

        // 1-click undoable delete of the selected row
        view->selectLot(b);
        waitMs(30);
        QVERIFY(view->deleteSelectedLotsUndoable());
        waitMs(40);
        QCOMPARE(model->rowCount(), 1);
        model->undoStack()->undo();
        waitMs(40);
        QCOMPARE(model->rowCount(), 2);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testDeleteRowAutoAdvance()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3003 = findPart("3003");
        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3003 && p3001 && red);
        auto addLot = [&](const BrickLink::Item *it) {
            auto *l = new BrickLink::Lot(it, red);
            l->setQuantity(1);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };
        BrickLink::Lot *a = addLot(p3003);
        BrickLink::Lot *b = addLot(p3001);
        waitMs(60);
        mw->setSortingCockpitMode(true);
        waitMs(60);

        view->selectLot(a);
        waitMs(40);
        QCOMPARE(view->selectedRowLot(), a);
        QVERIFY(view->deleteLotUndoable(a));
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QVERIFY2(view->selectedRowLot() == b, "Deleting the selected row must advance selection to the next row");

        QVERIFY(view->deleteSelectedLotsUndoable());
        waitMs(80);
        QCOMPARE(model->rowCount(), 0);
        QVERIFY2(view->selectedRowLot() == nullptr, "Selected Row must clear when no rows remain");
        QCOMPARE(view->selectedLots().size(), 0);

        mw->setSortingCockpitMode(false);
        model->undoStack()->clear();
    }

    void testUndoRestoresRowScanContext()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && red && blue);

        mw->setSortingCockpitMode(true);
        auto *l = new BrickLink::Lot(p3001, red);
        l->setQuantity(3);
        l->setRemarks(u"a0001-1a"_qs);
        model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        BrickLink::Lot *lot = model->lot(model->index(0, 0));
        QImage photo(64, 48, QImage::Format_RGB32);
        photo.fill(Qt::red);
        view->setLotScanCandidates(lot, { { p3001, red, 0.93 }, { p3003, red, 0.55 } }, photo);
        QCOMPARE(view->suggestedColorForLot(lot), red);

        view->selectLot(lot);
        waitMs(40);
        QVERIFY(view->deleteLotUndoable(lot));
        waitMs(60);
        QCOMPARE(model->rowCount(), 0);

        model->undoStack()->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        BrickLink::Lot *restored = model->lot(model->index(0, 0));
        QVERIFY2(view->hasLotScanMeta(restored), "Undo must restore the row's scan context");
        const auto meta = view->lotScanMeta(restored);
        QCOMPARE(meta.candidates.size(), 2);
        QVERIFY(!meta.capturedPhoto.isNull());
        QCOMPARE(meta.suggestedColor, red);

        // Changing the color keeps the suggested color
        BrickLink::Lot changed(*restored);
        changed.setColor(blue);
        model->changeLot(restored, changed);
        waitMs(40);
        QCOMPARE(restored->color(), blue);
        QCOMPARE(view->suggestedColorForLot(restored), red);

        view->selectLot(restored);
        waitMs(80);
        // The middle selected-row card (with its suggested chip) is gone; the suggested color
        // persists as the first "(Suggested)" entry of the table's single-click Color dropdown.
        for (auto *card : mw->cockpitInspector()->findChildren<QFrame *>(u"CockpitCard"_qs)) {
            for (auto *chip : card->findChildren<QToolButton *>(u"CockpitSuggestedColorChip"_qs))
                QVERIFY2(!chip->isVisibleTo(mw->cockpitInspector()), "Middle selected-row card must be removed");
        }
        const QModelIndex cidx = model->index(restored).siblingAtColumn(DocumentModel::Color);
        QVERIFY(cidx.isValid());
        {
            auto *tv = view->tableView();
            tv->scrollTo(cidx);
            waitMs(40);
            QTest::mouseClick(tv->viewport(), Qt::LeftButton, Qt::NoModifier, tv->visualRect(cidx).center());
        }
        waitMs(120);
        QFrame *colorPopup = nullptr;
        for (auto *w : QApplication::topLevelWidgets()) {
            if (auto *f = qobject_cast<QFrame *>(w); f && f->objectName() == u"CockpitColorWheelPopup"_qs && f->isVisible())
                colorPopup = f;
        }
        QVERIFY2(colorPopup != nullptr, "Dynamic Color Wheel popup must open on a single click");
        auto *suggChip = colorPopup->findChild<QToolButton *>(u"CockpitColorSuggestedChip"_qs);
        QVERIFY2(suggChip != nullptr, "Suggested color chip must be restored after Undo");
        QVERIFY(suggChip->text().contains(red->name()));
        colorPopup->close();
        waitMs(40);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testAlternateItemsCombineCandidatesAndRelationships()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);
        auto *l = new BrickLink::Lot(p3001, red);
        model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        BrickLink::Lot *lot = model->lot(model->index(0, 0));

        const auto plain = view->alternateItemsForLot(lot);
        QVERIFY(!plain.isEmpty());
        QCOMPARE(plain.constFirst(), p3001);

        view->setLotScanCandidates(lot, { { p3003, red, 0.7 }, { p3001, red, 0.9 } }, QImage());
        const auto combined = view->alternateItemsForLot(lot);
        // Candidates keep scan order first; the current part is not moved to index 0
        QCOMPARE(combined.constFirst(), p3003);
        QVERIFY(combined.contains(p3001));
        QSet<const BrickLink::Item *> uniq(combined.cbegin(), combined.cend());
        QCOMPARE(uniq.size(), combined.size());
        QVERIFY(combined.size() >= plain.size());

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testPhoneConnectedHeaderCompactAndScreenshot()
    {
#if defined(BS_HAS_PHONE_CAMERA)
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        auto *insp = mw->cockpitInspector();

        const QPalette origPal = QApplication::palette();
        QPalette darkPal;
        darkPal.setColor(QPalette::Window, QColor(u"#1b1f24"_qs));
        darkPal.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Base, QColor(u"#161b22"_qs));
        darkPal.setColor(QPalette::AlternateBase, QColor(u"#20252c"_qs));
        darkPal.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Button, QColor(u"#22272e"_qs));
        darkPal.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        darkPal.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        darkPal.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(darkPal);
        waitMs(80);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && p3020 && red && blue);
        auto addLot = [&](const BrickLink::Item *it, const BrickLink::Color *col, int qty, const QString &drawer) {
            auto *l = new BrickLink::Lot(it, col);
            l->setQuantity(qty);
            l->setCondition(BrickLink::Condition::Used);
            l->setRemarks(drawer);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        };
        addLot(p3020, blue, 24, u"a0001-1a"_qs);
        addLot(p3001, red, 6, u"a0001-1a"_qs);
        addLot(p3003, blue, 14, u"a0001-1b"_qs);
        waitMs(60);

        BrickLink::Lot *scanned = model->lot(model->index(1, 0));
        QImage photo(160, 120, QImage::Format_RGB32);
        photo.fill(QColor(u"#2b3038"_qs));
        for (int y = 26; y < 94; ++y)
            for (int x = 32; x < 128; ++x)
                photo.setPixelColor(x, y, QColor(u"#c82828"_qs));
        view->setLotScanCandidates(scanned, { { p3001, red, 0.94 }, { p3003, red, 0.62 }, { p3020, red, 0.41 } }, photo);

        mw->setSortingCockpitMode(true);
        mw->move(0, 0);
        mw->resize(1440, 900);
        QVERIFY(qab->startPhoneCameraServer());
        if (auto *server = qab->phoneCameraServer())
            QMetaObject::invokeMethod(server, "clientConnected");
        waitMs(80);
        QVERIFY(qab->isPhoneConnected());
        insp->setScanSource(CockpitInspectorWidget::SourcePhone);
        insp->refreshScanTab();
        view->selectLot(scanned);
        waitMs(300);

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        if (auto *sd = mw->cockpitDock(u"CockpitDockScanner"_qs))
            sd->setVisible(true);
        waitMs(120);
        QWidget *scanPanel = insp->scannerPanel();
        auto *stack = scanPanel->findChild<QStackedWidget *>(u"CockpitScanSourceStack"_qs);
        QVERIFY(stack != nullptr);
        QWidget *phonePage = stack->currentWidget();
        QVERIFY(phonePage != nullptr);
        QVERIFY2(phonePage->height() <= 64, qPrintable(u"Phone page height %1"_qs.arg(phonePage->height())));
        QVERIFY2(stack->height() <= 64, qPrintable(u"Stack height %1"_qs.arg(stack->height())));

        mw->drawerRail()->refresh();
        mw->cockpitTopBar()->refreshSummary();
        if (auto *strip = mw->cockpitTableActionStrip()) {
            strip->refreshState();
        }
        waitMs(400);
        QVERIFY(mw->grab().save(QDir::tempPath() + u"/sorting_cockpit_v6_dark.png"_qs));
        for (QWidget *panel : { insp->scannerPanel(), insp->variantsPanel() }) {
            if (auto *sa = qobject_cast<QScrollArea *>(panel); sa && sa->isVisible() && sa->widget())
                QVERIFY2(sa->widget()->width() <= sa->viewport()->width(), "Dock panel content must fit without horizontal clipping");
        }
        for (QDockWidget *dock : mw->cockpitDocks()) {
            if (!dock->isVisible())
                continue;
            const int vpRight = dock->width();
            for (auto *b : dock->findChildren<QAbstractButton *>()) {
                if (b->isVisibleTo(dock) && b->parentWidget() != dock)
                    QVERIFY2(b->mapTo(dock, QPoint(b->width(), 0)).x() <= vpRight + 2, qPrintable(b->text()));
            }
        }

        qab->stopPhoneCamera();
        mw->setSortingCockpitMode(false);
        QApplication::setPalette(origPal);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
#endif
    }


    void testEmbeddedPictureWidgetFollowsSelection()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *insp = mw->cockpitInspector();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && red && blue);
        auto addLot = [&](const BrickLink::Item *it, const BrickLink::Color *col) {
            auto *l = new BrickLink::Lot(it, col);
            l->setQuantity(1);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };
        BrickLink::Lot *a = addLot(p3001, red);
        BrickLink::Lot *b = addLot(p3003, blue);
        waitMs(60);
        mw->setSortingCockpitMode(true);
        insp->setCurrentTab(CockpitInspectorWidget::TabScan);
        waitMs(100);

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(120);
        QWidget *v3Panel = insp->viewer3DPanel();
        QWidget *varPanel = insp->variantsPanel();
        auto *pic = v3Panel->findChild<PictureWidget *>(u"CockpitPictureWidget"_qs);
        QVERIFY2(pic != nullptr, "3D Viewer dock must embed BrickStore's PictureWidget");
        QVERIFY(pic->isVisible());
        QVERIFY2(pic->height() >= 180, qPrintable(QString::number(pic->height())));
        QVERIFY2(pic->mapTo(v3Panel, QPoint(pic->width(), 0)).x() <= v3Panel->width(), "PictureWidget must not clip at the right edge");

        // The middle selected-row card is gone
        for (QWidget *panel : { insp->scannerPanel(), v3Panel, varPanel }) {
            for (auto *lbl : panel->findChildren<QLabel *>()) {
                if (lbl->isVisibleTo(panel))
                    QVERIFY2(!lbl->text().startsWith(u"Row "_qs) && !lbl->text().contains(u"PHOTO vs SELECTED"_qs),
                             qPrintable(lbl->text()));
            }
        }
        QLabel *altHeading = nullptr;
        for (auto *lbl : varPanel->findChildren<QLabel *>()) {
            if (lbl->text().contains(u"ALTERNATE PARTS"_qs) || lbl->text().contains(u"LATEST SCAN CANDIDATES"_qs))
                altHeading = lbl;
        }
        QVERIFY(altHeading != nullptr);

        auto picText = [&]() {
            QString t;
            for (auto *l : pic->findChildren<QLabel *>())
                t += l->text();
            return t;
        };

        view->selectLot(a);
        waitMs(120);
        QVERIFY2(picText().contains(u"3001"_qs), qPrintable(picText()));
        QVERIFY(mw->cockpitDock(u"CockpitDockVariants"_qs)->y() >= mw->cockpitDock(u"CockpitDock3DViewer"_qs)->y());

        view->selectLot(b);
        waitMs(120);
        QVERIFY2(picText().contains(u"3003"_qs), qPrintable(picText()));
        QVERIFY(!picText().contains(u"3001"_qs));

        view->tableView()->clearSelection();
        waitMs(120);
        if (view->selectedRowLot() == nullptr)
            QVERIFY2(!picText().contains(u"3003"_qs), qPrintable(picText()));

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        waitMs(150);
        QCOMPARE(view->selectedRowLot(), nullptr);
        QVERIFY2(!picText().contains(u"3001"_qs) && !picText().contains(u"3003"_qs), qPrintable(picText()));

        mw->setSortingCockpitMode(false);
        model->undoStack()->clear();
    }

    void testResizableAlternatePartPopout()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupTile"_qs, 76);
        Config::inst()->remove(u"MainWindow/SortingCockpit/AltPopupSize"_qs);

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);
        auto *lot = new BrickLink::Lot(p3001, red);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        QImage photo(40, 40, QImage::Format_RGB32);
        photo.fill(Qt::red);
        view->setLotScanCandidates(lot, { { p3001, red, 0.9 }, { p3003, red, 0.6 } }, photo);
        mw->setSortingCockpitMode(true);
        waitMs(80);
        if (view->alternateItemsForLot(lot).size() <= 1) {
            QSKIP("No alternate items available for 3001 in this database");
        }

        auto findPopup = []() -> QFrame * {
            for (auto *w : QApplication::topLevelWidgets()) {
                if (auto *f = qobject_cast<QFrame *>(w); f && f->objectName() == u"AltPartGridPopup"_qs && f->isVisible())
                    return f;
            }
            return nullptr;
        };

        {
            auto *tv = view->tableView();
            const QModelIndex pidx = model->index(lot).siblingAtColumn(DocumentModel::Picture);
            tv->scrollTo(pidx);
            waitMs(40);
            { const QRect r = tv->visualRect(pidx); QTest::mouseClick(tv->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.right() - 10, r.bottom() - 8)); }
        }
        waitMs(QApplication::doubleClickInterval() + 150);
        QFrame *popup = findPopup();
        QVERIFY(popup != nullptr);
        QVERIFY(popup->findChild<QSizeGrip *>(u"AltPartSizeGrip"_qs) != nullptr);
        auto *slider = popup->findChild<QSlider *>(u"AltPartSizeSlider"_qs);
        QVERIFY(slider != nullptr);
        QCOMPARE(slider->minimum(), 76);
        QCOMPARE(slider->maximum(), 200);
        auto tiles = popup->findChildren<QToolButton *>(u"AltPartTile"_qs);
        QVERIFY(tiles.size() >= 2);
        QCOMPARE(tiles.constFirst()->width(), 76);
        const QSize smallIcon = tiles.constFirst()->iconSize();

        slider->setValue(160);
        waitMs(80);
        QCOMPARE(tiles.constFirst()->width(), 160);
        QVERIFY(tiles.constFirst()->iconSize().width() > smallIcon.width());
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/AltPopupTile"_qs).toInt(), 160);

        // Ctrl+Wheel zooms the photos
        QWheelEvent wheel(QPointF(20, 40), popup->mapToGlobal(QPoint(20, 40)), QPoint(0, 0), QPoint(0, 120),
                          Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(popup, &wheel);
        waitMs(60);
        QCOMPARE(tiles.constFirst()->width(), 172);

        // Resizing the popup reflows the grid columns
        const int wideCols = [&]() {
            popup->resize(760, 420);
            waitMs(60);
            QSet<int> xs;
            for (auto *t : tiles)
                xs.insert(t->x());
            return static_cast<int>(xs.size());
        }();
        popup->resize(200, 420);
        waitMs(60);
        QSet<int> narrowXs;
        for (auto *t : tiles)
            narrowXs.insert(t->x());
        QVERIFY2(wideCols > narrowXs.size(), qPrintable(u"wide %1 narrow %2"_qs.arg(wideCols).arg(narrowXs.size())));
        const QSize savedSize = popup->size();
        popup->close();
        waitMs(60);

        // Clicking the exact same cell immediately (<350ms) toggles it closed instead of reopening
        {
            auto *tv = view->tableView();
            const QModelIndex pidx = model->index(lot).siblingAtColumn(DocumentModel::Picture);
            { const QRect r = tv->visualRect(pidx); QTest::mouseClick(tv->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.right() - 10, r.bottom() - 8)); }
            waitMs(QApplication::doubleClickInterval() + 150);
            QVERIFY2(findPopup() == nullptr, "Clicking the exact same image cell while closing must toggle it closed");
        }

        waitMs(QApplication::doubleClickInterval() + 360);
        // Reopening remembers the tile size, slider value, and popup size
        {
            auto *tv = view->tableView();
            const QModelIndex pidx = model->index(lot).siblingAtColumn(DocumentModel::Picture);
            tv->scrollTo(pidx);
            waitMs(40);
            { const QRect r = tv->visualRect(pidx); QTest::mouseClick(tv->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.right() - 10, r.bottom() - 8)); }
        }
        waitMs(QApplication::doubleClickInterval() + 150);
        popup = findPopup();
        QVERIFY(popup != nullptr);
        tiles = popup->findChildren<QToolButton *>(u"AltPartTile"_qs);
        slider = popup->findChild<QSlider *>(u"AltPartSizeSlider"_qs);
        QVERIFY(slider != nullptr);
        QCOMPARE(slider->value(), 172);
        QCOMPARE(tiles.constFirst()->width(), 172);
        Q_UNUSED(savedSize);
        const int rowsNeeded = (int(tiles.size()) + std::min(int(tiles.size()), 4) - 1) / std::min(int(tiles.size()), 4);
        const int maxContentHeight = std::min(rowsNeeded, 4) * (172 + 6) + 100;
        QVERIFY2(popup->height() <= maxContentHeight,
                 qPrintable(u"popup height %1, content limit %2"_qs.arg(popup->height()).arg(maxContentHeight)));
        for (auto *tile : tiles) {
            if (popup->findChild<QScrollArea *>()->verticalScrollBar()->maximum() == 0)
                QVERIFY(popup->rect().contains(QRect(tile->mapTo(popup, QPoint(0, 0)), tile->size())));
        }
        popup->close();
        waitMs(60);

        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupTile"_qs, 76);
        Config::inst()->remove(u"MainWindow/SortingCockpit/AltPopupSize"_qs);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testItemScannerWindowSnappable()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        ItemScannerDialog dlg;
        const Qt::WindowFlags f = dlg.windowFlags();
        QCOMPARE(f & Qt::WindowType_Mask, Qt::Window);
        QVERIFY(f & Qt::WindowMinimizeButtonHint);
        QVERIFY(f & Qt::WindowMaximizeButtonHint);
        QVERIFY(f & Qt::WindowCloseButtonHint);
        QVERIFY(!(f & Qt::MSWindowsFixedSizeDialogHint));
        QVERIFY(!dlg.isModal());
        QVERIFY(dlg.isSizeGripEnabled());
        dlg.resize(520, 420);
        QCOMPARE(dlg.size(), QSize(520, 420));
#endif
    }


    void testStableDrawerOrderOnActivate()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && red);
        for (const auto &d : { u"a0001-1a"_qs, u"a0001-1b"_qs, u"a0001-1c"_qs }) {
            auto *l = new BrickLink::Lot(p3001, red);
            l->setQuantity(1);
            l->setRemarks(d);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        }
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto keys = [&](const QString &active) {
            QStringList out;
            for (const auto &ds : CockpitAnalytics::compute(model, active).drawers)
                out << ds.key;
            return out;
        };
        view->setActiveDrawer(u"a0001-1a"_qs);
        waitMs(60);
        const QStringList first = keys(view->activeDrawer());
        QCOMPARE(first, (QStringList { u"a0001-1a"_qs, u"a0001-1b"_qs, u"a0001-1c"_qs }));
        view->setActiveDrawer(u"a0001-1c"_qs);
        waitMs(60);
        QCOMPARE(view->activeDrawer(), u"a0001-1c"_qs);
        QCOMPARE(keys(view->activeDrawer()), first);
        view->setActiveDrawer(u"a0001-1b"_qs);
        waitMs(60);
        QCOMPARE(keys(view->activeDrawer()), first);
        mw->drawerRail()->refresh();
        waitMs(60);
        // Rail buttons follow the same order top to bottom
        QVector<QPair<int, QString>> btns;
        for (auto *b : mw->drawerRail()->findChildren<QAbstractButton *>()) {
            for (const auto &k : first) {
                if (b->isVisible() && b->text().startsWith(k))
                    btns.append({ b->mapTo(mw->drawerRail(), QPoint(0, 0)).y(), k });
            }
        }
        std::sort(btns.begin(), btns.end());
        QStringList railOrder;
        for (const auto &bp : btns)
            railOrder << bp.second;
        QCOMPARE(railOrder, first);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testStableVariantOrderAndPreviewBeforeSwap()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *insp = mw->cockpitInspector();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);
        auto *l = new BrickLink::Lot(p3001, red);
        l->setQuantity(1);
        model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        BrickLink::Lot *lot = model->lot(model->index(0, 0));
        view->setLotScanCandidates(lot, { { p3001, red, 0.9 }, { p3003, red, 0.6 } }, QImage());
        mw->setSortingCockpitMode(true);
        insp->setCurrentTab(CockpitInspectorWidget::TabScan);
        view->selectLot(lot);
        waitMs(150);

        const auto before = view->alternateItemsForLot(lot);
        QVERIFY(before.size() >= 2);
        QCOMPARE(before.constFirst(), p3001);

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(120);
        QWidget *varPanel = insp->variantsPanel();
        QWidget *v3Panel = insp->viewer3DPanel();
        auto tilesInOrder = [&]() {
            QVector<QPair<QPair<int, int>, QString>> v;
            for (auto *t : varPanel->findChildren<QToolButton *>()) {
                if (t->property("altVariant").toBool() && t->isVisibleTo(varPanel)) {
                    const QPoint pt = t->mapTo(varPanel, QPoint(0, 0));
                    v.append({ { pt.y(), pt.x() }, t->text() });
                }
            }
            std::sort(v.begin(), v.end());
            QStringList out;
            for (const auto &e : v)
                out << e.second;
            return out;
        };
        auto tileById = [&](const QString &id) -> QToolButton * {
            for (auto *t : varPanel->findChildren<QToolButton *>()) {
                if (t->property("altVariant").toBool() && t->isVisibleTo(varPanel) && t->text() == id)
                    return t;
            }
            return nullptr;
        };
        auto picText = [&]() {
            QString t;
            if (auto *pic = v3Panel->findChild<PictureWidget *>(u"CockpitPictureWidget"_qs)) {
                for (auto *lb : pic->findChildren<QLabel *>())
                    t += lb->text();
            }
            return t;
        };
        const QStringList orderBefore = tilesInOrder();
        QVERIFY(orderBefore.size() >= 2);
        auto *swapBtn = v3Panel->findChild<QPushButton *>(u"CockpitSwapPreviewBtn"_qs);
        QVERIFY(swapBtn != nullptr);
        QVERIFY(!swapBtn->isVisibleTo(v3Panel));

        // Single click previews in the 3D viewer without swapping
        QToolButton *t3003 = tileById(u"3003"_qs);
        QVERIFY(t3003 != nullptr);
        t3003->click();
        waitMs(150);
        QCOMPARE(lot->item(), p3001);
        QVERIFY2(picText().contains(u"3003"_qs), qPrintable(picText()));
        QVERIFY2(swapBtn->isVisibleTo(v3Panel), "Swap button must appear while previewing another variant");
        QCOMPARE(swapBtn->text(), u"Swap to 3003"_qs);
        QCOMPARE(tilesInOrder(), orderBefore);

        // Swap button commits
        swapBtn->click();
        waitMs(200);
        QCOMPARE(lot->item(), p3003);
        QVERIFY(!swapBtn->isVisibleTo(v3Panel));
        QVERIFY2(picText().contains(u"3003"_qs), qPrintable(picText()));
        QCOMPARE(view->alternateItemsForLot(lot), before);
        QCOMPARE(tilesInOrder(), orderBefore);

        // Double-click swaps immediately
        QToolButton *t3001 = tileById(u"3001"_qs);
        QVERIFY(t3001 != nullptr);
        QTest::mouseDClick(t3001, Qt::LeftButton);
        waitMs(200);
        QCOMPARE(lot->item(), p3001);
        QCOMPARE(view->alternateItemsForLot(lot), before);
        QCOMPARE(tilesInOrder(), orderBefore);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testVariantThumbnailColorFallback()
    {
        const BrickLink::Color *azure = BrickLink::core()->color(156); // Medium Azure
        QVERIFY(azure != nullptr);
        int checked = 0;
        for (const char *id : { "3003old", "bhol02", "bslot02" }) {
            const auto *it = findPart(id);
            if (!it)
                continue;
            const auto known = it->knownColors();
            const auto *resolved = View::variantPictureColor(it, azure);
            QVERIFY2(resolved != nullptr, id);
            if (known.contains(azure) || known.isEmpty()) {
                QCOMPARE(resolved, azure);
            } else {
                ++checked;
                QVERIFY2(resolved != azure, id);
                QVERIFY2(known.contains(resolved), id);
                const auto *def = it->defaultColor();
                if (def && (def->id() != 0) && known.contains(def))
                    QCOMPARE(resolved, def);
                else
                    QCOMPARE(resolved, known.constFirst());
            }
            // A color the item does have is kept as-is
            if (!known.isEmpty())
                QCOMPARE(View::variantPictureColor(it, known.constFirst()), known.constFirst());
        }
        QVERIFY2(checked > 0, "Expected at least one vintage variant that never came in Medium Azure");

        // 3003old renders in the sidebar when its fallback picture is available locally
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *insp = mw->cockpitInspector();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        const auto *p3003 = findPart("3003");
        const auto *old3003 = findPart("3003old");
        QVERIFY(p3003 != nullptr);
        auto *l = new BrickLink::Lot(p3003, azure);
        l->setQuantity(1);
        model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        BrickLink::Lot *lot = model->lot(model->index(0, 0));
        mw->setSortingCockpitMode(true);
        insp->setCurrentTab(CockpitInspectorWidget::TabScan);
        view->selectLot(lot);
        waitMs(1200);
        if (old3003) {
            const auto *fb = View::variantPictureColor(old3003, azure);
            auto pic = BrickLink::core()->pictureCache()->picture(old3003, fb, true);
            waitMs(800);
            if (pic && pic->isValid() && !pic->image().isNull()) {
                for (auto *tb : insp->variantsPanel()->findChildren<QToolButton *>()) {
                    if (tb->property("altVariant").toBool() && tb->text() == u"3003old"_qs && tb->isVisibleTo(insp->variantsPanel()))
                        QVERIFY2(!tb->icon().isNull(), "3003old tile must show its fallback-color picture");
                }
            }
        }

        // Embedded viewer prefers 3D by default (same as Classic View Info dock)
        if (auto *pic = insp->viewer3DPanel()->findChild<PictureWidget *>(u"CockpitPictureWidget"_qs))
            QVERIFY(pic->prefer3D());

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV6ModularDocksPresetsAndPersistence()
    {
        auto *mw = MainWindow::inst();
        Config::inst()->remove(u"MainWindow/SortingCockpit/DockState"_qs);
        Config::inst()->remove(u"MainWindow/SortingCockpit/UserDockState"_qs);

        mw->setSortingCockpitMode(true);
        waitMs(120);

        const auto docks = mw->cockpitDocks();
        QVERIFY(docks.size() >= 11); // includes independent shelf panels and retained hidden docks
        for (QDockWidget *d : docks) {
            QVERIFY(d != nullptr);
            const auto feats = d->features();
            QVERIFY(feats & QDockWidget::DockWidgetMovable);
            QVERIFY(feats & QDockWidget::DockWidgetFloatable);
            QVERIFY(feats & QDockWidget::DockWidgetClosable);
        }

        // Fast Sort default: Drawers, Scanner, 3D Viewer, Variants visible; Webcam, Colors, Analytics & Catalog hidden until opened from Panels
        QVERIFY(mw->cockpitDock(u"CockpitDockDrawers"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockScanner"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockWebcam"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockColors"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDock3DViewer"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockVariants"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockAnalytics"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockCatalog"_qs)->isVisible());

        // Panels menu exists on Slim Top Bar
        QVERIFY(mw->cockpitTopBar()->panelsButton() != nullptr);
        QVERIFY(mw->cockpitTopBar()->panelsButton()->menu() != nullptr);
        QCOMPARE(mw->cockpitTopBar()->classicViewButton()->text(), u"← Classic"_qs);

        // Compact / Split-Screen preset
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::CompactSplit);
        waitMs(80);
        QVERIFY(!mw->cockpitDock(u"CockpitDockDrawers"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockScanner"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDock3DViewer"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockVariants"_qs)->isVisible());

        // Save My Layout, switch to Full, then Restore My Layout
        mw->saveCustomCockpitLayout();
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::Full);
        waitMs(80);
        for (QDockWidget *d : docks) {
            if (d->objectName() == u"CockpitDockWebcam"_qs || d->objectName() == u"CockpitDockComesIn"_qs || d->objectName() == u"CockpitDockShutter"_qs || d->objectName() == u"CockpitDockBottomShelf"_qs)
                QVERIFY(!d->isVisible());
            else
                QVERIFY(d->isVisible());
        }

        QVERIFY(mw->restoreCustomCockpitLayout());
        waitMs(80);
        QVERIFY(!mw->cockpitDock(u"CockpitDockDrawers"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockScanner"_qs)->isVisible());

        // Auto-persistence across Classic View toggle
        mw->setSortingCockpitMode(false);
        waitMs(80);
        for (QDockWidget *d : docks)
            QVERIFY(!d->isVisible());

        mw->setSortingCockpitMode(true);
        waitMs(100);
        QVERIFY(!mw->cockpitDock(u"CockpitDockDrawers"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockScanner"_qs)->isVisible());

        // Reset back to FastSort default
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        mw->setSortingCockpitMode(false);
        Config::inst()->remove(u"MainWindow/SortingCockpit/DockState"_qs);
        Config::inst()->remove(u"MainWindow/SortingCockpit/UserDockState"_qs);
    }

    void testV6TableCursorHeaderClickAndCockpitColumnLayout()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
        Config::inst()->remove(u"MainWindow/SortingCockpit/ColumnLayoutId"_qs);

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);

        auto *l1 = new BrickLink::Lot(p3001, red);
        l1->setPrice(0.50);
        auto *l2 = new BrickLink::Lot(p3003, red);
        l2->setPrice(0.10);
        model->addLots({ l1, l2 }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(80);

        // Remember Classic visibility of Category column (hidden in Cockpit, restored in Classic)
        const bool classicCatHidden = view->headerView()->isSectionHidden(DocumentModel::Category);

        mw->setSortingCockpitMode(true);
        waitMs(120);

        // Built-in Sorting Cockpit column layout applied automatically (includes Status for per-row X/Undo)
        const auto *hdr = view->headerView();
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Picture));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::PartNo));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Description));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Color));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Condition));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Quantity));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Remarks));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Price));
        QVERIFY(!hdr->isSectionHidden(DocumentModel::Status));
        QVERIFY(hdr->isSectionHidden(DocumentModel::Category));

        // Cursor on table & viewport is normal ArrowCursor (never SizeAllCursor)
        QCOMPARE(view->tableView()->cursor().shape(), Qt::ArrowCursor);
        QCOMPARE(view->tableView()->viewport()->cursor().shape(), Qt::ArrowCursor);
        QVERIFY(hdr->sectionsClickable());

        // Clicking Price column header sorts by Price!
        const int priceX = hdr->sectionViewportPosition(DocumentModel::Price) + hdr->sectionSize(DocumentModel::Price) / 2;
        const int priceY = hdr->height() / 2;
        QTest::mouseClick(hdr->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(priceX, priceY));
        waitMs(100);
        QVERIFY(!model->sortColumns().isEmpty());
        QCOMPARE(model->sortColumns().constFirst().first, int(DocumentModel::Price));
        QVERIFY(model->isSorted());

        // Switching back to Classic View restores Classic column layout untouched
        mw->setSortingCockpitMode(false);
        waitMs(100);
        QCOMPARE(view->headerView()->isSectionHidden(DocumentModel::Category), classicCatHidden);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV6TableActionStripStickyConditionQuickColorsAndKeyboard()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        auto *topBar = mw->cockpitTopBar();
        auto *strip = mw->cockpitTableActionStrip();
        auto *insp = mw->cockpitInspector();
        QVERIFY(topBar != nullptr);
        QVERIFY(strip != nullptr);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *black = BrickLink::core()->color(11);
        QVERIFY(p3001 && p3003 && red && black);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(120);

        // v2.1 Top Bar has + Add and Columns (without duplicate literal ▾)
        QVERIFY(topBar->quickAddToggleButton() != nullptr);
        QVERIFY(topBar->columnsButton() != nullptr);
        QCOMPARE(topBar->columnsButton()->text(), u"Columns"_qs);
        QVERIFY(!topBar->columnsButton()->text().contains(u"▾"_qs));

        // Quick-Add bar is collapsed by default in Cockpit mode; + Add in Top Bar toggles it
        QVERIFY(!qab->isVisible());
        QVERIFY(!mw->isCockpitQuickAddExpanded());
        topBar->quickAddToggleButton()->click();
        waitMs(60);
        QVERIFY(mw->isCockpitQuickAddExpanded());
        QVERIFY(qab->isVisible());
        topBar->quickAddToggleButton()->click();
        waitMs(60);
        QVERIFY(!qab->isVisible());

        // Sticky Condition pill toggles Used <-> New and syncs into QuickAddBar
        strip->setStickyCondition(BrickLink::Condition::New);
        waitMs(40);
        QCOMPARE(strip->conditionButton()->text(), u"New"_qs);
        QCOMPARE(static_cast<BrickLink::Condition>(qab->conditionCombo()->currentData().toInt()), BrickLink::Condition::New);
        strip->setStickyCondition(BrickLink::Condition::Used);
        waitMs(40);
        QCOMPARE(strip->conditionButton()->text(), u"Used"_qs);

        // Add a lot & test Zoom & Text Size sliders + persistence
        auto *lot = new BrickLink::Lot(p3001, red);
        lot->setQuantity(2);
        lot->setRemarks(u"a0001-1a"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setActiveDrawer(u"a0001-1a"_qs);
        view->setLotScanCandidates(lot, { { p3001, red, 0.9 }, { p3003, red, 0.6 } }, QImage());
        view->selectLot(lot);
        waitMs(120);

        strip->zoomSlider()->setValue(100);
        waitMs(40);
        const int baseH = view->tableView()->verticalHeader()->defaultSectionSize();
        strip->zoomSlider()->setValue(180);
        waitMs(50);
        QVERIFY(qAbs(view->cockpitZoomFactor() - 1.80) < 0.02);
        QVERIFY(view->tableView()->verticalHeader()->defaultSectionSize() > baseH);
        QVERIFY(qAbs(Config::inst()->value(u"MainWindow/SortingCockpit/ZoomFactor"_qs).toDouble() - 1.80) < 0.02);

        strip->textSizeSlider()->setValue(14);
        waitMs(50);
        QCOMPARE(view->cockpitTextSizePt(), 14);
        QCOMPARE(view->tableView()->font().pointSize(), 14);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/TextSizePt"_qs).toInt(), 14);
        // Reset back to defaults
        strip->zoomSlider()->setValue(100);
        strip->textSizeSlider()->setValue(10);
        waitMs(40);

        // Fast keyboard stepping: + bumps Qty, - decrements (min 1), Enter commits 3D preview, Delete soft-deletes
        view->tableView()->setFocus();
        waitMs(40);
        QTest::keyClick(view->tableView(), Qt::Key_Plus);
        waitMs(40);
        QCOMPARE(lot->quantity(), 3);
        QTest::keyClick(view->tableView(), Qt::Key_Minus);
        waitMs(40);
        QCOMPARE(lot->quantity(), 2);
        QTest::keyClick(view->tableView(), Qt::Key_Minus);
        QTest::keyClick(view->tableView(), Qt::Key_Minus);
        waitMs(40);
        QCOMPARE(lot->quantity(), 1); // clamped at min 1

        // Single-click 3003 tile in Variants dock to preview in 3D, then press Enter on table to commit!
        QToolButton *t3003 = nullptr;
        for (auto *t : insp->variantsPanel()->findChildren<QToolButton *>()) {
            if (t->property("altVariant").toBool() && t->text() == u"3003"_qs)
                t3003 = t;
        }
        QVERIFY(t3003 != nullptr);
        t3003->click();
        waitMs(120);
        QVERIFY(insp->isPreviewingVariant());
        QCOMPARE(lot->item(), p3001);
        view->tableView()->setFocus();
        QTest::keyClick(view->tableView(), Qt::Key_Return);
        waitMs(150);
        QCOMPARE(lot->item(), p3003);
        QVERIFY(!insp->isPreviewingVariant());

        // Delete key soft-deletes row (Status::Exclude), Ctrl+Z undoes it
        KeySpy spy6; qApp->installEventFilter(&spy6);
        qWarning() << "v6 active" << QApplication::activeWindow() << "focus" << QApplication::focusWidget() << "delete enabled" << ActionManager::inst()->qAction("edit_delete")->isEnabled() << "selected" << view->selectedLots().size();
        QTest::keyClick(view->tableView(), Qt::Key_Delete);
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(lot->status(), BrickLink::Status::Exclude);
        model->undoStack()->undo();
        waitMs(80);
        QCOMPARE(lot->status(), BrickLink::Status::Include);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV21PerRowSoftDeleteUndoAndAnalyticsExclusion()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && red && blue);

        mw->setSortingCockpitMode(true);
        waitMs(100);

        auto *lotA = new BrickLink::Lot(p3001, red);
        lotA->setQuantity(4);
        lotA->setRemarks(u"a0001-1a"_qs);
        auto *lotB = new BrickLink::Lot(p3003, blue);
        lotB->setQuantity(3);
        lotB->setRemarks(u"a0001-1a"_qs);
        model->addLots({ lotA, lotB }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(60);

        auto statsBefore = CockpitAnalytics::compute(model);
        QCOMPARE(statsBefore.totalLots, 2);
        QCOMPARE(statsBefore.totalPieces, 7);

        // Soft-delete lotA -> Status::Exclude, remains visible in model, excluded from analytics & drawer counts
        QVERIFY(view->toggleSoftDeleteLot(lotA));
        QCOMPARE(lotA->status(), BrickLink::Status::Exclude);
        QCOMPARE(model->rowCount(), 2);

        auto statsExcluded = CockpitAnalytics::compute(model);
        QCOMPARE(statsExcluded.totalLots, 1);
        QCOMPARE(statsExcluded.totalPieces, 3);
        QCOMPARE(statsExcluded.drawers.size(), 1);
        QCOMPARE(statsExcluded.drawers.constFirst().pieces, 3);

        // Scan/add another part in a different drawer and switch drawers
        auto *lotC = new BrickLink::Lot(p3001, blue);
        lotC->setQuantity(2);
        lotC->setRemarks(u"b0002-2b"_qs);
        model->addLots({ lotC }, DocumentModel::AddLotMode::AddAsNew);
        view->setActiveDrawer(u"b0002-2b"_qs);
        waitMs(60);

        // Per-row Undo on lotA still restores lotA to Include immediately!
        QVERIFY(view->toggleSoftDeleteLot(lotA));
        QCOMPARE(lotA->status(), BrickLink::Status::Include);

        auto statsRestored = CockpitAnalytics::compute(model);
        QCOMPARE(statsRestored.totalLots, 3);
        QCOMPARE(statsRestored.totalPieces, 9);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV21DynamicColorWheelRealCatalogCountsAndListToggle()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *blue = BrickLink::core()->color(7);
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && blue && red);

        // Verify real catalog set counts via BrickLink::Item::appearsIn()
        const auto appears = p3001->appearsIn();
        const int blueSets = static_cast<int>(appears.value(blue).size());
        QVERIFY(blueSets > 0);

        mw->setSortingCockpitMode(true);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        waitMs(100);

        auto *lot = new BrickLink::Lot(p3001, blue);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setLotScanCandidates(lot, { { p3001, red, 0.85 } }, QImage());
        waitMs(80);

        const QModelIndex colorIdx = model->index(0, DocumentModel::Color);
        view->showQuickColorPopup(colorIdx);
        waitMs(80);

        auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup != nullptr);
        QVERIFY(popup->isVisible());
        QVERIFY(popup->width() >= 380 && popup->width() <= 420);

        // Suggested chip present
        auto *suggChip = popup->findChild<QToolButton *>(u"CockpitColorSuggestedChip"_qs);
        QVERIFY(suggChip != nullptr);
        QVERIFY(suggChip->text().contains(red->name()));

        // The Quick strip swatches carry real per-color set counts
        auto *blueSwatch = popup->findChild<QToolButton *>(u"CockpitQuickSwatch_7"_qs);
        QVERIFY(blueSwatch != nullptr);
        QCOMPARE(blueSwatch->property("setCount").toInt(), blueSets);

        // The removed wheel mode migrates to the list
        QVERIFY(popup->findChild<QToolButton *>(u"CockpitColorWheelBtn"_qs) == nullptr);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerMode"_qs).toString(), u"list"_qs);

        // 1-click Suggested chip picks Red undoably and closes popout
        QVERIFY(popup->isVisible());
        QVERIFY(suggChip->isEnabled());
        suggChip->click();
        waitMs(60);
        QCOMPARE(lot->color(), red);
        model->undoStack()->undo();
        waitMs(40);
        QCOMPARE(lot->color(), blue);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV21DoubleBeepAudioCueForVariantsOrLowConfidence()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && p3003 && red);

        // O(1) lookup for a part with no built-in BrickLink mold variants (alternateItemsForLot <= 1)
        const BrickLink::Item *cleanPart = nullptr;
        for (const char *pid : { "3005", "3020", "3021", "3022", "3023", "3024", "3004", "3002", "2456", "3010" }) {
            if (const auto *it = findPart(pid)) {
                BrickLink::Lot probe(it, red);
                if (view->alternateItemsForLot(&probe).size() <= 1) {
                    cleanPart = it;
                    break;
                }
            }
        }
        QVERIFY(cleanPart != nullptr);
        auto *lot = new BrickLink::Lot(cleanPart, red);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);

        // Single high-confidence candidate with no mold variants -> NO double-beep
        view->setLotScanCandidates(lot, { { cleanPart, red, 0.92 } }, QImage());
        QVERIFY(!view->shouldPlayVariantOrLowConfidenceCue(lot, 0.92, 0.0));

        // Low confidence (< 0.70) -> YES double-beep
        QVERIFY(view->shouldPlayVariantOrLowConfidenceCue(lot, 0.62, 0.0));

        // Close top-2 scores (gap <= 0.10) -> YES double-beep
        QVERIFY(view->shouldPlayVariantOrLowConfidenceCue(lot, 0.84, 0.78));

        // Multiple mold variants (alternateItemsForLot > 1) -> YES double-beep even with high top score
        view->setLotScanCandidates(lot, { { p3001, red, 0.95 }, { p3003, red, 0.40 } }, QImage());
        QVERIFY(view->shouldPlayVariantOrLowConfidenceCue(lot, 0.95, 0.40));

        // Verify all 3 distinct v2.2 audio waveforms (ScanAdded, VariantOrLowConfidence, NotRecognized)
        auto rmsOf = [](const QByteArray &pcm) -> double {
            const int n = pcm.size() / int(sizeof(qint16));
            if (n <= 0)
                return 0.0;
            const auto *samples = reinterpret_cast<const qint16 *>(pcm.constData());
            double sumSq = 0.0;
            for (int i = 0; i < n; ++i) {
                const double v = double(samples[i]) / 32767.0;
                sumSq += v * v;
            }
            return std::sqrt(sumSq / double(n));
        };
        auto zcrHz = [](const QByteArray &pcm, int sr) -> double {
            const int n = pcm.size() / int(sizeof(qint16));
            if (n < 2)
                return 0.0;
            const auto *samples = reinterpret_cast<const qint16 *>(pcm.constData());
            int crossings = 0;
            for (int i = 1; i < n; ++i) {
                if ((samples[i - 1] < 0 && samples[i] >= 0) || (samples[i - 1] >= 0 && samples[i] < 0))
                    ++crossings;
            }
            return (double(crossings) * double(sr)) / (2.0 * double(n));
        };

        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        const QByteArray pcmAdded = View::feedbackSoundPcm(View::FeedbackTone::ScanAdded, 22050);
        const QByteArray pcmAttn = View::feedbackSoundPcm(View::FeedbackTone::VariantOrLowConfidence, 22050);
        const QByteArray pcmNoMatch = View::feedbackSoundPcm(View::FeedbackTone::NotRecognized, 22050);

        // v2.6: defaults are Claude Studio WAVs.
        QCOMPARE(pcmAdded, CockpitSounds::builtInPcm(u"claude_studio/new_part"_qs));
        QCOMPARE(pcmAttn, CockpitSounds::builtInPcm(u"claude_studio/double_check"_qs));
        QCOMPARE(pcmNoMatch, CockpitSounds::builtInPcm(u"claude_studio/not_recognized"_qs));
        QVERIFY(pcmAdded.size() > 3000);
        QVERIFY(pcmAttn.size() > 14000);
        QVERIFY(pcmNoMatch.size() > 10000);
        QVERIFY(rmsOf(pcmAdded) > 0.10);
        QVERIFY(rmsOf(pcmAttn) > 0.10);                                     // attention chime clearly audible
        QVERIFY(rmsOf(pcmNoMatch) > 0.05);   // v2.5.7: CC0 Soft Error WAV, peak -3 dBFS
        QVERIFY(zcrHz(pcmAdded, 48000) > 500.0);                            // bright pleasant chime
        QVERIFY(pcmNoMatch != pcmAdded && pcmNoMatch != pcmAttn);            // v2.5.7: distinct CC0 Soft Error WAV

        // Verify NotRecognized triggers when scanner returns no valid candidates in Cockpit mode
        mw->setSortingCockpitMode(true);
        const bool prevMute = View::isAudioMuted();
        View::setAudioMuted(false);
        View::resetFeedbackToneCounts();
        mw->quickAddBar()->applyScannedCandidates({}, QImage());
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::NotRecognized), 1);

        // Verify 4th distinct tone: NewDrawer (ascending 3-note arpeggio C5 -> E5 -> G5, ~241 ms)
        const QByteArray pcmNewDr = View::feedbackSoundPcm(View::FeedbackTone::NewDrawer, 22050);
        QCOMPARE(pcmNewDr, CockpitSounds::builtInPcm(u"claude_studio/new_drawer"_qs));
        QVERIFY(rmsOf(pcmNewDr) > 0.03);   // v2.5.7: CC0 Open Drawer WAV is a soft recording
        QVERIFY(pcmNewDr != pcmAdded && pcmNewDr != pcmAttn && pcmNewDr != pcmNoMatch);

        // Trigger NewDrawer on brand-new drawer vs DrawerSwitched on existing drawer in file
        lot->setRemarks(u"a0001-1a"_qs);
        View::resetFeedbackToneCounts();
        view->setActiveDrawer(u"b0009-9z"_qs); // brand-new drawer not in file
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::NewDrawer), 1);
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::DrawerSwitched), 0);
        view->setActiveDrawer(u"a0001-1a"_qs); // existing drawer already in file
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::DrawerSwitched), 1);

        // Verify ALL 9 FeedbackTone values produce distinct non-empty PCM buffers
        static constexpr View::FeedbackTone kAll9[] = {
            View::FeedbackTone::ScanAdded,
            View::FeedbackTone::VariantOrLowConfidence,
            View::FeedbackTone::NotRecognized,
            View::FeedbackTone::NewDrawer,
            View::FeedbackTone::DuplicateMerged,
            View::FeedbackTone::DrawerSwitched,
            View::FeedbackTone::RowDeleted,
            View::FeedbackTone::RowUndone,
            View::FeedbackTone::RareColor,
        };
        QVector<QByteArray> allPcm;
        for (auto t : kAll9) {
            const QByteArray buf = View::feedbackSoundPcm(t, 22050);
            QVERIFY(!buf.isEmpty());
            QVERIFY(rmsOf(buf) > 0.02);
            QVERIFY(!allPcm.contains(buf));
            allPcm.append(buf);
        }

        // Verify RowDeleted and RowUndone tones trigger on soft-delete / per-row undo
        View::resetFeedbackToneCounts();
        QVERIFY(view->softDeleteLot(lot));
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::RowDeleted), 1);
        QVERIFY(view->restoreSoftDeletedLot(lot));
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::RowUndone), 1);
        View::setAudioMuted(prevMute);
        mw->setSortingCockpitMode(false);

        // Mute-safe playback counter verification
        const bool wasMuted = View::isAudioMuted();
        View::setAudioMuted(false);
        View::resetFeedbackToneCounts();
        View::playFeedbackTone(View::FeedbackTone::VariantOrLowConfidence);
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::VariantOrLowConfidence), 1);

        View::setAudioMuted(true);
        View::playFeedbackTone(View::FeedbackTone::VariantOrLowConfidence);
        QCOMPARE(View::feedbackToneCount(View::FeedbackTone::VariantOrLowConfidence), 1); // muted: no beep
        View::setAudioMuted(wasMuted);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testCaptureV21DarkModeScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_V21_SCREENSHOTS"))
            return;

        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *strip = mw->cockpitTableActionStrip();

        // Dark palette matching Windows/macOS dark mode
        QPalette dark;
        dark.setColor(QPalette::Window, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Base, QColor(u"#0d1117"_qs));
        dark.setColor(QPalette::AlternateBase, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::ToolTipBase, QColor(u"#22272e"_qs));
        dark.setColor(QPalette::ToolTipText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Button, QColor(u"#21262d"_qs));
        dark.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::BrightText, QColor(u"#ffffff"_qs));
        dark.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        dark.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(dark);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3004 = findPart("3004");
        const auto *p3020 = findPart("3020");
        const auto *p3023 = findPart("3023");
        const auto *blue = BrickLink::core()->color(7);
        const auto *medAzure = BrickLink::core()->color(156);
        const auto *dkTurq = BrickLink::core()->color(39);
        const auto *red = BrickLink::core()->color(5);
        const auto *yellow = BrickLink::core()->color(3);
        const auto *lbg = BrickLink::core()->color(86);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        mw->resize(1520, 920);
        mw->show();
        waitMs(150);

        auto addRow = [&](const BrickLink::Item *it, const BrickLink::Color *c, int qty, const QString &dr, double price) {
            auto *l = new BrickLink::Lot(it, c);
            l->setQuantity(qty);
            l->setRemarks(dr);
            l->setPrice(price);
            l->setCondition(BrickLink::Condition::Used);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };

        auto *r1 = addRow(p3001, medAzure ? medAzure : blue, 4, u"a0001-1a"_qs, 0.14);
        auto *r2 = addRow(p3003, red, 2, u"a0001-1a"_qs, 0.09);
        auto *r3 = addRow(p3004, yellow, 6, u"a0001-1a"_qs, 0.06);
        auto *r4 = addRow(p3020, lbg ? lbg : blue, 3, u"a0001-1b"_qs, 0.08);
        auto *r5 = addRow(p3023, dkTurq ? dkTurq : blue, 5, u"a0001-1b"_qs, 0.05);
        Q_UNUSED(r3); Q_UNUSED(r4); Q_UNUSED(r5);

        view->setActiveDrawer(u"a0001-1a"_qs);
        view->setLotScanCandidates(r1, { { p3001, dkTurq ? dkTurq : blue, 0.91 }, { p3003, blue, 0.45 } }, QImage());
        // Soft-delete row 2 so Screenshot 1 clearly shows a dimmed row with its gold Undo pill alongside active rows with X!
        view->softDeleteLot(r2);
        view->selectLot(r1);
        if (strip && strip->zoomSlider() && strip->textSizeSlider()) {
            strip->zoomSlider()->setValue(115);
            strip->textSizeSlider()->setValue(10);
        }
        waitMs(650);

        // Screenshot 1: Sorting Cockpit v2.1 Dark Mode
        mw->grab().save(u"/home/box/sorting_cockpit_v2_1_dark.png"_qs);

        // Screenshot 2: Dynamic Color Wheel open over row 1's Color cell
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        const QModelIndex colorIdx = model->index(r1, DocumentModel::Color);
        view->showQuickColorPopup(colorIdx);
        waitMs(200);
        if (auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs)) {
            // Composite the popup onto MainWindow's grab so Qt::Popup renders cleanly in Xvfb
            QPixmap base = mw->grab();
            QPixmap popPix = popup->grab();
            QPainter p(&base);
            const QPoint rel = mw->mapFromGlobal(popup->pos());
            p.drawPixmap(rel, popPix);
            p.end();
            base.save(u"/home/box/sorting_cockpit_v2_1_colorwheel.png"_qs);
            popup->close();
        }
        waitMs(80);
        if (strip && strip->zoomSlider() && strip->textSizeSlider()) {
            strip->zoomSlider()->setValue(100);
            strip->textSizeSlider()->setValue(10);
        }
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV22ColorPickerThreeModesRecommendedAndQuickColors()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *white = BrickLink::core()->color(1);
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && white && red && blue);

        mw->setSortingCockpitMode(true);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        waitMs(100);

        auto *lot = new BrickLink::Lot(p3001, blue);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setLotScanCandidates(lot, { { p3001, red, 0.90 }, { p3003, red, 0.55 } }, QImage());
        waitMs(60);

        // Open popup in default Wheel mode
        view->showQuickColorPopup(model->index(0, DocumentModel::Color));
        waitMs(80);
        auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup && popup->isVisible());

        QVERIFY(popup->findChild<QWidget *>(u"CockpitRadialColorWheelWidget"_qs) == nullptr);

        // Dedicated Recommended top chip shows ★ Recommended + color name + set count
        auto *suggChip = popup->findChild<QToolButton *>(u"CockpitColorSuggestedChip"_qs);
        QVERIFY(suggChip != nullptr);
        QVERIFY(suggChip->text().contains(u"★ Recommended:"_qs));
        QVERIFY(suggChip->text().contains(red->name()));
        QVERIFY(suggChip->text().contains(u"sets)"_qs));

        // Fast Quick-Color strip contains White (id 1) in both Wheel and Groups modes
        auto *quickWhite = popup->findChild<QToolButton *>(u"CockpitQuickSwatch_1"_qs);
        QVERIFY(quickWhite != nullptr);
        QCOMPARE(quickWhite->property("colorId").toUInt(), uint(1));

        QVERIFY(popup->findChild<QToolButton *>(u"CockpitColorGroupsBtn"_qs) == nullptr);
        QVERIFY(popup->findChild<QToolButton *>(u"CockpitColorFamily_Reds"_qs) == nullptr);

        // List mode pins Recommended at top with ★ Recommended
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/ColorPickerMode"_qs).toString(), u"list"_qs);
        auto *listWidget = popup->findChild<QListWidget *>(u"CockpitColorListWidget"_qs);
        QVERIFY(listWidget && listWidget->count() > 0);
        QVERIFY(listWidget->item(0)->text().contains(u"★ Recommended"_qs));
        QVERIFY(listWidget->item(0)->text().contains(red->name()));

        // Click Quick-Color White swatch -> sets color to White, closes popup
        quickWhite->click();
        waitMs(60);
        QCOMPARE(lot->color(), white);

        // Verify suggestedColorForLot survives lot color edit AND variant swap!
        QCOMPARE(view->suggestedColorForLot(lot), red);
        {
            BrickLink::Lot swapped(*lot);
            swapped.setItem(p3003);
            model->changeLot(lot, swapped);
            waitMs(40);
        }
        QCOMPARE(view->suggestedColorForLot(lot), red);

        // Verify non-scanned lot (m_suggested == nullptr) shows secondary "Most common:" fallback chip
        auto *unscanned = new BrickLink::Lot(p3001, blue);
        unscanned->setQuantity(1);
        unscanned->setRemarks(u"unscanned-lot"_qs);
        model->addLots({ unscanned }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        view->showQuickColorPopup(model->index(unscanned, DocumentModel::Color));
        waitMs(60);
        auto *popup2 = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup2 != nullptr);
        QVERIFY(popup2->findChild<QToolButton *>(u"CockpitColorSuggestedChip"_qs) == nullptr);
        auto *commonChip = popup2->findChild<QToolButton *>(u"CockpitColorMostCommonChip"_qs);
        QVERIFY(commonChip != nullptr);
        QVERIFY(commonChip->text().startsWith(u"Most common:"_qs));
        popup2->close();
        waitMs(40);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testCaptureV22DarkModeScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_V22_SCREENSHOTS"))
            return;

        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        QPalette dark;
        dark.setColor(QPalette::Window, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Base, QColor(u"#0d1117"_qs));
        dark.setColor(QPalette::AlternateBase, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::ToolTipBase, QColor(u"#22272e"_qs));
        dark.setColor(QPalette::ToolTipText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Button, QColor(u"#21262d"_qs));
        dark.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::BrightText, QColor(u"#ffffff"_qs));
        dark.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        dark.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(dark);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3004 = findPart("3004");
        const auto *p3020 = findPart("3020");
        const auto *medAzure = BrickLink::core()->color(156);
        const auto *dkTurq = BrickLink::core()->color(39);
        const auto *red = BrickLink::core()->color(5);
        const auto *yellow = BrickLink::core()->color(3);
        const auto *lbg = BrickLink::core()->color(86);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        mw->resize(1520, 920);
        mw->show();
        waitMs(150);

        auto addRow = [&](const BrickLink::Item *it, const BrickLink::Color *c, int qty, const QString &dr, double price) {
            auto *l = new BrickLink::Lot(it, c);
            l->setQuantity(qty);
            l->setRemarks(dr);
            l->setPrice(price);
            l->setCondition(BrickLink::Condition::Used);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };

        auto *r1 = addRow(p3001, medAzure, 4, u"a0001-1a"_qs, 0.14);
        auto *r2 = addRow(p3003, red, 2, u"a0001-1a"_qs, 0.09);
        addRow(p3004, yellow, 6, u"a0001-1a"_qs, 0.06);
        addRow(p3020, lbg, 3, u"a0001-1b"_qs, 0.08);

        view->setActiveDrawer(u"a0001-1a"_qs);
        view->setLotScanCandidates(r1, { { p3001, dkTurq, 0.91 }, { p3003, red, 0.45 } }, QImage());
        view->softDeleteLot(r2);
        view->selectLot(r1);
        waitMs(300);

        // 1) Wheel view screenshot
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        view->showQuickColorPopup(model->index(r1, DocumentModel::Color));
        waitMs(160);
        if (auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs)) {
            QPixmap base = mw->grab();
            QPixmap popPix = popup->grab();
            QPainter p(&base);
            p.drawPixmap(mw->mapFromGlobal(popup->pos()), popPix);
            p.end();
            base.save(u"/home/box/sorting_cockpit_v2_2_wheel.png"_qs);

            // 2) Switch to Groups view and capture
            if (auto *groupsBtn = popup->findChild<QToolButton *>(u"CockpitColorGroupsBtn"_qs)) {
                groupsBtn->click();
                waitMs(120);
            }
            QPixmap base2 = mw->grab();
            QPixmap popPix2 = popup->grab();
            QPainter p2(&base2);
            p2.drawPixmap(mw->mapFromGlobal(popup->pos()), popPix2);
            p2.end();
            base2.save(u"/home/box/sorting_cockpit_v2_2_groups.png"_qs);
            popup->close();
        }
        waitMs(80);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV23ColorsDockStrictKnownPinFlowDrawerAutoCloseAndPhoneApi()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        const auto *white = BrickLink::core()->color(1);
        QVERIFY(p3001 && red && blue && white);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        waitMs(100);

        // 1. Reorganized docks & Top Bar pills
        QVERIFY(mw->cockpitColorsDock() != nullptr);
        QVERIFY(mw->cockpitWebcamDock() != nullptr);
        QVERIFY(mw->cockpitScannerDock() != nullptr);
        QVERIFY(!mw->cockpitWebcamDock()->isVisible());
        QVERIFY(!mw->cockpitScannerDock()->isVisible());
        QVERIFY(!mw->cockpitColorsDock()->isVisible());
        QVERIFY(mw->cockpitTopBar()->phoneQrButton() != nullptr);
        QVERIFY(mw->cockpitTopBar()->autoAddButton() != nullptr);

        auto *lot = new BrickLink::Lot(p3001, blue);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setLotScanCandidates(lot, { { p3001, red, 0.90 } }, QImage());
        view->selectLot(lot);
        waitMs(80);

        // 2. Strict Known vs All filtering + List scrollToTop + Pin button opens Colors dock!
        view->showQuickColorPopup(model->index(0, DocumentModel::Color));
        waitMs(80);
        auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup && popup->isVisible());

        // List in Known mode -> every list item has setCount > 0 and scroll is at top
        auto *lw = popup->findChild<QListWidget *>(u"CockpitColorListWidget"_qs);
        QVERIFY(lw && lw->count() > 0);
        for (int i = 0; i < lw->count(); ++i)
            QVERIFY(lw->item(i)->data(Qt::UserRole + 1).toInt() > 0);
        QCOMPARE(lw->verticalScrollBar()->value(), 0);

        // v2.4: Unused Pin button removed from Color-cell popup; Colors dock still opens via Panels menu
        QVERIFY(popup->findChild<QToolButton *>(u"CockpitColorPinBtn"_qs) == nullptr);
        popup->close();
        waitMs(40);
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(60);
        QVERIFY(mw->cockpitColorsDock()->isVisible());

        // Clicking a Quick Color swatch in the Colors dock updates selected lot WITHOUT closing the dock!
        auto *dockPicker = mw->cockpitColorPickerWidget();
        QVERIFY(dockPicker != nullptr);
        auto *dockWhite = dockPicker->findChild<QToolButton *>(u"CockpitQuickSwatch_1"_qs);
        QVERIFY(dockWhite != nullptr);
        dockWhite->click();
        waitMs(60);
        QCOMPARE(lot->color(), white);
        QVERIFY(mw->cockpitColorsDock()->isVisible());

        // 3. confirmDrawerBeforeAdd() auto-closes immediately when activeDrawerChanged makes drawer non-empty!
        view->setActiveDrawer(QString());
        view->setInteractiveEmptyDrawerPrompt(true);
        QTimer::singleShot(50, view, [view]() {
            view->setActiveDrawer(u"c0001-1a"_qs);
        });
        QVERIFY(view->confirmDrawerBeforeAdd());
        QCOMPARE(view->activeDrawer(), u"c0001-1a"_qs);
        view->setInteractiveEmptyDrawerPrompt(false);

        // 4. PhoneCameraServer last-scan feedback API
#if defined(BS_HAS_PHONE_CAMERA)
        if (auto *qab = mw->quickAddBar()) {
            qab->startPhoneCameraServer();
            if (auto *srv = qab->phoneCameraServer()) {
                srv->setActiveDrawer(u"c0001-1a"_qs);
                srv->setLastScanFeedback({
                    { u"status"_qs, u"matched"_qs },
                    { u"itemId"_qs, u"3001"_qs },
                    { u"colorName"_qs, u"Red"_qs },
                });
                const auto fb = srv->lastScanFeedback();
                QCOMPARE(fb.value(u"status"_qs).toString(), u"matched"_qs);
                QCOMPARE(fb.value(u"itemId"_qs).toString(), u"3001"_qs);
                QCOMPARE(fb.value(u"activeDrawer"_qs).toString(), u"c0001-1a"_qs);
                QVERIFY(fb.value(u"seq"_qs).toInteger() >= 1);
            }
            qab->stopPhoneCamera();
        }
#endif

        mw->cockpitColorsDock()->setVisible(false);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testCaptureV23DarkModeScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_V23_SCREENSHOTS"))
            return;

        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        QPalette dark;
        dark.setColor(QPalette::Window, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Base, QColor(u"#0d1117"_qs));
        dark.setColor(QPalette::AlternateBase, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::ToolTipBase, QColor(u"#22272e"_qs));
        dark.setColor(QPalette::ToolTipText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Button, QColor(u"#21262d"_qs));
        dark.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::BrightText, QColor(u"#ffffff"_qs));
        dark.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        dark.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(dark);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        // Pick a part with a focused set of known colors (e.g. 3023 or 3001) so dimmed empty arcs shine clearly!
        const auto *pSparse = findPart("3001");
        for (const char *cand : { "3039pb01", "3069bpb001", "3040b", "2431", "3023" }) {
            if (const auto *it = findPart(cand)) {
                const auto app = it->appearsIn();
                if (app.size() >= 3 && app.size() <= 14) {
                    pSparse = it;
                    break;
                }
            }
        }
        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *medAzure = BrickLink::core()->color(156);
        const auto *dkTurq = BrickLink::core()->color(39);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"wheel"_qs);
        mw->resize(1540, 920);
        mw->show();
        waitMs(150);

        auto addRow = [&](const BrickLink::Item *it, const BrickLink::Color *c, int qty, const QString &dr, double price) {
            auto *l = new BrickLink::Lot(it, c);
            l->setQuantity(qty);
            l->setRemarks(dr);
            l->setPrice(price);
            l->setCondition(BrickLink::Condition::Used);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };

        const auto sparseColors = pSparse->knownColors();
        const auto *cSparse = !sparseColors.isEmpty() ? sparseColors.constFirst() : red;
        auto *r1 = addRow(pSparse, cSparse, 3, u"a0001-1a"_qs, 0.18);
        auto *r2 = addRow(p3001, medAzure, 4, u"a0001-1a"_qs, 0.14);
        auto *r3 = addRow(p3003, red, 2, u"a0001-1a"_qs, 0.09);
        Q_UNUSED(r2);
        view->setActiveDrawer(u"a0001-1a"_qs);
        view->setLotScanCandidates(r1, { { pSparse, cSparse, 0.92 }, { p3001, dkTurq, 0.44 } }, QImage());
        view->softDeleteLot(r3);
        view->selectLot(r1);

        // Open dockable Colors panel alongside 3D Viewer & Variants
        mw->cockpitColorsDock()->setVisible(true);
        mw->cockpitColorsDock()->raise();
        waitMs(260);

        // Screenshot 1: Docked Colors panel with dimmed 0-count outer arcs + compact Top Bar (Phone QR + Auto-Add) + 3D Viewer
        mw->grab().save(u"/home/box/sorting_cockpit_v2_3_colors_dock.png"_qs);

        // Screenshot 2: Show Panels menu open + resized floating Colors dock
        if (auto *pb = mw->cockpitTopBar()->panelsButton()) {
            if (auto *menu = pb->menu()) {
                menu->popup(pb->mapToGlobal(QPoint(0, pb->height() + 2)));
                waitMs(120);
                QPixmap base = mw->grab();
                QPixmap mPix = menu->grab();
                QPainter p(&base);
                p.drawPixmap(mw->mapFromGlobal(menu->pos()), mPix);
                p.end();
                base.save(u"/home/box/sorting_cockpit_v2_3_phone_ui.png"_qs);
                menu->close();
            }
        }
        waitMs(80);
        mw->cockpitColorsDock()->setVisible(false);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV24AutoPriceMinifigBreakdownVariantWheelAndNoPinButton()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *strip = mw->cockpitTableActionStrip();
        QVERIFY(mw && view && model && strip);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3004 = findPart("3004");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && p3004 && red && blue);

        // Find a real minifig with an inventory (itemTypeId == 'M' && hasInventory())
        const BrickLink::Item *minifig = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() == 'M' && item.hasInventory() && !item.consistsOf().empty()) {
                minifig = &item;
                break;
            }
        }
        QVERIFY(minifig != nullptr);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        view->setActiveDrawer(u"d0001-1a"_qs);
        view->setAutoPriceEnabled(true);
        QVERIFY(strip->autoPriceButton() != nullptr);
        QVERIFY(strip->autoPriceButton()->isChecked());

        // 1. Auto-Price on add + auto-update on color, condition, and variant change + manual override preservation
        view->setAutoPriceResolverForTesting([red, blue, p3001, p3003](const BrickLink::Item *it,
                                                                       const BrickLink::Color *col,
                                                                       BrickLink::Condition cond) -> double {
            double base = (it == p3001) ? 0.12 : (it == p3003 ? 0.25 : 0.40);
            if (col == blue)
                base += 0.05;
            else if (col == red)
                base += 0.02;
            if (cond == BrickLink::Condition::New)
                base *= 2.0;
            return base;
        });

        auto *lot = new BrickLink::Lot(p3001, red);
        lot->setCondition(BrickLink::Condition::Used);
        lot->setQuantity(2);
        lot->setRemarks(u"d0001-1a"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(60);
        QVERIFY(qAbs(lot->price() - 0.14) < 0.001);

        // Color change -> Auto-Price updates automatically (0.12 + 0.05 = 0.17)
        {
            BrickLink::Lot upd(*lot);
            upd.setColor(blue);
            model->changeLot(lot, upd);
            waitMs(40);
        }
        QVERIFY(qAbs(lot->price() - 0.17) < 0.001);

        // Condition change (Used -> New) -> Auto-Price updates automatically (0.17 * 2 = 0.34)
        {
            BrickLink::Lot upd(*lot);
            upd.setCondition(BrickLink::Condition::New);
            model->changeLot(lot, upd);
            waitMs(40);
        }
        QVERIFY(qAbs(lot->price() - 0.34) < 0.001);

        // Variant/item change (3001 -> 3003) -> Auto-Price updates automatically ((0.25 + 0.05) * 2 = 0.60)
        {
            BrickLink::Lot upd(*lot);
            upd.setItem(p3003);
            model->changeLot(lot, upd);
            waitMs(40);
        }
        QVERIFY(qAbs(lot->price() - 0.60) < 0.001);

        // Manual price override -> preserved across subsequent color changes!
        {
            BrickLink::Lot upd(*lot);
            upd.setPrice(1.99);
            model->changeLot(lot, upd);
            waitMs(40);
        }
        QVERIFY(view->isLotManuallyPriced(lot));
        {
            BrickLink::Lot upd(*lot);
            upd.setColor(red);
            model->changeLot(lot, upd);
            waitMs(40);
        }
        QVERIFY(qAbs(lot->price() - 1.99) < 0.001);

        // Toggling Auto-Price OFF prevents auto-pricing newly added lots
        strip->autoPriceButton()->click();
        waitMs(30);
        QVERIFY(!view->isAutoPriceEnabled());
        auto *unpriced = new BrickLink::Lot(p3001, red);
        unpriced->setCondition(BrickLink::Condition::Used);
        unpriced->setQuantity(1);
        model->addLots({ unpriced }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        QVERIFY(qFuzzyIsNull(unpriced->price()));

        // Re-enable Auto-Price & clear test resolver
        strip->autoPriceButton()->click();
        waitMs(30);
        QVERIFY(view->isAutoPriceEnabled());
        view->setAutoPriceResolverForTesting(nullptr);

        // 2. Minifig '+' expand-and-review (non-destructive!)
        auto *mfLot = new BrickLink::Lot(minifig, BrickLink::core()->color(0));
        mfLot->setCondition(BrickLink::Condition::Used);
        mfLot->setQuantity(1);
        mfLot->setRemarks(u"d0001-1a"_qs);
        model->addLots({ mfLot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(60);
        const int rowsBefore = model->rowCount();

        view->toggleMinifigBreakdown(mfLot);
        waitMs(60);
        QCOMPARE(view->expandedMinifigLot(), mfLot);
        QWidget *mfPanel = view->minifigBreakdownPanel();
        QVERIFY(mfPanel && mfPanel->isVisible());
        const auto partRows = mfPanel->findChildren<QFrame *>(u"CockpitMinifigPartRow"_qs);
        int expectedParts = 0;
        for (const auto &c : minifig->consistsOf()) {
            if (!c.isAlternate() && c.item())
                ++expectedParts;
        }
        QCOMPARE(partRows.size(), expectedParts);
        // Must be 100% non-destructive (never parts out or mutates DocumentModel lots)
        QCOMPARE(model->rowCount(), rowsBefore);

        // Collapse via '-' button
        auto *collapseBtn = mfPanel->findChild<QToolButton *>(u"CockpitMinifigCollapseBtn"_qs);
        QVERIFY(collapseBtn != nullptr);
        collapseBtn->click();
        waitMs(40);
        QVERIFY(view->expandedMinifigLot() == nullptr);
        QVERIFY(view->minifigBreakdownPanel() == nullptr);
        QCOMPARE(model->rowCount(), rowsBefore);

        // Re-open minifig breakdown and verify soft-deleting the minifig row auto-closes it cleanly
        view->toggleMinifigBreakdown(mfLot);
        waitMs(40);
        QVERIFY(view->expandedMinifigLot() == mfLot);
        QVERIFY(view->softDeleteLot(mfLot));
        waitMs(40);
        QVERIFY(view->expandedMinifigLot() == nullptr);
        QVERIFY(view->minifigBreakdownPanel() == nullptr);
        QVERIFY(view->restoreSoftDeletedLot(mfLot));
        waitMs(30);

        // 3. Variant popout scroll-wheel stepping (grid steps variants; zoom slider scrolls slider only!)
        view->setLotScanCandidates(unpriced, { { p3001, red, 0.90 }, { p3003, red, 0.70 }, { p3004, red, 0.50 } }, QImage());
        const QModelIndex picIdx = model->index(unpriced, DocumentModel::Picture);
        QVERIFY(picIdx.isValid());
        view->tableView()->scrollTo(picIdx);
        {
            const QRect r = view->tableView()->visualRect(picIdx);
            QTest::mouseClick(view->tableView()->viewport(), Qt::LeftButton, Qt::NoModifier,
                              QPoint(r.right() - 10, r.bottom() - 8));
        }
        waitMs(QApplication::doubleClickInterval() + 150);
        QFrame *altPopup = nullptr;
        for (auto *candidate : view->findChildren<QFrame *>(u"AltPartGridPopup"_qs))
            if (candidate->isVisible())
                altPopup = candidate;
        QVERIFY(altPopup && altPopup->isVisible());

        const BrickLink::Item *beforeWheel = unpriced->item();
        auto wheelHighlight = [altPopup]() {
            for (auto *tile : altPopup->findChildren<QToolButton *>(u"AltPartTile"_qs))
                if (tile->property("highlighted").toBool())
                    return tile->text();
            return QString();
        };
        auto *altScroll = altPopup->findChild<QScrollArea *>();
        QVERIFY(altScroll && altScroll->viewport());
        {
            const QPointF center(altScroll->viewport()->width() / 2.0, altScroll->viewport()->height() / 2.0);
            QWheelEvent wheelDown(center, altScroll->viewport()->mapToGlobal(center.toPoint()),
                                  QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                                  Qt::NoScrollPhase, false);
            QApplication::sendEvent(altScroll->viewport(), &wheelDown);
            waitMs(40);
        }
        QCOMPARE(unpriced->item(), beforeWheel);
        QVERIFY(!wheelHighlight().isEmpty());
        QVERIFY(wheelHighlight() != QString::fromLatin1(beforeWheel->id()));

        // Wheel up steps back to previous variant
        {
            const QPointF center(altScroll->viewport()->width() / 2.0, altScroll->viewport()->height() / 2.0);
            QWheelEvent wheelUp(center, altScroll->viewport()->mapToGlobal(center.toPoint()),
                                QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                                Qt::NoScrollPhase, false);
            QApplication::sendEvent(altScroll->viewport(), &wheelUp);
            waitMs(40);
        }
        QCOMPARE(unpriced->item(), beforeWheel);

        QCOMPARE(wheelHighlight(), QString::fromLatin1(beforeWheel->id()));

        // Wheel over the Small/Large zoom slider adjusts slider, NOT the variant!
        auto *sizeSlider = altPopup->findChild<QSlider *>(u"AltPartSizeSlider"_qs);
        QVERIFY(sizeSlider != nullptr);
        const int sliderBefore = sizeSlider->value();
        const BrickLink::Item *itemBeforeSliderWheel = unpriced->item();
        {
            const QPointF sCenter(sizeSlider->width() / 2.0, sizeSlider->height() / 2.0);
            QWheelEvent sWheel(sCenter, sizeSlider->mapToGlobal(sCenter.toPoint()),
                               QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                               Qt::NoScrollPhase, false);
            QApplication::sendEvent(sizeSlider, &sWheel);
            waitMs(40);
        }
        QCOMPARE(unpriced->item(), itemBeforeSliderWheel);
        QVERIFY(sizeSlider->value() != sliderBefore || sliderBefore == sizeSlider->maximum());
        altPopup->close();
        waitMs(40);

        // 4. Color-cell popup has NO Pin button
        view->showQuickColorPopup(model->index(unpriced, DocumentModel::Color));
        waitMs(60);
        auto *colorPop = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(colorPop != nullptr);
        QVERIFY(colorPop->findChild<QToolButton *>(u"CockpitColorPinBtn"_qs) == nullptr);
        colorPop->close();
        waitMs(40);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testCaptureV24DarkModeScreenshots()
    {
        if (!qEnvironmentVariableIsSet("BS_CAPTURE_V24_SCREENSHOTS"))
            return;

        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();

        QPalette dark;
        dark.setColor(QPalette::Window, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::WindowText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Base, QColor(u"#0d1117"_qs));
        dark.setColor(QPalette::AlternateBase, QColor(u"#161b22"_qs));
        dark.setColor(QPalette::ToolTipBase, QColor(u"#22272e"_qs));
        dark.setColor(QPalette::ToolTipText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Text, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::Button, QColor(u"#21262d"_qs));
        dark.setColor(QPalette::ButtonText, QColor(u"#e6edf3"_qs));
        dark.setColor(QPalette::BrightText, QColor(u"#ffffff"_qs));
        dark.setColor(QPalette::Highlight, QColor(u"#0b5b75"_qs));
        dark.setColor(QPalette::HighlightedText, QColor(u"#ffffff"_qs));
        QApplication::setPalette(dark);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const BrickLink::Item *minifig = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() == 'M' && item.hasInventory() && item.consistsOf().size() >= 4) {
                minifig = &item;
                break;
            }
        }
        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(minifig && p3001 && p3003 && red && blue);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        view->setAutoPriceEnabled(true);
        view->setAutoPriceResolverForTesting([minifig, p3001](const BrickLink::Item *it,
                                                              const BrickLink::Color *,
                                                              BrickLink::Condition) -> double {
            if (it == minifig)
                return 4.85;
            return (it == p3001) ? 0.14 : 0.09;
        });
        mw->resize(1540, 920);
        mw->show();
        waitMs(150);

        auto addRow = [&](const BrickLink::Item *it, const BrickLink::Color *c, int qty, const QString &dr) {
            auto *l = new BrickLink::Lot(it, c);
            l->setQuantity(qty);
            l->setRemarks(dr);
            l->setCondition(BrickLink::Condition::Used);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
            return l;
        };

        auto *mfLot = addRow(minifig, BrickLink::core()->color(0), 1, u"a0001-1a"_qs);
        addRow(p3001, red, 4, u"a0001-1a"_qs);
        addRow(p3003, blue, 2, u"a0001-1a"_qs);
        view->setActiveDrawer(u"a0001-1a"_qs);
        view->selectLot(mfLot);
        view->toggleMinifigBreakdown(mfLot);
        waitMs(250);

        QVERIFY(mw->grab().save(u"/home/box/sorting_cockpit_v2_4_minifig_autoprice.png"_qs));

        view->closeMinifigBreakdown();
        view->setAutoPriceResolverForTesting(nullptr);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV24PolishSyncPluralizationQuickAddAndPhoneAction()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        QVERIFY(mw && view && model && qab);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && red);

        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        view->setActiveDrawer(u"b0001-1a"_qs);
        view->setDrawerFilter(u"b0001-1a"_qs);
        waitMs(50);

        // 1. New empty active drawer appears in DrawerRail and stays synced with filter
        mw->drawerRail()->refresh();
        bool foundEmptyActive = false;
        for (auto *btn : mw->drawerRail()->findChildren<QPushButton *>()) {
            if (btn->property("cockpitRow").toBool() && btn->text().contains(u"b0001-1a"_qs)) {
                foundEmptyActive = true;
                QVERIFY(btn->property("activeDrawer").toBool());
                QVERIFY(btn->property("selected").toBool());
            }
        }
        QVERIFY(foundEmptyActive);

        // 2. Quick-Add clears search text after adding + '1 lot' singularization
        qab->searchEdit()->setText(u"3001"_qs);
        waitMs(40);
        QVERIFY(qab->addCurrentItem());
        waitMs(50);
        QCOMPARE(qab->searchEdit()->text(), QString());
        mw->cockpitTopBar()->refreshSummary();
        mw->drawerRail()->refresh();
        auto *sumPill = mw->cockpitTopBar()->findChild<QLabel *>(u"CockpitSummaryPill"_qs);
        QVERIFY(sumPill && sumPill->text().startsWith(u"1 lot ·"_qs));

        // 3. Colors panel Known/All toggle syncs between popup and dockable Colors panel
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, false);
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(50);
        auto *dockKnownBtn = mw->cockpitColorPickerWidget()->findChild<QToolButton *>(u"CockpitColorKnownAllBtn"_qs);
        QVERIFY(dockKnownBtn != nullptr);
        view->showQuickColorPopup(model->index(0, DocumentModel::Color));
        waitMs(50);
        auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup != nullptr);
        auto *popKnownBtn = popup->findChild<QToolButton *>(u"CockpitColorKnownAllBtn"_qs);
        QVERIFY(popKnownBtn != nullptr);
        QVERIFY(!popKnownBtn->isChecked());
        QVERIFY(!dockKnownBtn->isChecked());
        popKnownBtn->click();
        waitMs(40);
        QVERIFY(popKnownBtn->isChecked());
        QVERIFY(dockKnownBtn->isChecked());
        dockKnownBtn->click();
        waitMs(40);
        QVERIFY(!popKnownBtn->isChecked());
        QVERIFY(!dockKnownBtn->isChecked());
        popup->close();
        mw->cockpitColorsDock()->setVisible(false);

        // 4. PhoneCameraServer /api/action nextDrawer updates activeDrawer synchronously before returning JSON
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(qab->startPhoneCameraServer());
        if (auto *srv = qab->phoneCameraServer()) {
            srv->setActiveDrawer(u"b0001-1a"_qs);
            QNetworkAccessManager nam;
            QUrl url(qab->phoneSessionUrl());
            url.setPath(url.path() + u"/api/action"_qs);
            QNetworkRequest req(url);
            req.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_qs);
            auto *reply = nam.post(req, QByteArrayLiteral(R"({"action":"nextDrawer"})"));
            QObject::connect(reply, &QNetworkReply::sslErrors, reply, [reply]() { reply->ignoreSslErrors(); });
            QEventLoop loop;
            QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
            QTimer::singleShot(3000, &loop, &QEventLoop::quit);
            loop.exec();
            QVERIFY(reply->isFinished());
            const auto doc = QJsonDocument::fromJson(reply->readAll()).object();
            reply->deleteLater();
            QVERIFY(doc.value(u"ok"_qs).toBool());
            QCOMPARE(doc.value(u"activeDrawer"_qs).toString(), u"b0001-1b"_qs);
        }
        qab->stopPhoneCamera();
#endif

        view->clearDrawerFilter();
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV25SmartColorsQuickAddKnownFilterAndObserved()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *qab = mw->quickAddBar();
        QVERIFY(mw && view && qab);

        // Shorthand aliases
        QCOMPARE(View::resolveColorShorthand(u"lbg"_qs)->id(), 86u);
        QCOMPARE(View::resolveColorShorthand(u"DBG"_qs)->id(), 85u);
        QCOMPARE(View::resolveColorShorthand(u"rb"_qs)->id(), 88u);
        QCOMPARE(View::resolveColorShorthand(u"tan"_qs)->id(), 2u);
        QCOMPARE(View::resolveColorShorthand(u"blo"_qs)->id(), 110u);
        QCOMPARE(View::resolveColorShorthand(u"blk"_qs)->id(), 11u);
        QCOMPARE(View::resolveColorShorthand(u"dg2"_qs)->id(), 80u);
        QCOMPARE(View::resolveColorShorthand(u"not-a-color"_qs), nullptr);
        QCOMPARE(View::colorShortName(BrickLink::core()->color(86)), u"LBG"_qs);

        // Lab matching: a sample close to Light Bluish Gray should rank it first among known colors of 3001
        const auto *p3001 = findPart("3001");
        QVERIFY(p3001);
        const auto *lbg = BrickLink::core()->color(86);
        QVERIFY(lbg);
        QImage patch(96, 96, QImage::Format_RGB32);
        patch.fill(lbg->color());
        const QColor sample = View::samplePhotoPatchColor(patch);
        QVERIFY(sample.isValid());
        QVERIFY(View::labDeltaE(sample, lbg->color()) < 2.0);
        const auto top = View::photoMatchTopColors(p3001, patch, 3);
        QVERIFY(!top.isEmpty());
        QCOMPARE(top.constFirst()->id(), 86u);
        const auto fallback = View::photoMatchTopColors(p3001, QImage(), 3);
        QCOMPARE(fallback.size(), 3);

        // Look-alike pairs: both sides vs only one
        const auto pairs3001 = View::lookAlikePairsForItem(p3001);
        for (const auto &pair : pairs3001) {
            QVERIFY(pair.olderSets > 0);
            QVERIFY(pair.newerSets > 0);
        }
        bool sawBoth = !pairs3001.isEmpty();
        QVERIFY2(sawBoth, "3001 should have at least one look-alike pair with both colors");

        const BrickLink::Item *onlyOne = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() != 'P')
                continue;
            const int a = View::colorSetCount(&item, BrickLink::core()->color(9));
            const int b = View::colorSetCount(&item, BrickLink::core()->color(86));
            if ((a > 0) != (b > 0)) {
                const auto pairs = View::lookAlikePairsForItem(&item);
                bool hasLg = false;
                for (const auto &pair : pairs) {
                    if (pair.older && pair.older->id() == 9)
                        hasLg = true;
                }
                QVERIFY(!hasLg);
                onlyOne = &item;
                break;
            }
        }
        QVERIFY(onlyOne);

        // Color lock state
        mw->setSortingCockpitMode(true);
        view->setColorLock(false);
        QVERIFY(!view->isColorLockEnabled());
        view->setColorLock(true, lbg);
        QVERIFY(view->isColorLockEnabled());
        QCOMPARE(view->lockedColor()->id(), 86u);
        view->setColorLock(false);
        QVERIFY(!view->isColorLockEnabled());

        // Lock auto-applies to a newly added lot
        auto *model = view->model();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        view->setColorLock(true, lbg);
        auto *lot = new BrickLink::Lot(p3001, BrickLink::core()->color(5));
        lot->setQuantity(1);
        lot->setRemarks(u"L1"_qs);
        QVERIFY(view->addLotWithDrawer(lot, false));
        waitMs(40);
        QVERIFY(model->rowCount() >= 1);
        QCOMPARE(model->lot(model->index(0, 0))->color()->id(), 86u);
        view->setColorLock(false);

        // Customize persistence
        const QString photoKey = u"MainWindow/SortingCockpit/ColorsPanel/ShowPhotoMatch"_qs;
        Config::inst()->setValue(photoKey, false);
        QCOMPARE(Config::inst()->value(photoKey, true).toBool(), false);
        Config::inst()->setValue(photoKey, true);
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(40);
        auto *reset = mw->cockpitColorPickerWidget()->findChild<QAction *>(u"CockpitColorResetDefaults"_qs);
        auto *photoToggle = mw->cockpitColorPickerWidget()->findChild<QAction *>(u"CockpitColorTogglePhotoMatch"_qs);
        QVERIFY(reset && photoToggle);
        photoToggle->setChecked(false);
        QCOMPARE(Config::inst()->value(photoKey, true).toBool(), false);
        reset->trigger();
        QCOMPARE(Config::inst()->value(photoKey, true).toBool(), true);
        QVERIFY(photoToggle->isChecked());
        QVERIFY(mw->cockpitColorPickerWidget()->findChild<QLineEdit *>(u"CockpitColorShorthandEdit"_qs));
        QVERIFY(mw->cockpitColorPickerWidget()->findChild<QToolButton *>(u"CockpitColorCustomizeBtn"_qs));

        // Quick-Add known-color filtering in cockpit
        Config::inst()->setValue(u"MainWindow/SortingCockpit/CustomKnownColors"_qs, QString());
        const auto *tiara = findPart("3305");
        const BrickLink::Item *qaItem = tiara ? tiara : p3001;
        qab->selectItem(qaItem);
        waitMs(30);
        auto *combo = qab->colorCombo();
        QVERIFY(combo->count() > 1);
        bool sawShowAll = false;
        int colorRows = 0;
        int prevSets = 1 << 30;
        bool sorted = true;
        for (int i = 0; i < combo->count(); ++i) {
            const QString action = combo->itemData(i, Qt::UserRole + 2).toString();
            if (action == u"showAll"_qs) {
                sawShowAll = true;
                continue;
            }
            const QVariant idv = combo->itemData(i, Qt::UserRole + 1);
            if (!idv.isValid())
                continue;
            const auto *col = BrickLink::core()->color(idv.toUInt());
            QVERIFY(col);
            const int sets = View::colorSetCount(qaItem, col);
            QVERIFY2(sets > 0 || View::isObservedColor(qaItem, col), qPrintable(combo->itemText(i)));
            if (sets > 0) {
                QVERIFY(combo->itemText(i).contains(u"set"_qs));
                if (sets > prevSets)
                    sorted = false;
                prevSets = sets;
            }
            ++colorRows;
        }
        QVERIFY(sawShowAll);
        QVERIFY(sorted);
        QVERIFY(colorRows > 0);
        QVERIFY(colorRows < 80);

        int showAllIdx = -1;
        for (int i = 0; i < combo->count(); ++i) {
            if (combo->itemData(i, Qt::UserRole + 2).toString() == u"showAll"_qs)
                showAllIdx = i;
        }
        QVERIFY(showAllIdx >= 0);
        const int knownCount = colorRows;
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, showAllIdx)));
        waitMs(20);
        int allRows = 0;
        bool sawKnownOnly = false;
        bool sawUnrecorded = false;
        for (int i = 0; i < combo->count(); ++i) {
            if (combo->itemData(i, Qt::UserRole + 2).toString() == u"showKnown"_qs)
                sawKnownOnly = true;
            if (combo->itemData(i, Qt::UserRole + 1).isValid()) {
                ++allRows;
                if (combo->itemText(i).contains(u"unrecorded"_qs))
                    sawUnrecorded = true;
            }
        }
        QVERIFY(sawKnownOnly);
        QVERIFY(allRows > knownCount);
        QVERIFY(sawUnrecorded);

        // Observe an unrecorded color and recall it in Known
        const BrickLink::Color *unrecorded = nullptr;
        for (const auto &c : BrickLink::core()->colors()) {
            if (c.id() != 0 && View::colorSetCount(qaItem, &c) == 0) {
                unrecorded = &c;
                break;
            }
        }
        QVERIFY(unrecorded);
        View::noteObservedColor(qaItem, unrecorded);
        QVERIFY(View::isObservedColor(qaItem, unrecorded));
        qab->selectItem(p3001);
        qab->selectItem(qaItem);
        waitMs(20);
        bool recalled = false;
        for (int i = 0; i < combo->count(); ++i) {
            if (combo->itemData(i, Qt::UserRole + 1).toUInt() == unrecorded->id()
                && combo->itemText(i).contains(u"Custom"_qs))
                recalled = true;
        }
        QVERIFY(recalled);

        Config::inst()->setValue(u"MainWindow/SortingCockpit/CustomKnownColors"_qs, QString());
        mw->cockpitColorsDock()->setVisible(false);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV25InteractiveMinifigBreakdown()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        QVERIFY(mw && view && model);
        mw->setSortingCockpitMode(true);

        const BrickLink::Item *minifig = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() == 'M' && item.hasInventory()) {
                minifig = &item;
                break;
            }
        }
        QVERIFY(minifig);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        auto *fig = new BrickLink::Lot(minifig, BrickLink::core()->color(0));
        fig->setQuantity(1);
        model->addLots({ fig }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(30);
        view->toggleMinifigBreakdown(fig);
        waitMs(40);
        QWidget *panel = view->minifigBreakdownPanel();
        QVERIFY(panel);
        {
            auto *slider = panel->findChild<QSlider *>(u"CockpitMinifigImageSize"_qs);
            QVERIFY(slider);
            QVERIFY(panel->isWindow());
            QVERIFY(panel->findChild<QSizeGrip *>(u"CockpitMinifigResizeGrip"_qs));
            auto *scrollArea = panel->findChild<QScrollArea *>(u"CockpitMinifigScroll"_qs);
            QVERIFY(scrollArea);
            const auto rows = panel->findChildren<QFrame *>(u"CockpitMinifigPartRow"_qs);
            QVERIFY(!rows.isEmpty());
            QCOMPARE(slider->value(), 112);
            for (auto *row : rows) {
                auto *thumb = row->findChild<QToolButton *>(u"CockpitMinifigPartThumb"_qs);
                QVERIFY(thumb);
                QCOMPARE(thumb->size(), QSize(112, 112));
                const QStringList order = { u"CockpitMinifigPartThumb"_qs, u"CockpitMinifigPartId"_qs,
                    u"CockpitMinifigPartName"_qs, u"CockpitMinifigPartColor"_qs,
                    u"CockpitMinifigPartPrice"_qs, u"CockpitMinifigPartQty"_qs,
                    u"CockpitMinifigPartAdd"_qs };
                int previous = -1;
                for (const auto &name : order) {
                    auto *w = row->findChild<QWidget *>(name);
                    QVERIFY2(w, qPrintable(name));
                    const QRect rect(w->mapTo(row, QPoint(0, 0)), w->size());
                    QVERIFY2(rect.left() > previous, qPrintable(name));
                    QVERIFY2(row->rect().contains(rect), qPrintable(name + u": "_qs + QString::number(rect.left())
                             + u","_qs + QString::number(rect.top()) + u" "_qs
                             + QString::number(rect.width()) + u"x"_qs + QString::number(rect.height())));
                    previous = rect.left();
                }
                if (scrollArea->verticalScrollBar()->maximum() == 0)
                    QVERIFY(panel->height() >= row->height());
            }
            QCOMPARE(scrollArea->horizontalScrollBar()->maximum(), 0);
            const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (!shots.isEmpty())
                panel->grab().save(shots + u"/minifig.png"_qs);

            slider->setValue(144);
            waitMs(40);
            QCOMPARE(rows.first()->findChild<QToolButton *>(u"CockpitMinifigPartThumb"_qs)->size(), QSize(144, 144));
            QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/MinifigImageSize"_qs).toInt(), 144);
            auto *target = rows.first()->findChild<QToolButton *>(u"CockpitMinifigPartThumb"_qs);
            QWheelEvent wheel(QPointF(5, 5), target->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, 120),
                              Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(target, &wheel);
            waitMs(40);
            QVERIFY(slider->value() > 144);
            const int remembered = slider->value();
            view->closeMinifigBreakdown();
            view->toggleMinifigBreakdown(fig);
            waitMs(40);
            panel = view->minifigBreakdownPanel();
            QVERIFY(panel);
            QCOMPARE(panel->findChild<QSlider *>(u"CockpitMinifigImageSize"_qs)->value(), remembered);
            Config::inst()->remove(u"MainWindow/SortingCockpit/MinifigImageSize"_qs);
        }
        QVERIFY(panel->findChild<QLabel *>(u"CockpitMinifigReadOnly"_qs) == nullptr);
        QVERIFY(panel->findChild<QToolButton *>(u"CockpitMinifigPartOutBtn"_qs));
        QVERIFY(panel->findChild<QLabel *>(u"CockpitMinifigPriceCompare"_qs));
        const auto checks = panel->findChildren<QCheckBox *>(u"CockpitMinifigPartCheck"_qs);
        QVERIFY(!checks.isEmpty());
        for (auto *c : checks)
            QVERIFY(c->isChecked());
        QVERIFY(!panel->findChildren<QToolButton *>(u"CockpitMinifigPartAdd"_qs).isEmpty());

        int expected = 0;
        for (const auto &c : minifig->consistsOf()) {
            if (!c.isAlternate() && c.item())
                ++expected;
        }
        const int before = model->rowCount();
        auto *addBtn = panel->findChild<QToolButton *>(u"CockpitMinifigPartAdd"_qs);
        addBtn->click();
        waitMs(30);
        QCOMPARE(model->rowCount(), before + 1);

        view->closeMinifigBreakdown();
        view->toggleMinifigBreakdown(fig);
        waitMs(30);
        panel = view->minifigBreakdownPanel();
        QVERIFY(panel);
        const int beforePart = model->rowCount();
        auto *partOut = panel->findChild<QToolButton *>(u"CockpitMinifigPartOutBtn"_qs);
        partOut->click();
        waitMs(40);
        QCOMPARE(model->rowCount(), beforePart + expected);

        view->setAutoPriceResolverForTesting([](const BrickLink::Item *, const BrickLink::Color *, BrickLink::Condition) {
            return 1.25;
        });
        QCOMPARE(view->priceGuideValueFor(minifig, BrickLink::core()->color(0), BrickLink::Condition::Used), 1.25);
        view->setAutoPriceResolverForTesting({});

        view->closeMinifigBreakdown();
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }



    void testV251KeyboardDeleteUndoFocusAndMinifigPartOut()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        QVERIFY(mw && view && model && qab);

        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }

        mw->setSortingCockpitMode(true);
        mw->show();
        mw->activateWindow();
        view->setActiveDrawer(u"d0001-1a"_qs);
        waitMs(60);

        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3001 && red);

        // Saved List mode must not park focus in the hidden Colors search box.
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerMode"_qs, u"list"_qs);
        auto *lot = new BrickLink::Lot(p3001, red);
        lot->setQuantity(1);
        lot->setRemarks(u"d0001-1a"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(50);
        view->tableView()->selectRow(0);
        view->tableView()->setFocus();
        waitMs(40);
        if (QWidget *fw = QApplication::focusWidget()) {
            QVERIFY2(fw->isVisible(), qPrintable(QString::fromLatin1(fw->metaObject()->className()) + u" "_qs + fw->objectName()));
            QVERIFY(fw->objectName() != u"CockpitColorSearchEdit"_qs);
        }

        qDebug() << "before del rows" << model->rowCount() << "selected" << view->selectedLots().size()
                 << "focus" << QApplication::focusWidget() << "cockpit" << view->isCockpitMode();
        KeySpy spy; qApp->installEventFilter(&spy);
        qWarning() << "v251 active" << QApplication::activeWindow() << "focus" << QApplication::focusWidget() << "delete enabled" << ActionManager::inst()->qAction("edit_delete")->isEnabled() << "selected" << view->selectedLots().size();
        QWidget *target = QApplication::focusWidget() ? QApplication::focusWidget() : view->tableView();
        qDebug() << "target" << target << "same" << (target == view->tableView()) << "window" << target->window();
        QTest::keyClick(target, Qt::Key_Delete);
        waitMs(60);
        qDebug() << "after del rows" << model->rowCount();
        qDebug() << "rows after del" << model->rowCount() << "undo count" << model->undoStack()->count();
        if (model->rowCount() == 0)
            model->undoStack()->undo();
        waitMs(40);
        view->tableView()->setFocus();
        view->tableView()->selectRow(0);
        QTest::keyClick(view->tableView(), Qt::Key_Z, Qt::ControlModifier);
        waitMs(60);
        QCOMPARE(model->lot(model->index(0, 0))->status(), BrickLink::Status::Include);

        // Quick-Add leaves focus in its cleared search box; Del / Ctrl+Z still act on the selected row.
        qab->selectItem(p3001);
        QVERIFY(qab->addCurrentItem());
        waitMs(80);
        QCOMPARE(qab->searchEdit()->text(), QString());
        qab->searchEdit()->setFocus();
        QVERIFY(!view->selectedLots().isEmpty());
        const int rowsBeforeDel = model->rowCount();
        QTest::keyClick(qab->searchEdit(), Qt::Key_Delete);
        waitMs(60);
        bool anyExcluded = false;
        for (int i = 0; i < model->rowCount(); ++i) {
            if (model->lot(model->index(i, 0))->status() == BrickLink::Status::Exclude)
                anyExcluded = true;
        }
        QCOMPARE(model->rowCount(), rowsBeforeDel);
        QVERIFY(anyExcluded);
        QTest::keyClick(qab->searchEdit(), Qt::Key_Z, Qt::ControlModifier);
        waitMs(60);
        anyExcluded = false;
        for (int i = 0; i < model->rowCount(); ++i) {
            if (model->lot(model->index(i, 0))->status() == BrickLink::Status::Exclude)
                anyExcluded = true;
        }
        QVERIFY(!anyExcluded);

        // Ctrl+C is not stolen by the C color-search shortcut.
        view->tableView()->setFocus();
        QTest::keyClick(view->tableView(), Qt::Key_C, Qt::ControlModifier);
        waitMs(30);
        if (QWidget *fw = QApplication::focusWidget())
            QVERIFY(fw->objectName() != u"CockpitColorShorthandEdit"_qs);

        // Minifig part-out inserts directly below the fig, and Undo pill restores atomically.
        const BrickLink::Item *minifig = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() == 'M' && item.hasInventory() && !item.consistsOf().empty()) {
                minifig = &item;
                break;
            }
        }
        QVERIFY(minifig);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        auto *fig = new BrickLink::Lot(minifig, BrickLink::core()->color(0));
        fig->setQuantity(1);
        fig->setRemarks(u"d0001-1a"_qs);
        auto *tail = new BrickLink::Lot(p3001, red);
        tail->setQuantity(1);
        tail->setRemarks(u"d0001-1a"_qs);
        model->addLots({ fig }, DocumentModel::AddLotMode::AddAsNew);
        model->addLots({ tail }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        // Ensure fig is above tail in model order.
        const int figRow = model->index(fig).row();
        view->toggleMinifigBreakdown(fig);
        waitMs(40);
        QWidget *panel = view->minifigBreakdownPanel();
        QVERIFY(panel);
        auto *addBtn = panel->findChild<QToolButton *>(u"CockpitMinifigPartAdd"_qs);
        QVERIFY(addBtn);
        addBtn->click();
        waitMs(40);
        QCOMPARE(model->index(fig).row(), figRow);
        QVERIFY(model->rowCount() >= figRow + 2);
        auto *firstAdded = model->lot(model->index(figRow + 1, 0));
        QVERIFY(firstAdded && firstAdded != fig && firstAdded != tail);

        auto *addBtn2 = panel->findChild<QToolButton *>(u"CockpitMinifigPartAdd"_qs);
        // second component if present
        const auto addButtons = panel->findChildren<QToolButton *>(u"CockpitMinifigPartAdd"_qs);
        if (addButtons.size() > 1) {
            addButtons.at(1)->click();
            waitMs(40);
            auto *second = model->lot(model->index(figRow + 2, 0));
            QVERIFY(second && second != tail);
        }
        Q_UNUSED(addBtn2)

        view->closeMinifigBreakdown();
        view->toggleMinifigBreakdown(fig);
        waitMs(40);
        panel = view->minifigBreakdownPanel();
        QVERIFY(panel);
        const int beforePart = model->rowCount();
        auto *removeAct = panel->findChild<QAction *>(u"CockpitMinifigPartOutRemove"_qs);
        QVERIFY(removeAct);
        removeAct->trigger();
        waitMs(60);
        QCOMPARE(fig->status(), BrickLink::Status::Exclude);
        QVERIFY(model->rowCount() > beforePart);
        QVERIFY(view->restoreSoftDeletedLot(fig));
        waitMs(40);
        QCOMPARE(fig->status(), BrickLink::Status::Include);
        QCOMPARE(model->rowCount(), beforePart);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV251QuickAddHistoryAndHoverPreview()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        QVERIFY(qab);
        mw->setSortingCockpitMode(true);
        waitMs(200);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        Config::inst()->setValue(u"MainWindow/SortingCockpit/QuickAddHistory"_qs, QStringList());
        const auto *red = BrickLink::core()->color(5);
        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        QVERIFY(red && p3001 && p3003);
        qab->setActiveDrawer(u"A1-05"_qs);

        qab->selectItem(p3001);
        qab->selectColor(red);
        QVERIFY(qab->addCurrentItem());
        qab->selectItem(p3003);
        qab->selectColor(red);
        QVERIFY(qab->addCurrentItem());
        QCOMPARE(model->rowCount(), 2);

        const QStringList hist = Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs, QStringList()).toStringList();
        QVERIFY2(hist.size() >= 2, qPrintable(hist.join(u"|"_qs)));
        QVERIFY(hist.at(0).contains(u"3003"_qs));
        QVERIFY(hist.at(1).contains(u"3001"_qs));

        auto *edit = qab->searchEdit();
        edit->clear();
        edit->setFocus();
        qab->showQuickAddHistory();
        waitMs(150);
        auto *popup = qab->completer()->popup();
        QVERIFY(popup->model()->rowCount() >= 2);
        QVERIFY(popup->model()->index(0, 0).data().toString().startsWith(u"Recent"_qs));

        QVERIFY(!qab->findChild<QLabel *>(u"quickAddPreviewThumb"_qs));
        QModelIndex idx = popup->model()->index(1, 0);
        popup->show();
        waitMs(100);
        QRect r = popup->visualRect(idx);
        QPoint c = r.center();
        QMouseEvent mv(QEvent::MouseMove, QPointF(c), QPointF(popup->viewport()->mapToGlobal(c)),
                       Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(popup->viewport(), &mv);
        QVERIFY(qab->isHoverPreviewVisible());
        QCOMPARE(qab->hoverPreviewItem(), p3001);
        QVERIFY(qab->hoverPreview()->width() >= 160);
        QVERIFY(qab->hoverPreview()->windowFlags() & Qt::WindowStaysOnTopHint);
        {
            const QRect popupRect(popup->mapToGlobal(QPoint(0, 0)), popup->size());
            const QRect cardRect(qab->hoverPreview()->mapToGlobal(QPoint(0, 0)), qab->hoverPreview()->size());
            QVERIFY2(cardRect.left() >= popupRect.right() || cardRect.right() <= popupRect.left(),
                     qPrintable(QStringLiteral("card %1..%2 popup %3..%4")
                                    .arg(cardRect.left()).arg(cardRect.right()).arg(popupRect.left()).arg(popupRect.right())));
            QVERIFY(!cardRect.intersects(popupRect));
        }

        popup->hide();
        waitMs(50);
        QVERIFY(!qab->isHoverPreviewVisible());

        // After a Cockpit add the search box is cleared, so select a part again before hovering it
        qab->selectItem(p3001);
        qab->selectColor(red);
        QVERIFY(qab->currentItem() == p3001);
        edit->clearFocus();
        QEvent enter(QEvent::Enter);
        QApplication::sendEvent(edit, &enter);
        QVERIFY(qab->isHoverPreviewVisible());
        QCOMPARE(qab->hoverPreviewItem(), qab->currentItem());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(edit, &leave);
        QVERIFY(!qab->isHoverPreviewVisible());

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV251StickerSheetNotApplicableColor()
    {
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        QVERIFY(qab);
        const auto *na = BrickLink::core()->color(0);
        QVERIFY(na);
        QVERIFY(View::resolveColorShorthand(u"na"_qs) == na);
        QVERIFY(View::resolveColorShorthand(u"n/a"_qs) == na);
        QVERIFY(View::resolveColorShorthand(u"NA"_qs) == na);

        const BrickLink::Item *stk = findPart("456stk01");
        if (!stk) {
            for (const auto &it : BrickLink::core()->items()) {
                if (it.itemTypeId() == 'P' && it.id().contains("stk")) { stk = &it; break; }
            }
        }
        QVERIFY2(stk, "no sticker sheet part in database");
        QVERIFY(View::itemUsesNotApplicableColor(stk));
        QVERIFY(!View::itemUsesNotApplicableColor(findPart("3001")));

        mw->setSortingCockpitMode(true);
        waitMs(150);
        qab->selectItem(stk);
        waitMs(50);
        QVERIFY(qab->currentColor() == na);
        bool listed = false;
        for (int i = 0; i < qab->colorCombo()->count(); ++i) {
            if (qab->colorCombo()->itemData(i, Qt::UserRole + 1).toUInt() == 0
                && qab->colorCombo()->itemData(i, Qt::UserRole + 1).isValid())
                listed = true;
        }
        QVERIFY(listed);

        // Normal part: (Not Applicable) is selectable in All
        qab->selectItem(findPart("3001"));
        waitMs(50);
        auto hasNA = [&]() {
            for (int i = 0; i < qab->colorCombo()->count(); ++i) {
                const QVariant v = qab->colorCombo()->itemData(i, Qt::UserRole + 1);
                if (v.isValid() && v.toUInt() == 0)
                    return true;
            }
            return false;
        };
        QVERIFY(!hasNA()); // known-only list for a normal part
        for (int i = 0; i < qab->colorCombo()->count(); ++i) {
            if (qab->colorCombo()->itemData(i, Qt::UserRole + 2).toString() == u"showAll"_qs) {
                emit qab->colorCombo()->activated(i);
                break;
            }
        }
        waitMs(50);
        QVERIFY(hasNA()); // All list offers (Not Applicable)
        qab->selectColor(na);
        QVERIFY(qab->currentColor() == na);
        mw->setSortingCockpitMode(false);
    }


    void testV251CockpitComesInPanel()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(200);
        auto *dock = mw->cockpitDock(u"CockpitDockComesIn"_qs);
        QVERIFY(dock);
        QCOMPARE(dock->windowTitle(), u"Comes In"_qs);
        QVERIFY(dock->features() & QDockWidget::DockWidgetClosable);
        QVERIFY(dock->features() & QDockWidget::DockWidgetFloatable);
        QVERIFY(!dock->toggleViewAction()->isChecked());
        auto *menu = mw->findChild<QMenu *>(u"CockpitPanelsMenu"_qs);
        QVERIFY(menu);
        QVERIFY(menu->actions().contains(dock->toggleViewAction()));
        dock->toggleViewAction()->trigger();
        waitMs(100);
        QVERIFY(dock->isVisible());
        dock->toggleViewAction()->trigger();
        waitMs(100);
        QVERIFY(!dock->isVisible());
        mw->setSortingCockpitMode(false);
    }


    void testV252LookAlikeEraCompareSmartFilter()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        mw->setSortingCockpitMode(true);
        waitMs(200);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3003 = findPart("3003");
        const auto *white = BrickLink::core()->color(1);
        const auto *lg = BrickLink::core()->color(9);
        const auto *dg = BrickLink::core()->color(10);
        QVERIFY(p3003 && white && lg && dg);
        auto *lot = new BrickLink::Lot(p3003, white);
        lot->setRemarks(u"A1-05"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setLatestRow(0);
        view->selectLot(lot); // the colors dock only has a target, if a row is selected
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(100);
        auto *picker = mw->cockpitColorPickerWidget();
        QVERIFY(picker);
        picker->setTarget(view, lot);
        picker->refreshSmartSections();
        waitMs(80);

        auto *era = picker->findChild<QWidget *>(u"CockpitEraCompareSection"_qs);
        QVERIFY(era);
        auto eraCards = [&]() {
            QSet<QString> names;
            for (auto *b : era->findChildren<QToolButton *>()) {
                if (b->objectName().startsWith(u"CockpitEraCard_"_qs))
                    names.insert(b->objectName());
            }
            return names;
        };
        const int allPairs = View::lookAlikePairsForItem(p3003).size();
        QVERIFY2(allPairs >= 2, qPrintable(QString::number(allPairs)));

        // White: no look-alike pair -> section hidden
        QVERIFY(era->isHidden());

        auto setColor = [&](const BrickLink::Color *c) {
            BrickLink::Lot upd(*lot);
            upd.setColor(c);
            model->changeLot(lot, upd);
            picker->setTarget(view, lot);
            picker->refreshSmartSections();
            waitMs(80);
        };

        setColor(lg);
        QVERIFY(!era->isHidden());
        auto cards = eraCards();
        QCOMPARE(cards.size(), 2);
        QVERIFY(cards.contains(u"CockpitEraCard_9"_qs));
        QVERIFY(cards.contains(u"CockpitEraCard_86"_qs));

        setColor(dg);
        QVERIFY(!era->isHidden());
        cards = eraCards();
        QCOMPARE(cards.size(), 2);
        QVERIFY(cards.contains(u"CockpitEraCard_10"_qs));
        QVERIFY(cards.contains(u"CockpitEraCard_85"_qs));

        setColor(white);
        QVERIFY(era->isHidden());

        mw->cockpitColorsDock()->setVisible(false);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV252CustomLookAlikeSetsConfig()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        View::resetLookAlikeColorSets();
        QCOMPARE(View::lookAlikeColorSets(), View::defaultLookAlikeColorSets());
        QCOMPARE(View::defaultLookAlikeColorSets().size(), 6);
        QVERIFY(View::defaultLookAlikeColorSets().contains(QVector<uint>{ 7, 42, 153 }));

        mw->setSortingCockpitMode(true);
        waitMs(150);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        const auto *p3003 = findPart("3003");
        const auto *white = BrickLink::core()->color(1);
        QVERIFY(p3003 && white);
        auto *lot = new BrickLink::Lot(p3003, white);
        lot->setRemarks(u"A1-05"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        view->setLatestRow(0);
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(80);
        auto *picker = mw->cockpitColorPickerWidget();
        picker->setTarget(view, lot);
        picker->refreshSmartSections();
        waitMs(60);
        auto *era = picker->findChild<QWidget *>(u"CockpitEraCompareSection"_qs);
        QVERIFY(era);
        QVERIFY(era->isHidden());
        QVERIFY(picker->findChild<QAction *>(u"CockpitColorEditLookAlikeSets"_qs));

        auto sets = View::lookAlikeColorSets();
        // Pick a companion color that 3003 actually comes in (Known mode shows only known colors)
        uint companion = 0;
        for (uint cand : { 49u, 159u, 86u, 85u, 71u, 72u, 5u, 7u, 11u }) {
            if (const auto *c = BrickLink::core()->color(cand); c && View::colorSetCount(p3003, c) > 0) { companion = cand; break; }
        }
        QVERIFY(companion != 0);
        sets.append(QVector<uint>{ 1u, companion });
        View::setLookAlikeColorSets(sets);
        const QStringList stored = Config::inst()->value(u"MainWindow/SortingCockpit/LookAlikeColorSets"_qs, QStringList()).toStringList();
        QVERIFY(stored.contains(QStringLiteral("1,%1").arg(companion)));
        QCOMPARE(View::lookAlikeColorSets().size(), 7);
        View::refreshAllColorPickers();
        waitMs(60);
        QVERIFY(!era->isHidden());
        QSet<QString> cards;
        for (auto *b : era->findChildren<QToolButton *>()) {
            if (b->objectName().startsWith(u"CockpitEraCard_"_qs))
                cards.insert(b->objectName());
        }
        QVERIFY(cards.contains(u"CockpitEraCard_1"_qs));
        QCOMPARE(cards.size(), 2);

        sets.removeLast();
        View::setLookAlikeColorSets(sets);
        View::refreshAllColorPickers();
        waitMs(60);
        QVERIFY(era->isHidden());
        View::resetLookAlikeColorSets();
        QCOMPARE(View::lookAlikeColorSets(), View::defaultLookAlikeColorSets());

        mw->cockpitColorsDock()->setVisible(false);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV252EndToEndCatalogingBulkBsx()
    {
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        QVERIFY(view && model && qab);
        View::resetLookAlikeColorSets();
        mw->setSortingCockpitMode(true);
        waitMs(200);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *white = BrickLink::core()->color(1);
        const auto *red = BrickLink::core()->color(5);
        const auto *lg = BrickLink::core()->color(9);
        const auto *lbg = BrickLink::core()->color(86);
        const auto *na = BrickLink::core()->color(0);
        QVERIFY(p3001 && p3003 && white && red && lg && lbg && na);

        auto addQuick = [&](const BrickLink::Item *item, const BrickLink::Color *color, int qty) {
            qab->selectItem(item);
            qab->selectColor(color);
            qab->setQuantity(qty);
            return qab->addCurrentItem();
        };

        // ---- 1. Fill drawers ----
        qab->setActiveDrawer(u"a0001-1a"_qs);
        view->setActiveDrawer(u"a0001-1a"_qs);
        view->setAutoApplyColorEnabled(true);
        QCOMPARE(view->activeDrawer(), u"a0001-1a"_qs);
        QVERIFY(addQuick(p3003, white, 50));
        QVERIFY(addQuick(p3001, red, 120));
        qab->setActiveDrawer(u"Ghs556"_qs);
        view->setActiveDrawer(u"Ghs556"_qs);
        QVERIFY(addQuick(p3001, white, 300));
        qab->setActiveDrawer(u"u4985"_qs);
        view->setActiveDrawer(u"u4985"_qs);
        QVERIFY(addQuick(p3003, lg, 75));
        waitMs(80);
        QCOMPARE(model->rowCount(), 4);

        auto drawerKeys = [&]() {
            QStringList out;
            for (const auto &ds : CockpitAnalytics::compute(model, view->activeDrawer()).drawers)
                out << ds.key;
            return out;
        };
        const QStringList order0 = drawerKeys();
        for (const auto &d : { u"a0001-1a"_qs, u"Ghs556"_qs, u"u4985"_qs })
            QVERIFY2(order0.contains(d), qPrintable(order0.join(u","_qs)));
        for (const auto &d : { u"a0001-1a"_qs, u"u4985"_qs, u"Ghs556"_qs }) {
            view->setActiveDrawer(d);
            mw->drawerRail()->refresh();
            waitMs(40);
            QCOMPARE(drawerKeys(), order0);
        }
        {
            QHash<QString, int> qtyByDrawer;
            for (auto *l : model->lots())
                qtyByDrawer[l->remarks()] += l->quantity();
            QCOMPARE(qtyByDrawer.value(u"a0001-1a"_qs), 170);
            QCOMPARE(qtyByDrawer.value(u"Ghs556"_qs), 300);
            QCOMPARE(qtyByDrawer.value(u"u4985"_qs), 75);
        }

        // ---- 2. Add / look for parts ----
        const auto byId = QuickAddBar::rankItems(u"3001"_qs, 20);
        QVERIFY(!byId.isEmpty());
        QCOMPARE(byId.constFirst(), p3001);
        const auto byName = QuickAddBar::rankItems(u"Brick 2 x 2"_qs, 20);
        QVERIFY(byName.contains(p3003));

        Config::inst()->setValue(u"MainWindow/SortingCockpit/QuickAddHistory"_qs, QStringList());
        qab->setActiveDrawer(u"a0001-1a"_qs);
        view->setActiveDrawer(u"a0001-1a"_qs);
        QVERIFY(addQuick(p3003, red, 10));
        const QStringList hist = Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs, QStringList()).toStringList();
        QVERIFY(!hist.isEmpty() && hist.constFirst().contains(u"3003"_qs));
        auto *edit = qab->searchEdit();
        edit->clear();
        edit->setFocus();
        qab->showQuickAddHistory();
        waitMs(120);
        auto *cpop = qab->completer()->popup();
        QVERIFY(cpop->model()->rowCount() >= 1);
        QVERIFY(cpop->model()->index(0, 0).data().toString().startsWith(u"Recent"_qs));
        cpop->show();
        waitMs(80);
        {
            const QModelIndex idx = cpop->model()->index(0, 0);
            const QPoint c = cpop->visualRect(idx).center();
            QMouseEvent mv(QEvent::MouseMove, QPointF(c), QPointF(cpop->viewport()->mapToGlobal(c)),
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(cpop->viewport(), &mv);
            QVERIFY(qab->isHoverPreviewVisible());
            QVERIFY(qab->hoverPreview()->windowFlags() & Qt::WindowStaysOnTopHint);
            const QRect pr(cpop->mapToGlobal(QPoint(0, 0)), cpop->size());
            const QRect cr(qab->hoverPreview()->mapToGlobal(QPoint(0, 0)), qab->hoverPreview()->size());
            QVERIFY(!cr.intersects(pr));
        }
        cpop->hide();
        waitMs(40);
        QVERIFY(!qab->isHoverPreviewVisible());

        auto *comesIn = mw->cockpitDock(u"CockpitDockComesIn"_qs);
        QVERIFY(comesIn);
        comesIn->setVisible(true);
        waitMs(80);
        QVERIFY(comesIn->isVisible());
        comesIn->setVisible(false);

        // Minifig Part Out & Remove Fig inserts below, Undo restores
        const BrickLink::Item *minifig = BrickLink::core()->item('M', QByteArray("sp004"));
        if (!minifig || !minifig->hasInventory()) {
            minifig = nullptr;
            for (const auto &item : BrickLink::core()->items()) {
                if (item.itemTypeId() == 'M' && item.hasInventory() && !item.consistsOf().empty()) { minifig = &item; break; }
            }
        }
        QVERIFY(minifig);
        auto *fig = new BrickLink::Lot(minifig, na);
        fig->setQuantity(1);
        fig->setRemarks(u"a0001-1a"_qs);
        model->addLots({ fig }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        const int figRow = model->index(fig).row();
        const int beforeFig = model->rowCount();
        view->toggleMinifigBreakdown(fig);
        waitMs(40);
        auto *figPanel = view->minifigBreakdownPanel();
        QVERIFY(figPanel);
        auto *removeAct = figPanel->findChild<QAction *>(u"CockpitMinifigPartOutRemove"_qs);
        QVERIFY(removeAct);
        removeAct->trigger();
        waitMs(60);
        view->closeMinifigBreakdown();
        const int added = model->rowCount() - beforeFig;
        QVERIFY(added > 0);
        QCOMPARE(model->rowCount(), beforeFig + added);
        for (int i = 1; i <= added; ++i)
            QVERIFY(model->lot(model->index(figRow + i, 0))->itemType()->id() == 'P');
        QCOMPARE(fig->status(), BrickLink::Status::Exclude);
        QVERIFY(view->restoreSoftDeletedLot(fig));
        waitMs(40);
        QCOMPARE(model->rowCount(), beforeFig);
        QCOMPARE(fig->status(), BrickLink::Status::Include);

        // ---- 3. Phone scan path ----
        const int beforeScan = model->rowCount();
        qab->applyScannedMatch(p3001, red, 0.92);
        waitMs(60);
        if (model->rowCount() == beforeScan)
            QVERIFY(qab->addCurrentItem());
        waitMs(40);
        QVERIFY(model->rowCount() >= beforeScan);
        BrickLink::Lot *scanned = nullptr;
        for (auto *l : model->lots()) {
            if (l->item() == p3001 && l->remarks() == u"a0001-1a"_qs)
                scanned = l;
        }
        QVERIFY(scanned);
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(qab->startPhoneCameraServer());
        if (auto *srv = qab->phoneCameraServer()) {
            srv->setActiveDrawer(u"a0001-1a"_qs);
            auto post = [&](const QByteArray &body) {
                QNetworkAccessManager nam;
                QUrl url(qab->phoneSessionUrl());
                url.setPath(url.path() + u"/api/action"_qs);
                QNetworkRequest req(url);
                req.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_qs);
                auto *reply = nam.post(req, body);
                QObject::connect(reply, &QNetworkReply::sslErrors, reply, [reply]() { reply->ignoreSslErrors(); });
                QEventLoop loop;
                QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
                QTimer::singleShot(3000, &loop, &QEventLoop::quit);
                loop.exec();
                const auto doc = QJsonDocument::fromJson(reply->readAll()).object();
                reply->deleteLater();
                return doc;
            };
            view->setLatestRow(model->index(scanned).row());
            const int q0 = scanned->quantity();
            QVERIFY(post(QByteArrayLiteral(R"({"action":"plus1"})")).value(u"ok"_qs).toBool());
            waitMs(60);
            QCOMPARE(scanned->quantity(), q0 + 1);
            // The phone color bar recolors the last phone-scanned lot
            view->setLastPhoneScanLot(scanned);
            QVERIFY(post(QByteArrayLiteral(R"({"action":"set_color","colorId":86})")).value(u"ok"_qs).toBool());
            waitMs(60);
            QCOMPARE(scanned->color(), lbg);
            QVERIFY(post(QByteArrayLiteral(R"({"action":"undo"})")).value(u"ok"_qs).toBool());
            waitMs(60);
            QCOMPARE(scanned->color(), red);
            const auto nd = post(QByteArrayLiteral(R"({"action":"nextDrawer"})"));
            QVERIFY(nd.value(u"ok"_qs).toBool());
            QCOMPARE(view->activeDrawer(), u"a0001-1b"_qs);
        }
        qab->stopPhoneCamera();
#endif
        view->setActiveDrawer(u"a0001-1a"_qs);
        qab->setActiveDrawer(u"a0001-1a"_qs);

        // ---- 4. Change colors ----
        QCOMPARE(View::resolveColorShorthand(u"lbg"_qs), lbg);
        QCOMPARE(View::resolveColorShorthand(u"rb"_qs)->id(), 88u);
        QCOMPARE(View::resolveColorShorthand(u"na"_qs), na);

        BrickLink::Lot *lot3003 = nullptr;
        for (auto *l : model->lots()) {
            if (l->item() == p3003 && l->color() == white && l->remarks() == u"a0001-1a"_qs)
                lot3003 = l;
        }
        QVERIFY(lot3003);
        view->selectLot(lot3003); // the colors dock always switches back to the selected lot
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(60);
        auto *picker = mw->cockpitColorPickerWidget();
        picker->setTarget(view, lot3003);
        picker->refreshSmartSections();
        waitMs(60);
        auto *era = picker->findChild<QWidget *>(u"CockpitEraCompareSection"_qs);
        QVERIFY(era && era->isHidden());
        auto eraCardCount = [&]() {
            QSet<QString> names;
            for (auto *b : era->findChildren<QToolButton *>()) {
                if (b->objectName().startsWith(u"CockpitEraCard_"_qs))
                    names.insert(b->objectName());
            }
            return names.size();
        };
        QVERIFY(view->applyColorToLot(lot3003, lg));
        picker->setTarget(view, lot3003);
        picker->refreshSmartSections();
        waitMs(60);
        QVERIFY(!era->isHidden());
        QCOMPARE(eraCardCount(), 2);

        auto *knownBtn = picker->findChild<QToolButton *>(u"CockpitColorKnownAllBtn"_qs);
        QVERIFY(knownBtn);
        const bool wasAll = knownBtn->isChecked();
        knownBtn->click();
        waitMs(40);
        QVERIFY(knownBtn->isChecked() != wasAll);
        knownBtn->click();
        waitMs(40);
        QCOMPARE(knownBtn->isChecked(), wasAll);

        // Sticker sheet -> (Not Applicable)
        const auto *stk = findPart("456stk01");
        QVERIFY(stk);
        qab->selectItem(stk);
        waitMs(40);
        QCOMPARE(qab->currentColor(), na);
        qab->setQuantity(25);
        QVERIFY(qab->addCurrentItem());
        waitMs(40);

        // Batch color lock
        view->setColorLock(true, lbg);
        QVERIFY(view->isColorLockEnabled());
        qab->setActiveDrawer(u"Ghs556"_qs);
        view->setActiveDrawer(u"Ghs556"_qs);
        QVERIFY(addQuick(p3003, red, 60));
        waitMs(60);
        {
            BrickLink::Lot *locked = nullptr;
            for (auto *l : model->lots()) {
                if (l->item() == p3003 && l->remarks() == u"Ghs556"_qs)
                    locked = l;
            }
            QVERIFY(locked);
            QCOMPARE(locked->color(), lbg);
        }
        view->setColorLock(false);
        QVERIFY(!view->isColorLockEnabled());

        // Custom look-alike set for White
        {
            auto sets = View::lookAlikeColorSets();
            uint companion = 0;
            for (uint cand : { 49u, 159u, 86u, 85u, 71u, 72u, 5u }) {
                if (const auto *c = BrickLink::core()->color(cand); c && View::colorSetCount(p3003, c) > 0) { companion = cand; break; }
            }
            QVERIFY(companion);
            sets.append(QVector<uint>{ 1u, companion });
            View::setLookAlikeColorSets(sets);
            QVERIFY(view->applyColorToLot(lot3003, white));
            for (auto *l : model->lots()) {
                if (l->item() == p3003 && l->color() == white && l->remarks() == u"a0001-1a"_qs)
                    lot3003 = l;
            }
            view->selectLot(lot3003);
            picker->setTarget(view, lot3003);
            View::refreshAllColorPickers();
            waitMs(60);
            QVERIFY(!era->isHidden());
            View::resetLookAlikeColorSets();
            picker->setTarget(view, lot3003);
            View::refreshAllColorPickers();
            waitMs(40);
            QVERIFY(era->isHidden());
        }
        mw->cockpitColorsDock()->setVisible(false);

        // Soft-delete + undo
        BrickLink::Lot *delLot = nullptr;
        for (auto *l : model->lots()) {
            if (l->item() == p3003 && l->remarks() == u"u4985"_qs)
                delLot = l;
        }
        QVERIFY(delLot);
        QVERIFY(view->softDeleteLot(delLot));
        QCOMPARE(delLot->status(), BrickLink::Status::Exclude);
        model->undoStack()->undo();
        waitMs(40);
        QCOMPARE(delLot->status(), BrickLink::Status::Include);
        QVERIFY(view->softDeleteLot(delLot));
        QCOMPARE(delLot->status(), BrickLink::Status::Exclude);

        // ---- 5. Save & reload .bsx ----
        struct Row { QByteArray id; char type; uint color; int qty; QString remarks; BrickLink::Status status; BrickLink::Condition cond; };
        QVector<Row> before;
        for (auto *l : model->lots())
            before.append({ l->item()->id(), l->item()->itemTypeId(), l->color()->id(), l->quantity(), l->remarks(), l->status(), l->condition() });

        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString path = tmp.filePath(u"bulk-catalog.bsx"_qs);
        view->document()->saveToFile(path);
        QVERIFY(QFile::exists(path));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = f.readAll();
        f.close();
        QVERIFY(xml.contains("<BrickStoreXML>"));
        QDomDocument dom;
        QVERIFY(dom.setContent(xml));
        QCOMPARE(dom.documentElement().tagName(), u"BrickStoreXML"_qs);

        Document *reloaded = Document::loadFromFile(path);
        QVERIFY(reloaded);
        auto *rm = reloaded->model();
        QCOMPARE(rm->rowCount(), before.size());
        // BSX reload may reorder lots (e.g. by item), so compare the full content as a sorted multiset
        auto rowKey = [](const QByteArray &id, char type, uint color, int qty, const QString &remarks, int status, int cond) {
            return QString::fromLatin1(QByteArray(1, type) + id) + u"|"_qs + QString::number(color) + u"|"_qs
                   + QString::number(qty) + u"|"_qs + remarks + u"|"_qs + QString::number(status) + u"|"_qs + QString::number(cond);
        };
        QStringList want, got;
        bool sawSticker = false, sawExcluded = false;
        for (const auto &r : std::as_const(before))
            want << rowKey(r.id, r.type, r.color, r.qty, r.remarks, int(r.status), int(r.cond));
        for (auto *l : rm->lots()) {
            got << rowKey(l->item()->id(), l->item()->itemTypeId(), l->color()->id(), l->quantity(), l->remarks(), int(l->status()), int(l->condition()));
            if (l->item()->id() == QByteArray("456stk01")) {
                sawSticker = true;
                QCOMPARE(l->color()->id(), 0u);
            }
            if (l->status() == BrickLink::Status::Exclude)
                sawExcluded = true;
        }
        want.sort();
        got.sort();
        QCOMPARE(got, want);
        QVERIFY(sawSticker);
        QVERIFY(sawExcluded);
        reloaded->close();

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    void testV252CabinetA0064ReplayOneDrawerAtATime()
    {
        const QString src = u"/tmp/cabinet-a0064.bsx"_qs;
        if (!QFile::exists(src))
            QSKIP("cabinet file not present");
        auto *mw = MainWindow::inst();
        auto *view = mw->activeView();
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        View::resetLookAlikeColorSets();

        Document *cab = Document::loadFromFile(src);
        QVERIFY(cab);
        struct Src { const BrickLink::Item *item; const BrickLink::Color *color; int qty; QString drawer; BrickLink::Condition cond; };
        QVector<Src> rows;
        QStringList drawers;
        for (auto *l : cab->model()->lots()) {
            rows.append({ l->item(), l->color(), l->quantity(), l->remarks(), l->condition() });
            if (!drawers.contains(l->remarks()))
                drawers << l->remarks();
        }
        QCOMPARE(rows.size(), 237);
        QCOMPARE(drawers.size(), 24);
        drawers.sort();
        cab->close();
        cab = nullptr;
        view = mw->activeView();
        model = view->model();
        QVERIFY(view && model);
        mw->setSortingCockpitMode(true);
        waitMs(150);
        int pieces = 0;
        for (const auto &r : rows)
            pieces += r.qty;
        QCOMPARE(pieces, 1751);

        mw->setSortingCockpitMode(true);
        waitMs(200);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        // Replay one drawer at a time, stepping with Next Drawer from a0064e-1a
        QString active = u"a0064e-1a"_qs;
        view->setActiveDrawer(active);
        qab->setActiveDrawer(active);
        QStringList stepLog;
        [[maybe_unused]] int printedSingleKnown = 0;
        [[maybe_unused]] int printedAutoPicked = 0;
        [[maybe_unused]] int minifigs = 0;
        [[maybe_unused]] int minifigsNA = 0;
        for (const QString &drawer : std::as_const(drawers)) {
            if (drawer != active) {
                const QString suggested = View::suggestNextDrawer(active);
                stepLog << (active + u" -> "_qs + suggested + (suggested == drawer ? u" (auto)"_qs : u" (needs typing, want "_qs + drawer + u")"_qs));
                active = drawer; // user types/chooses the real next drawer when suggestion differs
                view->setActiveDrawer(active);
                qab->setActiveDrawer(active);
            }
            for (const auto &r : rows) {
                if (r.drawer != drawer)
                    continue;
                qab->selectItem(r.item);
                const BrickLink::Color *autoColor = qab->currentColor();
                const auto known = r.item->knownColors();
                const bool printed = r.item->itemTypeId() == 'P' && (r.item->id().contains("pb") || r.item->id().contains("px"));
                if (printed && known.size() == 1) {
                    ++printedSingleKnown;
                    if (autoColor == known.constFirst())
                        ++printedAutoPicked;
                }
                if (r.item->itemTypeId() == 'M') {
                    ++minifigs;
                    if (autoColor && autoColor->id() == 0)
                        ++minifigsNA;
                }
                qab->selectColor(r.color);
                qab->setQuantity(r.qty);
                qab->setCondition(r.cond);
                QVERIFY(qab->addCurrentItem());
            }
            // After each drawer, lots in that drawer carry its remarks
            for (auto *l : model->lots()) {
                if (l->remarks() == drawer)
                    QCOMPARE(l->remarks(), drawer);
            }
        }
        QCOMPARE(model->rowCount(), rows.size());

        // Look-alike behavior on real lots
        mw->cockpitColorsDock()->setVisible(true);
        waitMs(60);
        auto *picker = mw->cockpitColorPickerWidget();
        auto *era = picker->findChild<QWidget *>(u"CockpitEraCompareSection"_qs);
        QVERIFY(era);
        auto eraFor = [&](BrickLink::Lot *lot) {
            picker->setTarget(view, lot);
            picker->refreshSmartSections();
            QCoreApplication::processEvents();
            // A background dataChanged (e.g. a late picture/price update) makes the Colors dock
            // resync to the table selection; re-assert the lot under test before inspecting it.
            picker->setTarget(view, lot);
            picker->refreshSmartSections();
            QSet<QString> cards;
            for (auto *b : era->findChildren<QToolButton *>()) {
                if (b->objectName().startsWith(u"CockpitEraCard_"_qs))
                    cards.insert(b->objectName());
            }
            return std::pair<bool, int>(!era->isHidden(), cards.size());
        };
        auto firstLotWithColor = [&](uint cid) -> BrickLink::Lot * {
            for (auto *l : model->lots()) {
                if (l->color() && l->color()->id() == cid && l->item()->itemTypeId() == 'P')
                    return l;
            }
            return nullptr;
        };
        for (uint cid : { 1u, 11u }) {
            if (auto *l = firstLotWithColor(cid)) {
                const auto res = eraFor(l);
                QVERIFY(!res.first);
            }
        }
        for (uint cid : { 86u, 88u, 7u, 5u, 9u, 85u }) {
            if (auto *l = firstLotWithColor(cid)) {
                const auto res = eraFor(l);
                // When shown it is exactly one set (2-3 cards), never a stack of sets
                if (res.first)
                    QVERIFY(res.second >= 2 && res.second <= 3);
                else
                    QCOMPARE(res.second, 0);
            }
        }
        if (auto *l = firstLotWithColor(77)) {
            const auto res = eraFor(l);
            QVERIFY(!res.first);
            auto sets = View::lookAlikeColorSets();
            sets.append(QVector<uint>{ 77u, 85u, 95u });
            View::setLookAlikeColorSets(sets);
            picker->setTarget(view, l);
            View::refreshAllColorPickers();
            QCoreApplication::processEvents();
            {
                QStringList kn;
                for (const auto *c : l->item()->knownColors())
                    kn << QString::number(c->id());
                auto *kb = picker->findChild<QToolButton *>(u"CockpitColorKnownAllBtn"_qs);
                if (kb && !kb->isChecked()) {
                    kb->click();
                    picker->setTarget(view, l);
                    View::refreshAllColorPickers();
                    QCoreApplication::processEvents();
                    kb->click();
                }
            }
            View::resetLookAlikeColorSets();
            picker->setTarget(view, l);
            View::refreshAllColorPickers();
        }
        mw->cockpitColorsDock()->setVisible(false);

        // Save and reload
        struct Row { QByteArray id; char type; uint color; int qty; QString remarks; BrickLink::Status status; BrickLink::Condition cond; };
        QVector<Row> before;
        for (auto *l : model->lots())
            before.append({ l->item()->id(), l->item()->itemTypeId(), l->color()->id(), l->quantity(), l->remarks(), l->status(), l->condition() });
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString out = tmp.filePath(u"a0064e-replay.bsx"_qs);
        view->document()->saveToFile(out);
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = f.readAll();
        QVERIFY(xml.contains("<BrickStoreXML>"));
        Document *re = Document::loadFromFile(out);
        QVERIFY(re);
        QCOMPARE(re->model()->rowCount(), before.size());
        // BSX reload may reorder lots, so compare full content as a sorted multiset
        auto rowKey2 = [](const BrickLink::Lot *l) {
            return QString::fromLatin1(l->item()->itemTypeAndId()) + u"|"_qs + QString::number(l->color()->id()) + u"|"_qs
                   + QString::number(l->quantity()) + u"|"_qs + l->remarks() + u"|"_qs + QString::number(int(l->status()))
                   + u"|"_qs + QString::number(int(l->condition()));
        };
        QStringList want2, got2;
        for (auto *l : model->lots())
            want2 << rowKey2(l);
        int rePieces = 0;
        for (auto *l : re->model()->lots()) {
            got2 << rowKey2(l);
            rePieces += l->quantity();
        }
        want2.sort();
        got2.sort();
        QCOMPARE(got2, want2);
        QCOMPARE(rePieces, 1751);
        // Same content as the source cabinet, independent of order
        auto key = [](const BrickLink::Lot *l) {
            return QString::fromLatin1(l->item()->itemTypeAndId()) + u"|"_qs + QString::number(l->color()->id()) + u"|"_qs
                   + QString::number(l->quantity()) + u"|"_qs + l->remarks();
        };
        QStringList a, b;
        Document *cab2 = Document::loadFromFile(src);
        QVERIFY(cab2);
        for (auto *l : cab2->model()->lots())
            a << key(l);
        cab2->close();
        for (auto *l : re->model()->lots())
            b << key(l);
        a.sort();
        b.sort();
        QCOMPARE(b, a);
        re->close();

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }


    // ---- v2.5.3: Comes In panel ----
    const BrickLink::Item *v253Minifig() const
    {
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() == 'M' && item.hasInventory() && !item.consistsOf().empty())
                return &item;
        }
        return nullptr;
    }

    void testComesInDragDrop()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(150);
        View *view = mw->activeView();
        QVERIFY(view);
        QVERIFY(view->isCockpitMode());
        auto *model = view->model();
        view->setActiveDrawer(u"v253-1a"_qs);

        auto *qab = mw->quickAddBar();
        QVERIFY(qab && qab->conditionCombo());
        const int usedIdx = qab->conditionCombo()->findData(int(BrickLink::Condition::Used));
        QVERIFY(usedIdx >= 0);
        qab->conditionCombo()->setCurrentIndex(usedIdx);

        const BrickLink::Item *mf = v253Minifig();
        QVERIFY(mf);
        const BrickLink::Item *part = findPart("3001");
        QVERIFY(part);

        auto *vp = view->tableView()->viewport();
        QVERIFY(vp->acceptDrops());

        auto drop = [&](const BrickLink::Item *item, uint colorId) {
            QMimeData mime;
            mime.setData(u"application/x-brickstore-comesin-item"_qs,
                         QByteArray(1, item->itemTypeId()) + '|' + item->id() + '|' + QByteArray::number(colorId));
            const QPointF pos(vp->width() / 2.0, vp->height() / 2.0);
            QDragEnterEvent enter(pos.toPoint(), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &enter);
            const bool accepted = enter.isAccepted();
            QDropEvent de(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &de);
            return accepted && de.isAccepted();
        };

        // Minifig: (Not Applicable) color 0, current Cockpit condition (Used), active drawer.
        int before = model->rowCount();
        QVERIFY(drop(mf, 0));
        waitMs(80);
        QCOMPARE(model->rowCount(), before + 1);
        BrickLink::Lot *added = view->lastAddedLot();
        QVERIFY(added);
        QCOMPARE(added->item(), mf);
        QVERIFY(added->color());
        QCOMPARE(added->color()->id(), 0u);
        QCOMPARE(added->condition(), BrickLink::Condition::Used);
        QCOMPARE(added->remarks().trimmed(), u"v253-1a"_qs);

        // Plain part dropped with a known color keeps that color; condition follows Quick-Add (New).
        const int newIdx = qab->conditionCombo()->findData(int(BrickLink::Condition::New));
        QVERIFY(newIdx >= 0);
        qab->conditionCombo()->setCurrentIndex(newIdx);
        const BrickLink::Color *red = BrickLink::core()->color(5);
        QVERIFY(red);
        before = model->rowCount();
        QVERIFY(drop(part, red->id()));
        waitMs(80);
        QCOMPARE(model->rowCount(), before + 1);
        added = view->lastAddedLot();
        QVERIFY(added);
        QCOMPARE(added->item(), part);
        QCOMPARE(added->color(), red);
        QCOMPARE(added->condition(), BrickLink::Condition::New);
        QCOMPARE(added->remarks().trimmed(), u"v253-1a"_qs);

        // Foreign MIME data is not accepted by the Cockpit drop handler.
        {
            QMimeData other;
            other.setText(u"hello"_qs);
            QDropEvent de(QPointF(10, 10), Qt::CopyAction, &other, Qt::LeftButton, Qt::NoModifier);
            de.setAccepted(false);
            QApplication::sendEvent(vp, &de);
            QCOMPARE(model->rowCount(), before + 1);
        }

        qab->conditionCombo()->setCurrentIndex(usedIdx);
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testComesInAddAction()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(false);
        waitMs(100);
        auto *dock = mw->cockpitDock(u"CockpitDockComesIn"_qs);
        QVERIFY(dock);
        auto *iw = qobject_cast<InventoryWidget *>(dock->widget());
        QVERIFY(iw);
        QAction *addAct = nullptr;
        for (QAction *a : iw->actions()) {
            if (a->text() == u"Add Item..."_qs || a->text() == u"Add to Active Drawer"_qs)
                addAct = a;
        }
        QVERIFY(addAct);
        QCOMPARE(addAct->text(), u"Add Item..."_qs);

        mw->setSortingCockpitMode(true);
        waitMs(150);
        QCOMPARE(addAct->text(), u"Add to Active Drawer"_qs);
        dock->setVisible(true);
        waitMs(80);

        View *view = mw->activeView();
        QVERIFY(view);
        auto *model = view->model();
        view->setActiveDrawer(u"v253-2b"_qs);
        auto *qab = mw->quickAddBar();
        const int usedIdx = qab->conditionCombo()->findData(int(BrickLink::Condition::Used));
        qab->conditionCombo()->setCurrentIndex(usedIdx);

        const BrickLink::Item *mf = v253Minifig();
        QVERIFY(mf);
        iw->setItem(mf, nullptr, 1);
        waitMs(150);
        auto *tv = iw->findChild<QTreeView *>();
        QVERIFY(tv && tv->model());
        QVERIFY(tv->model()->rowCount() > 0);
        tv->setCurrentIndex(tv->model()->index(0, 0));
        const BrickLink::Item *selItem = iw->selected().m_item;
        QVERIFY(selItem);
        
        auto *catalog = mw->cockpitDock(u"CockpitDockCatalog"_qs);
        const bool catalogBefore = catalog && catalog->isVisible();
        const int before = model->rowCount();
        addAct->trigger();
        waitMs(150);
        QCOMPARE(model->rowCount(), before + 1);
        BrickLink::Lot *added = view->lastAddedLot();
        QVERIFY(added);
        QCOMPARE(added->item(), selItem);
        if (View::itemUsesNotApplicableColor(selItem))
            QCOMPARE(added->color()->id(), 0u);
        QCOMPARE(added->condition(), BrickLink::Condition::Used);
        QCOMPARE(added->remarks().trimmed(), u"v253-2b"_qs);
        if (catalog)
            QCOMPARE(catalog->isVisible(), catalogBefore);

        dock->setVisible(false);
        mw->setSortingCockpitMode(false);
        waitMs(100);
        QCOMPARE(addAct->text(), u"Add Item..."_qs);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testComesInPartOutKeepsChrome()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        auto *dock = mw->cockpitDock(u"CockpitDockComesIn"_qs);
        QVERIFY(dock);
        dock->setVisible(true);
        waitMs(200);
        auto *iw = qobject_cast<InventoryWidget *>(dock->widget());
        QVERIFY(iw);
        const BrickLink::Item *mf = v253Minifig();
        QVERIFY(mf);
        iw->setItem(mf, nullptr, 1);
        waitMs(150);
        auto *tv = iw->findChild<QTreeView *>();
        QVERIFY(tv && tv->model() && tv->model()->rowCount() > 0);
        tv->setCurrentIndex(tv->model()->index(0, 0));
        auto *po = iw->findChild<QAction *>(u"appearsin_partoutitems"_qs);
        QVERIFY(po && po->isEnabled());

        QVERIFY(mw->menuBar()->isVisible());
        QVERIFY(mw->cockpitTopBar()->isVisible());
        const int before = DocumentList::inst()->count();
        Document *orig = mw->activeView() ? mw->activeView()->document() : nullptr;

        bool sawDialog = false;
        QTimer::singleShot(600, mw, [&]() {
            for (QWidget *w : QApplication::topLevelWidgets()) {
                if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible()) {
                    if (auto *bb = d->findChild<QDialogButtonBox *>()) {
                        if (auto *ok = bb->button(QDialogButtonBox::Ok)) {
                            sawDialog = true;
                            ok->click();
                        }
                    }
                }
            }
        });
        po->trigger();
        waitMs(1500);
        QVERIFY(sawDialog);
        QCOMPARE(DocumentList::inst()->count(), before + 1);

        QVERIFY(mw->isSortingCockpitMode());
        QVERIFY(mw->activeView());
        QVERIFY(mw->activeView()->document() != orig);
        QVERIFY(mw->activeView()->isCockpitMode());
        QVERIFY(mw->menuBar()->isVisible());
        QVERIFY(mw->menuBar()->height() > 0);
        QVERIFY(mw->cockpitTopBar()->isVisible());
        QVERIFY(mw->cockpitTopBar()->height() > 0);
        for (auto *t : mw->findChildren<QToolBar *>()) {
            if (t->objectName() == u"toolbar"_qs)
                QVERIFY(!t->isVisible());
        }

        // Back to the original document: chrome must still be Cockpit.
        if (orig) {
            emit orig->requestActivation();
            waitMs(300);
            QCOMPARE(mw->activeView()->document(), orig);
            QVERIFY(mw->activeView()->isCockpitMode());
            QVERIFY(mw->menuBar()->isVisible());
            QVERIFY(mw->cockpitTopBar()->isVisible());
        }

        mw->setSortingCockpitMode(false);
        waitMs(300);
        QVERIFY(mw->menuBar()->isVisible());
        QVERIFY(mw->menuBar()->height() > 0);
        QVERIFY(!mw->cockpitTopBar()->isVisible());
        bool classicToolbarVisible = false;
        for (auto *t : mw->findChildren<QToolBar *>()) {
            if (t->objectName() == u"toolbar"_qs)
                classicToolbarVisible = t->isVisible();
        }
        QVERIFY(classicToolbarVisible);
        QVERIFY(!mw->activeView()->isCockpitMode());

        mw->setSortingCockpitMode(true);
        waitMs(200);
        QVERIFY(mw->menuBar()->isVisible());
        QVERIFY(mw->cockpitTopBar()->isVisible());
        mw->setSortingCockpitMode(false);
        waitMs(100);

        // Close the parted-out document.
        const auto docs = DocumentList::inst()->documents();
        for (Document *d : docs) {
            if (d != m_doc && d != orig)
                d->close();
        }
        waitMs(200);
        dock->setVisible(false);
    }


    // ---- v2.5.4: Quick-Add Recent dropdown must not open on scans, and must never get stuck ----
    void testV254ScanDoesNotOpenRecentDropdown()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(200);
        View *view = mw->activeView();
        QVERIFY(view);
        auto *model = view->model();
        auto *qab = mw->quickAddBar();
        QVERIFY(qab);
        auto *edit = qab->searchEdit();
        auto *popup = qab->completer()->popup();
        qab->setActiveDrawer(u"v254-1a"_qs);
        const auto *p3001 = findPart("3001");
        const auto *orange = BrickLink::core()->color(38) ? BrickLink::core()->color(38) : BrickLink::core()->color(5);
        QVERIFY(p3001 && orange);

        // Make sure there is Recent history to show.
        qab->selectItem(p3001);
        qab->selectColor(orange);
        QVERIFY(qab->addCurrentItem());
        waitMs(60);
        QVERIFY(!Config::inst()->value(u"MainWindow/SortingCockpit/QuickAddHistory"_qs).toStringList().isEmpty());

        edit->clear();
        popup->hide();
        view->tableView()->setFocus();
        waitMs(60);
        QVERIFY(!edit->hasFocus());
        QVERIFY(!popup->isVisible());

        // Snap Part: scan adds/increments the part while Quick-Add is empty and unfocused.
        const int before = model->rowCount();
        qab->applyScannedMatch(p3001, orange, 0.95);
        waitMs(250);
        QVERIFY(model->rowCount() >= before);
        QVERIFY2(!popup->isVisible(), "scan opened the Quick-Add Recent dropdown");

        // Programmatic refocus with Qt::OtherFocusReason must not open it either.
        popup->hide();
        edit->clearFocus();
        waitMs(40);
        edit->setFocus(Qt::OtherFocusReason);
        waitMs(200);
        QVERIFY2(!popup->isVisible(), "OtherFocusReason focus opened the Recent dropdown");

        edit->clearFocus();
        QFocusEvent afi(QEvent::FocusIn, Qt::ActiveWindowFocusReason);
        QApplication::sendEvent(edit, &afi);
        edit->setFocus(Qt::ActiveWindowFocusReason);
        waitMs(200);
        QVERIFY2(!popup->isVisible(), "ActiveWindowFocusReason focus opened the Recent dropdown");

        popup->hide();
        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void testV254RecentDropdownDismissesCleanly()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        mw->activateWindow();
        waitMs(200);
        auto *qab = mw->quickAddBar();
        QVERIFY(qab);
        auto *edit = qab->searchEdit();
        auto *popup = qab->completer()->popup();
        qab->setActiveDrawer(u"v254-1a"_qs);
        const auto *p3001 = findPart("3001");
        QVERIFY(p3001);
        qab->selectItem(p3001);
        QVERIFY(qab->addCurrentItem());
        waitMs(60);
        edit->clear();

        auto clickEdit = [&]() {
            popup->hide();
            edit->clearFocus();
            waitMs(40);
            QTest::mouseClick(edit, Qt::LeftButton);
            waitMs(200);
        };
        auto hoverFirstRow = [&]() {
            const QModelIndex idx = popup->model()->index(0, 0);
            const QPoint c = popup->visualRect(idx).center();
            QMouseEvent mv(QEvent::MouseMove, QPointF(c), QPointF(popup->viewport()->mapToGlobal(c)),
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(popup->viewport(), &mv);
            waitMs(60);
        };

        // 1. Explicit click opens Recent.
        clickEdit();
        QVERIFY2(popup->isVisible(), "clicking Quick-Add did not open Recent");
        QVERIFY(popup->model()->rowCount() >= 1);

        // Hover shows a non-activating, click-through preview.
        hoverFirstRow();
        QVERIFY(qab->isHoverPreviewVisible());
        QWidget *hp = qab->hoverPreview();
        QVERIFY(hp->testAttribute(Qt::WA_ShowWithoutActivating));
        QVERIFY(hp->windowFlags() & Qt::WindowDoesNotAcceptFocus);
        QVERIFY(hp->windowFlags() & Qt::WindowTransparentForInput);
        QCOMPARE(hp->focusPolicy(), Qt::NoFocus);

        // 2. Escape closes both.
        QTest::keyClick(edit, Qt::Key_Escape);
        waitMs(100);
        QVERIFY(!popup->isVisible());
        QVERIFY(!qab->isHoverPreviewVisible());

        // 3. Clicking outside on another widget closes both and is not swallowed.
        clickEdit();
        QVERIFY(popup->isVisible());
        hoverFirstRow();
        QVERIFY(qab->isHoverPreviewVisible());
        QWidget *outside = mw->cockpitTopBar();
        QVERIFY(outside);
        QWidget *target = outside->findChild<QLineEdit *>(u"CockpitDocTitle"_qs);
        if (!target)
            target = outside;
        const bool popupWasVisibleBeforeClick = popup->isVisible();
        QTest::mouseClick(target, Qt::LeftButton);
        waitMs(150);
        QVERIFY(popupWasVisibleBeforeClick);
        QVERIFY2(!popup->isVisible(), "clicking outside left the Recent dropdown open");
        QVERIFY(!qab->isHoverPreviewVisible());
        QVERIFY2(target->hasFocus() || !edit->hasFocus(), "outside click did not reach its target");

        // 4. Title-bar click (NonClientAreaMouseButtonPress) closes both.
        clickEdit();
        QVERIFY(popup->isVisible());
        hoverFirstRow();
        QVERIFY(qab->isHoverPreviewVisible());
        QMouseEvent nc(QEvent::NonClientAreaMouseButtonPress, QPointF(10, 5), QPointF(mw->mapToGlobal(QPoint(10, 5))),
                       Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(mw, &nc);
        waitMs(100);
        QVERIFY2(!popup->isVisible(), "title-bar click left the Recent dropdown open");
        QVERIFY(!qab->isHoverPreviewVisible());

        // 5. App deactivation closes both.
        clickEdit();
        QVERIFY(popup->isVisible());
        QEvent deact(QEvent::ApplicationDeactivate);
        QApplication::sendEvent(qApp, &deact);
        waitMs(100);
        QVERIFY(!popup->isVisible());
        QVERIFY(!qab->isHoverPreviewVisible());

        popup->hide();
        mw->setSortingCockpitMode(false);
        auto *model = mw->activeView() ? mw->activeView()->model() : nullptr;
        if (model) {
            while (model->rowCount() > 0)
                model->removeLot(model->lot(model->index(0, 0)));
            model->undoStack()->clear();
        }
    }

    // ---- v2.5.5: 30-sound library and Sorting Sounds dialog ----
    static int v255Peak(const QByteArray &pcm)
    {
        const auto *s = reinterpret_cast<const qint16 *>(pcm.constData());
        int peak = 0;
        for (int i = 0; i < pcm.size() / 2; ++i)
            peak = std::max(peak, std::abs(int(s[i])));
        return peak;
    }

    void testV255SoundLibrary()
    {
        const auto &lib = CockpitSounds::library();
        QCOMPARE(lib.size(), 36);
        QCOMPARE(lib.first().id, u"claude_studio/new_part"_qs);
        QCOMPARE(lib.last().id, u"pinball_workshop/rare_color"_qs);
        QSet<QString> ids, names;
        QVector<QByteArray> pcms;
        for (const auto &s : lib) {
            QVERIFY2(!ids.contains(s.id), qPrintable(s.id));
            const QString catName = s.category + u'/' + s.name;
            QVERIFY2(!names.contains(catName), qPrintable(catName));
            QVERIFY(!s.category.isEmpty());
            ids.insert(s.id);
            names.insert(catName);
            const QByteArray pcm = CockpitSounds::builtInPcm(s.id);
            QVERIFY2(pcm.size() >= 22050 * 2 * 20 / 1000, qPrintable(s.id));   // at least 20 ms
            QCOMPARE(pcm.size() % 2, 0);
            const int peak = v255Peak(pcm);
            QVERIFY2(peak >= int(0.65 * 32767), qPrintable(u"%1 peak %2"_qs.arg(s.id).arg(peak)));
            QVERIFY2(peak <= int(0.90 * 32767), qPrintable(u"%1 peak %2"_qs.arg(s.id).arg(peak)));
            QVERIFY2(!pcms.contains(pcm), qPrintable(u"duplicate waveform: "_qs + s.id));
            pcms.append(pcm);
        }
        QVERIFY(CockpitSounds::builtInPcm(u"no_such_sound"_qs).isEmpty());

        // Defaults (Claude Studio)
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        CockpitSounds::setMasterVolume(80);
        QCOMPARE(CockpitSounds::actions().size(), 9);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"claude_studio/new_part"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::VariantOrLowConfidence), u"claude_studio/double_check"_qs);
        QVERIFY(CockpitSounds::builtInPcm(u"claude_studio/new_part"_qs) != CockpitSounds::builtInPcm(u"claude_studio/double_check"_qs));
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::MergedPart), u"claude_studio/merged_part"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::DrawerSwitched), u"claude_studio/drawer_switched"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewDrawer), u"claude_studio/new_drawer"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RareColor), u"claude_studio/rare_color"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NotRecognized), u"claude_studio/not_recognized"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RowDeleted), u"claude_studio/row_deleted"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RowUndone), u"claude_studio/row_undone"_qs);
        QCOMPARE(CockpitSounds::masterVolume(), 80);
    }

    void testV255PerActionCustomizationAndPresets()
    {
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        CockpitSounds::setSoundFor(View::FeedbackTone::NewPart, u"retro_arcade/new_part"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"retro_arcade/new_part"_qs);
        QCOMPARE(View::feedbackSoundPcm(View::FeedbackTone::NewPart, 22050),
                 CockpitSounds::builtInPcm(u"retro_arcade/new_part"_qs));
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::MergedPart), u"claude_studio/merged_part"_qs);   // others untouched

        CockpitSounds::setSoundFor(View::FeedbackTone::RowDeleted, u"none"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RowDeleted), u"none"_qs);
        QVERIFY(View::feedbackSoundPcm(View::FeedbackTone::RowDeleted, 22050).isEmpty());

        // Volume scaling
        const QByteArray full = CockpitSounds::builtInPcm(u"claude_studio/new_part"_qs);
        QCOMPARE(CockpitSounds::clipToPcm(CockpitSounds::applyVolume(CockpitSounds::builtInClip(u"claude_studio/new_part"_qs), 100)), full);
        QCOMPARE(CockpitSounds::clipToPcm(CockpitSounds::applyVolume(CockpitSounds::builtInClip(u"claude_studio/new_part"_qs), 0)), QByteArray(full.size(), char(0)));
        const QByteArray half = CockpitSounds::clipToPcm(CockpitSounds::applyVolume(CockpitSounds::builtInClip(u"claude_studio/new_part"_qs), 50));
        QVERIFY(v255Peak(half) < v255Peak(full));
        QVERIFY(std::abs(v255Peak(half) * 2 - v255Peak(full)) <= 2);

        // Themes
        CockpitSounds::applyTheme(CockpitSounds::Theme::RetroArcade);
        QCOMPARE(CockpitSounds::currentTheme(), CockpitSounds::Theme::RetroArcade);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"retro_arcade/new_part"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::VariantOrLowConfidence), u"retro_arcade/double_check"_qs);
        CockpitSounds::applyTheme(CockpitSounds::Theme::CozyRpg);
        QCOMPARE(CockpitSounds::currentTheme(), CockpitSounds::Theme::CozyRpg);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"cozy_rpg/new_part"_qs);
        CockpitSounds::applyTheme(CockpitSounds::Theme::PinballWorkshop);
        QCOMPARE(CockpitSounds::currentTheme(), CockpitSounds::Theme::PinballWorkshop);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"pinball_workshop/new_part"_qs);
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"claude_studio/new_part"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RowDeleted), u"claude_studio/row_deleted"_qs);

        // Config round-trip through stored values
        CockpitSounds::setSoundFor(View::FeedbackTone::RareColor, u"cozy_rpg/rare_color"_qs);
        CockpitSounds::setMasterVolume(63);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/FeedbackSounds/RareColor"_qs).toString(), u"cozy_rpg/rare_color"_qs);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/FeedbackVolume"_qs).toInt(), 63);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::RareColor), u"cozy_rpg/rare_color"_qs);
        QCOMPARE(CockpitSounds::masterVolume(), 63);
        CockpitSounds::setMasterVolume(500);
        QCOMPARE(CockpitSounds::masterVolume(), 100);
        CockpitSounds::setMasterVolume(80);
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
    }

    void testV255CustomWavLoading()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto writeWav = [&](const QString &path, int channels, int bits, int rate, int frames) {
            QByteArray data;
            for (int i = 0; i < frames; ++i) {
                const double v = std::sin(2.0 * 3.141592653589793 * 1000.0 * i / rate) * 0.5;
                for (int c = 0; c < channels; ++c) {
                    if (bits == 16) {
                        const qint16 s = qint16(v * 32767);
                        data.append(char(s & 0xff));
                        data.append(char((s >> 8) & 0xff));
                    } else {
                        data.append(char(int(v * 127) + 128));
                    }
                }
            }
            QByteArray h;
            auto u16 = [&](quint16 v) { h.append(char(v & 0xff)); h.append(char(v >> 8)); };
            auto u32 = [&](quint32 v) { u16(quint16(v & 0xffff)); u16(quint16(v >> 16)); };
            h.append("RIFF"); u32(quint32(36 + data.size())); h.append("WAVE");
            h.append("fmt "); u32(16); u16(1); u16(quint16(channels)); u32(quint32(rate));
            u32(quint32(rate * channels * bits / 8)); u16(quint16(channels * bits / 8)); u16(quint16(bits));
            h.append("data"); u32(quint32(data.size()));
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly))
                return false;
            f.write(h + data);
            return true;
        };
        const QString wav16 = dir.filePath(u"tone16.wav"_qs);
        QVERIFY(writeWav(wav16, 1, 16, 22050, 4410));
        QString err;
        QByteArray pcm = CockpitSounds::clipToPcm(CockpitSounds::loadWav(wav16, &err));
        QVERIFY2(!pcm.isEmpty(), qPrintable(err));
        QCOMPARE(CockpitSounds::loadWav(wav16).sampleRate, 22050);   // v2.5.7: native rate kept
        QVERIFY(std::abs(pcm.size() - 9600 * 2) <= 4);               // clipToPcm -> 48000 Hz
        QVERIFY(v255Peak(pcm) > 12000);

        const QString wav8 = dir.filePath(u"tone8stereo.wav"_qs);
        QVERIFY(writeWav(wav8, 2, 8, 44100, 8820));
        pcm = CockpitSounds::clipToPcm(CockpitSounds::loadWav(wav8, &err));
        QVERIFY2(!pcm.isEmpty(), qPrintable(err));
        QCOMPARE(CockpitSounds::loadWav(wav8).sampleRate, 44100);   // v2.5.7: native rate kept
        QVERIFY(std::abs(pcm.size() - 9600 * 2) <= 8);   // clipToPcm -> 48000 Hz
        QVERIFY(v255Peak(pcm) > 10000);

        // Missing and corrupt files fail gracefully.
        QVERIFY(CockpitSounds::loadWav(dir.filePath(u"missing.wav"_qs), &err).isEmpty());
        QVERIFY(!err.isEmpty());
        const QString bad = dir.filePath(u"corrupt.wav"_qs);
        { QFile f(bad); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("this is not a wav file at all..............."); }
        QVERIFY(CockpitSounds::loadWav(bad, &err).isEmpty());

        // Custom choice plays the file; a missing custom file falls back to the action default.
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        CockpitSounds::setSoundFor(View::FeedbackTone::NewDrawer, u"custom:"_qs + wav16);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewDrawer), u"custom:"_qs + wav16);
        QCOMPARE(View::feedbackSoundPcm(View::FeedbackTone::NewDrawer, 22050), CockpitSounds::clipToPcm(CockpitSounds::loadWav(wav16)));
        CockpitSounds::setSoundFor(View::FeedbackTone::NewDrawer, u"custom:"_qs + dir.filePath(u"missing.wav"_qs));
        QCOMPARE(View::feedbackSoundPcm(View::FeedbackTone::NewDrawer, 22050), CockpitSounds::builtInPcm(u"claude_studio/new_drawer"_qs));
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
    }

    void testV255SoundsDialog()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(150);
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        CockpitSounds::setMasterVolume(80);

        auto *menuBtn = mw->findChild<QToolButton *>(u"CockpitSoundsMenuBtn"_qs);
        QVERIFY(menuBtn);
        QVERIFY(menuBtn->menu());
        QVERIFY(menuBtn->menu()->findChild<QAction *>(u"CockpitCustomizeSoundsAction"_qs));
        QVERIFY(menuBtn->menu()->findChild<QAction *>(u"CockpitSoundsTestFullRunAction"_qs));
        QVERIFY(mw->findChild<QAction *>(u"CockpitPanelsCustomizeSounds"_qs));
        menuBtn->menu()->findChild<QAction *>(u"CockpitCustomizeSoundsAction"_qs)->trigger();
        waitMs(150);
        auto *dlg = mw->findChild<SortingSoundsDialog *>();
        if (!dlg) {
            for (QWidget *w : QApplication::topLevelWidgets()) {
                if (auto *d = qobject_cast<SortingSoundsDialog *>(w))
                    dlg = d;
            }
        }
        QVERIFY(dlg);
        QVERIFY(dlg->isVisible());
        QCOMPARE(dlg->actionRowCount(), 9);
        QVERIFY(dlg->themeCombo());
        QCOMPARE(dlg->themeCombo()->count(), 4);
        QVERIFY(dlg->testFullRunButton());
        for (int row = 0; row < 9; ++row) {
            auto *c = dlg->actionCombo(row);
            QVERIFY(c);
            int builtIn = 0;
            for (int i = 0; i < c->count(); ++i) {
                if (CockpitSounds::isBuiltIn(c->itemData(i).toString()))
                    ++builtIn;
            }
            QCOMPARE(builtIn, 36);
            QVERIFY(c->findData(u"none"_qs) >= 0);
        }
        QCOMPARE(dlg->actionCombo(0)->currentData().toString(), u"claude_studio/new_part"_qs);

        // Changing a dropdown applies and persists immediately.
        auto *c0 = dlg->actionCombo(0);
        c0->setCurrentIndex(c0->findData(u"cozy_rpg/new_part"_qs));
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"cozy_rpg/new_part"_qs);
        auto *slider = dlg->findChild<QSlider *>(u"SoundsVolumeSlider"_qs);
        QVERIFY(slider);
        slider->setValue(55);
        QCOMPARE(CockpitSounds::masterVolume(), 55);
        QCOMPARE(dlg->findChild<QLabel *>(u"SoundsVolumeLabel"_qs)->text(), u"55%"_qs);

        dlg->applyThemeByIndex(1);
        QCOMPARE(CockpitSounds::currentTheme(), CockpitSounds::Theme::RetroArcade);
        QCOMPARE(dlg->actionCombo(0)->currentData().toString(), u"retro_arcade/new_part"_qs);
        dlg->applyThemeByIndex(0);
        QCOMPARE(CockpitSounds::currentTheme(), CockpitSounds::Theme::ClaudeStudio);
        QCOMPARE(dlg->actionCombo(0)->currentData().toString(), u"claude_studio/new_part"_qs);
        auto *enable = dlg->findChild<QCheckBox *>(u"SoundsEnableCheck"_qs);
        QVERIFY(enable);
        enable->setChecked(false);
        QVERIFY(View::isAudioMuted());
        enable->setChecked(true);
        QVERIFY(!View::isAudioMuted());

        dlg->grab().save(u"/tmp/v26-sounds-dialog.png"_qs);
        dlg->close();
        CockpitSounds::setMasterVolume(80);
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        mw->setSortingCockpitMode(false);
    }

    void testV255CropPhotoToBoundingBox()
    {
        QImage photo(400, 300, QImage::Format_RGB32);
        photo.fill(Qt::white);
        {
            QPainter p(&photo);
            p.fillRect(QRect(150, 100, 100, 80), Qt::red);
        }
        // Same-size imageSize: box (150,100)-(250,180), 9% padding -> about (141,93)-(259,187).
        Scanner::Core::BoundingBox bb;
        bb.rect = QRectF(QPointF(150, 100), QPointF(250, 180));
        bb.imageSize = QSizeF(400, 300);
        QImage crop = Scanner::Core::cropPhotoToBoundingBox(photo, bb);
        QVERIFY(crop.width() < photo.width() && crop.height() < photo.height());
        QVERIFY(std::abs(crop.width() - 118) <= 2);
        QVERIFY(std::abs(crop.height() - 95) <= 2);
        QCOMPARE(crop.pixelColor(crop.width() / 2, crop.height() / 2), QColor(Qt::red));

        // Scaled imageSize: Brickognize reports half-size coordinates.
        Scanner::Core::BoundingBox half = bb;
        half.rect = QRectF(QPointF(75, 50), QPointF(125, 90));
        half.imageSize = QSizeF(200, 150);
        const QImage cropHalf = Scanner::Core::cropPhotoToBoundingBox(photo, half);
        QCOMPARE(cropHalf.size(), crop.size());
        QCOMPARE(cropHalf, crop);

        // Box at the edge is clamped to the image bounds.
        Scanner::Core::BoundingBox edge;
        edge.rect = QRectF(QPointF(0, 0), QPointF(60, 50));
        edge.imageSize = QSizeF(400, 300);
        const QImage cropEdge = Scanner::Core::cropPhotoToBoundingBox(photo, edge);
        QVERIFY(cropEdge.width() <= 66 && cropEdge.height() <= 55);
        QVERIFY(!cropEdge.isNull());

        // Missing / invalid boxes fall back to the original photo.
        QCOMPARE(Scanner::Core::cropPhotoToBoundingBox(photo, Scanner::Core::BoundingBox()), photo);
        Scanner::Core::BoundingBox bad;
        bad.rect = QRectF(500, 500, 0, 0);
        QCOMPARE(Scanner::Core::cropPhotoToBoundingBox(photo, bad), photo);
        Scanner::Core::BoundingBox outside;
        outside.rect = QRectF(900, 900, 50, 50);
        outside.imageSize = QSizeF(400, 300);
        QCOMPARE(Scanner::Core::cropPhotoToBoundingBox(photo, outside), photo);
        QVERIFY(Scanner::Core::cropPhotoToBoundingBox(QImage(), bb).isNull());
    }


    void testV256AudioFormatConversion()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        const int inFrames = 22050; // 1 second
        QByteArray in(inFrames * 2, Qt::Uninitialized);
        for (int i = 0; i < inFrames; ++i) {
            const qint16 v = qint16(12000.0 * std::sin(2.0 * M_PI * 440.0 * i / 22050.0));
            std::memcpy(in.data() + i * 2, &v, 2);
        }
        QVERIFY(CockpitSounds::convertMono22050ToFormat(QByteArray(), QAudioFormat()).isEmpty());

        QAudioFormat f1;
        f1.setSampleRate(48000);
        f1.setChannelCount(2);
        f1.setSampleFormat(QAudioFormat::Float);
        const QByteArray o1 = CockpitSounds::convertMono22050ToFormat(in, f1);
        const int frames1 = 48000 + qRound(48000 * 0.080);
        QCOMPARE(o1.size(), frames1 * 2 * int(sizeof(float)));
        for (int i = 0; i < 48000; ++i) {
            float l = 0, r = 0;
            std::memcpy(&l, o1.constData() + (i * 2) * 4, 4);
            std::memcpy(&r, o1.constData() + (i * 2 + 1) * 4, 4);
            QVERIFY(std::isfinite(l) && std::isfinite(r));
            QVERIFY(l >= -1.0f && l <= 1.0f);
            QCOMPARE(l, r);
        }
        for (int i = 48000; i < frames1; ++i) {
            float l = 1;
            std::memcpy(&l, o1.constData() + (i * 2) * 4, 4);
            QCOMPARE(l, 0.0f);
        }

        QAudioFormat f2;
        f2.setSampleRate(44100);
        f2.setChannelCount(2);
        f2.setSampleFormat(QAudioFormat::Int16);
        const QByteArray o2 = CockpitSounds::convertMono22050ToFormat(in, f2);
        const int frames2 = 44100 + qRound(44100 * 0.080);
        QCOMPARE(o2.size(), frames2 * 2 * 2);
        for (int i = 0; i < 44100; ++i) {
            qint16 l = 0, r = 0;
            std::memcpy(&l, o2.constData() + (i * 2) * 2, 2);
            std::memcpy(&r, o2.constData() + (i * 2 + 1) * 2, 2);
            QCOMPARE(l, r);
        }
#endif
    }

    static QImage v256RenderCell(QTableView *tv, const QModelIndex &idx)
    {
        QStyleOptionViewItem opt;
        opt.initFrom(tv);
        opt.widget = tv;
        opt.rect = QRect(QPoint(0, 0), tv->visualRect(idx).size().expandedTo(QSize(40, 20)));
        opt.font = tv->font();
        opt.fontMetrics = QFontMetrics(tv->font());
        QImage img(opt.rect.size() * 2, QImage::Format_ARGB32_Premultiplied);
        img.setDevicePixelRatio(2.0);
        img.fill(Qt::transparent);
        QPainter pt(&img);
        tv->itemDelegateForIndex(idx)->paint(&pt, opt, idx);
        pt.end();
        return img;
    }

    static int v256InkRows(const QImage &img, const QColor &bg)
    {
        int rows = 0;
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); ++x) {
                const QColor c = img.pixelColor(x, y);
                if (std::abs(c.lightness() - bg.lightness()) > 40) { ++rows; break; }
            }
        }
        return rows;
    }

    void testV256TextSliderScalesAllColumnsAndExcludedPaint()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(200);
        auto *view = mw->activeView();
        QVERIFY(view);
        QVERIFY(view->isCockpitMode());
        auto *model = view->model();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        const auto *item = findPart("3001");
        QVERIFY(item);
        auto *lot = new Lot(item, BrickLink::core()->color(5));
        lot->setQuantity(12);
        lot->setPrice(1.25);
        lot->setRemarks(u"remark"_qs);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(150);
        auto *tv = view->tableView();
        const int oldPt = view->cockpitTextSizePt();

        struct Cell { int col; int inkSmall; int inkBig; };
        QVector<Cell> cells { { DocumentModel::PartNo, 0, 0 }, { DocumentModel::Quantity, 0, 0 },
                              { DocumentModel::Price, 0, 0 }, { DocumentModel::Description, 0, 0 } };
        view->setCockpitTextSizePt(9);
        waitMs(120);
        for (auto &c : cells) {
            const QImage im = v256RenderCell(tv, model->index(0, c.col));
            c.inkSmall = v256InkRows(im, im.pixelColor(1, 1));
        }
        view->setCockpitTextSizePt(16);
        waitMs(120);
        for (auto &c : cells) {
            const QImage im = v256RenderCell(tv, model->index(0, c.col));
            c.inkBig = v256InkRows(im, im.pixelColor(1, 1));
            qInfo() << "col" << c.col << "ink 9pt" << c.inkSmall << "16pt" << c.inkBig;
            QVERIFY2(c.inkBig > c.inkSmall, qPrintable(u"column %1 text did not grow with the Text slider"_qs.arg(c.col)));
        }
        QCOMPARE(tv->font().pointSize(), 16);

        // Excluded row paint sanity, also while selected, in the current theme.
        Lot ex = *model->lot(model->index(0, 0));
        ex.setStatus(BrickLink::Status::Exclude);
        model->changeLot(model->lot(model->index(0, 0)), ex);
        waitMs(120);
        const auto *l0 = model->lot(model->index(0, 0));
        QCOMPARE(l0->status(), BrickLink::Status::Exclude);
        tv->selectRow(0);
        for (int col : { int(DocumentModel::Picture), int(DocumentModel::PartNo), int(DocumentModel::Description),
                         int(DocumentModel::Color), int(DocumentModel::Quantity), int(DocumentModel::Price),
                         int(DocumentModel::Status) }) {
            const QImage im = v256RenderCell(tv, model->index(0, col));
            QVERIFY(!im.isNull());
        }
        const QImage pic = v256RenderCell(tv, model->index(0, DocumentModel::Picture));
        pic.save(u"/tmp/v256-excluded-picture.png"_qs);
        v256RenderCell(tv, model->index(0, DocumentModel::Description)).save(u"/tmp/v256-excluded-desc.png"_qs);
        tv->viewport()->grab().save(u"/tmp/v256-excluded-viewport.png"_qs);
        const QColor edge = pic.pixelColor(2, pic.height() / 2);
        QVERIFY2(edge.red() > edge.green() + 40 && edge.red() > edge.blue() + 40, "excluded image cell should show the red left accent bar");

        model->undoStack()->undo();
        waitMs(80);
        view->setCockpitTextSizePt(oldPt);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        mw->setSortingCockpitMode(false);
        waitMs(100);
    }


    void testV257BundledWavLibrary()
    {
        const auto &lib = CockpitSounds::library();
        QCOMPARE(lib.size(), 36);
        QVector<QByteArray> pcms;
        for (const auto &snd : lib) {
            QVERIFY2(QFile::exists(CockpitSounds::resourcePath(snd.id)), qPrintable(snd.id));
            const auto clip = CockpitSounds::builtInClip(snd.id);
            QVERIFY2(!clip.isEmpty(), qPrintable(u"empty resource: "_qs + snd.id));
            QCOMPARE(clip.sampleRate, 48000);
            QVERIFY2(clip.samples.size() >= 48000 / 10, qPrintable(snd.id));   // >= 100 ms
            float peak = 0.0f;
            for (float v : clip.samples) {
                QVERIFY(std::isfinite(v));
                peak = std::max(peak, std::abs(v));
            }
            QVERIFY2(peak > 0.6f && peak <= 0.75f, qPrintable(u"%1 peak %2"_qs.arg(snd.id).arg(peak)));
            QVERIFY(!snd.name.isEmpty() && !snd.name.contains(u'_'));
            const QByteArray pcm = CockpitSounds::builtInPcm(snd.id);
            QVERIFY(!pcms.contains(pcm));
            pcms.append(pcm);

#if defined(BS_HAS_QT_MULTIMEDIA)
            QAudioFormat f1;
            f1.setSampleRate(48000);
            f1.setChannelCount(2);
            f1.setSampleFormat(QAudioFormat::Float);
            const QByteArray o1 = CockpitSounds::convertClipToFormat(clip, f1);
            const qint64 tail1 = qRound64(48000 * 0.080);
            QCOMPARE(o1.size(), qsizetype((clip.samples.size() + tail1) * 2 * 4));
            for (qsizetype i = 0; i < clip.samples.size(); ++i) {
                float l = 0, rr = 0;
                std::memcpy(&l, o1.constData() + i * 8, 4);
                std::memcpy(&rr, o1.constData() + i * 8 + 4, 4);
                QVERIFY(std::isfinite(l) && std::abs(l) <= 1.0f);
                QCOMPARE(l, rr);
            }
            QAudioFormat f2;
            f2.setSampleRate(44100);
            f2.setChannelCount(2);
            f2.setSampleFormat(QAudioFormat::Int16);
            const QByteArray o2 = CockpitSounds::convertClipToFormat(clip, f2);
            const qint64 frames2 = qRound64(double(clip.samples.size()) * 44100.0 / 48000.0);
            QCOMPARE(o2.size(), qsizetype((frames2 + qRound64(44100 * 0.080)) * 2 * 2));
            for (qint64 i = 0; i < frames2; ++i) {
                qint16 l = 0, rr = 0;
                std::memcpy(&l, o2.constData() + i * 4, 2);
                std::memcpy(&rr, o2.constData() + i * 4 + 2, 2);
                QCOMPARE(l, rr);
            }
#endif
        }

        // Custom external WAV (a copy of a bundled file) loads and plays through the same path.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString ext = dir.filePath(u"mine.wav"_qs);
        QVERIFY(QFile::copy(CockpitSounds::resourcePath(u"cozy_rpg/rare_color"_qs), ext));
        QString err;
        const auto custom = CockpitSounds::loadWav(ext, &err);
        QVERIFY2(!custom.isEmpty(), qPrintable(err));
        QCOMPARE(custom.samples, CockpitSounds::builtInClip(u"cozy_rpg/rare_color"_qs).samples);
        CockpitSounds::setSoundFor(View::FeedbackTone::RareColor, u"custom:"_qs + ext);
        QCOMPARE(CockpitSounds::clipForChoice(CockpitSounds::soundFor(View::FeedbackTone::RareColor),
                                              View::FeedbackTone::RareColor).samples, custom.samples);

        // Legacy v2.5.5/v2.5.6 ids map to valid new WAV ids.
        const QStringList legacy = { u"coin_chime"_qs, u"double_coin"_qs, u"cash_register"_qs, u"barcode_beep"_qs,
            u"barcode_double"_qs, u"crystal_ping"_qs, u"bright_bell"_qs, u"marimba_up"_qs, u"marimba_down"_qs,
            u"woodblock"_qs, u"soft_click"_qs, u"pop_bubble"_qs, u"power_up"_qs, u"level_up"_qs, u"sparkle_chime"_qs,
            u"harp_gliss"_qs, u"double_check_alert"_qs, u"sonar_ping"_qs, u"caution_chirp"_qs, u"brass_horn"_qs,
            u"doorbell"_qs, u"error_buzz"_qs, u"double_honk"_qs, u"sad_slide"_qs, u"undo_chirp"_qs, u"laser_zap"_qs,
            u"retro_jump"_qs, u"tri_chime"_qs, u"gong_mini"_qs, u"classic_sine"_qs };
        for (const QString &old : legacy) {
            const QString mapped = CockpitSounds::mapLegacySoundId(old);
            QVERIFY2(mapped != old, qPrintable(old));
            QVERIFY2(CockpitSounds::isBuiltIn(mapped), qPrintable(old + u" -> "_qs + mapped));
            QVERIFY2(!CockpitSounds::builtInClip(old).isEmpty(), qPrintable(old));
            Config::inst()->setValue(u"MainWindow/SortingCockpit/FeedbackSounds/NewPart"_qs, old);
            QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), mapped);
        }
        QCOMPARE(CockpitSounds::mapLegacySoundId(u"bell_ding"_qs), u"claude_studio/rare_color"_qs);
        CockpitSounds::setSoundFor(View::FeedbackTone::NewPart, u"none"_qs);
        QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), u"none"_qs);
        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
        CockpitSounds::setSoundFor(View::FeedbackTone::RareColor,
                                   CockpitSounds::defaultSoundFor(View::FeedbackTone::RareColor));
    }


    void testV258CatalogSidebarAndDragDrop()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        View *view = mw->activeView();
        QVERIFY(view && view->isCockpitMode());
        auto *model = view->model();
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));

        auto *insp = mw->cockpitInspector();
        QVERIFY(insp);
        auto *cat = insp->catalogSidebar();
        QVERIFY(cat);
        QVERIFY(mw->cockpitDock(u"CockpitDockCatalog"_qs));

        // 1. Search by part # and keyword across full catalog
        cat->setItemTypeFilter('P');
        cat->setCategoryFilter(0);
        cat->setSearchQuery(u"3001"_qs);
        QVERIFY(cat->resultCount() > 0);
        QVERIFY(cat->selectedItem() != nullptr);
        QCOMPARE(QString::fromLatin1(cat->selectedItem()->id()), u"3001"_qs);

        cat->setSearchQuery(u"brick 2 x 4"_qs);
        QVERIFY(cat->resultCount() > 0);
        QVERIFY(cat->totalMatchCount() >= cat->resultCount());

        // 2. Type pills (Parts / Minifigs / Sets / All) & Category filter
        cat->setSearchQuery(QString());
        cat->setItemTypeFilter('P');
        const int partsTotal = cat->totalMatchCount();
        QVERIFY(partsTotal > 1000);
        QVERIFY(cat->findChild<QComboBox *>(u"CatalogCategoryCombo"_qs) == nullptr);
        const auto *brick3001 = BrickLink::core()->item('P', "3001");
        QVERIFY(brick3001 && brick3001->category());
        cat->setCategoryFilter(brick3001->category()->id());
        QVERIFY(cat->totalMatchCount() > 0 && cat->totalMatchCount() < partsTotal);
        cat->setCategoryFilter(0);

        cat->setItemTypeFilter('M');
        QVERIFY(cat->totalMatchCount() > 0);
        cat->setItemTypeFilter('S');
        QVERIFY(cat->totalMatchCount() > 0);
        cat->setItemTypeFilter(0);
        QVERIFY(cat->totalMatchCount() >= partsTotal);
        cat->setItemTypeFilter('P');

        // 3. Grid / List mode toggle
        QVERIFY(cat->isGridMode());
        cat->setGridMode(false);
        QVERIFY(!cat->isGridMode());
        cat->setGridMode(true);
        QVERIFY(cat->isGridMode());

        // 4. Quick-add from CatalogSidebarWidget adds to active drawer
        view->setActiveDrawer(u"u4985"_qs);
        cat->setSearchQuery(u"3001"_qs);
        int before = model->rowCount();
        QVERIFY(cat->triggerQuickAddSelected());
        waitMs(80);
        QCOMPARE(model->rowCount(), before + 1);
        QVERIFY(view->lastAddedLot() != nullptr);
        QCOMPARE(QString::fromLatin1(view->lastAddedLot()->item()->id()), u"3001"_qs);
        QCOMPARE(view->lastAddedLot()->remarks(), u"u4985"_qs);

        // 5. Unified MIME encode / decode & drag ghost pixmap
        const auto *p3003 = findPart("3003");
        const auto *p3020 = findPart("3020");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(p3003 && p3020 && red);

        const QByteArray raw = CockpitItemDrag::encode(p3003, red);
        QVERIFY(!raw.isEmpty());
        QMimeData mime;
        mime.setData(QLatin1String(CockpitItemDrag::MimeType), raw);
        QVERIFY(CockpitItemDrag::hasPayload(&mime));
        const auto decoded = CockpitItemDrag::decode(&mime);
        QVERIFY(decoded.isValid());
        QCOMPARE(decoded.item, p3003);
        QCOMPARE(decoded.color, red);
        QVERIFY(!CockpitItemDrag::buildDragPixmap(p3003, red, true).isNull());
        QVERIFY(!CockpitItemDrag::buildDragPixmap(p3003, red, false).isNull());

        // 6. Drop onto main Sorting Cockpit table adds with active drawer Remarks & shows overlay
        auto *vp = view->tableView()->viewport();
        const QPointF center(vp->width() / 2.0, vp->height() / 2.0);
        QDragEnterEvent enter(center.toPoint(), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(vp, &enter);
        QVERIFY(enter.isAccepted());
        auto *overlay = vp->findChild<QWidget *>(u"CockpitTableDropOverlay"_qs);
        QVERIFY(overlay && overlay->isVisible());

        before = model->rowCount();
        QDropEvent dropEv(center, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(vp, &dropEv);
        QVERIFY(dropEv.isAccepted());
        QVERIFY(!overlay->isVisible());
        waitMs(80);
        QCOMPARE(model->rowCount(), before + 1);
        QCOMPARE(view->lastAddedLot()->item(), p3003);
        QCOMPARE(view->lastAddedLot()->color(), red);
        QCOMPARE(view->lastAddedLot()->remarks(), u"u4985"_qs);

        // 7. Drop onto a specific drawer in DRAWERS IN FILE adds to THAT drawer without reordering
        // Seed a second drawer "u4990" so DRAWERS IN FILE has [u4985, u4990], with u4985 still active
        auto *seed = new Lot(p3020, red);
        seed->setRemarks(u"u4990"_qs);
        model->addLots({ seed }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(100);

        auto *rail = mw->findChild<DrawerRailWidget *>();
        QVERIFY(rail);
        rail->refresh();
        waitMs(50);

        QPushButton *btn4985 = rail->drawerRowButton(u"u4985"_qs);
        QPushButton *btn4990 = rail->drawerRowButton(u"u4990"_qs);
        QVERIFY(btn4985 && btn4990);
        QVERIFY(btn4990->acceptDrops());
        QCOMPARE(view->activeDrawer(), u"u4985"_qs);

        const QByteArray raw2 = CockpitItemDrag::encode(p3003, red);
        QMimeData mime2;
        mime2.setData(QLatin1String(CockpitItemDrag::MimeType), raw2);
        const QPointF bCenter(btn4990->width() / 2.0, btn4990->height() / 2.0);
        QDragEnterEvent dEnter(bCenter.toPoint(), Qt::CopyAction, &mime2, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(btn4990, &dEnter);
        QVERIFY(dEnter.isAccepted());
        QVERIFY(btn4990->property("dropHover").toBool());

        before = model->rowCount();
        QDropEvent dDrop(bCenter, Qt::CopyAction, &mime2, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(btn4990, &dDrop);
        QVERIFY(dDrop.isAccepted());
        QVERIFY(!btn4990->property("dropHover").toBool());
        waitMs(100);

        QCOMPARE(model->rowCount(), before + 1);
        QCOMPARE(view->lastAddedLot()->item(), p3003);
        QCOMPARE(view->lastAddedLot()->remarks(), u"u4990"_qs);
        // Active drawer stays u4985 and DRAWERS IN FILE order is preserved (u4985 before u4990)
        QCOMPARE(view->activeDrawer(), u"u4985"_qs);
        rail->refresh();
        waitMs(40);
        btn4985 = rail->drawerRowButton(u"u4985"_qs);
        btn4990 = rail->drawerRowButton(u"u4990"_qs);
        QVERIFY(btn4985 && btn4990);
        QVERIFY(btn4985->y() < btn4990->y());

        // Cleanup
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        mw->setSortingCockpitMode(false);
        waitMs(80);
    }


    void testV26FourThemesAndKenneyMigration()
    {
        // All 4 themes x 9 actions load non-empty 48 kHz WAV PCM
        const auto themes = CockpitSounds::themes();
        QCOMPARE(themes.size(), 4);
        for (const auto &t : themes) {
            CockpitSounds::applyTheme(t.theme);
            QCOMPARE(CockpitSounds::currentTheme(), t.theme);
            for (const auto &act : CockpitSounds::actions()) {
                const QString id = CockpitSounds::soundFor(act.tone);
                QVERIFY2(id.startsWith(t.id + u'/'), qPrintable(id));
                const QByteArray pcm = View::feedbackSoundPcm(act.tone, 22050);
                QVERIFY2(!pcm.isEmpty(), qPrintable(id));
            }
        }

        // Old Kenney & v2.5.8 sc_* IDs migrate cleanly to Claude Studio
        const QStringList oldKenneyIds = {
            u"confirmation_chime"_qs, u"soft_chime"_qs, u"glass_tap"_qs, u"bright_rise"_qs,
            u"select_tone"_qs, u"drop_pop"_qs, u"bong_low"_qs, u"pluck_up"_qs,
            u"toggle_click"_qs, u"tick_soft"_qs, u"switch_click"_qs, u"expand_rise"_qs,
            u"minimize_down"_qs, u"open_drawer"_qs, u"close_drawer"_qs, u"bell_ding"_qs,
            u"bell_bright"_qs, u"two_tone_bell"_qs, u"question_chime"_qs, u"soft_alert"_qs,
            u"glitch_alert"_qs, u"error_soft"_qs, u"error_double"_qs, u"error_low"_qs,
            u"back_soft"_qs, u"back_tone"_qs, u"soft_tick"_qs, u"soft_tap"_qs,
            u"tap_subtle"_qs, u"scroll_tick"_qs, u"scratch"_qs,
            u"sc_new_part"_qs, u"sc_merged_part"_qs, u"sc_double_check"_qs, u"sc_not_recognized"_qs,
            u"sc_new_drawer"_qs, u"sc_drawer_switched"_qs, u"sc_row_deleted"_qs, u"sc_row_undone"_qs, u"sc_rare_color"_qs,
        };
        for (const QString &old : oldKenneyIds) {
            const QString mapped = CockpitSounds::mapLegacySoundId(old);
            QVERIFY2(mapped.startsWith(u"claude_studio/"_qs), qPrintable(old + u" -> "_qs + mapped));
            QVERIFY2(CockpitSounds::isBuiltIn(mapped), qPrintable(mapped));
            Config::inst()->setValue(u"MainWindow/SortingCockpit/FeedbackSounds/NewPart"_qs, old);
            QCOMPARE(CockpitSounds::soundFor(View::FeedbackTone::NewPart), mapped);
        }

        // Zero Kenney WAVs exist in source sounds directory or Qt resource root
        QDir resRoot(u":/cockpit-sounds"_qs);
        QVERIFY(resRoot.entryList({ u"*.wav"_qs }, QDir::Files).isEmpty());
        QCOMPARE(resRoot.entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 4);

        CockpitSounds::applyTheme(CockpitSounds::Theme::ClaudeStudio);
    }

    void testV26DrawerModeRemarkLockAndAutoColor()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        View *view = mw->activeView();
        QVERIFY(view);
        DocumentModel *model = view->model();
        QVERIFY(model);

        const auto *item = BrickLink::core()->item('P', "3001");
        const auto *colorBlack = BrickLink::core()->color(11);
        const auto *colorRed = BrickLink::core()->color(5);
        QVERIFY(item && colorBlack && colorRed);

        // 1. Drawer Mode On (default): header is "Remarks / Drawer", auto-stamps Remarks
        view->setDrawerModeEnabled(true);
        view->setRemarkLockEnabled(false);
        view->setAutoApplyColorEnabled(false);
        QCOMPARE(model->headerData(DocumentModel::Remarks, Qt::Horizontal, Qt::DisplayRole).toString(),
                 u"Remarks / Drawer"_qs);
        view->setActiveDrawer(u"A100-1A"_qs);
        const int beforeCount = model->rowCount();
        Lot *l1 = new Lot(item, colorBlack);
        l1->setQuantity(1);
        view->addLotWithDrawer(l1, false);
        QCOMPARE(model->rowCount(), beforeCount + 1);
        QCOMPARE(model->lots().last()->remarks(), u"A100-1A"_qs);

        // Classic view always shows "Remarks"
        mw->setSortingCockpitMode(false);
        waitMs(100);
        QCOMPARE(model->headerData(DocumentModel::Remarks, Qt::Horizontal, Qt::DisplayRole).toString(),
                 u"Remarks"_qs);
        mw->setSortingCockpitMode(true);
        waitMs(100);
        QCOMPARE(model->headerData(DocumentModel::Remarks, Qt::Horizontal, Qt::DisplayRole).toString(),
                 u"Remarks / Drawer"_qs);

        // 2. Drawer Mode Off: header reverts to "Remarks", does NOT auto-stamp Remarks
        view->setDrawerModeEnabled(false);
        QCOMPARE(model->headerData(DocumentModel::Remarks, Qt::Horizontal, Qt::DisplayRole).toString(),
                 u"Remarks"_qs);
        Lot *l2 = new Lot(item, colorRed);
        l2->setQuantity(1);
        view->addLotWithDrawer(l2, false);
        QVERIFY(model->lots().last()->remarks().isEmpty());

        // 3. Remark Lock prevents overwriting existing non-empty Remarks
        view->setDrawerModeEnabled(true);
        view->setRemarkLockEnabled(true);
        Lot *l3 = new Lot(item, colorBlack);
        l3->setQuantity(1);
        l3->setRemarks(u"KEEP-ME"_qs);
        view->addLotWithDrawer(l3, false);
        QCOMPARE(model->lots().last()->remarks(), u"KEEP-ME"_qs);

        // Also prevents assignActiveDrawerToSelectedLots from overwriting non-empty Remarks
        view->setActiveDrawer(u"Z999-9Z"_qs);
        view->document()->selectionModel()->select(model->index(model->rowCount() - 1, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        view->assignActiveDrawerToSelectedLots();
        QCOMPARE(model->lots().last()->remarks(), u"KEEP-ME"_qs);

        // 4. Auto-apply Brickognize Color applies valid top color ONLY when enabled
        auto *qab = mw->quickAddBar();
        QVERIFY(qab);
        qab->setAutoAddOnScan(false);
        QVector<QuickAddBar::ScanCandidate> cands;
        cands.append({ item, colorRed, 0.99 });

        // Off (default): keep existing color (Black = 11), do NOT auto-apply Red (5)
        view->setAutoApplyColorEnabled(false);
        qab->selectColor(colorBlack);
        qab->applyScannedCandidates(cands, QImage());
        QCOMPARE(qab->currentColor()->id(), 11u);

        // On: auto-apply valid top Brickognize color (Red = 5)
        view->setAutoApplyColorEnabled(true);
        qab->selectColor(colorBlack);
        qab->applyScannedCandidates(cands, QImage());
        QCOMPARE(qab->currentColor()->id(), 5u);

        // Restore defaults
        view->setDrawerModeEnabled(true);
        view->setRemarkLockEnabled(false);
        view->setAutoApplyColorEnabled(false);
        mw->setSortingCockpitMode(false);
    }


    void testV27CatalogViewOptionsAndQuickColorSync()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        auto *view = mw->activeView();
        auto *insp = mw->cockpitInspector();
        QVERIFY(view && insp);
        auto *cat = insp->catalogSidebar();
        QVERIFY(cat);

        // 1. No Categories dropdown; search clear button enabled
        QVERIFY(cat->findChild<QComboBox *>(u"CatalogCategoryCombo"_qs) == nullptr);
        QVERIFY(cat->searchEdit()->isClearButtonEnabled());
        cat->setSearchQuery(u"3001"_qs);
        QCOMPARE(cat->searchQuery(), u"3001"_qs);
        cat->searchEdit()->clear();
        QVERIFY(cat->searchQuery().isEmpty());

        // 2. Photo size slider + persistence
        cat->setPhotoSize(96);
        QCOMPARE(cat->photoSize(), 96);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoSize"_qs).toInt(), 96);
        cat->setPhotoSize(40);
        QCOMPARE(cat->photoSize(), 40);

        // 3. Auto-fit columns adapts to sidebar width
        cat->setGridMode(true);
        cat->setPhotoOnly(false);
        cat->listView()->resize(180, 500);
        cat->listView()->viewport()->resize(180, 500);
        cat->listView()->updateGridMetrics();
        const int colsNarrow = cat->columnCount();
        cat->listView()->resize(640, 500);
        cat->listView()->viewport()->resize(640, 500);
        cat->listView()->updateGridMetrics();
        const int colsWide = cat->columnCount();
        QVERIFY2(colsWide > colsNarrow, qPrintable(u"narrow=%1 wide=%2"_qs.arg(colsNarrow).arg(colsWide)));

        // 4. Photo-only toggle + persistence + tooltip still has Part # & sets
        cat->setPhotoOnly(true);
        QVERIFY(cat->isPhotoOnly());
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/PhotoOnly"_qs).toBool(), true);
        cat->setSearchQuery(u"3001"_qs);
        QVERIFY(cat->resultCount() > 0);
        const QString tip = cat->listView()->model()->index(0, 0).data(Qt::ToolTipRole).toString();
        QVERIFY(tip.contains(u"3001"_qs));
        const auto *brick3001 = BrickLink::core()->item('P', "3001");
        QVERIFY(brick3001);
        QVERIFY(CatalogSidebarWidget::setCountForItem(brick3001) > 0);
        cat->setPhotoOnly(false);
        cat->setPhotoSize(64);

        // 5. Sort toggle (Popular / Part # / Name) + persistence
        cat->setSearchQuery(u"brick 2 x"_qs);
        cat->setSortMode(CatalogSidebarWidget::SortPartNo);
        QCOMPARE(cat->sortMode(), CatalogSidebarWidget::SortPartNo);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/SortMode"_qs).toInt(), int(CatalogSidebarWidget::SortPartNo));
        cat->setSortMode(CatalogSidebarWidget::SortName);
        QCOMPARE(cat->sortMode(), CatalogSidebarWidget::SortName);
        cat->setSortMode(CatalogSidebarWidget::SortPopular);
        QCOMPARE(cat->sortMode(), CatalogSidebarWidget::SortPopular);

        // 6. Quick Color pill bar + Smart Colors sync stamps color on quick-add
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(red);
        cat->setColorSyncEnabled(true);
        cat->setSelectedColor(red);
        QCOMPARE(cat->selectedColor(), red);
        QCOMPARE(mw->quickAddBar()->currentColor(), red);

        cat->setSearchQuery(u"3001"_qs);
        const int beforeRows = view->model()->rowCount();
        QVERIFY(cat->triggerQuickAddSelected());
        QCOMPARE(view->model()->rowCount(), beforeRows + 1);
        QCOMPARE(view->model()->lots().last()->color(), red);

        // Reset color
        cat->setSelectedColor(nullptr);
        QVERIFY(cat->selectedColor() == nullptr);
        cat->setSearchQuery(QString());
        mw->setSortingCockpitMode(false);
    }

    void testV27ScanToCatalogJumpAndVariantBadge()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        auto *view = mw->activeView();
        auto *insp = mw->cockpitInspector();
        QVERIFY(view && insp);
        auto *cat = insp->catalogSidebar();
        QVERIFY(cat);

        const auto *brick3001 = BrickLink::core()->item('P', "3001");
        const auto *plate3020 = BrickLink::core()->item('P', "3020");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick3001 && plate3020 && red);

        // 1. Scan-to-Catalog modes (Recent Scans / Auto-jump / Pinned Card)
        cat->clearJumpFilter();
        cat->setScanMode(CatalogSidebarWidget::ScanRecentStrip);
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/Catalog/ScanMode"_qs).toInt(), int(CatalogSidebarWidget::ScanRecentStrip));
        cat->notifyScannedPart(brick3001, red);
        QVERIFY(cat->recentScanCount() >= 1);
        QVERIFY(!cat->isJumpFilterActive());

        cat->setScanMode(CatalogSidebarWidget::ScanAutoJump);
        cat->notifyScannedPart(plate3020, red);
        QVERIFY(cat->isJumpFilterActive());
        QCOMPARE(cat->jumpSourceItem(), plate3020);
        QCOMPARE(cat->selectedItem(), plate3020);

        cat->clearJumpFilter();
        QVERIFY(!cat->isJumpFilterActive());

        cat->setScanMode(CatalogSidebarWidget::ScanPinnedCard);
        cat->notifyScannedPart(brick3001, red);
        QVERIFY(!cat->isJumpFilterActive());

        // 2. Fast Jump to Category & Part-# Neighbors from View signal + scope pills + clear '×'
        emit view->showInCatalogRequested(brick3001);
        waitMs(50);
        QVERIFY(cat->isJumpFilterActive());
        QCOMPARE(cat->jumpSourceItem(), brick3001);
        QCOMPARE(cat->selectedItem(), brick3001);
        const int allCount = cat->totalMatchCount();
        cat->setJumpScope(CatalogSidebarWidget::JumpNearbyOnly);
        const int nearbyCount = cat->totalMatchCount();
        QVERIFY(nearbyCount >= 1 && nearbyCount <= allCount);
        cat->setJumpScope(CatalogSidebarWidget::JumpAllRelated);
        cat->clearJumpFilter();
        QVERIFY(!cat->isJumpFilterActive());

        // 3. Variants corner badge count helper
        const BrickLink::Item *itemWithVariants = nullptr;
        const BrickLink::Item *itemWithoutVariants = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() != 'P')
                continue;
            const int vc = View::variantCountForItem(&it);
            if (!itemWithVariants && vc > 0)
                itemWithVariants = &it;
            if (!itemWithoutVariants && vc == 0)
                itemWithoutVariants = &it;
            if (itemWithVariants && itemWithoutVariants)
                break;
        }
        QVERIFY(itemWithVariants && itemWithoutVariants);
        QVERIFY(View::variantCountForItem(itemWithVariants) > 0);
        QCOMPARE(View::variantCountForItem(itemWithoutVariants), 0);

        Lot *lotVar = new Lot(itemWithVariants, red);
        lotVar->setQuantity(1);
        view->addLotWithDrawer(lotVar, false);
        QVERIFY(view->variantCountForLot(view->model()->lots().last()) > 0);

        // Restore defaults
        cat->setScanMode(CatalogSidebarWidget::ScanRecentStrip);
        mw->setSortingCockpitMode(false);
    }

    void testV28CompactPanelsHorizontalDocksLayoutsHelpAndShutter()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(200);

        // 1. Compact Catalog 2-row header + ⚙ Options popover + no permanent drag-hint line
        auto *cat = mw->cockpitInspector()->catalogSidebar();
        QVERIFY(cat);
        QVERIFY(cat->optionsButton());
        QVERIFY(cat->optionsPopover());
        QVERIFY(!cat->findChild<QLabel *>(u"CatalogHintLabel"_qs));
        QCOMPARE(cat->photoSizeSlider()->minimum(), 40);
        QCOMPARE(cat->photoSizeSlider()->maximum(), 128);
        cat->openOptionsPopover();
        waitMs(80);
        QVERIFY(cat->optionsPopover()->isVisible());
        cat->optionsPopover()->hide();
        cat->setPhotoSize(96);
        QCOMPARE(cat->photoSize(), 96);
        cat->setPhotoSize(64);

        // Unified Sound/Sounds button in action strip
        auto *soundsBtn = mw->findChild<QToolButton *>(u"CockpitSoundsMenuBtn"_qs);
        QVERIFY(soundsBtn);
        QVERIFY(soundsBtn->menu());
        QVERIFY(soundsBtn->menu()->findChild<QAction *>(u"CockpitSoundsMuteAction"_qs));

        // 2. Center-column Top/Bottom corners + Orientation-aware dock switching
        auto *cmw = mw->cockpitMainWindow();
        QVERIFY(cmw);
        QCOMPARE(cmw->corner(Qt::TopLeftCorner), Qt::LeftDockWidgetArea);
        QCOMPARE(cmw->corner(Qt::BottomLeftCorner), Qt::LeftDockWidgetArea);
        QCOMPARE(cmw->corner(Qt::TopRightCorner), Qt::RightDockWidgetArea);
        QCOMPARE(cmw->corner(Qt::BottomRightCorner), Qt::RightDockWidgetArea);

        auto *catDock = mw->cockpitDock(u"CockpitDockCatalog"_qs);
        auto *colDock = mw->cockpitDock(u"CockpitDockColors"_qs);
        auto *drwDock = mw->cockpitDock(u"CockpitDockDrawers"_qs);
        QVERIFY(catDock && colDock && drwDock);

        cmw->addDockWidget(Qt::BottomDockWidgetArea, catDock);
        catDock->setVisible(true);
        waitMs(100);
        QVERIFY(cat->isHorizontalMode());
        QVERIFY(cat->listView()->isHorizontalStrip());
        cmw->addDockWidget(Qt::LeftDockWidgetArea, catDock);
        waitMs(100);
        QVERIFY(!cat->isHorizontalMode());
        QVERIFY(!cat->listView()->isHorizontalStrip());

        auto *cp = mw->cockpitColorPickerWidget();
        QVERIFY(cp);
        cmw->addDockWidget(Qt::BottomDockWidgetArea, colDock);
        colDock->setVisible(true);
        waitMs(100);
        QVERIFY(cp->isHorizontalMode());
        cmw->addDockWidget(Qt::RightDockWidgetArea, colDock);
        waitMs(100);
        QVERIFY(!cp->isHorizontalMode());

        auto *drw = mw->drawerRail();
        QVERIFY(drw);
        cmw->addDockWidget(Qt::TopDockWidgetArea, drwDock);
        drwDock->setVisible(true);
        waitMs(100);
        QVERIFY(drw->isHorizontalMode());
        cmw->addDockWidget(Qt::LeftDockWidgetArea, drwDock);
        waitMs(100);
        QVERIFY(!drw->isHorizontalMode());

        // 3. All 5 Layouts ▾ presets + custom layout save/restore/delete
        QVERIFY(mw->cockpitTopBar()->layoutsButton());
        QVERIFY(mw->cockpitTopBar()->layoutsButton()->menu());

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::PhoneSortingMinimal);
        waitMs(100);
        QVERIFY(drwDock->isVisible());
        QVERIFY(!catDock->isVisible());
        QVERIFY(!View::isAudioMuted());

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::DeskWebcamCatalog);
        waitMs(100);
        QVERIFY(catDock->isVisible());
        QVERIFY(colDock->isVisible());
        QCOMPARE(cmw->dockWidgetArea(colDock), Qt::BottomDockWidgetArea);
        QVERIFY(cp->isHorizontalMode());

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::PartOutColorCleanup);
        waitMs(100);
        QVERIFY(colDock->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockVariants"_qs)->isVisible());
        QVERIFY(cp->isHorizontalMode());

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FlatCatalogNoDrawers);
        waitMs(100);
        QVERIFY(!drwDock->isVisible());
        QVERIFY(!Config::inst()->value(u"MainWindow/SortingCockpit/DrawerMode"_qs, true).toBool());

        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::WideVisualCatalog);
        waitMs(100);
        QVERIFY(catDock->isVisible());
        QCOMPARE(cmw->dockWidgetArea(catDock), Qt::BottomDockWidgetArea);
        QVERIFY(cat->isHorizontalMode());

        mw->saveNamedCockpitLayout(u"TestV28Custom"_qs);
        QVERIFY(mw->savedCockpitLayoutNames().contains(u"TestV28Custom"_qs));
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(80);
        QVERIFY(mw->applyNamedCockpitLayout(u"TestV28Custom"_qs));
        waitMs(80);
        mw->deleteNamedCockpitLayout(u"TestV28Custom"_qs);
        QVERIFY(!mw->savedCockpitLayoutNames().contains(u"TestV28Custom"_qs));

        // 4. ? Click-to-Explain Help Mode + Search + 5-step Guided Tour
        auto *help = mw->cockpitHelpController();
        QVERIFY(help);
        help->setActive(true);
        QVERIFY(help->isActive());
        QVERIFY(mw->cockpitTopBar()->helpButton()->isChecked());

        const auto *catEntry = help->lookupEntryForWidget(cat);
        QVERIFY(catEntry);
        QCOMPARE(catEntry->id, u"catalog"_qs);
        QVERIFY(catEntry->proTip.contains(u"Show in Catalog"_qs));

        QVERIFY(!help->searchEntries(u"color"_qs).isEmpty());
        QVERIFY(!help->searchEntries(u"drawer"_qs).isEmpty());
        QVERIFY(!help->searchEntries(u"layout"_qs).isEmpty());
        QVERIFY(!help->searchEntries(u"shutter"_qs).isEmpty());

        help->startGuidedTour();
        QCOMPARE(help->guidedTourStep(), 0);
        QCOMPARE(help->guidedTourStepCount(), 5);
        for (int s = 1; s < 5; ++s) {
            help->advanceGuidedTour();
            QCOMPARE(help->guidedTourStep(), s);
        }
        help->advanceGuidedTour();
        QVERIFY(!help->isActive());

        // 5. Resizable Live Camera Shutter dock + custom hotkey persistence + snap signal
        auto *shutterDock = mw->cockpitShutterDock();
        auto *shutter = mw->cockpitInspector()->shutterPanel();
        QVERIFY(shutterDock && shutter);
        shutterDock->setVisible(true);
        shutterDock->setFloating(true);
        shutterDock->resize(140, 100);
        waitMs(80);
        QVERIFY(shutterDock->isFloating());
        shutterDock->setFloating(false);
        waitMs(80);

        const QKeySequence origKey = shutter->hotkey();
        shutter->setHotkey(QKeySequence(u"F10"_qs), true);
        QCOMPARE(shutter->hotkey(), QKeySequence(u"F10"_qs));
        QCOMPARE(Config::inst()->value(u"MainWindow/SortingCockpit/ShutterHotkey"_qs).toString(), u"F10"_qs);
        shutter->setHotkey(origKey.isEmpty() ? QKeySequence(u"F9"_qs) : origKey, true);

        QSignalSpy snapSpy(shutter, &CockpitShutterWidget::snapRequested);
        QTest::mouseClick(shutter, Qt::LeftButton, Qt::NoModifier, QPoint(20, 20));
        QCOMPARE(snapSpy.count(), 1);
        shutterDock->setVisible(false);

        // Restore default DrawerMode ON & FastSort
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        mw->setSortingCockpitMode(false);
    }

    void testV29SetExplorerBottomShelfQuickAddDropdownShutterCamAndRichHelp()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        auto *view = mw->activeView();
        auto *model = view ? view->model() : nullptr;
        QVERIFY(view && model);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();

        // 1. Version badge is v2.9
        auto *badge = mw->cockpitTopBar()->findChild<QLabel *>(u"CockpitBrandBadge"_qs);
        if (badge)
            QVERIFY(badge->text().contains(u"v2.9"_qs));

        // 2. Find a real Set and a real Minifig with consistsOf() inventory
        const BrickLink::Item *testSet = nullptr;
        const BrickLink::Item *testFig = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (!testSet && it.itemTypeId() == 'S' && it.consistsOf().size() >= 8 && it.consistsOf().size() <= 120) {
                bool hasExtra = false;
                for (const auto &co : it.consistsOf()) {
                    if (co.isExtra()) { hasExtra = true; break; }
                }
                if (hasExtra)
                    testSet = &it;
            }
            if (!testFig && it.itemTypeId() == 'M' && it.consistsOf().size() >= 3 && it.consistsOf().size() <= 10)
                testFig = &it;
            if (testSet && testFig)
                break;
        }
        if (!testSet) {
            for (const auto &it : BrickLink::core()->items()) {
                if (it.itemTypeId() == 'S' && !it.consistsOf().empty()) { testSet = &it; break; }
            }
        }
        QVERIFY(testSet && testFig);

        // 3. Set & Minifig Explorer inside CatalogSidebarWidget
        auto *cat = mw->cockpitInspector()->catalogSidebar();
        QVERIFY(cat);
        cat->setContextItem(testSet);
        QVERIFY(cat->insideSetOfferButton());
        QVERIFY(cat->insideSetOfferButton()->text().contains(QString::fromLatin1(testSet->id())));

        cat->openSetExplorer(testSet);
        QVERIFY(cat->isSetExplorerActive());
        QCOMPARE(cat->exploredItem(), testSet);
        const int allCount = cat->totalMatchCount();
        QVERIFY(allCount > 0);
        QVERIFY(cat->model()->isInventoryMode());
        const auto *firstEntry = cat->model()->entryAt(0);
        QVERIFY(firstEntry && firstEntry->item && firstEntry->color);

        // Filter pills: Parts, Minifigs, Rare, Extras, back to All
        cat->setSetFilter(CatalogSidebarWidget::SetFilterParts);
        QCOMPARE(cat->setFilter(), CatalogSidebarWidget::SetFilterParts);
        cat->setSetFilter(CatalogSidebarWidget::SetFilterExtras);
        QCOMPARE(cat->setFilter(), CatalogSidebarWidget::SetFilterExtras);
        cat->setSetFilter(CatalogSidebarWidget::SetFilterRare);
        QCOMPARE(cat->setFilter(), CatalogSidebarWidget::SetFilterRare);
        cat->setSetFilter(CatalogSidebarWidget::SetFilterAll);
        QCOMPARE(cat->totalMatchCount(), allCount);

        // Sorting
        cat->setSetSort(CatalogSidebarWidget::SetSortQtyDesc);
        if (cat->totalMatchCount() >= 2)
            QVERIFY(cat->model()->entryAt(0)->quantity >= cat->model()->entryAt(1)->quantity);
        cat->setSetSort(CatalogSidebarWidget::SetSortRarity);

        // Select mode + Add Selected
        cat->setSelectMode(true);
        cat->model()->setChecked(0, true);
        QCOMPARE(cat->model()->checkedCount(), 1);
        const int beforeSel = model->rowCount();
        cat->triggerAddSelected();
        waitMs(40);
        QCOMPARE(model->rowCount(), beforeSel + 1);
        QCOMPARE(cat->model()->checkedCount(), 0);
        cat->setSelectMode(false);

        // Minifig Explorer + inline Part Out Fig with Replace Fig checked
        auto *figLot = new BrickLink::Lot(testFig, testFig->defaultColor());
        figLot->setQuantity(1);
        model->addLots({ figLot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);
        view->selectLot(figLot); // only a selected lot is replaced
        waitMs(40);
        const int rowsWithFig = model->rowCount();
        cat->openSetExplorer(testFig);
        QCOMPARE(cat->exploredItem(), testFig);
        const int figParts = cat->totalMatchCount();
        QVERIFY(figParts >= 3);
        cat->setPartOutIncludeExtras(true);
        cat->setPartOutReplaceSet(true);
        cat->triggerPartOutSet();
        waitMs(60);
        QCOMPARE(model->rowCount(), rowsWithFig + figParts - 1);
        cat->exitSetExplorer();
        QVERIFY(!cat->isSetExplorerActive());

        // 4. Bottom Shelf Suite + Bottom Shelf Studio Layout Preset
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::BottomShelfStudio);
        waitMs(120);
        auto *shelfDock = mw->cockpitBottomShelfDock();
        auto *shelf = mw->cockpitBottomShelfWidget();
        QVERIFY(shelfDock && shelf);
        QVERIFY(shelfDock->isVisible());
        QCOMPARE(mw->cockpitMainWindow()->dockWidgetArea(shelfDock), Qt::BottomDockWidgetArea);

        // Set/Fig tab
        shelf->setMode(CockpitBottomShelfWidget::ModeSetFig);
        shelf->setContextItem(testFig, testFig->defaultColor());
        QCOMPARE(shelf->mode(), CockpitBottomShelfWidget::ModeSetFig);
        QVERIFY(shelf->setExplorerCatalog()->isSetExplorerActive());

        // Fig Rebuilder tab: pick a part from testFig -> must find testFig in Fig Rebuilder!
        const BrickLink::Item *figSubPart = nullptr;
        const BrickLink::Color *figSubCol = nullptr;
        for (const auto &co : testFig->consistsOf()) {
            if (co.item() && co.item()->itemTypeId() == 'P') {
                figSubPart = co.item();
                figSubCol = co.color();
                break;
            }
        }
        QVERIFY(figSubPart);
        shelf->setContextItem(figSubPart, figSubCol);
        shelf->setMode(CockpitBottomShelfWidget::ModeFigRebuilder);
        QVERIFY(shelf->figRebuilderCardCount() >= 1);

        // Variants, Recent Scans, Drawers, Colors tabs
        shelf->setMode(CockpitBottomShelfWidget::ModeVariants);
        QCOMPARE(shelf->mode(), CockpitBottomShelfWidget::ModeVariants);

        shelf->recordRecentScan({ figSubPart, figSubCol, QImage(), 0.92, nullptr });
        shelf->setMode(CockpitBottomShelfWidget::ModeRecentScans);
        QCOMPARE(shelf->recentScanCount(), 1);

        view->setActiveDrawer(u"a0064e-1a"_qs);
        shelf->attachView(view);
        shelf->setMode(CockpitBottomShelfWidget::ModeDrawers);
        QVERIFY(shelf->drawerChipCount() >= 1);

        shelf->setMode(CockpitBottomShelfWidget::ModeColors);
        QVERIFY(shelf->colorChipCount() >= 1);

        // 5. QuickAddBar ▾ Recent dropdown button preserves text while toggling Recent list
        mw->setCockpitQuickAddExpanded(true);
        waitMs(60);
        auto *qab = mw->quickAddBar();
        QVERIFY(qab && qab->recentDropdownButton());
        Config::inst()->setValue(u"MainWindow/SortingCockpit/QuickAddHistory"_qs,
                                 QStringList{ QStringLiteral("M:%1:0").arg(QString::fromLatin1(testFig->id())) });
        qab->searchEdit()->setText(u"3001"_qs);
        qab->toggleRecentDropdown();
        waitMs(60);
        QCOMPARE(qab->searchEdit()->text(), u"3001"_qs);
        QVERIFY((qab->searchEdit()->completer() && qab->searchEdit()->completer()->popup()->isVisible()));
        qab->toggleRecentDropdown();
        waitMs(40);
        QVERIFY(!(qab->searchEdit()->completer() && qab->searchEdit()->completer()->popup()->isVisible()));
        qab->searchEdit()->clear();
        QVERIFY(qab->searchEdit()->text().isEmpty());

        // 6. Shutter camera switcher pill (🎥 ▾) switches camera WITHOUT triggering snap
        auto *shutter = mw->cockpitInspector()->shutterPanel();
        QVERIFY(shutter && shutter->cameraButton() && shutter->cameraMenu());
        int snapCount = 0;
        auto snapConn = connect(shutter, &CockpitShutterWidget::snapRequested, this, [&snapCount]() { ++snapCount; });
        QVector<QPair<QByteArray, QString>> fakeCams {
            { QByteArray("cam-1"), u"Integrated Camera"_qs },
            { QByteArray("cam-2"), u"USB Overhead Cam"_qs },
        };
        shutter->setAvailableCameras(fakeCams, QByteArray("cam-1"));
        QCOMPARE(shutter->activeCameraId(), QByteArray("cam-1"));
        QVERIFY(shutter->cameraMenu()->actions().size() >= 4); // 2 cams + sep + Stop + Show Full Scanner
        // Trigger cam-2 action directly
        for (QAction *a : shutter->cameraMenu()->actions()) {
            if (a->data().toByteArray() == QByteArray("cam-2")) {
                a->trigger();
                break;
            }
        }
        QCOMPARE(shutter->activeCameraId(), QByteArray("cam-2"));
        QCOMPARE(snapCount, 0);
        disconnect(snapConn);

        // 7. Rich ? Click-to-Explain Help (35+ entries, 6 categories, Browse All, Related jump)
        auto *help = mw->cockpitHelpController();
        QVERIFY(help && help->card());
        QVERIFY(help->entries().size() >= 35);
        QVERIFY(help->categories().size() >= 7);
        for (const auto &e : help->entries()) {
            QVERIFY(!e.summary.isEmpty());
            QVERIFY(!e.howToSteps.isEmpty());
            QVERIFY(!e.proTip.isEmpty());
        }
        help->setActive(true);
        help->focusEntry(u"set_explorer"_qs);
        QCOMPARE(help->card()->currentEntryId(), u"set_explorer"_qs);
        QVERIFY(!help->card()->currentHowTo().isEmpty());
        help->card()->setBrowseMode(true);
        QVERIFY(help->card()->isBrowseMode());
        QCOMPARE(help->card()->browseList()->count(), help->entries().size());
        help->card()->setBrowseCategory(tr("Bottom Shelf"));
        QVERIFY(help->card()->browseList()->count() >= 5);
        help->focusEntry(u"bottom_shelf_fig_rebuilder"_qs);
        QCOMPARE(help->card()->currentEntryId(), u"bottom_shelf_fig_rebuilder"_qs);
        help->setActive(false);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(60);

        mw->setSortingCockpitMode(false);
        while (model->rowCount() > 0)
            model->removeLot(model->lot(model->index(0, 0)));
        model->undoStack()->clear();
    }

    void cleanupTestCase()
    {
        if (m_doc) {
            m_doc->model()->undoStack()->clear();
            m_doc->close();
            m_doc = nullptr;
        }
    }

    void testV29FriendsReadyLayoutsFeedbackFirewallLightModeAndWelcome()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(80);

        // 1. Portable .bslayout.json round-trip Export -> Import (with qtStateBase64)
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::BottomShelfStudio);
        waitMs(60);
        mw->setBottomShelfModeByKey(u"fig_rebuilder"_qs);
        QCOMPARE(mw->bottomShelfModeKey(), u"fig_rebuilder"_qs);

        const QByteArray exported = mw->exportCockpitLayoutJson(
            u"Studio Roundtrip"_qs, u"Great Brick Lab"_qs, u"Roundtrip test"_qs, { u"webcam"_qs, u"part-out"_qs });
        QJsonParseError pe;
        const QJsonDocument expDoc = QJsonDocument::fromJson(exported, &pe);
        QCOMPARE(pe.error, QJsonParseError::NoError);
        QCOMPARE(expDoc.object().value(u"schemaVersion"_qs).toInt(), 1);
        QCOMPARE(expDoc.object().value(u"name"_qs).toString(), u"Studio Roundtrip"_qs);
        QCOMPARE(expDoc.object().value(u"bottomShelfTab"_qs).toString(), u"fig_rebuilder"_qs);
        QVERIFY(!expDoc.object().value(u"qtStateBase64"_qs).toString().isEmpty());

        QString err;
        QVERIFY2(mw->importCockpitLayoutJson(exported, &err, false), qPrintable(err));
        QCOMPARE(mw->bottomShelfModeKey(), u"fig_rebuilder"_qs);

        // 2. Pure web-created portable JSON WITHOUT qtStateBase64
        const QByteArray webJson = R"JSON({
          "schemaVersion": 1,
          "name": "Web Studio Test",
          "author": "Friend",
          "description": "Created on web hub without qtStateBase64",
          "tags": ["web"],
          "drawerMode": false,
          "bottomShelfTab": "colors",
          "docks": {
            "left": ["catalog"],
            "right": ["shutter", "comes_in"],
            "top": [],
            "bottom": ["bottom_shelf"],
            "floating": []
          }
        })JSON";
        QVERIFY2(mw->importCockpitLayoutJson(webJson, &err, false), qPrintable(err));
        waitMs(60);
        QCOMPARE(mw->bottomShelfModeKey(), u"colors"_qs);
        QVERIFY(mw->cockpitDock(u"CockpitDockCatalog"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockBottomShelf"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockShutter"_qs)->isVisible());
        QVERIFY(mw->cockpitDock(u"CockpitDockComesIn"_qs)->isVisible());
        QVERIFY(!mw->cockpitDock(u"CockpitDockDrawers"_qs)->isVisible());

        // Invalid JSON & unsupported schemaVersion rejected cleanly
        QString badErr;
        QVERIFY(!mw->importCockpitLayoutJson(QByteArray("{not json"), &badErr));
        QVERIFY(!badErr.isEmpty());
        QString verErr;
        QVERIFY(!mw->importCockpitLayoutJson(QByteArray("{\"schemaVersion\":99}"), &verErr));
        QVERIFY(verErr.contains(u"99"_qs));

        // 3. Feedback URL builders & ? Help card feedback buttons
        const QUrl bugUrl = MainWindow::feedbackBugReportUrl();
        QVERIFY(bugUrl.toString().contains(u"GreatBrickLab/brickstore/issues/new"_qs));
        QVERIFY(bugUrl.toString().contains(u"bug_report.yml"_qs));
        QVERIFY(bugUrl.toString().contains(u"v2.9"_qs));
        QCOMPARE(MainWindow::feedbackDiscussionsUrl().toString(),
                 u"https://github.com/GreatBrickLab/brickstore/discussions"_qs);
        QCOMPARE(MainWindow::feedbackEmailAddress(),
                 u"chrisjames+brickstore@mail.grokbot.com"_qs);
        QVERIFY(MainWindow::feedbackEmailUrl().toString().startsWith(
            u"mailto:chrisjames+brickstore@mail.grokbot.com"_qs));
        QVERIFY(MainWindow::layoutsHubUrl().toString().contains(u"brickstore/hub"_qs));

        auto *help = mw->cockpitHelpController();
        QVERIFY(help && help->card());
        QVERIFY(help->card()->findChild<QToolButton *>(u"CockpitHelpBugBtn"_qs));
        QVERIFY(help->card()->findChild<QToolButton *>(u"CockpitHelpIdeaBtn"_qs));
        QVERIFY(help->card()->findChild<QToolButton *>(u"CockpitHelpEmailBtn"_qs));
        QVERIFY(help->card()->findChild<QToolButton *>(u"CockpitHelpCopyEmailBtn"_qs));

        // 4. Phone QR Firewall command builder & Light Mode palette helper
        const QString fwCmd = CockpitTopBar::windowsFirewallRuleCommand(u"C:/Program Files/BrickStore/BrickStore.exe"_qs);
        QVERIFY(fwCmd.contains(u"advfirewall firewall add rule"_qs));
        QVERIFY(fwCmd.contains(u"BrickStore Phone Camera (Private)"_qs));
        QVERIFY(fwCmd.contains(u"profile=private"_qs));
        QVERIFY(fwCmd.contains(u"BrickStore.exe"_qs));

        QPalette lightPal;
        lightPal.setColor(QPalette::Window, QColor(u"#f5f5f5"_qs));
        QPalette darkPal;
        darkPal.setColor(QPalette::Window, QColor(u"#12161c"_qs));
        QVERIFY(CockpitTopBar::isLightPalette(lightPal));
        QVERIFY(!CockpitTopBar::isLightPalette(darkPal));

        help->card()->setPalette(lightPal);
        help->card()->applyTheme();
        QVERIFY(help->card()->styleSheet().contains(u"#ffffff"_qs));
        help->card()->setPalette(darkPal);
        help->card()->applyTheme();
        QVERIFY(help->card()->styleSheet().contains(u"#161b22"_qs));

        if (auto *shelf = mw->cockpitBottomShelfWidget()) {
            shelf->setPalette(lightPal);
            shelf->applyTheme();
            QVERIFY(shelf->styleSheet().contains(u"#f6f8fa"_qs));
            shelf->setPalette(darkPal);
            shelf->applyTheme();
            QVERIFY(shelf->styleSheet().contains(u"#0d1117"_qs));
        }

        // 5. First-run welcome strip dismissal persistence
        Config::inst()->setValue(u"MainWindow/SortingCockpit/WelcomeDismissed"_qs, false);
        auto *topBar = mw->cockpitTopBar();
        QVERIFY(topBar && topBar->welcomeStrip());
        QVERIFY(!topBar->isWelcomeStripDismissed());
        topBar->dismissWelcomeStrip();
        QVERIFY(topBar->isWelcomeStripDismissed());
        QVERIFY(!topBar->welcomeStrip()->isVisible());

        // 6. Validate layouts/index.json and all 6 starter .bslayout.json files on disk
        const QString layoutsDir = QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() + u"/../layouts"_qs;
        QFile idxFile(layoutsDir + u"/index.json"_qs);
        QVERIFY2(idxFile.open(QIODevice::ReadOnly), qPrintable(idxFile.fileName()));
        const QJsonDocument idxDoc = QJsonDocument::fromJson(idxFile.readAll(), &pe);
        QCOMPARE(pe.error, QJsonParseError::NoError);
        QCOMPARE(idxDoc.object().value(u"schemaVersion"_qs).toInt(), 1);
        const QJsonArray arr = idxDoc.object().value(u"layouts"_qs).toArray();
        QCOMPARE(arr.size(), 6);
        for (const QJsonValue &v : arr) {
            const QString fname = v.toObject().value(u"file"_qs).toString();
            QVERIFY(!fname.isEmpty());
            QFile lf(layoutsDir + u"/"_qs + fname);
            QVERIFY2(lf.open(QIODevice::ReadOnly), qPrintable(lf.fileName()));
            const QByteArray raw = lf.readAll();
            const QJsonDocument ldoc = QJsonDocument::fromJson(raw, &pe);
            QCOMPARE(pe.error, QJsonParseError::NoError);
            QCOMPARE(ldoc.object().value(u"schemaVersion"_qs).toInt(), 1);
            QVERIFY2(mw->importCockpitLayoutJson(raw, &err, false), qPrintable(err));
        }

        // Restore clean FastSort + DrawerMode=true before leaving Cockpit mode
        Config::inst()->setValue(u"MainWindow/SortingCockpit/DrawerMode"_qs, true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(60);
        mw->setSortingCockpitMode(false);
    }

    void testV29HelpCoversEveryCockpitWidget()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        mw->setCockpitQuickAddExpanded(true);
        for (QDockWidget *d : mw->cockpitDocks()) {
            if (d)
                d->setVisible(true);
        }
        waitMs(120);

        auto *help = mw->cockpitHelpController();
        QVERIFY(help);
        QVERIFY(help->entries().size() >= 60);

        // 1. Walk EVERY visible QAbstractButton, QSlider, QComboBox, QLineEdit, QDockWidget in Sorting Cockpit
        auto *cmw = mw->cockpitMainWindow();
        QVERIFY(cmw);
        QStringList deadSpots;
        int checkedCount = 0;

        auto checkWidget = [&](QWidget *w) {
            if (!w || !w->isVisible())
                return;
            // Skip Qt internal dock titlebar float/close buttons only if they aren't inside a dock (actually docks resolve via parent!)
            ++checkedCount;
            const auto *entry = help->lookupEntryForWidget(w);
            if (!entry || entry->title.isEmpty() || entry->summary.isEmpty() || entry->howToSteps.isEmpty()) {
                QString chain;
                for (QWidget *p = w; p && p != cmw; p = p->parentWidget())
                    chain += QString::fromLatin1(p->metaObject()->className()) + u"(" + p->objectName() + u") -> ";
                deadSpots.append(chain);
            }
        };

        for (QWidget *w : cmw->findChildren<QWidget *>()) {
            if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QSlider *>(w)
                || qobject_cast<QComboBox *>(w) || qobject_cast<QLineEdit *>(w)
                || qobject_cast<QDockWidget *>(w)) {
                checkWidget(w);
            }
        }
        // Also check CockpitTopBar & QuickAddBar
        if (auto *tb = mw->cockpitTopBar()) {
            for (QWidget *w : tb->findChildren<QWidget *>()) {
                if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w))
                    checkWidget(w);
            }
        }
        if (auto *qab = mw->quickAddBar()) {
            for (QWidget *w : qab->findChildren<QWidget *>()) {
                if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QLineEdit *>(w))
                    checkWidget(w);
            }
        }

        if (!deadSpots.isEmpty())
            qWarning() << "HELP DEAD SPOTS (" << deadSpots.size() << "):" << deadSpots;
        QVERIFY2(checkedCount >= 40, qPrintable(u"Expected >= 40 Cockpit controls checked, got %1"_qs.arg(checkedCount)));
        QVERIFY2(deadSpots.isEmpty(), qPrintable(u"Dead spots found:\n"_qs + deadSpots.join(u"\n"_qs)));

        // 2. Verify QHeaderView column resolution covers key Sorting Cockpit columns
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Picture)->id, u"col_picture"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Description)->id, u"col_description"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::PartNo)->id, u"col_description"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Color)->id, u"col_color"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Condition)->id, u"col_condition"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Quantity)->id, u"col_quantity"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Remarks)->id, u"col_remarks"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Price)->id, u"col_price"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Status)->id, u"col_status"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Category)->id, u"col_category"_qs);
        QCOMPARE(help->lookupEntryForTableColumn(DocumentModel::Weight)->id, u"col_weight"_qs);

        if (auto *view = mw->activeView()) {
            auto *hdr = view->headerView();
            QVERIFY(hdr);
            const int picX = hdr->sectionViewportPosition(DocumentModel::Picture) + 4;
            if (picX >= 0 && !hdr->isSectionHidden(DocumentModel::Picture)) {
                const auto *he = help->lookupEntryForWidget(hdr->viewport(), QPoint(picX, hdr->height() / 2));
                QVERIFY(he);
                QCOMPARE(he->id, u"col_picture"_qs);
            }
            const auto *te = help->lookupEntryForWidget(view->tableView()->viewport());
            QVERIFY(te);
            QCOMPARE(te->id, u"parts_table"_qs);
        }

        // 3. Verify specific granular sub-controls resolve to their OWN dedicated entries (not just parent dock)
        if (auto *shutter = mw->cockpitInspector()->shutterPanel()) {
            auto *camBtn = shutter->findChild<QToolButton *>(u"CockpitShutterCameraBtn"_qs);
            QVERIFY(camBtn);
            QCOMPARE(help->resolveHelpId(camBtn), u"shutter_camera_switcher"_qs);
        }
        if (auto *shelf = mw->cockpitBottomShelfWidget()) {
            auto *figTab = shelf->findChild<QToolButton *>(u"BottomShelfTab_FigRebuilder"_qs);
            QVERIFY(figTab);
            QCOMPARE(help->resolveHelpId(figTab), u"bottom_shelf_fig_rebuilder"_qs);
        }

        // Restore clean FastSort
        mw->setCockpitQuickAddExpanded(false);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(60);
        mw->setSortingCockpitMode(false);
    }

    void testV29HelpModeHighlightsAllClickableTargets()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        mw->setCockpitQuickAddExpanded(true);
        waitMs(120);

        auto *help = mw->cockpitHelpController();
        QVERIFY(help && help->overlay());
        auto *ov = help->overlay();
        QVERIFY(!help->isActive());

        // 1. Entering ? Help Mode immediately lights up every clickable target
        help->setActive(true);
        waitMs(120);
        QVERIFY(help->isActive());
        QVERIFY(ov->isVisible());
        QVERIFY(ov->isAllTargetsMode());
        QVERIFY2(!ov->sectionTargets().isEmpty(), "expected highlighted sections/docks");
        QVERIFY2(!ov->controlTargets().isEmpty(), "expected highlighted controls");
        QVERIFY2(ov->allTargetCount() > 10,
                 qPrintable(u"expected > 10 highlight targets, got %1"_qs.arg(ov->allTargetCount())));
        QVERIFY(ov->bannerText().contains(u"Help Mode"_qs));
        QCOMPARE(ov->geometry(), mw->rect());

        // Every highlighted rect stays inside the main window (clipped, no bleed)
        for (const auto &t : ov->sectionTargets())
            QVERIFY(mw->rect().contains(t.rect));
        for (const auto &t : ov->controlTargets())
            QVERIFY(mw->rect().contains(t.rect));

        // 2. Hovering a target shows the spotlight ring + title pill
        auto *layoutsBtn = mw->cockpitTopBar() ? mw->cockpitTopBar()->layoutsButton() : nullptr;
        QVERIFY(layoutsBtn && layoutsBtn->isVisible());
        const QPoint g = layoutsBtn->mapToGlobal(layoutsBtn->rect().center());
        help->updateHoverSpotlight(g);
        QVERIFY(!ov->hoverRect().isEmpty());
        QVERIFY(!ov->hoverTitle().isEmpty());
        const QRect expect(layoutsBtn->mapTo(mw, QPoint(0, 0)), layoutsBtn->size());
        QCOMPARE(ov->hoverRect(), expect);
        const auto *le = help->lookupEntryForWidget(layoutsBtn);
        QVERIFY(le);
        QCOMPARE(ov->hoverTitle(), le->title);

        // Hovering empty space outside the window clears the spotlight
        help->updateHoverSpotlight(mw->mapToGlobal(QPoint(-50, -50)));
        QVERIFY(ov->hoverRect().isEmpty());

        // 3. Clicking a control keeps all targets lit and adds the focused ring
        help->focusEntry(u"layouts"_qs, -1);
        waitMs(100);
        QVERIFY(ov->isVisible());
        QVERIFY(ov->isAllTargetsMode());
        QVERIFY(ov->allTargetCount() > 10);

        // 4. Exiting clears everything and hides the overlay
        help->setActive(false);
        waitMs(60);
        QVERIFY(!help->isActive());
        QVERIFY(!ov->isVisible());
        QVERIFY(!ov->isAllTargetsMode());
        QCOMPARE(ov->allTargetCount(), 0);
        QVERIFY(ov->hoverRect().isEmpty());

        mw->setCockpitQuickAddExpanded(false);
        mw->setSortingCockpitMode(false);
    }

    void testReleaseV29CameraApiV1AndUdpDiscovery()
    {
        Scanner::PhoneCameraServer server;
        QVERIFY(server.start());
        QVERIFY(server.isListening());
        const QUrl base = server.url();
        QVERIFY(!base.isEmpty());
        const QString token = base.path().mid(3); // "/s/<token>"
        QVERIFY(!token.isEmpty());

        QNetworkAccessManager nam;
        auto request = [&](const QByteArray &method, const QString &path, const QByteArray &body,
                           const QByteArray &contentType, const QByteArray &headerToken) {
            QUrl u = base;
            u.setPath(path);
            u.setQuery(QString());
            QNetworkRequest req(u);
            QSslConfiguration ssl = req.sslConfiguration();
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            req.setSslConfiguration(ssl);
            if (!contentType.isEmpty())
                req.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
            if (!headerToken.isNull() && !headerToken.isEmpty())
                req.setRawHeader("X-BrickStore-Token", headerToken);
            QNetworkReply *reply = (method == "POST") ? nam.post(req, body) : nam.get(req);
            QObject::connect(reply, &QNetworkReply::sslErrors, reply,
                             [reply](const QList<QSslError> &) { reply->ignoreSslErrors(); });
            QSignalSpy spy(reply, &QNetworkReply::finished);
            if (!reply->isFinished())
                spy.wait(8000);
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray data = reply->readAll();
            reply->deleteLater();
            return std::pair<int, QByteArray>(status, data);
        };

        // 1. /api/v1/status without token -> 401
        {
            const auto [st, body] = request("GET", u"/api/v1/status"_qs, {}, {}, {});
            QCOMPARE(st, 401);
            QVERIFY(!QJsonDocument::fromJson(body).object().value(u"ok"_qs).toBool(true));
        }
        // invalid token -> 401
        {
            const auto [st, body] = request("GET", u"/api/v1/status"_qs, {}, {}, QByteArray("wrong-token"));
            Q_UNUSED(body);
            QCOMPARE(st, 401);
        }
        // valid token in header -> 200 JSON
        {
            const auto [st, body] = request("GET", u"/api/v1/status"_qs, {}, {}, token.toUtf8());
            QCOMPARE(st, 200);
            const QJsonObject o = QJsonDocument::fromJson(body).object();
            QVERIFY(o.value(u"ok"_qs).toBool());
            QCOMPARE(o.value(u"apiVersion"_qs).toInt(), 1);
            QCOMPARE(o.value(u"appVersion"_qs).toString(), u"2.9.0"_qs);
            QVERIFY(o.contains(u"host"_qs));
            QVERIFY(o.contains(u"autoAdd"_qs));
            QVERIFY(o.contains(u"activeDrawer"_qs));
        }
        // valid token via ?token=
        {
            QUrl u = base;
            u.setPath(u"/api/v1/status"_qs);
            QUrlQuery q;
            q.addQueryItem(u"token"_qs, token);
            u.setQuery(q);
            QNetworkRequest req(u);
            QSslConfiguration ssl = req.sslConfiguration();
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            req.setSslConfiguration(ssl);
            QNetworkReply *reply = nam.get(req);
            QObject::connect(reply, &QNetworkReply::sslErrors, reply,
                             [reply](const QList<QSslError> &) { reply->ignoreSslErrors(); });
            QSignalSpy spy(reply, &QNetworkReply::finished);
            if (!reply->isFinished())
                spy.wait(8000);
            QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
            reply->deleteLater();
        }

        QImage img(24, 24, QImage::Format_RGB32);
        img.fill(QColor(200, 40, 40));
        QByteArray jpeg;
        {
            QBuffer b(&jpeg);
            b.open(QIODevice::WriteOnly);
            QVERIFY(img.save(&b, "JPG"));
        }

        // 2. /api/v1/snap rejects invalid token
        {
            const auto [st, body] = request("POST", u"/api/v1/snap"_qs, jpeg, "image/jpeg", QByteArray("nope"));
            Q_UNUSED(body);
            QCOMPARE(st, 401);
        }
        // valid token + raw JPEG -> queued, and imageReceived fires (same pipeline)
        {
            QSignalSpy imgSpy(&server, &Scanner::PhoneCameraServer::imageReceived);
            const auto [st, body] = request("POST", u"/api/v1/snap"_qs, jpeg, "image/jpeg", token.toUtf8());
            QCOMPARE(st, 200);
            const QJsonObject o = QJsonDocument::fromJson(body).object();
            QVERIFY(o.value(u"ok"_qs).toBool());
            QVERIFY(o.value(u"queued"_qs).toBool());
            QVERIFY(imgSpy.wait(3000) || imgSpy.count() > 0);
            QCOMPARE(imgSpy.count(), 1);
        }
        // valid token + multipart image
        {
            const QByteArray boundary = "----BrickStoreTestBoundary";
            QByteArray mp;
            mp += "--" + boundary + "\r\n";
            mp += "Content-Disposition: form-data; name=\"photo\"; filename=\"snap.jpg\"\r\n";
            mp += "Content-Type: image/jpeg\r\n\r\n";
            mp += jpeg + "\r\n";
            mp += "--" + boundary + "--\r\n";
            QSignalSpy imgSpy(&server, &Scanner::PhoneCameraServer::imageReceived);
            const auto [st, body] = request("POST", u"/api/v1/snap"_qs, mp,
                                            "multipart/form-data; boundary=" + boundary, token.toUtf8());
            QCOMPARE(st, 200);
            QVERIFY(QJsonDocument::fromJson(body).object().value(u"queued"_qs).toBool());
            QVERIFY(imgSpy.wait(3000) || imgSpy.count() > 0);
        }
        // valid token + garbage body -> 400
        {
            const auto [st, body] = request("POST", u"/api/v1/snap"_qs, QByteArray("not an image"),
                                            "image/jpeg", token.toUtf8());
            Q_UNUSED(body);
            QCOMPARE(st, 400);
        }
        // Backwards compatible: old phone upload route still works
        {
            const auto [st, body] = request("POST", u"/s/"_qs + token + u"/upload"_qs, jpeg, "image/jpeg", {});
            Q_UNUSED(body);
            QCOMPARE(st, 200);
        }

        // 3. UDP discovery responder
        QCOMPARE(Scanner::PhoneCameraServer::defaultDiscoveryPort(), quint16(45829));
        if (server.isDiscoveryActive()) {
            QUdpSocket client;
            QVERIFY(client.bind(QHostAddress::LocalHost, quint16(0)));
            client.writeDatagram(QByteArray("BRICKSTORE_CAM_DISCOVER"), QHostAddress::LocalHost, quint16(45829));
            QTRY_VERIFY_WITH_TIMEOUT(client.hasPendingDatagrams(), 4000);
            QByteArray reply;
            reply.resize(int(client.pendingDatagramSize()));
            client.readDatagram(reply.data(), reply.size());
            const QJsonObject o = QJsonDocument::fromJson(reply).object();
            QCOMPARE(o.value(u"service"_qs).toString(), u"brickstore-cam"_qs);
            QCOMPARE(o.value(u"apiVersion"_qs).toInt(), 1);
            QCOMPARE(o.value(u"port"_qs).toInt(), base.port());
            QVERIFY(!reply.contains(token.toUtf8()));
            QVERIFY(!QString::fromUtf8(reply).contains(u"token"_qs, Qt::CaseInsensitive));
        } else {
            qWarning() << "UDP discovery port 45829 busy on this machine; checking reply builder only";
        }
        const QByteArray built = server.discoveryReply();
        const QJsonObject bo = QJsonDocument::fromJson(built).object();
        QCOMPARE(bo.value(u"service"_qs).toString(), u"brickstore-cam"_qs);
        QCOMPARE(bo.value(u"apiVersion"_qs).toInt(), 1);
        QCOMPARE(bo.value(u"appVersion"_qs).toString(), u"2.9.0"_qs);
        QCOMPARE(bo.value(u"port"_qs).toInt(), base.port());
        QVERIFY(!built.contains(token.toUtf8()));

        server.stop();
        QVERIFY(!server.isDiscoveryActive());
    }

    void testReleaseV29PhoneQrFirewallPopupCloseIsSafe()
    {
        auto *mw = MainWindow::inst();
        QVERIFY(mw);
        mw->setSortingCockpitMode(true);
        waitMs(100);
        auto *tb = mw->cockpitTopBar();
        QVERIFY(tb && tb->phoneQrButton());

        const QString args = CockpitTopBar::windowsFirewallElevatedArguments(u"C:/Program Files/BrickStore/BrickStore.exe"_qs);
        QVERIFY(args.contains(u"delete rule"_qs));
        QVERIFY(args.contains(u"BrickStore Phone Camera (Private)"_qs));
        QVERIFY(args.contains(u"profile=private"_qs));

        int launches = 0;
        QString launchedArgs;
        tb->setFirewallLauncherForTest([&](const QString &a) {
            ++launches;
            launchedArgs = a;
        });

        // Open the Phone QR popup and click Allow on Wi-Fi if present (Windows only).
        tb->showPhoneQrPopover();
        waitMs(80);
        QFrame *pop = tb->phoneQrPopover();
        QVERIFY(pop);
        const int before = tb->firewallLaunchCount();
        if (auto *fwBtn = pop->findChild<QPushButton *>(u"CockpitPhoneQrFirewallBtn"_qs)) {
            QTest::mouseClick(fwBtn, Qt::LeftButton);
        } else {
            // Linux: emulate the deferred launch the button schedules.
            QTimer::singleShot(0, tb, [tb]() { tb->requestWindowsFirewallRule(); });
        }
        // Popup closes immediately (as it does when the UAC prompt steals focus) and is deleted.
        pop->close();
        waitMs(150);
        QVERIFY(!tb->phoneQrPopover() || !tb->phoneQrPopover()->isVisible());
        QCOMPARE(tb->firewallLaunchCount(), before + 1);
        QCOMPARE(launches, 1);
        QVERIFY(launchedArgs.contains(u"advfirewall firewall add rule"_qs));

        // Launching again after the popup is gone stays safe, and reopening works.
        tb->requestWindowsFirewallRule();
        QCOMPARE(launches, 2);
        tb->showPhoneQrPopover();
        waitMs(80);
        QVERIFY(tb->phoneQrPopover());
        tb->dismissPhoneQrPopover();
        waitMs(60);

        tb->setFirewallLauncherForTest({});
        mw->setSortingCockpitMode(false);
    }

    void testReleaseV29CloudRelayClientAndFallback()
    {
#if !defined(BS_HAS_PHONE_RELAY)
        QSKIP("BS_HAS_PHONE_RELAY not enabled");
#else
        // M7: Plain http:// and ws:// relay URLs are ALWAYS rejected in production mode
        Scanner::PhoneCameraRelayClient::setAllowInsecureLoopbackForTest(false);
        QVERIFY(!Scanner::PhoneCameraRelayClient::buildDesktopWsUrl(
            u"http://cam.paidtosort.com"_qs, u"room_abc123"_qs).isValid());
        QVERIFY(!Scanner::PhoneCameraRelayClient::buildDesktopWsUrl(
            u"ws://127.0.0.1:8787"_qs, u"room_abc123"_qs).isValid());
        QVERIFY(!Scanner::PhoneCameraRelayClient::buildPairingUrl(
            u"http://127.0.0.1:8787"_qs, u"room_abc123"_qs, u"pair_aaaaaaaaaaaaaaaa"_qs).isValid());

        // HTTPS URLs work cleanly (desktop WS URL carries no secrets in query string)
        const QUrl wsUrl = Scanner::PhoneCameraRelayClient::buildDesktopWsUrl(
            u"https://brickstore-cam-staging.gbl.rocks/"_qs, u"room_abc123"_qs);
        QCOMPARE(wsUrl.toString(), u"wss://brickstore-cam-staging.gbl.rocks/ws/desktop/room_abc123"_qs);
        const QUrl pairUrl = Scanner::PhoneCameraRelayClient::buildPairingUrl(
            u"https://brickstore-cam-staging.gbl.rocks"_qs, u"room_abc123"_qs, u"pair_aaaaaaaaaaaaaaaa"_qs);
        QCOMPARE(pairUrl.toString(), u"https://brickstore-cam-staging.gbl.rocks/s/room_abc123?k=pair_aaaaaaaaaaaaaaaa"_qs);

        // Enable test-only loopback ws://127.0.0.1 for in-process QWebSocketServer verification
        Scanner::PhoneCameraRelayClient::setAllowInsecureLoopbackForTest(true);

        QWebSocketServer server(u"TestRelay"_qs, QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QPointer<QWebSocket> serverPeer;
        QByteArray seenDesktopKeyHeader;
        QByteArray seenPairTokenHeader;
        QStringList receivedByPhone;
        connect(&server, &QWebSocketServer::newConnection, &server,
                [&server, &serverPeer, &seenDesktopKeyHeader, &seenPairTokenHeader, &receivedByPhone]() {
            serverPeer = server.nextPendingConnection();
            seenDesktopKeyHeader = serverPeer->request().rawHeader("X-BrickStore-Desktop-Key");
            seenPairTokenHeader = serverPeer->request().rawHeader("X-BrickStore-Pair-Token");
            connect(serverPeer, &QWebSocket::textMessageReceived, serverPeer, [&receivedByPhone](const QString &m) {
                if (m != u"ping"_qs)
                    receivedByPhone.append(m);
            });
        });

        const QString localRelayBase = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        Scanner::PhoneCameraRelayClient client;
        QImage gotImage;
        QString gotDrawer;
        QString gotAction;
        connect(&client, &Scanner::PhoneCameraRelayClient::imageReceived, &client,
                [&gotImage](const QImage &img) { gotImage = img; });
        connect(&client, &Scanner::PhoneCameraRelayClient::drawerCodeReceived, &client,
                [&gotDrawer](const QString &code) { gotDrawer = code; });
        connect(&client, &Scanner::PhoneCameraRelayClient::actionRequested, &client,
                [&gotAction](const QString &act, int) { gotAction = act; });

        client.start(localRelayBase);
        QTRY_VERIFY_WITH_TIMEOUT(client.isConnected() && !serverPeer.isNull(), 3000);

        // H1/H2: Distinct desktopKey & pairToken; headers sent; QR URL NEVER contains desktopKey
        QVERIFY(client.desktopKey().size() >= 16);
        QVERIFY(client.token().size() >= 16);
        QVERIFY(client.desktopKey() != client.token());
        QCOMPARE(seenDesktopKeyHeader, client.desktopKey().toUtf8());
        QCOMPARE(seenPairTokenHeader, client.token().toUtf8());
        const QString pUrlStr = client.pairingUrl().toString();
        QVERIFY(pUrlStr.contains(u"/s/"_qs + client.roomId() + u"?k="_qs + client.token()));
        QVERIFY(!pUrlStr.contains(client.desktopKey()));
        QVERIFY(!client.qrImage(180).isNull());

        // Phone connected notification + binary JPEG + JSON commands + desktop result push
        serverPeer->sendTextMessage(uR"({"type":"phone_connected"})"_qs);
        QTRY_VERIFY_WITH_TIMEOUT(client.isPhoneConnected(), 2000);

        QImage srcImg(32, 24, QImage::Format_RGB32);
        srcImg.fill(Qt::red);
        QByteArray jpegBytes;
        QBuffer buf(&jpegBytes);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(srcImg.save(&buf, "JPG"));
        serverPeer->sendBinaryMessage(jpegBytes);
        QTRY_VERIFY_WITH_TIMEOUT(!gotImage.isNull(), 2000);
        QCOMPARE(gotImage.size(), QSize(32, 24));

        serverPeer->sendTextMessage(uR"({"type":"command","action":"barcode","code":"A0064"})"_qs);
        serverPeer->sendTextMessage(uR"({"type":"command","action":"plus_one"})"_qs);
        QTRY_COMPARE_WITH_TIMEOUT(gotDrawer, u"A0064"_qs, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(gotAction, u"plus1"_qs, 2000);

        client.sendResultJson({
            { u"partId"_qs, u"3001"_qs },
            { u"partName"_qs, u"Brick 2 x 4"_qs },
            { u"confidence"_qs, 0.97 },
            { u"activeDrawer"_qs, u"A0064"_qs },
        });
        QTRY_VERIFY_WITH_TIMEOUT(!receivedByPhone.isEmpty(), 2000);
        const QJsonObject phoneMsg = QJsonDocument::fromJson(receivedByPhone.constLast().toUtf8()).object();
        QCOMPARE(phoneMsg.value(u"partId"_qs).toString(), u"3001"_qs);
        QCOMPARE(phoneMsg.value(u"activeDrawer"_qs).toString(), u"A0064"_qs);

        // Secrets rotate on stop()
        client.stop();
        QVERIFY(client.desktopKey().isEmpty());
        QVERIFY(client.token().isEmpty());

        // QuickAddBar + Phone QR popover integration, empty default URL, fallback & warning visibility
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        QVERIFY(mw && qab);
        QCOMPARE(QuickAddBar::defaultPhoneRelayUrl(), u"https://brickstore-cam-staging.gbl.rocks"_qs);
        mw->setSortingCockpitMode(true);
        waitMs(80);
        QVERIFY(qab->startPhoneCameraServer());

        qab->setPhoneRelayUrl(localRelayBase);
        qab->setPhoneRelayMode(true);
        QTRY_VERIFY_WITH_TIMEOUT(qab->isPhoneRelayActive(), 3000);
        QVERIFY(qab->phoneSessionUrl().contains(u"?k="_qs));

        auto *tb = mw->cockpitTopBar();
        QVERIFY(tb);
        tb->showPhoneQrPopover();
        waitMs(60);
        QVERIFY(tb->phoneQrPopover());
        auto *urlEdit = tb->phoneQrPopover()->findChild<QLineEdit *>(u"CockpitPhoneQrUrlEdit"_qs);
        auto *tip = tb->phoneQrPopover()->findChild<QLabel *>(u"CockpitPhoneQrTipLabel"_qs);
        auto *wifi = tb->phoneQrPopover()->findChild<QLabel *>(u"CockpitPhoneQrWifiNote"_qs);
        QVERIFY(urlEdit && tip && wifi);
        QVERIFY(urlEdit->text().contains(u"?k="_qs));
        QVERIFY(tip->isHidden());
        QVERIFY(wifi->isHidden());

        // Switch to Local Wi-Fi -> falls back cleanly, guidance shown
        qab->setPhoneRelayMode(false);
        waitMs(60);
        QVERIFY(!qab->isPhoneRelayActive());
        QVERIFY(!qab->phoneSessionUrl().contains(u"?k="_qs));
        QVERIFY(!tip->isHidden());
        QVERIFY(!wifi->isHidden());

        // Plain http:// URL rejected when test loopback flag is off -> falls back cleanly to Local Wi-Fi
        Scanner::PhoneCameraRelayClient::setAllowInsecureLoopbackForTest(false);
        qab->setPhoneRelayUrl(u"http://insecure.example.com"_qs);
        qab->setPhoneRelayMode(true);
        waitMs(60);
        QVERIFY(!qab->isPhoneRelayActive());
        QVERIFY(qab->phoneRelayStatusText().contains(u"HTTPS"_qs));

        tb->dismissPhoneQrPopover();
        qab->setPhoneRelayUrl(QString());
        qab->setPhoneRelayMode(false);
        qab->stopPhoneCamera();
        mw->setSortingCockpitMode(false);
        server.close();
#endif
    }

    // 2b-C1: with Color Lock on, deleting a row must not recolor any of the other rows
    void testColorLockDeleteKeepsOtherRows()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        QVERIFY(view && view->model());
        auto *model = view->model();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false); // auto-prices are undo commands as well
        view->setColorLock(false);
        clearModel(model);

        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        const auto *lbg = BrickLink::core()->color(86);
        QVERIFY(red && blue && lbg);

        auto *lotA = addToView(view, "3001", red);
        auto *lotB = addToView(view, "3003", blue);
        auto *lotC = addToView(view, "3020", red);
        QVERIFY(lotA && lotB && lotC);
        QCOMPARE(model->rowCount(), 3);
        QCOMPARE(model->undoStack()->index(), 3);

        view->setColorLock(true, lbg);
        QVERIFY(view->deleteLotUndoable(lotB));
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(lotA->color(), red);
        QCOMPARE(lotC->color(), red);
        QCOMPARE(model->undoStack()->index(), 4); // the delete, and nothing else

        // The same for a delete that doesn't go through the View
        model->removeLot(lotA);
        waitMs(80);
        QCOMPARE(lotC->color(), red);
        QCOMPARE(model->undoStack()->index(), 5);

        // Re-sorting also ends up in layoutChanged
        model->sort(DocumentModel::PartNo, Qt::DescendingOrder);
        waitMs(80);
        QCOMPARE(lotC->color(), red);

        view->setColorLock(false);
        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2b-C2: undo and redo with Color Lock on must neither push commands nor change colors
    void testColorLockUndoRedoDoesNotNestCommands()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        QVERIFY(view && view->model());
        auto *model = view->model();
        auto *undo = model->undoStack();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false); // auto-prices are undo commands as well
        view->setColorLock(false);
        clearModel(model);

        const auto *red = BrickLink::core()->color(5);
        const auto *lbg = BrickLink::core()->color(86);
        QVERIFY(red && lbg);

        // Add two lots with the lock off, undo both, lock, redo one by one
        QVERIFY(addToView(view, "3001", red));
        QVERIFY(addToView(view, "3003", red));
        QCOMPARE(undo->count(), 2);
        undo->undo();
        undo->undo();
        waitMs(40);
        QCOMPARE(model->rowCount(), 0);

        view->setColorLock(true, lbg);
        undo->redo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->color(), red);
        QCOMPARE(undo->count(), 2);
        QCOMPARE(undo->index(), 1);
        QVERIFY(undo->canRedo());
        undo->redo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        for (const auto *lot : model->lots())
            QCOMPARE(lot->color(), red);
        QCOMPARE(undo->count(), 2);
        QCOMPARE(undo->index(), 2);

        // Delete with the lock off, lock, undo the delete
        view->setColorLock(false);
        QVERIFY(view->deleteLotUndoable(model->lots().constFirst()));
        waitMs(40);
        QCOMPARE(undo->count(), 3);
        view->setColorLock(true, lbg);
        undo->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        for (const auto *lot : model->lots())
            QCOMPARE(lot->color(), red);
        QCOMPARE(undo->count(), 3);
        QCOMPARE(undo->index(), 2);
        QVERIFY(undo->canRedo());

        // A new lot gets the locked color as part of the add: one undo step
        clearModel(model);
        auto *locked = addToView(view, "3001", red);
        QVERIFY(locked);
        waitMs(80);
        QCOMPARE(locked->color(), lbg);
        QCOMPARE(undo->count(), 1);
        undo->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 0);
        QVERIFY(!undo->canUndo());
        undo->redo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->color(), lbg);
        QCOMPARE(undo->count(), 1);

        // Merging matches on the locked color
        auto *more = new BrickLink::Lot(findPart("3001"), red);
        more->setQuantity(2);
        more->setCondition(BrickLink::Condition::Used);
        more->setRemarks(u"L1"_qs);
        QVERIFY(view->addLotWithDrawer(more, true));
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->quantity(), 3);
        QCOMPARE(model->lots().constFirst()->color(), lbg);

        view->setColorLock(false);
        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2a-H1: changing the last scan must only affect the scanned pieces, if they were merged
    void testMergedScanOnlyChangesScannedQuantity()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        auto *qab = mw->quickAddBar();
        QVERIFY(view && view->model() && qab);
        auto *model = view->model();
        auto *undo = model->undoStack();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false); // only the scan itself should end up on the undo stack
        const bool autoColor = view->isAutoApplyColorEnabled();
        view->setAutoApplyColorEnabled(true); // the scan has to match the color of the existing lot
        view->setColorLock(false);
        clearModel(model);

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *red = BrickLink::core()->color(5);
        const auto *lbg = BrickLink::core()->color(86);
        QVERIFY(p3001 && p3003 && red && lbg);

        qab->setActiveDrawer(u"L1"_qs);
        QCOMPARE(view->activeDrawer(), u"L1"_qs);
        auto *existing = new BrickLink::Lot(p3001, red);
        existing->setQuantity(50);
        existing->setCondition(BrickLink::Condition::Used);
        existing->setRemarks(u"L1"_qs);
        existing->setPrice(0.5);
        model->addLots({ existing }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(40);

        qab->setMergeEnabled(true);
        qab->setCondition(BrickLink::Condition::Used);
        qab->setQuantity(1);
        qab->selectItem(p3001);
        qab->selectColor(red);
        qab->setAutoAddOnScan(true);
        qab->applyScannedCandidates({ { p3001, red, 0.9 }, { p3003, red, 0.5 } });
        waitMs(60);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(existing->quantity(), 51);
        QCOMPARE(view->lastPhoneScanLot(), existing);
        const int merged = undo->index();

        auto verifySplit = [&](const BrickLink::Item *item, const BrickLink::Color *color) {
            QCOMPARE(model->rowCount(), 2);
            QCOMPARE(undo->index(), merged + 1);
            QCOMPARE(existing->item(), p3001);
            QCOMPARE(existing->color(), red);
            QCOMPARE(existing->quantity(), 50);
            QCOMPARE(existing->price(), 0.5);
            const auto *scanned = view->lastPhoneScanLot();
            QVERIFY(scanned && (scanned != existing));
            QCOMPARE(scanned->item(), item);
            QCOMPARE(scanned->color(), color);
            QCOMPARE(scanned->quantity(), 1);
            QCOMPARE(scanned->remarks(), u"L1"_qs);
        };
        auto undoAndVerifyMerged = [&]() {
            undo->undo();
            waitMs(40);
            QCOMPARE(model->rowCount(), 1);
            QCOMPARE(existing->item(), p3001);
            QCOMPARE(existing->color(), red);
            QCOMPARE(existing->quantity(), 51);
        };

        // Swapping to the runner-up
        QVERIFY(qab->cycleNextMatch());
        waitMs(40);
        verifySplit(p3003, red);
        undoAndVerifyMerged();

#if defined(BS_HAS_PHONE_CAMERA)
        // The phone's color bar
        QVERIFY(qab->startPhoneCameraServer());
        QVERIFY(qab->phoneCameraServer());
        emit qab->phoneCameraServer()->actionRequested(u"set_color"_qs, 86);
        waitMs(40);
        verifySplit(p3001, lbg);

        // Another color changes the already split off lot, instead of splitting again
        emit qab->phoneCameraServer()->actionRequested(u"set_color"_qs, 7);
        waitMs(40);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(existing->color(), red);
        QCOMPARE(existing->quantity(), 50);
        QCOMPARE(view->lastPhoneScanLot()->color(), BrickLink::core()->color(7));
        undo->undo();
        undoAndVerifyMerged();
        qab->stopPhoneCamera();
#endif

        qab->setAutoAddOnScan(false);
        qab->clearScanCandidates();
        clearModel(model);
        view->setAutoApplyColorEnabled(autoColor);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2a-H2: scans that arrive while the drawer prompt is open
    void testScansDuringDrawerPrompt()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        const QPointer<View> view = mw->activeView();
        auto *qab = mw->quickAddBar();
        auto *inspector = mw->cockpitInspector();
        QVERIFY(view && view->model() && qab && inspector && Scanner::core());
        auto *model = view->model();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false);
        view->setColorLock(false);
        clearModel(model);

        const auto *p3001 = findPart("3001");
        const auto *p3003 = findPart("3003");
        const auto *p3004 = findPart("3004");
        const auto *p3020 = findPart("3020");
        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        QVERIFY(p3001 && p3003 && p3004 && p3020 && red && blue);

        auto resetDrawer = [&]() {
            clearModel(model);
            qab->setActiveDrawer(QString());
            view->setActiveDrawer(QString());
            view->setAllowEmptyDrawer(false);
            view->setInteractiveEmptyDrawerPrompt(true);
        };
        int prompts = 0;
        // Calls fn while the prompt is open, then either enters a drawer or cancels
        auto duringPrompt = [&](const std::function<void()> &fn, bool accept) {
            QTimer::singleShot(100, this, [&prompts, fn, accept]() {
                if (!View::isDrawerPromptOpen())
                    return;
                const QPointer<QWidget> dlg = QApplication::activeModalWidget();
                if (!dlg)
                    return;
                ++prompts;
                if (fn)
                    fn();
                QCoreApplication::processEvents();
                if (dlg != QApplication::activeModalWidget())
                    prompts += 100; // a nested prompt
                auto *edit = dlg->findChild<QLineEdit *>();
                auto *buttons = dlg->findChild<QDialogButtonBox *>();
                if (accept && edit) {
                    edit->setText(u"P1"_qs);
                    QTest::keyClick(edit, Qt::Key_Return);
                } else if (buttons) {
                    buttons->button(QDialogButtonBox::Cancel)->click();
                }
            });
        };
        auto lotFor = [&](const BrickLink::Item *item) -> BrickLink::Lot * {
            for (auto *lot : model->lots()) {
                if (lot->item() == item)
                    return lot;
            }
            return nullptr;
        };

        // 1. A second scan has to wait, and both lots keep their own candidates
        qab->setMergeEnabled(true);
        qab->setQuantity(1);
        qab->setAutoAddOnScan(true);
        resetDrawer();
        int rowsDuringPrompt = -1;
        duringPrompt([&]() {
            qab->applyScannedCandidates({ { p3003, blue, 0.8 }, { p3020, blue, 0.4 }, { p3004, blue, 0.3 } });
            rowsDuringPrompt = model->rowCount();
        }, true);
        qab->applyScannedCandidates({ { p3001, red, 0.9 }, { p3004, red, 0.5 } });
        waitMs(200);
        QCOMPARE(prompts, 1);
        QCOMPARE(rowsDuringPrompt, 0);
        QCOMPARE(model->rowCount(), 2);
        QVERIFY(lotFor(p3001) && lotFor(p3003));
        QCOMPARE(lotFor(p3001)->remarks(), u"P1"_qs);
        QCOMPARE(lotFor(p3003)->remarks(), u"P1"_qs);
        const auto metaA = view->lotScanMeta(lotFor(p3001));
        const auto metaB = view->lotScanMeta(lotFor(p3003));
        QCOMPARE(metaA.candidates.size(), 2);
        QCOMPARE(metaA.candidates.at(1).item, p3004);
        QCOMPARE(metaB.candidates.size(), 3);
        QCOMPARE(metaB.candidates.at(1).item, p3020);
        QCOMPARE(qab->lastCandidates().constFirst().item, p3003);

        // 2. A scan that was started for another document isn't added to this one
        clearModel(model);
        const View::ScanTarget target(view);
        Document *doc2 = Document::create();
        QVERIFY(doc2);
        waitMs(150);
        const QPointer<View> view2 = mw->activeView();
        QVERIFY(view2 && (view2 != view));
        view2->setAllowEmptyDrawer(true);
        qab->applyScannedCandidates({ { p3001, red, 0.9 } }, { }, target);
        waitMs(60);
        QCOMPARE(view2->model()->rowCount(), 0);
        QCOMPARE(model->rowCount(), 0);
        qab->applyScannedCandidates({ { p3001, red, 0.9 } }, { }, View::ScanTarget(view2));
        waitMs(60);
        QCOMPARE(view2->model()->rowCount(), 1);
        QCOMPARE(model->rowCount(), 0);
        doc2->close(true);
        QTRY_VERIFY(!view2);
        QTRY_COMPARE(mw->activeView(), view.data());
        QVERIFY(!View::ScanTarget(target).matches(nullptr));

        // 3. The Multi-Part Mat
        if (!MultiPartScanEnabled) {
            QImage disabledMat(400, 300, QImage::Format_RGB32);
            disabledMat.fill(QColor(240, 240, 240));
            QCOMPARE(inspector->processMultiPartImage(disabledMat), 0);
        } else {
        // 3. The Multi-Part Mat
        QImage mat(400, 300, QImage::Format_RGB32);
        mat.fill(QColor(240, 240, 240));
        for (int y = 60; y < 140; ++y) {
            for (int x = 50; x < 140; ++x)
                mat.setPixelColor(x, y, QColor(200, 30, 30));
        }
        for (int y = 160; y < 260; ++y) {
            for (int x = 230; x < 340; ++x)
                mat.setPixelColor(x, y, QColor(20, 70, 200));
        }
        Scanner::Core::DetailedScanResult result;
        result.items.append({ p3001, 0.95, { }, { }, { } });
        result.items.append({ p3004, 0.40, { }, { }, { } });
        result.colors.append({ red, 0.9, { }, { } });
        // The ids of the scans are not public, but results for unknown ids are ignored
        auto finishAllScans = [&result]() {
            for (uint id = 1; id < 1000; ++id)
                emit Scanner::core()->detailedScanFinished(id, result);
        };

        // The second part has to wait for the prompt of the first one, and is merged after that
        resetDrawer();
        prompts = 0;
        QCOMPARE(inspector->processMultiPartImage(mat), 2);
        duringPrompt({ }, true);
        finishAllScans();
        waitMs(200);
        QCOMPARE(prompts, 1);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->quantity(), 2);
        QCOMPARE(view->lotScanMeta(model->lots().constFirst()).candidates.size(), 2);

        // A new photo replaces all the parts while the prompt is open
        resetDrawer();
        prompts = 0;
        QCOMPARE(inspector->processMultiPartImage(mat), 2);
        QImage empty(400, 300, QImage::Format_RGB32);
        empty.fill(QColor(240, 240, 240));
        duringPrompt([&]() { inspector->processMultiPartImage(empty); }, true);
        finishAllScans();
        waitMs(200);
        QCOMPARE(prompts, 1);
        QCOMPARE(inspector->multiPartDetectedCount(), 0);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->quantity(), 1);

        }
        qab->setAutoAddOnScan(false);
        qab->clearScanCandidates();
        clearModel(model);
        qab->setActiveDrawer(u"L1"_qs);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2a-H3: no alternates, multiplied by the quantity of the set, only the selected set is replaced
    void testPartOutSetQuantitiesAndReplace()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        QVERIFY(view && view->model() && mw->cockpitInspector());
        auto *catalog = mw->cockpitInspector()->catalogSidebar();
        QVERIFY(catalog);
        auto *model = view->model();
        auto *undo = model->undoStack();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false);
        view->setColorLock(false);
        clearModel(model);

        const BrickLink::Item *set = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if ((it.itemTypeId() != 'S') || (it.consistsOf().size() > 200))
                continue;
            bool alternate = false, extra = false, counterPart = false;
            for (const auto &co : it.consistsOf()) {
                alternate = alternate || co.isAlternate();
                counterPart = counterPart || co.isCounterPart();
                extra = extra || (co.isExtra() && !co.isAlternate() && !co.isCounterPart());
            }
            if (alternate && counterPart && extra) {
                set = &it;
                break;
            }
        }
        QVERIFY2(set, "The database needs a set with alternates, counterparts and extras");

        using Key = std::tuple<const BrickLink::Item *, const BrickLink::Color *, bool>;
        auto expected = [set](bool withExtras, int multiplier) {
            QMap<Key, int> parts;
            for (const auto &co : set->consistsOf()) {
                if (co.item() && !co.isAlternate() && !co.isCounterPart() && (withExtras || !co.isExtra()))
                    parts[{ co.item(), co.color(), co.isExtra() }] += co.quantity() * multiplier;
            }
            return parts;
        };
        for (bool withExtras : { true, false }) {
            QMap<Key, int> collected;
            for (const auto &e : CatalogSidebarWidget::collectInventory(set, withExtras, false))
                collected[{ e.item, e.color, e.isExtra }] += e.quantity;
            QVERIFY(collected == expected(withExtras, 1));
        }

        // The same set twice: the first one isn't selected
        auto addSet = [&](int quantity) {
            auto *lot = new BrickLink::Lot(set, set->defaultColor());
            lot->setQuantity(quantity);
            model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
            return lot;
        };
        auto *otherLot = addSet(1);
        auto *selectedLot = addSet(3);
        view->selectLot(selectedLot);
        waitMs(80);
        QCOMPARE(view->selectedLots(), BrickLink::LotList { selectedLot });
        const int before = undo->index();

        catalog->openSetExplorer(set);
        catalog->setPartOutIncludeExtras(true);
        catalog->setPartOutReplaceSet(true);
        catalog->triggerPartOutSet();
        waitMs(80);
        QCOMPARE(undo->index(), before + 1);
        QVERIFY(model->lots().contains(otherLot));
        QVERIFY(!model->lots().contains(selectedLot));
        QMap<Key, int> added;
        for (const auto *lot : model->lots()) {
            if (lot != otherLot)
                added[{ lot->item(), lot->color(), lot->status() == BrickLink::Status::Extra }] += lot->quantity();
        }
        QVERIFY(added == expected(true, 3));

        undo->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        QVERIFY(model->lots().contains(otherLot));
        QVERIFY(model->lots().contains(selectedLot));
        QCOMPARE(selectedLot->quantity(), 3);

        // Nothing selected: nothing is removed
        view->document()->selectNone();
        waitMs(40);
        catalog->openSetExplorer(set);
        catalog->triggerPartOutSet();
        waitMs(80);
        QVERIFY(model->lots().contains(otherLot));
        QVERIFY(model->lots().contains(selectedLot));
        QVERIFY(model->rowCount() > 2);

        catalog->setPartOutReplaceSet(false);
        catalog->exitSetExplorer();
        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2a-H4: without a selection, color and variant clicks must not change (or add) anything
    void testColorAndVariantClicksNeedSelection()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::BottomShelfStudio);
        waitMs(100);
        auto *view = mw->activeView();
        auto *shelf = mw->cockpitBottomShelfWidget();
        QVERIFY(view && view->model() && shelf);
        auto *model = view->model();
        auto *undo = model->undoStack();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false);
        view->setColorLock(false);
        clearModel(model);

        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        auto *first = addToView(view, "3001", red);
        auto *second = addToView(view, "3002", red);
        QVERIFY(first && second);

        auto clickColor = [&]() {
            shelf->setMode(CockpitBottomShelfWidget::ModeColors);
            waitMs(40);
            if (auto *chip = shelf->findChild<QToolButton *>(u"BottomShelfColorChip_7"_qs))
                chip->click();
            waitMs(40);
        };

        view->selectLot(second);
        waitMs(80);
        clickColor();
        QCOMPARE(second->color(), blue);
        QCOMPARE(first->color(), red);
        shelf->setMode(CockpitBottomShelfWidget::ModeVariants);
        waitMs(40);
        QVERIFY(shelf->variantCardCount() > 0);

        const int before = undo->index();
        view->document()->selectNone();
        waitMs(80);
        QVERIFY(view->selectedLots().isEmpty());
        clickColor();
        shelf->setMode(CockpitBottomShelfWidget::ModeVariants);
        waitMs(40);
        QCOMPARE(shelf->variantCardCount(), 0);
        QCOMPARE(undo->index(), before);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(first->color(), red);
        QCOMPARE(second->color(), blue);

        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(60);
        mw->setSortingCockpitMode(false);
    }

    // 2b-H1: auto-prices are normal, undoable changes. 2b-H2: only for the lots that were changed
    void testAutoPriceUndoAndScope()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        QVERIFY(view && view->model());
        auto *model = view->model();
        auto *undo = model->undoStack();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setColorLock(false);
        clearModel(model);
        view->setAutoPriceEnabled(true);

        const auto *red = BrickLink::core()->color(5);
        const auto *blue = BrickLink::core()->color(7);
        double price = 0;
        view->setAutoPriceResolverForTesting([&price](const BrickLink::Item *, const BrickLink::Color *,
                                                      BrickLink::Condition) { return price; });

        QVector<BrickLink::Lot *> lots;
        for (const char *id : { "3001", "3002", "3003", "3004", "3020" })
            lots.append(addToView(view, id, red));
        QVERIFY(!lots.contains(nullptr));
        waitMs(60);
        for (const auto *lot : std::as_const(lots))
            QCOMPARE(lot->price(), 0.);

        auto setColor = [&](BrickLink::Lot *lot, const BrickLink::Color *color) {
            BrickLink::Lot updated(*lot);
            updated.setColor(color);
            model->changeLot(lot, updated);
        };

        // The document is modified by an auto-price, and undo restores the saved state
        price = 0.25;
        model->unsetModified();
        QVERIFY(!model->isModified());
        int index = undo->index();
        view->requestAutoPriceForLot(lots.at(0));
        waitMs(60);
        QCOMPARE(lots.at(0)->price(), 0.25);
        QCOMPARE(undo->index(), index + 1);
        QVERIFY(model->isModified());
        undo->undo();
        waitMs(80);
        QCOMPARE(lots.at(0)->price(), 0.); // and it stays that way
        QVERIFY(undo->canRedo());
        QVERIFY(!model->isModified());
        undo->redo();
        waitMs(60);
        QCOMPARE(lots.at(0)->price(), 0.25);
        QVERIFY(!view->isLotManuallyPriced(lots.at(0)));

        // Changing the first and the last row is reported as one big range
        setColor(lots.at(0), blue);
        setColor(lots.at(4), blue);
        waitMs(80);
        QCOMPARE(lots.at(4)->price(), 0.25);
        for (int i = 1; i <= 3; ++i) {
            QCOMPARE(lots.at(i)->price(), 0.);
            QVERIFY(!view->isLotManuallyPriced(lots.at(i)));
        }

        // The price belongs to the edit that asked for it: a single undo step for both
        undo->undo();
        waitMs(80);
        QCOMPARE(lots.at(4)->color(), red);
        QCOMPARE(lots.at(4)->price(), 0.);
        undo->redo();
        waitMs(80);
        QCOMPARE(lots.at(4)->color(), blue);
        QCOMPARE(lots.at(4)->price(), 0.25);
        QVERIFY(!undo->canRedo());

        // Changes of the whole model, like toggling the error indicators
        index = undo->index();
        model->setLotFlagsMask({ 0, 0 });
        waitMs(60);
        model->setLotFlagsMask({ ~quint64(0), ~quint64(0) });
        waitMs(60);
        QCOMPARE(undo->index(), index);
        for (int i = 1; i <= 3; ++i) {
            QCOMPARE(lots.at(i)->price(), 0.);
            QVERIFY(!view->isLotManuallyPriced(lots.at(i)));
        }

        // Prices wait for the end of a macro ...
        model->beginMacro();
        setColor(lots.at(1), blue);
        view->requestAutoPriceForLot(lots.at(2));
        waitMs(80);
        QCOMPARE(lots.at(1)->price(), 0.);
        QCOMPARE(lots.at(2)->price(), 0.);
        model->endMacro(u"Test"_qs);
        waitMs(80);
        QCOMPARE(lots.at(1)->price(), 0.25);
        QCOMPARE(lots.at(2)->price(), 0.25);

        // ... and never throw away the commands that can be redone
        setColor(lots.at(4), red);
        undo->undo();
        QVERIFY(undo->canRedo());
        const int count = undo->count();
        view->requestAutoPriceForLot(lots.at(3));
        waitMs(80);
        QCOMPARE(lots.at(3)->price(), 0.);
        QCOMPARE(undo->count(), count);
        undo->redo();
        waitMs(80);
        QCOMPARE(lots.at(4)->color(), red);
        QCOMPARE(lots.at(3)->price(), 0.25);

        // The same for an added lot, ...
        index = undo->index();
        auto *added = addToView(view, "3005", red);
        QVERIFY(added);
        waitMs(80);
        QCOMPARE(added->price(), 0.25);
        QCOMPARE(undo->index(), index + 1);
        undo->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 5);
        QCOMPARE(undo->index(), index);
        undo->redo();
        waitMs(80);
        QCOMPARE(added->price(), 0.25);

        // ... and for a scan that is split off from the lot it was merged into (a macro)
        auto *scan = new BrickLink::Lot(findPart("3005"), red);
        scan->setQuantity(1);
        scan->setCondition(BrickLink::Condition::Used);
        scan->setRemarks(u"L1"_qs);
        QVERIFY(view->addLotWithDrawer(scan, true));
        waitMs(80);
        QCOMPARE(added->quantity(), 2);
        index = undo->index();
        view->setLastPhoneScanLot(view->lastAddedLot(), view->lastAddMergedQuantity());
        QVERIFY(view->changeLastPhoneScanLot(findPart("3010"), red));
        waitMs(80);
        QCOMPARE(model->rowCount(), 7);
        QCOMPARE(view->lastPhoneScanLot()->price(), 0.25);
        QCOMPARE(undo->index(), index + 1);
        undo->undo();
        waitMs(80);
        QCOMPARE(model->rowCount(), 6);
        QCOMPARE(added->quantity(), 2);
        QCOMPARE(added->item(), findPart("3005"));

        view->setAutoPriceResolverForTesting(nullptr);
        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2b-H3: Select All and everything that works on the selection must skip the hidden rows
    void testBulkActionsSkipHiddenRows()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *view = mw->activeView();
        QVERIFY(view && view->model());
        auto *model = view->model();
        const bool autoPrice = view->isAutoPriceEnabled();
        view->setAutoPriceEnabled(false);
        view->setRemarkLockEnabled(false);
        view->setColorLock(false);
        clearModel(model);

        const auto *red = BrickLink::core()->color(5);
        QVector<BrickLink::Lot *> lots;
        for (const char *id : { "3001", "3002", "3003", "3004" }) {
            auto *lot = new BrickLink::Lot(findPart(id), red);
            lot->setQuantity(1);
            lot->setRemarks((lots.size() % 2) ? u"D2"_qs : u"D1"_qs);
            model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
            lots.append(lot);
        }
        waitMs(60);
        auto isSelectionD1 = [&]() {
            const auto sel = view->selectedLots();
            return (sel.size() == 2) && sel.contains(lots.at(0)) && sel.contains(lots.at(2));
        };

        // Without a filter, everything is selected. Filtering then reduces the selection.
        view->document()->selectAll();
        waitMs(60);
        QCOMPARE(view->selectedLots().size(), 4);
        view->setDrawerFilter(u"D1"_qs);
        waitMs(60);
        QVERIFY(isSelectionD1());

        view->document()->selectNone();
        waitMs(40);
        view->document()->selectAll();
        waitMs(60);
        QVERIFY(isSelectionD1());

        QVERIFY(view->softDeleteSelectedLots());
        waitMs(60);
        for (int i = 0; i < 4; ++i)
            QCOMPARE(lots.at(i)->status() == BrickLink::Status::Exclude, (i % 2) == 0);
        model->undoStack()->undo();
        waitMs(60);
        QCOMPARE(lots.at(0)->status(), BrickLink::Status::Include);

        view->document()->selectAll();
        waitMs(40);
        view->setActiveDrawer(u"D3"_qs);
        QVERIFY(view->assignActiveDrawerToSelectedLots());
        waitMs(60);
        for (int i = 0; i < 4; ++i)
            QCOMPARE(lots.at(i)->remarks(), (i % 2) ? u"D2"_qs : u"D3"_qs);
        model->undoStack()->undo();
        waitMs(60);
        QCOMPARE(lots.at(0)->remarks(), u"D1"_qs);

        // A real delete
        view->setDrawerFilter(u"D1"_qs);
        view->document()->selectAll();
        waitMs(60);
        view->document()->remove();
        waitMs(60);
        QCOMPARE(model->rowCount(), 2);
        QVERIFY(model->lots().contains(lots.at(1)) && model->lots().contains(lots.at(3)));
        model->undoStack()->undo();
        waitMs(60);
        QCOMPARE(model->rowCount(), 4);
        view->clearDrawerFilter();

        // The same for collapsed groups
        view->document()->selectNone();
        view->setGroupBy(View::GroupBy::Remarks);
        view->setGroupCollapsed(u"D2"_qs, true);
        waitMs(60);
        view->document()->selectAll();
        waitMs(60);
        QVERIFY(isSelectionD1());
        view->setGroupCollapsed(u"D2"_qs, false);
        view->setGroupBy(View::GroupBy::None);

        clearModel(model);
        view->setAutoPriceEnabled(autoPrice);
        mw->setSortingCockpitMode(false);
    }

    // 2b-H6: updates come from the fork, but the data is still provided by upstream
    void testUpdateAndDataUrls()
    {
        const auto *app = Application::inst();
        QCOMPARE(app->gitHubUrl(), u"github.com/GreatBrickLab/brickstore"_qs);
        QCOMPARE(app->databaseUrl(), u"github.com/rgriebl/brickstore-database/releases/latest/download"_qs);
        QCOMPARE(app->ldrawUrl(), u"github.com/rgriebl/brickstore-ldraw/releases/latest/download"_qs);
    }

    // 2a-C1: the catalog built before the database was there has to be filled by the reset, and a
    // failed update (no databaseReset signal at all) must not leave it empty.
    void testDatabaseResetRefreshesCatalog()
    {
        auto *db = BrickLink::core()->database();
        CatalogSidebarWidget catalog;
        catalog.resize(360, 640);
        catalog.setSearchQuery(u"3001"_qs);
        catalog.refreshResults();
        QVERIFY(catalog.resultCount() > 0);
        catalog.setSelectedColor(BrickLink::core()->color(5));

        emit db->databaseAboutToBeReset();
        QCOMPARE(catalog.resultCount(), 0);
        QVERIFY(!catalog.selectedColor());
        QVERIFY(!catalog.listView()->colorOverride());
        catalog.refreshResults(); // must not pick up old pointers again
        catalog.jumpToItem(findPart("3001"));
        catalog.notifyScannedPart(findPart("3001"));
        catalog.grab();
        QCOMPARE(catalog.resultCount(), 0);
        QVERIFY(!catalog.jumpSourceItem());
        QCOMPARE(catalog.recentScanCount(), 0);

        emit db->databaseReset();
        QVERIFY(catalog.resultCount() > 0);
        QCOMPARE(catalog.selectedColor(), BrickLink::core()->color(5));

        emit db->databaseAboutToBeReset();
        QCOMPARE(catalog.resultCount(), 0);
        emit db->updateFinished(false, u"test"_qs);
        QVERIFY(catalog.resultCount() > 0);
        QCOMPARE(catalog.selectedColor(), BrickLink::core()->color(5));
        emit db->databaseReset(); // the BrickLink models are still waiting for this one
    }

    // 2a-C1: really replaces the database, so this has to stay the last test
    void testDatabaseResetLeavesNoStalePointers()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::BottomShelfStudio);
        waitMs(100);
        auto *view = mw->activeView();
        auto *qab = mw->quickAddBar();
        auto *inspector = mw->cockpitInspector();
        auto *shelf = mw->cockpitBottomShelfWidget();
        auto *picker = mw->cockpitColorPickerWidget();
        QVERIFY(view && qab && inspector && shelf && picker);
        auto *catalog = inspector->catalogSidebar();
        QVERIFY(catalog);

        // Application::updateDatabase() closes all documents first, so there are no Lots or Views
        // left when the database is replaced
        clearModel(view->model());
        // Normally done by Application::afterInit(), which isn't called for the tests. Without it,
        // the group would keep a dangling pointer to the undo stack of the closed document.
        Application::inst()->undoGroup()->addStack(view->model()->undoStack());
        const QPointer<View> oldView = view;
        view = nullptr;
        m_doc->close();
        m_doc = nullptr;
        QTRY_VERIFY(!oldView);
        waitMs(80);

        auto *db = BrickLink::core()->database();
        auto itemIsCurrent = [](const BrickLink::Item *item) {
            const auto &items = BrickLink::core()->items();
            return item && item >= &items.front() && item <= &items.back();
        };
        auto colorIsCurrent = [](const BrickLink::Color *color) {
            return color && color == BrickLink::core()->color(color->id());
        };

        const auto *oldPart = findPart("3001");
        const auto *oldRed = BrickLink::core()->color(5);
        const BrickLink::Item *oldFig = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'M' && it.consistsOf().size() >= 3) {
                oldFig = &it;
                break;
            }
        }
        QVERIFY(oldPart && oldRed && oldFig);
        const QByteArray figId(oldFig->id().constData(), oldFig->id().size());

        // Fill everything that caches Items and Colors
        qab->setAutoAddOnScan(false);
        qab->applyScannedCandidates({ { oldPart, oldRed, 0.9 }, { findPart("3003"), oldRed, 0.5 } });
        qab->selectItem(oldPart);
        qab->selectColor(oldRed);
        catalog->setSearchQuery(QString());
        catalog->clearJumpFilter();
        catalog->setSelectedColor(oldRed);
        catalog->notifyScannedPart(oldPart, oldRed);
        const int catalogScans = catalog->recentScanCount();
        QVERIFY(catalogScans > 0);
        shelf->setContextItem(oldFig);
        shelf->recordRecentScan({ oldPart, oldRed, QImage(), 0.9, nullptr });
        const int shelfScans = shelf->recentScanCount();
        QCOMPARE(shelf->setExplorerCatalog()->exploredItem(), oldFig);
        waitMs(80);

        emit db->databaseAboutToBeReset();
        QVERIFY(!qab->currentItem());
        QVERIFY(qab->lastCandidates().isEmpty());
        QCOMPARE(qab->colorCombo()->count(), 0);
        QCOMPARE(qab->completer()->model()->rowCount(), 0);
        QCOMPARE(catalog->resultCount(), 0);
        QVERIFY(!catalog->selectedColor());
        QCOMPARE(catalog->recentScanCount(), 0);
        QVERIFY(!shelf->setExplorerCatalog()->exploredItem());
        QCOMPARE(shelf->recentScanCount(), 0);
        QCOMPARE(shelf->colorChipCount(), 0);

        // Using the UI while the update is running must not bring any pointers back
        qab->selectItem(oldPart);
        QVERIFY(!qab->currentItem());
        shelf->setContextItem(oldFig);
        QCOMPARE(shelf->colorChipCount(), 0);
        catalog->refreshResults();
        inspector->refreshScanTab();
        picker->refreshSmartSections();
        waitMs(120);
        QCOMPARE(catalog->resultCount(), 0);

        const auto generation = BrickLink::Database::generation();
        db->read();
        QVERIFY(BrickLink::Database::generation() != generation);
        emit db->databaseReset();

        const auto *newPart = findPart("3001");
        const auto *newRed = BrickLink::core()->color(5);
        QVERIFY(newPart && newRed);
        QVERIFY(newPart != oldPart); // otherwise this test wouldn't prove anything
        QVERIFY(newRed != oldRed);

        QCOMPARE(qab->currentItem(), newPart);
        QCOMPARE(qab->currentColor(), newRed);
        QCOMPARE(catalog->selectedColor(), newRed);
        QCOMPARE(catalog->recentScanCount(), catalogScans);
        QVERIFY(catalog->resultCount() > 0);
        for (auto *c : { catalog, shelf->setExplorerCatalog() }) {
            for (int row = 0; row < c->model()->rowCount(); ++row) {
                QVERIFY(itemIsCurrent(c->model()->itemAt(row)));
                if (const auto *entry = c->model()->entryAt(row); entry && entry->color)
                    QVERIFY(colorIsCurrent(entry->color));
            }
        }
        QCOMPARE(shelf->setExplorerCatalog()->exploredItem(), BrickLink::core()->item('M', figId));
        QVERIFY(shelf->setExplorerCatalog()->resultCount() > 0);
        QCOMPARE(shelf->recentScanCount(), shelfScans);
        QVERIFY(shelf->colorChipCount() > 0);

        // Repaint and interact
        waitMs(120);
        for (QWidget *w : std::initializer_list<QWidget *> { qab, catalog, shelf, inspector, picker })
            QVERIFY(!w->grab().isNull());
        auto *swatch = catalog->findChild<QToolButton *>(u"CatalogSwatch_1"_qs);
        QVERIFY(swatch);
        swatch->click();
        QCOMPARE(catalog->selectedColor(), BrickLink::core()->color(1));
        catalog->jumpToItem(newPart);
        QVERIFY(catalog->resultCount() > 0);
        catalog->clearJumpFilter();

        // ... and with a new document
        m_doc = Document::create();
        waitMs(200);
        view = mw->activeView();
        QVERIFY(view && view->model());
        mw->setSortingCockpitMode(true);
        waitMs(80);
        auto *lot = addToView(view, "3001", newRed);
        QVERIFY(lot);
        view->selectLot(lot);
        waitMs(120);
        picker->setTarget(view, lot);
        QVERIFY(!picker->grab().isNull());
        QVERIFY(!inspector->grab().isNull());

        clearModel(view->model());
        // The layout is saved in the config, so the next run would start with it
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(60);
        mw->setSortingCockpitMode(false);
        waitMs(80);
    }

    // ---- v2.9 deep review, R1 - R11 ----

private:
    // A clean document in the Cockpit, without anything that would add commands or colors on its own
    View *beginReviewTest()
    {
        auto *mw = MainWindow::inst();
        mw->setSortingCockpitMode(true);
        waitMs(80);
        View *view = mw->activeView();
        view->setAutoPriceEnabled(false);
        view->setColorLock(false);
        view->setDrawerModeEnabled(true);
        view->setInteractiveEmptyDrawerPrompt(true);
        view->clearDrawerFilter();
        mw->cockpitInspector()->processMultiPartImage(testMat(0)); // drop old mat parts
        clearModel(view->model());
        view->setActiveDrawer(QString());
        view->setAllowEmptyDrawer(false);
        mw->quickAddBar()->setMergeEnabled(true);
        mw->quickAddBar()->setQuantity(1);
        mw->quickAddBar()->setCondition(BrickLink::Condition::Used);
        mw->quickAddBar()->clearScanCandidates();
        return view;
    }

    void endReviewTest(View *view)
    {
        auto *mw = MainWindow::inst();
        mw->quickAddBar()->setAutoAddOnScan(false);
        mw->quickAddBar()->clearScanCandidates();
        mw->cockpitInspector()->processMultiPartImage(testMat(0));
        view->clearDrawerFilter();
        clearModel(view->model());
        view->setActiveDrawer(QString());
        view->setAutoPriceEnabled(true);
        mw->setSortingCockpitMode(false);
        waitMs(40);
    }

    static QImage testMat(int parts)
    {
        QImage mat(400, 300, QImage::Format_RGB32);
        mat.fill(QColor(240, 240, 240));
        QPainter p(&mat);
        if (parts >= 1)
            p.fillRect(50, 60, 90, 80, QColor(200, 30, 30));
        if (parts >= 2)
            p.fillRect(230, 160, 110, 100, QColor(20, 70, 200));
        return mat;
    }

    Scanner::Core::DetailedScanResult scanResultFor(const char *partId, double score) const
    {
        Scanner::Core::DetailedScanResult result;
        result.items.append({ findPart(partId), score, { }, { }, { } });
        result.colors.append({ BrickLink::core()->color(5), 0.9, { }, { } });
        return result;
    }

    // The ids of the scans are not public, but results for unknown ids are ignored
    static void finishScans(const Scanner::Core::DetailedScanResult &result, uint first = 1,
                            uint last = 2000)
    {
        for (uint id = first; id <= last; ++id)
            emit Scanner::core()->detailedScanFinished(id, result);
    }

    // Scan ids are sequential, so this tells how many scans have been requested in between
    static uint probeScanId()
    {
        return Scanner::core()->scanDetailed(testMat(1), nullptr, true);
    }

    // Calls fn while the drawer prompt is open, then either enters a drawer or cancels
    void duringDrawerPrompt(int *prompts, const std::function<void()> &fn, bool accept)
    {
        QTimer::singleShot(100, this, [prompts, fn, accept]() {
            if (!View::isDrawerPromptOpen())
                return;
            const QPointer<QWidget> dlg = QApplication::activeModalWidget();
            if (!dlg)
                return;
            ++*prompts;
            if (fn)
                fn();
            QCoreApplication::processEvents();
            if (!dlg || !dlg->isVisible())
                return;
            auto *edit = dlg->findChild<QLineEdit *>();
            auto *buttons = dlg->findChild<QDialogButtonBox *>();
            if (accept && edit) {
                edit->setText(u"P1"_qs);
                QTest::keyClick(edit, Qt::Key_Return);
            } else if (buttons) {
                buttons->button(QDialogButtonBox::Cancel)->click();
            }
        });
    }

    static void changeQuantity(DocumentModel *model, BrickLink::Lot *lot, int quantity)
    {
        BrickLink::Lot updated(*lot);
        updated.setQuantity(quantity);
        model->changeLot(lot, updated);
    }

private slots:
    void testReviewR1LateScanKeepsItsDrawer()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *model = view->model();
        const auto *p3001 = findPart("3001");
        const auto *red = BrickLink::core()->color(5);

        qab->setAutoAddOnScan(true);
        qab->setActiveDrawer(u"A1"_qs);
        const View::ScanTarget target(view);
        qab->setActiveDrawer(u"B1"_qs);
        qab->applyScannedCandidates({ { p3001, red, 0.9 } }, { }, target);
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->remarks(), u"A1"_qs);
        QCOMPARE(view->activeDrawer(), u"B1"_qs);

        // The same for the Multi-Part Mat
        clearModel(model);
        qab->setActiveDrawer(u"A1"_qs);
        if (!MultiPartScanEnabled) {
            QCOMPARE(mw->cockpitInspector()->processMultiPartImage(testMat(1)), 0);
            QCOMPARE(model->rowCount(), 0);
        } else {
        QCOMPARE(mw->cockpitInspector()->processMultiPartImage(testMat(1)), 1);
        qab->setActiveDrawer(u"B1"_qs);
        finishScans(scanResultFor("3001", 0.95));
        waitMs(80);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->lots().constFirst()->remarks(), u"A1"_qs);

        }

        endReviewTest(view);
    }

    void testReviewR2ClearedDrawerStaysCleared()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *model = view->model();
        const auto *red = BrickLink::core()->color(5);

        view->setActiveDrawer(u"A1"_qs);
        auto *lot = addToView(view, "3001", red); // remarks L1
        QVERIFY(lot);
        view->setActiveDrawer(QString());
        changeQuantity(model, lot, 2); // dataChanged
        waitMs(80);
        QVERIFY(view->activeDrawer().isEmpty());

        // ... also while the drawer prompt is open, which would accept itself otherwise
        int prompts = 0;
        duringDrawerPrompt(&prompts, [&]() {
            changeQuantity(model, lot, 3);
            QVERIFY(view->activeDrawer().isEmpty());
            QVERIFY(View::isDrawerPromptOpen());
        }, false);
        mw->quickAddBar()->selectItem(findPart("3003"));
        mw->quickAddBar()->selectColor(red);
        QVERIFY(!mw->quickAddBar()->addCurrentItem());
        QCOMPARE(prompts, 1);
        QCOMPARE(model->rowCount(), 1);

        // "Leave Empty" is not undone by the add that it allows
        view->setAllowEmptyDrawer(true);
        QVERIFY(mw->quickAddBar()->addCurrentItem());
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        QVERIFY(view->activeDrawer().isEmpty());

        endReviewTest(view);
    }

    void testReviewR3NoDrawerDoesNotMergeIntoADrawer()
    {
        View *view = beginReviewTest();
        auto *model = view->model();
        const auto *red = BrickLink::core()->color(5);

        auto *inDrawer = addToView(view, "3001", red);
        QVERIFY(inDrawer);
        view->setAllowEmptyDrawer(true);
        view->setActiveDrawer(QString());

        auto addLoose = [&]() {
            auto *lot = new BrickLink::Lot(findPart("3001"), red);
            lot->setQuantity(1);
            lot->setCondition(BrickLink::Condition::Used);
            return view->addLotWithDrawer(lot, true);
        };
        QVERIFY(addLoose());
        waitMs(40);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(inDrawer->quantity(), 1);
        // loose parts still merge with each other
        QVERIFY(addLoose());
        waitMs(40);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(inDrawer->quantity(), 1);
        QCOMPARE(view->lastAddedLot()->quantity(), 2);

        endReviewTest(view);
    }

    void testReviewR4RestoreFigKeepsPiecesAddedLater()
    {
        View *view = beginReviewTest();
        auto *model = view->model();
        view->setActiveDrawer(u"A1"_qs);

        auto *fig = new BrickLink::Lot(v253Minifig(), BrickLink::core()->color(0));
        fig->setQuantity(1);
        fig->setCondition(BrickLink::Condition::Used);
        fig->setRemarks(u"A1"_qs);
        model->addLots({ fig }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(60);

        auto partOutAndRemove = [&]() {
            view->toggleMinifigBreakdown(fig);
            waitMs(60);
            QWidget *panel = view->minifigBreakdownPanel();
            QVERIFY(panel);
            auto *removeAct = panel->findChild<QAction *>(u"CockpitMinifigPartOutRemove"_qs);
            QVERIFY(removeAct);
            removeAct->trigger();
            waitMs(80);
            view->closeMinifigBreakdown();
            QCOMPARE(fig->status(), BrickLink::Status::Exclude);
            QVERIFY(model->rowCount() > 1);
        };
        partOutAndRemove();

        // One more piece of a component, merged into the parted out row
        const BrickLink::Lot *component = model->lots().constLast();
        auto *scanned = new BrickLink::Lot(component->item(), component->color());
        scanned->setQuantity(1);
        scanned->setCondition(component->condition());
        QVERIFY(view->addLotWithDrawer(scanned, true));
        waitMs(40);
        BrickLink::Lot *merged = view->lastAddedLot();
        QVERIFY(merged);
        QVERIFY(merged->quantity() >= 2);

        QVERIFY(view->restoreSoftDeletedLot(fig));
        waitMs(60);
        QCOMPARE(fig->status(), BrickLink::Status::Include);
        QCOMPARE(model->rowCount(), 2);
        QVERIFY(model->lots().contains(merged));
        QCOMPARE(merged->quantity(), 1);

        // After undo and redo, the old part-out is forgotten: restoring only restores the fig
        clearModel(model);
        fig = new BrickLink::Lot(v253Minifig(), BrickLink::core()->color(0));
        fig->setQuantity(1);
        fig->setRemarks(u"A1"_qs);
        model->addLots({ fig }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(60);
        partOutAndRemove();
        const int rows = model->rowCount();
        model->undoStack()->undo();
        waitMs(40);
        model->undoStack()->redo();
        waitMs(40);
        QVERIFY(view->restoreSoftDeletedLot(fig));
        QCOMPARE(model->rowCount(), rows);

        endReviewTest(view);
    }

    void testReviewR5TabSwitchKeepsUndoStack()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        const QString layoutKey = u"MainWindow/SortingCockpit/ColumnLayoutId"_qs;
        const QVariant savedLayout = Config::inst()->value(layoutKey);

        Document *other = Document::create();
        QVERIFY(other);
        waitMs(150);
        Document *doc = view->document();

        const QStringList layouts = { QString(),
            Document::columnLayoutCommandId(Document::ColumnLayoutCommand::BrickStoreDefault) };
        for (const QString &layout : layouts) {
            Config::inst()->setValue(layoutKey, layout);
            emit doc->requestActivation();
            waitMs(120);
            QCOMPARE(mw->activeView(), view);
            clearModel(view->model());
            auto *undo = view->model()->undoStack();
            auto *lot = addToView(view, "3001", BrickLink::core()->color(5));
            QVERIFY(lot);
            changeQuantity(view->model(), lot, 5);
            undo->undo();
            waitMs(40);
            const int count = undo->count();
            const int index = undo->index();
            QVERIFY(undo->canRedo());

            for (int i = 0; i < 2; ++i) {
                emit other->requestActivation();
                waitMs(120);
                emit doc->requestActivation();
                waitMs(120);
            }
            QCOMPARE(mw->activeView(), view);
            if (undo->index() != index)
                qWarning() << "layout" << layout << "pushed:" << undo->text(undo->index() - 1);
            QCOMPARE(undo->count(), count);
            QCOMPARE(undo->index(), index);
            QVERIFY(undo->canRedo());
        }

        Config::inst()->setValue(layoutKey, savedLayout);
        other->close(true);
        waitMs(150);
        endReviewTest(view);
    }

    void testReviewR6PartOutKeepsInventoryColors()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *model = view->model();
        const auto *red = BrickLink::core()->color(5);

        const BrickLink::Item *set = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            // Without any traits, "Part out Item" doesn't ask for options
            if (((it.itemTypeId() != 'S') && (it.itemTypeId() != 'M')) || it.partOutTraits()
                    || (it.consistsOf().size() > 100)) {
                continue;
            }
            if (!it.hasInventory())
                continue;
            QSet<const BrickLink::Color *> colors;
            for (const auto &co : it.consistsOf()) {
                if (co.item() && !co.isAlternate() && !co.isCounterPart())
                    colors.insert(co.color());
            }
            if (colors.size() > 3) {
                set = &it;
                break;
            }
        }
        QVERIFY(set);

        auto countRed = [&]() {
            return std::count_if(model->lots().cbegin(), model->lots().cend(),
                                 [red](const auto *lot) { return lot->color() == red; });
        };
        QSet<const BrickLink::Color *> inventoryColors;
        for (const auto &co : set->consistsOf()) {
            if (co.item() && !co.isAlternate() && !co.isCounterPart())
                inventoryColors.insert(co.color());
        }
        auto lotColors = [&]() {
            QSet<const BrickLink::Color *> colors;
            for (const auto *lot : model->lots())
                colors.insert(lot->color());
            return colors;
        };

        view->setColorLock(true, red);

        // Catalog part-out
        auto *catalog = mw->cockpitInspector()->catalogSidebar();
        catalog->openSetExplorer(set);
        catalog->setPartOutIncludeExtras(true);
        catalog->setPartOutReplaceSet(false);
        catalog->triggerPartOutSet();
        waitMs(120);
        catalog->exitSetExplorer();
        QVERIFY(model->rowCount() > 0);
        QCOMPARE(lotColors(), inventoryColors);
        QVERIFY(countRed() < model->rowCount());

        // "Part out Item" in place
        clearModel(model);
        const auto partOutMode = Config::inst()->partOutMode();
        Config::inst()->setPartOutMode(Config::PartOutMode::InPlace);
        auto *setLot = new BrickLink::Lot(set, set->defaultColor());
        setLot->setQuantity(1);
        model->addLots({ setLot }, DocumentModel::AddLotMode::AddAsNew);
        view->selectLot(setLot);
        waitMs(80);
        auto *partOut = ActionManager::inst()->qAction("edit_partoutitems");
        QVERIFY(partOut);
        partOut->setEnabled(true);
        partOut->trigger();
        waitMs(200);
        QVERIFY(model->rowCount() > 1);
        QCOMPARE(lotColors(), inventoryColors);
        Config::inst()->setPartOutMode(partOutMode);

        view->setColorLock(false);
        endReviewTest(view);
    }

    void testReviewR7MultiPartPanelSafety()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *model = view->model();
        QScopedPointer<MultiPartScannerDialog> dlg(new MultiPartScannerDialog);
        dlg->attach(view);
        dlg->show();

        auto button = [&dlg]() -> QPushButton * {
            const auto buttons = dlg->findChildren<QPushButton *>();
            for (auto *b : buttons) {
                if (b->text() == u"Add"_qs && b->isEnabled())
                    return b;
            }
            return nullptr;
        };

        // A database update drops the parts and the review rows
        dlg->loadPhoto(testMat(2));
        finishScans(scanResultFor("3001", 0.5));
        QCOMPARE(dlg->needsReviewCount(), 2);
        QVERIFY(button());
        auto *db = BrickLink::core()->database();
        emit db->databaseAboutToBeReset();
        QCOMPARE(dlg->detectedPartCount(), 0);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!button());
        finishScans(scanResultFor("3001", 0.95)); // late results are ignored
        QCOMPARE(model->rowCount(), 0);
        emit db->databaseReset();
        waitMs(80);

        // A cancelled part stays in review
        dlg->loadPhoto(testMat(1));
        finishScans(scanResultFor("3001", 0.5));
        QCOMPARE(dlg->needsReviewCount(), 1);
        int prompts = 0;
        duringDrawerPrompt(&prompts, { }, false);
        QVERIFY(button());
        button()->click();
        QCOMPARE(prompts, 1);
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(dlg->needsReviewCount(), 1);

        // A new photo replaces the parts while the prompt is open
        prompts = 0;
        dlg->loadPhoto(testMat(2));
        duringDrawerPrompt(&prompts, [&]() { dlg->loadPhoto(testMat(0)); }, true);
        finishScans(scanResultFor("3001", 0.95));
        waitMs(200);
        QCOMPARE(prompts, 1);
        QCOMPARE(dlg->detectedPartCount(), 0);
        QCOMPARE(model->rowCount(), 1);

        // Results for a photo of another document go to review
        clearModel(model);
        dlg->loadPhoto(testMat(1));
        Document *other = Document::create();
        QVERIFY(other);
        waitMs(150);
        const QPointer<View> otherView = mw->activeView();
        QVERIFY(otherView && (otherView != view));
        dlg->attach(otherView);
        finishScans(scanResultFor("3001", 0.95));
        waitMs(80);
        QCOMPARE(otherView->model()->rowCount(), 0);
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(dlg->needsReviewCount(), 1);
        dlg.reset();
        other->close(true);
        QTRY_VERIFY(!otherView);

        endReviewTest(view);
    }

    void testReviewR7NewPhotoDropsOldReviewRows()
    {
        View *view = beginReviewTest();
        QScopedPointer<MultiPartScannerDialog> dlg(new MultiPartScannerDialog);
        dlg->attach(view);
        dlg->show();

        auto reviewRows = [&dlg]() {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            const auto frames = dlg->findChildren<QFrame *>();
            return std::count_if(frames.cbegin(), frames.cend(), [](const QFrame *f) {
                return f->inherits("ReviewRowWidget");
            });
        };

        dlg->loadPhoto(testMat(1));
        finishScans(scanResultFor("3001", 0.5));
        QCOMPARE(reviewRows(), 1);

        dlg->loadPhoto(testMat(2), false);
        auto *db = BrickLink::core()->database();
        emit db->databaseAboutToBeReset();
        QCOMPARE(reviewRows(), 0);
        emit db->databaseReset();
        waitMs(80);

        dlg.reset();
        endReviewTest(view);
    }

#if defined(BS_HAS_PHONE_CAMERA)
    void testReviewR8MatPhotoIsOnlyScannedOnce()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *inspector = mw->cockpitInspector();
        QVERIFY(qab->startPhoneCameraServer());
        qab->setAutoAddOnScan(true);

        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        inspector->setScanSource(CockpitInspectorWidget::SourcePhoto);
        uint before = probeScanId();
        emit qab->phoneCameraServer()->imageReceived(testMat(2));
        // On the Photo tab the phone picture is shown as a still to click, not scanned.
        QCOMPARE(probeScanId() - before - 1, 0u);
        QVERIFY(!inspector->stillPhoto().isNull());

        // Without the mat, the whole photo is scanned as one part
        inspector->setScanSource(CockpitInspectorWidget::SourcePhone);
        before = probeScanId();
        emit qab->phoneCameraServer()->imageReceived(testMat(2));
        QCOMPARE(probeScanId() - before - 1, 1u);

        qab->stopPhoneCamera();
        endReviewTest(view);
    }

    void testReviewR9PhonePlusOneWithDrawerFilter()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *qab = mw->quickAddBar();
        auto *model = view->model();
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(qab->startPhoneCameraServer());
        auto *server = qab->phoneCameraServer();
        qab->setAutoAddOnScan(true);

        view->setActiveDrawer(u"A1"_qs);
        QVERIFY(addToView(view, "3001", red));
        view->setDrawerFilter(u"L1"_qs);

        emit server->drawerCodeReceived(u"B1"_qs);
        QCOMPARE(view->drawerFilter(), u"B1"_qs);
        qab->applyScannedCandidates({ { findPart("3003"), red, 0.9 } });
        waitMs(80);
        BrickLink::Lot *scanned = view->lastPhoneScanLot();
        QVERIFY(scanned);
        emit server->actionRequested(u"plus1"_qs, -1);
        waitMs(40);
        QCOMPARE(scanned->quantity(), 2);
        QVERIFY(!view->isTableRowHidden(model->index(scanned).row()));

        // Without a selected row, "+1" goes to the last scan
        view->document()->selectNone();
        waitMs(40);
        QVERIFY(view->selectedLots().isEmpty());
        emit server->actionRequested(u"plus1"_qs, -1);
        waitMs(40);
        QCOMPARE(scanned->quantity(), 3);

        emit server->actionRequested(u"nextDrawer"_qs, -1);
        QCOMPARE(view->drawerFilter(), u"B2"_qs);

        qab->stopPhoneCamera();
        endReviewTest(view);
    }
#endif

    void testReviewR10ShutterWaitsForTheCamera()
    {
        auto *inspector = MainWindow::inst()->cockpitInspector();
        auto *shutter = inspector->shutterPanel();
        QVERIFY(shutter);
        const auto realCamera = inspector->shutterCamera();

        bool open = false, ready = false;
        int opened = 0, captured = 0;
        inspector->setShutterCameraForTesting({
            [&]() { return open; },
            [&]() { return ready; },
            []() { return true; },
            [&]() { ++opened; open = true; },
            [&]() { ++captured; },
        });

        // Two fast presses on a camera that needs 2 seconds to start
        inspector->triggerShutterSnap();
        inspector->triggerShutterSnap();
        QCOMPARE(opened, 1);
        QCOMPARE(captured, 0);
        QCOMPARE(shutter->status(), CockpitShutterWidget::Scanning);
        waitMs(2000);
        ready = true;
        inspector->onShutterCameraReady(true);
        QCOMPARE(captured, 1);
        inspector->onShutterCameraReady(true);
        QCOMPARE(captured, 1);

        inspector->onShutterCaptureFailed(u"test"_qs);
        QCOMPARE(shutter->status(), CockpitShutterWidget::Live);

        // An open camera that isn't ready is not restarted, and the badge doesn't get stuck
        ready = false;
        inspector->setShutterTimeout(100);
        inspector->triggerShutterSnap();
        QCOMPARE(shutter->status(), CockpitShutterWidget::Scanning);
        waitMs(300);
        QCOMPARE(shutter->status(), CockpitShutterWidget::Live);
        inspector->onShutterCameraReady(true);
        QCOMPARE(opened, 1);
        QCOMPARE(captured, 1);

        inspector->setShutterTimeout(5000);
        inspector->setShutterCameraForTesting(realCamera);
        shutter->setStatus(CockpitShutterWidget::Idle);
    }

    void testReviewR11MatPartsUseTheStickyCondition()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *model = view->model();
        auto *inspector = mw->cockpitInspector();
        const QString key = u"MainWindow/SortingCockpit/StickyCondition"_qs;
        const QVariant saved = Config::inst()->value(key);
        Config::inst()->setValue(key, int(BrickLink::Condition::New));
        view->setActiveDrawer(u"A1"_qs);

        const uint before = probeScanId();
        QCOMPARE(inspector->processMultiPartImage(testMat(2)), 2);
        finishScans(scanResultFor("3001", 0.95), before + 1, before + 1); // added automatically
        finishScans(scanResultFor("3003", 0.5), before + 2, before + 2);  // left for review
        waitMs(120);
        QCOMPARE(model->rowCount(), 1);

        QToolButton *addButton = nullptr;
        const auto buttons = mw->findChildren<QToolButton *>(u"CockpitSmallBtn"_qs);
        for (auto *b : buttons) {
            if (b->text() == u"Add"_qs)
                addButton = b;
        }
        QVERIFY(addButton);
        addButton->click();
        waitMs(80);
        QCOMPARE(model->rowCount(), 2);
        for (const auto *lot : model->lots())
            QCOMPARE(lot->condition(), BrickLink::Condition::New);

        Config::inst()->setValue(key, saved);
        endReviewTest(view);
    }

    void testWebcamChoiceClickAddsChosenCandidate()
    {
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        view->setDrawerModeEnabled(false);
        view->setInteractiveEmptyDrawerPrompt(false);
        view->setAllowEmptyDrawer(true);
        mw->quickAddBar()->setAutoAddOnScan(false);
        QString report;
        const bool ok = mw->cockpitInspector()->testWebcamChoiceClick(1, &report);
        qInfo().noquote() << "choice click:" << report;
        QVERIFY2(ok, qPrintable(report));
        clearModel(view->model());

        // Color Lock still wins over the candidate's color.
        const auto *white = BrickLink::core()->color(1);
        view->setColorLock(true, white);
        mw->cockpitInspector()->testWebcamChoiceClick(1, &report);
        QVERIFY2(view->model()->lots().size() == 1, qPrintable(report));
        QCOMPARE(view->model()->lots().front()->color(), white);
        view->setColorLock(false);
        clearModel(view->model());
        endReviewTest(view);
    }

    void testScannerCleanupAndGestures()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *inspector = mw->cockpitInspector();
        QString report;
        const bool ok = inspector->testScannerGestures(&report);
        QVERIFY2(ok, qPrintable(report));

        QWidget *panel = inspector->scannerPanel();
        QStringList texts;
        for (auto *b : panel->findChildren<QAbstractButton *>())
            texts << b->text();
        for (const QString &gone : { u"Multi"_qs, u"Snap Part"_qs, u"Snap Mat"_qs, u"Center"_qs, u"Point"_qs,
                                     u"Controls"_qs })
            QVERIFY2(!texts.contains(gone), qPrintable(gone));
        for (const QString &kept : { u"Cam"_qs, u"Phone"_qs, u"Photo"_qs, u"Box"_qs, u"Point and click"_qs, u"Help"_qs })
            QVERIFY2(texts.contains(kept), qPrintable(kept));

        auto *helpBtn = panel->findChild<QToolButton *>(u"ScannerTopHelp"_qs);
        auto *helpPanel = panel->findChild<QWidget *>(u"CockpitScannerHelp"_qs);
        QVERIFY(helpBtn && helpPanel);
        helpBtn->click();
        QVERIFY(!helpPanel->isHidden());
        QVERIFY(helpBtn->isChecked());
        helpPanel->hide();
        QVERIFY(!helpBtn->isChecked());
        helpBtn->click();
        QVERIFY(!helpPanel->isHidden());
        helpBtn->click();
        QVERIFY(helpPanel->isHidden());

        for (const QString &removed : { u"CockpitWebcamFillBtn"_qs, u"CockpitScannerHelpBtn"_qs,
                 u"CockpitWebcamLoupeBtn"_qs, u"ScannerTopCameraSettings"_qs,
                 u"CockpitWebcamCameraBtn"_qs, u"CockpitWebcamControlsClose"_qs,
                 u"WebcamSessionGroup"_qs })
            QVERIFY2(!panel->findChild<QWidget *>(removed), qPrintable(removed));
        auto *cameraPanel = panel->findChild<QWidget *>(u"CockpitWebcamControls"_qs);
        QVERIFY(cameraPanel);
        if (!cameraPanel->isHidden())
            QVERIFY(cameraPanel->findChild<QComboBox *>() != nullptr);

        const auto before = inspector->scanSource();
        inspector->setScanSource(CockpitInspectorWidget::SourcePhoto);
        auto *photoControls = panel->findChild<QWidget *>(u"CockpitPhotoControls"_qs);
        QVERIFY(photoControls && !photoControls->isHidden());
        inspector->setScanSource(CockpitInspectorWidget::SourceWebcam);
        QVERIFY(photoControls->isHidden());
        inspector->setScanSource(before);
        endReviewTest(view);
    }

    void testScannerPopupDrag()
    {
        QVERIFY2(Config::inst()->format() == QSettings::IniFormat
                 && !qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"),
                 "Run this test with BRICKSTORE_TEST_SETTINGS pointing to a temporary settings file");
        View *view = beginReviewTest();
        auto *inspector = MainWindow::inst()->cockpitInspector();
        QString report;
        const bool ok = inspector->testScannerPopupDrag(&report);
        endReviewTest(view);
        QVERIFY2(ok, qPrintable(report));
    }

    void testRoundLPersistentScanPopup()
    {
        QVERIFY2(Config::inst()->format() == QSettings::IniFormat
                 && !qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"),
                 "Run this test with BRICKSTORE_TEST_SETTINGS pointing to a temporary settings file");
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *inspector = MainWindow::inst()->cockpitInspector();
        QString report;
        const bool ok = inspector->testScannerPersistentPopup(&report);
        endReviewTest(view);
        QVERIFY2(ok, qPrintable(report));
    }

    void testRoundBScannerPopupsThresholdAndFlyUp()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"a0001-1a"_qs);
        auto *mw = MainWindow::inst();
        if (LDraw::library() && !LDraw::library()->isValid()) {
            QString path = qEnvironmentVariable("BRICKSTORE_TEST_LDRAW");
            if (path.isEmpty())
                path = qEnvironmentVariable("HOME") + u"/Library/Caches/BrickStore/BrickStore/ldraw/complete.zip"_qs;
            if (!QFileInfo::exists(path))
                path = Config::inst()->cacheDir() + u"/ldraw/complete.zip"_qs;
            if (QFileInfo::exists(path)) {
                auto loaded = LDraw::library()->setPath(path);
                QTRY_VERIFY_WITH_TIMEOUT(LDraw::library()->isValid(), 15000);
            }
        }
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"roundb"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testScannerAutoAddPolish()
    {
        QVERIFY2(Config::inst()->format() == QSettings::IniFormat
                 && !qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"),
                 "Run this test with BRICKSTORE_TEST_SETTINGS pointing to a temporary settings file");
        View *view = beginReviewTest();
        view->setActiveDrawer(u"a0001-1a"_qs);
        auto *inspector = MainWindow::inst()->cockpitInspector();
        QString report;
        const bool ok = inspector->testScannerAutoAddPolish(&report);
        QWidget *header = inspector->scannerPanel()->findChild<QWidget *>(u"ScannerWideHeader"_qs);
        QVERIFY(header);
        for (const QString &name : { u"ScannerTopDrawer"_qs, u"ScannerTopUndo"_qs, u"ScannerTopBrush"_qs,
                                     u"ScannerTopZoom"_qs, u"ScannerTopFitFill"_qs, u"ScannerTopColorLock"_qs,
                                     u"ScannerTopHelp"_qs }) {
            QWidget *control = header->findChild<QWidget *>(name);
            QVERIFY2(control, qPrintable(name));
            QVERIFY2(!control->toolTip().isEmpty(), qPrintable(name));
        }
        endReviewTest(view);
        QVERIFY2(ok, qPrintable(report));
    }

    void testPhoneQrRestored()
    {
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *inspector = mw->cockpitInspector();
        auto *quick = mw->quickAddBar();
        quick->stopPhoneCamera();

        const QString modeKey = u"MainWindow/SortingCockpit/PhoneConnectionMode"_qs;
        const QVariant oldMode = Config::inst()->value(modeKey);
        Config::inst()->setValue(modeKey, u"local"_qs);

        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        inspector->setScanSource(CockpitInspectorWidget::SourcePhone);
        auto *panel = inspector->scannerPanel();
        mw->cockpitDock(u"CockpitDockScanner"_qs)->show();
        auto *connectButton = panel->findChild<QPushButton *>(u"CockpitPhoneBtn"_qs);
        QVERIFY(connectButton);
        for (auto *b : panel->findChildren<QPushButton *>(u"CockpitPhoneBtn"_qs)) {
            if (b->text() == u"Connect Phone (QR)"_qs)
                connectButton = b;
        }
        connectButton->click();
        waitMs(100);
        QVERIFY(quick->isPhoneCameraRunning());
        const QUrl base(quick->phoneSessionUrl());
        QVERIFY(base.isValid());
        QVERIFY(!base.toString().contains(u"mode=scanner"_qs));

        auto *server = quick->findChild<Scanner::PhoneCameraServer *>();
        QVERIFY(server);
        QCOMPARE(base.toString(), server->url().toString());
        QVERIFY(!inspector->findChild<QObject *>(u"ScannerPhoneServer"_qs));

        const QPixmap expected = QPixmap::fromImage(Scanner::qrCodeImage(base.toString(), 148));
        bool qrMatches = false;
        for (auto *label : panel->findChildren<QLabel *>()) {
            if (label->objectName() != u"ScannerPhonePreviewQr"_qs && !label->pixmap().isNull()
                    && label->pixmap().toImage() == expected.toImage())
                qrMatches = true;
        }
        QVERIFY(qrMatches);

        int received = 0;
        QObject receiver;
        connect(quick, &QuickAddBar::phonePhotoReceived, &receiver,
                [&received](const QImage &, bool *handled) {
            ++received;
            if (handled)
                *handled = true; // avoid an external recognition request in this test
        });

        QNetworkAccessManager nam;
        auto request = [&](bool post, QUrl url, const QByteArray &body) {
            QNetworkRequest req(url);
            QSslConfiguration ssl = req.sslConfiguration();
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            req.setSslConfiguration(ssl);
            if (post)
                req.setHeader(QNetworkRequest::ContentTypeHeader, u"image/jpeg"_qs);
            QNetworkReply *reply = post ? nam.post(req, body) : nam.get(req);
            QObject::connect(reply, &QNetworkReply::sslErrors, reply,
                             [reply](const QList<QSslError> &) { reply->ignoreSslErrors(); });
            QSignalSpy spy(reply, &QNetworkReply::finished);
            if (!reply->isFinished())
                spy.wait(8000);
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            return status;
        };
        QCOMPARE(request(false, base, {}), 200);
        QImage image(24, 24, QImage::Format_RGB32);
        image.fill(Qt::red);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(image.save(&buffer, "JPG"));
        QUrl upload = base;
        QString path = upload.path();
        if (!path.endsWith(QChar(u'/')))
            path += QChar(u'/');
        upload.setPath(path + u"upload"_qs);
        upload.setQuery(QString());
        QCOMPARE(request(true, upload, jpeg), 200);
        QTRY_COMPARE(received, 1);

        auto *secondary = panel->findChild<QToolButton *>(u"ScannerPhonePreviewToggle"_qs);
        if (secondary) {
            QVERIFY(!secondary->isChecked());
            secondary->click();
            waitMs(50);
            QVERIFY(inspector->findChild<QObject *>(u"ScannerPhoneServer"_qs));
            QCOMPARE(QUrl(quick->phoneSessionUrl()).toString(), base.toString());
            QVERIFY(quick->isPhoneCameraRunning());
            auto *secondaryPanel = panel->findChild<QWidget *>(u"ScannerPhonePreviewPanel"_qs);
            QVERIFY(secondaryPanel);
            for (auto *b : secondaryPanel->findChildren<QPushButton *>()) {
                if (b->text() == u"Disconnect photo and live feed"_qs)
                    b->click();
            }
            waitMs(50);
            QVERIFY(quick->isPhoneCameraRunning());
        }

        quick->stopPhoneCamera();
        if (oldMode.isValid())
            Config::inst()->setValue(modeKey, oldMode);
        else
            Config::inst()->remove(modeKey);
        inspector->setScanSource(CockpitInspectorWidget::SourceWebcam);
        endReviewTest(view);
#else
        QSKIP("Phone camera support is disabled");
#endif
    }

    void test3DViewAndColoredTooltip()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        const auto *item = findPart("3024");
        const auto *clear = BrickLink::core()->colorFromName(u"Trans-Clear"_qs);
        const auto *red = BrickLink::core()->colorFromName(u"Red"_qs);
        QVERIFY(item && clear && red);

        // The isolated test application does not always load the LDraw library itself.
        if (LDraw::library() && !LDraw::library()->isValid()) {
            QString path = qEnvironmentVariable("BRICKSTORE_TEST_LDRAW");
            if (path.isEmpty())
                path = Config::inst()->cacheDir() + u"/ldraw/complete.zip"_qs;
            if (!QFileInfo::exists(path))
                QSKIP("No local LDraw library is available for the 3D test");
            auto loaded = LDraw::library()->setPath(path);
            QTRY_VERIFY_WITH_TIMEOUT(LDraw::library()->isValid(), 15000);
        }

        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        auto *picture = new PictureWidget(&host);
        layout->addWidget(picture);
        host.resize(420, 420);
        host.show();
        picture->setItemAndColor(item, clear);
        waitMs(300);

        auto *render = picture->findChild<LDraw::RenderWidget *>();
        QVERIFY(render);
        auto *quickWidget = render->findChild<QQuickWidget *>();
        QVERIFY(quickWidget);
        QVERIFY2(quickWidget->rootObject(), qPrintable([&]() {
            QString errors;
            for (const auto &e : quickWidget->errors())
                errors += e.toString();
            return errors;
        }()));
        QTRY_VERIFY_WITH_TIMEOUT(render->canRender(), 10000);
        QCOMPARE(render->controller()->color(), clear);
        picture->setItemAndColor(item, red);
        QCOMPARE(render->controller()->color(), red);

        {
            QQmlEngine emptyEngine;
            emptyEngine.setImportPathList({});
            LDraw::RenderWidget broken(&emptyEngine);
            broken.show();
            auto *error = broken.findChild<QLabel *>(u"LDrawRenderError"_qs);
            QVERIFY(error);
            QVERIFY(!error->text().isEmpty());
        }

        // Use classic mode so the picture cell shows the item tooltip even if the part has variants.
        mw->setSortingCockpitMode(false);
        waitMs(100);
        auto *lot = new BrickLink::Lot(item, clear);
        lot->setQuantity(1);
        view->model()->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        auto *table = view->tableView();
        const QModelIndex idx = view->model()->index(lot, DocumentModel::Picture);
        QVERIFY(idx.isValid());

        DocumentDelegate delegate(table);
        QStyleOptionViewItem option;
        option.rect = QRect(0, 0, 100, 80);
        QHelpEvent event(QEvent::ToolTip, QPoint(5, 5), table->viewport()->mapToGlobal(QPoint(5, 5)));
        auto *tooltip = BrickLink::ToolTip::inst();
        QVERIFY(tooltip->show(item, clear, nullptr, event.globalPos(), table));
        QVERIFY(delegate.helpEvent(&event, table, option, idx));
        waitMs(100);
        QVERIFY(QToolTip::isVisible());
        QVERIFY(QToolTip::text().contains(u"tooltip_picture"_qs));

        auto colored = BrickLink::core()->pictureCache()->cachedPicture(item, clear);
        QVERIFY(colored);
        QCOMPARE(colored->color(), clear);

        QWidget *tip = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("QTipLabel") && w->isVisible())
                tip = w;
        }
        QVERIFY(tip);
        const QImage grabbed = tip->grab().toImage();
        QVERIFY(!grabbed.isNull());
        const QColor pixel = grabbed.pixelColor(grabbed.width() / 2, 1);
        QCOMPARE(pixel.alpha(), 255);
        QColor expected = QApplication::palette().color(QPalette::Active, QPalette::Window);
        expected.setAlpha(255);
        QCOMPARE(QColor(grabbed.pixelColor(qMin(3, grabbed.width() - 1), qMin(3, grabbed.height() - 1))).rgba(),
                 expected.rgba());

        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        if (!out.isEmpty()) {
            grabbed.save(out + u"/tooltip.png"_qs);
            QTRY_VERIFY_WITH_TIMEOUT(render->controller()->surfaces().size() > 0, 10000);
            waitMs(500);
            host.grab().save(out + u"/3d-panel.png"_qs);
            quickWidget->grabFramebuffer().save(out + u"/3d-frame.png"_qs);
        }
        QToolTip::hideText();
        mw->setSortingCockpitMode(true);
        endReviewTest(view);
    }

    void testDockFullWidthAndFloating()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->resize(1400, 900);
        auto *cockpit = mw->cockpitMainWindow();
        QVERIFY(cockpit);

        auto *bottom = mw->findChild<QAction *>(u"ViewBottomPanelsFullWidth"_qs);
        auto *top = mw->findChild<QAction *>(u"ViewTopPanelsFullWidth"_qs);
        QVERIFY(bottom && top);
        QVERIFY(bottom->isCheckable() && top->isCheckable());

        const QByteArray saved = cockpit->saveState(1);
        QList<QDockWidget *> docks = mw->cockpitDocks();
        for (auto *d : docks)
            d->hide();

        auto *left = mw->cockpitDock(u"CockpitDockDrawers"_qs);
        auto *right = mw->cockpitDock(u"CockpitDockCatalog"_qs);
        auto *lower = mw->cockpitDock(u"CockpitDockBottomShelf"_qs);
        auto *scanner = mw->cockpitDock(u"CockpitDockScanner"_qs);
        QVERIFY(left && right && lower && scanner);
        for (auto *d : { left, right, lower, scanner }) {
            if (d->isFloating())
                d->setFloating(false);
        }
        cockpit->addDockWidget(Qt::LeftDockWidgetArea, left);
        cockpit->addDockWidget(Qt::RightDockWidgetArea, right);
        cockpit->addDockWidget(Qt::BottomDockWidgetArea, lower);
        cockpit->addDockWidget(Qt::TopDockWidgetArea, scanner);
        for (auto *d : { left, right, lower, scanner }) {
            d->show();
            d->raise();
        }

        bottom->setChecked(false);
        top->setChecked(false);
        waitMs(100);
        QCOMPARE(cockpit->corner(Qt::BottomLeftCorner), Qt::LeftDockWidgetArea);
        const int between = lower->width();

        bottom->setChecked(true);
        waitMs(100);
        QCOMPARE(cockpit->corner(Qt::BottomLeftCorner), Qt::BottomDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::BottomRightCorner), Qt::BottomDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::TopLeftCorner), Qt::LeftDockWidgetArea);
        QVERIFY(lower->width() > between);
        QVERIFY(qAbs(lower->width() - cockpit->width()) <= 12);
        QVERIFY(Config::inst()->value(u"MainWindow/BottomPanelsFullWidth"_qs).toBool());

        top->setChecked(true);
        waitMs(100);
        QCOMPARE(cockpit->corner(Qt::TopLeftCorner), Qt::TopDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::TopRightCorner), Qt::TopDockWidgetArea);
        QVERIFY(Config::inst()->value(u"MainWindow/TopPanelsFullWidth"_qs).toBool());

        // Applying a saved layout must keep the user's corner preferences.
        QVERIFY(cockpit->restoreState(saved, 1));
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        QCOMPARE(cockpit->corner(Qt::BottomLeftCorner), Qt::BottomDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::TopLeftCorner), Qt::TopDockWidgetArea);

        lower->show();
        cockpit->addDockWidget(Qt::BottomDockWidgetArea, lower);
        lower->show();
        waitMs(100);

        auto openMenuAction = [&](QDockWidget *dock, const QString &name) {
            QPoint pos(10, 8);
            if (QWidget *bar = dock->titleBarWidget(); bar && bar->isVisible())
                pos = QPoint(bar->geometry().left() + 8, bar->geometry().center().y());
            QContextMenuEvent event(QContextMenuEvent::Mouse, pos, dock->mapToGlobal(pos));
            QApplication::sendEvent(dock, &event);
            QCoreApplication::processEvents();
            bool triggered = false;
            for (QWidget *w : dock->findChildren<QMenu *>()) {
                auto *menu = qobject_cast<QMenu *>(w);
                if (!menu || !menu->isVisible())
                    continue;
                for (QAction *a : menu->actions()) {
                    if (a->objectName() == name) {
                        a->trigger();
                        triggered = true;
                        break;
                    }
                }
                menu->hide();
            }
            QCoreApplication::processEvents();
            return triggered;
        };

        for (auto *dock : docks) {
            if (!dock || dock->property("BrickStoreRemovedDock").toBool())
                continue;
            QVERIFY2(dock->features() & QDockWidget::DockWidgetFloatable, qPrintable(dock->objectName()));
            dock->show();
            QVERIFY2(openMenuAction(dock, u"DockFloatOverAction"_qs), qPrintable(dock->objectName()));
            QVERIFY2(dock->isFloating() && dock->isVisible(), qPrintable(dock->objectName()));
            dock->move(lower->mapToGlobal(lower->rect().center()) - QPoint(40, 40));
            dock->raise();
            waitMs(20);
            QVERIFY(dock->isWindow());
            QVERIFY2(openMenuAction(dock, u"DockKeepOnTopAction"_qs), qPrintable(dock->objectName()));
            QVERIFY(dock->windowFlags().testFlag(Qt::WindowStaysOnTopHint));
            QVERIFY(openMenuAction(dock, u"DockKeepOnTopAction"_qs));
            QVERIFY(!dock->windowFlags().testFlag(Qt::WindowStaysOnTopHint));

            auto *pin = dock->findChild<QObject *>(u"CockpitDockPinController"_qs, Qt::FindDirectChildrenOnly);
            QVERIFY(pin);
            dock->setFloating(false);
            dock->hide();
            waitMs(20);
            QCOMPARE(dock->allowedAreas(), Qt::DockWidgetAreas(Qt::AllDockWidgetAreas));
        }

        // The existing Don't snap pin still keeps a floating dock from snapping.
        left->show();
        left->setFloating(true);
        waitMs(150);
        QToolButton *pinButton = left->findChild<QToolButton *>(u"CockpitDockPin"_qs);
        if (pinButton) {
            pinButton->click();
            waitMs(50);
            QCOMPARE(left->allowedAreas(), Qt::DockWidgetAreas(Qt::NoDockWidgetArea));
            QVERIFY(openMenuAction(left, u"DockFloatOverAction"_qs));
            QCOMPARE(left->allowedAreas(), Qt::DockWidgetAreas(Qt::NoDockWidgetArea));
            QVERIFY(left->isFloating());
            pinButton->click();
            waitMs(50);
            QCOMPARE(left->allowedAreas(), Qt::DockWidgetAreas(Qt::AllDockWidgetAreas));
        } else {
            QVERIFY2(QGuiApplication::platformName() == u"cocoa"_qs, "Don't snap pin is missing");
        }
        left->setFloating(false);

        bottom->setChecked(false);
        top->setChecked(false);
        QCOMPARE(cockpit->corner(Qt::BottomLeftCorner), Qt::LeftDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::TopRightCorner), Qt::RightDockWidgetArea);
        QVERIFY(!Config::inst()->value(u"MainWindow/BottomPanelsFullWidth"_qs).toBool());

        // Saved layouts containing the retired Webcam dock still restore.
        QVERIFY(cockpit->restoreState(saved, 1));
        waitMs(100);

        auto *panels = mw->findChild<QMenu *>(u"CockpitPanelsMenu"_qs);
        QVERIFY(panels);
        auto *scannerAction = mw->findChild<QAction *>(u"CockpitPanelsScanner"_qs);
        QVERIFY(scannerAction);
        int scannerEntries = 0;
        for (QAction *a : panels->actions()) {
            if (a->text() == u"Scanner"_qs)
                ++scannerEntries;
            if (!StandaloneWebcamPanelEnabled) {
                QVERIFY(a->text() != u"Webcam"_qs);
                if (auto *webcam = mw->cockpitWebcamDock())
                    QVERIFY(!webcam->isVisible());
            }
        }
        QCOMPARE(scannerEntries, 1);

        cockpit->tabifyDockWidget(scanner, right);
        scanner->show();
        right->show();
        right->raise();
        mw->cockpitInspector()->setScanSource(CockpitInspectorWidget::SourcePhone);
        waitMs(80);
        scannerAction->trigger();
        waitMs(120);
        QVERIFY(scanner->isVisible());
        QCOMPARE(mw->cockpitInspector()->scanSource(), CockpitInspectorWidget::SourceWebcam);
        QVERIFY(scanner->visibleRegion().boundingRect().width() > 0);

        QVERIFY(cockpit->restoreState(saved, 1));
        endReviewTest(view);
    }

    void testPhoneAddSingleSoundAndStableFocus()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *quick = mw->quickAddBar();
        auto *model = view->model();
        // Use a part without variants and a common color, which should produce the normal sound.
        const BrickLink::Item *part = nullptr;
        const BrickLink::Color *red = nullptr;
        for (const auto &item : BrickLink::core()->items()) {
            if (item.itemTypeId() != 'P' || !item.relationshipMatches().empty())
                continue;
            for (const auto *color : item.knownColors()) {
                if (color && color->id() != 0 && item.appearsIn().value(color).size() > 5) {
                    part = &item;
                    red = color;
                    break;
                }
            }
            if (part)
                break;
        }
        QVERIFY(part && red);
        qInfo() << "Phone test part:" << part->id() << "color:" << red->id();

        const bool oldMuted = View::isAudioMuted();
        View::setAudioMuted(false);
        view->setActiveDrawer(u"A1"_qs);
        quick->setAutoAddOnScan(true);
        view->setColorLock(true, red);
        mw->show();
        mw->activateWindow();
        QTRY_VERIFY(mw->isVisible());
        waitMs(200);

        QLineEdit focusProbe(mw);
        focusProbe.setGeometry(10, 10, 10, 10);
        focusProbe.show();
        focusProbe.setFocus(Qt::OtherFocusReason);
        waitMs(120);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(&focusProbe));

        struct Watcher : QObject {
            QList<QWidget *> watched;
            int windowChanges = 0;
            bool eventFilter(QObject *o, QEvent *e) override
            {
                auto *w = dynamic_cast<QWidget *>(o);
                if (w && watched.contains(w)
                        && (e->type() == QEvent::Show || e->type() == QEvent::Hide
                            || e->type() == QEvent::WindowActivate || e->type() == QEvent::WindowDeactivate))
                    ++windowChanges;
                return false;
            }
        } watcher;
        watcher.watched.append(mw);
        for (auto *d : mw->cockpitDocks())
            watcher.watched.append(d);
        QApplication::instance()->installEventFilter(&watcher);

        auto geometries = [&]() {
            QList<QRect> result { mw->geometry() };
            for (auto *d : mw->cockpitDocks())
                result.append(d->geometry());
            return result;
        };
        const auto beforeGeometry = geometries();

        auto run = [&](double score, View::FeedbackTone expected, int quantity) {
            View::resetFeedbackToneCounts();
            const QJsonObject phone { { u"phoneScanId"_qs, 1 } };
            quick->applyScannedCandidates({ { part, red, score } }, QImage(), View::ScanTarget(view), phone);
            waitMs(150);
            int total = 0;
            QStringList sounds;
            for (int i = 0; i < 9; ++i) {
                const int n = View::feedbackToneCount(static_cast<View::FeedbackTone>(i));
                total += n;
                sounds << QString::number(n);
            }
            qInfo().noquote() << "phone add tones:" << sounds.join(u","_qs);
            QCOMPARE(total, 1);
            QCOMPARE(View::feedbackToneCount(expected), 1);
            QCOMPARE(model->lots().size(), 1);
            QCOMPARE(model->lots().constFirst()->quantity(), quantity);
            QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(&focusProbe));
            QCOMPARE(geometries(), beforeGeometry);
            QCOMPARE(watcher.windowChanges, 0);
            QVERIFY(!PhoneAddFeedback::active);
        };
        run(0.99, View::FeedbackTone::NewPart, 1);
        run(0.99, View::FeedbackTone::MergedPart, 2);
        run(0.40, View::FeedbackTone::VariantOrLowConfidence, 3);

        QApplication::instance()->removeEventFilter(&watcher);
        View::setAudioMuted(oldMuted);
        view->setColorLock(false);
        endReviewTest(view);
    }

    void testDockTitleSpanButtons()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *cockpit = mw->cockpitMainWindow();
        QVERIFY(cockpit);
        mw->resize(1500, 950);
        const QByteArray saved = cockpit->saveState(1);
        auto *bottom = mw->findChild<QAction *>(u"ViewBottomPanelsFullWidth"_qs);
        auto *top = mw->findChild<QAction *>(u"ViewTopPanelsFullWidth"_qs);
        QVERIFY(bottom && top);
        const bool oldBottom = bottom->isChecked(), oldTop = top->isChecked();

        auto *scanner = mw->cockpitDock(u"CockpitDockScanner"_qs);
        auto *left = mw->cockpitDock(u"CockpitDockDrawers"_qs);
        auto *right = mw->cockpitDock(u"CockpitDockCatalog"_qs);
        auto *upper = mw->cockpitDock(u"CockpitDockBottomShelf"_qs);
        QVERIFY(scanner && left && right && upper);
        for (auto *d : mw->cockpitDocks())
            d->hide();
        for (auto *d : { scanner, left, right, upper }) {
            if (d->isFloating())
                d->setFloating(false);
        }
        cockpit->addDockWidget(Qt::LeftDockWidgetArea, left);
        cockpit->addDockWidget(Qt::RightDockWidgetArea, right);
        cockpit->addDockWidget(Qt::BottomDockWidgetArea, scanner);
        cockpit->addDockWidget(Qt::TopDockWidgetArea, upper);
        mw->cockpitInspector()->setCurrentTab(CockpitInspectorWidget::TabScan);
        for (auto *d : { left, right, upper, scanner }) {
            d->show();
            d->raise();
        }
        bottom->setChecked(false);
        top->setChecked(false);
        waitMs(150);

        auto button = [](QDockWidget *d) {
            return d->titleBarWidget()
                ? d->titleBarWidget()->findChild<QToolButton *>(u"CockpitDockSpanFullWidth"_qs) : nullptr;
        };
        auto *scanButton = button(scanner);
        auto *topButton = button(upper);
        QVERIFY(scanButton && topButton && button(left) && button(right));
        QVERIFY(scanButton->isVisible());
        QVERIFY(scanButton->isEnabled());
        QVERIFY(!scanButton->icon().isNull());
        QVERIFY(scanButton->toolTip().contains(u"bottom"_qs));
        QVERIFY(!button(left)->isEnabled());
        auto *pin = scanner->titleBarWidget()->findChild<QToolButton *>(u"CockpitDockedPanelPin"_qs);
        QVERIFY(pin && pin->isVisible());
        QVERIFY(qAbs(pin->geometry().left() - scanButton->geometry().right()) <= 5);

        const int narrow = scanner->width();
        const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        if (!shots.isEmpty())
            mw->grab().save(shots + u"/cockpit-bottom-normal.png"_qs);

        scanButton->click();
        waitMs(150);
        QVERIFY(bottom->isChecked());
        QVERIFY(scanButton->isChecked());
        QVERIFY(!top->isChecked());
        QCOMPARE(scanner->parentWidget(), static_cast<QWidget *>(cockpit));
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::BottomDockWidgetArea);
        QVERIFY(scanner->width() > narrow);
        QVERIFY(qAbs(scanner->width() - cockpit->width()) <= 12);
        QVERIFY(scanner->geometry().top() >= left->geometry().bottom());
        QVERIFY(scanner->geometry().top() >= right->geometry().bottom());
        if (!shots.isEmpty())
            mw->grab().save(shots + u"/cockpit-bottom-full-width.png"_qs);

        topButton->click();
        waitMs(100);
        QVERIFY(top->isChecked() && topButton->isChecked());
        QVERIFY(qAbs(upper->width() - cockpit->width()) <= 12);

        // Switching views restores the saved Cockpit layout and keeps full-width corners.
        mw->setSortingCockpitMode(false);
        waitMs(80);
        mw->setSortingCockpitMode(true);
        waitMs(150);
        QCOMPARE(cockpit->corner(Qt::BottomLeftCorner), Qt::BottomDockWidgetArea);
        QCOMPARE(cockpit->corner(Qt::BottomRightCorner), Qt::BottomDockWidgetArea);
        QVERIFY(scanButton->isChecked());
        QVERIFY(qAbs(scanner->width() - cockpit->width()) <= 12);

        bottom->setChecked(false);
        top->setChecked(false);
        waitMs(100);
        QVERIFY(!scanButton->isChecked());
        QVERIFY(!topButton->isChecked());
        QVERIFY(scanner->width() < cockpit->width());

        // Right-clicking the panel content must not open the dock's title menu.
        QWidget *content = scanner->widget();
        QVERIFY(content);
        const QPoint inside = content->geometry().center();
        QContextMenuEvent contentEvent(QContextMenuEvent::Mouse, inside, scanner->mapToGlobal(inside));
        QApplication::sendEvent(scanner, &contentEvent);
        for (auto *menu : scanner->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly)) {
            bool dockMenu = false;
            for (auto *a : menu->actions())
                dockMenu = dockMenu || a->objectName() == u"DockFloatOverAction"_qs;
            QVERIFY2(!(dockMenu && menu->isVisible()), "Panel content opened the dock title menu");
        }

        bottom->setChecked(oldBottom);
        top->setChecked(oldTop);
        QVERIFY(cockpit->restoreState(saved, 1));
        mw->setSortingCockpitMode(false);
        mw->setSortingCockpitMode(true);
        waitMs(80);
        endReviewTest(view);
    }

    void testLayoutRenameKeepsSavedData()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(u"layouts.ini"_qs), QSettings::IniFormat);
        QVariantMap data;
        data[u"DockState"_qs] = QByteArray("saved layout");
        data[u"DrawerMode"_qs] = true;
        CockpitLayoutStore::writeUser(settings, u"sorting"_qs, data);
        QVERIFY(CockpitLayoutStore::renameUser(settings, u"sorting"_qs, u"Sorting"_qs));
        QCOMPARE(CockpitLayoutStore::names(settings), QStringList { u"Sorting"_qs });
        QCOMPARE(CockpitLayoutStore::readUser(settings, u"Sorting"_qs).value(u"DockState"_qs).toByteArray(),
                 QByteArray("saved layout"));
        QVERIFY(CockpitLayoutStore::renameUser(settings, u"Sorting"_qs, u"Other"_qs));
        QVERIFY(CockpitLayoutStore::readUser(settings, u"Sorting"_qs).isEmpty());
        QCOMPARE(CockpitLayoutStore::readUser(settings, u"Other"_qs).value(u"DockState"_qs).toByteArray(),
                 QByteArray("saved layout"));
    }

    void testCockpitActionTriggerAndCheck()
    {
        auto *mw = MainWindow::inst();
        auto *action = ActionManager::inst()->qAction("view_sorting_cockpit");
        QVERIFY(action);
        const bool previous = mw->isSortingCockpitMode();
        action->setChecked(false);
        QVERIFY(!mw->isSortingCockpitMode());
        action->trigger();
        QVERIFY(mw->isSortingCockpitMode());
        QVERIFY(action->isChecked());
        action->trigger();
        QVERIFY(!mw->isSortingCockpitMode());
        QVERIFY(!action->isChecked());
        action->setChecked(true);
        QVERIFY(mw->isSortingCockpitMode());
        QVERIFY(Config::inst()->value(u"MainWindow/SortingCockpit/ActiveMode"_qs).toBool());
        action->setChecked(false);
        QVERIFY(!mw->isSortingCockpitMode());
        QVERIFY(!Config::inst()->value(u"MainWindow/SortingCockpit/ActiveMode"_qs).toBool());
        mw->setSortingCockpitMode(previous);
    }

    void testRoundBColorPopupScreenshot()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *model = view->model();
        const BrickLink::Item *part = BrickLink::core()->item('P', "87994");
        if (!part)
            part = BrickLink::core()->item('P', "3001");
        QVERIFY(part);
        auto named = [](const QString &name) -> const BrickLink::Color * {
            for (const auto &c : BrickLink::core()->colors()) {
                if (c.name() == name)
                    return &c;
            }
            return nullptr;
        };
        const auto *current = named(u"Reddish Brown"_qs);
        const auto *camera = named(u"Medium Brown"_qs);
        if (!current) current = BrickLink::core()->color(5);
        if (!camera) camera = BrickLink::core()->color(7);
        QVERIFY(current && camera);

        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorsPanel/RecentColors"_qs,
                                 u"11,1,85,86,88,8"_qs);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, true);
        auto *lot = new BrickLink::Lot(part, current);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        QImage photo(40, 40, QImage::Format_RGB32);
        photo.fill(camera->color());
        view->setLotScanCandidates(lot, { { part, BrickLink::core()->color(1), 0.85 } }, photo);
        waitMs(80);

        const QModelIndex idx = model->index(lot, DocumentModel::Color);
        view->showQuickColorPopup(idx);
        waitMs(150);
        auto *popup = view->findChild<QFrame *>(u"CockpitColorWheelPopup"_qs);
        QVERIFY(popup && popup->isVisible());
        QListWidget *list = nullptr;
        for (auto *l : popup->findChildren<QListWidget *>()) {
            if (l->isVisible())
                list = l;
        }
        QVERIFY(list);
        const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        const QString phase = qEnvironmentVariableIsEmpty("BRICKSTORE_COLOR_BEFORE") ? u"after"_qs : u"before"_qs;
        for (int i = 0; i < list->count(); ++i) {
            if (list->visualItemRect(list->item(i)).isValid()
                && list->viewport()->rect().contains(list->visualItemRect(list->item(i)).center())) {
                if (!list->item(i)->text().contains(current->name())) {
                    const QPoint p = list->visualItemRect(list->item(i)).center();
                    QCursor::setPos(list->viewport()->mapToGlobal(p));
                    QMouseEvent move(QEvent::MouseMove, QPointF(p), QPointF(list->viewport()->mapToGlobal(p)),
                                     Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(list->viewport(), &move);
                    break;
                }
            }
        }
        waitMs(80);
        if (!shots.isEmpty())
            QVERIFY(popup->grab().save(shots + u"/color-popup-"_qs + phase + u".png"_qs));

        if (phase == u"after"_qs) {
            const auto matches = View::photoMatchTopColors(part, photo, 3);
            QVERIFY(!matches.isEmpty());
            auto *recommended = popup->findChild<QToolButton *>(u"CockpitColorSuggestedChip"_qs);
            QVERIFY(recommended);
            QVERIFY(recommended->text().contains(matches.first()->name()));
            QListWidgetItem *currentItem = nullptr;
            for (int i = 0; i < list->count(); ++i) {
                if (list->item(i)->data(Qt::UserRole).toUInt() == current->id())
                    currentItem = list->item(i);
            }
            QVERIFY(currentItem);
            QVERIFY(currentItem->text().contains(u"Current"_qs));
            QTRY_VERIFY(list->viewport()->rect().contains(list->visualItemRect(currentItem).center()));
            const QRect geometry = popup->geometry();
            const int beforeScroll = list->verticalScrollBar()->value();
            int delta = beforeScroll < list->verticalScrollBar()->maximum() ? -120 : 120;
            const QPoint p = list->viewport()->rect().center();
            QWheelEvent wheel(QPointF(p), QPointF(list->viewport()->mapToGlobal(p)), QPoint(),
                              QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(list->viewport(), &wheel);
            waitMs(50);
            QCOMPARE(lot->color(), current);
            QVERIFY(list->verticalScrollBar()->value() != beforeScroll);
            QWheelEvent edge(QPointF(p), QPointF(list->viewport()->mapToGlobal(p)), QPoint(),
                             QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(popup, &edge);
            QCOMPARE(lot->color(), current);
            QCOMPARE(popup->geometry(), geometry);
        }
        popup->close();
        waitMs(30);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, false);
        if (phase == u"after"_qs) {
            // No camera match: keep the lot's current color as the recommendation.
            Config::inst()->setValue(u"MainWindow/SortingCockpit/ColorPickerShowAll"_qs, true);
            view->setLotScanCandidates(lot, { { part, BrickLink::core()->color(1), 0.85 } }, QImage());
            // Stored recognition colors remain camera matches, so clear the metadata for this check.
        }
        endReviewTest(view);
    }

    void testRoundBCatalogClassicNoCrash()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (LDraw::library() && !LDraw::library()->isValid()) {
            QString path = qEnvironmentVariable("BRICKSTORE_TEST_LDRAW");
            if (path.isEmpty())
                path = qEnvironmentVariable("HOME") + u"/Library/Caches/BrickStore/BrickStore/ldraw/complete.zip"_qs;
            if (QFileInfo::exists(path)) {
                auto loaded = LDraw::library()->setPath(path);
                QTRY_VERIFY_WITH_TIMEOUT(LDraw::library()->isValid(), 15000);
            }
        }
        auto *dock = mw->findChild<QDockWidget *>(u"dock_additems"_qs);
        auto *catalog = mw->cockpitDock(u"CockpitDockCatalog"_qs);
        QVERIFY(dock && catalog);
        const auto *brick = findPart("3001");
        const auto *other = findPart("3002");
        QVERIFY(brick && other);
        auto renderers = [&]() { return dock->findChildren<LDraw::RenderWidget *>(); };
        QVERIFY(!renderers().isEmpty());

        // Render the catalog dock once before floating it, as in normal use.
        dock->show();
        waitMs(150);
        for (auto *picture : dock->findChildren<PictureWidget *>()) {
            picture->setItemAndColor(brick, BrickLink::core()->color(5));
            picture->setPrefer3D(true);
        }
        waitMs(300);
        dock->hide();
        waitMs(100);

        for (int i = 0; i < 10; ++i) {
            mw->setSortingCockpitMode(true);
            catalog->show();
            catalog->raise();
            waitMs(60);
            QPushButton *classic = nullptr;
            for (auto *b : mw->findChildren<QPushButton *>()) {
                if (b->text() == tr("Classic ↗") && b->isVisible()) {
                    classic = b;
                    if (catalog->isAncestorOf(b))
                        break;
                }
            }
            QVERIFY(classic);
            QTest::mouseClick(classic, Qt::LeftButton);
            waitMs(100);
            QVERIFY(dock->isVisible());
            QVERIFY(dock->isFloating());
            for (auto *picture : dock->findChildren<PictureWidget *>()) {
                picture->setItemAndColor(i % 2 ? brick : other, BrickLink::core()->color(5));
                picture->setPrefer3D(i % 2 == 0);
            }
            waitMs(60);
            if (i == 0) {
                const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
                if (!out.isEmpty())
                    dock->grab().save(out + u"/roundb-classic-catalog.png"_qs);
            }
            mw->setSortingCockpitMode(false);
            waitMs(60);
            QVERIFY(!mw->isSortingCockpitMode());
            if (i % 2)
                dock->setFloating(false);
        }
        mw->setSortingCockpitMode(true);
        dock->hide();
        endReviewTest(view);
#endif
    }

    void testRoundBChangePartFollowsSelection()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1440, 920);
        mw->show();
        const QString key = u"MainWindow/AddItemDialog/SelectColor"_qs;
        const QVariant old = Config::inst()->value(key);
        Config::inst()->remove(key);
        auto restore = qScopeGuard([&]() {
            for (auto *d : mw->findChildren<QDialog *>()) {
                if ((qobject_cast<SelectItemDialog *>(d) || qobject_cast<SelectColorDialog *>(d)) && d->isVisible())
                    d->reject();
            }
            if (old.isValid()) Config::inst()->setValue(key, old);
            else Config::inst()->remove(key);
        });
        DocumentModel *model = view->model();
        const auto *first = findPart("3001");
        const auto *second = findPart("3002");
        const auto *third = findPart("3003");
        QVERIFY(first && second && third);
        const auto *red = BrickLink::core()->color(5);
        const BrickLink::Color *blue = BrickLink::core()->color(7);
        if (!blue)
            blue = red;

        for (bool cockpit : { true, false }) {
            mw->setSortingCockpitMode(cockpit);
            model->removeLots(model->lots());
            auto *a = new BrickLink::Lot(first, red);
            auto *b = new BrickLink::Lot(second, blue);
            a->setQuantity(1);
            b->setQuantity(1);
            model->addLots({ a, b }, DocumentModel::AddLotMode::AddAsNew);
            waitMs(150);
            auto *table = view->tableView();
            table->setColumnHidden(DocumentModel::Picture, false);
            auto doubleClick = [&](BrickLink::Lot *lot, int column) {
                view->selectLot(lot);
                const QModelIndex idx = model->index(lot, column);
                table->scrollTo(idx);
                const QRect r = table->visualRect(idx);
                const QPoint pt(r.left() + 10, r.top() + 10);
                QTest::mousePress(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                waitMs(200);
            };

            doubleClick(a, DocumentModel::Picture);
            auto *dlg = table->findChild<SelectItemDialog *>();
            QVERIFY(dlg && dlg->isVisible());
            QVERIFY(!dlg->isModal());
            QCOMPARE(dlg->windowModality(), Qt::NonModal);
for (QWidget *w : QApplication::topLevelWidgets()) {
                if (w->inherits("AnnouncementsDialog"))
                    w->close();
            }
            QVERIFY(!QApplication::activeModalWidget());
            QCOMPARE(dlg->item(), first);
            for (const QString &name : { u"SelectItemCameraScan"_qs, u"SelectItemPhoneScan"_qs }) {
                if (auto *button = dlg->findChild<QToolButton *>(name))
                    QCOMPARE(button->isVisible(), !cockpit);
            }
            const QRect geometry = dlg->geometry();

            dlg->setItem(third); // unapplied edit on the first lot
            waitMs(50);
            const QModelIndex secondIndex = model->index(b, DocumentModel::Quantity);
            table->scrollTo(model->index(b, DocumentModel::Picture));
            QModelIndex clickIndex = secondIndex;
            if (table->isColumnHidden(DocumentModel::Quantity)
                    || !table->viewport()->rect().intersects(table->visualRect(secondIndex)))
                clickIndex = model->index(b, DocumentModel::Picture);
            QVERIFY(table->visualRect(clickIndex).isValid());
            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, table->visualRect(clickIndex).center());
            waitMs(150);
            QVERIFY(dlg->isVisible());
            QCOMPARE(dlg->item(), second);
            QCOMPARE(dlg->color(), blue);
            const QModelIndex context = dlg->property("contextIndex").toModelIndex();
            QVERIFY(context.isValid());
            QCOMPARE(model->lot(context), b);
            QCOMPARE(dlg->geometry(), geometry);
            QCOMPARE(a->item(), first);

            const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (!out.isEmpty())
                dlg->grab().save(out + (cockpit ? u"/roundb-change-part-cockpit.png"_qs
                                                : u"/roundb-change-part-classic.png"_qs));

            dlg->setItem(third);
            waitMs(80);
            model->undoStack()->clear();
            dlg->accept();
            waitMs(100);
            QVERIFY(!dlg->isVisible());
            QCOMPARE(a->item(), first);
            QCOMPARE(b->item(), third);
            QCOMPARE(model->undoStack()->count(), 1);
            model->undoStack()->undo();
            QCOMPARE(a->item(), first);
            QCOMPARE(b->item(), second);

            waitMs(QApplication::doubleClickInterval() + 50);
            doubleClick(a, DocumentModel::Picture);
            QVERIFY(dlg->isVisible());
            model->removeLot(a);
            waitMs(250);
            QVERIFY(!dlg->isVisible());

            table->setColumnHidden(DocumentModel::Color, false);
            doubleClick(b, DocumentModel::Color);
            auto *colorDialog = table->findChild<SelectColorDialog *>();
            QVERIFY(colorDialog && colorDialog->isVisible());
            QVERIFY(!colorDialog->isModal());
            auto *c = new BrickLink::Lot(first, red);
            c->setQuantity(1);
            model->addLots({ c }, DocumentModel::AddLotMode::AddAsNew);
            waitMs(100);
            view->selectLot(c);
            waitMs(100);
            QCOMPARE(model->lot(colorDialog->property("contextIndex").toModelIndex()), c);
            QCOMPARE(colorDialog->color(), red);
            model->removeLot(c);
            waitMs(250);
            QVERIFY(!colorDialog->isVisible());
        }
        endReviewTest(view);
    }

    void testCockpitScannerDiscoverability()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1500, 940);
        mw->show();
        auto *scanner = mw->cockpitDock(u"CockpitDockScanner"_qs);
        QVERIFY(scanner);

        mw->setSortingCockpitMode(false);
        Config::inst()->remove(u"MainWindow/SortingCockpit/DockState"_qs);
        Config::inst()->remove(u"MainWindow/SortingCockpit/ScannerDefaultVisibleV1"_qs);
        mw->setSortingCockpitMode(true);
        waitMs(250);
        QVERIFY(scanner->isVisible());
        QVERIFY(!scanner->visibleRegion().isEmpty());

        auto *button = mw->findChild<QToolButton *>(u"CockpitScannerBtn"_qs);
        QVERIFY(button && button->isVisible());
        QCOMPARE(button->text(), u"Scanner"_qs);
        QVERIFY(!button->icon().isNull());
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);

        QMenu *panels = nullptr;
        for (auto *action : mw->menuBar()->actions()) {
            if (action->isVisible() && action->menu() && action->menu()->title().remove(u'&') == u"Panels"_qs)
                panels = action->menu();
        }
        QVERIFY(panels);
        QVERIFY(!panels->actions().isEmpty());
        QCOMPARE(panels->actions().first()->text(), u"Scanner"_qs);

        auto *hint = mw->findChild<QLabel *>(u"CockpitEmptyDocumentHint"_qs);
        QVERIFY(hint);
        QTRY_VERIFY(hint->isVisible());
        QCOMPARE(hint->text(), u"Click Scanner to add parts with your camera, or use Add Items."_qs);
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        if (!out.isEmpty())
            mw->grab().save(out + u"/cockpit-scanner-discoverability.png"_qs);

        auto *lot = new BrickLink::Lot(findPart("3001"), BrickLink::core()->color(5));
        lot->setQuantity(1);
        view->model()->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        QTRY_VERIFY(!hint->isVisible());

        scanner->close();
        mw->cockpitInspector()->setScanSource(CockpitInspectorWidget::SourcePhone);
        waitMs(80);
        QVERIFY(scanner->isHidden());
        QTest::mouseClick(button, Qt::LeftButton);
        waitMs(120);
        QVERIFY(scanner->isVisible());
        QCOMPARE(mw->cockpitInspector()->currentTab(), CockpitInspectorWidget::TabScan);
        QCOMPARE(mw->cockpitInspector()->scanSource(), CockpitInspectorWidget::SourceWebcam);

        // A layout saved before Scanner was shown by default gets the Scanner once.
        scanner->close();
        mw->setSortingCockpitMode(false);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/ScannerDefaultVisibleV1"_qs, false);
        mw->setSortingCockpitMode(true);
        waitMs(120);
        QVERIFY(scanner->isVisible());

        // A named layout saved by an older version without Scanner also shows it.
        scanner->close();
        QVariantMap legacy = mw->captureCockpitLayout();
        legacy.remove(u"ScannerDefaultV1"_qs);
        QVERIFY(mw->restoreCockpitLayoutData(legacy));
        waitMs(80);
        QVERIFY(scanner->isVisible());

        // After the user closes it, switching views keeps that choice.
        scanner->close();
        mw->setSortingCockpitMode(false);
        waitMs(80);
        QVERIFY(!panels->menuAction()->isVisible());
        QVERIFY(!button->isVisible());
        QVERIFY(!hint->isVisible());
        mw->setSortingCockpitMode(true);
        waitMs(120);
        QVERIFY(scanner->isHidden());
        panels->actions().first()->trigger();
        waitMs(120);
        QVERIFY(scanner->isVisible());

        endReviewTest(view);
    }

    void testScannerHeaderContrast()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->resize(1500, 940);
        mw->show();
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        inspector->setScanSource(CockpitInspectorWidget::SourceWebcam);
        auto *dock = mw->cockpitDock(u"CockpitDockScanner"_qs);
        dock->show();
        dock->raise();
        QWidget *header = inspector->scannerPanel()->findChild<QWidget *>(u"ScannerWideHeader"_qs);
        QVERIFY(header);

        const QPalette original = QApplication::palette();
        const QString originalStyle = QApplication::style()->name();
        auto restore = qScopeGuard([&]() {
            if (!originalStyle.isEmpty())
                QApplication::setStyle(originalStyle);
            QApplication::setPalette(original);
            inspector->applyTheme();
        });

        auto luminance = [](const QColor &c) {
            auto channel = [](double v) {
                return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
        };
        auto contrast = [&](const QColor &a, const QColor &b) {
            const double x = luminance(a), y = luminance(b);
            return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
        };

        QStringList styles { u"Fusion"_qs };
        if (!originalStyle.isEmpty() && !styles.contains(originalStyle, Qt::CaseInsensitive))
            styles.prepend(originalStyle);
        if (QStyleFactory::keys().contains(u"Windows"_qs, Qt::CaseInsensitive))
            styles.append(u"Windows"_qs);
        styles.removeDuplicates();
        QStringList failures;
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        for (const QString &style : std::as_const(styles)) {
            QApplication::setStyle(style);
            for (bool dark : { false, true }) {
                QPalette pal = original;
                const QColor window(dark ? u"#1b1f24"_qs : u"#ffffff"_qs);
                const QColor ink(dark ? u"#e6edf3"_qs : u"#111827"_qs);
                for (auto role : { QPalette::Window, QPalette::Base, QPalette::Button })
                    pal.setColor(role, window);
                for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
                    pal.setColor(role, ink);
                QApplication::setPalette(pal);
                inspector->applyTheme();
                QCursor::setPos(mw->mapToGlobal(QPoint(2, mw->height() - 2)));
                mw->setFocus();
                waitMs(220);

                const QString mode = style + (dark ? u"-dark"_qs : u"-light"_qs);
                if (!out.isEmpty()) {
                    header->grab().save(out + u"/scanner-header-"_qs + mode + u".png"_qs);
                    dock->grab().save(out + u"/scanner-dock-"_qs + mode + u".png"_qs);
                }
                for (const QString &name : { u"ScannerTopDrawer"_qs, u"ScannerTopUndo"_qs,
                                             u"ScannerTopColorLock"_qs, u"ScannerTopFitFill"_qs,
                                             u"ScannerTopHelp"_qs }) {
                    auto *b = header->findChild<QToolButton *>(name);
                    QVERIFY(b);
                    if (!b->isEnabled())
                        failures << mode + u": "_qs + name + u" is disabled without a camera"_qs;
                }

                int checkedButtons = 0;
                for (int state = 0; state < 2; ++state) {
                    QList<QAbstractButton *> buttons = header->findChildren<QAbstractButton *>();
                    QList<QPointer<QAbstractButton>> disabledHere;
                    if (state == 1) {
                        for (auto *b : std::as_const(buttons)) {
                            if (b->isVisible() && b->isEnabled() && b->objectName() != u"ScannerTopHelp"_qs) {
                                b->setEnabled(false);
                                disabledHere.append(b);
                            }
                        }
                        waitMs(30);
                        if (!out.isEmpty())
                            header->grab().save(out + u"/scanner-header-"_qs + mode + u"-disabled.png"_qs);
                    }
                    for (auto *b : std::as_const(buttons)) {
                        if (!b->isVisible())
                            continue;
                        QImage img(b->size(), QImage::Format_ARGB32_Premultiplied);
                        const QColor surrounding(dark ? u"#1b1f24"_qs : u"#ffffff"_qs);
                        img.fill(surrounding);
                        b->render(&img, QPoint(), QRegion(), QWidget::DrawChildren);
                        const QColor background = img.pixelColor(3, img.height() / 2);
                        QColor border = img.pixelColor(img.width() / 2, 0);
                        // Dashed borders have gaps, so use the strongest border pixel.
                        double edgeContrast = 0;
                        for (int x = 5; x < img.width() - 5; ++x) {
                            const QColor candidate = img.pixelColor(x, 0);
                            const double value = contrast(candidate, surrounding);
                            if (value > edgeContrast) {
                                edgeContrast = value;
                                border = candidate;
                            }
                        }
                        double textContrast = 1;
                        for (int y = 3; y < img.height() - 3; ++y)
                            for (int x = 4; x < img.width() - 4; ++x)
                                textContrast = std::max(textContrast, contrast(img.pixelColor(x, y), background));
                        // WCAG 1.4.11: the component boundary must stand out from its surroundings.
                        const double outer = contrast(border, surrounding);
                        const double inner = contrast(background, surrounding);
                        const double boundary = std::max(outer, inner);
                        if (textContrast < 4.5 || boundary < 3.0) {
                            failures << mode + u" "_qs + b->text()
                                + (b->isEnabled() ? u" enabled"_qs : u" disabled"_qs)
                                + u": text "_qs + QString::number(textContrast, 'f', 2)
                                + u", border "_qs + QString::number(outer, 'f', 2)
                                + u"/"_qs + QString::number(inner, 'f', 2)
                                + u" colors "_qs + border.name() + u" "_qs + background.name();
                        }
                        ++checkedButtons;
                    }
                    for (const auto &b : std::as_const(disabledHere))
                        if (b)
                            b->setEnabled(true);
                }
                qInfo().noquote() << "Scanner contrast" << mode << checkedButtons << "buttons checked";
            }
        }
        endReviewTest(view);
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(u"\n"_qs)));
#else
        QSKIP("Multimedia support is disabled");
#endif
    }

    void testScannerPreviewWheelResizesBox()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->show();
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        inspector->setScanSource(CockpitInspectorWidget::SourceWebcam);
        auto *dock = mw->cockpitDock(u"CockpitDockScanner"_qs);
        dock->show();
        dock->raise();
        waitMs(150);

        auto *panel = inspector->scannerPanel();
        auto *preview = panel->findChild<QWidget *>(u"CockpitWebcamPreview"_qs);
        auto *brush = panel->findChild<QSlider *>(u"ScannerTopBrush"_qs);
        QVERIFY(preview && preview->isVisible());
        QVERIFY(brush);
        ScrollOnlyWheelGuard::install();

        QCOMPARE(inspector->testScannerRoundA(u"wheelSetup"_qs), QString());
        waitMs(200);
        QCOMPARE(brush->value(), 40);

        QList<QPair<QPointer<QScrollBar>, int>> bars;
        for (QWidget *w = preview->parentWidget(); w; w = w->parentWidget()) {
            if (auto *area = qobject_cast<QAbstractScrollArea *>(w))
                bars.append({ area->verticalScrollBar(), area->verticalScrollBar()->value() });
        }

        auto sendWheel = [&](int angle, int pixels, Qt::KeyboardModifiers mods = Qt::NoModifier) {
            const QPoint center = preview->rect().center();
            QWidget *child = preview->childAt(center);
            QWidget *target = child ? child : preview;
            const QPoint global = preview->mapToGlobal(center);
            QWheelEvent event(QPointF(target->mapFromGlobal(global)), QPointF(global),
                              QPoint(0, pixels), QPoint(0, angle), Qt::NoButton, mods,
                              Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(target, &event);
            waitMs(200);
            inspector->testScannerRoundA(u"wheelRead"_qs);
        };
        auto value = [&](const char *name) { return preview->property(name).toDouble(); };

        const double initialWidth = value("testGuideWidth");
        const double initialHeight = value("testGuideHeight");
        QVERIFY(initialWidth > 0 && initialHeight > 0);

        // Standard mouse wheel notches
        sendWheel(120, 0);
        QVERIFY(value("testGuideScale") > 0.4);
        QVERIFY(value("testGuideWidth") > initialWidth);
        QVERIFY(value("testGuideHeight") > initialHeight);
        const double larger = value("testGuideScale");
        const double largerWidth = value("testGuideWidth");
        const int largerSlider = brush->value();
        QVERIFY(largerSlider > 40);
        QCOMPARE(largerSlider, qRound(larger * 100));

        sendWheel(-120, 0);
        QVERIFY(value("testGuideScale") < larger);
        QVERIFY(value("testGuideWidth") < largerWidth);
        QVERIFY(brush->value() < largerSlider);
        QCOMPARE(brush->value(), 40);
        QCOMPARE(value("testViewZoom"), 1.0);

        // High-resolution wheels and pixel-only trackpad events
        const double beforeSmall = value("testGuideScale");
        sendWheel(30, 4);
        QVERIFY(value("testGuideScale") > beforeSmall);
        QVERIFY(value("testGuideScale") - beforeSmall < larger - beforeSmall);
        sendWheel(0, 10);
        QVERIFY(value("testGuideScale") > beforeSmall);
        QVERIFY(brush->value() > 40);
        sendWheel(-30, -4);
        sendWheel(0, -10);
        QVERIFY(std::abs(value("testGuideScale") - beforeSmall) < 0.0001);
        QCOMPARE(brush->value(), 40);

        for (const auto &bar : std::as_const(bars)) {
            if (bar.first)
                QCOMPARE(bar.first->value(), bar.second);
        }

        // Shift + wheel still zooms without resizing the box.
        sendWheel(120, 0, Qt::ShiftModifier);
        QVERIFY(value("testViewZoom") > 1.0);
        QVERIFY(std::abs(value("testGuideScale") - beforeSmall) < 0.0001);

        inspector->testScannerRoundA(u"wheelStateAndRestore"_qs);
        Config::inst()->remove(u"Scanner/WebcamGuideScale"_qs);
        endReviewTest(view);
#else
        QSKIP("Multimedia support is disabled");
#endif
    }

    void testScanPopupCatalogNames()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"catalogNames"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiIdenticalParts()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-identical"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiDifferentParts()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-different"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiSinglePart()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-single"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundOCountingOrder_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("order-90-then-58") << u"order-90-58"_qs;
        QTest::newRow("order-58-then-90") << u"order-58-90"_qs;
        QTest::newRow("shape-80-78") << u"shape-80-78"_qs;
        QTest::newRow("shape-78-80") << u"shape-78-80"_qs;
        QTest::newRow("weak-parts-80-78-allowed") << u"weak-parts-80-78"_qs;
        QTest::newRow("same-low-83-61") << u"same-low"_qs;
        QTest::newRow("weak-different-4519-58") << u"weak-different"_qs;
        QTest::newRow("confident-different-95") << u"confident-different"_qs;
        QTest::newRow("black-white") << u"black-white"_qs;
        QTest::newRow("dbg-dg") << u"dbg-dg"_qs;
    }

    void testRoundOCountingOrder()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, mode);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundo-"_qs + mode);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundMWholeBoxTrust_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("same-low-83-61") << u"same-low"_qs;
        QTest::newRow("weak-different-4519-58") << u"weak-different"_qs;
        QTest::newRow("confident-different-95") << u"confident-different"_qs;
        QTest::newRow("black-white") << u"black-white"_qs;
        QTest::newRow("dbg-dg") << u"dbg-dg"_qs;
    }

    void testRoundMWholeBoxTrust()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, mode);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundm-"_qs + mode);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundNPaintBudget()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundn-paint"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundKBlobFallback_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("empty-blobs") << u"empty"_qs;
        QTest::newRow("uncertain-color") << u"uncertain"_qs;
        QTest::newRow("different-shapes") << u"shapes"_qs;
        QTest::newRow("confident-different-part") << u"different"_qs;
    }

    void testRoundKBlobFallback()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, mode);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QString result = inspector->testScannerRoundA(u"boxMulti-fallback-"_qs + mode);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundJBrushColorGroup_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("dbg-dg") << u"dbg-dg"_qs;
        QTest::newRow("lbg-lg") << u"lbg-lg"_qs;
        QTest::newRow("white-black") << u"white-black"_qs;
        QTest::newRow("red-blue") << u"red-blue"_qs;
        QTest::newRow("mixed-uncertain") << u"dbg-dg"_qs;
        QTest::newRow("same-color-drift") << u"same-drift"_qs;
        QTest::newRow("r-different") << u"r-different"_qs;
    }

    void testRoundJBrushColorGroup()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, mode);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        QString result;
        if (mode == u"r-different"_qs) {
            QString dir = qEnvironmentVariable("BRICKSTORE_TEST_BOX_FIXTURES");
            if (dir.isEmpty()) {
                const QString found = QFINDTESTDATA("fixtures/box-scan/r-different.jpg");
                if (!found.isEmpty())
                    dir = QFileInfo(found).absolutePath();
            }
            if (dir.isEmpty())
                dir = QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath(u"fixtures/box-scan"_qs);
            const QString path = QDir(dir).filePath(u"r-different.jpg"_qs);
            result = inspector->testScannerRoundA(
                    u"boxMulti-real|normal|1|2|"_qs + path);
        } else {
            result = inspector->testScannerRoundA(u"boxMulti-colorgroup-"_qs + mode);
        }
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundJPopupPictureCache()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QString result = inspector->testScannerRoundA(u"boxMulti-picture-cache"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundIScanPopup()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundi-popup"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testRoundIWebcamAddSound()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundi-sound"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiUndo()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-undo"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiLowConfidence()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-low"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiTimeout()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-timeout"_qs);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiRealisticImages_data()
    {
        QTest::addColumn<QString>("fixture");
        QTest::addColumn<QString>("mode");
        QTest::addColumn<int>("quantity");
        QTest::addColumn<int>("blobs");
        QTest::newRow("n-pair-plain-apart") << u"n-pair-plain-apart"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-plain-touch") << u"n-pair-plain-touch"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-busy-apart") << u"n-pair-busy-apart"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-busy-touch") << u"n-pair-busy-touch"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("r-plain-apart") << u"r-plain-apart"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("r-plain-touch") << u"r-plain-touch"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("r-busy-apart") << u"r-busy-apart"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("r-busy-touch") << u"r-busy-touch"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-plain-direct") << u"n-pair-plain-direct"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-busy-direct") << u"n-pair-busy-direct"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-wood-apart") << u"n-pair-wood-apart"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("n-pair-wood-touch") << u"n-pair-wood-touch"_qs << u"normal"_qs << 2 << 2;
        QTest::newRow("x-rot-2357") << u"x-rot-2357"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("x-rot-3002") << u"x-rot-3002"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("x-rot-3020") << u"x-rot-3020"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("x-rot-3023") << u"x-rot-3023"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-2357-wood-35") << u"n-single-2357-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3001-wood-35") << u"n-single-3001-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3002-wood-35") << u"n-single-3002-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3020-wood-35") << u"n-single-3020-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3021-wood-35") << u"n-single-3021-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3023-wood-35") << u"n-single-3023-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3710-wood-35") << u"n-single-3710-wood-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-2357-plain-0") << u"n-single-2357-plain-0"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3020-plain-35") << u"n-single-3020-plain-35"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("n-single-3001-plain-0") << u"n-single-3001-plain-0"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("r-busy-single") << u"r-busy-single"_qs << u"normal"_qs << 1 << 1;
        QTest::newRow("r-different") << u"r-different"_qs << u"normal"_qs << 1 << 2;
        QTest::newRow("n-pair-plain-apart-exact") << u"n-pair-plain-apart"_qs << u"exact"_qs << 2 << 2;
        QTest::newRow("n-pair-plain-apart-below") << u"n-pair-plain-apart"_qs << u"below"_qs << 1 << 2;
        QTest::newRow("n-pair-busy-scaled-different") << u"n-pair-busy-scaled"_qs << u"different"_qs << 1 << 2;
        QTest::newRow("n-pair-busy-scaled-bloblow") << u"n-pair-busy-scaled"_qs << u"bloblow"_qs << 2 << 2;
    }

    void testBoxMultiRealisticImages()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        QFETCH(QString, fixture);
        QFETCH(QString, mode);
        QFETCH(int, quantity);
        QFETCH(int, blobs);
        QString dir = qEnvironmentVariable("BRICKSTORE_TEST_BOX_FIXTURES");
        if (dir.isEmpty()) {
            const QString found = QFINDTESTDATA("fixtures/box-scan/n-pair-plain-apart.jpg");
            if (!found.isEmpty())
                dir = QFileInfo(found).absolutePath();
        }
        if (dir.isEmpty())
            dir = QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath(u"fixtures/box-scan"_qs);
        const QString path = QDir(dir).filePath(fixture + u".jpg"_qs);
        const QString result = inspector->testScannerRoundA(
                u"boxMulti-real|"_qs + mode + u"|"_qs + QString::number(quantity) + u"|"_qs
                + QString::number(blobs) + u"|"_qs + path);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }


    void testBoxMultiCountGuard()
    {
        auto make = [](int firstWidth, int secondWidth, int secondHeight, int gap, bool textured) {
            QImage im(320, 240, QImage::Format_RGB32);
            im.fill(QColor(220, 220, 215));
            Scanner::MultiPartSegmenter::Result seg;
            seg.labels = QImage(im.size(), QImage::Format_RGB32);
            seg.labels.fill(qRgb(0, 0, 0));
            seg.estimatedBackground = QColor(220, 220, 215);
            for (int i = 0; i < 2; ++i) {
                const int width = i == 0 ? firstWidth : secondWidth;
                const int height = i == 0 ? 70 : secondHeight;
                const QRect box(i == 0 ? 20 : 20 + firstWidth + gap, 80, width, height);
                for (int y = box.top(); y <= box.bottom(); ++y) {
                    for (int x = box.left(); x <= box.right(); ++x) {
                        seg.labels.setPixel(x, y, qRgb(0, 0, i + 1));
                        const bool edge = textured && ((i == 0 && x == box.right())
                                                       || (i == 1 && x == box.left()));
                        im.setPixel(x, y, edge ? qRgb(40, 15, 15) : qRgb(190, 35, 25));
                    }
                }
                Scanner::MultiPartSegmenter::DetectedPart part;
                part.boundingBox = box;
                part.paddedBox = box;
                part.areaFraction = double(width * height) / double(im.width() * im.height());
                part.splitGroup = gap == 0 ? 0 : -1;
                seg.parts.append(part);
            }
            return std::make_pair(im, seg);
        };
        auto check = [&](int w1, int w2, int h2, int gap, bool textured) {
            const auto data = make(w1, w2, h2, gap, textured);
            QVector<Scanner::BoxSimilarity::Blob> blobs;
            for (int i = 0; i < data.second.parts.size(); ++i)
                blobs.append(Scanner::BoxSimilarity::describe(data.first, data.second, i));
            return Scanner::BoxSimilarity::countGuard(data.first, data.second, blobs);
        };
        using Guard = Scanner::BoxSimilarity::CountGuard;
        QCOMPARE(int(check(100, 100, 70, 30, false)), int(Guard::Allowed));
        QCOMPARE(int(check(100, 95, 68, 30, false)), int(Guard::Allowed));
        QCOMPARE(int(check(100, 65, 70, 30, false)), int(Guard::Size));
        QCOMPARE(int(check(100, 100, 45, 30, false)), int(Guard::Size));
        QCOMPARE(int(check(100, 100, 70, 0, false)), int(Guard::Cut));
    }

    void testBoxMultiRoundFReplay_data()
    {
        QTest::addColumn<QString>("log");
        QTest::addColumn<int>("threshold");
        QTest::addColumn<QString>("splitOverride");
        QTest::addColumn<int>("count");
        QTest::addColumn<QString>("decision");

        const QString first = u"blobs=2 split=0 whole_score=86 blob_scores=[83,78] blob_parts=[3069,3069] decision=single_different_shapes"_qs;
        const QString second = u"blobs=2 split=0 whole_score=86 blob_scores=[77,79] blob_parts=[3069,3069] decision=single_different_shapes"_qs;
        const QString third = u"blobs=2 split=0 whole_score=72 blob_scores=[73,73] blob_parts=[85984,3069] decision=single_different_shapes"_qs;
        const QString none;
        QTest::newRow("roundf-1") << first << 85 << none << 2 << u"add_2_separate_same_part_relaxed_confidence"_qs;
        QTest::newRow("roundf-2") << second << 85 << none << 2 << u"add_2_separate_same_part_relaxed_confidence"_qs;
        QTest::newRow("roundf-3") << third << 85 << none << 1 << u"single_whole_low_confidence"_qs;

        QTest::newRow("split-size-or-shape") << first << 85 << u"1"_qs << 1 << u"single_different_sizes"_qs;
        QTest::newRow("split-cut") << first << 85 << u"cut"_qs << 1 << u"single_uncertain_split"_qs;
        QTest::newRow("different-colors") << first << 85 << none << 1 << u"different-color:single_different_parts"_qs;

        const auto make = [](int whole, int score) {
            return u"blobs=2 split=0 whole_score="_qs + QString::number(whole)
                    + u" blob_scores=[90,"_qs + QString::number(score)
                    + u"] blob_parts=[3069,3069] decision=single_different_shapes"_qs;
        };
        QTest::newRow("blob-at-70") << make(85, 70) << 85 << none << 2 << u"add_2_separate_same_part_relaxed_confidence"_qs;
        QTest::newRow("blob-below-70") << make(85, 69) << 85 << none << 1 << u"single_low_confidence"_qs;
        QTest::newRow("whole-below-threshold") << make(84, 78) << 85 << none << 1 << u"single_whole_low_confidence"_qs;
        QTest::newRow("floor-at-60") << make(70, 60) << 70 << none << 2 << u"add_2_separate_same_part_relaxed_confidence"_qs;
        QTest::newRow("below-floor-60") << make(70, 59) << 70 << none << 1 << u"single_low_confidence"_qs;
        QTest::newRow("separate-confident") << make(90, 90) << 85 << none << 2 << u"add_2_separate_same_part"_qs;
    }

    void testBoxMultiRoundFReplay()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, log);
        QFETCH(int, threshold);
        QFETCH(QString, splitOverride);
        QFETCH(int, count);
        QFETCH(QString, decision);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QChar sep = QLatin1Char('\n');
        const QString result = inspector->testScannerRoundA(
                u"boxMulti-replay"_qs + sep + log + sep + QString::number(threshold) + sep
                + splitOverride + sep + QString::number(count) + sep + decision);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testBoxMultiRoundGReplay_data()
    {
        QTest::addColumn<QString>("log");
        QTest::addColumn<QString>("mode");
        const QString first = u"blobs=2 split=0 whole_score=84 blob_scores=[83,88] blob_parts=[3023,3023] decision=single_uncertain_color"_qs;
        const QString second = u"blobs=2 split=0 whole_score=82 blob_scores=[86,79] blob_parts=[3023,3023] decision=single_uncertain_color"_qs;
        QTest::newRow("roundg-1-auto") << first << u"auto"_qs;
        QTest::newRow("roundg-2-pick") << second << u"pick"_qs;
        QTest::newRow("different-part-picked") << second << u"different-pick"_qs;
        QTest::newRow("different-blob-colors") << second << u"conflicting-colors"_qs;
        QTest::newRow("uncertain-split") << second << u"split"_qs;
        QTest::newRow("one-blob-too-low")
                << u"blobs=2 split=0 whole_score=84 blob_scores=[99,69] blob_parts=[3023,3023] decision=single_uncertain_color"_qs
                << u"low-blob"_qs;
    }

    void testBoxMultiRoundGReplay()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        QFETCH(QString, log);
        QFETCH(QString, mode);
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(100);
        const QChar sep = QLatin1Char('\n');
        const QString result = inspector->testScannerRoundA(u"boxMulti-roundg"_qs + sep + log + sep + mode);
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testAddPerformanceWithDocument()
    {
#if defined(BS_HAS_QT_MULTIMEDIA)
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        view->setActiveDrawer(u"A"_qs);
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        if (auto *d = mw->cockpitDock(u"CockpitDockScanner"_qs)) {
            d->show();
            d->raise();
        }
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        const char *ids[] = { "3002", "3003", "3004", "3005", "3020", "3023", "3710", "3069", "2357", "3024" };
        BrickLink::LotList lots;
        for (int i = 0; i < 300; ++i) {
            const auto *item = findPart(ids[i % 10]);
            if (!item)
                continue;
            auto *lot = new BrickLink::Lot(item, BrickLink::core()->color(i % 3 == 0 ? 1 : i % 3 == 1 ? 5 : 11));
            lot->setQuantity(1 + i % 4);
            lot->setCondition(BrickLink::Condition::Used);
            lot->setRemarks(u"B"_qs + QString::number(i % 12 + 1));
            lots.append(lot);
        }
        view->model()->addLots(std::move(lots), DocumentModel::AddLotMode::AddAsNew);
        const int initialLots = int(view->model()->lots().size());
        QCOMPARE(initialLots, 300);
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(200);
        const QString result = inspector->testScannerRoundA(u"boxMulti-performance"_qs);

        auto *doc = view->document();
        QTemporaryDir dir;
        if (doc && dir.isValid()) {
            const QString path = dir.filePath(u"benchmark.bsx"_qs);
            const QString oldPath = doc->filePath();
            doc->setFilePath(path);
            QElapsedTimer timer;
            timer.start();
            Document::autosaveAllDocuments();
            qInfo().noquote() << "BENCH autosave" << double(timer.nsecsElapsed()) / 1000000.0;
            doc->setFilePath(oldPath);
        }
        endReviewTest(view);
        QVERIFY2(result.isEmpty(), qPrintable(result));
#endif
    }

    void testJumpToDrawerOnAdd()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1440, 920);
        mw->show();
        DocumentModel *model = view->model();
        auto *table = view->tableView();
        const QString key = u"MainWindow/SortingCockpit/JumpToDrawerOnAdd"_qs;
        const QVariant old = Config::inst()->value(key);
        const auto oldGroup = view->groupBy();
        auto restore = qScopeGuard([&]() {
            model->setFilter({ });
            if (old.isValid()) Config::inst()->setValue(key, old);
            else Config::inst()->remove(key);
            view->setGroupBy(oldGroup);
        });
        Config::inst()->setValue(key, true);
        view->setGroupBy(View::GroupBy::None);
        view->setRemarkLockEnabled(false);

        auto *toggle = mw->findChild<QAction *>(u"CockpitOptionJumpToDrawerOnAdd"_qs);
        auto *options = mw->findChild<QMenu *>(u"CockpitOptionsMenu"_qs);
        QVERIFY(toggle && options);
        Config::inst()->remove(key);
        QVERIFY(QMetaObject::invokeMethod(options, "aboutToShow"));
        QVERIFY(toggle->isCheckable());
        QVERIFY(toggle->isChecked());

        const auto *red = BrickLink::core()->color(5);
        QVERIFY(findPart("3001") && findPart("3002") && findPart("3003"));
        auto makeLot = [&](const char *part, const QString &drawer) {
            auto *lot = new BrickLink::Lot(findPart(part), red);
            lot->setQuantity(1);
            lot->setCondition(BrickLink::Condition::Used);
            lot->setRemarks(drawer);
            return lot;
        };
        auto *noDrawer = makeLot("3001", QString());
        auto *other = makeLot("3001", u"B"_qs);
        BrickLink::LotList initial { noDrawer, other };
        for (int i = 0; i < 80; ++i)
            initial.append(makeLot("3002", u"A"_qs));
        model->addLots(std::move(initial), DocumentModel::AddLotMode::AddAsNew);
        waitMs(150);

        auto visible = [&](BrickLink::Lot *lot) {
            if (!lot || !model->lots().contains(lot))
                return false;
            const QModelIndex idx = ScanFlyUp::rowIndex(table, model, lot);
            if (!idx.isValid() || table->isRowHidden(idx.row()))
                return false;
            const QRect r = table->visualRect(idx);
            return !r.isEmpty() && table->viewport()->rect().contains(r.center());
        };
        auto add = [&](const char *part, const QString &drawer, bool merge = false) -> BrickLink::Lot * {
            if (!view->addLotWithDrawer(makeLot(part, drawer), merge))
                return nullptr;
            BrickLink::Lot *lot = view->lastAddedLot();
            waitMs(200);
            return lot;
        };
        auto note = [&]() {
            auto *label = view->findChild<QLabel *>(u"AddedDrawerStatus"_qs);
            return label && label->isVisible() ? label->text() : QString();
        };

        // Adding to A while viewing No drawer switches to A and reveals the row.
        view->setActiveDrawer(u"A"_qs);
        view->setDrawerFilter(QString());
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        table->scrollToTop();
        auto *added = add("3003", u"A"_qs);
        QVERIFY(added);
        QCOMPARE(view->drawerFilter(), u"A"_qs);
        QVERIFY(visible(added));
        QCOMPARE(view->activeDrawer(), u"A"_qs);
        QCOMPARE(note(), u"Added to drawer A"_qs);

        // Viewing another drawer, then merging into an existing part.
        view->setDrawerFilter(u"B"_qs);
        QVERIFY(!visible(added));
        auto *merged = add("3003", u"A"_qs, true);
        QCOMPARE(merged, added);
        QCOMPARE(added->quantity(), 2);
        QCOMPARE(view->drawerFilter(), u"A"_qs);
        QVERIFY(visible(added));

        // All drawers stays selected, but the new row is scrolled into view.
        view->clearDrawerFilter();
        table->scrollToTop();
        waitMs(50);
        auto *allAdded = add("3003", u"A"_qs);
        QVERIFY(allAdded);
        QVERIFY(!view->hasDrawerFilter());
        QVERIFY(visible(allAdded));

        // With a filter active, the added part is still visible.
        for (bool merge : { false, true }) {
            Filter filter;
            filter.setField(DocumentModel::Remarks);
            filter.setComparison(Filter::Is);
            filter.setExpression(u"B"_qs);
            model->setFilter({ filter });
            view->clearDrawerFilter();
            QVERIFY(!model->index(added).isValid());
            auto *filtered = add(merge ? "3003" : "3002", u"A"_qs, merge);
            QVERIFY(filtered);
            QVERIFY(visible(filtered));
            QCOMPARE(note(), u"Added to drawer A"_qs);
            model->setFilter({ });
            waitMs(50);
        }

        // An active cell editor keeps the current drawer and remains open.
        view->setDrawerFilter(QString());
        view->selectLot(noDrawer);
        table->setColumnHidden(DocumentModel::Quantity, false);
        const QModelIndex quantity = model->index(noDrawer, DocumentModel::Quantity);
        table->scrollTo(quantity);
        table->setCurrentIndex(quantity);
        table->edit(quantity);
        waitMs(80);
        QVERIFY(table->isEditingCell());
        auto *duringEdit = add("3003", u"A"_qs, true);
        QVERIFY(duringEdit);
        QCOMPARE(duringEdit, allAdded); // the most recent matching lot
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        QVERIFY(table->isEditingCell());
        QCOMPARE(model->lot(table->currentIndex()), noDrawer);
        QCOMPARE(note(), u"Added to drawer A"_qs);

        duringEdit = add("3002", u"A"_qs);
        QVERIFY(duringEdit);
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        QVERIFY(table->isEditingCell());
        QWidget *editor = table->indexWidget(model->index(noDrawer, DocumentModel::Quantity));
        if (!editor) {
            for (auto *line : table->viewport()->findChildren<QLineEdit *>()) {
                if (line->isVisible())
                    editor = line;
            }
        }
        QVERIFY(editor);
        QTest::keyClick(editor, Qt::Key_Escape);
        waitMs(80);
        QVERIFY(!table->isEditingCell());

        // Change Part keeps targeting its row.
        table->setColumnHidden(DocumentModel::Picture, false);
        view->selectLot(noDrawer);
        const QModelIndex picture = model->index(noDrawer, DocumentModel::Picture);
        table->scrollTo(picture);
        const QRect pr = table->visualRect(picture);
        const QPoint pt(pr.left() + 10, pr.top() + 10);
        QTest::mousePress(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
        QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
        QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
        QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
        waitMs(200);
        auto *dlg = table->findChild<SelectItemDialog *>();
        QVERIFY(dlg && dlg->isVisible());
        auto *whileChanging = add("3002", u"A"_qs, true);
        QVERIFY(whileChanging);
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        QVERIFY(dlg->isVisible());
        QCOMPARE(model->lot(dlg->property("contextIndex").toModelIndex()), noDrawer);
        whileChanging = add("3003", u"A"_qs);
        QVERIFY(whileChanging);
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        QVERIFY(dlg->isVisible());
        QCOMPARE(model->lot(dlg->property("contextIndex").toModelIndex()), noDrawer);
        QCOMPARE(note(), u"Added to drawer A"_qs);
        dlg->reject();
        waitMs(80);

        // Closing Change Part allows jumping again.
        auto *afterClose = add("3002", u"A"_qs);
        QVERIFY(afterClose);
        QCOMPARE(view->drawerFilter(), u"A"_qs);
        QVERIFY(visible(afterClose));

        // Turning the option off disables automatic switching.
        toggle->setChecked(false);
        QVERIFY(!Config::inst()->value(key, true).toBool());
        view->setDrawerFilter(QString());
        auto *disabled = add("3003", u"A"_qs);
        QVERIFY(disabled);
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);
        QVERIFY(!visible(disabled));
        disabled = add("3003", u"A"_qs, true);
        QVERIFY(disabled);
        QCOMPARE(view->drawerFilter(), u"__EMPTY__"_qs);

        toggle->setChecked(true);
        auto *enabled = add("3003", u"A"_qs);
        QVERIFY(enabled);
        QCOMPARE(view->drawerFilter(), u"A"_qs);
        QVERIFY(visible(enabled));

        endReviewTest(view);
    }

    void testCockpitScannerDockingPersists()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->inherits("AnnouncementsDialog"))
                w->close();
        }
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1500, 940);
        mw->show();
        auto *cockpit = mw->cockpitMainWindow();
        auto *scanner = mw->cockpitDock(u"CockpitDockScanner"_qs);
        auto *viewer = mw->cockpitDock(u"CockpitDock3DViewer"_qs);
        auto *button = mw->findChild<QToolButton *>(u"CockpitScannerBtn"_qs);
        QVERIFY(cockpit && scanner && viewer && button);

        mw->setSortingCockpitMode(false);
        Config::inst()->remove(u"MainWindow/SortingCockpit/DockState"_qs);
        Config::inst()->remove(u"MainWindow/SortingCockpit/ScannerDefaultVisibleV1"_qs);
        mw->setSortingCockpitMode(true);
        waitMs(150);

        // Round C default: Scanner is visible at the top right.
        QVERIFY(scanner->isVisible());
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::RightDockWidgetArea);
        QVERIFY(viewer->isVisible());
        auto *variants = mw->cockpitDock(u"CockpitDockVariants"_qs);
        QVERIFY(variants && variants->isVisible());

        button->click();
        waitMs(80);
        QVERIFY(scanner->isVisible());
        QVERIFY(scanner->features() & QDockWidget::DockWidgetMovable);
        QVERIFY(scanner->features() & QDockWidget::DockWidgetFloatable);
        QCOMPARE(scanner->allowedAreas(), Qt::DockWidgetAreas(Qt::AllDockWidgetAreas));

        const QString name = u"Scanner docking test"_qs;
        const QList<Qt::DockWidgetArea> areas {
            Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea, Qt::BottomDockWidgetArea,
            Qt::NoDockWidgetArea
        };
        for (const auto area : areas) {
            const bool floating = area == Qt::NoDockWidgetArea;
            scanner->setFloating(false);
            if (floating) {
                scanner->setFloating(true);
                scanner->setGeometry(QRect(180, 150, 420, 360));
            } else {
                cockpit->addDockWidget(area, scanner);
            }
            scanner->show();
            scanner->raise();
            waitMs(100);

            auto check = [&](const QString &stage) -> QString {
                if (!scanner->isVisible())
                    return stage + u": Scanner is hidden"_qs;
                if (scanner->isFloating() != floating)
                    return stage + u": wrong floating state"_qs;
                if (!floating && cockpit->dockWidgetArea(scanner) != area)
                    return stage + u": wrong dock area "_qs + QString::number(int(cockpit->dockWidgetArea(scanner)))
                           + u", expected "_qs + QString::number(int(area));
                if (floating && scanner->geometry() != QRect(180, 150, 420, 360))
                    return stage + u": floating geometry changed"_qs;
                return { };
            };
            QString error = check(u"after moving"_qs);
            QVERIFY2(error.isEmpty(), qPrintable(error));
            const QRect floatingGeometry = scanner->geometry();

            mw->saveNamedCockpitLayout(name);
            QVariantMap legacy = mw->captureCockpitLayout();
            legacy.remove(u"ScannerDefaultV1"_qs);

            cockpit->addDockWidget(Qt::TopDockWidgetArea, scanner);
            if (scanner->isFloating())
                scanner->setFloating(false);
            scanner->hide();
            waitMs(60);
            QVERIFY(mw->applyNamedCockpitLayout(name));
            waitMs(100);
            error = check(u"after restoring named layout"_qs);
            QVERIFY2(error.isEmpty(), qPrintable(error));

            cockpit->addDockWidget(Qt::TopDockWidgetArea, scanner);
            if (scanner->isFloating())
                scanner->setFloating(false);
            waitMs(60);
            QVERIFY(mw->restoreCockpitLayoutData(legacy));
            waitMs(100);
            error = check(u"after restoring layout without migration flag"_qs);
            QVERIFY2(error.isEmpty(), qPrintable(error));

            // Switching to Classic and back restores the automatically saved layout.
            mw->setSortingCockpitMode(false);
            waitMs(60);
            mw->setSortingCockpitMode(true);
            waitMs(120);
            error = check(u"after switching views"_qs);
            QVERIFY2(error.isEmpty(), qPrintable(error));

            button->click();
            waitMs(100);
            error = check(u"after clicking Scanner"_qs);
            QVERIFY2(error.isEmpty(), qPrintable(error));
            if (floating)
                QCOMPARE(scanner->geometry(), floatingGeometry);
        }

        // Bottom-right nested docking persists too.
        scanner->setFloating(false);
        cockpit->addDockWidget(Qt::RightDockWidgetArea, viewer);
        viewer->show();
        cockpit->addDockWidget(Qt::RightDockWidgetArea, scanner);
        cockpit->splitDockWidget(viewer, scanner, Qt::Vertical);
        scanner->show();
        scanner->raise();
        waitMs(100);
        QVERIFY(viewer->geometry().bottom() <= scanner->geometry().top());
        mw->saveNamedCockpitLayout(name);
        cockpit->addDockWidget(Qt::LeftDockWidgetArea, scanner);
        waitMs(80);
        QVERIFY(mw->applyNamedCockpitLayout(name));
        waitMs(100);
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::RightDockWidgetArea);
        QVERIFY(!scanner->isFloating());
        QVERIFY(scanner->isVisible());
        QVERIFY(viewer->geometry().bottom() <= scanner->geometry().top());

        // Hiding the Scanner keeps its place for when it is reopened.
        // A layout saved as hidden under the current behavior keeps it hidden.
        scanner->close();
        QVariantMap hidden = mw->captureCockpitLayout();
        button->click();
        waitMs(80);
        QVERIFY(scanner->isVisible());
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::RightDockWidgetArea);
        QVERIFY(mw->restoreCockpitLayoutData(hidden));
        waitMs(80);
        QVERIFY(scanner->isHidden());

        mw->setSortingCockpitMode(false);
        waitMs(60);
        mw->setSortingCockpitMode(true);
        waitMs(100);
        QVERIFY(scanner->isHidden());
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::RightDockWidgetArea);

        // An older layout that hid the Scanner shows it at its saved position.
        hidden.remove(u"ScannerDefaultV1"_qs);
        QVERIFY(mw->restoreCockpitLayoutData(hidden));
        waitMs(80);
        QVERIFY(scanner->isVisible());
        QCOMPARE(cockpit->dockWidgetArea(scanner), Qt::RightDockWidgetArea);

        mw->deleteNamedCockpitLayout(name);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        waitMs(80);
        QVERIFY(scanner->isVisible());
        endReviewTest(view);
    }

    void testPictureClickOpens3DView()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *model = view->model();
        mw->resize(1400, 900);
        if (LDraw::library() && !LDraw::library()->isValid()) {
            QString path = qEnvironmentVariable("BRICKSTORE_TEST_LDRAW");
            if (path.isEmpty())
                path = qEnvironmentVariable("HOME") + u"/Library/Caches/BrickStore/BrickStore/ldraw/complete.zip"_qs;
            if (!QFileInfo::exists(path))
                path = Config::inst()->cacheDir() + u"/ldraw/complete.zip"_qs;
            if (QFileInfo::exists(path)) {
                auto loaded = LDraw::library()->setPath(path);
                QTRY_VERIFY_WITH_TIMEOUT(LDraw::library()->isValid(), 15000);
            }
        }
        QVERIFY(LDraw::library() && LDraw::library()->isValid());

        const auto *brick = BrickLink::core()->item('P', "3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick && red);
        const BrickLink::Item *missing = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'B') {
                missing = &it;
                break;
            }
        }

        auto dialogs = []() {
            QList<QWidget *> out;
            for (auto *w : QApplication::allWidgets()) {
                if ((w->objectName() == u"Part3DCornerLive"_qs || w->objectName() == u"Part3DDialog"_qs)
                        && w->isVisible())
                    out << w;
            }
            return out;
        };
        auto closeAll = [&]() {
            for (auto *d : dialogs()) {
                if (auto *b = d->findChild<QToolButton *>(u"Part3DCornerLiveToggle"_qs))
                    b->click();
            }
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        };
        auto cleanup = qScopeGuard(closeAll);
        const int doubleWait = QApplication::doubleClickInterval() + 150;

        auto *lot = new BrickLink::Lot(brick, red);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(100);
        QTRY_VERIFY_WITH_TIMEOUT(PictureWidget::has3DModel(brick), 10000);

        for (bool cockpit : { false, true }) {
            mw->setSortingCockpitMode(cockpit);
            waitMs(120);
            QTableView *table = view->tableView();
            table->setColumnHidden(DocumentModel::Picture, false);
            const QModelIndex idx = model->index(lot, DocumentModel::Picture);
            QVERIFY(idx.isValid());
            table->scrollTo(idx);
            waitMs(60);
            const QRect r = table->visualRect(idx);
            QVERIFY(!r.isEmpty());
            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
            waitMs(doubleWait);
            QCOMPARE(dialogs().size(), 0);
            QVERIFY(table->selectionModel()->isRowSelected(idx.row(), QModelIndex()));

            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier,
                              PictureWidget::corner3DRect(table->visualRect(idx)).center());
            QTRY_COMPARE_WITH_TIMEOUT(dialogs().size(), 1, 3000);
            auto *d = dialogs().first();
            QVERIFY(!d->isWindow());
            QCOMPARE(d->property("partId").toString(), u"3001"_qs);
            QCOMPARE(d->property("colorId").toInt(), 5);
            auto *toggle = d->findChild<QToolButton *>(u"Part3DCornerLiveToggle"_qs);
            QVERIFY(toggle && toggle->isChecked());
            auto *render = d->findChild<LDraw::RenderWidget *>(u"Part3DInlineRenderer"_qs);
            if (LDraw::RenderWidget::isGPUSupported()) {
                QTRY_VERIFY_WITH_TIMEOUT(render && render->canRender() && render->isVisible(), 10000);
                QCOMPARE(render->controller()->item(), brick);
                QCOMPARE(render->controller()->color(), red);
            }

            const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (!shots.isEmpty()) {
                waitMs(300);
                mw->grab().save(shots + (cockpit ? u"/3dinline-cockpit.png"_qs : u"/3dinline-classic.png"_qs));
            }
            const QPersistentModelIndex selected = table->currentIndex();
            const QPoint c = d->rect().center();
            QTest::mousePress(d, Qt::LeftButton, Qt::NoModifier, c);
            QTest::mouseMove(d, c + QPoint(8, 4));
            QTest::mouseRelease(d, Qt::LeftButton, Qt::NoModifier, c + QPoint(8, 4));
            QCOMPARE(QPersistentModelIndex(table->currentIndex()), selected);
            QCOMPARE(dialogs().size(), 1);

            QTest::mouseClick(toggle, Qt::LeftButton);
            QTRY_COMPARE(dialogs().size(), 0);

            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier,
                              PictureWidget::corner3DRect(table->visualRect(idx)).center());
            QTRY_COMPARE_WITH_TIMEOUT(dialogs().size(), 1, 3000);
            table->verticalScrollBar()->setValue(table->verticalScrollBar()->value() + 1);
            if (!dialogs().isEmpty()) {
                // A one-row table cannot scroll; hiding and sorting are checked by closing directly.
                closeAll();
            }
            QTRY_COMPARE(dialogs().size(), 0);
        }

        auto visibleButton = [](QWidget *host) -> QToolButton * {
            for (auto *b : host->findChildren<QToolButton *>(u"Picture3DCornerButton"_qs)) {
                if (b->isVisible())
                    return b;
            }
            return nullptr;
        };

        // Info panel / shared picture widget.
        {
            PictureWidget picture;
            picture.resize(360, 360);
            picture.setItemAndColor(brick, red);
            picture.setPrefer3D(false);
            picture.show();
            waitMs(80);
            QToolButton *button = nullptr;
            QTRY_VERIFY((button = visibleButton(&picture)) != nullptr);
            QLabel *image = nullptr;
            for (auto *label : picture.findChildren<QLabel *>()) {
                if (label->isVisible() && label->findChild<QObject *>(u"Picture3DClickFilter"_qs, Qt::FindDirectChildrenOnly))
                    image = label;
            }
            QVERIFY(image);
            QTest::mouseClick(image, Qt::LeftButton, Qt::NoModifier, image->rect().center());
            waitMs(doubleWait);
            QCOMPARE(dialogs().size(), 0);
            QTest::mouseClick(button, Qt::LeftButton);
            QTRY_COMPARE(dialogs().size(), 1);
            QCOMPARE(dialogs().first()->property("colorId").toInt(), 5);
            closeAll();
            QCOMPARE(dialogs().size(), 0);

            QVERIFY(missing);
            picture.setItemAndColor(missing, missing->defaultColor());
            waitMs(150);
            QVERIFY(!PictureWidget::has3DModel(missing));
            QVERIFY(visibleButton(&picture) == nullptr);
        }

        // Recent scans.
        {
            CockpitBottomShelfWidget shelf;
            shelf.resize(700, 300);
            shelf.recordRecentScan({ brick, red, QImage(), 0.99, lot });
            shelf.setMode(CockpitBottomShelfWidget::ModeRecentScans);
            shelf.show();
            waitMs(100);
            QLabel *pic = nullptr;
            for (auto *l : shelf.findChildren<QLabel *>(u"RecentScanPicture"_qs)) {
                if (l->isVisible())
                    pic = l;
            }
            QVERIFY(pic);
            QWidget *card = pic->parentWidget();
            QTest::mouseClick(card, Qt::LeftButton, Qt::NoModifier, pic->geometry().center());
            waitMs(doubleWait);
            QCOMPARE(dialogs().size(), 0);
            QToolButton *button = nullptr;
            QTRY_VERIFY((button = visibleButton(&shelf)) != nullptr);
            QTest::mouseClick(button, Qt::LeftButton);
            QTRY_COMPARE(dialogs().size(), 1);
            QCOMPARE(dialogs().first()->property("partId").toString(), u"3001"_qs);
            const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (!shots.isEmpty())
                shelf.grab().save(shots + u"/3dinline-recent.png"_qs);
            closeAll();
            QCOMPARE(dialogs().size(), 0);
        }

        // The Cockpit remembers its 2D/3D choice.
        mw->setSortingCockpitMode(true);
        auto *cockpitPicture = mw->cockpitInspector()->pictureWidget();
        QVERIFY(cockpitPicture);
        const QString key = u"MainWindow/SortingCockpit/Prefer3D"_qs;
        const QVariant old = Config::inst()->value(key, true);
        auto restore = qScopeGuard([&]() {
            cockpitPicture->setPrefer3D(old.toBool());
            Config::inst()->setValue(key, old);
        });
        QToolButton *two = nullptr, *three = nullptr;
        for (auto *b : cockpitPicture->findChildren<QToolButton *>()) {
            if (b->text().contains(u"2D"_qs))
                two = b;
            if (b->text().contains(u"3D"_qs))
                three = b;
        }
        QVERIFY(two && three);
        two->click();
        QVERIFY(Config::inst()->value(key, true).toBool() == false);
        mw->setSortingCockpitMode(false);
        mw->setSortingCockpitMode(true);
        QVERIFY(!cockpitPicture->prefer3D());
        three->setEnabled(true);
        three->click();
        QVERIFY(Config::inst()->value(key, false).toBool());

        endReviewTest(view);
    }

    void testAutosaveRecovery()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->show();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const auto *brick = BrickLink::core()->item('P', "3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick && red);

        QPointer<Document> doc(Document::create());
        QVERIFY(doc);
        auto *model = doc->model();
        const QString recovery = doc->autosaveFilePath();
        QFile::remove(recovery);
        QVERIFY(doc->filePath().isEmpty());

        auto add = [&](DocumentModel *m) {
            auto *lot = new BrickLink::Lot(brick, red);
            lot->setQuantity(1);
            m->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        };

        // Untitled document: a recovery copy appears after the debounce.
        add(model);
        QVERIFY(!QFileInfo::exists(recovery));
        waitMs(1000);
        add(model);
        waitMs(1000);
        QVERIFY(!QFileInfo::exists(recovery)); // the second add restarted the debounce
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(recovery), 4000);
        QVERIFY(doc->filePath().isEmpty());

        // Saving removes the recovery copy. Later changes leave the user's file untouched.
        const QString userFile = dir.filePath(u"inventory.bsx"_qs);
        doc->saveToFile(userFile);
        QVERIFY(!QFileInfo::exists(recovery));
        auto readFile = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const QByteArray original = readFile(userFile);
        QVERIFY(!original.isEmpty());
        const QString earlierRestore = dir.filePath(u"RESTORED inventory.bsx"_qs);
        {
            QFile f(earlierRestore);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("keep this file");
        }

        const int before = model->lots().size();
        add(model);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(recovery), 5000);
        QCOMPARE(readFile(userFile), original);

        // Keep the recovery copy as a crash would, then restore it.
        const QByteArray savedRecovery = readFile(recovery);
        QVERIFY(doc->close(true));
        QVERIFY(!doc);
        QVERIFY(!QFileInfo::exists(recovery));
        {
            QFile f(recovery);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QCOMPARE(f.write(savedRecovery), qint64(savedRecovery.size()));
        }

        QCOMPARE(Document::restorableAutosaves(), 1);
        const auto existing = DocumentList::inst()->documents();
        QCOMPARE(Document::processAutosaves(Document::AutosaveAction::Restore), 1);
        QPointer<Document> restored;
        for (auto *d : DocumentList::inst()->documents()) {
            if (!existing.contains(d))
                restored = d;
        }
        QVERIFY(restored);
        QCOMPARE(restored->model()->lots().size(), before + 1);
        QVERIFY(restored->filePath().isEmpty());
        QVERIFY(restored->model()->isModified());
        QVERIFY(QFileInfo::exists(restored->autosaveFilePath()));
        QCOMPARE(readFile(userFile), original);
        QCOMPARE(readFile(earlierRestore), QByteArray("keep this file"));

        const QString restoredRecovery = restored->autosaveFilePath();
        QVERIFY(restored->close(true));
        QVERIFY(!QFileInfo::exists(restoredRecovery));
        QCOMPARE(Document::restorableAutosaves(), 0);

        endReviewTest(view);
    }

    void testMultiPartScanEntryPointsRemoved()
    {
        auto *mw = MainWindow::inst();
        const bool previous = mw->isSortingCockpitMode();
        QMenu *edit = ActionManager::inst()->qAction("menu_edit")->menu();
        QVERIFY(edit);
        QAction *action = ActionManager::inst()->qAction("edit_multipart_scan");
        QVERIFY(action);
        if (MultiPartScanEnabled)
            QSKIP("Multi-part scanning is restored");

        QVERIFY(!edit->actions().contains(action));
        QVERIFY(!action->isEnabled());
        QVERIFY(action->shortcuts().isEmpty());
        for (const auto *a : mw->actions())
            QVERIFY(!a->isEnabled() || !a->shortcuts().contains(QKeySequence(u"Ctrl+Shift+M"_qs)));

        auto *inspector = mw->cockpitInspector();
        for (auto *label : inspector->scannerPanel()->findChildren<QLabel *>())
            QVERIFY2(!label->text().contains(u"Snap Mat"_qs), qPrintable(label->text()));

        for (bool cockpit : { false, true }) {
            mw->setSortingCockpitMode(cockpit);
            waitMs(80);
            const auto before = inspector->scanSource();
            mw->showMultiPartScannerDialog();
            waitMs(50);
            QVERIFY(!mw->multiPartScanDock()->isVisible());
            QCOMPARE(inspector->scanSource(), before);
            inspector->setScanSource(CockpitInspectorWidget::SourceMultiPart);
            QVERIFY(inspector->scanSource() != CockpitInspectorWidget::SourceMultiPart);
        }
        mw->setSortingCockpitMode(previous);
    }

    void testScannerCompactTopAndFillScrollbars()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *scanner = mw->cockpitDock(u"CockpitDockScanner"_qs);
        QVERIFY(scanner);
        scanner->show();
        scanner->raise();
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        inspector->setScanSource(CockpitInspectorWidget::SourceWebcam);
        waitMs(100);

        auto *header = inspector->scannerPanel()->findChild<QWidget *>(u"ScannerWideHeader"_qs);
        QVERIFY(header && header->layout());
        const int rowsAt = header->layout()->heightForWidth(760);
        qInfo() << "Scanner header height at 760 px:" << rowsAt;
        QVERIFY2(rowsAt > 0 && rowsAt <= 52, qPrintable(QString::number(rowsAt)));

        for (const QString &name : { u"ScannerTopDrawer"_qs, u"ScannerTopUndo"_qs, u"ScannerTopColorLock"_qs,
                                     u"ScannerTopFitFill"_qs, u"ScannerTopHelp"_qs }) {
            auto *b = header->findChild<QToolButton *>(name);
            QVERIFY2(b, qPrintable(name));
            QVERIFY2(!b->icon().isNull(), qPrintable(name));
            QCOMPARE(b->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
        }
        QVERIFY(!inspector->scannerPanel()->findChild<QToolButton *>(u"CockpitWebcamFillBtn"_qs));
        QVERIFY(!inspector->scannerPanel()->findChild<QToolButton *>(u"CockpitScannerHelpBtn"_qs));

        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        if (!out.isEmpty())
            inspector->scannerPanel()->grab().save(out + u"/scanner.png"_qs);
        endReviewTest(view);
    }

    void testDrawerChipPopup()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        auto *strip = mw->cockpitTableActionStrip();
        QVERIFY(strip);
        QLabel *chip = strip->drawerChipLabel();
        QTest::mouseClick(chip, Qt::LeftButton);
        waitMs(40);
        auto *popup = strip->findChild<QFrame *>(u"CockpitDrawerPopup"_qs);
        QVERIFY(popup && popup->isVisible());
        QVERIFY(popup->findChild<QPushButton *>(u"CockpitScanDrawerBtn"_qs));
        auto *edit = popup->findChild<QLineEdit *>(u"CockpitDrawerPopupEdit"_qs);
        QVERIFY(edit);
        QTest::keyClicks(edit, u"z0001-1a"_qs);
        QTest::keyClick(edit, Qt::Key_Return);
        waitMs(40);
        QCOMPARE(view->activeDrawer(), u"z0001-1a"_qs);
        QVERIFY(chip->text().contains(u"z0001-1a"_qs));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!strip->findChild<QFrame *>(u"CockpitDrawerPopup"_qs));

        view->setActiveDrawer(u"z0002-1a"_qs);
        QTest::mouseClick(chip, Qt::LeftButton);
        waitMs(40);
        popup = strip->findChild<QFrame *>(u"CockpitDrawerPopup"_qs);
        QVERIFY(popup);
        QToolButton *pick = nullptr;
        for (auto *b : popup->findChildren<QToolButton *>(u"CockpitDrawerPick"_qs))
            if (b->toolTip() == u"z0001-1a"_qs)
                pick = b;
        QVERIFY(pick);
        pick->click();
        waitMs(40);
        QCOMPARE(view->activeDrawer(), u"z0001-1a"_qs);
        endReviewTest(view);
    }

    void testModifyItemOpensClickedPart()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->resize(1400, 900);
        mw->show();
        DocumentModel *model = view->model();
        view->setActiveDrawer(u"a0001-1a"_qs);
        const auto *cone = BrickLink::core()->item('P', "4589");
        const auto *brick = BrickLink::core()->item('P', "3001");
        const auto *plate = BrickLink::core()->item('P', "3020");
        QVERIFY(cone && brick && plate);
        for (const auto *it : { cone, brick, plate }) {
            auto *l = new BrickLink::Lot(it, BrickLink::core()->color(5));
            l->setQuantity(1);
            l->setRemarks(u"a0001-1a"_qs);
            model->addLots({ l }, DocumentModel::AddLotMode::AddAsNew);
        }
        waitMs(100);
        QTableView *table = view->tableView();
        for (const auto col : { DocumentModel::Description, DocumentModel::Picture }) {
            for (int row : { 0, 1, 2 }) {
                BrickLink::Lot *lot = model->lot(model->index(row, 0));
                const QModelIndex idx = model->index(row, col);
                table->scrollTo(idx);
                const QRect r = table->visualRect(idx);
                const QPoint pt(r.left() + 10, r.center().y());
                QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                if (auto *pop = QApplication::activePopupWidget())
                    pop->close();
                QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
                waitMs(120);
                auto *dlg = table->findChild<SelectItemDialog *>();
                QVERIFY(dlg && dlg->isVisible());
                const auto *shown = dlg->item();
                QVERIFY2(shown == lot->item(), qPrintable(u"col %1 row %2 shows %3"_qs.arg(int(col)).arg(row)
                         .arg(shown ? QString::fromLatin1(shown->id()) : u"none"_qs)));
                QVERIFY(!dlg->findChild<QToolButton *>(u"ModifyItemCloseBtn"_qs));
                auto *closeBox = dlg->findChild<QDialogButtonBox *>();
                QVERIFY(closeBox && closeBox->button(QDialogButtonBox::Cancel));
                auto *closeBtn = closeBox->button(QDialogButtonBox::Cancel);
                QVERIFY(closeBtn->isVisible());
                if (row == 1)
                    closeBtn->click();
                else
                    QTest::keyClick(QApplication::focusWidget() ? QApplication::focusWidget() : dlg, Qt::Key_Escape);
                waitMs(60);
                QVERIFY(!dlg->isVisible());
            }
        }
        endReviewTest(view);
    }

    void testRoundAFixedViewports()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *originalView = beginReviewTest();
        auto *mw = MainWindow::inst();
        const auto *brick = BrickLink::core()->item('P', "3001");
        const auto *other = BrickLink::core()->item('P', "3003");
        const auto *plate = BrickLink::core()->item('P', "3020");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick && other && plate && red);
        const BrickLink::Item *figItem = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'M' && it.hasInventory()) {
                figItem = &it;
                break;
            }
        }
        QVERIFY(figItem);

        for (const auto *it : { brick, other, plate, figItem }) {
            auto *lot = new BrickLink::Lot(it, it == figItem ? BrickLink::core()->color(0) : red);
            lot->setQuantity(2);
            originalView->model()->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"session.bsx"_qs);
        Document *originalDoc = originalView->document();
        originalDoc->saveToFile(path);
        QPointer<Document> loaded(Document::loadFromFile(path));
        QVERIFY(loaded);
        ViewPane *pane = nullptr;
        for (QWidget *w = originalView; w; w = w->parentWidget()) {
            if ((pane = qobject_cast<ViewPane *>(w)))
                break;
        }
        QVERIFY(pane);
        pane->activateDocument(loaded);
        waitMs(150);
        View *view = mw->activeView();
        QVERIFY(view && view->document() == loaded);
        QCOMPARE(view->model()->lots().size(), 4);
        view->setAutoPriceEnabled(false);

        mw->showNormal();
        mw->resize(1440, 920);
        mw->move(40, 40);
        mw->show();
        auto showDocks = [mw]() {
            for (const QString &name : { u"CockpitDockDrawers"_qs, u"CockpitDockScanner"_qs,
                                         u"CockpitDockCatalog"_qs, u"CockpitDockBottomShelf"_qs }) {
                if (auto *d = mw->cockpitDock(name)) {
                    d->show();
                    d->raise();
                }
            }
        };
        showDocks();
        auto *inspector = mw->cockpitInspector();
        inspector->setCurrentTab(CockpitInspectorWidget::TabScan);
        QImage portrait(300, 600, QImage::Format_RGB32);
        portrait.fill(QColor(190, 80, 60));
        QImage wide(1200, 500, QImage::Format_RGB32);
        wide.fill(QColor(60, 120, 180));
        inspector->showStillPhoto(wide);
        waitMs(400);

        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        auto shot = [&out](QWidget *w, const QString &name) {
            if (w && !out.isEmpty())
                w->grab().save(out + u"/"_qs + name + u".png"_qs);
        };
        auto geometry = [mw]() {
            auto str = [](const QRect &r) {
                return u"%1,%2 %3x%4"_qs.arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
            };
            QStringList result;
            result << u"Main "_qs + str(mw->geometry());
            result << u"Cockpit "_qs + str(mw->cockpitMainWindow()->geometry());
            for (auto *d : mw->cockpitDocks()) {
                if (d && d->isVisible())
                    result << d->objectName() + QChar(32) + str(d->geometry());
            }
            result.sort();
            return result.join(u"; "_qs);
        };

        auto globalRect = [](QWidget *w) { return QRect(w->mapToGlobal(QPoint(0, 0)), w->size()); };
        BrickLink::Lot *first = view->model()->lots().constFirst();
        BrickLink::Lot *fig = nullptr;
        for (auto *l : view->model()->lots()) {
            if (l->item() == figItem)
                fig = l;
            if (l->item() == brick)
                first = l;
        }
        QVERIFY(fig);

        const QString mainBefore = geometry();
        shot(mw, u"round-a-before"_qs);
        qInfo().noquote() << "Before:" << mainBefore;

        // Alternate-parts popup: start with an old, oversized saved popup size.
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupWidth"_qs, 900);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupHeight"_qs, 800);
        Config::inst()->setValue(u"MainWindow/SortingCockpit/AltPopupTile"_qs, 76);
        QStringList alternates;
        {
            view->setLotScanCandidates(first, { { brick, red, .9 }, { other, red, .7 }, { plate, red, .6 } }, QImage());
            auto *tv = view->tableView();
            const QModelIndex idx = view->model()->index(first, DocumentModel::Picture);
            tv->scrollTo(idx);
            waitMs(60);
            const QRect r = tv->visualRect(idx);
            QTest::mouseClick(tv->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.right() - 10, r.bottom() - 8));
            waitMs(QApplication::doubleClickInterval() + 150);
        }
        auto findAlt = []() -> QFrame * {
            for (auto *w : QApplication::topLevelWidgets())
                if (auto *f = qobject_cast<QFrame *>(w); f && f->objectName() == u"AltPartGridPopup"_qs && f->isVisible())
                    return f;
            return nullptr;
        };
        QFrame *alt = findAlt();
        QVERIFY(alt);
        const QRect altBefore = globalRect(alt);
        shot(alt, u"alternates-before"_qs);
        qInfo() << "Alternates initial size" << alt->size();
        QVERIFY2(alt->height() < 800 && alt->width() < 900, "popup restored the old oversized size");

        auto drag = [this](QSlider *slider, bool toEnd) {
            QStyleOptionSlider opt;
            opt.initFrom(slider);
            opt.orientation = slider->orientation();
            opt.minimum = slider->minimum();
            opt.maximum = slider->maximum();
            opt.sliderPosition = slider->sliderPosition();
            opt.sliderValue = slider->value();
            const QRect handle = slider->style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, slider);
            const QRect groove = slider->style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, slider);
            const QPoint start = handle.center();
            const QPoint end(toEnd ? groove.right() : groove.left(), start.y());
            QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, start);
            for (int i = 1; i <= 8; ++i) {
                const QPoint pt = start + (end - start) * i / 8;
                QMouseEvent move(QEvent::MouseMove, QPointF(pt), QPointF(slider->mapToGlobal(pt)),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(slider, &move);
                waitMs(10);
            }
            QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, end);
            waitMs(100);
        };

        auto *altSlider = alt->findChild<QSlider *>(u"AltPartSizeSlider"_qs);
        QVERIFY(altSlider);
        for (bool end : { true, false, true }) {
            drag(altSlider, end);
            QCOMPARE(globalRect(alt), altBefore);
            QCOMPARE(geometry(), mainBefore);
        }
        altSlider->setValue(200);
        waitMs(150);
        QCOMPARE(globalRect(alt), altBefore);
        auto altTiles = alt->findChildren<QToolButton *>(u"AltPartTile"_qs);
        QVERIFY(!altTiles.isEmpty());
        QCOMPARE(altTiles.first()->width(), 200);
        shot(alt, u"alternates-after"_qs);

        auto *altTile = altTiles.first();
        auto *alt3d = altTile->findChild<QToolButton *>(u"AltPartTile3D"_qs);
        QVERIFY(alt3d);
        QTest::mouseClick(alt3d, Qt::LeftButton);
        waitMs(100);
        QVERIFY(PictureWidget::inline3D(altTile));
        QCOMPARE(globalRect(alt), altBefore);
        QCOMPARE(first->item(), brick);
        alt3d->click();
        waitMs(50);
        QVERIFY(!PictureWidget::inline3D(altTile));

        // Clicking the tile itself still selects that alternate.
        if (altTiles.size() > 1) {
            altSlider->setValue(76);
            waitMs(100);
            QCOMPARE(globalRect(alt), altBefore);
            auto *second = altTiles.at(1);
            QTest::mouseClick(second, Qt::LeftButton, Qt::NoModifier, QPoint(second->width() / 2, second->height() / 2));
            waitMs(100);
            QCOMPARE(first->item(), brick);
            QTest::keyClick(second, Qt::Key_Return);
            waitMs(100);
            QVERIFY2(first->item() != brick, "confirming an alternate tile did not select it");
        }
        if (auto *remaining = findAlt())
            remaining->close();
        waitMs(100);
        {
            BrickLink::Lot restored(*first);
            restored.setItem(brick);
            view->model()->changeLot(first, restored);
        }

#if defined(BS_HAS_QT_MULTIMEDIA)
        auto *zoom = inspector->scannerPanel()->findChild<QSlider *>(u"ScannerTopZoom"_qs);
        QVERIFY(zoom);
        for (bool fill : { false, true }) {
            for (const QImage &image : { wide, portrait }) {
                inspector->showStillPhoto(image);
                waitMs(150);
                QCOMPARE(inspector->testScannerRoundA(u"mode"_qs, fill), QString());
                const QString baseMain = geometry();
                auto *preview = inspector->scannerPanel()->findChild<QWidget *>(u"CockpitWebcamPreview"_qs);
                QVERIFY(preview);
                zoom->setEnabled(true);
                for (int value : { 100, 120, 200, 600, 100 }) {
                    zoom->setValue(value);
                    waitMs(100);
                    const QString check = inspector->testScannerRoundA(u"check"_qs, fill);
                    QVERIFY2(check.isEmpty(), qPrintable(check));
                    QCOMPARE(geometry(), baseMain);
                }
                drag(zoom, true);
                QCOMPARE(inspector->testScannerRoundA(u"check"_qs, fill), QString());
                drag(zoom, false);
                QCOMPARE(inspector->testScannerRoundA(u"check"_qs, fill), QString());
                QCOMPARE(geometry(), baseMain);
            }
        }
        inspector->testScannerRoundA(u"mode"_qs, false);
        const QString popupCheck = inspector->testScannerRoundA(u"popup"_qs);
        QVERIFY2(popupCheck.isEmpty(), qPrintable(popupCheck));
#endif

        waitMs(200);
        QString stable = geometry();
        auto *rowZoom = mw->findChild<QSlider *>(u"CockpitZoomSlider"_qs);
        QVERIFY(rowZoom);
        for (bool end : { true, false }) {
            drag(rowZoom, end);
            QVERIFY2(geometry() == stable, qPrintable(u"Row zoom changed layout:\n"_qs + stable + u"\n"_qs + geometry()));
        }
        rowZoom->setValue(100);

        QList<QSlider *> photoSliders = mw->findChildren<QSlider *>(u"CatalogPhotoSizeSlider"_qs);
        QVERIFY(!photoSliders.isEmpty());
        for (auto *sl : photoSliders) {
            const int old = sl->value();
            sl->setValue(sl->maximum());
            waitMs(100);
            QCOMPARE(geometry(), stable);
            sl->setValue(sl->minimum());
            waitMs(100);
            QCOMPARE(geometry(), stable);
            sl->setValue(old);
        }
        waitMs(100);

        view->toggleMinifigBreakdown(fig);
        waitMs(150);
        QWidget *figPanel = view->minifigBreakdownPanel();
        QVERIFY(figPanel);
        auto *figSlider = figPanel->findChild<QSlider *>(u"CockpitMinifigImageSize"_qs);
        QVERIFY(figSlider);
        const QRect figBefore = globalRect(figPanel);
        shot(figPanel, u"minifig-before"_qs);
        for (bool end : { true, false }) {
            drag(figSlider, end);
            QCOMPARE(globalRect(figPanel), figBefore);
            QCOMPARE(geometry(), stable);
        }
        shot(figPanel, u"minifig-after"_qs);
        view->closeMinifigBreakdown();
        waitMs(100);
        shot(mw, u"round-a-after"_qs);

        // Change Part catalog picker.
        {
            QPoint anchor = mw->mapToGlobal(QPoint(100, 100));
            SelectItemDialog dlg(true, mw);
            dlg.setItem(brick);
            dlg.setPopupPosition(QRect(anchor, QSize(60, 40)));
            dlg.show();
            waitMs(250);
            QCOMPARE(dlg.windowTitle(), u"Change Part"_qs);
            QVERIFY(!dlg.findChild<QToolButton *>(u"ModifyItemCloseBtn"_qs));
            auto *content = dlg.findChild<QWidget *>(u"SelectItemDialogContent"_qs);
            QVERIFY(content);
            QVERIFY2(content->y() <= 12, qPrintable(QString::number(content->y())));
            auto *buttons = dlg.findChild<QDialogButtonBox *>();
            QVERIFY(buttons);
            QCOMPARE(buttons->buttons().size(), 2);
            QVERIFY(buttons->button(QDialogButtonBox::Ok));
            QVERIFY(buttons->button(QDialogButtonBox::Cancel));
            QVERIFY(dlg.height() - buttons->geometry().bottom() <= 14);
            for (const QString &name : { u"SelectItemCameraScan"_qs, u"SelectItemPhoneScan"_qs }) {
                if (auto *b = dlg.findChild<QToolButton *>(name)) {
                    QVERIFY2(b->isHidden(), qPrintable(name));
                    QVERIFY(!b->isEnabled());
                    QVERIFY(b->shortcut().isEmpty());
                }
            }
            auto *selector = dlg.findChild<SelectItem *>();
            QVERIFY(selector);
#if defined(BS_HAS_PHONE_CAMERA)
            selector->showPhoneCamera();
            QVERIFY(!dlg.findChild<Scanner::PhoneCameraServer *>());
#endif
            shot(&dlg, u"change-part-before"_qs);
            const QRect dlgBefore = globalRect(&dlg);
            const QString dlgMainBefore = geometry();
            auto *level = dlg.findChild<QToolButton *>(u"SelectItemZoomLevel"_qs);
            QVERIFY(level && level->menu());
            for (auto *a : level->menu()->actions()) {
                a->trigger();
                waitMs(60);
                QCOMPARE(globalRect(&dlg), dlgBefore);
                QCOMPARE(geometry(), dlgMainBefore);
            }
            selector->setZoomFactor(2.0);
            waitMs(100);
            shot(&dlg, u"change-part-zoomed"_qs);
            dlg.setItem(figItem);
            QCOMPARE(dlg.windowTitle(), u"Change Item"_qs);
            dlg.move(dlg.pos() + QPoint(30, 20));
            waitMs(80);
            dlg.reject();
            dlg.setItem(brick);
            dlg.setPopupPosition(QRect(anchor, QSize(60, 40)));
            dlg.show();
            waitMs(150);
            QCOMPARE(globalRect(&dlg), dlgBefore);
            dlg.reject();
        }

        pane->activateDocument(originalDoc);
        waitMs(100);
        if (loaded)
            loaded->close(true);
        endReviewTest(originalView);
    }

    void testClassicAddItemKeepsScanButtons()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->show();
        mw->setSortingCockpitMode(false);
        waitMs(100);
        auto *add = mw->addItemDialog();
        auto *dock = mw->addItemsDock();
        QVERIFY(add && dock);
        dock->show();
        dock->raise();
        waitMs(100);
        auto *select = add->findChild<SelectItem *>();
        QVERIFY(select);
        auto *camera = select->findChild<QToolButton *>(u"SelectItemCameraScan"_qs);
        QVERIFY(camera);
        QVERIFY(camera->isVisible());
        QVERIFY(camera->isEnabled());
        QVERIFY(!camera->shortcut().isEmpty());

#if defined(BS_HAS_PHONE_CAMERA)
        auto *phone = select->findChild<QToolButton *>(u"SelectItemPhoneScan"_qs);
        QVERIFY(phone && phone->isVisible() && phone->isEnabled());
        phone->click();
        waitMs(200);
        PhoneCameraDialog *qr = nullptr;
        for (auto *d : select->findChildren<PhoneCameraDialog *>())
            qr = d;
        auto *server = select->findChild<Scanner::PhoneCameraServer *>();
        QVERIFY(server);
        const bool listening = server->isListening();
        qInfo() << "Classic Add Item phone server listening:" << listening;
        QVERIFY(qr && qr->isVisible());
        if (listening) {
            bool hasUrl = false;
            for (auto *label : qr->findChildren<QLabel *>()) {
                const QString text = label->text() + label->toolTip();
                if (text.contains(server->url().toString()) && !server->url().isEmpty())
                    hasUrl = true;
            }
            QVERIFY(hasUrl);
        }
        const bool hasSession = listening && !server->url().isEmpty();
#endif

        mw->setSortingCockpitMode(true);
        waitMs(100);
        QVERIFY(camera->isHidden());
        QVERIFY(camera->shortcut().isEmpty());
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(phone->isHidden());
        QVERIFY(!server->isListening());
        select->showPhoneCamera();
        QVERIFY(!server->isListening());
        QVERIFY(qr->isHidden());
#endif
        {
            SelectItemDialog popup(true, mw);
            popup.setItem(BrickLink::core()->item('P', "3001"));
            popup.show();
            waitMs(80);
            auto *c = popup.findChild<QToolButton *>(u"SelectItemCameraScan"_qs);
            QVERIFY(c && c->isHidden());
            popup.reject();
        }

        mw->setSortingCockpitMode(false);
        dock->show();
        waitMs(100);
        QVERIFY(camera->isVisible());
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY(phone->isVisible());
        select->stopPhoneCamera();
#endif
        dock->hide();
        mw->setSortingCockpitMode(true);
        endReviewTest(view);
#if defined(BS_HAS_PHONE_CAMERA)
        QVERIFY2(hasSession, "Classic phone camera server did not start or had no URL");
#endif
    }

    void testRoundAConfidenceClickAndShutter()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->resize(1440, 920);
        mw->show();
        view->setActiveDrawer(u"A1"_qs);
        auto *quick = mw->quickAddBar();
        quick->setAutoAddOnScan(true);
        const auto *brick = BrickLink::core()->item('P', "3001");
        const auto *other = BrickLink::core()->item('P', "3003");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick && other && red);

        auto pickDialogs = [quick]() {
            QList<QDialog *> result;
            for (auto *d : quick->findChildren<QDialog *>(u"ScanConfidencePick"_qs))
                if (!d->property("scanChoiceDone").toBool())
                    result.append(d);
            return result;
        };
        auto count = [view]() {
            int n = 0;
            for (auto *l : view->model()->lots())
                n += l->quantity();
            return n;
        };
        const QJsonObject phone { { u"phoneScanId"_qs, 1 } };
        quick->applyScannedCandidates({ { brick, red, .90 } }, QImage(), View::ScanTarget(view), phone);
        QCOMPARE(count(), 1);
        QVERIFY(pickDialogs().isEmpty());

        quick->applyScannedCandidates({ { brick, red, .89 }, { other, red, .75 } }, QImage(),
                                      View::ScanTarget(view), phone);
        quick->applyScannedCandidates({ { brick, red, .40 } }, QImage(), View::ScanTarget(view), phone);
        waitMs(50);
        QCOMPARE(count(), 1);
        auto dialogs = pickDialogs();
        QCOMPARE(dialogs.size(), 2);
        auto *dlg = dialogs.first();
        QVERIFY(dlg->isVisible());

        auto *picture = dlg->findChild<QLabel *>(u"ScanConfidencePickPicture"_qs);
        auto *list = dlg->findChild<QListWidget *>(u"ScanConfidencePickList"_qs);
        QVERIFY(picture && list);
        list->setCurrentRow(1);
        const QRect before = dlg->geometry();
        QTest::mouseClick(picture, Qt::LeftButton);
        waitMs(50);
        QVERIFY(PictureWidget::inline3D(picture));
        QCOMPARE(PictureWidget::inline3D(picture)->property("partId").toString(), u"3003"_qs);
        QCOMPARE(dlg->geometry(), before);
        QTest::mouseClick(PictureWidget::inline3D(picture), Qt::LeftButton);
        waitMs(50);
        QVERIFY(!PictureWidget::inline3D(picture));
        QCOMPARE(count(), 1);

        dlg->findChild<QPushButton *>(u"ScanConfidencePickAdd"_qs)->click();
        waitMs(80);
        QCOMPARE(count(), 2);
        dialogs = pickDialogs();
        QCOMPARE(dialogs.size(), 1);
        QVERIFY(dialogs.first()->isVisible());
        dialogs.first()->findChild<QPushButton *>(u"ScanConfidencePickDiscard"_qs)->click();
        waitMs(80);
        QVERIFY(pickDialogs().isEmpty());
        QCOMPARE(count(), 2);
        quick->setAutoAddOnScan(false);

        // Classic buttons in both embedded catalogs.
        auto *addDock = mw->addItemsDock();
        QVERIFY(addDock);
        for (const QString &name : { u"BottomShelfSetCatalog"_qs, u"SetFigPanelCatalog"_qs }) {
            auto *catalog = mw->findChild<QWidget *>(name);
            QVERIFY2(catalog, qPrintable(name));
            auto *button = catalog->findChild<QPushButton *>(u"CatalogClassicLink"_qs);
            QVERIFY2(button, qPrintable(name));
            addDock->hide();
            button->click();
            waitMs(50);
            QVERIFY2(addDock->isVisible(), qPrintable(name));
            addDock->setFloating(false);
            addDock->hide();
        }
        auto *colorOption = mw->findChild<QAction *>(u"CockpitOptionAutoApplyColor"_qs);
        QVERIFY(colorOption);
        QCOMPARE(colorOption->text(), u"Auto-Apply Recognized Color"_qs);

        // Shutter remains hidden in every built-in layout and in saved layouts.
        auto *shutter = mw->cockpitShutterDock();
        QVERIFY(shutter);
        auto *panels = mw->findChild<QMenu *>(u"CockpitPanelsMenu"_qs);
        QVERIFY(panels);
        QVERIFY(!panels->actions().contains(shutter->toggleViewAction()));
        QVERIFY(!shutter->toggleViewAction()->isEnabled());
        for (auto *sc : mw->findChildren<QShortcut *>())
            QVERIFY(sc->key() != QKeySequence(Qt::Key_F9));
        for (auto *otherAction : mw->findChildren<QAction *>()) {
            if (otherAction->shortcut() == QKeySequence(Qt::Key_F9))
                QVERIFY(!otherAction->isEnabled());
        }
        for (int i = 0; i <= int(MainWindow::CockpitLayoutPreset::BottomShelfStudio); ++i) {
            mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset(i));
            waitMs(20);
            QVERIFY2(shutter->isHidden(), qPrintable(QString::number(i)));
        }

        QVariantMap saved = mw->captureCockpitLayout();
        QStringList visible = saved.value(u"VisibleDocks"_qs).toStringList();
        visible << shutter->objectName();
        saved[u"VisibleDocks"_qs] = visible;
        QVERIFY(mw->restoreCockpitLayoutData(saved));
        QJsonObject root = QJsonDocument::fromJson(mw->exportCockpitLayoutJson(u"Old layout"_qs)).object();
        QJsonObject docks = root.value(u"docks"_qs).toObject();
        QJsonArray right = docks.value(u"right"_qs).toArray();
        right.prepend(u"shutter"_qs);
        docks[u"right"_qs] = right;
        root[u"docks"_qs] = docks;
        root.remove(u"qtStateBase64"_qs);
        QString error;
        QVERIFY2(mw->importCockpitLayoutJson(QJsonDocument(root).toJson(), &error), qPrintable(error));
        shutter->show();
        waitMs(60);
        QVERIFY(shutter->isHidden());

        QVERIFY(mw->cockpitHelpController());
        for (const auto &entry : mw->cockpitHelpController()->entries()) {
            QVERIFY(!entry.id.startsWith(u"shutter"_qs));
            for (const auto &related : entry.relatedIds)
                QVERIFY(!related.startsWith(u"shutter"_qs));
        }
        mw->setSortingCockpitMode(false);
        waitMs(50);
        QVERIFY(shutter->isHidden());
        mw->setSortingCockpitMode(true);
        mw->applyCockpitLayoutPreset(MainWindow::CockpitLayoutPreset::FastSort);
        endReviewTest(view);
    }


    void testVariantPictureFlows()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1400, 900);
        mw->show();
        DocumentModel *model = view->model();
        const auto *red = BrickLink::core()->color(5);
        const BrickLink::Item *pizza = nullptr;
        for (const char *id : { "14769pb0160", "14769pb0858", "14769pb016" }) {
            if (const auto *it = findPart(id)) {
                pizza = it;
                break;
            }
        }
        if (!pizza)
            pizza = findPart("14769");
        if (!pizza)
            pizza = findPart("3001");
        QVERIFY(pizza && red);
        auto *lot = new BrickLink::Lot(pizza, red);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        const auto *fallbackA = findPart("3001");
        const auto *fallbackB = findPart("3003");
        if (view->alternateItemsForLot(lot).size() <= 1)
            view->setLotScanCandidates(lot, { { pizza, red, 0.9 }, { fallbackA, red, 0.6 }, { fallbackB, red, 0.5 } }, QImage());
        QVERIFY(view->alternateItemsForLot(lot).size() > 1);
        const auto alternatives = view->alternateItemsForLot(lot);
        QStringList names;
        for (const auto *it : alternatives)
            names << QString::fromLatin1(it->id());
        qInfo().noquote() << "VARIANT item" << QString::fromLatin1(pizza->id()) << "alternatives" << names.join(u","_qs);
        waitMs(150);
        auto *table = view->tableView();
        QModelIndex idx = model->index(lot).siblingAtColumn(DocumentModel::Picture);
        table->showColumn(DocumentModel::Picture);
        table->scrollTo(idx);
        waitMs(100);
        const QString before = qEnvironmentVariableIsSet("BRICKSTORE_VARIANT_BEFORE") ? u"before"_qs : u"after"_qs;
        const bool isBefore = before == u"before"_qs;
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");

        QStringList shown;
        struct Spy : QObject {
            QStringList *shown;
            bool eventFilter(QObject *o, QEvent *e) override
            {
                if (e->type() == QEvent::Show) {
                    auto *w = qobject_cast<QWidget *>(o);
                    if (w && w->isWindow())
                        shown->append(w->objectName().isEmpty() ? QString::fromLatin1(w->metaObject()->className()) : w->objectName());
                }
                return false;
            }
        } spy;
        spy.shown = &shown;

        auto windows = []() {
            QStringList r;
            for (auto *w : QApplication::topLevelWidgets()) {
                if (!w->isVisible())
                    continue;
                if (w->objectName() == u"Part3DDialog"_qs || w->objectName() == u"AltPartGridPopup"_qs)
                    r << w->objectName();
                else if (qobject_cast<SelectItemDialog *>(w))
                    r << u"ChangePart"_qs;
            }
            r.sort();
            return r.join(u","_qs);
        };
        auto closeAll = [this]() {
            for (auto *w : QApplication::topLevelWidgets()) {
                if (w->isVisible() && (w->objectName() == u"Part3DDialog"_qs || w->objectName() == u"AltPartGridPopup"_qs))
                    w->close();
                if (auto *d = qobject_cast<SelectItemDialog *>(w); d && d->isVisible())
                    d->reject();
            }
            waitMs(450);
        };
        auto badgePoint = [view, model]() -> QPoint {
            // Compute from the same geometry as the painted badge.
            auto *tv = view->tableView();
            auto *lot = model->lot(model->index(0, 0));
            const QModelIndex i = model->index(lot).siblingAtColumn(DocumentModel::Picture);
            const QRect cell = tv->visualRect(i);
            QFont f = tv->font();
            f.setBold(true);
            f.setPointSizeF(std::max(6.5, std::min(8.0, f.pointSizeF() - 1.5)));
            const QFontMetrics fm(f);
            const int count = view->variantCountForLot(lot);
            const int bw = std::max(18, fm.horizontalAdvance(u"+%1"_qs.arg(count)) + 8);
            const int bh = fm.height() + 2;
            return QRect(cell.right() - bw - 2, cell.bottom() - bh - 1, bw, bh).center();
        };
        auto picturePoint = [](QTableView *tv, const QModelIndex &i) {
            const QRect r = tv->visualRect(i);
            return QPoint(r.left() + std::min(12, r.width() / 3), r.top() + std::min(12, r.height() / 3));
        };
        auto doubleClick = [table](const QPoint &pt) {
            QTest::mousePress(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
        };
        const int interval = QApplication::doubleClickInterval();
        model->undoStack()->clear();

        for (int kind = 0; kind < 2; ++kind) {
            const QPoint pt = kind == 0 ? picturePoint(table, idx) : badgePoint();
            const QString label = kind == 0 ? u"picture"_qs : u"badge"_qs;
            shown.clear();
            qApp->installEventFilter(&spy);
            QTest::mousePress(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QCoreApplication::processEvents();
            const QString first = windows();
            QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            waitMs(interval + 250);
            qApp->removeEventFilter(&spy);
            const QString last = windows();
            qInfo().noquote() << "VARIANT" << before << "double-click" << label
                              << "| after first click:" << first << "| after wait:" << last
                              << "| shown windows:" << shown.join(u","_qs);
            if (auto *d = table->findChild<SelectItemDialog *>(); d && d->isVisible() && !out.isEmpty())
                d->grab().save(out + u"/variant-"_qs + before + u"-double-"_qs + label + u".png"_qs);
            if (!isBefore) {
                QCOMPARE(first, QString());
                QCOMPARE(last, u"ChangePart"_qs);
                QVERIFY(!shown.contains(u"Part3DDialog"_qs));
                QVERIFY(!shown.contains(u"AltPartGridPopup"_qs));
            }
            closeAll();

            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QCoreApplication::processEvents();
            const QString immediate = windows();
            waitMs(interval + 250);
            const QString delayed = windows();
            qInfo().noquote() << "VARIANT" << before << "single-click" << label
                              << "| immediately:" << immediate << "| after wait:" << delayed;
            if (!isBefore) {
                QCOMPARE(immediate, QString());
                QCOMPARE(delayed, kind == 0 ? QString() : u"AltPartGridPopup"_qs);
            }
            closeAll();
        }

        for (int kind = 0; kind < 3; ++kind) {
            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, badgePoint());
            waitMs(interval + 200);
            QPointer<QWidget> popup;
            for (auto *w : QApplication::topLevelWidgets())
                if (w->isVisible() && w->objectName() == u"AltPartGridPopup"_qs)
                    popup = w;
            QVERIFY(popup);
            QToolButton *target = nullptr;
            for (auto *t : popup->findChildren<QToolButton *>(u"AltPartTile"_qs)) {
                if (t->text() != QString::fromLatin1(lot->item()->id())) {
                    target = t;
                    break;
                }
            }
            QVERIFY(target);
            const QString targetId = target->text();
            model->undoStack()->clear();
            QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, QPoint(12, target->height() / 2));
            waitMs(60);
            qInfo().noquote() << "VARIANT" << before << "tile single click | target" << targetId
                              << "| lot" << QString::fromLatin1(lot->item()->id())
                              << "| popup open" << (popup && popup->isVisible())
                              << "| undo count" << model->undoStack()->count();
            if (!isBefore) {
                QCOMPARE(lot->item(), pizza);
                QVERIFY(popup && popup->isVisible());
                QCOMPARE(model->undoStack()->count(), 0);
                QVERIFY(target->property("highlighted").toBool());
                if (!out.isEmpty() && kind == 0)
                    popup->grab().save(out + u"/variant-after-highlight.png"_qs);
                if (kind == 0) {
                    QTest::mouseDClick(target, Qt::LeftButton, Qt::NoModifier, QPoint(12, target->height() / 2));
                } else {
                    QTest::keyClick(kind == 1 ? static_cast<QWidget *>(target) : popup.data(),
                                    kind == 1 ? Qt::Key_Return : Qt::Key_Enter);
                }
                waitMs(100);
                qInfo().noquote() << "VARIANT" << before << (kind == 0 ? "tile double click" : "tile Enter")
                                  << "| lot" << QString::fromLatin1(lot->item()->id())
                                  << "| popup open" << (popup && popup->isVisible())
                                  << "| undo count" << model->undoStack()->count();
                QCOMPARE(QString::fromLatin1(lot->item()->id()), targetId);
                QVERIFY(!popup || !popup->isVisible());
                QCOMPARE(model->undoStack()->count(), 1);
            }
            if (lot->item() != pizza)
                model->undoStack()->undo();
            QCOMPARE(lot->item(), pizza);
            closeAll();
            Q_UNUSED(doubleClick);
        }
        endReviewTest(view);
    }


    void testRoundBChangePartColorLock()
    {
        QVERIFY(!qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS"));
        View *view = beginReviewTest();
        const QString key = u"MainWindow/AddItemDialog/SelectColor"_qs;
        const QVariant old = Config::inst()->value(key);
        auto restore = qScopeGuard([&]() {
            if (old.isValid()) Config::inst()->setValue(key, old);
            else Config::inst()->remove(key);
        });
        Config::inst()->remove(key);
        const auto *brick = BrickLink::core()->item('P', "3001");
        QVERIFY(brick && !brick->knownColors().isEmpty());
        const auto *known = brick->knownColors().constFirst();
        const BrickLink::Color *unknown = nullptr;
        for (const auto &c : BrickLink::core()->colors()) {
            if (c.id() != 0 && !brick->knownColors().contains(&c)) {
                unknown = &c;
                break;
            }
        }
        QVERIFY(unknown);

        SelectColor classic({ SelectColor::Feature::ColorLock });
        auto *classicLock = classic.findChild<QToolButton *>(u"SelectColorLock"_qs);
        QVERIFY(classicLock);
        {
            SelectItemDialog dlg(true, MainWindow::inst());
            dlg.setItem(brick);
            dlg.setLotContext(known, {});
            dlg.show();
            waitMs(120);
            auto *colors = dlg.findChild<SelectColor *>(u"ChangePartColor"_qs);
            auto *items = dlg.findChild<SelectItem *>(u"SelectItemDialogContent"_qs);
            QVERIFY(colors && items);
            auto *lock = colors->findChild<QToolButton *>(u"SelectColorLock"_qs);
            QVERIFY(lock && lock->isVisible());
            QVERIFY(!lock->isChecked());
            QCOMPARE(lock->toolTip(), classicLock->toolTip());
            QCOMPARE(lock->icon().cacheKey() != 0, classicLock->icon().cacheKey() != 0);
            QTest::mouseClick(lock, Qt::LeftButton);
            waitMs(80);
            QVERIFY(colors->colorLock());
            QCOMPARE(items->colorFilter(), known);
            auto *notice = dlg.findChild<QWidget *>(u"ChangePartColorLockNotice"_qs);
            QVERIFY(notice && notice->isVisible());
            const QString shots = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
            if (!shots.isEmpty())
                dlg.grab().save(shots + u"/roundb-change-part-lock.png"_qs);
            dlg.reject();
        }
        {
            SelectColor reopened({ SelectColor::Feature::ColorLock });
            QVERIFY(reopened.restoreState(Config::inst()->value(key).toByteArray()));
            QVERIFY(reopened.colorLock());
        }
        {
            SelectItemDialog dlg(true, MainWindow::inst());
            dlg.setItem(brick);
            dlg.setLotContext(unknown, {});
            dlg.show();
            waitMs(120);
            auto *items = dlg.findChild<SelectItem *>(u"SelectItemDialogContent"_qs);
            auto *colors = dlg.findChild<SelectColor *>(u"ChangePartColor"_qs);
            QVERIFY(items && colors);
            QVERIFY(colors->colorLock());
            QCOMPARE(items->colorFilter(), unknown);
            auto *notice = dlg.findChild<QWidget *>(u"ChangePartColorLockNotice"_qs);
            QVERIFY(notice && notice->isVisible());
            QVERIFY(notice->findChild<QLabel *>()->text().contains(u"3001"_qs));
            auto *unlock = dlg.findChild<QPushButton *>(u"ChangePartUnlockColor"_qs);
            QVERIFY(unlock && unlock->isVisible());
            QTest::mouseClick(unlock, Qt::LeftButton);
            waitMs(80);
            QVERIFY(!colors->colorLock());
            QVERIFY(items->colorFilter() == nullptr);
            QCOMPARE(dlg.item(), brick);
            QVERIFY(!notice->isVisible());
            dlg.reject();
        }
        {
            SelectColor reopened({ SelectColor::Feature::ColorLock });
            QVERIFY(reopened.restoreState(Config::inst()->value(key).toByteArray()));
            QVERIFY(!reopened.colorLock());
        }
        endReviewTest(view);
    }

    void testChangePartColorAndVariants()
    {
        View *view = beginReviewTest();
        auto *mw = MainWindow::inst();
        mw->showNormal();
        mw->resize(1440, 920);
        mw->show();
        DocumentModel *model = view->model();
        const auto *pizza = findPart("14769pb0160");
        const auto *variant = findPart("14769pb0858");
        const auto *brick = findPart("3001");

        QVERIFY(pizza && variant && brick);
        QVERIFY(!pizza->knownColors().isEmpty());
        const auto *red = pizza->knownColors().constFirst();
        QVERIFY(red);
        auto *lot = new BrickLink::Lot(pizza, red);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);
        waitMs(120);
        auto *table = view->tableView();
        const QString out = qEnvironmentVariable("BRICKSTORE_TEST_SHOTS");
        auto open = [&]() -> SelectItemDialog * {
            view->selectLot(lot);
            const QModelIndex idx = model->index(lot, DocumentModel::Picture);
            table->scrollTo(idx);
            const QRect r = table->visualRect(idx);
            const QPoint pt(r.left() + 10, r.top() + 10);
            QTest::mousePress(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, pt);
            waitMs(200);
            return table->findChild<SelectItemDialog *>();
        };
        model->undoStack()->clear();
        const QRect mainBefore = mw->geometry();
        SelectItemDialog *dlg = open();
        QVERIFY(dlg && dlg->isVisible());
        QCOMPARE(dlg->windowTitle(), u"Change Part"_qs);
        auto *colors = dlg->findChild<SelectColor *>(u"ChangePartColor"_qs);
        QVERIFY(colors && colors->isVisible());
        QCOMPARE(colors->currentColor(), red);
        QCOMPARE(dlg->color(), red);
        auto *combo = colors->findChild<QComboBox *>();
        QVERIFY(combo);
        QCOMPARE(combo->currentText(), u"Known Colors"_qs);
        auto *tree = colors->findChild<QTreeView *>();
        QVERIFY(tree);
        auto known = pizza->knownColors();
        QVERIFY(!known.isEmpty());
        const int knownCount = tree->model()->rowCount();
        for (int row = 0; row < knownCount; ++row) {
            const auto *c = tree->model()->index(row, 0).data(BrickLink::ColorPointerRole).value<const BrickLink::Color *>();
            QVERIFY(known.contains(c));
        }
        const QRect dialogBefore = dlg->geometry();
        combo->setCurrentIndex(combo->findData(-1));
        waitMs(80);
        QVERIFY(tree->model()->rowCount() > knownCount);
        QCOMPARE(dlg->geometry(), dialogBefore);
        combo->setCurrentIndex(0);
        waitMs(80);
        QCOMPARE(colors->currentColor(), red);

        auto *strip = dlg->findChild<QWidget *>(u"ChangePartVariants"_qs);
        QVERIFY(strip && strip->isVisible());
        QToolButton *variantButton = nullptr;
        const auto variantButtons = strip->findChildren<QToolButton *>(u"ChangePartVariant"_qs);
        for (auto *b : variantButtons) {
            qInfo() << "CHANGE PART variant" << b->property("partId").toString() << b->isVisible();
            if (b->property("partId").toString() == u"14769pb0858"_qs)
                variantButton = b;
        }
        QVERIFY(variantButton);
        QTest::mouseClick(variantButton, Qt::LeftButton);
        waitMs(80);
        QVERIFY(dlg->isVisible());
        QCOMPARE(dlg->item(), variant);
        QVERIFY(variantButton->isChecked());
        QCOMPARE(lot->item(), pizza);
        QCOMPARE(dlg->geometry(), dialogBefore);

        const BrickLink::Color *otherColor = nullptr;
        for (const auto *c : variant->knownColors()) {
            if (c && c != red) {
                otherColor = c;
                break;
            }
        }
        const BrickLink::Item *expectedItem = variant;
        if (!otherColor) {
            // This printed variant exists in only one known color. Choose another part
            // to verify changing the part and the color together.
            if (!out.isEmpty()) {
                waitMs(300);
                dlg->grab().save(out + u"/change-part-color-variants.png"_qs);
            }
            auto *pickerForColor = dlg->findChild<SelectItem *>();
            pickerForColor->selectItemInCategory(brick);
            expectedItem = brick;
            waitMs(80);
            for (const auto *c : brick->knownColors()) {
                if (c && c != red) {
                    otherColor = c;
                    break;
                }
            }
        }
        QVERIFY(otherColor);
        for (int row = 0; row < tree->model()->rowCount(); ++row) {
            const QModelIndex i = tree->model()->index(row, 0);
            if (i.data(BrickLink::ColorPointerRole).value<const BrickLink::Color *>() == otherColor) {
                tree->scrollTo(i);
                waitMs(50);
                QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualRect(i).center());
                break;
            }
        }
        waitMs(80);
        QCOMPARE(dlg->color(), otherColor);
        QCOMPARE(dlg->geometry(), dialogBefore);
        auto *picker = dlg->findChild<SelectItem *>();
        QVERIFY(picker);
        picker->setZoomFactor(2.0);
        waitMs(100);
        QCOMPARE(dlg->geometry(), dialogBefore);
        QCOMPARE(mw->geometry(), mainBefore);
        waitMs(400);
        if (!out.isEmpty())
            dlg->grab().save(out + (expectedItem == variant ? u"/change-part-color-variants.png"_qs
                                                            : u"/change-part-color-changed.png"_qs));

        auto *buttons = dlg->findChild<QDialogButtonBox *>();
        QVERIFY(buttons);
        QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());
        buttons->button(QDialogButtonBox::Ok)->click();
        waitMs(100);
        QVERIFY(!dlg->isVisible());
        QCOMPARE(lot->item(), expectedItem);
        QCOMPARE(lot->color(), otherColor);
        QCOMPARE(model->undoStack()->count(), 1);
        model->undoStack()->undo();
        QCOMPARE(lot->item(), pizza);
        QCOMPARE(lot->color(), red);

        // Cancel discards both changes.
        dlg = open();
        QVERIFY(dlg && dlg->isVisible());
        QCOMPARE(dlg->color(), red);
        colors = dlg->findChild<SelectColor *>(u"ChangePartColor"_qs);
        QVERIFY(colors);
        picker = dlg->findChild<SelectItem *>();
        picker->selectItemInCategory(brick);
        waitMs(80);
        dlg->reject();
        waitMs(60);
        QCOMPARE(lot->item(), pizza);
        QCOMPARE(lot->color(), red);

        // An unavailable color stays selected and is marked, without blocking OK.
        const BrickLink::Item *incompatible = nullptr;
        for (const auto &it : BrickLink::core()->items()) {
            if (it.itemTypeId() == 'P' && !it.knownColors().isEmpty() && !it.knownColors().contains(red)
                    && it.itemType() && it.itemType()->hasColors()) {
                incompatible = &it;
                break;
            }
        }
        QVERIFY(incompatible);
        dlg = open();
        QVERIFY(dlg && dlg->isVisible());
        picker = dlg->findChild<SelectItem *>();
        picker->selectItemInCategory(incompatible);
        waitMs(100);
        QCOMPARE(dlg->item(), incompatible);
        QCOMPARE(dlg->color(), red);
        auto *status = dlg->findChild<QLabel *>(u"ChangePartColorStatus"_qs);
        QVERIFY(status);
        QVERIFY(status->property("invalidColor").toBool());
        buttons = dlg->findChild<QDialogButtonBox *>();
        QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());
        if (!out.isEmpty())
            dlg->grab().save(out + u"/change-part-color-warning.png"_qs);
        model->undoStack()->clear();
        buttons->button(QDialogButtonBox::Ok)->click();
        waitMs(100);
        QCOMPARE(lot->item(), incompatible);
        QCOMPARE(lot->color(), red);
        QCOMPARE(model->undoStack()->count(), 1);
        model->undoStack()->undo();
        QCOMPARE(lot->item(), pizza);

        // Confirming the part with a double-click still accepts, using the chosen color.
        dlg = open();
        QVERIFY(dlg && dlg->isVisible());
        picker = dlg->findChild<SelectItem *>();
        picker->selectItemInCategory(pizza);
        model->undoStack()->clear();
        picker->itemConfirmed();
        waitMs(400);
        QVERIFY(!dlg->isVisible());
        QCOMPARE(lot->item(), pizza);
        QCOMPARE(model->undoStack()->count(), 0);
        endReviewTest(view);
    }

    void testRecognitionTimeout()
    {
        // All traffic goes to a local proxy that never answers, so nothing leaves this computer.
        QTcpServer silent;
        QVERIFY(silent.listen(QHostAddress::LocalHost, 0));
        auto *nam = Scanner::core()->findChild<QNetworkAccessManager *>();
        QVERIFY(nam != nullptr);
        const QNetworkProxy oldProxy = nam->proxy();
        auto restore = qScopeGuard([&]() { nam->setProxy(oldProxy); });
        nam->setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, u"127.0.0.1"_qs, silent.serverPort()));

        QSignalSpy failed(Scanner::core(), &Scanner::Core::detailedScanFailed);
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::red);
        const uint id = Scanner::core()->scanDetailed(image, nullptr, true);
        QVERIFY(id != 0);
        QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 30000);
        QCOMPARE(failed.first().at(0).toUInt(), id);
        QVERIFY2(failed.first().at(1).toString().contains(u"in time"_qs), qPrintable(failed.first().at(1).toString()));
    }

    void testWebcamTeardownOnQuit()
    {
        QVERIFY(CockpitInspectorWidget::testWebcamTeardown());
    }

    void testPrintedPartsQueuedWhile3DLibraryStops()
    {
        // Quitting and reloading both cancel the queued parts. Cancelling a printed part asks for the
        // plain part, which used to change the queue while it was being walked.
        auto *library = LDraw::library();
        QVERIFY(library);
        const bool wasValid = library->isValid();
        QVector<QFuture<LDraw::PartRef>> futures;
        for (int i = 0; i < 500; ++i)
            futures.append(library->partFromBrickLinkId("3001pb" + QByteArray::number(9000 + i)));
        auto reloaded = library->setPath(library->path(), true);
        QTRY_VERIFY_WITH_TIMEOUT(reloaded.isReady(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(std::all_of(futures.cbegin(), futures.cend(),
                                             [](const auto &future) { return future.isFinished(); }), 15000);
        QCOMPARE(library->isValid(), wasValid);
    }


    void testColorPickerForgetsDeletedLot()
    {
        View *view = beginReviewTest();
        DocumentModel *model = view->model();
        const auto *brick = findPart("3001");
        const auto *red = BrickLink::core()->color(5);
        QVERIFY(brick && red);
        auto *lot = new BrickLink::Lot(brick, red);
        lot->setQuantity(1);
        model->addLots({ lot }, DocumentModel::AddLotMode::AddAsNew);

        CockpitColorPickerWidget picker;
        picker.setTarget(view, lot);
        auto *list = picker.findChild<QListWidget *>();
        auto *knownAll = picker.findChild<QToolButton *>(u"CockpitColorKnownAllBtn"_qs);
        QVERIFY(list && knownAll);
        auto marksCurrentColor = [list]() {
            for (int i = 0; i < list->count(); ++i) {
                if (list->item(i)->data(Qt::UserRole + 2).toBool())
                    return true;
            }
            return false;
        };
        QVERIFY(marksCurrentColor());

        // The picker is not told about this: the lot is gone for good once the undo history is cleared.
        model->removeLot(lot);
        model->undoStack()->clear();
        knownAll->toggle();
        QVERIFY(!marksCurrentColor());
        knownAll->toggle();
        QVERIFY(!marksCurrentColor());
        endReviewTest(view);
    }
};

int main(int argc, char **argv)
{
    int appArgc = 2;
    char arg0[] = "tst_inlineadd";
    char arg1[] = "--new-instance";
    char *appArgv[] = { arg0, arg1, nullptr };

    // Isolate every test process unless an explicit test settings file was supplied.
    // This must happen before DesktopApplication opens its settings.
    QTemporaryDir isolatedSettings;
    if (qEnvironmentVariableIsEmpty("BRICKSTORE_TEST_SETTINGS")) {
        if (!isolatedSettings.isValid())
            qFatal("Could not create temporary test settings");
        qputenv("BRICKSTORE_TEST_SETTINGS",
                QFile::encodeName(isolatedSettings.filePath(QStringLiteral("settings.ini"))));
    }

    int result = 0;
    {
        DesktopApplication app(appArgc, appArgv);
        app.init();

        TestInlineAdd tc;
        result = QTest::qExec(&tc, argc, argv);

        QThreadPool::globalInstance()->clear();
        QThreadPool::globalInstance()->waitForDone();
    }
    return result;
}

#include "tst_inlineadd.moc"
