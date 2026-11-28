# Plugin missile-system

Real missiles for launcher ships (submarines, VLS surface ships) in Millennium Dawn, plus the Air Wings by Base interface additions. Full reference: `../../docs/missile-system.md`.

- Activation: `requires_mods` = `Millennium Dawn - Missile VLS` (placeholder; set the real submod name in `plugin.json`). Contract with the submod: `../../docs/activation-and-submod.md`.
- Sources (each becomes a dylib), with their log tag:
  - `phase10_launcher_capacity.cc` (P10): per-design capacity and slots, `NAir::MISSILE_LAUNCHER_CAPACITY = 4`, carrier hangar protection (`is_carrier`, `launcher_flag`). Hooks: `comp_cap`, `comp_slots`, `comp_list`, `ui_*` window hooks, `load_defines`.
  - `phase11_stock_marker.cc`: stock marker in the missile picker (`eq_name`, `popup_build`).
  - `phase12_combat_probe.cc` (P17..P25): combat doctrine, buff, retreat, reload, return to port (the name is historical, it is the feature). Hooks: `cb_vfn*`, `aa_get` (idle loop registered on `plugins/shared/`).
  - `phase13_wings.cc` (P21..P24): read-only wing dump and probes; enable with `MK_AUTO_WINGS=1`.
  - `phase16_ui.cc` (P27, P31): fleet and ship buttons, empty-wing filter, base header wings count, Back button. Hooks `ui_fleet_*`, `ui_item_setup`, `ui_base_refresh`, `ui_block`, `ui_pools`, `ui_wing_row`, `ui_list_add`, `ui_sel_*` (`idle_tick`, `ui_tf_ctor/refresh`, `ui_row_*`, `ui_mapmode` registered on `plugins/shared/`).
  - `phase17_picker.cc` (P28): missile picker toolbar (type filter, wings per click, active highlight). Hooks `pk_*`.
- Settings: environment variables listed in `../../docs/missile-system.md` section 10 (`MK_*`).
- Verified in the real game by the author (see the reference, section 11). Not verified: mixed submarine and surface enemies, SAM doctrine (not implemented), other platforms.
- Known limits: reload is timer based; Back works only on the Air Wings by Base screen; raw object pointers in the Back snapshot.

## Raids and ship logistics (added 2026-11-18)
Headers included into `phase12_combat_probe.cc` (one dylib, shared state): `mk_magazine.h` (inventory of launcher ships and wings; `MAG` dump), `mk_raids.h` (pooled raid requirement, reservation, success chance, resupply control, trips to port; log tags `P50` requirement, `P51` reservation and launch, `P53` diagnostics, `P54` guard, `P55` ship trips, `P56` caller log), `mk_raidui.h` (salvo panel, `P52`), `nf_inject.h` (injector interface).
Hooks added to `hooks.tsv`: `raid_amt`, `raid_launch`, `raid_create`, `raid_end`, `raid_slot11`, `raid_valid`, `cache_update`, `ui_raid_refresh`, `wing_cap`, `port_find`, `repair_count`, `fleet_update`, `repair_detach`, `repair_tick`.
Documentation: `../../docs/missile-raids.md`, `../../docs/missile-ship-logistics.md`, `../../docs/troubleshooting.md`, `../../docs/lessons-learned.md`. Submod files: `../../md-expansion/` (`interface/military_raids/`, `common/raids/mk_ship_missile_strikes.txt`, `common/scripted_effects/mk_salvo_effects.txt`, `localisation/english/mk_raids_l_english.yml`).
Environment switches: `MK_IDLE_RETURN`, `MK_IDLE_RETURN_BELOW`, `MK_GUARD_REVERT`, plus the older ones in `../../docs/missile-system.md`.


## Data
`data/balance.json`: balance tables of the plugin (today the air-launch missile capacity by module, level and fuselage). Edited without a rebuild; see `docs/balance-data.md`.
