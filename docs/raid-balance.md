# Raid balance (owner request 2026-11-27)

Where the numbers are: `md-expansion/tools/raid_balance.json` (the table and the principles), applied by `md-expansion/tools/apply_raid_balance.py` to the ORIGINAL Millennium Dawn raid files. The script writes `common/raids/*.txt` and `common/defines/zz_mk_raid_balance.lua` in this submod and in the mod the game loads (`md-expansion/`). Run it again after every update of the base mod; `--check` only reports. Edit the JSON, never the generated files.

## What `days_re_enable` means (correction)
`days_re_enable` is the number of days before the SAME raid can be created again against the SAME TARGET (`common/raids/_documentation.md`), not a limit per raid type or per country. An earlier note here said "one raid of a type per country per year"; that was wrong. A country can hit many different targets with the same raid type; the cooldown only protects one target.

## What limits the raids of the AI (reading of the MD data)
- `RAIDS_CREATE_FREQUENCY_DAYS`: the AI plans raids at this rhythm (MD 30, base game 7). `RAIDS_COMMAND_POWER_CAP_TO_CREATE = 60` and a cost of 20 command power per raid (our ship strikes 10).
- `RAIDS_AVOID_SAME_TARGET_DURATION_DAYS` (MD 270) with a score factor `RAIDS_AVOID_SAME_TARGET_FACTOR` (MD 0.2) on a target it raided before.
- `ai_will_do` of each raid type: base 0, small additions for hostility, many zero factors (the target must be a current or potential enemy or a promised retaliation). Owner: this stays as it is.
- Preparation time of the raid (the raid is created, prepared and launched: nothing else can use that unit meanwhile) and the target cooldown.
- Few countries have aircraft that carry missiles AND a missile stock (Phase 3 of `missile-air-launch-plan.md`).

## Principles
1. Preparation follows the scale of the operation: a missile strike is planned in about a week, an aircraft strike package in two to three weeks, a strategic target (power grid, enrichment) takes longer.
2. Re-enable follows how long a target stays worth striking again: a building hit by a strike is repaired in weeks, so 60 to 120 days; the hard strategic target stays at 180.
3. AI rhythm: planning every 14 days (the owner's performance defines already use 14; the cost is twice the MD value), a raided target avoided for 120 days with factor 0.35 (base game 180 and 0.4).
4. Our ship-launched strikes `mk_ship_strike_<target>` (file `mk_ship_missile_strikes.txt`, patched in place by the script) follow the same scale a little quicker than the MD missile strikes, because the launchers are already in place: the preparation and the re-enable grow with the hardness of the target (the hits per level of `balance.json`).
5. Not changed: command power rules (ours 10), the salvo of 20 missiles, minimum success to launch (0.12), `ai_will_do`, special forces / paratrooper / commando / event raids, the drone raids (already 1 to 14 days) and the nuclear raids (1 day).

## The table (days)
| File | Raid | Prepare MD -> now | Re-enable MD -> now |
|---|---|---|---|
| air_raids | fuel_production_storage_raid_air | 30 -> 14 | 180 -> 60 |
| air_raids | metal_production_raid_air | 30 -> 14 | 180 -> 60 |
| air_raids | state_power_strike_air | 30 -> 21 | 365 -> 90 |
| air_raids | enrichment_facility_strike | 30 -> 30 | 365 -> 180 |
| air_raids | production_strike | 30 -> 21 | 356 -> 90 |
| air_raids | infrastructure_strike | 30 -> 14 | 356 -> 90 |
| air_raids | facility_strike | 30 -> 21 | 365 -> 120 |
| carrier_raids | the same six raids with the suffix `_carrier` (no enrichment) | as the land versions | as the land versions |
| cruise_missile_strike | offensive_counter_air_strike | 15 -> 7 | 180 -> 45 |
| cruise_missile_strike | anti_missile_strikes | 15 -> 10 | 180 -> 60 |
| cruise_missile_strike | divisions_cruise_missile_strike (+ origin air_base, carrier) | 10 -> 7 | 270 -> 60 |
| naval_raids | cruise_missile_port_strike (+ origin air_base, carrier) | 15 -> 7 | 356 -> 90 |
| naval_raids | naval_headquarters_strike (+ origin air_base, carrier) | 15 -> 10 | 356 -> 120 |

| mk_ship_missile_strikes | radar_station, anti_air_building, fuel_silo, internet_station | 1 -> 3 | 0 -> 30 / 30 / 45 / 45 |
| mk_ship_missile_strikes | air_base, supply_node, rail_way | 1 -> 5 | 0 -> 45 |
| mk_ship_missile_strikes | rocket_site | 1 -> 5 | 0 -> 60 |
| mk_ship_missile_strikes | naval_base | 1 -> 7 | 0 -> 60 |
| mk_ship_missile_strikes | fossil_powerplant, naval_headquarters, coastal_bunker, infrastructure | 1 -> 7 | 0 -> 90 |
| mk_ship_missile_strikes | industrial_complex, arms_factory, dockyard | 1 -> 10 | 0 -> 120 |
| mk_ship_missile_strikes | enrichment_facility | 1 -> 14 | 0 -> 180 |

Defines: `NDefines.NAI.RAIDS_CREATE_FREQUENCY_DAYS` 30 -> 14, `RAIDS_AVOID_SAME_TARGET_DURATION_DAYS` 270 -> 120, `RAIDS_AVOID_SAME_TARGET_FACTOR` 0.2 -> 0.35.

## Verified (2026-11-27, game restarted, no error in `error.log`)
`dev/inject/raidtimes.cc` reads the raid types in memory: field `+0xa88` of the type object is days_to_prepare and `+0xa84` days_re_enable. After the change: `state_power_strike_air` 21 / 90, `enrichment_facility_strike` 30 / 180, `fuel_production_storage_raid_air` 14 / 60, `anti_missile_strikes` 10 / 60, `cruise_missile_port_strike` 7 / 90; untouched: `drone_swarm_strikes` 5 / 1, `mk_ship_strike_rail_way` 1 / 0. The defines file loaded without error; its effect on the AI rhythm was not measured (the values are not read back).

## Open
- The effect on gameplay (how many AI raids per year, the cost of planning every 14 days) has to be measured in a long run.
- Raids of the special forces, paratrooper, commando, drone and nuclear families were not balanced (outside the missile and aircraft systems or already short).

## Salvo size and the success / disaster chance (2026-11-28, compiled, not run)
Owner: "the chance must grow with the salvo; look at the result": 3562 missiles for a requirement of 10 gave 58% success and a 35% skull (disaster = Raid Critical Failure), and the raid ended in a critical failure. Findings: the salvo term (`air_defence` factor, answered by `raid_slot11`) stopped growing at `full_ratio` (2.0); the disaster block of the scripts is `base = 0.15` and no factor, so the salvo never lowered it.
- **Success term beyond the full ratio:** `strike.over_ratio_max = 50` and `strike.over_bonus = 0.75` in `plugins/missile-system/data/balance.json`. For salvo ratio R > `full_ratio`: t = 1 + `over_bonus` x min(1, ln(R / full_ratio) / ln(`over_ratio_max` / full_ratio)) (`raid_slot11`, `mk_raids.h`). `over_bonus 0` returns to the old cap. The tooltip says "it keeps growing up to 5000%". Whether the game clamps a factor above its reference is not known (check in the first run: the success chance of a huge salvo must be above that of a 20 missile salvo).
- **Disaster term:** `md-expansion/tools/raid_balance.json` key `disaster_salvo` (start_weight 0.10, weight -0.15, reference 150: first proposal, the owner left the values as they are for now). `apply_raid_balance.py` adds an `air_defence` factor to the `disaster` block of `success_factors` of the raids the salvo panel can plan: the own file `mk_ship_missile_strikes.txt`, raids with `starting_point_add`, and every raid whose starting point includes `submarine` (the panel opens for starting point kind 4; the aircraft strikes of air_raids.txt such as `state_power_strike_air`, "Power Grid Strike", are in); idempotent (the copies are rebuilt from the MD originals each run, the own file is patched in place); other raids keep the MD disaster chance (their `air_defence` is not ours to answer). First run after the first version: the owner's test showed success 42% (10 missiles) -> 62% (1880) but the skull stayed 35%, because "Power Grid Strike" is `state_power_strike_air`, which the first criterion skipped. Backup of the previous raid files: job tmp `raids.bak`. Not known: whether the game clamps a negative disaster chance at 0.
- SAMs and interceptors: already counted before the term (missiles through the defences / required), and the game's own anti_air, radar and interception factors stay as they were.
- **Test 2026-11-28 (own raid "Missile Strike: Air Base", 1880 missiles, Medium risk, Confirmed on screen):** success 90% (Very High), skull 10%. The tooltip lists "Base risk 15%", "-15% from low unit Air Defense" (our disaster factor works in our own raid, and the game clamps it at its `weight`), "Risk taking +10%". The success equals 100 minus the disaster chance (90 + 10), the cap the old notes call "the critical-failure rule" (**Inferred**: 58+35 and 62+35 earlier were below it). So 100% needs a disaster chance of 0: the factor `weight` was raised from -0.15 to -0.25 so a huge salvo also cancels the +10% of Medium risk (`disaster_salvo.weight` in `raid_balance.json`; apply_raid_balance.py now updates the numbers of a factor that is already in the own file). High risk would still leave some disaster chance. Not run after the change.
- **Test 3 (2026-11-28, "Power Grid Strike" = `state_power_strike_air`, 1880 missiles, Medium risk):** success 62%, skull 10%: "Base risk 25%", "-25% from low unit Air Defense" (our factor, clamped at its weight -0.25), "Risk taking +10%". The MD air raids have a disaster base of 0.25, so a fixed -0.25 left 10%. `apply_raid_balance.py` now computes the weight per raid as -(disaster base + `cancel_risk` 0.10): -0.25 for the own raids (base 0.15), -0.35 for the MD air raids (base 0.25). The same run exposed a bug of the updater on one-line blocks (`disaster = { base = 0.25 }` in carrier_raids.txt: the factor was written at the top of the raid and the game logged `Unexpected token: reference`); fixed, the five files are balanced and no factor is outside a disaster block. The success chance of that air raid (62%, not capped by 100 - disaster) depends on the other factors of its script (target based anti_air, radar, interception and intel 40 are the game's and are meant to stay): to be read from the tooltip of the chance.
- **Test 4 (2026-11-28, own raid "Missile Strike: Naval Base", 1880 missiles, Medium):** success 90%, skull 10%, the same as before. Reading: the game sums base + factors and clamps at 0 (own raid: base 15, our factor shown as -15% although its weight was -0.25), THEN adds the risk dial (`NDefines.NRaids.RAID_{LOW,MEDIUM,HIGH}_RISK_SETTING_DISASTER_MODIFIER` = 0 / 0.1 / 0.25 and `..._SUCCESS_MODIFIER` = 0 / 0.1 / 0.25, `common/defines/00_defines.lua` lines 4540-4552). So a factor can only cancel the base chance; Medium always leaves +10% disaster and success is capped at 100 - disaster = 90%. At Low risk the disaster can reach 0 (and the dial gives no +10% success). `cancel_risk` is now 0 (weight = -base). Changing the three DISASTER modifiers would change every raid of the game (special forces, drones...), so it was not done. **Inferred** (the clamp and the order), to confirm with the Low dial: expected skull 0%.

## Defences in our calculation, intelligence in the panel (2026-11-28, compiled, not run)
Owner: the success chance must come from the plugin's own calculation; the radar of the target is a bonus of the defence (SAMs and interceptors); the panel must not reveal the enemy defences without intelligence; none of this display logic may change a calculation.
- **Success from our calculation:** `md-expansion/tools/raid_balance.json` key `drop_success_factors` (anti_air, radar, interception): `apply_raid_balance.py` removes these target based factors from the `success` block of the same raids as `disaster_salvo` (35 raids touched, braces checked). What remains in the success sum: base, air_agility, reliability, air_defence (the salvo term of `raid_slot11`, which already counts the SAMs and interceptors through the duel) and intel (the game's own "Target Information" factor, kept).
- **Radar bonus in the duel:** `strike::target_radar` (the owner of the target holds the target state in the set at `country+0xe90`, `FUN_10097e070`; same test as the game's `radar` modifier, `0x101532a40`) and `strike::apply_radar` set `Def.boost = 1 + strike.defence.radar_bonus` (0.25, first proposal) on every defender entry; the duel multiplies the chance per shot by it (cap `max_shot_chance`). Used by the panel (`refresh_defs`) and at launch (`engage`). Not applied to the game's `anti_air` factor (the AA buildings of the state, `FUN_101299530` = sum of building level x AA stat): it is gone from the success chance and is not in the duel (open question for the owner).
- **Intelligence (display only):** `strike::target_intel(target, actor)` = `FUN_101546fd0(target, &actor tag) / 1e5` (Confirmed with `dev/inject/targetintel.cc`: 39.94 for the window that showed "Target Information 39"; the same probe read anti_air 0 and no radar for that state). `balance.json strike.intel_display`: below `min_intel` (20, the game's `TARGET_DETECTION_INTEL_TRESHOLD`) the tooltip shows "unknown" for the defences, the expected interceptions, the effect on the salvo term and the damage payload; between 20 and `full_intel` (100) the reliability goes 0 to 1 and the shown numbers carry a stable error (same target, same number) of up to `max_error` (0.6) x (1 - reliability), written "about"; radar yes/no is shown from reliability 0.3. Code: `intel_known`, `intel_rel`, `shown`, `def_line`, `contribution` in `mk_raidui.h`. The calculations use the real values (`sel_duel`, `sel_power`, `g_defs`).

## Disaster chance of a big salvo (2026-11-28, compiled, not run)
Owner: 2000 missiles against a requirement of 10 and no defence cannot have a 10% chance to be lost in a critical failure. Cause (read from the decompile, `re-lab/out/mk_risk.txt`): `FUN_101531cb0(type + 0x890, raid)` = clamp(base + script factors, 0, 1) + the risk dial (`DAT_10372ba78/88/98`, defines 0 / 0.1 / 0.25), and the success chance is min(success + success dial, 1 - disaster) (`FUN_101538a90`, `FUN_101538930` makes the roll: roll < success = success levels, then disaster, then failure). The dial is added after the factors, so no script factor can cancel it (Test 4).
- **Hook `raid_disaster` (`0x101531cb0`, `mk_raids.h`):** for a raid planned from the salvo panel (key in `raids::g_salvo`) the whole disaster chance fades out linearly between salvo ratio 1 and `strike.disaster_full_ratio` (2.0 in `balance.json`), dial included; 0 or 1 turns it off. The success chance rises by the same amount (it is capped by 1 - disaster). Log `P59 disaster chance a% -> b% (salvo ratio R ...)`.
- Not known until the first run: whether the Create Raid window takes the headline percentage and the skull from this function (expected) and whether the tooltip breakdown ("Base risk", "Risk taking") still lists the dial (it is built apart from the sum). Raids of the AI that have a salvo key are affected too.
