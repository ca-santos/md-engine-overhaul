# Bundled submods and `submods.conf`

Five curated submod packs inside `md-expansion/addon/` are mounted automatically at startup by `submod-loader` and configured in `submods.conf`—no extra `.mod` entries in `~/Documents` needed.

**Status:**
- **Tested in game:** startup mounting of all 5 addons, clean `setup.log` / `error.log` verification, and loading of the new companies (`Extra_companies.txt` and `New_land_units.txt`) with English localisation.
- **Implemented, not tested:** interactive UI checks across every added map mode, decision, state interaction, medal trigger, 3D squad/CH-47 models, and visual inspection of the 8 custom counter icons in the Division Designer.

**Requirements**
- Single player only.
- `MD Expansion` enabled in the playset after `Millennium Dawn: A Modern Day Mod`.

## How to configure (`submods.conf`)
1. Open `submods.conf` in the `hoi4-new-features/` folder with any text editor.
2. Under `[submods]`, set each addon to `on` or `off` (unlisted folders default to `on`).
3. Under each `[<addon-id>]` section, adjust the gameplay, UI, or graphics settings you want (only applied when that addon is `on`). You can also add raw `NDefines.Group.KEY = value` overrides inside any section.
4. Save `submods.conf` and restart the game for changes to take effect (works in both `./hoi4nf run --yes` and `./hoi4nf run-prod --yes`).

## Included addons

### 1. `md-new-companies` — New Companies & Expanded Sub-units
Combines **Millennium Dawn New Companies**, **New Companies Expanded**, and **8 custom support companies** adapted to Millennium Dawn 2.0.3 equipment and hull keys:
- **38+ companies** from *New_land_units.txt* (`Arm_Air_assault_Bat`, engineering, logistics, artillery, mechanized/armored variants, etc.).
- **New Companies Expanded**: **218** additional units not in base MD (`5` full-sized units: `Air_Transport_Bat`, `CTU_Police_Unit_Comp`, `Military_Police_Foot_Bat`, `Special_Police_Unit_Bat`, `Transport_Bat`, plus `213` `smol_` / `XS_` / `Team_` company, platoon, and team variants), `17` unit categories, `9` doctrine files, `9` tech files, non-conflicting drone/special-forces raids, and 3D squad/CH-47 models.
- **8 extra companies** (`Extra_companies.txt`): Fuel Tanker, Ammunition, Electronic Warfare, Water Purification (unlocked by `infantry_weapons_1`), CBRN Decontamination, Mine Clearing, Counter-Drone, and Civil Affairs.

### 2. `md-gameplay-tweaks` — Decisions, Border Conflicts, XP & Equipment Conversion
Combines **Ebbys Decisions**, **More Civilian Factories for Market**, **Linear XP Gain**, hardened **NSB Border Conflicts**, **Ebby Tweaks**, and **Recycle IT!**:
- **Ebbys Decisions**: 5 decision categories (`investments`, `political_trade`, `army_trade`, `resources`, `ideology`).
- **Hardened NSB Border Conflicts**: player and AI border conflict decisions/events with cooldowns (`365` days AI / `180` player), `15`-day escalation countdown, and checks requiring peace, non-subject status, `war_support > 0.25`, `stability > 0.25`, strength ratio (`>= 1.1` or `>= 2.0` vs factions), and hostile opinion (`< -25`, `< -40` AI, `< 0` player) or claims/cores.
- **Ebby Tweaks & Recycle IT!**: non-mutually-exclusive army/navy leader traits, missile & naval MIOs, carrier AI fix, and equipment conversion chains (`can_convert_from`) across **308** tiers in 12 MD 2.0.3 equipment files.

Default `[md-gameplay-tweaks]` settings in `submods.conf`:
<!-- source: submods.conf -->
| Key | Default | What it controls |
|---|---|---|
| `NSB_border_conflicts` | `on` | Enable (`on`) or hide/block (`off`) NSB border conflict decisions (`NSB_` / `NSBP_`). |
| `max_civ_factories_per_contract` | `15` | Max civilian factories per international market contract. |
| `linear_xp_gain` | `on` | `on` gives linear leader XP gain; `off` restores nonlinear decay. |
| `max_army_experience` / `max_navy_experience` / `max_air_experience` | `9999` | Maximum stored Army, Navy, and Air Experience. |
| `base_max_command_power` | `5000` | Base maximum Command Power cap. |
| `base_factory_max_efficiency_factor` | `75` | Base maximum factory production efficiency cap (`%`). |
| `carrier_stack_penalty` | `6` | Carriers in a naval battle before overcrowding penalty applies. |
| `carrier_taskforce_max_carrier_count` | `5` | Max carriers per task force and AI carrier task force. |

### 3. `md-qol-ui` — Map Modes+, Dismiss Leaders, State Interactions & Medals
Combines four QoL packs adapted for MD 2.0.3 (preserving `md-expansion`'s Expeditionary Unit army view):
- **Map Modes+**: extra scripted map modes with multi-language localisation.
- **Dismiss Leaders**: UI controls to dismiss unwanted generals and admirals.
- **State Interactions**: state-level interaction panel adapted to MD's `infantry_weapons_type`.
- **Medals For Everyone**: unlocks unit medals globally across all MD 2.0.3 countries.

Default `[md-qol-ui]` settings in `submods.conf`:
<!-- source: submods.conf -->
| Key | Default | What it controls |
|---|---|---|
| `medals_vps_for_history_entry` | `1` | Minimum province Victory Points for a division to record a medal-eligible history entry. |
| `medals_max_entry_elision_count` | `1` | Max division history entries collapsed in the medal log. |

### 4. `md-performance` — FPS Map, Graphics Cutoffs & Region Merge Rules
Combines **FPS Map** (`6` map shaders, `17` particle files, map arrows, borders, `4×4` reflection cubemap, `78` icons—preserving MD's modern UI buttons), **Ebby graphics cutoffs**, and **region merge/remove** performance game rules (`ZZZ` neutral sink tag).

Default `[md-performance]` settings in `submods.conf`:
<!-- source: submods.conf -->
| Key | Default | What it controls |
|---|---|---|
| `bloom` | `off` | `off` disables bloom post-processing for FPS; `on` restores vanilla bloom. |
| `draw_fow_cutoff` | `0` | Camera distance cutoff for fog-of-war rendering (`0` disables FOW rendering). |
| `draw_shadows_cutoff` | `120` | Camera distance cutoff for map/unit shadows. |
| `weather_distance_cutoff` | `300` | Camera distance cutoff for weather particle effects. |
| `units_icons_distance_cutoff` | `450` | Camera zoom cutoff beyond which unit counters hide. |
| `map_buildings_shrink_distance` | `120` | Camera distance at which 3D map buildings shrink/hide. |
| `draw_map_objects_cutoff` | `550` | Camera distance cutoff for 3D map props. |

### 5. `alternative-base-icons` — Base, Ship, Air & Alert Icons
Unified graphics pack merging **Alternative Air/Naval Base Icons + Fix**, **Coloured Ship Icons** (background colors on small map counters), **Coloured Air Force** (expanded to all `48` Millennium Dawn 2.0.3 wing icon frames), and **Coloured Theater Alert Icons**.

## Tips and common mistakes
- Changes to `submods.conf` are read only at game startup—restart the game after editing.
- If you see a single `Parent window for state_interactions_transfer_tool_gui is not found` line in `error.log` before opening the state interaction tool, it is harmless and disappears once the panel is opened.

## Not active yet / known limits
- Visual rendering of the 8 custom company counters, the 48-frame air strip, and interactive decisions/map modes have not been verified end-to-end in a live playthrough yet.
- Single player only.
