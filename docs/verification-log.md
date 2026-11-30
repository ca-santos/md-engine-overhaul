# Verification log

## 2026-11-17: step 1
Tested on the real game (macOS, Rosetta), build UUID C9EFC934-BD4F-38E6-A3B7-366D79A1BD67:
- `./hoi4nf test`: playset parser unit test passes (enabled mods, names, stems, missing descriptor, missing file, CSV helper); loader compiles; 3 plugins valid; no hook conflicts (58 hooks: 1 core + 45 `missile-system` + 3 `peace-safeguard` + 9 `dev-research`).
- `./hoi4nf build`: patched copy verified (differs from the original only in the header and 58 hooks), original sha256 unchanged, mirror complete.
- Real starts (game reaches the main menu; the log was read from the loader):
  - A: real playset, nothing forced: `dev-research` inactive (manual), `missile-system` inactive (required mod not enabled), `peace-safeguard` ACTIVE.
  - B: fake playset with the submod name enabled (`NF_USERDIR`): `missile-system` ACTIVE ("all required mods enabled").
  - C: B plus `NF_DEACTIVATE=missile-system`: inactive ("disabled by NF_DEACTIVATE").
  - D: `NF_ACTIVATE=dev-research`: ACTIVE; `missile-system` still inactive.
  - E (first start): forced by `local/local.json`: `dev-research` and `missile-system` ACTIVE, hooks bound and logged (`hook <name> -> plugin <id>/<file>.dylib`), no loader FATAL; only the first part of the log was read in detail.
- Not tested in this step: loading a saved game and playing with the plugins active in the new build (the plugin code is a copy of the re-lab code that was validated in play); an inactive `missile-system` during a real game session (only the start was observed); other game builds, other operating systems.

## 2026-11-17: step 2
- Save game loaded (`-continuelastsave`) with the new build and the plugins active: the map and UI rendered, no `FATAL`/`ERROR` in `modkit.log`, `P10 NAir::MISSILE_LAUNCHER_CAPACITY 10 -> 4`, idle hook running, 0 loader errors. A second and third load also worked after the changes below.
- Self-test: first version required the define storage to be 1..4096; at load time it holds 0, so the loader DISABLED `missile-system` (log: `SELF-TEST FAILED ... DISABLED by a failed self-test`, hooks stayed original, game started). This proved the disable path by accident. Fixed (accepts 0..4096), then `self-test ok in phase10_launcher_capacity.dylib`.
- Handshake: first attempt crashed the game (SIGSEGV inside `FUN_102c02480`, called with a `std::string*`; the function takes a (pointer, length) view; crash report `crashes/hoi4_20261117_162735`). After the fix: `P32 handshake: global flag mk_native_missile_vls_active (id 111650) set for 3 game days`, with temporary copies of the three submod handshake files in the Millennium Dawn tree (removed afterwards).
- `mk_status` typed in the real console printed the three plugins with ACTIVE, dylib and hook counts (screenshot `build/shots/status1.png`: dev-research 3 dylibs 9 hooks, missile-system 6 dylibs 45 hooks, peace-safeguard 1 dylib 3 hooks).
- A blind attempt to type `list_flags global` while the console was not focused sent letters to the map as hotkeys (no harm seen); do not type without checking focus.
- Not verified: the warning event firing; `has_global_flag` reading the native value; submod loaded through the launcher; playing a naval combat with the new build.

## Earlier validation of the missile plugin (re-lab, same code)
See `docs/missile-system.md` section 11.

## 2026-11-18 raids and ship logistics (runtime evidence)
| Claim | Evidence | Where |
|---|---|---|
| Pooled requirement makes the raid selectable | tooltip changed from "No unit fulfills ... x50" to available; log `P50 raid requirement met by the pool` (300+ lines), `pooled call ... -> 1` | `missile-raids.md` |
| Composition of a wing is `wing+0x1c8` | log `composition inside a launcher-ship wing ... offset=0x1c8` | same |
| Panel Confirm creates a raid; success 58% at 50 and 65% at 100 missiles | screenshots of the instance window | same |
| Reservation: 50 missiles taken at creation, raid prepared 18 days, launched, outcome 3 (success) | `P51 raid ... created from the panel: 50 missiles reserved`, `P51 raid launch: its missiles were reserved`, `P53 raid end ... outcome 3 state 4`; screenshot "Raid Ready to Launch" | same |
| Naval combat drained the pool (480 -> 28) during preparation | `P12 obj-new` lines and pool counts in `P53 requirement check of an ASSIGNED wing` | `troubleshooting.md` |
| No resupply at sea, empty slot stays 0/4, wing not dropped | injector: wing emptied at sea, 20 s of game time, ship kept its slots with 0 missiles (capacity 0 for everybody made the wing vanish) | `missile-ship-logistics.md` |
| Reload trip alone from a big fleet | Nitze drained in a 23-ship fleet: fleet kept 22 ships, Nitze alone with activity 1; `P55 fleet ...: 1 of 23 ship(s) must reload`; `P55 ship ... is full again: reload trip finished` | same |
| Ship reaches a friendly port and reloads | Porter province 8266 (owner 0) -> 12140 (owner 133), missiles 0 -> 4 | same |
| Deadlock fix | `sample` of the frozen process showed `std::mutex::lock` inside `mkhook_fleet_update`; after the fix the run completed | `troubleshooting.md` |
| Not tested | refund on cancel, ship destroyed before launch, the 17 new raids, submarines, allied port | `missile-raids.md` section 5 |

## GUI layout editor (2026-11-22, `gui-editor.md`)

| Claim | Evidence | Where |
|---|---|---|
| Parser reads and re-serialises every interface script of the game | 616 `.gui`/`.gfx` files identical after parse -> serialize -> parse; 5 vanilla files miss a closing `}` and are closed with a warning | `tools/gui-editor/tests/clausewitz.test.ts` and survey |
| JSON round trip is lossless | 454 game `.gui` (23 432 elements) and the submod `.gui` files: import -> JSON -> generate equals the original after normalisation | `tests/roundtrip.test.ts` |
| 84 % of vanilla elements are off the 8 px grid and are kept verbatim | 19 666 of 23 432 elements | same test output |
| FA icon -> PNG -> DDS keeps colour and alpha | DDS 64x64, 32 bit, no FourCC (vanilla layout); first opaque pixel `[255,204,0]` for `#ffcc00`. A bug was found and fixed: FA 7 paths use `fill="currentColor"` and came out black | `tests/assets.test.ts` |
| Export blocks on errors, refuses to overwrite hand-written submod files, rejects unsafe paths and foreign hosts | HTTP 422 / 409 / 400 / 403 in the server tests; the submod raid file was left byte-identical | `tests/server.test.ts` |
| User component packs, custom emitters, broken packs skipped | tests with temp pack folders | `tests/packs.test.ts` |
| Browser behaviour | Chrome on localhost: palette click and drag, collision-free placement, drag moves exactly +5 columns/+2 rows, sprite change that overflows moves the element, FA icons applied, sheet upload -> 22 of 32 tiles detected, leftover reported, tiles named and saved, raid window of the submod rendered with its game textures, "Snap everything inside" moved 63 elements, preview and export dialogs | session log |
| Not verified | the exported files in the running game (DDS acceptance, one-frame button sprites), preview fidelity against captures, fonts | `gui-editor.md` known limits |

## GUI editor preview fidelity (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| Preview of the missile salvo panel matches the game's look | side by side with `build/shots/raid0.png` (older layout): same fonts, pill buttons, title, rows | `docs/img/gui-editor-raid-panel-vs-game.png` |
| Bug: `size = { x y }` was ignored, buttons drew at sprite size | 65 vanilla `.gui` files and the raid panel use it; fixed and tested | `tests/layout.test.ts` |
| Bug: `.gfx` naming a missing `.tga`/page file left sprites and fonts unloaded | the game falls back to the `.dds`; index now does the same (512 -> 390 sprites without size, the rest have no file) | `tests/layout.test.ts`, `tests/textres.test.ts` |
| Found: the submod sprite `GFX_mk_active_tile` points to `gfx/interface/button_121x38_green.dds`, which is not in this install | shown as a hatched marker; the older game capture shows green bars, so check this texture | `md-expansion/interface/mk_picker.gfx` |

## GUI editor: selection, locking, overlaps, fix screen (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| Overlaps allowed by default, refused only with *block overlaps* | unit test | `tests/editor.test.ts` |
| Group move, delete, duplicate, copy/paste, align; locked and plugin-owned elements protected | unit tests; in the browser: rectangle selection of 23 then 12 elements, group drag, Delete kept 12 plugin-owned elements and said so | same, session log |
| Lock: unselectable, click passes through, container covers children | unit test and browser (clicking the locked close button selected the window behind it) | same |
| Fix screen: snap, sizes, inside (<= 4 cells), names, overlaps, locked untouched; dialog shows the counts | unit tests and browser | same |
| Bug found and fixed: moving or snapping an element that came from a game file dropped its exact `size` (a 224x392 panel became 80x80) | the position now goes on the grid and `raw.size` stays; the share of off-grid elements fell from 84 % to 53.5 % | `tests/editor.test.ts`, `tests/roundtrip.test.ts` |
| Bug found and fixed: rubber-band selection ignored the release point (fast drags selected nothing) | browser | `web/src/Stage.tsx` |

## GUI editor: drag landing in the wrong place (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| Bug: a dragged element landed at a multiple of the distance | pointer events bubble from the element to its containers and each had the handlers; the group move adds a delta, so it ran once per ancestor. Reproduced in the browser: 82 px drag -> column 26 (expected 13) | `web/src/Stage.tsx` |
| Fixed: release is processed once (drag kept in a ref, `stopPropagation`) | same drag -> column 13. Elements still at their exact game pixels also show where they will land (nearest cell) during the drag instead of jumping on release | same, browser |

## GUI editor: presets, comments, lock fix, shared editing (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| 35 ready-made presets (panels, buttons, text, inputs); every sprite they name exists in the game | unit test against the sprite index; palette cards show real previews | `tests/editor.test.ts` |
| Locking an element no longer locks its children | unit test; browser: window locked, the title inside it still selectable with handles | same |
| Comment per element, written as `# ...` above it in the generated `.gui` | unit test; browser preview of the generated text | same |
| Multi-selection: three-state flags, shared comment, shared properties with `(mixed)`, one undo step | unit test and browser | same |

## GUI editor: Millennium Dawn interface (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| Millennium Dawn (Workshop 2777392649, v2.0.3) is detected and its interface is available | `/api/info` lists the sources Game, Millennium Dawn, Submod; 78 479 sprites (56 447 from MD), 596 screens (285 from MD); mod sprites and screens shown in the browser with their own textures | `server/config.ts` |
| All 288 MD `.gui` files survive import -> JSON -> generate | test over the installed mod; 8 empty files needed a fix (an imported file with no `guiTypes` stays without one) | `tests/roundtrip.test.ts` |
| The sprite list (13 MB) is gzip-compressed on the wire | 975 KB measured | `server/server.ts` |

## GUI editor: nesting, layer order, paste layout, text alignment (2026-11-22)

| Claim | Evidence | Where |
|---|---|---|
| Adding panels in a row no longer nests them; nesting is an explicit choice | unit test; browser: Framed window then Plain panel are siblings in the layers list | `tests/editor.test.ts` |
| Layer order (forward/backward/front/back), out of / into a container and ungroup keep elements where they are on screen | unit tests (positions 6,7 after leaving a box at 4,4; no drift after in/out; ungroup is one undo step); browser: order buttons change the list | same |
| Duplicate and paste keep the arrangement of a group, exact game pixels included; a group moves rigidly | unit tests (gaps of 3 px and 19 px preserved) and browser (two panels duplicated together) | same |
| Alignment: text boxes already worked; buttons, checkboxes and edit boxes had no alignment, vertical alignment was ignored | browser: button text moves right with *Text alignment: right* | `web/src/render.tsx`, packs |

## Salvo panel redesign installed in the submod (2026-11-23)

| Claim | Evidence | Where |
|---|---|---|
| The written `country_raids_view.gui` parses strictly, its other 13 windows equal the old file's, and all 59 names the plugin looks up exist exactly once | script over the file in the submod (not the JSON); names taken from `mk_raidui.h` | `docs/missile-raids.md` Layout v2 |
| All 48 sprites it names are known; one has no texture file in this install | `GFX_mk_active_tile` -> `button_121x38_green.dds` (also in the old file) | same |
| Not verified | behaviour in the running game (visibility per raid type, clicks on the new buttons, tooltips, the taller window for the other raid types) | owner's test |

| Reserved raid of `divisions_cruise_missile_strike` no longer canceled; raid launched and ended | `P53 reserved requirement ... -> 1; old g_last fake -> 0`, then `P51 raid launch`, `P53 raid end outcome 2` (2026-11-26) | `build/game/modkit/modkit.log` of that run |
| Submarine in an owned port refills a wing by itself | Boise emptied, full after about 40 game hours (variant C instead of D) (2026-11-26) | `docs/missile-ship-logistics.md` section 8 |
| After moving 7 raid types to state targets: 0 mod-only targets, 0 lone icons (before 211 and 68), 540 icons, `rail_way > 0` / `internet_station > 0` hold in state scope (146 / 117 targets) | `raidicons.cc` before and after (2026-11-26) | `docs/missile-raids.md` |
| Plan Raid window (9 slots per row) and the seven new icons look right | owner's check in game (2026-11-26) | owner |
| Not verified | the crash after a load is gone (the fix rejects owner ids outside 1..4095; the crash was not reproduced); the 75% -> 11% drop (not reproduced) | |

## Plugin `air-overhaul`: Stand-off AWACS (2026-11-29)

| Claim | Evidence | Where |
|---|---|---|
| Plugin loads via `requires_mods: ["MD Expansion"]`, passes `nf_selftest`, binds 9 hooks (156 repo total, 0 conflicts) | `./hoi4nf check`; `modkit.log` (`self-test ok`, `9 hook(s)`, `222` regions cached) | `plugins/air-overhaul/hooks.tsv`, `src/air_overhaul.cc` |
| 1-aircraft wings (`ws_land=1`), 6x IC cost (`1192.5`), 6x air superiority (`307.6` lv2, `222.0` lv1), smooth efficiency scaling (`215.3` at 70%), partial coverage scaling (`140.5` at `cov=0.65`) | `awacs_probe.cc` and `NF_AO_DIAG=1` hourly logs on `Brazil 2016` save (`BRA`, `USA`, `CHI`) | `docs/air-overhaul-awacs.md` |
| Stand-off orbit selection & dynamic evasion: AWACS stays out of enemy combat when `enemy_in_orbit=0`, evades `163 -> 195 Northern Andes -> 59 Demerara Plain` when VEN fighters contest orbit regions | `BRA` vs `VEN` (`ao_war_p2.cc`); `count=1` and `sup=121.4` over 7 days with 60 VEN fighters in `124`; dynamic shifts verified in `modkit.log` | `plugins/air-overhaul/src/ao_awacs.h` |
| Real air-to-air combat when `enemy_in_orbit=1`: once all reachable stand-off regions were contested, VEN F-16As intercepted BRA AWACS in `163` and shot it down (`count=1 -> 0`) | `awacs_probe.cc` and `NF_AO_DIAG=1` (`16 May 2016`: `count=0`, `sup=0.0`) | same |
| Airborne radar fog-of-war reveals `R_target` equally in peace and war | live fog map probe (`caracas(8113)=200`, `brazil(5168)=255`, `other(10747)=0`) | `ao_fog_update` (`0x102568f30`) |
| 2000 OOB overrides split 45 AWACS wings into 302 1-plane wings without changing totals (`196` land + `106` carrier/scout = `302`) | Python check across all 12 `md-expansion/history/units/*_2000_bba.txt` files vs Workshop MD | `md-expansion/history/units/` |
| Inactive baseline (`NF_DEACTIVATE=air-overhaul`) and `error.log` clean | `plugin air-overhaul: inactive`, `sup` dropped `307.6 -> 51.3` (1x vanilla) on `6 Feb 2016`; `0` AWACS/OOB errors in `error.log` | `modkit.log`, `error.log` |
| Not tested in-game | fresh 2000 campaign start (`USA`/`SOV` deployed wings at runtime), `cv_med_awacs` carrier AWACS in naval combat, intel ledger UI readout for `ao_recon_tick` | |

## Plugin `spectator-lab`: Autonomous Spectator Testing (2026-11-30)

| Claim | Evidence | Where |
|---|---|---|
| Plugin validates (`0` errors, `0` hook conflicts), compiles with `0` warnings, passes `nf_selftest`, and obeys `NF_ACTIVATE` / `NF_DEACTIVATE` | `./hoi4nf check` (`10 plugin(s)`), `./hoi4nf build` (`158` hooks), `modkit.log` (`plugin spectator-lab: ACTIVE` + `self-test ok in spectator_lab.dylib` + `0 hook(s)`; inactive run: `plugin spectator-lab: inactive (disabled by NF_DEACTIVATE)`) | `plugins/spectator-lab/plugin.json`, `src/spectator_lab.cc` |
| Precompiled injectors (`observe.cc`, `clock.cc`, `unpause.mm`, `setflag.cc`, `aiprod.cc`, `aiscan.cc`) compile cleanly and run in headless `-start_tag=LUX -start_speed=5` start | `spec_precompile_injectors` + runtime `INJ observe: ok=1 msg='Now observing.'` and `INJ tw2030_clock: hours=61320011 date=1 Jan 2000 12:00` | `plugins/spectator-lab/dev/inject/`, `dev/labs/lib_spectator.sh` |
| Lab runners (`lab_tw2030_10yr.sh`, `lab_tw2030_era_war.sh`) and report parser (`parse_spectator_report.py`) pass syntax checks and generate structured Markdown summaries | `bash -n`, `py_compile`, synthetic log test + full `2000-2010` and `2018` Era 4 Total War 2030 spectator runs that validated the underlying scenarios & injectors | `plugins/spectator-lab/dev/labs/`, `docs/spectator-testing.md` |
| Not tested separately | interactive console invocation of `mk_spec_status` / `mk_spec_observe` / `mk_spec_flag` (the underlying C++ routines match `clock.cc`, `observe.cc`, and `setflag.cc`) | |


