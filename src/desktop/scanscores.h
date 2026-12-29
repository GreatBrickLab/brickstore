#pragma once
#include "utility/addperf.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QUuid>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <functional>

#include "bricklink/color.h"
#include "bricklink/item.h"
#include "bricklink/lot.h"
#include "common/config.h"
#include "common/documentmodel.h"

namespace ScanScores {

inline int thresholdPercent()
{
    bool ok = false;
    const int value = Config::inst()->value(QStringLiteral("Scanner/AutoAddThresholdPercent"), 80).toInt(&ok);
    if (!ok)
        return 80;
    return std::clamp(int(std::lround(value / 5.0)) * 5, 60, 95);
}

inline double threshold()
{
    return thresholdPercent() / 100.0;
}

inline double blobThreshold()
{
    return std::max(thresholdPercent() - 15, 60) / 100.0;
}

inline QString percent(double score)
{
    if (!std::isfinite(score))
        return QStringLiteral("0%");
    return QString::number(std::clamp(int(std::lround(score * 100.0)), 0, 100)) + QLatin1Char('%');
}

inline QString logPath()
{
    const QString test = qEnvironmentVariable("BRICKSTORE_TEST_SETTINGS");
    if (!test.isEmpty())
        return test + QStringLiteral(".scan-scores.csv");
#if defined(Q_OS_MACOS)
    const QString base = QDir::homePath() + QStringLiteral("/Library/Application Support/BrickStore");
#elif defined(Q_OS_WIN)
    const QString base = QDir::homePath() + QStringLiteral("/AppData/Roaming/BrickStore");
#else
    const QString base = QDir::homePath() + QStringLiteral("/.local/share/BrickStore");
#endif
    return base + QStringLiteral("/scan-scores.csv");
}

struct Entry {
    QString id;
    QString source;
    double score = -1;
    int threshold = 80;
    QString topPart, topColor, action, outcome = QStringLiteral("pending");
    QString selectedPart, selectedColor;
    QPointer<DocumentModel> model;
    BrickLink::Lot *lot = nullptr;
    QString lotPart, lotColor;
    int quantity = 0;
    bool tracking = false;
    QString boxDiagnostic;
    bool needsCheck = false;
    bool hasLocation = false;
    double locationX = 0.5;
    double locationY = 0.5;
};

struct State {
    QVector<Entry> entries;
    QSet<DocumentModel *> watched;
    QPointer<QTimer> timer;
    QString current;
    bool started = false;
};

inline State &state()
{
    static State *s = new State;
    return *s;
}

inline QString partId(const BrickLink::Item *item)
{
    return item ? QString::fromLatin1(item->id()) : QString();
}

inline QString colorId(const BrickLink::Color *color)
{
    return color ? QString::number(color->id()) : QString();
}

inline Entry *find(const QString &id)
{
    if (id.isEmpty())
        return nullptr;
    auto &entries = state().entries;
    for (qsizetype i = entries.size(); i-- > 0;) {
        if (entries.at(i).id == id)
            return &entries[i];
    }
    return nullptr;
}

inline QString csv(QString value)
{
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + value + QLatin1Char('"');
}

// Append-only local log. Later rows with the same scan_id record later decisions.
inline void write(const Entry &e)
{
    ADD_PERF("scan_log");
    const QString path = logPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        qWarning("Could not write the local scan score log");
        return;
    }
    QByteArray data;
    if (file.size() == 0)
        data = "timestamp,scan_id,source,top_score,threshold,top_part,top_color,action,outcome,selected_part,selected_color\n";
    const QStringList fields {
        QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
        e.id, e.source,
        e.score >= 0 ? percent(e.score).chopped(1) : QString(),
        QString::number(e.threshold),
        e.topPart, e.topColor, e.action, e.outcome, e.selectedPart, e.selectedColor
    };
    QStringList escaped;
    for (const auto &f : fields)
        escaped << csv(f);
    data += escaped.join(QLatin1Char(',')).toUtf8() + '\n';
    file.write(data);
}

template <typename Candidates>
inline QString begin(const Candidates &candidates, const QString &source, const QString &action)
{
    Entry e;
    e.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    e.source = source;
    e.threshold = thresholdPercent();
    e.action = action;
    for (const auto &c : candidates) {
        if (!c.item)
            continue;
        const double score = std::isfinite(c.score) ? c.score : 0.0;
        if (e.score < 0 || score > e.score) {
            e.score = std::max(0.0, score);
            e.topPart = partId(c.item);
            e.topColor = colorId(c.color);
        }
    }
    if (e.score < 0 && action.isEmpty())
        e.action = QStringLiteral("not_recognized");
    if (e.score < 0)
        e.outcome = QStringLiteral("not_recognized");
    auto &entries = state().entries;
    entries.append(e);
    if (entries.size() > 3000)
        entries.removeFirst();
    write(e);
    return e.id;
}

inline void boxDecision(const QString &id, const QString &diagnostic, const QString &decision)
{
    Entry *entry = find(id);
    if (!entry || diagnostic.isEmpty())
        return;
    entry->boxDiagnostic = diagnostic;
    Entry line;
    line.id = entry->id;
    line.source = entry->source;
    line.score = entry->score;
    line.threshold = entry->threshold;
    line.topPart = entry->topPart;
    line.topColor = entry->topColor;
    line.action = QStringLiteral("box_count");
    line.outcome = diagnostic + QStringLiteral(" decision=") + decision;
    write(line);
}

inline void decision(const QString &id, const QString &outcome,
                     const BrickLink::Item *item = nullptr, const BrickLink::Color *color = nullptr,
                     const QString &action = QString())
{
    Entry *e = find(id);
    if (!e)
        return;
    const QString p = item ? partId(item) : e->selectedPart;
    const QString c = item ? colorId(color) : e->selectedColor;
    const QString a = action.isEmpty() ? e->action : action;
    if (e->outcome == outcome && e->selectedPart == p && e->selectedColor == c && e->action == a)
        return;
    e->outcome = outcome;
    e->selectedPart = p;
    e->selectedColor = c;
    e->action = a;
    write(*e);
}

inline QString outcomeFor(const Entry &e, const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (partId(item) != e.topPart)
        return QStringLiteral("changed");
    if (!e.topColor.isEmpty() && colorId(color) != e.topColor)
        return QStringLiteral("changed_color");
    return QStringLiteral("accepted");
}

inline void choose(const QString &id, const BrickLink::Item *item, const BrickLink::Color *color)
{
    if (const Entry *e = find(id))
        decision(id, outcomeFor(*e, item, color), item, color);
}

inline void checkModels()
{
    auto &entries = state().entries;
    for (auto &e : entries) {
        if (!e.tracking)
            continue;
        if (!e.model) {
            e.tracking = false;
            e.lot = nullptr;
            continue;
        }
        DocumentModel *model = e.model;
        if (!e.lot || !model->lots().contains(e.lot)) {
            e.tracking = false;
            e.lot = nullptr;
            e.outcome = QStringLiteral("removed");
            write(e);
            continue;
        }
        const QString p = partId(e.lot->item());
        const QString c = colorId(e.lot->color());
        const int q = e.lot->quantity();
        const bool changed = p != e.lotPart || c != e.lotColor;
        if (changed) {
            e.lotPart = p;
            e.lotColor = c;
            e.quantity = q;
            e.selectedPart = p;
            e.selectedColor = c;
            e.outcome = outcomeFor(e, e.lot->item(), e.lot->color());
            if (e.outcome == QLatin1String("accepted") && e.action == QLatin1String("auto_added")) {
                // Returning to the recognized match is still a user change, but the final part matches.
            }
            write(e);
        } else if (q < e.quantity) {
            e.quantity = q;
            e.outcome = QStringLiteral("removed");
            write(e);
        } else {
            e.quantity = q;
        }
    }
}

inline void scheduleCheck()
{
    auto &s = state();
    if (!s.timer) {
        if (!QCoreApplication::instance())
            return;
        s.timer = new QTimer(QCoreApplication::instance());
        s.timer->setSingleShot(true);
        s.timer->setInterval(0);
        QObject::connect(s.timer, &QTimer::timeout, s.timer, []() { checkModels(); });
    }
    s.timer->start();
}

inline void watch(DocumentModel *model)
{
    auto &s = state();
    if (!model || s.watched.contains(model))
        return;
    s.watched.insert(model);
    QObject::connect(model, &QAbstractItemModel::dataChanged, model, []() { scheduleCheck(); });
    QObject::connect(model, &DocumentModel::lotCountChanged, model, [](int) { scheduleCheck(); });
    QObject::connect(model, &QAbstractItemModel::modelReset, model, []() { scheduleCheck(); });
    QObject::connect(model, &QObject::destroyed, QCoreApplication::instance(), [model]() {
        state().watched.remove(model);
        for (auto &e : state().entries) {
            if (e.tracking && !e.model) {
                e.tracking = false;
                e.lot = nullptr;
            }
        }
    });
}

inline void attach(const QString &id, DocumentModel *model, BrickLink::Lot *lot)
{
    if (!model || !lot || !model->lots().contains(lot))
        return;
    // Flush earlier changes before another scan merges into the same lot.
    checkModels();
    Entry *e = find(id);
    if (!e)
        return;
    for (auto &other : state().entries) {
        if (other.tracking && other.model == model && other.lot == lot)
            other.quantity = lot->quantity();
    }
    e = find(id);
    e->model = model;
    e->lot = lot;
    e->lotPart = partId(lot->item());
    e->lotColor = colorId(lot->color());
    e->quantity = lot->quantity();
    e->tracking = true;
    watch(model);
}

inline QString latestFor(DocumentModel *model, const BrickLink::Lot *lot)
{
    const auto &entries = state().entries;
    for (qsizetype i = entries.size(); i-- > 0;) {
        const auto &e = entries.at(i);
        if (e.tracking && e.model == model && e.lot == lot)
            return e.id;
    }
    return QString();
}

inline bool needsCheck(DocumentModel *model, const BrickLink::Lot *lot)
{
    for (const auto &e : state().entries) {
        if (e.tracking && e.needsCheck && e.model == model && e.lot == lot)
            return true;
    }
    return false;
}

inline void splitAdjusted(DocumentModel *model, const BrickLink::Lot *original, const QString &id)
{
    if (!model || !original || !model->lots().contains(original))
        return;
    for (auto &other : state().entries) {
        if (other.id != id && other.tracking && other.model == model && other.lot == original)
            other.quantity = original->quantity();
    }
}

inline void corrected(const QString &id, DocumentModel *model, BrickLink::Lot *lot)
{
    Entry *e = find(id);
    if (!e || !model || !lot || !model->lots().contains(lot))
        return;
    e->model = model;
    e->lot = lot;
    e->tracking = true;
    e->lotPart = partId(lot->item());
    e->lotColor = colorId(lot->color());
    e->quantity = lot->quantity();
    choose(id, lot->item(), lot->color());
}

struct Scope {
    QString previous;
    explicit Scope(const QString &id) : previous(state().current) { state().current = id; }
    ~Scope() { state().current = previous; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

class ThresholdSlider : public QSlider
{
public:
    explicit ThresholdSlider(QWidget *parent) : QSlider(Qt::Horizontal, parent) { }
protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
};

inline void syncControls()
{
    const int value = thresholdPercent();
    const QString label = QCoreApplication::translate("ScanScores", "Auto %1%").arg(value);
    for (QWidget *w : QApplication::allWidgets()) {
        if (!w->property("ScanScoreThresholdControl").toBool())
            continue;
        if (auto *slider = w->findChild<QSlider *>(QString(), Qt::FindDirectChildrenOnly)) {
            QSignalBlocker block(slider);
            slider->setValue(value / 5);
        }
        if (auto *text = w->findChild<QLabel *>(QString(), Qt::FindDirectChildrenOnly))
            text->setText(label);
    }
}

inline void setThresholdPercent(int value)
{
    value = std::clamp(int(std::lround(value / 5.0)) * 5, 60, 95);
    Config::inst()->setValue(QStringLiteral("Scanner/AutoAddThresholdPercent"), value);
    syncControls();
}

inline QWidget *createControl(QWidget *parent, const QString &name)
{
    auto *box = new QWidget(parent);
    box->setObjectName(name);
    box->setProperty("ScanScoreThresholdControl", true);
    auto *layout = new QHBoxLayout(box);
    layout->setContentsMargins(0, 0, 2, 0);
    layout->setSpacing(2);
    const QString tip = QCoreApplication::translate("ScanScores", "Matches at or above this add automatically");
    auto *label = new QLabel(box);
    label->setObjectName(name + QStringLiteral("Label"));
    QFont font = label->font();
    font.setPixelSize(10);
    label->setFont(font);
    label->setStyleSheet(QStringLiteral("QLabel { font-size: 10px; }"));
    label->setFixedSize(52, 18);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setToolTip(tip);
    auto *slider = new ThresholdSlider(box);
    slider->setObjectName(name + QStringLiteral("Slider"));
    slider->setRange(12, 19);
    slider->setSingleStep(1);
    slider->setPageStep(1);
    slider->setFixedSize(48, 18);
    slider->setStyleSheet(QStringLiteral(
        "QSlider { min-height: 16px; max-height: 18px; }"
        "QSlider::groove:horizontal { height: 3px; background: #475569; border-radius: 1px; }"
        "QSlider::handle:horizontal { background: #e6edf3; width: 9px; margin: -3px 0; border-radius: 4px; }"));
    slider->setToolTip(tip);
    slider->setAccessibleName(QCoreApplication::translate("ScanScores", "Auto-add threshold"));
    slider->setAccessibleDescription(tip);
    slider->setValue(thresholdPercent() / 5);
    label->setText(QCoreApplication::translate("ScanScores", "Auto %1%").arg(thresholdPercent()));
    box->setToolTip(tip);
    layout->addWidget(label);
    layout->addWidget(slider);
    box->setFixedSize(108, 22);
    QObject::connect(slider, &QSlider::valueChanged, box, [](int value) {
        setThresholdPercent(value * 5);
    });
    return box;
}

} // namespace ScanScores
