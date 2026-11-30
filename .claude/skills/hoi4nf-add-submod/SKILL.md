---
name: hoi4nf-add-submod
description: Add or update a third-party Steam Workshop mod as a submod of this project - copy it, check it against the base mod, record every correction in submod.json, make the icons, apply it to md-expansion/addon/<id>/, and keep it in sync after a Steam update. Use when the owner gives a Workshop mod to bring in, when a submod fails tools/submod.py check, or after a base mod update.
---

# Add a third-party submod

The flow lives in `tools/submod.py` (add, check, apply, remove, list) and `tools/submod_icons.py`. Read `docs/submods.md` first.

## Rules
- The workshop copy in `submods/<id>/source/` is never edited. Every correction is an entry in `submods/<id>/submod.json` (`patches`), with a reason.
- Output goes to `md-expansion/addon/<id>/` (a subfolder). Never write into the mod root of `md-expansion/`.
- A file that replaces a base file is NOT copied (policy `keep_base`). Keep base art and base definitions when they collide; move the submod's own content with `import_block` or list it in `accepted_drops` with the reason.
- Equipment, sprite and chassis names in `need`, `sprite` and `transport` must exist in the base. Map the old names by meaning (for example `command_control_equipment` -> `cnc_equipment_type`) with `rename_word`.
- A new company is unlocked like its base model: `active = yes` models are available from the start; `active = no` models are unlocked by a technology's `enable_subunits`. Use `take_base` + `add_enable_subunits` to add the key to that technology.

## Steps
1. Find the Workshop folder: `steamapps/workshop/content/394360/<id>`.
2. `python3 tools/submod.py add <folder> --id <slug> --name "<name>"`.
3. `python3 tools/submod.py check <slug>` and read every ERROR. Fix each one with a patch, not by editing `source/`.
4. Icons: list `icons` in `submod.json` (copy a base counter, add a label) and run `python3 tools/submod_icons.py <slug>`.
5. Version: set `descriptor` in `submod.json` (`supported_version` of the base, submod revision).
6. `python3 tools/submod.py apply <slug>`, then `git -C md-expansion status` (the addon is untracked there; commit only when the owner asks).
7. Loading: `plugins/submod-loader/` mounts every folder in `md-expansion/addon/<id>/` automatically at startup when `MD Expansion` is enabled (`FUN_102667380` -> `FUN_102c5ede0`), placing addons at `search_path[0]` ahead of base `replace_path` filters without writing to `~/Documents` or the playset. Check `setup.log` (`SubUnit loaded`), `error.log`, and `modkit.log` after one batched run (skill `hoi4nf-test-in-game`).

## After a Steam update
Run `add` again into a new slug only if the workshop id changed. Otherwise replace `source/` by copying the new folder, then `check` (the patches show what broke) and `apply`. A base mod update can change `base_defs`; re-run `check` after every base update and re-take base copies (`take_base`).

## Known traps
- A base file copy (`take_base`) overrides the whole base file in the addon: it goes stale when the base updates.
- `rename_sprite` and `rename_word` run in list order: put renames after `import_block` so imported blocks are renamed too.
- A `spriteType` on one line is removed by `remove_sprite_type` on its own line.
- Some base icons point to missing textures (for example `support_unit_logistics_company_icon.dds`). Check the file exists before using it as an icon source.
- Module categories (such as `helicopter_chassis_type`) are NOT equipment types/archetypes in `need`/`essential`: transport helicopters in MD 2.0.3 use `heavy_tank_amphibious_chassis`.
- `essential = { ... }` only accepts equipment names, never `= number`.
- Avoid writing into `md-expansion/` root: keep each addon in `md-expansion/addon/<id>/` so `submod-loader` mounts it cleanly.
