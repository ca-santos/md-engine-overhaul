// meu_group.h: Grupo MEU entity, recipe slot matching, member management, sea/land icon policy, and persistence.
// Pure C++17 logic driven by meu_config.json (no direct engine memory pointers).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "meu_data.h"

namespace amph {
namespace meu {

enum class EmbarkMode {
    ADMIN = 0,
    COMBAT = 1
};

inline const char *embark_mode_key(EmbarkMode m) {
    return m == EmbarkMode::COMBAT ? "COMBAT" : "ADMIN";
}

inline EmbarkMode parse_embark_mode(const std::string &s) {
    return (s == "COMBAT") ? EmbarkMode::COMBAT : EmbarkMode::ADMIN;
}

struct GroupMember {
    uint64_t unit_key = 0;
    uint64_t template_id = 0;
    std::string name;
    Role primary_role = Role::NONE;
    Role secondary_role = Role::NONE;
    Role assigned_slot_role = Role::NONE;   // the recipe slot this division currently fills
    double combat_width = 0.0;
    double transport_weight = 0.0;
    bool amphibious_capable = false;
    bool embarkable_assault = false;
    bool is_zeroed_shell = false;           // true while rebuilding at home port after reaching 0 strength
    int home_port_id = 0;
};

struct RecipeFit {
    bool recipe_found = false;
    bool ready = false;                     // all required recipe roles filled by eligible members
    std::vector<Role> filled_required;
    std::vector<Role> missing_required;
    std::vector<Role> filled_optional;
    std::vector<Role> unfilled_optional;
};

struct MeuGroup {
    uint64_t id = 0;
    std::string name;
    std::string recipe_id = "DEFAULT";
    int owner_tag = 0;
    uint64_t commander_key = 0;
    uint64_t army_group_key = 0;            // unified COrdersGroup key
    uint64_t task_force_key = 0;            // supporting ARG task force key (0 if unlinked)
    std::vector<uint64_t> ship_keys;        // reserved ships in ARG
    std::vector<GroupMember> members;
    double cohesion = 100.0;                // 0..100
    double away_hours = 0.0;                // hours spent > mid_km from anchor
    int anchor_province_id = 0;
    int home_port_id = 0;
    EmbarkMode embark_mode = EmbarkMode::COMBAT;
};

struct GroupRegistry {
    uint64_t next_id = 1;
    std::map<uint64_t, MeuGroup> groups;
};

inline bool role_in_recipe(const Recipe &rec, Role r) {
    if (r == Role::NONE) return false;
    for (Role req : rec.required) if (req == r) return true;
    for (Role opt : rec.optional) if (opt == r) return true;
    return false;
}

inline Role resolve_slot_role_for_member(const Recipe &rec, const GroupMember &m, const std::vector<GroupMember> &existing) {
    auto count_in_slot = [&](Role slot) {
        int c = 0;
        for (const auto &em : existing) {
            if (em.unit_key != m.unit_key && em.assigned_slot_role == slot) c++;
        }
        return c;
    };

    // Pass 1: fill an empty required slot with primary role, then secondary role
    for (Role req : rec.required) {
        if (m.primary_role == req && count_in_slot(req) == 0) return req;
    }
    for (Role req : rec.required) {
        if (m.secondary_role == req && count_in_slot(req) == 0) return req;
    }

    // Pass 2: fill an empty optional slot with primary role, then secondary role
    for (Role opt : rec.optional) {
        if (m.primary_role == opt && count_in_slot(opt) == 0) return opt;
    }
    for (Role opt : rec.optional) {
        if (m.secondary_role == opt && count_in_slot(opt) == 0) return opt;
    }

    // Pass 3: reinforce an already-filled slot of the recipe (if primary/secondary belongs to recipe)
    if (role_in_recipe(rec, m.primary_role)) return m.primary_role;
    if (role_in_recipe(rec, m.secondary_role)) return m.secondary_role;
    return Role::NONE;
}

inline RecipeFit evaluate_group_recipe(const Config &cfg, const MeuGroup &grp) {
    RecipeFit fit;
    if (grp.recipe_id == "CUSTOM") { fit.recipe_found = true; fit.ready = true; return fit; }   // no recipe: nothing is required
    const Recipe *rec = find_recipe(cfg, grp.recipe_id);
    if (!rec) return fit;
    fit.recipe_found = true;

    std::map<Role, int> active_counts;
    for (const auto &m : grp.members) {
        if (m.is_zeroed_shell) continue;
        Role sr = m.assigned_slot_role != Role::NONE ? m.assigned_slot_role : resolve_slot_role_for_member(*rec, m, grp.members);
        if (sr != Role::NONE) active_counts[sr]++;
    }

    for (Role req : rec->required) {
        if (active_counts[req] > 0) fit.filled_required.push_back(req);
        else fit.missing_required.push_back(req);
    }
    for (Role opt : rec->optional) {
        if (active_counts[opt] > 0) fit.filled_optional.push_back(opt);
        else fit.unfilled_optional.push_back(opt);
    }
    fit.ready = fit.missing_required.empty();
    return fit;
}

inline uint64_t create_group(GroupRegistry &reg, const Config &cfg, int owner_tag, const std::string &recipe_id, const std::string &name = "") {
    MeuGroup g;
    g.id = reg.next_id++;
    const Recipe *rec = find_recipe(cfg, recipe_id);
    g.recipe_id = recipe_id == "CUSTOM" ? "CUSTOM" : (rec ? rec->id : "DEFAULT");
    g.owner_tag = owner_tag;
    g.cohesion = cfg.cohesion_initial;
    if (!name.empty()) {
        g.name = name;
    } else {
        std::string base = (recipe_id == "CUSTOM") ? std::string("Custom Expeditionary Unit") : (rec ? rec->name : std::string("Expeditionary Unit"));
        g.name = base + " #" + std::to_string(g.id);
    }
    reg.groups[g.id] = std::move(g);
    return reg.next_id - 1;
}

inline MeuGroup *find_group(GroupRegistry &reg, uint64_t group_id) {
    auto it = reg.groups.find(group_id);
    return it == reg.groups.end() ? nullptr : &it->second;
}

inline MeuGroup *find_group_of_unit(GroupRegistry &reg, uint64_t unit_key) {
    if (!unit_key) return nullptr;
    for (auto &kv : reg.groups) {
        for (const auto &m : kv.second.members) {
            if (m.unit_key == unit_key) return &kv.second;
        }
    }
    return nullptr;
}

inline MeuGroup *find_group_of_tf(GroupRegistry &reg, uint64_t tf_key) {
    if (!tf_key) return nullptr;
    for (auto &kv : reg.groups) {
        if (kv.second.task_force_key == tf_key) return &kv.second;
    }
    return nullptr;
}

// Admission: a division needs a role (primary or secondary) that is unlocked for its owner. The recipe is a preset, not a filter: a role that is not in the recipe still joins (as an extra slot),
// and the recipe id "CUSTOM" has no recipe at all (any unlocked role). `unlocked` null = every role is unlocked (offline tests).
inline bool assign_member(GroupRegistry &reg, const Config &cfg, uint64_t group_id, const GroupMember &candidate, std::string *reason_out = nullptr, const std::set<Role> *unlocked = nullptr) {
    auto set_reason = [&](const std::string &r) { if (reason_out) *reason_out = r; };
    MeuGroup *grp = find_group(reg, group_id);
    if (!grp) { set_reason("Expeditionary Unit not found"); return false; }
    if (!candidate.unit_key) { set_reason("Invalid division key"); return false; }

    if (MeuGroup *cur = find_group_of_unit(reg, candidate.unit_key)) {
        if (cur->id != group_id) {
            set_reason("Division already belongs to another Expeditionary Unit (" + cur->name + ")");
            return false;
        }
    }

    if (candidate.primary_role == Role::NONE && candidate.secondary_role == Role::NONE) {
        set_reason("Division has no role: choose one in the Division Designer");
        return false;
    }
    auto ok_role = [&](Role r) { return r != Role::NONE && (!unlocked || unlocked->count(r) > 0); };
    if (!ok_role(candidate.primary_role) && !ok_role(candidate.secondary_role)) {
        Role r = candidate.primary_role != Role::NONE ? candidate.primary_role : candidate.secondary_role;
        set_reason(std::string("Role ") + role_key(r) + " is locked (landing craft tech level " + std::to_string(role_unlock_level(cfg, r)) + ")");
        return false;
    }
    GroupMember usable = candidate;   // only unlocked roles count
    if (!ok_role(usable.primary_role)) usable.primary_role = Role::NONE;
    if (!ok_role(usable.secondary_role)) usable.secondary_role = Role::NONE;

    Role slot = Role::NONE;
    if (grp->recipe_id != "CUSTOM") {
        const Recipe *rec = find_recipe(cfg, grp->recipe_id);
        if (!rec) { set_reason("Recipe not found in config"); return false; }
        slot = resolve_slot_role_for_member(*rec, usable, grp->members);
    }
    if (slot == Role::NONE) slot = usable.primary_role != Role::NONE ? usable.primary_role : usable.secondary_role;   // outside the recipe or no recipe: its own role

    GroupMember m = candidate;
    m.assigned_slot_role = slot;

    for (auto &existing : grp->members) {
        if (existing.unit_key == m.unit_key) {
            existing = m;
            set_reason("Updated in slot " + std::string(role_key(slot)));
            return true;
        }
    }
    grp->members.push_back(std::move(m));
    set_reason("Assigned to slot " + std::string(role_key(slot)));
    return true;
}

// Detach a division from its MEU group; voluntary or forced detach reduces group cohesion.
inline bool detach_member(GroupRegistry &reg, const Config &cfg, uint64_t group_id, uint64_t unit_key, double cohesion_drop = 15.0) {
    MeuGroup *grp = find_group(reg, group_id);
    if (!grp) return false;
    for (size_t i = 0; i < grp->members.size(); i++) {
        if (grp->members[i].unit_key == unit_key) {
            Role lost_role = grp->members[i].assigned_slot_role;
            grp->members.erase(grp->members.begin() + (long)i);
            double mult = 1.0;
            auto it = cfg.role_loss_weights.find(lost_role);
            if (it != cfg.role_loss_weights.end()) mult = it->second;
            grp->cohesion = std::max(0.0, grp->cohesion - cohesion_drop * mult);
            return true;
        }
    }
    return false;
}

inline bool disband_group(GroupRegistry &reg, uint64_t group_id) {
    return reg.groups.erase(group_id) > 0;
}

// Sea vs land map icon rule (owner decision 4.1):
// Single MEU counter/chip only when embarked at sea; on land divisions show normal separate icons.
inline bool should_hide_individual_map_icon(bool is_embarked_at_sea) {
    return is_embarked_at_sea;
}

// Plain-text sidecar persistence for MeuGroup registry.
inline std::string serialize_groups(const GroupRegistry &reg) {
    std::ostringstream os;
    os << "NEXT " << (unsigned long long)reg.next_id << "\n";
    for (const auto &kv : reg.groups) {
        const MeuGroup &g = kv.second;
        os << "GRP\t" << (unsigned long long)g.id << "\t" << g.owner_tag << "\t"
           << g.recipe_id << "\t" << (unsigned long long)g.commander_key << "\t"
           << (unsigned long long)g.army_group_key << "\t" << (unsigned long long)g.task_force_key << "\t"
           << g.cohesion << "\t" << g.away_hours << "\t" << g.anchor_province_id << "\t"
           << g.home_port_id << "\t" << embark_mode_key(g.embark_mode) << "\t" << g.name << "\n";
        for (uint64_t sk : g.ship_keys) {
            os << "SHP\t" << (unsigned long long)g.id << "\t" << (unsigned long long)sk << "\n";
        }
        for (const auto &m : g.members) {
            os << "MEM\t" << (unsigned long long)g.id << "\t" << (unsigned long long)m.unit_key << "\t"
               << (unsigned long long)m.template_id << "\t" << role_key(m.primary_role) << "\t"
               << role_key(m.secondary_role) << "\t" << role_key(m.assigned_slot_role) << "\t"
               << m.combat_width << "\t" << m.transport_weight << "\t"
               << (m.amphibious_capable ? 1 : 0) << "\t" << (m.embarkable_assault ? 1 : 0) << "\t"
               << (m.is_zeroed_shell ? 1 : 0) << "\t" << m.home_port_id << "\t" << m.name << "\n";
        }
    }
    return os.str();
}

inline void deserialize_groups(const std::string &text, GroupRegistry &reg) {
    reg = GroupRegistry{};
    std::istringstream is(text);
    std::string line;
    while (std::getline(is, line)) {
        if (line.empty()) continue;
        if (line.rfind("NEXT ", 0) == 0) {
            uint64_t nid = strtoull(line.c_str() + 5, nullptr, 10);
            if (nid > 0) reg.next_id = nid;
            continue;
        }
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '\t')) cols.push_back(item);
        if (cols.empty()) continue;

        if (cols[0] == "GRP" && cols.size() >= 13) {
            MeuGroup g;
            g.id = strtoull(cols[1].c_str(), nullptr, 10);
            g.owner_tag = atoi(cols[2].c_str());
            g.recipe_id = cols[3];
            g.commander_key = strtoull(cols[4].c_str(), nullptr, 10);
            g.army_group_key = strtoull(cols[5].c_str(), nullptr, 10);
            g.task_force_key = strtoull(cols[6].c_str(), nullptr, 10);
            g.cohesion = atof(cols[7].c_str());
            g.away_hours = atof(cols[8].c_str());
            g.anchor_province_id = atoi(cols[9].c_str());
            g.home_port_id = atoi(cols[10].c_str());
            g.embark_mode = parse_embark_mode(cols[11]);
            g.name = cols[12];
            if (g.id >= reg.next_id) reg.next_id = g.id + 1;
            reg.groups[g.id] = std::move(g);
        } else if (cols[0] == "SHP" && cols.size() >= 3) {
            uint64_t gid = strtoull(cols[1].c_str(), nullptr, 10);
            uint64_t sk = strtoull(cols[2].c_str(), nullptr, 10);
            if (MeuGroup *g = find_group(reg, gid)) g->ship_keys.push_back(sk);
        } else if (cols[0] == "MEM" && cols.size() >= 14) {
            uint64_t gid = strtoull(cols[1].c_str(), nullptr, 10);
            if (MeuGroup *g = find_group(reg, gid)) {
                GroupMember m;
                m.unit_key = strtoull(cols[2].c_str(), nullptr, 10);
                m.template_id = strtoull(cols[3].c_str(), nullptr, 10);
                m.primary_role = parse_role(cols[4]);
                m.secondary_role = parse_role(cols[5]);
                m.assigned_slot_role = parse_role(cols[6]);
                m.combat_width = atof(cols[7].c_str());
                m.transport_weight = atof(cols[8].c_str());
                m.amphibious_capable = (atoi(cols[9].c_str()) != 0);
                m.embarkable_assault = (atoi(cols[10].c_str()) != 0);
                m.is_zeroed_shell = (atoi(cols[11].c_str()) != 0);
                m.home_port_id = atoi(cols[12].c_str());
                m.name = cols[13];
                g->members.push_back(std::move(m));
            }
        }
    }
}

}  // namespace meu
}  // namespace amph
