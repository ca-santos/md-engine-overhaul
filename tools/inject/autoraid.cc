// Creates a missile raid exactly like the salvo panel's Confirm + the instance window's Create button, using the target/type currently selected in the raid manager (open the panel once on a target first).
#include "mk_raidui.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) { mk_log("INJ autoraid: no raid manager yet (open the raid window once)"); return; }
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8);
    uint64_t tg[5] = {0, 0, 0, 0, 0}; for (int i = 0; i < 5; i++) mag::rd(mgr + 0x58 + 8 * i, &tg[i], 8);
    mk_log("INJ autoraid: step %d type %p target %llx %llx %llx %llx %llx", step, (void *)type, (unsigned long long)tg[0], (unsigned long long)tg[1], (unsigned long long)tg[2], (unsigned long long)tg[3], (unsigned long long)tg[4]);
    uintptr_t req = 0; int need = 0; if (!rui::first_req(type, &req, &need)) { mk_log("INJ autoraid: raid type has no equipment requirement"); return; }
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); if (ships.empty()) { mk_log("INJ autoraid: no launcher ships"); return; }
    // missiles: take the requirement from the matching variant with the largest stock over all ships
    std::map<uintptr_t, long> stock; for (auto &s : ships) for (auto &w : s.wings) if (w.equip && w.count > 0 && rui::matches(req, w.equip)) stock[w.equip] += w.count;
    uintptr_t best = 0; long bs = 0; for (auto &kv : stock) if (kv.second > bs) { bs = kv.second; best = kv.first; } if (!best) { mk_log("INJ autoraid: no matching missiles"); return; }
    auto *pend = (raids::Pending *)env->pending; *pend = raids::Pending(); pend->type = type; for (int i = 0; i < 5; i++) pend->target[i] = tg[i]; pend->qty[best] = need; for (auto &s : ships) pend->ships_on.insert(s.ship); pend->need = need; pend->valid = true;
    std::map<uintptr_t, const mag::Ship *> wing_owner; for (auto &s : ships) for (auto &w : s.wings) wing_owner[w.wp] = &s;
    uint64_t uarr = 0; int un = 0; mag::rd(mgr + 0xc8, &uarr, 8); mag::rd(mgr + 0xd4, &un, 4); const mag::Ship *own = nullptr; uintptr_t nominal = 0; uint32_t unit[4] = {0, 0, 0, 0};
    for (int i = 0; i < un && i < 20000 && mag::ptr_like(uarr); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue;
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; auto it = wing_owner.find(wp); if (it != wing_owner.end()) { own = it->second; nominal = wp; memcpy(unit, u, 16); break; } }
    if (!own) { mk_log("INJ autoraid: no eligible unit is a ship wing (%d units listed)", un); return; }
    { std::lock_guard<std::mutex> l(raids::g_rmx); raids::g_committed[nominal] = own->ship; }
    { raids::SalvoKey k; k.type = type; for (int i = 0; i < 5; i++) k.t[i] = tg[i]; raids::g_salvo[k] = 1.0; }   // note: separate copy of g_salvo (the plugin keeps its own); harmless
    memcpy((void *)(mgr + 0x80), unit, 16); *(int *)(mgr + 0x48) = 2;
    uint32_t src[24]; memset(src, 0, sizeof src); ((void (*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153dbe0 + sl))(src, own->base);
    ((void (*)(uintptr_t, uint32_t *))(uintptr_t)(0x1014e7aa0 + sl))(mgr, src);
    uintptr_t view = 0; mag::rd(mgr + 0x110, &view, 8); mk_log("INJ autoraid: nominal ship '%s' wing %p, instance view %p; pressing Create", own->name.c_str(), (void *)nominal, (void *)view);
    if (view) ((void (*)(uintptr_t))(uintptr_t)(0x1014f4ef0 + sl))(view);
}
