# GD-Bot — Silicate companion

Explores jump input sequences and exports every verified 0%–100% completion
as an SLC v3 replay. Includes optional file-based integration with
**Silicate 1.1.5 or newer**.

## How to use

1. Open GD-Bot's settings in Geode.
2. Leave **Maximum ticks per attempt** at **0** to detect the finish automatically
   on any level, without setting its length. Positive values add an optional tick limit.
3. Set **Maximum attempts** to `0` for unlimited search attempts.
4. Leave **Export to Silicate** enabled to use Silicate's replay library.
   Enable **Independent player 2 inputs** for classic two-player levels.
   Leave **Speedhack audio** enabled to accelerate music and sounds too.
   **Death backtracking** is the default search strategy; turn it off for exhaustive enumeration.
5. Use **240 TPS** and turn off Silicate's playback, recording and input assists.
6. Enter a classic level in normal mode without a Start Pos, open pause,
   and press **Start GD-Bot**.
7. The search runs at **10× visual speed**, while inputs and exported replays
   remain at **240 TPS**. At the finish, the bot blocks the end animation,
   restarts from zero and replays the inputs. It exports only after reaching
   the finish again with matching inputs, then keeps searching.
   Press the separate **Stop GD-Bot** button in pause to stop early. It stays
   paused, cancels pending bot restarts and never starts a new search.
8. After stopping or finishing, open Silicate's replay menu to load an export.

## Results

**GD-Bot: Done!** means the selected strategy ran out of candidates. Death
backtracking tries a click one tick before death, moves it earlier on failure,
and preserves earlier clicks that survive farther. If no next click works, it
backtracks the previous click. This heuristic does not guarantee all solutions;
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

10× speed applies only while searching and verifying. Actual speed depends on
hardware performance. **Speedhack audio** also accelerates music and sounds,
including their pitch. Its previous audio rate is restored on pause, Stop,
completion and exit. Pause menus and normal play use their usual update rate.
