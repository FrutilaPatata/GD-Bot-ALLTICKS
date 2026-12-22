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
