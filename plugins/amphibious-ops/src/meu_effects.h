// meu_effects.h: buffs and debuffs of an Expeditionary Unit (pure computation, no game access; tests in tests/test_meu_effects.cc).
// Sources: the roles of its divisions (present effects, missing-role penalties for roles the recipe requires) and the support ships of its task force. All numbers come from meu_config.json "effects".
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "meu_group.h"

namespace amph {
namespace meu {

struct EffectLine {
    std::string source;     // "role:ARMOR", "missing:LOGISTICS", "support:repair_ship_"
    std::string stat;
    double value = 0.0;     // already scaled
    bool benefit = false;   // good for the unit (sign and the stat's good direction)
};

struct GroupEffects {
    std::map<std::string, double> total;
    std::vector<EffectLine> lines;
    double cohesion_scale = 1.0;
    double recipe_scale = 1.0;
    double value(const std::string &stat) const { auto it = total.find(stat); return it == total.end() ? 0.0 : it->second; }
};

inline bool effect_is_benefit(const EffectsCfg &E, const std::string &stat, double v) {
    auto it = E.stats.find(stat); bool good_up = it == E.stats.end() ? true : it->second.good_up;
    return (v > 0) == good_up;
}

// Weight of a role inside a group: primary role of an active division counts 1, secondary secondary_weight; stacking is limited by max_units.
inline double role_weight(const EffectsCfg &E, const Config &cfg, const MeuGroup &grp, Role r, const std::map<uint64_t, double> *strength) {
    double w = 0.0;
    for (const auto &m : grp.members) {
        if (m.is_zeroed_shell) continue;
        if (strength) { auto it = strength->find(m.unit_key); if (it != strength->end() && it->second < cfg.present_strength_threshold) continue; }
        if (m.primary_role == r) w += 1.0; else if (m.secondary_role == r) w += E.secondary_weight;
    }
    if (w > 1.0) w = 1.0 + E.extra_unit_factor * (std::min(w, (double)E.max_units) - 1.0);
    return w;
}

inline int hull_tier(const std::string &hull_id) {   // trailing number of "repair_ship_2" (1 when there is none)
    size_t i = hull_id.size(); while (i > 0 && isdigit((unsigned char)hull_id[i - 1])) i--;
    return i < hull_id.size() ? std::max(1, atoi(hull_id.c_str() + i)) : 1;
}

inline void add_line(const EffectsCfg &E, GroupEffects &g, const std::string &source, const std::string &stat, double v, bool scale_benefit) {
    if (v == 0.0) return;
    bool benefit = effect_is_benefit(E, stat, v);
    if (scale_benefit) { v *= g.cohesion_scale; if (benefit) v *= g.recipe_scale; }   // cohesion scales benefits and costs of a role; an incomplete recipe only cuts the benefits (owner decision 2026-11-26)
    g.total[stat] += v;
    g.lines.push_back({source, stat, v, benefit});
}

// support_hulls: hull ids of the support ships (support_ship_N, repair_ship_N, floating_harbor_equipment_N ...) of the group's task force.
inline GroupEffects compute_group_effects(const Config &cfg, const MeuGroup &grp, const std::vector<std::string> &support_hulls, const std::map<uint64_t, double> *strength = nullptr) {
    const EffectsCfg &E = cfg.effects;
    GroupEffects g;
    RecipeFit fit = evaluate_group_recipe(cfg, grp);
    g.cohesion_scale = std::clamp(grp.cohesion / 100.0, 0.0, 1.0);
    g.recipe_scale = (!fit.recipe_found || fit.ready) ? 1.0 : E.recipe_incomplete_mult;
    const Recipe *rec = grp.recipe_id == "CUSTOM" ? nullptr : find_recipe(cfg, grp.recipe_id);
    for (const auto &kv : E.roles) {
        Role r = kv.first; double w = role_weight(E, cfg, grp, r, strength);
        if (w >= 0.5) { for (const auto &e : kv.second.present) add_line(E, g, std::string("role:") + role_key(r), e.first, e.second * w, true); }
        else if (rec && std::find(rec->required.begin(), rec->required.end(), r) != rec->required.end()) { for (const auto &e : kv.second.missing) add_line(E, g, std::string("missing:") + role_key(r), e.first, e.second, false); }
    }
    double support_mult = (E.support_needs_role == Role::NONE || role_weight(E, cfg, grp, E.support_needs_role, strength) >= 0.5) ? 1.0 : E.support_without_role_mult;
    for (const auto &sr : E.support) {
        std::vector<double> tiers;
        for (const auto &h : support_hulls) if (h.rfind(sr.prefix, 0) == 0) tiers.push_back(1.0 + sr.tier_scale * (hull_tier(h) - 1));
        std::sort(tiers.rbegin(), tiers.rend());
        double sum = 0.0; for (size_t i = 0; i < tiers.size() && (int)i < sr.max_ships; i++) sum += tiers[i];
        if (sum <= 0.0) continue;
        for (const auto &e : sr.per_ship) add_line(E, g, "support:" + sr.prefix, e.first, e.second * sum * support_mult, false);
    }
    return g;
}

// Attack and defence bonus of one division in combat (fractions, 0.08 = +8%). `hours_since_landing` < 0 means the division has not landed from a task force: the landing windows do not apply.
inline void combat_bonus(const Config &cfg, const GroupEffects &fx, double hours_since_landing, double &atk, double &def) {
    const EffectsCfg &E = cfg.effects;
    atk = fx.value("attack"); def = fx.value("defense");
    if (hours_since_landing >= 0.0) {
        if (hours_since_landing <= E.landing_window_hours) atk += fx.value("landing_attack");
        if (hours_since_landing <= E.beachhead_hours) def += fx.value("beachhead_defense");
    }
}

// Text helpers shared by the tooltips and the tests: "+8%", "-7 d".
inline std::string format_effect(const EffectsCfg &E, const std::string &stat, double v) {
    auto it = E.stats.find(stat); std::string unit = it == E.stats.end() ? "pct" : it->second.unit;
    char b[48];
    if (unit == "days") snprintf(b, sizeof b, "%+.1f d", v); else if (unit == "hours") snprintf(b, sizeof b, "%+.0f h", v); else { double pc = v * 100.0; if (std::fabs(pc - std::round(pc)) < 0.05) snprintf(b, sizeof b, "%+.0f%%", pc); else snprintf(b, sizeof b, "%+.1f%%", pc); }   // 0.015 shows as +1.5%, not +2%
    std::string s = b; size_t dot = s.find(".0"); if (dot != std::string::npos && (unit == "days")) s.erase(dot, 2);
    return s;
}

}  // namespace meu
}  // namespace amph
