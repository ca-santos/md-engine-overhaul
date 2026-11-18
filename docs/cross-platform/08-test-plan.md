# Test plan

## 1. Matrix
| Layer | macOS 1.19.4.2 | Windows 1.19.5.0 (official) | macOS 1.19.5.0 | Linux |
|---|---|---|---|---|
| Unit tests (offline) | yes (existing + resolver goldens) | yes (run on the rig) | when available | later |
| Static verification (`nf-verify`) | yes | yes | yes | later |
| Real-game smoke (start, menu, load save, 10 min) | yes | M4 | when available | later |
| Feature checklists | yes | M5/M6 | later | later |
Each cell records date, build id, and result in `../verification-log.md`.

## 2. Offline tests (`./hoi4nf test`)
- Playset parser (exists).
- Manifest and binding lint: schema, ids unique, every `needs` present in every binding that claims support.
- Grep test: no raw addresses or `mk_slide` in plugin sources.
- Resolver goldens: a set of synthetic code sections with known functions: exact hit, signature hit after a shift, ambiguous signature, string-anchor hit, anchor failing, prologue mismatch. Same vectors run through the library and the CLI.
- Detour tests: tiny executables (toy functions with RIP-relative loads, short prologues, conditional jumps at the start) hooked and checked for correct behaviour and relocation; run on macOS (patched mode where applicable) and Windows (run time).
- Matcher tests: two small synthetic binaries (compiled from the same source with different optimisation flags) with known ground truth: expect the matcher to recover a stated percentage.
- ABI tests: `GameString` layout assertions per ABI; calling convention stubs with test functions taking mixed integer and double arguments.

## 3. Real-game smoke (any platform)
1. Start the game with the engine; log shows `plugins:` decisions, resolver summary, no `NF-E` lines other than expected.
2. Main menu reached; `mk_status` available only after a game starts (console availability varies: record).
3. Load a save; the game state hooks fire; 10 minutes at speed without a crash or hang; no unbounded log growth (log size under 50 MB for the session).
4. Quit normally; the log ends cleanly.
5. Start again with `NF_DEACTIVATE` for each plugin in turn: the game behaves as vanilla (compare a screen or a known value).
Evidence: log excerpt, screenshot where relevant, crash directory if any. Record the game version, engine version, binding file hash.

## 4. Feature checklists (per plugin slice; run on each platform after the slice is enabled)
**peace-safeguard:** `mk_pc_status` in a game without a conference reports none; in a conference (if reproducible) `mk_pc_exit` marks done; no console error.
**missile-system, capacity (phase10):** open the ship design screen for a submarine with a VLS bank and for a destroyer with VLS plus anti-air modules: slot counts equal cells/4 rounded up; no crash; the assignment screen opens; a carrier design with a VLS module keeps the hangar; load log shows `P10 NAir::MISSILE_LAUNCHER_CAPACITY` set to 4.
**interface (phase16, 17):** fleet header shows the aircraft and missile buttons according to ship kinds; clicking opens the Air Wings by Base screen filtered; empty hangar wings hidden, Shift shows them; picker toolbar filters by type and sets quantity; active highlight correct on open and after clicks; wings count text in the base header; Back returns to the fleet selection; Backspace works; closing the screen with the close button clears the history.
**combat (phase12):** in a naval combat with launcher ships: `P20` coverage lines, missiles consumed, retreat when the fleet is outmatched, variants restored at the end (the `P17` restore line), reload scheduled, return-to-port command executed without crash.
**handshake:** `P32` line with the flag id; the flag remains while the plugin runs; the warning event appears when the plugin is not running (needs a week of game time).

## 5. Regression rule
After every phase, run the macOS 1.19.4.2 checklists again (it is the only platform with full coverage today). A phase that regresses macOS is not accepted.

## 6. Evidence rules
Log lines copied with timestamps and the log file path; screenshots saved under `build/shots` and referenced by name; crash directories listed; nothing claimed "works" without one of these. Not-tested items are listed explicitly at the end of each verification entry.

## 7. Test data
A save at the start of the 2000 scenario with a launcher fleet near a hostile fleet makes combat tests repeatable; keep a copy of that save outside the repository (it contains game data) and note its name in the verification log. Back up before tests that consume stockpiles.
