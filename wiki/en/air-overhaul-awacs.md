# Stand-off AWACS (`air-overhaul`)

AWACS aircraft deploy as 1-plane wings that orbit safely in uncontested neighboring airspace within radar range, projecting air superiority, recon intel, and map visibility into the target region without flying into enemy fighter sweeps unless forced.

**Status:**
- **Tested in game:** 1-aircraft wing size (`large_awacs`), 6× production cost, 6× air superiority bonus, smooth efficiency scaling down to 20%, partial radar coverage scaling, automatic stand-off orbit selection (`BRA` -> `VEN`, `USA` -> `Cuba`, `CHI` -> `Taiwan Strait`), dynamic orbit evasion when enemy fighters contest the orbit, real air-to-air interception when all reachable orbits are contested, airborne radar map visibility in peace and war, and inactive baseline (`NF_DEACTIVATE=air-overhaul`).
- **Implemented, not tested:** fresh 2000 campaign start OOBs at runtime, carrier AWACS (`cv_med_awacs`) in naval combat, and reading the intel ledger UI values for the 6× recon multiplier.

**Requirements**
- Single player only.
- `MD Expansion` enabled in the playset after `Millennium Dawn: A Modern Day Mod`.
- An AWACS air wing (`large_awacs` or carrier-based `cv_med_awacs`) assigned to a target strategic region.

## How to use
1. Design or deploy an AWACS wing (`large_awacs` on land air bases, or `cv_med_awacs` on aircraft carriers). Each wing holds **1 aircraft**.
2. Assign the wing to the target strategic region (`Recon` or `Naval Patrol` mission) as usual.
3. You do not need to micro-manage where the AWACS orbits: the plugin selects the safest reachable region within radar range of your target and projects its radar and bonuses onto the target region.
4. Keep the AWACS above `20%` mission efficiency so it remains active; if enemy fighters move into its orbit region, it automatically shifts to another safe orbit if one is available.

## How it works

### 1-aircraft wings, cost and 2000 starting OOBs
<!-- source: docs/air-overhaul-awacs.md & plugins/air-overhaul/data/balance.json -->
- Both `large_awacs` and `cv_med_awacs` have wing size **1** (`land_air_wing_size = 1`, `carrier_air_wing_size = 1`).
- In the 2000 start OOBs, the 45 original multi-plane AWACS wings are split into **302** 1-aircraft wings (`196` land + `106` carrier/scout) without changing any country's total aircraft count.
- AWACS radar modules (`weap_buff_awacs_1..5`) cost roughly **6×** base Millennium Dawn IC and carry `night_penalty = -1.0`:

| Radar module level | Module IC cost | Radar range (km) |
|---|---|---|
| Level 1 (`weap_buff_awacs_1`) | `1055` | `500` |
| Level 2 (`weap_buff_awacs_2`) | `1345` | `750` |
| Level 3 (`weap_buff_awacs_3`) | `1675` | `1000` |
| Level 4 (`weap_buff_awacs_4`) | `2065` | `1250` |
| Level 5 (`weap_buff_awacs_5`) | `2485` | `1500` |

Non-BBA AWACS equipment (`awacs_equipment_1` / `awacs_equipment_2`) uses `500 km` and `750 km` radar range.

### Bonuses and mission efficiency
- Each active AWACS wing provides **6×** air superiority (`air_superiority_multiplier = 6.0`) and **6×** recon intel (`recon_intel_multiplier = 6.0`) compared to a single vanilla plane.
- A 1-aircraft wing keeps flying down to **20% mission efficiency** (`min_efficiency = 0.20`), instead of dropping to 0 below 50%. Both air superiority and recon bonuses scale smoothly with mission efficiency and radar coverage.

### Stand-off orbit, coverage and combat
- Given your target region `R_target`, the plugin picks the best reachable orbit region `R_orbit` within radar range, prioritizing:
  1. No enemy air activity in the orbit region.
  2. Territory control: own territory > allied territory > sea/mixed > enemy territory.
  3. Full radar coverage of `R_target` (partial coverage scales bonuses proportionally, down to a floor of **25%**).
  4. Maximum stand-off distance from the target.
- **Combat isolation:** air-to-air combat is evaluated only in `R_orbit`, not in `R_target`. While `R_orbit` has no enemy air activity, the AWACS takes zero combat. If enemy fighters enter `R_orbit`, the AWACS shifts to a safer orbit if one exists; if all reachable orbits are contested, it can be intercepted and shot down normally.

### Airborne radar map visibility
- While an AWACS wing is actively flying, it projects **200** radar fog-of-war intel (`radar_fog_intel = 200`) onto covered land provinces in `R_target`, revealing ground units on the map equally in peacetime and wartime.

## Tips and common mistakes
- Check your radar module level in the aircraft designer: a level 1 radar (`500 km`) needs an orbit much closer to the target than a level 4 (`1250 km`) or level 5 (`1500 km`) radar.
- Putting an AWACS over a huge ocean or front with no safe neighbor within radar range forces it to orbit in contested airspace where enemy fighters can shoot it down.
- Because each AWACS is a 1-plane wing costing over `1000` IC, losing one hurts: keep radar upgrades current and avoid deploying them into completely surrounded theaters without fighter cover.

## Not active yet / known limits
- Fresh 2000 campaign OOBs, carrier AWACS in live naval combat, and the intel ledger UI readout of the 6× recon multiplier have not been tested separately in a live session yet.
- Single player only.

## Console commands
| Command | What it does | Status |
|---|---|---|
| `mk_air_overhaul` | Show `air-overhaul` status, loaded balance settings, radar ranges, and currently active AWACS orbits. | Implemented, not tested |
