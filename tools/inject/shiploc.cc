// Read-only: where is each launcher ship? province of its base (FUN_1009e8030), the province's strategic region (+0xc8) and every printable string in that region (to find the region name / loc key).
#include "mk_strike.h"
#include "nf_inject.h"
static bool printable(const std::string &s) { if (s.size() < 3 || s.size() > 60) return false; for (unsigned char c : s) if (c < 32 || c > 126) return false; return true; }
extern "C" void nf_inject_main(const NfEnv *) {
    std::vector<mag::Ship> all; if (!strike::player_launchers(all, true)) { mk_log("INJ shiploc: no launchers"); return; } int shown = 0, land = 0;
    for (auto &s : all) { if (s.land) { land++; continue; } if (shown++ >= 3) break;
        uintptr_t pv = strike::base_province(s.base), rg = strike::base_region(s.base); int pid = -1; if (pv) mag::rd(pv + 0x9c, &pid, 4);
        mk_log("INJ shiploc: ship '%s' base %p province %p (id %d) region %p", s.name.c_str(), (void *)s.base, (void *)pv, pid, (void *)rg);
        if (rg) { int idx = -1; mag::rd(rg + 0x58, &idx, 4); mk_log("INJ shiploc:   region index %d", idx);
            for (int off = 0; off < 0x200; off += 8) { std::string t = mag::read_std_string(rg + off); if (printable(t)) mk_log("INJ shiploc:   +0x%x \"%s\"", off, t.c_str()); } } }
    mk_log("INJ shiploc: %zu launchers, %d land", all.size(), land);
}
