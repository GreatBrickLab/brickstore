#pragma once

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QDataStream>
#include <QIODevice>

// Full snapshots are stored as byte arrays, like the existing dock state.

namespace CockpitLayoutStore {

inline QString namesKey() { return QStringLiteral("MainWindow/SortingCockpit/CustomLayouts/Names"); }
inline QString userKey(const QString &name) { return QStringLiteral("MainWindow/SortingCockpit/CustomLayouts/") + name.trimmed() + QLatin1Char('/'); }
inline QString builtinKey(int preset) { return QStringLiteral("MainWindow/SortingCockpit/BuiltinLayoutOverrides/") + QString::number(preset); }
inline QString legacyKey() { return QStringLiteral("MainWindow/SortingCockpit/UserDockState"); }

inline QStringList names(QSettings &s) { return s.value(namesKey()).toStringList(); }

inline QByteArray encode(const QVariantMap &data)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_0);
    out << data;
    return bytes;
}

inline QVariantMap decode(const QByteArray &bytes)
{
    if (bytes.isEmpty())
        return {};
    QDataStream in(bytes);
    in.setVersion(QDataStream::Qt_6_0);
    QVariantMap data;
    in >> data;
    if (in.status() != QDataStream::Ok)
        return {};
    return data;
}

inline QVariantMap readUser(QSettings &s, const QString &name)
{
    const QString k = userKey(name);
    const QByteArray state = s.value(k + QStringLiteral("DockState")).toByteArray();
    if (state.isEmpty())
        return {};
    QVariantMap data = decode(s.value(k + QStringLiteral("Details")).toByteArray());
    data[QStringLiteral("DockState")] = state;
    if (s.contains(k + QStringLiteral("DrawerMode")))
        data[QStringLiteral("DrawerMode")] = s.value(k + QStringLiteral("DrawerMode")).toBool();
    else
        data.remove(QStringLiteral("DrawerMode"));
    if (s.contains(k + QStringLiteral("VisibleDocks")))
        data[QStringLiteral("VisibleDocks")] = s.value(k + QStringLiteral("VisibleDocks")).toStringList();
    return data;
}

inline void removeUserData(QSettings &s, const QString &name)
{
    const QString k = userKey(name);
    for (const auto &field : { "DockState", "DrawerMode", "VisibleDocks", "Details" })
        s.remove(k + QLatin1String(field));
}

inline void writeUser(QSettings &s, const QString &name, const QVariantMap &data)
{
    const QString k = userKey(name);
    removeUserData(s, name);
    s.setValue(k + QStringLiteral("DockState"), data.value(QStringLiteral("DockState")).toByteArray());
    if (data.contains(QStringLiteral("DrawerMode")))
        s.setValue(k + QStringLiteral("DrawerMode"), data.value(QStringLiteral("DrawerMode")).toBool());
    if (data.contains(QStringLiteral("VisibleDocks")))
        s.setValue(k + QStringLiteral("VisibleDocks"), data.value(QStringLiteral("VisibleDocks")).toStringList());
    s.setValue(k + QStringLiteral("Details"), encode(data));
    QStringList list = names(s);
    if (!list.contains(name.trimmed())) {
        list.append(name.trimmed());
        s.setValue(namesKey(), list);
    }
}

inline QVariantMap readBuiltin(QSettings &s, int preset)
{
    const QVariantMap data = decode(s.value(builtinKey(preset)).toByteArray());
    return data.value(QStringLiteral("DockState")).toByteArray().isEmpty() ? QVariantMap() : data;
}

inline void writeBuiltin(QSettings &s, int preset, const QVariantMap &data)
{
    s.setValue(builtinKey(preset), encode(data));
}
inline void resetBuiltin(QSettings &s, int preset) { s.remove(builtinKey(preset)); }

inline void eraseUser(QSettings &s, const QString &name)
{
    QStringList list = names(s);
    list.removeAll(name.trimmed());
    s.setValue(namesKey(), list);
    removeUserData(s, name);
}

inline bool renameUser(QSettings &s, const QString &from, const QString &to)
{
    const QString oldName = from.trimmed(), newName = to.trimmed();
    QStringList list = names(s);
    const int index = list.indexOf(oldName);
    if (index < 0 || newName.isEmpty())
        return false;
    if (oldName == newName)
        return true;
    if (list.contains(newName))
        return false;
    const QVariantMap data = readUser(s, oldName);
    if (data.isEmpty())
        return false;
    writeUser(s, newName, data);
    // Windows registry keys are case-insensitive: both names can refer to the same data.
    if (oldName.compare(newName, Qt::CaseInsensitive) != 0)
        removeUserData(s, oldName);
    list[index] = newName;
    s.setValue(namesKey(), list);
    return true;
}

inline void migrate(QSettings &s)
{
    const QString marker = QStringLiteral("MainWindow/SortingCockpit/UserDockStateMigrated");
    if (s.value(marker, false).toBool())
        return;
    const QByteArray legacy = s.value(legacyKey()).toByteArray();
    if (legacy.isEmpty())
        return;
    const QStringList list = names(s);
    QString name = QStringLiteral("My Layout");
    for (int i = 2; list.contains(name, Qt::CaseInsensitive) || s.contains(userKey(name) + QStringLiteral("DockState")); ++i)
        name = QStringLiteral("My Layout %1").arg(i);
    QVariantMap data;
    data[QStringLiteral("DockState")] = legacy;
    writeUser(s, name, data);
    s.sync();
    if (s.status() == QSettings::NoError && readUser(s, name).value(QStringLiteral("DockState")).toByteArray() == legacy) {
        s.setValue(QStringLiteral("MainWindow/SortingCockpit/MigratedUserLayoutName"), name);
        s.setValue(marker, true);
        s.sync();
    }
    // Keep the original single-slot data as a recovery copy.
}

} // namespace CockpitLayoutStore
