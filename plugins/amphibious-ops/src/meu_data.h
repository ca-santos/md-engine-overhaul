// meu_data.h: Grupo MEU configuration model, template eligibility, width-cap, recipes, and ship typed-slot solver helpers.
// All thresholds, percentages, role tags, tech width caps, recipes, and module rules come from data/meu_config.json (plus optional user override).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <dlfcn.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "meu_json.h"

namespace amph {
namespace meu {

enum class Role {
    NONE = 0,
    COMMAND,
    INFANTRY,
    ARMOR,
    FIRES,
    AVIATION,
    LOGISTICS,
    RAID,
    COUNT
};

inline const char *role_key(Role r) {
    switch (r) {
        case Role::COMMAND: return "COMMAND";
        case Role::INFANTRY: return "INFANTRY";
        case Role::ARMOR: return "ARMOR";
        case Role::FIRES: return "FIRES";
        case Role::AVIATION: return "AVIATION";
        case Role::LOGISTICS: return "LOGISTICS";
        case Role::RAID: return "RAID";
        default: return "NONE";
    }
}

inline const char *role_loc_key(Role r) {
    switch (r) {
        case Role::COMMAND: return "MK_MEU_ROLE_COMMAND";
        case Role::INFANTRY: return "MK_MEU_ROLE_INFANTRY";
        case Role::ARMOR: return "MK_MEU_ROLE_ARMOR";
        case Role::FIRES: return "MK_MEU_ROLE_FIRES";
        case Role::AVIATION: return "MK_MEU_ROLE_AVIATION";
        case Role::LOGISTICS: return "MK_MEU_ROLE_LOGISTICS";
        case Role::RAID: return "MK_MEU_ROLE_RAID";
        default: return "MK_MEU_ROLE_NONE";
    }
}

inline Role parse_role(const std::string &s) {
    if (s == "COMMAND") return Role::COMMAND;
    if (s == "INFANTRY") return Role::INFANTRY;
    if (s == "ARMOR") return Role::ARMOR;
    if (s == "FIRES") return Role::FIRES;
    if (s == "AVIATION") return Role::AVIATION;
    if (s == "LOGISTICS") return Role::LOGISTICS;
    if (s == "RAID") return Role::RAID;
    return Role::NONE;
}

struct RoleRule {
    Role role = Role::NONE;
    bool is_predominance = false;
    double min_ratio = 0.0;
    int min_units = 1;
    std::string loc_key;
};

struct SubUnitRule {
    bool has_amphib_override = false;
    bool amphibious_capable = false;
    std::vector<Role> role_tags;
    std::map<Role, double> role_weights;
    std::map<Role, int> presence;
    double equiv_width = 0.0;   // optional width weight for non-line armored/raid support in predominance checks
};

struct Recipe {
    std::string id;
    std::string name;
    std::vector<Role> required;
    std::vector<Role> optional;
};

struct ModuleSlotSpec {
    int aviation = 0;
    int troops = 0;
    int heavy = 0;
    bool well_deck = false;
    bool vehicle_deck = false;
    bool flight_deck = false;
    double legacy_lift = 0.0;
};

// ---- Expeditionary Unit effects (buffs / debuffs per role and from support ships), data-driven by meu_config.json "effects"
typedef std::map<std::string, double> EffectMap;   // stat key -> value
struct StatInfo { std::string unit = "pct"; bool good_up = true; bool implemented = false; };
struct RoleEffects { EffectMap present, missing; };
struct SupportRule { std::string prefix; int max_ships = 3; double tier_scale = 0.5; EffectMap per_ship; };
struct EffectsCfg {
    std::map<std::string, StatInfo> stats;
    std::vector<std::string> stat_order;
    std::map<Role, RoleEffects> roles;
    std::vector<SupportRule> support;
    double secondary_weight = 0.5, extra_unit_factor = 0.35, recipe_incomplete_mult = 0.5, support_without_role_mult = 0.5;
    double beachhead_hours = 72.0, landing_window_hours = 48.0;
    int max_units = 3;
    Role support_needs_role = Role::LOGISTICS;
};

struct Config {
    bool loaded = false;
    std::string loaded_from;
    std::string last_error;

    std::map<Role, RoleRule> roles;

    bool line_only = true;
    bool allow_engine_marines_flag = true;
    bool allow_engine_parachuted_flag = false;
    std::set<std::string> capable_subunits;
    std::set<std::string> forbidden_subunits;
    std::map<std::string, SubUnitRule> subunits;

    std::map<std::string, int> tech_to_level;
    std::map<int, int> level_caps;
    int min_cap_when_enabled = 4;

    std::map<std::string, Recipe> recipes;

    bool requires_well_deck_for_armor = true;
    bool requires_vehicle_deck_for_armor = true;
    std::map<std::string, ModuleSlotSpec> hull_bonus;
    std::map<std::string, ModuleSlotSpec> modules;

    // Cohesion
    double cohesion_initial = 100.0;
    double near_km = 50.0;
    double mid_km = 150.0;
    double grace_days = 3.0;
    double gain_per_day = 6.0;
    double decay_per_day = 8.0;
    double command_loss_decay_mult = 1.5;
    double present_strength_threshold = 0.50;
    std::map<Role, double> role_loss_weights;
    EffectsCfg effects;
    std::map<Role, int> role_unlock_level;   // minimum landing craft tech level that unlocks a role (1 when missing)

    // Assault
    double admin_capacity_pct = 1.00;
    double combat_capacity_pct = 0.75;
    double launch_distance_nm = 25.0;
    double sea_sustainment_days = 15.0;
    double sea_attrition_per_day = 0.08;   // fraction of the maximum organisation an embarked division loses per day beyond the sea sustainment
    std::map<Role, int> wave_assignment;
    double mv22_hours_base = 6.0;
    double lcac_hours_base = 12.0;
    double aav_acv_hours_base = 16.0;
};

inline std::string default_config_path() {
    Dl_info di;
    if (dladdr((void *)&default_config_path, &di) && di.dli_fname) {
        std::string p = di.dli_fname;
        size_t sl = p.rfind('/');
        if (sl != std::string::npos) {
            return p.substr(0, sl) + "/data/meu_config.json";
        }
    }
    return "plugins/amphibious-ops/data/meu_config.json";
}

inline std::string user_override_config_path() {
    const char *h = getenv("HOME");
    return std::string(h ? h : "/tmp") + "/Documents/Paradox Interactive/Hearts of Iron IV/meu_config.json";
}

inline bool load_config_from_file(const std::string &path, Config &cfg) {
    json::Value root;
    std::string err;
    if (!json::parse_file(path, root, &err) || !root.is_object()) {
        cfg.last_error = err.empty() ? "root must be an object" : err;
        return false;
    }

    Config next;
    next.loaded_from = path;

    if (const json::Value *roles_v = root.get("roles")) {
        if (roles_v->is_object()) {
            for (const auto &kv : roles_v->obj) {
                Role r = parse_role(kv.first);
                if (r == Role::NONE) continue;
                RoleRule rr;
                rr.role = r;
                rr.is_predominance = (kv.second.get_string("kind") == "predominance");
                rr.min_ratio = kv.second.get_double("min_ratio", 0.5);
                rr.min_units = kv.second.get_int("min_units", 1);
                rr.loc_key = kv.second.get_string("loc_key");
                next.roles[r] = rr;
            }
        }
    }

    if (const json::Value *ar = root.get("amphibious_rule")) {
        next.line_only = ar->get_bool("line_only", true);
        next.allow_engine_marines_flag = ar->get_bool("allow_engine_marines_flag", true);
        next.allow_engine_parachuted_flag = ar->get_bool("allow_engine_parachuted_flag", false);
        if (const json::Value *cap = ar->get("capable_subunits")) {
            for (const auto &e : cap->arr) if (e.is_string()) next.capable_subunits.insert(e.sval);
        }
        if (const json::Value *forb = ar->get("forbidden_subunits")) {
            for (const auto &e : forb->arr) if (e.is_string()) next.forbidden_subunits.insert(e.sval);
        }
    }

    if (const json::Value *subs = root.get("subunits")) {
        if (subs->is_object()) {
            for (const auto &kv : subs->obj) {
                SubUnitRule sr;
                if (const json::Value *ac = kv.second.get("amphibious_capable")) {
                    sr.has_amphib_override = ac->is_bool();
                    sr.amphibious_capable = ac->as_bool(false);
                }
                if (const json::Value *rt = kv.second.get("role_tags")) {
                    for (const auto &e : rt->arr) {
                        Role r = parse_role(e.as_string());
                        if (r != Role::NONE) sr.role_tags.push_back(r);
                    }
                }
                if (const json::Value *rw = kv.second.get("role_weights")) {
                    for (const auto &wkv : rw->obj) {
                        Role r = parse_role(wkv.first);
                        if (r != Role::NONE) sr.role_weights[r] = wkv.second.as_double(0.0);
                    }
                }
                if (const json::Value *pr = kv.second.get("presence")) {
                    for (const auto &pkv : pr->obj) {
                        Role r = parse_role(pkv.first);
                        if (r != Role::NONE) sr.presence[r] = pkv.second.as_int(0);
                    }
                }
                sr.equiv_width = kv.second.get_double("equiv_width", 0.0);
                next.subunits[kv.first] = std::move(sr);
            }
        }
    }

    if (const json::Value *ru = root.get("role_unlock")) {
        for (const auto &kv : ru->obj) {
            if (kv.first.empty() || kv.first[0] == '_') continue;
            Role r = parse_role(kv.first);
            if (r != Role::NONE) next.role_unlock_level[r] = kv.second.as_int(1);
        }
    }

    if (const json::Value *tc = root.get("tech_width_caps")) {
        if (const json::Value *t2l = tc->get("tech_to_level")) {
            for (const auto &kv : t2l->obj) next.tech_to_level[kv.first] = kv.second.as_int(0);
        }
        if (const json::Value *lc = tc->get("level_caps")) {
            for (const auto &kv : lc->obj) next.level_caps[atoi(kv.first.c_str())] = kv.second.as_int(0);
        }
        next.min_cap_when_enabled = tc->get_int("min_cap_when_enabled", 4);
    }

    if (const json::Value *recs = root.get("recipes")) {
        for (const auto &kv : recs->obj) {
            Recipe rec;
            rec.id = kv.first;
            rec.name = kv.second.get_string("name", kv.first);
            if (const json::Value *req = kv.second.get("required")) {
                for (const auto &e : req->arr) {
                    Role r = parse_role(e.as_string());
                    if (r != Role::NONE) rec.required.push_back(r);
                }
            }
            if (const json::Value *opt = kv.second.get("optional")) {
                for (const auto &e : opt->arr) {
                    Role r = parse_role(e.as_string());
                    if (r != Role::NONE) rec.optional.push_back(r);
                }
            }
            next.recipes[kv.first] = std::move(rec);
        }
    }

    if (const json::Value *sm = root.get("ship_modules")) {
        next.requires_well_deck_for_armor = sm->get_bool("requires_well_deck_for_armor", true);
        next.requires_vehicle_deck_for_armor = sm->get_bool("requires_vehicle_deck_for_armor", true);
        auto parse_mod = [](const json::Value &v) {
            ModuleSlotSpec m;
            m.aviation = v.get_int("aviation", 0);
            m.troops = v.get_int("troops", 0);
            m.heavy = v.get_int("heavy", 0);
            m.well_deck = v.get_bool("well_deck", false);
            m.vehicle_deck = v.get_bool("vehicle_deck", false);
            m.flight_deck = v.get_bool("flight_deck", false);
            m.legacy_lift = v.get_double("legacy_lift", 0.0);
            return m;
        };
        if (const json::Value *hb = sm->get("hull_bonus_per_tier")) {
            for (const auto &kv : hb->obj) next.hull_bonus[kv.first] = parse_mod(kv.second);
        }
        if (const json::Value *ms = sm->get("modules")) {
            for (const auto &kv : ms->obj) next.modules[kv.first] = parse_mod(kv.second);
        }
    }

    if (const json::Value *co = root.get("cohesion")) {
        next.cohesion_initial = co->get_double("initial", 100.0);
        next.near_km = co->get_double("near_km", 50.0);
        next.mid_km = co->get_double("mid_km", 150.0);
        next.grace_days = co->get_double("grace_days", 3.0);
        next.gain_per_day = co->get_double("gain_per_day", 6.0);
        next.decay_per_day = co->get_double("decay_per_day", 8.0);
        next.command_loss_decay_mult = co->get_double("command_loss_decay_mult", 1.5);
        next.present_strength_threshold = co->get_double("present_strength_threshold", 0.50);
        if (const json::Value *rw = co->get("role_weights")) {
            for (const auto &kv : rw->obj) {
                Role r = parse_role(kv.first);
                if (r != Role::NONE) next.role_loss_weights[r] = kv.second.as_double(1.0);
            }
        }
    }

    if (const json::Value *as = root.get("assault")) {
        next.admin_capacity_pct = as->get_double("admin_capacity_pct", 1.00);
        next.combat_capacity_pct = as->get_double("combat_capacity_pct", 0.75);
        next.launch_distance_nm = as->get_double("launch_distance_nm", 25.0);
        next.sea_sustainment_days = as->get_double("sea_sustainment_days", 15.0);
        next.sea_attrition_per_day = as->get_double("sea_attrition_per_day", 0.08);
        if (const json::Value *wa = as->get("wave_assignment")) {
            for (const auto &kv : wa->obj) {
                Role r = parse_role(kv.first);
                if (r != Role::NONE) next.wave_assignment[r] = kv.second.as_int(2);
            }
        }
        if (const json::Value *cn = as->get("connectors")) {
            next.mv22_hours_base = cn->get_double("mv22_hours_base", 6.0);
            next.lcac_hours_base = cn->get_double("lcac_hours_base", 12.0);
            next.aav_acv_hours_base = cn->get_double("aav_acv_hours_base", 16.0);
        }
    }

    if (const json::Value *ef = root.get("effects")) {
        EffectsCfg &E = next.effects;
        E.secondary_weight = ef->get_double("secondary_weight", 0.5);
        E.extra_unit_factor = ef->get_double("extra_unit_factor", 0.35);
        E.max_units = ef->get_int("max_units", 3);
        E.recipe_incomplete_mult = ef->get_double("recipe_incomplete_mult", 0.5);
        E.support_without_role_mult = ef->get_double("support_without_role_mult", 0.5);
        E.beachhead_hours = ef->get_double("beachhead_hours", 72.0);
        E.landing_window_hours = ef->get_double("landing_window_hours", 48.0);
        E.support_needs_role = parse_role(ef->get_string("support_needs_role", "LOGISTICS"));
        auto read_map = [](const json::Value *v, EffectMap &m) { if (v && v->is_object()) for (const auto &kv : v->obj) if (kv.second.is_number()) m[kv.first] = kv.second.nval; };
        if (const json::Value *so = ef->get("stat_order")) for (const auto &e : so->arr) if (e.is_string()) E.stat_order.push_back(e.sval);
        if (const json::Value *st = ef->get("stats")) for (const auto &kv : st->obj) {
            StatInfo si; si.unit = kv.second.get_string("unit", "pct"); si.good_up = kv.second.get_string("good", "up") != "down"; si.implemented = kv.second.get_bool("implemented", false);
            E.stats[kv.first] = si; if (std::find(E.stat_order.begin(), E.stat_order.end(), kv.first) == E.stat_order.end()) E.stat_order.push_back(kv.first);
        }
        if (const json::Value *rl = ef->get("roles")) for (const auto &kv : rl->obj) {
            Role r = parse_role(kv.first); if (r == Role::NONE) continue;
            RoleEffects re; read_map(kv.second.get("present"), re.present); read_map(kv.second.get("missing"), re.missing); E.roles[r] = re;
        }
        if (const json::Value *sp = ef->get("support_ships")) for (const auto &e : sp->arr) {
            SupportRule sr; sr.prefix = e.get_string("prefix", ""); sr.max_ships = e.get_int("max_ships", 3); sr.tier_scale = e.get_double("tier_scale", 0.5); read_map(e.get("per_ship"), sr.per_ship);
            if (!sr.prefix.empty()) E.support.push_back(sr);
        }
    }

    next.loaded = true;
    cfg = std::move(next);
    return true;
}

inline bool load_config_default_or_user(Config &cfg) {
    std::string u = user_override_config_path();
    std::ifstream tst(u);
    if (tst.good() && load_config_from_file(u, cfg)) return true;
    return load_config_from_file(default_config_path(), cfg);
}

struct TemplateSlot {
    std::string id;
    bool is_line = true;       // false for divisional or regimental support
    double combat_width = 0.0; // unit combat_width
    int count = 1;
    bool engine_marines = false;
    bool engine_parachuted = false;
};

struct RoleVerdict {
    Role role = Role::NONE;
    bool eligible = false;
    double share = 0.0;      // 0..1 for predominance roles
    int unit_count = 0;      // count for presence roles
    std::string reason;      // why eligible or ineligible
};

struct TemplateEval {
    bool amphibious_capable = false;
    std::vector<std::string> offending_battalions;
    int line_battalion_count = 0;
    double total_combat_width = 0.0;
    double line_combat_width = 0.0;
    int width_cap = 0;
    bool embarkable_assault = false;
    std::map<Role, RoleVerdict> verdicts;
};

inline bool is_subunit_amphib_capable(const Config &cfg, const TemplateSlot &s) {
    if (cfg.forbidden_subunits.count(s.id)) return false;
    if (cfg.capable_subunits.count(s.id)) return true;
    auto it = cfg.subunits.find(s.id);
    if (it != cfg.subunits.end() && it->second.has_amphib_override) {
        return it->second.amphibious_capable;
    }
    if (cfg.allow_engine_marines_flag && s.engine_marines) return true;
    if (cfg.allow_engine_parachuted_flag && s.engine_parachuted) return true;
    return false;
}

inline int width_cap_for_level(const Config &cfg, int tech_level, int national_delta) {
    int base = 0;
    auto it = cfg.level_caps.find(tech_level);
    if (it != cfg.level_caps.end()) base = it->second;
    else if (tech_level > 0 && !cfg.level_caps.empty()) base = cfg.level_caps.rbegin()->second;
    if (base <= 0) return 0;
    int cap = base + national_delta;
    return cap < cfg.min_cap_when_enabled ? cfg.min_cap_when_enabled : cap;
}

inline TemplateEval evaluate_template(const Config &cfg, const std::vector<TemplateSlot> &slots, int tech_level, int national_width_delta = 0) {
    TemplateEval ev;
    ev.width_cap = width_cap_for_level(cfg, tech_level, national_width_delta);

    bool all_line_capable = true;
    std::map<Role, double> pred_num;
    std::map<Role, double> pred_den_extra;
    std::map<Role, int> pres_cnt;

    for (const TemplateSlot &s : slots) {
        if (s.count <= 0) continue;
        double cw_total = s.combat_width * (double)s.count;
        ev.total_combat_width += cw_total;
        if (s.is_line) {
            ev.line_battalion_count += s.count;
            ev.line_combat_width += cw_total;
            if (!is_subunit_amphib_capable(cfg, s)) {
                all_line_capable = false;
                if (std::find(ev.offending_battalions.begin(), ev.offending_battalions.end(), s.id) == ev.offending_battalions.end()) {
                    ev.offending_battalions.push_back(s.id);
                }
            }
        }

        auto it = cfg.subunits.find(s.id);
        if (it == cfg.subunits.end()) continue;
        const SubUnitRule &sr = it->second;

        for (const auto &pkv : sr.presence) {
            pres_cnt[pkv.first] += pkv.second * s.count;
        }
        for (const auto &wkv : sr.role_weights) {
            double w = (s.is_line ? s.combat_width : sr.equiv_width) * (double)s.count;
            if (w > 0.0) {
                pred_num[wkv.first] += w * wkv.second;
                if (!s.is_line) pred_den_extra[wkv.first] += w;
            }
        }
    }

    ev.amphibious_capable = (ev.line_battalion_count > 0) && all_line_capable;
    ev.embarkable_assault = ev.amphibious_capable && ev.width_cap > 0 && (ev.total_combat_width <= (double)ev.width_cap + 1e-6);

    for (int ri = 1; ri < (int)Role::COUNT; ri++) {
        Role r = (Role)ri;
        RoleVerdict rv;
        rv.role = r;
        auto rit = cfg.roles.find(r);
        if (rit == cfg.roles.end()) {
            rv.eligible = false;
            rv.reason = "Role missing from config";
            ev.verdicts[r] = rv;
            continue;
        }
        const RoleRule &rr = rit->second;
        if (rr.is_predominance) {
            double den = ev.line_combat_width + pred_den_extra[r];
            rv.share = den > 1e-9 ? (pred_num[r] / den) : 0.0;
            rv.eligible = (ev.line_battalion_count > 0) && (rv.share + 1e-9 >= rr.min_ratio);
            char buf[160];
            snprintf(buf, sizeof buf, "%.0f%% (req >= %.0f%%)", rv.share * 100.0, rr.min_ratio * 100.0);
            rv.reason = buf;
        } else {
            rv.unit_count = pres_cnt[r];
            rv.eligible = rv.unit_count >= rr.min_units;
            char buf[160];
            snprintf(buf, sizeof buf, "%d unit(s) (req >= %d)", rv.unit_count, rr.min_units);
            rv.reason = buf;
        }
        ev.verdicts[r] = rv;
    }

    return ev;
}

inline int role_unlock_level(const Config &cfg, Role r) {
    auto it = cfg.role_unlock_level.find(r);
    return it == cfg.role_unlock_level.end() ? 1 : it->second;
}

// A country that has its own recipe (a doctrine: USA, ENG, BRA, SOV, CHI) has the roles of that recipe unlocked from the start; every other role needs the landing craft tech level.
inline bool country_has_doctrine(const Config &cfg, const std::string &tag) {
    return !tag.empty() && tag != "DEFAULT" && cfg.recipes.count(tag) > 0;
}

inline bool role_unlocked(const Config &cfg, Role r, int tech_level, const std::string &country_tag) {
    if (r == Role::NONE) return false;
    if (country_has_doctrine(cfg, country_tag)) {
        const Recipe &rec = cfg.recipes.at(country_tag);
        for (Role x : rec.required) if (x == r) return true;
        for (Role x : rec.optional) if (x == r) return true;
    }
    return tech_level >= role_unlock_level(cfg, r);
}

inline const Recipe *find_recipe(const Config &cfg, const std::string &tag) {
    auto it = cfg.recipes.find(tag);
    if (it != cfg.recipes.end()) return &it->second;
    it = cfg.recipes.find("DEFAULT");
    return it == cfg.recipes.end() ? nullptr : &it->second;
}

struct ShipSlots {
    int aviation = 0;
    int troops = 0;
    int heavy = 0;           // heavy vehicle/armor slots usable only if well_deck && vehicle_deck (when configured)
    int raw_heavy = 0;
    bool has_well_deck = false;
    bool has_vehicle_deck = false;
    bool has_flight_deck = false;
    double legacy_lift = 0.0;
};

inline ShipSlots compute_ship_slots(const Config &cfg, const std::string &hull_id, const std::vector<std::string> &module_ids) {
    ShipSlots out;
    bool is_amphib_ship = cfg.hull_bonus.count(hull_id) > 0;
    if (!is_amphib_ship) {
        for (const std::string &mid : module_ids) {
            auto it = cfg.modules.find(mid);
            if (it == cfg.modules.end()) continue;
            const ModuleSlotSpec &m = it->second;
            if (m.troops > 0 || m.well_deck || m.vehicle_deck) { is_amphib_ship = true; break; }
        }
    }
    if (!is_amphib_ship) return out;
    bool any_amphib_module = false;
    for (const std::string &mid : module_ids) {
        auto it = cfg.modules.find(mid);
        if (it == cfg.modules.end()) continue;
        const ModuleSlotSpec &m = it->second;
        any_amphib_module = true;
        out.aviation += m.aviation;
        out.troops += m.troops;
        out.raw_heavy += m.heavy;
        out.has_well_deck |= m.well_deck;
        out.has_vehicle_deck |= m.vehicle_deck;
        out.has_flight_deck |= m.flight_deck;
        out.legacy_lift += m.legacy_lift;
    }
    if (any_amphib_module) {
        auto hit = cfg.hull_bonus.find(hull_id);
        if (hit != cfg.hull_bonus.end()) {
            out.aviation += hit->second.aviation;
            out.troops += hit->second.troops;
            out.raw_heavy += hit->second.heavy;
            out.legacy_lift += hit->second.legacy_lift;
        }
    }
    bool armor_ok = (!cfg.requires_well_deck_for_armor || out.has_well_deck) &&
                    (!cfg.requires_vehicle_deck_for_armor || out.has_vehicle_deck);
    out.heavy = armor_ok ? out.raw_heavy : 0;
    return out;
}

}  // namespace meu
}  // namespace amph
