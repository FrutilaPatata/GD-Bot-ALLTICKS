#include "Search.hpp"
#include "Replay.hpp"
#include <iostream>
#include <functional>
#include <set>
#include <sstream>

void check(bool condition, char const* message) {
    if (!condition) throw std::runtime_error(message);
}

// A small deterministic game with deaths, early completions and horizon exits.
// Compare every collected solution with an independent full-tree traversal.
void checkAllSolutions(bool twoPlayers) {
    auto outcome = [](std::vector<uint8_t> const& path) {
        if (path.size() == 2 && path[0] == 0 && path[1] == 0) return -1;
        if (path.size() == 2 && path[0] == 1 && path[1] == 0) return 1;
        if (path.size() == 4 && ((path[2] ^ path[3]) & 1)) return 1;
        return 0;
    };
    std::set<std::vector<uint8_t>> expected;
    std::function<void(std::vector<uint8_t>)> visit = [&](auto path) {
        int result = outcome(path);
        if (result == 1) expected.insert(path);
        if (result != 0 || path.size() == 4) return;
        for (uint8_t choice = 0; choice < (twoPlayers ? 4 : 2); ++choice) {
            auto child = path;
            child.push_back(choice);
            visit(std::move(child));
        }
    };
    visit({});

    gdbot::Search search(4, twoPlayers);
    std::set<std::vector<uint8_t>> exported;
    bool more = true;
    size_t attempts = 0;
    while (more) {
        check(++attempts <= 256, "collection failed to terminate");
        std::vector<uint8_t> inputs;
        int result = 0;
        while (!search.atLimit()) {
            inputs.push_back(search.next());
            result = outcome(inputs);
            if (result != 0) break;
        }
        if (result == 1) {
            // The game hook replays saved inputs separately during verification;
            // it rewinds the search cursor but doesn't consume it again.
            search.replay();
            check(exported.insert(inputs).second, "duplicate winning replay");
            more = search.advance(inputs.size());
        } else {
            more = search.advance();
        }
    }
    check(exported.size() > 1, "stopped after first winning replay");
    check(exported == expected, "collection missed or invented a winning path");
}

int main() {
    checkAllSolutions(false);
    checkAllSolutions(true);
    for (bool twoPlayers : {false, true}) {
        gdbot::Search search(4, twoPlayers);
        std::set<std::vector<uint8_t>> paths;
        do {
            while (!search.atLimit()) search.next();
            check(paths.insert(search.path()).second, "duplicate sequence");
        } while (search.advance());
        check(paths.size() == (twoPlayers ? 256 : 16), "not exhaustive");
    }
    // Deterministic toy game: only 0,1,0,1 survives, prune at first mismatch.
    gdbot::Search search(4, false);
    std::vector<uint8_t> target{0, 1, 0, 1};
    bool found = false;
    do {
        size_t tick = 0;
        while (!search.atLimit()) {
            if (search.next() != target[tick++]) break;
        }
        if (search.path() == target && search.atLimit()) { found = true; break; }
    } while (search.advance());
    check(found, "failed prefix pruning lost solution");

    std::vector<uint8_t> inputs{1, 1, 3, 2, 0, 3};
    auto original = gdbot::makeReplay(inputs);
    std::stringstream bytes(std::ios::in | std::ios::out | std::ios::binary);
    check(original.write(bytes).has_value(), "write failed");
    bytes.seekg(0);
    auto decoded = slc3::Replay<>::read(bytes);
    check(decoded.has_value(), "official SLC reader rejected replay");
    check(decoded->m_meta.m_tps == 240.0, "wrong TPS");
    auto const& actions = std::get<slc3::ActionAtom>(decoded->m_atoms.m_atoms.at(0)).m_actions;
    std::vector<uint8_t> reconstructed(inputs.size() + 1);
    uint8_t mask = 0;
    size_t actionIndex = 0;
    for (size_t frame = 0; frame < reconstructed.size(); ++frame) {
        while (actionIndex < actions.size() && actions[actionIndex].m_frame == frame) {
            auto const& action = actions[actionIndex++];
            auto bit = uint8_t(1u << unsigned(action.m_player2));
            if (action.m_holding) mask |= bit; else mask &= ~bit;
        }
        reconstructed[frame] = mask;
    }
    check(actionIndex == actions.size(), "unexpected action frames");
    check(reconstructed.back() == 0, "buttons not released at end");
    reconstructed.pop_back();
    check(reconstructed == inputs, "round trip changed frame/player/holding");

    auto empty = gdbot::makeReplay({});
    std::stringstream emptyBytes(std::ios::in | std::ios::out | std::ios::binary);
    check(empty.write(emptyBytes).has_value(), "empty write failed");
    emptyBytes.seekg(0);
    check(slc3::Replay<>::read(emptyBytes).has_value(), "empty replay rejected");

    auto destination = std::filesystem::temp_directory_path() / "gdbot-test-export" / "test.slc";
    std::error_code ignored;
    std::filesystem::remove(destination, ignored);
    gdbot::saveReplay(destination, inputs);
    std::ifstream file(destination, std::ios::binary);
    check(slc3::Replay<>::read(file).has_value(), "exported file rejected");
    file.close();
    std::filesystem::remove(destination);
    std::cout << "Search enumeration, pruning and official SLC round trips passed\n";
}
