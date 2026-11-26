// meu_cohesion.h: Cohesion meter (0–100), anchor distance tracking (AVIATION or flagship/FOB),
// 3-day grace period, joint-MEU stat/synergy distribution, and loss shock & zeroed shell recovery.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>
#include "meu_group.h"

namespace amph {
namespace meu {

struct AnchorPoint {
    uint64_t entity_key = 0;   // AVIATION wing/ship or flagship/FOB
    int province_id = 0;
};

struct CohesionTickResult {
    double previous_cohesion = 0.0;
    double new_cohesion = 0.0;
    double distance_km = 0.0;
    bool in_grace_period = false;
    double net_change = 0.0;
};

inline CohesionTickResult update_cohesion_tick(
    const Config &cfg,
    MeuGroup &grp,
    double distance_km,
    double delta_days,
    bool has_active_anchor,
    double gain_mult = 1.0,     // 1 + the cohesion_gain effect of the group
    double decay_mult = 1.0)    // 1 + the cohesion_decay effect of the group
{
    CohesionTickResult res;
    res.previous_cohesion = grp.cohesion;
    res.distance_km = distance_km;

    if (!has_active_anchor) {
        // No anchor at all -> decay at full rate immediately
        double loss = cfg.decay_per_day * delta_days * decay_mult;
        grp.cohesion = std::clamp(grp.cohesion - loss, 0.0, 100.0);
        res.new_cohesion = grp.cohesion;
        res.net_change = grp.cohesion - res.previous_cohesion;
        return res;
    }

    if (distance_km <= cfg.near_km) {
        // <= 50 km: gain cohesion up to 100
        grp.away_hours = 0.0;
        res.in_grace_period = false;
        double gain = cfg.gain_per_day * delta_days * gain_mult;
        grp.cohesion = std::clamp(grp.cohesion + gain, 0.0, 100.0);
    } else if (distance_km <= cfg.mid_km) {
        // 50–150 km: stable (no gain, no decay)
        grp.away_hours = 0.0;
        res.in_grace_period = false;
    } else {
        // > 150 km: decay after 3-day (72h) grace period
        grp.away_hours += delta_days * 24.0;
        double grace_hours = cfg.grace_days * 24.0;
        if (grp.away_hours <= grace_hours) {
            res.in_grace_period = true;
        } else {
            res.in_grace_period = false;
            double decay_hours = grp.away_hours - grace_hours;
            double decay_days = decay_hours / 24.0;
            double loss = cfg.decay_per_day * decay_days * decay_mult;
            // Command losses multiplier if COMMAND role missing or leader killed
            bool has_command = false;
            for (const auto &m : grp.members) {
                if (m.primary_role == Role::COMMAND || m.secondary_role == Role::COMMAND) {
                    has_command = true;
                    break;
                }
            }
            if (!has_command) loss *= cfg.command_loss_decay_mult;
            grp.cohesion = std::clamp(grp.cohesion - loss, 0.0, 100.0);
        }
    }

    res.new_cohesion = grp.cohesion;
    res.net_change = grp.cohesion - res.previous_cohesion;
    return res;
}

// Joint-MEU stat/synergy distribution (owner decision 4.1):
// Specialized divisions (e.g. aviation, fires, logistics) share synergy bonuses with line infantry/armor
// when operating together in the same MEU group, and lose the bonus if separated.
struct SynergyBonus {
    double attack_factor = 1.0;
    double defense_factor = 1.0;
    double speed_factor = 1.0;
    double org_recovery_factor = 1.0;
};

inline SynergyBonus compute_joint_meu_synergy(const Config &cfg, const MeuGroup &grp) {
    SynergyBonus b;
    RecipeFit fit = evaluate_group_recipe(cfg, grp);
    if (!fit.recipe_found) return b;

    // Cohesion scaling factor (0..1)
    double coh_ratio = grp.cohesion / 100.0;

    // Presence scaling for support roles (AVIATION, FIRES, LOGISTICS, COMMAND)
    bool has_aviation = false, has_fires = false, has_logistics = false, has_command = false;
    for (const auto &m : grp.members) {
        if (m.primary_role == Role::AVIATION || m.secondary_role == Role::AVIATION) has_aviation = true;
        if (m.primary_role == Role::FIRES || m.secondary_role == Role::FIRES) has_fires = true;
        if (m.primary_role == Role::LOGISTICS || m.secondary_role == Role::LOGISTICS) has_logistics = true;
        if (m.primary_role == Role::COMMAND || m.secondary_role == Role::COMMAND) has_command = true;
    }

    // Synergy formula: up to +20% attack/defense with full recipe + aviation + fires + command at 100% cohesion
    double bonus_mult = coh_ratio * (fit.ready ? 1.0 : 0.5);
    if (has_aviation) b.attack_factor += 0.08 * bonus_mult;
    if (has_fires) b.defense_factor += 0.08 * bonus_mult;
    if (has_logistics) b.org_recovery_factor += 0.15 * bonus_mult;
    if (has_command) {
        b.attack_factor += 0.05 * bonus_mult;
        b.defense_factor += 0.05 * bonus_mult;
        b.speed_factor += 0.05 * bonus_mult;
    }
    return b;
}

// Loss shock and zeroed shell recovery:
// When a division reaches 0 strength, it becomes a zeroed shell, returns to home port,
// and waits to re-embark when reinforced >= present_strength_threshold (50%).
struct LossShockResult {
    bool converted_to_shell = false;
    bool ready_to_reembark = false;
};

inline LossShockResult process_division_loss_state(const Config &cfg, GroupMember &m, double current_strength_ratio) {
    LossShockResult res;
    if (m.is_zeroed_shell) {
        if (current_strength_ratio >= cfg.present_strength_threshold) {
            m.is_zeroed_shell = false;
            res.ready_to_reembark = true;
        }
    } else {
        if (current_strength_ratio <= 0.001) {
            m.is_zeroed_shell = true;
            res.converted_to_shell = true;
        }
    }
    return res;
}

}  // namespace meu
}  // namespace amph
