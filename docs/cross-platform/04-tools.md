# Offline tools (for the maintainer)

All tools live under `tools/nf/` and run on the maintainer's machine. Users never need them. Language: Python for orchestration and data processing, Ghidra headless scripts for extraction, C++ only for the resolver library.

## 1. `nf-index`: extract an index from an executable

Input: an executable (Mach-O or PE) and a Ghidra project directory. Output: `indexes/<os>-<version>/` with:
- `functions.tsv`: `rva, size, name, bb_count, callers, callees, flags` (flags: `leaf`, `has_switch`, `has_seh`).
- `strings.tsv`: every string in read-only data with its RVA and its list of referencing function RVAs.
- `consts.tsv`: per function, the set of distinctive immediates (exclude 0, 1, small powers of two, common masks): the struct offsets such as `0x6f8` and `0x7c` are the best features.
- `calls.tsv`: edges `caller_rva -> callee_rva` (direct) and `caller_rva -> import_name` (imports).
- `vtables.tsv`: vtable RVA, slot count, slot targets, RTTI class name when available (MSVC) or the mangled name when the symbol exists.
- `meta.json`: hashes, version, rev, source, tool version, Ghidra version.
Steps:
1. Windows: function boundaries from `.pdata` (RUNTIME_FUNCTION entries: begin, end, unwind info). Create the functions in Ghidra from them before analysis (a script `tools/nf/ghidra/import_pdata.py`), then run auto-analysis.
2. macOS: reuse the existing Ghidra export (`re-lab/out`), converting `hoi4_index6.tsv` and the pseudo-C into the same tables; write the converter once.
3. Extract with a headless script (`tools/nf/ghidra/export_index.py`): iterate functions, collect references to strings, constants (scalar operands), calls.
4. Validate: every function in `.pdata` appears; string count plausible (tens of thousands); a handful of spot checks by hand (`select_btn`, `air_selection_view`).
Command: `nf-index --exe <path> --os windows --version 1.19.5.0 --out indexes/windows-1.19.5.0`.
Expected cost: Ghidra analysis of a 41 MB code section takes hours; run it unattended. Keep the Ghidra project (not committed; large) on external storage.

## 2. `nf-match`: match the reference to a target

Command: `nf-match --ref indexes/macos-1.19.4.2 --target indexes/windows-1.19.5.0 --seeds seeds.tsv --out matches/mac-to-win.json`.
`seeds.tsv`: the ids we need with their reference RVAs (from the current bindings) — the matcher works for any function but is evaluated on these.
Algorithm (layered, iterative):
1. **Anchor by unique strings.** For every string that occurs in exactly one function in both binaries (and is long enough to be specific: at least 6 characters, not a format placeholder), match those two functions. Many GUI functions match here.
2. **Anchor by import usage** (OpenGL, Win32 vs Cocoa differ, so use only functions that call the same C runtime or math imports? low value): skip on cross-OS matching; useful only for same-OS version matching.
3. **Constant fingerprints.** For the remaining reference functions, the set of distinctive immediates; candidates in the target whose set contains the same values (Jaccard). Struct offsets differ little between builds of the same game, so this is a strong feature for member functions.
4. **Call-graph propagation.** For each matched pair, align their callee lists and caller lists: if the reference callee at order `i` has a unique string-matched counterpart, accept; if exactly one unmatched callee on each side with similar size, accept as a weaker match. Repeat until no new matches.
5. **Similarity ranking** for what is left: score = 0.4 Jaccard(constants) + 0.25 Jaccard(strings) + 0.15 size ratio + 0.1 basic block ratio + 0.1 callee count ratio; keep the best and second best.
6. **Bidirectional check.** Run target-to-reference too; a pair is `confirmed-by-both` only if both directions agree. Disagreements are listed for a human.
7. **Output** per reference function: best target, score, second best, method (`string`, `const`, `graph`, `similarity`), and a flag `ambiguous` when best minus second is below 0.1.
Known weak spots: tiny functions; functions that differ by compiler optimisation (inlining changes size and callees); functions touched by the version change. The report highlights them.

Evaluation (acceptance of M3):
- Report for the 58 hooked functions: automatically matched with score at least 0.9 and bidirectional agreement; matched with ambiguity; not matched.
- A sample of 10 matched functions is verified by hand reading both pseudo-C versions (the human review step).
- Ground truth from runtime appears only after M4: a `confirmed` upgrade happens when a log from the real game shows the function firing with expected arguments.

## 3. `nf-bind`: reviewed matches to a binding file
Command: `nf-bind --matches matches/mac-to-win.json --review review.yaml --index indexes/windows-1.19.5.0 --exe <hoi4.exe> --out bindings/windows/x86_64/1.19.5.0.json`.
- `review.yaml`: for each id, accept, reject or override with an RVA; reviewer name and date; evidence text.
- For each accepted function: read the bytes from the executable, produce `prologue`, compute `stolen_bytes` with a disassembler (capstone in Python), generate the `signature` (wildcard RIP-relative displacements, call/jump targets, address-sized immediates; extend the pattern until it is unique in the code section), set `hookable`, `size`, `confidence` (`matched` until confirmed in the game), merge `anchors` (string anchors from the index for functions that reference unique strings).
- Offsets: not matched automatically. A table `offsets.yaml` is maintained by hand from `engine-facts.md` and verified by `nf-verify` on live objects.
- Fails if any signature is not unique.

## 4. `nf-verify`: check a binding against an executable (also `./doctor`)
Command: `nf-verify --binding <file> --exe <path>` (static) or `--live <log>` (dynamic results from a run).
Static checks: image hash equals the binding; each function resolves (exact, signature, anchors) and reports how; prologues; signature uniqueness; `hookable` consistency; vtable first slots in code; globals in data. Output: a table plus a summary: `resolved 56/58 (exact 51, signature 4, anchor 1), failed 2`. Exit code non-zero if a required id of any bundled plugin fails.
Used by: `./doctor` for users, maintainers after every new game version, CI for the bindings in the repository (the CI cannot hold the game, so it runs only the lint part).

## 5. Helper scripts
- `tools/nf/propose_ids.py`: scans plugin sources for address and offset literals and writes a proposed mapping table for M1.
- `tools/nf/diff_bindings.py`: compares two binding files (addresses moved, signatures changed, ids missing) to measure a game update.
- `tools/nf/steam_fetch.sh`: wrapper that runs `steamcmd` for the macOS and Windows depots into `~/hoi4-refs/` and records hashes (the maintainer enters the login).

## 6. Data kept out of git
`indexes/`, Ghidra projects, the executables, matcher intermediates. In git: the binding files, `seeds.tsv`, `review.yaml`, `offsets.yaml`, tool sources, a manifest of reference hashes (`refs.json`).
