# amphibious-ops: physical embarkation of divisions on amphibious task forces

Single player, macOS build only. Needs the `shared` plugin (provides the `idle_tick`, task-force header, ship-row and map-mode dispatchers via `nf_shared.h`) and the submod `md-expansion` (buttons in `interface/naviesview.gui`, chips in `interface/mapicons.gui`, texts, landing rules). Activation is `requires_mods` (`MD Expansion`). Facts and evidence: `docs/amphibious-engine-notes.md`; Grupo MEU plan: `docs/amphibious-meu-plan.md`; what is not tested yet: `docs/amphibious-open-tests.md`; diagnostics and labs: `dev/README.md`.

## What the player does
1. Select an amphibious task force docked in a port and click **Embark** (button next to the composition editor button). The map switches to the army view: select the divisions standing in that port (click or drag a box). The selection must stay still for a moment; capacity limits are explained in a message. Picking anything else cancels.
2. Embarked divisions show as one chip on the naval counter (count, strength and organisation bars, group tooltip, click selects them). They cannot receive orders. Each task force owns one permanent army (named after it); embarked divisions are moved into it and stay in it after landing.
3. **Land in a port of yours:** select the task force and click **Land**; the divisions disembark at once.
4. **Land on a beach:** with the task force at sea click **Land**. The map switches to the army view and the coastal provinces next to the task force that you can land on (your own, or a country you are at war with) are marked. Right-click one (Esc cancels). After the preparation time (a fraction of the engine one, `mk_amph_land_prep_pct`) the divisions land through the engine mover (amphibious speed, landing penalty, `on_naval_invasion`).
5. **Planned invasion:** the sea province of a task force with embarked divisions is a valid origin in the army's normal naval invasion planner; when the order is executing and ready the plugin lands the divisions (`FUN_100b45e00` hook).
6. Air wings of the task force's ships can be linked to its army (`mk_wings 2`; default is a log-only dry run).

Console: `mk_embark`, `mk_disembark`, `mk_land <province id>` (own or at-war territory only), `mk_amph` (report), `mk_adopt` (repair: bind selected divisions that are in a naval transfer to the task force in their province), `mk_wings <0|1|2>`.

## Rules
- Capacity of a ship = typed slots (troops, aviation, armor/heavy) from its real modules (`data/meu_config.json`): battery deck module + hull tier. Embarking divides the combat width of the force over the ships of the task force by primary role (armor only on ships with a well deck, aviation only with a flight deck); assault mode uses 75% of the slots (amphibious divisions within the width cap), administrative 100% (`mk_embark_admin`). If the task force cannot carry the whole selection, nothing embarks and the reason is shown. Transport weight is no longer used for embarking or shown to the player.
- Organisation is held while embarked; the engine takes most of it when the unit comes ashore on a beach.
- Embarked units do not use the convoy pool. Save/load: the engine keeps the transfers and the armies; the division <-> task force link and the task force <-> army link are kept in `~/Documents/Paradox Interactive/Hearts of Iron IV/amph_bound_<campaign id>.txt` and re-applied after a load (rows without a transfer after 20 s and 3 game hours are dropped).
- Landing rules without an amphibious ship (penalties, AI bonus) are script-only, in the submod.

## Layout
`src/amphibious_ops.cc` (plugin), `hooks.tsv` (hooks: transfer tick, command guard, convoy checks, organisation, counters and chips, load, ship sink, order executor, planner origin and launch province, planner destination validity), `dev/` (diagnostics, injector snippets, lab scripts; kept on purpose).

## Known limits
Not multiplayer safe (direct engine calls). Combat on landing, floating harbor and several paths are untested (see the open tests document).
