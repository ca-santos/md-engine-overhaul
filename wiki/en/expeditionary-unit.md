# Expeditionary Unit (ExU)

An Expeditionary Unit is a group of divisions with different roles (infantry, armor, aviation and so on) that is formed from one army, embarks together on an amphibious task force and gets buffs and drawbacks from its roles and from its support ships.

**Status:** Tested in game (owner, 2026-11-26): forming and dissolving an Expeditionary Unit with the army header button, the role panel and role dropdowns in the Division Designer, the role unlock and the locked-role display. Implemented, not tested: the doctrine default when forming (other than the generic one), the combat effects, the role trade-off numbers, the new role effect tooltips, landing preparation and organisation effects, sea sustainment attrition, the tooltips of the landing craft technologies. The cohesion update and the statistic effects are Implemented, seen only in the game log.

**Requirements**
- Single player only.
- Submod `MD Expansion` enabled in the playset.
- Divisions with a role set in the Division Designer, and the role unlocked by a landing craft technology (or by your country's own doctrine).

## How to use

### 1. Set the roles in the Division Designer
1. Open the Division Designer and select a template. Save it first: "Save the template first: roles belong to a saved template."
2. In the Expeditionary Unit panel, open the primary role dropdown (marker "Prim.") and pick a role. Open the secondary role dropdown ("Sec.") for an optional second role. "Clear role" removes a role.
3. The panel also shows: "Amphibious assault: Capable" or "Not amphibious"; the width against the landing craft limit ("Assault embark OK", "Over cap: normal transport only", "Tech lvl 0: no assault embark"); and the composition by role.
4. A locked role card is greyed with "Locked: landing craft tech level N". Roles the template does not meet are shown in yellow with the reason; you can still save.

Roles belong to the template, not to the division. A role is read from the battalions of the template (see "Which battalions give which role").

### 2. Form the Expeditionary Unit
1. Open the army list. In the header of an army, click the square button with the ship picture (next to the select all button; short label **ExU**).
2. All divisions of that army form the Expeditionary Unit, and the army itself becomes it. The button plate turns green.
3. Hover the button: "Click to form an Expeditionary Unit from the divisions of this army. Their roles come from their templates (Division Designer)." The tooltip also shows the doctrine fit (required roles filled or missing).
4. A division without a role, or with a locked role, cannot join; the reason is shown.

### 3. Dissolve it
Click the same button: "Click to dissolve the group (the divisions stay in this army)."

### 4. Embark
Embark the divisions on an amphibious task force as described in [Amphibious operations](amphibious-operations.md). Divisions of different Expeditionary Units cannot share a task force.

## How it works

### Roles and when they unlock
Roles are unlocked by the landing craft technologies. A country that has its own doctrine below (USA, ENG, BRA, SOV, CHI) has the roles of that doctrine from the start.

### Landing craft tech level

| Landing craft tech level | Assault width limit | Unlocks |
|---|---|---|
| 1 | 8 | Command, Infantry |
| 2 | 12 | Fires, Logistics |
| 3 | 18 | Armor |
| 4 | 24 | Aviation, Raid |
| 5-10 | 36 | - |

Roles: Command, Infantry, Armor, Fires, Aviation, Logistics, Raid.

### Which battalions give which role
<!-- source: meu_config.json subunits (role_tags) and roles (kind, min_ratio, min_units) -->
- Infantry needs at least 60% of the template to be infantry battalions; Armor and Raid need at least 50% armor or raid battalions. Command, Fires, Aviation and Logistics need at least one battalion or company of that kind.
- Examples: marine and infantry battalions give Infantry; mechanised and armored battalions give Armor; artillery, rocket artillery and anti-air battalions give Fires; attack helicopter and air assault units give Aviation; engineer, maintenance and support companies give Logistics; headquarters companies give Command; commando, ranger, special forces and light air infantry give Raid.

### Doctrines (recipes)
A doctrine is a preset. It lists the roles the unit needs ("required") and those that are welcome ("optional"). It is not a filter: a division with another role still joins as an extra. When you form a unit, your country's own doctrine is used if it has one; otherwise the generic Amphibious Task Group.

### Doctrine

| Doctrine | Required roles | Optional roles |
|---|---|---|
| MEU (USMC) (USA) | Aviation, Infantry, Armor | Raid, Fires |
| 3 Commando Brigade (ENG) | Infantry, Fires, Aviation, Logistics | Command |
| Amphibious Task Group (Brazil) (BRA) | Command, Infantry, Logistics | Aviation |
| Naval Infantry Assault Group (SOV) | Infantry, Armor, Fires | Aviation |
| PLANMC Amphibious Group (CHI) | Infantry, Armor, Fires | Aviation |
| Amphibious Task Group (DEFAULT) | Infantry, Logistics | - |

### Effects of roles
A role gives its "present" effects while a division with that role has at least 50% strength. The primary role counts fully, the secondary role counts half, and extra divisions of the same role add 35% each (up to three divisions). A role that the doctrine requires and nobody fills applies the "missing" column instead.

Cohesion scales both the benefits and the drawbacks of the roles (at 50% cohesion everything is halved). While the doctrine is incomplete only the benefits are halved; the penalties of a missing role are not scaled. Divisions under 50% strength do not count. The values are small on purpose: the largest single role value is +6.5%.

### Effects

| Role | While present | If required and missing |
|---|---|---|
| Command | -1% Soft attack, +1% Defense, -1% Movement speed, -4% Landing preparation time, +10% Cohesion gain | +4% Landing preparation time, +20% Cohesion loss |
| Infantry | +5.5% Soft attack, -3% Hard attack, +3% Defense, -1% Breakthrough, +4% Defense on the beachhead, +2% Organisation recovery | -4% Defense |
| Armor | -1.5% Soft attack, +6.5% Hard attack, -1% Defense, +5.5% Breakthrough, +2% Movement speed, +4% Supply consumption, +2% Landing preparation time | -3% Hard attack |
| Fires | +4% Soft attack, -1.5% Defense, -1.5% Movement speed, +4% Attack right after landing, +1.5% Supply consumption | -4% Attack right after landing |
| Aviation | +5% Hard attack, +2% Defense, +1% Supply consumption, -0.5 d Sea sustainment | -1.5% Defense |
| Logistics | -1% Soft attack, -1% Hard attack, -1% Breakthrough, -5% Supply consumption, +4% Organisation recovery, +4% Organisation kept when landing, +3 d Sea sustainment | +6% Supply consumption, -4 d Sea sustainment |
| Raid | +2.5% Soft attack, -2.5% Hard attack, -2.5% Defense, +2.5% Movement speed, +5% Attack right after landing, -6% Landing preparation time | +4% Landing preparation time |

All effects in the table are applied by the plugin. Soft attack, Hard attack, Breakthrough, Movement speed and Supply consumption change the division statistics (the engine recalculates them from time to time, so a change can show a little later); Organisation recovery changes the organisation the division regains each tick; Attack right after landing lasts 48 hours after landing and Defense on the beachhead 72 hours; Cohesion gain and Cohesion loss change how fast the cohesion of the unit moves (see Cohesion). Status: Implemented; the calculation was seen in the game log, the result in a won or lost battle was not measured.

### Cohesion
Every unit has a cohesion from 0 to 100 (it starts at 100). Once per game hour the plugin measures the distance from the farthest division of the unit to its anchor point and updates it. The anchor is the position of the task force that carries the unit; if nobody is embarked, the division with the Command role; if there is none, the most central division.
- Up to 50 km from the anchor: +6 per day.
- 50 to 150 km: no change.
- More than 150 km: after 3 days of grace, -8 per day (x1.5 when no division has the Command role).
- The Command role adds +10% to the gain; a required Command role that is missing adds +20% to the loss.
- A division that is detached or moved by the player to another army leaves the unit and costs the unit 15 cohesion (adjusted by the role it filled).
Status: Implemented; the update runs and the distance was read in the game, the kilometre scale is an estimate and the loss over days was not observed.

### Support ships
Support ships of the task force are not slots. They add the effects below, per ship, up to the maximum number of ships; a higher tier counts more. Without a Logistics division in the unit their effect is halved. The equipment is unlocked by the first Landing Craft technology.

### Support ship

| Support ship | Per ship | Max ships |
|---|---|---|
| Support ships | -2% Supply consumption, +1.5 d Sea sustainment | 4 |
| Repair ships | +3% Organisation recovery, +4% Organisation recovery while embarked (per day) | 3 |
| Floating harbors | -5% Landing preparation time, +8% Organisation kept when landing | 2 |

Each tier above 1 adds: +50%

### Worked example
Doctrine Amphibious Task Group (Brazil): required Command, Infantry, Logistics. The unit has one division of each, full cohesion, and two Support ships (tier 1) on the task force.
- The doctrine is complete, so benefits are not halved.
- Command: -4% Landing preparation time. Infantry: +3% Defense and +4% Defense on the beachhead. Logistics: +4% Organisation kept when landing and +3 d Sea sustainment.
- Two support ships: +3 d Sea sustainment. Sea sustainment is the base 15 days plus 3 plus 3, so 21 days. After that, embarked divisions lose 8% of maximum organisation per day.
- Without the Command division: Command is required but missing, so Landing preparation time is +4% (not reduced) and benefits are halved: +1.5% Defense, +2% Defense on the beachhead, +2% Organisation kept when landing, +1.5 d Sea sustainment from Logistics.
All of this is Implemented, not tested.

## Tips and common mistakes
- The button is shown only for plain armies of your country. If the tooltip says "No army found for this header." the header has no army to use.
- A role card is grey: check the landing craft tech level on the card, or the doctrine of your country.
- The unit tooltip says "Missing roles": add a division with a role the doctrine requires.
- Forming does not limit the number of divisions; the ships limit what can embark.

## Not active yet / known limits
- No effect is marked "(not active yet)" any more, but none of the new ones was measured in a battle.
- Role balance will be adjusted again. The doctrine Amphibious Task Group (Infantry + Logistics) is almost neutral in combat.
- The doctrine itself gives no bonus: the numbers come only from the roles of the divisions and from the support ships.
- A single map icon for the unit at sea is not done.
- The AI does not choose roles.

## Console commands
| Command | What it does | Status |
|---|---|---|
| `mk_meu_form [recipe]` | Form a group from the selected divisions; recipes: DEFAULT USA ENG BRA SOV CHI (roles are read from their templates). | Tested in game (lab) |
| `mk_meu_detach` | Detach the selected divisions from their group (each goes to its own army; the group loses cohesion). | Tested in game (lab) |
| `mk_meu_disband <group id>` | Dissolve a group (its divisions stay in their army). | Tested in game (lab) |
| `mk_meu_list` | List the groups, their members and how well they fit the doctrine. | Tested in game (lab) |
| `mk_meu_eval` | Evaluate all your division templates for roles, amphibious capability and width limit. | Implemented, not tested |
| `mk_meu_config [reload]` | Reload or inspect the configuration file. | Implemented, not tested |
