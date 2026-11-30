# Player wiki

How the new systems of the native plugins and `MD Expansion` work and how to use them. Written for players; developer facts are in `../docs/`. Every page exists in English (`en/`) and Brazilian Portuguese (`pt-br/`) with the same file name. Numbers in the amphibious tables come from `../tools/wiki_tables.py`; missile, AWACS, and submod numbers come from `plugins/*/data/balance.json`, `md-expansion/tools/raid_balance.json`, and `submods.conf`.

All systems need single player, and feature plugins require `MD Expansion` enabled in the playset after `Millennium Dawn: A Modern Day Mod`.

States: `Tested in game`, `Implemented, not tested`, `Shown but not active yet` (used inside the pages, per feature).

| System | English | Português (Brasil) | Last verified | State |
|---|---|---|---|---|
| Missile ships, strike aircraft and raids | [en](en/missile-ships-and-raids.md) | [pt-br](pt-br/missile-ships-and-raids.md) | 2026-11-30 | Core, ship logistics, salvo panel v3, aircraft salvo creation, AI ship/air raids: Tested in game. Disaster fadeout, radar duel bonus, intel-gated display, air raid completion/refund: Implemented, not tested |
| Amphibious operations (embark, land, ship slots) | [en](en/amphibious-operations.md) | [pt-br](pt-br/amphibious-operations.md) | 2026-11-30 | Embark flow, chips, landing: Tested in game. Messages, combat on landing, wings: Implemented, not tested |
| Expeditionary Unit (roles, doctrines, army button, effects) | [en](en/expeditionary-unit.md) | [pt-br](pt-br/expeditionary-unit.md) | 2026-11-26 | Forming, designer roles, unlock: Tested in game. Effects and cohesion: Implemented, not tested |
| Ship designer: amphibious deck modules and landing craft techs | [en](en/ship-designer-amphibious.md) | [pt-br](pt-br/ship-designer-amphibious.md) | 2026-11-30 | Older modules: Tested in game. Dock Landing Ship, Transitional Amphibious Assault, tech tooltips: Implemented, not tested |
| Stand-off AWACS (`air-overhaul`) | [en](en/air-overhaul-awacs.md) | [pt-br](pt-br/air-overhaul-awacs.md) | 2026-11-29 | 1-plane wings, 6× cost/superiority, stand-off orbit, dynamic evasion, orbit combat, radar fog-of-war: Tested in game. Fresh 2000 OOB start, carrier AWACS in naval combat, intel ledger UI: Implemented, not tested |
| Bundled submods and `submods.conf` (`submod-loader`) | [en](en/bundled-submods.md) | [pt-br](pt-br/bundled-submods.md) | 2026-11-29 | Addon mounting and clean startup load: Tested in game. Interactive UI/decisions/map modes and custom counter visuals: Implemented, not tested |
| Peace conference commands | [en](en/peace-conference-commands.md) | [pt-br](pt-br/peace-conference-commands.md) | 2026-11-26 | Implemented, not tested |

No pages for the developer tools (`crash-watch`, `dev-research`, `perf-optimizer`, `shared`, `spectator-lab`).
