# Resume here

## State at the time of writing (2026-11-18)
- Repository: `hoi4-new-features/` (not a git repository yet). Core loader, plugin system with playset gating, `mk_status`, plugin self-tests, handshake flag, three plugins (`missile-system`, `peace-safeguard`, `dev-research`), a submod folder (out of scope for this plan), docs, skills. Everything runs on macOS x86_64 (Rosetta), game build 1.19.4.2 (rev `2da5`, executable UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`).
- Hooks are declared with raw addresses in `plugins/*/hooks.tsv` and `core/hooks.tsv`; structure offsets are literals in the plugin sources. This is what the plan replaces.
- A Windows copy of the game exists at `~/Pictures/WindowsGame/Hearts-of-Iron-IV/Hearts of Iron IV` (version 1.19.5.0, rev `7c6c`). It is a third-party repack: study only. The reference for anything published is the official Steam depot.
- The Ghidra export of the macOS executable is in `re-lab/out/` (index `hoi4_index6.tsv`, pseudo-C in `out/src/`). No Windows export exists yet.

## Prerequisites to gather before M0
1. Your Steam account login with two-factor access (you run `steamcmd`; nobody else should).
2. About 60 GB free for the Windows depot plus Ghidra projects, on a volume you choose.
3. A way to run Windows: a PC, or a Windows VM (UTM or Parallels). Decide before M4.
4. Ghidra (the version used before is recorded in `re-lab/NOTES.md`) and Java for headless runs.
5. A copy of the macOS 1.19.4.2 executable stored outside the Steam folder (Steam may update it): `hoi4.app/Contents/MacOS/hoi4` plus `libPDXSDK.dylib`. Record `shasum -a 256`.

## First commands (M0)
```
# 1. keep the macOS reference
mkdir -p ~/hoi4-refs/macos-1.19.4.2 && cp "<game>/hoi4.app/Contents/MacOS/hoi4" ~/hoi4-refs/macos-1.19.4.2/ && shasum -a 256 ~/hoi4-refs/macos-1.19.4.2/hoi4 > ~/hoi4-refs/macos-1.19.4.2/SHA256
# 2. official Windows depot (assumed to work for an owned game; untested here)
steamcmd +@sSteamCmdForcePlatformType windows +force_install_dir ~/hoi4-refs/windows-latest +login <account> +app_update 394360 validate +quit
# 3. record the version and hash
cat ~/hoi4-refs/windows-latest/hoi4_rev.txt; shasum -a 256 ~/hoi4-refs/windows-latest/hoi4.exe
```
Then follow `07-phases-and-tasks.md` from M0.

## Where the existing knowledge lives
- Engine facts and offsets: `../engine-facts.md`. Every offset used by the plugins is listed there or in the plugin sources and must be turned into a named entry of a binding file in M1.
- How the loader and hooks work today: `../architecture.md`. The patcher: `core/tools/patch.py`.
- What was verified and what was not: `../verification-log.md`.
- Previous decisions and rejected options (Wine, recompilation): `../platform-notes.md`, `re-lab/RECOMPILACAO.md`.
