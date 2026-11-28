// Air-launched missile raids, model only (no UI): docs/missile-air-launch-plan.md. Phase 1.
// For the player's country: air bases (land bases and carriers) -> wings -> aircraft variants -> missiles per module (balance v2 of the owner) -> reach against a target.
//   * Base of a wing: the pool of the wing (flat list container+0x58, count +0x64; pool+0x28 wings, +0x34 count) holds its CAirBase as a reference at pool+0x14 (FUN_10280ef30). Confirmed in the game 2026-11-27.
//   * Modules of an aircraft variant: sorted table at variant+0xa8 (count +0xb4, 16-byte entries {int slot token, pad, module*}); module name token at module+8, names through FUN_102c02710(id).
//   * Aircraft range = stat slot 43 (km), already the mission radius (goes and comes back, owner 2026-11-27). Missile range = slot 43 of the missile (km, one way).
//   * Reach: the missile comes first. d = distance base -> target (km); p = max(0, d - missile range) is how far the aircraft must fly out before it launches; the aircraft is eligible for that missile when p <= its radius.
//   * Capacity: missiles per module by family (cruise / hypersonic / ballistic), module and level (tables below), summed over the slots, capped per aircraft by the size of the fuselage; wing capacity = aircraft in the wing x per aircraft.
// TODO (owner, left out on purpose): penetration of enemy airspace on the leg p (interception, SAM along the route).
#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <cstring>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_balance.h"

namespace air {
enum { CRUISE = 0, HYPER = 1, BALLISTIC = 2, NUCLEAR = 3, NFAM = 4 };   // NUCLEAR: nuclear_missile_equipment (ICBM) and nuclear_ballistic_missile_equipment (nuclear IRBM); every capacity is 0 until the owner sets it in balance.json
static const char *FAM_NAME[NFAM] = {"cruise", "hypersonic", "ballistic", "nuclear"};

// ---- balance: missiles per slot, Nv1..Nv6 (index level-1); 0 = none or the level does not exist ----
// The numbers live in plugins/missile-system/data/balance.json (section air_launch; docs/balance-data.md). The tables below are only the DEFAULTS used when the file is missing or a key is absent.
struct ModTable { const char *family; int cap[NFAM][6]; };   // family = module name without the _<level> suffix
static const ModTable DEF_MODS[] = {
    {"weap_mp_med_hardpoint",     {{0, 1, 1, 2, 2, 2},       {0, 0, 0, 1, 1, 1},   {0, 0, 0, 0, 0, 0}}},
    {"weap_mp_heavy_hardpoint",   {{0, 2, 2, 3, 3, 4},       {0, 1, 1, 1, 2, 2},   {0, 1, 1, 1, 1, 2}}},
    {"weap_as_hardpoint",         {{0, 1, 1, 2, 2, 2},       {0, 0, 0, 1, 1, 1},   {0, 0, 0, 0, 0, 0}}},   // naval hardpoint: the limits of the MEDIUM hardpoint (owner 2026-11-27, balance v3)
    {"weap_int_mp_med_hardpoint", {{0, 1, 1, 2, 2, 2},       {0, 0, 0, 1, 1, 1},   {0, 0, 0, 0, 0, 0}}},   // exists from Nv2
    {"weap_ag_strat",             {{6, 10, 12, 12, 14, 14},  {1, 2, 3, 3, 4, 4},   {2, 2, 2, 2, 3, 3}}},   // bomb bay
    {"weap_int_ag_strat",         {{0, 8, 0, 0, 0, 0},       {0, 1, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0}}},   // internal bomb bay: only Nv2
    {"weap_ag_rapid_dragon",      {{12, 0, 0, 0, 0, 0},      {0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0}}},   // palletized ALCMs: one level, no suffix
};
// Embarked aircraft (fuselage archetype starts with "cv_": small and medium carrier fuselages) have their own numbers (owner, balance v3). Ballistic: none for every module. The "Heavy / Naval" row of the owner's table is the HEAVY hardpoint; the Naval hardpoint follows the Medium row (rule 1 holds on carriers too).
static const ModTable DEF_CV_MODS[] = {
    {"weap_mp_med_hardpoint",     {{0, 1, 1, 1, 2, 2},       {0, 0, 0, 0, 1, 1},   {0, 0, 0, 0, 0, 0}}},
    {"weap_mp_heavy_hardpoint",   {{0, 1, 2, 2, 2, 3},       {0, 0, 1, 1, 1, 2},   {0, 0, 0, 0, 0, 0}}},
    {"weap_as_hardpoint",         {{0, 1, 1, 1, 2, 2},       {0, 0, 0, 0, 1, 1},   {0, 0, 0, 0, 0, 0}}},   // naval = medium also on carriers (owner 2026-11-27)
    {"weap_int_mp_med_hardpoint", {{0, 1, 1, 1, 2, 2},       {0, 0, 0, 0, 1, 1},   {0, 0, 0, 0, 0, 0}}},
};
// per aircraft cap by fuselage size (small, medium, large) x family
static const int DEF_AC_CAP[3][NFAM] = {{2, 0, 0}, {4, 1, 1}, {24, 8, 4}};

struct ModRow { std::string family, name; int cap[NFAM][6]; };
struct Tables { std::vector<ModRow> land, carrier; int ac[3][NFAM]; };
static Tables g_tabs; static nf::DataFile g_df; static bool g_tabs_ready = false; static unsigned g_tabs_gen = 0;
static inline void defaults_into(Tables &t) { t = Tables(); for (auto &m : DEF_MODS) { ModRow r; r.family = m.family; memcpy(r.cap, m.cap, sizeof r.cap); t.land.push_back(r); } for (auto &m : DEF_CV_MODS) { ModRow r; r.family = m.family; memcpy(r.cap, m.cap, sizeof r.cap); t.carrier.push_back(r); } memcpy(t.ac, DEF_AC_CAP, sizeof t.ac); }
static inline void overlay_modules(std::vector<ModRow> &rows, const nf::json::Value *node, std::string &warn) {
    if (!node || !node->is_object()) return;
    for (auto &kv : node->obj) { if (kv.first.empty() || kv.first[0] == '_' || !kv.second.is_object()) continue; ModRow *row = nullptr; for (auto &r : rows) if (r.family == kv.first) row = &r; ModRow fresh; if (!row) { fresh.family = kv.first; memset(fresh.cap, 0, sizeof fresh.cap); } ModRow &t = row ? *row : fresh; t.name = kv.second.get_string("name", t.name);
        for (int f = 0; f < NFAM; f++) { double v[6]; if (nf::read_numbers(kv.second.get(FAM_NAME[f]), v, 6)) { for (int i = 0; i < 6; i++) t.cap[f][i] = (int)v[i]; } else if (kv.second.get(FAM_NAME[f])) warn += " " + kv.first + "." + FAM_NAME[f] + " (need 6 numbers)"; }
        if (!row) rows.push_back(fresh); }
}
// The tables in use: defaults, overlaid with plugins/missile-system/data/balance.json when it exists and is valid (re-read when the file changed; checked every 2 s at most).
static inline const Tables &tables() {
    if (!g_tabs_ready) { defaults_into(g_tabs); g_tabs_ready = true; }
    if (nf::data_refresh(g_df, "missile-system", "balance.json", (void *)&tables)) {
        Tables t; defaults_into(t); std::string warn; const nf::json::Value *al = g_df.loaded ? g_df.root.get("air_launch") : nullptr;
        if (al) { overlay_modules(t.land, al->get("land"), warn); overlay_modules(t.carrier, al->get("carrier"), warn);
            if (const nf::json::Value *ac = al->get("aircraft_cap")) { static const char *SZ[3] = {"small", "medium", "large"}; for (int z = 0; z < 3; z++) if (const nf::json::Value *zz = ac->get(SZ[z])) for (int f = 0; f < NFAM; f++) if (zz->get(FAM_NAME[f])) t.ac[z][f] = zz->get_int(FAM_NAME[f], t.ac[z][f]); } }
        g_tabs = t; g_tabs_gen = g_df.generation;
        if (g_df.loaded) mk_log("P70 balance.json loaded from %s: %zu land and %zu carrier module rows%s%s", g_df.path.c_str(), g_tabs.land.size(), g_tabs.carrier.size(), warn.empty() ? "" : "; ignored:", warn.c_str());
        else mk_log("P70 balance.json not used (%s): compiled defaults", g_df.error.c_str()); }
    return g_tabs;
}

static inline int fuselage_size(const std::string &type_key) { if (type_key.find("large") != std::string::npos) return 2; if (type_key.find("medium") != std::string::npos) return 1; if (type_key.find("small") != std::string::npos) return 0; return -1; }

static inline std::string tok(int id) { if (id <= 0) return ""; uintptr_t sp = ((uintptr_t (*)(int))(uintptr_t)(0x102c02710 + mk_slide()))(id); return mag::ptr_like(sp) ? mag::read_std_string(sp) : ""; }
// module name -> (table, level 1..6); the palletized module has no level
static inline const ModRow *mod_of(const std::string &name, int *level, bool carrier = false) {
    std::string fam = name; int lv = 1; size_t p = name.rfind('_'); if (p != std::string::npos && p + 1 < name.size() && isdigit((unsigned char)name[p + 1])) { fam = name.substr(0, p); lv = atoi(name.c_str() + p + 1); }
    if (lv < 1) lv = 1; if (lv > 6) lv = 6; *level = lv; const Tables &T = tables(); for (auto &m : (carrier ? T.carrier : T.land)) if (fam == m.family) return &m; return nullptr;   // embarked aircraft: only the modules of the embarked table carry missiles
}

// ---- what one aircraft of a variant can carry ----
struct Plane { uintptr_t variant = 0; std::string name, type_key; bool carrier = false; int size = -1; double radius_km = 0; int slots_cap[NFAM] = {0, 0, 0}; int cap[NFAM] = {0, 0, 0}; std::vector<std::string> mods; };   // slots_cap = sum over the slots, cap = after the fuselage cap
// Name of the equipment type of a variant: the archetype (type+0x4f8, else the type itself) keeps its name as a libc++ std::string at +0x10 (short names inline, long ones on the heap). strike::vkey missed the short inline ones (bombers).
static inline std::string type_name_of(uintptr_t v) {
    uint64_t T = 0, A = 0; if (!mag::rd(v + 0x3e0, &T, 8) || !mag::ptr_like(T)) return ""; mag::rd(T + 0x4f8, &A, 8); uintptr_t X = mag::ptr_like(A) ? (uintptr_t)A : (uintptr_t)T; uint8_t f[24]; if (!mag::rd(X + 0x10, f, 24)) return ""; char buf[96] = {0};
    if (f[0] & 1) { uint64_t n = 0, d = 0; memcpy(&n, f + 8, 8); memcpy(&d, f + 16, 8); if (!mag::ptr_like(d) || n > 90) return ""; if (!mag::rd(d, buf, (size_t)n)) return ""; } else memcpy(buf, f + 1, 22);
    for (char *q = buf; *q; ++q) if ((unsigned char)*q < 32 || (unsigned char)*q > 126) return ""; return buf;
}
static inline bool plane_of(uintptr_t v, Plane &pl) {
    pl = Plane(); pl.variant = v; pl.name = mag::variant_name(v); pl.type_key = type_name_of(v); if (pl.type_key.empty()) pl.type_key = strike::vkey(v); pl.size = fuselage_size(pl.type_key); pl.carrier = pl.type_key.compare(0, 3, "cv_") == 0; pl.radius_km = strike::st(v, strike::S_RANGE);
    uint64_t tab = 0; int nmod = 0; if (!mag::rd(v + 0xa8, &tab, 8) || !mag::rd(v + 0xb4, &nmod, 4) || nmod < 0 || nmod > 60 || !mag::ptr_like(tab)) return false;
    for (int m = 0; m < nmod; m++) { int sid = 0; uint64_t mp = 0; if (!mag::rd(tab + 16 * (uint64_t)m, &sid, 4) || !mag::rd(tab + 16 * (uint64_t)m + 8, &mp, 8) || !mag::ptr_like(mp)) continue; int mid = 0; mag::rd(mp + 8, &mid, 4); std::string mn = tok(mid); if (mn.empty()) continue;
        int lv = 1; const ModRow *t = mod_of(mn, &lv, pl.carrier); pl.mods.push_back(tok(sid) + "=" + mn); if (!t) continue; for (int f = 0; f < NFAM; f++) pl.slots_cap[f] += t->cap[f][lv - 1]; }
    for (int f = 0; f < NFAM; f++) { int c = pl.slots_cap[f]; if (pl.size >= 0) c = std::min(c, tables().ac[pl.size][f]); else c = 0; pl.cap[f] = c; }
    return true;
}

// ---- missiles ----
static inline int family_of_missile(uintptr_t v) { std::string k = strike::vkey(v); if (k.compare(0, 6, "guided") == 0) return CRUISE; if (k.compare(0, 10, "hypersonic") == 0) return HYPER; if (k.compare(0, 9, "ballistic") == 0) return BALLISTIC; if (k.compare(0, 7, "nuclear") == 0) return NUCLEAR; return -1; }
// the missile first: the aircraft flies out p = max(0, d - R_m); eligible when p <= radius. dist/ranges in km; returns false when the distance is unknown (caller decides).
static inline bool reaches(double radius_km, double missile_km, double d_km, double *p_out) { double p = d_km - missile_km; if (p < 0) p = 0; if (p_out) *p_out = p; return p <= radius_km + 0.5; }

// ---- air bases, wings ----
struct WingRow { uintptr_t wp = 0; int count = 0; Plane plane; int cap[NFAM] = {0, 0, 0}; bool in_game_list = false; };   // cap = per wing = aircraft x per aircraft
struct BaseRow { uintptr_t base = 0, ship = 0; bool land = false; std::string name, loc; bool dist_known = false; double dist_km = 0; std::vector<WingRow> wings; int cap[NFAM] = {0, 0, 0}; int aircraft = 0; };

// Every air base of the player (land bases and ships' bases of kind 0) that holds aircraft wings with a capacity for at least one family. target = the 5 words of the raid target (raid manager +0x58). game_list: eligible units of the open raid (mgr+0xc8), for information only.
static inline void bases_of_tag(int pc, uintptr_t target, uintptr_t mgr, std::vector<BaseRow> &out, std::map<uintptr_t, Plane> *planes = nullptr, bool names = true) {   // names = false: no base names or locations (the AI world scan does not need them)
    out.clear(); uintptr_t sl = mk_slide(); if (pc <= 0) return;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t parr = 0; int pn = 0; if (!mag::rd((uintptr_t)cont + 0x58, &parr, 8) || !mag::rd((uintptr_t)cont + 0x64, &pn, 4) || !mag::ptr_like(parr) || pn < 1 || pn > 20000) return;
    std::set<uintptr_t> elig; if (mgr) { uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); for (int i = 0; i < un && i < 20000 && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w > 0x10) elig.insert(w - 0x10); } }
    std::map<uintptr_t, Plane> pcache; std::map<uintptr_t, BaseRow> by;
    for (int i = 0; i < pn; i++) {
        uint64_t pool = 0, wd = 0; int wn = 0; uint32_t key[2] = {0, 0}; if (!mag::rd(parr + 8 * (uint64_t)i, &pool, 8) || !mag::ptr_like(pool) || !mag::rd(pool + 0x28, &wd, 8) || !mag::rd(pool + 0x34, &wn, 4) || wn < 1 || wn > 5000 || !mag::ptr_like(wd) || !mag::rd(pool + 0x14, key, 8)) continue;
        uintptr_t base = (key[0] || key[1]) ? (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(key) : 0; if (!mag::ptr_like(base)) continue; int kind = -1; mag::rd(base + 0x7c, &kind, 4); if (kind != 0) continue;   // 1 = launcher ship base (missile wings), handled by the panel's launcher list
        for (int k = 0; k < wn; k++) {
            uint64_t wp = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8) || !mag::ptr_like(wp)) continue; int cnt = 0; mag::rd(wp + 0x74, &cnt, 4); if (cnt <= 0) continue;
            uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); if (!mag::ptr_like(ea) || ec < 1 || ec > 64) continue;
            for (int e = 0; e < ec; e++) { uint64_t v = 0; int64_t am = 0; if (!mag::rd(ea + 16 * (uint64_t)e, &v, 8) || !mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8) || !mag::ptr_like(v) || am <= 0) continue; int n = (int)((am + 50000) / 100000); if (n <= 0 || strike::is_missile((uintptr_t)v) || strike::is_sam((uintptr_t)v)) continue;
                auto it = pcache.find((uintptr_t)v); if (it == pcache.end()) { Plane pl; if (!plane_of((uintptr_t)v, pl)) pl.variant = 0; it = pcache.emplace((uintptr_t)v, pl).first; } const Plane &pl = it->second; if (!pl.variant) continue;
                bool any = false; for (int f = 0; f < NFAM; f++) if (pl.cap[f] > 0) any = true; if (!any) continue;
                BaseRow &b = by[base]; if (!b.base) { b.base = base; uint64_t st = 0; mag::rd(base + 0x68, &st, 8); b.land = st != 0; }
                WingRow w; w.wp = wp; w.count = n; w.plane = pl; w.in_game_list = elig.count(wp) > 0; for (int f = 0; f < NFAM; f++) { w.cap[f] = pl.cap[f] * n; b.cap[f] += w.cap[f]; } b.aircraft += n; b.wings.push_back(w); } } }
    for (auto &kv : by) { BaseRow &b = kv.second; mag::Ship s; s.base = b.base; s.land = b.land; s.fleet = 0;
        if (names) { if (b.land) { s.ship = b.base; b.name = strike::land_name(b.base); } else { s.ship = mag::ship_of_base(b.base); b.ship = s.ship; b.name = s.ship ? mag::ship_name(s.ship) : std::string("Carrier"); } b.loc = strike::base_loc(s); }
        else if (!b.land) b.ship = mag::ship_of_base(b.base); double d = 0; if (target && strike::dist_from_base(b.base, target, &d) && strike::g_k > 0) { b.dist_known = true; b.dist_km = d / strike::g_k; } out.push_back(b); }
    std::sort(out.begin(), out.end(), [](const BaseRow &a, const BaseRow &b) { if (a.dist_known != b.dist_known) return a.dist_known; return a.dist_km < b.dist_km; });
    if (planes) *planes = pcache;
}

static inline void bases_of_player(uintptr_t target, uintptr_t mgr, std::vector<BaseRow> &out, std::map<uintptr_t, Plane> *planes = nullptr) { bases_of_tag(mk::player_country(), target, mgr, out, planes, true); }

// Missiles in the country stockpile: entries {variant*, amount x1e5} of the equipment map at (country+0xd10)->+0x200 (+0x20 data, +0x2c count). Only attack missiles (guided, hypersonic, ballistic).
struct StockMissile { uintptr_t variant = 0; std::string name; int family = 0; long amount = 0; double range_km = 0; };
static inline void stock_missiles_of(int pc, std::vector<StockMissile> &out) {
    out.clear(); if (pc <= 0) return; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + mk_slide()))(&pc); if (!cp) return;
    uint64_t E = 0, sa = 0; int sn = 0; if (!mag::rd((uintptr_t)cp + 0xd10, &E, 8) || !mag::ptr_like(E) || !mag::rd(E + 0x200 + 0x20, &sa, 8) || !mag::rd(E + 0x200 + 0x2c, &sn, 4) || !mag::ptr_like(sa) || sn < 1 || sn > 6000) return;
    for (int e = 0; e < sn; e++) { uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || !mag::ptr_like(ent[0])) continue; int f = family_of_missile((uintptr_t)ent[0]); long n = (long)(((int64_t)ent[1] + 50000) / 100000); if (f < 0 || n <= 0) continue;
        StockMissile m; m.variant = (uintptr_t)ent[0]; m.name = mag::variant_name(m.variant); m.family = f; m.amount = n; m.range_km = strike::st(m.variant, strike::S_RANGE); out.push_back(m); }
}

static inline void stock_missiles(std::vector<StockMissile> &out) { stock_missiles_of(mk::player_country(), out); }

// How many missiles of one stocked variant a base can launch at the target: the sum over its wings that reach (radius of their aircraft) of the wing capacity for the family; stock is not applied here.
static inline int base_capacity_for(const BaseRow &b, const StockMissile &m, double *min_p = nullptr) {
    int total = 0; double best = 1e18; if (!b.dist_known) return 0;
    for (auto &w : b.wings) { double p = 0; if (w.cap[m.family] <= 0 || !reaches(w.plane.radius_km, m.range_km, b.dist_km, &p)) continue; total += w.cap[m.family]; if (p < best) best = p; }
    if (min_p) *min_p = total ? best : 0; return total;
}
// ---- raid unit reference of a wing (Phase 2) ----
// A CAirWing keeps its own reference key {u32 type (69), u32 id} at wing+24; FUN_10280ef30(key) resolves to wing+0x10 (confirmed on 40 of 40 wings, 2026-11-27). The unit ref of a raid is 16 bytes: {division key (0,0), wing key}.
static inline bool wing_unit_ref(uintptr_t wp, uint32_t out[4]) {
    uint32_t k[2] = {0, 0}; if (!mag::ptr_like(wp) || !mag::rd(wp + 24, k, 8) || k[0] != 69) return false; uintptr_t o = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(k); if (o != wp + 0x10) return false;
    out[0] = out[1] = 0; out[2] = k[0]; out[3] = k[1]; return true;
}
// strike::g_k (internal range units per km) from the game's own range of eligible aircraft wings that hold a single variant: FUN_101551dd0(unit, country, type) / stat slot 43. Only with an open raid (mgr step 1, valid type): game functions with an idle manager crash.
static inline bool calibrate_k_from_planes(uintptr_t mgr, uintptr_t type) {
    int step = -1; if (!mgr || !type || !mag::rd(mgr + 0x48, &step, 4) || step != 1) return false; uintptr_t sl = mk_slide(); int pc = mk::player_country(); void *cp = pc > 0 ? ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc) : nullptr; if (!cp) return false;
    uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); std::vector<double> ks;
    for (int i = 0; i < un && i < 400 && mag::ptr_like(ua) && ks.size() < 8; i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue; uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; if (!mag::ptr_like(wp)) continue;
        uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); uintptr_t only = 0; int nv = 0; for (int e = 0; e < ec && e < 64 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(v) && am > 0) { only = (uintptr_t)v; nv++; } }
        if (nv != 1) continue; double km = strike::st(only, strike::S_RANGE); if (km <= 0) continue; strike::R16 r = ((strike::R16 (*)(uint32_t *, void *, uint64_t))(uintptr_t)(0x101551dd0 + sl))(u, cp, type); if (!(r.b & 0xff) || (int64_t)r.a <= 0) continue; ks.push_back((double)(int64_t)r.a / km); }
    if (ks.empty()) return false; std::sort(ks.begin(), ks.end()); strike::g_k = ks[ks.size() / 2]; return true;
}
}  // namespace air
