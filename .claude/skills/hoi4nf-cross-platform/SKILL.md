---
name: hoi4nf-cross-platform
description: Execute or continue the cross-platform plan (option C) for hoi4-new-features - nf API, binding files, resolver, matcher, Windows backend, installers. Use when the user asks to work on Windows support, bindings, signatures, the nf API migration, or the one-command installers.
---

# Cross-platform work (option C)

The plan is the source of truth: `docs/cross-platform/README.md` (index), `00-resume-here.md` (state, prerequisites, first commands), `07-phases-and-tasks.md` (phases M0 to M9 with checklists and acceptance).

## How to proceed
1. Read `00-resume-here.md` and the last entries of `docs/verification-log.md` to learn which phase is current. Do not skip a phase's acceptance.
2. Work the checklist of the current phase in `07-phases-and-tasks.md`; tick items only with evidence (log, test output, screenshot).
3. Specs to follow: `01-nf-api-spec.md` (plugin code rules), `02-binding-format.md`, `03-resolver-and-selftests.md`, `04-tools.md`, `05-windows-backend.md`, `06-macos-backend-and-installers.md`, `08-test-plan.md`.
4. After each phase: run the macOS 1.19.4.2 checklists again (regression rule), add a verification log entry, update `10-risks-and-decisions.md` if an assumption was tested.

## Rules
- Never publish or commit game files, executables, indexes or Ghidra projects; bindings and tool sources only.
- The repack copy of the Windows game is for study only; bindings come from the official depot.
- Scope: the engine only. Do not touch the submod or Millennium Dawn content unless the user says so.
- Ask the owner for the open decisions in `10-risks-and-decisions.md` when the phase needs them (test rig, Steam login, hosting).
- Mark anything not verified as such; do not turn an assumption into a claim.
