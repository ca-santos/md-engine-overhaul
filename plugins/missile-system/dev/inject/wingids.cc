// Read-only: resolves wing ids (decimal, comma separated in /private/tmp/nf_planes_arg; the unit key of the P53 raid launch lines is {69, id}) to the wing: what it holds, its base kind and whether the base is a ship, a land base or none (detached by a raid).
#include <string.h>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; char b[512] = {0}; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (!fgets(b, 511, f)) b[0] = 0; fclose(f); }
    for (char *p = strtok(b, ",\n "); p; p = strtok(nullptr, ",\n ")) { uint32_t k[2] = {69, (uint32_t)strtoul(p, nullptr, 0)}; uintptr_t o = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); if (o <= 0x10) { mk_log("INJ WID %s: not found", p); continue; } uintptr_t w = o - 0x10;
        uint64_t ea = 0; int ec = 0, cnt = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); mag::rd(w + 0x74, &cnt, 4); std::string eq; for (int e = 0; e < ec && e < 6 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(v) && am > 0) eq += " [" + mag::variant_name((uintptr_t)v) + " x" + std::to_string((am + 50000) / 100000) + (strike::is_missile((uintptr_t)v) ? " MISSILE" : " aircraft") + "]"; }
        mk_log("INJ WID %s: wing %p count %d%s", p, (void *)w, cnt, eq.c_str()); }
}
