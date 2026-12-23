# GD-Bot — Silicate companion

Explores jump input sequences and exports every verified 0%–100% completion
as an SLC v3 replay. Includes optional file-based integration with
**Silicate 1.1.5 or newer**.

## How to use

1. Open GD-Bot's settings in Geode, or open **GD-Bot → Settings** from the compact button at the lower left of the pause menu.
   Set **Search speed** to `100` for a 100× target, any other multiplier
   (including fractions), or **`0` for maximum PC speed**. The default is `10`.
   **Speedhack** can be toggled live with **F8** (rebind **Toggle speedhack** in
   Settings). Off uses 1×; on uses Search speed. It preserves the current search.
   Enable **Hide level during search** for a black status screen with scrolling
   input history: the last 30 issued ticks per trial, up to 30 retained trials.
   Hidden searches force Speedhack on and lock its checkbox/keybind.
2. Leave **Maximum ticks per attempt** at **0** to detect the finish automatically
   on any level, without setting its length. Positive values add an optional tick limit.
3. Set **Maximum attempts** to `0` for unlimited search attempts.
4. Leave **Export to Silicate** enabled to use Silicate's replay library.
   Enable **Independent player 2 inputs** for classic two-player levels.
   P2 is sampled only while a dual section is active; earlier/later single-player
   sections use P1 only. Coupled duals retain native P1 control.
   Leave **Speedhack audio** enabled to accelerate music and sounds too.
   **Random inputs** is on by default: each tick randomly holds or releases
   jump, and each new attempt samples a fresh sequence. Verification repeats
   the saved inputs exactly before export.
   Turn off Random inputs to use **Death backtracking** and its optional
   **Continuous Wave/Ship backtracking** behavior, or turn off both Random inputs
   and Death backtracking for exhaustive enumeration.
   Settings apply to the next Start, except the live Speedhack toggle.
   For other changes, if already searching, Stop then Start to
   use changed values. Resume keeps the current candidate and configuration.
5. Use **240 TPS** and turn off Silicate's playback, recording and input assists.
6. Enter a classic level in normal mode without a Start Pos, open pause,
   open the small **GD-Bot** launcher at the lower left, and press **Start GD-Bot**.
7. Inputs and exported replays remain at **240 TPS**. At the finish, the bot blocks the end animation,
   restarts from zero and replays the inputs. It exports only after reaching
   the finish again with matching inputs, then keeps searching.
   Press **Esc** to pause and **Resume** to continue the same search.
   Press the separate **Stop GD-Bot** button in pause to stop early. It stays
   paused, cancels pending bot restarts and never starts a new search.
8. After stopping or finishing, open Silicate's replay menu to load an export.

## Input diagnostics

On the black screen, recent trials scroll upward with the newest at the bottom.
Each row shows its run number (`#`), attempt (`A`), search (`S`) or verification
(`V`), zero-based tick (`t`), player mode and last 30 input ticks.
`0` means released; `1` means held. Independent P2 inputs have their own string;
`P2/-` marks a dormant second player before dual entry or after exit.
Hidden searches suppress start, verifying-solution and export-progress toasts.
Previous bot progress notices are cancelled when starting, stopping or leaving
a level; verification continues normally. Old rows leave the visible area as new trials arrive. Up to 30 trials are kept;
the number visible depends on screen size. Resets and verification preserve
previous rows; starting a new search clears them.

## Native speed detection

GD speed portals are detected automatically for each active player. The black
screen separates native **GD speed** (0.5x, 1x, 2x, 3x, 4x) from the bot's
Speedhack rate. History rows show the latest speed, such as `Wave@2x`.
Distinct transitions are logged with their tick and native level percent.
Inputs and exported replays stay at 240 TPS; the game applies portal physics.

In forward classic sections, Death backtracking uses horizontal position to
recognize progress despite changing speeds. Fewer ticks can still mean a
farther prefix; extra ticks at the same obstacle are not progress. Reverse or
sideways sections fall back to tick-based behavior. Gameplay still needs testing.

## Results

With **Random inputs** on, sampling can repeat candidates and does not prove
that all solutions have been explored. Use Stop or Maximum attempts to finish
sampling. P1 states are equally likely; independent P2 states sample all four
combinations. Verified duplicate exports remain skipped.

The descriptions below apply with **Random inputs** off.
**GD-Bot: Done!** means the selected ordered strategy ran out of candidates. Death
backtracking tries a click one tick before death, moves it earlier on failure,
and preserves earlier clicks that survive farther. If no next click works, it
backtracks the previous click. Wave and Ship automatically grow held
intervals even with **Continuous Wave/Ship backtracking** off:
`00000001`, `00000011`, `00000111`, then a successful prefix such as
`00011111000000`. Basic holds end at the old fatal tick; later trials retain
that prefix. Robot handling is automatic, regardless of the Wave/Ship toggle:
first move a one-tick press earlier, then extend its held duration a tick at a
time after takeoff or farther survival. Preserve the jump once landing is
observed and continue searching. Other modes keep one-tick click trials.

With the continuous option on, preserve the full prefix and maintain the new
state beyond the old fatal tick until death or leaving continuous control.
For example, `111111` becomes `111110000000...`; a released prefix becomes
`000000000000111111...`. If shifting the input moves death earlier, keep
moving the transition earlier. Once it reaches a later death,
try releasing before that new death while preserving the held prefix;
later released-state deaths try pressing again. The state before the fatal
tick determines the direction: 0 tries ones, 1 tries zeros. Before moving an
earlier transition, try one opposite-state probe: `0000111111`,
`0000111110`, then `0001111111`, `0011111111`, `0111111111`,
`1111111111` if failures continue at the same collision. A probe that gets
farther stays in the prefix so later transitions can form zigzags. Gamemode transitions
bound trial starts; independent P2 modes are detected separately.
After a completion, the pattern increments
as a binary number (base 4 with independent P2 inputs). A successor that dies
returns to death backtracking while retaining its earlier inputs.
This heuristic does not guarantee all solutions;
disable **Death backtracking** to enumerate every combination.

With **Maximum ticks per attempt = 0**, attempts end at death or the detected
start of the finish animation.
With a positive value, the search also has that tick limit.
Reaching the attempt limit means the search is incomplete.
The completion popup shows the number of exported replays.

Exports are named `Level Name #1.slc`, `Level Name #2.slc`, and so on,
skipping existing files. With Silicate loaded and **Export to Silicate** enabled,
files go directly to its persistent `replays` folder. Otherwise, each search
uses a separate folder inside GD-Bot's save directory. Open the save directory
from GD-Bot's Geode page, or check the log for the full export path.

Each export must differ by at least one recorded input event from every earlier
export in the same search. Extra unchanged tail ticks do not count as a new
input. Duplicates are skipped; new solutions are still repeated for verification.
Open `reports` in GD-Bot's save directory for a text report showing the first
different event between consecutive exports (tick, player and press/release).
Starting a new search resets the duplicate history.

This is an independent companion mod. It uses SLC files and Geode's public
mod directory API; it does not control Silicate's UI or change its settings.

Exhaustive searches can take extremely long. Stopping preserves exports but
does not save the search position. Platformer, practice mode and Start Pos
are unsupported. In-game behavior still needs validation.
An automatic attempt that never dies or reaches the finish can keep running;
use Stop or a positive tick limit in that case.

Speedhack on applies Search speed while searching and verifying; off uses 1×.
F8 toggles the active visible search without resetting it. In hidden mode,
Speedhack stays on and cannot be switched off; pause still suspends processing. Actual speed depends on
hardware performance; bounded CPU batches keep controls responsive. Hidden mode
skips level rendering while keeping the simulation active. Pause preserves the
attempt and verification inputs; Resume does not simulate paused wall time.
**Speedhack audio** applies a fixed speed multiplier to music and sounds,
including pitch, when the audio engine supports it. With speed `0`, audio keeps
its previous rate. The previous audio pitch is restored on pause, Stop,
completion and exit. Pause menus and normal play keep their usual update rate.
