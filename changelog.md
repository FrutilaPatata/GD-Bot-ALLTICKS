# v0.1.24

- Restore search, reset, pause and verification behavior from v0.1.19, before the GD-AI crash investigation.
- Remove the experimental retry lifecycle, circle cleanup and crash-observer changes from GD-Bot.
- Keep the compact pause-menu launcher and separate control panel.
- Leave search settings, saved replays and algorithms unchanged from the working baseline.

# v0.1.23

- Block Start on an already-dead player until the native retry finishes.
- Let the engine own retries after death instead of cancelling its selector and forcing a second reset.
- Process each death result once, preserve native death effects/timing, and resume bot inputs on the real reset callback.
- Keep queued resets for initial Start, actual completion and explicit tick limits.
- Preserve native retry callbacks across pause/resume and stop if no retry arrives within five unpaused seconds.
- Add read-only crash-context files only while a bot is active, recording the failing scheduler target's last observed RTTI class/module. No code patches, breakpoints, exception swallowing or automatic recovery.
- Add death/scoring/native-reset/timeout lifecycle regression tests.

# v0.1.22

- Retire tracked circle effects before automated resets and assisted level exit.
- Stop their pending actions and scheduled selectors, clear owner/follow callbacks, then unregister and detach them with strong snapshot references.
- Address CCCircleWave::removeMeAndCleanup callbacks running after their level registry was reset.
- Leave circles delegated to other owners and unrelated level-object actions untouched.
- Add a delayed-circle-cleanup lifecycle regression test.

# v0.1.21

- Use the normal native resetLevel path for retries after the initial full restart.
- Keep next-frame scheduling, deterministic seeds and reset warmup guards.
- Add bounded, read-only Windows scheduler diagnostics before/after the first three resets.
- Report invalid active update targets instead of silently skipping or modifying other mods' callbacks.

# v0.1.20

- Defer automatic attempt transitions to Geode's next-frame main-thread queue, before scheduler traversal.
- Never call fullReset from the active game-update loop; yield after death, finish or attempt timeout.
- Coalesce repeated reset requests and cancel stale callbacks on Stop, manual reset, new runs and level exit.
- Retain the target layer until the queued callback returns and preserve pending transitions across pause/resume.
- Add deferred-transition lifecycle regression tests.

# v0.1.19

- Replace overlapping pause-menu buttons with one compact launcher per mod in a shared lower-left dock.
- Move actions and settings into a modal panel with a close button and clear running/stopped status.
- Keep native pause buttons, sliders and coin indicators clear; assign separate launcher slots regardless of mod load order.
- Close the panel before resuming a level or opening settings; preserve Stop and pause/resume behavior.

# v0.1.18

- Detect native speed-portal states per active player, separately from bot speedhack.
- Show GD speed in the hidden header and input-history rows; log bounded distinct transitions with tick and level percent.
- Use forward horizontal position for Death backtracking progress instead of relying only on elapsed ticks.
- Preserve farther prefixes reached in fewer ticks and avoid false progress from extra ticks at the same obstacle.
- Fall back to tick progress for reverse/sideways or unavailable position data; retain native 240 TPS physics/replays.
- Added native-speed, history and position-progress regression tests; updated English guides.

# v0.1.17

- Added a live Speedhack toggle and native Toggle speedhack keybind (F8 by default).
- Switch active visible searches between the configured rate and 1× without resetting inputs or verification.
- Force Speedhack on and lock the toggle/keybind during hidden searches.
- Clear accumulated acceleration credit on rate changes and restore speedhack audio when switched off.
- Show the locked state on the black screen and add speed-control/pacing regression tests.

# v0.1.16

- Restrict independent P2 search to two-player levels while a dual section is actually active.
- Skip dormant P2 choices in Death backtracking, completion increments and ordered enumeration.
- Generate only P1 random input before dual entry and after exit; preserve all four states in active independent duals.
- Do not press or resynchronize dormant P2; release its held input on dual exit.
- Mark inactive P2 in input history and stop verification if it would issue an unavailable P2 input.
- Added mixed-availability traversal, random transition/replay and P1-only guided regression tests.

# v0.1.15

- Suppress routine start, verification and export-progress notices during hidden searches.
- Track one current bot progress notice and cancel it when replacing it, stopping or changing levels.
- Immediately hide cancelled notices while allowing Geode to drain its queue normally.
- Clear the verification notice after matching a candidate; preserve normal verification and error notices.

# v0.1.14

- Added Random inputs, enabled by default, to sample jump states instead of incrementing patterns.
- Generate fresh random attempts after death, tick limits and verified completions.
- Keep the exact recorded candidate during verification without drawing new random values.
- Disable guided settings while random mode is selected; turning it off restores the previous strategies.
- Keep random sampling running until Stop or Maximum attempts, without claiming exhaustive completion.
- Log the independent controller seed and label random mode on the black-screen diagnostics.
- Added random-state, seed, verification and retry tests; updated English guides.

# v0.1.13

- Added scrolling input diagnostics to the hidden black screen.
- Show each trial's last 30 issued input ticks, run/attempt numbers, phase, tick and player modes.
- Include separate P1/P2 strings for independent two-player input.
- Keep up to 30 recent trials across resets and verification; new rows push older rows out of view.
- Bound recording and rendering and add history wraparound, phase/reset and retention tests.

# v0.1.12

- Basic Death backtracking now grows held intervals in Wave/Ship even when Continuous Wave/Ship backtracking is off.
- End basic holds at the old fatal tick and retain them when a later death starts another trial.
- Keep the optional advanced behavior: persistent states, opposite-state probes and earlier-start sweeps.
- Automatically detect Robot: move one-tick presses earlier, then extend accepted jumps one tick at a time until landing.
- Preserve landed Robot jumps and continue searching, independently of the Wave/Ship option.
- Bound Robot durations by the death tick and trial starts by mode entry.
- Preserve one-tick trials in other gamemodes and exhaustive enumeration.
- Added exact Wave/Ship and Robot sequences, landing detection, finite duration exhaustion and mixed-player regressions; updated English settings and guides.

# v0.1.11

- Added GD-Bot Settings to the pause menu, opening the mod's native Geode settings.
- Keep the level paused and the current search intact while editing settings.
- Document how to enable Continuous Wave/Ship backtracking and apply settings to a new search.

# v0.1.10

- Added Continuous Wave/Ship backtracking, off by default and enabled only with Death backtracking.
- Keep short one-tick click trials when the new option is off, including Wave/Ship.
- With it on, try one opposite-state probe, then sweep earlier starts without repeating that failed probe at every position.
- Track the observed collision after a failed probe so the sweep continues through the full requested sequence.
- Retain probes that survive farther and adjust later transitions from that prefix.
- Added regressions for the full sweep, probe promotion, independent P2 controls and both setting states.

# v0.1.9

- Keep Wave/Ship trial states beyond the old fatal tick from the first retry.
- Preserve the full prefix before each press or release transition.
- Retain releases observed when leaving Wave/Ship while rebuilding a later rescue.
- Added exact long-prefix press and release regressions matching the clarified examples.

# v0.1.8

- Detect Wave and Ship per player on every input tick, including gamemode transitions.
- Grow held intervals in those modes; Robot and other modes keep one-tick click trials.
- Adapt to earlier collisions and allow holds past obsolete death ticks, matching the slope example.
- Toggle the state before the fatal tick: grow ones from 0 or grow zeros from 1.
- After progressing farther while held, try releasing before the new fatal tick.
- Try opposite-state intervals when earlier starts run out, allowing press/release zigzags.
- Preserve earlier rescue prefixes, completion pattern increments and unique SLC exports.
- Added regression tests for both example sequences, mixed player modes, transitions and a zigzag challenge.

# v0.1.7

- After completion, increment the full winning pattern as binary (base 4 for independent P2 inputs).
- Return to Death backtracking after a successor dies, retaining its earlier inputs.
- Keep numeric starting points moving forward when rescues revisit an older completion.

- Added configurable Search speed: fractional multipliers, 100×, or 0 for maximum PC speed.
- Added Hide level during search with a status screen and normal pause access.
- Pause now suspends search and verification; Resume keeps the same attempt and inputs.
- Resynchronize held buttons after resume and discard paused wall time.
- Bound simulation batches to keep controls responsive at high and unlimited speeds.
- Apply Speedhack audio at fixed multipliers; maximum-speed mode keeps the previous audio rate.
- Added pacing and pause/resume regression tests and updated the English guides.

# v0.1.6

- Added Death backtracking as the default strategy: try the tick before death,
  move the click earlier on failure, and keep prefixes that survive farther.
- Backtrack earlier successful clicks if a later rescue exhausts its positions.
- Keep exhaustive enumeration available by disabling Death backtracking.
- Added regression tests matching the example bit sequences and P2 alternatives.

# v0.1.5

- Maximum ticks per attempt now defaults to 0: automatic finish detection with no tick limit.
- Positive tick values still impose an optional per-attempt limit.
- Updated completion messages and English documentation for automatic mode.
- Added automatic-mode enumeration and exhaustion tests.

# v0.1.4

- Capture finish-line and End-trigger signals before the game's completion animation.
- Wait for the finishing physics batch before declaring that replay inputs ran out.
- Accept unchanged tail ticks in that batch while requiring identical input events.
- Verify candidates only after resetting and replaying them to the finish again.
- Ignore delayed level-complete callbacks during search and verification.
- Restart between complete physics updates instead of inside postUpdate.
- Keep reset warm-up updates outside recording, acceleration and nested restarts.
- Seed the initial reset tick consistently and log verification timing failures.

# v0.1.3

- Added Speedhack audio to accelerate music and sounds with the 10× search.
- Restore the previous audio pitch on pause, Stop, completion and exit.
- Replaced the Start/Stop toggle with separate controls and fixed callbacks.
- Stop now stays paused and cancels pending bot restarts without resetting.
- Preserve the original test-mode state when starting again after a manual stop.

# v0.1.2

- Export only unique gameplay input event sequences within each search.
- Skip duplicates even when their trailing idle or held time differs.
- Write a report identifying the first differing tick, player or input action.
- Show unique export and skipped duplicate counts on completion.

# v0.1.1

- Added a target 10× visual speed during searches and verification runs.
- Kept normal physics tick timing and 240 TPS SLC replay exports.
- Expanded the English documentation with How to use sections.

# v0.1.0

- Initial experimental release with exhaustive input search and SLC v3 exports.
- Optional file-based integration with Silicate.
