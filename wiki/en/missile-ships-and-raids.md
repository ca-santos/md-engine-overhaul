# Missile ships and raids

Submarines and surface ships with launcher modules carry real missiles in wings of 4, use them in naval combat, reload only in port, and can launch missile raids from the raid screen with a salvo panel.

**Status:** Tested in game (author, 2026-11-17 and 2026-11-18): wing capacity per ship design, combat missile rules and retreat, reload, return to port, the Air Wings by Base additions, the picker toolbar and the Back button, the salvo panel and the raid with missile reservation, no resupply at sea, the reload trip of a single ship, and reading and using up SAM missiles. Implemented, not tested: the new layout of the salvo panel (pages, land launchers, sorting and filter buttons, missile icons), salvo range checks, damage by salvo strength, raids of other countries and raids from air bases, interceptor aircraft in the defence, refund on cancel, the 17 missile strike raid types, missile submarines.

**Requirements**
- Single player only.
- Both submods enabled after Millennium Dawn: `Millennium Dawn - Missile VLS` and `MD Expansion` (the plugin needs both). Without the plugin, the buttons do nothing useful and combat is vanilla; an event says "Native layer not running".
- Launcher modules on the ship design (VLS cells and anti-air cells).

## How to use

### Equip a ship
1. In the ship designer, add VLS cell modules (surface or submarine) or anti-air cell modules. Each module adds cells; the ship gets one slot per 4 cells.
2. In the fleet panel, the missile button opens the missile wings of the launcher ships of the fleet. Tooltip: "Missiles: opens the missile wings of the launcher ships of this fleet." The per-ship button opens the Air Wings by Base screen for that ship only. A **Back** button (also Backspace) returns to the fleet screen you came from.
3. Pick missiles with "Select a rocket". The toolbar has the filter **Type:** (All, Guided, Hyper., Ballistic, Nuc.Ball., Nuclear, SAM) and **Per click:** (x1, x5, x10, Fill all). Shift+click fills every free slot. Slots stay marked while the stockpile has no missiles and fill when stock arrives.

### Launch a missile raid
1. Press F9 (Military Raids) and click a target. In the setup window "Plan Raid" a salvo panel replaces the unit and origin lists for the missile strike raids.
2. Header: "Salvo: <selected> / <required>". Use the buttons of each missile row (-10, -, +, +10, Max, Clr) to choose the missiles. Switch launchers on or off by clicking them. **Auto** fills the requirement; **Confirm** continues to the game's own instance window.
3. If no missiles are in reach the panel says "No missiles available".
4. Creating the raid takes the selected missiles out of the ships (reservation). Launching spends nothing more.

## How it works

### Capacity and combat
- A wing holds 4 missiles. A ship has slots = ceil(cells / 4). Example: a submarine with 32 submarine VLS cells has 8 slots of 4 missiles; anti-air cells only take SAM wings.
- In naval combat your launcher ships choose how many missiles to fire from the enemy strength and the crew experience: a weak enemy gets none, a strong one gets up to 4 per ship. Fired missiles raise the attack of the ships of your side for that combat. A fleet that cannot cover the threat retreats; with a large surplus the weakest contributors leave.
- After a combat, ships that fired or retreated are reloaded from the stockpile after 96 hours. Ships that retreated or fell under 25% of their missiles go to port.

### No resupply at sea
A launcher ship is never resupplied at sea. In a friendly port the wings fill from the stockpile. A ship that runs low (below half of its missile slots) goes alone to a friendly port, reloads, and returns to its fleet.

### Raids
- The requirement of the raid counts the missiles of all launcher ships of the strategic region, not a single wing.
- Missile strikes: 17 raid types, one per target type (Air Base, Naval Base, Radar Station, Anti-Air Battery, Naval Headquarters, Rocket Site, Fuel Silo, Supply Node, Railway, Fossil Fuel Powerplant, Industrial Complex, Military Factory, Dockyard, Infrastructure, Coastal Bunker, Enrichment Facility, Internet Station). Preparation is 1 day; the damage grows with the salvo. Example from the author's test: 50 missiles gave a success chance of 58%, 100 missiles 65%.
- The enemy defends with SAM missiles and interceptor aircraft; defences use up SAMs. Missiles out of range are not offered.

## Tips and common mistakes
- "No unit fulfills ..." in the raid list: the ships of the region do not hold enough missiles; reload them in port.
- A ship with a hangar (carrier) is never a launcher.
- An empty slot stays empty at sea (0/4); this is intended.

## Not active yet / known limits
- Missile raids from the panel have not been checked in the running game since the layout change.
- The SAM doctrine in naval combat is not implemented. Mixed submarine and surface enemies were not verified.
- Tooltips of the new buttons are in English only.
- The plugin text of the panel (header, "Launchers", "Auto", "Confirm") is English only.

## Console commands
| Command | What it does | Status |
|---|---|---|
| `mk_ui_empty show \| hide` | Ship Air Wings list: show or hide empty wings (hidden by default; applies the next time a ship panel is opened). | Implemented, not tested |
