// Read-only: every wing of one country (tag in /private/tmp/nf_country, default 139) from the air container pools, with mission type, mission region and equipment.
#include <stdio.h>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int tag = 139; { FILE *f = fopen("/private/tmp/nf_country", "r"); if (f) { int t = 0; if (fscanf(f, "%d", &t) == 1 && t > 0) tag = t; fclose(f); } } uintptr_t sl = env->slide;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t pools = 0; int np = 0; mag::rd((uintptr_t)cont + 0x58, &pools, 8); mag::rd((uintptr_t)cont + 0x64, &np, 4); int shown = 0, wings = 0;
    for (int i = 0; i < np && i < 5000; i++) { uint64_t pool = 0; mag::rd(pools + 8 * (uint64_t)i, &pool, 8); if (!mag::ptr_like(pool)) continue; uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (!mag::ptr_like(wd) || wn < 1 || wn > 5000) continue;
        for (int k = 0; k < wn; k++) { uint64_t wp = 0; int cnt = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8) || !mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue; wings++;
            long mt = ((long (*)(uintptr_t))(uintptr_t)(0x10002c7d0 + sl))((uintptr_t)wp + 0x88); uint64_t reg = 0; mag::rd(wp + 0x88 + 0x30, &reg, 8); uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); std::string v;
            for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &ep, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(ep) && am > 0) v += mag::variant_name(ep) + " x" + std::to_string(am / 100000) + "; "; }
            if (shown < 30) { shown++; mk_log("INJ countrywings: tag %d wing %p mission %ld region %p count %d: %s", tag, (void *)wp, mt, (void *)reg, cnt, v.c_str()); } } }
    mk_log("INJ countrywings: tag %d: %d wings with equipment", tag, wings);
}
