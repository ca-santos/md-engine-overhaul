# HOI4 New Features — Native Engine Expansion for Millennium Dawn

[![Game](https://img.shields.io/badge/Game-Hearts_of_Iron_IV-red.svg)](https://store.steampowered.com/app/394360/Hearts_of_Iron_IV/)
[![Base Mod](https://img.shields.io/badge/Dependency-Millennium_Dawn_2.0.3-blue.svg)](https://steamcommunity.com/sharedfiles/filedetails/?id=2777392649)
[![Platform](https://img.shields.io/badge/Platform-macOS_x86__64_%2F_Rosetta-lightgrey.svg)]()
[![Mode](https://img.shields.io/badge/Mode-Single_Player-orange.svg)]()

> **Add real missile logistics and salvo raids, physical amphibious embarkation and Expeditionary Units, stand-off AWACS radar orbits, engine performance tuning, and curated submod packs to Millennium Dawn—without modifying your Steam game files.**

---

## 📌 Overview

**HOI4 New Features** extends **Hearts of Iron IV** (`Millennium Dawn: Modern Day Mod`) with gameplay systems that Clausewitz script cannot express on its own.

In unmodded Millennium Dawn:
- Missile-armed ships share flat wing limits, fire abstractly or sit with dead VLS slots, and cannot pool salvos across fleets or aircraft for strategic strikes.
- Amphibious assaults draw from generic convoys without modeling ship well decks, flight decks, physical troop embarkation, or joint Expeditionary Unit task organization.
- AWACS aircraft deploy in multi-plane wings that fly directly into target airspaces and get shot down instead of orbiting safely behind the front with stand-off radar.
- Late-game campaigns suffer from Clausewitz AI/rendering bottlenecks and fragmented third-party submod conflicts.

**HOI4 New Features** pairs native playset-gated **plugins** (running on an APFS-cloned local copy of the game) with the **`MD Expansion`** mod and a configurable addon loader (`submods.conf`) so every system activates cleanly only when its mod is enabled in your playset.

---

## ⚙️ Core Systems & Features

### 1. Missile Warfare, VLS Logistics & Salvo Raids (`missile-system`)

Turns missiles into real stockpile items carried by ships, submarines, land silos, and strike aircraft:

- **Per-Design VLS & AA Capacity**: Surface ships and submarines gain `ceil(cells / 4)` 4-missile wing slots based on their installed VLS and naval anti-air cell modules. Aircraft carriers always keep their real hangars.
- **Naval Combat Missile Doctrine**: Launcher ships size their missile salvos (`1–4` per ship) from enemy strength and crew experience, boost surface attack during the battle, detach surplus ships, and retreat if outgunned.
- **No Resupply at Sea**: Launcher ships never refill missiles at sea. After combat (`96 h` cooldown) or when dropping below half capacity, ships detach alone to a friendly port, reload from the country stockpile, and return to their fleet.
- **Fleet & Ship Missile UI**: Dedicated missile buttons on fleet headers and ship rows open the **Air Wings by Base** screen with a **Type** filter (`All`, `Guided`, `Hyper.`, `Ballistic`, `Nuc.Ball.`, `Nuclear`, `SAM`), **Per click** quantity selector (`x1`, `x5`, `x10`, `Fill all`), and a **Back** button (`Backspace`).
- **Salvo Raid Planner (`F9`)**: Replaces the single-wing raid picker for missile strikes with a full salvo planner featuring:
  - **Launchers Tab**: Pool missiles across surface ships, submarines, and land silos in range; toggle individual launchers; right-click a launcher row to center the camera on it; view active launchers directly on the raid map.
  - **Planes Tab**: Launch cruise, hypersonic, and ballistic salvos from land air bases and aircraft carriers (`Wing: auto` or grouped `Wing: manual` mode), using per-hardpoint/bomb-bay capacities (`plugins/missile-system/data/balance.json`) and combined missile + aircraft mission-radius reach.
  - **SAM & Interceptor Duel**: Target SAM wings (up to 4 shots per missile, SAMs consumed) and intercepting fighters (2 engagements per plane), boosted by target state radar (`+25%`).
  - **Intelligence-Gated Tooltips & Scaling**: Enemy defence readouts scale with target intelligence (`unknown` below `20`, approximate `about` up to `100`, exact at `100`). Larger salvos increase success probability up to `5000%` ratio and fade out critical-failure (disaster) risk by `200%` salvo ratio.
  - **17 Ship Strike Targets & Balanced Timers**: Dedicated strikes for all 17 building types (`3–14` days preparation, `30–180` days per-target cooldown), state-grouped badges for 7 economic/infrastructure targets, and rebalanced timers across MD cruise/air/carrier strikes.
- **Full AI Support**: AI nations follow factory-scaled missile production strategies, receive starting stockpiles (16 major/regional powers), automatically populate VLS/SAM/nuclear wings on their ships, and plan both ship- and air-launched missile raids.

---

### 2. Amphibious Operations & Expeditionary Units (`amphibious-ops`)

Replaces abstract convoy invasions with physical ship-to-shore lift, typed deck capacities, and combined-arms **Expeditionary Units (ExU / UEx)**:

- **Physical Embarkation & Naval Counter Chips**: Dock an amphibious task force (`helicopter_operator` hull with an amphibious deck module), click **Embark**, and select divisions in that port. Embarked divisions leave the map without spending convoys and appear as an interactive chip on the naval counter.
- **Typed Ship Slots & New Deck Modules**: Every ship provides **Troops**, **Aviation**, and **Armor / Heavy** combat-width slots from its Battery deck module plus hull tier bonuses (`+1` to `+6` Troops, etc.). Embarking **Armor** requires a **Well Deck** and **Vehicle Deck**; **Aviation** requires a **Flight Deck**. Includes two new submod modules (**Dock Landing Ship** and **Transitional Amphibious Assault**) unlocked automatically after **Aircraft Carrier Engineering**.
- **Assault vs. Administrative Mode**: Assault embarkation uses **75%** of ship slots and enforces amphibious capability plus technology-based combat width limits (`8` → `12` → `18` → `24` → `36`). Administrative mode (`mk_embark_admin 1`) uses **100%** of slots for port-to-port transport.
- **Beach Landing Picker & Invasion Planner**: Click **Land** in a friendly port to disembark immediately, or at sea to mark eligible coastal provinces (own or at-war territory) and right-click to begin a beach assault at `1/5` base preparation time. Embarked task forces also serve as valid sea origins in the army's normal naval invasion planner.
- **Expeditionary Units (ExU / UEx)**:
  - Assign **Primary** and **Secondary** roles (`Command`, `Infantry`, `Armor`, `Fires`, `Aviation`, `Logistics`, `Raid`) per template in the Division Designer. Roles unlock via landing craft technologies or national doctrines (`USA`, `ENG`, `BRA`, `SOV`, `CHI`, `DEFAULT`).
  - Form or dissolve an Expeditionary Unit directly from the army header button (`ExU` / `UEx`).
  - **Role Trade-offs, Cohesion & Support Ships**: Active roles (`>= 50%` strength) and attached **Support ships**, **Repair ships**, and **Floating harbors** modify combat stats, organisation recovery, sea sustainment (`15` base days), and landing preparation; unit cohesion (`0–100`) tracks division dispersion from the task force or command anchor.

---

### 3. Stand-off AWACS & Air Overhaul (`air-overhaul`)

Overhauls early-warning aircraft so they operate as true long-range radar platforms instead of frontline dogfighters:

- **1-Aircraft Wings & Scaled Cost/Value**: Land (`large_awacs`) and carrier (`cv_med_awacs`) AWACS operate in **1-plane wings** at ~**6×** production cost (`1055–2485` IC per radar module level) and **6×** air superiority and recon intel output, scaling smoothly down to `20%` mission efficiency.
- **2000 Starting OOB Split**: Splits 45 multi-plane AWACS wings in Millennium Dawn's 2000 start into 302 1-plane wings while keeping exact country aircraft totals intact.
- **Automatic Stand-Off Orbit & Dynamic Evasion**: Assign an AWACS wing to any target region as usual. Based on its radar range (`500 / 750 / 1000 / 1250 / 1500 km` across module levels 1–5), the engine stations the aircraft in the safest, furthest reachable neighbor region (preferring uncontested own/allied airspace). If enemy fighters contest its orbit, it dynamically shifts to another safe orbit; only when all reachable orbits are contested does it enter air-to-air combat.
- **Airborne Radar Map Visibility**: While flying, AWACS projects radar fog-of-war intel (`200`) onto covered land provinces in the target region during both peace and war.

---

### 4. Integrated Submod Pack & `submods.conf` (`submod-loader`)

Mounts curated third-party and custom addons from `md-expansion/addon/` cleanly at startup without creating `.mod` clutter in `~/Documents` or conflicting with Millennium Dawn's `replace_path` rules. Toggle each pack or tune settings in `submods.conf`:

| Addon ID | What It Adds | Key `submods.conf` Options |
|---|---|---|
| `md-new-companies` | **Millennium Dawn New Companies** (38+ units), **New Companies Expanded** (218 sub-units, 17 categories, 9 doctrines/techs, 3D models), plus **8 extra companies** (Fuel Tanker, Ammunition, Electronic Warfare, Water Purification, CBRN Decontamination, Mine Clearing, Counter-Drone, Civil Affairs) | `on` / `off` |
| `md-gameplay-tweaks` | **Ebbys Decisions**, **Market Civ Cap** (`15`), **Linear Leader XP Gain**, hardened **NSB Border Conflicts** (cooldowns, stability/war-support/strength/opinion checks), **Ebby Tweaks** (non-exclusive traits, MIOs, carrier AI fix), and **Recycle IT!** (308 equipment conversion tiers) | `NSB_border_conflicts`, `max_civ_factories_per_contract`, `linear_xp_gain`, XP/CP/efficiency/carrier caps |
| `md-qol-ui` | **Map Modes+**, **Dismiss Leaders**, **State Interactions**, and **Medals For Everyone** (patched for MD 2.0.3 compatibility) | `medals_vps_for_history_entry`, `medals_max_entry_elision_count` |
| `md-performance` | **FPS Map** shaders, particles, and arrows + **Ebby graphics cutoffs** + **ZZZ region merge/remove** performance game rules | `bloom`, `draw_fow_cutoff`, `draw_shadows_cutoff`, weather/icon/building distance cutoffs |
| `alternative-base-icons` | Alternative air/naval base icons, colored small ship counters, 48-frame colored air wing strip (updated for MD 2.0.3), and colored theater alert icons | `on` / `off` |

---

### 5. Engine Performance, Crash Safeguards & Peace Recovery

- **Clausewitz Performance Optimizer (`perf-optimizer`)**: Time-slices AI hourly country updates (4-hour default), caps frame rendering at speeds 4–5 (`33 ms` default), tracks AI/supply/GPU draw-call latency (`mk_perf_stats`), and tunes 21 engine defines in memory (`mk_perf_tune`, `mk_perf_render`, `mk_perf_toggle`).
- **Crash Watch Safeguards (`crash-watch`)**: Prevents known HOI4/MD crashes with bounds-checked stable sorting in strategic-region air dominance, dangling `CAirMission` pointer cleanup on destruction, safe pointer validation during parallel hourly air updates, and detailed backtrace logging on assertions/signals.
- **Peace Conference Safeguard (`peace-safeguard`)**: Provides console recovery commands (`mk_pc_exit`, `mk_pc_pass`, `mk_pc_status`) when a peace conference UI becomes stuck.

---

## 🚀 Quickstart (macOS, APFS, Steam Running)

The Steam install in `../hoi4.app` is **never modified**. Everything builds into `build/game/` using APFS clones.

### Prerequisites
1. **Hearts of Iron IV** (`macOS x86_64`, build UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`; runs via Rosetta on Apple Silicon).
2. **Millennium Dawn: A Modern Day Mod** (`2.0.3`) and **`MD Expansion`** enabled after it in your Paradox playset (point `~/Documents/Paradox Interactive/Hearts of Iron IV/mod/md_expansion.mod` at `md-expansion/`).
3. **Steam** running, **Single Player** only.

### Build & Launch
```bash
cd hoi4-new-features
./hoi4nf setup                         # One-time: Python venv (capstone), clang check
./hoi4nf build                         # Clone game root + patch build/game/hoi4_mod.app (rerun if hooks.tsv changes)
./hoi4nf install                       # Compile core + plugins into build/game/modkit/
./hoi4nf run --yes -- -continuelastsave
```

For normal play without runtime probe injection, use `./hoi4nf run-prod --yes` or double-click `hoi4nf-prod.command`. Edit `submods.conf` before launching to toggle addons or tweak define settings. In the game console (`` ` ``), type `mk_status` to verify active plugins.

---

## 📚 Player Wiki & Documentation

- **Bilingual Player Wiki** (step-by-step guides, numbers, UI labels, status & console commands):
  - **Index**: [`wiki/README.md`](wiki/README.md)
  - **English (`wiki/en/`)**: [Missile Ships & Raids](wiki/en/missile-ships-and-raids.md) · [Amphibious Operations](wiki/en/amphibious-operations.md) · [Expeditionary Unit](wiki/en/expeditionary-unit.md) · [Ship Designer (Amphibious)](wiki/en/ship-designer-amphibious.md) · [Stand-off AWACS](wiki/en/air-overhaul-awacs.md) · [Bundled Submods & Config](wiki/en/bundled-submods.md) · [Peace Conference Commands](wiki/en/peace-conference-commands.md)
  - **Português — Brasil (`wiki/pt-br/`)**: [Navios de Mísseis e Incursões](wiki/pt-br/missile-ships-and-raids.md) · [Operações Anfíbias](wiki/pt-br/amphibious-operations.md) · [Unidade Expedicionária](wiki/pt-br/expeditionary-unit.md) · [Designer de Navios (Anfíbios)](wiki/pt-br/ship-designer-amphibious.md) · [AWACS Stand-off](wiki/pt-br/air-overhaul-awacs.md) · [Submods Integrados e Config](wiki/pt-br/bundled-submods.md) · [Comandos da Conferência de Paz](wiki/pt-br/peace-conference-commands.md)
- **Developer & Technical Reference**: [`docs/README.md`](docs/README.md) · [`CLAUDE.md`](CLAUDE.md) · [`docs/verification-log.md`](docs/verification-log.md)

---

## ⚠️ Honest Limits

- **Single Player Only**: Direct engine calls and runtime modifications desynchronize multiplayer checksums.
- **One Game Build & OS**: Built specifically for macOS `x86_64` (UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`). The loader aborts safely on mismatched builds; Windows and Linux are not supported yet (`docs/platform-notes.md`, `docs/cross-platform-plan.md`).
- **Verification Scope**: Each wiki page explicitly separates features that are **Tested in game** from those that are **Implemented, not tested**; see [`docs/verification-log.md`](docs/verification-log.md) for full runtime evidence.
