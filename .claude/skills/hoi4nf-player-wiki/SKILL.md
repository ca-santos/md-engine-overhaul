---
name: hoi4nf-player-wiki
description: Write and maintain the player wiki of the plugins (how each new system works and how to use it), in English and Brazilian Portuguese, with numbers taken from the data files and statements checked against the code. Use when a feature is finished or changed, when the owner asks for the wiki, or before sharing the mod with players.
---

# Player wiki

The wiki is for **players**, not developers: what a system is, what it needs, how to use it step by step, how it works (rules and numbers), what it does not do yet. Developer facts stay in `docs/` (evidence levels, addresses, hooks); the wiki never contains addresses, hook names, offsets or log lines.

## Where
`wiki/` at the repository root (create it on first use):
- `wiki/README.md`: index and status table (one line per system: page, last verified date, state).
- `wiki/en/<system>.md` and `wiki/pt-br/<system>.md`: same structure, same file name. Brazilian Portuguese is a first-class language, not a translation afterthought.
- `wiki/CHANGELOG.md`: date, systems touched, commit. Tells the next run what changed since.
- `wiki/img/`: only screenshots of the mod's own interface the owner took; never game art beyond what a screenshot shows (`hoi4nf-release-check`).
This is the one exception to "English only" in this folder: the wiki is player-facing and bilingual (en + pt-br). Code, logs and the rest of the docs stay English.

## Systems that get a page (player-facing only)
| System | Plugin / submod | Sources of truth |
|---|---|---|
| Amphibious operations: embark, land, beach landing, ship slots | `amphibious-ops` + `md-expansion` | `plugins/amphibious-ops/README.md`, `data/meu_config.json` (`ship_modules`), `src/meu_ships*.{h,inc}` |
| Expeditionary Unit (formation, roles, doctrine, designer, army button, effects) | `amphibious-ops` | `data/meu_config.json` (`roles`, `role_unlock`, `recipes`, `effects`), `docs/amphibious-meu-phase4.md` |
| Ship designer: amphibious deck modules, techs that unlock them | `md-expansion` | `common/units/equipment/modules/MD_ship_modules.txt`, `common/technologies/`, `localisation/` |
| Missile ships and raids | `missile-system` | `docs/missile-system.md`, `docs/missile-raids.md` |
| Peace conference commands | `peace-safeguard` | its README |
Do not write pages for `crash-watch`, `dev-research`, `perf-optimizer`, `shared` (developer tools).

## Rules for every statement
1. **Trace it.** Each rule, number or button name comes from the code, a data file, a localisation key or a test. If you cannot point at the source, do not write it.
2. **Numbers from data, never by hand.** Balance tables of a plugin are in `plugins/<id>/data/balance.json` (skill `hoi4nf-balance-data`): read them from there. Run `python3 tools/wiki_tables.py [--lang en|pt]` (prints markdown tables from `meu_config.json` and the `.yml` names: role unlocks and width caps by tech, ship deck slots, role effects, support ships, recipes) and paste its output. A number in a page that the script cannot produce needs a source line in a comment.
3. **UI text exactly as in the game.** Quote buttons, tabs and labels from the localisation files (`md-expansion//localisation/<lang>/mk_*.yml`), in the language of the page. The player-facing name is **Expeditionary Unit** (en) and **Unidade Expedicionária** (pt-br); the short label is `ExU` / `UEx`. Internal names (`MEU`, `mk_meu_*` console commands) appear only in the console-commands section.
4. **Say what is not real yet.** Mark every feature with one of: `Tested in game`, `Implemented, not tested`, `Shown but not active yet` (the `implemented` flags of `effects.stats` and `docs/verification-log.md` decide). Never describe an inactive effect as working.
5. **Player voice, plain sentences, no marketing words.** Short steps, one action per step, what the player should see after each step.
6. **Single player only** and the activation requirement (the plugin only works with the submod enabled in the playset) are stated on every page that needs them.

## Page template (both languages)
1. One-sentence summary.
2. Status line (rule 4) and requirements (mods, techs, DLC, single player).
3. How to use: numbered steps with the exact button names; what appears on screen.
4. How it works: rules and numbers (tables from the script); worked example with real values.
5. Tips and common mistakes (the refusal messages the game shows and what fixes them: take them from the `MK_AMPH_ERR_*` keys).
6. Not active yet / known limits.
7. Console commands (only commands that exist; check `MK_COMMAND` in the sources).

## Workflow
1. Read `wiki/CHANGELOG.md` and `git log --oneline` since its last entry to list the systems that changed. First run: every system in the table.
2. Read the sources of truth of those systems (table above); read the plugin source only to confirm a rule you cannot see in data.
3. Generate the tables (`tools/wiki_tables.py`).
4. Write `wiki/en/<system>.md`, then `wiki/pt-br/<system>.md` from the same outline; keep numbers and button names identical to the data and loc files.
5. Verify: every button/label quoted exists in the matching `.yml` (grep it); every console command exists; every state label matches the verification log; no addresses or hook names (`grep -n "0x1\|hook" wiki`).
6. Update `wiki/README.md` (status table) and `wiki/CHANGELOG.md`. Report to the owner: pages written, and the list of statements you could not verify.

## Update triggers
| Change | Update |
|---|---|
| `meu_config.json` numbers (slots, effects, caps, unlocks) | rerun the script, refresh the tables of the affected pages |
| New or changed button, tooltip or message (`.gui`, `.yml`) | the "how to use" steps and quoted labels |
| A stat gets `implemented: true` | change its state line from "not active yet" |
| New tech, module or ship type | ship designer page and the amphibious page |
| New console command | the commands section |

## Done when
Both languages exist for every touched system, tables come from the script, every claim has a source or an explicit "not verified" mark, and the README index and changelog are current.
