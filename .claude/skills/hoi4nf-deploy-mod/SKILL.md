---
name: hoi4nf-deploy-mod
description: How changed mod files reach the running game (the mod folder md-expansion/ inside this project), what needs a restart, the restart protocol with the owner, and the log pitfalls. Use before saying "done" about a .gui, .gfx, .dds or plugin change and before asking the owner to look at the game.
---
# Deploy and restart

1. **The loaded mod is `md-expansion/` inside this project** (`~/Documents/Paradox Interactive/Hearts of Iron IV/mod/md_expansion.mod` has `path=` to it; `/Users/caue/Workspace/md-expansion` is a symlink to it). Edit the files there directly; there is no second copy any more (`submod-missile-vls/` was retired on 2026-11-28; it stays in this project's git history). `md-expansion/` has its own git repository with uncommitted work of the owner and is ignored by this project's git: commit there. Keep a backup of what you overwrite in `$CLAUDE_JOB_DIR/tmp`. Docs: `docs/submod.md`.
2. **What needs a restart:** `.gui`, `.gfx`, `.dds`, `.yml` are read at game start; plugin code is loaded at start (`./hoi4nf install` first). Hooks list changes need `./hoi4nf build`. A change in an injected snippet needs none (`./hoi4nf inject`).
3. **Ask the owner before each restart** (an earlier "pode" does not cover the next one). Kill and start in separate commands: `pkill -f "MacOS/hoi4"`, then `nohup ./hoi4nf run --yes -- -continuelastsave > $CLAUDE_JOB_DIR/tmp/run.log 2>&1 &`. A foreground start blocks until the 120 s timeout.
4. **Do not run `./hoi4nf install` or `build` while the game runs if you need its log:** it deletes `build/game/modkit/modkit.log` and the running game then writes to an unlinked file nobody can read. Install, then restart, then read.
5. **After the start** wait for `hoi_14mbs` in `error.log` with a recent modification time (Monitor with an until-loop), then read `error.log` for the files you changed. Errors that were there before your change repeat in every start (for example the two `Malformed token: height` of `raid_selection_list` and `raid_instances`): compare with the previous backup in `build/logs_backup/`.
6. **Probes need the screen open:** an injector snippet that reads the raid manager answers "no raid manager" until the owner opens the raid window. Ask the owner to open it, then inject. Never use the UI driver while the owner uses the computer.
7. **Textures the owner changed:** ask which file is the latest; `~/Downloads` can hold several copies (`name (2).dds`) newer than the one in the mod.
