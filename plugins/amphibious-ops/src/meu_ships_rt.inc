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
    uint64_t P = rq(D + 0xa8);
    for (int e = 0; e < 64 && ptr_like(P); e++) {
        uint64_t kv[2] = {0, 0};
        if (!rd(P + 16 * (uint64_t)e, kv, 16) || !ptr_like(kv[1])) break;
        mods.push_back(read_std_string(kv[1] + 0x10));
    }
    return !hull.empty();
}

static uint64_t ship_key(uintptr_t ship) {
    uint64_t k = amph_key_of(ship);
    if (k) return k;
    int id = 0; rd(ship + 0xc, &id, 4);
    return (uint64_t)id;   // fallback: the ship id
}

static std::string ship_name(uintptr_t ship) {
    uint64_t nm = rq(ship + 0x7c8);   // name object (amphibious-engine-notes.md)
    return ptr_like(nm) ? read_std_string(nm + 0x10) : std::string();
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
    out.ship_key = ship_key(ship); out.task_force_key = amph_key_of(rq(ship + 0x6f0)); out.hull_id = hull; out.module_ids = mods;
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
            char b[400]; snprintf(b, sizeof b, "    ship %llx hull %s: troops %d aviation %d heavy %d (raw %d)%s%s%s  modules [%s]\\n", (unsigned long long)c.ship_key, c.hull_id.c_str(), c.slots.troops, c.slots.aviation, c.slots.heavy, c.slots.raw_heavy, c.slots.has_well_deck ? " well-deck" : "", c.slots.has_vehicle_deck ? " vehicle-deck" : "", c.slots.has_flight_deck ? " flight-deck" : "", mods.c_str());
            lines += b;
        }
        if (!any) continue;
        char h[300]; snprintf(h, sizeof h, "task force %llx '%s': troops %.0f aviation %.0f heavy %.0f%s%s (weight model: %.2f)\\n", (unsigned long long)amph_key_of(tf), resolve_fleet_name(tf).c_str(), tot.troops_cap, tot.aviation_cap, tot.heavy_cap, tot.has_well_deck ? " well-deck" : "", tot.has_flight_deck ? " flight-deck" : "", tf_capacity(tf));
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
    char b[400]; snprintf(b, sizeof b, "group %llu on task force %llx (%s): %s; troops %.1f/%.1f aviation %.1f/%.1f heavy %.1f/%.1f%s%s\\n", (unsigned long long)gid, (unsigned long long)amph_key_of(tf), mode == meu::EmbarkMode::COMBAT ? "combat 75%" : "admin 100%", sol.ok ? "FITS" : "DOES NOT FIT",
        sol.totals.troops_used, sol.totals.troops_cap, sol.totals.aviation_used, sol.totals.aviation_cap, sol.totals.heavy_used, sol.totals.heavy_cap, sol.ok ? "" : " - ", sol.ok ? "" : sol.failure_reason.c_str());
    std::string out = b;
    for (const auto &a : sol.assignments) { char l[200]; snprintf(l, sizeof l, "    division %llx -> ship %llx pool %s need %.1f\\n", (unsigned long long)a.unit_key, (unsigned long long)a.ship_key, a.pool == meu::SlotPool::HEAVY ? "heavy" : (a.pool == meu::SlotPool::AVIATION ? "aviation" : "troops"), a.cost); out += l; }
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

static void release_group(uint64_t gid) { meu::release_meu_reservations(g_res, gid); }   // used by disband (declared at the top of amphibious_ops.cc)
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
    std::string r = amph::ships_rt::ships_report(); reply.say("%s", r.c_str());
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
