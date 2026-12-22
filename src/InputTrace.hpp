#pragma once
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <string_view>
#include <vector>
#include <utility>

namespace gdbot {
struct InputEvent {
    uint64_t tick;
    uint8_t player;
    bool pressed;
    auto operator<=>(InputEvent const&) const = default;
};
using InputTrace = std::vector<InputEvent>;

inline InputTrace inputTrace(std::span<uint8_t const> inputs) {
    InputTrace trace;
    uint8_t previous = 0;
    for (size_t tick = 0; tick < inputs.size(); ++tick) {
        for (unsigned player = 0; player < 2; ++player) {
            auto bit = 1u << player;
            if ((previous & bit) != (inputs[tick] & bit))
                trace.push_back({tick, uint8_t(player + 1), (inputs[tick] & bit) != 0});
        }
        previous = inputs[tick];
    }
    // Idle tail ticks and the exporter's final cleanup release don't identify
    // a new gameplay input. Exact events, rather than hashes, define equality.
    return trace;
}

class UniqueInputs {
    std::set<InputTrace> m_seen;
    std::optional<InputTrace> m_previous;
public:
    bool contains(InputTrace const& trace) const { return m_seen.contains(trace); }
    std::optional<InputTrace> const& previous() const { return m_previous; }
    void remember(InputTrace trace) {
        if (m_seen.insert(trace).second) m_previous = std::move(trace);
    }
};

inline void describeEvent(std::ostream& out, InputTrace const& trace, size_t index) {
    if (index >= trace.size()) { out << "no input"; return; }
    auto const& event = trace[index];
    out << "tick " << event.tick << ", P" << unsigned(event.player)
        << (event.pressed ? ", press" : ", release");
}

inline void describeDifference(std::ostream& out, std::string_view filename,
    InputTrace const& current, std::string_view previousFilename,
    std::optional<InputTrace> const& previous) {
    out << filename << "\nInput events: " << current.size() << '\n';
    if (!previous) {
        out << "First unique solution in this search (baseline).\n\n";
        return;
    }
    size_t index = 0;
    while (index < current.size() && index < previous->size() && current[index] == (*previous)[index]) ++index;
    if (index == current.size() && index == previous->size()) {
        out << "No different input events (duplicate).\n\n";
        return;
    }
    out << "Compared with: " << previousFilename << "\nFirst different event: " << index + 1 << "\nPrevious: ";
    describeEvent(out, *previous, index);
    out << "\nCurrent: ";
    describeEvent(out, current, index);
    out << "\n\n";
}
}
