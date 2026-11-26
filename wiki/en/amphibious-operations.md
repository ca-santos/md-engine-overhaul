# Amphibious operations

Divisions are carried on amphibious task forces (ships with helicopter operator hulls and amphibious deck modules), sail with them, and land in a port or on a beach.

**Status:** Tested in game (owner, 2026-11-26): the Embark flow, the embarked-division chips on the naval counters, landing, the ship slots report and the ship and fleet tooltips (checked before the latest edits). Implemented, not tested: refusal messages on screen, landing against defenders, the planned-invasion path, the air wing link, the effects that change landing preparation and organisation (see [Expeditionary Unit](expeditionary-unit.md)).

**Requirements**
- Single player only. The plugin calls the engine directly and is not safe in multiplayer.
- The submod `MD Expansion` must be enabled in the playset (the plugin does not start without it), on top of Millennium Dawn.
- A task force with at least one ship that has a helicopter operator hull and an amphibious deck module (see [Ship designer: amphibious modules](ship-designer-amphibious.md)).
- Divisions must belong to an Expeditionary Unit and have a primary role (see [Expeditionary Unit](expeditionary-unit.md)).
- For an assault embark, the division must be amphibious capable and not wider than the landing craft limit of your technology.

## How to use

### Embark in a port
1. Dock an amphibious task force in one of your ports and select it.
2. In the task force panel click **Embark** (next to the composition editor button). The map switches to the army view, centred on the port. Embark mode starts and a **Pick troops** button appears (its tooltip: "Select the divisions to embark on the map (they must stand in this port). Click here to cancel.").
3. Select the divisions standing in that port: click one, or drag a box. Keep the selection still for a moment.
4. If the task force can carry them, they disappear from the map and appear as one chip on the naval counter (number of divisions, strength and organisation bars). If not, nothing embarks and a message says why (see "Tips and common mistakes").
5. To cancel, click **Pick troops** again, or select something that cannot be embarked.

Embarked divisions cannot receive orders. Hover the chip for the group tooltip (Expeditionary Unit name, cohesion, divisions with role, width, strength, organisation); click it to select all embarked divisions. Each task force owns one permanent army, named after it: embarked divisions move into it and stay in it after landing.

### Land in a port of yours
1. Select the task force in port and click **Land**.
2. The divisions disembark at once.

### Land on a beach
1. Select the task force at sea and click **Land**.
2. The map switches to the army view and marks the coastal provinces next to the task force that you can land on: your own provinces, or those of a country you are at war with.
3. Right-click one of the marked provinces. Esc cancels.
4. After the preparation time the divisions land on that province. Their organisation drops on arrival, as in a normal naval invasion.

### Planned invasion
The sea province of a task force with embarked divisions is accepted as the origin in the army's normal naval invasion planner. When the planned order is executing and ready, the plugin lands the divisions. Status: Tested in game (owner comment, partial); the full order from the army panel after the full preparation was not tested.

## How it works

### Slots
Each amphibious ship has typed slots, measured in combat width: **Troops**, **Aviation** and **Armor / Heavy**. They come from the deck module installed in the Battery slot plus a bonus from the hull tier. A division needs as many slots as its combat width (width 20 needs 20 slots).

| Role of the division | Slots it uses |
|---|---|
| Infantry, Command, Fires, Logistics | Troops |
| Armor | Armor / Heavy, and the task force needs a ship with a Well Deck and a Vehicle Deck |
| Aviation | Aviation, and the task force needs a ship with a Flight Deck |
| Raid | Troops first; if troops run out, spare Aviation slots of ships with a Flight Deck |

Large demands are placed first (Armor, then Aviation, then Raid, then the rest). A division goes on one ship if it fits, otherwise it is split over the compatible ships of the task force. A ship reserved for another Expeditionary Unit is skipped.

<!-- hull bonus: plugins/amphibious-ops/data/meu_config.json ship_modules.hull_bonus_per_tier -->
Hull bonus added to the module slots:

| Hull | Troops | Aviation | Armor / Heavy |
|---|---|---|---|
| Helicopter Operator Hull tier 1 | +1 | +0 | +0 |
| Helicopter Operator Hull tier 2 | +2 | +1 | +1 |
| Helicopter Operator Hull tier 3 | +3 | +2 | +2 |
| Helicopter Operator Hull tier 4 | +4 | +2 | +2 |
| Helicopter Operator Hull tier 5 | +5 | +3 | +3 |
| Helicopter Operator Hull tier 6 | +6 | +4 | +4 |

Module slots per deck module are in [Ship designer: amphibious modules](ship-designer-amphibious.md).

### Assault and administrative mode
- **Assault** uses 75% of the slots of the ships. Only amphibious capable divisions within the width limit may embark. Status of the 75% rule: Implemented, not tested.
- **Administrative** uses 100% of the slots and allows divisions over the width limit and non-amphibious divisions. It is switched with a console command (see below); there is no button for it.

### Width limit by technology
The landing craft technologies raise the width limit of an assault embark and unlock Expeditionary Unit roles.

### Landing craft tech level

| Landing craft tech level | Assault width limit | Unlocks |
|---|---|---|
| 1 | 8 | Command, Infantry |
| 2 | 12 | Fires, Logistics |
| 3 | 18 | Armor |
| 4 | 24 | Aviation, Raid |
| 5-10 | 36 | - |

### Organisation and supply
- Organisation is held while embarked. Roles and support ships change how fast it recovers and how long the force can stay at sea (see [Expeditionary Unit](expeditionary-unit.md)). Sea sustainment starts at 15 days; after that an embarked division loses 8% of its maximum organisation per day. Status: Implemented, not tested.
- Embarked units do not use the convoy pool.
- Landing preparation takes one fifth of the normal naval invasion preparation time, then role and support ship effects change it. Status: Implemented, not tested.
- Saving and loading keeps the transfers, armies and the division-to-task-force link.

### Without an amphibious ship
Script rules of the submod (these work even without the plugin): a country with no amphibious assault ship gets a landing penalty (strict for the player, soft for the AI): "No Amphibious Ships". An AI country with amphibious ships gets a small bonus: "Amphibious Assault Ships".

### Worked example
A task force has one ship with the Landing Helicopter Assault module on a tier 3 hull. Slots: Troops 10+3 = 13, Aviation 10+2 = 12, Armor / Heavy 6+2 = 8 in administrative mode. In assault mode 75% of those slots count. Rounding of the 75% was not verified.

## Tips and common mistakes
Messages the game shows when embarking is refused, and what to do:

| Message | What to do |
|---|---|
| "The task force must be docked in a port to embark divisions." | Move the task force into one of your ports. |
| "A selected division is not standing in a port." | Select only divisions that are in the port of the task force. |
| "This task force has no amphibious helicopter-operator ships." | Add a ship with a helicopter operator hull and an amphibious deck module. |
| "No unreserved amphibious ships available in this task force." | The ships are reserved for another Expeditionary Unit. |
| "... has no primary Expeditionary Unit role (assign one in the Division Designer)." | Set a role in the Division Designer. |
| "... does not belong to an Expeditionary Unit: form one with the Expeditionary Unit button of its army before embarking." | Form an Expeditionary Unit from its army. |
| "... is not amphibious-capable (non-amphibious line battalion)." | Change the template, or use administrative mode. |
| "... exceeds the landing craft assault width limit" | Make the division narrower or research a higher landing craft tech. |
| "Cannot mix divisions from different Expeditionary Units on the same task force." | Embark one Expeditionary Unit per task force. |
| "Armor embarkation requires at least one ship with a Well Deck." / "...a Vehicle Deck." | Add a ship with these decks (not the Multipurpose Helicopter Assault). |
| "Aviation embarkation requires at least one ship with a Flight Deck." | Add a ship with a flight deck (not the Dock Landing Ship). |
| "Insufficient Armor / Heavy well-deck capacity in this task force." / "Insufficient Aviation flight-deck capacity in this task force." / "Insufficient Troop berth capacity in this task force." / "Insufficient Troop and Aviation capacity for Raid force." | Add ships or embark fewer divisions. |

The refusal is shown with the title "Embarkation refused — no division embarked:" (or "Some divisions did not embark:") and, for capacity, the lines "Required" and "Available". Status of these messages on screen: Implemented, not tested.

## Not active yet / known limits
- Combat on landing against defenders, the effects of `on_naval_invasion` events and the floating harbor at a plugin landing were not tested.
- The air wing link of the ships to the army is off (dry run) by default. Status: Implemented, not tested.
- Not multiplayer safe.
- The Embark and Land button labels and tooltips are not translated in the Brazilian Portuguese localisation file.

## Console commands
Type in the game console.

| Command | What it does | Status |
|---|---|---|
| `mk_embark` | Embark the selected divisions on an amphibious task force in the same port. | Implemented, not tested |
| `mk_disembark` | Disembark the selected embarked divisions (or the divisions of the selected task force) in one of your ports. | Implemented, not tested |
| `mk_land <province id>` | Land the selected embarked divisions in that province (own or at-war territory only; instant, with an organisation penalty). | Tested in game (lab) |
| `mk_embark_admin [0\|1]` | Toggle or set administrative embark mode: 1 = 100% of the slots, over-width allowed; 0 = assault, 75%. | Implemented, not tested |
| `mk_amph` | Report: amphibious task forces with their capacity from the ship modules and embarked force. | Implemented, not tested |
| `mk_meu_ships` | Typed ship slots (troops, aviation, heavy with well deck) of your amphibious task forces, from the real ship designs. | Tested in game (before the latest edits) |
| `mk_meu_arg <group id>` | Report whether the Expeditionary Unit fits on your first amphibious task force in assault mode (75%). | Implemented, not tested |
| `mk_meu_arg_admin <group id>` | The same check in administrative mode (100%). | Implemented, not tested |
| `mk_meu_arg_reserve <group id>` | Reserve the amphibious ships of your first amphibious task force for that Expeditionary Unit. | Implemented, not tested |
| `mk_meu_arg_release <group id>` | Release the reserved ships. | Implemented, not tested |
| `mk_adopt` | Repair: bind the selected divisions that are in a naval transfer to the selected task force (after loading an old save). | Tested in game |
| `mk_wings <0\|1\|2>` | Air wings of the task force's ships and its army: 0 off, 1 dry run (default), 2 attach or detach the wings. | Implemented, not tested |
