// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <functional>
#include <utility>

#include <QByteArray>
#include <QObject>
#include <QString>

#include "bricklink/color.h"
#include "bricklink/core.h"
#include "bricklink/database.h"
#include "bricklink/item.h"

// The strings returned by Item::id(), Item::name(), Color::name(), etc. are not copies: they point
// right into the memory of the current database. Use this if a string has to outlive an update.

inline QString detachedFromDatabase(const QString &str)
{
    return QString(str.constData(), str.size());
}

// Item and Color pointers are only valid until the BrickLink database is updated. These two hold on
// to the ids instead, so that the object can be looked up again in whatever database is current.

class SavedItem
{
public:
    SavedItem() = default;
    explicit SavedItem(const BrickLink::Item *item)
    {
        if (item) {
            const QByteArray id = item->id();
            m_typeId = item->itemTypeId();
            m_id = QByteArray(id.constData(), id.size()); // deep copy, see above
        }
    }

    const BrickLink::Item *resolve() const
    {
        return m_typeId ? BrickLink::core()->item(m_typeId, m_id) : nullptr;
    }

private:
    char m_typeId = 0;
    QByteArray m_id;
};

class SavedColor
{
public:
    SavedColor() = default;
    explicit SavedColor(const BrickLink::Color *color)
        : m_valid(color != nullptr)
        , m_id(color ? color->id() : 0u)
    { }

    const BrickLink::Color *resolve() const
    {
        return m_valid ? BrickLink::core()->color(m_id) : nullptr;
    }

private:
    bool m_valid = false;
    uint m_id = 0;
};

// Calls 'drop' when a database update starts: the old pointers can still be used to save ids, but
// have to be gone from the widget afterwards. Calls 'restore' as soon as the update has finished,
// no matter if it was successful: databaseReset() alone isn't enough, since it isn't emitted if the
// update failed. The widget must not pick up any new pointers while isResetting() is true.

class DatabaseResetGuard : public QObject
{
public:
    DatabaseResetGuard(QObject *parent, std::function<void()> drop, std::function<void()> restore)
        : QObject(parent)
        , m_drop(std::move(drop))
        , m_restore(std::move(restore))
    {
        auto *db = BrickLink::core()->database();
        m_resetting = (db->updateStatus() == BrickLink::UpdateStatus::Updating);

        connect(db, &BrickLink::Database::databaseAboutToBeReset, this, [this]() {
            if (!m_resetting) {
                m_resetting = true;
                m_drop();
            }
        });
        connect(db, &BrickLink::Database::updateFinished, this, [this]() { finish(); });
        connect(db, &BrickLink::Database::databaseReset, this, [this]() { finish(); });
    }

    bool isResetting() const { return m_resetting; }

private:
    void finish()
    {
        if (m_resetting) {
            m_resetting = false;
            m_restore();
        }
    }

    std::function<void()> m_drop;
    std::function<void()> m_restore;
    bool m_resetting = false;
};
