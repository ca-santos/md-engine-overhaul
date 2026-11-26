// meu_assault.h: Assault flow (Phase 7) — Admin vs Combat embarkation, convoy slowest-ship speed,
// ~25 nm launch validation, connector wave landings (MV-22 Wave 1 / AAV+LCAC Wave 2), and 15-day sea sustainment.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "meu_ships.h"

namespace amph {
namespace meu {

enum class ConnectorType {
    MV22_VERTICAL = 1,   // Wave 1: AVIATION / RAID heliborne
    AAV_ACV_SURFACE = 2, // Wave 2: INFANTRY / COMMAND / FIRES / LOGISTICS amphibious vehicles
    LCAC_HEAVY = 3,      // Wave 2: ARMOR air-cushion landing craft (requires well deck)
    SHIP_BASED_AIR = 4   // AVIATION ship-based close air support (stays embarked on flight deck)
};

struct WavePlanItem {
    uint64_t unit_key = 0;
    Role role = Role::NONE;
    int wave = 2;                   // 1 or 2 (0 if ship-based support)
    ConnectorType connector = ConnectorType::AAV_ACV_SURFACE;
    double transit_hours = 16.0;
    bool lands_on_beach = true;
};

struct AssaultPlan {
    bool valid = false;
    std::string failure_reason;
    double convoy_speed_knots = 0.0;
    double launch_distance_nm = 0.0;
    double sustainment_hours = 0.0;
    std::vector<WavePlanItem> items;
};

inline double compute_convoy_speed_knots(const std::vector<ShipCapacity> &ships) {
    double slowest = 1e9;
    bool any = false;
    for (const auto &s : ships) {
        if (s.speed_knots > 0.0) {
            if (s.speed_knots < slowest) slowest = s.speed_knots;
            any = true;
        }
    }
    return any ? slowest : 0.0;
}

inline ConnectorType pick_connector_for_role(Role r, bool ship_has_well_deck, bool aviation_stays_embarked) {
    if (r == Role::AVIATION) {
        return aviation_stays_embarked ? ConnectorType::SHIP_BASED_AIR : ConnectorType::MV22_VERTICAL;
    }
    if (r == Role::RAID) return ConnectorType::MV22_VERTICAL;
    if (r == Role::ARMOR) return ship_has_well_deck ? ConnectorType::LCAC_HEAVY : ConnectorType::AAV_ACV_SURFACE;
    return ConnectorType::AAV_ACV_SURFACE;
}

inline AssaultPlan build_assault_plan(
    const Config &cfg,
    const MeuGroup &grp,
    const std::vector<ShipCapacity> &arg_ships,
    double distance_to_beach_nm,
    bool adjacent_sea_zone,
    bool aviation_ship_based_support = true)
{
    AssaultPlan plan;
    plan.launch_distance_nm = distance_to_beach_nm;

    if (grp.embark_mode != EmbarkMode::COMBAT) {
        plan.failure_reason = "Group is in ADMIN embark mode; switch to COMBAT load before amphibious assault.";
        return plan;
    }
    if (arg_ships.empty()) {
        plan.failure_reason = "No ARG ships assigned to this MEU group.";
        return plan;
    }
    if (!adjacent_sea_zone && distance_to_beach_nm > cfg.launch_distance_nm + 1e-6) {
        char b[160];
        snprintf(b, sizeof b, "Task force is too far from beach (%.1f nm > %.1f nm launch point).",
                 distance_to_beach_nm, cfg.launch_distance_nm);
        plan.failure_reason = b;
        return plan;
    }

    plan.convoy_speed_knots = compute_convoy_speed_knots(arg_ships);
    plan.sustainment_hours = cfg.sea_sustainment_days * 24.0;

    bool any_well_deck = false, any_flight_deck = false;
    int total_aviation = 0;
    for (const auto &s : arg_ships) {
        any_well_deck |= s.slots.has_well_deck;
        any_flight_deck |= s.slots.has_flight_deck;
        total_aviation += s.slots.aviation;
    }

    // Cohesion speed modifier: high cohesion speeds up ship-to-shore coordination slightly (0.85x..1.20x)
    double coh_factor = 0.85 + 0.35 * (std::clamp(grp.cohesion, 0.0, 100.0) / 100.0);

    for (const auto &m : grp.members) {
        if (m.is_zeroed_shell) continue;
        if (!m.amphibious_capable || !m.embarkable_assault) {
            plan.failure_reason = "Member division '" + m.name + "' is not assault-capable (check capability or width cap).";
            return plan;
        }
        Role r = (m.assigned_slot_role != Role::NONE) ? m.assigned_slot_role : m.primary_role;
        if (r == Role::ARMOR && cfg.requires_well_deck_for_armor && !any_well_deck) {
            plan.failure_reason = "ARMOR assault requires an ARG ship with a well deck.";
            return plan;
        }

        WavePlanItem item;
        item.unit_key = m.unit_key;
        item.role = r;
        item.connector = pick_connector_for_role(r, any_well_deck, aviation_ship_based_support);

        if (item.connector == ConnectorType::SHIP_BASED_AIR) {
            item.wave = 0;
            item.lands_on_beach = false;
            item.transit_hours = 0.0;
        } else if (item.connector == ConnectorType::MV22_VERTICAL) {
            item.wave = 1;
            item.lands_on_beach = true;
            double air_bonus = (any_flight_deck && total_aviation > 0) ? 1.0 : 1.35;
            item.transit_hours = (cfg.mv22_hours_base * air_bonus) / coh_factor;
        } else if (item.connector == ConnectorType::LCAC_HEAVY) {
            item.wave = 2;
            item.lands_on_beach = true;
            item.transit_hours = cfg.lcac_hours_base / coh_factor;
        } else {
            item.wave = 2;
            item.lands_on_beach = true;
            item.transit_hours = cfg.aav_acv_hours_base / coh_factor;
        }

        auto wit = cfg.wave_assignment.find(r);
        if (wit != cfg.wave_assignment.end() && item.lands_on_beach) {
            item.wave = wit->second;
        }
        plan.items.push_back(item);
    }

    if (plan.items.empty()) {
        plan.failure_reason = "No active divisions in MEU group.";
        return plan;
    }

    plan.valid = true;
    return plan;
}

// 15-day sea sustainment tracker (maps onto CArmy supply grace +0x5f0 / +0x600).
struct SeaSustainmentState {
    double hours_remaining = 0.0;
    double max_hours = 360.0;
    bool in_friendly_port = false;
};

inline void tick_sea_sustainment(const Config &cfg, SeaSustainmentState &st, double delta_hours, bool in_friendly_port) {
    st.max_hours = cfg.sea_sustainment_days * 24.0;
    st.in_friendly_port = in_friendly_port;
    if (in_friendly_port) {
        st.hours_remaining = st.max_hours;
    } else {
        st.hours_remaining = std::max(0.0, st.hours_remaining - delta_hours);
    }
}

}  // namespace meu
}  // namespace amph
