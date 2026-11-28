---
name: hoi4nf-wing-window
description: Map of the missile work on the "Create new Air Wing" window (air_wing_reorganization) and the Air Wings by Base screen for launcher ships - hooks, window fields, gui pieces, what is shared with aircraft windows, and the checks to run before asking the owner to test. Use when touching phase19_wingwin.cc, the ww_* hooks, airwingreorganization.gui or the by-base rows of launcher ships.
---
# Launcher wing window

Read `docs/missile-wing-window-research.md` (sections 3-12) first. Code: `plugins/missile-system/src/phase19_wingwin.cc` (14 hooks `ww_*`), `phase16_ui.cc` (by-base rows: `ui_pools`, `ui_awrow`, `filtered_pools`, Back), `phase10_launcher_capacity.cc` (`comp_slots` filler rows). Gui: `interface/airwingreorganization.gui` of the submod `md-expansion` (mirror in `md-expansion/`), `mk_wingwin.gfx`, `gfx/interface/mk_missile_filter_strip.tga`, loc `MD_air_missile_ui_l_english.yml`.

Rules that cost rounds
1. The window and its hooks are SHARED with aircraft bases. Every hook, every gui element and every gate must say what it does when the window is not a launcher window (`launcher_win`, `gate_wanted`). Test or reason about the aircraft window before every run request.
2. The submod `.gui` starts from the Millennium Dawn file (`Millennium-Dawn/interface/`), never from the game's. Diff before copying.
3. Hiding a container does not hide its children. Hide every icon/text of my bars (`bars_visibility`), on every update (`ww_upd`).
4. `*builder` is the window (card builders). Windows are tracked in `g_wb` (window -> base); the engine opens two at a time; never keep one global.
5. A name lookup that finds nothing returns a shared fallback; use `find_in` (compares with an impossible name).
6. Counts: missiles = sum of `wing+0x74`; right entries of single-variant wings use it. Capacity: engine formula `free = base+0x78 - D*wings + sum(wing size)`.
7. Filler rows come from `FUN_101c099e0` (`FUN_1009e99a0(base) - rows`); `comp_slots` returns 0 for that caller.
8. Priority buttons: array at `*(window+0xde0)`; hide the elements.

Before asking the owner to test
- `./hoi4nf check`, `gui_check.py`, install, confirm the dylib is newer than the source, read `modkit.log` (hook counts, `P29` lines) and `error.log`.
- Bisect tools when a symptom survives: remove the submod gui (move it away) with hooks on; `MK_WW=off` (hooks pass through); `MK_WW=log`.
- Ask for the exact symptom with a multiple choice question rather than guessing.
- Restart only after the owner's "pode"; back up the autosave to `~/nf_save_backup/` first.

Log lines: `P29 window open/opened`, `P29 bars` (flags of my elements), `P29 existing wing`, `P29 filter bar click`, `P29 blocked`, `P29 quantity click`, `P29 group totals`, `P31 back`.
