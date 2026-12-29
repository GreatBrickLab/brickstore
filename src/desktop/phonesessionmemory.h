// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QApplication>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollBar>
#include <QTimer>
#include <cmath>
#include <functional>

#include "bricklink/color.h"
#include "bricklink/item.h"
#include "bricklink/lot.h"
#include "common/config.h"
#include "common/document.h"
#include "common/documentmodel.h"
#include "desktop/sortingcockpit.h"
#include "desktop/view.h"
#include "desktop/view_p.h"

inline CockpitInspectorWidget *findPhoneSessionInspector()
{
    CockpitInspectorWidget *fallback = nullptr;
    for (QWidget *w : QApplication::allWidgets()) {
        if (auto *inspector = qobject_cast<CockpitInspectorWidget *>(w)) {
            if (inspector->isVisible())
                return inspector;
            if (!fallback)
                fallback = inspector;
        }
    }
    return fallback;
}

class PhoneSessionMemory : public QObject
{
public:
    using ViewGetter = std::function<View *()>;
    using InspectorGetter = std::function<CockpitInspectorWidget *()>;
    using DrawerPublisher = std::function<void(const QString &)>;

    PhoneSessionMemory(QObject *owner, ViewGetter view, InspectorGetter inspector, DrawerPublisher publish)
        : QObject(owner), m_view(std::move(view)), m_inspector(std::move(inspector)), m_publish(std::move(publish))
    {
        setObjectName(QStringLiteral("PhoneSessionMemory"));
        auto *timer = new QTimer(this);
        timer->setInterval(500);
        connect(timer, &QTimer::timeout, this, [this]() {
            if (!m_key.isEmpty() && m_active && QDateTime::currentMSecsSinceEpoch() - m_lastSeen < 15000)
                save();
        });
        timer->start();
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() { save(); });
    }

    QJsonObject handle(const QString &op, const QString &key, const QJsonObject &patch = {})
    {
        if (op == QLatin1String("connect")) {
            if (!m_key.isEmpty() && m_key != key)
                save();
            m_key = key;
            m_active = true;
            m_lastSeen = QDateTime::currentMSecsSinceEpoch();
            const QJsonObject saved = load(key);
            if (saved.isEmpty())
                save();
            else
                restore(saved);
            return publicState(load(key));
        }
        if (key != m_key && op != QLatin1String("get"))
            m_key = key;
        if (op == QLatin1String("forget")) {
            m_active = false;
            return {};
        }
        if (op == QLatin1String("disconnect")) {
            save();
            m_active = false;
            return {};
        }
        m_lastSeen = QDateTime::currentMSecsSinceEpoch();
        if (op == QLatin1String("save")) {
            save();
            return publicState(load(key));
        }
        if (op == QLatin1String("set")) {
            if (!validate(patch))
                return QJsonObject { { QStringLiteral("error"), true } };
            save();
            applyPatch(patch);
            return publicState(load(key));
        }
        // get: keep the desktop snapshot current without forcing the phone's old state back.
        if (m_active && key == m_key)
            save();
        return publicState(load(key));
    }

    static QString hash(const QString &value)
    {
        return QString::fromLatin1(QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256).toHex());
    }

    static QString settingsKey(const QString &key)
    {
        return QStringLiteral("PhoneSessions/") + key;
    }

private:
    QJsonObject load(const QString &key) const
    {
        if (key.isEmpty() || !Config::inst())
            return {};
        return QJsonDocument::fromJson(Config::inst()->value(settingsKey(key)).toByteArray()).object();
    }

    void store(const QString &key, const QJsonObject &state)
    {
        if (key.isEmpty() || !Config::inst() || state.isEmpty())
            return;
        const QByteArray bytes = QJsonDocument(state).toJson(QJsonDocument::Compact);
        if (Config::inst()->value(settingsKey(key)).toByteArray() != bytes)
            Config::inst()->setValue(settingsKey(key), bytes);
    }

    static QString sourceName(int source)
    {
        if (source == int(CockpitInspectorWidget::SourcePhone)) return QStringLiteral("phone");
        if (source == int(CockpitInspectorWidget::SourcePhoto)) return QStringLiteral("photo");
        return QStringLiteral("webcam");
    }

    static int sourceValue(const QString &name)
    {
        if (name == QLatin1String("phone")) return int(CockpitInspectorWidget::SourcePhone);
        if (name == QLatin1String("photo")) return int(CockpitInspectorWidget::SourcePhoto);
        return int(CockpitInspectorWidget::SourceWebcam);
    }

    static QString documentKey(View *view)
    {
        if (!view || !view->document())
            return {};
        const QString path = view->document()->filePath();
        return path.isEmpty() ? QString() : hash(path);
    }

    static QJsonObject publicState(QJsonObject state)
    {
        state.remove(QStringLiteral("positions"));
        return state;
    }

    void save()
    {
        if (m_key.isEmpty() || !m_active || m_restoring)
            return;
        View *view = m_view ? m_view() : nullptr;
        if (!view)
            return;
        QJsonObject state = load(m_key);
        state.insert(QStringLiteral("version"), 1);
        state.insert(QStringLiteral("drawer"), view->activeDrawer());
        state.insert(QStringLiteral("drawerFilterActive"), view->hasDrawerFilter());
        state.insert(QStringLiteral("drawerFilter"), view->drawerFilter());
        if (auto *inspector = m_inspector ? m_inspector() : nullptr)
            state.insert(QStringLiteral("scanSource"), sourceName(int(inspector->scanSource())));

        if (auto *table = view->tableView()) {
            const QString doc = documentKey(view);
            QJsonObject position;
            position.insert(QStringLiteral("scroll"), table->verticalScrollBar()->value());
            const QModelIndex current = table->currentIndex();
            if (current.isValid() && view->model() && table->model() == view->model()) {
                if (auto *lot = view->model()->lot(current)) {
                    position.insert(QStringLiteral("row"), current.row());
                    position.insert(QStringLiteral("itemId"), lot->item() ? QString::fromLatin1(lot->item()->id()) : QString());
                    position.insert(QStringLiteral("colorId"), lot->color() ? int(lot->color()->id()) : -1);
                }
            }
            QJsonObject positions = state.value(QStringLiteral("positions")).toObject();
            if (!doc.isEmpty()) {
                position.insert(QStringLiteral("document"), doc);
                QJsonObject old = positions.value(doc).toObject();
                QJsonObject oldComparable = old;
                oldComparable.remove(QStringLiteral("updated"));
                if (oldComparable == position) {
                    position = old;
                } else {
                    position.insert(QStringLiteral("updated"), double(QDateTime::currentMSecsSinceEpoch()));
                }
                positions.insert(doc, position);
                while (positions.size() > 10) {
                    QString oldest;
                    double oldestTime = 0;
                    for (auto it = positions.begin(); it != positions.end(); ++it) {
                        const double t = it.value().toObject().value(QStringLiteral("updated")).toDouble();
                        if (oldest.isEmpty() || t < oldestTime) {
                            oldest = it.key();
                            oldestTime = t;
                        }
                    }
                    positions.remove(oldest);
                }
                state.insert(QStringLiteral("positions"), positions);
            }
            position.insert(QStringLiteral("document"), doc);
            state.insert(QStringLiteral("position"), position);
        }
        store(m_key, state);
    }

    void restorePosition(View *view, const QJsonObject &position)
    {
        if (!view || !view->tableView() || !view->model() || position.isEmpty())
            return;
        const QString doc = documentKey(view);
        if (doc.isEmpty() || position.value(QStringLiteral("document")).toString() != doc)
            return;
        DocumentModel *model = view->model();
        auto matches = [&](BrickLink::Lot *lot) {
            if (!lot)
                return false;
            const QString item = lot->item() ? QString::fromLatin1(lot->item()->id()) : QString();
            const int color = lot->color() ? int(lot->color()->id()) : -1;
            return item == position.value(QStringLiteral("itemId")).toString()
                    && color == position.value(QStringLiteral("colorId")).toInt(-1);
        };
        if (position.contains(QStringLiteral("row"))) {
            const int row = position.value(QStringLiteral("row")).toInt(-1);
            BrickLink::Lot *found = nullptr;
            if (row >= 0 && row < model->rowCount()) {
                auto *lot = model->lot(model->index(row, 0));
                if (matches(lot))
                    found = lot;
            }
            if (!found) {
                const auto &lots = model->lots();
                for (auto *lot : lots) {
                    if (matches(lot)) {
                        found = lot;
                        break;
                    }
                }
            }
            if (found)
                view->selectLot(found);
        }
        if (position.contains(QStringLiteral("scroll")))
            view->tableView()->verticalScrollBar()->setValue(position.value(QStringLiteral("scroll")).toInt());
    }

    void restore(const QJsonObject &state)
    {
        View *view = m_view ? m_view() : nullptr;
        if (!view)
            return;
        m_restoring = true;
        if (state.contains(QStringLiteral("drawer"))) {
            view->setActiveDrawer(state.value(QStringLiteral("drawer")).toString());
            if (m_publish)
                m_publish(view->activeDrawer());
        }
        if (state.contains(QStringLiteral("drawerFilterActive"))) {
            if (state.value(QStringLiteral("drawerFilterActive")).toBool()) {
                QString filter = state.value(QStringLiteral("drawerFilter")).toString();
                if (filter == QLatin1String("__EMPTY__"))
                    filter.clear();
                view->setDrawerFilter(filter);
            } else {
                view->clearDrawerFilter();
            }
        }
        if (state.contains(QStringLiteral("scanSource"))) {
            if (auto *inspector = m_inspector ? m_inspector() : nullptr) {
                const int source = sourceValue(state.value(QStringLiteral("scanSource")).toString());
                if (int(inspector->scanSource()) != source)
                    inspector->setScanSource(CockpitInspectorWidget::ScanSource(source));
            }
        }
        const QString doc = documentKey(view);
        const QJsonObject positions = state.value(QStringLiteral("positions")).toObject();
        if (!doc.isEmpty() && positions.contains(doc))
            restorePosition(view, positions.value(doc).toObject());
        m_restoring = false;
    }

    static bool validText(const QJsonValue &value, int limit)
    {
        if (!value.isString() || value.toString().size() > limit)
            return false;
        for (QChar ch : value.toString()) {
            if (!ch.isPrint())
                return false;
        }
        return true;
    }

    static bool validate(const QJsonObject &patch)
    {
        for (auto it = patch.begin(); it != patch.end(); ++it) {
            const QString &k = it.key();
            const QJsonValue v = it.value();
            if (k == QLatin1String("drawer") || k == QLatin1String("drawerFilter")) {
                if (!validText(v, 40)) return false;
            } else if (k == QLatin1String("drawerFilterActive")) {
                if (!v.isBool()) return false;
            } else if (k == QLatin1String("scanSource")) {
                const QString s = v.toString();
                if (s != QLatin1String("webcam") && s != QLatin1String("phone") && s != QLatin1String("photo"))
                    return false;
            } else if (k == QLatin1String("phoneScroll") || k == QLatin1String("phoneZoom")) {
                if (!v.isDouble() || !std::isfinite(v.toDouble()) || v.toDouble() < 0 || v.toDouble() > 10000000)
                    return false;
            } else {
                return false;
            }
        }
        return true;
    }

    void applyPatch(const QJsonObject &patch)
    {
        View *view = m_view ? m_view() : nullptr;
        if (!view)
            return;
        m_restoring = true;
        if (patch.contains(QStringLiteral("drawer"))) {
            view->setActiveDrawer(patch.value(QStringLiteral("drawer")).toString());
            if (m_publish)
                m_publish(view->activeDrawer());
        }
        if (patch.contains(QStringLiteral("drawerFilterActive")) || patch.contains(QStringLiteral("drawerFilter"))) {
            const bool active = patch.contains(QStringLiteral("drawerFilterActive"))
                    ? patch.value(QStringLiteral("drawerFilterActive")).toBool() : true;
            if (active) {
                QString filter = patch.value(QStringLiteral("drawerFilter")).toString(view->drawerFilter());
                if (filter == QLatin1String("__EMPTY__"))
                    filter.clear();
                view->setDrawerFilter(filter);
            } else {
                view->clearDrawerFilter();
            }
        }
        if (patch.contains(QStringLiteral("scanSource"))) {
            if (auto *inspector = m_inspector ? m_inspector() : nullptr) {
                const int source = sourceValue(patch.value(QStringLiteral("scanSource")).toString());
                if (int(inspector->scanSource()) != source)
                    inspector->setScanSource(CockpitInspectorWidget::ScanSource(source));
            }
        }
        m_restoring = false;
        save();
        QJsonObject state = load(m_key);
        for (const QString &field : { QStringLiteral("phoneScroll"), QStringLiteral("phoneZoom") }) {
            if (patch.contains(field))
                state.insert(field, patch.value(field));
        }
        store(m_key, state);
    }

    ViewGetter m_view;
    InspectorGetter m_inspector;
    DrawerPublisher m_publish;
    QString m_key;
    qint64 m_lastSeen = 0;
    bool m_active = false;
    bool m_restoring = false;
};
