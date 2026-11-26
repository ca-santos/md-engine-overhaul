# AI support for the missile system

What the AI can do now, which files do it, how to switch it off, how to test it, and the review of 2026-11-26 (errors, performance, open items). The readings and the evidence behind each number are in `missile-ai-research.md`.

## What the AI does
| Step | Done by | Where |
|---|---|---|
| Produces missiles in more factories | strategies by country size (more than 20 military factories: 2 per missile archetype, 50 to 100: 3, over 100: 5; nuclear families 2 above 50) | `common/ai_strategy/mk_ai_missile_production.txt` |
| Starts with missiles for the empty marked wings of its launcher ships | one-off stock for 16 countries, 4 per wing (x2 to x4 where land launchers take part of it) | `common/scripted_effects/mk_ai_missile_effects.txt`, `common/on_actions/zz_mk_ai_missile_actions.txt` |
| Creates the wings its launcher ships lack, empty, marked with the right type | native module `aiw::step` | `plugins/missile-system/src/mk_aiwings.h`, called from `raids::tick` |
| Fills the wings | the game itself (reinforcement from the stockpile; the AI ships are not frozen at sea) | engine |
| Launches ship missile raids | `ai_will_do` of the 17 raid types (MD block, +10 at war, economic targets only at war, six targets that 20 missiles cannot damage are closed to the AI) | `common/raids/mk_ship_missile_strikes.txt` |
| Uses the pool of its ships for the raid requirement and debits the missiles | existing code (`world_step`, `raid_amt`, launch debit, SAM duel) | `mk_raids.h` |

Deterrence: a submarine of a country that has a nuclear variant gets one nuclear wing for about every third boat (`(ship pointer / 16) % 3 == 0`); the raid scripts of the MD (`nuclear_raids.txt`) decide the use.

The mod the game loads is `md-expansion` (`/Users/caue/Workspace/md-expansion`, `md_expansion.mod`), not `submod-missile-vls`. The script files exist in both; edit one and copy to the other (no tool does it yet; `submod-missile-vls/sync.sh` goes the other way).

## `aiw::step` in one paragraph
Every 300 ms, up to 12 countries (6 ms budget between countries), each country once per game day, never the player. For each ship launcher base (kind 1, no province) the target is `ceil(cap / 4)` wings (`cap` = `base+0x78` = number of cells), at most `mk_ai_wings_max` (6): strike cells (`ship+0x350`, stat 73) give attack wings, AA cells (`ship+0x340`, stat 71) SAM wings. At most 2 commands per base per day, never above the number of wings missing, and not again for the same base within 20 game hours. A command is posted as the rocket picker does it (`CDeployAirWingCommand`: pool with the variant at amount 0, `FUN_100202100`, `FUN_10284d480`, queue from `*(DAT_10372be88)->vfn 0x90`). The variant is the best one of the production lines of the country (`E+0x58`, `line+0x88`), else of the stock, attack = guided or hypersonic before ballistic.

Switches: exported `mk_ai_wings` (0 = off), `mk_ai_wings_max`, env `MK_AI_WINGS=off`. `dev/inject/aiw_switch.cc` sets it in the running game (the symbol is found with `dlopen(<plugin dylib>, RTLD_NOLOAD)`, not with `RTLD_DEFAULT`). Log lines start with `P61`.

## How to test (no rebuild; script changes need a restart, plugin source changes need `./hoi4nf install` and a restart)
1. Start (`./hoi4nf run --yes -- -continuelastsave`), read `error.log` for the new files, check `crashes/`.
2. `./hoi4nf inject plugins/missile-system/dev/inject/aiscan.cc` (wings, missiles and stock per country), `aiprod.cc` (production lines), run again after a few game days (`tools/inject/unpause.mm` toggles the pause, speed 5 is about 6 game hours per real second). Compare the tables in `/private/tmp/nf_ai_scan_<hour>*.tsv`.
3. Raids need a war: copy `dev/mod/zz_mk_dbg_war.txt` to `md-expansion/common/on_actions`, restart, put `mk_dbg_war_go` in `/private/tmp/nf_flag_name` and run `dev/inject/setflag.cc`; look for `P51 raid launch from the pool`, `P57`, `P58 engage` in `modkit.log`. Back up `autosave.hoi4` first; remove the debug file afterwards.
4. Off test: `aiw_switch.cc` with `0`, the wing count must stay the same.

## Review of 2026-11-26: problems found and how they were solved
| # | Problem | Cause | Solution | State |
|---|---|---|---|---|
| 1 | The game crashed with SIGBUS when the first test posted a deploy command for an AI ship | the 4th argument of the command constructor (`FUN_100201e60`) is the base OBJECT (it reads its reference key at `+8`); the key was passed by value | pass the base pointer; read the constructor before posting any command | Fixed, tested (`dev/inject/aicreate.cc`) |
| 2 | Ships got a 7th wing (limit 6) | commands per base were not limited by the wings missing | `left = min(2, total_t - nw)` | Fixed, max 6 seen afterwards |
| 3 | The AI never started a ship raid | `ai_will_do = { base = 0 }` with no modifier | MD block + war bonus | Fixed, 2 raids in a forced war |
| 4 | An AI raid spent 20 missiles on a target that needs 40 hits per level (0 levels of damage) | the minimum salvo (20) is below what hard targets need | `factor = 0, always = yes` for arms factory, dockyard, industrial complex, infrastructure, coastal bunker, enrichment | Changed, not yet seen in the game |
| 5 | Stock given at the start went mostly to land launchers (ENG 111 of 148, RAJ 91 of 92, ISR, PER, PAK all of it) | the engine feeds land and ship wings from the same stockpile, land wins | amounts x2 to x4 for those countries; no priority code (the owner wants the AI to fill over time) | Mitigated |
| 6 | Part of the wait scripts reported "GAME DIED" while the game was still starting | the process did not exist yet when the loop ran | wait 20 s before testing for the process (skill `hoi4nf-test-in-game`) | Documented |
| 7 | `ship+0x5f4 & 0x20` (launcher flag in `engine-facts.md`) reads 0 on every launcher base | not the flag of this class of base | use the base kind `base+0x7c == 1` | Documented in `engine-facts.md` |
| 8 | `mk_raids.h` does not compile inside an injector snippet (`::g_force_port` is defined by the plugin TU) | header uses a global of the hook file | write the few lines needed (see `setflag.cc`) | Documented in the skill `hoi4nf-inject` |

## Performance (measured 2026-11-26, `dev/inject/aiwtime.cc`, `aiscan.cc`)
- One full pass of the `aiw::country` read work over every country: 46 countries with a launcher list, 564 ship launcher bases, **8.4 ms in total**, mean 0.18 ms per country, slowest Russia (235 bases) 3.9 ms. The step does one country per game day: about 8 ms of main thread per game day plus the commands. At speed 5 a game day takes about 4 real seconds.
- The 350 countries without a launcher list cost only the country lookup.
- A full `aiscan` (all countries, text and two files, debug tool) takes 32 ms.
- 1233 commands were posted in the first 275 game hours without a visible hitch. Each command leaks about 64 bytes (the two small arrays of the pool are not freed).
- The log is budgeted (`P61` 40 lines, `P53` 40 lines); 712 KB after a long session.
- **Not measured:** the effect of about 1700 more wings on the hourly wing update of the game, the cost of the `raid_amt` hook when several AI raids are being prepared (the game asks the requirement many times per second for one wing; the pool is built each time), and a run of several game months.

## Open items
- 81 launcher bases have no wing: their countries have no missile variant in production lines or stock (the module has nothing to mark).
- Israel has a nuclear stock and launcher ships but no missile production line (cause not found; the owner did not ask for it).
- No cooldown between AI raids on the same target (`days_re_enable = 0`); the missile supply is the only limit.
- Damage on the target building and the use-up of missiles at the end of an AI raid were not tested.
- Single player only (`aiw::step` posts commands for other countries; in multiplayer the queue may refuse them).
