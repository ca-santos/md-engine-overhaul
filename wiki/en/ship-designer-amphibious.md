# Ship designer: amphibious deck modules and landing craft technologies

Amphibious ships are helicopter operator hulls with an amphibious deck module. The module decides how many divisions of each kind the ship can carry; the landing craft technologies decide how wide an assaulting division may be and which Expeditionary Unit roles you can use.

**Status:** Tested in game (owner, 2026-11-26): the amphibious deck modules in the ship designer and their slot text. Implemented, not tested: the two newest modules (Dock Landing Ship and Transitional Amphibious Assault) with their unlocking technologies, and the technology tooltips that show the assault width limit and the unlocked roles.

**Requirements**
- Millennium Dawn with the submod `MD Expansion` enabled (the modules, technologies and texts come from the submod). The embark rules need the native plugin and single player; see [Amphibious operations](amphibious-operations.md).
- A helicopter operator hull (1970 to 2075 Helicopter Operator Hull, tiers 1 to 6).

## How to use
1. Research Aircraft Carrier Engineering. It unlocks the first three deck modules (Amphibious Transport Dock, Multipurpose Helicopter Assault, Landing Helicopter Assault).
2. Open the ship designer, pick a helicopter operator hull and put a deck module in the deck slot of the light flight deck category. Hover the module: its text lists the Expeditionary Capacity in combat width slots (Troops, Aviation, Armor / Heavy), the decks (Well Deck, Vehicle Deck, Flight Deck) and the line "Assault embarkation uses 75% of ship slots; Administrative uses 100%. Helicopter operator hulls add tier bonuses."
3. For the Dock Landing Ship, the country also gets the technology "Dock Landing Ship Configuration" automatically once it has Aircraft Carrier Engineering. For the Transitional Amphibious Assault module, the country gets "Transitional Amphibious Assault Configuration" once it has Aircraft Carrier Engineering and Improved Helicopter Deployment. You do not research these two: the game grants them at game start, when a research completes and weekly. They have no research screen entry to click.
4. Build the ship and put it in a task force. The task force panel and the ship tooltip show its capacity ("Ship Expeditionary Capacity": Troops, Aviation, Armor / Heavy, Decks).

## How it works

### Deck modules
Slots are combat width points. Assault embarks use 75% of them, administrative 100%. The hull tier adds more (table in [Amphibious operations](amphibious-operations.md)).

### Battery module

| Battery module | Troops | Aviation | Armor / Heavy | Well deck | Flight deck |
|---|---|---|---|---|---|
| Amphibious Transport Dock | 8 | 2 | 8 | yes | yes |
| Multipurpose Helicopter Assault | 8 | 8 | 2 | no | yes |
| Landing Helicopter Assault | 10 | 10 | 6 | yes | yes |
| Advanced Helicopter Assault | 10 | 8 | 8 | yes | yes |
| Hyper Advanced Helicopter Assault | 12 | 12 | 8 | yes | yes |
| Dock Landing Ship | 6 | 0 | 12 | yes | no |
| Transitional Amphibious Assault | 9 | 6 | 5 | yes | yes |

- Well Deck and Vehicle Deck are needed to embark Armor. Flight Deck is needed to embark Aviation. The Multipurpose Helicopter Assault has no well deck (no Armor); the Dock Landing Ship has no flight deck (no Aviation).
- Every flight deck module has a deck size of at least 1; the Dock Landing Ship has no deck.
- The first five modules are from Millennium Dawn. Their unlocking technology for the last two (Advanced Helicopter Assault, Hyper Advanced Helicopter Assault) was not found in the data files read.

### Landing craft technologies
Each landing craft technology raises the assault width limit and some unlock Expeditionary Unit roles. The tooltip of the technology shows "Expeditionary assault width limit" and "Unlocks Expeditionary role: <role>" under its stats, and a section "Expeditionary Amphibious Assault" in its description.

### Landing craft tech level

| Landing craft tech level | Assault width limit | Unlocks |
|---|---|---|
| 1 | 8 | Command, Infantry |
| 2 | 12 | Fires, Logistics |
| 3 | 18 | Armor |
| 4 | 24 | Aviation, Raid |
| 5-10 | 36 | - |

Technologies: Landing Craft (level 1), Amphibious Assault Ship (2), Air-Cushioned Landing Craft (3), Modern Landing Craft (4), Specialized Protective Equipment (5), and levels 6 to 10 (no new roles; the limit stays 36). The first one also unlocks the support equipment (Support Ship, Repair Ship, Modular Causeway System) used by the Expeditionary Unit.

### Without amphibious ships
A country with no helicopter operator ship gets a landing penalty ("No Amphibious Ships") from the submod scripts.

## Tips and common mistakes
- A module is missing in the designer: check that you have researched Aircraft Carrier Engineering (and Improved Helicopter Deployment for the Transitional module) and that the hull is a helicopter operator hull.
- Armor does not embark: use a module with a Well Deck and a Vehicle Deck.
- A division is "Over cap": research the next landing craft technology.

## Not active yet / known limits
- The module text numbers and the plugin's slots come from the same data file; if you edit one, edit both.
- The names of landing craft technologies are shown in English in the Brazilian Portuguese game, as far as the localisation files show.

## Console commands
`mk_amph` and `mk_meu_ships` report the capacity of your task forces; see [Amphibious operations](amphibious-operations.md).
