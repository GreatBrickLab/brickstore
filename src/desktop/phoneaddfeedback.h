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
