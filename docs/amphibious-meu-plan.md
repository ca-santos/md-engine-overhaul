# Amphibious Operations — Grupo MEU Evolution Plan (Passo 0, 2026-11-25)

Records the verified Millennium Dawn / engine facts from Passo 0 and the phased implementation plan for evolving `plugins/amphibious-ops` to the Grupo MEU model.

## Verified MD & Engine Facts (Passo 0)
1. **Division Designer slots (`MD_defines.lua:291-301`, `00_defines.lua:864-870`)**:
   - Line regiments (`regiments_grid`, `CDivisionTemplateData+0x38`): 5 columns × 5 rows = 25 slots (`MAX_DIVISION_BRIGADE_WIDTH = 5`, `MAX_DIVISION_BRIGADE_HEIGHT = 5`).
   - Divisional support (`support_grid`, `+0x58`): 1 column × 5 rows = 5 slots (`MAX_DIVISION_SUPPORT_WIDTH = 1`, `MAX_DIVISION_SUPPORT_HEIGHT = 5`).
   - Regimental support (`regiment_support_grid`, `+0x78`): 5 columns × 3 rows = 15 slots (`MAX_REGIMENTAL_SUPPORT_WIDTH = 5`, `MAX_REGIMENTAL_SUPPORT_HEIGHT = 3`), gated per column by `REGIMENTAL_SUPPORT_REQUIRED_BATTALIONS = { 1, 3, 5 }`.
   - Army HQ templates (`subunits_hq`): 1×4 line, 1×4 divisional support, 0 regimental support.
2. **Transport Weight (`FUN_1005c8ee0`, `FUN_1011e6e30`)**:
   - Compiled from `SSubUnitStats` (`CSubUnitDefinition+0x2f8`) across all 3 grids (line + divisional support + regimental support) into `unit+0x138 -> +0x2a0` (fixed point ×100000).
   - Consequence: regimental support `weight` adds to division transport weight (reference MEU templates total 1,800 manpower, CW 20, real engine weight 5.6 rather than 3.5).
3. **Battalion Flags (`CSubUnitDefinition`)**:
   - `+0x57d`: `can_be_parachuted` (checked on line battalions `+0x98` by `FUN_1005d1710`).
   - `+0x57f`: `special_forces`, `+0x582`: `marines`, `+0x583`: `rangers`, `+0x584`: `mountaineers`, `+0x589`: `divisional`, `+0x58a`: `regimental`, `+0x608`: `allowed_battalion_groups`.
   - MD marine battalions (`L_Marine_Bat`, `Mot_Marine_Bat`, `Mech_Marine_Bat`, `Arm_Marine_Bat`, `L_Marine_Cdo_Bat`) have `marines = yes` and `can_be_parachuted = no`.
4. **MD Unit Audit**:
   - Existing: `Mech_Marine_Bat`, `L_Marine_Cdo_Bat`, `L_Marine_Bat`, `L_Ranger_Bat`, `Special_Forces`, `helicopter_combat_service_support`, `attack_helo_bat` (line), `attack_helo_comp` (regimental), `Arty_Bat` (line), `Arty_Battery` (regimental), `combat_service_support_company`, `combat_maintenance_company`, `communications_company`, `L_Engi_Comp`, `Weapons_company`, `L_Ranger_Recce_Comp`, `armor_Comp`, `armor_Recce_Comp`, `amphibious_landing_detachment`, `hq_*` (`allow_in_non_army_hq = no`).
   - `Light_attack_helo_bat` is inactive (`active = no`).
5. **Tech & Ships**:
   - MD amphibious tech chain is `tech_landing_craft_1`..`tech_landing_craft_10` (`common/technologies/naval.txt:3580-3975`). Mapped 1..5 in config (`0` = none, `1..4` = `tech_landing_craft_1..4`, `5` = `tech_landing_craft_5+`). Starting 2000 levels: USA=4, SOV=3, ENG=2, BRA/CHI=1.
   - MD amphibious ships all use `helicopter_operator_hull_1..6` and `module_light_flight_deck_1..3` (no dedicated well-deck/vehicle-deck modules yet). Per owner decision: add new modules in `md-expansion` and update world OOBs/variants via modules with **no per-class name exceptions**.

## Open Balance Items (Future Balancing Phase)
1. Reference US MEU templates are adjusted in Phase 8 to fit MD's current `REGIMENTAL_SUPPORT_REQUIRED_BATTALIONS = { 1, 3, 5 }` and `allowed_battalion_groups` rules (`armor_Recce_Comp` currently excludes `marine_infantry`; `attack_helo_comp` currently excludes `special_forces`; a 1-battalion ARMOR template can only unlock 1 regimental slot). Revisit during the future balancing pass if MD defines/groups are opened up or template composition changes.
2. Total reference MEU weight (5.6 with regimental support vs ~3.5 line+divisional) and ship slot capacities will be calibrated in the future balancing pass.

## Decisions Confirmed by Owner (2026-11-25)
- **Shared plugin**: cross-plugin hooks and UI helpers live in `plugins/shared/`, never inside another feature plugin.
- **Ship slots**: new modules in `md-expansion` + world naval OOBs/variants updated to reflect ship roles (no class-name exceptions).
- **Land behavior**: single map icon applies only at sea for now; on land divisions act as normal divisions, with joint-MEU stat/synergy distribution when operating together in the same MEU (so specialized divisions do not underperform while grouped, and lose the bonus if separated).
- **Naval threats & sustainment**: reuse native naval combat (`amph_sink`) and native supply grace (`15 days` = `360h`), layered with plugin wave/connector landing mechanics.

## Phases
- Phase 1: Passo 0 report + `plugins/shared/` + docs/skills/memory.
- Phase 2: Config/data layer (`plugins/amphibious-ops/data/`) — roles, `amphibious_capable`, `role_tags`, eligibility thresholds, tech width caps, MEU recipes, ship module slot profiles, cohesion/wave/sustainment parameters.
- Phase 3 (done, see `division-designer-panel.md`; roles are stored by template id, global for every country): Division Designer integration — `amphib_role` / `amphib_role_secondary`, live % readout, width/cap counter, amphibious capability badge & offending battalion tooltip, soft validation.
- Phase 4 (started, see `amphibious-meu-phase4.md`): `MeuGroup` entity & recipes — formation, slot matching, unified group orders, detach/disband, single map icon (sea).
- Phase 5: Ship typed slots (aviation / troops / heavy-welldeck), new modules in `md-expansion` + world OOBs, ARG reservation by `meu_id`, width-based embark solver (with berth/deck/hangar extension point).
- Phase 6: Cohesion meter (0–100), anchor tracking (AVIATION / flagship / FOB), 3-day grace, joint-MEU stat distribution & presence scaling, role-loss shock, zeroed shell division return-to-port & >50% reinforcement re-embark.
- Phase 7: Assault flow — administrative vs combat embark modes, convoy speed & native naval threats, ~25 nm launch point, wave landings by connector (Wave 1 vertical MV-22; Wave 2 surface AAV/ACV & LCAC; AVIATION ship-based support), 15-day sea sustainment.
- Phase 8: Full UI (Designer, MEU Groups, Naval ARG, map arrows/badges), PT-BR & EN localisation in `md-expansion`, and the 3 US MEU reference templates.
