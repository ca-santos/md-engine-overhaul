#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

#include "../src/sl_toggle.h"

static bool contains_line(const std::vector<std::string> &lines, const std::string &needle) {
    return std::find(lines.begin(), lines.end(), needle) != lines.end();
}

int main() {
    sl_toggle::ParsedConfig cfg;
    std::vector<std::string> warns;

    // Missing file -> returns false, empty disabled set.
    assert(!sl_toggle::parse_config("/tmp/nonexistent_submods_conf_12345.conf", cfg, &warns));
    assert(cfg.disabled.empty());
    assert(cfg.sections.empty());
    assert(warns.empty());

    char tmp[] = "/tmp/test_sl_toggle_XXXXXX";
    int fd = mkstemp(tmp);
    assert(fd >= 0);
    FILE *fp = fdopen(fd, "wb");
    assert(fp != nullptr);
    const char *body =
        "\xEF\xBB\xBF"
        "# comment line\r\n"
        "; semicolon comment\r\n"
        "\r\n"
        "[submods]\r\n"
        "alternative-base-icons = on\r\n"
        "md-gameplay-tweaks     = on\r\n"
        "md-new-companies       = FALSE\r\n"
        "md-performance         = off # inline comment\r\n"
        "md-qol-ui              = disabled\r\n"
        "re-enabled             = off\r\n"
        "re-enabled             = YES\r\n"
        "bad-value              = maybe\r\n"
        "broken line without separator\r\n"
        "\r\n"
        "[md-gameplay-tweaks]\r\n"
        "NSB_border_conflicts = off\r\n"
        "max_civ_factories_per_contract = 25\r\n"
        "linear_xp_gain = off\r\n"
        "NDefines.NAir.ACE_EARN_CHANCE_BASE = 0.05\r\n"
        "\r\n"
        "[md-performance]\r\n"
        "bloom = on\r\n";
    std::fwrite(body, 1, std::strlen(body), fp);
    std::fclose(fp);

    assert(sl_toggle::parse_config(tmp, cfg, &warns));
    unlink(tmp);

    assert(cfg.disabled.count("md-new-companies") == 1);
    assert(cfg.disabled.count("md-performance") == 1);
    assert(cfg.disabled.count("md-qol-ui") == 1);
    assert(cfg.disabled.count("alternative-base-icons") == 0);
    assert(cfg.disabled.count("md-gameplay-tweaks") == 0);
    assert(cfg.disabled.count("re-enabled") == 0);
    assert(cfg.disabled.count("bad-value") == 0);
    assert(warns.size() == 2);

    std::set<std::string> enabled = {"alternative-base-icons", "md-gameplay-tweaks"};
    std::vector<std::string> ov_warns;
    std::vector<std::string> lua = sl_toggle::build_lua_overrides(cfg, enabled, &ov_warns);
    assert(ov_warns.empty());
    assert(contains_line(lua, "NDefines.NMarket.MAX_CIV_FACTORIES_PER_CONTRACT = 25"));
    assert(contains_line(lua, "NDefines.NMilitary.UNIT_LEADER_USE_NONLINEAR_XP_GAIN = true"));
    assert(contains_line(lua, "NDefines.NAir.ACE_EARN_CHANCE_BASE = 0.05"));
    // md-performance is disabled -> its bloom override must NOT be emitted.
    assert(!contains_line(lua, "NDefines.NGraphics.BLOOM_WIDTH = 1.5"));

    std::vector<sl_toggle::FileOverride> fovs = sl_toggle::build_file_overrides(cfg, enabled);
    assert(fovs.size() == 2);
    assert(fovs[0].rel_path == "common/decisions/categories/NSB_border_conflict.txt");
    assert(fovs[0].content.find("allowed = { always = no }") != std::string::npos);
    assert(fovs[1].rel_path == "common/decisions/categories/NSBP_border_conflict.txt");
    assert(fovs[1].content.find("allowed = { always = no }") != std::string::npos);

    std::printf("test_sl_toggle OK\n");
    return 0;
}
