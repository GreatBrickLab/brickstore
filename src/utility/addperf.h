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
    state().coveredNs = 0;
}

inline void addLocked(const char *key, qint64 ns)
{
    auto &m = state().metrics[key];
    m.ns += ns;
    ++m.calls;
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
        if (s.active)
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
        m_active = s.active || separate;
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
            if (s.active)
                addLocked(m_key, ns);
            if (s.active && m_top && m_key && std::string(m_key) != "recognition_wait"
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
        }
        if (!s.timer) {
            s.timer = new QTimer(QCoreApplication::instance());
            s.timer->setSingleShot(true);
        }
        QObject::connect(s.timer, &QTimer::timeout, s.timer, AddPerf::flush, Qt::UniqueConnection);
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
