// Army header probe (read-only, safe reads): finds where a CArmyBadgeView keeps the army it shows. View address from /private/tmp/nf_badge_view.
// Tries (1) a direct pointer to a COrdersGroup (vtable 0x1035174a0), (2) a handle that resolves (0x10280ef30) to one (the object or object+0x10). Output lines start with "INJ BADGE".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_badge_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ BADGE no view"); return; } fclose(f);
    uint64_t sl = env->slide, view = strtoull(b, nullptr, 16), gvt = 0x1035174a0ULL + sl;
    mk_log("INJ BADGE view %llx vptr %llx", (unsigned long long)view, (unsigned long long)rq(view));
    typedef uintptr_t (*res_t)(const void *); res_t resolve = (res_t)(0x10280ef30ULL + sl);
    auto name = [&](uint64_t g) { char t[40] = {0}; uint64_t a = rq(g + 0x160), c = rq(g + 0x168); if (!(a & 1)) { memcpy(t, (char *)&a + 1, 7); memcpy(t + 7, &c, 8); } else { uint64_t p = rq(g + 0x170); if (p > 0x10000) mag::rd(p, t, 30); } return std::string(t); };
    for (int o = 0; o < 0x3000; o += 4) {
        uint64_t w = rq(view + o); if (!w) continue;
        if ((o & 7) == 0 && w > 0x10000 && !(w & 7) && rq(w) == gvt) mk_log("INJ BADGE direct pointer to a COrdersGroup at view+0x%x = %llx '%s'", o, (unsigned long long)w, name(w).c_str());
        uintptr_t r = resolve(&w); if (r < 0x10000) continue;
        for (uint64_t cand : {(uint64_t)r, (uint64_t)r + 0x10, (uint64_t)r - 0x10}) if (rq(cand) == gvt) mk_log("INJ BADGE handle %016llx at view+0x%x resolves to %llx; group object %llx (+0x%llx) '%s' +0x39=%d count=%d", (unsigned long long)w, o, (unsigned long long)r, (unsigned long long)cand, (unsigned long long)(cand - r), name(cand).c_str(), (int)(rq(cand + 0x38) >> 8 & 0xff), (int)(rq(cand + 0x5c) & 0xffffffff));
    }
    mk_log("INJ BADGE done");
}
