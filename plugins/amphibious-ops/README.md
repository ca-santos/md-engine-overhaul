# amphibious-ops: physical embarkation of divisions on amphibious task forces

Single player, macOS build only. Needs the plugin `missile-system` loaded too (it carries the UI hooks) and the submod `md-expansion` (it adds the two buttons to `interface/naviesview.gui` and the texts).
Activation is `manual`; for development `local/local.json` forces it. Facts and evidence: `docs/amphibious-engine-notes.md`, plan: `docs/amphibious-embarkation-plan.md`.

## What the player does (UI)
1. Open the Navy panel and select the amphibious task force docked in a port (its header shows an **Embark** button; task forces without an amphibious deck do not show it).
2. Click **Embark**. The map centres on the port and the button becomes **Pick troops** (click it again to cancel).
3. Pick the divisions on the map (click, or drag a box): the ones that stand in that port are embarked on that task force (limited by its lift capacity), the mode ends. Picking anything else cancels the mode. They become locked (no orders, no reinforcement/template change; commands that touch them are dropped) and travel with the task force: move the task force normally and the divisions follow, standing in the same province.
4. In one of your own ports select the task force and click **Land** (visible while it carries divisions) to disembark them there. At sea the button refuses.
5. Beach landing (experimental): select the embarked divisions (or their task force) and type `mk_land <province id>` in the console (`province_ids` shows the ids on the map). The divisions are placed in that province and lose half of their banked organisation.

Console commands: `mk_embark`, `mk_disembark`, `mk_land <id>`, `mk_amph` (report: task forces, lift capacity from the ship modules, embarked weight). Results of the button clicks are written to `modkit.log` (lines `P40`), the console commands print them.

## Rules implemented
- Lift of a ship = amphibious deck (`module_light_flight_deck_1` 1.00, `_2` 1.20, `_3` 2.00, `_future_1` 1.50, `_future_2` 2.50) + 0.25 per hull generation (only for ships that have such a deck); read from the real modules of the design. Optional override file: `~/Documents/Paradox Interactive/Hearts of Iron IV/amph_lift.tsv` (`deck|hull|extra<TAB>id<TAB>value`). Demand = the division weight of the unit panel.
- Organisation: the engine lowers the organisation of units in a transfer every hour and stops its regeneration; the plugin banks the value at embark time. Port disembark restores it, a beach landing gives 50 % of it (`mk_amph_landing_org_factor`).
- Embarked units do not use the convoy pool. Save/load: the engine keeps the transfers; the link division <-> task force is kept in `~/Documents/Paradox Interactive/Hearts of Iron IV/amph_bound.txt` and re-applied after a load.

## Known limits
No on-screen message for refusals (capacity, wrong port, not selected): see the log or use the console commands. Beach landing is an instant placement, not the engine invasion pipeline (no landing penalty modifiers, no `on_naval_invasion`). Combat/air attacks on embarked divisions are not modelled yet. Not for multiplayer.
