// Read-only: mission type (FUN_10002c7d0(wing+0x88)), mission region (wing+0x88+0x30) and stats of the equipment of the wings of one country (default: the player's; override with the file /private/tmp/nf_country containing a tag).
#include <set>
#include <map>
#include <stdio.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int tag = mk::player_country(); { FILE *f = fopen("/private/tmp/nf_country", "r"); if (f) { int t = 0; if (fscanf(f, "%d", &t) == 1 && t > 0) tag = t; fclose(f); } } uintptr_t sl = env->slide;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); std::map<std::string, int> seen; int total = 0;
    for (int i = 0; i < n && i < 20000; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false);
        for (auto &x : w) { total++; uintptr_t wp = x.wp; long mt = ((long (*)(uintptr_t))(uintptr_t)(0x10002c7d0 + sl))(wp + 0x88); uint64_t reg = 0; mag::rd(wp + 0x88 + 0x30, &reg, 8); std::string v = mag::variant_name(x.equip); char key[160]; snprintf(key, sizeof key, "mission %ld | %s", mt, v.c_str());
            if (seen[key]++ == 0 && seen.size() < 40) { int64_t a = 0, ag = 0, sp = 0, rl = 0, rg = 0; mag::rd(x.equip + 0x108 + 8 * 45, &a, 8); mag::rd(x.equip + 0x108 + 8 * 46, &ag, 8); mag::rd(x.equip + 0x108 + 8 * 59, &sp, 8); mag::rd(x.equip + 0x108 + 8 * 62, &rl, 8); mag::rd(x.equip + 0x108 + 8 * 43, &rg, 8);
                mk_log("INJ missions: tag %d mission %ld region %p count %d %s | slot45 %.1f agility %.1f speed %.0f reliability %.2f range %.0f", tag, mt, (void *)reg, x.count, v.c_str(), a / 1e5, ag / 1e5, sp / 1e5, rl / 1e5, rg / 1e5); } } }
    mk_log("INJ missions: tag %d: %d wing records in %d bases", tag, total, n);
}
