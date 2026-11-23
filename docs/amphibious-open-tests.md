# amphibious-ops: what is implemented but NOT tested yet (2026-11-23)

Rule: a line stays here until a run (lab or the owner) has confirmed it; then it moves to `amphibious-engine-notes.md` as Confirmed. Labs: `plugins/amphibious-ops/dev/labs/`.

## Confirmed in game (for reference)
Embark of several divisions, chips on the naval counter, embark mode, army per task force (created, divisions moved in), save/load rebind, beach landing through the engine mover with a real war (labs 36, 37), landing picker (Land at sea marks coasts, right click lands; own or at-war coasts only), the planner origin click (the owner: "parece funcionar ok"), adopt command.

## Not tested
1. **Combat on landing:** a landing against defenders (engine attack/defence factors for amphibious attacks, battle start while the unit is in a sea province). Labs only landed on empty provinces.
2. **`on_naval_invasion`** effects on screen (MD and base events attached to it) after a plugin landing.
3. **Floating harbor** at a plugin landing; the harbor modifier needs the unit to still belong to the order at the arrival tick.
4. **Landing picker cancel paths:** Esc, left click on land (ends the tool), tool toggled off, task force lost; the map view and the task force selection restore.
5. **Normal planner end to end:** executing the order from the army panel (`amph_order_take`, the hook on `FUN_100b45e00`) after the full 60-day preparation; sea origin accepted by readiness `FUN_1008fbb60`; route validity from the task force sea province; naval dominance check of the route builder.
6. **Transparent counters after Land:** the pooled-item restore (`g_dim_pending`) needs the owner's observation.
7. **Embark failure toast** ("not enough capacity ...") and the on-screen refusal messages in general (toast appearance on screen).
8. **Planner hooks side effects:** `FUN_100904570` (origin), `FUN_100911420` (launch province) and `FUN_100903980` (destination validity while the picker runs) are also used by the AI: behaviour with AI invasions not observed.
9. **Army lifecycle:** task force disbanded, merged or sunk: the army must stay as a normal army; divisions moved to another task force should move to that task force's army; last division destroyed (the engine deletes the empty army, the stored key must not dangle).
10. **Air wings:** implemented as `amph_wings_sync` (research `amphibious-wings-research.md`) but all offsets come from static reading; it starts in dry-run mode 1 (logs `[amph] wings:` lines only). After a run with a carrier or Wasp/Tarawa task force that has an army, check the log (ships found, bases kind 0, wings counted, eligibility) and then switch on with the console command `mk_wings 2`. Unknowns: whether helicopter operators hold real CAirWings, wing fields, attach effect on support missions.
11. **Multiplayer:** the plugin calls engine primitives directly (SetLocation, group primitives, commands without the funnel); not multiplayer safe, single player only.
12. **Performance at speed 5:** the plugin costs about 2.4 % of the main thread; the rest is the engine (measured 2026-11-23). An A/B run without the plugin (`NF_DEACTIVATE=amphibious-ops`) was not done.
13. **Plan cap consistency:** the plugin replaces `FUN_101236bc0`; the real plan-cap check `FUN_101236ec0` computes inline and is not hooked.
14. **Cleanup round (commit f0f2f44) is not run yet:** the first prototype was removed (3 hooks less, so `./hoi4nf build` is required) and the review fixes of `docs/amphibious-code-review.md` were applied; they passed a syntax check only. Run one regression lab (embark, save/load, landing, picker) before trusting them.
15. **Ship row tooltip with the lift** (`mk_amph_append_ship_tooltip`, called by the missile plugin through dlsym): re-added with the current weight model after the prototype version was removed. Appends to the std::string at tooltip+0x18; never run: hover a helicopter operator ship row in the task force panel and check the line "Amphibious lift: +x.xx" and that nothing crashes.
