#pragma once

#include <functional>
#include <QDialog>
#include <QTableView>
#include <QItemSelectionModel>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QTimer>
#include <QEvent>
#include <QVariant>

#include "common/documentmodel.h"

// Keeps a non-modal editor attached to the lot selected in its table.
class LotDialogFollower : public QObject
{
public:
    LotDialogFollower(QDialog *dialog, QTableView *table, int column,
                      std::function<void(const QModelIndex &)> load)
        : QObject(dialog), m_dialog(dialog), m_table(table), m_column(column), m_load(std::move(load))
    {
        setObjectName(QStringLiteral("LotDialogFollower"));
        table->installEventFilter(this);
        table->viewport()->installEventFilter(this);
        dialog->installEventFilter(this);
        m_timer = new QTimer(this);
        m_timer->setInterval(150);
        connect(m_timer, &QTimer::timeout, this, [this]() { validate(); });
        connect(dialog, &QDialog::finished, this, [this](int) {
            m_timer->stop();
        });
    }

    static LotDialogFollower *of(QDialog *dialog)
    {
        return dialog ? static_cast<LotDialogFollower *>(
                    dialog->findChild<QObject *>(QStringLiteral("LotDialogFollower"), Qt::FindDirectChildrenOnly))
                      : nullptr;
    }

    void bind(const QModelIndex &idx)
    {
        disconnectAll();
        m_active = false;
        auto *model = qobject_cast<DocumentModel *>(const_cast<QAbstractItemModel *>(idx.model()));
        m_model = model;
        m_lot = model ? model->lot(idx) : nullptr;
        m_index = QPersistentModelIndex(idx);
        if (!model || !m_lot || !m_table)
            return;
        m_active = true;
        m_dialog->setProperty("contextIndex", QVariant::fromValue(idx));
        if (auto *selection = m_table->selectionModel()) {
            m_selection = selection;
            m_connections.append(connect(selection, &QItemSelectionModel::selectionChanged, this,
                                         [this]() { queueSelection(); }));
            m_connections.append(connect(selection, &QItemSelectionModel::currentRowChanged, this,
                                         [this]() { queueSelection(); }));
        }
        m_connections.append(connect(model, &QObject::destroyed, this, [this]() { close(); }));
        m_connections.append(connect(model, &QAbstractItemModel::modelReset, this, [this]() { validate(); }));
        m_connections.append(connect(model, &QAbstractItemModel::rowsRemoved, this, [this]() { validate(); }));
        m_connections.append(connect(model, &DocumentModel::lotCountChanged, this, [this](int) { validate(); }));
        m_connections.append(connect(model, &QAbstractItemModel::layoutChanged, this, [this]() { validate(); }));
        m_timer->start();
    }

    // Refresh the context immediately before applying a change.
    bool prepareApply()
    {
        if (!m_model && !m_active && m_previous)
            return false;
        if (!m_active)
            return true;
        if (!valid()) {
            m_dialog->setProperty("contextIndex", QVariant());
            m_active = false;
            m_previous = true;
            return false;
        }
        syncIndex();
        if (m_retargeted && m_table && m_table->selectionModel()) {
            const QModelIndex idx = m_model->index(m_lot, m_column);
            const auto rows = m_table->selectionModel()->selectedRows();
            bool contains = false;
            for (const auto &row : rows)
                contains = contains || m_model->lot(idx.siblingAtRow(row.row())) == m_lot;
            if (!contains) {
                m_table->selectionModel()->select(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            }
        }
        m_active = false;
        m_timer->stop();
        return true;
    }

    void resetRetarget() { m_retargeted = false; }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (!m_active || !m_dialog)
            return false;
        if (o == m_dialog) {
            if (e->type() == QEvent::Hide && !m_dialog->isVisible())
                m_timer->stop();
            else if (e->type() == QEvent::Show)
                m_timer->start();
            return false;
        }
        if (o == m_table && (e->type() == QEvent::Close || e->type() == QEvent::Destroy
                             || e->type() == QEvent::Hide)) {
            // The document view closes or disappears when its document is closed.
            if (e->type() == QEvent::Hide && m_table->window() && m_table->window()->isMinimized())
                return false;
            if (e->type() != QEvent::Hide) {
                close();
            } else {
                QTimer::singleShot(0, this, [this]() {
                    if (m_active && m_table && !m_table->isVisible())
                        close();
                });
            }
        }
        return false;
    }

private:
    bool valid() const
    {
        return m_table && m_model && m_lot && m_table->model() == m_model
                && m_model->lots().contains(m_lot);
    }

    void syncIndex()
    {
        const QModelIndex idx = m_model->index(m_lot, m_column);
        m_index = QPersistentModelIndex(idx);
        m_dialog->setProperty("contextIndex", QVariant::fromValue(idx));
    }

    void validate()
    {
        if (!m_active)
            return;
        if (!valid()) {
            close();
            return;
        }
        const QModelIndex idx = m_model->index(m_lot, m_column);
        if (!idx.isValid()) {
            // Filtering the row out removes its table entry; don't apply to another row.
            close();
            return;
        }
        syncIndex();
    }

    void queueSelection()
    {
        if (!m_active || m_queued)
            return;
        m_queued = true;
        QTimer::singleShot(0, this, [this]() {
            m_queued = false;
            if (!m_active || !m_dialog || !m_dialog->isVisible())
                return;
            if (!valid()) {
                close();
                return;
            }
            if (!m_selection || m_table->selectionModel() != m_selection) {
                close();
                return;
            }
            QModelIndex current = m_selection->currentIndex();
            BrickLink::Lot *lot = current.isValid() ? m_model->lot(current) : nullptr;
            const auto rows = m_selection->selectedRows();
            if (rows.isEmpty())
                return;
            bool currentSelected = false;
            for (const auto &row : rows)
                currentSelected = currentSelected || m_model->lot(row) == lot;
            if (!currentSelected)
                lot = m_model->lot(rows.first());
            if (!lot || lot == m_lot)
                return;
            m_lot = lot;
            m_retargeted = true;
            syncIndex();
            const QRect geometry = m_dialog->geometry();
            m_load(m_model->index(m_lot, m_column));
            if (m_dialog && m_dialog->geometry() != geometry)
                m_dialog->setGeometry(geometry);
        });
    }

    void close()
    {
        if (!m_active)
            return;
        m_active = false;
        m_previous = true;
        m_timer->stop();
        m_lot = nullptr;
        if (m_dialog) {
            m_dialog->setProperty("contextIndex", QVariant());
            if (m_dialog->isVisible())
                m_dialog->reject();
        }
    }

    void disconnectAll()
    {
        for (const auto &c : std::as_const(m_connections))
            disconnect(c);
        m_connections.clear();
        m_previous = false;
    }

    QPointer<QDialog> m_dialog;
    QPointer<QTableView> m_table;
    QPointer<DocumentModel> m_model;
    QPointer<QItemSelectionModel> m_selection;
    BrickLink::Lot *m_lot = nullptr;
    QPersistentModelIndex m_index;
    int m_column;
    std::function<void(const QModelIndex &)> m_load;
    QList<QMetaObject::Connection> m_connections;
    QTimer *m_timer = nullptr;
    bool m_active = false;
    bool m_previous = false;
    bool m_queued = false;
    bool m_retargeted = false;
};
