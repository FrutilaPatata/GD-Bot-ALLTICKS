#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace gdbot {
// Lazy depth-first traversal. Death or completion terminates a prefix.
// This pruning assumes deterministic simulation, starting from the same state.
class Search {
    std::vector<uint8_t> m_path;
    size_t m_cursor = 0;
    size_t m_limit;
    uint8_t m_choices;
public:
    Search(size_t ticks, bool twoPlayers)
      : m_limit(ticks), m_choices(twoPlayers ? 4 : 2) {
        if (!ticks) throw std::invalid_argument("ticks must be positive");
    }
    bool atLimit() const { return m_cursor == m_limit; }
    size_t tick() const { return m_cursor; }
    auto const& path() const { return m_path; }
    uint8_t next() {
        if (atLimit()) throw std::out_of_range("search horizon");
        if (m_cursor == m_path.size()) m_path.push_back(0);
        return m_path[m_cursor++];
    }
    bool advance() { return advance(m_cursor); }
    bool advance(size_t terminalTicks) {
        // Verification replays rewind the cursor, so their original terminal
        // prefix length can be supplied explicitly when continuing the search.
        if (terminalTicks > m_path.size()) throw std::out_of_range("terminal prefix");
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
