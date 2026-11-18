# Raid engine notes: success chance and range (static RE, no runtime verification)

macOS x86_64 build, Ghidra unslid addresses. "Confirmed" = read directly in decompilation or data files. "Inferred" = deduced from structure. Nothing here was run in game. Decompile dumps: `re-lab/out/r1.txt` .. `r19.txt`, `r11.txt` (token table), `g1.txt`, `g2.txt`. All fixed-point values are x100000 (1.0 = 100000).

## 0. Object layouts used below

Raid type definition (`CRaidType`, pointer at raid instance `+0x90`) (Confirmed unless noted):

| offset | meaning |
|---|---|
| `+0x390` / `+0x4d0` / `+0x610` / `+0x750` | success_levels blocks for outcome 1 / 2 / 3 / 4 (`FUN_101537ca0` switch) |
| `+0x890` | `CRaidSuccessFactors` (vtable keys: `0x286b` success at +8, `0x40ce` critical at +0x28, `0x415e` disaster at +0x48; `FUN_1015316a0`) |
| `+0x898` / `+0x8a0` / `+0x8ac` | success formula: base (x1e5), modifier vector ptr, count |
| `+0x8b8` / `+0x8c0` / `+0x8cc` | critical formula: base, vector, count |
| `+0x8d8` / `+0x8e0` / `+0x8ec` | disaster formula: base, vector, count |
| `+0x910`, `+0x930` | bit/flag sets (`FUN_10152ec90(+0x930, 0x100000)` and `(+0x930, 1)` are the two range-model flags, see 3) |
| `+0xa68` | range multiplier (x1e5, applied as `(x + 100000)`) in `FUN_101551dd0`; script name not identified |
| `+0xa70` (value) / `+0xa78` (flag) | `max_distance` (used by `FUN_10153ebf0`) |
| `+0xaa0` | speed multiplier (`FUN_101552090`) |

Raid instance (`CRaidInstance`): `+0x38` phase (1..5, 4 = travelling), `+0x40` risk level (0 low, 1 medium, 2 high), `+0x58` -> raid header (`+8` = actor country id), `+0x90` raid type, `+0x98` target spec, `+0xc0` unit ref, `+0xd0` source descriptor, `+0x180` byte flag (ended/skip).

Unit ref (16 bytes, raid instance `+0xc0`, also the entries of the setup window unit list): `+0` = division handle (two uint32, resolved with `FUN_10280ef30`, wrapper `FUN_101551d40` returns object-0x10), `+8` = air wing handle (wrapper `FUN_101551da0`). Confirmed by use: `FUN_101551d40` feeds army modifiers (strength, organisation, recon, experience); `FUN_101551da0` feeds the air modifiers.

Source descriptor (`FUN_10153dbe0` builds it, `FUN_10153e7a0` reads it): `+0` kind (0 air_base, 1 rocket_site, 2 naval_base, 3 carrier, 4 submarine, 5 other), `+4` valid byte, `+8` province pointer (kinds 0..2), `+0x10` ship handle (kinds 3, 4), `+0x18` country/owner id. Builder input is a `CAirBase*` (see 4).

## 1. Success chance computation

### 1.1 Where (Confirmed)

The per-outcome chance is a sum of modifier contributions, clamped to [0, 1]:

- `FUN_101531b30(factors = raidType+0x890, raid)` = success chance. `start = base(+8)`, adds `modifier->vfn[+0x40](raid)` for each entry of the vector at `+0x10` (count `+0x1c`), clamp to [0, 100000]. Address `0x101531b30`.
- `FUN_101531c30(factors, raid)` = critical chance (formula at factors `+0x28`, vector `+0x30`, count `+0x3c`). `FUN_101531bb0` is the same loop taking a formula object directly.
- `FUN_101531cb0(factors, raid)` = disaster chance: formula at `+0x48`/`+0x50`/`+0x5c`, clamped, then `+` the risk-setting disaster define chosen by `raid+0x40` (`DAT_10372ba78/88/98` = RAID_LOW/MEDIUM/HIGH_RISK_SETTING_DISASTER_MODIFIER).
- `FUN_1015329c0(riskLevel)` = RAID_*_RISK_SETTING_SUCCESS_MODIFIER (`DAT_10372baf8/bb08/bb18`).

Effective success used everywhere (`FUN_10153b470` for the 0..4 "stars", `FUN_1015390a0`, and the roll `FUN_101538930`):

```
S = FUN_101531b30(...) + FUN_1015329c0(risk)
S = min(S, 100000 - FUN_101531cb0(...))   ; and S = 0 if the pre-clamp sum was negative
D = FUN_101531cb0(...)                    ; disaster chance
C = FUN_101531c30(...)                    ; critical chance (conditional on success)
```

Resolution roll `FUN_101538930(raid)` (0x101538930): `r = FUN_1028381a0("", 0x1e3)` (deterministic game RNG `random_fixed`, 0..99999). Then:

```
if r < S:   outcome = 3 + (r < S*C/100000 ? 1 : 0)     ; 3 = success, 4 = critical_success
else:       outcome = 2 - (r < S + D ? 1 : 0)          ; 1 = failure/disaster band, 2 = the rest
FUN_101537ca0(raid, outcome)                           ; applies success_levels block (raidType+0x390/0x4d0/0x610/0x750)
```

Mapping of outcomes 1..4 to failure / limited_success / success / critical_success is Inferred from the success_levels order in `_documentation.md` and the offsets (+0x390, +0x4d0, +0x610, +0x750). So: a roll above S that is not in the disaster band yields `limited_success`, in the disaster band yields `failure`. `FUN_10153b400` returns whether `S > 100000 - D` (the "sum over 1" warning, log string at `0x101538930`+).

### 1.2 Contribution of one modifier (Confirmed)

`FUN_101534010` (vtable slot 8, offset `+0x40`, shared by `CRaidSuccessChanceStandardModifier` vtable `0x103594068` and `CRaidSuccessChanceCustomModifier` vtable `0x1035940f0`):

```
if (modifier->vfn[+0x38](country, target)) return 0       ; "not applicable" (only Standard resistance kind 0x32e1 uses it)
raw = modifier->vfn[+0x50](raid)                           ; slot 10: source value, x1e5
w   = +0x10  weight          (token 0x251 "weight")
ref = +0x18  reference       (0x40d4 "reference")
sr  = +0x20  start_reference (0x40d9 "start_reference")
sw  = +0x28  start_weight    (0x40d8 "start_weight")
t   = ((raw - sr) * (w - sw) / 100000) * 100000 / (ref - sr)   ; (ref-sr)==0 -> 0xffffffff
contribution = clamp(sw + t, between sw and w)                 ; linear, clamped to [min(sw,w), max(sw,w)]
```

This is exactly the MD doc semantics: weight at reference, start_weight at start_reference (default 0). Slot 9 (`FUN_1015340f0`, `+0x48`) is the same formula for the unit-only evaluation used by the setup window list: it calls slot 11 (`+0x58`, unit-based source) instead of slot 10. Custom modifier slots 10/11 are `0x101533d20` and `0x101533f30`.

### 1.3 Source values of the Standard modifier kinds (Confirmed)

Kind id is at modifier `+8`. Names from the token table (`FUN_1026172c0`, `re-lab/out/r11.txt`). Slot 10 = `0x101532a40` (generic, dispatches to slot 11 first when slot 6 says "unit based"), slot 11 = `0x101533200` (unit source value, args `(this, countryRef*, raidType*, unitRef*, targetSpec*)`).

Unit-based set (slot 6 `0x1015342f0`, bitmask decoded): experience `0x2e9a`, air_defence `0x2eb6`, organisation `0x2ecb`, strength `0x28a6`, recon `0x2fa4`, strategic_bomber `0x2fc5`, air_agility `0x2fce`, reliability `0x317c`.

| kind | id | source (x1e5) | wing/unit data read |
|---|---|---|---|
| air_defence | `0x2eb6` | `FUN_1000514e0(&out, wing, targetProvince+0x9c, 8)` -> `out[1]` | wing stat `0x2f` (`FUN_10004fe00(wing,0x2f,8)`) x (1 + country/leader/mission bonuses) |
| air_agility | `0x2fce` | same call -> `out[2]` | wing stat `0x31` x (1 + bonuses) |
| reliability | `0x317c` | `FUN_10004fe00(wing, 0x41, 8)` | wing stat `0x41` for mission bit 8 (per-mission stat block `wing+0x908`, stride 0x270, index byte at `wing+0x920+i`; fallback `wing+0x350`) |
| strategic_bomber | `0x2fc5` | `FUN_1000503a0(wing, provId)` | wing stat `0x32` x (1 + modifier id 10 of country + leader + mission) |
| experience | `0x2e9a` | `FUN_101551710(unitRef)` | division: `+0x418`/`FUN_10009afd0(div+0x3b8)`; wing: `FUN_10004bc20` |
| organisation / strength / recon | `0x2ecb` / `0x28a6` / `0x2fa4` | division vtable `+0x170` / `+0x160` / `FUN_10192df90(div)` | |
| air_superiority | `0x302f` | state -> strategic region (`FUN_10129ccd0(state)`), per-country table `FUN_1012553d0(country)`, `FUN_100a00320(table, region)` -> {mine, enemy}; value = mine*1e5/(mine+enemy) (50000 if 0) | not unit based |
| interception | `0x2b32` | sum of `wing+0x74 * 100000` over enemy-country wings with mission 4 in the target region | target based |
| anti_air `0x2f86` = state `FUN_101299530`; radar `0x2fcd` = 1e5 if state has radar; intel `0x30ec` = `FUN_101546fd0`; resistance `0x32e1` = `state+0x268`; enemy_units `0x40d7` = count of enemy divisions in province | | | target based |

`out[]` of `FUN_1000514e0` (0x1000514e0, 2190 bytes): `out[0]` = stat `0x30`, `out[1]` = stat `0x2f`, `out[2]` = stat `0x31`, each multiplied by `(1e5 + modifier ids 0x6f/0x70/0x71 sums from country `+0x560`, commander `+0x30..`, the wing's mission-type table, and `RAID mission 8` bonuses)`. The mapping out[1] = air_defence and out[2] = air_agility follows the decompiled returns of `0x101533200` (`return local_50` for 0x2eb6, `return local_48` for 0x2fce). That stat `0x2f` is "air defence" and `0x31` is "agility" is Inferred (names of the stat slots not looked up).

Normalisation in MD raid scripts then happens only through the formula in 1.2 (for example `cruise_missile_strike.txt`: air_agility `reference 200 weight 0.5 start_weight -0.5`, reliability `reference 1`, air_defence `reference 125`, air_superiority `reference 1`). The raw value is NOT clamped to the reference; only the contribution is.

Error path: if the wing or target province is missing, the log line `Failed to find airwing-based success modifier source value ... in raid type %s` is emitted by `0x101533130` and 0 is returned (the string at `0x1032d6320`).

### 1.4 Custom modifiers (Confirmed)

`CRaidSuccessChanceCustomModifier` (vtable `0x1035940f0`): loader `0x101533890` keys: `0x251` weight `+0x10`, `0x40d4` reference `+0x18`, `0x40d9` start_reference `+0x20`, `0x40d8` start_weight `+0x28`, `0x4123` can_actor_affect/formula object `+0x38` (MTTH), `0x2888` formula `+0x68`, `0x4124` flag `+0xb8`, `0x4125` flag `+0xb9`, scope mask `+0x30` (`0x2996` = scope token). The source value is `FUN_10081ff00(formula, scope)`: the scope is built by `0x101533e20` and only gets: country (actor), state/province target, division (`FUN_101551d40`), the division's leader (`FUN_1000762c0`). No air wing scope exists. Unit-based check (slot 6 `0x101533aa0`) = scope mask `0x108` (character | unit).

## 2. Where to inject "salvo size"

### Option A (recommended): override the source value of an existing, unused Standard kind

MD raids do not use `strategic_bomber` (`grep` in `common/raids` finds none). Use it as the carrier for the salvo term:

1. Script (no engine change): in `cruise_missile_strike.txt` (and other missile raids) add

   ```
   strategic_bomber = { reference = 8 weight = 0.25 start_weight = -0.05 }   # numbers to tune
   ```
   and override the loc `success_modifier_strategic_bomber` ("raid unit Strategic Bombing", `localisation/english/military_raids_l_english.yml:337`) plus the `_negative`, `_improvement`, `_source` variants with "salvo size" wording (loc keys documented in `common/raids/_documentation.md`).
2. Plugin: hook `NRaids::CRaidSuccessChanceStandardModifier` slot 11 at `0x101533200` (also reachable by patching vtable `0x103594068` index 11, address `0x103594068 + 11*8`).
   - Args: `rdi` = modifier (`kind = *(int*)(this+8)`), `rsi` = `{uint countryId}*`, `rdx` = raid type `*`, `rcx` = unit ref `*` (`+8` air wing handle), `r8` = target spec `*`.
   - Return: source value x100000 in `rax`.
   - Behaviour: call original; if `kind == 0x2fc5` and the unit ref has a wing (`FUN_101551da0(rcx)`, object -> wing), return `wing->missiles * 100000` (`CAirWing +0x74` per `engine-facts.md`) instead of the stat value. Pass through for every other kind.
3. Consistency: slot 11 is reached by (a) the instance computation (slot 10 `0x101532a40` calls slot 11 for unit-based kinds, args `(this, &country, raidType, raid+0xc0, targetSpec)`), (b) the setup-window per-unit "+7%" (`FUN_1015340f0` calls slot 11), (c) the tooltip `BuildRaidSuccessFactorsTooltip` path `FUN_10150b380`/`FUN_10150d070` which iterate the same modifier vector and call slot 8 (`+0x40`) -> `FUN_101534010` -> slot 10 -> slot 11. So the success roll, the percent in the list and the tooltip all see the same number, and the tooltip name comes from loc.
4. "Salvo size vs target defence": the existing target kinds already express defence (`anti_air`, `radar`, `interception`, `air_defence`). A ratio term can be made in the hook by returning `missiles*1e5 / max(1, f(defence))`, but then the loc/tooltip shows the ratio as the source value. Simplest is to keep salvo absolute and let `anti_air`/`radar` carry the defence side.

Caveat (Inferred): the unit-based set is a fixed bitmask in `0x1015342f0`; because `strategic_bomber` is already in it, no extra patching is needed. If a brand-new kind were needed, the registry, slot 4/5/6 bitmasks and the loader (`FUN_1026172c0` tokens `0x2fc5` etc.) would all need patches, which is far more work.

### Option B: hook the aggregate

`FUN_101531b30` at `0x101531b30` (args `rdi` = factors pointer = `raidType+0x890`, `rsi` = raid instance; returns success contribution x1e5 in `rax`, clamped 0..100000). Adding the salvo term here changes the roll (`FUN_101538930`), the star display (`FUN_10153b470`) and every user of `FUN_101531b30`, but NOT the tooltip rows (`FUN_10150b380` lists per-modifier rows and the total is shown by the instance view, which will show the new total but no row explaining the delta). Use only if Option A is rejected. Note `FUN_101531b30` is also called with raid types that are not missile raids, so filter by wing equipment.

### Can it be done purely from script? (Confirmed: no for salvo)

- Documented kinds (`common/raids/_documentation.md`, "Predefined success chance modifiers"): prep_time, experience, anti_air, resistance, enemy_units, air_superiority, interception, intel, air_defence, air_agility, strategic_bomber, reliability, recon, organisation, strength. None counts missiles.
- Custom modifiers can be added freely from script (any name, MTTH formula, `scope = country|state|character|unit`, loc keys `success_modifier_<name>`...). But the sampling scope has no air wing or raid instance (see 1.4), and the dynamic variables of RAID_INSTANCE scope (`actor_country`, `victim_country`, `target_state`, `target_province`) are not visible to the formula. So a custom modifier cannot read the missile count; it could only read a country or state variable that a plugin writes. The plugin would have to write that variable before every evaluation (also per unit entry in the setup list), which is fragile. Option A avoids this.
- The in-game `documentation/*.md` files only list generic raid instance effects (`raid_add_unit_experience`, `raid_damage_units`, `add_raid_history_entry`, `raid_reduce_project_progress_ratio`) and no raid modifier source docs.

## 3. Range of the raid unit

### 3.1 `FUN_101551dd0(unitRef, countryRef, raidType)` -> `{range (rax), valid (dl)}` (Confirmed structure)

Branch 1: the unit ref has an air wing handle (`+8`): `wing = FUN_10280ef30(unitRef+8) - 0x10`; `range = FUN_10004f9e0(wing) / 3`, then `range = range * (raidType[+0xa68] + 100000) / 100000`.

`FUN_10004f9e0(wing)` (0x10004f9e0): `base = wing[+0x4c0] * 100000 / DAT_10371ddd8`, times `(1e5 + country modifier id 5 + leader/carrier bonuses [`FUN_100014dd0(leader,5)`, modifier 0x72 on top])` / 1e5. `wing+0x4c0` is the wing's range stat: `0x4c0 = 0x350 + 0x170`, i.e. stat index `0x2e` of the base stat block (the same index `FUN_100047210` reads from an equipment variant with `FUN_1011f6de0(variant, 0x2e)`). So: range = the wing's equipment range stat x the country air-range modifier (id 5). Which aggregation (min / average) is used when the wing is built from several equipment types was not traced (Inferred: stat is aggregated on wing refresh, see `FUN_1000ad230` area).

Branch 2 (no wing; raid type flag `0x100000` in `raidType+0x930`, `FUN_1015231e0`): the country's `+0xd10` object list (`+0x220` vector, `+0x22c` count, entries 16 bytes, filter `(obj+0x3fa) & 0x10`), value `FUN_100047210(obj, country)` = variant stat `0x2e` x (1 + country modifier 5); the maximum is used, `/3`, then times `(raidType[+0xa68] + 1e5)`. Inferred meaning: ballistic/rocket-site style range from the best flagged equipment variant. If none, `valid = 0`.

Branch 3 (raid type flag bit 1, `FUN_101523200`): `range = ((countryModifier(0x21) + 1e5) * DAT_10372bae8 / 1e5 * 1e5 / DAT_10371ddd8) / 3 ...`: matches `BASE_NAVAL_COMMANDO_RAID_DISTANCE` and modifier `naval_commando_raid_distance` (listed in `documentation/modifiers_documentation.md:853`). Inferred.

### 3.2 Does a ship launcher wing use the missile equipment range? (Inferred, not proven)

The raid unit stays an air wing even when the origin is a carrier or submarine (kinds 3, 4): the range comes only from the wing (branch 1), never from the ship hull. A "launcher" ship wing is a `CAirWing` in the ship's `CAirBase` (`ship+0x6f8`), whose equipment map (`wing+0x1c8`) holds the missile variants. If the wing's stat block (`wing+0x350`, index `0x2e`) was computed from those missile variants, the range equals the missile equipment range times the country air-range modifier. I did not decompile the wing stat refresh; verify at runtime by reading `*(int64*)(wing+0x4c0)` for a missile wing (value x1e5, divided by `DAT_10371ddd8` and `/3` by the engine). A plugin that builds missile wings by hand must fill `wing+0x350 + 0x2e*8` (= `+0x4c0`) itself.

### 3.3 Distance and per-ship reach test (Confirmed call chain)

Distance `FUN_10153ec40(sourceDesc, targetSpec)` -> `{dist (rax), valid (dl)}` at `0x10153ec40` (929 bytes):
- source province = `FUN_10153e7a0(sourceDesc)` (see 4), target province = `FUN_101547630(targetSpec, 1)` (`FUN_101547a10` for kind 2).
- kinds 0, 1, 3, 4 (mask `0x1b`): `dist = FUN_10127fd80(srcProv, tgtProv) / 3`, where `FUN_10127fd80` = `FUN_10080bfd0(DAT_10372c1e8, srcProv+0x9c, tgtProv+0x9c)` (straight world distance between province ids). So for ships (carrier/submarine) the test is a straight line from the ship's province.
- kind 2 (naval base): `FUN_1015430a0(gamestate+0x3b0, src, tgt, 0)` pathfinding length.

`FUN_10153ebf0(sourceDesc, raidType, targetSpec)` (0x10153ebf0) = `FUN_10153ec40` plus the script `max_distance` filter (`raidType+0xa78` flag, `+0xa70` value; over limit -> `{0, invalid}`).

Range comparison `FUN_101552060(unitRef, countryRef, raidType, dist)` (0x101552060; `rdi, rsi, rdx, rcx`): returns `dist <= FUN_101551dd0(unitRef, country, raidType).range || !valid`.

Final reach/eligibility `FUN_101550e10(unitRef, sourceDesc)` (0x101550e10): division branch (`unitRef+0`): `FUN_1014d1c10(out, division, srcProvince)` must succeed; wing branch (`unitRef+8`): the wing's current base (`FUN_10004c550(wing)`) must equal `FUN_10153e8f0(sourceDesc)` (for ships `ship+0x6f8`, the ship's `CAirBase`), else `FUN_10004c8e0(wing, base)` must allow re-basing (wing's base `+0x9c4` source province equal, country ok, `FUN_10004c750 == 0`).

The orchestrator is `FUN_101546180(ctx, unitRef, sourceDesc)` (0x101546180): for each target spec (single or array, stride 0x28): `d = FUN_10153ebf0(sourceDesc, raidType, target)`, `ok = FUN_101552060(unitRef, country, raidType, d)`, then `FUN_101550e10(unitRef, sourceDesc)`.

Recipe for a plugin to test one missile ship against a target province:
1. `desc` (0x38 bytes, zeroed) <- `FUN_10153dbe0(desc, ship->airBase)` where `airBase = *(CAirBase**)(ship+0x6f8)` (kind is 3 or 4 from `airBase+0x7c == 1` launcher; `airBase+0x68 == 0` means ship base). `FUN_10153dcf0` is a 10-byte wrapper.
2. `targetSpec` as built by the target selection (province pointer from `FUN_101547630`), `unitRef` with `+8` = wing handle of that ship's missile wing.
3. `{dist, valid} = FUN_10153ebf0(desc, raidType, targetSpec)`; reachable if `valid && FUN_101552060(unitRef, &country, raidType, dist)`.
Cheaper equivalent without descriptors (Confirmed formula, Inferred equivalence): `dist = FUN_10080bfd0(DAT_10372c1e8, shipProv+0x9c, tgtProv+0x9c) / 3`, `range = FUN_10004f9e0(wing) / 3 * (raidType[+0xa68]+1e5)/1e5`, reachable iff `dist <= range` (and `raidType+0xa78 == 0 || dist <= raidType+0xa70`). Which is cheaper depends on whether a unit ref and raid type pointer are at hand; the formula avoids building them.

## 4. Source ship location and strategic region

Confirmed:
- `FUN_10153e7a0(sourceDesc)` (0x10153e7a0): kinds 0..2 return `*(void**)(desc+8)` (province pointer); kinds 3, 4 return `*(*(ship+0x6f0) + 0x1f0)` where `ship = FUN_10280ef30(desc+0x10)`; kind 5 returns a gamestate lookup via `*DAT_10372bf00 vtable +0x50(desc+0x28)`. So `ship+0x6f0` is the fleet and `fleet+0x1f0` is the fleet's current province pointer (`CProvince*`, province id at `+0x9c`, per `FUN_10127fd80`). Same chain appears in `FUN_1009e8030(airBase)` (`airBase+0x60` ship key -> `ship+0x6f0` -> `+0x1f0`) and in `FUN_10153f170` (checks `ship+0x8d0`).
- Strategic region of a fleet: `FUN_100ac2c30(fleet)` (0x100ac2c30): `prov = *(fleet+0x1f0)`; if `*(*(prov+0xb8)+0xca) & 1`, `prov` is replaced by `gamestate->vfn[+0x50](*(*(prov+0xb8)+0xc0))` (the mapped sea/real province); returns `*(prov+0xc8)`, a `CStrategicRegion*`. Same offset for land: `FUN_10129ccd0(state) = *(**(state+8) + 200)` (first province of the state, `+0xc8`).
- Region identity: pointer equality is what the engine uses (interception code compares `wing+0x88` target with the region pointer). The region's array index is `*(int*)(region+0x58)` (`FUN_100a00320(table, region)` = `table[+0xe0] + region[+0x58]*0xb0`). Use this index (or the pointer) to group ships "in the same area".

Inferred:
- `*(int*)(region+0x58)` is the dense runtime index, not necessarily the script id of `map/strategicregions/*.txt`; the script id was not located (`CStrategicRegion` object has other fields, id offset unverified). For grouping, the pointer or `+0x58` is sufficient.
- Ships in port: `fleet+0x1f0` then points to the port (land) province, and `FUN_100ac2c30` maps it through the flag at `*(prov+0xb8)+0xca` bit 0; whether that flag is exactly "port/coastal land province" was not verified.

## 5. What I could not establish

- Names of wing stat slots `0x2e` (range), `0x2f`, `0x30`, `0x31`, `0x32`, `0x41`: derived from usage (range comes from index `0x2e` via the `0x350/0x4c0` arithmetic, agility/defence/reliability from the modifier return paths); the stat enum itself was not read.
- How the wing refresh aggregates equipment range for mixed equipment, and whether a plugin-created missile wing gets `wing+0x4c0` filled.
- The script name of `raidType+0xa68` (looks like a range multiplier) and the exact meaning of the `0x100000` / `1` flags at `raidType+0x930`.
- Exact numeric meaning of `DAT_10371ddd8` (km to universal-distance divisor) and `DAT_10372bae8`.
- Outcome numbers 1..4 vs. names (failure / limited_success / success / critical_success) is inferred from block order.
- Nothing was verified at runtime; offsets and calling conventions must be checked with the plugin's own pointer checks before relying on them.
