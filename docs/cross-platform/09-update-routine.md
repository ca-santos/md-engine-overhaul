# Update routine: a new game version appears

Trigger: Steam updates the game on any platform, or the supported-builds check at install or start reports an unknown build.

## Steps
1. **Freeze**: record the new version, rev and SHA-256; keep the previous executable in `~/hoi4-refs/`.
2. **Fetch references**: `tools/nf/steam_fetch.sh` for each platform (maintainer's Steam login).
3. **Static check with the old binding**: `nf-verify --binding bindings/<os>/<arch>/<old>.json --exe <new executable>`. Output: how many ids resolve exact, by signature, by anchor, and which fail. This is the drift measurement. If all resolve exact, the binary is probably identical in the code we use: create the new binding file as a copy with the new `image` block, `confidence` unchanged, `evidence` "same code as <old>".
4. **Re-index**: `nf-index` for the new executable (hours, unattended).
5. **Match**: `nf-match --ref <old index> --target <new index> --seeds seeds.tsv`; use the previous version of the same OS as the reference (small drift) before cross-OS matching.
6. **Review**: handle ambiguous and failed functions by hand; read the old and new pseudo-C; update `review.yaml`.
7. **Bind**: `nf-bind` writes the new binding file; offsets: re-validate every offset check on live objects in a real session (Phase B logs); offsets that changed are edited in `offsets.yaml`.
8. **Verify**: `nf-verify` static, then the real-game smoke and the feature checklists on that platform. Upgrade `confidence` to `confirmed` only with evidence.
9. **Publish**: add the binding to the repository, add the build to `supported_builds.json` with status `supported` or `experimental` (list which plugins are disabled), bump the engine version, release notes with the game version, update `../verification-log.md`.
10. **Notify**: README badge or table of supported versions; an issue template for "my version is not supported".

## Time budget (my guess, to be replaced by the measured numbers of the M8 dry run)
All ids resolve exact: under an hour plus the smoke test. Drift limited to signature-resolvable moves: a few hours. A changed function or structure used by a plugin: a day per affected plugin slice.

## Rules
- Never guess a binding for an executable you did not analyse.
- A new version starts as `experimental`: plugins that fail resolution are disabled, the others run.
- Keep every binding forever (users stay on old versions).
- Platform lag: the macOS build may trail Windows by a patch; keep the macOS binding for the older build until Steam updates it.
