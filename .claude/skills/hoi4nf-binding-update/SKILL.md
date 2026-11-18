---
name: hoi4nf-binding-update
description: Update or create a binding file for a new Hearts of Iron IV build (new patch, new platform): verify the old binding, index, match, review, bind, verify in game. Use when the game updated or the loader reports an unsupported build.
---

# Binding update

Procedure: `docs/cross-platform/09-update-routine.md`. Binding format: `02-binding-format.md`. Tools: `04-tools.md`.

## Short form
1. Record version, rev, SHA-256 of the new executable; keep the old one.
2. `nf-verify --binding <old> --exe <new>`: if all ids resolve `exact`, copy the binding with the new image block.
3. Otherwise `nf-index` then `nf-match` (same-OS previous version first), review ambiguous and failed ids by reading both pseudo-C versions, `nf-bind`, `nf-verify`.
4. Real-game smoke and the feature checklists (`08-test-plan.md`); upgrade `confidence` to `confirmed` only with evidence.
5. Add the build to `supported_builds.json` (`supported` or `experimental` with the disabled plugins listed), release notes, verification log.

## Never
Guess an address; reuse an id for a different function; publish bindings derived from a non-official copy of the game.
