// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

QT_FORWARD_DECLARE_CLASS(QHBoxLayout)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QListWidget)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QStackedWidget)
QT_FORWARD_DECLARE_CLASS(QToolButton)

struct CockpitHelpEntry {
    QString id;
    QString category;
    QString title;
    QString summary;
    QStringList howToSteps;
    QString proTip;
    QStringList relatedIds;
    QStringList keywords;
    QStringList objectNames;
};

class CockpitHelpHighlightOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit CockpitHelpHighlightOverlay(QWidget *parent = nullptr);

    struct HighlightTarget {
        QRect rect;
        QString label;
    };

    void setTargetRect(const QRect &rectInParent, const QString &label = {});
    void clearTarget();
    QRect targetRect() const { return m_targetRect; }

    void showAllTargets(const QVector<HighlightTarget> &sections,
                        const QVector<HighlightTarget> &controls);
    void setHoverTarget(const QRect &rect, const QString &title);
    void clearHoverTarget();
    void clearAllTargets();
    void syncToParentGeometry();

    QVector<HighlightTarget> sectionTargets() const { return m_sections; }
    QVector<HighlightTarget> controlTargets() const { return m_controls; }
    int allTargetCount() const { return int(m_sections.size() + m_controls.size()); }
    QRect hoverRect() const { return m_hoverRect; }
    QString hoverTitle() const { return m_hoverTitle; }
    bool isAllTargetsMode() const { return m_allMode; }
    QString bannerText() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void paintFocusedTarget(QPaintEvent *event);
    void drawPill(class QPainter &p, const QRect &anchor, const QString &text, bool above) const;

    QRect m_targetRect;
    QString m_label;
    QVector<HighlightTarget> m_sections;
    QVector<HighlightTarget> m_controls;
    QRect m_hoverRect;
    QString m_hoverTitle;
    bool m_allMode = false;
};

class CockpitHelpCard : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitHelpCard(QWidget *parent = nullptr);

    void setEntries(const QVector<CockpitHelpEntry> &allEntries);
    void showEntry(const CockpitHelpEntry &entry, int tourStep = -1, int tourTotal = 0);
    void showWelcome();
    void setBrowseMode(bool on);
    bool isBrowseMode() const;
    void setBrowseCategory(const QString &category);
    void applyTheme();

    QString currentEntryId() const { return m_currentEntryId; }
    QString currentTitle() const;
    QString currentSummary() const;
    QString currentHowTo() const;
    QString currentTip() const;
    QLineEdit *searchEdit() const { return m_searchEdit; }
    QListWidget *resultsList() const { return m_resultsList; }
    QListWidget *browseList() const { return m_browseList; }
    QToolButton *browseButton() const { return m_browseBtn; }

signals:
    void searchQueryChanged(const QString &query);
    void searchResultPicked(const QString &entryId);
    void relatedTopicPicked(const QString &entryId);
    void startTourRequested();
    void nextTourStepRequested();
    void endTourRequested();
    void closeHelpRequested();

protected:
    void changeEvent(QEvent *event) override;

private:
    void rebuildBrowseList();
    void rebuildRelatedChips(const QStringList &relatedIds);

    QVector<CockpitHelpEntry> m_allEntries;
    QString m_currentEntryId;
    QString m_activeCategory;
    bool m_applyingTheme = false;

    QLabel *m_categoryBadge = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_stepLabel = nullptr;
    QToolButton *m_browseBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;

    QStackedWidget *m_bodyStack = nullptr;
    // Page 0: Detail card
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_howToLabel = nullptr;
    QLabel *m_tipLabel = nullptr;
    QWidget *m_relatedHost = nullptr;
    QHBoxLayout *m_relatedLayout = nullptr;

    // Page 1: Browse All Topics by Category
    QWidget *m_catPillsHost = nullptr;
    QHBoxLayout *m_catPillsLayout = nullptr;
    QListWidget *m_browseList = nullptr;

    QLineEdit *m_searchEdit = nullptr;
    QListWidget *m_resultsList = nullptr;
    QPushButton *m_tourBtn = nullptr;
    QPushButton *m_tourNextBtn = nullptr;
    QPushButton *m_tourDoneBtn = nullptr;
};

class CockpitHelpController : public QObject
{
    Q_OBJECT
public:
    explicit CockpitHelpController(QWidget *mainWindow, QObject *parent = nullptr);
    ~CockpitHelpController() override;

    void setActive(bool active);
    bool isActive() const { return m_active; }

    // The Scanner's "How to use" instructions, as rich text.
    static QString scannerInstructionsHtml();

    const QVector<CockpitHelpEntry> &entries() const { return m_entries; }
    QStringList categories() const;
    const CockpitHelpEntry *lookupEntryById(const QString &id) const;
    QString resolveHelpId(QWidget *widget, const QPoint &localPos = QPoint()) const;
    const CockpitHelpEntry *lookupEntryForWidget(QWidget *widget, const QPoint &localPos = QPoint()) const;
    const CockpitHelpEntry *lookupEntryForTableColumn(int logicalColumn) const;
    QVector<CockpitHelpEntry> searchEntries(const QString &query) const;

    // Guided tour API (5 core controls)
    void startGuidedTour();
    void advanceGuidedTour();
    void endGuidedTour();
    int guidedTourStep() const { return m_tourStep; }
    int guidedTourStepCount() const { return int(m_tourEntryIds.size()); }

    CockpitHelpCard *card() const { return m_card; }
    CockpitHelpHighlightOverlay *overlay() const { return m_overlay; }
    void focusEntry(const QString &entryId, int tourStep = -1);
    void refreshAllTargetsOverlay();
    void updateHoverSpotlight(const QPoint &globalPos);

signals:
    void activeChanged(bool active);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void populateEntries();
    QWidget *findWidgetForEntry(const CockpitHelpEntry &entry) const;
    bool isHelpUiWidget(QWidget *w) const;
    bool isInsideMainWindow(QWidget *w) const;
    void scheduleOverlayRefresh();

    QPointer<QWidget> m_mainWindow;
    QPointer<CockpitHelpHighlightOverlay> m_overlay;
    QPointer<CockpitHelpCard> m_card;
    QVector<CockpitHelpEntry> m_entries;
    QStringList m_tourEntryIds;
    bool m_active = false;
    int m_tourStep = -1;
    bool m_overlayRefreshPending = false;
};
