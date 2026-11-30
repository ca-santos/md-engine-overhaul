# Spectator Lab (`spectator-lab`)

Developer-only autonomous spectator simulation harness, telemetry meters, and log report parser (`activation: "manual"`).

## Purpose
Runs multi-year AI-vs-AI spectator tests and fast Era/War smoke labs without touching the mouse or leaving test artifacts in the mod or save directories. Never active during normal play or `./hoi4nf run-prod`.

## Hooks
None (`hooks.tsv` is empty). Because it adds zero engine hooks, enabling or changing this plugin only requires `./hoi4nf install` (no executable rebuild).

## Console commands and self-test
| Item | Description | Evidence |
|---|---|---|
| `mk_spec_status` | Prints current clock (`hours`, formatted date) and `player_country()` id | Inferred from `mk_sdk.h` (build check pending game console test) |
| `mk_spec_observe` | Calls `ConsoleCmd_observe` (`0x10015b3f0 + slide`) with a 64-byte output buffer | Confirmed (verified via `tools/inject/observe.cc` returning `ok=1 msg='Now observing.'`) |
| `mk_spec_flag <name>` | Sets a script-known global flag (`0x102c02480` + `0x1006b7a90`) for 30 game days | Confirmed (verified via `setflag.cc` in 10-year and Era 4 runs) |
| `nf_selftest` | Checks that `GAME_STATE_PTR` (`0x10372bf00`) and function prologues (`0x10015b3f0`, `0x102c02480`, `0x1006b7a90`) are readable at load time | Verified by loader build check |

## Activation
- Active only when explicitly requested: `NF_ACTIVATE=spectator-lab` or `local/local.json` (`force_active`).
- Disabled automatically in `./hoi4nf run-prod` (`NF_PROD=1`), and disabled explicitly with `NF_DEACTIVATE=spectator-lab`.

## Development folder (`dev/`)
See `dev/README.md` and `../../docs/spectator-testing.md` for all scenario scripts, precompiled injectors, autonomous lab runners, and safety invariants.
