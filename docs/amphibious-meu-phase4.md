# Phase 4: MeuGroup entity (plan and findings, started 2026-11-26)

Owner decisions (2026-11-26): scope = core plus a **minimal panel** (a simple button to form the group from the selected divisions, so it can be tested in the game); the group **reuses the native army** (`COrdersGroup`) for orders, movement and combat. The data model already exists and is tested offline: `src/meu_group.h` (`MeuGroup`, `GroupMember`, recipes, `create_group`, `assign_member`, `detach_member`, `disband_group`, `serialize_groups`).

## Findings (Confirmed 2026-11-26 unless marked)
- **Division -> template**: a division unit keeps its template handle at `*(unit+0x3b0)+0x8` (also `*(unit+0x338)+0x50`, `+0xf0`, `+0x190`); the 8 bytes resolve (`0x10280ef30`) to the registered template object (data vptr `0x1034fb688` at `+0x18`). All 146 player divisions of the test save resolve, and both paths agree. `amph::designer::unit_template_id(unit)` reads it. With the template id the roles of a division come from the store of `division-designer-panel.md`. Probe: `dev/inject/amph_unittpl.cc` (read-only, `mag::rd`), flow command `unitroles` (selected divisions: template, id, roles).
- **Army primitives** (from `amphibious-army-link-research.md` section 1.3, Confirmed by reading): create `FUN_100af7110(theatre, 0, &name, 0, 0)`, add a unit `FUN_100958e30(group, unit, 1, 1)`, delete-if-empty `FUN_100af2e70(group)`, rename by writing `group+0x160`, unit's theatre `unit+0x298`, group of a unit `unit+0xc0`. Guard: `FUN_101928060(unit, 0, 1)` must be non-zero (not the group leader, not in an executing naval order). The engine itself calls these from the volunteer transfer (`FUN_100ffbd40`).

## Design
1. **Entity**: a `MeuGroup` owns one native `COrdersGroup` (`army_group_key`, a handle `{type 0x35, id}`; name "MEU <n>" or the recipe name). Members are division unit keys; role of a member = its template's roles (primary, then secondary).
2. **Formation** (`mk_meu_form <recipe>` console command and the panel button): take the selected divisions of the player, drop those that fail `FUN_101928060`, fit them to the recipe (`evaluate_group_recipe`: required roles filled by eligible members), create the group, add the members, register it, save. A division already in a MEU group is refused (one group per division).
3. **Detach / disband** (`mk_meu_detach`, `mk_meu_disband`): remove members with `detach_member` (cohesion drop is Phase 6) and ungroup with the engine call; deleting the native group is left to the engine's empty-group rule.
4. **Persistence**: sidecar `Documents/.../amph_meu_groups_<game id>.txt` (`serialize_groups` / `deserialize_groups`), like the roles and the bound-unit sidecars; groups whose native group or units no longer exist are dropped at load.
5. **Map icon**: a single icon only at sea (`should_hide_individual_map_icon`), through the existing task-force army link; land behaviour stays native.
6. **Minimal panel**: a button that forms the group from the selection. Location to be chosen after reading the army header UI (`CArmyBadgeView`, `interface/leadergroups.gui`); use the interface skill and `docs/gui-interface-guide.md`; the editor project and a `.gui` change come with it.

## Run results (2026-11-26, lab `dev/labs/amph_lab_meu_group.sh`, own game session with the test save; Confirmed)
- Steps 1 to 3 work in the game. Six divisions of the test save (Special Operations Battalion, Marine Regiment, Reinforced Marine Regiment, Marine Expeditionary Unit) with roles given in memory: `mk_meu_form` created the group, created the native army "Amphibious Task Group #1" (key `100000035`) and moved all six divisions into it; `mk_meu_list` shows each as "in the MEU army" and the recipe fit (required INFANTRY and LOGISTICS filled, READY).
- A second form with the same divisions refuses all six ("already belongs to another MEU group").
- `mk_meu_detach` on one division: it went to its own army ("Detached ...", key `200000035`) and the group dropped from 6 to 5 divisions and from cohesion 100 to 86.
- `mk_meu_disband`: the registry entry is gone and the five divisions stay in the army.
- Persistence: the sidecar file holds the group and the members (`GRP` / `MEM` lines); reloading it (what a game load does) restores 1 group, 6 divisions, all still in the army.
- Not tested: pruning of a group whose division was destroyed, a save game made while a group exists (the native army key comes back at load only if the engine kept the army), the recipes other than DEFAULT.
- The lab picks divisions through the flow command `meupick` (a file) because clicks in the lab's game window changed the game selection in the first run.

## Next steps (in order)
1. ~~Runtime core, registry, persistence~~ done.
2. ~~Console commands and flow/lab commands~~ done.
3. ~~Army creation and assignment~~ done.
4. Panel button (needs the army header UI research).
5. Map icon at sea.
6. Test with a real save made after forming a group (key of the native army after load), and the recipes of other countries.

## Not decided / open
- Which army header or panel carries the button (research of the army UI pending).
- Whether the native group of a MEU is protected from the player's own regrouping (the command guard `amph_submit` already drops commands for bound units; MEU members are not bound yet).
- A MEU member that gets embarked is pulled into the task force army by `amph_army_sync` (Phase 7 decides which army wins).
