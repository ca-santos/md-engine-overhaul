# hoi4-new-features

A native layer that adds features to Hearts of Iron IV that the game's script language cannot express, packaged as **plugins**. A plugin is only active when the mod it belongs to is enabled in the playset. The first plugin implements real missiles for launcher ships (submarines and VLS surface ships) for Millennium Dawn.

Status: steps 1 and 2 of the roadmap are done (2026-11-17): plugin system with playset gating, `mk_status`, plugin self-tests, handshake with the submod, and a first version of the submod in `md-expansion/`. The core and the plugin system work on macOS x86_64 (Rosetta on Apple silicon), one game build. Windows and Linux are not supported yet (`docs/platform-notes.md`).

## The idea in one picture

```
 Steam game (untouched)         hoi4-new-features (this folder, no game code)
 hoi4.app  --copy+patch-->  core: loader (libmodkit.dylib) + mk_core         always loaded
                            plugins/<id>/...dylib                           loaded only if the rule in plugin.json holds
 your playset (dlc_load.json) ---- decides which plugins are active (by mod name)
 submod (data + interface, depends on the base mod) ---- needs the plugin; the plugin needs the submod
```

- **Core** (`core/`): the loader that runs inside the patched copy of the executable, the patcher, the SDK headers, the console command table (`mk_core`).
- **Plugins** (`plugins/<id>/`): `plugin.json` (manifest), `hooks.tsv` (which game functions it replaces), `src/` (C++), `README.md`.
- **Activation**: `always`, `requires_mods` (all listed mod names must be enabled in the playset), or `manual` (only forced by `local/local.json` or the `NF_ACTIVATE` variable).
- **Local tools** (`hoi4nf`, `tools/nf_plugins.py`): check, build, install, run.

## Quickstart (macOS, APFS, Steam running, game installed in the parent folder)

```
cd hoi4-new-features
./hoi4nf setup      # once: python venv (capstone) or reuse re-lab's, checks clang
./hoi4nf test       # offline tests (playset parser, loader compiles, plugin manifests)
./hoi4nf build      # once, and again whenever ANY hooks.tsv changes: patched executable copy + mirrored game root (APFS clones, no extra space)
./hoi4nf install    # compile core + plugins, write plugins.runtime (repeat after every source change)
./hoi4nf run --yes -- -continuelastsave
./hoi4nf status     # plugins, activation decisions of the last run
```

The log is `build/game/modkit/modkit.log`. Search it for `plugin ` lines: each plugin says ACTIVE or inactive and why. In the game console (key `) type `mk_status` for the same list.

For development without the submod, force plugins in `local/local.json` (not versioned): `{ "force_active": ["missile-system", "dev-research"] }`. Environment overrides for one run: `NF_ACTIVATE=id1,id2`, `NF_DEACTIVATE=id1`, `NF_USERDIR=<fake user dir with dlc_load.json>`.

## What is in the folder

| Path | Content |
|---|---|
| `core/` | loader (`src/loader.c`, `src/nf_playset.h`), patcher (`tools/patch.py`), SDK (`include/`), console table (`mods_src/mk_core.cc`), templates, offline tests |
| `plugins/missile-system/` | missile launchers and VLS combat plus the Air Wings by Base interface additions |
| `plugins/peace-safeguard/` | console commands to leave a stuck peace conference (`mk_pc_exit`, `mk_pc_pass`, `mk_pc_status`) |
| `plugins/dev-research/` | developer probes and the in-process screenshot/key driver (manual activation only) |
| `md-expansion/` | the Hearts of Iron IV mod the game loads (data, interface, localisation, handshake warning; its own git repository, ignored here); it replaced the old `submod-missile-vls/` on 2026-11-28 |
| `docs/` | all documentation (index in `docs/README.md`) |
| `.claude/skills/` | skills for working on this project with Claude Code |
| `tools/nf_plugins.py`, `hoi4nf` | plugin tooling and the command line |
| `local/`, `build/` | machine specific (ignored by git) |

## Honest limits

- One game build (executable UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`), macOS only. On any other build the loader aborts with a clear message instead of corrupting anything.
- Single player only. Changing synchronized state breaks multiplayer checksums.
- The patched executable is a local copy built from your own install. Nothing here is a game file; do not redistribute the build folder.
- The first plugin was verified in the real game by the author; see `docs/verification-log.md` for exactly what was and was not tested.
