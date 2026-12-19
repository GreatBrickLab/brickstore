// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "bricklink/global.h"

QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QHBoxLayout)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QScrollArea)
QT_FORWARD_DECLARE_CLASS(QStackedWidget)
QT_FORWARD_DECLARE_CLASS(QToolButton)
QT_FORWARD_DECLARE_CLASS(QVBoxLayout)

class DocumentModel;
class QuickAddBar;
class View;

struct CockpitAnalytics
{
    struct DrawerStat {
        QString key;         // "__EMPTY__" for no drawer, else trimmed remarks
        QString label;       // "(No Drawer)" or drawer code
        int lots = 0;
        int pieces = 0;
        double weightGrams = 0.0;
        double value = 0.0;
        int unpricedLots = 0;
    };

    struct SplitLotWarning {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        QStringList drawers;
        int totalPieces = 0;
    };

    int totalLots = 0;
    int totalPieces = 0;
    double totalWeightGrams = 0.0;
    double totalValue = 0.0;
    int unpricedLots = 0;
    QVector<DrawerStat> drawers;
    QVector<SplitLotWarning> splitLots;

    double totalWeightOz() const { return totalWeightGrams / 28.349523125; }

    static CockpitAnalytics compute(const DocumentModel *model, const QString &activeDrawer = {});
};

class DrawerRailWidget : public QFrame
{
    Q_OBJECT
public:
    explicit DrawerRailWidget(QWidget *parent = nullptr);

    void attach(View *view);
    void refresh();

    QPushButton *newDrawerButton() const { return m_newDrawerBtn; }

signals:
    void newDrawerRequested();

protected:
    void changeEvent(QEvent *e) override;

private:
    void applyTheme();
    void disconnectModel();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QVector<QMetaObject::Connection> m_modelConns;

    QFrame *m_activeCard = nullptr;
    QLabel *m_activeDrawerPill = nullptr;
    QLabel *m_activeDrawerCount = nullptr;
    QPushButton *m_newDrawerBtn = nullptr;

    QScrollArea *m_listScroll = nullptr;
    QWidget *m_listContainer = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
};

class CockpitTopBar : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitTopBar(QWidget *parent = nullptr);

    void attach(View *view, QuickAddBar *quickAddBar);
    void refreshSummary();
    void refreshCandidates();
    void setInspectorOpen(bool open);

    QToolButton *autoAddButton() const { return m_autoAddBtn; }
    QPushButton *phoneScanButton() const { return m_phoneScanBtn; }
    QToolButton *inspectorButton() const { return m_inspectorBtn; }
    QToolButton *classicViewButton() const { return m_classicViewBtn; }
    QFrame *runnerUpStrip() const { return m_runnerUpStrip; }

signals:
    void phoneScanRequested();
    void inspectorToggled(bool open);
    void classicViewRequested();
    void undoRequested();

protected:
    void changeEvent(QEvent *e) override;

private:
    void applyTheme();
    void disconnectModel();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QPointer<QuickAddBar> m_quickAddBar;
    QVector<QMetaObject::Connection> m_modelConns;

    QFrame *m_headerBar = nullptr;
    QLabel *m_brandBadge = nullptr;
    QLabel *m_docTitleLabel = nullptr;
    QLabel *m_summaryPill = nullptr;
    QToolButton *m_autoAddBtn = nullptr;
    QPushButton *m_phoneScanBtn = nullptr;
    QToolButton *m_inspectorBtn = nullptr;
    QToolButton *m_classicViewBtn = nullptr;

    QFrame *m_runnerUpStrip = nullptr;
    QLabel *m_runnerUpPrefix = nullptr;
    QWidget *m_pillsContainer = nullptr;
    QHBoxLayout *m_pillsLayout = nullptr;
    QToolButton *m_undoBtn = nullptr;
    QToolButton *m_dismissBtn = nullptr;
};

class CockpitInspectorWidget : public QFrame
{
    Q_OBJECT
public:
    enum Tab {
        TabAnalytics = 0,
        TabScan = 1,
        TabCatalog = 2,
    };

    explicit CockpitInspectorWidget(QWidget *parent = nullptr);

    void attach(View *view, QuickAddBar *quickAddBar);
    void setCurrentTab(Tab tab);
    Tab currentTab() const;

    void refreshAnalytics();
    void refreshScanTab();
    void refreshCatalogTab();

signals:
    void connectPhoneRequested();
    void openMultiPartScanRequested();
    void openFullCatalogRequested();

protected:
    void changeEvent(QEvent *e) override;

private:
    void applyTheme();
    void disconnectModel();
    QWidget *buildAnalyticsPage();
    QWidget *buildScanPage();
    QWidget *buildCatalogPage();

    QPointer<View> m_view;
    QPointer<DocumentModel> m_model;
    QPointer<QuickAddBar> m_quickAddBar;
    QVector<QMetaObject::Connection> m_modelConns;

    QFrame *m_tabHeader = nullptr;
    QButtonGroup *m_tabGroup = nullptr;
    QToolButton *m_tabAnalyticsBtn = nullptr;
    QToolButton *m_tabScanBtn = nullptr;
    QToolButton *m_tabCatalogBtn = nullptr;
    QStackedWidget *m_stack = nullptr;

    // Analytics tab widgets
    QLabel *m_kpiLotsVal = nullptr;
    QLabel *m_kpiPiecesVal = nullptr;
    QLabel *m_kpiWeightVal = nullptr;
    QLabel *m_kpiValueVal = nullptr;
    QLabel *m_kpiValueSub = nullptr;
    QVBoxLayout *m_drawerBarsLayout = nullptr;
    QWidget *m_drawerBarsHost = nullptr;
    QLabel *m_splitHeaderLabel = nullptr;
    QVBoxLayout *m_splitListLayout = nullptr;
    QWidget *m_splitListHost = nullptr;

    // Scan tab widgets
    QLabel *m_phoneStatusBadge = nullptr;
    QLabel *m_phoneStatusDetail = nullptr;
    QPushButton *m_connectPhoneBtn = nullptr;
    QPushButton *m_multiPartBtn = nullptr;
    QVBoxLayout *m_candidatesLayout = nullptr;
    QWidget *m_candidatesHost = nullptr;

    // Catalog tab widgets
    QLabel *m_catImageLabel = nullptr;
    QLabel *m_catItemIdLabel = nullptr;
    QLabel *m_catItemNameLabel = nullptr;
    QLabel *m_catColorLabel = nullptr;
    QLabel *m_catMetaLabel = nullptr;
    QLabel *m_catPriceGuideLabel = nullptr;
    QPushButton *m_openCatalogBtn = nullptr;
};
