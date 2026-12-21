// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QListWidget)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QToolButton)

struct CockpitHelpEntry
{
    QString id;
    QString title;
    QString summary;
    QString proTip;
    QStringList keywords;
    QStringList objectNames;
};

class CockpitHelpHighlightOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit CockpitHelpHighlightOverlay(QWidget *parent = nullptr);
    void highlightTarget(QWidget *target);
    void clearHighlight();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QRect m_targetRect;
};

class CockpitHelpCard : public QFrame
{
    Q_OBJECT
public:
    explicit CockpitHelpCard(QWidget *parent = nullptr);

    void showEntry(const CockpitHelpEntry &entry, const QPoint &globalAnchor,
                   int tourStep = -1, int tourTotal = 0);
    void setSearchResults(const QVector<CockpitHelpEntry> &results);
    void applyTheme();

    QLineEdit *searchEdit() const { return m_searchEdit; }
    QListWidget *searchResultsList() const { return m_resultsList; }
    QPushButton *tourButton() const { return m_tourBtn; }
    QPushButton *tourNextButton() const { return m_tourNextBtn; }
    QPushButton *tourDoneButton() const { return m_tourDoneBtn; }

signals:
    void searchQueryChanged(const QString &query);
    void entrySelected(const QString &entryId);
    void startTourRequested();
    void nextTourStepRequested();
    void endTourRequested();
    void closeHelpRequested();

private:
    QLabel *m_titleLabel = nullptr;
    QLabel *m_stepLabel = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_tipLabel = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QListWidget *m_resultsList = nullptr;
    QPushButton *m_tourBtn = nullptr;
    QPushButton *m_tourNextBtn = nullptr;
    QPushButton *m_tourDoneBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;
};

class CockpitHelpController : public QObject
{
    Q_OBJECT
public:
    explicit CockpitHelpController(QWidget *mainWindow, QObject *parent = nullptr);
    ~CockpitHelpController() override;

    void setActive(bool active);
    bool isActive() const { return m_active; }

    const QVector<CockpitHelpEntry> &entries() const { return m_entries; }
    const CockpitHelpEntry *lookupEntryById(const QString &id) const;
    const CockpitHelpEntry *lookupEntryForWidget(QWidget *widget) const;
    QVector<CockpitHelpEntry> searchEntries(const QString &query) const;

    // Guided tour API (5 core controls)
    void startGuidedTour();
    void advanceGuidedTour();
    void endGuidedTour();
    int guidedTourStep() const { return m_tourStep; }
    int guidedTourStepCount() const { return int(m_tourEntryIds.size()); }

    CockpitHelpCard *card() const { return m_card; }
    void focusEntry(const QString &entryId, int tourStep = -1);

signals:
    void activeChanged(bool active);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void populateEntries();
    QWidget *findWidgetForEntry(const CockpitHelpEntry &entry) const;
    bool isHelpUiWidget(QWidget *w) const;
    bool isInsideMainWindow(QWidget *w) const;

    QPointer<QWidget> m_mainWindow;
    QPointer<CockpitHelpHighlightOverlay> m_overlay;
    QPointer<CockpitHelpCard> m_card;
    QVector<CockpitHelpEntry> m_entries;
    QStringList m_tourEntryIds;
    bool m_active = false;
    int m_tourStep = -1;
};
