# GD-Bot — Silicate companion

Explores click sequences and exports every verified 0%–100% completion as an
SLC v3 replay. Includes optional integration with **Silicate 1.1.5 or newer**.

With **Export to Silicate** enabled, a loaded Silicate installation receives
the replays directly in its persistent `replays` folder. Files are named
`Level Name #1.slc`, `Level Name #2.slc`, and so on, skipping existing files.
Without Silicate, exports go to GD-Bot's own save folder.

Before starting, turn off Silicate's playback, recording and input assists.
Use 240 TPS. Start the search with **Start GD-Bot** in the pause menu, then
load the exported files from Silicate's replay menu after stopping the search.

This is an independent companion mod. It does not add controls to Silicate's
own UI or change its settings. The integration uses SLC files and Geode's
public mod directory API.

All combinations are explored within **Maximum ticks per attempt**; set
**Maximum attempts** to `0` to remove the attempt limit. Exhaustive searches
can take extremely long. **Done!** means the configured search horizon was
exhausted. Gameplay integration still needs validation inside Geometry Dash.
