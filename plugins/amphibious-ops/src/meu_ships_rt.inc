// meu_ships_rt.inc: Grupo MEU Phase 5 runtime, included by amphibious_ops.cc after meu_armyui.inc.
// Typed ship slots (troops / aviation / heavy with well deck) from the REAL designs of a task force, the width-based embark solver (meu_ships.h) for the divisions of a MEU group,
// and the ARG reservation of ships by group id. Read-only reports first: nothing here changes the working embark flow (weight model) yet.
// Design layout (design_lift): design = *(*(ship+0x60)) ; hull id string at *(design+0x3e0)+0x10 ; module list at design+0xa8 (16-byte entries, [1] -> module object, id string at +0x10).

#include "meu_ships.h"

namespace amph {
namespace ships_rt {

static meu::ArgReservationMap g_res;

static bool design_modules(uintptr_t D, std::string &hull, std::vector<std::string> &mods) {
    if (!ptr_like(D)) return false;
    uint64_t h = rq(D + 0x3e0); hull = ptr_like(h) ? read_std_string(h + 0x10) : "";
    uint64_t P = rq(D + 0xa8); int cnt = 0; rd(D + 0xb4, &cnt, 4);
    if (cnt < 0 || cnt > 64) cnt = 0;
    for (int e = 0; e < cnt && ptr_like(P); e++) {
        uint64_t kv[2] = {0, 0};
        if (!rd(P + 16 * (uint64_t)e, kv, 16) || !ptr_like(kv[1])) continue;
        mods.push_back(read_std_string(kv[1] + 0x10));
    }
    return !hull.empty();
}

static uint64_t ship_key(uintptr_t ship) {
    uint64_t k = 0; rd(ship + 0x08, &k, 8);   // CShip embeds CId {type 0x33, id} at +0x08 (+0x18 is a secondary vtable)
    if (k) return k;
    int id = 0; rd(ship + 0xc, &id, 4);
    return (uint64_t)id;
}

static std::string ship_name(uintptr_t ship) {
    uint64_t nm = rq(ship + 0x7c8);   // name object (std::string at +0x58, engine-facts.md)
    return ptr_like(nm) ? read_std_string(nm + 0x58) : std::string();
}

static std::vector<uintptr_t> task_force_ships(uintptr_t tf) {
    std::vector<uintptr_t> out; int n = 0; rd(tf + 0x34c, &n, 4); uint64_t arr = rq(tf + 0x340);
    if (n < 1 || n > 512 || !ptr_like(arr)) return out;
    for (int i = 0; i < n; i++) { uint64_t s = rq(arr + 8 * (uint64_t)i); if (ptr_like(s)) out.push_back((uintptr_t)s); }
    return out;
}

static bool capacity_of_ship(uintptr_t ship, const meu::Config &cfg, meu::ShipCapacity &out) {
    uintptr_t D = design_of_ship(ship); std::string hull; std::vector<std::string> mods;
    if (!D || !design_modules(D, hull, mods)) return false;
    out = meu::ShipCapacity{};
    out.ship_key = ship_key(ship); out.task_force_key = amph_key_of(rq(ship + 0x6f0)); out.name = ship_name(ship); out.hull_id = hull; out.module_ids = mods;
    out.slots = meu::compute_ship_slots(cfg, hull, mods);
    auto it = g_res.ship_to_meu.find(out.ship_key); out.reserved_meu_id = it == g_res.ship_to_meu.end() ? 0 : it->second;
    return true;
}

static std::vector<meu::ShipCapacity> task_force_capacity(uintptr_t tf, const meu::Config &cfg) {
    std::vector<meu::ShipCapacity> out;
    for (uintptr_t s : task_force_ships(tf)) { meu::ShipCapacity c; if (capacity_of_ship(s, cfg, c)) out.push_back(std::move(c)); }
    return out;
}

// Typed slots of every player task force that has a ship with an amphibious module (one line per ship).
static std::string ships_report() {
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded) return "meu_config is not loaded";
    std::vector<uintptr_t> tfs; player_tfs(tfs);
    std::string out; int shown = 0;
    for (uintptr_t tf : tfs) {
        auto caps = task_force_capacity(tf, cfg);
        meu::PoolUsage tot; bool any = false;
        std::string lines;
        for (auto &c : caps) {
            if (c.slots.troops + c.slots.aviation + c.slots.raw_heavy <= 0 && !c.slots.has_flight_deck && !c.slots.has_well_deck) continue;
            any = true; tot.troops_cap += c.slots.troops; tot.aviation_cap += c.slots.aviation; tot.heavy_cap += c.slots.heavy;
            tot.has_well_deck |= c.slots.has_well_deck; tot.has_flight_deck |= c.slots.has_flight_deck;
            std::string mods; for (const auto &m : c.module_ids) if (cfg.modules.count(m)) mods += (mods.empty() ? "" : ",") + m;
            char b[400]; snprintf(b, sizeof b, "    ship %llx '%s' hull %s: troops %d aviation %d heavy %d (raw %d)%s%s%s  modules [%s]\n", (unsigned long long)c.ship_key, c.name.c_str(), c.hull_id.c_str(), c.slots.troops, c.slots.aviation, c.slots.heavy, c.slots.raw_heavy, c.slots.has_well_deck ? " well-deck" : "", c.slots.has_vehicle_deck ? " vehicle-deck" : "", c.slots.has_flight_deck ? " flight-deck" : "", mods.c_str());
            lines += b;
        }
        if (!any) continue;
        char h[300]; snprintf(h, sizeof h, "task force %llx '%s': troops %.0f aviation %.0f heavy %.0f%s%s (weight model: %.2f)\n", (unsigned long long)amph_key_of(tf), resolve_fleet_name(tf).c_str(), tot.troops_cap, tot.aviation_cap, tot.heavy_cap, tot.has_well_deck ? " well-deck" : "", tot.has_flight_deck ? " flight-deck" : "", tf_capacity(tf));
        out += h + lines; shown++;
    }
    return shown ? out : "no player task force has an amphibious ship (module from meu_config.json)";
}

// Would the divisions of this MEU group embark on that task force, in this mode (ADMIN 100 %, COMBAT 75 %)? Pure check, nothing is changed.
static std::string embark_check(uint64_t gid, uintptr_t tf, meu::EmbarkMode mode) {
    const meu::Config &cfg = meu_cfg();
    meu::MeuGroup *g = meu::find_group(meu_rt::g_reg, gid);
    if (!g) return "no such MEU group";
    std::vector<meu::DivisionDemand> dem;
    for (const auto &m : g->members) {
        meu::DivisionDemand d; d.unit_key = m.unit_key; d.role = m.assigned_slot_role; d.combat_width = m.combat_width; d.transport_weight = m.transport_weight;
        d.amphibious_capable = m.amphibious_capable; d.within_width_cap = m.embarkable_assault; dem.push_back(d);
    }
    auto ships = task_force_capacity(tf, cfg);
    meu::EmbarkSolution sol = meu::solve_embark(cfg, gid, mode, dem, ships, g_res);
    char b[400]; snprintf(b, sizeof b, "group %llu on task force %llx (%s): %s; troops %.1f/%.1f aviation %.1f/%.1f heavy %.1f/%.1f%s%s\n", (unsigned long long)gid, (unsigned long long)amph_key_of(tf), mode == meu::EmbarkMode::COMBAT ? "combat 75%" : "admin 100%", sol.ok ? "FITS" : "DOES NOT FIT",
        sol.totals.troops_used, sol.totals.troops_cap, sol.totals.aviation_used, sol.totals.aviation_cap, sol.totals.heavy_used, sol.totals.heavy_cap, sol.ok ? "" : " - ", sol.ok ? "" : sol.failure_reason.c_str());
    std::string out = b;
    for (const auto &a : sol.assignments) { char l[200]; snprintf(l, sizeof l, "    division %llx -> ship %llx pool %s need %.1f\n", (unsigned long long)a.unit_key, (unsigned long long)a.ship_key, a.pool == meu::SlotPool::HEAVY ? "heavy" : (a.pool == meu::SlotPool::AVIATION ? "aviation" : "troops"), a.cost); out += l; }
    return out;
}

static uintptr_t first_amphibious_tf() {
    std::vector<uintptr_t> tfs; player_tfs(tfs); const meu::Config &cfg = meu_cfg();
    for (uintptr_t tf : tfs) for (auto &c : task_force_capacity(tf, cfg)) if (c.slots.troops > 0 || c.slots.aviation > 0 || c.slots.raw_heavy > 0) return tf;
    return 0;
}

// Reserve the ships of a task force for a group (ARG) or release them. A ship reserved for another group is refused.
static std::string reserve(uint64_t gid, uintptr_t tf, bool on) {
    meu::MeuGroup *g = meu::find_group(meu_rt::g_reg, gid);
    if (!g) return "no such MEU group";
    if (!on) { meu::release_meu_reservations(g_res, gid); g->ship_keys.clear(); meu_rt::groups_save(); return "reservations of group " + std::to_string((unsigned long long)gid) + " released"; }
    int ok = 0, no = 0; g->ship_keys.clear();
    for (uintptr_t s : task_force_ships(tf)) {
        meu::ShipCapacity c; if (!capacity_of_ship(s, meu_cfg(), c) || (c.slots.troops + c.slots.aviation + c.slots.raw_heavy) <= 0) continue;
        if (meu::reserve_ship(g_res, c.ship_key, gid)) { g->ship_keys.push_back(c.ship_key); ok++; } else no++;
    }
    g->task_force_key = amph_key_of(tf);
    meu_rt::groups_save();
    return std::to_string(ok) + " ship(s) reserved for group " + std::to_string((unsigned long long)gid) + (no ? ", " + std::to_string(no) + " already reserved for another group" : "");
}

// At load: rebuild the reservations from the saved groups.
static void rebuild_reservations() {
    g_res = meu::ArgReservationMap{};
    for (auto &kv : meu_rt::g_reg.groups) for (uint64_t sk : kv.second.ship_keys) meu::reserve_ship(g_res, sk, kv.first);
}

// Unlock the extra amphibious deck module techs immediately on load (even when paused on an older save) once the player has the naval prerequisites.
static void sync_deck_techs() {
    uintptr_t c = player_country_obj();
    if (!ptr_like(c)) return;
    uintptr_t sl = mk_slide();
    uintptr_t tm = ((uintptr_t (*)(uintptr_t))(0x10122f6d0ULL + sl))(c);
    if (!ptr_like(tm)) return;
    uintptr_t arr = 0; int cnt = 0;
    if (!rd(tm + 0x88, &arr, 8) || !rd(tm + 0x94, &cnt, 4) || !ptr_like(arr) || cnt < 1 || cnt > 4096) return;
    bool has_cv_eng = false, has_heli2 = false;
    uintptr_t dock_st = 0, assault_st = 0; int dock_status = -1, assault_status = -1;
    for (int i = 0; i < cnt; i++) {
        uintptr_t st = rq(arr + 8ULL * i); if (!ptr_like(st)) continue;
        int status = 0; if (!rd(st + 0x170, &status, 4)) continue;
        uintptr_t tpl = rq(st + 0x160); if (!ptr_like(tpl)) continue;
        std::string tid = read_std_string(tpl + 0x8);
        if (tid == "aircraft_carrier_engineering" && status == 4) has_cv_eng = true;
        else if (tid == "aircraft_heli_engineering_2" && status == 4) has_heli2 = true;
        else if (tid == "mk_amph_dock_deck_tech") { dock_st = st; dock_status = status; }
        else if (tid == "mk_amph_assault_deck_tech") { assault_st = st; assault_status = status; }
    }
    auto unlock_st = [&](uintptr_t st, const char *nm) {
        uintptr_t tpl = rq(st + 0x160); int max_lvl = 1;
        if (ptr_like(tpl)) rd(tpl + 0x39c, &max_lvl, 4);
        if (max_lvl < 1) max_lvl = 1;
        ((void (*)(uintptr_t, int))(0x1017a86b0ULL + sl))(st, max_lvl);
        ((void (*)(uintptr_t, uintptr_t, char))(0x1017af700ULL + sl))(tm, st, 0);
        int after = 0; rd(st + 0x170, &after, 4);
        mk_log("[amph] unlocked %s (status=%d)", nm, after);
    };
    if (has_cv_eng && dock_st && dock_status != 4) unlock_st(dock_st, "mk_amph_dock_deck_tech");
    if (has_cv_eng && has_heli2 && assault_st && assault_status != 4) unlock_st(assault_st, "mk_amph_assault_deck_tech");
}

static void release_group(uint64_t gid) { meu::release_meu_reservations(g_res, gid); }   // used by disband (declared at the top of amphibious_ops.cc)

static bool ship_is_amph(const meu::ShipCapacity &c) { return c.slots.troops + c.slots.aviation + c.slots.raw_heavy > 0 || c.slots.has_flight_deck || c.slots.has_well_deck; }

// ---- Expeditionary Unit effects of a division: the group it belongs to, the support ships of the task force carrying it (config "effects"), cached per game hour.
static std::string ship_hull_id(uintptr_t ship) {
    uintptr_t D = design_of_ship(ship); if (!D) return "";
    uint64_t h = rq(D + 0x3e0); return ptr_like(h) ? read_std_string(h + 0x10) : "";
}
static std::vector<std::string> support_hulls_of_tf(uintptr_t tf) {
    std::vector<std::string> out; const meu::Config &cfg = meu_cfg(); if (!cfg.loaded || !ptr_like(tf)) return out;
    for (uintptr_t s : task_force_ships(tf)) { std::string h = ship_hull_id(s); if (h.empty()) continue;
        for (const auto &sr : cfg.effects.support) if (h.rfind(sr.prefix, 0) == 0) { out.push_back(h); break; } }
    return out;
}
static uintptr_t tf_of_unit(uintptr_t unit) { for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][1] == unit) return (uintptr_t)mk_amph_bound[i][2]; return 0; }
static uintptr_t tf_of_group(const meu::MeuGroup &g) {   // the task force carrying any member of the group (0 when nobody is embarked)
    for (const auto &m : g.members) for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][6] == m.unit_key) return (uintptr_t)mk_amph_bound[i][2];
    return 0;
}
static std::map<uint64_t, double> member_strength(const meu::MeuGroup &g) {
    std::map<uint64_t, double> out;
    for (const auto &m : g.members) { uintptr_t u = amph_resolve(m.unit_key); if (ptr_like(u)) out[m.unit_key] = chip_ratio(u, 0x168); }
    return out;
}
static meu::GroupEffects group_effects(const meu::MeuGroup &g) {
    std::map<uint64_t, double> st = member_strength(g); uintptr_t tf = tf_of_group(g);
    return meu::compute_group_effects(meu_cfg(), g, tf ? support_hulls_of_tf(tf) : std::vector<std::string>(), &st);
}
static std::string group_effects_text(const meu::MeuGroup &g) {
    uintptr_t tf = tf_of_group(g);
    return effui::group_effects_text(g, tf ? support_hulls_of_tf(tf) : std::vector<std::string>());
}
static const meu::GroupEffects *unit_effects(uintptr_t unit) {
    static std::map<uint64_t, std::pair<long, meu::GroupEffects>> cache;
    uint64_t key = amph_key_of(unit); meu::MeuGroup *g = key ? meu::find_group_of_unit(meu_rt::g_reg, key) : nullptr; if (!g) return nullptr;
    long hr = (long)mk::hours(); auto it = cache.find(key);
    if (it != cache.end() && it->second.first == hr) return &it->second.second;
    if (cache.size() > 512) cache.clear();
    auto &e = cache[key]; e.first = hr; e.second = group_effects(*g); return &e.second;
}
static std::map<uint64_t, long> g_landed_hour;   // unit key -> game hour of its landing (starts the landing / beachhead windows); not saved with the game
static void note_landed(uintptr_t unit) { uint64_t k = amph_key_of(unit); if (k) g_landed_hour[k] = (long)mk::hours(); }
// Attack and defence bonus (fractions) of a division in combat from its Expeditionary Unit; false when it belongs to none.
static bool unit_combat_bonus(uintptr_t unit, double &atk, double &def) {
    const meu::GroupEffects *fx = unit_effects(unit); atk = def = 0.0; if (!fx) return false;
    auto it = g_landed_hour.find(amph_key_of(unit)); double since = it == g_landed_hour.end() ? -1.0 : (double)((long)mk::hours() - it->second);
    meu::combat_bonus(meu_cfg(), *fx, since, atk, def); return true;
}
// Land combat (hook amph_combat_side = CLandCombatant slot 23, run every combat tick for both sides after the engine rebuilt the per-unit modifier lists): add the attack / defence bonus of the
// Expeditionary Unit to every division of the side that belongs to one. FUN_101926e30(unit, kind, attack, defence) appends {kind, atk, def} to the unit's list (fixed point x1e5; the engine multiplies or adds
// it into the unit's attack / defence factor). Kind 0x19 has no icon in the combat view (the engine reads the factor, the player sees no row). Nothing persists: the next tick starts again from the engine's list.
static volatile int g_combat_kind = 0x19;
static void combat_side_apply(uintptr_t side) {
    if (meu_rt::g_reg.groups.empty() || !ptr_like(side)) return;
    int active = 0; if (!rd(side + 0x48, &active, 4) || active == 0) return;
    uint64_t data = rq(side + 0x20); int n = 0; rd(side + 0x2c, &n, 4);   // FUN_1000ff750(side) = side+0x20: {element pointer array, capacity, count at +0xc}
    if (!ptr_like(data) || n < 1 || n > 4096) return;
    static int logged = 0; uintptr_t sl = mk_slide();
    for (int i = 0; i < n; i++) {
        uint64_t e = rq(data + 8ULL * i); if (!ptr_like(e)) continue;
        uintptr_t f = vf(e, 0x88); if (!f) continue;
        uintptr_t unit = ((uintptr_t (*)(uintptr_t))f)(e); if (!ptr_like(unit) || unit_type(unit) != 0) continue;
        double a = 0, d = 0; if (!unit_combat_bonus(unit, a, d) || (a == 0.0 && d == 0.0)) continue;
        long la = (long)(a * 100000.0 + (a < 0 ? -0.5 : 0.5)), ld = (long)(d * 100000.0 + (d < 0 ? -0.5 : 0.5));
        ((void (*)(uintptr_t, int, long, long))(0x101926e30ULL + sl))(unit, g_combat_kind, la, ld);
        if (logged < 12) { logged++; mk_log("[amph] combat: division %llx of an Expeditionary Unit gets attack %+.1f%% defence %+.1f%% (kind %d)", (unsigned long long)amph_key_of(unit), a * 100.0, d * 100.0, (int)g_combat_kind); }
    }
}
// ---- Division stats of an Expeditionary Unit (hook amph_stat_eval = FUN_10007a1f0(unit, stat idx, stat block, tooltip*), the per-stat evaluator; FUN_10007ddd0 runs it for idx 0..0x4d and stores the result in the unit stat block that
// combat and movement read). Stat idx (Confirmed: the table of FUN_10144fa00 plus speed = 0x3e and weight = 0x43, the +0x278 / +0x2a0 offsets of docs): 2 breakthrough, 4 soft_attack, 5 hard_attack, 0xb supply_consumption, 0x3e maximum_speed.
// The evaluator can run on worker threads, so the hook only reads a snapshot made by the main-thread poll (stat_snapshot_poll), keyed by the unit pointer.
struct StatBonus { double soft = 0, hard = 0, brk = 0, speed = 0, supply = 0, org = 0; };
static std::mutex g_sb_mu; static std::map<uintptr_t, StatBonus> g_sb; static std::atomic<int> g_sb_n{0};
static void stat_snapshot_poll() {
    static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(10); auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(now - last).count() < 1.0) return; last = now;
    if (meu_rt::prune()) meu_rt::groups_save();   // divisions moved to another army or gone leave their group
    std::map<uintptr_t, StatBonus> n;
    for (const auto &kv : meu_rt::g_reg.groups) {
        meu::GroupEffects fx = group_effects(kv.second);
        StatBonus b; b.soft = fx.value("soft_attack"); b.hard = fx.value("hard_attack"); b.brk = fx.value("breakthrough"); b.speed = fx.value("speed"); b.supply = fx.value("supply_use"); b.org = fx.value("org_recovery");
        for (const auto &m : kv.second.members) { uintptr_t u = amph_resolve(m.unit_key); if (ptr_like(u)) n[u] = b; }
    }
    static size_t logged = 0; if (n.size() != logged) { logged = n.size(); for (const auto &e : n) mk_log("[amph] stats: division %llx gets soft %+.1f%% hard %+.1f%% breakthrough %+.1f%% speed %+.1f%% supply use %+.1f%% org recovery %+.1f%%", (unsigned long long)amph_key_of(e.first), e.second.soft * 100, e.second.hard * 100, e.second.brk * 100, e.second.speed * 100, e.second.supply * 100, e.second.org * 100); }
    std::lock_guard<std::mutex> g(g_sb_mu); g_sb.swap(n); g_sb_n = (int)g_sb.size();
}
// ---- Cohesion tick (model: meu_cohesion.h). Once per game hour (main-thread poll): anchor = the province of the task force carrying the group (any member embarked), else the member with the COMMAND role,
// else the most central member (smallest largest distance to the others). Distance = the largest distance of a member to the anchor. Engine distance: FUN_10127fd80(provA, provB) -> FUN_10080bfd0, map units
// (fixed point x1e5 of map pixels, x wraps at map width = *(DAT_10372c1e8+0x40)); km = units * 40075 / map width (Inferred scale; the first ticks log raw and km values so the thresholds can be checked). The cohesion_gain / cohesion_decay
// effects scale the gain and the loss.
static uint64_t prov_of_unit(uintptr_t u) { uint64_t p = rq(u + 0x1f0); return ptr_like(p) ? p : 0; }
// Province id check against the engine table (world+0x214 = count, ids 1..count-1); a bad id made the engine read entry 0 and return millions of pixels (seen 2026-11-26), so those members are ignored.
static int prov_valid_id(uint64_t p) {
    uintptr_t sl = mk_slide(); uint64_t world = rq(0x10372c1e8ULL + sl); int count = 0, id = 0; if (!ptr_like(p) || !ptr_like(world) || !rd(world + 0x214, &count, 4) || !rd(p + 0x9c, &id, 4)) return 0;
    return (id >= 1 && id < count) ? id : 0;
}
static double prov_dist_km(uint64_t a, uint64_t b, double *raw_out = nullptr) {
    uintptr_t sl = mk_slide(); uint64_t world = rq(0x10372c1e8ULL + sl); int width = 0; if (!ptr_like(world) || !rd(world + 0x40, &width, 4) || width <= 0) return 0.0;
    int ia = prov_valid_id(a), ib = prov_valid_id(b); if (!ia || !ib) return 0.0;
    long raw = ((long (*)(uint64_t, unsigned, unsigned))(0x10080bfd0ULL + sl))(world, (unsigned)ia, (unsigned)ib);
    if (raw_out) *raw_out = (double)raw;
    return (double)raw / 100000.0 * 40075.0 / (double)width;   // the engine returns the distance in fixed point x1e5 (12246 -> 7622 gave raw 3310591 = 33.1 map units = about 235 km)
}
static void cohesion_poll() {
    static long last_hr = -1; static int dirty = 0; static auto last_save = std::chrono::steady_clock::now(); static int logged = 0;
    long hr = (long)mk::hours(); if (last_hr < 0) { last_hr = hr; return; }
    long dh = hr - last_hr; if (dh <= 0) { if (dh < 0) last_hr = hr; goto save; }
    last_hr = hr; if (dh > 72) dh = 72;
    for (auto &kv : meu_rt::g_reg.groups) {
        meu::MeuGroup &g = kv.second; if (g.members.size() < 1) continue;
        std::vector<std::pair<const meu::GroupMember *, uint64_t>> pr;
        for (const auto &m : g.members) { uintptr_t u = amph_resolve(m.unit_key); if (!ptr_like(u)) continue; uint64_t p = prov_of_unit(u); static int pl = 0; if (pl < 12) { pl++; int id = 0; if (ptr_like(p)) rd(p + 0x9c, &id, 4); mk_log("[amph] cohesion: member %llx province object %llx id %d (valid %d)", (unsigned long long)m.unit_key, (unsigned long long)p, id, prov_valid_id(p)); } if (prov_valid_id(p)) pr.push_back({&m, p}); }
        if (pr.empty()) continue;   // no member with a readable position: no tick (never decay on missing data)
        uint64_t anchor = 0; const char *kind = "none";
        uintptr_t tf = tf_of_group(g); if (tf) { uint64_t tp = rq(tf + 0x1f0); if (prov_valid_id(tp)) { anchor = tp; kind = "task force"; } }
        if (!anchor) for (const auto &e : pr) if (e.first->primary_role == meu::Role::COMMAND || e.first->secondary_role == meu::Role::COMMAND) { anchor = e.second; kind = "command"; break; }
        if (!anchor) { double best = 1e18; for (const auto &c : pr) { double far = 0; for (const auto &o : pr) far = std::max(far, prov_dist_km(c.second, o.second)); if (far < best) { best = far; anchor = c.second; } } if (anchor) kind = "central"; }
        double dist = 0, raw = 0, rmax = 0; for (const auto &e : pr) { double d = prov_dist_km(e.second, anchor, &raw); if (d > dist) { dist = d; rmax = raw; } }
        meu::GroupEffects fx = group_effects(g);
        double gm = std::max(0.0, 1.0 + fx.value("cohesion_gain")), dm = std::max(0.0, 1.0 + fx.value("cohesion_decay"));
        double before = g.cohesion; meu::update_cohesion_tick(meu_cfg(), g, dist, (double)dh / 24.0, anchor != 0, gm, dm);
        if (std::fabs(g.cohesion - before) > 1e-9) dirty = 1;
        if (logged < 12) { logged++; mk_log("[amph] cohesion: group %llu anchor %s, farthest member %.0f km (raw %.0f), %ld h: %.2f -> %.2f (gain x%.2f decay x%.2f, away %.0f h)", (unsigned long long)g.id, kind, dist, rmax, dh, before, g.cohesion, gm, dm, g.away_hours); }
    }
save:
    if (dirty && std::chrono::duration<double>(std::chrono::steady_clock::now() - last_save).count() > 10.0) { meu_rt::groups_save(); dirty = 0; last_save = std::chrono::steady_clock::now(); }
}
static double unit_prep_mult(uintptr_t unit) { const meu::GroupEffects *fx = unit_effects(unit); return fx ? std::max(0.25, 1.0 + fx->value("prep_time")) : 1.0; }
static double unit_landing_org_bonus(uintptr_t unit) { const meu::GroupEffects *fx = unit_effects(unit); return fx ? std::max(0.0, fx->value("landing_org")) : 0.0; }

// Hourly organisation step of an embarked division: recovery (repair ships, "embarked_recovery") and attrition once the task force has been at sea longer than the sustainment (base days + "sustain_days").
// Returns true when `hold` (the organisation the plugin keeps the unit at, x1e5) changed. The cost is one map lookup per call; the work is done once per game hour per division.
static bool embarked_hold_step(uintptr_t unit, uint64_t fleet_prov, int64_t &hold, int64_t org) {
    struct S { long last = -1; double sea_hours = 0.0; }; static std::map<uint64_t, S> st;
    uint64_t key = amph_key_of(unit); if (!key) return false; long hr = (long)mk::hours(); S &s = st[key];
    if (s.last < 0) { s.last = hr; return false; }
    long dh = hr - s.last; if (dh <= 0) return false; if (dh > 48) dh = 48; s.last = hr;
    bool at_sea = ptr_like(fleet_prov) && !is_land(fleet_prov); if (at_sea) s.sea_hours += dh; else s.sea_hours = 0.0;
    double r = chip_ratio(unit, 0x188); if (r < 0.001 || org <= 0) return false;
    double maxo = (double)org / r; const meu::Config &cfg = meu_cfg(); const meu::GroupEffects *fx = unit_effects(unit);
    double delta = 0.0;
    if (fx) delta += fx->value("embarked_recovery") * (dh / 24.0) * maxo;
    double sustain = cfg.sea_sustainment_days + (fx ? fx->value("sustain_days") : 0.0);
    if (at_sea && s.sea_hours / 24.0 > sustain) delta -= cfg.sea_attrition_per_day * (dh / 24.0) * maxo;
    if (std::fabs(delta) < 1.0) return false;
    double nh = std::min(maxo, std::max(0.0, (double)hold + delta)); if ((int64_t)nh == hold) return false;
    hold = (int64_t)nh; return true;
}

// Helicopter operator ships have the engine's carrier role (the hull archetype says `type = carrier`, which scripts cannot make conditional), so the air icons (header air button, ship row air button, air strip) are
// hidden for ships whose battery deck has no flight deck (e.g. the Dock Landing Ship). Other hulls are never touched.
static bool ship_air_blocked(uintptr_t ship) {
    const meu::Config &cfg = meu_cfg(); meu::ShipCapacity c;
    if (!cfg.loaded || !ptr_like(ship) || !capacity_of_ship(ship, cfg, c)) return false;
    return c.hull_id.rfind("helicopter_operator", 0) == 0 && !c.slots.has_flight_deck;
}
static bool tf_air_blocked(uintptr_t tf) {
    const meu::Config &cfg = meu_cfg(); if (!cfg.loaded || !ptr_like(tf)) return false;
    bool heli = false;
    for (const auto &c : task_force_capacity(tf, cfg)) { if (c.hull_id.rfind("helicopter_operator", 0) != 0) return false; heli = true; if (c.slots.has_flight_deck) return false; }
    return heli;
}
static void row_hide_air(uintptr_t row, uintptr_t ship) {
    uintptr_t cont = 0; if (!rd(row + 0x38, &cont, 8) || !ptr_like(cont) || !ship_air_blocked(ship)) return;
    for (const char *n : {"plane_icon", "bar_planes"}) { uintptr_t w = nf::shared::find_in(cont, 0xa8, n, 0); if (w) nf::shared::set_visible(w, false); }
    uintptr_t b = nf::shared::find_in(cont, 0x88, "btn_ship_air", 0); if (b) nf::shared::set_visible(b, false);
}
static void tf_hide_air(uintptr_t entry, uintptr_t tf) {
    uintptr_t cont = 0; if (!rd(entry + 0x26f0, &cont, 8) || !ptr_like(cont) || !tf_air_blocked(tf)) return;
    uintptr_t b = nf::shared::find_in(cont, 0x88, "air_base", 0); if (b) nf::shared::set_visible(b, false);
}

static bool has_amphibious_slots(uintptr_t tf) {
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded || !ptr_like(tf)) return false;
    for (const auto &c : task_force_capacity(tf, cfg)) if (ship_is_amph(c)) return true;
    return false;
}

// ---- localisation helpers: every text shown to the player comes from a key of the submod (fallback: English)
struct Col { std::string Y, E, R, G, g; };
static Col cols() { return Col{chip_loc("MK_AMPH_Y"), chip_loc("MK_AMPH_E"), chip_loc("MK_AMPH_R"), chip_loc("MK_AMPH_G"), chip_loc("MK_AMPH_GRAY")}; }
static std::string L(const char *key, const char *fb) { std::string s = chip_loc(key); return s.empty() ? std::string(fb) : s; }
static std::string num(double v) { char b[32]; if (fabs(v - round(v)) < 0.05) snprintf(b, sizeof b, "%.0f", v); else snprintf(b, sizeof b, "%.1f", v); return b; }
static std::string role_name(meu::Role r) { std::string k = std::string("MK_MEU_ROLE_") + meu::role_key(r); return L(k.c_str(), meu::role_key(r)); }

static meu::DivisionDemand demand_from_unit(uintptr_t u, const meu::Config &cfg, int tech, uint64_t &out_gid, std::string &out_name) {
    meu::GroupMember m = meu_rt::member_from_unit(u, cfg, tech);
    meu::MeuGroup *g = meu::find_group_of_unit(meu_rt::g_reg, m.unit_key);
    out_gid = g ? g->id : 0;
    out_name = m.name.empty() ? ("division " + std::to_string((unsigned long long)u)) : m.name;
    meu::Role role = m.primary_role;
    if (role == meu::Role::NONE && g) {
        for (const auto &gm : g->members) if (gm.unit_key == m.unit_key) { role = gm.assigned_slot_role; break; }
    }
    meu::DivisionDemand d;
    d.unit_key = m.unit_key;
    d.role = role;
    d.combat_width = m.combat_width;
    d.transport_weight = m.transport_weight;
    d.amphibious_capable = m.amphibious_capable;
    d.within_width_cap = m.embarkable_assault;
    return d;
}

// The divisions already embarked on a task force (legacy embarkations without a role count as infantry).
struct BoundInfo { std::vector<meu::DivisionDemand> demands; uint64_t gid = 0; bool mixed = false; };
static BoundInfo bound_info(uintptr_t tf, const meu::Config &cfg, int tech) {
    BoundInfo bi;
    for (int i = 0; i < mk_amph_bound_n && i < 256; i++) {
        if (mk_amph_bound[i][2] != tf) continue;
        uintptr_t u = amph_resolve(mk_amph_bound[i][6]);
        if (!ptr_like(u)) u = (uintptr_t)mk_amph_bound[i][1];
        if (!ptr_like(u)) continue;
        uint64_t ugid = 0; std::string nm;
        meu::DivisionDemand d = demand_from_unit(u, cfg, tech, ugid, nm);
        if (d.role == meu::Role::NONE) d.role = meu::Role::INFANTRY;
        if (ugid) { if (bi.gid && bi.gid != ugid) bi.mixed = true; if (!bi.gid) bi.gid = ugid; }
        bi.demands.push_back(d);
    }
    return bi;
}

static std::string fail_reason(meu::EmbarkFail f) {
    switch (f) {
        case meu::EmbarkFail::NO_UNRESERVED: return L("MK_AMPH_ERR_NO_UNRESERVED", "No unreserved amphibious ships available in this task force.");
        case meu::EmbarkFail::NO_WELL_DECK: return L("MK_AMPH_ERR_NO_WELL_DECK", "Armor embarkation requires at least one ship with a Well Deck.");
        case meu::EmbarkFail::NO_VEHICLE_DECK: return L("MK_AMPH_ERR_NO_VEHICLE_DECK", "Armor embarkation requires at least one ship with a Vehicle Deck.");
        case meu::EmbarkFail::NO_FLIGHT_DECK: return L("MK_AMPH_ERR_NO_FLIGHT_DECK", "Aviation embarkation requires at least one ship with a Flight Deck.");
        case meu::EmbarkFail::INSUFF_HEAVY: return L("MK_AMPH_ERR_INSUFF_HEAVY", "Insufficient Armor / Heavy well-deck capacity in this task force.");
        case meu::EmbarkFail::INSUFF_AVIATION: return L("MK_AMPH_ERR_INSUFF_AVIATION", "Insufficient Aviation flight-deck capacity in this task force.");
        case meu::EmbarkFail::INSUFF_RAID: return L("MK_AMPH_ERR_INSUFF_RAID", "Insufficient Troop and Aviation capacity for the Raid force.");
        case meu::EmbarkFail::INSUFF_TROOPS: return L("MK_AMPH_ERR_INSUFF_TROOPS", "Insufficient Troop berth capacity in this task force.");
        case meu::EmbarkFail::NO_ROLE: return L("MK_AMPH_ERR_NO_ROLE", "has no primary Expeditionary Unit role (assign one in the Division Designer).");
        case meu::EmbarkFail::NOT_AMPHIB: return L("MK_AMPH_ERR_NOT_AMPHIB", "is not amphibious-capable (non-amphibious line battalion).");
        case meu::EmbarkFail::OVER_WIDTH: return L("MK_AMPH_ERR_OVER_WIDTH", "exceeds the landing craft assault width limit");
        default: return "";
    }
}

static std::string pools_line(const Col &k, double ut, double ct, double ua, double ca, double uh, double ch) {
    return "  " + L("MK_MEU_TT_POOL_TROOPS", "Troops") + ": " + k.Y + num(ut) + k.E + " / " + num(ct) + "   " +
           L("MK_MEU_TT_POOL_AVIATION", "Aviation") + ": " + k.Y + num(ua) + k.E + " / " + num(ca) + "   " +
           L("MK_MEU_TT_POOL_HEAVY", "Armor / Heavy") + ": " + k.Y + num(uh) + k.E + " / " + num(ch) + "\n";
}
static std::string decks_line(const Col &k, bool well, bool flight) {
    return "  " + L("MK_MEU_TT_DECKS", "Decks") + ": " + (well ? k.G + L("MK_MEU_TT_WELL_DECK", "Well Deck") : k.R + L("MK_MEU_TT_NO_WELL_DECK", "No Well Deck")) + k.E + ", " +
           (flight ? k.G + L("MK_MEU_TT_FLIGHT_DECK", "Flight Deck") : k.R + L("MK_MEU_TT_NO_FLIGHT_DECK", "No Flight Deck")) + k.E + "\n";
}

// Atomic embark validation for the real Embark button: the divisions already embarked on `tf` PLUS `new_units` must fit the task force (combat width split over its ships by primary role).
// On failure nothing embarks and `why` is a formatted, localised explanation.
static bool check_embark_batch(uintptr_t tf, const std::vector<uintptr_t> &new_units, meu::EmbarkMode mode, std::string &why, std::string &summary) {
    const meu::Config &cfg = meu_cfg();
    Col k = cols();
    if (!cfg.loaded) { why = "meu_config is not loaded"; return false; }
    auto ships = task_force_capacity(tf, cfg);
    bool any_amph = false; for (const auto &c : ships) if (ship_is_amph(c)) { any_amph = true; break; }
    if (!any_amph) { why = k.R + L("MK_AMPH_ERR_NO_AMPH_SHIPS", "This task force has no amphibious helicopter-operator ships.") + k.E; return false; }
    int tech = designer::country_amphib_tech_level(cfg, player_country_obj());
    BoundInfo bi = bound_info(tf, cfg, tech);
    std::vector<meu::DivisionDemand> demands = bi.demands;
    uint64_t gid = bi.gid;
    for (uintptr_t u : new_units) {
        uint64_t ugid = 0; std::string nm;
        meu::DivisionDemand d = demand_from_unit(u, cfg, tech, ugid, nm);
        std::string who = k.Y + nm + k.E + " ";
        if (!ugid) { why = k.R + who + L("MK_AMPH_ERR_NO_MEU", "does not belong to an Expeditionary Unit: form one with the Expeditionary Unit button of its army before embarking.") + k.E; return false; }   // owner rule: only members of a MEU group may embark
        if (d.role == meu::Role::NONE) { why = k.R + who + fail_reason(meu::EmbarkFail::NO_ROLE) + k.E; return false; }
        if (ugid) { if (gid && gid != ugid) { why = k.R + L("MK_AMPH_ERR_MIXED_MEU", "Cannot mix divisions from different Expeditionary Units on the same task force.") + k.E; return false; } gid = ugid; }
        if (mode == meu::EmbarkMode::COMBAT) {
            if (!d.amphibious_capable) { why = k.R + who + fail_reason(meu::EmbarkFail::NOT_AMPHIB) + k.E; return false; }
            if (!d.within_width_cap) {
                int wcap = meu::width_cap_for_level(cfg, tech, designer::g_width_delta_override + (int)designer::mk_amph_width_delta);
                why = k.R + who + fail_reason(meu::EmbarkFail::OVER_WIDTH) + k.E + ": " + k.Y + num(d.combat_width) + k.E + " > " + k.Y + std::to_string(wcap) + k.E + "  (" + L("MK_AMPH_ERR_TECH", "Landing craft tech level") + " " + std::to_string(tech) + ")";
                return false;
            }
        }
        demands.push_back(d);
    }
    meu::EmbarkSolution sol = meu::solve_embark(cfg, gid, mode, demands, ships, g_res);
    std::string modelabel = mode == meu::EmbarkMode::COMBAT ? L("MK_MEU_TT_SLOTS_COMBAT", "Assault (75%)") : L("MK_MEU_TT_SLOTS_ADMIN", "Admin (100%)");
    double nt = 0, na = 0, nh = 0;
    for (const auto &d : demands) { double w = meu::division_slot_demand(d, meu::CapacityModel::WIDTH_BASED); if (d.role == meu::Role::ARMOR) nh += w; else if (d.role == meu::Role::AVIATION) na += w; else nt += w; }
    if (!sol.ok) {
        why = k.R + fail_reason(sol.fail) + k.E;
        if (sol.fail >= meu::EmbarkFail::INSUFF_HEAVY || sol.fail == meu::EmbarkFail::NO_UNRESERVED) {
            why += "\n  " + L("MK_AMPH_ERR_NEED", "Required") + ": " + L("MK_MEU_TT_POOL_TROOPS", "Troops") + " " + k.Y + num(nt) + k.E + " | " + L("MK_MEU_TT_POOL_AVIATION", "Aviation") + " " + k.Y + num(na) + k.E + " | " + L("MK_MEU_TT_POOL_HEAVY", "Armor / Heavy") + " " + k.Y + num(nh) + k.E;
            why += "\n  " + L("MK_AMPH_ERR_CAP", "Available") + " (" + modelabel + "): " + L("MK_MEU_TT_POOL_TROOPS", "Troops") + " " + k.Y + num(sol.totals.troops_cap) + k.E + " | " + L("MK_MEU_TT_POOL_AVIATION", "Aviation") + " " + k.Y + num(sol.totals.aviation_cap) + k.E + " | " + L("MK_MEU_TT_POOL_HEAVY", "Armor / Heavy") + " " + k.Y + num(sol.totals.heavy_cap) + k.E;
        }
        return false;
    }
    summary = modelabel + ": " + L("MK_MEU_TT_POOL_TROOPS", "Troops") + " " + num(sol.totals.troops_used) + "/" + num(sol.totals.troops_cap) + ", " + L("MK_MEU_TT_POOL_AVIATION", "Aviation") + " " + num(sol.totals.aviation_used) + "/" + num(sol.totals.aviation_cap) + ", " + L("MK_MEU_TT_POOL_HEAVY", "Armor / Heavy") + " " + num(sol.totals.heavy_used) + "/" + num(sol.totals.heavy_cap);
    return true;
}

static std::string free_slots_summary(uintptr_t tf, meu::EmbarkMode mode) {
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded) return "config not loaded";
    Col k = cols();
    auto ships = task_force_capacity(tf, cfg);
    int tech = designer::country_amphib_tech_level(cfg, player_country_obj());
    BoundInfo bi = bound_info(tf, cfg, tech);
    meu::EmbarkSolution sol = meu::solve_embark(cfg, bi.gid, mode, bi.demands, ships, g_res);
    double pct = (mode == meu::EmbarkMode::COMBAT) ? cfg.combat_capacity_pct : cfg.admin_capacity_pct; if (pct <= 0.0) pct = 1.0;
    double ct = 0, ca = 0, ch = 0;
    for (const auto &s : ships) { if (!meu::is_ship_available(g_res, s.ship_key, bi.gid)) continue; ct += s.slots.troops * pct; ca += s.slots.aviation * pct; ch += s.slots.heavy * pct; }
    return L("MK_MEU_TT_POOL_TROOPS", "Troops") + " " + k.G + num(std::max(0.0, ct - sol.totals.troops_used)) + k.E + " | " + L("MK_MEU_TT_POOL_AVIATION", "Aviation") + " " + k.G + num(std::max(0.0, ca - sol.totals.aviation_used)) + k.E + " | " + L("MK_MEU_TT_POOL_HEAVY", "Armor / Heavy") + " " + k.G + num(std::max(0.0, ch - sol.totals.heavy_used)) + k.E +
           " (" + (mode == meu::EmbarkMode::COMBAT ? L("MK_MEU_TT_SLOTS_COMBAT", "Assault (75%)") : L("MK_MEU_TT_SLOTS_ADMIN", "Admin (100%)")) + ")";
}

// Total MEU capacity of one or more task forces (fleet tooltip, naval counter, task force header icon): slots per pool used / available in both modes, decks, the embarked force and its MEU group.
static std::string tfs_meu_text(const std::vector<uintptr_t> &tfs, bool with_effects) {
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded) return "";
    std::vector<meu::ShipCapacity> ships;
    for (uintptr_t tf : tfs) for (auto &c : task_force_capacity(tf, cfg)) if (ship_is_amph(c)) ships.push_back(std::move(c));
    if (ships.empty()) return "";
    Col k = cols();
    double ct = 0, ca = 0, ch = 0; bool well = false, fl = false;
    for (const auto &s : ships) { ct += s.slots.troops; ca += s.slots.aviation; ch += s.slots.heavy; well |= s.slots.has_well_deck; fl |= s.slots.has_flight_deck; }
    int tech = designer::country_amphib_tech_level(cfg, player_country_obj());
    double ut = 0, ua = 0, uh = 0; size_t nd = 0; uint64_t gid = 0;
    for (uintptr_t tf : tfs) { BoundInfo bi = bound_info(tf, cfg, tech); if (!gid) gid = bi.gid; nd += bi.demands.size();
        for (const auto &d : bi.demands) { double w = meu::division_slot_demand(d, meu::CapacityModel::WIDTH_BASED); if (d.role == meu::Role::ARMOR) uh += w; else if (d.role == meu::Role::AVIATION) ua += w; else ut += w; } }
    double p75 = cfg.combat_capacity_pct > 0 ? cfg.combat_capacity_pct : 0.75, p100 = cfg.admin_capacity_pct > 0 ? cfg.admin_capacity_pct : 1.0;
    std::string o = k.Y + L("MK_MEU_TT_SLOTS_HEADER", "Expeditionary Amphibious Capacity") + k.E + "\n";
    o += "  " + L("MK_MEU_TT_SHIPS", "Amphibious ships") + ": " + k.G + std::to_string(ships.size()) + k.E + "\n";
    o += "  " + k.g + L("MK_MEU_TT_SLOTS_COMBAT", "Assault (75%)") + k.E + "\n  " + pools_line(k, ut, ct * p75, ua, ca * p75, uh, ch * p75).substr(2);
    o += "  " + k.g + L("MK_MEU_TT_SLOTS_ADMIN", "Admin (100%)") + k.E + "\n  " + pools_line(k, ut, ct * p100, ua, ca * p100, uh, ch * p100).substr(2);
    o += decks_line(k, well, fl);
    if (nd > 0) {
        o += "  " + L("MK_MEU_TT_EMBARKED_TITLE", "Embarked Force") + ": " + k.Y + std::to_string(nd) + k.E + " " + L("MK_MEU_TT_DIV_COUNT", "division(s)") + "\n";
        if (meu::MeuGroup *g = meu::find_group(meu_rt::g_reg, gid)) {
            meu::RecipeFit fit = meu::evaluate_group_recipe(cfg, *g);
            o += "  " + L("MK_MEU_TT_GROUP", "Expeditionary Unit") + ": " + k.Y + g->name + k.E + " | " + L("MK_MEU_TT_COHESION", "Cohesion") + " " + k.Y + num(g->cohesion) + "%" + k.E;
            if (fit.recipe_found) o += " | " + (fit.ready ? k.G + L("MK_MEU_TT_READY", "Ready") : k.R + L("MK_MEU_TT_NOT_READY", "Missing roles")) + k.E;
            o += "\n";
            if (with_effects) { std::vector<std::string> hulls; for (uintptr_t tf : tfs) for (const auto &h : support_hulls_of_tf(tf)) hulls.push_back(h); o += "\n" + effui::group_effects_text(*g, hulls); }
        }
    }
    return o;
}

// Per-ship text: its own slots, its decks and what is embarked on it (the task force's embarked divisions are spread over the ships by the same solver the Embark button uses).
static std::string ship_tooltip_text(uintptr_t ship) {
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded || !ptr_like(ship)) return "";
    meu::ShipCapacity me;
    if (!capacity_of_ship(ship, cfg, me) || !ship_is_amph(me)) return "";
    Col k = cols();
    double ut = 0, ua = 0, uh = 0; std::set<uint64_t> units;
    uintptr_t tf = (uintptr_t)rq(ship + 0x6f0);
    if (ptr_like(tf)) {
        int tech = designer::country_amphib_tech_level(cfg, player_country_obj());
        BoundInfo bi = bound_info(tf, cfg, tech);
        if (!bi.demands.empty()) {
            meu::EmbarkSolution sol = meu::solve_embark(cfg, bi.gid, meu::EmbarkMode::ADMIN, bi.demands, task_force_capacity(tf, cfg), g_res);
            if (sol.ok) for (const auto &a : sol.assignments) if (a.ship_key == me.ship_key) {
                if (a.pool == meu::SlotPool::HEAVY) uh += a.cost; else if (a.pool == meu::SlotPool::AVIATION) ua += a.cost; else ut += a.cost; units.insert(a.unit_key); }
        }
    }
    std::string o = "\n" + k.Y + L("MK_MEU_TT_SLOTS_SHIP_HEADER", "Ship Expeditionary Capacity") + k.E + "\n";
    o += pools_line(k, ut, me.slots.troops, ua, me.slots.aviation, uh, me.slots.heavy);
    o += decks_line(k, me.slots.has_well_deck, me.slots.has_flight_deck);
    o += "  " + L("MK_MEU_TT_EMBARKED_ON_SHIP", "Embarked on this ship") + ": " + (units.empty() ? k.g + L("MK_MEU_TT_EMBARKED_NONE", "None") : k.Y + std::to_string(units.size()) + k.E + " " + L("MK_MEU_TT_DIV_COUNT", "division(s)")) + k.E;
    return o;
}

// Tooltip of the embarked-divisions chip on the naval counter: every division with its MEU roles, combat width, strength, organisation and assault status, then the fleet capacity.
static std::string chip_tooltip(const std::vector<uintptr_t> &u) {
    const meu::Config &cfg = meu_cfg();
    Col k = cols();
    int tech = cfg.loaded ? designer::country_amphib_tech_level(cfg, player_country_obj()) : 0;
    std::string t = k.Y + L("MK_MEU_TT_EMBARKED_TITLE", "Embarked Force") + k.E + " (" + std::to_string(u.size()) + " " + L("MK_MEU_TT_DIV_COUNT", "division(s)") + ")";
    double tw = 0; int shown = 0;
    for (uintptr_t d : u) {
        meu::GroupMember m = meu_rt::member_from_unit(d, cfg, tech);
        tw += m.combat_width;
        if (shown >= 10) continue;
        std::string roles = m.primary_role == meu::Role::NONE ? k.R + role_name(meu::Role::NONE) + k.E : role_name(m.primary_role);
        if (m.secondary_role != meu::Role::NONE) roles += " / " + role_name(m.secondary_role);
        std::string status = !m.amphibious_capable ? k.R + L("MK_MEU_TT_ASSAULT_NO", "Not assault capable") : (!m.embarkable_assault ? k.R + L("MK_MEU_TT_OVER_CAP", "Over width cap") : k.G + L("MK_MEU_TT_ASSAULT_OK", "Assault OK"));
        t += "\n  " + std::to_string(shown + 1) + ". " + k.Y + (m.name.empty() ? std::string("?") : m.name) + k.E + " (" + roles + ")";
        t += "\n     " + L("MK_MEU_TT_WIDTH", "Width") + " " + k.Y + num(m.combat_width) + k.E + " | " + L("MK_MEU_TT_STR", "Str") + " " + k.Y + std::to_string((int)(chip_ratio(d, 0x168) * 100.0 + 0.5)) + "%" + k.E + " | " + L("MK_MEU_TT_ORG", "Org") + " " + k.Y + std::to_string((int)(chip_ratio(d, 0x188) * 100.0 + 0.5)) + "%" + k.E + " | " + status + k.E;
        shown++;
    }
    if ((int)u.size() > shown) t += "\n  " + L("MK_MEU_TT_AND_MORE", "... and") + " " + std::to_string((int)u.size() - shown) + " " + L("MK_MEU_TT_MORE_SUFFIX", "more");
    double avs = 0, avo = 0; chip_avg_ratios(u, avs, avo);
    t += "\n--------------\n" + L("MK_MEU_TT_AVG_STR", "Average strength") + ": " + k.Y + std::to_string((int)(avs * 100.0 + 0.5)) + "%" + k.E + "   " + L("MK_MEU_TT_AVG_ORG", "Average organisation") + ": " + k.Y + std::to_string((int)(avo * 100.0 + 0.5)) + "%" + k.E;
    t += "\n" + L("MK_MEU_TT_TOTAL_WIDTH", "Total width") + ": " + k.Y + num(tw) + k.E;
    uintptr_t tf = 0; for (int i = 0; i < mk_amph_bound_n && i < 256 && !u.empty(); i++) if (mk_amph_bound[i][1] == u[0]) { tf = (uintptr_t)mk_amph_bound[i][2]; break; }
    if (tf) { std::string cap = tfs_meu_text({tf}); if (!cap.empty()) t += "\n--------------\n" + cap; }
    if (!u.empty()) { if (meu::MeuGroup *g = meu::find_group_of_unit(meu_rt::g_reg, amph_key_of(u[0]))) t += "\n--------------\n" + group_effects_text(*g); }
    t += "\n" + k.g + L("MK_MEU_TT_CLICK_SELECT", "Click to select all embarked divisions.") + k.E;
    return t;
}

static std::string arg_command(long id, const char *what) {
    uintptr_t tf = first_amphibious_tf(); if (!tf) return "no player task force with an amphibious ship";
    std::string w = what;
    if (w == "reserve") return reserve((uint64_t)id, tf, true);
    if (w == "release") return reserve((uint64_t)id, tf, false);
    return embark_check((uint64_t)id, tf, w == "admin" ? meu::EmbarkMode::ADMIN : meu::EmbarkMode::COMBAT);
}
}  // namespace ships_rt
}  // namespace amph

MK_COMMAND(meu_ships, "mk_meu_ships", "Typed ship slots (troops / aviation / heavy with well deck) of your amphibious task forces, from the real ship designs and meu_config.json.", mk::NoArgs) {
    std::string r = amph::ships_rt::ships_report();
    reply.out[0] = 1;
    ((std::string *)(reply.out + 8))->assign(r);
}
MK_COMMAND(meu_arg, "mk_meu_arg", "mk_meu_arg <group id>: does the MEU group embark on your first amphibious task force in combat mode (75% of the slots)? Report only.", mk::TakesArgs) {
    long id = 0; if (!args.first_int(&id) || id <= 0) { reply.fail("usage: mk_meu_arg <group id> (see mk_meu_list)"); return; }
    std::string r = amph::ships_rt::arg_command(id, "combat"); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_arg_admin, "mk_meu_arg_admin", "mk_meu_arg_admin <group id>: the same check in administrative mode (100% of the slots).", mk::TakesArgs) {
    long id = 0; if (!args.first_int(&id) || id <= 0) { reply.fail("usage: mk_meu_arg_admin <group id>"); return; }
    std::string r = amph::ships_rt::arg_command(id, "admin"); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_arg_reserve, "mk_meu_arg_reserve", "mk_meu_arg_reserve <group id>: reserve the amphibious ships of your first amphibious task force for the MEU group (ARG).", mk::TakesArgs) {
    long id = 0; if (!args.first_int(&id) || id <= 0) { reply.fail("usage: mk_meu_arg_reserve <group id>"); return; }
    std::string r = amph::ships_rt::arg_command(id, "reserve"); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_arg_release, "mk_meu_arg_release", "mk_meu_arg_release <group id>: release the ships reserved for the MEU group.", mk::TakesArgs) {
    long id = 0; if (!args.first_int(&id) || id <= 0) { reply.fail("usage: mk_meu_arg_release <group id>"); return; }
    std::string r = amph::ships_rt::arg_command(id, "release"); reply.say("%s", r.c_str());
}
MK_COMMAND(embark_admin, "mk_embark_admin", "mk_embark_admin [0|1]: toggle or set administrative embark mode (1 = 100% capacity, allows over-width; 0 = combat assault 75%).", mk::TakesArgs) {
    long v = -1;
    if (args.first_int(&v)) mk_amph_embark_admin = (v != 0) ? 1 : 0;
    else mk_amph_embark_admin = mk_amph_embark_admin ? 0 : 1;
    reply.say("embark mode: %s", mk_amph_embark_admin ? "ADMINISTRATIVE (100% slots)" : "COMBAT ASSAULT (75% slots, amphibious + width cap)");
}

// ---- Tooltip hooks (hooks.tsv: amph_tf_tooltip, amph_theater_tf_tooltip)
// CTaskForceViewEntry::vfn0 (0x101e15430) is the tooltip function of the task force header in the fleet screen (naviesview.gui). The MEU information icon `mk_amph_meu_info` registers the entry as its tooltip owner
// (amph_tf_ctor_cb), so hovering it reaches this hook with the icon as `hovered`: the capacity text of the task force replaces the tooltip.
extern "C" {
MK_ORIG(amph_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tip));
MK_HOOK(amph_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tip)) {
    auto it = g_amph_tf_meu_icon.find(entry);
    if (it != g_amph_tf_meu_icon.end() && it->second == hovered && amph::ptr_like(tip)) {
        uintptr_t tf = amph_tf_of_entry(entry);
        std::string body = tf ? amph::ships_rt::tfs_meu_text(std::vector<uintptr_t>(1, tf), true) : std::string();
        if (!body.empty()) { amph::ships_rt::Col k = amph::ships_rt::cols(); *(std::string *)tip = k.Y + amph::ships_rt::L("MK_MEU_TT_SLOTS_HEADER", "Expeditionary Amphibious Capacity") + k.E; *(std::string *)((uint8_t *)tip + 0x18) = body; return 1; }
    }
    return mkhook_orig_amph_tf_tooltip(entry, hovered, tip);
}
// CNavyTheaterTaskForceItem::vfn33 (0x101f50cb0): tooltip of a task force row in the fleet list (name, "Reserve fleet", mission, "Docked in"). The MEU capacity of the task force is added to the body (std::string at tip+0x18).
MK_ORIG(amph_theater_tf_tooltip, uintptr_t, (uintptr_t item, uintptr_t b, uintptr_t tip));
MK_HOOK(amph_theater_tf_tooltip, uintptr_t, (uintptr_t item, uintptr_t b, uintptr_t tip)) {
    uintptr_t r = mkhook_orig_amph_theater_tf_tooltip(item, b, tip);
    if ((r & 0xff) == 0 || !amph::ptr_like(item) || !amph::ptr_like(tip)) return r;
    uint64_t key = amph::rq(item + 0x540); uintptr_t tf = key ? amph_resolve(key) : 0;
    if (amph::ptr_like(tf)) { std::string t = amph::ships_rt::tfs_meu_text(std::vector<uintptr_t>(1, tf)); if (!t.empty()) *(std::string *)((uint8_t *)tip + 0x18) += "\n--------------\n" + t; }
    return r;
}

// CArmyItem::vfn33 (0x101f616d0): tooltip of an army row in the theatre list. Text of the whole tooltip is the std::string at tip+0 (FUN_101f608a0 appends to it). For an army that is an Expeditionary Unit the unit summary and effects are appended.
MK_ORIG(amph_army_item_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tip));
MK_HOOK(amph_army_item_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tip)) {
    uintptr_t r = mkhook_orig_amph_army_item_tooltip(item, hovered, tip);
    if ((r & 0xff) == 0 || !amph::ptr_like(item) || !amph::ptr_like(tip)) return r;
    if (amph::rq(item + 0x4a0) != hovered) return r;   // only the main row, not the exercising / border icons
    uintptr_t army = ((uintptr_t (*)(uintptr_t))(0x10280ef30ULL + mk_slide()))(item + 0x68);
    if (!amph::ptr_like(army)) return r;
    if (amph::meu::MeuGroup *g = amph::armyui::group_of_army(army)) {
        *(std::string *)tip += "\n--------------\n" + amph::effui::group_summary_text(*g) + "\n" + amph::ships_rt::group_effects_text(*g);
    }
    return r;
}

// CLeaderGroupPortrait::vfn0 (0x102280a90): tooltip of the army card (commander portrait strip at the bottom of the map). Same idea as above; the army handle is at item+0x30. Only tooltips that contain the unit name (the army header) are extended.
MK_ORIG(amph_army_card_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tip));
MK_HOOK(amph_army_card_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tip)) {
    uintptr_t r = mkhook_orig_amph_army_card_tooltip(item, hovered, tip);
    if ((r & 0xff) == 0 || !amph::ptr_like(item) || !amph::ptr_like(tip)) return r;
    { int h0 = 0, h1 = 0; amph::rd(item + 0x30, &h0, 4); amph::rd(item + 0x34, &h1, 4); if (h0 == 0 && h1 == 0) return r; }
    uintptr_t army = ((uintptr_t (*)(uintptr_t))(0x10280ef30ULL + mk_slide()))(item + 0x30);
    if (!amph::ptr_like(army)) return r;
    if (amph::meu::MeuGroup *g = amph::armyui::group_of_army(army)) {
        std::string &txt = *(std::string *)tip;
        if (txt.find(g->name) != std::string::npos) txt += "\n--------------\n" + amph::effui::group_summary_text(*g) + "\n" + amph::ships_rt::group_effects_text(*g);
    }
    return r;
}

// FUN_10007a1f0: per-stat evaluator (see StatBonus). The original runs first, without any lock; then the Expeditionary Unit factor is applied to the value (fixed point x1e5).
MK_ORIG(amph_stat_eval, long, (uintptr_t unit, unsigned idx, uintptr_t st, char *tip));
MK_HOOK(amph_stat_eval, long, (uintptr_t unit, unsigned idx, uintptr_t st, char *tip)) {
    long r = mkhook_orig_amph_stat_eval(unit, idx, st, tip);
    if (amph::ships_rt::g_sb_n.load() == 0 || (idx != 2 && idx != 4 && idx != 5 && idx != 0xb && idx != 0x3e)) return r;
    amph::ships_rt::StatBonus b; { std::lock_guard<std::mutex> g(amph::ships_rt::g_sb_mu); auto it = amph::ships_rt::g_sb.find(unit); if (it == amph::ships_rt::g_sb.end()) return r; b = it->second; }
    double f = idx == 4 ? b.soft : idx == 5 ? b.hard : idx == 2 ? b.brk : idx == 0x3e ? b.speed : b.supply;
    if (f == 0.0) return r;
    return r + (long)((double)r * f);
}

// FUN_100077200(unit, 0): organisation regained per tick (the army_org_regain modifier, id 0x81; read by FUN_100080bd0 every tick). Confirmed by the injector: it returns about 0.175 per tick. Only a positive regain is scaled.
MK_ORIG(amph_org_regain, long, (uintptr_t unit, int flag));
MK_HOOK(amph_org_regain, long, (uintptr_t unit, int flag)) {
    long r = mkhook_orig_amph_org_regain(unit, flag);
    if (amph::ships_rt::g_sb_n.load() == 0 || r <= 0) return r;
    double f; { std::lock_guard<std::mutex> g(amph::ships_rt::g_sb_mu); auto it = amph::ships_rt::g_sb.find(unit); if (it == amph::ships_rt::g_sb.end()) return r; f = it->second.org; }
    if (f == 0.0) return r;
    long n = r + (long)((double)r * f); return n < 0 ? 0 : n;
}
}  // extern "C"

extern "C" {
MK_ORIG(amph_combat_side, void, (uintptr_t side, uintptr_t enemy));
MK_HOOK(amph_combat_side, void, (uintptr_t side, uintptr_t enemy)) {
    mkhook_orig_amph_combat_side(side, enemy);
    amph::ships_rt::combat_side_apply(side);
}
}  // extern "C"
