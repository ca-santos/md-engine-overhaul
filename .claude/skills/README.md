# Skills for hoi4-new-features

| Skill | Use it when |
|---|---|
| `hoi4nf-add-plugin` | creating or changing a plugin (scaffold, manifest, hooks, build, test, activation) |
| `hoi4nf-shared-hooks` | promoting or consuming hooks and GUI utilities shared across plugins (`plugins/shared/`, `nf_shared.h`) |
| `hoi4nf-find-function` | you need to find which game function does something and hook it safely |
| `hoi4nf-probe-session` | you need runtime evidence: logging probes, screenshots, key presses, reading `modkit.log` |
| `hoi4nf-interface` | ANY work on screens, widgets, tooltips, dropdowns, buttons, .gui/.yml, sprites, interface diagnostics; also where interface findings must be recorded |
| `hoi4nf-gui-binding` | adding or changing interface elements that native code drives (buttons, visibility, text, tooltips, shortcuts) |
| `hoi4nf-submod-contract` | creating or updating the submod that goes with a plugin (data, gui names, activation name) |
| `hoi4nf-port-platform` | extending to Linux or Windows, or making hooks survive a game update |
| `hoi4nf-cross-platform` | executing or continuing the cross-platform plan (nf API, bindings, Windows backend, installers) |
| `hoi4nf-gui-editor` | working on or using the browser GUI layout editor (grid, component packs, icons, sprite sheets, .gui export) |
| `hoi4nf-inject` | you want to test or inspect the running game without restarting it |
| `hoi4nf-binding-update` | a new game build appeared or a new platform needs a binding file |
| `hoi4nf-division-designer` | changing the Division Designer screen: MEU panel, roles by template id, dynamic tooltips, role dropdowns, equipment button |
| `hoi4nf-release-check` | before sharing anything outside this machine |

Each skill points to the documentation in `docs/` instead of repeating it. Keep them short; update the docs, not the skill, when facts change.
| `hoi4nf-test-in-game` | testing without restarting or bothering the owner: launch loop, injector, driver, saves, logs |
| `hoi4nf-hook-safety` | writing or editing any hook (locks, threads, re-entrancy, return address) |
| `hoi4nf-ghidra-recipes` | reading the game executable: decompile, callers, strings, field stores |
| `hoi4nf-raid-system` | changing raids, the salvo panel, reservations, the raid scripts |
| `hoi4nf-ship-logistics` | resupply at sea, trips to port, reload, ship and fleet hooks |
| `hoi4nf-research-before-test` | before ANY in-game run: exhaust the code search first, then one batched test that covers every plausible cause |
| `hoi4nf-troubleshooting` | a crash, a freeze or a feature that does nothing: index of known errors and checklists |
| `hoi4nf-add-plugin`, `hoi4nf-test-in-game`, `hoi4nf-research-before-test` | Convention for diagnostics: keep them. A plugin's probes, lab scripts and injector snippets live in `plugins/<plugin>/dev/` (never deleted when a feature is done, reused by the next feature); see `plugins/amphibious-ops/dev/README.md` |
