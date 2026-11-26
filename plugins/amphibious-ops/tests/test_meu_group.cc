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

    // USA recipe does not have COMMAND, so COMMAND-only division is rejected
    assert(!assign_member(reg, cfg, gid, cmd, &reason));
    // RAID matches optional RAID slot
    assert(assign_member(reg, cfg, gid, raid, &reason));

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
