# Operations: build, install, run, logs, troubleshooting

## Commands (`./hoi4nf`)
| Command | What it does | When |
|---|---|---|
| `setup` | venv with capstone (falls back to re-lab's venv), checks clang and the function index, creates `local/local.json` | once |
| `check` | validates every `plugin.json` and `hooks.tsv`, detects duplicate hook names and addresses | any time |
| `list` | plugins, versions, activation rules, local forcing | any time |
| `test` | offline tests: playset parser unit test, loader compiles, manifests valid | before a commit |
| `build` | merged hook list, patched executable copy, mirrored game root (APFS clones), verification | once, and after ANY hook list change |
| `install` | compiles core mods and all plugins, writes `plugins.runtime`; warns if the hook lists changed since `build` | after every source change |
| `run --yes [-- args]` | starts the patched game (backs up the logs, truncates `modkit.log`) | testing |
| `run-prod --yes [-- args]` | starts the patched game in prod mode (`NF_PROD=1`: ignores `local/local.json` `force_active`, disables `dev-research`, disables runtime injector/probes and dev env overrides) | playing |
| `inject <file.cc>` | loads a compiled snippet into the RUNNING game, no restart | tests and probes |
| `status` | environment, plugins, last activation decisions | any time |
| `new-plugin <id>` | scaffolds `plugins/<id>` from the templates | new feature |
| `gui [test\|build\|stop]` | starts the browser GUI layout editor (`tools/gui-editor`, http://localhost:5174); `test` runs its tests | editing interface layouts, see `gui-editor.md` |
| `clean` | removes `build/` | rarely |

## Files and variables
- Function index: `re-lab/out/hoi4_index6.tsv` (override with `NF_INDEX`). It is the Ghidra export of function names, addresses and sizes; the patcher uses it for sizes and for hooks given by name.
- Log: `build/game/modkit/modkit.log` (append mode; `run` truncates it). Override with `MODKIT_LOG`.
- Per-run overrides: `NF_ACTIVATE`, `NF_DEACTIVATE`, `NF_FAIL_SELFTEST=<id>` (forces a self-test failure, to test the disable path), `NF_USERDIR` (user directory with `dlc_load.json`, default `~/Documents/Paradox Interactive/Hearts of Iron IV`).
- `mk_status` in the game console lists the plugins and their state. The missile plugin also has `MK_HANDSHAKE=off` (do not set the handshake flag).
- Plugin settings are plugin specific environment variables (for the missile plugin: `docs/missile-system.md` section 10).

## Reading the log
Look for these lines in order:
1. `modkit loaded (pid N)`, `executable matches (UUID ...); 58 hook(s) in the manifest`.
2. `plugins: N enabled mod(s) in the playset, M name(s) known`. If `dlc_load.json not found` appears, no mod is considered enabled (only forced plugins load).
3. `plugin <id>: ACTIVE|inactive (<reason>)`. Reasons: `activation=always`, `all required mods enabled (...)`, `forced (...)`, `required mod not enabled: "<name>"`, `disabled by NF_DEACTIVATE`, `activation=manual (needs forcing)`.
4. `hook <name> -> plugin <id>/<file>.dylib` for each hook bound; `WARNING: ... already has a replacement` means two dylibs define the same hook (the first wins).
5. Plugin lines (the missile plugin writes `P10` ... `P31` lines).

## Troubleshooting
| Symptom | Likely cause and fix |
|---|---|
| `ERROR: a hoi4 process is already running` | another instance; close it (a leftover from a test: `kill -9 <pid>`) |
| Black window at start | the mirror is incomplete (a nested clone); `./hoi4nf build` retries the cleanup and `mirror_check` refuses incomplete mirrors |
| `FATAL: executable does not match the manifest` | the game updated; rebuild with `./hoi4nf build`. If the UUID changed the hook addresses are probably wrong; see `platform-notes.md` |
| Plugin inactive but you expect it active | compare the exact `requires_mods` string with the descriptor's `name="..."` (case and punctuation matter) and check that `dlc_load.json` lists the mod; use `NF_USERDIR` to test with a fake playset |
| Plugin hooks never run | the hook is not in `hooks.tsv`, or the lists changed after the last `build`; `install` prints a warning in that case |
| Load hang or SIGSEGV on a worker thread at load (roughly 1 in 13 loads, also in the unmodified build) | unsolved game issue; retry the start. The re-lab scripts `tools/observer_session.sh` and `tools/run_with_retry.sh` relaunch automatically |
| `SELF-TEST FAILED` / `DISABLED by a failed self-test` in the log | the executable does not match what the plugin expects (game update or another build). Read the message; do not force the plugin. See `platform-notes.md` |
| Typing in the game console while it is not focused | the typed letters become map hotkeys; open the console with the key first and check with a screenshot before typing |
| Peace conference window stuck | in the game console type `mk_pc_exit` (plugin `peace-safeguard`). Typing `ai` in the console turns the AI off and can deadlock a conference; type it again to turn it back on |

## Saves and safety
`run` backs up the game logs. It does not back up saves: tests of the missile plugin can consume real missiles in the save; keep copies in `~/Documents/hoi4-save-backups`.

## Injector (no restart)
`./hoi4nf inject <snippet.cc>` loads a compiled snippet into the running game on the main thread and prints its `INJ` log lines. See `docs/missile-raids.md` and `plugins/missile-system/src/nf_inject.h`. The game must have been started with the current `install` (the receiver is part of the missile plugin).
