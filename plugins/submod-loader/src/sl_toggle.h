#pragma once

#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace sl_toggle {

static inline std::string trim(const std::string &s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

static inline std::string lower_ascii(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static inline bool parse_bool(const std::string &raw, bool &out) {
    std::string v = lower_ascii(trim(raw));
    if (v == "off" || v == "false" || v == "0" || v == "no" || v == "disabled" || v == "disable") {
        out = false;
        return true;
    }
    if (v == "on" || v == "true" || v == "1" || v == "yes" || v == "enabled" || v == "enable") {
        out = true;
        return true;
    }
    return false;
}

static inline bool is_valid_number(const std::string &raw) {
    std::string s = trim(raw);
    if (s.empty()) return false;
    size_t i = 0;
    if (s[i] == '-' || s[i] == '+') i++;
    bool digits = false, dot = false;
    for (; i < s.size(); i++) {
        if (std::isdigit(static_cast<unsigned char>(s[i]))) {
            digits = true;
        } else if (s[i] == '.' && !dot) {
            dot = true;
        } else {
            return false;
        }
    }
    return digits;
}

static inline bool is_valid_ndefine_key(const std::string &k) {
    // Expect NDefines.<Group>.<KEY> with [A-Za-z0-9_]+ segments.
    if (k.rfind("NDefines.", 0) != 0) return false;
    size_t dot1 = 8;  // '.' after NDefines
    size_t dot2 = k.find('.', dot1 + 1);
    if (dot2 == std::string::npos || dot2 == dot1 + 1 || dot2 + 1 >= k.size()) return false;
    if (k.find('.', dot2 + 1) != std::string::npos) return false;
    for (size_t i = 0; i < k.size(); i++) {
        if (i == dot1 || i == dot2) continue;
        unsigned char c = static_cast<unsigned char>(k[i]);
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

struct ParsedConfig {
    std::set<std::string> disabled;
    // section -> list of (key, raw_value) preserving file order (last key wins at Lua evaluation time).
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> sections;
};

// Parse <repo>/submods.conf.
// Top-level keys (before any [section]) and keys inside [submods] are treated as addon on/off toggles.
// Keys inside [<addon-id>] sections are collected into `cfg.sections[<addon-id>]`.
// Returns true if the file existed and was opened; false if absent.
static inline bool parse_config(const std::string &path,
                                ParsedConfig &cfg,
                                std::vector<std::string> *warnings = nullptr) {
    cfg.disabled.clear();
    cfg.sections.clear();

    FILE *fp = std::fopen(path.c_str(), "rb");
    if (!fp) return false;

    char buf[2048];
    int line_no = 0;
    std::string section = "submods";
    while (std::fgets(buf, sizeof(buf), fp)) {
        line_no++;
        std::string line(buf);
        if (line_no == 1 && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        size_t comment = line.find_first_of("#;");
        if (comment != std::string::npos) line.resize(comment);
        line = trim(line);
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            std::string sec = trim(line.substr(1, line.size() - 2));
            if (sec.empty()) {
                if (warnings) warnings->push_back("line " + std::to_string(line_no) + ": empty section header");
            } else {
                section = sec;
            }
            continue;
        }

        size_t sep = line.find('=');
        if (sep == std::string::npos) sep = line.find(':');
        if (sep == std::string::npos) {
            if (warnings) warnings->push_back("line " + std::to_string(line_no) + ": missing '=' in \"" + line + "\"");
            continue;
        }

        std::string key = trim(line.substr(0, sep));
        std::string val = trim(line.substr(sep + 1));
        if (key.empty()) continue;

        if (section == "submods") {
            bool on = true;
            if (!parse_bool(val, on)) {
                if (warnings) {
                    warnings->push_back("line " + std::to_string(line_no) + ": unrecognized toggle \"" + val +
                                        "\" for \"" + key + "\" (defaulting to on)");
                }
                cfg.disabled.erase(key);
            } else if (!on) {
                cfg.disabled.insert(key);
            } else {
                cfg.disabled.erase(key);
            }
        } else {
            cfg.sections[section].emplace_back(key, val);
        }
    }
    std::fclose(fp);
    return true;
}

// Backward-compatible wrapper returning only the disabled addon set.
static inline bool parse_file(const std::string &path,
                              std::set<std::string> &disabled,
                              std::vector<std::string> *warnings = nullptr) {
    ParsedConfig cfg;
    bool ok = parse_config(path, cfg, warnings);
    disabled = std::move(cfg.disabled);
    return ok;
}

struct FileOverride {
    std::string rel_path;
    std::string content;
};

// Translate active [section] entries (for enabled addons only) into safe HOI4 Lua `NDefines.*` lines.
static inline std::vector<std::string> build_lua_overrides(const ParsedConfig &cfg,
                                                           const std::set<std::string> &enabled_addons,
                                                           std::vector<std::string> *warnings = nullptr) {
    std::vector<std::string> lines;
    for (const auto &sec_kv : cfg.sections) {
        const std::string &sec = sec_kv.first;
        if (!enabled_addons.count(sec)) continue;

        std::vector<std::string> sec_lines;
        for (const auto &kv : sec_kv.second) {
            const std::string &key = kv.first;
            const std::string &raw = kv.second;
            std::string lkey = lower_ascii(key);

            if (is_valid_ndefine_key(key)) {
                bool bval = false;
                if (is_valid_number(raw)) {
                    sec_lines.push_back(key + " = " + trim(raw));
                } else if (parse_bool(raw, bval)) {
                    sec_lines.push_back(key + " = " + (bval ? "true" : "false"));
                } else if (warnings) {
                    warnings->push_back("[" + sec + "] " + key + ": unsupported value \"" + raw + "\"");
                }
                continue;
            }

            // Friendly submod-specific setting mappings.
            if (sec == "md-gameplay-tweaks") {
                if (lkey == "nsb_border_conflicts") {
                    bool b = true;
                    if (!parse_bool(raw, b) && warnings) {
                        warnings->push_back("[" + sec + "] " + key + ": expected on/off");
                    }
                    // Handled by build_file_overrides().
                } else if (lkey == "max_civ_factories_per_contract" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMarket.MAX_CIV_FACTORIES_PER_CONTRACT = " + trim(raw));
                } else if (lkey == "linear_xp_gain") {
                    bool b = true;
                    if (parse_bool(raw, b)) {
                        sec_lines.push_back(std::string("NDefines.NMilitary.UNIT_LEADER_USE_NONLINEAR_XP_GAIN = ") +
                                            (b ? "false" : "true"));
                    } else if (warnings) {
                        warnings->push_back("[" + sec + "] " + key + ": expected on/off");
                    }
                } else if (lkey == "max_army_experience" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMilitary.MAX_ARMY_EXPERIENCE = " + trim(raw));
                } else if (lkey == "max_navy_experience" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMilitary.MAX_NAVY_EXPERIENCE = " + trim(raw));
                } else if (lkey == "max_air_experience" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMilitary.MAX_AIR_EXPERIENCE = " + trim(raw));
                } else if (lkey == "base_max_command_power" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NCountry.BASE_MAX_COMMAND_POWER = " + trim(raw));
                } else if (lkey == "base_factory_max_efficiency_factor" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NProduction.BASE_FACTORY_MAX_EFFICIENCY_FACTOR = " + trim(raw));
                } else if (lkey == "carrier_stack_penalty" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NNavy.CARRIER_STACK_PENALTY = " + trim(raw));
                } else if (lkey == "carrier_taskforce_max_carrier_count" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NNavy.CARRIER_TASKFORCE_MAX_CARRIER_COUNT = " + trim(raw));
                    sec_lines.push_back("NDefines.NAI.CARRIER_TASKFORCE_MAX_CARRIER_COUNT = " + trim(raw));
                } else if (warnings) {
                    warnings->push_back("[" + sec + "] unknown or invalid option \"" + key + "\"");
                }
            } else if (sec == "md-performance") {
                if (lkey == "bloom") {
                    bool b = false;
                    if (parse_bool(raw, b)) {
                        if (!b) {
                            sec_lines.push_back("NDefines.NGraphics.BLOOM_WIDTH = 0");
                            sec_lines.push_back("NDefines.NGraphics.BLOOM_SCALE = 0");
                            sec_lines.push_back("NDefines.NGraphics.BRIGHT_THRESHOLD = 0");
                            sec_lines.push_back("NDefines.NGraphics.EMISSIVE_BLOOM_STRENGTH = 0");
                        } else {
                            // Vanilla HOI4 defaults (revert Ebby's zeroed bloom).
                            sec_lines.push_back("NDefines.NGraphics.BLOOM_WIDTH = 1.5");
                            sec_lines.push_back("NDefines.NGraphics.BLOOM_SCALE = 0.9");
                            sec_lines.push_back("NDefines.NGraphics.BRIGHT_THRESHOLD = 0.85");
                            sec_lines.push_back("NDefines.NGraphics.EMISSIVE_BLOOM_STRENGTH = 0.2");
                        }
                    } else if (warnings) {
                        warnings->push_back("[" + sec + "] " + key + ": expected on/off");
                    }
                } else if (lkey == "draw_fow_cutoff" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.DRAW_FOW_CUTOFF = " + trim(raw));
                } else if (lkey == "draw_shadows_cutoff" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.DRAW_SHADOWS_CUTOFF = " + trim(raw));
                } else if (lkey == "weather_distance_cutoff" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.WEATHER_DISTANCE_CUTOFF = " + trim(raw));
                } else if (lkey == "units_icons_distance_cutoff" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.UNITS_ICONS_DISTANCE_CUTOFF = " + trim(raw));
                } else if (lkey == "map_buildings_shrink_distance" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.MAP_BUILDINGS_SHRINK_DISTANCE = " + trim(raw));
                } else if (lkey == "draw_map_objects_cutoff" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NGraphics.DRAW_MAP_OBJECTS_CUTOFF = " + trim(raw));
                } else if (warnings) {
                    warnings->push_back("[" + sec + "] unknown or invalid option \"" + key + "\"");
                }
            } else if (sec == "md-qol-ui") {
                if (lkey == "medals_vps_for_history_entry" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMilitary.VPS_FOR_HISTORY_ENTRY = " + trim(raw));
                } else if (lkey == "medals_max_entry_elision_count" && is_valid_number(raw)) {
                    sec_lines.push_back("NDefines.NMilitary.MAX_ENTRY_ELISION_COUNT = " + trim(raw));
                } else if (warnings) {
                    warnings->push_back("[" + sec + "] unknown or invalid option \"" + key + "\"");
                }
            } else if (warnings) {
                warnings->push_back("[" + sec + "] unknown option \"" + key + "\"");
            }
        }

        if (!sec_lines.empty()) {
            lines.push_back("-- [" + sec + "]");
            lines.insert(lines.end(), sec_lines.begin(), sec_lines.end());
        }
    }
    return lines;
}

// Build non-Lua file overrides (e.g. disabling specific decision categories inside an enabled submod).
static inline std::vector<FileOverride> build_file_overrides(const ParsedConfig &cfg,
                                                             const std::set<std::string> &enabled_addons) {
    std::vector<FileOverride> out;
    if (enabled_addons.count("md-gameplay-tweaks")) {
        auto it = cfg.sections.find("md-gameplay-tweaks");
        if (it != cfg.sections.end()) {
            bool nsb_on = true;
            for (const auto &kv : it->second) {
                if (lower_ascii(kv.first) == "nsb_border_conflicts") {
                    bool b = true;
                    if (parse_bool(kv.second, b)) nsb_on = b;
                }
            }
            if (!nsb_on) {
                out.push_back({
                    "common/decisions/categories/NSB_border_conflict.txt",
                    "NSB_border_conflict_decision_category = {\n"
                    "\ticon = border_war\n"
                    "\tpicture = generic_border_conflicts\n"
                    "\tpriority = 1\n"
                    "\tallowed = { always = no }\n"
                    "\tvisible = { always = no }\n"
                    "}\n",
                });
                out.push_back({
                    "common/decisions/categories/NSBP_border_conflict.txt",
                    "NSBP_border_conflict_decision_category = {\n"
                    "\ticon = border_war\n"
                    "\tpicture = generic_border_conflicts\n"
                    "\tpriority = 1\n"
                    "\tallowed = { always = no }\n"
                    "\tvisible = { always = no }\n"
                    "}\n",
                });
            }
        }
    }
    return out;
}

}  // namespace sl_toggle
