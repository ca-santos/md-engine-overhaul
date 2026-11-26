// Designer widget probe (read-only). View address from /private/tmp/nf_des_view (hex, from the "desdump" log line). Logs, for a list of names in non_hq_view: widget pointer, flag byte +0x65 (0x10 = hidden), vtable.
// Output lines start with "INJ DESPROBE".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; if (a > 0x10000) memcpy(&v, (void *)a, 8); return v; }
typedef uintptr_t (*find_fn_t)(uintptr_t, const char *, int, int);
static uintptr_t fin(uintptr_t c, int vo, const char *n) { uintptr_t t = rq(c); uintptr_t f = rq(t + vo); if (!f) return 0; return ((find_fn_t)f)(c, n, (int)strlen(n), 1); }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ DESPROBE no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16); uintptr_t root = rq(view + 0x68);
    uintptr_t nhq = fin(root, 0x1f8, "non_hq_view");
    mk_log("INJ DESPROBE view %lx root %lx nhq %lx (slide %lx)", view, root, nhq, (unsigned long)env->slide);
    uintptr_t dummy_b = fin(nhq, 0x88, "mk_amph_no_such_widget"), dummy_i = fin(nhq, 0xa8, "mk_amph_no_such_widget");
    struct E { const char *n; int vo; } L[] = {{"division_equipment_btn", 0x88}, {"mk_amph_role_catcher", 0x88}, {"mk_amph_sec_role_btn", 0x88}, {"mk_amph_pri_prio_icon", 0xa8}, {"priority_button_1", 0x88}, {"mk_amph_role_btn", 0x88}, {"mk_amph_rpick_3", 0x88}, {"equipment_warning", 0xa8}, {"can_paradrop_icon", 0xa8}, {"mk_amph_cap_no", 0xa8}, {"division_priority_icon", 0xa8}};
    for (auto &e : L) {
        uintptr_t w = fin(nhq, e.vo, e.n); uint8_t fl = w > 0x10000 ? *(uint8_t *)(w + 0x65) : 0xff;
        int st = w > 0x10000 ? *(int *)(w + 0x9c) : -1; uint8_t f64 = w > 0x10000 ? *(uint8_t *)(w + 0x64) : 0xff; mk_log("INJ DESPROBE %-24s vo=%x ptr=%lx dummy=%d flag64=%02x flag65=%02x state9c=%d vtable=%lx", e.n, e.vo, (unsigned long)w, (int)(w == (e.vo == 0x88 ? dummy_b : dummy_i)), f64, fl, st, (unsigned long)rq(w));
    }
    // geometry: dump ints/floats of the equipment button and of two reference widgets (positions are 480,56 / 525,54 / 408,116 in the .gui)
    struct G { const char *n; int vo; } GL[] = {{"division_equipment_btn", 0x88}, {"priority_button_1", 0x88}, {"mk_amph_cap_no", 0xa8}};
    for (auto &g : GL) {
        uintptr_t w = fin(nhq, g.vo, g.n); if (w < 0x10000) continue;
        for (int o = 0x60; o < 0x180; o += 4) { int iv = *(int *)(w + o); float fv = *(float *)(w + o); bool hit = (iv >= 1 && iv <= 1200) || (fv > 0.4f && fv < 1300.f && fv == (float)(int)fv); if (hit) mk_log("INJ DESPROBE geom %-24s +0x%x int=%d float=%g", g.n, o, iv, fv); }
    }
    mk_log("INJ DESPROBE equipment view object view+0x3a58=%lx niche selector view+0x4fa8=%lx wrapper view+0x1b30=%lx %lx %lx", (unsigned long)rq(view + 0x3a58), (unsigned long)rq(view + 0x4fa8), (unsigned long)rq(view + 0x1b30), (unsigned long)rq(view + 0x1b38), (unsigned long)rq(view + 0x1b40));
    {   // what is under the equipment button: every widget of non_hq_view and of the root that is declared after it and could cover (480..508, 56..90)
        uintptr_t eqb = fin(nhq, 0x88, "division_equipment_btn");
        mk_log("INJ DESPROBE equipment button parent field +0x?: %lx %lx %lx %lx", (unsigned long)rq(eqb + 0x8), (unsigned long)rq(eqb + 0x10), (unsigned long)rq(eqb + 0x18), (unsigned long)rq(eqb + 0x20));
    }
    // the view caches the equipment button at +0x27e8 and the warning icon at +0x27f0
    mk_log("INJ DESPROBE view+0x27e8=%lx view+0x27f0=%lx view+0x27c8=%lx", (unsigned long)rq(view + 0x27e8), (unsigned long)rq(view + 0x27f0), (unsigned long)rq(view + 0x27c8));
}
