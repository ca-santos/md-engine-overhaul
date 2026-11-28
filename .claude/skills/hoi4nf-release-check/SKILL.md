---
name: hoi4nf-release-check
description: Checklist before sharing the native layer, a plugin or the submod outside this machine - what may be published, what must never be, versioning, documentation and tests. Use when preparing a repository, a release or a message that includes files from this project.
---

# Release check

Read `docs/legal-and-distribution.md`. This is not legal advice.

## Never publish
- `build/` (patched executable, mirrored game root), any game file, screenshots with game assets beyond what is needed.
- Anything under `local/`.
- Saves, logs with personal paths, `dlc_load.json` or the launcher database.

## Check
1. `git status` shows only intended files; `.gitignore` covers `build/`, `.venv/`, `local/`.
2. `./hoi4nf test` passes; `./hoi4nf check` has no errors.
3. Every plugin has `version`, `game_builds` and a README with verified vs not verified; `docs/verification-log.md` is current.
4. The README states the limits: one build, macOS only, single player, local patched copy.
5. The submod description says the native layer is required for the behaviour.
6. Decide what the address files are worth: `hooks.tsv` and `core/include/defines_storage.h` are derived from the executable; publish them only after thinking about it (`docs/legal-and-distribution.md`).
7. Licenses: add one for the tool; confirm the base mod's license for the submod files that copy its content.
8. Version bump and a short changelog entry per plugin.
9. `plugins/<id>/data/balance.json` is part of the source and is published with the plugin (it holds the owner's balance); an override under `~/Documents/Paradox Interactive/.../nf_data/` and the installed copy in `build/` are not. Check that the file parses and that the numbers in the wiki come from it (`docs/balance-data.md`).
