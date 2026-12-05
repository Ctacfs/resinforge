#pragma once

// Snapshot-based undo/redo history with merging of consecutive edits of the same field.

#include <chrono>
#include <cstddef>
#include <deque>
#include <string>
#include <utility>

namespace resinforge::core {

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
    // nothing) when the state did not change.
    bool push(T state, const std::string& mergeKey = {}, Clock::time_point now = Clock::now())
    {
        if (state == m_current) {
            return false;
        }
        const bool merge =
            !mergeKey.empty() && mergeKey == m_lastKey && !m_undo.empty() && now - m_lastTime <= m_window;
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
        return true;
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
    T m_current;
    std::deque<T> m_undo;
    std::deque<T> m_redo;
    std::chrono::milliseconds m_window;
    std::size_t m_limit;
    std::string m_lastKey;
    Clock::time_point m_lastTime{};
};

} // namespace resinforge::core
