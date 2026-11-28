// Read-only game calls on valid objects: does the game accept an AI aircraft wing as the unit of a missile-only raid? For the first aircraft wings (cruise capacity > 0) of the countries in /private/tmp/nf_planes_arg
// ("<raid type pointer>:<tag>,<tag>..."), calls FUN_101523090(type, unitRef) (requirement test, goes through our raid_amt hook) and FUN_101551dd0 (range) and prints both. The raid type pointer: a launched mk_ship_strike raid (P53 raid launch line, field type).
#include <string.h>
#include "mk_airstrike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; char b[256] = {0}; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (!fgets(b, 255, f)) b[0] = 0; fclose(f); } char *colon = strchr(b, ':'); if (!colon) { mk_log("INJ AIREQ need <type>:<tags>"); return; } *colon = 0; uintptr_t type = (uintptr_t)strtoull(b, nullptr, 0);
    if (!mag::ptr_like(type)) { mk_log("INJ AIREQ bad type"); return; } mk_log("INJ AIREQ raid type %p '%s'", (void *)type, strike::type_name(type).c_str());
    for (char *p = strtok(colon + 1, ",\n "); p; p = strtok(nullptr, ",\n ")) { int tag = atoi(p); { std::vector<air::StockMissile> st; air::stock_missiles_of(tag, st); long f[3] = {0, 0, 0}; for (auto &m : st) f[m.family] += m.amount; mk_log("INJ AIREQ country %d stock: cruise %ld hypersonic %ld ballistic %ld (%zu types)", tag, f[0], f[1], f[2], st.size()); } std::vector<air::BaseRow> rows; air::bases_of_tag(tag, 0, 0, rows, nullptr, false); int shown = 0; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag);
        for (auto &r : rows) for (auto &w : r.wings) { if (shown >= 2 || w.cap[0] <= 0) continue; uint32_t u[4]; if (!air::wing_unit_ref(w.wp, u)) continue; shown++;
            uintptr_t okreq = ((uintptr_t (*)(uintptr_t, uintptr_t))(uintptr_t)(0x101523090 + sl))(type, (uintptr_t)u); strike::R16 rg = cp ? ((strike::R16 (*)(uint32_t *, void *, uint64_t))(uintptr_t)(0x101551dd0 + sl))(u, cp, type) : strike::R16{0, 0};
            mk_log("INJ AIREQ country %d wing %p (%d x %s, radius %.0f km, cruise cap %d): requirement %d, range %lld (%.0f km at k %.0f)", tag, (void *)w.wp, w.count, w.plane.name.c_str(), w.plane.radius_km, w.cap[0], (int)(okreq & 0xff), (long long)rg.a, strike::g_k > 0 ? rg.a / strike::g_k : 0.0, strike::g_k); } }
}
