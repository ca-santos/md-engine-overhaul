# Documentation index

| File | Read it when |
|---|---|
| `architecture.md` | you want to understand how core, plugins, hooks and the playset gating fit together |
| `operations.md` | you build, install, run, read logs or debug a failed start |
| `plugin-guide.md` | you write or change a plugin |
| `plugin-manifest.md` | you need the exact `plugin.json` / `hooks.tsv` rules |
| `activation-and-submod.md` | you create the submod that depends on a plugin (the two-dependency model) |
| `engine-facts.md` | you hook game code: object layouts, calling conventions, GUI patterns, verified offsets |
| `missile-raids.md` | raids from missile ships: pooled requirement, salvo panel, reservation, success chance, injector |
| `raid-balance.md` | the balance of the strike raids (preparation, re-enable, AI rhythm): principles, the table, how to re-apply it after a base mod update |
| `balance-data.md` | you add or change a balance table or tunable number: where it lives (`plugins/<id>/data/balance.json`), format, loader, defaults, reload, test |
| `missile-air-launch-plan.md` | air-launched missile raids: plan, owner decisions, balance v3, Phase 0 results, open points |
| `missile-ai.md` | AI support for missiles: what the AI does, files, switches, how to test, review of errors and performance |
| `missile-ai-research.md` | the readings behind the AI support (wings, stock, production lines, deploy command, forced-war raids) with evidence levels |
| `missile-ship-logistics.md` | no resupply at sea, trips to port, reload; what the game does and does not have |
| `troubleshooting.md` | errors met and how they were solved (crashes, deadlock, stale caches, tooling) |
| `lessons-learned.md` | process rules and reverse engineering findings from the long session |
| `missile-system.md` | you need the full reference of the first plugin (data, formulas, UI) |
| `platform-notes.md` | you want to port to Windows or Linux, or survive game updates |
| `cross-platform/README.md` | you execute the cross-platform work: specs, tasks M0 to M9, tests, risks, resume instructions |
| `cross-platform-plan.md` | you plan macOS, Windows (and Linux) support with one plugin code base (option C) |
| `gui-editor.md` | you work on the browser GUI layout editor (grid, component packs, icons, JSON to `.gui`) |
| `gui-interface-guide.md` | ANY interface work: .gui rules, sprites, localisation, native widget control, tooltips, buttons, dropdowns, diagnostics, findings log, update protocol |
| `gui-dropdown.md` | you need a dropdown (`dropDownBoxType`) in a submod screen: structure, engine object, how the designer fills it, recipe for a plugin |
| `amphibious-meu-phase4.md` | Grupo MEU Phase 4: owner decisions, division -> template link, army primitives, design and next steps |
| `division-designer-panel.md` | the MEU panel in the Division Designer: template id and role storage, tooltip interface `view+0x38`, role dropdowns, .gui rules learned |
| `submods.md` | third-party Steam Workshop mods as submods: `tools/submod.py` flow, policy, the Millennium Dawn New Companies status, open points |
| `roadmap.md` | you plan the next steps |
| `migration-from-relab.md` | you come from `re-lab/modkit` and want to know what moved |
| `submod.md` | you install, update or test the submod in `md-expansion/` |
| `legal-and-distribution.md` | you think about sharing the tool |
| `verification-log.md` | you want the evidence of what was tested |

Skills for Claude Code are in `../.claude/skills/` (see its README).

**Process rule (read before any in-game test):** `lessons-learned.md` section 7 and the skill `hoi4nf-research-before-test`: exhaust the code search first, then run one batched test; never use the UI driver while the owner works.
| `amphibious-meu-plan.md` | Grupo MEU evolution plan, verified Passo 0 facts, and open balance items |
| `shared-plugin.md` | how `plugins/shared/` dispatches hooks and GUI helpers across multiple plugins |
| `amphibious-lag-report.md` | main-thread lag from the national lift scan (`get_player_national_lift`), measured 2026-11-23 in another worktree; evidence, suspected causes, suggested fixes, how to turn the plugin off.
| `perf-base-feature-audit.md` | audit of base HOI4 and DLC features unused, neutralized, or leaking in Millennium Dawn (files, defines, DLCs, engine hooks) for performance optimization.
| `air-overhaul-awacs.md` | `air-overhaul` plugin phase 1: 1-aircraft AWACS wings, 6x cost & bonus, stand-off radar orbit, and combat isolation |
| `spectator-testing.md` | `spectator-lab` plugin: autonomous AI-vs-AI spectator runs, `-start_tag`/`observe.cc`, flag TTL re-arming, crash auto-restart, and log parsing |

- `amphibious-open-tests.md`: what the amphibious plugin implements but has not been tested yet (keep it up to date).
