// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#include <QtTest/QtTest>
#include <QComboBox>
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
#include "desktop/view.h"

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

        // Predicted color is applied, and the bar is ready for Enter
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
    }

    void cleanupTestCase()
    {
        if (m_doc) {
            m_doc->model()->undoStack()->clear();
            m_doc->close();
            m_doc = nullptr;
        }
    }
};

int main(int argc, char **argv)
{
    int appArgc = 2;
    char arg0[] = "tst_inlineadd";
    char arg1[] = "--new-instance";
    char *appArgv[] = { arg0, arg1, nullptr };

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
