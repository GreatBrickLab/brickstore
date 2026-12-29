#pragma once

#include <functional>
#include <memory>

namespace PhoneAddFeedback {
inline bool active = false;
inline bool keepFocus = false;

// Collect one phone scan's add sound until its recognition warnings are known.
struct Sound
{
    bool collecting = true;
    int normal = -1;
    int warning = -1;
    bool played = false;
    std::function<void(int)> emitTone;

    void flush()
    {
        if (collecting || normal < 0 || played)
            return;
        played = true;
        if (emitTone)
            emitTone(warning >= 0 ? warning : normal);
    }
};
inline std::shared_ptr<Sound> sound;

class Scope
{
public:
    explicit Scope(bool on, bool collect = false)
        : m_previous(active), m_previousFocus(keepFocus), m_previousSound(sound),
          m_collect(on && collect)
    {
        active = on;
        if (m_collect)
            sound = std::make_shared<Sound>();
        else if (on != m_previous)
            sound.reset();
    }
    ~Scope()
    {
        auto finished = sound;
        active = m_previous;
        keepFocus = m_previousFocus;
        sound = m_previousSound;
        if (m_collect && finished) {
            finished->collecting = false;
            finished->flush();
        }
    }
    void setKeepFocus(bool on) { keepFocus = on; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    bool m_previous;
    bool m_previousFocus;
    std::shared_ptr<Sound> m_previousSound;
    bool m_collect;
};
}

// Desktop scans: one result sound for the whole add, including drawer changes and multi-adds.
namespace DesktopScanSound {
struct Sound
{
    bool collecting = true;
    bool played = false;
    int pending = 0;
    int normal = -1;
    int warning = -1;
    int fallback = -1;
    int drawer = -1;
    std::function<void(int)> emitTone;

    void add(int tone)
    {
        if (played)
            return;
        if (tone == 3 || tone == 8) {
            if (warning < 0 || tone == 3)
                warning = tone;
        } else if (tone == 2 || tone == 5) {
            drawer = tone;
        } else if (normal < 0) {
            normal = tone;
        }
        flush();
    }

    void flush()
    {
        if (collecting || played)
            return;
        if (normal < 0 && pending > 0)
            return;
        int tone = -1;
        if (warning >= 0)
            tone = warning;
        else if (normal >= 0)
            tone = normal;
        else if (fallback >= 0)
            tone = fallback;
        else
            tone = drawer;
        if (tone < 0)
            return;
        played = true;
        if (emitTone)
            emitTone(tone);
    }
};
inline std::shared_ptr<Sound> current;

class Deliver
{
public:
    explicit Deliver(std::shared_ptr<Sound> sound) : m_previous(current) { current = std::move(sound); }
    ~Deliver() { current = m_previous; }
    Deliver(const Deliver &) = delete;
    Deliver &operator=(const Deliver &) = delete;
private:
    std::shared_ptr<Sound> m_previous;
};

class Scope
{
public:
    explicit Scope(bool on) : m_previous(current)
    {
        if (!on)
            current.reset();
        else if (!current) {
            current = std::make_shared<Sound>();
            m_owner = current;
        }
    }
    ~Scope()
    {
        current = m_previous;
        if (m_owner) {
            m_owner->collecting = false;
            m_owner->flush();
        }
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    std::shared_ptr<Sound> m_previous;
    std::shared_ptr<Sound> m_owner;
};

struct PendingFinish
{
    std::shared_ptr<Sound> sound;
    ~PendingFinish()
    {
        if (sound) {
            --sound->pending;
            sound->flush();
        }
    }
};
}
