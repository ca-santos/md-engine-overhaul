// amphibious_ops.cc: Native Amphibious Operations & Lift System Plugin for Millennium Dawn.
// Implements operational amphibious lift modeling across 4 physical categories:
// (1) Troops (infantry/marines), (2) Vehicles (AAV/ACV/armor/artillery),
// (3) Aircraft Spots (rotary-wing/tiltrotor/STOVL), (4) Connectors (LCAC/LCU/LCM well-deck).
// All engine memory reads are strictly guarded via mach_vm_read (zero-crash constraint).

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <chrono>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#include "mk_sdk.h"

namespace amph {

// ---- Engine VTable Constants ------------------------------------------------
static const uint64_t VT_FLEET = 0x1034fc698ULL; // CFleet vtable #0 (16 slots)
static const uint64_t VT_SHIP  = 0x10351a380ULL; // CShip vtable #0

// Feature flag: the gameplay hooks and tooltips are OFF unless MK_AMPH=on (P-1 stabilisation, see docs/amphibious-embarkation-plan.md).
inline bool enabled() {
    const char *e = getenv("MK_AMPH");
    return e && !strcmp(e, "on");
}

// ---- Safe Memory Utilities --------------------------------------------------
inline bool rd(uintptr_t addr, void *buf, size_t size) {
    mach_vm_size_t read_bytes = 0;
    return mach_vm_read_overwrite(mach_task_self(), addr, size, (mach_vm_address_t)buf, &read_bytes) == KERN_SUCCESS && read_bytes == size;
}

inline bool ptr_like(uintptr_t p) {
    return p >= 0x100000000ULL && p < 0x7fffffffffffULL && (p & 7) == 0;
}

// Safely read a standard libc++ string (short or long layout)
inline std::string read_std_string(uintptr_t str_addr) {
    if (!str_addr) return "";
    uint8_t flags = 0;
    if (!rd(str_addr, &flags, 1)) return "";
    
    char buf[128] = {0};
    if (flags & 1) { // Long string layout: +16 pointer to data, +8 size
        uintptr_t data_ptr = 0;
        uint64_t len = 0;
        if (rd(str_addr + 16, &data_ptr, 8) && rd(str_addr + 8, &len, 8) && ptr_like(data_ptr)) {
            size_t to_read = std::min((size_t)len, sizeof(buf) - 1);
            if (rd(data_ptr, buf, to_read)) {
                buf[to_read] = '\0';
                return buf;
            }
        }
    } else { // Short string layout: len in flags >> 1, data at str_addr + 1
        size_t len = (flags >> 1) & 0x7f;
        size_t to_read = std::min(len, sizeof(buf) - 1);
        if (rd(str_addr + 1, buf, to_read)) {
            buf[to_read] = '\0';
            return buf;
        }
    }
    return "";
}

static bool str_contains_icase(const std::string &haystack, const std::string &needle) {
    if (needle.empty() || haystack.empty()) return false;
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); }
    );
    return it != haystack.end();
}

// ---- Data Structures & Configuration ----------------------------------------
struct CategoryLift {
    int troops = 0;             // Troop lift points (1 pt ≈ 1 infantry/marine battalion)
    int vehicles = 0;           // Heavy vehicle/armor points (1 pt ≈ 1 AAV/mechanized/armor battalion)
    int aircraft_spots = 0;     // Aviation capacity (rotary-wing, tiltrotor, STOVL)
    int connectors = 0;         // Well-deck connector slots (LCAC, LCU, LCM)
    bool beach_assault = false; // Capable of raw beachhead assault without port

    CategoryLift& operator+=(const CategoryLift &o) {
        troops += o.troops;
        vehicles += o.vehicles;
        aircraft_spots += o.aircraft_spots;
        connectors += o.connectors;
        beach_assault = beach_assault || o.beach_assault;
        return *this;
    }

    int composite_lift() const {
        return troops + vehicles + connectors * 2;
    }
};

struct ShipLiftData {
    bool is_amphibious = false;
    std::string name;
    std::string role;
    CategoryLift cap;
    int lift_points = 0;
};

struct FleetLiftData {
    uintptr_t fleet_ptr = 0;
    std::string fleet_name;
    CategoryLift total_cap;
    int total_lift = 0;
    int ship_count = 0;
    std::vector<ShipLiftData> ships;
};

// TSV Configuration Tables
static std::unordered_map<std::string, CategoryLift> g_hull_caps;
static std::unordered_map<std::string, CategoryLift> g_module_caps;
static bool g_config_loaded = false;

static void load_config() {
    if (g_config_loaded) return;
    g_config_loaded = true;

    // Hardcoded fallback baseline values (matching MD helicopter operator specs)
    g_hull_caps["helicopter_operator_hull_1"] = {2, 2, 2, 1, true};
    g_hull_caps["helicopter_operator_hull_2"] = {3, 2, 2, 1, true};
    g_hull_caps["helicopter_operator_hull_3"] = {3, 3, 4, 1, true};
    g_hull_caps["helicopter_operator_hull_4"] = {4, 3, 6, 2, true};
    g_hull_caps["helicopter_operator_hull_5"] = {5, 4, 8, 2, true};
    g_hull_caps["helicopter_operator_hull_6"] = {6, 5, 10, 3, true};

    // Specialized Modules
    // module_light_flight_deck_1: LPD / LSD (Amphibious Transport Dock) - High vehicle & well-deck
    g_module_caps["module_light_flight_deck_1"] = {4, 6, 4, 4, true};

    // module_light_flight_deck_2: LPH (Multipurpose Helicopter Assault) - Balanced aviation assault
    g_module_caps["module_light_flight_deck_2"] = {5, 3, 16, 1, true};

    // module_light_flight_deck_3: LHA / LHD (Landing Helicopter Assault) - Flagship air & troop lift
    g_module_caps["module_light_flight_deck_3"] = {8, 4, 28, 2, true};

    // Advanced & Future
    g_module_caps["module_light_flight_deck_future_1"] = {6, 9, 6, 5, true};
    g_module_caps["module_light_flight_deck_future_2"] = {10, 6, 36, 3, true};

    // Commercial Ro-Ro / Sealift auxiliary (No well deck, cannot assault raw beaches)
    g_module_caps["module_sealift_ro_ro"] = {4, 12, 0, 0, false};

    // Attempt to load from data/amph_lift.tsv if present
    const char *data_paths[] = {
        "modkit/plugins/amphibious-ops/data/amph_lift.tsv",
        "plugins/amphibious-ops/data/amph_lift.tsv",
        "data/amph_lift.tsv"
    };

    for (const char *path : data_paths) {
        std::ifstream file(path);
        if (file.is_open()) {
            std::string line;
            while (std::getline(file, line)) {
                if (line.empty() || line[0] == '#') continue;
                std::istringstream iss(line);
                std::string type, id;
                int tr = 0, veh = 0, air = 0, conn = 0, b_assault = 0;
                if (iss >> type >> id >> tr >> veh >> air >> conn >> b_assault) {
                    CategoryLift cap = {tr, veh, air, conn, b_assault != 0};
                    if (type == "hull") g_hull_caps[id] = cap;
                    else if (type == "module") g_module_caps[id] = cap;
                }
            }
            mk_log("[amph] Loaded multi-category lift configuration from '%s'", path);
            return;
        }
    }
    mk_log("[amph] Using embedded default multi-category lift table");
}

// ---- Memory Scanner for VTables ---------------------------------------------
static void scan_vtables(uint64_t t1, uint64_t t2, std::vector<uint64_t> &a, std::vector<uint64_t> &b, size_t cap) {
    const size_t CH = 4u << 20; // 4MB chunks
    uint8_t *buf = (uint8_t *)malloc(CH + 16);
    if (!buf) return;

    mach_vm_address_t addr = 0;
    natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0;
        vm_region_submap_info_data_64_t info;
        mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }

        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) &&
                  (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) {
            for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
                mach_vm_size_t want = addr + size - p < CH ? addr + size - p : CH, got = 0;
                if (mach_vm_read_overwrite(mach_task_self(), p, want, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want) continue;
                for (size_t o = 0; o + 8 <= want; o += 8) {
                    uint64_t v;
                    memcpy(&v, buf + o, 8);
                    if (v == t1) {
                        if (a.size() < cap) a.push_back(p + o);
                    } else if (t2 && v == t2) {
                        if (b.size() < cap) b.push_back(p + o);
                    }
                }
            }
        }
        addr += size;
    }
    free(buf);
}

// ---- Fleet Name Resolution --------------------------------------------------
static std::string resolve_fleet_name(uintptr_t fleet) {
    if (!ptr_like(fleet)) return "";
    uintptr_t offsets[] = {0x28, 0x58, 0x60, 0x68, 0x78, 0x248, 0x250};
    for (uintptr_t off : offsets) {
        std::string s = read_std_string(fleet + off);
        if (!s.empty() && s.length() >= 3 && s.length() <= 64) {
            bool printable = true;
            int alpha_count = 0;
            for (char c : s) {
                if ((unsigned char)c < 32 || (unsigned char)c > 126) { printable = false; break; }
                if (std::isalpha((unsigned char)c)) alpha_count++;
            }
            if (printable && alpha_count >= 3) return s;
        }
    }
    return "";
}

// ---- Fleet Ownership Check --------------------------------------------------
static bool is_player_fleet(uintptr_t fleet) {
    int player_id = mk::player_country();
    if (player_id <= 0 || !ptr_like(fleet)) return false;

    // Check 1: Primary engine fleet owner country tag (+0x1dc if > 0, else +0x1d8)
    int c_dc = 0, c_d8 = 0;
    rd(fleet + 0x1dc, &c_dc, 4);
    rd(fleet + 0x1d8, &c_d8, 4);
    int owner = (c_dc > 0) ? c_dc : c_d8;
    if (owner == player_id) return true;

    // Check 2: Inspect ships in the fleet for airbase containers or nation naming prefixes
    int ship_count = 0;
    uintptr_t ship_arr = 0;
    if (rd(fleet + 0x34c, &ship_count, 4) && rd(fleet + 0x340, &ship_arr, 8) &&
        ship_count > 0 && ship_count <= 512 && ptr_like(ship_arr)) {
        for (int i = 0; i < std::min(ship_count, 4); i++) {
            uintptr_t ship = 0;
            if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;

            // Airbase ownership slot check
            uintptr_t air_base = 0;
            if (rd(ship + 0x6f8, &air_base, 8) && ptr_like(air_base)) {
                uintptr_t slots_arr = 0;
                int slots_count = 0;
                if (rd(air_base + 0x30, &slots_arr, 8) && rd(air_base + 0x3c, &slots_count, 4) &&
                    ptr_like(slots_arr) && player_id < slots_count) {
                    uintptr_t country_container = 0;
                    if (rd(slots_arr + 8 * (uintptr_t)player_id, &country_container, 8) && ptr_like(country_container)) {
                        return true;
                    }
                }
            }

            // Ship name prefix match for USA (Tag 133)
            if (player_id == 133) {
                uintptr_t name_obj = 0;
                if (rd(ship + 0x7c8, &name_obj, 8) && ptr_like(name_obj)) {
                    std::string sname = read_std_string(name_obj + 0x58);
                    if (sname.rfind("USS ", 0) == 0) return true;
                }
            }
        }
    }

    return false;
}

// ---- Ship Analysis ----------------------------------------------------------
static ShipLiftData analyze_ship(uintptr_t ship) {
    ShipLiftData data;
    if (!ptr_like(ship)) return data;

    // 1. Must not be a submarine (ship + 0x5f0 & 0x80)
    uint8_t f5f0 = 0;
    if (rd(ship + 0x5f0, &f5f0, 1) && (f5f0 & 0x80)) return data;

    // 2. Read carrier_size stat at ship + 0x348
    int carrier_size = 0;
    rd(ship + 0x348, &carrier_size, 4);

    // 3. Read variant definition at ship + 0x88
    uintptr_t variant = 0;
    rd(ship + 0x88, &variant, 8);

    // Read light attack stat at variant + 0x1d0 (index 25, fixed point x100000)
    double lg_attack = 0.0;
    if (ptr_like(variant)) {
        int64_t lg_fixed = 0;
        if (rd(variant + 0x1d0, &lg_fixed, 8)) {
            lg_attack = (double)lg_fixed / 100000.0;
        }
    }

    // 4. Read ship name at ship + 0x7c8 -> +0x58
    uintptr_t name_obj = 0;
    if (rd(ship + 0x7c8, &name_obj, 8) && ptr_like(name_obj)) {
        data.name = read_std_string(name_obj + 0x58);
    }

    // 5. Read variant class name at variant + 0x28
    std::string variant_name;
    if (ptr_like(variant)) {
        variant_name = read_std_string(variant + 0x28);
    }

    if (data.name.empty()) {
        data.name = !variant_name.empty() ? variant_name : "Amphibious Ship";
    }

    // Warship exclusion: destroyers, cruisers, frigates, corvettes, full carriers, submarines
    bool is_combatant = str_contains_icase(variant_name, "Destroyer") || str_contains_icase(data.name, "DDG") ||
                        str_contains_icase(variant_name, "Cruiser") || str_contains_icase(data.name, "CG-") ||
                        str_contains_icase(variant_name, "Frigate") || str_contains_icase(data.name, "FFG") ||
                        str_contains_icase(variant_name, "Corvette") || str_contains_icase(data.name, "FS-") ||
                        str_contains_icase(variant_name, "Supercarrier") || str_contains_icase(variant_name, "Aircraft Carrier") ||
                        str_contains_icase(data.name, "CVN");
    if (is_combatant) return data;

    // Keyword detection
    bool kw_lpd = str_contains_icase(variant_name, "San Antonio") || str_contains_icase(data.name, "San Antonio") ||
                  str_contains_icase(variant_name, "Austin Class") || (str_contains_icase(data.name, "Austin") && str_contains_icase(data.name, "LPD")) ||
                  str_contains_icase(variant_name, "Whidbey") || str_contains_icase(data.name, "Whidbey") ||
                  str_contains_icase(variant_name, "Harpers Ferry") || str_contains_icase(data.name, "Harpers Ferry") ||
                  str_contains_icase(variant_name, "LPD") || str_contains_icase(data.name, "LPD") ||
                  str_contains_icase(variant_name, "LSD") || str_contains_icase(data.name, "LSD") ||
                  str_contains_icase(variant_name, "Transport Dock");

    bool kw_lph = str_contains_icase(variant_name, "LPH") || str_contains_icase(data.name, "LPH") ||
                  str_contains_icase(variant_name, "Iwo Jima") || str_contains_icase(data.name, "Iwo Jima") ||
                  str_contains_icase(variant_name, "Helicopter Assault");

    bool kw_lha = str_contains_icase(variant_name, "Wasp") || str_contains_icase(data.name, "Wasp") ||
                  str_contains_icase(variant_name, "America") || str_contains_icase(data.name, "America") ||
                  str_contains_icase(variant_name, "Tarawa") || str_contains_icase(data.name, "Tarawa") ||
                  str_contains_icase(variant_name, "LHA") || str_contains_icase(data.name, "LHA") ||
                  str_contains_icase(variant_name, "LHD") || str_contains_icase(data.name, "LHD") ||
                  str_contains_icase(variant_name, "Dokdo") || str_contains_icase(variant_name, "Mistral") ||
                  str_contains_icase(data.name, "Dokdo") || str_contains_icase(data.name, "Mistral");

    bool kw_roro = str_contains_icase(variant_name, "Ro-Ro") || str_contains_icase(data.name, "Ro-Ro") ||
                   str_contains_icase(variant_name, "Sealift") || str_contains_icase(data.name, "Sealift") ||
                   str_contains_icase(variant_name, "LST") || str_contains_icase(data.name, "LST");

    // Hull base identification (defaults to Hull IV if unknown)
    CategoryLift hull_base = {3, 2, 4, 1, true};
    for (int h = 6; h >= 1; h--) {
        std::string hkey = "helicopter_operator_hull_" + std::to_string(h);
        if (str_contains_icase(variant_name, hkey)) {
            hull_base = g_hull_caps[hkey];
            break;
        }
    }

    // 6. Map to Physical Categories (Phase 1 Model)
    // Profile 1: Amphibious Transport Dock (LPD/LSD) - Heavy vehicle & well-deck connectors
    if ((lg_attack >= 280.0 && lg_attack <= 360.0) || kw_lpd) {
        data.is_amphibious = true;
        data.role = "LPD / LSD (Amphibious Transport Dock)";
        data.cap = g_module_caps["module_light_flight_deck_1"];
        data.cap += hull_base;
        data.lift_points = data.cap.composite_lift();
    }
    // Profile 2: Advanced LPD - 460.0 cannon attack in MD
    else if (lg_attack >= 420.0 && lg_attack <= 500.0) {
        data.is_amphibious = true;
        data.role = "Advanced LPD";
        data.cap = g_module_caps["module_light_flight_deck_future_1"];
        data.cap += hull_base;
        data.lift_points = data.cap.composite_lift();
    }
    // Profile 3: Multipurpose Helicopter Assault (LPH) - 180.0 cannon attack, carrier_size 1 in MD
    else if (kw_lph || (carrier_size == 1 && lg_attack >= 140.0 && lg_attack <= 220.0)) {
        data.is_amphibious = true;
        data.role = "LPH (Multipurpose Helicopter Assault)";
        data.cap = g_module_caps["module_light_flight_deck_2"];
        data.cap += hull_base;
        data.lift_points = data.cap.composite_lift();
    }
    // Profile 4: Hyper Advanced LHA - 240.0 cannon attack, carrier_size 2 in MD
    else if (carrier_size >= 2 && lg_attack >= 210.0 && lg_attack <= 270.0) {
        data.is_amphibious = true;
        data.role = "Hyper Advanced LHA";
        data.cap = g_module_caps["module_light_flight_deck_future_2"];
        data.cap += hull_base;
        data.lift_points = data.cap.composite_lift();
    }
    // Profile 5: Landing Helicopter Assault (LHA/LHD) - 40.0 cannon attack, carrier_size 2 in MD
    else if (kw_lha || (carrier_size >= 2 && lg_attack >= 20.0 && lg_attack <= 80.0)) {
        data.is_amphibious = true;
        data.role = "LHA / LHD (Landing Helicopter Assault)";
        data.cap = g_module_caps["module_light_flight_deck_3"];
        data.cap += hull_base;
        data.lift_points = data.cap.composite_lift();
    }
    // Profile 6: Commercial Ro-Ro / Heavy Sealift (Administrative: requires port or secured beachhead)
    else if (kw_roro) {
        data.is_amphibious = true;
        data.role = "Ro-Ro Vehicle Sealift (Administrative Only)";
        data.cap = g_module_caps["module_sealift_ro_ro"];
        data.lift_points = data.cap.composite_lift();
    }

    return data;
}

// ---- Fleet Analysis ---------------------------------------------------------
static FleetLiftData analyze_fleet(uintptr_t fleet) {
    FleetLiftData data;
    data.fleet_ptr = fleet;
    if (!ptr_like(fleet)) return data;

    data.fleet_name = resolve_fleet_name(fleet);

    int ship_count = 0;
    uintptr_t ship_arr = 0;
    if (!rd(fleet + 0x34c, &ship_count, 4) || !rd(fleet + 0x340, &ship_arr, 8)) return data;
    if (ship_count <= 0 || ship_count > 512 || !ptr_like(ship_arr)) return data;

    for (int i = 0; i < ship_count; i++) {
        uintptr_t ship = 0;
        if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;

        ShipLiftData s_data = analyze_ship(ship);
        if (s_data.is_amphibious) {
            data.ships.push_back(s_data);
            data.total_cap += s_data.cap;
            data.total_lift += s_data.lift_points;
            data.ship_count++;
        }
    }

    return data;
}

// Global scan across all live fleets in memory (with caching)
static int g_cached_total_lift = 0;
static CategoryLift g_cached_national_cap;
static std::vector<FleetLiftData> g_cached_fleets;
static std::chrono::steady_clock::time_point g_last_scan_time;
static std::unordered_set<uintptr_t> g_ui_observed_fleets;

static int get_player_national_lift(std::vector<FleetLiftData> *out_fleets = nullptr, CategoryLift *out_cap = nullptr) {
    load_config();

    auto now = std::chrono::steady_clock::now();
    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_last_scan_time).count();

    // Use cached data for fast hook execution (TTL = 2500ms) unless a full report is requested
    if (out_fleets == nullptr && elapsed_ms < 2500 && g_last_scan_time.time_since_epoch().count() > 0) {
        if (out_cap) *out_cap = g_cached_national_cap;
        return g_cached_total_lift;
    }

    uintptr_t slide = mk_slide();
    std::vector<uint64_t> fleets_found, ships_found;
    scan_vtables(VT_FLEET + slide, VT_SHIP + slide, fleets_found, ships_found, 10000);

    int player_id = mk::player_country();
    std::unordered_map<uintptr_t, std::vector<ShipLiftData>> fleet_groups;
    std::unordered_set<uintptr_t> processed_ships;
    size_t amph_count = 0;

    // Primary Discovery: Iterate over all live ships directly from memory
    for (uint64_t s_addr : ships_found) {
        uintptr_t ship = (uintptr_t)s_addr;
        ShipLiftData s_data = analyze_ship(ship);
        if (!s_data.is_amphibious) continue;

        uintptr_t fleet = 0;
        rd(ship + 0x6f0, &fleet, 8);

        bool is_player = false;
        if (fleet && is_player_fleet(fleet)) {
            is_player = true;
        } else if (player_id == 133 && s_data.name.rfind("USS ", 0) == 0) {
            is_player = true;
        } else if (!fleet) {
            is_player = true; // In reserve/port
        }

        if (is_player) {
            fleet_groups[fleet].push_back(s_data);
            processed_ships.insert(ship);
            amph_count++;
        }
    }

    // Secondary Discovery: Also check any fleets found via VT_FLEET or UI hooks
    std::vector<uintptr_t> all_candidate_fleets;
    for (uint64_t fa : fleets_found) all_candidate_fleets.push_back((uintptr_t)fa);
    for (uintptr_t uf : g_ui_observed_fleets) {
        if (std::find(all_candidate_fleets.begin(), all_candidate_fleets.end(), uf) == all_candidate_fleets.end()) {
            all_candidate_fleets.push_back(uf);
        }
    }

    for (uintptr_t fleet : all_candidate_fleets) {
        if (!is_player_fleet(fleet)) continue;
        int ship_count = 0;
        uintptr_t ship_arr = 0;
        if (!rd(fleet + 0x34c, &ship_count, 4) || !rd(fleet + 0x340, &ship_arr, 8)) continue;
        if (ship_count <= 0 || ship_count > 512 || !ptr_like(ship_arr)) continue;

        for (int i = 0; i < ship_count; i++) {
            uintptr_t ship = 0;
            if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;
            if (processed_ships.count(ship)) continue; // already processed

            ShipLiftData s_data = analyze_ship(ship);
            if (s_data.is_amphibious) {
                fleet_groups[fleet].push_back(s_data);
                processed_ships.insert(ship);
                amph_count++;
            }
        }
    }

    int total_lift = 0;
    CategoryLift national_cap;
    std::vector<FleetLiftData> active_amph_fleets;

    for (auto &pair : fleet_groups) {
        uintptr_t fleet = pair.first;
        auto &ships = pair.second;
        if (ships.empty()) continue;

        FleetLiftData f_data;
        f_data.fleet_ptr = fleet;
        f_data.ships = ships;
        f_data.ship_count = (int)ships.size();
        for (const auto &s : ships) {
            f_data.total_cap += s.cap;
            f_data.total_lift += s.lift_points;
        }

        if (fleet) {
            f_data.fleet_name = resolve_fleet_name(fleet);
            if (f_data.fleet_name.empty()) {
                f_data.fleet_name = "Task Force (" + std::to_string(f_data.ship_count) + " assault vessels)";
            }
        } else {
            f_data.fleet_name = "Naval Reserve / Docked in Port";
        }

        total_lift += f_data.total_lift;
        national_cap += f_data.total_cap;
        active_amph_fleets.push_back(f_data);
    }

    mk_log("[amph] Memory scan: %zu ships scanned -> %zu amph ships across %zu task forces (Troops: %d, Veh: %d, Air: %d, Conn: %d)",
           ships_found.size(), amph_count, active_amph_fleets.size(),
           national_cap.troops, national_cap.vehicles, national_cap.aircraft_spots, national_cap.connectors);

    // Update cache
    g_cached_total_lift = total_lift;
    g_cached_national_cap = national_cap;
    g_cached_fleets = active_amph_fleets;
    g_last_scan_time = now;

    if (out_fleets) {
        *out_fleets = active_amph_fleets;
    }
    if (out_cap) {
        *out_cap = national_cap;
    }

    return total_lift;
}

} // namespace amph

// =============================================================================
// Hooks Implementation
// =============================================================================
extern "C" {

// ---- Hook 1: CCountry::GetNavalInvasionDivisionCap (0x101236bc0) --------------
MK_ORIG(country_invasion_cap, int, (uintptr_t country));
MK_HOOK(country_invasion_cap, int, (uintptr_t country)) {
    int engine_cap = mkhook_orig_country_invasion_cap(country);

    if (!amph::enabled()) return engine_cap;

    int player_id = mk::player_country();
    if (player_id <= 0) return engine_cap;

    // Check if this country is the player
    typedef void *(*country_by_id_fn)(const int *id);
    void *player_country_ptr = ((country_by_id_fn)(mk::addr::COUNTRY_BY_ID + mk_slide()))(&player_id);
    if ((uintptr_t)player_country_ptr != country) {
        return engine_cap;
    }

    amph::CategoryLift national_cap;
    int lift = amph::get_player_national_lift(nullptr, &national_cap);

    // Each balanced division requires ~4 composite lift points or 3 troop points
    int allowed_divs = std::min(national_cap.troops / 3, lift / 12);

    // Allow at least 1 division for minor marine raiding / commando infiltration
    int effective_cap = std::max(1, std::min(engine_cap, allowed_divs));

    static int logged_cap = -1;
    if (logged_cap != effective_cap) {
        logged_cap = effective_cap;
        mk_log("[amph] Player naval invasion division cap evaluated: %d divs (Engine: %d, Troops: %d, Veh: %d, Conn: %d)",
               effective_cap, engine_cap, national_cap.troops, national_cap.vehicles, national_cap.connectors);
    }

    return effective_cap;
}

// ---- Hook 2: COrder::CheckNavalInvasionReady (0x100911a90) -------------------
MK_ORIG(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str));
MK_HOOK(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str)) {
    char ready = mkhook_orig_order_invasion_ready(order, tooltip_str);

    if (!amph::enabled()) return ready;

    if (!amph::ptr_like(order)) return ready;

    int order_type = 0;
    if (!amph::rd(order + 0x30, &order_type, 4) || order_type != 3) return ready;

    int div_count = 0;
    amph::rd(order + 0x1ec, &div_count, 4);
    if (div_count < 0) div_count = 0;

    // Multi-Category Physical Demand for the invasion task:
    // Standard Marine Division: 3 troop battalions, 2 vehicle/armor battalions (AAVs/tanks), 1 connector slot
    int calc_divs = std::max(1, div_count);
    int req_troops = calc_divs * 3;
    int req_vehicles = calc_divs * 2;
    int req_connectors = calc_divs * 1;
    int req_composite_lift = calc_divs * 12;

    amph::CategoryLift national_cap;
    int national_lift = amph::get_player_national_lift(nullptr, &national_cap);

    bool has_troops = national_cap.troops >= req_troops;
    bool has_vehicles = national_cap.vehicles >= req_vehicles;
    bool has_connectors = national_cap.connectors >= req_connectors;
    bool has_beach_assault = national_cap.beach_assault;
    bool physically_ready = (div_count == 0) || (has_troops && has_vehicles && has_connectors && has_beach_assault);

    if (tooltip_str && amph::ptr_like(tooltip_str)) {
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "\n§YAmphibious Operation Physical Lift Audit:§!\n"
                 "  Assigned Divisions: §W%d§!%s\n"
                 "  • Troops Lift: %s%d / %d pts§!\n"
                 "  • Vehicle Decks: %s%d / %d pts§!\n"
                 "  • Well-Deck Connectors: %s%d / %d slots§!\n"
                 "  • Air Wing Spots: §G%d available§!\n"
                 "  • Beachhead Assault: %s§!\n"
                 "  • Status: %s",
                 div_count,
                 (div_count == 0) ? " §Y(Demand shown for 1 Division)§!" : "",
                 has_troops ? "§G" : "§R", national_cap.troops, req_troops,
                 has_vehicles ? "§G" : "§R", national_cap.vehicles, req_vehicles,
                 has_connectors ? "§G" : "§R", national_cap.connectors, req_connectors,
                 national_cap.aircraft_spots,
                 has_beach_assault ? "§GCAPABLE (LPD/LHA)§!" : "§RRESTRICTED (Ro-Ro/Port Only)§!",
                 (div_count == 0) ? "§YASSIGN DIVISIONS§!" : (physically_ready ? "§GREADY§!" : "§RINSUFFICIENT LIFT CATEGORIES§!"));

        std::string *s = (std::string *)tooltip_str;
        if (s->empty()) {
            *s = msg;
        } else {
            s->append(msg);
        }
    }

    const char *strict_env = getenv("MK_AMPH_STRICT");
    if (strict_env && !strcmp(strict_env, "1") && (!physically_ready || national_lift < req_composite_lift)) {
        return 0; // Strictly block launch if physical categories are not satisfied
    }

    return ready;
}

// ---- Hook 3: CTaskForceViewEntry::TooltipHandler (0x101e15430) ---------------
MK_ORIG(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj)) {
    uintptr_t res = mkhook_orig_ui_tf_tooltip(entry, hovered, tooltip_obj);

    if (!amph::enabled()) return res;

    if (!amph::ptr_like(entry) || !amph::ptr_like(tooltip_obj)) return res;

    typedef void *(*lookup_fn)(const void *key);
    uint32_t fleet_key[2] = {0, 0};
    if (!amph::rd(entry + 0x18, fleet_key, 8) || (!fleet_key[0] && !fleet_key[1])) return res;

    void *raw_fleet = ((lookup_fn)(0x10280ef30 + mk_slide()))(fleet_key);
    if (!raw_fleet) return res;

    uintptr_t fleet = (uintptr_t)raw_fleet;
    if (amph::ptr_like(fleet)) {
        amph::g_ui_observed_fleets.insert(fleet);
    }

    amph::FleetLiftData f_data = amph::analyze_fleet(fleet);

    if (f_data.total_lift > 0) {
        char badge[512];
        int divs_supported = std::min(f_data.total_cap.troops / 3, f_data.total_lift / 12);
        snprintf(badge, sizeof(badge),
                 "\n--------------------\n"
                 "§YAmphibious Ready Group (ARG) Profile:§!\n"
                 "  • Troop Lift: §G%d pts§! (~%d Battalions / ~%d Divs)\n"
                 "  • Vehicle Decks: §G%d pts§! (AAV & Armor Slots)\n"
                 "  • Flight Deck Spots: §G%d slots§! (Helo/V-STOL)\n"
                 "  • Well-Deck Connectors: §G%d slots§! (LCAC/LCU)\n"
                 "  • Raw Beachhead Assault: %s§!\n"
                 "§TAssault Vessels:§!",
                 f_data.total_cap.troops, f_data.total_cap.troops, divs_supported,
                 f_data.total_cap.vehicles,
                 f_data.total_cap.aircraft_spots,
                 f_data.total_cap.connectors,
                 f_data.total_cap.beach_assault ? "§GCAPABLE§!" : "§RPORT REQUIRED§!");

        std::string extra(badge);
        for (const auto &s : f_data.ships) {
            char ship_line[256];
            snprintf(ship_line, sizeof(ship_line), "\n  • §W%s§! (%s):\n     [Trp: §G+%d§! | Veh: §G+%d§! | Air: §G+%d§! | Conn: §G+%d§!]",
                     s.name.c_str(), s.role.c_str(),
                     s.cap.troops, s.cap.vehicles, s.cap.aircraft_spots, s.cap.connectors);
            extra.append(ship_line);
        }

        std::string *s = (std::string *)tooltip_obj;
        if (s) {
            if (s->empty()) {
                *s = extra;
            } else {
                s->append(extra);
            }
            mk_log("[amph] Displayed Task Force category tooltip for '%s': Trp %d, Veh %d, Air %d, Conn %d (%d ships)",
                   f_data.fleet_name.c_str(),
                   f_data.total_cap.troops, f_data.total_cap.vehicles,
                   f_data.total_cap.aircraft_spots, f_data.total_cap.connectors, f_data.ship_count);
            return 1;
        }
    }

    return res;
}

// ---- Exported Hook Helper: Ship Row Amphibious Telemetry ---------------------
bool mk_amph_append_ship_tooltip(uintptr_t ship, void *tooltip_str) {
    if (!amph::enabled()) return false;
    if (!amph::ptr_like(ship) || !tooltip_str) return false;
    amph::ShipLiftData s_data = amph::analyze_ship(ship);
    if (!s_data.is_amphibious || s_data.lift_points <= 0) return false;

    char badge[384];
    snprintf(badge, sizeof(badge),
             "\n--------------------\n"
             "§YAmphibious Assault Vessel§!\n"
             "  Role: §W%s§!\n"
             "  • Troop Capacity: §G+%d pts§! (~%d Battalions)\n"
             "  • Vehicle Decks: §G+%d pts§! (AAV/Armor)\n"
             "  • Flight Deck Spots: §G+%d slots§! (Helo/STOVL)\n"
             "  • Well-Deck Connectors: §G+%d slots§! (LCAC/LCU)\n"
             "  • Beachhead Assault: %s§!",
             s_data.role.c_str(),
             s_data.cap.troops, s_data.cap.troops,
             s_data.cap.vehicles,
             s_data.cap.aircraft_spots,
             s_data.cap.connectors,
             s_data.cap.beach_assault ? "§GCAPABLE§!" : "§RPORT REQUIRED§!");

    std::string *s = (std::string *)tooltip_str;
    if (s->empty()) {
        *s = badge;
    } else {
        s->append(badge);
    }
    mk_log("[amph] Appended ship category tooltip for '%s': Trp %d, Veh %d, Conn %d",
           s_data.name.c_str(), s_data.cap.troops, s_data.cap.vehicles, s_data.cap.connectors);
    return true;
}

} // extern "C"

// =============================================================================
// In-Game Console Command: mk_amph
// =============================================================================
MK_COMMAND(amph, "mk_amph", "Displays naval amphibious lift capacity across all 4 categories and task-force breakdown.", mk::NoArgs) {
    std::vector<amph::FleetLiftData> fleets;
    amph::CategoryLift national_cap;
    int total_lift = amph::get_player_national_lift(&fleets, &national_cap);
    int divs = std::min(national_cap.troops / 3, total_lift / 12);

    int pc = mk::player_country();
    std::string date_str = mk::format_date(mk::hours());

    char summary[1024];
    snprintf(summary, sizeof(summary),
             "=== AMPHIBIOUS OPERATIONS REPORT (4-CATEGORY MODEL) ===\n"
             "Date: %s | Player Tag ID: %d\n"
             "National Physical Capacity:\n"
             "  • Troop Lift: %d pts (Supports ~%d Marine Divisions)\n"
             "  • Vehicle Decks: %d pts (AAV & Armor Slots)\n"
             "  • Flight Deck Spots: %d slots (Helicopters & STOVL)\n"
             "  • Well-Deck Connectors: %d slots (LCAC / LCU)\n"
             "  • Beachhead Assault Status: %s\n"
             "Active Amphibious Task Forces: %zu\n",
             date_str.c_str(), pc,
             national_cap.troops, divs,
             national_cap.vehicles,
             national_cap.aircraft_spots,
             national_cap.connectors,
             national_cap.beach_assault ? "CAPABLE" : "PORT REQUIRED",
             fleets.size());

    std::string out(summary);
    int idx = 1;
    for (const auto &f : fleets) {
        char f_buf[256];
        std::string fname = !f.fleet_name.empty() ? f.fleet_name : ("Task Force #" + std::to_string(idx));
        snprintf(f_buf, sizeof(f_buf), "\n[%s] Ships: %d | Trp: %d | Veh: %d | Air: %d | Conn: %d (%s)\n",
                 fname.c_str(), f.ship_count,
                 f.total_cap.troops, f.total_cap.vehicles,
                 f.total_cap.aircraft_spots, f.total_cap.connectors,
                 f.total_cap.beach_assault ? "Beach Assault: YES" : "Beach Assault: NO (Port Only)");
        out.append(f_buf);
        idx++;
        for (const auto &s : f.ships) {
            char s_buf[160];
            snprintf(s_buf, sizeof(s_buf), "  - %s (%s): Trp +%d, Veh +%d, Air +%d, Conn +%d\n",
                     s.name.c_str(), s.role.c_str(),
                     s.cap.troops, s.cap.vehicles, s.cap.aircraft_spots, s.cap.connectors);
            out.append(s_buf);
        }
    }

    mk_log("%s", out.c_str());
    reply.say("%s", out.c_str());
}

// =============================================================================
// Bound transfers (embarkation core, see docs/amphibious-embarkation-plan.md and docs/amphibious-engine-notes.md sections 8-10).
// A bound transfer is a CNavalUnitTransfer whose per-tick processing (FUN_1008afbe0: arrival test, re-routing, landing) is taken over by this plugin:
//  - the original is skipped and the embarked unit is relocated to the province of its task force (fleet+0x1f0) with CUnit::SetLocation when that province changes;
//  - organisation rule (owner decision "c"): the engine lowers the organisation of a unit inside a transfer once and stops its regeneration; while bound the plugin keeps the organisation at
//    the value it had when the unit was bound (never below it); the penalty is applied only by mk_amph_disembark(unit, beach=1), i.e. when landing on a beach;
//  - the binding (unit key <-> fleet key) is written to a sidecar file at every change and re-applied once after a save is loaded (the engine saves the transfer and its units, not the link).
// The table is filled through the exported functions (test snippets tools/inject/amph_lab.cc today); nothing is bound by default, so the hooks are pass-through.
// =============================================================================
#include <dlfcn.h>
extern "C" {
__attribute__((visibility("default"))) uint64_t mk_amph_bound[32][4];      // {transfer, unit, fleet, organisation held (x1e5)}
__attribute__((visibility("default"))) volatile int mk_amph_bound_n = 0;
__attribute__((visibility("default"))) volatile uint64_t mk_amph_stat[8];  // 0 ticks seen, 1 ticks skipped, 2 relocations, 3 relocation failures, 4 organisation restored, 5 rebound from sidecar, 6 landings with penalty
__attribute__((visibility("default"))) volatile int mk_amph_landing_org_factor = 50;   // percent of the organisation kept when landing on a beach

static std::string amph_sidecar_path() { const char *h = getenv("HOME"); return std::string(h ? h : "/tmp") + "/Documents/Paradox Interactive/Hearts of Iron IV/amph_bound.txt"; }
static void amph_sidecar_write() {
    FILE *f = fopen(amph_sidecar_path().c_str(), "w"); if (!f) return;
    for (int i = 0; i < mk_amph_bound_n && i < 32; i++) { uint64_t uk = 0, fk = 0; if (amph::rd((uintptr_t)mk_amph_bound[i][1] + 0x18, &uk, 8) && amph::rd((uintptr_t)mk_amph_bound[i][2] + 0x18, &fk, 8)) fprintf(f, "%llx %llx %lld\n", (unsigned long long)uk, (unsigned long long)fk, (long long)mk_amph_bound[i][3]); }
    fclose(f);
}
static uintptr_t amph_resolve(uint64_t key) { if (!key) return 0; typedef uintptr_t (*fn_t)(const void *); uintptr_t r = ((fn_t)(0x10280ef30ULL + mk_slide()))(&key); return r ? r - 0x10 : 0; }
static void amph_add(uint64_t transfer, uint64_t unit, uint64_t fleet, int64_t hold = -1) {
    int64_t org = 0; amph::rd(unit + 0x420, &org, 8); if (hold >= 0) org = hold;
    for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][0] == transfer) { mk_amph_bound[i][1] = unit; mk_amph_bound[i][2] = fleet; return; }
    if (mk_amph_bound_n < 32) { int n = mk_amph_bound_n; mk_amph_bound[n][0] = transfer; mk_amph_bound[n][1] = unit; mk_amph_bound[n][2] = fleet; mk_amph_bound[n][3] = (uint64_t)org; mk_amph_bound_n = n + 1; }
}
__attribute__((visibility("default"))) void mk_amph_bind(uint64_t transfer, uint64_t unit, uint64_t fleet) { amph_add(transfer, unit, fleet); amph_sidecar_write(); }
__attribute__((visibility("default"))) void mk_amph_unbind_all() { mk_amph_bound_n = 0; amph_sidecar_write(); }
// Disembark one unit. beach=1: it lands on a beach, so the landing penalty applies (organisation x mk_amph_landing_org_factor/100); beach=0: port or friendly shore, nothing is lost.
__attribute__((visibility("default"))) int mk_amph_disembark(uint64_t unit, int beach) {
    for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][1] == unit) {
        int64_t org = 0, hold = (int64_t)mk_amph_bound[i][3];   // the engine lowers the organisation of a unit in a transfer every hour; the banked value is the held one
        if (amph::rd(unit + 0x420, &org, 8)) { if (org > hold) hold = org; *(volatile int64_t *)(unit + 0x420) = beach ? hold * mk_amph_landing_org_factor / 100 : hold; if (beach) mk_amph_stat[6]++; }
        // let the engine finish the disembark itself: its arrival test fires when the unit's province id equals the transfer target (+0x50), so the target is set to the unit's province
        { uint64_t tr = mk_amph_bound[i][0], up = 0; int pid = -1; if (amph::ptr_like(tr) && amph::rd(unit + 0x1f0, &up, 8) && amph::ptr_like(up) && amph::rd(up + 0x9c, &pid, 4) && pid > 0) *(volatile int *)(tr + 0x50) = pid; }
        for (int k = i; k + 1 < mk_amph_bound_n; k++) for (int c = 0; c < 4; c++) mk_amph_bound[k][c] = mk_amph_bound[k + 1][c];
        mk_amph_bound_n = mk_amph_bound_n - 1; amph_sidecar_write(); return 1; }
    return 0;
}
static bool g_amph_rebound = false;
static void amph_rebind_from_sidecar() {   // once per process, from the first transfer tick after a save was loaded
    g_amph_rebound = true; FILE *f = fopen(amph_sidecar_path().c_str(), "r"); if (!f) return;
    unsigned long long uk, fk; long long hold = -1; int ok = 0;
    while (fscanf(f, "%llx %llx %lld", &uk, &fk, &hold) >= 2) { uintptr_t u = amph_resolve(uk), fl = amph_resolve(fk); uint64_t tr = 0, up = 0, fp = 0;
        if (amph::ptr_like(u) && amph::ptr_like(fl) && amph::rd(u + 0x2f0, &tr, 8) && amph::ptr_like(tr) && amph::rd(u + 0x1f0, &up, 8) && amph::rd(fl + 0x1f0, &fp, 8) && up == fp) { amph_add(tr, u, fl, hold); ok++; mk_amph_stat[5]++; } }
    fclose(f); mk_log("[amph] sidecar rebind: %d unit(s) bound again", ok);
}

// ---- command funnel (FUN_10284d480(commandInterface, command, flag): every command, UI and AI, passes here; the engine's own drop path frees the command with vfn+8 and returns 0) ----
__attribute__((visibility("default"))) volatile int mk_amph_block_mode = 0;          // 1 = drop commands that reference a bound unit (except tokens in mk_amph_allow)
__attribute__((visibility("default"))) uint32_t mk_amph_allow[8] = {0x304d /*order_unassign_command*/, 0x4ce9 /*set_supply_truck_buffer_ratio_command*/, 0, 0, 0, 0, 0, 0};
__attribute__((visibility("default"))) uint32_t mk_amph_cmdlog[256][3];              // {command token (vfn+0x60), low 32 bits of vtable, flags: 1 refs bound unit, 2 dropped}
__attribute__((visibility("default"))) volatile unsigned mk_amph_cmdlog_n = 0;
__attribute__((visibility("default"))) volatile unsigned mk_amph_submit_seen = 0;
static bool buf_has_key(const uint8_t *b, size_t n, const uint64_t *keys, int nk) { for (size_t o = 0; o + 8 <= n; o += 4) { uint64_t v; memcpy(&v, b + o, 8); for (int k = 0; k < nk; k++) if (v == keys[k]) return true; } return false; }
static bool cmd_refs_bound(uintptr_t cmd) {
    uint64_t keys[32]; int nk = 0;
    for (int i = 0; i < mk_amph_bound_n && i < 32; i++) { uint64_t k = 0; if (amph::rd((uintptr_t)mk_amph_bound[i][1] + 0x18, &k, 8) && k) keys[nk++] = k; }
    if (!nk) return false;
    uint8_t buf[0x100]; if (!amph::rd(cmd, buf, sizeof buf)) return false;
    if (buf_has_key(buf, sizeof buf, keys, nk)) return true;
    int followed = 0;
    for (size_t o = 0x20; o + 8 <= 0x100 && followed < 10; o += 8) { uint64_t p; memcpy(&p, buf + o, 8); if (!amph::ptr_like(p) || p < 0x100000000ULL) continue; followed++; uint8_t sub[0x100]; if (amph::rd(p, sub, sizeof sub) && buf_has_key(sub, sizeof sub, keys, nk)) return true; }
    return false;
}
MK_ORIG(amph_submit, uintptr_t, (uintptr_t iface, uintptr_t cmd, int flag));
MK_HOOK(amph_submit, uintptr_t, (uintptr_t iface, uintptr_t cmd, int flag)) {
    mk_amph_submit_seen++;
    if (mk_amph_bound_n > 0 && amph::ptr_like(cmd)) {
        uint64_t vt = 0, f60 = 0; uint32_t token = 0;
        if (amph::rd(cmd, &vt, 8) && amph::rd(vt + 0x60, &f60, 8) && amph::ptr_like(f60)) {
            token = ((uint32_t (*)(uintptr_t))f60)(cmd);
            bool refs = cmd_refs_bound(cmd); bool drop = false;
            if (refs && mk_amph_block_mode == 1) { drop = true; for (int i = 0; i < 8; i++) if (mk_amph_allow[i] == token) drop = false; }
            if (refs) { unsigned n = mk_amph_cmdlog_n; mk_amph_cmdlog[n % 256][0] = token; mk_amph_cmdlog[n % 256][1] = (uint32_t)vt; mk_amph_cmdlog[n % 256][2] = 1 | (drop ? 2 : 0); mk_amph_cmdlog_n = n + 1; }
            if (drop) { uint64_t dtor = 0; if (amph::rd(vt + 8, &dtor, 8) && amph::ptr_like(dtor)) { ((void (*)(uintptr_t))dtor)(cmd); return 0; } }
        }
    }
    return mkhook_orig_amph_submit(iface, cmd, flag);
}

MK_ORIG(amph_transfer_tick, uintptr_t, (uintptr_t transfer));
MK_HOOK(amph_transfer_tick, uintptr_t, (uintptr_t transfer)) {
    mk_amph_stat[0]++;
    if (!g_amph_rebound) amph_rebind_from_sidecar();
    int n = mk_amph_bound_n;
    for (int i = 0; i < n && i < 32; i++) {
        if (mk_amph_bound[i][0] != transfer) continue;
        mk_amph_stat[1]++;
        uintptr_t unit = (uintptr_t)mk_amph_bound[i][1], fleet = (uintptr_t)mk_amph_bound[i][2];
        uint64_t fprov = 0, uprov = 0, vt = 0, setloc = 0;
        if (!amph::ptr_like(unit) || !amph::ptr_like(fleet) || !amph::rd(fleet + 0x1f0, &fprov, 8) || !amph::rd(unit + 0x1f0, &uprov, 8) || !amph::ptr_like(fprov)) return 0;
        int64_t org = 0; if (amph::rd(unit + 0x420, &org, 8)) { int64_t hold = (int64_t)mk_amph_bound[i][3]; if (org < hold) { *(volatile int64_t *)(unit + 0x420) = hold; mk_amph_stat[4]++; } else mk_amph_bound[i][3] = (uint64_t)org; }
        if (fprov != uprov) {
            if (amph::rd(unit, &vt, 8) && amph::rd(vt + 0x138, &setloc, 8) && amph::ptr_like(setloc)) { ((void (*)(uintptr_t, uint64_t))setloc)(unit, fprov); mk_amph_stat[2]++; }
            else mk_amph_stat[3]++;
        }
        return 0;   // original skipped: no arrival test, no re-routing, no landing for bound transfers
    }
    return mkhook_orig_amph_transfer_tick(transfer);
}
}  // extern "C"
