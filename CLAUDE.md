# CLAUDE.md (hoi4-new-features)

Native plugin layer for Hearts of Iron IV (macOS x86_64 build). Start with `README.md`, then `docs/README.md`. Skills are in `.claude/skills/` (index in its README).

Rules for work here
- Never write to `../hoi4.app` or to any game file. All builds go to `build/` (a local copy made by `./hoi4nf build`).
- A function has only one replacement across all plugins: run `./hoi4nf check` after touching any `hooks.tsv`.
- Hook list changed -> `./hoi4nf build`; only source changed -> `./hoi4nf install`.
- Test a plugin active and inactive. Single player only. Back up saves before tests that change stockpiles.
- Balance tables and tunable numbers go in `plugins/<plugin>/data/balance.json` (one file per plugin, defaults kept in the source, read with `nf_balance.h`), never only in C++ source: skill `hoi4nf-balance-data`, `docs/balance-data.md`.
- Keep facts in `docs/` (evidence levels Confirmed / Inferred), not in chat.
- English for code, logs and docs of this folder. Plain sentences, no marketing words.
- Do not publish `build/`, `local/`, saves or logs.
- Test without restarting: `./hoi4nf inject tools/inject/<file>.cc` (skill `hoi4nf-test-in-game`). Do not ask the owner to run repeated tests; reproduce and verify in the log yourself.
- **Research the code exhaustively BEFORE any in-game run, then run ONE batched test** that covers every plausible cause (skill `hoi4nf-research-before-test`, read it first). A run costs 4 to 5 minutes; the amphibious chips took about 40 runs because each one tested a single guess. Instrument all candidates in the same build, cover port/sea/stationary/sailing in one script, read all the output before the next change.
- Never use the UI driver (front, scroll, click, shot) while the owner uses the computer: it takes the mouse. Verify with the log, the injector and `screencapture -l <window id>` (`plugins/amphibious-ops/dev/labs/amph_lab11.sh`).
- Before a run check `modkit.log`: plugin loaded (`1 dylib(s)`), every hook line present, expected hook count; `./hoi4nf build` after any `hooks.tsv` change, `install` only for source changes.
- Hooks: never call an original while holding a lock (skill `hoi4nf-hook-safety`). Errors and fixes: `docs/troubleshooting.md`. Process lessons: `docs/lessons-learned.md`.
- The game loads the mod `md-expansion/` (inside this project, its own git repository, ignored here). Edit the files there directly (the old `submod-missile-vls/` was retired on 2026-11-28); `.gui`/`.gfx`/`.dds` are read at game start, restart after asking (skill `hoi4nf-deploy-mod`); the salvo panel is mapped in skill `hoi4nf-salvo-panel`.
- Follow the owner's corrections literally; say what was not found instead of assuming a game rule exists.
- Interface work (screens, widgets, tooltips, dropdowns, buttons, `.gui`, `.yml`, sprites): use the skill `hoi4nf-interface` and read `docs/gui-interface-guide.md`. Run `python3 tools/gui_check.py` before asking for a run and read `error.log` after a start. **Every important interface finding must be recorded in `docs/gui-interface-guide.md` (section, evidence level, findings log) and the skill `hoi4nf-interface` updated in the same change.**

Diagnostics and tests are kept (owner decision 2026-11-23)
- Do not delete a plugin's diagnostics, lab scripts or injector snippets when a feature is finished: new features reuse them. Put them in `plugins/<plugin>/dev/` (`dev/README.md` describes the layout: `*.inc` diagnostic entry points included by the plugin source, `inject/` snippets, `labs/` scripts). Production code only keeps small switches (`volatile int` exports).
- New probes and labs go into that folder, not into temporary files. Example: `plugins/amphibious-ops/dev/`.
