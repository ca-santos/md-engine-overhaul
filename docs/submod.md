# The submod `md-expansion/`

A normal Hearts of Iron IV mod folder: `descriptor.mod` (name `Millennium Dawn - Missile VLS`, depends on `Millennium Dawn: A Modern Day Mod`), `common/`, `events/`, `interface/`, `localisation/english/`. Its name is the `requires_mods` value of the `missile-system` plugin.

## What it contains
- Replacement copies (same path as the base files) of: `common/units/MD_missile_units.txt`, `common/units/equipment/modules/MD_ship_modules.txt`, `interface/naviesview.gui`, `interface/airselectionview.gui`, and the new `interface/mk_picker.gfx`, `localisation/english/MD_air_missile_ui_l_english.yml`. Contract and meaning of each value: `docs/activation-and-submod.md` and `docs/missile-system.md` section 1.
- The handshake warning: `common/on_actions/zz_mk_native_on_actions.txt` (weekly check: for a human player, if the global flag `mk_native_missile_vls_active` is missing and the warning was not shown yet, show the event), `events/mk_native_events.txt` (`mk_native.1`), `localisation/english/mk_native_l_english.yml`.
`sync.sh <Millennium-Dawn checkout>` refreshes the six replaced files from a checkout that contains the changes (the current source of truth is the `sub-missile-vls` branch of the Millennium Dawn repository).

## Handshake in one paragraph
While the plugin runs, its idle hook sets the global flag `mk_native_missile_vls_active` with a 3 game day expiry and refreshes it every game day. The submod's weekly on_action looks for the flag. A save made with the plugin and loaded without it loses the flag within 3 game days, then the player sees the event once. The flag token only exists for the game when a loaded script mentions it, which is the case when the submod is enabled; without the submod the plugin logs `P32 ... does not know the flag token` and sets nothing (the plugin should not be active then anyway).

## Install for testing (the launcher dir is NOT touched by the tools)
1. Create `~/Documents/Paradox Interactive/Hearts of Iron IV/mod/missile_vls.mod` with the descriptor fields plus `path="<absolute path of md-expansion>"` (see `md-expansion/missile_vls.mod.example`).
2. In the launcher, add the mod to the playset AFTER the base mod (its files must load later).
3. Start with `./hoi4nf run --yes`; `mk_status` must show `missile-system: ACTIVE (... all required mods enabled ...)` (not "forced").
The base mod in this machine's playset is named `Millennium Dawn: Developer Version`; the descriptor depends on the workshop name. Adjust `dependencies` in `descriptor.mod` if the launcher complains.

## Keeping it in sync
The submod replaces whole files. After every Millennium Dawn update: diff the six files against the base, merge upstream changes into the submod copies, run `sync.sh` from a checkout that has both, test.

## Status
Created 2026-11-17. The handshake mechanism (flag token found, flag set) was seen working in the real game with temporary copies of the three handshake files placed in the Millennium Dawn working tree (removed afterwards). Not tested: loading the submod through the launcher playset; the warning event firing (needs a week of game time with the plugin off); the interface/data files as an override (they are byte copies of the files already used by the working tree).

## AI files (2026-11-26)
`common/ai_strategy/mk_ai_missile_production.txt`, `common/scripted_effects/mk_ai_missile_effects.txt`, `common/on_actions/zz_mk_ai_missile_actions.txt` and the `ai_will_do` blocks in `common/raids/mk_ship_missile_strikes.txt` give the AI missile production, starting stock and ship raids (`missile-ai.md`). The game loads the same files from `md-expansion` (`md-expansion/`, `md_expansion.mod`); keep both copies equal.

## Status 2026-11-28: the standalone submod was retired
The text above describes the old standalone submod `submod-missile-vls/` (name `Millennium Dawn - Missile VLS`). It was moved out of the project: the game never loaded it, and everything now lives in the mod folder `md-expansion/` inside this project (`MD Expansion`, own git repository, ignored by this project's git; commit there). The old files remain in this project's git history (last state: the commit before the retirement).
- The game loads `md-expansion/` through `~/Documents/Paradox Interactive/Hearts of Iron IV/mod/md_expansion.mod` (`path=` points to it; `/Users/caue/Workspace/md-expansion` is a symlink to it; the previous copy is `/Users/caue/Workspace/md-expansion.old-20261127`).
- Balance tools moved with it: `md-expansion/tools/raid_balance.json` and `md-expansion/tools/apply_raid_balance.py` (writes `common/raids/` and `common/defines/` of the mod).
- The GUI editor installs into `md-expansion/` (target "Install to mod", env `GUI_EDITOR_MOD`, config key `modRoot`).
- The plugin `missile-system` activates with `MD Expansion` (`requires_mods` accepts either name).
- Files that only existed in the old submod and were left behind on purpose (nothing in the game depends on them): `common/defines/perf_defines.lua`, `sync.sh`, `missile_vls.mod.example`, `README.md`, and the three files that differed (`MD_missile_units.txt`, `MD_ship_modules.txt`, `descriptor.mod`; the `md-expansion/` versions are the ones the game reads).
