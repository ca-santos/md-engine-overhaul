---
name: hoi4nf-missile-ai
description: How the AI uses the missile system in hoi4-new-features (production strategies, starting stock, wing creation for launcher ships, ship raids) and how to read, test and change it. Use when touching mk_aiwings.h, the AI strategy or raid ai_will_do scripts, the AI stock effect, or when a country's missiles look wrong.
---
# AI and the missile system

Read `docs/missile-ai.md` first (what it does, switches, review, open items), then `docs/missile-ai-research.md` (evidence). Process rule: `hoi4nf-research-before-test`.

## Where each piece lives
- Native: `plugins/missile-system/src/mk_aiwings.h` (wings for AI launcher ships; called from `raids::tick`; switches `mk_ai_wings`, `mk_ai_wings_max`, env `MK_AI_WINGS=off`; log `P61`). Raids of other countries reuse `world_step`, `raid_amt`, the launch debit and the SAM duel in `mk_raids.h` (logs `P51`, `P53`, `P57`, `P58`, `P59`).
- Data: `common/ai_strategy/mk_ai_missile_production.txt`, `common/scripted_effects/mk_ai_missile_effects.txt` (+ `common/on_actions/zz_mk_ai_missile_actions.txt`), `common/raids/mk_ship_missile_strikes.txt` (`ai_will_do`). The game loads `md-expansion` (`md-expansion/`), not `md-expansion`: keep both copies equal.

## Aircraft salvos of the AI (2026-11-27)
Aircraft wings of other countries that can carry attack missiles work like ship launchers: snapshot `air_world_scan` in `world_step`, requirement `raid_amt`, range `raid_range`, reservation `air_ai_reserve` (stock of the country, `Take.tag`); plan and status in `docs/missile-air-launch-plan.md` (Phase 3). Read the snapshot with `dev/inject/aiairdump.cc` (`P72D`). Numbers come from `plugins/missile-system/data/balance.json` (skill `hoi4nf-balance-data`).

## Read the state (no restart, read only)
- `./hoi4nf inject plugins/missile-system/dev/inject/aiscan.cc`: per country, launcher bases (wings, empty wings with the marked type, missiles per class, cell stats), stockpile. Tables in `/private/tmp/nf_ai_scan_<gamehour>*.tsv`. Run it twice with game time between (`tools/inject/unpause.mm` toggles the pause; at speed 5 about 6 game hours per real second).
- `aiprod.cc`: production lines per country (missile lines and requested factories). `aiwtime.cc`: cost of the module's read work. `aiw_switch.cc`: switch the wing creation off and on.
- The launcher test is the base kind `base+0x7c == 1`; the ship flag `+0x5f4 & 0x20` is useless.

## Rules learned (do not repeat the mistakes)
1. Before posting any game command from native code, decompile its constructor. The deploy command takes the base OBJECT, not its key (a wrong argument crashed the game with SIGBUS). First prove a command with ONE object in an injector snippet (`aicreate.cc`, input `/private/tmp/nf_ai_create`), then loop.
2. Stock is shared by land and ship launchers; the engine fills land first in practice. Give the AI more production, not priority code, unless the owner asks.
3. A minimum salvo of 20 missiles does not damage targets with 40 or more hits per level (`strike::HITS_PER_LEVEL`): keep those closed to the AI in `ai_will_do`.
4. AI raids need a war. Force one with `dev/mod/zz_mk_dbg_war.txt` (copy to `md-expansion/common/on_actions`, remove afterwards) and `dev/inject/setflag.cc` (`/private/tmp/nf_flag_name`); back up `autosave.hoi4` first.
5. Script files need a restart; `mk_aiwings.h` needs `./hoi4nf install` and a restart; no hook list changed, so no `./hoi4nf build`.
6. Single player only: the module posts commands for other countries.

## Open items to remember
81 bases have no wing because their country has no missile variant; Israel has no missile line; no cooldown between AI raids on one target; damage on the building and the use-up of missiles at the end of an AI raid were not tested; the effect of about 1700 more wings on the hourly wing update and the `raid_amt` cost with several AI raids were not measured.
