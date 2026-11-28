// Read-only: the raid types of the game (array *(raidinstance+0xa0), raidinstance = **(0x103476e68+slide), as in raidicons.cc) with name and every int32 field of the type object in [0x8f0, 0xb00) that is small and non-zero,
// to find which fields hold days_to_prepare / days_re_enable after the raid balance (md-expansion/tools/raid_balance.json). Names listed in /private/tmp/nf_planes_arg (comma separated) only; empty = the first 12 types.
#include <string.h>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; uint64_t ri_slot = 0, ri = 0, types = 0; int n = 0; mag::rd(0x103476e68ULL + sl, &ri_slot, 8); if (mag::ptr_like(ri_slot)) mag::rd(ri_slot, &ri, 8); if (!mag::ptr_like(ri)) { mk_log("INJ RT no raid instance"); return; }
    mag::rd(ri + 0xa0, &types, 8); mag::rd(ri + 0xac, &n, 4); if (!mag::ptr_like(types) || n < 1 || n > 4000) { mk_log("INJ RT types %p count %d", (void *)types, n); return; } mk_log("INJ RT %d raid types", n);
    char b[512] = {0}; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (!fgets(b, 511, f)) b[0] = 0; fclose(f); } std::vector<std::string> want; for (char *p = strtok(b, ",\n "); p; p = strtok(nullptr, ",\n ")) want.push_back(p);
    int shown = 0; for (int i = 0; i < n && shown < 40; i++) { uint64_t t = 0; if (!mag::rd(types + 8 * (uint64_t)i, &t, 8) || !mag::ptr_like(t)) continue; std::string nm = strike::type_name((uintptr_t)t); bool ok = want.empty() ? shown < 12 : false; for (auto &w : want) if (nm == w) ok = true; if (!ok) continue; shown++;
        std::string f; for (uint64_t off = 0x8f0; off < 0xb00; off += 4) { int v = 0; if (mag::rd(t + off, &v, 4) && v > 0 && v < 1000) { char x[24]; snprintf(x, sizeof x, " +%llx=%d", (unsigned long long)off, v); f += x; } } mk_log("INJ RT %s:%s", nm.c_str(), f.c_str()); }
}
