# Wiki changelog

## 2026-11-26: first version
- Systems: amphibious operations, Expeditionary Unit, ship designer amphibious modules and technologies, missile ships and raids, peace conference commands. English and Brazilian Portuguese.
- Based on the working tree on top of commit 24d38e3 (the amphibious work of that day was not committed yet).
- Tables generated with `tools/wiki_tables.py` on this date. The two rows of the ship module table for modules that do not exist in the game data (`module_amphib_well_deck_1`, `module_amphib_well_deck_2`) were left out.
- Open points for the next run: the screenshots folder `img/` is empty; the state of the new modules and the missile panel layout need an owner test.

## 2026-11-26 (second update): effects, cohesion and balance
- Expeditionary Unit page (en, pt-br): effects table regenerated with the new base values (about 40% of the first numbers; largest single role value +6.5%), cohesion now scales both benefits and drawbacks, new Cohesion section, effects no longer marked "not active yet", worked example recalculated (21 days of sea sustainment), note that the doctrine itself gives no bonus.
- Statuses: the statistic effects and the cohesion update are "Implemented" (seen in the game log only); no battle result was measured.
- Not updated in this run: the other four pages, the screenshots folder, and the Brazilian Portuguese localisation of the plugin texts that were added the same day (now complete in the submod).

## 2026-11-30: full catch-up (missiles, air-overhaul AWACS, bundled submods, PT-BR amphibious fixes)
- **Missile ships, strike aircraft and raids** (`en`, `pt-br`): full rewrite covering all changes since 2026-11-18 — retired `submod-missile-vls` removed from requirements (now `MD Expansion` only), salvo panel v3 (**Launchers** and **Planes** tabs, `Wing: auto`/`Wing: manual`, grouped wing cards, filters/sort, right-click camera focus, map launchers), air-launched missile hardpoint/bomb-bay capacities and per-aircraft caps from `plugins/missile-system/data/balance.json`, SAM & interceptor duel + `+25%` radar boost, intelligence-gated tooltips (`unknown` / `about`), logarithmic salvo scaling and critical-failure fadeout, `hits_per_level` damage table, rebalanced preparation/cooldowns from `md-expansion/tools/raid_balance.json`, 7 state-target ship strike icons, and AI missile support (production, starting stock, automatic AI ship wings, ship & air raids).
- **Stand-off AWACS** (`en`, `pt-br`): new page documenting `air-overhaul` Phase 1 from `plugins/air-overhaul/data/balance.json`, `docs/air-overhaul-awacs.md`, and `docs/verification-log.md` (1-aircraft wings, 2000 OOB split, 6× IC cost/bonuses, stand-off radar orbit, dynamic evasion, combat isolation, and airborne radar fog-of-war).
- **Bundled submods and `submods.conf`** (`en`, `pt-br`): new page documenting `submod-loader`, `submods.conf`, and all 5 bundled addons in `md-expansion/addon/` (`md-new-companies`, `md-gameplay-tweaks`, `md-qol-ui`, `md-performance`, `alternative-base-icons`).
- **Amphibious operations & Ship designer** (`en`, `pt-br`): removed outdated note claiming Embark/Land buttons and "No Amphibious Ships" were untranslated in Brazilian Portuguese (now translated as **Embarcar**, **Escolher tropas**, **Desembarcar**, **Sem Navios Anfíbios**, **Navios de Assalto Anfíbio** in `md-expansion/localisation/braz_por/mk_amph_l_braz_por.yml`).
- **Index**: updated `wiki/README.md` with all 7 player-facing systems and current verification dates.
