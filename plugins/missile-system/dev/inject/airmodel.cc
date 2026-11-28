// Read-only: prints the air-launch model (mk_airstrike.h, Phase 1) for the open raid: calibrates k with the game's own range of eligible aircraft wings (FUN_101551dd0 / s43), lists the aircraft variants with a missile capacity,
// the player's air bases with distance to the target, their wings and, for every stocked attack missile, the capacity of each base that reaches the target. Needs the raid setup window open on a target (step 1).
#include "mk_airstrike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    setenv("NF_DATA_DIR", "/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/data", 0);   // the injected dylib is not in the plugin directory
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) { mk_log("INJ AIR no raid manager"); return; }
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8); if (step != 1 || !mag::ptr_like(type)) { mk_log("INJ AIR raid manager is idle (step %d, type %p): open the setup window on a target first; nothing done (game calls with a null type crash the game)", step, (void *)type); return; }
    mk_log("INJ AIR raid '%s' step %d", strike::type_name((uintptr_t)type).c_str(), step);
    // 1) k from single-variant aircraft wings of the game's eligible list
    int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); std::vector<double> ks; int shown = 0;
    for (int i = 0; i < un && i < 400 && mag::ptr_like(ua) && cp; i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue; uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; if (!mag::ptr_like(wp)) continue;
        uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); uintptr_t only = 0; int nv = 0; for (int e = 0; e < ec && e < 64 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(v) && am > 0) { only = (uintptr_t)v; nv++; } }
        if (nv != 1) continue; double km = strike::st(only, strike::S_RANGE); if (km <= 0) continue; strike::R16 r = ((strike::R16 (*)(uint32_t *, void *, uint64_t))(uintptr_t)(0x101551dd0 + sl))(u, cp, type); if (!(r.b & 0xff) || (int64_t)r.a <= 0) continue;
        ks.push_back((double)(int64_t)r.a / km); if (shown++ < 6) mk_log("INJ AIR unit range %lld for %s (s43 %.0f km) -> %.2f internal units per km", (long long)(int64_t)r.a, mag::variant_name(only).c_str(), km, (double)(int64_t)r.a / km); }
    if (!ks.empty()) { std::sort(ks.begin(), ks.end()); strike::g_k = ks[ks.size() / 2]; } mk_log("INJ AIR k = %.2f (from %zu aircraft wings; missiles gave 6325.56)", strike::g_k, ks.size());
    // 2) model
    std::vector<air::BaseRow> rows; std::map<uintptr_t, air::Plane> planes; air::bases_of_player(mgr + 0x58, mgr, rows, &planes); std::vector<air::StockMissile> stock; air::stock_missiles(stock);
    for (auto &kv : planes) { auto &p = kv.second; if (!p.variant) continue; bool any = false; for (int f = 0; f < air::NFAM; f++) if (p.cap[f] > 0) any = true; if (!any) continue; std::string m; for (auto &s : p.mods) m += " " + s;
        mk_log("INJ AIR plane %s | size %d (%s) | radius %.0f km | per aircraft: cruise %d hyper %d ballistic %d (sum of slots %d/%d/%d) |%s", p.name.c_str(), p.size, p.type_key.c_str(), p.radius_km, p.cap[0], p.cap[1], p.cap[2], p.slots_cap[0], p.slots_cap[1], p.slots_cap[2], m.c_str()); }
    mk_log("INJ AIR %zu air base(s) with aircraft that can carry missiles; %zu attack missile type(s) in the stockpile", rows.size(), stock.size());
    for (auto &m : stock) mk_log("INJ AIR stock: %s family %s range %.0f km amount %ld", m.name.c_str(), air::FAM_NAME[m.family], m.range_km, m.amount);
    for (auto &b : rows) { mk_log("INJ AIR base %p '%s' (%s) at %s: distance %s%.0f km, %d aircraft in %zu wing(s), capacity cruise %d hyper %d ballistic %d", (void *)b.base, b.name.c_str(), b.land ? "land" : "carrier", b.loc.c_str(), b.dist_known ? "" : "unknown ", b.dist_km, b.aircraft, b.wings.size(), b.cap[0], b.cap[1], b.cap[2]);
        for (auto &w : b.wings) mk_log("INJ AIR    wing %p: %d x %s (radius %.0f km) cap %d/%d/%d%s", (void *)w.wp, w.count, w.plane.name.c_str(), w.plane.radius_km, w.cap[0], w.cap[1], w.cap[2], w.in_game_list ? " [game list]" : "");
        for (auto &m : stock) { double p = 0; int c = air::base_capacity_for(b, m, &p); if (c > 0) mk_log("INJ AIR    -> %s: can launch %d (aircraft flies out %.0f km first)", m.name.c_str(), c, p); } }
    mk_log("INJ AIR done");
}
