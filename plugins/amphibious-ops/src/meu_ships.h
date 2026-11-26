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

struct EmbarkSolution {
    bool ok = false;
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

    // 1. Validate per-division assault gates when in COMBAT mode
    if (mode == EmbarkMode::COMBAT) {
        for (const auto &d : divisions) {
            if (!d.amphibious_capable) {
                sol.failure_reason = "Division is not amphibious-capable (non-amphibious line battalion).";
                return sol;
            }
            if (!d.within_width_cap) {
                sol.failure_reason = "Division exceeds landing craft combat width cap for assault embarkation.";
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
        return sol;
    }

    // 3. Check structural deck requirements for ARMOR
    for (const auto &d : divisions) {
        if (d.role == Role::ARMOR) {
            if (cfg.requires_well_deck_for_armor && !sol.totals.has_well_deck) {
                sol.failure_reason = "ARMOR embarkation requires a ship with a well deck module.";
                return sol;
            }
            if (cfg.requires_vehicle_deck_for_armor && !sol.totals.has_vehicle_deck) {
                sol.failure_reason = "ARMOR embarkation requires a ship with a vehicle deck module.";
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

    // 5. Assign each division to the best-fit ship slot pool
    for (const auto &d : sorted) {
        double need = division_slot_demand(d, model);
        int picked = -1;
        SlotPool picked_pool = SlotPool::TROOPS;

        if (d.role == Role::ARMOR) {
            double best_rem = 1e18;
            for (size_t i = 0; i < pool.size(); i++) {
                if ((!cfg.requires_well_deck_for_armor || pool[i].well_deck) &&
                    (!cfg.requires_vehicle_deck_for_armor || pool[i].vehicle_deck) &&
                    pool[i].heavy_free + 1e-6 >= need && pool[i].heavy_free < best_rem) {
                    best_rem = pool[i].heavy_free;
                    picked = (int)i;
                    picked_pool = SlotPool::HEAVY;
                }
            }
            if (picked < 0) {
                sol.failure_reason = "Insufficient heavy/well-deck slots for ARMOR division.";
                return sol;
            }
        } else if (d.role == Role::AVIATION) {
            double best_rem = 1e18;
            for (size_t i = 0; i < pool.size(); i++) {
                if (pool[i].aviation_free + 1e-6 >= need && pool[i].aviation_free < best_rem) {
                    best_rem = pool[i].aviation_free;
                    picked = (int)i;
                    picked_pool = SlotPool::AVIATION;
                }
            }
            if (picked < 0) {
                sol.failure_reason = "Insufficient aviation deck slots for AVIATION division.";
                return sol;
            }
        } else {
            // INFANTRY, COMMAND, FIRES, LOGISTICS, RAID -> troops pool first
            double best_rem = 1e18;
            for (size_t i = 0; i < pool.size(); i++) {
                if (pool[i].troops_free + 1e-6 >= need && pool[i].troops_free < best_rem) {
                    best_rem = pool[i].troops_free;
                    picked = (int)i;
                    picked_pool = SlotPool::TROOPS;
                }
            }
            // RAID can spill into spare aviation deck capacity (heliborne / MV-22) if troops berths are full
            if (picked < 0 && d.role == Role::RAID) {
                for (size_t i = 0; i < pool.size(); i++) {
                    if (pool[i].aviation_free + 1e-6 >= need && pool[i].aviation_free < best_rem) {
                        best_rem = pool[i].aviation_free;
                        picked = (int)i;
                        picked_pool = SlotPool::AVIATION;
                    }
                }
            }
            if (picked < 0) {
                sol.failure_reason = "Insufficient troop transport slots for division.";
                return sol;
            }
        }

        if (picked_pool == SlotPool::HEAVY) {
            pool[picked].heavy_free -= need;
            sol.totals.heavy_used += need;
        } else if (picked_pool == SlotPool::AVIATION) {
            pool[picked].aviation_free -= need;
            sol.totals.aviation_used += need;
        } else {
            pool[picked].troops_free -= need;
            sol.totals.troops_used += need;
        }
        sol.assignments.push_back({d.unit_key, pool[picked].ship_key, picked_pool, need});
    }

    sol.ok = true;
    return sol;
}

}  // namespace meu
}  // namespace amph
