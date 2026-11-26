---
name: hoi4nf-inject
description: Test or inspect the running game without restarting it by compiling a C++ snippet and letting the game load it (./hoi4nf inject). Use before adding another probe hook and restarting.
---

> Process rule: read `hoi4nf-research-before-test` first. Exhaust the code search, then run one batched test; do not test one guess at a time.
# Inject into the running game

1. The game must run a build from `./hoi4nf install` (the receiver lives in `plugins/missile-system/src/mk_raids.h`, `inject_tick`).
2. Write a snippet with `extern "C" void nf_inject_main(const NfEnv *env)`; include `mk_raidui.h` (which pulls `mk_raids.h`, `mk_magazine.h`) for the helpers; log with `mk_log("INJ ...")`. `env` gives the slide, the raid manager and pointers to the plugin's live state. Examples: `tools/inject/hello.cc`, `autoraid.cc`.
3. `./hoi4nf inject snippet.cc` prints the `INJ` lines. Game functions must be called on the main thread; the snippet runs there.
4. A change in a hook body still needs `./hoi4nf install` and a restart (hot reload of hooks is not implemented).
5. To advance game time: driver commands in `build/cmds.txt` (`key 49` space, `key 24 =` speed).

## Snippets in `tools/inject/`
`hello.cc` (smoke test), `shiptypes.cc`, `portcheck.cc`, `missionid.cc`, `missiondump.cc`, `fleetdump.cc`, `destscan.cc` (find a known integer in a struct and its pointers), `drain.cc`, `drainnamed.cc`, `emptyone.cc`, `autoraid.cc`, `unassign.cc` (DO NOT RUN: crashes the game, mission id 0; kept as the record of that crash). Each needs `#include "nf_inject.h"`.

## Safety (2026-11-26)
Read every pointer with `mag::rd` (safe read, `plugins/missile-system/src/mk_magazine.h`). A snippet that walked the engine object registry with `memcpy` crashed the owner's game (SIGSEGV, PC 0) and cost the session. Do not walk engine tables or call through unvalidated pointers from a snippet; read-only probes of a widget found by name (`plugins/amphibious-ops/dev/inject/amph_probe_des.cc`, `amph_flags.cc`) are fine. Running a game handler once (`amph_eqclick.cc`) is fine when its object is validated first.

## Notes from the AI work (2026-11-26)
- `mk_raids.h` / `mk_raidui.h` do not compile in a snippet (`::g_force_port` belongs to the plugin TU). Include `mk_magazine.h` and `mk_strike.h` (header only) and write the few game calls you need (`setflag.cc` shows the global flag call).
- A plugin export is not visible with `dlsym(RTLD_DEFAULT, ...)`: `dlopen("<build>/game/modkit/plugins/<plugin>/<file>.dylib", RTLD_NOLOAD | RTLD_LAZY)` then `dlsym` (`aiw_switch.cc`).
- A snippet that posts a command or writes game memory can crash the game: first run it on ONE object, read the constructor of the command before (`aicreate.cc` crashed once with SIGBUS).
- Probes for the AI: `aiscan.cc`, `aiprod.cc`, `aiwtime.cc`, `aiw_switch.cc`, `setflag.cc`, `aicreate.cc` in `plugins/missile-system/dev/inject/`.
