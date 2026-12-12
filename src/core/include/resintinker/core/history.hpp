#pragma once

// Snapshot-based undo/redo history with merging of consecutive edits of the same field.

#include <chrono>
#include <cstddef>
#include <deque>
#include <string>
#include <utility>

namespace resintinker::core {

template <class T>
class History
{
public:
    using Clock = std::chrono::steady_clock;

    explicit History(T initial = {}, std::chrono::milliseconds mergeWindow = std::chrono::milliseconds(1000),
                     std::size_t limit = 500)
        : m_current(std::move(initial)), m_window(mergeWindow), m_limit(limit)
    {
    }

    // Starts over with a new state and empty history.
    void reset(T state)
    {
        m_current = std::move(state);
        m_undo.clear();
        m_redo.clear();
        m_lastKey.clear();
    }

    [[nodiscard]] const T& current() const { return m_current; }
    [[nodiscard]] bool canUndo() const { return !m_undo.empty(); }
    [[nodiscard]] bool canRedo() const { return !m_redo.empty(); }

    // Records a new state. A non-empty mergeKey equal to the previous push's key within the merge
    // window replaces the current state instead of adding an undo step. Returns false (and records
    // nothing) when the state did not change. Gesture pushes (e.g. one drag) with the same key merge
    // regardless of the time window.
    bool push(T state, const std::string& mergeKey = {}, Clock::time_point now = Clock::now(), bool gesture = false)
    {
        if (state == m_current) {
            return false;
        }
        const bool sameKey = !mergeKey.empty() && mergeKey == m_lastKey && !m_undo.empty();
        const bool merge = sameKey && ((gesture && m_lastGesture) || now - m_lastTime <= m_window);
        if (!merge) {
            m_undo.push_back(std::move(m_current));
            if (m_undo.size() > m_limit) {
                m_undo.pop_front();
            }
        }
        m_current = std::move(state);
        m_redo.clear();
        m_lastKey = mergeKey;
        m_lastTime = now;
        m_lastGesture = gesture;
        return true;
    }

    // Ends a gesture: a step that ended where it started is dropped.
    void endGesture(const std::string& key)
    {
        if (isOpenGesture(key) && m_current == m_undo.back()) {
            m_undo.pop_back();
        }
        m_lastKey.clear();
        m_lastGesture = false;
    }

    // Cancels a gesture: back to the state before it, without an undo or redo entry. Returns true if
    // the state changed.
    bool cancelGesture(const std::string& key)
    {
        const bool open = isOpenGesture(key);
        if (open) {
            m_current = std::move(m_undo.back());
            m_undo.pop_back();
        }
        m_lastKey.clear();
        m_lastGesture = false;
        return open;
    }

    bool undo()
    {
        if (m_undo.empty()) {
            return false;
        }
        m_redo.push_back(std::move(m_current));
        m_current = std::move(m_undo.back());
        m_undo.pop_back();
        m_lastKey.clear();
        return true;
    }

    bool redo()
    {
        if (m_redo.empty()) {
            return false;
        }
        m_undo.push_back(std::move(m_current));
        m_current = std::move(m_redo.back());
        m_redo.pop_back();
        m_lastKey.clear();
        return true;
    }

private:
    bool isOpenGesture(const std::string& key) const
    {
        return !key.empty() && m_lastGesture && key == m_lastKey && !m_undo.empty();
    }

    T m_current;
    std::deque<T> m_undo;
    std::deque<T> m_redo;
    std::chrono::milliseconds m_window;
    std::size_t m_limit;
    std::string m_lastKey;
    Clock::time_point m_lastTime{};
    bool m_lastGesture = false;
};

} // namespace resintinker::core
