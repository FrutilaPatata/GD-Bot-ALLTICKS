#include "Search.hpp"
#include "Replay.hpp"
#include "InputTrace.hpp"
#include "AudioSpeed.hpp"
#include "Verification.hpp"
#include <iostream>
#include <functional>
#include <set>
#include <sstream>
#include <chrono>

void check(bool condition, char const* message) {
    if (!condition) throw std::runtime_error(message);
}

void checkVerificationFinish() {
    gdbot::Verification verification;
    std::vector<uint8_t> candidate{0, 1, 0, 0};
    check(verification.finish(candidate) == gdbot::FinishResult::NeedsReplay,
        "first finish must request verification, not export");
    check(!verification.replaying(), "verification started before resetting the level");
    check(verification.finish(candidate) == gdbot::FinishResult::Ignored,
        "repeated finish callback before reset was accepted");
    verification.onReset();
    check(verification.replaying(), "reset did not start the verification phase");
    std::vector<uint8_t> replayed;
    for (auto mask : verification.solution()) replayed.push_back(mask);
    // The finish signal occurs on the last input tick, before any completion
    // animation or next processCommands call. No extra input is required.
    check(verification.finish(replayed) == gdbot::FinishResult::Matched,
        "finish on final input tick did not verify");
    check(verification.finish(replayed) == gdbot::FinishResult::Ignored,
        "a second callback exported the verified candidate twice");

    verification.clear();
    check(verification.finish(candidate) == gdbot::FinishResult::NeedsReplay,
        "new candidate did not start a new verification");
    verification.onReset();
    auto changed = candidate;
    changed[1] = 0;
    check(verification.finish(changed) == gdbot::FinishResult::Mismatch,
        "different verification inputs were accepted");

    verification.clear();
    verification.finish(candidate);
    verification.onReset();
    std::vector<uint8_t> early{0, 1};
    check(verification.finish(early) == gdbot::FinishResult::Mismatch,
        "early finish was accepted as full verification");

    verification.clear();
    verification.finish(candidate);
    verification.onReset();
    auto finishingFrame = candidate;
    finishingFrame.insert(finishingFrame.end(), {0, 0, 0});
    check(verification.finish(finishingFrame) == gdbot::FinishResult::Matched,
        "unchanged ticks in the finishing frame incorrectly failed verification");
    verification.clear();
    std::vector<uint8_t> heldCandidate{0, 1, 1};
    verification.finish(heldCandidate);
    verification.onReset();
    std::vector<uint8_t> heldFinishingFrame{0, 1, 1, 1, 1};
    check(verification.finish(heldFinishingFrame) == gdbot::FinishResult::Matched,
        "held tail in finishing frame incorrectly failed verification");
    verification.clear();
    verification.finish(candidate);
    verification.onReset();
    auto extraInput = candidate;
    extraInput.push_back(1);
    check(verification.finish(extraInput) == gdbot::FinishResult::Mismatch,
        "an actual extra input event was accepted");
    verification.clear();
    verification.skipCandidate(candidate);
    check(verification.solution() == candidate, "duplicate skip lost its terminal prefix");
    check(verification.finish(candidate) == gdbot::FinishResult::Ignored,
        "duplicate candidate was verified twice");
}

void checkAudioSpeed() {
    struct Group {
        float pitch = 1.f;
        bool rejectRead = false;
        bool rejectWrite = false;
        int getPitch(float* value) { if (rejectRead) return 1; *value = pitch; return 0; }
        int setPitch(float value) { if (rejectWrite) return 1; pitch = value; return 0; }
    } first{1.25f}, second{0.5f};
    gdbot::AudioSpeed<Group> speed;
    check(speed.apply(&first, 10.f) && first.pitch == 12.5f, "audio rate did not scale");
    check(speed.apply(&first, 10.f) && first.pitch == 12.5f, "audio multiplier compounded");
    check(speed.restore() && first.pitch == 1.25f, "pause/stop did not restore original pitch");
    check(speed.restore() && first.pitch == 1.25f, "repeated Stop changed audio");
    check(speed.apply(&first, 10.f) && first.pitch == 12.5f, "resume did not accelerate audio");
    check(speed.apply(&second, 10.f) && first.pitch == 1.25f && second.pitch == 5.f,
        "changing audio group left original group accelerated");
    check(speed.restore() && second.pitch == 0.5f, "non-default pitch was not restored");
    second.rejectRead = true;
    check(!speed.apply(&second, 10.f) && second.pitch == 0.5f, "failed read changed audio pitch");
    second.rejectRead = false;
    second.rejectWrite = true;
    check(!speed.apply(&second, 10.f) && second.pitch == 0.5f, "failed override changed baseline");
    check(!speed.apply(nullptr, 10.f), "missing audio device was accepted");
}

void checkUniqueInputs() {
    auto trace = [](std::initializer_list<uint8_t> masks) {
        return gdbot::inputTrace(std::span<uint8_t const>(masks.begin(), masks.size()));
    };
    auto first = trace({0, 1, 1, 0});
    check(first == gdbot::InputTrace{{1, 1, true}, {3, 1, false}}, "incorrect gameplay events");
    gdbot::UniqueInputs unique;
    unique.remember(first);
    check(unique.contains(trace({0, 1, 1, 0, 0, 0})), "idle tail counted as a different input");
    check(!unique.contains(trace({0, 0, 1, 0})), "shifted click was discarded");
    check(!unique.contains(trace({0, 2, 2, 0})), "different player was discarded");
    check(!unique.contains(trace({0, 1, 1})), "missing release was discarded");
    auto held = trace({0, 1, 1});
    unique.remember(held);
    check(unique.contains(first), "only compared with previous export");
    check(unique.contains(trace({0, 1, 1, 1, 1})), "held tail counted as a new input");
    check(trace({}) == trace({0, 0, 0}), "empty input streams should match");
    check(trace({3, 0}) == gdbot::InputTrace{{0, 1, true}, {0, 2, true}, {1, 1, false}, {1, 2, false}},
        "simultaneous events lost their players or order");

    std::ostringstream report;
    gdbot::describeDifference(report, "Level #2.slc", trace({0, 0, 1, 0}), "Level #1.slc", first);
    check(report.str().find("First different event: 1\nPrevious: tick 1, P1, press\nCurrent: tick 2, P1, press") != std::string::npos,
        "report did not identify shifted input");
    std::ostringstream removed;
    gdbot::describeDifference(removed, "Level #3.slc", held, "Level #1.slc", first);
    check(removed.str().find("First different event: 2\nPrevious: tick 3, P1, release\nCurrent: no input") != std::string::npos,
        "report did not identify missing input");
}

// A small deterministic game with deaths, early completions and horizon exits.
// Compare every collected solution with an independent full-tree traversal.
void checkAllSolutions(bool twoPlayers, bool automaticEnd = false) {
    auto outcome = [](std::vector<uint8_t> const& path) {
        if (path.size() == 2 && path[0] == 0 && path[1] == 0) return -1;
        if (path.size() == 2 && path[0] == 1 && path[1] == 0) return 1;
        if (path.size() == 4) return ((path[2] ^ path[3]) & 1) ? 1 : -1;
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

    gdbot::Search search(automaticEnd ? 0 : 4, twoPlayers);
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
    checkVerificationFinish();
    checkAudioSpeed();
    checkUniqueInputs();
    checkAllSolutions(false);
    checkAllSolutions(true);
    checkAllSolutions(false, true);
    checkAllSolutions(true, true);
    gdbot::Search automatic(0, false);
    check(automatic.automaticEnd() && !automatic.atLimit(), "zero ticks did not enable automatic end mode");
    for (size_t i = 0; i < 3000; ++i) automatic.next();
    check(automatic.tick() == 3000 && !automatic.atLimit(), "automatic mode stopped at an old/default tick limit");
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

    // A shared Silicate library can contain replays from previous searches.
    // Skip occupied numbers, including gaps, without replacing existing files.
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    auto library = std::filesystem::temp_directory_path() / ("gdbot-library-" + std::to_string(stamp));
    std::filesystem::create_directories(library);
    auto existing1 = library / "Test Level #1.slc";
    auto existing3 = library / "Test Level #3.slc";
    { std::ofstream out(existing1); out << "existing replay"; }
    { std::ofstream out(existing3); out << "another replay"; }
    uint64_t nextNumber = 1;
    auto second = gdbot::saveNextReplay(library, "Test Level", nextNumber, inputs);
    auto fourth = gdbot::saveNextReplay(library, "Test Level", nextNumber, inputs);
    check(second.filename() == "Test Level #2.slc", "did not skip first replay");
    check(fourth.filename() == "Test Level #4.slc", "did not skip occupied gap");
    nextNumber = 1; // A new search session must also preserve the library.
    auto fifth = gdbot::saveNextReplay(library, "Test Level", nextNumber, inputs);
    check(fifth.filename() == "Test Level #5.slc", "new session replaced a replay");
    bool overwriteRejected = false;
    try { gdbot::saveReplay(existing1, inputs); }
    catch (std::runtime_error const&) { overwriteRejected = true; }
    check(overwriteRejected, "direct export replaced an existing replay");
    { std::ifstream in(existing1); std::string text; std::getline(in, text);
      check(text == "existing replay", "existing replay was modified"); }
    { std::ifstream in(second, std::ios::binary);
      check(slc3::Replay<>::read(in).has_value(), "numbered replay rejected by SLC reader"); }
    for (auto const& path : {existing1, existing3, second, fourth, fifth})
        std::filesystem::remove(path);
    std::filesystem::remove(library);
    std::cout << "Search enumeration, pruning and official SLC round trips passed\n";
}
