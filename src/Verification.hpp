#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>
#include "InputTrace.hpp"

namespace gdbot {
enum class FinishResult { NeedsReplay, Matched, Mismatch, Ignored };

class Verification {
    enum class Phase { Searching, WaitingForReset, Replaying, Finished };
    Phase m_phase = Phase::Searching;
    std::vector<uint8_t> m_solution;
public:
    bool replaying() const { return m_phase == Phase::Replaying; }
    auto const& solution() const { return m_solution; }
    void clear() { m_solution.clear(); m_phase = Phase::Searching; }
    void onReset() {
        if (m_phase == Phase::WaitingForReset) m_phase = Phase::Replaying;
    }
    void skipCandidate(std::span<uint8_t const> inputs) {
        m_solution.assign(inputs.begin(), inputs.end());
        m_phase = Phase::Finished;
    }
    FinishResult finish(std::span<uint8_t const> inputs) {
        if (m_phase == Phase::Searching) {
            m_solution.assign(inputs.begin(), inputs.end());
            m_phase = Phase::WaitingForReset;
            return FinishResult::NeedsReplay;
        }
        if (m_phase != Phase::Replaying) return FinishResult::Ignored;
        m_phase = Phase::Finished;
        // A render frame can contain several physics ticks. Completion can be
        // reported later in that batch without introducing another input.
        bool matches = inputTrace(inputs) == inputTrace(m_solution);
        return matches ? FinishResult::Matched : FinishResult::Mismatch;
    }
};
}
