# Cross-platform execution plan (option C)

Decision of 2026-11-18: keep each platform's native game executable and make the engine and the plugins single. Overview and reasoning: `../cross-platform-plan.md`. This folder is the execution manual: specifications, task lists with acceptance checks, test plan, risks. Written to be executed later by someone (or a future session) with no memory of the conversation.

| File | Content |
|---|---|
| `00-resume-here.md` | how to restart this work: state of the repository, prerequisites, the first commands |
| `01-nf-api-spec.md` | the engine API plugins will use (`nf::fn`, `nf::off`, `nf::call`, hooks, `GameString`), ABI rules, migration rules |
| `02-binding-format.md` | the binding file: schema, signature syntax, anchors, checks, versioning, examples |
| `03-resolver-and-selftests.md` | the resolver algorithm, error taxonomy, self-tests, one implementation for build time and run time |
| `04-tools.md` | `nf-index`, `nf-match`, `nf-bind`, `nf-verify`: data models, algorithms, command lines, evaluation |
| `05-windows-backend.md` | the Windows loader: injection options, detour engine, console and playset, risks |
| `06-macos-backend-and-installers.md` | macOS changes, the `./install` flow, the app icon, the Windows installer, `doctor`, `uninstall`, prebuilt binaries |
| `07-phases-and-tasks.md` | phases M0 to M9 with task checklists, files touched, acceptance tests, estimates |
| `08-test-plan.md` | test matrix, golden tests, real-game checklists, evidence rules |
| `09-update-routine.md` | what to do when a new game version appears |
| `10-risks-and-decisions.md` | risk register, kill criteria, open decisions, assumptions that were never tested |
| `11-glossary.md` | terms used in these documents |

Rules of this plan: no step modifies the original game files in place; nothing from the game is committed; every claim marked "assumed" must be tested before depending on it; each phase ends with a recorded real-game check in `../verification-log.md`.
