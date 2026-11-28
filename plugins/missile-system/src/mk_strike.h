// Strength and range of a missile salvo (used by the raid panel in mk_raidui.h and by the raid hooks in mk_raids.h).
//   * Strength: every missile counts as (its attack stat / REF_ATTACK) reference missiles. The stat depends on the target of the raid type: ground attack (slot 51) for military targets, strategic bombing (slot 47,
//     the "air bombing" stat of the equipment) for economic ones. The salvo ratio of the success chance is (sum of strengths) / (required missiles).
//   * Range: a missile whose range does not reach the target from its ship is not offered in the panel and is taken out of a raid at launch. The game compares the distance of FUN_10153ec40(source, target) with the
//     range of the raid unit FUN_101551dd0(unit, country, raidType); both are in the same internal unit, so the unit of a missile range (km, slot 43) is calibrated against units whose wing holds one variant (g_k).
// Variant stat slots (variant+0x108+8*slot, x1e5): 43 range, 46 agility, 47 air bombing, 49 naval strike attack, 50 naval strike targetting, 51 ground attack, 59 speed, 62 reliability, 74 cost.
#pragma once
#include "mk_magazine.h"
#include <cmath>
#include "nf_balance.h"
#include <set>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

namespace strike {
static const int S_RANGE = 43, S_AIRATK = 45, S_AGI = 46, S_STRAT = 47, S_NAVAL = 49, S_TGT = 50, S_GROUND = 51, S_SPEED = 59, S_REL = 62;
// Tunable references (documented in docs/missile-raids.md).
// The numbers below are the DEFAULTS; plugins/missile-system/data/balance.json (sections strike and ai_wings, docs/balance-data.md) overrides them, see tune().
static void tune();
static double REF_ATTACK = 30.0;     // attack stat of a "reference missile": strength 1.0
static double REF_SPEED = 5000.0;    // km/h: a faster salvo is stronger against the defences: strength x (1 + 0.25 * (speed / REF_SPEED - 1)), between 0.75 and 1.5 (see speed_bonus)
static double SPEED_SLOPE = 0.25, SPEED_MIN = 0.75, SPEED_MAX = 1.5;
static inline double speed_bonus(double kmh) { tune(); double f = 1.0 + SPEED_SLOPE * (kmh / REF_SPEED - 1.0); return f < SPEED_MIN ? SPEED_MIN : f > SPEED_MAX ? SPEED_MAX : f; }
static double DISASTER_FULL_RATIO = 2.0;   // salvo ratio at which a salvo raid has no disaster (critical failure) chance left; between 1 and this value the chance fades out linearly (balance.json strike.disaster_full_ratio)
static double OVER_RATIO_MAX = 50.0, OVER_BONUS = 0.75;   // beyond FULL_RATIO the salvo term keeps growing, on a logarithmic scale, up to OVER_BONUS extra "full bonuses" at OVER_RATIO_MAX (0 = the old cap)
static double FULL_RATIO = 2.0;      // salvo ratio at which the salvo term of the success chance reaches its full bonus

static inline int64_t raw(uintptr_t v, int slot) { int64_t x = 0; mag::rd(v + 0x108 + 8 * (uintptr_t)slot, &x, 8); return x; }
static inline double st(uintptr_t v, int slot) { return (double)raw(v, slot) / 1e5; }

// Name of a raid type ("mk_ship_strike_<building>"): found by scanning the type object for a std::string with that prefix (cached).
static std::map<uintptr_t, std::string> g_type_names;
static inline std::string type_name(uintptr_t type) {   // the type object keeps a token id at +8; FUN_102c02710(id) returns the std::string of the token (the same lookup FUN_10151f600 uses to build "raid_type_<name>")
    auto it = g_type_names.find(type); if (it != g_type_names.end()) return it->second; std::string found; int id = 0;
    if (mag::rd(type + 8, &id, 4) && id > 0) { uintptr_t sp = ((uintptr_t(*)(int))(uintptr_t)(0x102c02710 + mk_slide()))(id); if (mag::ptr_like(sp)) found = mag::read_std_string(sp); }
    g_type_names[type] = found; static int lg = 20; if (lg-- > 0) mk_log("P57 raid type %p is '%s'", (void *)type, found.c_str()); return found;
}
// Damage: "hits per level" = how many reference hits (payload) take one level off the building of this raid type, before the result multiplier of the raid script (limited 1, success 2, critical 3).
// Small = soft target (destroyed easily) ; large = hard, large or quickly repaired targets. Estimates from the typical effect of cruise missiles (see docs/missile-raids.md); edit and rebuild to tune.
struct HitsPerLevel { const char *name; double hits; };
static const HitsPerLevel DEF_HITS_PER_LEVEL[] = {
    {"radar_station", 4}, {"anti_air_building", 6}, {"fuel_silo", 5}, {"internet_station", 8}, {"rocket_site", 8}, {"fossil_powerplant", 10}, {"naval_headquarters", 15}, {"supply_node", 15},
    {"air_base", 20}, {"naval_base", 25}, {"rail_way", 30}, {"arms_factory", 35}, {"dockyard", 35}, {"industrial_complex", 40}, {"infrastructure", 40}, {"coastal_bunker", 80}, {"enrichment_facility", 120}};
static std::map<std::string, double> g_hits; static std::vector<std::string> g_eco; static double HITS_DEFAULT = 25.0; static int MAX_LEVELS = 12;   // runtime tables (filled by tune())
static int AI_CELLS_PER_WING = 4, AI_MAX_WINGS = 6, AI_WINGS_PER_STEP = 2, AI_NUC_EVERY = 3, AI_NUC_MIN_CELLS = 8;   // wings the AI gives to its launcher ships (mk_aiwings.h)
static inline double hits_per_level(uintptr_t type);
// Attack stat used for the strength of the salvo of this raid type: economic targets use strategic bombing, military ones ground attack.
static inline int primary_slot(uintptr_t type) {
    tune(); std::string n = type_name(type); for (auto &e : g_eco) if (n.find(e) != std::string::npos) return S_STRAT; return S_GROUND;
}
static inline double hits_per_level(uintptr_t type) {
    tune(); std::string n = type_name(type); size_t p = n.find("mk_ship_strike_"); if (p == std::string::npos) return HITS_DEFAULT; n = n.substr(p + 15);
    auto it = g_hits.find(n); return it != g_hits.end() ? it->second : HITS_DEFAULT;
}
// Building levels taken by a payload before the result multiplier (rounded, 0 when the salvo is too small for this target).
static inline int damage_levels(uintptr_t type, double payload) { int l = (int)std::floor(payload / hits_per_level(type) + 0.5); return l < 0 ? 0 : l > MAX_LEVELS ? MAX_LEVELS : l; }
static inline double power(uintptr_t equip, int slot) { tune(); double p = st(equip, slot) / REF_ATTACK; return p < 0 ? 0 : p; }

struct Totals { double n = 0; double power = 0, agi = 0, rel = 0, speed = 0; };   // sums are means weighted by the number of missiles (agi, rel in the raw x1e5 units, speed in km/h), power in reference missiles
static inline void add(Totals &t, uintptr_t equip, double n, int slot) {
    if (n <= 0 || !equip) return; double old = t.n, nn = n; t.power += n * power(equip, slot);
    t.agi = (t.agi * old + (double)raw(equip, S_AGI) * nn) / (old + nn); t.rel = (t.rel * old + (double)raw(equip, S_REL) * nn) / (old + nn); t.speed = (t.speed * old + st(equip, S_SPEED) * nn) / (old + nn); t.n += n;
}

// ---- range ----
struct R16 { uint64_t a, b; };
static double g_k = 0;   // internal range units per km, 0 = not calibrated yet (then nothing is filtered)
static std::set<uintptr_t> g_land_bases;   // base pointers of the land launchers seen (their "ship" key is the base itself, not a ship object)
static inline bool dist_to(uintptr_t ship, uintptr_t target, double *d) {
    uint64_t base = 0; if (g_land_bases.count(ship)) base = ship; else if (!mag::rd(ship + 0x6f8, &base, 8) || !mag::ptr_like(base)) return false; uintptr_t sl = mk_slide();
    uint32_t src[24]; memset(src, 0, sizeof src); ((void (*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153dbe0 + sl))(src, (uintptr_t)base);
    R16 r = ((R16(*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153ec40 + sl))(src, target); if (!(r.b & 0xff)) return false; *d = (double)(int64_t)r.a; return true;
}
static inline bool in_range(uintptr_t equip, bool have_dist, double dist) { if (!have_dist || g_k <= 0) return true; return st(equip, S_RANGE) * g_k + 1.0 >= dist; }

// Calibrates g_k from the eligible units of the raid manager (unit array mgr+0xc8) whose wing holds a single variant: the range the game uses for the unit divided by the range stat of that variant.
static inline void calibrate(uintptr_t mgr, uintptr_t type, const std::vector<mag::Ship> &ships) {
    int pc = mk::player_country(); if (pc <= 0 || !type) return; uintptr_t sl = mk_slide(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); if (!cp) return;
    std::map<uintptr_t, std::vector<uintptr_t>> by_wing; for (auto &s : ships) for (auto &w : s.wings) if (w.count > 0) by_wing[w.wp].push_back(w.equip);
    uint64_t uarr = 0; int un = 0; mag::rd(mgr + 0xc8, &uarr, 8); mag::rd(mgr + 0xd4, &un, 4); std::vector<double> ks; unsigned long long ex = 0; double exkm = 0;
    for (int i = 0; i < un && i < 400 && mag::ptr_like(uarr) && ks.size() < 8; i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue;
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; auto it = by_wing.find(wp); if (it == by_wing.end() || it->second.size() != 1) continue;
        double km = st(it->second[0], S_RANGE); if (km <= 0) continue; R16 r = ((R16(*)(uint32_t *, void *, uint64_t))(uintptr_t)(0x101551dd0 + sl))(u, cp, type); if (!(r.b & 0xff) || (int64_t)r.a <= 0) continue;
        ks.push_back((double)(int64_t)r.a / km); ex = r.a; exkm = km; }
    if (ks.empty()) { static int nl = 4; if (nl-- > 0) mk_log("P57 range calibration: no eligible wing with a single variant (k stays %g)", g_k); return; }
    std::sort(ks.begin(), ks.end()); double k = ks[ks.size() / 2]; if (g_k != k) { g_k = k; static int ll = 8; if (ll-- > 0) mk_log("P57 range calibration: k = %g internal units per km (%zu wing(s); e.g. unit range %llu for a %.0f km missile)", k, ks.size(), ex, exkm); }
}
// ---- defence: SAM missiles of the target's country (player or AI) ----
// SAM missiles are air wings (equipment archetype sam_missile_equipment_N, amount per variant in the wing like the missiles of a ship) on land bases and on ships. Every SAM wing of the target's country whose base is within the
// range of its own variant of the target takes part, each variant with its own stats (slot 45 air attack, 46 agility, 59 speed, 62 reliability, 43 range). A SAM missile is used once: it is removed from its wing when the salvo is launched.
static double DEF_EVASION_K = 10.0, DEF_DIST_PENALTY = 0.3, DEF_MIN_TIME = 0.1, DEF_MAX_SHOT_P = 0.95;
static double SHOTS_MAX = 4.0;       // doctrine: with enough SAMs the defence fires up to this many per incoming missile (all consumed); fewer SAMs than missiles = one shot each at part of them
static inline double payload_weight(uintptr_t equip, int slot) { tune(); double w = st(equip, slot) / REF_ATTACK; return w <= 0 ? 0.0 : std::sqrt(w); }   // damage weight of a missile that gets through (square root: diminishing returns)   // weight of the evasion of the missile (agility x speed) against the air attack of the SAM in the interception chance (tunable)
static inline std::string vkey(uintptr_t v) { uint64_t arch = 0, sp = 0; char key[64] = {0}; if (mag::rd(v + 0x3e0, &arch, 8) && mag::ptr_like(arch) && mag::rd(arch + 0x20, &sp, 8) && mag::ptr_like(sp)) mag::rd(sp, key, 63); return key; }
static inline bool is_sam(uintptr_t v) { return vkey(v).compare(0, 11, "sam_missile") == 0; }
static inline bool is_missile(uintptr_t v) { std::string k = vkey(v); return k.compare(0, 6, "guided") == 0 || k.compare(0, 10, "hypersonic") == 0 || k.compare(0, 9, "ballistic") == 0; }
struct Def { uintptr_t base = 0, wp = 0, equip = 0; int count = 0; double dist = 0; bool known = false; bool reuse = false; double boost = 1.0; };   // boost: multiplies the chance per shot (radar of the target state)   // reuse: interceptor aircraft (not used up, ENGAGEMENTS per aircraft per salvo)
static double RADAR_BONUS = 0.25;   // extra chance per shot of the defenders when the target state has a radar (balance.json strike.defence.radar_bonus)
static double INTEL_MIN = 20.0, INTEL_FULL = 100.0, INTEL_MAX_ERR = 0.6;   // what the panel SHOWS about the defences: unknown below INTEL_MIN, exact at INTEL_FULL, in between a stable error of up to INTEL_MAX_ERR x (1 - reliability) (balance.json strike.intel_display); never used in a calculation
static double ENGAGEMENTS = 2.0;   // missiles one interceptor aircraft can engage in a salvo (the aircraft is not lost)   // dist: internal units from the base to the target
static inline bool dist_from_base(uintptr_t base, uintptr_t target, double *d) {
    uintptr_t sl = mk_slide(); uint32_t src[24]; memset(src, 0, sizeof src); ((void (*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153dbe0 + sl))(src, base);
    R16 r = ((R16(*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153ec40 + sl))(src, target); if (!(r.b & 0xff)) return false; *d = (double)(int64_t)r.a; return true;
}
// Owner of the target of a raid (target = the 5 words at raid+0x98 or mgr+0x58): the province of the target (FUN_101547630) holds the owner tag at +0x188.
static inline bool target_owner(uintptr_t target, int *tag) {
    typedef uintptr_t (*pf)(uintptr_t, char); uintptr_t prov = ((pf)(uintptr_t)(0x101547630 + mk_slide()))(target, 1); int t = 0; if (!mag::ptr_like(prov) || !mag::rd(prov + 0x188, &t, 4) || t <= 0 || t > 100000) return false; *tag = t; return true;
}
// What the game knows about the target (same calls as NRaids::CRaidSuccessChanceStandardModifier vfn10 0x101532a40, Confirmed with dev/inject/targetintel.cc: intel 39.94 = "Target Information 39").
// radar: the country that owns the target holds the target state in the set at country+0xe90 (FUN_10097e070); intel: FUN_101546fd0(target, &actor tag) x 1e5.
static inline bool target_radar(uintptr_t target) {
    int owner = 0; if (!target_owner(target, &owner)) return false; uintptr_t sl = mk_slide(); typedef uintptr_t (*f_state)(uintptr_t); typedef void *(*f_country)(int *); typedef uintptr_t (*f_find)(uintptr_t, uintptr_t);
    uintptr_t st = ((f_state)(uintptr_t)(0x101547540 + sl))(target); if (!mag::ptr_like(st)) return false; int t = owner; void *c = ((f_country)(uintptr_t)(0x101277ac0 + sl))(&t); if (!c) return false;
    return ((f_find)(uintptr_t)(0x10097e070 + sl))((uintptr_t)c + 0xe90, st) != 0;
}
static inline double target_intel(uintptr_t target, int actor) { typedef long (*f_intel)(uintptr_t, int *); int a = actor; return (double)((f_intel)(uintptr_t)(0x101546fd0 + mk_slide()))(target, &a) / 1e5; }
// All SAM wings of a country that reach the target. Returns the number of SAM missiles found in range.
struct EnumInfo { int bases = 0; long sam_all = 0; double nearest_km = -1; int sam_bases = 0; };   // diagnostics of the last enum_sam: bases scanned, SAM missiles anywhere, nearest SAM base (km)
static EnumInfo g_info;
static inline long enum_sam(int tag, uintptr_t target, std::vector<Def> &out) {
    out.clear(); g_info = EnumInfo(); uintptr_t sl = mk_slide(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return 0; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return 0;
    uint64_t arr = 0; int n = 0; if (!mag::rd((uintptr_t)cont + 0x28, &arr, 8) || !mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) || !mag::ptr_like(arr) || n < 0 || n > 20000) return 0; long total = 0;
    for (int i = 0; i < n; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; g_info.bases++;
        std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); bool any = false; for (auto &x : w) if (x.equip && x.count > 0 && is_sam(x.equip)) { any = true; break; } if (!any) continue;
        double d = 0; bool known = dist_from_base((uintptr_t)base, target, &d); g_info.sam_bases++; for (auto &x : w) if (x.equip && x.count > 0 && is_sam(x.equip)) g_info.sam_all += x.count; if (known && g_k > 0) { double km = d / g_k; if (g_info.nearest_km < 0 || km < g_info.nearest_km) g_info.nearest_km = km; }
        for (auto &x : w) { if (!x.equip || x.count <= 0 || !is_sam(x.equip)) continue; if (!known || g_k <= 0 || st(x.equip, S_RANGE) * g_k + 1.0 < d) continue; Def df; df.base = (uintptr_t)base; df.wp = x.wp; df.equip = x.equip; df.count = x.count; df.dist = d; df.known = true; out.push_back(df); total += x.count; } }
    return total;
}
// Interceptor aircraft of a country: the wings of its air container (pools at container+0x58, count +0x64; pool+0x28 wings, count +0x34) whose mission is interception (type 4, FUN_10002c7d0(wing+0x88)).
// An aircraft takes part when the strategic region of its mission (wing+0x88+0x30) is the region of the target (the test of the game's own interception factor: FUN_10129ccd0(FUN_101547540(target))) or when the nearest state
// of that region is within the range of its variant (slot 43) of the target, like the SAMs. A region keeps its states in an array at region+0x60 (count at +0x68); the air distance from a state is the raid distance
// function FUN_10153ec40 with a hand-made source of kind 1 whose province (offset 8) is the first province of the state (`**(state+8)`).
static std::map<uintptr_t, double> g_region_dist;   // region -> internal distance of its nearest state to the current target (cleared per call)
static inline bool region_dist(uintptr_t region, uintptr_t target, double *d) {
    auto it = g_region_dist.find(region); if (it != g_region_dist.end()) { *d = it->second; return it->second >= 0; }
    uint64_t arr = 0; int cnt = 0; double best = -1; if (mag::rd(region + 0x60, &arr, 8) && mag::rd(region + 0x68, &cnt, 4) && mag::ptr_like(arr) && cnt >= 1 && cnt <= 64) {
        uintptr_t sl = mk_slide(); for (int i = 0; i < cnt; i++) { uint64_t st = 0, p1 = 0, prov = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &st, 8) || !mag::ptr_like(st) || !mag::rd(st + 8, &p1, 8) || !mag::ptr_like(p1) || !mag::rd(p1, &prov, 8) || !mag::ptr_like(prov)) continue;
            uint32_t src[24]; memset(src, 0, sizeof src); src[0] = 1; ((uint8_t *)src)[4] = 1; *(uint64_t *)((uint8_t *)src + 8) = prov;
            R16 r = ((R16(*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153ec40 + sl))(src, target); if (!(r.b & 0xff)) continue; double dd = (double)(int64_t)r.a; if (best < 0 || dd < best) best = dd; } }
    g_region_dist[region] = best; if (best < 0) return false; *d = best; return true;
}
static inline long enum_interceptors(int tag, uintptr_t target, std::vector<Def> &out) {
    uintptr_t sl = mk_slide(); typedef uintptr_t (*f1)(uintptr_t); uintptr_t state = ((f1)(uintptr_t)(0x101547540 + sl))(target); if (!mag::ptr_like(state)) return 0; uintptr_t region = ((f1)(uintptr_t)(0x10129ccd0 + sl))(state); if (!mag::ptr_like(region)) return 0;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return 0; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return 0; g_region_dist.clear();
    uint64_t pools = 0; int np = 0; if (!mag::rd((uintptr_t)cont + 0x58, &pools, 8) || !mag::rd((uintptr_t)cont + 0x64, &np, 4) || !mag::ptr_like(pools) || np < 1 || np > 5000) return 0; long total = 0; static int ll = 10;
    for (int i = 0; i < np; i++) { uint64_t pool = 0; if (!mag::rd(pools + 8 * (uint64_t)i, &pool, 8) || !mag::ptr_like(pool)) continue; uint64_t wd = 0; int wn = 0; if (!mag::rd(pool + 0x28, &wd, 8) || !mag::rd(pool + 0x34, &wn, 4) || !mag::ptr_like(wd) || wn < 1 || wn > 5000) continue;
        for (int k = 0; k < wn; k++) { uint64_t wp = 0; int cnt = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8) || !mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue;
            if (((long (*)(uintptr_t))(uintptr_t)(0x10002c7d0 + sl))((uintptr_t)wp + 0x88) != 4) continue; uint64_t reg = 0; if (!mag::rd(wp + 0x88 + 0x30, &reg, 8) || !mag::ptr_like(reg)) continue;
            double dreg = 0; bool same = reg == region; if (!same && (g_k <= 0 || !region_dist((uintptr_t)reg, target, &dreg))) continue;
            uint64_t ea = 0; int ec = 0; if (!mag::rd(wp + 0x1c8 + 0x20, &ea, 8) || !mag::rd(wp + 0x1c8 + 0x2c, &ec, 4) || !mag::ptr_like(ea) || ec < 1 || ec > 64) continue;
            for (int e = 0; e < ec; e++) { uint64_t ep = 0; int64_t am = 0; if (!mag::rd(ea + 16 * (uint64_t)e, &ep, 8) || !mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8) || !mag::ptr_like(ep) || am <= 0) continue; int n = (int)((am + 50000) / 100000); if (n <= 0) continue;
                if (!same && st((uintptr_t)ep, S_RANGE) * g_k + 1.0 < dreg) continue;   // the nearest state of its region is out of the range of this aircraft
                Def df; df.wp = (uintptr_t)wp; df.equip = (uintptr_t)ep; df.count = n; df.known = true; df.reuse = true; df.dist = same ? 0.0 : dreg; out.push_back(df); total += n;
                if (ll-- > 0) mk_log("P58 interceptor: wing %p %d x variant range %.0f km, region %s, nearest state of its region %.0f km from the target", (void *)wp, n, st((uintptr_t)ep, S_RANGE), same ? "is the target region" : "other", same || g_k <= 0 ? 0.0 : dreg / g_k); } } }
    return total;
}
// Ships of a country that carry missile wings (guided / hypersonic / ballistic variants): the launcher ships of that country, found from the bases of its air container (cheap: the ship is only resolved for bases with missiles).
static inline void missile_ships_of(int tag, std::vector<mag::Ship> &out) {
    uintptr_t sl = mk_slide(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t arr = 0; int n = 0; if (!mag::rd((uintptr_t)cont + 0x28, &arr, 8) || !mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) || !mag::ptr_like(arr) || n < 0 || n > 20000) return;
    for (int i = 0; i < n; i++) { uint64_t base = 0, land = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base) || !mag::rd(base + 0x68, &land, 8) || land != 0) continue;
        std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, true); bool any = false; for (auto &x : w) if (x.equip && x.count > 0 && is_missile(x.equip)) { any = true; break; } if (!any) continue;
        uintptr_t ship = mag::ship_of_base((uintptr_t)base); if (!ship) continue; mag::Ship s; s.ship = ship; s.base = (uintptr_t)base; s.fleet = 0; uint64_t fl = 0; if (mag::rd(ship + 0x6f0, &fl, 8)) s.fleet = (uintptr_t)fl; s.name = mag::ship_name(ship); s.wings = w; s.total = 0;
        std::set<uintptr_t> u; for (auto &x : s.wings) { s.total += x.count; u.insert(x.wp); } s.nwings = (int)u.size(); out.push_back(s); }
}
// Localised text of a key (the game formatter FUN_10281c840 builds a std::string into the buffer; keys without text come back unchanged).
static inline std::string loc_text(const char *key) {
    alignas(16) unsigned char buf[64] = {0}; ((void (*)(void *, const char *, uintptr_t, uintptr_t))(uintptr_t)(0x10281c840 + mk_slide()))(buf, key, 0, 0); std::string s;
    if (buf[0] & 1) { uint64_t n = *(uint64_t *)(buf + 8); const char *p = *(const char **)(buf + 16); if (p && n < 120) s.assign(p, n); } else s.assign((const char *)buf + 1, buf[0] >> 1); return s;
}
// A land air base keeps its state at base+0x68; the state id is at state+0x40 and its name is the localisation key STATE_<id> (seen with tools/inject/statename.cc: ids 772 = Maryland).
static inline std::string land_name(uintptr_t base) {
    uint64_t st = 0; int id = 0; if (mag::rd(base + 0x68, &st, 8) && mag::ptr_like(st) && mag::rd(st + 0x40, &id, 4) && id > 0 && id < 100000) { char key[32]; snprintf(key, sizeof key, "STATE_%d", id); std::string n = loc_text(key); if (!n.empty() && n != key) return n + " (land)"; return "State " + std::to_string(id) + " (land)"; }
    return "Land launcher";
}
// Land launchers: land air bases (base+0x68 != 0) that hold missile wings. FUN_1009e8030(base) returns the province of the base; its strategic region is at province+0xc8 (seen with tools/inject/basename.cc).
static inline uintptr_t base_province(uintptr_t base) { typedef uintptr_t (*f1)(uintptr_t); uintptr_t p = ((f1)(uintptr_t)(0x1009e8030 + mk_slide()))(base); return mag::ptr_like(p) ? p : 0; }
static inline uintptr_t base_region(uintptr_t base) { uintptr_t p = base_province(base); uint64_t r = 0; return p && mag::rd(p + 0xc8, &r, 8) && mag::ptr_like(r) ? (uintptr_t)r : 0; }
// Where a launcher is, for the panel: the state of a land base, the strategic region of a ship (localisation key STRATEGICREGION_<index at region+0x58>, seen with tools/inject/shiploc.cc and regloc.cc). Cached per base.
static inline std::string region_name(uintptr_t region) { int idx = -1; if (!region || !mag::rd(region + 0x58, &idx, 4) || idx < 0 || idx > 10000) return ""; char key[40]; snprintf(key, sizeof key, "STRATEGICREGION_%d", idx); std::string n = loc_text(key); return n == key ? std::string() : n; }
static inline std::string base_loc(const mag::Ship &s) {
    static std::map<uintptr_t, std::string> cache; static std::map<uintptr_t, int> cache_region; auto reg = s.land ? (uintptr_t)0 : base_region(s.base); auto it = cache.find(s.base);
    if (it != cache.end() && cache_region[s.base] == (int)(reg & 0x7fffffff)) return it->second; std::string n;
    if (s.land) { n = land_name(s.base); const std::string suf = " (land)"; if (n.size() > suf.size() && n.compare(n.size() - suf.size(), suf.size(), suf) == 0) n.resize(n.size() - suf.size()); }
    else { n = region_name(reg); if (n.empty()) n = "At sea"; }
    cache[s.base] = n; cache_region[s.base] = (int)(reg & 0x7fffffff); return n;
}
static inline void land_launchers_of(int tag, std::vector<mag::Ship> &out) {
    uintptr_t sl = mk_slide(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp);
    uint64_t arr = 0; int n = 0; if (!cont || !mag::rd((uintptr_t)cont + 0x28, &arr, 8) || !mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) || !mag::ptr_like(arr) || n < 0 || n > 20000) return;
    for (int i = 0; i < n; i++) { uint64_t base = 0, land = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base) || !mag::rd(base + 0x68, &land, 8) || land == 0) continue;
        std::vector<mag::Wing> w, mw; mag::base_wings((uintptr_t)base, w, false); for (auto &x : w) if (x.equip && x.count > 0 && is_missile(x.equip)) mw.push_back(x); if (mw.empty()) continue;
        g_land_bases.insert((uintptr_t)base); mag::Ship s; s.ship = (uintptr_t)base; s.base = (uintptr_t)base; s.fleet = 0; s.land = true; s.name = land_name((uintptr_t)base); s.wings = mw; s.total = 0;
        std::set<uintptr_t> u; for (auto &x : s.wings) { s.total += x.count; u.insert(x.wp); } s.nwings = (int)u.size(); out.push_back(s); }
}
// Launchers of the player: ships (all ships with wings, empty ones when include_empty) and land air bases with missile wings.
static inline bool player_launchers(std::vector<mag::Ship> &out, bool include_empty) { bool ok = mag::player_ships(out, include_empty); if (!ok) return false; int pc = mk::player_country(); if (pc > 0) land_launchers_of(pc, out); return true; }
// Radar of the target state: the defenders shoot better (boost of every entry); returns whether there is one.
static inline bool apply_radar(uintptr_t target, std::vector<Def> &defs) { bool r = target_radar(target); double b = r ? 1.0 + RADAR_BONUS : 1.0; for (auto &d : defs) d.boost = b; return r; }
struct Duel { std::vector<std::pair<uintptr_t, double>> surv; std::vector<double> used; double incoming = 0, shots = 0, kills = 0; long sam = 0; };
// Expected result of a salvo (missiles: variant, number) against the SAM wings in range: every SAM missile takes one shot at one incoming missile; chance per shot =
//   reliability x air_attack / (air_attack + K x (agility / 100) x (speed / REF_SPEED)) x time, with time = sqrt(min(1, SAM speed / missile speed)) x (1 - 0.3 x distance / SAM range) (a slower or more distant SAM has less time to reach the missile).
static inline Duel duel(const std::vector<std::pair<uintptr_t, long>> &ms, const std::vector<Def> &defs) {
    tune(); Duel r; double N = 0; for (auto &m : ms) N += (double)m.second; for (auto &m : ms) r.surv.push_back({m.first, (double)m.second}); r.used.assign(defs.size(), 0.0); r.incoming = N;
    auto cap = [](const Def &d) { return d.count * (d.reuse ? ENGAGEMENTS : 1.0); };   // shots a defender entry can fire in the salvo
    double D = 0; long samN = 0; for (auto &d : defs) { D += cap(d); if (!d.reuse) samN += d.count; } r.sam = samN; if (N <= 0 || D <= 0 || g_k <= 0) return r;
    double f = D >= N ? 1.0 : D / N;                        // share of the incoming missiles that can be engaged at all
    double shots_each = D >= N ? std::min(SHOTS_MAX, D / N) : 1.0;   // shots per engaged missile (all of them are used up)
    double S = N * f * shots_each; r.shots = S;
    for (size_t k = 0; k < ms.size(); k++) { uintptr_t e = ms[k].first; double n = (double)ms[k].second, agi = st(e, S_AGI) / 100.0, v = std::max(st(e, S_SPEED), 1.0), ev = DEF_EVASION_K * agi * (v / REF_SPEED), pbar = 0;
        for (auto &d : defs) { double A = std::max(st(d.equip, S_AIRATK), 0.0), rel = std::min(1.0, std::max(0.0, st(d.equip, S_REL))), R = std::max(st(d.equip, S_RANGE), 1.0), dkm = d.dist / g_k, tf = std::sqrt(std::min(1.0, st(d.equip, S_SPEED) / v)) * (1.0 - DEF_DIST_PENALTY * std::min(1.0, dkm / R));
            double p = rel * (A / (A + ev + 1e-9)) * std::max(DEF_MIN_TIME, tf) * d.boost; if (p > DEF_MAX_SHOT_P) p = DEF_MAX_SHOT_P; pbar += cap(d) * p; }
        pbar /= D; double engaged = n * f, kills = engaged * (1.0 - std::pow(1.0 - pbar, shots_each)); r.surv[k].second = n - kills; r.kills += kills; }   // with s shots the chance that the missile is stopped is 1 - (1 - p)^s
    for (size_t j = 0; j < defs.size(); j++) r.used[j] = defs[j].reuse ? 0.0 : defs[j].count * (S / D);   // aircraft are not used up
    return r;
}
// ---- balance file: plugins/missile-system/data/balance.json, sections "strike" and "ai_wings" (docs/balance-data.md). Defaults are the numbers above; a missing key keeps its default. Checked at most every 2 s.
static nf::DataFile g_tdf; static bool g_tune_ready = false;
static void tune() {
    if (!g_tune_ready) { g_hits.clear(); for (auto &h : DEF_HITS_PER_LEVEL) g_hits[h.name] = h.hits; g_eco = {"supply_node", "rail_way", "fossil_powerplant", "industrial_complex", "arms_factory", "dockyard", "infrastructure", "fuel_silo", "internet_station", "enrichment_facility"}; g_tune_ready = true; }
    if (!nf::data_refresh(g_tdf, "missile-system", "balance.json", (void *)&tune)) return;
    int n = 0; if (g_tdf.loaded) {
        if (const nf::json::Value *s = g_tdf.root.get("strike")) {
            auto num = [&](const char *k, double &v) { if (const nf::json::Value *x = s->get(k)) if (x->is_number()) { v = x->nval; n++; } };
            num("ref_attack", REF_ATTACK); num("ref_speed", REF_SPEED); num("full_ratio", FULL_RATIO); num("over_ratio_max", OVER_RATIO_MAX); num("disaster_full_ratio", DISASTER_FULL_RATIO); num("over_bonus", OVER_BONUS);
            if (const nf::json::Value *b = s->get("speed_bonus")) { SPEED_SLOPE = b->get_double("slope", SPEED_SLOPE); SPEED_MIN = b->get_double("min", SPEED_MIN); SPEED_MAX = b->get_double("max", SPEED_MAX); n++; }
            if (const nf::json::Value *iv = s->get("intel_display")) { INTEL_MIN = iv->get_double("min_intel", INTEL_MIN); INTEL_FULL = iv->get_double("full_intel", INTEL_FULL); INTEL_MAX_ERR = iv->get_double("max_error", INTEL_MAX_ERR); n++; }
            if (const nf::json::Value *d = s->get("defence")) { RADAR_BONUS = d->get_double("radar_bonus", RADAR_BONUS); DEF_EVASION_K = d->get_double("evasion_k", DEF_EVASION_K); SHOTS_MAX = d->get_double("shots_max", SHOTS_MAX); ENGAGEMENTS = d->get_double("engagements_per_interceptor", ENGAGEMENTS); DEF_DIST_PENALTY = d->get_double("distance_penalty", DEF_DIST_PENALTY); DEF_MIN_TIME = d->get_double("min_time_factor", DEF_MIN_TIME); DEF_MAX_SHOT_P = d->get_double("max_shot_chance", DEF_MAX_SHOT_P); n++; }
            if (const nf::json::Value *h = s->get("hits_per_level")) { HITS_DEFAULT = h->get_double("default", HITS_DEFAULT); MAX_LEVELS = h->get_int("max_levels", MAX_LEVELS); if (const nf::json::Value *t = h->get("types")) if (t->is_object()) for (auto &kv : t->obj) if (kv.first.size() && kv.first[0] != '_' && kv.second.is_number()) { g_hits[kv.first] = kv.second.nval; n++; } }
            if (const nf::json::Value *e = s->get("economic_targets")) if (e->is_array()) { g_eco.clear(); for (auto &x : e->arr) if (x.is_string()) g_eco.push_back(x.sval); n++; }
        }
        if (const nf::json::Value *a = g_tdf.root.get("ai_wings")) { AI_CELLS_PER_WING = std::max(1, a->get_int("cells_per_wing", AI_CELLS_PER_WING)); AI_MAX_WINGS = a->get_int("max_wings_per_base", AI_MAX_WINGS); AI_WINGS_PER_STEP = std::max(1, a->get_int("wings_per_base_per_step", AI_WINGS_PER_STEP)); AI_NUC_EVERY = std::max(1, a->get_int("nuclear_every_nth_submarine", AI_NUC_EVERY)); AI_NUC_MIN_CELLS = a->get_int("nuclear_min_strike_cells", AI_NUC_MIN_CELLS); n++; }
    }
    if (g_tdf.loaded) mk_log("P70 balance.json (strike, ai_wings) loaded from %s: %d value(s) read", g_tdf.path.c_str(), n); else mk_log("P70 balance.json not used for strike and ai_wings (%s): compiled defaults", g_tdf.error.c_str());
}
}  // namespace strike
