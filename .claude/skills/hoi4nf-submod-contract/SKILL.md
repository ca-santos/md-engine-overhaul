---
name: hoi4nf-submod-contract
description: Create or update the Hearts of Iron IV submod that accompanies a native plugin - descriptor name and dependency, data stats the plugin reads, gui element names it looks up, localisation, and the activation name in plugin.json. Use when starting the submod, renaming it, or when a plugin starts reading new data.
---

# Submod contract

Read `docs/activation-and-submod.md` and, for the missile plugin, `docs/missile-system.md` section 1.

## Checklist
1. `descriptor.mod`: `name` equals the `requires_mods` entry in `plugins/<id>/plugin.json`; `dependencies` lists the base mod's exact name. If the submod is published, prefer the file stem (`ugc_<id>`) as the activation key.
2. Data the plugin reads (for `missile-system`): `submarine_carrier_size` and `strategic_attack` on the VLS and anti-air modules as cell counters; `add_equipment_type = missile_launcher` and `allow_equipment_type`; sub-unit wing sizes 4. Never reuse those two stats for another purpose.
3. GUI: every element name the plugin looks up exists in the shipped gui files (`mk_*`, `air_base_missile`, `btn_ship_air`, `btn_ship_missile`) and the sprite `GFX_mk_active_tile`. Search the plugin source for string literals passed to the lookup calls to get the list.
4. Localisation: English keys for every `MK_*` text and tooltip. Only English files in the base mod's repository rules; a submod may add other languages.
5. Redefinition rules: redefining a module, sub-unit or gui window replaces the whole definition; keep copies in sync with the base mod.
6. The description of the submod must say that it needs the native layer for its behaviour and what happens without it.

7. The handshake: keep `common/on_actions/zz_mk_native_on_actions.txt`, `events/mk_native_events.txt` and the localisation in the submod. The flag name must match the plugin (`mk_native_missile_vls_active` for `missile-system`); a script must mention it or the game does not know the token. `submod-missile-vls/` is the worked example; `docs/submod.md` explains install and sync.

## Verify
- With the submod enabled and the plugin installed: `modkit.log` says `plugin <id>: ACTIVE (all required mods enabled (...))`.
- Without the plugin: the game loads, no errors in `error.log` about the new data.
- With the submod disabled: the plugin is inactive and the game is vanilla (compare a combat or a screen).
