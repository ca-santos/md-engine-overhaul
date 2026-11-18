// Phase 18 (research, logging only): what happens to the unit selection, the map mode and the view history when the user jumps from the fleet panel to the Air Wings by Base screen (plans/ui-plan.md section 12).
// Lines: "P30 <name> #n args... | mapmode M view V hist H sel N". Only the first 400 lines are written.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <execinfo.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
static bool rdm(uintptr_t a, void *o, size_t n) { mach_vm_size_t got = 0; return a && mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)o, &got) == 0 && got == n; }
static int g_lines = 0;
static void state(char *out, size_t cap) {
    uintptr_t sl = mk_slide(), ctx = 0, sel = 0, inst = 0; rdm(0x10372be88ULL + sl, &ctx, 8); int view = -1, hist = -1, selcnt = -1, mode = -1;
    if (ctx) { rdm(ctx + 0x670, &sel, 8); rdm(ctx + 0x540, &selcnt, 4); }
    if (sel) { rdm(sel + 0x3a8, &view, 4); rdm(sel + 0xb4, &hist, 4); }
    uintptr_t gi = ((uintptr_t (*)())(uintptr_t)(0x10081aac0 + sl))(); if (gi) { uintptr_t p = 0; if (rdm(gi + 8, &p, 8) && p) rdm(p, &mode, 4); }
    snprintf(out, cap, "mapmode %d view %d hist %d sel %d", mode, view, hist, selcnt); (void)inst;
}
#define NAV_HOOK(NAME) \
    extern "C" { MK_ORIG(NAME, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t)); \
    MK_HOOK(NAME, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { \
        if (g_lines < 400) { char st[96]; state(st, sizeof st); void *fr[7]; int n = backtrace(fr, 7); uintptr_t sl = mk_slide(); char bt[160] = ""; for (int i = 1; i < n; i++) { char t[24]; snprintf(t, sizeof t, " %llx", (unsigned long long)((uintptr_t)fr[i] - sl)); strncat(bt, t, sizeof bt - strlen(bt) - 1); } \
            mk_log("P30 " #NAME " a=%p b=%p c=%lx d=%lx | %s | bt%s", (void *)a, (void *)b, (unsigned long)c, (unsigned long)d, st, bt); g_lines++; } \
        return mkhook_orig_##NAME(a, b, c, d, e, f); } }
NAV_HOOK(nav_select)    // 0x1006bce50 select(ctx, obj, clearFirst, checkSelectable)
NAV_HOOK(nav_clear)     // 0x1006bd0e0 clear the unit selection
NAV_HOOK(nav_view_push) // 0x102258da0 open view (view id b, push flag c)
NAV_HOOK(nav_view_pop)  // 0x102258620 pop / reopen the previous view
NAV_HOOK(nav_view_open) // 0x102258b80 open view without push
