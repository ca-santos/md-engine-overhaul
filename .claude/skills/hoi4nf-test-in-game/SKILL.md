---
name: hoi4nf-test-in-game
description: How to test the native plugins in the running game without bothering the owner and without restarting: launch loop, injector, driver commands (time, speed, screenshots, clicks), switching saves, reading logs. Use before asking the owner to test anything.
---
# Test in the game yourself

**Before any run read `hoi4nf-research-before-test`:** search the code exhaustively first, then run ONE test that covers every plausible cause (a run costs 4 to 5 minutes). Never use the UI driver while the owner is using the computer (it takes the mouse); use the injector, the log and `screencapture -l <window id>` (`plugins/amphibious-ops/dev/labs/amph_lab11.sh`).

Owner preference: do not ask for repeated tests. Reproduce, verify in logs, report per item what was tested.

## Start the game (handles the intermittent load crash)
Loop: kill any `hoi4` (`kill -9 $(pgrep -x hoi4)`), truncate nothing by hand (`./hoi4nf run --yes -- -continuelastsave` does it), start with the driver env (`MK_UI_CMDS`, `MK_UI_OUT`, `MK_UI_SHOTS` under `build/`), watch `crashes/` for a new folder within 150 s, retry up to 5 times. The scratch script of the last session did exactly this; recreate it when needed. Wait with a background task and a monitor on a unique marker, never `sleep` chains; after `./hoi4nf build` remove `build/install.out` first (a stale `FINISHED` line fooled the wait).

## Driver (append lines to `build/cmds.txt`, read `build/out.txt`)
`front`, `wait N`, `key <mac keycode> [char]` (space = 49 unpauses/pauses, `=` = 24 speeds up, F9 = 101, backtick = 50 but typing into the console did not work), `click x y`, `move x y` (use `move` before `click`), `shot name` (-> `build/shots/name.png`). Clicks worked for the map-mode list arrow, the Launch button and the news popup; they only hovered on some panels. Close "Local News" popups first.

## Injector (no restart): `./hoi4nf inject tools/inject/<snippet>.cc`
Output lines start with `INJ`. Examples: `shiptypes.cc`, `portcheck.cc` (fleet province and owner per ship), `missionid.cc` (fleet mission/activity), `drain.cc` / `drainnamed.cc` / `emptyone.cc` (remove missiles), `autoraid.cc` (create a raid with the selected type and target), `fleetdump.cc`, `destscan.cc`. Details in the skill `hoi4nf-inject`. A hook body change needs install and a restart; the injector only runs new code once.

## Useful state dumps
`touch /private/tmp/nf_mag_dump` logs `MAG` lines (ships, wings, missiles per variant, slots). The plugin writes `P5x` lines to `build/game/modkit/modkit.log`.

## Time
Raid preparation, trips and reloads need game time: unpause with the space key, speed with `=`. 40 to 150 s of real time at speed 5 covered a trip to port. Compare positions with `portcheck.cc` before and after.

## Other saves
`-continuelastsave` reads `~/Documents/Paradox Interactive/Hearts of Iron IV/continue_game.json` (`filename`). To test another save: copy it into `save games/` as `zz_*.hoi4`, back up `continue_game.json`, point `filename` to the copy, run, then restore the json and delete the copy. Never leave the owner's saves or `continue_game.json` changed.

## Crash or freeze
Newest folder in `.../crashes/` has `exception.txt`; a frozen process: `sample <pid> 3 -file /tmp/x.txt` and read the main thread.

## Where the tests live (owner decision 2026-11-23)
Lab scripts and injector snippets are not temporary: they stay in `plugins/<plugin>/dev/labs` and `dev/inject` and are extended by the next feature (see `plugins/amphibious-ops/dev/README.md`). Add your probe there instead of creating a throw-away file; do not delete old labs.

## Before and after a run (2026-11-26)
Read `Documents/Paradox Interactive/Hearts of Iron IV/logs/error.log` of the last start: it lists every `.gui` and `.yml` parse error of the mod (the cause of invisible widgets and missing localisation). Restart the game only when the owner says so each time, after the static checks (`docs/division-designer-panel.md`). Window capture (`screencapture -l <id>`) of the game window only; it can fail while the window is not on screen.

## Learned 2026-11-26
- Before a run and after a start: `ls build/game/modkit` must show `plugins`, `mods`, `modkit.log`; another session or the owner running `./hoi4nf build` recreates the folder (log lost, or the game starts without plugins). After a `build` run `install`. Ask that nobody builds during a test.
- A paused game proves nothing about time: log `mk::hours()`, unpause with `tools/inject/unpause.mm` (space key to the game window, no mouse), pause again at the end.
- Wait for `a game was loaded` in the log before injecting; do not load another save in the same run when a crash is being investigated.

## Restart loop and AI tests (2026-11-26)
- Start: record the number of folders in `~/Documents/Paradox Interactive/Hearts of Iron IV/crashes`, `kill -9` the old game, `(nohup ./hoi4nf run --yes -- -continuelastsave > build/run_ai.out 2>&1 &)`, then a Monitor loop that waits for `CONFERENCE WINDOW OPENED` in `build/game/modkit/modkit.log` (the save is loaded). Wait about 20 s before testing for the process: a loop that checks `pgrep -x hoi4` at once reports a false "GAME DIED".
- `continue_game.json` points at `autosave.hoi4`, which the game overwrites; the next start may load a later autosave than the one you tested with. Take a baseline with the probe right after the load.
- Time: `./hoi4nf inject tools/inject/unpause.mm` toggles pause (space) and speed 5; no mouse. A probe that logs `mk::hours()` tells whether the game ran.
- AI tests: read-only probes `plugins/missile-system/dev/inject/aiscan.cc` and `aiprod.cc`; a forced war with `dev/mod/zz_mk_dbg_war.txt` and `dev/inject/setflag.cc` (back up the autosave, remove the debug script afterwards). See the skill `hoi4nf-missile-ai`.
- Autonomous multi-year / Era-compressed spectator runs: use the `spectator-lab` plugin (`plugins/spectator-lab/dev/labs/`), skill `hoi4nf-spectator-lab`, and `docs/spectator-testing.md` (`-start_tag=LUX -start_speed=5` + `observe.cc` `0x10015b3f0`, precompiled dylibs, 14-day flag re-arming, crash auto-restart, save backup/restore).
