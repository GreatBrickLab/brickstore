#pragma once

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace AddPerf {

struct Metric { qint64 ns = 0; int calls = 0; };
struct State {
    std::mutex mutex;
    std::map<std::string, Metric> metrics;
    bool active = false;
    int addDepth = 0;
    bool pending = false;
    qint64 coveredNs = 0;
    QTimer *timer = nullptr;
    QElapsedTimer window;
    QElapsedTimer recognition;
    QString lastLine;
};

inline State &state()
{
    static State *s = new State;
    return *s;
}

inline bool uiThread()
{
    auto *app = QCoreApplication::instance();
    return app && QThread::currentThread() == app->thread();
}

inline QString logPath()
{
    const QString test = qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS");
    if (!test.isEmpty())
        return test + QStringLiteral(".add-perf.log");
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
            + QStringLiteral("/scan-add-perf.log");
}

inline void resetLocked()
{
    state().metrics.clear();
    state().active = true;
    state().pending = false;
    state().window.invalidate();
    state().coveredNs = 0;
}

inline void addLocked(const char *key, qint64 ns)
{
    auto &m = state().metrics[key];
    m.ns += ns;
    ++m.calls;
}

inline bool expiredLocked()
{
    const auto &s = state();
    return s.pending && s.window.isValid() && s.window.elapsed() > 1200;
}

inline bool recordingLocked()
{
    return state().active && !expiredLocked();
}

inline void count(const char *key)
{
    auto &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (recordingLocked())
        addLocked(key, 0);
}

inline const char *const *sourceKeys()
{
    static const char *const keys[] = {
        "sync_top", "auto_timer", "camera_frames", "data_changed",
        "viewport_updates", "viewport_paints", nullptr
    };
    return keys;
}

inline void writeLine(const QString &kind, const std::map<std::string, Metric> &metrics)
{
    static const char *const keys[] = {
        "add_total", "segmentation", "recognition_wait", "document_insert",
        "autosave", "save", "flyup", "jump_to_drawer", "view_refresh",
        "filter", "sort", "picture", "model3d"
    };
    QStringList parts;
    parts << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) << kind;
    for (const char *key : keys) {
        const auto it = metrics.find(key);
        const Metric m = it == metrics.end() ? Metric { } : it->second;
        parts << QString::fromLatin1(key) + QStringLiteral("_ms=")
                 + QString::number(double(m.ns) / 1000000.0, 'f', 1)
                 + QLatin1Char('/') + QString::number(m.calls);
    }
    for (const auto &entry : metrics) {
        bool known = false;
        for (const char *key : keys)
            known = known || entry.first == key;
        if (!known)
            parts << QString::fromStdString(entry.first) + QStringLiteral("_ms=")
                     + QString::number(double(entry.second.ns) / 1000000.0, 'f', 1)
                     + QLatin1Char('/') + QString::number(entry.second.calls);
    }
    QStringList filtered;
    for (const QString &part : parts) {
        bool source = false;
        for (auto k = sourceKeys(); *k; ++k)
            source = source || part.startsWith(QString::fromLatin1(*k) + QStringLiteral("_ms="));
        if (!source)
            filtered << part;
    }
    parts = filtered;
    if (kind == QStringLiteral("add_perf")) {
        for (auto k = sourceKeys(); *k; ++k) {
            const auto it = metrics.find(*k);
            parts << QString::fromLatin1(*k) + QLatin1Char('=')
                     + QString::number(it == metrics.end() ? 0 : it->second.calls);
        }
        const auto w = metrics.find("__window");
        if (w != metrics.end())
            parts << QStringLiteral("window_ms=") + QString::number(w->second.ns / 1000000);
    }
    parts.removeIf([](const QString &part) { return part.startsWith(QStringLiteral("__window_ms=")); });
    const QString line = parts.join(QLatin1Char(' '));
    const QString path = logPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.size() > 2 * 1024 * 1024)
        (void) file.open(QIODevice::WriteOnly | QIODevice::Truncate);
    else
        (void) file.open(QIODevice::WriteOnly | QIODevice::Append);
    if (file.isOpen())
        file.write(line.toUtf8() + '\n');
    state().lastLine = line;
}

inline void flush()
{
    auto &s = state();
    std::map<std::string, Metric> copy;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        if (!s.pending)
            return;
        copy = s.metrics;
        if (s.window.isValid())
            copy["__window"] = Metric { std::min<qint64>(1200, s.window.elapsed()) * 1000000, 1 };
        s.window.invalidate();
        const auto total = copy.find("add_total");
        if (total != copy.end()) {
            const qint64 rest = std::max<qint64>(0, total->second.ns - s.coveredNs);
            copy["add_unscoped"] = Metric { rest, 1 };
        }
        s.pending = false;
        s.active = false;
    }
    if (s.timer)
        s.timer->stop();
    writeLine(QStringLiteral("add_perf"), copy);
}

inline void beginScan()
{
    if (!uiThread())
        return;
    flush();
    auto &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    resetLocked();
    s.recognition.start();
}

inline void beginRecognitionWait()
{
    if (!uiThread())
        return;
    auto &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.recognition.start();
}

inline void endRecognitionWait()
{
    if (!uiThread())
        return;
    auto &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.recognition.isValid()) {
        if (recordingLocked())
            addLocked("recognition_wait", s.recognition.nsecsElapsed());
        s.recognition.invalidate();
    }
}

class Scope {
public:
    explicit Scope(const char *key, bool separate = false) : m_key(key), m_separate(separate)
    {
        auto &s = state();
        std::lock_guard<std::mutex> lock(s.mutex);
        m_active = recordingLocked() || separate;
        if (!m_active)
            return;
        auto &st = stack();
        for (Scope *p : st) {
            if (p->m_key && std::string(p->m_key) == key) {
                m_active = false;
                return;
            }
        }
        m_top = st.empty();
        st.push_back(this);
        m_timer.start();
    }
    ~Scope()
    {
        if (!m_active)
            return;
        const qint64 ns = m_timer.nsecsElapsed();
        auto &st = stack();
        for (auto it = st.end(); it != st.begin();) {
            --it;
            if (*it == this) {
                st.erase(it);
                break;
            }
        }
        auto &s = state();
        bool standalone = false;
        {
            std::lock_guard<std::mutex> lock(s.mutex);
            if (recordingLocked())
                addLocked(m_key, ns);
            if (recordingLocked() && m_top && m_key && std::string(m_key) != "recognition_wait"
                    && std::string(m_key) != "add_total")
                s.coveredNs += ns;
            else if (m_separate)
                standalone = true;
        }
        if (standalone && uiThread()) {
            std::map<std::string, Metric> m;
            m[m_key] = Metric { ns, 1 };
            writeLine(QStringLiteral("save_perf"), m);
        }
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    static std::vector<Scope *> &stack()
    {
        static thread_local std::vector<Scope *> st;
        return st;
    }
    const char *m_key;
    bool m_separate;
    bool m_active = false;
    bool m_top = false;
    QElapsedTimer m_timer;
};

// Measures the synchronous part of an add. The log is written later so deferred
// refreshes, painting and fly-up animation are included.
class Root {
public:
    Root()
    {
        m_ui = uiThread();
        if (!m_ui)
            return;
        auto &s = state();
        if (s.addDepth == 0) {
            flush();
            std::lock_guard<std::mutex> lock(s.mutex);
            if (!s.active)
                resetLocked();
            m_outer = true;
            m_timer.start();
        }
        ++s.addDepth;
    }
    ~Root()
    {
        if (!m_ui)
            return;
        auto &s = state();
        --s.addDepth;
        if (!m_outer)
            return;
        {
            std::lock_guard<std::mutex> lock(s.mutex);
            const qint64 total = m_timer.nsecsElapsed();
            addLocked("add_total", total);
            s.pending = true;
            s.window.start();
        }
        if (!s.timer) {
            s.timer = new QTimer(QCoreApplication::instance());
            s.timer->setSingleShot(true);
            s.timer->setTimerType(Qt::PreciseTimer);
            // Connect once with a normal connection. Qt rejects UniqueConnection
            // for free functions, which left this window open until the next scan
            // in release builds.
            QObject::connect(s.timer, &QTimer::timeout, s.timer, []() { AddPerf::flush(); });
        }
        s.timer->start(1200);
    }
    Root(const Root &) = delete;
    Root &operator=(const Root &) = delete;
private:
    bool m_ui = false;
    bool m_outer = false;
    QElapsedTimer m_timer;
};

} // namespace AddPerf

#define ADD_PERF_JOIN2(a, b) a##b
#define ADD_PERF_JOIN(a, b) ADD_PERF_JOIN2(a, b)
#define ADD_PERF(name) AddPerf::Scope ADD_PERF_JOIN(addPerfScope, __LINE__)(name)
