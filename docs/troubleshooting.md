# Troubleshooting: errors met while building the missile plugin, and how they were solved

Format: symptom -> cause (evidence) -> fix. Newest groups first. All of them happened for real (2026-11-17 and 2026-11-18). General game and tool problems are also in `operations.md`.

## A. Crashes and hangs
| Symptom | Cause | Fix |
|---|---|---|
| Game window frozen, process alive, driver does not answer (looked like a crash, no crash folder) | **Deadlock**: a hook called the original function while holding a `std::mutex`; the original re-enters another hook that takes the same mutex. `sample <pid> 3` showed the main thread in `std::mutex::lock` inside the same hook chain. | Never call `mkhook_orig_*` while holding a lock: decide under the lock, release, then call. Rule in the skill `hoi4nf-hook-safety`. Also fixed in `raid_launch`. |
| `SIGSEGV` at null (0x0) called from the game, right after an injected call | Called `CNavalMissionMoveCommand` (`FUN_100879030`) with mission id 0: `FUN_101280470(null)`. | Do not invent ids for game commands; read what the UI passes. |
| `malloc_zone_error` / abort in `mkhook_ui_pools` on a worker thread | The ring of buffers of `filtered_pools` (phase16) freed and reused without a lock; two threads freed the same block. Showed up when many ships changed fleet while the UI refreshed. | Mutex around the ring (`g_ring_mx`). |
| Crash 13:28 after Confirm in the salvo panel (`FUN_101538a90` -> null call) | The panel called `FUN_1014e7740` (auto-selects the first origin and resets the manager, clearing unit and target) and then `FUN_1014e7aa0` again: the pending raid got a null unit, the success chance was computed on it. | Store the unit in `mgr+0x80`, set step 2, call `FUN_1014e7aa0` once (see `missile-raids.md` section 3). |
| SIGSEGV on an AI worker thread, game date 2002-08-26 (crash 2026-11-19 00:01): the engine assertion `SubUnitDef` in `FUN_1009f7570` (an equipment variant that no sub-unit definition accepts); cause not found | Not solved. The plugin `crash-watch` now logs the assertion, the variant archetype key and a backtrace to `Documents/Paradox Interactive/Hearts of Iron IV/logs/crash_watch.log` | Read that file after the next crash; map addresses with `re-lab/scripts/DecompAt.java`. |
| Crash 1 in about 13 loads (also unmodded) | Game issue, unsolved. | Retry; `launch.sh` style loops relaunch (see the skill `hoi4nf-test-in-game`). |
| Crash when a combat ended while a ship was dying (older) | Flipping a base kind in place left a stale entry in the country's launcher list. | Disabled (`MK_CARRIER_REPAIR=unsafe` only). |

## B. Wrong results that cost many test rounds
| Symptom | Cause | Fix |
|---|---|---|
| Raid shows "No unit fulfills the requirements: x50" although the fleet holds 160+ missiles | Requirement is tested per wing (4 missiles). Lowering the numbers (10, 4) was the wrong fix. | Pool the ships (hook `raid_amt`, see `missile-raids.md`). |
| The pooled hook never fired | Composition is `wing + 0x1c8`, not `0x1b8` (agent guess); log "composition inside a launcher-ship wing: offset 0x1c8" found it. | Log the offset empirically before trusting an inferred layout. |
| Raid stays "No unit fulfills" for minutes after the fix, or after loading a save | Status cache of the raid window re-evaluates a few raid types per tick; it kept the result computed at load, when the snapshot was empty. | Invalidate it (`cache+0x132 = 1`) when the inventory changes (hook `cache_update`). |
| Confirm says "none of the 0 eligible units" | Same stale cache, the unit list was empty. | Same. |
| Raid canceled during preparation (`raid_canceled_no_unit`) | The requirement is re-tested every raid tick; the missiles were consumed by naval combat meanwhile (pool fell from 480 to 28). | Reserve the missiles at creation and satisfy the requirement of a reserved raid by definition. |
| Raid canceled, log shows "requirement 0" while source, target and unit are valid | See the previous row. The checks are `FUN_1015399f0` sub-calls; log them one by one. | Same. |
| Raid created from the panel is canceled 2 to 5 s later (`raid_canceled_no_unit`, `P53 raid invalid ... requirement 0`, all other sub-checks 1) | Confirmed 2026-11-26 (`divisions_cruise_missile_strike`): the fake composition for a reserved raid used `g_last` (the last variant any pooled call saw), which after a restart was a variant of another archetype group than the one the raid type asks for. The log line `P53 reserved requirement` showed new method 1, old method 0. | `raid_amt` builds the fake composition from the variants really reserved (`g_resv[..].takes`); the old fake is only the fallback. The `raid_valid` diagnostic now fires for any raid with a reservation (it used to need `g_pending.valid`, which is cleared at creation). |
| Game crashes about 5 s after loading a save, `P60 SIGNAL 11`, rip in `FUN_101277ac0` (country by id) | Inferred 2026-11-26: that function indexes a table with the id and has no bounds check; `ship_in_port` passed `province+0x188` read through a stale fleet pointer right after a load. | `ship_in_port` rejects owner ids outside 1..4095. Not proven that this was the only caller. |
| After a start `modkit.log` is missing, or the game runs without plugins | A `./hoi4nf build` (another session or the owner) recreated `build/game/modkit` while the game started; `install` was not run after it. | Kill the game, `./hoi4nf install`, check `ls build/game/modkit` and the load lines in the log, start again; nobody builds during a test. |
| Success chance of a raid is far lower after creation than in the setup window (75% -> 11%, seen once, not reproduced) | Not found. Ruled out: the salvo key (`P57 slot11` found it, ratio 1.50). Not ruled out: a target-based factor changing when the raid becomes an instance. | If it comes back, do not touch the panel; run `plugins/missile-system/dev/inject/raidchance.cc` on the live raid (pointer from the `P51 raid ... created` line in `/private/tmp/nf_raid`). |
| The salvo panel disappears after some raids and the old wing list returns | The panel was shown only when the model found missiles in the best region; after the missiles were used it failed. | Always show the panel for ship raids ("No missiles available"). |
| Ship rows duplicated in the panel (each ship twice), toggling one ship made others vanish, scroll arrows looked broken | `after_refresh` called `build_model` a second time into the already filled model, which appended every ship again; the first click rebuilt a clean model (half the rows) | Single build; ships also deduplicated by pointer. Only visible after the panel got more than 4 rows. |
| Panel elements not found / nothing happens | The submod GUI file is not loaded, or the names do not match. | Check `find_btn(win, "mk_rp_ok")`; the plugin does nothing without the file. |
| Rocket picker adds a wing and it disappears | Wing capacity reported as 0 (see logistics). | Capacity only changed for the supply callers. |
| A new wing shows 1/4 | Capacity 1 trick. | Same. |
| "Deploying from stockpile" flickers, missiles enter and leave | The revert guard. | Replaced by the capacity approach. |
| Ship ordered to port does nothing | Port finder returns no port for undamaged ships; a manual move order is overridden by the naval mission; see logistics section 6. | Use the repair pipeline with the hooks of logistics section 5. |
| The ship goes to port and comes back at once | The repair activity ends when no ship is damaged; the strength was restored right after the detach. | `repair_tick` keeps it going. |
| Ships sent to port again and again every few seconds | Hysteresis expressed in game hours while the game ran at speed 5; the "idle" detection was unreliable. | Trip state (`g_trip`) instead of timers. |

## C. Script and data errors
| Error text | Fix |
|---|---|
| `Unexpected token: modifier, near line N` in a raid file | `modifier = {}` belongs to `ai_will_do`, not `success_levels`. |
| Raid text shows the key | Add `raid_type_<id>` and `raid_type_<id>_desc` (English, UTF-8 with BOM). |
| Script effect uses a flag with a value | `has_global_flag = { flag = X value > N }`; the token must be mentioned by a script or the native `FUN_102c02480` returns 0 and the flag cannot be set. |

## D. Build and tooling
| Symptom | Cause | Fix |
|---|---|---|
| `error: reference to 'g_mx' is ambiguous` | A header included into `phase12_combat_probe.cc` used a name that the .cc already has. | Prefix names of header globals (`g_rmx`). |
| `use of undeclared identifier 'set_flag_value'` / similar | Used before its definition in a header. | Forward declare (`static inline ...;`). |
| Editor shows `mk_sdk.h not found`, `mk_slide undeclared` | The language server does not know the include path or the `MK_HOOK` macros. | Ignore; trust `./hoi4nf install`. |
| `ERROR: nothing built: run ./hoi4nf build` right after a build | The launch ran while the background `build` was still deleting and recreating `build/`; a stale `FINISHED` line in `install.out` fooled the wait. | `rm build/install.out` before starting the build and wait for a unique marker (`FINISHED_$$`). |
| `hooks.tsv: No such file` when appending from a script in `src/` | Wrong relative path (`../hooks.tsv`). | Check the append worked (`tail hooks.tsv`) before building. |
| Hook list changed but the hook never runs | Needs `./hoi4nf build` (patches the executable copy), not only `install`. | Build, then install. |
| A hook name already used | One replacement per function across plugins: `./hoi4nf check`. | Remove the probe hook (the research probes were removed from `dev-research` when the real hook took the address). |
| `./hoi4nf inject` "snippet does not compile" | A snippet needs `#include "nf_inject.h"` (and `<set>` if it uses `std::set`); headers keep their own empty state inside the snippet. | See `tools/inject/`. `hello.cc` no longer compiles since `SalvoKey` moved; use `shiptypes.cc` as the template. |

## E. Test environment
| Symptom | Fix |
|---|---|
| `pkill -x hoi4` does not stop the patched app | `kill -9 $(pgrep -x hoi4)`. |
| Typing a console command opens map hotkeys | The console did not have focus; use the injector or a trigger file instead of typing. |
| Driver clicks only hover | Some panels ignore them (raid category crosshair, map mode list); F9 and the Launch button worked with `move` then `click`. Dismiss news event popups first (they block input). |
| `-continuelastsave` loads the same save | The game reads `continue_game.json` (`filename`), not file times. To test another save: copy it into `save games/`, back up and edit `continue_game.json`, run, then restore both and delete the copy. |
| Log budgets hide events | `static int budget` counters stop logging after N lines while the code keeps acting; look at the effect (counts, provinces), or raise the budget, before concluding that nothing happens. |
| Interleaved log lines | Several threads call `mk_log`; grep for the tag and use `sort | uniq -c`. |
| The game advanced in time during tests | Autosaves moved to April 2000; keep original saves (`re-lab/modkit/saves_backup/original`). |

## Crash: toast (notification) built inside the command funnel (2026-11-22)
Symptom: SIGSEGV in the same second as `[amph] command dropped: token 0x303e`, the line `notification shown` never logged. Cause: `amph_notify_text` called `FUN_10225ddd0` (CLegacyMessagePopUpNotification into the handler at hud+0x490) directly from the hook on `FUN_10284d480`, i.e. in the middle of a UI click dispatch. Fix: hooks only queue the text, the idle poll (`mk_amph_poll`) shows it (the path that was exercised by the lab). Rule: do not build or add UI objects from inside a command hook; queue and do it from the main loop.

## Crash: tooltip owner on Division Designer buttons (2026-11-25)
Symptom: SIGSEGV with PC 0 about 100 s after start (load of the test save), return address `0x101cbe3a8` (designer view method that selects a template, call to `0x1005e3e10`), no plugin frame. Evidence (Confirmed, bisect `plugins/amphibious-ops/dev/labs/amph_lab_meu_bisect.sh`, env `NF_MEU_DBG`): with the modified `divisiondesignerview.gui` it crashed when `nf::shared::bind_button(..., with_tooltip_owner=true)` was called on the new buttons (owner = the designer view, `vfn 0x240`); it did not crash with find-only (mode 1) or with the click listener only (mode 2). Fix: bind the click listener only; the view's tooltip hook (`amph_des_tooltip`) therefore receives no hover for these buttons until another tooltip route is found. Also: `set_text` (0x1029624a0) is for text boxes only; on a button it calls a null vtable slot (SIGSEGV at 0x178). Labels are separate `instantTextBoxType` widgets next to the button.
Root cause and fix (Confirmed by decompilation, 2026-11-26): the owner passed to `vfn 0x240` was the view itself. The designer's tooltip handler is the interface at `view + 0x38`: setup (`0x101cbe740`) registers it on the root container with `vfn 0x248(root, view + 0x38)`, and the thunk `0x101cb3cb0` of that interface calls the tooltip function `0x101caf7d0` with `this - 0x38`. With the view pointer the engine called another vfn of the view (same pattern as the chips: `item + 0x18`, see `docs/amphibious-engine-notes.md`). Register dynamic tooltips with `vfn 0x240(widget, view + 0x38)` on the widget (button, icon or text box; `des_reg_tip` in `meu_designer_ui.inc`), keep the click listener separate (`bind_button(..., false)`), and give the widget no `pdx_tooltip`. The hook receives the hovered widget; match it by its name (`vfn 0xa8` of the widget returns the name string). Not yet verified in the running game (owner to confirm).
Lab note: wait for a marker of the current run (delete `modkit.log` before launching); `P25 idle hook tick 1` no longer exists in a playset that does not log it.

## Division Designer readout frozen on the first template (2026-11-25)
Symptom: the MEU panel kept the data of the template shown when the window opened. Causes (Confirmed by disassembly): (1) the template list click runs `0x101cbe370`, which does not call the full refresh `0x101cb3cc0`; (2) `des_active_tpl_data` returned `wrapper+0x10` whenever `view+0x2738` was non-zero, but that field is a pointer to the selected/hovered item, not a dirty flag, and `wrapper+0x10` is not a template. The game's own refresh always reads the template through `0x1005e7b50(view+0x2410)` = `*(wrapper+8)`. Fix: use that accessor only; hook the select function (`amph_des_select`); and `des_poll` (idle poll, every 0.15 s) re-reads the template of each bound view and refreshes when its name, owner or slot ids change, so any path (select, edit, duplicate, reset) is covered. The poll drops a view whose vtable changed.

## Buttons with no size / invisible, role names in capitals (2026-11-26)
- **Button size:** `buttonType` and `editBoxType` read `size = { x = .. y = .. }`. A `size = { width = .. height = .. }` block there is logged as `Malformed token: height, near line N` in `Documents/.../logs/error.log` and the size is ignored (the equipment button and the role cards were invisible or the wrong size). Containers, dropdowns and grids use `{ width height }`. The editor generator now writes `{ x y }` for buttons (`core/generator.ts`, test `tests/sizes.test.ts`). The raid panel of the submod still carries `{ width height }` on 52 buttons from older exports; it was left as it is (regenerate it from the editor to fix, and check the look).
- **Localisation:** a string with a real line break (`MK_AMPH_TT_DISEMBARK` in `mk_amph_l_english.yml`) made the parser stop ("Expected colon(:) at line 13"); every key after it was missing, so `loc_or` returned its fallback (role names in capitals, no colour codes). Keep one string per line, use `\n`. Check `error.log` after a start.
- **Disabled look:** `vfn 0x2a8` on a button sets the disabled state (field `+0x9c` = 3) and `0x2a0` enables it (decompiled); a sprite with one frame has no disabled picture, so the plugin also tints the child icons (`set_widget_color`, works on buttons and icons) and greys texts with `§g` (`MK_AMPH_GRAY`).
- **Before asking for a run:** `error.log` of the last start lists every `.gui`/`.yml` parse problem of the mod; read it first.

## Roles on templates nobody set; probe crash; equipment click (2026-11-26)
- **Roles by name:** roles keyed by owner:name were shown on every template with that name, and the template-update hook copied the roles shown in the designer onto whatever template the game updated. Fix: key by the engine handle (`object+0x8`), no name fallback, hooks removed (`division-designer-panel.md`).
- **Probe crash:** an injector snippet that walked the engine object registry with plain `memcpy` crashed the game (SIGSEGV, PC 0). Injector snippets must read every pointer through `mag::rd` (safe read) and never call through a pointer they have not validated; the owner loses the running game.
- **Dropdown opens while "disabled":** the dropdown locked byte (`dd+0x95b`) is what stops Toggle; disabling the expand button is not enough.
- **Equipment button not clickable by mouse** (three constructions, same spot): the game binds the right handler (checked: wrapper at `view+0x1b30` holds the button, running `0x101cc9080` opens the view), the mouse click did not arrive. Working solution: a clickable icon with its own listener (`bind_widget`). Cause not found.

## Crash: deploy command posted with the base key instead of the base object (2026-11-26)
Symptom: SIGBUS in `FUN_100201e60` (`CDeployAirWingCommand` constructor, `rip 0x100201eca`) right after an injector snippet posted a command; the fault address was the base key plus 8 (`0x6b0000003b` for key `0x6b00000033`). Cause: the 4th argument is the pointer of the base object, the constructor reads `[arg + 8]` (its reference key); a decompile line such as `*(undefined8 *)(item + 0x68)` looked like a by-value key. Fix: pass the base pointer (`dev/inject/aicreate.cc`, `src/mk_aiwings.h`). Rule: before posting a game command from native code, decompile its constructor and check what each argument is dereferenced as.

## "GAME DIED" while the game is still starting (2026-11-26)
A wait loop that tests `pgrep -x hoi4` right after `./hoi4nf run` can see no process yet (the script backs up logs first). Wait about 20 seconds, then test, and treat the crash folder (`crashes/` count) as the real signal.

## A symbol of a plugin is not found with `dlsym(RTLD_DEFAULT, ...)` (2026-11-26)
Plugin dylibs are loaded with local visibility. In an injector snippet use `dlopen("<build>/game/modkit/plugins/<plugin>/<file>.dylib", RTLD_NOLOAD | RTLD_LAZY)` and `dlsym` on that handle (`dev/inject/aiw_switch.cc`).

## Launcher wing window and aircraft window (2026-11-27)
| Symptom | Cause | Fix |
|---|---|---|
| Aircraft "Create new Air Wing" window shows extra grey missile filter icons, filters wrap to two rows, priority icons over the right filter | The submod `airwingreorganization.gui` was copied from the vanilla game, not from MD (MD: filter strip 740 wide, 9 slots, prio container x=750); and my added bars were hidden by hiding their container, which does not hide the children | Rebuild the gui from the MD file plus the additions; hide every icon and text of the bars one by one on every `FUN_101c2ca40` update (`bars_visibility`) |
| Missile window: nothing can be added, right list empty | `builder_window` read `**builder`; the gate for missile types was opened only for a window it could find, so it stayed closed | `*builder` is the window; accept both readings and fall back to the window being opened |
| Rows "Select a rocket" under a launcher ship in Air Wings by Base | `FUN_101c099e0` appends `FUN_1009e99a0(base) - rows` empty rows for kind 1 bases; filtering the pools does not remove them | Hook `comp_slots` returns 0 when the return address is inside `FUN_101c099e0` (1706 bytes) and the base is kind 1 |
| Row says 51 missiles, creation window says 45 | Row used `wing+0x74`, window used the equipment map amounts | Right entries of single-variant wings use `wing+0x74` |
| Priority icons still visible in the launcher window | Hid the container by name and the `FUN_101bed780` call by hook; the buttons are in the array at `*(window+0xde0)` | Hide each element of that array on every update |
| Name lookup returns a non-null pointer for a widget that is not in the gui | The engine returns a shared fallback object | Compare with the answer for an impossible name (`find_in`) |
| Crash on x5 click | Used the last opened window while the engine opens two | Resolve the window from `card+0x28` and keep a map window -> base |

## Salvo panel: invisible or black widgets, `Unexpected token: 24`, missing icons (2026-11-27)
- `Unexpected token: 24` near a `dropDownBoxType`: its `size` must be `{ width height }` (buttons: `{ x y }`). `Malformed token: height` near a `buttonType` is the opposite mistake.
- Black rectangle on a button: sprite `GFX_tiled_window_thin_border`; use `GFX_mini_tooltip`.
- Panel shows the old layout: the game loads `md-expansion/`; copy the files there and restart.
- Reverse-sort button does nothing: the `_alt` element is an `iconType`; it must be a `buttonType`.
- Ship row without icon: the hull id read failed (use design = `*(*(ship+0x60))`) or the sprite `GFX_<hull id>_medium` does not exist for that hull.
- Plane row with a wrong picture: the picture is `variant+0x440`; `GFX_mkpl_*` sprites come from `tools/gen_plane_icon_sprites.py`.
- Injected snippet says "no raid manager": the raid window is not open.
- `modkit.log` empty or missing after `install` with the game running: restart the game.
