#include "DeferredGate.hpp"
#include "CircleLifecycle.hpp"
#include "NativeRetry.hpp"
#include "Search.hpp"
#include "Replay.hpp"
#include "InputTrace.hpp"
#include "AudioSpeed.hpp"
#include "Verification.hpp"
#include "SearchPacing.hpp"
#include "InputHistory.hpp"
#include "SpeedControl.hpp"
#include "NativeSpeed.hpp"
#include <iostream>
#include <functional>
#include <set>
#include <sstream>
#include <chrono>

void check(bool condition, char const* message) {
    if (!condition) throw std::runtime_error(message);
}

void checkNativeSpeedsAndProgress() {
    for (auto const& item : std::vector<std::pair<double, std::string>>{
            {0.7, "0.5x"}, {0.9, "1x"}, {1.1, "2x"}, {1.3, "3x"}, {1.6, "4x"}})
        check(gdbot::nativeSpeedName(item.first) == item.second, "native speed portal label incorrect");
    check(gdbot::nativeSpeedName(double(1.1f)) == "2x", "float speed precision lost the X2 label");
    check(gdbot::nativeSpeedName(2.0) == "custom(2)", "native X2 was confused with a literal multiplier");
    check(gdbot::nativeSpeedName(std::numeric_limits<double>::quiet_NaN()) == "-" &&
        gdbot::nativeSpeedName(0) == "-", "inactive native speed should be unknown");
    gdbot::InputHistory history;
    history.record(1, false, 0, 1, gdbot::InputMode::Wave, gdbot::InputMode::Ship, 0.9, 1.3);
    history.record(1, false, 1, 0, gdbot::InputMode::Wave, gdbot::InputMode::Ship, 1.1, 1.3);
    check(history.rows().size() == 1 && history.describe(1, true).find("P1/Wave@2x:10 P2/Ship@3x:00") != std::string::npos,
        "input diagnostics lost current native speed or changed tick history");

    auto run = [](gdbot::Search& search, size_t count) {
        search.replay();
        std::vector<uint8_t> input;
        for (size_t i = 0; i < count; ++i) input.push_back(search.next());
        return input;
    };
    gdbot::Search guided(0, false, true);
    run(guided, 20); guided.observeProgress(100);
    check(guided.advance(), "spatial backtracking did not create its first trial");
    for (size_t click = 18; click > 10; --click) {
        auto input = run(guided, 20);
        check(input[click] == 1, "spatial backtracking moved the wrong initial click");
        guided.observeProgress(100);
        check(guided.advance(), "equal position failed to move a click earlier");
    }
    auto faster = run(guided, 18);
    check(faster[10] == 1, "faster section lost the useful prefix");
    guided.observeProgress(120); // Farther in space despite fewer elapsed ticks.
    check(guided.advance(), "faster section failed to advance spatially");
    auto next = run(guided, 24);
    check(next[10] == 1 && next[16] == 1 && std::count(next.begin(), next.end(), 1) == 2,
        "fewer ticks at a farther position discarded the successful prefix");
    guided.observeProgress(120); // More ticks at the same obstacle is not progress.
    check(guided.advance(), "same-position retry failed");
    next = run(guided, 24);
    check(next[10] == 1 && next[15] == 1 && std::count(next.begin(), next.end(), 1) == 2,
        "extra elapsed ticks at the same position created a false new rescue");

    gdbot::Search fallback(0, false, true);
    run(fallback, 6); fallback.observeProgress(10); fallback.advance();
    run(fallback, 10); fallback.observeProgress(std::numeric_limits<double>::quiet_NaN());
    check(fallback.advance(), "unavailable spatial progress did not fall back to ticks");
    next = run(fallback, 10);
    check(next[4] == 1 && next[8] == 1, "tick fallback lost the original traversal");
}

void checkSpeedControl() {
    gdbot::SpeedControl speed;
    gdbot::SearchPacing pacing;
    speed.configure(10, true, false);
    pacing.setSpeed(speed.effectiveSpeed());
    check(pacing.beginFrame(1) && pacing.takeUpdate(0.01), "speedhack credit was not accumulated");
    check(speed.toggle() && !speed.enabled() && speed.effectiveSpeed() == 1,
        "visible speedhack did not switch off to 1x");
    pacing.setSpeed(speed.effectiveSpeed());
    check(!pacing.takeUpdate(0.01), "speedhack off retained accelerated catch-up credit");
    check(pacing.beginFrame(1.0 / 60), "1x speedhack-off frame rejected");
    size_t count = 0;
    while (pacing.takeUpdate(1.0 / 60)) ++count;
    check(count == 1, "disabled speedhack did not run at normal speed");
    check(speed.toggle() && speed.enabled(), "speedhack did not turn back on");
    pacing.setSpeed(speed.effectiveSpeed());
    pacing.beginFrame(1.0 / 60);
    count = 0; while (pacing.takeUpdate(1.0 / 60)) ++count;
    check(count == 10, "re-enabled speedhack lost its configured multiplier");

    pacing.pause();
    check(speed.setEnabled(false), "paused visible speedhack could not be toggled");
    pacing.setSpeed(speed.effectiveSpeed());
    check(pacing.paused() && !pacing.beginFrame(30), "speedhack toggle resumed paused gameplay");
    pacing.resume();
    check(!pacing.beginFrame(30), "speedhack toggle included paused wall time");
    check(pacing.beginFrame(1.0 / 60) && pacing.takeUpdate(1.0 / 60) && !pacing.takeUpdate(1.0 / 60),
        "resumed speedhack-off search did not remain at 1x");

    for (double target : {0.0, 0.5, 10.0, 100.0}) {
        speed.configure(target, false, true);
        check(speed.locked() && speed.enabled() && speed.effectiveSpeed() == target,
            "hidden search did not force speedhack on");
        check(!speed.toggle() && !speed.setEnabled(false) && speed.enabled() && speed.effectiveSpeed() == target,
            "hidden speedhack could be disabled");
    }
    speed.configure(0, false, false);
    check(!speed.locked() && speed.effectiveSpeed() == 1 && speed.toggle() && speed.effectiveSpeed() == 0,
        "maximum speed could not be toggled between normal and unlimited");
    speed.configure(0.5, true, false);
    check(speed.effectiveSpeed() == 0.5 && speed.toggle() && speed.effectiveSpeed() == 1,
        "fractional speed target did not restore normal speed when disabled");
    for (double invalid : {-1.0, std::numeric_limits<double>::infinity()}) {
        bool rejected = false;
        try { speed.configure(invalid, true, true); } catch (std::invalid_argument const&) { rejected = true; }
        check(rejected && !speed.locked() && speed.targetSpeed() == 0.5,
            "invalid speedhack configuration changed the existing state");
    }
}

void checkPlayerAvailability() {
    for (bool advanced : {false, true}) {
        gdbot::Search singleSection(0, true, true, advanced);
        size_t attempts = 0;
        do {
            check(++attempts <= 6, "guided search sampled dormant P2 branches");
            for (size_t tick = 0; tick < 6; ++tick)
                check(singleSection.next(2, 0, 2, 0, 1) < 2, "inactive P2 generated an input or mode heuristic");
        } while (singleSection.advance());
        check(attempts == 6, "P1-only guided branches were skipped");
    }
    std::set<std::vector<uint8_t>> expected;
    for (uint8_t a = 0; a < 2; ++a) for (uint8_t b = 0; b < 2; ++b)
        for (uint8_t c = 0; c < 4; ++c) for (uint8_t d = 0; d < 4; ++d)
            expected.insert({a, b, c, d});
    for (bool completions : {false, true}) {
        gdbot::Search search(4, true, completions);
        std::set<std::vector<uint8_t>> seen;
        do {
            std::vector<uint8_t> inputs;
            for (size_t tick = 0; tick < 4; ++tick)
                inputs.push_back(search.next(0, 0, 0, 0, tick < 2 ? 1 : 3));
            check(seen.insert(inputs).second, "late-dual traversal repeated a dormant-P2 pattern");
            check(seen.size() <= 64, "late-dual traversal failed to terminate");
            if (completions) search.replay();
            if (!(completions ? search.advance(4) : search.advance())) break;
        } while (true);
        check(seen == expected, "late-dual traversal missed valid states or added inactive P2 states");
    }
    gdbot::Search guided(0, true, true);
    auto run = [&] {
        std::string safe;
        for (size_t tick = 0; tick < 6; ++tick) {
            auto mask = guided.next(0, 0, 0, 0, tick < 3 ? 1 : 3);
            if (tick < 5) safe += char('0' + mask);
        }
        return safe;
    };
    check(run() == "00000", "late-dual guided baseline changed");
    for (auto trial : {"00001", "00002", "00003", "00010", "00020", "00030", "00100", "01000", "10000"})
        check(guided.advance() && run() == trial, "guided click crossed dual entry with invalid P2 states");
    check(!guided.advance(), "late-dual guided search repeated exhausted positions");

    gdbot::Search random(0, true, true, true, true, 123);
    std::vector<uint8_t> recorded;
    std::set<uint8_t> dualStates;
    for (size_t tick = 0; tick < 1536; ++tick) {
        bool dual = tick >= 512 && tick < 1024;
        auto mask = random.next(0, 0, 0, 0, dual ? 3 : 1);
        check(dual || mask < 2, "random mode pressed P2 outside an active dual section");
        if (dual) dualStates.insert(mask);
        recorded.push_back(mask);
    }
    check(dualStates.size() == 4, "random dual section did not sample both players");
    random.replay();
    for (size_t tick = 0; tick < recorded.size(); ++tick)
        check(random.next(0, 0, 0, 0, tick >= 512 && tick < 1024 ? 3 : 1) == recorded[tick],
            "replay changed inputs across dual activation or exit");
}

void checkRandomInputs() {
    for (bool dual : {false, true}) {
        gdbot::Search search(128, dual, true, true, true, 1234567);
        gdbot::Search control(128, dual, true, true, true, 1234567);
        check(search.randomInputs() && !search.deathBacktracking() && !search.continuousBacktracking(),
            "random inputs did not override ordered and guided traversal");
        std::vector<uint8_t> candidate;
        std::set<uint8_t> choices;
        while (!search.atLimit()) {
            // Random mode ignores Wave/Ship/Robot heuristics.
            auto mask = search.next(3, 3, 3, 3);
            check(mask < (dual ? 4 : 2), "random input mask exceeds supported players");
            candidate.push_back(mask);
            choices.insert(mask);
            check(mask == control.next(), "fixed controller seed did not reproduce its input stream");
        }
        check(choices.size() == (dual ? 4 : 2), "random stream omitted input states");
        bool blocked = false;
        try { search.next(); } catch (std::out_of_range const&) { blocked = true; }
        check(blocked, "random mode bypassed the configured tick limit");
        gdbot::Verification verification;
        check(verification.finish(candidate) == gdbot::FinishResult::NeedsReplay, "random completion was not verified");
        search.replay(); verification.onReset();
        std::vector<uint8_t> replayed;
        for (size_t tick = 0; tick < candidate.size(); ++tick) replayed.push_back(search.next());
        check(replayed == candidate && verification.finish(replayed) == gdbot::FinishResult::Matched,
            "random verification generated a different sequence");
        check(search.advance(candidate.size()) && search.tick() == 0 && search.path().empty(),
            "random completion did not start a fresh candidate");
        check(control.advanceAtLimit(), "random horizon incorrectly reported exhaustion");
        std::vector<uint8_t> nextCandidate;
        while (!search.atLimit()) {
            auto mask = search.next();
            check(mask == control.next(), "verification consumed random input draws");
            nextCandidate.push_back(mask);
        }
        check(nextCandidate != candidate, "new random trial reused the entire long candidate");
        auto incremented = candidate;
        gdbot::incrementPattern(incremented, dual ? 4 : 2);
        check(nextCandidate != incremented, "random trial used the numeric successor");
        check(search.advance() && search.path().empty(), "random death did not discard the failed candidate");
    }
    gdbot::Search oneTick(1, false, false, false, true, 91);
    std::set<uint8_t> sampled;
    for (unsigned attempt = 0; attempt < 64; ++attempt) {
        sampled.insert(oneTick.next());
        check(oneTick.advance(1), "random sampling exhausted a one-bit search or stopped on all-ones");
    }
    check(sampled.size() == 2, "single-tick random trials did not sample both states");
    gdbot::Search automatic(0, false, false, false, true, 73);
    gdbot::Search otherSeed(0, false, false, false, true, 74);
    bool differed = false;
    for (unsigned tick = 0; tick < 4096; ++tick) differed |= automatic.next() != otherSeed.next();
    check(!automatic.atLimit() && automatic.tick() == 4096 && differed,
        "unlimited random search imposed a horizon or ignored its seed");
}

void checkInputHistory() {
    using Mode = gdbot::InputMode;
    gdbot::InputHistory history;
    check(history.describe(30, false) == "Waiting for inputs...", "empty history missing placeholder");
    for (size_t tick = 0; tick < 40; ++tick)
        history.record(7, false, tick, uint8_t(tick % 4), Mode::Cube, Mode::Wave);
    check(history.rows().size() == 1 && history.rows().back().count == 30,
        "history should retain only the latest 30 ticks of one trial");
    std::string p1, p2;
    for (size_t tick = 10; tick < 40; ++tick) {
        p1 += tick % 2 ? '1' : '0';
        p2 += (tick / 2) % 2 ? '1' : '0';
    }
    check(history.rows().back().bits(0) == p1 && history.rows().back().bits(1) == p2,
        "tick history wraparound changed chronology or player bits");
    auto single = history.describe(1, false);
    check(single.find("#1 A7 S t39 P1/Cube:" + p1) != std::string::npos &&
        single.find("P2/") == std::string::npos, "single-player row metadata incorrect");
    history.record(7, true, 0, 3, Mode::Robot, Mode::Wave);
    history.record(7, true, 1, 0, Mode::Robot, Mode::Wave);
    check(history.rows().size() == 2 && history.rows().back().bits(0) == "10" &&
        history.rows().front().bits(0) == p1, "verification reset lost prior search history");
    check(history.describe(1, true).find("#2 A7 V t1 P1/Robot:10 P2/Wave:10") != std::string::npos,
        "verification phase or simultaneous inputs missing");
    history.record(7, true, 0, 1, Mode::Robot, Mode::Wave);
    check(history.rows().size() == 3 && history.rows().back().run == 3 &&
        history.rows().back().bits(0) == "1", "same-attempt reset was merged into the previous trial");
    for (uint64_t attempt = 8; attempt < 48; ++attempt)
        history.record(attempt, false, 0, uint8_t(attempt % 4), Mode::Robot, Mode::Wave);
    check(history.rows().size() == 30 && history.rows().front().attempt == 18 &&
        history.rows().back().attempt == 47, "history row limit did not remove the oldest trials");
    auto visible = history.describe(2, true);
    check(visible.find("#42 A46") != std::string::npos && visible.find("#43 A47") != std::string::npos &&
        visible.find("#41") == std::string::npos && std::count(visible.begin(), visible.end(), '\n') == 1,
        "visible history did not select the newest rows in order");
    history = gdbot::InputHistory{};
    check(history.rows().empty(), "new search did not clear old history");
    history.record(1, false, 0, 0, Mode::Cube);
    check(history.rows().back().run == 1 && history.rows().back().bits(0) == "0",
        "new session kept old run numbers or omitted released inputs");
}

void checkSearchPacing() {
    for (double speed : {0.5, 2.5, 10.0, 100.0}) {
        gdbot::SearchPacing pacing;
        pacing.setSpeed(speed);
        size_t updates = 0;
        for (int frame = 0; frame < 120; ++frame) {
            check(pacing.beginFrame(1.0 / 60.0), "valid frame rejected");
            while (pacing.takeUpdate(1.0 / 60.0)) ++updates;
        }
        check(updates == size_t(120 * speed), "speed changed simulated duration");
    }
    gdbot::SearchPacing pacing;
    pacing.setSpeed(0);
    check(pacing.maximum() && pacing.beginFrame(1.0 / 60.0), "maximum mode not enabled");
    for (int i = 0; i < 10000; ++i)
        check(pacing.takeUpdate(1.0 / 60.0), "maximum mode imposed a speed cap");
    gdbot::Search search(0, false);
    auto first = search.next();
    std::vector<uint8_t> inputs{first};
    gdbot::Verification verification;
    check(verification.finish(inputs) == gdbot::FinishResult::NeedsReplay, "candidate not captured");
    pacing.pause();
    check(!pacing.beginFrame(3600) && !pacing.takeUpdate(1.0 / 60.0), "paused simulation advanced");
    check(verification.solution() == inputs, "pause lost verification inputs");
    pacing.resume();
    check(!pacing.beginFrame(3600), "resume consumed paused wall time");
    check(pacing.beginFrame(1.0 / 60.0) && pacing.takeUpdate(1.0 / 60.0), "maximum mode did not resume");
    check(search.next() == 0 && verification.solution() == inputs, "resume restarted the search");
    pacing.setSpeed(10);
    check(pacing.beginFrame(1) && pacing.takeUpdate(0.01), "credit was not added");
    pacing.pause(); pacing.resume();
    check(!pacing.beginFrame(60) && !pacing.takeUpdate(0.01), "pause retained old simulation debt");
    check(pacing.beginFrame(0.01), "normal frame rejected after resume");
    size_t updates = 0;
    while (pacing.takeUpdate(0.01)) ++updates;
    check(updates == 10, "resume created catch-up updates");
    for (double invalid : {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        bool rejected = false;
        try { pacing.setSpeed(invalid); } catch (std::invalid_argument const&) { rejected = true; }
        check(rejected, "invalid speed accepted");
    }
}

void checkDeathBacktracking() {
    // The last processed input belongs to the fatal tick. Display only the
    // preceding ticks, matching the user's example strings.
    auto run = [](gdbot::Search& search, size_t ticks) {
        std::string safe;
        for (size_t i = 0; i < ticks; ++i) {
            auto mask = search.next();
            if (i + 1 < ticks) safe.push_back(char('0' + mask));
        }
        return safe;
    };
    gdbot::Search guided(0, false, true);
    check(run(guided, 8) == "0000000", "guided baseline should not click");
    check(guided.advance(), "did not try one tick before death");
    check(run(guided, 8) == "0000001", "first rescue was not before the fatal tick");
    check(guided.advance(), "did not move rescue earlier");
    check(run(guided, 8) == "0000010", "rescue did not move one tick back");
    check(guided.advance(), "did not move rescue earlier again");
    check(run(guided, 8) == "0000100", "wrong third rescue");
    check(guided.advance(), "could not reach successful prefix");
    check(run(guided, 12) == "00010000000", "prefix was not preserved past the old death");
    check(guided.advance(), "did not add a rescue for the later death");
    check(run(guided, 12) == "00010000001", "new rescue replaced the earlier successful click");
    check(guided.advance(), "did not move second rescue earlier");
    check(run(guided, 12) == "00010000010", "wrong second-rescue backtrack");
    guided.replay(); // Verification rewinds the cursor before exporting.
    check(guided.advance(12), "completion could not advance after verification");
    check(run(guided, 12) == "00010000010" && guided.path().back() == 1,
        "completion did not increment the full winning pattern");

    gdbot::Search parents(0, false, true);
    run(parents, 4); check(parents.advance(), "missing first parent rescue");
    run(parents, 6); check(parents.advance(), "missing child rescue");
    run(parents, 6); check(parents.advance(), "child did not move earlier");
    run(parents, 6); check(parents.advance(), "exhausted child did not backtrack its parent");
    check(run(parents, 6) == "01000", "parent backtrack left stale child clicks");

    gdbot::Search dual(0, true, true);
    run(dual, 4); check(dual.advance(), "missing P1 rescue");
    check(run(dual, 4) == "001", "P1 rescue mask incorrect");
    check(dual.advance() && run(dual, 4) == "002", "P2 rescue was not tried");
    check(dual.advance() && run(dual, 4) == "003", "combined rescue was not tried");
    check(dual.advance() && run(dual, 4) == "010", "dual rescue did not move earlier");

    gdbot::Search limited(4, false, true);
    run(limited, 4);
    check(limited.advanceAtLimit() && limited.path() == std::vector<uint8_t>({0, 0, 0, 1}),
        "horizon failure skipped the last usable tick");
    gdbot::Search immediate(0, false, true);
    immediate.next();
    check(!immediate.advance(), "first-tick death tried a negative tick");

    gdbot::Search exhausted(0, false, true);
    std::set<std::string> tried;
    do {
        check(tried.insert(run(exhausted, 4)).second, "guided search repeated a candidate");
        check(tried.size() <= 4, "guided earlier-click positions failed to exhaust");
    } while (exhausted.advance());
    check(tried == std::set<std::string>({"000", "001", "010", "100"}),
        "guided exhaustion missed a prior tick or tried the fatal tick");

    // Deterministic toy level: click at 3 to survive tick 7, then at 10 to
    // survive tick 11. This checks the complete guided search loop.
    gdbot::Search level(0, false, true);
    bool won = false;
    size_t attempts = 0;
    do {
        check(++attempts < 100, "guided search did not terminate");
        std::vector<uint8_t> inputs;
        for (size_t tick = 0; tick < 13; ++tick) {
            inputs.push_back(level.next());
            if (tick == 7 && inputs[3] != 1) break;
            if (tick == 11 && inputs[10] != 1) break;
            if (tick == 12) won = true;
        }
        if (won) break;
    } while (level.advance());
    check(won && attempts == 6, "guided search did not keep the two successful clicks");
}

void checkCubeParentSweep() {
    // Cube, with no hold-mode flags. The first click permits a later death;
    // every placement of the second click fails, forcing a carry to its parent.
    for (bool advanced : {false, true}) {
        gdbot::Search search(0, false, true, advanced);
        std::set<std::string> seen;
        std::vector<std::string> order;
        bool more;
        do {
            search.replay(); // Match the game's reset before each attempt.
            size_t ticks = order.empty() ? 6 : 11;
            std::string input;
            for (size_t tick = 0; tick < ticks; ++tick) {
                auto mask = search.next();
                if (tick + 1 < ticks) input += char('0' + mask);
            }
            check(seen.insert(input).second, "Cube backtracking repeated an exhausted input branch");
            order.push_back(input);
            check(order.size() <= 41, "Cube parent/child sweep failed to terminate");
            more = search.advance();
        } while (more);
        std::vector<std::string> prefix{
            "00000", "0000100000", "0000100001", "0000100010",
            "0000100100", "0000101000", "0000110000", "0001000000",
            "0001000001", "0001000010", "0001000100", "0001001000"
        };
        check(order.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), order.begin()),
            "Cube sweep did not advance the earlier click after exhausting the later click");
        // Independent expected branches: five first-click positions; each
        // alone, and with every possible strictly later second click.
        std::set<std::string> expected{"00000"};
        for (size_t first = 0; first < 5; ++first) {
            std::string input(10, '0');
            input[first] = '1';
            expected.insert(input);
            for (size_t second = first + 1; second < 10; ++second) {
                auto pair = input;
                pair[second] = '1';
                expected.insert(pair);
            }
        }
        check(seen == expected && order.size() == 41,
            "Cube parent/child traversal missed, invented or repeated branches");
    }
}

void checkWaveBacktracking() {
    auto run = [](gdbot::Search& search, size_t ticks, uint8_t wave = 1, size_t waveStart = 0) {
        std::string safe;
        for (size_t tick = 0; tick < ticks; ++tick) {
            auto mask = search.next(tick >= waveStart ? wave : 0);
            if (tick + 1 < ticks) safe += char('0' + mask);
        }
        return safe;
    };
    for (bool explicitOff : {false, true}) {
        gdbot::Search clicks = explicitOff ? gdbot::Search(0, false, true, false) : gdbot::Search(0, false, true);
        check(!clicks.continuousBacktracking(), "advanced continuous mode should be off by default");
        check(run(clicks, 5) == "0000", "basic hold baseline changed");
        for (auto expected : {"0001", "0011", "0111", "1111"}) {
            check(clicks.advance() && run(clicks, 5) == expected,
                "basic Wave/Ship mode did not grow the bounded hold");
        }
        check(!clicks.advance(), "basic hold positions failed to exhaust");
    }
    gdbot::Search basic(0, false, true, false);
    check(run(basic, 9) == "00000000", "basic mode changed the released baseline");
    for (auto expected : {"00000001", "00000011", "00000111", "00001111"}) {
        check(basic.advance() && run(basic, 9) == expected, "basic mode differs from the requested growing-ones pattern");
    }
    check(basic.advance() && run(basic, 15) == "00011111000000",
        "basic mode did not release at the old death tick and retain the earlier hold");
    check(basic.advance() && run(basic, 15) == "00011111000001", "later basic hold lost the successful prefix");
    check(basic.advance() && run(basic, 15) == "00011111000011", "later basic hold did not grow earlier");

    gdbot::Search basicMixed(0, true, true, false);
    run(basicMixed, 6, 2);
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00001", "basic mixed P1 trial changed");
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00002", "basic mixed P2 trial missing");
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00003", "basic mixed combined trial missing");
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00010", "basic mixed P1 should remain a one-tick click");
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00022", "basic mixed P2 should grow a hold");
    check(basicMixed.advance() && run(basicMixed, 6, 2) == "00032", "basic mixed hold extended the non-wave player");

    gdbot::Search basicOtherMode(0, false, true, false);
    run(basicOtherMode, 5, 0);
    for (auto expected : {"0001", "0010", "0100", "1000"})
        check(basicOtherMode.advance() && run(basicOtherMode, 5, 0) == expected,
            "basic mode grew a hold outside Wave/Ship");

    gdbot::Search inactive(3, false, false, true);
    check(!inactive.continuousBacktracking(), "continuous option worked without death backtracking");
    size_t exhaustivePatterns = 0;
    do { run(inactive, 3); ++exhaustivePatterns; } while (inactive.advance());
    check(exhaustivePatterns == 8, "inactive continuous option changed exhaustive enumeration");

    gdbot::Search wave(0, false, true, true);
    check(run(wave, 10) == "000000000", "wave baseline changed");
    for (auto expected : {"000000001", "000000011", "000000010", "000000111", "000001111"}) {
        check(wave.advance(), "wave hold did not move earlier");
        check(run(wave, 10) == expected, "wave did not grow the held interval");
    }
    check(wave.advance(), "missing successful wave interval");
    check(run(wave, 18) == "00001111111111111", "wave hold stopped at the old death tick");
    check(wave.advance(), "later wave death did not add a hold");
    check(run(wave, 18) == "00001111111111110", "release erased the successful wave prefix");
    check(wave.advance(), "second wave hold did not grow");
    check(run(wave, 18) == "00011111111111111", "failed release probe did not move the earlier press");
    auto nextCompleted = wave.path();
    check(gdbot::incrementPattern(nextCompleted, 2), "completed wave pattern unexpectedly exhausted");
    wave.replay();
    check(wave.advance(18), "wave completion did not increment");
    run(wave, 18);
    check(wave.path() == nextCompleted, "wave completion lost numeric successor");

    gdbot::Search alternating(0, false, true, true);
    run(alternating, 6);
    check(alternating.advance() && run(alternating, 11) == "0000111111", "wrong initial held attempt");
    check(alternating.advance() && run(alternating, 11) == "0000111110", "opposite probe was not tried first");
    check(alternating.advance() && run(alternating, 14) == "0001111111111", "failed probe did not advance the earlier press");
    check(alternating.advance() && run(alternating, 20) == "0001111111110000000", "later probe failed to preserve the held prefix");
    // This release gets past its old death and must now be retained.
    check(alternating.advance() && run(alternating, 25) == "000111111111000000111111", "successful probe was not promoted into the prefix");

    gdbot::Search sweep(0, false, true, true);
    run(sweep, 6);
    for (auto expected : {"0000111111", "0000111110", "0001111111",
                          "0011111111", "0111111111", "1111111111"}) {
        check(sweep.advance(), "earlier-start sweep ended prematurely");
        check(run(sweep, 11) == expected, "sweep differs from the requested complete sequence");
    }
    check(!sweep.advance(), "sweep restarted an exhausted probe or wrapped its start");

    // Preserve the entire prefix and carry the new state until actual death,
    // even when the attempt grows well beyond the previous fatal tick.
    gdbot::Search persistent(0, false, true, true);
    check(run(persistent, 14) == std::string(13, '0'), "persistent baseline changed");
    check(persistent.advance(), "persistent press could not start");
    check(run(persistent, 25) == std::string(12, '0') + std::string(12, '1'),
        "press did not preserve the long prefix or stopped early");
    check(persistent.advance(), "persistent release could not start");
    check(run(persistent, 40) == std::string(12, '0') + std::string(11, '1') + std::string(16, '0'),
        "release did not preserve the held prefix through the longer attempt");

    gdbot::Search heldPrefix(0, false, true, true);
    for (unsigned value = 0; value < 63; ++value) {
        run(heldPrefix, 6);
        check(heldPrefix.advance(6), "could not prepare the all-held prefix");
    }
    check(run(heldPrefix, 7) == "111111", "all-held baseline changed");
    check(heldPrefix.advance(), "all-held prefix could not try a release");
    check(run(heldPrefix, 21) == "11111000000000000000",
        "release failed to preserve the all-held prefix or stopped early");

    gdbot::Search portal(0, false, true, true);
    run(portal, 6, 1, 3);
    check(portal.advance() && run(portal, 6, 1, 3) == "00001", "wrong first portal hold");
    check(portal.advance() && run(portal, 6, 1, 3) == "00011", "wrong grown portal hold");
    check(portal.advance() && run(portal, 6, 1, 3) == "00010", "portal release lost the held prefix");
    check(!portal.advance(), "wave hold moved before wave entry");

    // P1 remains a one-tick click while independent P2 is a wave.
    gdbot::Search mixed(0, true, true, true);
    run(mixed, 6, 2);
    check(mixed.advance() && run(mixed, 6, 2) == "00001", "mixed P1 click changed");
    check(mixed.advance() && run(mixed, 6, 2) == "00002", "missing P2 wave trial");
    check(mixed.advance() && run(mixed, 6, 2) == "00003", "missing combined trial");
    check(mixed.advance() && run(mixed, 6, 2) == "00010", "P1 incorrectly held like a wave");
    check(mixed.advance() && run(mixed, 6, 2) == "00022", "P2 did not hold as a wave");
    check(mixed.advance() && run(mixed, 6, 2) == "00020", "P2 release probe changed P1");
    check(mixed.advance() && run(mixed, 6, 2) == "00032", "mixed hold extended the wrong player");

    gdbot::Search switched(0, false, true, true);
    run(switched, 6); check(switched.advance(), "missing pre-switch rescue");
    run(switched, 6); check(switched.advance(), "pre-switch hold did not grow");
    check(run(switched, 10, 0) == "000110000", "wave interval changed after leaving wave");
    check(switched.advance(), "cube death after wave could not advance");
    check(run(switched, 10, 0) == "000110001", "cube rescue did not preserve wave prefix");
    check(switched.advance() && run(switched, 10, 0) == "000110010", "cube rescue grew into a wave hold");

    // Slope example: changing the start also moves the actual fatal tick.
    // Once the hold gets farther, release before that new death and keep going.
    gdbot::Search slope(0, false, true, true);
    check(run(slope, 9) == "00000000", "slope baseline changed");
    check(slope.advance() && run(slope, 9) == "00000001", "wrong first slope trial");
    check(slope.advance() && run(slope, 8) == "0000001", "earlier slope death was not recorded");
    check(slope.advance() && run(slope, 7) == "000001", "slope trial did not keep shifting earlier");
    check(slope.advance() && run(slope, 6) == "00001", "shorter slope attempt changed its prefix");
    check(slope.advance() && run(slope, 11) == "0001111111", "slope hold stopped at an obsolete death tick");
    check(slope.advance() && run(slope, 19) == "000111111000000000", "slope release did not use the new death tick");

    // Retrying a release grows zeros just like retrying a press grows ones.
    gdbot::Search release(0, false, true, true);
    run(release, 9); release.advance(); run(release, 9);
    release.advance(); run(release, 8); release.advance(); run(release, 7);
    release.advance(); run(release, 6); release.advance(); run(release, 11);
    check(release.advance() && run(release, 11) == "0001111110", "first zero interval missing");
    check(release.advance() && run(release, 11) == "0011111111", "failed zero probe did not move the earlier press");
    check(release.advance() && run(release, 11) == "0111111111", "earlier sweep repeated the failed release probe");

    for (unsigned previousPattern : {1u, 3u}) {
        gdbot::Search beforeFatal(0, false, true, true);
        for (unsigned value = 0; value < previousPattern; ++value) {
            run(beforeFatal, 3);
            check(beforeFatal.advance(3), "could not prepare prior-state candidate");
        }
        run(beforeFatal, 3); // 001 or 011, then die on tick 2.
        check(beforeFatal.advance(), "prior-state retry could not advance");
        run(beforeFatal, 3);
        check(beforeFatal.path()[1] == (previousPattern == 1 ? 1 : 0),
            "retry toggled the fatal input instead of the preceding state");
    }

    gdbot::Search challenge(0, false, true, true);
    bool solved = false;
    size_t attempts = 0;
    do {
        check(++attempts < 100, "continuous-control challenge stalled");
        std::vector<uint8_t> inputs;
        for (size_t tick = 0; tick < 15; ++tick) {
            inputs.push_back(challenge.next(1));
            if (tick == 7 && inputs[7] != 0) break; // Upper wall: release.
            if (tick == 9 && inputs[4] != 1) break; // Lower wall: press earlier.
            if (tick == 13 && inputs[11] != 1) break; // Next lower wall.
            if (tick == 14) solved = true;
        }
        if (solved) break;
    } while (challenge.advance());
    check(solved, "challenge failed to combine held, released and held intervals");

    // Moving between wave and ship keeps continuous control enabled,
    // but each new mode has its own backtracking boundary.
    gdbot::Search continuousPortal(0, false, true, true);
    auto transitionRun = [&] {
        std::string safe;
        for (size_t tick = 0; tick < 6; ++tick) {
            auto mask = continuousPortal.next(1, tick == 3 ? 1 : 0);
            if (tick < 5) safe += char('0' + mask);
        }
        return safe;
    };
    transitionRun();
    check(continuousPortal.advance() && transitionRun() == "00001", "mode transition lost first hold");
    check(continuousPortal.advance() && transitionRun() == "00011", "mode transition lost grown hold");
    check(continuousPortal.advance() && transitionRun() == "00010", "mode transition release lost the prefix");
    check(!continuousPortal.advance(), "continuous hold crossed a gamemode transition");

    gdbot::Search limited(5, false, true, true);
    run(limited, 5);
    check(limited.advanceAtLimit(), "wave tick limit did not advance");
    check(run(limited, 5) == "0000" && limited.path().back() == 1,
        "wave tick limit skipped the last usable tick");
    gdbot::Search exhaustive(3, false);
    run(exhaustive, 3); check(exhaustive.advance(), "exhaustive wave search failed");
    run(exhaustive, 3);
    check(exhaustive.path() == std::vector<uint8_t>({0, 0, 1}), "wave detection changed exhaustive mode");
}

void checkRobotBacktracking() {
    auto run = [](gdbot::Search& search, size_t ticks, size_t landing = size_t(-1), uint8_t robot = 1) {
        std::string safe;
        for (size_t tick = 0; tick < ticks; ++tick) {
            // A short platform is available at tick 7. Late presses miss it;
            // landing after an accepted jump is observed independently.
            auto grounded = tick == 7 || tick >= landing ? robot : 0;
            auto mask = search.next(0, 0, robot, grounded);
            if (tick + 1 < ticks) safe += char('0' + mask);
        }
        return safe;
    };
    for (bool advanced : {false, true}) {
        gdbot::Search robot(0, false, true, advanced);
        check(run(robot, 14) == "0000000000000", "robot baseline changed");
        for (auto expected : {"0000000000001", "0000000000010", "0000000000100",
                              "0000000001000", "0000000010000", "0000000100000"}) {
            check(robot.advance() && run(robot, 14) == expected, "robot did not move a one-tick press earlier");
        }
        check(robot.advance() && run(robot, 15) == "00000001100000", "accepted robot jump did not grow to two held ticks");
        check(robot.advance() && run(robot, 16) == "000000011100000", "robot jump did not grow to three held ticks");
        check(robot.advance() && run(robot, 17, 12) == "0000000111100000", "robot jump did not grow to four held ticks");
        check(robot.advance() && run(robot, 17, 12) == "0000000111100001",
            "robot did not preserve the landed jump and continue with a new trial");
    }
    gdbot::Search airborne(0, false, true);
    for (int i = 0; i < 6; ++i) airborne.next(0, 0, 1, 0);
    check(airborne.advance(), "airborne robot could not try a press");
    for (int i = 0; i < 6; ++i) airborne.next(0, 0, 1, 0);
    check(airborne.advance(), "airborne robot could not shift its press");
    for (int i = 0; i < 6; ++i) airborne.next(0, 0, 1, 0);
    check(airborne.path() == std::vector<uint8_t>({0, 0, 0, 1, 0, 0}),
        "airborne observation incorrectly counted as an accepted robot jump");

    gdbot::Search dual(0, true, true);
    run(dual, 6, size_t(-1), 2);
    check(dual.advance() && run(dual, 6, size_t(-1), 2) == "00001", "robot P2 detection changed the P1 click trial");
    check(dual.advance() && run(dual, 6, size_t(-1), 2) == "00002", "independent P2 robot press missing");

    gdbot::Search portal(0, false, true);
    auto portalRun = [&] {
        std::vector<uint8_t> inputs;
        for (size_t tick = 0; tick < 6; ++tick)
            inputs.push_back(portal.next(0, 0, tick >= 3 ? 1 : 0, 0));
        return inputs;
    };
    portalRun();
    check(portal.advance() && portalRun()[4] == 1, "robot entry lost the first click");
    check(portal.advance() && portalRun()[3] == 1, "robot entry lost the earlier click");
    check(!portal.advance(), "robot backtracking moved before its mode entry");

    gdbot::Search bounded(6, false, true);
    size_t attempts = 0;
    do {
        check(++attempts < 40, "robot duration search did not exhaust");
        bool pressed = false;
        for (size_t tick = 0; tick < 6; ++tick) {
            auto mask = bounded.next(0, 0, 1, pressed ? 0 : 1);
            pressed |= mask != 0;
        }
    } while (bounded.advance());
    check(attempts == 16, "robot duration candidates were skipped or repeated");

    gdbot::Search exhaustive(3, false, false);
    size_t count = 0;
    do { run(exhaustive, 3); ++count; } while (exhaustive.advance());
    check(count == 8, "automatic robot handling changed exhaustive enumeration");
}

void checkCompletionSuccessors() {
    std::string initial = "001001000100000001010101010";
    std::vector<uint8_t> pattern;
    for (char c : initial) pattern.push_back(uint8_t(c - '0'));
    for (auto expected : {"001001000100000001010101011", "001001000100000001010101100",
                          "001001000100000001010101101", "001001000100000001010101110",
                          "001001000100000001010101111"}) {
        check(gdbot::incrementPattern(pattern, 2), "binary successor unexpectedly exhausted");
        std::string actual;
        for (auto mask : pattern) actual += char('0' + mask);
        check(actual == expected, "completion successor differs from requested sequence");
    }
    auto run = [](gdbot::Search& search, size_t ticks) {
        std::vector<uint8_t> inputs;
        while (inputs.size() < ticks) inputs.push_back(search.next());
        return inputs;
    };
    for (bool dual : {false, true}) {
        gdbot::Search search(3, dual, true);
        unsigned choices = dual ? 4 : 2;
        for (unsigned value = 0; value < choices * choices * choices; ++value) {
            auto actual = run(search, 3);
            check(actual == std::vector<uint8_t>({uint8_t(value / (choices * choices)),
                uint8_t(value / choices % choices), uint8_t(value % choices)}),
                "consecutive completions skipped a numeric pattern");
            search.replay();
            check(search.advance(3) == (value + 1 < choices * choices * choices),
                "all-max pattern did not exhaust, or stopped too soon");
        }
    }
    gdbot::Search hybrid(0, false, true);
    run(hybrid, 4); check(hybrid.advance(), "missing initial rescue");
    check(run(hybrid, 4) == std::vector<uint8_t>({0, 0, 1, 0}), "wrong rescued completion");
    hybrid.replay();
    check(hybrid.advance(4), "completion did not produce successor");
    check(run(hybrid, 4) == std::vector<uint8_t>({0, 0, 1, 1}), "wrong successor after rescue");
    check(hybrid.advance(), "successor death did not restart backtracking");
    check(run(hybrid, 6) == std::vector<uint8_t>({0, 0, 1, 0, 0, 0}), "rescue lost the successor's earlier inputs");
    check(hybrid.advance(), "later death did not add another rescue");
    check(run(hybrid, 6) == std::vector<uint8_t>({0, 0, 1, 0, 1, 0}), "later rescue replaced preserved prefix");
    hybrid.replay();
    check(hybrid.advance(6), "rescued completion did not continue incrementing");
    check(run(hybrid, 6) == std::vector<uint8_t>({0, 0, 1, 1, 0, 1}),
        "revisited earlier completion regressed the numeric starting point");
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

void checkDeferredTransitions() {
    gdbot::DeferredGate gate;
    auto death = gate.request();
    check(death.has_value(), "death did not queue a transition");
    check(!gate.request(), "one death queued two transitions");
    check(gate.take(*death), "queued death transition was lost");
    check(!gate.take(*death), "death transition ran twice");
    auto stopped = gate.request();
    gate.cancel();
    auto newRun = gate.request();
    check(newRun.has_value() && !gate.take(*stopped), "old run callback survived Stop/new Start");
    check(!gate.request(), "stale callback consumed the new run ticket");
    check(gate.take(*newRun), "new run transition was cancelled by an old callback");
    auto exiting = gate.request();
    gate.cancel();
    check(!gate.take(*exiting), "level exit/manual reset left a valid callback");

}

void checkCircleLifecycle() {
    struct Owner { bool alive = true; int callbacks = 0; } level;
    struct FakeWave {
        Owner* m_delegate;
        Owner* m_target;
        bool action = true, timer = true, parent = true;
        bool removedWithCleanup = false;
        void stopAllActions() { action = false; }
        void unscheduleAllSelectors() { timer = false; }
        void removeFromParentAndCleanup(bool cleanup) { parent = false; removedWithCleanup = cleanup; }
        void advance() {
            if (action && m_delegate) {
                check(m_delegate->alive, "circle callback reached a destroyed level registry");
                ++m_delegate->callbacks;
            }
            if (timer && m_target) check(m_target->alive, "circle timer followed a destroyed target");
        }
    };
    FakeWave retired{&level, &level};
    FakeWave ordinary{&level, &level};
    ordinary.advance();
    check(level.callbacks == 1, "unrelated live circle was changed");
    gdbot::retireCircle(retired);
    check(retired.removedWithCleanup && !retired.parent, "retired circle was not detached with cleanup");
    check(!retired.action && !retired.timer && !retired.m_delegate && !retired.m_target,
        "retired circle retained an asynchronous callback");
    level.alive = false;
    retired.advance(); // A later action-manager/timer pass must not call the old owner.
    gdbot::retireCircle(retired); // Cleanup remains harmless if exit follows reset.
    retired.advance();
    check(level.callbacks == 1, "retired circle still invoked its former owner");
}

void checkNativeRetry() {
    gdbot::NativeRetry retry;
    check(!retry.waiting() && !retry.takeResult(), "playing state produced a death result");
    check(retry.beginDeath() && retry.waiting(), "death did not enter native waiting state");
    check(!retry.beginDeath(), "duplicate player death created a second retry");
    check(!retry.tick(0.2), "normal death animation timed out early");
    check(retry.takeResult() && !retry.takeResult(), "death result was not consumed exactly once");
    check(retry.waiting(), "scoring forced an early reset before the native callback");
    retry.reset(); // The real native reset callback starts the next attempt.
    check(!retry.waiting() && !retry.takeResult(), "native reset retained stale death state");
    check(!retry.tick(10), "ordinary play triggered a retry timeout");
    check(retry.beginDeath() && retry.takeResult(), "next attempt lost its own death result");
    check(!retry.tick(4.9), "native retry timeout occurred too early");
    check(!retry.tick(-1) && !retry.tick(std::numeric_limits<double>::quiet_NaN()), "invalid deltas changed native wait");
    check(retry.tick(0.2), "missing native retry did not time out");
    retry.reset(); // Stop/new Start cancels the pending result as well.
    check(retry.beginDeath() && retry.takeResult() && !retry.tick(0.1), "new run inherited the old timeout");
}

int main() {
    checkNativeRetry();
    checkCircleLifecycle();
    checkDeferredTransitions();
    checkNativeSpeedsAndProgress();
    checkSpeedControl();
    checkPlayerAvailability();
    checkRandomInputs();
    checkInputHistory();
    checkSearchPacing();
    checkDeathBacktracking();
    checkCubeParentSweep();
    checkCompletionSuccessors();
    checkWaveBacktracking();
    checkRobotBacktracking();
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
