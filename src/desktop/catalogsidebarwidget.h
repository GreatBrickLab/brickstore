// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QAbstractListModel>
#include <QFrame>
#include <QListView>
#include <QPixmap>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QVector>

#include "bricklink/item.h"
#include "bricklink/color.h"

QT_FORWARD_DECLARE_CLASS(QButtonGroup)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QMimeData)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QToolButton)

namespace CockpitItemDrag {

inline constexpr const char *MimeType = "application/x-brickstore-cockpit-item";
inline constexpr const char *LegacyComesInMimeType = "application/x-brickstore-comesin-item";

struct Payload {
    const BrickLink::Item *item = nullptr;
    const BrickLink::Color *color = nullptr;
    bool isValid() const { return item != nullptr; }
};

QByteArray encode(const BrickLink::Item *item, const BrickLink::Color *color = nullptr);
Payload decode(const QMimeData *mime);
bool hasPayload(const QMimeData *mime);
QPixmap buildDragPixmap(const BrickLink::Item *item, const BrickLink::Color *color = nullptr, bool dark = true);
void startDrag(QWidget *source, const BrickLink::Item *item, const BrickLink::Color *color = nullptr);

} // namespace CockpitItemDrag

class CatalogSidebarModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        ItemPtrRole = Qt::UserRole + 1,
        ItemIdRole,
        ItemNameRole,
    };

    explicit CatalogSidebarModel(QObject *parent = nullptr);

    void setMatches(QVector<const BrickLink::Item *> matches);
    int totalMatchCount() const { return int(m_allMatches.size()); }
    const BrickLink::Item *itemAt(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

signals:
    void visibleCountChanged();

private:
    static constexpr int kPageSize = 200;
    QVector<const BrickLink::Item *> m_allMatches;
    int m_visibleCount = 0;
};

class CatalogSidebarDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit CatalogSidebarDelegate(QObject *parent = nullptr);

    void setGridMode(bool grid) { m_gridMode = grid; }
    bool isGridMode() const { return m_gridMode; }
    void setDarkMode(bool dark) { m_darkMode = dark; }
    void setCardWidth(int w) { m_cardWidth = w; }
    void setHoveredIndex(const QModelIndex &idx, bool onPlus);

    QRect plusButtonRect(const QRect &itemRect) const;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

private:
    bool m_gridMode = true;
    bool m_darkMode = true;
    int m_cardWidth = 128;
    QPersistentModelIndex m_hoveredIndex;
    bool m_hoverOnPlus = false;
};

class CatalogSidebarListView : public QListView
{
    Q_OBJECT
public:
    explicit CatalogSidebarListView(CatalogSidebarModel *model,
                                    CatalogSidebarDelegate *delegate,
                                    QWidget *parent = nullptr);

    void setGridMode(bool grid);
    bool isGridMode() const { return m_gridMode; }
    void updateGridMetrics();

signals:
    void quickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    CatalogSidebarModel *m_model = nullptr;
    CatalogSidebarDelegate *m_delegate = nullptr;
    bool m_gridMode = true;
    QPoint m_pressPos;
    QModelIndex m_pressIndex;
    bool m_pressOnPlus = false;
    bool m_dragPending = false;
};

class CatalogSidebarWidget : public QFrame
{
    Q_OBJECT
public:
    explicit CatalogSidebarWidget(QWidget *parent = nullptr);

    // Programmatic & test API
    void setSearchQuery(const QString &query);
    QString searchQuery() const;
    void setItemTypeFilter(char typeId); // 'P', 'M', 'S', or 0 for All
    char itemTypeFilter() const { return m_typeFilter; }
    void setCategoryFilter(uint categoryId);
    uint categoryFilter() const;
    void setGridMode(bool grid);
    bool isGridMode() const;

    int resultCount() const;
    int totalMatchCount() const;
    const BrickLink::Item *selectedItem() const;
    bool triggerQuickAddSelected();
    void refreshCategories();
    void refreshResults();
    void applyTheme();

    QLineEdit *searchEdit() const { return m_searchEdit; }
    QComboBox *categoryCombo() const { return m_categoryCombo; }
    QToolButton *viewModeButton() const { return m_viewModeBtn; }
    CatalogSidebarListView *listView() const { return m_listView; }

signals:
    void itemQuickAddRequested(const BrickLink::Item *item, const BrickLink::Color *color);
    void openClassicCatalogRequested();

protected:
    void changeEvent(QEvent *e) override;

private:
    void updateCountLabel();
    QString typePluralLabel() const;

    QLineEdit *m_searchEdit = nullptr;
    QTimer *m_searchTimer = nullptr;
    QButtonGroup *m_typeGroup = nullptr;
    QToolButton *m_typePartsBtn = nullptr;
    QToolButton *m_typeMinifigsBtn = nullptr;
    QToolButton *m_typeSetsBtn = nullptr;
    QToolButton *m_typeAllBtn = nullptr;
    QComboBox *m_categoryCombo = nullptr;
    QToolButton *m_viewModeBtn = nullptr;
    QLabel *m_hintLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    CatalogSidebarModel *m_model = nullptr;
    CatalogSidebarDelegate *m_delegate = nullptr;
    CatalogSidebarListView *m_listView = nullptr;
    QPushButton *m_classicBtn = nullptr;

    char m_typeFilter = 'P';
    bool m_updatingCategories = false;
    bool m_applyingTheme = false;
};
