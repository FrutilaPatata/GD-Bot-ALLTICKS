# GD-Bot

> **AI disclosure:** This project was vibe-coded with **GPT-6.1 Sol**.

An experimental mod for **Geometry Dash 2.2091 / Geode 6.1.0, Windows x64**,
including the Windows game running through Proton on Linux.

GD-Bot explores jump input sequences and exports every verified 0%–100%
completion as an **SLC v3** replay. It includes optional file-based integration
with **Silicate 1.1.5 or newer**. The package is named `fp.gd-bot.geode`.

## How to use

The pause menu has one compact **GD-Bot** launcher at the lower left. It opens a separate control panel; actions no longer cover the native resume buttons, music slider or coin indicators. When both mods are installed, their launchers share a small dock in separate slots. Closing the panel returns to the paused level.

1. Download `fp.gd-bot.geode` from the [releases page](https://github.com/FrutilaPatata/GD-Bot-ALLTICKS/releases).
2. Place it in `Geometry Dash/geode/mods/` and restart Geometry Dash.
3. Open **Geode → GD-Bot → Settings**, or open **GD-Bot → Settings** from the compact button at the lower left of the pause menu, and configure the options below.
4. Use **240 TPS**. If Silicate is loaded, turn off its playback, recording and
   input assists before starting a search.
5. Enter a **classic level in normal mode**, without a Start Pos. Open the pause
   menu, open the small **GD-Bot** button at the lower left, and press **Start GD-Bot** in its panel.
6. Let the bot search at your configured **Search speed** (default **10×**). On reaching the finish, it blocks
   the completion animation, resets from the beginning, and repeats the inputs.
   Only reaching the finish again with matching inputs exports that solution.
   It then continues looking for more.
7. Press **Esc** to pause the search, then **Resume** to continue the same attempt.
   To stop early, open **pause → GD-Bot → Stop GD-Bot**. Exported files
   are kept and the pause menu stays open. **Start GD-Bot** and **Stop GD-Bot**
   are separate controls: Stop never starts another search or resets the attempt.
   The search position is not saved for resuming later.
8. After stopping or finishing, open Silicate's replay menu and load the exported
   `.slc` you want to play. If Silicate is not installed, use the export folder
   described below to find the files.

| Setting | What it does |
| --- | --- |
| **Speedhack** | On by default. Toggle a running visible search between Search speed and 1× without restarting. Hidden searches force it on. |
| **Toggle speedhack** | Native Geode keybind, **F8** by default. Rebind it in Settings. Ignore key repeats; the action is locked while the active search is hidden. |
| **Search speed** | Target while Speedhack is on. Any non-negative multiplier, including fractions such as `0.5`. Default `10`; use `100` for a 100× target, or **`0` for maximum speed your PC can achieve**. |
| **Hide level during search** | Show search status and a scrolling input history instead of the level. Each trial shows its last 30 input ticks; up to 30 trials are retained. Independent of speed; disabled by default. Esc opens pause. |
| **Random inputs** | Enabled by default. Sample a random released/held state each tick, restarting with fresh random inputs after death, a tick limit or a verified completion. Verification replays the saved candidate exactly. |
| **Death backtracking** | Available when Random inputs is off. Try a click one tick before death, move it backwards on failure, and keep prefixes that survive farther. After completion, increment the winning pattern; deaths return to backtracking. Disable it to use exhaustive enumeration. |
| **Continuous Wave/Ship backtracking** | Off by default: grow Wave/Ship held intervals ending at the old fatal tick, retaining them as the attempt gets farther. Enable for persistent states, opposite-state probes and earlier-start sweeps. Available only with Death backtracking enabled; applies to the next search. |
| **Speedhack audio** | Speeds up music and sounds with a fixed search multiplier. Maximum-speed mode leaves audio at its previous rate. Enabled by default. Pitch changes too; the previous audio rate is restored when paused or stopped. |
| **Export to Silicate** | Saves directly to Silicate's replay folder when it is loaded. Enabled by default; otherwise uses GD-Bot's own folder. |
| **Maximum ticks per attempt** | **0 = automatic finish detection, with no tick limit** (the default). An attempt runs until death or the start of the finish animation. Positive values impose a limit at 240 TPS; for example, 14400 ticks covers 60 seconds. |
| **Maximum attempts** | Limits search attempts. **0 means unlimited** and is the default. Verification runs do not count as new search attempts. |
| **Independent player 2 inputs** | Explore independent P2 input only in levels configured for two players and only while a dual section is active. Before entry or after exit, search P1 only. |

### Enabling continuous Wave/Ship backtracking

Open **pause → GD-Bot → Settings**. Turn off **Random inputs**,
then enable **Death backtracking**,
then enable **Continuous Wave/Ship backtracking** and save the settings. The
continuous toggle is disabled while Random inputs is on or Death backtracking is off. Leave it off for
the basic growing-hold behavior in Wave/Ship.

The pause-menu button opens the same Geode settings used by the mod page.
Opening or closing settings keeps the level paused and preserves the search.
Search settings apply to the next **Start GD-Bot**, except the live **Speedhack**
toggle. For other changes in an already running search,
use **Stop GD-Bot**, then **Start GD-Bot** to use the new values. **Resume**
continues the existing search with its original configuration.

### Knowing when it is finished

With **Random inputs** on, sampling continues until you press Stop or reach
**Maximum attempts**. It cannot establish that all possible solutions have
been tried and does not report tree exhaustion.

With **Random inputs** off, **GD-Bot: Done!** appears when the selected strategy
runs out of candidates.
With **Death backtracking** enabled, it means its earlier-click alternatives
were exhausted; it does not prove that all solutions were explored.
With the option disabled, the exhaustive search tree has been exhausted. A
positive tick limit restricts its sequences to that limit. With **0**, branches
end at death or automatic finish detection instead of a configured tick count.
The popup shows how many replays were exported, including zero if no solution
was found.

**Attempt limit reached; search incomplete** means the bot stopped before
checking all combinations. It does not mean the level is impossible or that
all its solutions have been exported.

## Replay files

Files are named `Level Name #1.slc`, `Level Name #2.slc`, and so on. Existing
files are preserved: numbering skips occupied filenames. Characters that Windows
does not allow in filenames are replaced with `_`.

With **Export to Silicate** enabled and Silicate loaded, files are saved directly
to its persistent replay library:

```text
<Geometry Dash save folder>/geode-persistent/peony.silicate/replays/
```

Otherwise, each search gets its own `replays/level-ID-TIMESTAMP/` folder inside
GD-Bot's save directory. Open that directory from GD-Bot's mod page in Geode.
The log also shows the export directory and each saved file's full path.

### Unique input sequences

Within a search, every exported replay must differ from all earlier exports
by at least one recorded input event: its tick, player, press/release state,
or the presence of an extra event. Exact event lists are compared, so duplicate
detection does not rely on hashes. Extra idle ticks or holding the same state
longer at the end do not count as new inputs. The automatic cleanup release
added by the exporter is excluded from this comparison.

Duplicates are skipped before verification and do not receive another filename.
New solutions are still replayed once for verification. The deduplication history
belongs to the current search; starting a new search creates a new history.

GD-Bot writes `reports/level-ID-TIMESTAMP-differences.txt` in its own save
directory, even when exporting to Silicate. For each replay after the baseline,
the report names the previous export and identifies their first differing event,
including the old and new tick, player and action. The log includes the same
comparison. The completion popup reports unique exports and skipped duplicates.

## Silicate integration

Silicate is an optional dependency. Install and enable it alongside GD-Bot,
then leave **Export to Silicate** enabled to share replay files automatically.
The integration detects `peony.silicate` and uses Geode's public mod directory
API. Its replay directory was checked against the installed Silicate 1.1.5
package.

This is an independent companion mod using
[SLC replay files](https://github.com/silicate-bot/slc). It does not add controls
to Silicate's UI, change its settings, or start playback automatically. Turn off
Silicate's playback, recording and input assists while GD-Bot controls the level.

## Search behavior and limits

### Native speed portals

The bot observes each active player's native `m_playerSpeed` every input tick
and labels the standard portal states **0.5×, 1×, 2×, 3× and 4×**. Unknown
positive values are shown as custom speeds. These are the game's portal names;
**GD speed** is separate from the bot's **Speedhack** rate. GD applies the portal
physics itself; inputs and SLC replays remain at 240 TPS.

The hidden screen shows current GD speeds separately from Bot rate. Each history
row adds the player's latest native speed, for example `P1/Wave@2x:001100...`.
The Geode log records up to 32 distinct speed transitions per search, with the
input tick, native level percent and raw speed values. Resets start fresh live
speed observations without logging the reset as a portal transition.

For **Death backtracking**, forward-moving classic sections now compare the
player's horizontal position at failure to decide whether a prefix got farther.
Reaching a farther position in fewer ticks after a speed change can retain the
prefix; spending more ticks at the same obstacle does not create false progress.
Reverse/sideways movement or unavailable position data falls back to tick-based
progress. This is a heuristic improvement and does not guarantee solving a
speed-portal section. Random sampling and ordered enumeration retain their
own candidate-generation rules.

### Player availability

**Independent player 2 inputs** respects both the level's two-player setting
and the live dual-mode state. A dormant P2 object before a portal does not
create extra branches. Before entering a two-player section, Death backtracking
and enumeration test only P1; random mode also issues only P1 states. P2 becomes
available on dual entry and stops receiving presses on exit, releasing a held
P2 button when necessary. Coupled single-player duals keep their native P1 control.

The input history marks dormant P2 as `P2/-` when the search supports a later
independent P2 section. Search seeds, diagnostics and verification use the
recorded availability; an invalid P2 input during verification stops the replay
instead of issuing it to a dormant player.

### Random inputs (default)

**Random inputs** replaces ordered enumeration with a random button state each
physics tick. P1 chooses released or held with equal probability; independent
P2 inputs sample the four P1/P2 states equally while an independent dual section
is active. Before dual entry or after exit, only P1 is sampled. Each new attempt continues the
random stream instead of adding one to the previous pattern. This includes
retries after death, the optional tick limit and verified completion.

When a candidate reaches the finish, its exact recorded inputs are replayed
for verification. That replay does not draw new random values. Verified exports
still use SLC v3 at 240 TPS with the gameplay seed fixed at 0. The input generator
has a separate per-search seed, recorded in the Geode log.

Random sampling can repeat candidates and does not guarantee every solution or
successful completion. Duplicate exports are still skipped. It runs until Stop
or the configured attempt limit; it cannot prove exhaustion. With no tick limit,
an attempt that never dies or finishes can keep running.

Turn off **Random inputs** to restore the ordered strategies below. Random mode
uses random states in every gamemode, rather than Death backtracking's Wave/Ship
or Robot adjustments. Search settings apply to the next Start; Resume preserves
the current candidate and configuration. The scrolling black-screen history
continues to show the issued random inputs and exact verification replay.

### Death backtracking

Turn off **Random inputs** to enable this strategy.

The default strategy starts with no clicks. After dying at tick D, it tries
a one-tick jump state at D−1. If that attempt dies without advancing farther,
the trial click moves one tick earlier. Once a prefix survives past the old
death tick, the next death starts another trial click while keeping the earlier
successful clicks. If all positions for that click fail, it backtracks to the
previous click. With independent P2 inputs, it tries P1, P2 and both players
at each position before moving earlier.

For example, showing the ticks before the fatal tick:

```text
0000000
0000001
0000010
0000100
00010000000
00010000001
00010000010
```

For click-based modes such as Cube, exhausting the later click moves the
earlier click back, rather than restarting the same later-click sweep:

```text
0000100000
0000100001
0000100010
0000100100
0000101000
0000110000
0001000000
0001000001
0001000010
0001000100
0001001000
```

The standalone `0001000000` attempt checks the changed earlier prefix before
adding the next click. This is already part of the search; a regression test
checks all 41 branches of a small two-click scenario for duplicates, omissions
and termination, with the Wave/Ship option either on or off. This simulation
does not validate actual Time Machine gameplay or rule out resets/timing issues
in a running game.

**Death backtracking** detects Wave and Ship per player, even with
**Continuous Wave/Ship backtracking** off. In this default basic behavior,
move the hold start one tick earlier on each failure, keeping its end at the
original fatal tick. Once the attempt gets farther, preserve that held prefix
and try another hold before the later death. For example, omitting fatal ticks:

```text
00000000
00000001
00000011
00000111
00001111
00011111000000
00011111000001
00011111000011
```

Enable **Continuous Wave/Ship backtracking** for the advanced behavior below:
persistent states beyond the old fatal tick, opposite-state probes and
sweeps of earlier starts. The option requires **Death backtracking** and applies
to the next search. Robot uses automatic jump-duration search as described below; other modes keep
one-tick click trials.
Independent P2 inputs use each player's observed mode in both behaviors.

Each trial preserves the full prefix and switches the state one tick before
death. The new state continues while the player remains in Wave/Ship, without
an automatic cutoff at the old fatal tick. For example, omitting the fatal tick:

```text
0000000000000
000000000000111111111111

111111
11111000000000000000
```

Before moving a Wave/Ship transition earlier, the search tries one opposite-state
probe before the current death. If that probe dies without getting farther,
it is discarded and the earlier transition keeps moving back one tick per
failure, without repeating that same probe at every position:

```text
0000111111
0000111110
0001111111
0011111111
0111111111
1111111111
```

If a genuinely later death is reached, a new probe can be tried there. An
earlier collision can also be reconsidered after the starting positions have
been exhausted. If a probe gets farther, it becomes part of the retained prefix; later trials
can adjust the next transition without losing that progress.
If moving the input also shifts
the collision earlier, attempt lengths shrink accordingly; once the attempt
gets farther, it retains that prefix and tries the opposite state before the
new death:

```text
00000000
00000001
0000001
000001
00001
0001111111
000111111000000000
```

The trial switches the state immediately before the fatal tick: a preceding
`0` tries a growing run of `1`s; a preceding `1` tries a growing run of `0`s.
Release transitions can move earlier too. A failed one-off probe instead
returns to its preceding transition, following the alternating sequence above.
The input on the fatal tick does not determine this direction.

Attempt lengths reflect the actual collision tick. Once a held attempt reaches
a later death, the next trial releases before that new death, retaining the
successful held prefix. Later deaths while released try pressing again. If
an opposite-state probe fails, the search moves its earlier transition instead
of repeatedly extending the failed probe. Probes that survive farther stay in
the prefix, allowing later press/release zigzags.
Trial starts stay after the observed gamemode entry and retain earlier rescue
prefixes; a release may shorten an earlier hold. Detection is per player, so
mixed independent P1/P2 modes use the appropriate input behavior. This is a
heuristic, not slope geometry detection or a guarantee that GRIEF is solvable.
Exhaustive enumeration is unchanged.

#### Automatic Robot jump search

Robot handling is always part of **Death backtracking** and has no separate
toggle. It works whether **Continuous Wave/Ship backtracking** is on or off.
First move a one-tick press earlier. Once a press produces an observed takeoff
from the ground, or survives farther, grow that jump's held duration one tick
per attempt while it is unfinished:

```text
0000000000000
0000000000001
0000000000010
0000000000100
0000000001000
0000000010000
0000000100000
00000001100000
000000011100000
0000000111100000
```

The mod observes each Robot player's ground/air state during retries. After
observing takeoff and landing, preserve that jump and continue with the next
trial before the later death. Duration growth is bounded by the actual death
tick; if no longer trial fits, move the start earlier. Trial starts cannot
move before the observed Robot mode entry. This remains a heuristic and needs
in-game validation.

With **Random inputs** off, after a verified completion the full input pattern advances as a binary
number, with the last tick as the least significant digit. For example:

```text
001001000100000001010101010  (completed)
001001000100000001010101011
001001000100000001010101100
001001000100000001010101101
001001000100000001010101110
001001000100000001010101111
...
111111111111111111111111111
```

Each new completion is verified before export. If a successor dies, death
backtracking resumes from that candidate, retaining its earlier inputs and
trying a click before death, then moving it earlier as needed. A later death
can add another rescue click. If backtracking revisits an older winning
pattern, the next numeric starting point still moves forward to avoid cycles;
duplicate exports remain skipped. With independent P2 inputs, each tick is a
base-4 digit: released, P1, P2, both. Carrying beyond an all-maximum pattern,
or exhausting the death-backtracking alternatives, finishes this strategy.

Here `0` means released and `1` means held for that tick. Adjacent `1` states
hold the button continuously. This strategy prioritizes progress through a
level and does not guarantee every solution: combinations that require several
new clicks without first surviving farther can be missed. Turn off
**Death backtracking** when you need exhaustive enumeration.

### Exhaustive enumeration

Turn off both **Random inputs** and **Death backtracking** to use this strategy.

Each physics tick can hold or release jump. A change in state produces a press
or release event; holding a button does not generate repeated clicks. With
independent P2 inputs enabled, each tick has four possible input states.

The search traverses the input tree in depth-first order and replays each prefix
from the beginning using the game's physics. Death and the first level completion
both end a branch. Inputs after completion do not form a different 0%–100%
solution. Finish signals are captured before the completion animation, including
classic End triggers. Resets are queued to the next frame, before scheduler
traversal, outside collision handling, postUpdate and the game-update loop. Delayed level-complete callbacks are
ignored while the bot is active; they cannot verify a candidate.
Verification waits until the current physics batch has finished before checking
for a timeout. Any remaining ticks in that batch keep the final button state.
Matching compares the actual input events, allowing unchanged tail ticks;
the exported cleanup release uses the verified finish tick.

There are **2^N** possible sequences of N ticks, or **4^N** when independent
inputs for two players are active for every tick. Mixed sections use two choices
per single-player tick and four per independent dual tick. Exhaustive searches can take extremely long and produce
many files. There is no checkpoint-based search.

Leave **Maximum ticks per attempt** at **0** to use automatic finish detection
across different levels without adjusting their length. The bot intercepts the
start of the finish animation and verifies that candidate from the beginning.
Death ends a failed attempt and advances to the next branch as usual. Positive
values remain available as an optional time limit.

With no tick limit, an attempt that stays alive forever without reaching the
finish can keep running. Use **Stop GD-Bot** or a positive tick limit for such levels.

### Search speed and hidden view

**Speedhack** is an on/off toggle. During an active visible bot search, press
**F8** to switch between the configured **Search speed** and normal **1×**.
You can rebind **Toggle speedhack** in **GD-Bot Settings**, or change the
Speedhack checkbox there. Toggling takes effect without resetting the attempt,
inputs or verification. Holding the key does not repeatedly flip the toggle.
The keybind acts only while the bot owns an active search; normal play keeps
its usual rate.

With **Hide level during search** active, speedhack is **forced on and locked**.
The keybind cannot turn it off, and the settings toggle is disabled while Hide
is selected. Starting a hidden search sets Speedhack on even if it was previously
off. The black screen labels it **ON (locked)**. Pause still suspends the search.
When switching rates, old acceleration credit is discarded so turning it off
does not produce a catch-up burst. Speedhack audio restores the previous pitch
when the speedhack is off, and follows the configured multiplier when it is on.


**Search speed** accepts any finite non-negative multiplier. For example, `0.5`
is half speed, `10` is the default, and `100` targets 100×. Set it to **`0`**
to run as fast as your PC can simulate. Enable **Hide level during search**
to replace the level with a status screen showing attempts, input ticks and
unique exports. These settings apply when starting a new search.

With **Hide level during search** enabled, the black screen includes a scrolling
list of recent trials. Each row shows its **last 30 issued input ticks**, using
`0` for released and `1` for held. It also shows a run number (`#`), search
attempt (`A`), phase (`S` = search, `V` = verification), zero-based tick (`t`),
and each player's mode at that tick. Independent P2 inputs appear in a separate
bit string. For example:

```text
#12 A12 S t239 P1/Cube:0000100001
#13 A13 S t239 P1/Cube:0000100010
#14 A14 S t239 P1/Cube:0000100100
```

Hidden searches use the status screen and history for progress. Start,
verification and export-progress toasts are suppressed, and the bot cancels
its previous progress notice when starting a search, stopping or leaving a
level. Visible searches keep one current progress notice to prevent stale
messages from accumulating across attempts. Verification still runs normally.

The newest row stays at the bottom. Earlier rows move up and leave the visible
area; the viewport shows as many rows as fit and retains at most 30 trials.
The live row updates as ticks are issued. Attempt resets preserve earlier rows,
including verification trials and unexpected resets with the same attempt
number. A new search starts with fresh history. Recording and display are
bounded so diagnostics do not accumulate an unlimited log.

Search and verification run ordinary game updates with native **240 TPS**
physics; replay timing stays at 240 TPS regardless of the speed setting.
Work is split into bounded CPU batches so controls remain responsive.
Actual throughput depends on hardware, the level and other mods; a configured
multiplier is a target, not a guaranteed measured rate. Hidden mode skips the
level's rendering, but still simulates the level normally.

**Esc** pauses both the search and verification without discarding the current
attempt or input sequence. **Resume** continues that same search and restores
held inputs if the game released them while pausing. Paused wall time is not
simulated as catch-up work. **Stop GD-Bot** ends the search instead.

With Speedhack on, **Speedhack audio** applies the configured fixed multiplier to music and sounds,
including pitch, when supported by the audio engine. Maximum-speed mode (`0`)
keeps the previous audio rate because it has no fixed multiplier. Audio pitch
is restored on pause, Stop, completion and exit. Normal play keeps its usual rate.

The mod uses test mode during a search, suppresses normal completion saving,
and blocks manual button inputs. Manual Stop releases the buttons, cancels a
pending bot restart and immediately disables search acceleration. The current
assisted attempt remains in test mode until the next level reset, which
restores the previous test-mode state. Starting another search requires
pressing the separate **Start GD-Bot** button.

The current implementation requires **1/240-second steps**, without half ticks,
TPS bypass, or other mods that change physics or inputs. It stops if a different
step is received. Platformer, practice mode and Start Pos are unsupported.
Replay seeds are fixed at 0. Branch pruning assumes deterministic behavior after
each reset; external randomness or other mods can invalidate that assumption.

## Building

You need CMake 3.28+, Git, Geode CLI, SDK 6.1.0, and a Windows compiler supported
by that SDK. Follow the [Geode setup documentation](https://docs.geode-sdk.org/).
Set `GEODE_SDK` to your SDK installation, then run in a configured Windows
development terminal:

```sh
cmake -S . -B build -DGEODE_TARGET_PLATFORM=Win64
cmake --build build --config Release
```

CMake downloads SLC at commit `56ca7e8e088ce3617ddab2fc606ee954bafc9d45`.
Its inspection-only `<print>` include is guarded for GCC 13 portability;
serialization code is unchanged. No third-party source is bundled here.

The GitHub Actions workflow runs the core tests and builds Windows packages.
The package is available in the `GD-Bot-Windows` artifact.

## Validation

Run the portable core tests on Linux without installing Geode:

```sh
cmake -S . -B build-tests -DGDBOT_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-tests --parallel 2
ctest --test-dir build-tests --output-on-failure
```

Native-speed tests cover all standard portal labels, custom/unknown values,
speed history, farther positions reached in fewer ticks, same-position deaths
after more ticks, and fallback when positional progress is unavailable.
Random-input tests cover P1/P2 mask ranges, reproducible controller seeds,
exact verification without consuming random draws, fresh retries after death,
completion and tick limits, and continued sampling after all-ones patterns.
Tests also cover exhaustive enumeration for small one- and two-player trees,
collection of all winning paths against an independent traversal, early
completion and verification rewinds, and pruning of dead prefixes. SLC round
trips cover tick 0, simultaneous P1/P2 inputs and final button releases.
File tests check exports and numbering without replacing existing replays.
Input comparison tests cover idle and held tails, changed ticks and players,
missing releases, simultaneous events, nonconsecutive duplicates and difference reports.
Verification tests cover repeated finish signals before reset, a finish on the
last input tick, mismatched and premature finishes, and duplicate completion signals.
Automatic-end tests cover zero-limit searches for both players, exhaustion of
finite terminal trees, and continued execution beyond the previous default limit.
Death-backtracking tests reproduce the example sequence, preserve successful
prefixes, backtrack exhausted child clicks, cycle P2 masks and solve a two-hazard
toy level without changing the exhaustive-mode tests. Completion tests cover
the requested binary successors, all base-2/base-4 patterns of three ticks,
carry exhaustion, preserved prefixes after successor deaths, and revisited completions. Speedhack tests cover live 1×/target transitions without retained acceleration
credit, toggling while paused, hidden-mode locking, fractional rates and maximum
speed. Setting tests cover default/explicit basic growing holds, advanced continuous mode,
one-tick trials outside Wave/Ship/Robot, and the option being ignored without Death
backtracking. The basic tests match the growing-ones example, preserve successful
held prefixes, and check mixed P1/P2 modes. Continuous-control tests
reproduce persistent presses/releases with long prefixes, growing intervals, the variable-length
slope example, portal boundaries, mixed P1/P2 modes, and tick limits. A deterministic
challenge checks that held/released/held intervals can be combined to finish.
Player-availability tests cover P1-only guided sweeps, skipping dormant P2
choices before dual entry, all 64 patterns of a two-single/two-dual-tick tree,
and random generation/replay across dual entry and exit.
Input-history tests cover the 30-tick ring, P1/P2 bit order, search/verification
transitions, repeated-attempt resets, the 30-trial limit and visible-row selection.
Robot tests match the requested timing/duration sequence with either Wave/Ship
option state, retain landed jumps, reject airborne-only takeoff detection,
respect portal boundaries, and exhaust finite duration searches.
Pacing tests cover fractional, 10×, 100× and unlimited rates, invalid values,
and pause/resume without accumulated catch-up work or lost verification inputs.

The Windows build and core tests passed in
[GitHub Actions](https://github.com/FrutilaPatata/GD-Bot-ALLTICKS/actions/runs/51096821808).
The v0.1.0 package was also checked for its manifest and Windows x64 DLL.
**In-game behavior and playback in Silicate still need validation.**

Automatic retries yield to the next frame. Resets and attempt transitions are queued through Geode before the scheduler traverses its targets, rather than rebuilding nodes inside the game-update loop. Stop, a manual reset, a new run or leaving the level cancels old queued work. Pending retries stay paused until Resume.

The initial Start uses a full restart. Subsequent retries use the native normal-mode `resetLevel` route instead of repeatedly clearing full-restart/checkpoint state. The first three resets record read-only scheduler diagnostics in the Geode log, including any active target with an invalid update callback. These diagnostics do not remove callbacks or disable other mods.

Before a forced assisted reset, tracked circle effects have their actions and scheduled callbacks cancelled and their owner/follow pointers cleared. They are then detached and removed from the level's circle registry while retained by a temporary snapshot. This prevents delayed death/transition-circle cleanup from reaching a registry that has already been reset. Circles delegated to another owner are left alone.

### Native death retries and crash context

After death, the bot records the attempt result and lets the existing native death animation issue the next reset. It does not cancel that callback or force an additional reset. Inputs remain suspended until the native reset arrives, and death-effect time runs at the normal engine rate even during accelerated search. If the callback does not arrive within five unpaused seconds, the bot stops with a message instead of forcing another reset. Initial Start, completion and explicit tick limits still use queued resets.

While a bot is active, a small Windows exception observer can save `diagnostics/runtime-crash-PID-TIME.txt` in the mod's save directory for the known invalid scheduler-dispatch failure. It records register addresses and the last observed target class/module without patching code, adding breakpoints, changing registers or suppressing the normal crash handler. It is removed on Stop, quit and level exit. These diagnostics do not monitor ordinary play.

Start is blocked while the player is already dead: Resume, let the native death retry finish, then pause and start the bot. This also prevents Stop followed by Start from competing with an old death callback.
