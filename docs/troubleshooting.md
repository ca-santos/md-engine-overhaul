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
