// Read-only: wings of every country through the country air container pools (container+0x58 array of pools, count at +0x64; pool+0x28 wings, pool+0x34 count) with mission type 4 (interception): region, aircraft, stats.
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int shown = 0; long wings = 0; std::map<long, long> byMission;
    for (int tag = 1; tag < 400; tag++) { int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue;
        uint64_t pools = 0; int np = 0; mag::rd((uintptr_t)cont + 0x58, &pools, 8); mag::rd((uintptr_t)cont + 0x64, &np, 4); if (!mag::ptr_like(pools) || np < 1 || np > 5000) continue;
        for (int i = 0; i < np; i++) { uint64_t pool = 0; mag::rd(pools + 8 * (uint64_t)i, &pool, 8); if (!mag::ptr_like(pool)) continue; uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (!mag::ptr_like(wd) || wn < 1 || wn > 5000) continue;
            for (int k = 0; k < wn; k++) { uint64_t wp = 0; int cnt = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8) || !mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue; wings++;
                long mt = ((long (*)(uintptr_t))(uintptr_t)(0x10002c7d0 + sl))(wp + 0x88); byMission[mt] += cnt;
                if (mt == 4 && shown < 24) { uint64_t reg = 0; mag::rd(wp + 0x88 + 0x30, &reg, 8); uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4);
                    for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &ep, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(ep) || am <= 0) continue; shown++;
                        int64_t s45 = 0, ag = 0, sp = 0, rl = 0, rg = 0, s44 = 0, s47 = 0; mag::rd(ep + 0x108 + 8 * 45, &s45, 8); mag::rd(ep + 0x108 + 8 * 46, &ag, 8); mag::rd(ep + 0x108 + 8 * 59, &sp, 8); mag::rd(ep + 0x108 + 8 * 62, &rl, 8); mag::rd(ep + 0x108 + 8 * 43, &rg, 8); mag::rd(ep + 0x108 + 8 * 44, &s44, 8); mag::rd(ep + 0x108 + 8 * 47, &s47, 8);
                        mk_log("INJ interceptors: tag %d wing %p mission 4 region %p count %d: %s amount %.0f | slot45 %.1f slot44 %.1f slot47 %.1f agility %.1f speed %.0f rel %.2f range %.0f", tag, (void *)wp, (void *)reg, cnt, mag::variant_name(ep).c_str(), am / 1e5, s45 / 1e5, s44 / 1e5, s47 / 1e5, ag / 1e5, sp / 1e5, rl / 1e5, rg / 1e5); } } } } }
    mk_log("INJ interceptors: %ld wings with aircraft or missiles in all countries", wings); for (auto &kv : byMission) mk_log("INJ interceptors:   mission %ld: %ld aircraft/missiles", kv.first, kv.second);
}
