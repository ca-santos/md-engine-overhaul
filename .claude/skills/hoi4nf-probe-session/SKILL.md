---
name: hoi4nf-probe-session
description: Run the patched game for runtime evidence - log probes, screenshots and key presses through the in-process driver, reading modkit.log - and ask the user for the minimum manual steps. Use when a feature needs to be seen in the real game or a hook must be understood at run time.
---

> Process rule: read `hoi4nf-research-before-test` first. Exhaust the code search, then run one batched test; do not test one guess at a time.

# Probe session

## Setup
- Force the `dev-research` plugin in `local/local.json` (`{"force_active": ["dev-research", ...]}`); it contains logging probes (`phase15_uiprobe`, `phase18_navprobe`) and the in-process driver (`ui_driver`).
- `./hoi4nf build` (if hook lists changed), `./hoi4nf install`, then `./hoi4nf run --yes -- -continuelastsave`.
- A start can hang or crash during load (roughly 1 in 13 loads, also without the mod). Wait until the log shows the plugin lines and the game is in the menu or loaded; relaunch if not. (re-lab's `tools/observer_session.sh` automates the relaunch for the re-lab build.)
- Make sure no other `hoi4` process runs (`pgrep -f hoi4_mod`); a leftover from a test must be killed by PID.

## The driver (plugin `dev-research`, `ui_driver.mm`)
Environment: `MK_UI_CMDS=<cmds file>`, `MK_UI_OUT=<result file>`, `MK_UI_SHOTS=<dir>`. Write a command line into the cmds file and read the result file: `shot <name>` saves a PNG of the game window; key commands inject key presses in process. Mouse clicks do NOT register; keys do. The console opens with the backtick key (keycode 50).

## Probes
A probe hook logs `P26`/`P30` lines: name, call number, arguments, mapmode/view/selection counters, a short backtrace. Keep a cap (first 400 lines). Probes must not change state.

## Reading the log
`build/game/modkit/modkit.log` (append mode; `run` truncates). Use the timestamps to separate the user's actions; `grep -n 'P30'`. The log carries the plugin decisions (`plugin <id>: ACTIVE|inactive`).

## Asking the user for manual steps
Give a short numbered script (what to click, in which order, what to tell you when done). Do all the checks that do not need a human first. After the run, close the game you started (`kill -9 <pid>` if needed) before the next one.

## Safety
Tests of the missile plugin can consume real missiles and change the save; back up `~/Documents/Paradox Interactive/Hearts of Iron IV/save games` (or the active save) first. The console command `ai` turns the AI off and can deadlock a peace conference; use `mk_pc_exit` to leave it.
