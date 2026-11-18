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
