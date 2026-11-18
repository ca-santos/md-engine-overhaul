// Phase 15 (research, logging only): which native UI functions run when the user opens the fleet panel, selects a fleet, opens a ship's detail panel and clicks the wing icons.
// Hooks (plans/ui-plan.md section 7): CFleetViewEntry refresh FUN_101db7bc0, ship row refresh FUN_101de88e0, ship stats air-wing list FUN_101df7340 (+ row factory FUN_101df9b20, row fill FUN_101df1db0),
// air selection compact grid FUN_101c20b70 / FUN_101c1d2e0, wing entry click FUN_101c20e00 and CFleetViewEntry Setup closure FUN_101dba820. Each hook logs its first calls (this + 5 args) and then every 200th call;
// the original is always called with all six integer arguments. Lines: "P26 <name> #n ...". No game state is changed.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "mk_sdk.h"
#define UI_HOOK(NAME) \
    extern "C" { MK_ORIG(NAME, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t)); \
    MK_HOOK(NAME, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { \
        static long n = 0; n++; if (n <= 4 || n % 200 == 0) mk_log("P26 " #NAME " #%ld this=%p b=%p c=%p d=%p e=%p f=%p", n, (void *)a, (void *)b, (void *)c, (void *)d, (void *)e, (void *)f); \
        return mkhook_orig_##NAME(a, b, c, d, e, f); } }
UI_HOOK(ui_air_entry_ctor)     // 0x101c20b70 CAirWingEntry ctor (compact wing grid)
UI_HOOK(ui_air_group_view)     // 0x101c1d2e0 CSelectedAirGroupView vfn35
UI_HOOK(ui_air_entry_select)   // 0x101c20e00 CAirWingEntry::OnSelect (click on a compact icon)
UI_HOOK(ui_fleet_setup)        // 0x101dba820 CFleetViewEntry Setup closure vfn6
