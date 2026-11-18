---
name: hoi4nf-ghidra-recipes
description: Concrete recipes for reading the Hearts of Iron IV executable with the Ghidra scripts of re-lab (decompile, callers, string references, field stores, class method lists). Use when you need to understand a game function before hooking it.
---
# Ghidra recipes (project already analysed, read-only runs of about 5 s)

All under `re-lab/`. Run one script at a time: `scripts/run_on_hoi4.sh <Script.java> <outfile> <args...>` (the first argument after the script name is the OUTPUT file; addresses are hex without `0x`).
- Decompile: `DecompAt.java out/x.txt <addr> [addr...]` (any address inside the function works).
- Callers: `CallersByAddr.java out/x.txt <addr...>` ("who calls this" and "how many").
- String references: `FindStringRefs.java out/x.txt <exact string...>` (localisation keys and assert messages find the functions that show them: `tooltip_raid_no_valid_unit`, `ROCKET_DEPLOYING_FROM_STOCKPILE`).
- Stores or loads of a field: `DispSearch.java out/x.txt <lo> <hi> <disp_hex...>` (e.g. writers of `wing+0x74`).
- Disassembly: `ListingAround.java out/x.txt <start> <end>`.
- Index of all functions with names, sizes, caller and callee counts and strings: `out/hoi4_index6.tsv` (grep it; name patterns like `CNavy*Command__Execute_hyp`, `NRaids_*`, `CTaskForce__vfnN`).
- Class names of a vtable or typeinfo: `out/hoi4_vtables.tsv`.

Method
1. Find the user-visible text or the command that does the thing, then its callers; read the per-tick or per-day function that decides.
2. Decompile the deciding function and every helper it calls before hooking; note which arguments are objects and which fields it reads.
3. Add a logging hook (trigger file, budget) or an injector snippet to confirm layouts at runtime; log the offset between a pointer and the object you think contains it.
4. Write the evidence level in the docs (Confirmed / Inferred).
Pitfalls: decompiler shows wrong parameter types (look at registers and callers); a lookup returns an interior pointer (`+0x10`); asserts show names of fields (`ShipWeights[n].vWeight > 0_fixed`).
