# Extra companies proposal for md-new-companies

Status: proposal only. Not yet loaded by the game. Files:

- `submods/md-new-companies/additions/common/units/Extra_companies.txt` (8 sub-units)
- `submods/md-new-companies/additions/localisation/english/Extra_companies_l_english.yml`

Base mod checked: Millennium Dawn 2.0.3 (workshop 2777392649), read only.

## Evidence method

- Absence: every key was searched as a whole word in base `common/units/**/*.txt`, `common/technologies/*.txt` and `localisation/english/*.yml`. No match for any of the 8 keys. Confirmed.
- Sprite (`sprite =` field): the values used (`MD_infantry_2`, `infantry`) are the 3D entity family names. They are defined as `<TAG>_<name>_entity` in base `gfx/entities/*.asset` (115 and 71 entries). Confirmed.
- Equipment types and categories used in the new blocks (`util_vehicle_type`, `cnc_equipment_type`, `infantry_weapons_type`, `AA_Equipment`, `category_support_battalions`, `category_army`, `category_all_infantry`, `category_divisional_support_battalions`) all appear in base unit files. Confirmed.
- Model blocks were read from the base files named below. The new blocks copy their shape and numbers. No new mechanic is added. Confirmed.

## Companies

| Key | Why useful | Evidence of absence | Sprite (field and where defined) | Base model |
|---|---|---|---|---|
| `fuel_tanker_company` | Fuel transport slot for divisions that run long supply lines. Players have no fuel unit in the base. | Key absent from base units, techs, English loc. | `infantry`, entity `<TAG>_infantry_entity` in base `gfx/entities` | `hq_logistics` (`MD_hq_support_companies.txt`) |
| `ammunition_company` | Ammunition transport slot, same role as the fuel company. | Key absent (also `ammo_company`). | `infantry`, as above | `hq_logistics` |
| `electronic_warfare_company` | Electronic warfare support slot. Base has EW only as tech and focus names. | Key absent. Name appears only in goals/focus loc. | `MD_infantry_2`, entity `<TAG>_MD_infantry_2_entity` in base `gfx/entities` | `communications_company` (`MD_division_support.txt`) |
| `water_purification_company` | Water supply for desert and tropical fronts. | Key absent. | `MD_infantry_2`, as above | `combat_service_support_company` (`MD_division_support.txt`) |
| `cbrn_decontamination_company` | CBRN decontamination slot. | Key absent. Name appears only in focus loc. | `MD_infantry_2`, as above | `Combat_engineer_company` (`MD_regimental_support.txt`) |
| `mine_clearing_company` | Mine clearance slot for engineer-heavy defence and river crossings. | Key absent (also `mine_company`). | `MD_infantry_2`, as above | `Combat_engineer_company` |
| `counter_drone_company` | Short-range counter-UAS slot, a gap next to the drone companies the submod already adds. | Key absent. Name appears only in a doctrine loc. | `MD_infantry_2`, as above | `AA_company` (`MD_regimental_support.txt`) |
| `civil_affairs_company` | Occupation and population control slot for occupied states. | Key absent. Name appears only in focus loc. | `infantry`, as above | `military_police_attachment` (`MD_division_support.txt`) |

Skipped candidates:

- `medical_company` and `bridging`: already in the submod (`New_land_units.txt`). Not repeated.
- `communications_company`: already in the base.
- `psychological_operations_company`, `recovery_company`: dropped. Recovery is too close to `combat_maintenance_company`; psychological operations has no clear model in the base.

## Limits and open items

1. Usefulness is limited by the base mechanics. The fuel and ammunition companies only change stats (supply and fuel consumption factors). The base has no fuel or ammunition stock mechanic that a transport unit would feed. Inferred.
2. 2D icons are not defined. The base shows a company with `GFX_unit_<key>_icon_medium` from `interface/subuniticons.gfx`. The new keys have no such sprite yet. Suggested textures already in the folders (not written):
   - fuel and ammunition: `gfx/interface/counters/divisions_large/logistics.dds` (submod folder)
   - electronic warfare: `communications_company.dds` (base)
   - water: `combat_support.dds` (base)
   - CBRN and mine clearing: `combat_engineer_company.dds` and `eng.dds` (base)
   - counter-drone: `aa_company.dds` (base)
   - civil affairs: `military_police_attachment.dds` (base)
   A `spriteType` line per key would go in `submods/md-new-companies/source/interface/NEW_subuniticons.gfx`. Not done here.
3. No technology unlocks. The companies are not yet reachable by the player. Techs are needed for play testing.
4. Electronic warfare uses `cnc_equipment_type` because the base has no EW equipment key. Inferred choice.
5. Existing submod problems found while checking (not changed):
   - `sprite = MD4_infantry_2` and `MD4_motorized` / `MD4_mechanized` / `MD4_medium_armor` are used in `New_land_units.txt` and `MD_land_units.txt` but no entity or gfx definition with those names was found in base or submod text. Confirmed by search, cause Inferred.
   - `util_vehicle_equipment`, `Inf_equipment`, `transport_helicopter_equipment` and `command_control_equipment` are used in the submod units but do not appear in any base unit file. The new proposal avoids them.
6. Testing: the game was not run. Test needs a restart and a save with a player country (skill `hoi4nf-deploy-mod`).

## Update 2026-11-29
- Icons are made (`tools/submod_icons.py`): fuel and ammo use `logistics.dds`, others a base counter with a label. Sprite names `GFX_unit_<key>_icon_medium`.
- `water_purification_company` is now `active = no` and is unlocked by `infantry_weapons_1` with `combat_service_support_company` (see `docs/submods.md`). The other seven are `active = yes`, like their base models.
- Still open: the unlocks of the new companies are only effective when the addon is loaded by the game (`docs/submod-loading-research.md`).
