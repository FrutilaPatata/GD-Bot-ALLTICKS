#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace gdbot {
// Fixed-width, most-significant-tick-first increment. Two-player masks use base 4.
inline bool incrementPattern(std::vector<uint8_t>& pattern, uint8_t choices) {
    for (size_t i = pattern.size(); i != 0; --i) {
        if (++pattern[i - 1] < choices) return true;
        pattern[i - 1] = 0;
    }
    return false;
}

// Exhaustive traversal or a death-guided click-backtracking heuristic.
// Both assume deterministic simulation, starting from the same state.
class Search {
    std::vector<uint8_t> m_path;
    size_t m_cursor = 0;
    size_t m_limit;
    uint8_t m_choices;
    bool m_deathBacktracking;
    struct Rescue {
        size_t deathTick;
        size_t clickTick;
        uint8_t mask;
    };
    std::vector<Rescue> m_rescues;
    // The numeric successor of the latest completion. Death rescues retain
    // its earlier input states, replacing only the suffix being explored.
    std::vector<uint8_t> m_guidedBase;

    void rebuildGuidedPath() {
        m_path = m_guidedBase;
        if (!m_rescues.empty()) m_path.resize(m_rescues.front().clickTick + 1, 0);
        for (auto const& rescue : m_rescues) {
            m_path.resize(rescue.clickTick + 1, 0);
            m_path[rescue.clickTick] = rescue.mask;
        }
        m_cursor = 0;
    }
    bool moveClickEarlier() {
        while (!m_rescues.empty()) {
            auto& rescue = m_rescues.back();
            size_t firstAllowed = m_rescues.size() > 1 ? m_rescues[m_rescues.size() - 2].clickTick + 1 : 0;
            if (rescue.mask + 1 < m_choices) {
                ++rescue.mask;
                rebuildGuidedPath();
                return true;
            }
            if (rescue.clickTick > firstAllowed) {
                --rescue.clickTick;
                rescue.mask = 1;
                rebuildGuidedPath();
                return true;
            }
            m_rescues.pop_back();
        }
        rebuildGuidedPath();
        return false;
    }
    bool advanceGuided(size_t deathTick) {
        if (m_rescues.empty() || deathTick > m_rescues.back().deathTick) {
            size_t firstAllowed = m_rescues.empty() ? 0 : m_rescues.back().clickTick + 1;
            if (deathTick != 0 && deathTick - 1 >= firstAllowed) {
                // Never try a rescue on the fatal tick itself. Keep earlier
                // successful clicks and start one tick before the new death.
                m_rescues.push_back({deathTick, deathTick - 1, 1});
                rebuildGuidedPath();
                return true;
            }
        }
        return moveClickEarlier();
    }
public:
    Search(size_t ticks, bool twoPlayers, bool deathBacktracking = false)
      : m_limit(ticks), m_choices(twoPlayers ? 4 : 2), m_deathBacktracking(deathBacktracking) {}
    bool deathBacktracking() const { return m_deathBacktracking; }
    bool automaticEnd() const { return m_limit == 0; }
    bool atLimit() const { return !automaticEnd() && m_cursor >= m_limit; }
    size_t tick() const { return m_cursor; }
    auto const& path() const { return m_path; }
    uint8_t next() {
        if (atLimit()) throw std::out_of_range("search horizon");
        if (m_cursor == m_path.size()) m_path.push_back(0);
        return m_path[m_cursor++];
    }
    bool advance() {
        if (m_deathBacktracking)
            return m_cursor == 0 ? moveClickEarlier() : advanceGuided(m_cursor - 1);
        return advance(m_cursor);
    }
    bool advanceAtLimit() {
        // The limit blocks the next tick: the last recorded tick is still a
        // usable rescue position, unlike an actually fatal recorded tick.
        return m_deathBacktracking ? advanceGuided(m_cursor) : advance(m_cursor);
    }
    bool advance(size_t terminalTicks) {
        // Verification replays rewind the cursor, so their original terminal
        // prefix length can be supplied explicitly when continuing the search.
        if (terminalTicks > m_path.size()) throw std::out_of_range("terminal prefix");
        if (m_deathBacktracking) {
            m_path.resize(terminalTicks);
            auto width = std::max(m_path.size(), m_guidedBase.size());
            m_path.resize(width, 0);
            m_guidedBase.resize(width, 0);
            // A rescue can revisit an earlier winning pattern. Advance at
            // least past the current numeric starting point, so that such a
            // completion cannot send us around the same cycle forever.
            if (std::lexicographical_compare(m_path.begin(), m_path.end(),
                    m_guidedBase.begin(), m_guidedBase.end())) m_path = m_guidedBase;
            m_rescues.clear();
            m_cursor = 0;
            if (!incrementPattern(m_path, m_choices)) return false;
            m_guidedBase = m_path;
            return true;
        }
        m_path.resize(terminalTicks);
        m_cursor = 0;
        while (!m_path.empty()) {
            if (++m_path.back() < m_choices) return true;
            m_path.pop_back();
        }
        return false;
    }
    void replay() { m_cursor = 0; }
};
}
