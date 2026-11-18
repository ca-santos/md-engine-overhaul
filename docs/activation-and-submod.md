# The two-dependency model: submod and plugin

A feature has two halves that must be present together:

- the **submod** (a normal HOI4 mod): data and interface, depends on the base mod (Millennium Dawn). It defines what the native layer reads.
- the **plugin** (this repository): the behaviour. It is active only when the submod is enabled in the playset.

## How the plugin knows the submod is on
The plugin's `requires_mods` holds the submod's descriptor name. Today the placeholder is `Millennium Dawn - Missile VLS` (`plugins/missile-system/plugin.json`). Set it to the real name when the submod exists: it must equal the `name="..."` line of the submod's `.mod` descriptor. Use the descriptor file stem for workshop mods (`ugc_<id>`), which does not change when the title does.

## What the submod must contain (contract of the `missile-system` plugin)
Details of every value are in `docs/missile-system.md` section 1.
1. `common/units/MD_missile_units.txt` (or an equivalent file loaded after the base): the missile sub-units with `carrier_air_wing_size = 4` and `submarine_carrier_air_wing_size = 4`.
2. The VLS and anti-air modules with `add_equipment_type = missile_launcher`, the `allow_equipment_type` lists and the cell counters (`submarine_carrier_size`, `strategic_attack`). The plugin reads those two stats as the number of cells. Do not use them for anything else.
3. `interface/naviesview.gui` and `interface/airselectionview.gui`, `interface/mk_picker.gfx` with the elements the plugin looks up BY NAME: `air_base_missile`, `btn_ship_air`, `btn_ship_missile`, `mk_flt_*`, `mk_qty_*`, `mk_ind_*`, `mk_wings_count`, `mk_back`, `mk_back_air`, and the sprite `GFX_mk_active_tile`. A missing element makes the matching feature silently do nothing; some missing elements would stop a screen from working.
4. English localisation for the keys used by those elements (`MK_*`).

## Making a submod of the base mod
- `descriptor.mod`: `dependencies = { "Millennium Dawn: A Modern Day Mod" }` (use the base mod's exact name) so the submod loads after it.
- Files with the same path as a base file REPLACE it. Redefining a module or a sub-unit key in a new file replaces that whole definition (the last loaded wins), so copy all attributes and track upstream changes. A `.gui` window redefined under the same name replaces the whole window; there is no partial patch.
- The base mod's `common/units/MD_missile_units.txt` and the modules file are large; a submod can define only the 25 modules and 6 sub-units it changes in new files that load later (file name sorted after the base file).

## Fallback when the plugin is missing
Without the plugin the submod's data still loads: the modules become launchers with the game's flat capacity, the new buttons appear but do nothing, and combat uses the vanilla rules. The submod should say so in its description. The handshake (done, step 2): the plugin keeps the global flag `mk_native_missile_vls_active` alive (3 game day expiry, refreshed daily) and the submod's weekly on_action shows event `mk_native.1` once when the flag is missing for a human player. Details: `docs/submod.md`.

## Fallback when the submod is missing
The plugin stays inactive and every hook keeps the original behaviour; the log says `required mod not enabled: "<name>"`.

## The submod folder
`submod-missile-vls/` is the first version of the submod; see `docs/submod.md`.

## Testing without the submod
Force the plugin in `local/local.json`, or run with a fake playset: create a directory with `dlc_load.json` (`{ "enabled_mods": ["mod/x.mod"] }`) and `mod/x.mod` (`name="<submod name>"`) and start with `NF_USERDIR=<dir>`. This only changes what the loader sees, not what the game loads.
