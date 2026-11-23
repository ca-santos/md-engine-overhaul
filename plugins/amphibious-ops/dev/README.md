# amphibious-ops: dev folder (diagnostics, lab scripts, injector snippets)

Decision (owner, 2026-11-23): diagnostics and tests are **kept**, not removed after a feature is done. New features reuse them. They live here so that the plugin source stays readable and a release can still ship without running any of them.

## Layout
- `amph_dev.inc`: diagnostic and lab entry points compiled into the plugin (included at the end of `../src/amphibious_ops.cc`, inside `extern "C"`). Nothing runs unless a lab calls it: chip dump and tooltip test, dim diagnostic, `mk_amph_test_*` (lift loss, task force gone, reload, orphan, notify, snapshot, war flag, sea probe, picker click/dump, task force positions), `mk_amph_rows_dump`.
- `inject/`: injector snippets run with `./hoi4nf inject plugins/amphibious-ops/dev/inject/<file>.cc`. `amph_flow.cc` is the main one: it reads one command from `/private/tmp/nf_flow_cmd` (`sel`, `embark`, `disembark`, `land`, `seltf`, `tf`, `tfsea`, `seaprobe`, `war`, `landlab`, `pickclick`, `pickdump`, `unitsea`, `perflog`, `reload`, `orphan`, `adopt`, `rows`, ...) and calls the plugin exports. The other snippets are the early read-only probes of the engine notes (sections 7-11).
- `labs/amph_lab*.sh`: one automated game session each (restore the test save, start the game, run flow commands, read the log, kill the game, restore the save and the owner's sidecars). `amph_lab34.sh` (orphan and adopt), `amph_lab36.sh` (beach landing with a real war), `amph_lab37.sh` (landing picker) are the current references; older labs document earlier questions and still run.
- Diagnostics that are interleaved with production code stay in `../src/amphibious_ops.cc`, switched by variables (`mk_amph_chip_log`, `mk_amph_orgtrace`, `mk_amph_perf_log`, `mk_amph_dim_*`, `mk_amph_force_hostile`, `mk_amph_land_prep`, `mk_amph_land_prep_pct`), all `volatile int` exports that the flow injector sets.

## Rules
- One lab at a time, never two games; labs back up and restore the owner's save and sidecar files. Read `docs/lessons-learned.md` section 7 and the skill `hoi4nf-research-before-test` before writing one: research the code first, batch every scenario in one run.
- Labs never use the UI driver (it takes the mouse).
- A new feature adds its probes here (a function in `amph_dev.inc`, a command in `inject/amph_flow.cc`, a lab script), not in a throw-away file.
