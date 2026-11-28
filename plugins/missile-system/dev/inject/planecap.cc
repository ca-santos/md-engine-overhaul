// Read-only: air::plane_of for every aircraft variant of every country whose name contains one of the comma separated texts in /private/tmp/nf_planes_arg: type key, fuselage size (air::fuselage_size), radius, capacity per aircraft. Does not use the raid manager.
#include <string.h>
#include "mk_airstrike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    setenv("NF_DATA_DIR", "/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/data", 0);   // the injected dylib is not in the plugin directory
    uintptr_t sl = env->slide; std::vector<std::string> filt; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { char b[512] = {0}; if (fgets(b, 511, f)) { char *p = strtok(b, ",\n"); while (p) { filt.push_back(p); p = strtok(nullptr, ",\n"); } } fclose(f); }
    std::set<uintptr_t> seen;
    for (int tag = 1; tag < 420; tag++) { int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue;
        uint64_t parr = 0; int pn = 0; mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4); if (pn < 1 || pn > 5000 || !mag::ptr_like(parr)) continue;
        for (int i = 0; i < pn; i++) { uint64_t p = 0, wd = 0; int wn = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::ptr_like(p) || !mag::rd(p + 0x28, &wd, 8) || !mag::rd(p + 0x34, &wn, 4) || wn < 1 || wn > 4000 || !mag::ptr_like(wd)) continue;
            for (int k = 0; k < wn; k++) { uint64_t w = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &w, 8) || !mag::ptr_like(w)) continue; uint64_t ea = 0; int ec = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); if (!mag::ptr_like(ea) || ec < 1 || ec > 64) continue;
                for (int e = 0; e < ec; e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(v) || am <= 0 || !seen.insert((uintptr_t)v).second) continue; air::Plane pl; if (!air::plane_of((uintptr_t)v, pl)) continue;
                    bool ok = filt.empty(); for (auto &s : filt) if (pl.name.find(s) != std::string::npos) ok = true; if (!ok) continue;
                    mk_log("INJ PCAP %s | type key '%s' | size %d | radius %.0f | cap %d/%d/%d | slots sum %d/%d/%d", pl.name.c_str(), pl.type_key.c_str(), pl.size, pl.radius_km, pl.cap[0], pl.cap[1], pl.cap[2], pl.slots_cap[0], pl.slots_cap[1], pl.slots_cap[2]); } } } }
    mk_log("INJ PCAP done");
}
