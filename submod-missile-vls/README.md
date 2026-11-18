# Millennium Dawn - Missile VLS (submod)

Missile launchers for submarines and VLS surface ships. Needs the native plugin `missile-system` (hoi4-new-features) for its behaviour; without it the modules become launchers with the game's default fixed capacity, the new buttons do nothing and combat is vanilla. Details: `../docs/submod.md`.

## Raids from missile ships (files added 2026-11-18)
- `interface/military_raids/country_raids_view.gui`: replaces the base file of the same path; adds the salvo panel inside `raid_setup_view` (names `mk_rp_*`, `mk_rt*`, `mk_rs*`). Without the native layer the panel stays hidden-less and does nothing useful, so ship the GUI only with the plugin.
- `common/raids/mk_ship_missile_strikes.txt`: 17 new raid types `mk_ship_strike_<building>` (ships only, 1 day preparation, no waiting between raids, requirement 20 missiles).
- `common/scripted_effects/mk_salvo_effects.txt`: `mk_salvo_damage_calc` reads the global flag `mk_salvo_missiles` set by the native layer at launch.
- `localisation/english/mk_raids_l_english.yml`.
The base raid files are NOT replaced. See `../docs/missile-raids.md`.
- Raid icon (2026-11-18): `gfx/interface/military_raids/map_icons/raid_mk_ship_missile_strike.dds` (32x32, uncompressed, a missile leaving a ship) and `interface/military_raids/mk_ship_raids.gfx`, which defines `GFX_raid_type_icon_mk_ship_strike_<building>` for the 17 raid types (the game looks up `GFX_raid_type_icon_` + the raid type name; without a sprite it shows the pink "?" `GFX_raid_type_icon_unknown`). Made with ImageMagick (draw shapes, outline, gradient, `-define dds:compression=none -define dds:mipmaps=0`).
