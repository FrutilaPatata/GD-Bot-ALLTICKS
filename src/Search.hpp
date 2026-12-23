#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <optional>
#include <random>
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

// Ordered traversal, death-guided backtracking, or random input sampling.
// Pruning assumes deterministic simulation, starting from the same state.
class Search {
    std::vector<uint8_t> m_path;
    size_t m_cursor = 0;
    size_t m_limit;
    uint8_t m_choices;
    bool m_deathBacktracking;
    bool m_continuousBacktracking;
    bool m_randomInputs;
    std::mt19937_64 m_random;
    std::uniform_int_distribution<unsigned> m_inputChoice;
    struct OppositeTrial {
        size_t deathTick;
        size_t firstTick;
        uint8_t holdMask;
        uint8_t held;
        std::optional<double> progressAtDeath;
    };
    struct Rescue {
        size_t deathTick;
        size_t clickTick;
        uint8_t mask;
        uint8_t holdMask;
        size_t firstTick;
        uint8_t heldAtDeath;
        bool splitParent;
        std::optional<OppositeTrial> opposite;
        bool oppositeTried = false;
        bool endProbeTried = false;
        bool probeOnly = false;
        bool established = false;
        uint8_t robotMask = 0;
        size_t robotDuration = 1;
        bool robotGrowing = false;
        uint8_t groundedAtStart = 0;
        uint8_t airborneSeen = 0;
        uint8_t landed = 0;
        std::optional<double> progressAtDeath;
        uint8_t heldState() const { return (mask & holdMask) ^ heldAtDeath; }
        size_t endTick() const {
            auto end = (mask & holdMask) ? deathTick : clickTick + 1;
            return (mask & robotMask) ? std::max(end, clickTick + robotDuration) : end;
        }
    };
    uint8_t m_holdPlayers = 0;
    uint8_t m_previousInput = 0;
    uint8_t m_tailHold = 0;
    std::vector<uint8_t> m_observedHoldModes;
    std::vector<uint8_t> m_observedPlayers;
    uint8_t m_availablePlayers = 3;
    std::array<size_t, 2> m_holdStarts{};
    uint8_t m_robotPlayers = 0;
    std::array<size_t, 2> m_robotStarts{};
    std::vector<Rescue> m_rescues;
    std::optional<double> m_deathProgress;
    // The numeric successor of the latest completion. Death rescues retain
    // its earlier input states, replacing only the suffix being explored.
    std::vector<uint8_t> m_guidedBase;

    bool madeProgress(Rescue const& previous, size_t deathTick) const {
        if (m_deathProgress && previous.progressAtDeath)
            return *m_deathProgress > *previous.progressAtDeath + 0.01;
        return deathTick > previous.deathTick;
    }

    uint8_t playersAt(size_t tick) const {
        return tick < m_observedPlayers.size() ? m_observedPlayers[tick] : m_availablePlayers;
    }
    uint8_t choiceAfter(uint8_t current, size_t tick) const {
        auto allowed = playersAt(tick);
        for (unsigned choice = unsigned(current) + 1; choice < m_choices; ++choice)
            if (!(choice & ~allowed)) return uint8_t(choice);
        return m_choices;
    }
    bool incrementAvailablePattern() {
        for (size_t i = m_path.size(); i != 0; --i) {
            auto choice = choiceAfter(m_path[i - 1], i - 1);
            if (choice < m_choices) { m_path[i - 1] = choice; return true; }
            m_path[i - 1] = 0;
        }
        return false;
    }

    bool nextRandomAttempt() {
        m_path.clear();
        m_cursor = 0;
        m_previousInput = 0;
        m_tailHold = 0;
        m_rescues.clear();
        m_guidedBase.clear();
        m_observedHoldModes.clear();
        m_observedPlayers.clear();
        m_deathProgress.reset();
        return true; // Random sampling cannot establish that the tree is exhausted.
    }

    void rebuildGuidedPath() {
        m_path = m_guidedBase;
        m_tailHold = 0;
        if (!m_rescues.empty()) m_path.resize(m_rescues.front().clickTick + 1, 0);
        for (auto const& rescue : m_rescues) {
            auto previousSize = m_path.size();
            m_path.resize(rescue.endTick(), m_tailHold);
            // Rebuilding a later rescue must retain releases observed when
            // leaving Wave/Ship, rather than filling that earlier gap held.
            for (size_t tick = previousSize; tick < m_path.size() && tick < m_observedHoldModes.size(); ++tick)
                m_path[tick] &= m_observedHoldModes[tick];
            for (size_t tick = rescue.clickTick; tick < rescue.endTick(); ++tick) {
                auto holdState = m_continuousBacktracking || tick < rescue.deathTick ? rescue.heldState() : 0;
                auto robotState = tick - rescue.clickTick < rescue.robotDuration ? rescue.mask & rescue.robotMask : 0;
                m_path[tick] = holdState | robotState |
                    (tick == rescue.clickTick ? rescue.mask & ~(rescue.holdMask | rescue.robotMask) : 0);
            }
            m_tailHold = m_continuousBacktracking ? rescue.heldState() : 0;
        }
        m_cursor = 0;
    }
    bool moveClickEarlier() {
        while (!m_rescues.empty()) {
            auto& rescue = m_rescues.back();
            size_t firstAllowed = m_rescues.size() > 1
                ? (rescue.splitParent ? m_rescues[m_rescues.size() - 2].clickTick + 1
                                      : m_rescues[m_rescues.size() - 2].endTick()) : 0;
            firstAllowed = std::max(firstAllowed, rescue.firstTick);
            auto nextMask = choiceAfter(rescue.mask, rescue.clickTick);
            bool startsExhausted = rescue.clickTick <= firstAllowed && nextMask >= m_choices;
            if (rescue.opposite && (!rescue.oppositeTried ||
                    (startsExhausted && !rescue.endProbeTried))) {
                // Try one opposite-state probe before changing the earlier
                // transition. A failed probe returns to this parent.
                auto trial = *rescue.opposite;
                rescue.oppositeTried = true;
                if (startsExhausted) rescue.endProbeTried = true;
                uint8_t selected = rescue.mask & rescue.holdMask & trial.holdMask & playersAt(trial.deathTick - 1);
                if (selected) {
                    uint8_t firstChoice = 1;
                    while (!(selected & firstChoice)) firstChoice <<= 1;
                    m_rescues.push_back({trial.deathTick, trial.deathTick - 1, firstChoice,
                        trial.holdMask, trial.firstTick, trial.held, true});
                    m_rescues.back().probeOnly = true;
                    m_rescues.back().progressAtDeath = trial.progressAtDeath;
                    rebuildGuidedPath();
                    return true;
                }
            }
            if (nextMask < m_choices) {
                rescue.mask = nextMask;
                rescue.opposite.reset();
                rescue.oppositeTried = false;
                rescue.established = false;
                rescue.robotDuration = 1;
                rescue.robotGrowing = false;
                rebuildGuidedPath();
                return true;
            }
            if (rescue.clickTick > firstAllowed) {
                --rescue.clickTick;
                rescue.mask = 1;
                rescue.opposite.reset();
                // One failed opposite probe is enough for this collision.
                // Continue sweeping earlier starts without probing it again.
                rescue.established = false;
                rescue.robotDuration = 1;
                rescue.robotGrowing = false;
                rebuildGuidedPath();
                return true;
            }
            m_rescues.pop_back();
        }
        rebuildGuidedPath();
        return false;
    }
    bool advanceGuided(size_t deathTick) {
        // Change the state immediately BEFORE the collision, rather than the
        // input on the fatal tick (which may already be a cleanup release).
        uint8_t stateBeforeDeath = deathTick != 0 && deathTick - 1 < m_path.size()
            ? m_path[deathTick - 1] : m_previousInput;
        if (!m_rescues.empty() && m_rescues.back().probeOnly) {
            if (!madeProgress(m_rescues.back(), deathTick)) {
                auto observedDeath = m_rescues.back().deathTick;
                auto observedProgress = m_rescues.back().progressAtDeath;
                m_rescues.pop_back();
                if (!m_rescues.empty()) {
                    m_rescues.back().deathTick = std::max(m_rescues.back().deathTick, observedDeath);
                    if (observedProgress)
                        m_rescues.back().progressAtDeath = m_rescues.back().progressAtDeath
                            ? std::max(*m_rescues.back().progressAtDeath, *observedProgress) : *observedProgress;
                }
                return moveClickEarlier();
            }
            // A probe that survives farther becomes part of the retained prefix.
            m_rescues.back().probeOnly = false;
            m_rescues.back().established = true;
        }
        if (!m_rescues.empty()) {
            auto& previous = m_rescues.back();
            uint8_t robots = previous.mask & previous.robotMask & m_robotPlayers;
            bool jumpFinished = robots && (previous.landed & robots) == robots;
            bool jumpAccepted = robots && (previous.groundedAtStart & previous.airborneSeen & robots) == robots;
            if (robots && !jumpFinished && (previous.robotGrowing || jumpAccepted || madeProgress(previous, deathTick)) &&
                    previous.clickTick + previous.robotDuration < deathTick) {
                // Robot: first find a useful one-tick jump, then increase its
                // duration one tick at a time until the jump is completed.
                ++previous.robotDuration;
                previous.robotGrowing = true;
                previous.deathTick = deathTick;
                previous.progressAtDeath = m_deathProgress;
                rebuildGuidedPath();
                return true;
            }
        }
        size_t currentModeStart = 0;
        for (unsigned p = 0; p < 2; ++p)
            if (m_holdPlayers & (1u << p)) currentModeStart = std::max(currentModeStart, m_holdStarts[p]);
        if (m_continuousBacktracking && !m_rescues.empty()) {
            auto& previous = m_rescues.back();
            auto continuous = previous.mask & previous.holdMask & m_holdPlayers;
            if (continuous && ((m_previousInput ^ previous.heldState()) & continuous) == 0) {
                if (deathTick > previous.clickTick + 1 && deathTick - 1 >= currentModeStart)
                    previous.opposite = OppositeTrial{deathTick, currentModeStart, m_holdPlayers,
                        uint8_t(stateBeforeDeath & m_holdPlayers), m_deathProgress};
            }
        }
        if (m_rescues.empty() || madeProgress(m_rescues.back(), deathTick)) {
            bool splitParent = m_continuousBacktracking && !m_rescues.empty() && m_rescues.back().holdMask != 0;
            size_t firstAllowed = m_rescues.empty() ? 0 :
                (splitParent ? m_rescues.back().clickTick + 1 : m_rescues.back().endTick());
            size_t firstHoldTick = 0;
            for (unsigned p = 0; p < 2; ++p)
                if (m_holdPlayers & (1u << p)) firstHoldTick = std::max(firstHoldTick, m_holdStarts[p]);
            for (unsigned p = 0; p < 2; ++p)
                if (m_robotPlayers & (1u << p)) firstHoldTick = std::max(firstHoldTick, m_robotStarts[p]);
            firstAllowed = std::max(firstAllowed, firstHoldTick);
            if (deathTick != 0 && deathTick - 1 >= firstAllowed) {
                // Never try a rescue on the fatal tick itself. Keep earlier
                // successful clicks and start one tick before the new death.
                bool continuousChild = splitParent && m_holdPlayers != 0;
                bool probe = continuousChild && !m_rescues.back().established;
                if (continuousChild) {
                    m_rescues.back().oppositeTried = true;
                    m_rescues.back().endProbeTried = true;
                }
                m_rescues.push_back({deathTick, deathTick - 1, 1, m_holdPlayers, firstHoldTick,
                    uint8_t(m_continuousBacktracking ? stateBeforeDeath & m_holdPlayers : 0), splitParent});
                m_rescues.back().probeOnly = probe;
                m_rescues.back().robotMask = m_robotPlayers;
                m_rescues.back().progressAtDeath = m_deathProgress;
                rebuildGuidedPath();
                return true;
            }
        }
        return moveClickEarlier();
    }
public:
    Search(size_t ticks, bool twoPlayers, bool deathBacktracking = false, bool continuousBacktracking = false,
           bool randomInputs = false, uint64_t randomSeed = 0)
      : m_limit(ticks), m_choices(twoPlayers ? 4 : 2), m_deathBacktracking(!randomInputs && deathBacktracking),
        m_continuousBacktracking(!randomInputs && deathBacktracking && continuousBacktracking),
        m_randomInputs(randomInputs), m_random(randomSeed), m_inputChoice(0, m_choices - 1) {}
    void observeProgress(double position) {
        if (std::isfinite(position)) m_deathProgress = position;
        else m_deathProgress.reset();
    }
    bool randomInputs() const { return m_randomInputs; }
    bool deathBacktracking() const { return m_deathBacktracking; }
    bool continuousBacktracking() const { return m_continuousBacktracking; }
    bool automaticEnd() const { return m_limit == 0; }
    bool atLimit() const { return !automaticEnd() && m_cursor >= m_limit; }
    size_t tick() const { return m_cursor; }
    auto const& path() const { return m_path; }
    uint8_t next(uint8_t holdPlayers = 0, uint8_t modeChanges = 0,
                 uint8_t robotPlayers = 0, uint8_t groundedPlayers = 0, uint8_t availablePlayers = 3) {
        if (atLimit()) throw std::out_of_range("search horizon");
        m_availablePlayers = (availablePlayers | 1) & (m_choices - 1);
        auto controlled = m_deathBacktracking ? m_availablePlayers : 0;
        holdPlayers &= controlled;
        robotPlayers &= controlled;
        if (m_cursor == 0) {
            m_holdPlayers = 0;
            m_robotPlayers = 0;
            m_observedHoldModes.clear();
            m_observedPlayers.clear();
            for (auto& rescue : m_rescues) {
                rescue.groundedAtStart = 0;
                rescue.airborneSeen = 0;
                rescue.landed = 0;
            }
        }
        m_observedHoldModes.push_back(holdPlayers);
        m_observedPlayers.push_back(m_availablePlayers);
        for (unsigned p = 0; p < 2; ++p)
            if ((holdPlayers & (1u << p)) && (!(m_holdPlayers & (1u << p)) || (modeChanges & (1u << p)))) m_holdStarts[p] = m_cursor;
        m_holdPlayers = holdPlayers;
        for (unsigned p = 0; p < 2; ++p)
            if ((robotPlayers & (1u << p)) && (!(m_robotPlayers & (1u << p)) || (modeChanges & (1u << p))))
                m_robotStarts[p] = m_cursor;
        m_robotPlayers = robotPlayers;
        if (robotPlayers) for (auto& rescue : m_rescues) {
            if (m_cursor < rescue.clickTick) continue;
            auto robots = rescue.mask & rescue.robotMask & robotPlayers;
            if (m_cursor == rescue.clickTick) {
                rescue.groundedAtStart |= robots & groundedPlayers;
                continue;
            }
            rescue.airborneSeen |= robots & ~groundedPlayers;
            rescue.landed |= rescue.airborneSeen & groundedPlayers;
        }
        if (m_cursor == m_path.size()) {
            m_tailHold &= holdPlayers;
            m_path.push_back(m_randomInputs ? uint8_t(m_inputChoice(m_random)) : m_tailHold);
        }
        m_path[m_cursor] &= m_availablePlayers;
        m_previousInput = m_path[m_cursor++];
        return m_previousInput;
    }
    bool advance() {
        if (m_randomInputs) return nextRandomAttempt();
        if (m_deathBacktracking)
            return m_cursor == 0 ? moveClickEarlier() : advanceGuided(m_cursor - 1);
        return advance(m_cursor);
    }
    bool advanceAtLimit() {
        if (m_randomInputs) return nextRandomAttempt();
        // The limit blocks the next tick: the last recorded tick is still a
        // usable rescue position, unlike an actually fatal recorded tick.
        return m_deathBacktracking ? advanceGuided(m_cursor) : advance(m_cursor);
    }
    bool advance(size_t terminalTicks) {
        // Verification replays rewind the cursor, so their original terminal
        // prefix length can be supplied explicitly when continuing the search.
        if (terminalTicks > m_path.size()) throw std::out_of_range("terminal prefix");
        if (m_randomInputs) return nextRandomAttempt();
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
            m_tailHold = 0;
            m_cursor = 0;
            if (!incrementAvailablePattern()) return false;
            m_guidedBase = m_path;
            return true;
        }
        m_path.resize(terminalTicks);
        m_cursor = 0;
        while (!m_path.empty()) {
            auto choice = choiceAfter(m_path.back(), m_path.size() - 1);
            if (choice < m_choices) { m_path.back() = choice; return true; }
            m_path.pop_back();
        }
        return false;
    }
    void replay() { m_cursor = 0; m_deathProgress.reset(); }
};
}
