# Missile ships, strike aircraft and raids

Submarines, surface launcher ships, land silos and missile-capable aircraft carry or draw real stockpile missiles, fight with a naval salvo doctrine, reload only in friendly ports, and launch coordinated missile raids from the salvo panel.

**Status:**
- **Tested in game:** wing capacity per ship design, combat missile rules and fleet retreat, 96 h reload, return to port, Air Wings by Base buttons, picker toolbar and **Back** button, no resupply at sea, single-ship reload trip, SAM reading and consumption, state-target 7 ship strike icons, salvo panel v3 layout (**Launchers** and **Planes** tabs, ship/aircraft icons, tooltips, map launchers and right-click camera focus), aircraft salvo raid creation with stockpile reservation, and AI ship wing creation plus forced-war ship and air-launched AI raids.
- **Implemented, not tested:** big-salvo critical failure fadeout (`raid_disaster` reduction to 0%), target state radar bonus in the SAM/interceptor duel, intelligence-gated defence uncertainty (`unknown` / `about`), launch/completion/cancel-refund of air-launched player raids, target damage and missile consumption at the end of AI raids, `over_bonus` scaling above 200% in a live roll, and the `mk_ui_empty` console command.

**Requirements**
- Single player only.
- `MD Expansion` enabled in the playset after `Millennium Dawn: A Modern Day Mod` (the old `Millennium Dawn - Missile VLS` submod is retired). Without the native plugin, buttons do nothing useful and combat stays vanilla; an event warns `"Native layer not running"`.
- For ships: VLS cell modules (surface or submarine) or naval anti-air cell modules on the ship design.
- For aircraft: land or carrier airframes equipped with missile-capable weapon modules (Medium/Heavy/Naval/Internal Medium Hardpoint, Bomb Bay, Internal Bomb Bay, or Palletized ALCMs) and missiles in the country stockpile.

## How to use

### Equip a launcher ship
1. In the ship designer, add VLS cell modules (surface or submarine) or naval anti-air cell modules. Every 4 cells add 1 wing slot (`ceil(cells / 4)`).
2. In the fleet panel, click the missile button (tooltip: `"Missiles: opens the missile wings of the launcher ships of this fleet."`) or the per-ship missile button to open **Air Wings by Base**. Click **Back** (or press `Backspace`) to return to the fleet screen.
3. Click `"Select a rocket"` to assign missiles. The toolbar offers **Type:** (`All`, `Guided`, `Hyper.`, `Ballistic`, `Nuc.Ball.`, `Nuclear`, `SAM`) and **Per click:** (`x1`, `x5`, `x10`, `Fill all`). `Shift+click` fills all free slots. Slots stay marked when stockpile is empty and fill automatically once missiles are produced.

### Launch a missile raid (Launchers or Planes)
1. Press `F9` (Military Raids) and click a target. In `"Plan Raid"`, the **salvo panel** replaces the unit and origin lists for missile raids.
2. Choose a launch tab at the top of the panel:
   - **Launchers**: pools missiles from your ships, submarines, and land silos in range. Active launchers appear on the raid map; **right-click** a launcher row to center the camera on it, or **left-click** to toggle it on/off.
   - **Planes**: launches missiles from your country stockpile using aircraft wings on land air bases or carriers. Toggle **Wing: auto** (selects bases; Confirm picks a wing) or **Wing: manual** (lists grouped wings by base and aircraft model; click one or multiple cards to sum their capacities).
3. Use `-10`, `-`, `+`, `+10`, `Max`, `Clr` on each missile row to build the salvo (`Salvo: <selected> / <required>`), or click **Auto** to fill the requirement. Use the class/family filter dropdowns and sort buttons (nearest/farthest launcher, largest/smallest stock) to browse pages.
4. Click **Confirm** to pass the salvo to the raid instance window, then create and launch the raid as usual.
   - Creating a raid reserves the chosen missiles from the ships (or from the country stockpile in **Planes** mode). Launching spends nothing extra. Canceling before launch refunds the reservation.
   - If no missiles reach the target, the header shows `"No missiles available"` (or `"No aircraft can launch this raid"` if the raid origin excludes aircraft).

## How it works

### Ship capacity, naval combat and port logistics
- Each ship missile wing holds **4 missiles**. Slots per ship = `ceil(cells / 4)` (1 to 256). Anti-air cell modules (`module_naval_ammo_air_defense_1..8`) add 8 to 32 cells that accept **SAM** wings only. Ships with a real hangar (aircraft carriers) never become missile launchers.
- In naval combat, launcher ships size their salvo (`1–4` missiles per ship) from enemy strength and crew experience (`exp_avg`), boost surface ship attack during the battle, detach weak surplus contributors (`C >= 1`), and disengage (`C < 0.35`) if unable to cover the threat.
- **No resupply at sea:** launcher ships never refill missiles away from port. After combat (`96` game hours cooldown) or when missiles fall below half of their slots (or `<= 25%` after combat), a ship detaches alone to a friendly port, reloads from the stockpile, and rejoins its fleet.

### Air-launched missile capacity and reach
<!-- source: plugins/missile-system/data/balance.json air_launch -->
- **Reach:** the missile flies its full range `R_m` first; the aircraft only has to fly the remaining distance `p = max(0, d - R_m)` out and back within its mission radius (`r_a`).
- **Hardpoint & bomb bay capacities (missiles per slot, module levels Nv1–Nv6):**
  The missile's own technology unlocks the missile type; module level determines how many fit per slot. Light Hardpoints, Internal Light Hardpoints, A2A, CAS, and gun modules carry 0 raid missiles. Nuclear slots are currently `0` across all aircraft modules.

| Land fuselage module | Cruise (Nv1–Nv6) | Hypersonic (Nv1–Nv6) | Ballistic (Nv1–Nv6) |
|---|---|---|---|
| Medium Hardpoint / Naval Hardpoint / Internal Medium Hardpoint | 0, 1, 1, 2, 2, 2 | 0, 0, 0, 1, 1, 1 | 0, 0, 0, 0, 0, 0 |
| Heavy Hardpoint | 0, 2, 2, 3, 3, 4 | 0, 1, 1, 1, 2, 2 | 0, 1, 1, 1, 1, 2 |
| Bomb Bay | 6, 10, 12, 12, 14, 14 | 1, 2, 3, 3, 4, 4 | 2, 2, 2, 2, 3, 3 |
| Internal Bomb Bay (Nv2 only) | 0, 8, 0, 0, 0, 0 | 0, 1, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 |
| Palletized ALCMs (transport, 1 level) | 12 | 0 | 0 |

| Carrier fuselage (`cv_`) module | Cruise (Nv1–Nv6) | Hypersonic (Nv1–Nv6) | Ballistic (Nv1–Nv6) |
|---|---|---|---|
| Medium / Naval / Internal Medium Hardpoint | 0, 1, 1, 1, 2, 2 | 0, 0, 0, 0, 1, 1 | 0, 0, 0, 0, 0, 0 |
| Heavy Hardpoint | 0, 1, 2, 2, 2, 3 | 0, 0, 1, 1, 1, 2 | 0, 0, 0, 0, 0, 0 |

| Per-aircraft cap (after summing slots) | Cruise | Hypersonic | Ballistic | Nuclear |
|---|---|---|---|---|
| Small fuselage | 2 | 0 | 0 | 0 |
| Medium fuselage | 4 | 1 | 1 | 0 |
| Large fuselage | 24 | 8 | 4 | 0 |

### Air defences, radar, intelligence and damage
<!-- source: plugins/missile-system/data/balance.json strike -->
- **Defence duel:** SAM wings within range of the target fire up to **4** shots per incoming missile (consuming SAMs). Friendly interceptors flying interception over the target strategic region engage up to **2** missiles per plane (not consumed). If the target state has a radar station, defenders gain a **+25%** shot-chance boost (capped at `95%` per shot).
- **Success & critical failure:** Salvo success reaches its full standard bonus at **200%** (`full_ratio = 2.0`) of required missiles after interception, and keeps scaling logarithmically (`+0.75` extra full bonuses up to `5000%`). Critical failure (disaster) fades out linearly between `100%` and `200%` salvo ratio (including the Risk dial). Target `anti_air`, `radar`, and `interception` script factors are replaced by the live duel above for salvo-panel raids.
- **Intelligence-gated tooltips:** Below **20** target intelligence, enemy defences, expected interceptions, salvo effect, and payload show as `unknown`. Between **20** and **100** intelligence, numbers are displayed with `about` and bounded error; at **100**, exact values are shown. Actual combat always uses the true values.
- **Building damage:** Each surviving missile adds `(attack / 30)` reference hits (strategic bombing for economic targets; ground attack for military targets), divided by target hardness (capped at **12** levels) and multiplied by `x1` (limited success), `x1.5` (success), or `x2` (critical success):

| Hits per building level | Target building |
|---|---|
| `4` / `5` / `6` / `8` | Radar Station (`4`), Fuel Silo (`5`), Anti-Air Battery (`6`), Internet Station / Rocket Site (`8`) |
| `10` / `15` / `20` / `25` | Fossil Powerplant (`10`), Naval HQ / Supply Node (`15`), Air Base (`20`), Naval Base (`25`), Default (`25`) |
| `30` / `35` / `40` / `80` / `120` | Railway (`30`), Military Factory / Dockyard (`35`), Industrial Complex / Infrastructure (`40`), Coastal Bunker (`80`), Enrichment Facility (`120`) |

### Raid types, timers and AI missile support
<!-- source: md-expansion/tools/raid_balance.json & plugins/missile-system/data/balance.json ai_wings -->
- **17 Ship Strike Raids:** One dedicated strike per building type (`3–14` days preparation; `30–180` days per-target cooldown). Seven economic/infrastructure strikes (`rail_way`, `infrastructure`, `internet_station`, `industrial_complex`, `arms_factory`, `fuel_silo`, `dockyard`) share state-level target rows with distinct badges.
- **Widened Origins & Rebalanced Timers:** `divisions_cruise_missile_strike`, `cruise_missile_port_strike`, and `naval_headquarters_strike` also accept `carrier` and `air_base` origins (`7–10` days preparation, `60–120` days cooldown). MD air/carrier strikes prepare in `14–30` days with `60–180` days per-target cooldown. AI raid planning cadence is `14` days (avoiding the same target for `120` days).
- **AI Support:** AI countries with >20 / >50 / >100 military factories ramp missile production; 16 major/regional countries start with missile stock; AI ships automatically create up to **6** VLS/SAM wings (`ceil(cells / 4)`) plus nuclear wings on ~1 in 3 submarines with `>= 8` strike cells; and AI launches both ship and air-launched missile raids when at war (skipping hard 35–120 hit/level targets for small 20-missile ship strikes).

## Tips and common mistakes
- `"No unit fulfills ..."` in the raid list: your launchers in that region lack enough missiles in reach; reload ships in port or switch to the **Planes** tab.
- `"Choose at least one wing that launches"` / `"The chosen wings cannot carry the salvo"`: in **Wing: manual** mode, select one or more wing cards whose combined family capacity meets every missile type in your salvo.
- Empty ship wing slots (`0/4`) stay visible at sea on purpose so they refill automatically when returning to port.

## Not active yet / known limits
- Aircraft nuclear missile slots are all `0` in `balance.json`; aircraft cannot launch nuclear raids unless configured there.
- SAM doctrine in naval combat (consuming ship SAM wings against enemy aircraft) is not implemented.
- Salvo panel UI buttons, tabs, filters and tooltips are in English only (only the 17 ship strike names and descriptions have Brazilian Portuguese localisation).
- Single player only.

## Console commands
| Command | What it does | Status |
|---|---|---|
| `mk_ui_empty show \| hide` | Ship Air Wings list: show or hide empty hangar wings (hidden by default; applies next time a ship panel opens). | Implemented, not tested |
