// meu_ships.h: Typed ship slots (aviation / troops / heavy-welldeck), ARG reservation by meu_id,
// and width-based embarkation solver (with extension point for future berth/deck/hangar calibration).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "meu_group.h"

namespace amph {
namespace meu {

enum class CapacityModel {
    WIDTH_BASED = 0,        // default: demand = combat width; supply = typed module slots * mode factor
    BERTH_DECK_HANGAR = 1   // extension point for future balancing pass (separate berth/deck/hangar costs)
};

enum class SlotPool {
    TROOPS = 0,
    AVIATION = 1,
    HEAVY = 2
};

struct ShipCapacity {
    uint64_t ship_key = 0;
    uint64_t task_force_key = 0;
    std::string hull_id;
    std::vector<std::string> module_ids;
    double speed_knots = 20.0;
    ShipSlots slots;
    uint64_t reserved_meu_id = 0;   // 0 = free; otherwise reserved exclusively for this MeuGroup id
    std::string name;
};

struct ArgReservationMap {
    std::map<uint64_t, uint64_t> ship_to_meu;   // ship_key -> meu_id
};

inline bool is_ship_available(const ArgReservationMap &res, uint64_t ship_key, uint64_t meu_id) {
    auto it = res.ship_to_meu.find(ship_key);
    return it == res.ship_to_meu.end() || it->second == 0 || it->second == meu_id;
}

inline bool reserve_ship(ArgReservationMap &res, uint64_t ship_key, uint64_t meu_id) {
    if (!ship_key || !meu_id) return false;
    auto it = res.ship_to_meu.find(ship_key);
    if (it != res.ship_to_meu.end() && it->second != 0 && it->second != meu_id) return false;
    res.ship_to_meu[ship_key] = meu_id;
    return true;
}

inline void release_meu_reservations(ArgReservationMap &res, uint64_t meu_id) {
    for (auto it = res.ship_to_meu.begin(); it != res.ship_to_meu.end();) {
        if (it->second == meu_id) it = res.ship_to_meu.erase(it);
        else ++it;
    }
}

struct DivisionDemand {
    uint64_t unit_key = 0;
    Role role = Role::NONE;
    double combat_width = 0.0;
    double transport_weight = 0.0;
    bool amphibious_capable = false;
    bool within_width_cap = false;
};

struct EmbarkAssignment {
    uint64_t unit_key = 0;
    uint64_t ship_key = 0;
    SlotPool pool = SlotPool::TROOPS;
    double cost = 0.0;
};

struct PoolUsage {
    double troops_cap = 0.0;
    double troops_used = 0.0;
    double aviation_cap = 0.0;
    double aviation_used = 0.0;
    double heavy_cap = 0.0;
    double heavy_used = 0.0;
    bool has_well_deck = false;
    bool has_vehicle_deck = false;
    bool has_flight_deck = false;
};

enum class EmbarkFail { NONE = 0, NO_ROLE, NOT_AMPHIB, OVER_WIDTH, NO_UNRESERVED, NO_WELL_DECK, NO_VEHICLE_DECK, NO_FLIGHT_DECK, INSUFF_HEAVY, INSUFF_AVIATION, INSUFF_TROOPS, INSUFF_RAID };

struct EmbarkSolution {
    bool ok = false;
    EmbarkFail fail = EmbarkFail::NONE;
    std::vector<EmbarkAssignment> assignments;
    PoolUsage totals;
    std::string failure_reason;
};

inline double division_slot_demand(const DivisionDemand &d, CapacityModel model) {
    if (model == CapacityModel::BERTH_DECK_HANGAR) {
        // Extension point: future berth/deck/hangar model can weigh transport_weight vs combat_width separately.
        return std::max(d.combat_width, d.transport_weight * 4.0);
    }
    return d.combat_width > 0.0 ? d.combat_width : 1.0;
}

inline EmbarkSolution solve_embark(
    const Config &cfg,
    uint64_t meu_id,
    EmbarkMode mode,
    const std::vector<DivisionDemand> &divisions,
    const std::vector<ShipCapacity> &ships,
    const ArgReservationMap &reservations,
    CapacityModel model = CapacityModel::WIDTH_BASED)
{
    EmbarkSolution sol;
    if (divisions.empty()) {
        sol.ok = true;
        return sol;
    }

    // Mode multiplier: 100% admin, 75% combat
    double mode_pct = (mode == EmbarkMode::COMBAT) ? cfg.combat_capacity_pct : cfg.admin_capacity_pct;
    if (mode_pct <= 0.0) mode_pct = 1.0;

    // 1. Validate per-division role and assault gates
    for (const auto &d : divisions) {
        if (d.role == Role::NONE) {
            sol.failure_reason = "Division has no primary Expeditionary Unit role (assign one in the Division Designer).";
            sol.fail = EmbarkFail::NO_ROLE;
            return sol;
        }
        if (mode == EmbarkMode::COMBAT) {
            if (!d.amphibious_capable) {
                sol.failure_reason = "Division is not amphibious-capable (non-amphibious line battalion).";
                sol.fail = EmbarkFail::NOT_AMPHIB;
                return sol;
            }
            if (!d.within_width_cap) {
                sol.failure_reason = "Division exceeds landing craft combat width cap for assault embarkation.";
                sol.fail = EmbarkFail::OVER_WIDTH;
                return sol;
            }
        }
    }

    // 2. Build available ship pools (only ships not reserved for another MEU)
    struct LiveShip {
        uint64_t ship_key;
        double troops_free;
        double aviation_free;
        double heavy_free;
        bool well_deck;
        bool vehicle_deck;
        bool flight_deck;
    };
    std::vector<LiveShip> pool;
    for (const auto &s : ships) {
        if (!is_ship_available(reservations, s.ship_key, meu_id)) continue;
        if (s.reserved_meu_id != 0 && s.reserved_meu_id != meu_id) continue;
        LiveShip ls;
        ls.ship_key = s.ship_key;
        ls.troops_free = (double)s.slots.troops * mode_pct;
        ls.aviation_free = (double)s.slots.aviation * mode_pct;
        ls.heavy_free = (double)s.slots.heavy * mode_pct;
        ls.well_deck = s.slots.has_well_deck;
        ls.vehicle_deck = s.slots.has_vehicle_deck;
        ls.flight_deck = s.slots.has_flight_deck;

        sol.totals.troops_cap += ls.troops_free;
        sol.totals.aviation_cap += ls.aviation_free;
        sol.totals.heavy_cap += ls.heavy_free;
        sol.totals.has_well_deck |= ls.well_deck;
        sol.totals.has_vehicle_deck |= ls.vehicle_deck;
        sol.totals.has_flight_deck |= ls.flight_deck;
        pool.push_back(ls);
    }

    if (pool.empty()) {
        sol.failure_reason = "No unreserved amphibious ships available in this task force.";
        sol.fail = EmbarkFail::NO_UNRESERVED;
        return sol;
    }

    // 3. Check structural deck requirements for ARMOR and AVIATION
    for (const auto &d : divisions) {
        if (d.role == Role::ARMOR) {
            if (cfg.requires_well_deck_for_armor && !sol.totals.has_well_deck) {
                sol.failure_reason = "ARMOR embarkation requires a ship with a well deck module.";
                sol.fail = EmbarkFail::NO_WELL_DECK;
                return sol;
            }
            if (cfg.requires_vehicle_deck_for_armor && !sol.totals.has_vehicle_deck) {
                sol.failure_reason = "ARMOR embarkation requires a ship with a vehicle deck module.";
                sol.fail = EmbarkFail::NO_VEHICLE_DECK;
                return sol;
            }
        } else if (d.role == Role::AVIATION) {
            if (!sol.totals.has_flight_deck) {
                sol.failure_reason = "AVIATION embarkation requires a ship with a flight deck module.";
                sol.fail = EmbarkFail::NO_FLIGHT_DECK;
                return sol;
            }
        }
    }

    // 4. Sort divisions most-constrained first (ARMOR -> AVIATION -> RAID -> others), largest demand first
    auto role_priority = [](Role r) {
        if (r == Role::ARMOR) return 0;
        if (r == Role::AVIATION) return 1;
        if (r == Role::RAID) return 2;
        return 3;
    };
    std::vector<DivisionDemand> sorted = divisions;
    std::stable_sort(sorted.begin(), sorted.end(), [&](const DivisionDemand &a, const DivisionDemand &b) {
        int pa = role_priority(a.role), pb = role_priority(b.role);
        if (pa != pb) return pa < pb;
        return division_slot_demand(a, model) > division_slot_demand(b, model);
    });

    // 5. Assign each division to its role-specific ship pool, preferring a single ship and splitting across compatible ships of the task force when needed
    auto allocate_pool = [&](uint64_t unit_key, double need, SlotPool ptype, auto ship_ok, auto get_free, auto sub_free) -> bool {
        double total_avail = 0.0;
        for (size_t i = 0; i < pool.size(); i++) {
            if (ship_ok(pool[i]) && get_free(pool[i]) > 1e-9) total_avail += get_free(pool[i]);
        }
        if (total_avail + 1e-6 < need) return false;

        // Best-fit onto a single ship first
        int single = -1;
        double best_rem = 1e18;
        for (size_t i = 0; i < pool.size(); i++) {
            if (ship_ok(pool[i]) && get_free(pool[i]) + 1e-6 >= need && get_free(pool[i]) < best_rem) {
                best_rem = get_free(pool[i]);
                single = (int)i;
            }
        }
        if (single >= 0) {
            sub_free(pool[single], need);
            sol.assignments.push_back({unit_key, pool[single].ship_key, ptype, need});
            return true;
        }

        // Split across compatible ships (largest remaining space first)
        double rem = need;
        while (rem > 1e-6) {
            int best = -1;
            double most = 0.0;
            for (size_t i = 0; i < pool.size(); i++) {
                if (ship_ok(pool[i]) && get_free(pool[i]) > most + 1e-9) {
                    most = get_free(pool[i]);
                    best = (int)i;
                }
            }
            if (best < 0) return false;
            double take = std::min(rem, get_free(pool[best]));
            sub_free(pool[best], take);
            sol.assignments.push_back({unit_key, pool[best].ship_key, ptype, take});
            rem -= take;
        }
        return true;
    };

    auto is_armor_ship = [&](const LiveShip &s) {
        return (!cfg.requires_well_deck_for_armor || s.well_deck) &&
               (!cfg.requires_vehicle_deck_for_armor || s.vehicle_deck);
    };
    auto is_flight_ship = [&](const LiveShip &s) { return s.flight_deck; };
    auto any_ship = [&](const LiveShip &) { return true; };

    auto get_heavy = [](const LiveShip &s) { return s.heavy_free; };
    auto sub_heavy = [&](LiveShip &s, double v) { s.heavy_free -= v; sol.totals.heavy_used += v; };
    auto get_avn = [](const LiveShip &s) { return s.aviation_free; };
    auto sub_avn = [&](LiveShip &s, double v) { s.aviation_free -= v; sol.totals.aviation_used += v; };
    auto get_trp = [](const LiveShip &s) { return s.troops_free; };
    auto sub_trp = [&](LiveShip &s, double v) { s.troops_free -= v; sol.totals.troops_used += v; };

    for (const auto &d : sorted) {
        double need = division_slot_demand(d, model);

        if (d.role == Role::ARMOR) {
            if (!allocate_pool(d.unit_key, need, SlotPool::HEAVY, is_armor_ship, get_heavy, sub_heavy)) {
                sol.failure_reason = "Insufficient heavy/well-deck slots for ARMOR.";
                sol.fail = EmbarkFail::INSUFF_HEAVY;
                return sol;
            }
        } else if (d.role == Role::AVIATION) {
            if (!allocate_pool(d.unit_key, need, SlotPool::AVIATION, is_flight_ship, get_avn, sub_avn)) {
                sol.failure_reason = "Insufficient aviation flight-deck slots for AVIATION.";
                sol.fail = EmbarkFail::INSUFF_AVIATION;
                return sol;
            }
        } else if (d.role == Role::RAID) {
            // RAID uses troop berths first, and can spill into spare flight-deck aviation slots (MV-22 / heliborne)
            double trp_avail = 0.0, avn_avail = 0.0;
            for (const auto &s : pool) {
                trp_avail += s.troops_free;
                if (s.flight_deck) avn_avail += s.aviation_free;
            }
            if (trp_avail + 1e-6 >= need) {
                allocate_pool(d.unit_key, need, SlotPool::TROOPS, any_ship, get_trp, sub_trp);
            } else if (trp_avail + avn_avail + 1e-6 >= need) {
                double from_trp = trp_avail;
                if (from_trp > 1e-6) allocate_pool(d.unit_key, from_trp, SlotPool::TROOPS, any_ship, get_trp, sub_trp);
                double from_avn = need - from_trp;
                if (from_avn > 1e-6) allocate_pool(d.unit_key, from_avn, SlotPool::AVIATION, is_flight_ship, get_avn, sub_avn);
            } else {
                sol.failure_reason = "Insufficient troop/aviation slots for RAID.";
                sol.fail = EmbarkFail::INSUFF_RAID;
                return sol;
            }
        } else {
            // INFANTRY, COMMAND, FIRES, LOGISTICS -> troops pool across amphibious ships of the task force
            if (!allocate_pool(d.unit_key, need, SlotPool::TROOPS, any_ship, get_trp, sub_trp)) {
                sol.failure_reason = "Insufficient troop transport slots for force.";
                sol.fail = EmbarkFail::INSUFF_TROOPS;
                return sol;
            }
        }
    }

    sol.ok = true;
    return sol;
}

}  // namespace meu
}  // namespace amph
