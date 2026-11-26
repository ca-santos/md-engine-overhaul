// Offline unit tests for meu_group.h (Phase 4).
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/meu_group.h"

using namespace amph::meu;

int main() {
    Config cfg;
    assert(load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg));

    GroupRegistry reg;
    uint64_t gid = create_group(reg, cfg, 133, "USA", "31st MEU");
    assert(gid == 1);

    // USA requires AVIATION, INFANTRY, ARMOR; optional RAID, FIRES
    GroupMember inf{0x101, 1, "BLT 1/4", Role::INFANTRY, Role::NONE, Role::NONE, 12.0, 2.2, true, true, false, 1562};
    GroupMember arm{0x102, 2, "LAR Det", Role::ARMOR, Role::INFANTRY, Role::NONE, 4.0, 1.4, true, true, false, 1562};
    GroupMember avn{0x103, 3, "VMM-262", Role::AVIATION, Role::NONE, Role::NONE, 4.0, 2.0, true, true, false, 1562};
    GroupMember cmd{0x104, 4, "CE HQ", Role::COMMAND, Role::NONE, Role::NONE, 2.0, 0.5, true, true, false, 1562};
    GroupMember raid{0x105, 5, "Recon", Role::RAID, Role::INFANTRY, Role::NONE, 4.0, 0.8, true, true, false, 1562};

    std::string reason;
    assert(assign_member(reg, cfg, gid, inf, &reason));
    assert(assign_member(reg, cfg, gid, arm, &reason));
    assert(!evaluate_group_recipe(cfg, *find_group(reg, gid)).ready); // missing AVIATION

    assert(assign_member(reg, cfg, gid, avn, &reason));
    RecipeFit fit = evaluate_group_recipe(cfg, *find_group(reg, gid));
    assert(fit.ready);
    assert(fit.missing_required.empty());

    // The recipe is a preset, not a filter: the USA recipe has no COMMAND slot, the division still joins as an extra slot
    assert(assign_member(reg, cfg, gid, cmd, &reason));
    assert(find_group(reg, gid)->members.back().assigned_slot_role == Role::COMMAND);
    assert(detach_member(reg, cfg, gid, 0x104, 0.0));
    // A division without any role is refused (roles are mandatory)
    GroupMember norole{0x106, 6, "No role", Role::NONE, Role::NONE, Role::NONE, 4.0, 1.0, true, true, false, 1562};
    assert(!assign_member(reg, cfg, gid, norole, &reason));
    // RAID matches optional RAID slot
    assert(assign_member(reg, cfg, gid, raid, &reason));

    // Locked roles: a country without the tech (set of unlocked roles) cannot use ARMOR; its INFANTRY division joins, the ARMOR-only one is refused
    {
        std::set<Role> unlocked = {Role::INFANTRY, Role::COMMAND};
        uint64_t gc = create_group(reg, cfg, 5, "CUSTOM");
        assert(find_group(reg, gc)->recipe_id == "CUSTOM");
        GroupMember armonly{0x201, 7, "Armor only", Role::ARMOR, Role::NONE, Role::NONE, 4.0, 1.4, true, true, false, 1562};
        GroupMember infonly{0x202, 8, "Inf only", Role::INFANTRY, Role::NONE, Role::NONE, 4.0, 1.4, true, true, false, 1562};
        GroupMember armsec{0x203, 9, "Armor then infantry", Role::ARMOR, Role::INFANTRY, Role::NONE, 4.0, 1.4, true, true, false, 1562};
        assert(!assign_member(reg, cfg, gc, armonly, &reason, &unlocked));
        assert(reason.find("locked") != std::string::npos);
        assert(assign_member(reg, cfg, gc, infonly, &reason, &unlocked));
        assert(assign_member(reg, cfg, gc, armsec, &reason, &unlocked));
        assert(find_group(reg, gc)->members.back().assigned_slot_role == Role::INFANTRY);   // the locked primary is ignored, the unlocked secondary counts
        assert(evaluate_group_recipe(cfg, *find_group(reg, gc)).ready);                     // CUSTOM: nothing required
        assert(disband_group(reg, gc));
    }
    // Role unlocking: tech levels from the config, doctrine countries have their recipe roles from the start
    assert(role_unlocked(cfg, Role::INFANTRY, 1, "XXX"));
    assert(!role_unlocked(cfg, Role::ARMOR, 2, "XXX"));
    assert(role_unlocked(cfg, Role::ARMOR, 3, "XXX"));
    assert(role_unlocked(cfg, Role::AVIATION, 0, "USA"));    // USA recipe: AVIATION from the start
    assert(!role_unlocked(cfg, Role::LOGISTICS, 0, "USA"));  // not in the USA recipe: needs level 2
    assert(!role_unlocked(cfg, Role::NONE, 5, "USA"));
    assert(country_has_doctrine(cfg, "SOV") && !country_has_doctrine(cfg, "DEFAULT") && !country_has_doctrine(cfg, "XXX"));

    // Duplicate assignment to another MEU blocked
    uint64_t gid2 = create_group(reg, cfg, 133, "USA", "24th MEU");
    assert(!assign_member(reg, cfg, gid2, inf, &reason));

    // Detach drops cohesion scaled by role weight
    double before = find_group(reg, gid)->cohesion;
    assert(detach_member(reg, cfg, gid, 0x105, 10.0));
    assert(find_group(reg, gid)->cohesion < before);

    // Sea vs land icon policy
    assert(should_hide_individual_map_icon(true));
    assert(!should_hide_individual_map_icon(false));

    // Round-trip serialization
    find_group(reg, gid)->ship_keys = {0x9001, 0x9002};
    find_group(reg, gid)->embark_mode = EmbarkMode::ADMIN;
    std::string dump = serialize_groups(reg);
    GroupRegistry reg2;
    deserialize_groups(dump, reg2);
    assert(reg2.groups.size() == 2);
    const MeuGroup *g1 = &reg2.groups[gid];
    assert(g1->name == "31st MEU");
    assert(g1->embark_mode == EmbarkMode::ADMIN);
    assert(g1->ship_keys.size() == 2);
    assert(g1->members.size() == 3);

    assert(disband_group(reg2, gid2));
    assert(reg2.groups.size() == 1);

    puts("meu_group tests: ok");
    return 0;
}
