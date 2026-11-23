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
#include <map>
#include <set>
#include <mutex>
#include <atomic>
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
__attribute__((visibility("default"))) uint64_t mk_amph_bound[256][8];      // {transfer, unit, fleet, organisation held (x1e5), fleet key, lift of the fleet when last checked (x1e5), unit key, spare}
__attribute__((visibility("default"))) volatile int mk_amph_bound_n = 0;
__attribute__((visibility("default"))) volatile uint64_t mk_amph_stat[8];  // 0 ticks seen, 1 ticks skipped, 2 relocations, 3 relocation failures, 4 organisation restored, 5 rebound from sidecar, 6 landings with penalty
__attribute__((visibility("default"))) volatile int mk_amph_landing_org_factor = 50;   // percent of the organisation kept when landing on a beach
namespace amph { static double tf_capacity(uintptr_t tf); static double tf_used(uintptr_t tf); static double unit_weight(uintptr_t unit); static bool is_land(uint64_t prov); static bool is_port(uint64_t prov); static void player_tfs(std::vector<uintptr_t> &out); }
static void amph_land_units(const std::vector<uintptr_t> &units, int target, char *out, int n, bool prepared = false);   // prepared: the engine order already waited the preparation time
static bool amph_hostile_province(uintptr_t unit, uint64_t prov); static uint64_t amph_province(int id); static void amph_prov_adjacent(uint64_t prov, std::vector<int> &out);
static bool amph_land_job_exists(uint64_t ukey);   // a landing job of this division is running
static bool amph_pick_start(uintptr_t tf, std::string &msg);   // the Land button at sea: engine planner tool as the province picker
static void amph_land_poll();   // beach landing jobs (defined with mk_amph_do_land)
static bool amph_player_selected_bound();   // true when the player has an embarked division selected (the engine also issues some of these command tokens by itself, e.g. after a load: those must not pop a message)
static void amph_notify_text(const std::string &body);   // one-line toast for the player (defined further down)
static volatile bool g_amph_load_flag = false;           // set by the load hook; the idle poll resets the per-session state

static uintptr_t amph_resolve(uint64_t key) { if (!key) return 0; typedef uintptr_t (*fn_t)(const void *); uintptr_t r = ((fn_t)(0x10280ef30ULL + mk_slide()))(&key); return r ? r - 0x10 : 0; }
static uint64_t amph_key_of(uintptr_t obj) { uint64_t k = 0; amph::rd(obj + 0x18, &k, 8); return k; }

// ---- per-save sidecar. The engine keeps the transfers in the save, the plugin keeps the binding to the task force in a text file named after the campaign (game_unique_id string at gamestate+0x6c8).
// The file holds snapshots, one per save made (key = in-game hour of the state): loading a save restores exactly the snapshot taken when that state was saved. Autosave rotation renames files, so the file name is not a key.
static std::string amph_game_id() {
    uint64_t gs = 0; std::string id; if (amph::rd(0x10372bf00ULL + mk_slide(), &gs, 8) && amph::ptr_like(gs)) id = amph::read_std_string(gs + 0x6c8);
    std::string out; for (char c : id) if (isalnum((unsigned char)c) || c == '_' || c == '-') out += c; if (out.size() > 40) out.resize(40); return out.empty() ? "default" : out; }
static std::string amph_sidecar_path() { const char *h = getenv("HOME"); return std::string(h ? h : "/tmp") + "/Documents/Paradox Interactive/Hearts of Iron IV/amph_bound_" + amph_game_id() + ".txt"; }
struct AmphSnap { long hours; std::vector<std::string> rows; };
static std::map<uint64_t, uint64_t> g_tf_army;   // task force key -> key of its permanent army (COrdersGroup); persisted in the sidecar as "g <task force key> <group key>" lines
static std::vector<AmphSnap> amph_snap_read(const std::string &path) {
    std::vector<AmphSnap> out; FILE *f = fopen(path.c_str(), "r"); if (!f) return out; char line[256];
    while (fgets(line, sizeof line, f)) { if (line[0] == '@') { AmphSnap sn; sn.hours = atol(line + 1); out.push_back(sn); } else if (!out.empty() && strlen(line) > 3) { size_t l = strlen(line); while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0; out.back().rows.push_back(line); } }
    fclose(f); return out; }
static void amph_sidecar_write() {   // called at every change of the table: the block for the current in-game hour is valid from that hour until the next block
    int n = mk_amph_bound_n; if (n > 256) n = 256; if (n < 0) n = 0; AmphSnap sn; sn.hours = (long)mk::hours();
    for (int i = 0; i < n; i++) { uint64_t uk = mk_amph_bound[i][6], fk = mk_amph_bound[i][4]; if (uk && fk) { char b[96]; snprintf(b, sizeof b, "%llx %llx %lld", (unsigned long long)uk, (unsigned long long)fk, (long long)mk_amph_bound[i][3]); sn.rows.push_back(b); } }
    for (auto &kv : g_tf_army) { char b[64]; snprintf(b, sizeof b, "g %llx %llx", (unsigned long long)kv.first, (unsigned long long)kv.second); sn.rows.push_back(b); }
    std::string path = amph_sidecar_path(); std::vector<AmphSnap> all = amph_snap_read(path); std::vector<AmphSnap> keep; for (auto &x : all) if (x.hours != sn.hours) keep.push_back(x);
    const AmphSnap *prev = nullptr; for (auto &x : keep) if (x.hours < sn.hours && (!prev || x.hours > prev->hours)) prev = &x;
    auto same = [](const std::vector<std::string> &a, const std::vector<std::string> &b) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); i++) { if (a[i][0] == 'g' || b[i][0] == 'g') { if (a[i] != b[i]) return false; continue; } unsigned long long u1, f1, u2, f2; long long h1, h2; if (sscanf(a[i].c_str(), "%llx %llx %lld", &u1, &f1, &h1) < 2 || sscanf(b[i].c_str(), "%llx %llx %lld", &u2, &f2, &h2) < 2 || u1 != u2 || f1 != f2) return false; } return true; };
    if (!(prev && same(prev->rows, sn.rows))) keep.push_back(sn);   // nothing new since the previous block: no new block
    if (keep.size() > 200) keep.erase(keep.begin(), keep.begin() + (keep.size() - 200));
    FILE *f = fopen(path.c_str(), "w"); if (!f) return; for (auto &x : keep) { fprintf(f, "@ %ld\n", x.hours); for (auto &r : x.rows) fprintf(f, "%s\n", r.c_str()); } fclose(f);
}
static void amph_add(uint64_t transfer, uint64_t unit, uint64_t fleet, int64_t hold = -1) {
    int64_t org = 0; amph::rd(unit + 0x420, &org, 8); if (hold >= 0) org = hold; uint64_t fk = amph_key_of(fleet), uk = amph_key_of(unit); uint64_t cap = (uint64_t)(amph::tf_capacity(fleet) * 100000.0);
    for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][0] == transfer) { mk_amph_bound[i][1] = unit; mk_amph_bound[i][2] = fleet; mk_amph_bound[i][4] = fk; mk_amph_bound[i][5] = cap; mk_amph_bound[i][6] = uk; return; }
    if (mk_amph_bound_n < 256) { int n = mk_amph_bound_n; mk_amph_bound[n][0] = transfer; mk_amph_bound[n][1] = unit; mk_amph_bound[n][2] = fleet; mk_amph_bound[n][3] = (uint64_t)org; mk_amph_bound[n][4] = fk; mk_amph_bound[n][5] = cap; mk_amph_bound[n][6] = uk; mk_amph_bound[n][7] = 0; mk_amph_bound_n = n + 1; }
}
static void amph_remove_row(int i) { if (i < 0 || i >= mk_amph_bound_n) return; for (int k = i; k + 1 < mk_amph_bound_n; k++) for (int c = 0; c < 8; c++) mk_amph_bound[k][c] = mk_amph_bound[k + 1][c]; mk_amph_bound_n = mk_amph_bound_n - 1; }
__attribute__((visibility("default"))) void mk_amph_bind(uint64_t transfer, uint64_t unit, uint64_t fleet) { amph_add(transfer, unit, fleet); amph_sidecar_write(); }
__attribute__((visibility("default"))) void mk_amph_unbind_all() { mk_amph_bound_n = 0; amph_sidecar_write(); }
// Disembark one unit. beach=1: it lands on a beach, so the landing penalty applies (organisation x mk_amph_landing_org_factor/100); beach=0: port or friendly shore, nothing is lost.
__attribute__((visibility("default"))) int mk_amph_disembark(uint64_t unit, int beach) {
    for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][1] == unit) {
        int64_t org = 0, hold = (int64_t)mk_amph_bound[i][3];   // the engine lowers the organisation of a unit in a transfer every hour; the banked value is the held one
        if (amph::rd(unit + 0x420, &org, 8)) { if (org > hold) hold = org; *(volatile int64_t *)(unit + 0x420) = beach ? hold * mk_amph_landing_org_factor / 100 : hold; if (beach) mk_amph_stat[6]++; }
        // let the engine finish the disembark itself: its arrival test fires when the unit's province id equals the transfer target (+0x50), so the target is set to the unit's province
        { uint64_t tr = mk_amph_bound[i][0], up = 0; int pid = -1; if (amph::ptr_like(tr) && amph::rd(unit + 0x1f0, &up, 8) && amph::ptr_like(up) && amph::rd(up + 0x9c, &pid, 4) && pid > 0) *(volatile int *)(tr + 0x50) = pid; }
        amph_remove_row(i); amph_sidecar_write(); return 1; }
    return 0;
}
static std::chrono::steady_clock::time_point g_amph_load_done;   // set when the engine finished loading a game
static bool g_amph_rebound = false; static bool g_amph_pending_loaded = false; static std::vector<std::string> g_amph_pending; static int g_amph_rebound_ok = 0, g_amph_rebound_bad = 0;
// Rebind from the snapshot (latest block not after the loaded hour). The engine links a unit to its transfer (unit+0x2f0) a little after the load (the log shows it is not there yet while the game is paused), so rows
// that are valid except for that link stay pending and are retried (from the idle poll and from the first transfer tick) until the engine has linked them.
static void amph_rebind_from_sidecar() {
    if (!g_amph_pending_loaded) { g_amph_pending_loaded = true; g_amph_rebound_ok = g_amph_rebound_bad = 0; std::string path = amph_sidecar_path(); std::vector<AmphSnap> all = amph_snap_read(path); long h = (long)mk::hours(); const AmphSnap *sn = nullptr; for (auto &x : all) if (x.hours <= h && (!sn || x.hours > sn->hours)) sn = &x;   // the latest block not after the loaded hour
        if (!sn) { mk_log("[amph] sidecar rebind: no snapshot at or before hour %ld in %s (nothing bound)", h, path.c_str()); g_amph_rebound = true; return; }
        g_amph_pending.clear(); for (const std::string &r : sn->rows) { unsigned long long tk = 0, gk = 0; if (r[0] == 'g') { if (sscanf(r.c_str() + 1, "%llx %llx", &tk, &gk) == 2 && tk && gk) g_tf_army[tk] = gk; } else g_amph_pending.push_back(r); }
        mk_log("[amph] sidecar rebind: %zu task force army link(s) read", g_tf_army.size()); mk_log("[amph] sidecar rebind: snapshot of hour %ld has %zu row(s) (loaded hour %ld)", sn->hours, g_amph_pending.size(), h); }
    std::vector<std::string> still; for (const std::string &row : g_amph_pending) { unsigned long long uk = 0, fk = 0; long long hold = -1; if (sscanf(row.c_str(), "%llx %llx %lld", &uk, &fk, &hold) < 2) continue;
        uintptr_t u = amph_resolve(uk), fl = amph_resolve(fk); uint64_t tr = 0, up = 0, fp = 0;
        bool vu = amph::ptr_like(u), vf = amph::ptr_like(fl), vt = vu && amph::rd(u + 0x2f0, &tr, 8) && amph::ptr_like(tr), vp = vu && vf && amph::rd(u + 0x1f0, &up, 8) && amph::rd(fl + 0x1f0, &fp, 8) && up == fp;
        if (vu && vf && vt) { amph_add(tr, u, fl, hold); g_amph_rebound_ok++; mk_amph_stat[5]++; }   // same province is not required: a moving task force has its divisions one hop behind
        else if (vu && vf && !vt) { still.push_back(row); static int dl = 0; if (dl++ < 12) { uint64_t t2 = 0; amph::rd(u + 0x2f0, &t2, 8); mk_log("[amph] sidecar row pending: unit %llx +0x2f0 = %llx, transfer ticks seen %llu, hour %ld", (unsigned long long)u, (unsigned long long)t2, (unsigned long long)mk_amph_stat[0], (long)mk::hours()); } }   // the engine has not linked the transfer yet
        else { g_amph_rebound_bad++; mk_log("[amph] sidecar row not rebound: unit %s, task force %s, in a transfer %s, same province %s", vu ? "found" : "MISSING", vf ? "found" : "MISSING", vt ? "yes" : "NO", vp ? "yes" : "NO"); } }
    g_amph_pending = still;
    if (!still.empty() && std::chrono::duration<double>(std::chrono::steady_clock::now() - g_amph_load_done).count() > 20.0) {   // rows whose division never got a transfer (landed, lost): give up, or the army sync and the rebind gate would wait forever
        for (const std::string &r : still) { (void)r; g_amph_rebound_bad++; } mk_log("[amph] sidecar rebind: %zu row(s) never got a transfer from the engine and were dropped", still.size()); g_amph_pending.clear(); still.clear(); }
    if (still.empty()) { g_amph_rebound = true; mk_log("[amph] sidecar rebind: %d unit(s) bound again, %d row(s) no longer valid", g_amph_rebound_ok, g_amph_rebound_bad); }
}
// Load hook: the table is cleared BEFORE the engine rebuilds its objects, so no stale pointer survives. (No save hook: the table is written at every change, and the autosaves of this setup do not go through the usual save writers.)
MK_ORIG(amph_load, uintptr_t, (uintptr_t gs, uintptr_t archive, uintptr_t params));
// ---- cost of the plugin itself (the owner noticed some slowness): time spent in the plugin's own code per hook / per poll part, logged every 10 s (switch mk_amph_perf_log)
__attribute__((visibility("default"))) volatile int mk_amph_perf_log = 0;   // 1 = log the plugin's own cost every 10 s
enum { PF_SUBMIT, PF_BUCKET, PF_REFRESH, PF_ITEMADD, PF_POLL_CHIP, PF_POLL_DIM, PF_POLL_ROWS, PF_POLL_OTHER, PF_POLL_ALL, PF_N };
static const char *PF_NAME[PF_N] = {"command guard", "bucket", "counter refresh", "item add", "poll: chips", "poll: dim", "poll: rows+losses", "poll: other", "poll: all"};
static std::atomic<uint64_t> g_pf_ns[PF_N], g_pf_calls[PF_N];
struct PerfScope { int id; std::chrono::steady_clock::time_point t0; PerfScope(int i) : id(i), t0(std::chrono::steady_clock::now()) {} ~PerfScope() { g_pf_ns[id] += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); g_pf_calls[id]++; } };
static volatile bool g_amph_load_finished = false;
MK_HOOK(amph_load, uintptr_t, (uintptr_t gs, uintptr_t archive, uintptr_t params)) { mk_amph_bound_n = 0; g_amph_rebound = false; g_amph_load_flag = true; g_amph_load_finished = false; g_amph_pending_loaded = false; g_amph_pending.clear(); uintptr_t r = mkhook_orig_amph_load(gs, archive, params); g_amph_load_done = std::chrono::steady_clock::now(); g_amph_load_finished = true; return r; }

// ---- command funnel (FUN_10284d480(commandInterface, command, flag): every command, UI and AI, passes here; the engine's own drop path frees the command with vfn+8 and returns 0) ----
__attribute__((visibility("default"))) volatile int mk_amph_block_mode = 1;          // 1 = drop commands that reference a bound unit (except tokens in mk_amph_allow)
__attribute__((visibility("default"))) uint32_t mk_amph_allow[16] = {0x304d /*order_unassign_command*/, 0x4ce9 /*set_supply_truck_buffer_ratio_command*/, 0x282d /*selection_group_command (ctrl+N groups)*/, 0x33b3 /*set_unit_name*/, 0x3909 /*set_division_name*/, 0x3051 /*set_army_leader*/, 0x33fa /*promote_unit_leader*/, 0x4dc7 /*set_preferred_tactic*/, 0x3887 /*remove_from_army_group*/, 0x303e /*order_assign: moves the unit into the army of the order; amph_army_sync puts it back into the task force army if that was another army*/, 0x3163 /*set_invasion_source: the planner click carries the selected embarked divisions (confirmed dropped by this guard in the first test)*/, 0, 0, 0, 0, 0};
// Commands on the CARRIER that would strip or scatter its lift while divisions are embarked: merge (0x3378), move ships (0x3324), reorganize (0x3b46), detach and merge / refit (0x3b4b, 0x3b7e), set fleet (0x3b3d), delete ship (0x335e). Only seen when the command carries a bound task force key.
__attribute__((visibility("default"))) uint32_t mk_amph_tf_block[8] = {0x3378, 0x3324, 0x3b46, 0x3b4b, 0x3b7e, 0x3b3d, 0, 0};
__attribute__((visibility("default"))) uint32_t mk_amph_cmdlog[256][3];              // {command token (vfn+0x60), low 32 bits of vtable, flags: 1 refs bound unit, 2 dropped, 4 refs bound task force}
__attribute__((visibility("default"))) volatile unsigned mk_amph_cmdlog_n = 0;
__attribute__((visibility("default"))) volatile unsigned mk_amph_submit_seen = 0;
static bool buf_has_key(const uint8_t *b, size_t n, const uint64_t *keys, int nk) { for (size_t o = 0; o + 8 <= n; o += 4) { uint64_t v; memcpy(&v, b + o, 8); for (int k = 0; k < nk; k++) if (v == keys[k]) return true; } return false; }
static bool cmd_refs_keys(uintptr_t cmd, const uint64_t *keys, int nk) {   // keys inside the first 0x100 bytes, inside pointed blocks (embedded actions), and inside the key vectors {data, cap, count at +0xc} that start at cmd+0x28 / +0x30 / +0x40 (any length)
    if (!nk) return false;
    uint8_t buf[0x100]; if (!amph::rd(cmd, buf, sizeof buf)) return false;
    if (buf_has_key(buf, sizeof buf, keys, nk)) return true;
    int followed = 0;
    for (size_t o = 0x20; o + 8 <= 0x100 && followed < 10; o += 8) { uint64_t p; memcpy(&p, buf + o, 8); if (!amph::ptr_like(p) || p < 0x100000000ULL) continue; followed++; uint8_t sub[0x100]; if (amph::rd(p, sub, sizeof sub) && buf_has_key(sub, sizeof sub, keys, nk)) return true; }
    for (size_t so : {0x28, 0x30, 0x40}) { uint64_t d = 0; int c = 0; if (!amph::rd(cmd + so, &d, 8) || !amph::rd(cmd + so + 0xc, &c, 4) || !amph::ptr_like(d) || c < 1 || c > 8192) continue;
        std::vector<uint64_t> v((size_t)c); if (!amph::rd(d, v.data(), (size_t)c * 8)) continue; for (uint64_t x : v) for (int k = 0; k < nk; k++) if (x == keys[k]) return true; }
    return false;
}
static bool cmd_refs_bound(uintptr_t cmd) { uint64_t keys[256]; int nk = 0; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][6]) keys[nk++] = mk_amph_bound[i][6]; return cmd_refs_keys(cmd, keys, nk); }
static bool cmd_refs_bound_tf(uintptr_t cmd) { uint64_t keys[256]; int nk = 0; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) { uint64_t k = mk_amph_bound[i][4]; bool dup = false; for (int j = 0; j < nk; j++) if (keys[j] == k) dup = true; if (k && !dup) keys[nk++] = k; } return cmd_refs_keys(cmd, keys, nk); }
MK_ORIG(amph_submit, uintptr_t, (uintptr_t iface, uintptr_t cmd, int flag));
MK_HOOK(amph_submit, uintptr_t, (uintptr_t iface, uintptr_t cmd, int flag)) {
    mk_amph_submit_seen++;
    { PerfScope _ps(PF_SUBMIT);
    if (mk_amph_bound_n > 0 && amph::ptr_like(cmd)) {
        uint64_t vt = 0, f60 = 0; uint32_t token = 0;
        if (amph::rd(cmd, &vt, 8) && amph::rd(vt + 0x60, &f60, 8) && amph::ptr_like(f60)) {
            token = ((uint32_t (*)(uintptr_t))f60)(cmd);
            bool refs = cmd_refs_bound(cmd); bool drop = false, tfref = false;
            if (refs && mk_amph_block_mode == 1) { drop = true; for (int i = 0; i < 16; i++) if (mk_amph_allow[i] == token) drop = false; }
            if (!refs && mk_amph_block_mode == 1) { for (int i = 0; i < 8; i++) if (mk_amph_tf_block[i] && mk_amph_tf_block[i] == token) { if (cmd_refs_bound_tf(cmd)) { tfref = true; drop = true; } break; } }
            if (refs || tfref) { unsigned n = mk_amph_cmdlog_n; mk_amph_cmdlog[n % 256][0] = token; mk_amph_cmdlog[n % 256][1] = (uint32_t)vt; mk_amph_cmdlog[n % 256][2] = (refs ? 1 : 4) | (drop ? 2 : 0); mk_amph_cmdlog_n = n + 1; }
            if (drop) { static uint32_t seen[32]; static int ns = 0; bool known = false; for (int k = 0; k < ns; k++) if (seen[k] == token) known = true; if (!known && ns < 32) { seen[ns++] = token; mk_log("[amph] command dropped: token 0x%x (%s)", token, tfref ? "carrier task force" : "bound division"); } }
            if (drop) { bool player_order = false; for (uint32_t t : {0x28a2u, 0x314cu, 0x34ddu, 0x35b9u, 0x3646u, 0x28afu, 0x303eu, 0x30a0u, 0x3886u}) if (t == token) player_order = true; if (tfref) amph_notify_text("This task force carries embarked divisions: land them before merging it, moving or refitting its ships."); else if (player_order && amph_player_selected_bound()) amph_notify_text("Embarked divisions cannot be given orders until they land."); }
            if (drop) { uint64_t dtor = 0; if (amph::rd(vt + 8, &dtor, 8) && amph::ptr_like(dtor)) { ((void (*)(uintptr_t))dtor)(cmd); return 0; } }
        }
    }
    }
    return mkhook_orig_amph_submit(iface, cmd, flag);
}

// Copy the sub-province motion of the task force (next hop + progress fraction) to the embarked unit, so its map marker travels with the ship instead of jumping province by province.
__attribute__((visibility("default"))) volatile int mk_amph_mirror = 0;   // 1 = copy the task force hop/progress into the embarked division (made it look "moving" to the engine; the map counter no longer needs it)
static void amph_mirror_motion(uintptr_t unit, uintptr_t tf) {
    if (!mk_amph_mirror) { if (amph::ptr_like(unit)) { *(volatile int *)(unit + 0x20c) = 0; *(volatile int64_t *)(unit + 0x240) = 0; } return; }
    int tcnt = 0, ucap = 0; uint64_t tpath = 0, upath = 0;
    if (!amph::rd(tf + 0x20c, &tcnt, 4) || !amph::rd(unit + 0x208, &ucap, 4) || !amph::rd(unit + 0x200, &upath, 8) || !amph::ptr_like(upath) || ucap < 1) return;
    uintptr_t sl = mk_slide();
    if (tcnt > 0 && amph::rd(tf + 0x200, &tpath, 8) && amph::ptr_like(tpath)) {
        int hop = 0; if (!amph::rd(tpath, &hop, 4)) return;
        *(volatile int *)upath = hop; *(volatile int *)(unit + 0x20c) = 1;
        uint64_t ratio = ((uint64_t (*)(uintptr_t))(0x1019298e0ULL + sl))(tf);
        if (ratio > 100000) ratio = 0;
        ((void (*)(uintptr_t, int64_t))(0x10192a310ULL + sl))(unit, (int64_t)ratio);
    } else { *(volatile int *)(unit + 0x20c) = 0; *(volatile int64_t *)(unit + 0x240) = 0; }
}
// Map counter bucket (FUN_101b537d0 decides which stack slot of a province a unit's counter uses). A bound (embarked) land unit gets its own slot so its counter does not overlap the naval counter.
__attribute__((visibility("default"))) volatile int mk_amph_bucket_slot = 19;   // 19 (0x13, "Ship in port") = no stack icon is ever made for it, so an embarked division has no counter of its own; -1 = engine value
static bool amph_unit_in_land_province(uintptr_t unit) { uint64_t pv = 0, b = 0; uint8_t f = 0; return amph::rd(unit + 0x1f0, &pv, 8) && amph::ptr_like(pv) && amph::rd(pv + 0xb8, &b, 8) && amph::ptr_like(b) && amph::rd(b + 0xca, &f, 1) && (f & 1); }
MK_ORIG(amph_bucket, int, (uintptr_t unit));
MK_HOOK(amph_bucket, int, (uintptr_t unit)) {
    int slot = mk_amph_bucket_slot; PerfScope _ps(PF_BUCKET);
    if (slot >= 0 && mk_amph_bound_n > 0) for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][1] == unit) return slot;
    return mkhook_orig_amph_bucket(unit);
}

// ---- Map counter of a task force: one chip per embarked division, inside the naval counter (probe v1). The gui side is the submod copy of interface/mapicons.gui
// (children mk_amph_b1..6 / mk_amph_t1..6 of unit_counter_navy). Item layout (Confirmed in FUN_1019e2070): item+0x38 = array of task force keys, item+0x44 = count, item+0x180 = kind (1 navy).
__attribute__((visibility("default"))) volatile int mk_amph_chip_log = 0;     // 1 = log what the chip and dimming code sees (diagnostics; off by default)
__attribute__((visibility("default"))) volatile int mk_amph_chip_on = 1;      // fill and show the chips
namespace amph {
typedef uintptr_t (*find_fn_t)(uintptr_t, const char *, int, int);
static uintptr_t vf(uintptr_t o, int off) { uint64_t vt = 0, f = 0; if (!rd(o, &vt, 8) || !ptr_like(vt) || !rd(vt + off, &f, 8)) return 0; return (uintptr_t)f; }
static uintptr_t find_in(uintptr_t cont, int vo, const char *name) { uintptr_t f = vf(cont, vo); if (!f) return 0; uintptr_t r = ((find_fn_t)f)(cont, name, (int)strlen(name), 0); return (r && !(r & 7)) ? r : 0; }
static void show_widget(uintptr_t el, bool show) {   // the game's own pattern (FUN_1019e0d30): hide = vfn 0x80 then flag 0x10 at +0x65; show = clear the flag, then vfn 0x78
    uint8_t fl = 0; if (!rd(el + 0x65, &fl, 1)) return;
    if (show) { *(volatile uint8_t *)(el + 0x65) = fl & 0xef; uintptr_t f = vf(el, 0x78); if (f) ((void (*)(uintptr_t))f)(el); } else { uintptr_t f = vf(el, 0x80); if (f) ((void (*)(uintptr_t))f)(el); *(volatile uint8_t *)(el + 0x65) = fl | 0x10; } }
static void set_sprite(uintptr_t w, const char *name) { uintptr_t f = vf(w, 0x2e0); if (!f) return; std::string n(name); ((void (*)(uintptr_t, std::string *, int))f)(w, &n, 0); }
static void set_text(uintptr_t tb, const std::string &t) { std::string c = t; ((void (*)(uintptr_t, std::string *))(0x1029624a0ULL + mk_slide()))(tb, &c); }
}
static std::chrono::steady_clock::time_point g_chip_t0;
static const int CHIPS = 1;   // one chip per counter (mk_amph_b1 / mk_amph_t1)
static uintptr_t chip_cont(uintptr_t item) { uint64_t c = 0; return (amph::ptr_like(item) && amph::rd(item + 0x28, &c, 8) && amph::ptr_like(c)) ? (uintptr_t)c : 0; }
static bool chips_real(uintptr_t cont) { uintptr_t b1 = amph::find_in(cont, 0x88, "mk_amph_b1"); return b1 && b1 != amph::find_in(cont, 0x88, "mk_amph_no_such_widget"); }   // a missing name returns one shared dummy widget, so a real chip differs from it
static void chip_units_at(uint64_t arr, int n, std::vector<uintptr_t> &units) {   // list entries are task force keys, or ship keys on the port counters
    if (n < 1 || n > 64 || !amph::ptr_like(arr)) return;
    std::set<uintptr_t> tfs;
    for (int i = 0; i < n; i++) { uint64_t key = 0; if (!amph::rd(arr + 8 * (uint64_t)i, &key, 8) || !key) continue; uintptr_t o = amph_resolve(key); if (!amph::ptr_like(o)) continue;
        int t = -1; amph::rd(o + 8, &t, 4); if (t == 1) tfs.insert(o); else { uint64_t f = 0; if (amph::rd(o + 0x6f0, &f, 8) && amph::ptr_like(f)) tfs.insert((uintptr_t)f); } }
    for (uintptr_t tf : tfs) for (int k = 0; k < mk_amph_bound_n && k < 256; k++) if (mk_amph_bound[k][2] == tf) units.push_back((uintptr_t)mk_amph_bound[k][1]);
}
static void chip_units(uintptr_t item, std::vector<uintptr_t> &units) { int n = 0; uint64_t arr = 0; if (amph::rd(item + 0x44, &n, 4) && amph::rd(item + 0x38, &arr, 8)) chip_units_at(arr, n, units); }   // CUnitCounterItem: list at +0x38, count +0x44
namespace amph { static double unit_weight(uintptr_t unit); static double tf_capacity(uintptr_t tf); }
static void chip_units_mis(uintptr_t item, std::vector<uintptr_t> &units) { int n = 0; uint64_t arr = 0; if (amph::rd(item + 0x3c, &n, 4) && amph::rd(item + 0x30, &arr, 8)) chip_units_at(arr, n, units); }   // CNavalMissionUnitItem: list at +0x30, count +0x3c
static double chip_org(uintptr_t unit) {   // organisation shown on the map: the held value of a bound division (no flicker between the engine's drain and the plugin's restore)
    for (int k = 0; k < mk_amph_bound_n && k < 256; k++) if (mk_amph_bound[k][1] == unit) return (double)(int64_t)mk_amph_bound[k][3] / 100000.0;
    int64_t org = 0; amph::rd(unit + 0x420, &org, 8); return (double)org / 100000.0; }
static std::string chip_label(const std::vector<uintptr_t> &u) { return std::to_string(u.size()); }   // number of embarked divisions (the chip shows it next to the embark icon)
// Strength and organisation of a division as the engine's own counters read them: unit virtual calls +0x168 (strength) and +0x188 (organisation), ratios scaled by 100000 (see FUN_1019e0d30)
static double chip_ratio(uintptr_t unit, int slot) { uintptr_t f = amph::vf(unit, slot); if (!f) return 0; int64_t v = ((int64_t (*)(uintptr_t))f)(unit); if (v < 0) v = 0; if (v > 100000) v = 100000; return (double)v / 100000.0; }
static void chip_avg_ratios(const std::vector<uintptr_t> &u, double &str, double &org) { str = org = 0; if (u.empty()) return; for (uintptr_t d : u) { str += chip_ratio(d, 0x168); org += chip_ratio(d, 0x188); } str /= (double)u.size(); org /= (double)u.size(); }
static void chip_set_frame(uintptr_t w, double ratio) { if (!w) return; uintptr_t f = amph::vf(w, 0xb0); if (!f) return; int fr = 1 + (int)(ratio * 20.0 + 0.5); if (fr < 1) fr = 1; if (fr > 21) fr = 21; ((void (*)(uintptr_t, int))f)(w, fr); }   // frames are 1-based
static std::string chip_loc(const char *key) {   // localized string through the engine's own function (FUN_10281c840), so colour markup is converted like in every other tooltip; "" when the key is missing
    uint64_t str[3] = {0, 0, 0}; ((void (*)(uint64_t *, const char *, long, long))(uintptr_t)(0x10281c840ULL + mk_slide()))(str, key, 0, 0);
    bool lng = str[0] & 1; const char *d = lng ? (const char *)str[2] : (const char *)str + 1; size_t n = lng ? (size_t)str[1] : (size_t)((str[0] & 0xff) >> 1); std::string r(d ? d : "", d ? n : 0); if (lng && str[2]) ::operator delete((void *)str[2]);
    return r == key ? std::string() : r; }
static std::string chip_tip(const std::vector<uintptr_t> &u) {   // tooltip of the single chip: the whole group (MK_AMPH_Y = yellow open, MK_AMPH_E = colour end, defined in the submod localisation)
    std::string Y = chip_loc("MK_AMPH_Y"), E = chip_loc("MK_AMPH_E"), t = Y + "Embarked divisions" + E + " (" + std::to_string(u.size()) + ")"; char b[260]; double w = 0, minorg = 1e18, sumorg = 0; int shown = 0;
    for (uintptr_t d : u) { double o = chip_org(d); sumorg += o; if (o < minorg) minorg = o; w += amph::unit_weight(d);
        if (shown < 12) { snprintf(b, sizeof b, "\n  Division %d:  strength %s%d%%%s  organisation %s%d%%%s  weight %.2f", shown + 1, Y.c_str(), (int)(chip_ratio(d, 0x168) * 100.0 + 0.5), E.c_str(), Y.c_str(), (int)(chip_ratio(d, 0x188) * 100.0 + 0.5), E.c_str(), amph::unit_weight(d)); t += b; shown++; } }
    if ((int)u.size() > shown) { snprintf(b, sizeof b, "\n  ... and %d more", (int)u.size() - shown); t += b; }
    double cap = 0; for (int k = 0; k < mk_amph_bound_n && k < 256 && !u.empty(); k++) if (mk_amph_bound[k][1] == u[0]) { cap = amph::tf_capacity((uintptr_t)mk_amph_bound[k][2]); break; }
    double avs = 0, avo = 0; chip_avg_ratios(u, avs, avo);
    snprintf(b, sizeof b, "\n--------------\nAverage strength: %s%d%%%s   average organisation: %s%d%%%s\nLift used: %s%.2f%s / %.2f\nClick to select all embarked divisions.", Y.c_str(), (int)(avs * 100.0 + 0.5), E.c_str(), Y.c_str(), (int)(avo * 100.0 + 0.5), E.c_str(), Y.c_str(), w, E.c_str(), cap); t += b; return t; }
static bool chip_set_tip(uintptr_t cont, uintptr_t hovered, const std::vector<uintptr_t> &units, uintptr_t tooltip_obj) {   // the tooltip object is a std::string the handlers append to (FUN_100136da0 = std::string::append)
    if (!cont || units.empty() || !amph::ptr_like(tooltip_obj) || !hovered) return false;
    bool mine = amph::find_in(cont, 0x88, "mk_amph_b1") == hovered; for (const char *n : {"mk_amph_ic", "mk_amph_bs", "mk_amph_bo"}) if (amph::find_in(cont, 0xa8, n) == hovered) mine = true;
    if (!mine) return false;
    *(std::string *)tooltip_obj = chip_tip(units); return true; }
static void chip_select_group(const std::vector<uintptr_t> &units) {   // same calls as the naval base icon: first unit replaces the selection, the rest are added
    uint64_t g = 0; if (units.empty() || !amph::rd(0x10372be88ULL + mk_slide(), &g, 8) || !amph::ptr_like(g)) return; uintptr_t sl = mk_slide();
    for (size_t i = 0; i < units.size(); i++) ((void (*)(uint64_t, uint64_t, int, char))(uintptr_t)(0x1006bce50ULL + sl))(g, units[i], i == 0 ? 1 : 0, 1);
    mk_log("[amph] chip clicked: %zu embarked division(s) selected", units.size()); }
static void chip_click_cnt(uintptr_t item) { std::vector<uintptr_t> u; chip_units(item, u); chip_select_group(u); }
static void chip_click_mis(uintptr_t item) { std::vector<uintptr_t> u; chip_units_mis(item, u); chip_select_group(u); }
typedef void (*sig_ctor_t)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
static void chip_bind(uintptr_t btn, uintptr_t owner, uintptr_t handler) {   // click signal on the button's listener list (+0x70), same recipe as the missile plugin's bind_button_plain
    uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return;
    ((sig_ctor_t)(uintptr_t)(0x101e1b900ULL + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint64_t vt70 = 0, add = 0; if (!amph::rd(btn + 0x70, &vt70, 8) || !vt70 || !amph::rd(vt70 + 0x10, &add, 8) || !add) return; ((void (*)(uintptr_t, uintptr_t))add)(btn + 0x70, sig);
}
static const char *CHIP_ICONS[] = {"mk_amph_ic", "mk_amph_bs", "mk_amph_bo"};
static void chip_show_all(uintptr_t cont, int count) {
    for (int i = 0; i < CHIPS; i++) { char nb[16], nt[16]; snprintf(nb, sizeof nb, "mk_amph_b%d", i + 1); snprintf(nt, sizeof nt, "mk_amph_t%d", i + 1);
        uintptr_t bt = amph::find_in(cont, 0x88, nb), tx = amph::find_in(cont, 0x98, nt); bool on = i < count;
        if (bt) amph::show_widget(bt, on); if (tx) { if (!on) amph::set_text(tx, ""); amph::show_widget(tx, on); }
        for (const char *n : CHIP_ICONS) { uintptr_t w = amph::find_in(cont, 0xa8, n); if (w) amph::show_widget(w, on); } }
}
static void chip_fill_parts(uintptr_t cont, const std::vector<uintptr_t> &units) {   // count text and the two bars
    if (units.empty()) return; double st, og; chip_avg_ratios(units, st, og);
    uintptr_t tx = amph::find_in(cont, 0x98, "mk_amph_t1"); if (tx) amph::set_text(tx, chip_label(units));
    chip_set_frame(amph::find_in(cont, 0xa8, "mk_amph_bs"), st); chip_set_frame(amph::find_in(cont, 0xa8, "mk_amph_bo"), og);
    static int lg = 0; if (mk_amph_chip_log && lg < 8) { lg++; uintptr_t dummy = amph::find_in(cont, 0xa8, "mk_amph_no_such_widget"); uintptr_t ic = amph::find_in(cont, 0xa8, "mk_amph_ic"), bs = amph::find_in(cont, 0xa8, "mk_amph_bs"), bo = amph::find_in(cont, 0xa8, "mk_amph_bo");
        mk_log("[amph] chip parts: %zu divisions, strength %.0f%%, organisation %.0f%%; widgets icon %s, str bar %s, org bar %s, text %s", units.size(), st * 100, og * 100, ic && ic != dummy ? "ok" : "MISSING", bs && bs != dummy ? "ok" : "MISSING", bo && bo != dummy ? "ok" : "MISSING", tx ? "ok" : "MISSING"); }
}
static std::set<uintptr_t> g_chip_items;   // naval counter items seen by the refresh hook (validated by vtable before each use)
static void chip_apply(uintptr_t item) {   // fill and show / clear the chips of one naval counter item
    uintptr_t cont = chip_cont(item); if (!cont || !chips_real(cont)) return;
    std::vector<uintptr_t> units; chip_units(item, units);
    bool log = mk_amph_chip_log && !units.empty() && std::chrono::duration<double>(std::chrono::steady_clock::now() - g_chip_t0).count() > 2.0;
    if (log) { g_chip_t0 = std::chrono::steady_clock::now(); mk_log("[amph] chips: item %llx divisions %zu, first division in %s", (unsigned long long)item, units.size(), amph_unit_in_land_province(units[0]) ? "a land province (port)" : "the sea"); }
    if (!mk_amph_chip_on) { chip_show_all(cont, 0); return; }
    chip_fill_parts(cont, units);
    chip_show_all(cont, units.empty() ? 0 : 1);
}
static void dim_reapply(uintptr_t item);   // re-apply the embark-mode opacity right after the engine refreshed the counter (the refresh sets the colours back)
MK_ORIG(amph_cnt_refresh, uintptr_t, (uintptr_t item, uint32_t a, uintptr_t b));
MK_HOOK(amph_cnt_refresh, uintptr_t, (uintptr_t item, uint32_t a, uintptr_t b)) {
    uintptr_t r = mkhook_orig_amph_cnt_refresh(item, a, b); PerfScope _ps(PF_REFRESH);
    dim_reapply(item);
    if (!amph::ptr_like(item)) return r;
    uintptr_t cont = chip_cont(item); if (!cont || !chips_real(cont)) return r;
    if (g_chip_items.insert(item).second && mk_amph_chip_log) mk_log("[amph] chips: naval item %llx registered (%zu)", (unsigned long long)item, g_chip_items.size());
    chip_apply(item);
    return r;
}
// FUN_1019db4f0(item, &unit key) puts a unit into a counter item: every item that ever holds a ship/task force gets known here, even when the engine never refreshes it afterwards
static std::set<uintptr_t> g_all_items;   // every counter item seen by the add hook (any kind): the embark-mode dimming walks it
static std::string dim_note(uintptr_t item);
static void dim_reapply(uintptr_t item);   // re-apply the embark-mode opacity right after the engine refreshed the counter (the refresh sets the colours back)   // tooltip line for army counters while the embark mode is on ("" otherwise)
MK_ORIG(amph_item_add, uintptr_t, (uintptr_t item, uintptr_t key));
MK_HOOK(amph_item_add, uintptr_t, (uintptr_t item, uintptr_t key)) {
    uintptr_t r = mkhook_orig_amph_item_add(item, key); PerfScope _ps(PF_ITEMADD);
    if (amph::ptr_like(item)) g_all_items.insert(item);
    if (amph::ptr_like(item) && !g_chip_items.count(item)) { uintptr_t cont = chip_cont(item); if (cont && chips_real(cont)) { g_chip_items.insert(item); chip_show_all(cont, 0); if (mk_amph_chip_log) mk_log("[amph] chips: item %llx registered by add (%zu)", (unsigned long long)item, g_chip_items.size()); } }
    return r;
}
// The naval MISSION counters (CNavalMissionUnitItem, vtable 0x1035e0948) are built from the same unit_counter_navy skin, so they carry the chips too. Their gui window is item+0x970 (FUN_1019c2f60 binds every child to it). They never show embarked divisions: just keep the chips hidden.
static std::set<uintptr_t> g_mis_items;
MK_ORIG(amph_mis_bind, uintptr_t, (uintptr_t item));
MK_HOOK(amph_mis_bind, uintptr_t, (uintptr_t item)) {
    uintptr_t r = mkhook_orig_amph_mis_bind(item);
    uint64_t c = 0; if (amph::ptr_like(item) && amph::rd(item + 0x970, &c, 8) && amph::ptr_like(c) && chips_real((uintptr_t)c)) { uintptr_t b1 = amph::find_in((uintptr_t)c, 0x88, "mk_amph_b1"); if (b1) { chip_bind(b1, item, (uintptr_t)chip_click_mis); uintptr_t own = amph::vf(b1, 0x240); if (own) ((void (*)(uintptr_t, uintptr_t))own)(b1, item + 0x18); } chip_show_all((uintptr_t)c, 0); /* tooltips of this class are registered per widget (vfn +0x240 with the item+0x18 interface), not on the window */ g_mis_items.insert(item); g_all_items.insert(item); if (mk_amph_chip_log) mk_log("[amph] chips: mission item %llx hidden (%zu)", (unsigned long long)item, g_mis_items.size()); }
    return r;
}
static void chip_fill(uintptr_t cont, const std::vector<uintptr_t> &units) {
    chip_fill_parts(cont, units);
    chip_show_all(cont, units.empty() ? 0 : 1);
}
static std::map<uintptr_t, uint64_t> g_mis_sig;   // item -> signature of what was last drawn on its chip (count, strength step, organisation step)
static void chip_poll_mis() {   // mission counter: task force key list at +0x30, count at +0x3c. Rate limited; a chip is only touched when its picture changes (the first version redrew every item every frame: 20-45% of the frame time)
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.25) return; t0 = now;
    static auto tf = std::chrono::steady_clock::now(); bool force = std::chrono::duration<double>(now - tf).count() > 3.0; if (force) tf = now;   // every 3 s redraw anyway (the engine may have reset the widgets)
    uintptr_t mvt = 0x1035e0948ULL + mk_slide();
    for (auto it = g_mis_items.begin(); it != g_mis_items.end();) { uintptr_t item = *it; uint64_t v = 0, c = 0, arr = 0; int n = 0;
        if (!amph::rd(item, &v, 8) || v != mvt || !amph::rd(item + 0x970, &c, 8) || !amph::ptr_like(c)) { g_mis_sig.erase(item); it = g_mis_items.erase(it); continue; }
        std::vector<uintptr_t> units; if (mk_amph_chip_on && amph::rd(item + 0x3c, &n, 4) && amph::rd(item + 0x30, &arr, 8)) chip_units_at(arr, n, units);
        uint64_t sig = 0; if (!units.empty()) { double st, og; chip_avg_ratios(units, st, og); sig = 1 + (uint64_t)units.size() * 1000003ULL + (uint64_t)(st * 20.0 + 0.5) * 1009ULL + (uint64_t)(og * 20.0 + 0.5) * 13ULL; }
        auto sg = g_mis_sig.find(item); uint64_t last = sg == g_mis_sig.end() ? ~0ULL : sg->second;
        if (sig == last && (!force || units.empty())) { ++it; continue; }
        g_mis_sig[item] = sig;
        static int lim = 20; if (!units.empty() && mk_amph_chip_log && lim-- > 0) mk_log("[amph] chips: mission item %llx shows %zu divisions", (unsigned long long)item, units.size());
        chip_fill((uintptr_t)c, units); ++it; }
}
// one-shot diagnostic (called from the flow injector): every counter item and mission item of the game, with its task force list and whether it resolves to a bound task force
static void chip_dump_bases() {   // the naval base map icons (vtable 0x1035df0a8) keep their ship rows in a gridbox at icon+0x4e0 -> +0; print what the rows are
    std::vector<uint64_t> a, b; amph::scan_vtables(0x1035df0a8ULL + mk_slide(), 0, a, b, 512); mk_log("[amph] base dump: %zu naval base icons", a.size()); int shown = 0;
    for (uint64_t ic : a) { uint64_t h = 0, grid = 0, arr = 0; int cnt = 0; if (!amph::rd(ic + 0x4e0, &h, 8) || !amph::ptr_like(h) || !amph::rd(h, &grid, 8) || !amph::ptr_like(grid) || !amph::rd(grid + 400, &arr, 8) || !amph::rd(grid + 0x19c, &cnt, 4) || cnt < 1 || cnt > 40 || !amph::ptr_like(arr)) continue;
        for (int i = 0; i < cnt && shown < 24; i++) { uint64_t it = 0, vt = 0; amph::rd(arr + 8 * (uint64_t)i, &it, 8); if (!amph::ptr_like(it) || !amph::rd(it, &vt, 8)) continue; shown++;
            int n30 = 0, n44 = 0; uint64_t p30 = 0, p38 = 0; amph::rd(it + 0x3c, &n30, 4); amph::rd(it + 0x30, &p30, 8); amph::rd(it + 0x44, &n44, 4); amph::rd(it + 0x38, &p38, 8);
            uint64_t c28 = 0, c970 = 0; amph::rd(it + 0x28, &c28, 8); amph::rd(it + 0x970, &c970, 8); bool r28 = amph::ptr_like(c28) && chips_real((uintptr_t)c28), r970 = amph::ptr_like(c970) && chips_real((uintptr_t)c970);
            std::vector<uintptr_t> u1, u2; chip_units_at(p30, n30, u1); chip_units_at(p38, n44, u2);
            mk_log("[amph] base dump: base %llx row %d item %llx vt %llx | +0x30 n %d divisions %zu chips(+0x970) %d | +0x38 n %d divisions %zu chips(+0x28) %d", (unsigned long long)ic, i, (unsigned long long)it, (unsigned long long)(vt - mk_slide()), n30, u1.size(), r970 ? 1 : 0, n44, u2.size(), r28 ? 1 : 0); } }
}
extern "C" __attribute__((visibility("default"))) void mk_amph_chip_dump() {
    chip_dump_bases();
    std::vector<uint64_t> a, b, m; amph::scan_vtables(0x1035e24e0ULL + mk_slide(), 0x1035e0948ULL + mk_slide(), a, b, 4096); m = b;
    mk_log("[amph] chip dump: %zu counter items, %zu mission items, %d bound divisions", a.size(), m.size(), mk_amph_bound_n);
    for (int pass = 0; pass < 2; pass++) for (uint64_t it : (pass ? m : a)) { uintptr_t item = (uintptr_t)it; int kind = -1, n = 0; uint64_t arr = 0, c = 0; uintptr_t cont = 0;
        if (pass == 0) { amph::rd(item + 0x180, &kind, 4); amph::rd(item + 0x44, &n, 4); amph::rd(item + 0x38, &arr, 8); amph::rd(item + 0x28, &c, 8); } else { amph::rd(item + 0x3c, &n, 4); amph::rd(item + 0x30, &arr, 8); amph::rd(item + 0x970, &c, 8); }
        cont = amph::ptr_like(c) ? (uintptr_t)c : 0; bool real = cont && chips_real(cont); if (pass == 0 && kind == 0) continue;   // plain army counters are not interesting
        std::vector<uintptr_t> u; chip_units_at(arr, n, u); uintptr_t b1 = real ? amph::find_in(cont, 0x88, "mk_amph_b1") : 0; uint8_t f = 0; if (b1) amph::rd(b1 + 0x65, &f, 1);
        mk_log("[amph] chip dump: %s %llx kind %d n %d chips %d divisions %zu flag65 %02x", pass ? "MISSION" : "counter", (unsigned long long)item, kind, n, real ? 1 : 0, u.size(), f); }
}
// diagnostic (flow command "tiptest"): call the tooltip handler of every chip-carrying item that has embarked divisions, through the item's own vtable slot 20 (+0xa0), with the chip as hovered widget, and print the text
extern "C" __attribute__((visibility("default"))) void mk_amph_chip_tiptest() {
    int done = 0;
    for (int pass = 0; pass < 2; pass++) { const std::set<uintptr_t> &set = pass ? g_mis_items : g_chip_items;
        for (uintptr_t item : set) { std::vector<uintptr_t> u; uintptr_t cont = 0;
            if (pass) { uint64_t c = 0; if (amph::rd(item + 0x970, &c, 8) && amph::ptr_like(c)) cont = (uintptr_t)c; chip_units_mis(item, u); } else { cont = chip_cont(item); chip_units(item, u); }
            if (!cont || u.empty()) continue; uintptr_t b1 = amph::find_in(cont, 0x88, "mk_amph_b1"); uint64_t vt = 0, fn = 0; if (!b1 || !amph::rd(item, &vt, 8) || !amph::rd(vt + 0xa0, &fn, 8) || !fn) continue;
            { uintptr_t bg = amph::find_in(cont, 0x88, "count_bg"); int ob = -1, oc = -1; for (int o = 0x60; o < 0x300; o += 8) { uint64_t v = 0; if (b1 && ob < 0 && amph::rd(b1 + o, &v, 8) && v == item + 0x18) ob = o; v = 0; if (bg && oc < 0 && amph::rd(bg + o, &v, 8) && v == item + 0x18) oc = o; }
              mk_log("[amph] tiptest: tooltip owner (item+0x18) found in chip at +0x%x, in count_bg at +0x%x (-1 = not found)", ob, oc); }
            std::string tip; ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t))fn)(item, b1, (uintptr_t)&tip); done++;
            for (char &ch : tip) if (ch == '\n') ch = '|';
            mk_log("[amph] tiptest: %s item %llx chip %llx divisions %zu label '%s' tooltip: %s", pass ? "mission" : "counter", (unsigned long long)item, (unsigned long long)b1, u.size(), chip_label(u).c_str(), tip.c_str()); } }
    { std::string y = chip_loc("MK_AMPH_Y"), e = chip_loc("MK_AMPH_E"), g = chip_loc("MK_AMPH_TT_PICK"); char h[200]; int m = 0; for (unsigned char c : y) m += snprintf(h + m, sizeof h - m, "%02x ", c); m += snprintf(h + m, sizeof h - m, "| "); for (unsigned char c : e) m += snprintf(h + m, sizeof h - m, "%02x ", c);
      mk_log("[amph] tiptest: loc MK_AMPH_Y/E bytes: %s (len %zu/%zu); MK_AMPH_TT_PICK len %zu", h, y.size(), e.size(), g.size()); }
    mk_log("[amph] tiptest: %d item(s) tested", done);
}
// every ~250 ms from the idle poll: a counter is only refreshed by the engine when it changes, so an embark in port would not show; re-apply to the known items
static void chip_scan() {   // every counter item of the game, found by its vtable: the registry above only knows items that went through a hooked call
    static auto t0 = std::chrono::steady_clock::now() - std::chrono::seconds(100); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 6.0) return; t0 = now;
    std::vector<uint64_t> a, b; amph::scan_vtables(0x1035e24e0ULL + mk_slide(), 0, a, b, 4096); int real = 0, added = 0;
    for (uint64_t it : a) { uintptr_t cont = chip_cont((uintptr_t)it); if (!cont || !chips_real(cont)) continue; real++; if (g_chip_items.insert((uintptr_t)it).second) added++; }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - now).count();
    static int lim = 12; if (mk_amph_chip_log && lim-- > 0) mk_log("[amph] chips: scan found %zu counter items, %d with chips, %d new, registry %zu, %.0f ms", a.size(), real, added, g_chip_items.size(), ms);
}
static int g_org_restores = 0;
__attribute__((visibility("default"))) volatile int mk_amph_orgtrace = 0;   // >0: log the organisation of the first bound divisions at every poll, that many times
static void chip_poll() {
    if (false && mk_amph_orgtrace > 0 && mk_amph_bound_n > 0) { mk_amph_orgtrace = mk_amph_orgtrace - 1; char l[400]; int m = 0; for (int k = 0; k < mk_amph_bound_n && k < 4; k++) { int64_t raw = 0; amph::rd((uintptr_t)mk_amph_bound[k][1] + 0x420, &raw, 8); m += snprintf(l + m, sizeof l - m, " [raw %.1f hold %.1f]", (double)raw / 100000.0, (double)(int64_t)mk_amph_bound[k][3] / 100000.0); }
        std::vector<uintptr_t> all; for (int k = 0; k < mk_amph_bound_n && k < 256; k++) all.push_back((uintptr_t)mk_amph_bound[k][1]); mk_log("[amph] orgtrace unit0 %llx%s label '%s'", (unsigned long long)mk_amph_bound[0][1], l, chip_label(all).c_str()); }
    for (int k = 0; k < mk_amph_bound_n && k < 256; k++) { uintptr_t u = (uintptr_t)mk_amph_bound[k][1]; int64_t raw = 0, hold = (int64_t)mk_amph_bound[k][3]; if (amph::ptr_like(u) && amph::rd(u + 0x420, &raw, 8) && raw < hold && hold > 0) { *(volatile int64_t *)(u + 0x420) = hold; g_org_restores++; } }   // organisation of an embarked division is held (owner rule): put it back every frame, so the engine's hourly drain is never on screen
    if (mk_amph_orgtrace > 0 && mk_amph_bound_n > 0) { mk_amph_orgtrace = mk_amph_orgtrace - 1; static uint64_t last[6]; static int frame = 0; frame++; uintptr_t u = (uintptr_t)mk_amph_bound[0][1]; uint64_t cur[6] = {0, 0, 0, 0, 0, 0}; uint64_t pv = 0; int pid = -1, cnt = 0; int64_t raw = 0, prog = 0, stat = 0; uint64_t tf = mk_amph_bound[0][2], tpv = 0; int tpid = -1;
        amph::rd(u + 0x1f0, &pv, 8); if (amph::ptr_like(pv)) amph::rd(pv + 0x9c, &pid, 4); amph::rd(u + 0x20c, &cnt, 4); amph::rd(u + 0x420, &raw, 8); amph::rd(u + 0x240, &prog, 8); amph::rd(tf + 0x1f0, &tpv, 8); if (amph::ptr_like(tpv)) amph::rd(tpv + 0x9c, &tpid, 4);
        stat = ((char (*)(uintptr_t))(0x10192b510ULL + mk_slide()))(u);
        cur[0] = (uint64_t)pid; cur[1] = (uint64_t)cnt; cur[2] = (uint64_t)raw; cur[3] = (uint64_t)prog; cur[4] = (uint64_t)stat; cur[5] = (uint64_t)tpid;
        if (memcmp(cur, last, sizeof cur)) { memcpy(last, cur, sizeof cur); mk_log("[amph] orgchange frame %d: unit prov %d (tf prov %d) pathcount %d progress %lld state %d raw org %.1f hold %.1f", frame, pid, tpid, cnt, (long long)prog, (int)stat, (double)raw / 100000.0, (double)(int64_t)mk_amph_bound[0][3] / 100000.0); } }
    if (mk_amph_orgtrace > 0 && mk_amph_bound_n > 0) { static int fr = 0; fr++; if (fr % 200 == 0) { std::string l; for (int k = 0; k < mk_amph_bound_n && k < 3; k++) { int64_t raw = 0; amph::rd((uintptr_t)mk_amph_bound[k][1] + 0x420, &raw, 8); char b2[80]; snprintf(b2, sizeof b2, " [raw %.1f hold %.1f]", (double)raw / 100000.0, (double)(int64_t)mk_amph_bound[k][3] / 100000.0); l += b2; } mk_log("[amph] orgcheck frame %d: restores needed so far %d,%s", fr, g_org_restores, l.c_str()); } }
    chip_poll_mis();
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.25) return; t0 = now;
    uintptr_t ivt = 0x1035e24e0ULL + mk_slide(), cvt = 0x1036bb808ULL + mk_slide();
    { static auto td = std::chrono::steady_clock::now(); static int lim = 30; if (mk_amph_chip_log && mk_amph_bound_n > 0 && lim > 0 && std::chrono::duration<double>(now - td).count() > 3.0) { td = now; lim--;
        mk_log("[amph] chip diag: %d bound divisions, fleet of bound[0] = %llx, registry %zu", mk_amph_bound_n, (unsigned long long)mk_amph_bound[0][2], g_chip_items.size());
        for (uintptr_t item : g_chip_items) { int n = 0; uint64_t arr = 0; amph::rd(item + 0x44, &n, 4); amph::rd(item + 0x38, &arr, 8); if (n < 1 || n > 64 || !amph::ptr_like(arr)) continue; char l[400]; int m = snprintf(l, sizeof l, "item %llx n %d keys:", (unsigned long long)item, n);
            for (int i = 0; i < n && i < 8; i++) { uint64_t key = 0; amph::rd(arr + 8 * (uint64_t)i, &key, 8); uintptr_t o = amph_resolve(key); int t = -1; if (amph::ptr_like(o)) amph::rd(o + 8, &t, 4); m += snprintf(l + m, sizeof l - m, " [%llx obj %llx type %d]", (unsigned long long)key, (unsigned long long)o, t); }
            mk_log("[amph] chip diag: %s", l); } } }
    for (auto it = g_chip_items.begin(); it != g_chip_items.end();) { uintptr_t item = *it; uint64_t v = 0, k = 0, c = 0, cv = 0;
        bool ok = amph::rd(item, &v, 8) && v == ivt && amph::rd(item + 0x28, &c, 8) && amph::ptr_like(c) && amph::rd(c, &cv, 8) && cv == cvt;
        if (!ok) { it = g_chip_items.erase(it); continue; } chip_apply(item); ++it; }
}
// constructor binding (FUN_1019dacb0): every chip starts hidden; the click of the single chip selects all embarked divisions of the counter
MK_ORIG(amph_cnt_ctor, uintptr_t, (uintptr_t item));
MK_HOOK(amph_cnt_ctor, uintptr_t, (uintptr_t item)) {
    uintptr_t r = mkhook_orig_amph_cnt_ctor(item);
    if (!amph::ptr_like(item)) return r;
    uintptr_t cont = chip_cont(item); if (!cont || !chips_real(cont)) return r;
    uintptr_t b1 = amph::find_in(cont, 0x88, "mk_amph_b1"); if (b1) chip_bind(b1, item, (uintptr_t)chip_click_cnt);
    chip_show_all(cont, 0);
    return r;
}
// tooltips: the engine builds its normal text first; when the mouse is over the chip the text is replaced by the group summary
MK_ORIG(amph_cnt_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(amph_cnt_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tooltip_obj)) {
    uintptr_t r = mkhook_orig_amph_cnt_tooltip(item, hovered, tooltip_obj);
    if (!amph::ptr_like(item)) return r;
    { std::string note0 = dim_note(item); if (!note0.empty() && amph::ptr_like(tooltip_obj)) *(std::string *)tooltip_obj += "\n" + note0; }
    if (mk_amph_bound_n <= 0) return r;
    uintptr_t cont = chip_cont(item); if (!cont || !chips_real(cont)) return r;
    std::vector<uintptr_t> units; chip_units(item, units); if (chip_set_tip(cont, hovered, units, tooltip_obj) && mk_amph_chip_log) mk_log("[amph] chip tooltip (counter item %llx): %zu divisions", (unsigned long long)item, units.size());
    return r;
}
MK_ORIG(amph_mis_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(amph_mis_tooltip, uintptr_t, (uintptr_t item, uintptr_t hovered, uintptr_t tooltip_obj)) {
    uintptr_t r = mkhook_orig_amph_mis_tooltip(item, hovered, tooltip_obj);
    if (!amph::ptr_like(item) || mk_amph_bound_n <= 0) return r;
    uint64_t c = 0; if (!amph::rd(item + 0x970, &c, 8) || !amph::ptr_like(c)) return r;
    std::vector<uintptr_t> units; chip_units_mis(item, units); if (chip_set_tip((uintptr_t)c, hovered, units, tooltip_obj) && mk_amph_chip_log) mk_log("[amph] chip tooltip (mission item %llx): %zu divisions", (unsigned long long)item, units.size());
    return r;
}
// Organisation of an embarked division. The engine's hourly organisation update (FUN_100080bd0(unit)) clamps org to STRATEGIC_REDEPLOY_ORG_RATIO x max org (0.3 in MD) for a unit in a
// non-invasion naval transfer (condition: unit+0x2f0 != 0 and transfer+0x5c == 0), and the organisation tooltip (FUN_100076380(out, unit)) describes that cap. That clamp is what made
// the green bar jump between the held value and ~19 every hour. For a bound unit the transfer flag is set to 1 (the "invasion transfer" value, which is not capped) only while those two
// functions run, so regeneration works and the clamp does not.
static uint64_t amph_bound_transfer_of(uintptr_t unit) { for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][1] == unit) return mk_amph_bound[i][0]; return 0; }
MK_ORIG(amph_org_update, uintptr_t, (uintptr_t unit));
MK_HOOK(amph_org_update, uintptr_t, (uintptr_t unit)) {
    uint64_t tr = amph_bound_transfer_of(unit); uint8_t old = 0; bool patched = false;
    if (tr && amph::ptr_like(tr) && amph::rd(tr + 0x5c, &old, 1)) { *(volatile uint8_t *)(tr + 0x5c) = 1; patched = true; }
    uintptr_t r = mkhook_orig_amph_org_update(unit);
    if (patched) *(volatile uint8_t *)(tr + 0x5c) = old;
    return r;
}
MK_ORIG(amph_org_tooltip, uintptr_t, (uintptr_t out, uintptr_t unit));
MK_HOOK(amph_org_tooltip, uintptr_t, (uintptr_t out, uintptr_t unit)) {
    uint64_t tr = amph_bound_transfer_of(unit); uint8_t old = 0; bool patched = false;
    if (tr && amph::ptr_like(tr) && amph::rd(tr + 0x5c, &old, 1)) { *(volatile uint8_t *)(tr + 0x5c) = 1; patched = true; }
    uintptr_t r = mkhook_orig_amph_org_tooltip(out, unit);
    if (patched) *(volatile uint8_t *)(tr + 0x5c) = old;
    return r;
}
MK_ORIG(amph_transfer_tick, uintptr_t, (uintptr_t transfer));
MK_HOOK(amph_transfer_tick, uintptr_t, (uintptr_t transfer)) {
    mk_amph_stat[0]++;
    if (!g_amph_rebound) amph_rebind_from_sidecar();
    int n = mk_amph_bound_n;
    for (int i = 0; i < n && i < 256; i++) {
        if (mk_amph_bound[i][0] != transfer) continue;
        mk_amph_stat[1]++;
        uintptr_t unit = (uintptr_t)mk_amph_bound[i][1], fleet = amph_resolve(mk_amph_bound[i][4]);   // by key: a task force that was sunk, merged or deleted does not resolve (the idle poll deals with the row)
        if (!fleet) return 0;
        uint64_t fprov = 0, uprov = 0, vt = 0, setloc = 0;
        if (!amph::ptr_like(unit) || !amph::ptr_like(fleet) || !amph::rd(fleet + 0x1f0, &fprov, 8) || !amph::rd(unit + 0x1f0, &uprov, 8) || !amph::ptr_like(fprov)) return 0;
        int64_t org = 0; if (amph::rd(unit + 0x420, &org, 8)) { int64_t hold = (int64_t)mk_amph_bound[i][3]; if (org < hold) { *(volatile int64_t *)(unit + 0x420) = hold; mk_amph_stat[4]++; } else mk_amph_bound[i][3] = (uint64_t)org; }
        if (fprov != uprov) {
            if (amph::rd(unit, &vt, 8) && amph::rd(vt + 0x138, &setloc, 8) && amph::ptr_like(setloc)) { ((void (*)(uintptr_t, uint64_t))setloc)(unit, fprov); mk_amph_stat[2]++; }
            else mk_amph_stat[3]++;
        }
        amph_mirror_motion(unit, fleet);
        return 0;   // original skipped: no arrival test, no re-routing, no landing for bound transfers
    }
    return mkhook_orig_amph_transfer_tick(transfer);
}
}  // extern "C"

// =============================================================================
// Embarkation core: lift from the real ship modules, embark / disembark / land from the player's selection, report. Exported entry points (mk_amph_do_*) are used by the console
// commands below and by the lab snippets. Single player only. See docs/amphibious-embarkation-plan.md.
// =============================================================================
extern "C" {
__attribute__((visibility("default"))) volatile int mk_amph_embarking = 0;   // 1 while the plugin creates a transfer: the convoy-pool checks of the engine are answered "plenty free"
MK_ORIG(amph_conv_free_a, uintptr_t, (uintptr_t pool, uintptr_t prio, uintptr_t sub));
MK_HOOK(amph_conv_free_a, uintptr_t, (uintptr_t pool, uintptr_t prio, uintptr_t sub)) { if (mk_amph_embarking) return 0x7fffffff; return mkhook_orig_amph_conv_free_a(pool, prio, sub); }
MK_ORIG(amph_conv_free_b, uintptr_t, (uintptr_t pool, uintptr_t prio));
MK_HOOK(amph_conv_free_b, uintptr_t, (uintptr_t pool, uintptr_t prio)) { if (mk_amph_embarking) return 0x7fffffff; return mkhook_orig_amph_conv_free_b(pool, prio); }
}

namespace amph {
static std::unordered_map<std::string, double> g_lift_hull, g_lift_deck, g_lift_extra;   // lift in transport-weight units (the unit of the division weight shown in the unit panel)
static bool g_lift_init = false;
static void init_lift() {
    if (g_lift_init) return; g_lift_init = true;
    // decks: Amphibious Transport Dock, Multipurpose Helicopter Assault, Landing Helicopter Assault, Advanced / Hyper Advanced Helicopter Assault (MD module_light_flight_deck_*)
    g_lift_deck["module_light_flight_deck_1"] = 1.00; g_lift_deck["module_light_flight_deck_2"] = 1.20; g_lift_deck["module_light_flight_deck_3"] = 2.00;
    g_lift_deck["module_light_flight_deck_future_1"] = 1.50; g_lift_deck["module_light_flight_deck_future_2"] = 2.50;
    for (int h = 1; h <= 6; h++) g_lift_hull["helicopter_operator_hull_" + std::to_string(h)] = 0.25 * h;   // hull adds only to a ship that has an amphibious deck
    std::string path = std::string(getenv("HOME") ? getenv("HOME") : "") + "/Documents/Paradox Interactive/Hearts of Iron IV/amph_lift.tsv";   // optional override: "deck|hull|extra<TAB>id<TAB>lift"
    FILE *f = fopen(path.c_str(), "r"); if (!f) return; char kind[16], id[128]; double v;
    while (fscanf(f, "%15s %127s %lf", kind, id, &v) == 3) { if (kind[0] == '#') continue; if (!strcmp(kind, "deck")) g_lift_deck[id] = v; else if (!strcmp(kind, "hull")) g_lift_hull[id] = v; else if (!strcmp(kind, "extra")) g_lift_extra[id] = v; }
    fclose(f); mk_log("[amph] lift overrides read from %s", path.c_str());
}
static uint64_t rq(uint64_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }
static int pid_of(uint64_t prov) { int id = -1; if (ptr_like(prov)) rd(prov + 0x9c, &id, 4); return id; }
static uintptr_t design_of_ship(uintptr_t ship) { uint64_t data = rq(ship + 0x60); int n = 0; rd(ship + 0x6c, &n, 4); if (n < 1 || !ptr_like(data)) return 0; uint64_t d = rq(data); return ptr_like(d) ? (uintptr_t)d : 0; }
static std::unordered_map<uint64_t, double> g_design_lift;
static double design_lift(uintptr_t D) {
    auto it = g_design_lift.find(D); if (it != g_design_lift.end()) return it->second;
    init_lift(); double deck = 0, extra = 0; uint64_t h = rq(D + 0x3e0); std::string hull = ptr_like(h) ? read_std_string(h + 0x10) : ""; uint64_t P = rq(D + 0xa8);
    for (int e = 0; e < 64 && ptr_like(P); e++) { uint64_t kv[2] = {0, 0}; if (!rd(P + 16 * (uint64_t)e, kv, 16) || !ptr_like(kv[1])) break; std::string id = read_std_string(kv[1] + 0x10);
        auto d = g_lift_deck.find(id); if (d != g_lift_deck.end()) deck += d->second; auto x = g_lift_extra.find(id); if (x != g_lift_extra.end()) extra += x->second; }
    double lift = 0; if (deck > 0) { auto hh = g_lift_hull.find(hull); lift = deck + extra + (hh != g_lift_hull.end() ? hh->second : 0); }
    g_design_lift[D] = lift; return lift;
}
static double tf_capacity(uintptr_t tf) { int n = 0; rd(tf + 0x34c, &n, 4); uint64_t arr = rq(tf + 0x340); double sum = 0; if (n < 1 || n > 512 || !ptr_like(arr)) return 0;
    for (int i = 0; i < n; i++) { uint64_t ship = rq(arr + 8 * (uint64_t)i); if (!ptr_like(ship)) continue; uintptr_t D = design_of_ship(ship); if (D) sum += design_lift(D); } return sum; }
static double unit_weight(uintptr_t unit) { uint64_t st = rq(unit + 0x138); if (!ptr_like(st)) return 0; return (double)(int64_t)rq(st + 0x2a0) / 100000.0; }
static double tf_used(uintptr_t tf) { double sum = 0; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][2] == tf) sum += unit_weight((uintptr_t)mk_amph_bound[i][1]); return sum; }
static int tf_bound_count(uintptr_t tf) { int c = 0; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][2] == tf) c++; return c; }
static uintptr_t resolve_key(uint64_t key) { return amph_resolve(key); }
static uintptr_t player_country_obj() { int id = mk::player_country(); if (id <= 0) return 0; typedef void *(*cf)(const int *); return (uintptr_t)((cf)(mk::addr::COUNTRY_BY_ID + mk_slide()))(&id); }
static void player_tfs(std::vector<uintptr_t> &out) {   // country+0x238 data / +0x244 count: CFleet pointers (CCountry writer, token 0x3b34); each fleet lists its task forces at fleet+0xb0 / +0xbc (CFleet writer, token 0x3b35)
    uintptr_t c = player_country_obj(); if (!c) return; uint64_t d = rq(c + 0x238); int n = 0; rd(c + 0x244, &n, 4); if (n < 0 || n > 4096 || !ptr_like(d)) return;
    for (int i = 0; i < n; i++) { uint64_t f = rq(d + 8 * (uint64_t)i); if (!ptr_like(f)) continue; uint64_t td = rq(f + 0xb0); int tn = 0; rd(f + 0xbc, &tn, 4); if (tn < 0 || tn > 512 || !ptr_like(td)) continue;
        for (int j = 0; j < tn; j++) { uint64_t tf = rq(td + 8 * (uint64_t)j); if (ptr_like(tf)) out.push_back((uintptr_t)tf); } } }
static void selection(std::vector<uintptr_t> &out) { uint64_t g = rq(0x10372be88ULL + mk_slide()); if (!ptr_like(g)) return; uint64_t sel = g + 0x500; int k = 0;
    for (uint64_t node = rq(sel + 0x30); ptr_like(node) && k < 1024; node = rq(node + 0x10), k++) { uint64_t u = rq(node); if (ptr_like(u)) out.push_back((uintptr_t)u); } }
static std::vector<uint64_t> g_remembered_keys;   // keys (unit+0x18) of the divisions of the last selection that contained divisions
static int unit_type(uintptr_t u);
static void remember_selection() {   // called every frame from the missile plugin idle hook: remembers the player's divisions while they are selected
    std::vector<uintptr_t> sel; selection(sel); std::vector<uint64_t> keys; int player = mk::player_country();
    for (uintptr_t u : sel) { if (unit_type(u) != 0) continue; int owner = -1; rd(u + 0x1e0, &owner, 4); uint64_t k = 0; if (owner == player && rd(u + 0x18, &k, 8) && k) keys.push_back(k); }
    if (!keys.empty()) g_remembered_keys = keys;
}
static int unit_type(uintptr_t u) { int t = -1; rd(u + 8, &t, 4); return t; }
static int bound_index_of_unit(uintptr_t u) { for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][1] == u) return i; return -1; }
static void center_on(int pid) {   // same virtual call as the console command goto_province: camera controller global 0x10372be80, vfn +0x1d8(controller, province id)
    uint64_t gp = rq(0x10372be80ULL + mk_slide()), vt = rq(gp), fn = rq(vt + 0x1d8), gs = rq(0x10372bf00ULL + mk_slide()); int pc = 0; rd(gs + 0x284, &pc, 4);
    if (ptr_like(gp) && ptr_like(fn) && pid > 0 && pid < pc) ((void (*)(uint64_t, int))fn)(gp, pid);
}
static bool is_land(uint64_t prov) { uint64_t b = ptr_like(prov) ? rq(prov + 0xb8) : 0; uint8_t f = 0; return ptr_like(b) && rd(b + 0xca, &f, 1) && (f & 1); }   // province type byte: bit 0 set = land (observed: port 0x09, sea 0x10 or 0x00)
static bool is_port(uint64_t prov) { return ptr_like(prov) && (((char (*)(uint64_t))(0x101280470ULL + mk_slide()))(prov) != 0); }

// create the engine transfer for one division (engine transport command, destination = a valid other port) and bind it to the task force
static bool embark_one(uintptr_t unit, uintptr_t tf, const std::vector<int> &dests, std::string &why) {
    int from = pid_of(rq(unit + 0x1f0)); if (from <= 0) { why = "no province"; return false; }
    typedef void (*ctor_t)(void *, uint64_t, int, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *); typedef void (*reset_t)(uint64_t, uint64_t); typedef void (*req_t)(uintptr_t, int);
    uintptr_t sl = mk_slide(); mk_amph_embarking = 1; bool ok = false;
    for (int dest : dests) { if (dest == from) continue; alignas(16) uint8_t c[0x60]; memset(c, 0, sizeof c); ((ctor_t)(0x100b3adc0ULL + sl))(c, unit, from, dest, 0, 0);
        if (!((valid_t)(0x100b3ae20ULL + sl))(c, 0)) continue; ((exec_t)(0x100b3add0ULL + sl))(c); if (ptr_like(rq(unit + 0x2f0))) { ok = true; break; } }
    mk_amph_embarking = 0; if (!ok) { why = "the engine refused the transfer (no valid port route)"; return false; }
    uint64_t tr = rq(unit + 0x2f0); ((req_t)(0x1001bb1a0ULL + sl))(tr + 0x88, 0);      // warship-borne troops do not use the convoy pool
    mk_amph_bind(tr, unit, tf); ((reset_t)(0x101923df0ULL + sl))(unit, rq(unit + 0x1f0)); return true;
}
}  // namespace amph

extern "C" {
static void embark_core(const std::vector<uintptr_t> &forced, char *out, int n) {
    std::string msg; std::vector<uintptr_t> sel, tfs; amph::selection(sel); amph::player_tfs(tfs); int player = mk::player_country();
    std::vector<uintptr_t> divs, sel_tfs = forced; for (uintptr_t u : sel) { int t = amph::unit_type(u); if (t == 0) divs.push_back(u); else if (t == 1 && forced.empty()) sel_tfs.push_back(u); }
    bool from_memory = false; if (divs.empty()) { for (uint64_t k : amph::g_remembered_keys) { uintptr_t u = amph::resolve_key(k); if (amph::ptr_like(u) && amph::unit_type(u) == 0) divs.push_back(u); } from_memory = !divs.empty(); }
    if (divs.empty()) { snprintf(out, n, "Select the divisions to embark first (they must stand in a port with an amphibious task force), then select the task force."); return; }
    int done = 0; for (uintptr_t u : divs) {
        int owner = -1; amph::rd(u + 0x1e0, &owner, 4); char nm[64]; snprintf(nm, sizeof nm, "division %llx", (unsigned long long)u);
        if (owner != player) { msg += std::string(nm) + ": not yours\n"; continue; }
        if (amph::ptr_like(amph::rq(u + 0x2f0))) { msg += std::string(nm) + ": already in a transfer\n"; continue; }
        uint64_t prov = amph::rq(u + 0x1f0); int pid = amph::pid_of(prov); if (!amph::is_land(prov) || !amph::is_port(prov)) { msg += std::string(nm) + ": province " + std::to_string(pid) + " is not a port\n"; continue; }
        uintptr_t best = 0; double bestfree = -1; const std::vector<uintptr_t> &cand = sel_tfs.empty() ? tfs : sel_tfs;
        for (uintptr_t tf : cand) { if (amph::rq(tf + 0x1f0) != prov) continue; double cap = amph::tf_capacity(tf); if (cap <= 0) continue; double fr = cap - amph::tf_used(tf); if (fr > bestfree) { bestfree = fr; best = tf; } }
        if (!best) { msg += std::string(nm) + ": no amphibious task force in province " + std::to_string(pid) + "\n"; continue; }
        double w = amph::unit_weight(u); if (bestfree + 1e-9 < w) { char b[160]; snprintf(b, sizeof b, "%s: not enough capacity (needs %.2f, free %.2f)\n", nm, w, bestfree); msg += b; continue; }
        std::vector<int> dests; for (uintptr_t tf : tfs) { int d = amph::pid_of(amph::rq(tf + 0x1f0)); if (d > 0 && d != pid) dests.push_back(d); }
        std::string why; if (amph::embark_one(u, best, dests, why)) { done++; char b[160]; snprintf(b, sizeof b, "%s embarked (weight %.2f, task force now %.2f / %.2f)\n", nm, w, amph::tf_used(best), amph::tf_capacity(best)); msg += b; } else msg += std::string(nm) + ": " + why + "\n";
    }
    char head[96]; snprintf(head, sizeof head, "Embarked %d of %zu division(s)%s.\n", done, divs.size(), from_memory ? " (the divisions of your last selection)" : ""); snprintf(out, n, "%s%s", head, msg.c_str());
}
__attribute__((visibility("default"))) void mk_amph_do_embark(char *out, int n) { embark_core(std::vector<uintptr_t>(), out, n); }
__attribute__((visibility("default"))) void mk_amph_do_embark_on(uintptr_t tf, char *out, int n) { std::vector<uintptr_t> f; if (tf) f.push_back(tf); embark_core(f, out, n); }
static void disembark_units(const std::vector<uintptr_t> &units, char *out, int n) {
    std::string msg; int player = mk::player_country();
    if (units.empty()) { snprintf(out, n, "Select embarked divisions or their task force first."); return; }
    int done = 0, sea_target = 0; std::vector<uintptr_t> sea_units; for (uintptr_t u : units) { uint64_t prov = amph::rq(u + 0x1f0); int pid = amph::pid_of(prov), owner = -1; if (amph::ptr_like(prov)) amph::rd(prov + 0x188, &owner, 4);
        char nm[64]; snprintf(nm, sizeof nm, "division %llx", (unsigned long long)u);
        if (!amph::is_land(prov) && amph::ptr_like(prov)) {   // at sea: a beach landing next to the task force. Exactly one hostile coastal land province = land there, otherwise list the candidates
            std::vector<int> adj, hostile, other; amph_prov_adjacent(prov, adj); for (int id : adj) { uint64_t pp = amph_province(id); if (!amph::ptr_like(pp) || !amph::is_land(pp)) continue; (amph_hostile_province(u, pp) ? hostile : other).push_back(id); }
            { uint64_t fk = 0; for (int bi = 0; bi < mk_amph_bound_n && bi < 256; bi++) if (mk_amph_bound[bi][1] == u) fk = mk_amph_bound[bi][4]; uintptr_t tfp = fk ? amph_resolve(fk) : 0; std::string pm; if (tfp && !(adj.empty())) { if (amph_pick_start(tfp, pm)) { snprintf(out, n, "%s", pm.c_str()); return; } if (pm.find("already") != std::string::npos) { snprintf(out, n, "%s", pm.c_str()); return; } } }
            if (hostile.size() == 1) { sea_target = hostile[0]; sea_units.push_back(u); continue; }
            std::string l; for (int id : hostile) l += " " + std::to_string(id) + "(enemy)"; for (int id : other) l += " " + std::to_string(id); msg += std::string(nm) + ": at sea. Beach landing: type mk_land <province id> with one of the coastal provinces next to the task force:" + (l.empty() ? " none" : l) + "\n"; continue; }
        if (!amph::is_land(prov) || !amph::is_port(prov) || owner != player) { msg += std::string(nm) + ": province " + std::to_string(pid) + (amph::is_land(prov) ? " is not one of your ports" : " is at sea") + " (use mk_land <province id> for a beach landing)\n"; continue; }
        if (mk_amph_disembark(u, 0)) { done++; msg += std::string(nm) + " disembarked\n"; } }
    if (!sea_units.empty()) { char b[2048]; amph_land_units(sea_units, sea_target, b, sizeof b); msg += b; }
    char head[64]; snprintf(head, sizeof head, "Disembarked %d of %zu division(s).\n", done, units.size()); snprintf(out, n, "%s%s", sea_units.empty() ? head : "", msg.c_str());
}
__attribute__((visibility("default"))) void mk_amph_do_disembark(char *out, int n) {
    std::vector<uintptr_t> sel, units; amph::selection(sel);
    for (uintptr_t u : sel) { int t = amph::unit_type(u); if (t == 0 && amph::bound_index_of_unit(u) >= 0) units.push_back(u); else if (t == 1) for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][2] == u) units.push_back((uintptr_t)mk_amph_bound[i][1]); }
    disembark_units(units, out, n);
}
__attribute__((visibility("default"))) void mk_amph_do_disembark_tf(uintptr_t tf, char *out, int n) {
    std::vector<uintptr_t> units; for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][2] == tf) units.push_back((uintptr_t)mk_amph_bound[i][1]);
    disembark_units(units, out, n);
}
// ---- embark mode: the Embark button starts it, the next divisions the player picks on the map (that stand in the task force's port) are embarked on that task force
static uintptr_t g_mode_tf = 0; static uint64_t g_mode_prov = 0; static bool g_mode_saw_tf = false; static std::chrono::steady_clock::time_point g_mode_t0;
__attribute__((visibility("default"))) volatile int mk_amph_embark_armyview = 1;   // 1: the embark mode switches the map to the army view
extern "C" void mk_amph_set_mapmode(int mode);
static int g_mode_prev_view = 2; static bool g_mode_armed = false;
extern "C" int mk_amph_get_mapmode();
static void mode_end(const char *why, bool restore_view) {   // the embark mode is over: dimming ends by itself (g_mode_tf == 0), the map goes back to the view it had before
    g_mode_tf = 0; g_mode_armed = false; mk_log("[amph] embark mode ended: %s", why); if (restore_view && mk_amph_embark_armyview) mk_amph_set_mapmode(g_mode_prev_view); }
static void mode_tick() {
    if (!g_mode_tf) return;
    uint64_t prov = amph::rq(g_mode_tf + 0x1f0); if (prov != g_mode_prov || !amph::is_land(prov)) { mode_end("the task force left the port", true); return; }
    // The mode switches the map to the army view (the naval view draws the army counters faded), which clears the selection. After that the first thing the player selects decides:
    // divisions standing in this port -> they are embarked; anything else (another unit, a task force, a ship) -> the embark is cancelled and the view goes back.
    std::vector<uintptr_t> sel; amph::selection(sel); int eligible = 0, player = mk::player_country();
    for (uintptr_t u : sel) { if (amph::unit_type(u) == 0) { int owner = -1; amph::rd(u + 0x1e0, &owner, 4); if (owner == player && !amph::ptr_like(amph::rq(u + 0x2f0)) && amph::rq(u + 0x1f0) == prov) eligible++; } }
    double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_mode_t0).count();
    if (!g_mode_armed) { if (sel.empty() || age > 1.5) g_mode_armed = true; else return; }   // wait for the selection to be cleared by the view switch
    if (sel.empty()) return;
    if (eligible == 0) { mode_end("the selection is not a division standing in this port", true); return; }
    // A box selection grows while the mouse is dragged: embarking on the first frame with a division took only that one. Wait until the selection has not changed for a moment.
    { static uint64_t last_sig = 0; static std::chrono::steady_clock::time_point last_change; uint64_t sig = sel.size() * 1469598103934665603ULL; for (uintptr_t u : sel) sig = (sig ^ (uint64_t)u) * 1099511628211ULL; auto nw = std::chrono::steady_clock::now();
      if (sig != last_sig) { last_sig = sig; last_change = nw; return; } if (std::chrono::duration<double>(nw - last_change).count() < 0.6) return; }
    char b[4096]; std::vector<uintptr_t> f(1, g_mode_tf); uintptr_t tf = g_mode_tf; g_mode_tf = 0; g_mode_armed = false; embark_core(f, b, sizeof b); mk_log("[amph] embark mode: %s", b);
    { std::string all = b; size_t nl = all.find('\n'); std::string detail = nl == std::string::npos ? "" : all.substr(nl + 1), why; int lines = 0;   // tell the player why a division was not embarked (capacity, not in port, engine refusal)
      for (size_t pos = 0; pos < detail.size() && lines < 3;) { size_t e = detail.find('\n', pos); if (e == std::string::npos) e = detail.size(); std::string ln = detail.substr(pos, e - pos); pos = e + 1; if (ln.find(" embarked (weight") != std::string::npos || ln.empty()) continue; size_t c = ln.find(": "); why += (c == std::string::npos ? ln : ln.substr(c + 2)) + "\n"; lines++; }
      if (!why.empty()) amph_notify_text("Not every division was embarked:\n" + why); }
    { uint64_t g = amph::rq(0x10372be88ULL + mk_slide());   // back to the ship screen: selection = the task force only (the same calls a map click makes)
      if (amph::ptr_like(g)) { uintptr_t sl = mk_slide(); ((void (*)(uint64_t))(uintptr_t)(0x1006bd0e0ULL + sl))(g); ((void (*)(uint64_t, uint64_t, int, char))(uintptr_t)(0x1006bce50ULL + sl))(g, tf, 0, 0); } }
}
__attribute__((visibility("default"))) void mk_amph_embark_mode_start(uintptr_t tf, char *out, int n) {
    uint64_t prov = amph::rq(tf + 0x1f0); if (!amph::is_land(prov) || !amph::is_port(prov)) { snprintf(out, n, "The task force must be docked in a port."); return; }
    if (amph::tf_capacity(tf) <= 0) { snprintf(out, n, "This task force has no amphibious deck."); return; }
    g_mode_tf = tf; g_mode_prov = prov; g_mode_saw_tf = false; g_mode_t0 = std::chrono::steady_clock::now(); amph::center_on(amph::pid_of(prov));
    g_mode_armed = false; g_mode_prev_view = mk_amph_get_mapmode(); if (g_mode_prev_view < 0 || g_mode_prev_view > 3) g_mode_prev_view = 2;
    if (mk_amph_embark_armyview) mk_amph_set_mapmode(0);   // army view: the army counters are not faded
    snprintf(out, n, "Embark mode: pick the divisions on the map (province %d). Free capacity %.2f.", amph::pid_of(prov), amph::tf_capacity(tf) - amph::tf_used(tf));
}
__attribute__((visibility("default"))) void mk_amph_embark_mode_cancel() {
    // the Embark button is replaced by the cancel button at the same spot; a second click that lands on it right after the first one (double click, release on the new button) must not cancel
    double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_mode_t0).count();
    if (g_mode_tf && age < 3.0) { mk_log("[amph] cancel click ignored (%.1f s after the start)", age); return; }
    if (g_mode_tf) mode_end("cancelled", true); }
__attribute__((visibility("default"))) uintptr_t mk_amph_embark_mode_tf() { return g_mode_tf; }
// ---- Embark mode: only the divisions standing in the port of the chosen task force stay at normal opacity; every other counter is dimmed.
// Colour of a gui element: virtual call +0xf8(widget, CColor*), the game's own pattern (FUN_1019dacb0 colours the attrition icon with it); CColor = vtable 0x1036b4910, floats r g b a at +0x10..+0x1c.
__attribute__((visibility("default"))) volatile int mk_amph_dim_alpha = 8;   // percent of opacity for counters that cannot be embarked
__attribute__((visibility("default"))) volatile int mk_amph_dim_hidebg = 1;   // 1: the background button of a dimmed counter is hidden too (the colour call does not make it transparent)
__attribute__((visibility("default"))) volatile int mk_amph_dim_mode = 2;      // bit 1: the named children of the counter (background, overlay, flag, bars, ...); bit 0 (the window itself) is disabled: its +0xf8 slot is not SetColor
static std::map<uintptr_t, int> g_dim_pending;   // items that still have to be restored after the embark mode
static std::map<uintptr_t, int> g_dim_state;   // item -> 1 normal, 2 dimmed
static bool g_dim_active = false; static int g_dim_applied = 0;
static void dim_color(uintptr_t w, float a) {
    if (!amph::ptr_like(w)) return; uintptr_t f = amph::vf(w, 0xf8); if (!f) return;
    alignas(16) uint8_t c[0x20]; memset(c, 0, sizeof c); *(uint64_t *)c = 0x1036b4910ULL + mk_slide(); float rgba[4] = {1.f, 1.f, 1.f, a}; memcpy(c + 0x10, &rgba[0], 4); memcpy(c + 0x14, &rgba[1], 4); memcpy(c + 0x18, &rgba[2], 4); memcpy(c + 0x1c, &rgba[3], 4);
    ((void (*)(uintptr_t, void *))f)(w, c);
}
static uintptr_t dim_container(uintptr_t item, bool mission) { uint64_t c = 0; return (amph::rd(item + (mission ? 0x970 : 0x28), &c, 8) && amph::ptr_like(c)) ? (uintptr_t)c : 0; }
__attribute__((visibility("default"))) volatile int mk_amph_hl_r = 100, mk_amph_hl_g = 85, mk_amph_hl_b = 30;   // highlight tint of an eligible counter, percent
static std::set<uintptr_t> g_hl_frames;   // counters whose selection frame (count_selected) was switched on by the highlight
static void dim_item(uintptr_t item, bool mission, bool dim) {
    uintptr_t cont = dim_container(item, mission); if (!cont) return; float a = dim ? (float)mk_amph_dim_alpha / 100.f : 1.f; int m = mk_amph_dim_mode;
    // (vfn +0xf8 on the counter WINDOW is not a colour setter: it crashed the game; only icons and buttons take it)
    if (m & 2) { static const char *icons[] = {"counter_overlay", "counter_ideology", "type", "flag", "large_flag", "bar_org", "bar_str", "group_marker", "general_portrait", "capital_ship", "hq_badge", "mission_type", "no_orders", "invalid_orders", "pride_of_the_fleet_icon", "low_supply", "onmap_digin_icon", "onmap_training_icon", "onmap_action_icon", "defending_area", "leader_enroute", "attrition"};
        uintptr_t bg = amph::find_in(cont, 0x88, "count_bg"); if (bg) { dim_color(bg, a); if (mk_amph_dim_hidebg) amph::show_widget(bg, !dim); } for (const char *n : icons) { if (!strcmp(n, "mission_type") || true) {} }
        { uintptr_t ab = amph::find_in(cont, 0x88, "air_base_icon"); if (ab) { dim_color(ab, a); if (mk_amph_dim_hidebg) amph::show_widget(ab, !dim); } }
        if (mk_amph_dim_hidebg) for (const char *n : {"group_marker", "mission_type", "pride_of_the_fleet_icon", "capital_ship"}) { uintptr_t w = amph::find_in(cont, 0xa8, n); if (w) amph::show_widget(w, !dim); }   /* the coloured strip at the right edge is the group marker: the engine repaints its colour with full opacity, so it is hidden */
        for (const char *n : icons) { uintptr_t w = amph::find_in(cont, 0xa8, n); if (w) dim_color(w, a); }
        uintptr_t b1 = amph::find_in(cont, 0x88, "mk_amph_b1"); if (b1) { dim_color(b1, a); if (dim) amph::show_widget(b1, false); }
        if (dim) for (const char *n : {"mk_amph_ic", "mk_amph_bs", "mk_amph_bo"}) { uintptr_t w = amph::find_in(cont, 0xa8, n); if (w) amph::show_widget(w, false); }
        if (dim) { uintptr_t t = amph::find_in(cont, 0x98, "mk_amph_t1"); if (t) amph::show_widget(t, false); } }
    g_dim_applied++;
}
static void dim_texts(uintptr_t item, bool mission, bool hide) {   // the numbers of a dimmed counter are hidden (text widgets are not dimmed by the colour call)
    uintptr_t cont = dim_container(item, mission); if (!cont) return;
    for (const char *n : {"count_txt", "capital_count_txt", "mk_amph_t1"}) { uintptr_t w = amph::find_in(cont, 0x98, n); if (w) amph::show_widget(w, !hide); }
}
static void dim_highlight(uintptr_t item, bool mission, bool on) {   // eligible counter: warm tint on the background and the flag, plus the selection frame
    uintptr_t cont = dim_container(item, mission); if (!cont) return; uintptr_t bg = amph::find_in(cont, 0x88, "count_bg"); uintptr_t sel = amph::find_in(cont, 0xa8, "count_selected");
    if (bg) { alignas(16) uint8_t c[0x20]; memset(c, 0, sizeof c); *(uint64_t *)c = 0x1036b4910ULL + mk_slide(); float v[4] = {on ? mk_amph_hl_r / 100.f : 1.f, on ? mk_amph_hl_g / 100.f : 1.f, on ? mk_amph_hl_b / 100.f : 1.f, 1.f}; memcpy(c + 0x10, v, 16); uintptr_t f = amph::vf(bg, 0xf8); if (f) ((void (*)(uintptr_t, void *))f)(bg, c); }
    if (sel) { amph::show_widget(sel, on); if (on) g_hl_frames.insert(item); else g_hl_frames.erase(item); }
}
static bool item_eligible(uintptr_t item, bool mission) {   // true: the counter holds something that can be embarked now (a division of ours standing in the chosen port, not embarked) or is the chosen task force
    int n = 0; uint64_t arr = 0; if (!amph::rd(item + (mission ? 0x3c : 0x44), &n, 4) || !amph::rd(item + (mission ? 0x30 : 0x38), &arr, 8) || n < 1 || n > 64 || !amph::ptr_like(arr)) return false; int player = mk::player_country();
    for (int i = 0; i < n; i++) { uint64_t key = 0; if (!amph::rd(arr + 8 * (uint64_t)i, &key, 8) || !key) continue; uintptr_t o = amph_resolve(key); if (!amph::ptr_like(o)) continue; int t = -1; amph::rd(o + 8, &t, 4);
        if (t == 1) { if (o == g_mode_tf) return true; }
        else if (t == 0 || t == 0xd) { int owner = -1; amph::rd(o + 0x1e0, &owner, 4); if (owner == player && !amph::ptr_like(amph::rq(o + 0x2f0)) && amph::rq(o + 0x1f0) == g_mode_prov) return true; } }
    return false;
}
static void dim_apply(uintptr_t item, bool mission, bool dim) {   // dim: everything at the low opacity, numbers hidden. eligible army counter: full opacity everywhere, warm tint and the selection frame
    int k0 = 0; amph::rd(item + 0x180, &k0, 4); bool army = !mission && k0 == 0;
    dim_item(item, mission, dim);
    if (dim) dim_texts(item, mission, true); else { dim_texts(item, mission, false); if (army) dim_highlight(item, mission, true); }
}
static void dim_reapply(uintptr_t item) {
    if (!g_mode_tf || !amph::ptr_like(item) || !g_all_items.count(item)) return; int cn = 0; amph::rd(item + 0x44, &cn, 4); if (cn < 1) return;
    uint64_t v = 0; if (!amph::rd(item, &v, 8) || v != 0x1035e24e0ULL + mk_slide()) return; dim_apply(item, false, !item_eligible(item, false));
}
static std::string dim_note(uintptr_t item) {   // tooltip line of an army counter while the embark mode is on
    if (!g_mode_tf || !amph::ptr_like(item)) return ""; int kind = -1; if (!amph::rd(item + 0x180, &kind, 4) || kind != 0) return "";
    std::string R = chip_loc("MK_AMPH_R"), G = chip_loc("MK_AMPH_G"), E = chip_loc("MK_AMPH_E");
    return item_eligible(item, false) ? G + "Can be embarked: standing in this port." + E : R + "Cannot be embarked: only divisions standing in this task force's port can." + E;
}
static void dim_poll() {
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.2) return; t0 = now;
    uintptr_t ivt = 0x1035e24e0ULL + mk_slide(), mvt = 0x1035e0948ULL + mk_slide();
    static int last_mode = -1, last_alpha = -1; if (last_mode != mk_amph_dim_mode || last_alpha != mk_amph_dim_alpha) { last_mode = mk_amph_dim_mode; last_alpha = mk_amph_dim_alpha; g_dim_state.clear(); }   // parameters changed (lab switches): apply again
    if (g_mode_tf) { g_dim_active = true; g_dim_pending.clear(); int dimmed = 0, normal = 0; std::string exOk, exNo;
        for (auto it = g_all_items.begin(); it != g_all_items.end();) { uintptr_t item = *it; uint64_t v = 0; if (!amph::rd(item, &v, 8) || (v != ivt && v != mvt)) { g_dim_state.erase(item); it = g_all_items.erase(it); continue; }
            bool mission = (v == mvt); { int cn = 0; amph::rd(item + (mission ? 0x3c : 0x44), &cn, 4); if (cn < 1) { ++it; continue; } }   // pooled / empty items are not on the map
            bool dim = !item_eligible(item, mission); int want = dim ? 2 : 1; { static std::map<uintptr_t, std::chrono::steady_clock::time_point> last_at; auto &la = last_at[item]; auto nw2 = std::chrono::steady_clock::now(); bool changed = g_dim_state[item] != want; if (changed || std::chrono::duration<double>(nw2 - la).count() > (mission ? 1.5 : 4.0)) { dim_apply(item, mission, dim); la = nw2; } } if (!mission && mk_amph_chip_log) { int k = -1; amph::rd(item + 0x180, &k, 4); if (k == 0) { std::string nt = dim_note(item); if (dim && exNo.empty()) exNo = nt; if (!dim && exOk.empty()) exOk = nt; } } g_dim_state[item] = want; (dim ? dimmed : normal)++; ++it; }
        static int lg = 0; if (mk_amph_chip_log && (lg++ % 10) == 0) mk_log("[amph] dim: %d counters dimmed, %d normal, %zu known (alpha %d%%, mode %d, applied %d) | note on a dimmed army counter: %zu bytes, on an eligible one: %zu bytes", dimmed, normal, g_all_items.size(), (int)mk_amph_dim_alpha, (int)mk_amph_dim_mode, g_dim_applied, exNo.size(), exOk.size()); }
    else {
        if (g_dim_active) { g_dim_active = false;   // mode ended: every touched counter goes back to normal; pooled ones are restored when they get units again (a pooled item that kept its dimmed state showed up transparent after "Land")
            for (auto &kv : g_dim_state) g_dim_pending[kv.first] = kv.second; g_dim_state.clear(); g_hl_frames.clear(); if (mk_amph_chip_log) mk_log("[amph] dim: embark mode ended, %zu counters to restore", g_dim_pending.size()); }
        for (auto it = g_dim_pending.begin(); it != g_dim_pending.end();) { uintptr_t item = it->first; uint64_t v = 0;
            if (!amph::rd(item, &v, 8) || (v != ivt && v != mvt)) { it = g_dim_pending.erase(it); continue; }   // freed
            bool mission = (v == mvt); int cn = 0; amph::rd(item + (mission ? 0x3c : 0x44), &cn, 4); if (cn < 1) { ++it; continue; }   // pooled: wait until it is used
            if (it->second == 2) { dim_item(item, mission, false); dim_texts(item, mission, false); } else dim_highlight(item, mission, false);
            it = g_dim_pending.erase(it); } }
}
__attribute__((visibility("default"))) void mk_amph_embark_mode_start_auto(char *out, int n) {   // lab helper: the first docked task force with a lift
    std::vector<uintptr_t> tfs; amph::player_tfs(tfs); for (uintptr_t tf : tfs) { uint64_t pv = amph::rq(tf + 0x1f0); if (amph::is_land(pv) && amph::is_port(pv) && amph::tf_capacity(tf) > 0) { mk_amph_embark_mode_start(tf, out, n); return; } }
    snprintf(out, n, "no docked task force with a lift"); }
// diagnostic (flow command "dimdiag"): what the widgets of a dimmed naval counter and of an eligible army counter look like in memory (vtable, slot +0xf8 target, float fields in (0,1))
static void dim_diag_widget(const char *tag, const char *name, uintptr_t w) {
    if (!amph::ptr_like(w)) { mk_log("[amph] dimdiag %s %s: none", tag, name); return; } uint64_t vt = 0, f = 0; amph::rd(w, &vt, 8); amph::rd(vt + 0xf8, &f, 8); std::string fl;
    for (int o = 0x60; o < 0x300; o += 4) { uint32_t u = 0; amph::rd(w + o, &u, 4); float x; memcpy(&x, &u, 4); if (x > 0.001f && x < 0.999f && fl.size() < 220) { char b[32]; snprintf(b, sizeof b, " +0x%x=%.3f", o, x); fl += b; } }
    mk_log("[amph] dimdiag %s %s: widget %llx vt %llx slot0xf8 -> %llx floats:%s", tag, name, (unsigned long long)w, (unsigned long long)(vt - mk_slide()), (unsigned long long)(f - mk_slide()), fl.c_str());
}
extern "C" __attribute__((visibility("default"))) void mk_amph_dim_diag() {
    int doneA = 0, doneN = 0, total = 0, armyItems = 0; uintptr_t ivt = 0x1035e24e0ULL + mk_slide(), mvt = 0x1035e0948ULL + mk_slide();
    for (uintptr_t item : g_all_items) { uint64_t v = 0; if (!amph::rd(item, &v, 8) || (v != ivt && v != mvt)) continue; bool mission = v == mvt; int k = mission ? 1 : -1; if (!mission) amph::rd(item + 0x180, &k, 4); int cn = 0; amph::rd(item + (mission ? 0x3c : 0x44), &cn, 4); if (cn < 1) continue; total++;
        uintptr_t cont = dim_container(item, mission); if (!cont) continue; bool elig = item_eligible(item, mission); bool army = (!mission && k == 0); if (army) armyItems++;
        if (army && elig && !doneA) { doneA = 1; const char *tag = "ELIGIBLE-ARMY"; dim_diag_widget(tag, "window", cont); dim_diag_widget(tag, "count_bg(btn)", amph::find_in(cont, 0x88, "count_bg")); dim_diag_widget(tag, "type(icon)", amph::find_in(cont, 0xa8, "type")); dim_diag_widget(tag, "flag(icon)", amph::find_in(cont, 0xa8, "flag")); dim_diag_widget(tag, "counter_overlay(icon)", amph::find_in(cont, 0xa8, "counter_overlay")); dim_diag_widget(tag, "count_txt(text)", amph::find_in(cont, 0x98, "count_txt")); dim_diag_widget(tag, "count_selected(icon)", amph::find_in(cont, 0xa8, "count_selected")); }
        if (!army && !elig && !doneN) { doneN = 1; const char *tag = mission ? "DIMMED-MISSION" : "DIMMED-NAVY"; dim_diag_widget(tag, "window", cont); dim_diag_widget(tag, "count_bg(btn)", amph::find_in(cont, 0x88, "count_bg")); dim_diag_widget(tag, "group_marker(icon)", amph::find_in(cont, 0xa8, "group_marker")); } }
    mk_log("[amph] dimdiag: %d items with units (%d army), eligible-army diag %d, dimmed-naval diag %d, mode %s", total, armyItems, doneA, doneN, g_mode_tf ? "on" : "OFF");
}
// map mode (the same calls as the missile plugin's Back button): GetInstance 0x10081aac0, OnMapModeChange(instance, mode, 0) 0x10081a1c0; the current mode is *(*(instance+8))
__attribute__((visibility("default"))) int mk_amph_get_mapmode() { uintptr_t i = ((uintptr_t (*)())(uintptr_t)(0x10081aac0ULL + mk_slide()))(), p = 0; uint32_t m = 0xffffffff; if (i && amph::rd(i + 8, &p, 8) && p) amph::rd(p, &m, 4); return (int)m; }
__attribute__((visibility("default"))) void mk_amph_set_mapmode(int mode) { uintptr_t i = ((uintptr_t (*)())(uintptr_t)(0x10081aac0ULL + mk_slide()))(); if (i) ((void (*)(uintptr_t, uint32_t, int))(uintptr_t)(0x10081a1c0ULL + mk_slide()))(i, (uint32_t)mode, 0); }
// ---- one-line toast for the player (notification centre, lower right): the engine's helper FUN_10225ddd0(hud, title, body) builds a CLegacyMessagePopUpNotification and adds it to the handler at hud+0x490;
// hud = controller vfn +0xd8. Never exercised by the game itself, so it is switchable; rate limited.
__attribute__((visibility("default"))) volatile int mk_amph_notify_on = 1;
static std::mutex g_toast_mu; static std::string g_toast_body; static bool g_toast_pending = false;
static bool amph_player_selected_bound() { std::vector<uintptr_t> sel; amph::selection(sel); for (uintptr_t u : sel) if (amph::unit_type(u) == 0 && amph::bound_index_of_unit(u) >= 0) return true; return false; }
static void amph_notify_text(const std::string &body) {   // may be called from anywhere (command funnel, hooks): it only queues the text; the idle poll shows it (a toast built from inside a command dispatch crashed the game)
    if (!mk_amph_notify_on) return; std::lock_guard<std::mutex> g(g_toast_mu); g_toast_body = body; g_toast_pending = true; }
static void amph_toast_poll() {   // main loop only
    if (!g_toast_pending) return; std::string body; { std::lock_guard<std::mutex> g(g_toast_mu); body = g_toast_body; g_toast_pending = false; }
    static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(60); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - last).count() < 2.5) return; last = now;
    uint64_t ctl = 0; if (!amph::rd(0x10372be88ULL + mk_slide(), &ctl, 8) || !amph::ptr_like(ctl)) return; uintptr_t f = amph::vf((uintptr_t)ctl, 0xd8); if (!f) return;
    uintptr_t hud = ((uintptr_t (*)(uintptr_t))f)((uintptr_t)ctl); if (!amph::ptr_like(hud)) return;
    std::string title = chip_loc("MK_AMPH_MSG_TITLE"); if (title.empty()) title = "Amphibious operations"; std::string b = body;
    ((void (*)(uintptr_t, std::string *, std::string *))(0x10225ddd0ULL + mk_slide()))(hud, &title, &b);
    mk_log("[amph] notification shown: %s", body.c_str());
}
// ---- losses: a sunk ship (hook on the sink resolver FUN_100acb650, which runs once per sunk ship with the task force still intact) or a task force that is gone. Work is queued and done from the idle poll.
struct AmphLoss { uint64_t tfKey; double capB, capA; };
static std::vector<AmphLoss> g_losses; static std::mutex g_loss_mu;
MK_ORIG(amph_sink, uintptr_t, (uintptr_t tf, uintptr_t ship, uintptr_t killer, uintptr_t attacker, uintptr_t src, int mode));
MK_HOOK(amph_sink, uintptr_t, (uintptr_t tf, uintptr_t ship, uintptr_t killer, uintptr_t attacker, uintptr_t src, int mode)) {
    uint64_t key = 0; bool bound = false; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][2] == tf) { bound = true; key = mk_amph_bound[i][4]; break; }
    if (!bound) return mkhook_orig_amph_sink(tf, ship, killer, attacker, src, mode);
    double capB = amph::tf_capacity(tf); uintptr_t r = mkhook_orig_amph_sink(tf, ship, killer, attacker, src, mode);
    uintptr_t live = amph_resolve(key); double capA = live ? amph::tf_capacity(live) : 0;
    if (capA < capB - 1e-6) { std::lock_guard<std::mutex> g(g_loss_mu); g_losses.push_back({key, capB, capA}); }
    return r;
}
static void amph_damage_unit(uintptr_t unit, double frac) {   // the engine's own convoy-loss damage on ONE division: FUN_10007fe60(division, fraction x1e5, 1, 0, &no_attacker, 0, 0); division = unit vfn +0x88
    uintptr_t f = amph::vf(unit, 0x88); if (!f) return; uintptr_t div = ((uintptr_t (*)(uintptr_t))f)(unit); if (!amph::ptr_like(div)) return; int zero = 0; int64_t fr = (int64_t)(frac * 100000.0); if (fr < 1) return; if (fr > 100000) fr = 100000;
    ((void (*)(uintptr_t, int64_t, unsigned, int64_t, int *, int64_t, int64_t))(0x10007fe60ULL + mk_slide()))(div, fr, 1, 0, &zero, 0, 0);
}
static void amph_destroy_unit(uintptr_t unit) {   // the engine's immediate delete (the one behind the script effect destroy_unit): FUN_100711490(gamestate, unit, 0 = no equipment recovered, 1). The unit must still be in its transfer when it runs.
    uint64_t gs = 0; if (!amph::rd(0x10372bf00ULL + mk_slide(), &gs, 8) || !amph::ptr_like(gs)) return; ((void (*)(uint64_t, uintptr_t, int, int))(0x100711490ULL + mk_slide()))(gs, unit, 0, 1);
}
static void amph_process_losses() {
    std::vector<AmphLoss> todo; { std::lock_guard<std::mutex> g(g_loss_mu); todo.swap(g_losses); }
    for (const AmphLoss &L : todo) { std::vector<uintptr_t> units; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][4] == L.tfKey) { uintptr_t u = amph_resolve(mk_amph_bound[i][6]); if (u) units.push_back(u); }
        if (units.empty()) continue; double frac = L.capB > 1e-9 ? (L.capB - L.capA) / L.capB : 1.0; if (frac <= 0) continue; if (frac > 1) frac = 1;
        double sb = 0; for (uintptr_t u : units) sb += chip_ratio(u, 0x168); for (uintptr_t u : units) amph_damage_unit(u, frac); double sa = 0; for (uintptr_t u : units) sa += chip_ratio(u, 0x168); mk_log("[amph] lift loss: average strength %.0f%% -> %.0f%%", sb / units.size() * 100.0, sa / units.size() * 100.0);
        double used = 0; for (uintptr_t u : units) used += amph::unit_weight(u); int lost = 0;
        while (used > L.capA + 1e-6 && !units.empty()) {   // what can no longer be carried goes down with the ship: the weakest division first
            size_t worst = 0; double ws = 2; for (size_t k = 0; k < units.size(); k++) { double r = chip_ratio(units[k], 0x168); if (r < ws) { ws = r; worst = k; } }
            uintptr_t u = units[worst]; used -= amph::unit_weight(u); units.erase(units.begin() + worst);
            for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][1] == (uint64_t)u) { amph_remove_row(i); break; }
            amph_destroy_unit(u); lost++; }
        amph_sidecar_write(); mk_log("[amph] lift loss on task force %llx: %.0f%% of the lift gone, %zu division(s) damaged, %d lost", (unsigned long long)L.tfKey, frac * 100.0, units.size() + lost, lost);
        char b[200]; snprintf(b, sizeof b, "A ship of the task force was lost: embarked divisions took %.0f%% losses%s.", frac * 100.0, lost ? " and some could not be carried and were lost" : ""); amph_notify_text(b); }
}
// Rows whose unit or task force is gone. Unit gone (destroyed, disbanded): the row is dropped. Task force gone (deleted, merged away, sunk): divisions in a port are disembarked, at sea they are moved to another task force of ours in the same province that has the free lift, otherwise they are lost.
static void amph_rows_poll() {
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.25) return; t0 = now;
    for (int i = mk_amph_bound_n - 1; i >= 0; i--) { if (i >= mk_amph_bound_n) continue;
        uintptr_t u = amph_resolve(mk_amph_bound[i][6]); uint64_t tr = 0;
        if (!u || !amph::rd(u + 0x2f0, &tr, 8) || !amph::ptr_like(tr)) { mk_log("[amph] row %d dropped: the division is gone or no longer in a transfer", i); amph_remove_row(i); amph_sidecar_write(); continue; }
        mk_amph_bound[i][1] = u; mk_amph_bound[i][0] = tr;
        uintptr_t tf = amph_resolve(mk_amph_bound[i][4]);
        if (tf) { mk_amph_bound[i][2] = tf; double cap = amph::tf_capacity(tf); if (cap * 100000.0 > (double)mk_amph_bound[i][5]) mk_amph_bound[i][5] = (uint64_t)(cap * 100000.0); continue; }
        uint64_t goneKey = mk_amph_bound[i][4]; uint64_t prov = amph::rq(u + 0x1f0); bool port = amph::is_land(prov) && amph::is_port(prov); std::vector<uintptr_t> units;
        for (int k = 0; k < mk_amph_bound_n; k++) if (mk_amph_bound[k][4] == goneKey) { uintptr_t uu = amph_resolve(mk_amph_bound[k][6]); if (uu) units.push_back(uu); }
        int disembarked = 0, moved = 0, lost = 0; std::vector<uintptr_t> tfs; amph::player_tfs(tfs);
        for (uintptr_t uu : units) {
            if (port) { if (mk_amph_disembark(uu, 0)) disembarked++; continue; }
            uintptr_t best = 0; double w = amph::unit_weight(uu); for (uintptr_t c : tfs) { if (amph::rq(c + 0x1f0) != prov || c == tf) continue; if (amph::tf_capacity(c) - amph::tf_used(c) + 1e-9 >= w) { best = c; break; } }
            int idx = -1; for (int k = 0; k < mk_amph_bound_n; k++) if (mk_amph_bound[k][1] == (uint64_t)uu) idx = k;
            if (best && idx >= 0) { mk_amph_bound[idx][2] = best; mk_amph_bound[idx][4] = amph_key_of(best); mk_amph_bound[idx][5] = (uint64_t)(amph::tf_capacity(best) * 100000.0); moved++; }
            else { if (idx >= 0) amph_remove_row(idx); amph_destroy_unit(uu); lost++; } }
        amph_sidecar_write(); mk_log("[amph] task force %llx is gone: %d division(s) disembarked in port, %d moved to another task force, %d lost at sea", (unsigned long long)goneKey, disembarked, moved, lost);
        char b[200]; snprintf(b, sizeof b, "The carrier task force no longer exists: %d division(s) disembarked, %d transferred, %d lost.", disembarked, moved, lost); amph_notify_text(b);
        return; }   // the table was compacted: continue at the next poll
}
// lab / test entry points (flow injector): simulate a lift loss of `pct` percent on the task force of the first bound row; make the first bound row's task force vanish; show a toast
__attribute__((visibility("default"))) void mk_amph_test_liftloss(int pct) { if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); if (!tf) return; double cap = amph::tf_capacity(tf); std::lock_guard<std::mutex> g(g_loss_mu); g_losses.push_back({mk_amph_bound[0][4], cap, cap * (100 - pct) / 100.0}); }
__attribute__((visibility("default"))) void mk_amph_test_gone() { if (mk_amph_bound_n < 1) return; uint64_t k = mk_amph_bound[0][4]; for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][4] == k) mk_amph_bound[i][4] = 0x7fff00001234ULL; }   // an unresolvable key
// lab: what a load does to the plugin without a real load: write the snapshot, forget the table (as the load hook does) and let the idle poll rebind from the file
__attribute__((visibility("default"))) void mk_amph_test_reload() { amph_sidecar_write(); mk_amph_bound_n = 0; g_amph_rebound = false; g_amph_pending_loaded = false; g_amph_pending.clear(); mk_log("[amph] test reload: table cleared, the poll must rebind from the snapshot"); }
__attribute__((visibility("default"))) void mk_amph_test_orphan() {   // lab: forget the table (the transfers stay) and select the task force and its divisions, as a player would to repair
    if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); std::vector<uintptr_t> us; for (int i = 0; i < mk_amph_bound_n; i++) us.push_back((uintptr_t)mk_amph_bound[i][1]); mk_amph_bound_n = 0;
    uint64_t g = 0; if (!amph::rd(0x10372be88ULL + mk_slide(), &g, 8) || !amph::ptr_like(g)) return; uintptr_t sl = mk_slide(); ((void (*)(uint64_t))(uintptr_t)(0x1006bd0e0ULL + sl))(g); (void)tf;
    bool first = true; for (uintptr_t u : us) { ((void (*)(uint64_t, uint64_t, int, char))(uintptr_t)(0x1006bce50ULL + sl))(g, u, 0, first ? 0 : 1); first = false; } mk_log("[amph] test orphan: table cleared, task force and %zu division(s) selected", us.size()); }
__attribute__((visibility("default"))) void mk_amph_test_notify() { amph_notify_text("Test message from the amphibious plugin."); }
__attribute__((visibility("default"))) void mk_amph_test_snapshot() { amph_sidecar_write(); mk_log("[amph] snapshot written for hour %ld: %s", (long)mk::hours(), amph_sidecar_path().c_str()); }
__attribute__((visibility("default"))) void mk_amph_rows_dump() { for (int i = 0; i < mk_amph_bound_n; i++) mk_log("[amph] row %d: unit %llx (key %llx) fleet %llx (key %llx) cap %.2f hold %.1f", i, (unsigned long long)mk_amph_bound[i][1], (unsigned long long)mk_amph_bound[i][6], (unsigned long long)mk_amph_bound[i][2], (unsigned long long)mk_amph_bound[i][4], (double)mk_amph_bound[i][5] / 100000.0, (double)(int64_t)mk_amph_bound[i][3] / 100000.0); mk_log("[amph] game id '%s', hour %ld", amph_game_id().c_str(), (long)mk::hours()); }
// ---- Permanent army of a task force (docs/amphibious-army-link-research.md) ----
// Every task force that carries embarked divisions owns ONE plain COrdersGroup (the player's "army"), named after it. Embarked divisions are moved into it (out of their old army, which is deleted when it
// becomes empty) and stay in it after landing. The engine primitives are the ones its own code uses outside commands (FUN_100ffbd40): create FUN_100af7110, add FUN_100958e30, delete-if-empty FUN_100af2e70.
static uintptr_t amph_group_ptr(uint64_t gk) {   // a group key resolves to an interior pointer; accept the candidate whose vtable is the plain COrdersGroup one (the army group class is not accepted)
    if (!gk) return 0; uintptr_t r = amph_resolve(gk); if (!r) return 0; uintptr_t cand[2] = {r + 0x10, r}; uint64_t want = 0x1035174a0ULL + mk_slide();
    for (uintptr_t g : cand) { uint64_t vt = 0; uint8_t ag = 0; if (amph::ptr_like(g) && amph::rd(g, &vt, 8) && vt == want && amph::rd(g + 0x39, &ag, 1) && ag == 0) return g; } return 0; }
static void amph_army_sync() {
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 2.0) return; t0 = now;
    if (mk_amph_bound_n < 1 || !g_amph_rebound) return; uintptr_t sl = mk_slide(); std::map<uint64_t, std::vector<uintptr_t>> by_tf;
    for (int i = 0; i < mk_amph_bound_n && i < 256; i++) { uint64_t fk = mk_amph_bound[i][4]; uintptr_t u = amph_resolve(mk_amph_bound[i][6]); if (fk && amph::ptr_like(u)) by_tf[fk].push_back(u); }
    bool changed = false;
    for (auto &kv : by_tf) { uint64_t fk = kv.first; uintptr_t tf = amph_resolve(fk); if (!tf) continue; std::vector<uintptr_t> &us = kv.second; uintptr_t g = 0; auto it = g_tf_army.find(fk); if (it != g_tf_army.end()) g = amph_group_ptr(it->second);
        std::vector<uintptr_t> movers; for (uintptr_t u : us) { uint64_t cur = amph::rq(u + 0xc0); if (g && cur == g) continue; movers.push_back(u); }
        if (movers.empty()) continue; std::vector<uintptr_t> old_groups;
        for (uintptr_t u : movers) {
            char can = ((char (*)(uintptr_t, int, int))(0x101928060ULL + sl))(u, 0, 1); if (!can) { static int w = 0; if (w++ < 6) mk_log("[amph] army: division %llx cannot be regrouped (group leader or in an executing naval order), left where it is", (unsigned long long)u); continue; }
            int owner = 0, gtag = 0; amph::rd(u + 0x1e0, &owner, 4);
            if (!g) { uint64_t theatre = amph::rq(u + 0x298); if (!amph::ptr_like(theatre)) continue; std::string name = amph::resolve_fleet_name(tf); if (name.empty()) name = "Amphibious task force";
                g = ((uintptr_t (*)(uint64_t, uint64_t, std::string *, uint64_t, uint64_t))(0x100af7110ULL + sl))(theatre, 0, &name, 0, 0); if (!amph::ptr_like(g)) { g = 0; continue; }
                uint64_t gkey = amph::rq(g + 8); g_tf_army[fk] = gkey; changed = true; mk_log("[amph] army: created army '%s' (group %llx, key %llx) for task force %llx", name.c_str(), (unsigned long long)g, (unsigned long long)gkey, (unsigned long long)tf); }
            amph::rd(g + 0x3c, &gtag, 4); if (gtag != owner) continue;
            uint64_t old = amph::rq(u + 0xc0); ((void (*)(uint64_t, uint64_t, int, int))(0x100958e30ULL + sl))(g, u, 1, 1); changed = true;
            if (old && old != g && std::find(old_groups.begin(), old_groups.end(), (uintptr_t)old) == old_groups.end()) old_groups.push_back((uintptr_t)old);
            static int lg = 0; if (lg++ < 30) mk_log("[amph] army: division %llx moved into the army of task force %llx (old group %llx)", (unsigned long long)u, (unsigned long long)tf, (unsigned long long)old); }
        for (uintptr_t og : old_groups) ((void (*)(uint64_t))(0x100af2e70ULL + sl))(og);   // deletes the old army when it is empty
        if (g && amph::rq(g + 0x5c) == 0) { /* never leave an empty army we created */ uint64_t theatre = amph::rq(g + 0x40); int cnt = 0; amph::rd(g + 0x5c, &cnt, 4); if (cnt == 0 && amph::ptr_like(theatre)) { ((void (*)(uint64_t, uint64_t, int))(0x100af2ea0ULL + sl))(theatre, g, 1); g_tf_army.erase(fk); changed = true; mk_log("[amph] army: the new army stayed empty and was deleted"); } } }
    if (changed) amph_sidecar_write();
}
// Naval invasion order of an army made of embarked divisions: the engine executor FUN_100b45e00 never launches units that are in a transfer, so when the order is executing and ready (preparation done,
// source/route valid) the plugin lands the bound divisions of the order itself. Called before the original, which ignores the bound units anyway (mixed armies keep working).
static void amph_order_take(uintptr_t order) {
    if (mk_amph_bound_n < 1 || !amph::ptr_like(order)) return; uintptr_t sl = mk_slide(); int type = 0; uint8_t exec = 0; amph::rd(order + 0x30, &type, 4); amph::rd(order + 0x218, &exec, 1); if (type != 3 || !exec) return;
    int n = 0; amph::rd(order + 0x1ec, &n, 4); uint64_t arr = amph::rq(order + 0x1e0); if (n < 1 || n > 512 || !amph::ptr_like(arr)) return; std::vector<uintptr_t> bound;
    for (int i = 0; i < n; i++) { uint64_t m = amph::rq(arr + 8ULL * i); if (!amph::ptr_like(m)) continue; uint64_t vt = amph::rq(m), fn = amph::ptr_like(vt) ? amph::rq(vt + 0x28) : 0; if (!amph::ptr_like(fn)) continue; uint64_t u = ((uint64_t (*)(uint64_t))fn)(m); if (amph::ptr_like(u) && amph::bound_index_of_unit(u) >= 0) bound.push_back((uintptr_t)u); }
    if (bound.empty()) return;
    if (!((char (*)(uint64_t, int))(0x1008fbb60ULL + sl))(order, 0)) return;   // not ready: preparation, route, units
    int tn = 0; amph::rd(order + 0x7c, &tn, 4); uint64_t ta = amph::rq(order + 0x70); int target = 0; if (tn > 0 && amph::ptr_like(ta)) amph::rd(ta, &target, 4); if (target <= 0) return;
    static std::map<uintptr_t, long> last_note; long hr = (long)mk::hours(); char b[1024]; std::vector<uintptr_t> todo; for (uintptr_t u : bound) { if (!amph_land_job_exists(amph_key_of(u))) todo.push_back(u); }
    if (todo.empty()) return; amph_land_units(todo, target, b, sizeof b, true); mk_log("[amph] army order: %s", b);
    if (hr - last_note[order] >= 48 && strstr(b, "not next to")) { last_note[order] = hr; amph_notify_text("The invasion order is ready but the task force is not next to the target: move it to a sea province adjacent to the target."); }
}
MK_ORIG(amph_exec_order, void, (uintptr_t navy, uintptr_t order));
MK_HOOK(amph_exec_order, void, (uintptr_t navy, uintptr_t order)) { amph_order_take(order); mkhook_orig_amph_exec_order(navy, order); }
// ---- The task force as the ORIGIN of an invasion plan (docs/amphibious-origin-research.md) ----
// The planner offers only provinces as origin, through the UI predicate FUN_100904570(province, unused, group, exclude), and starts the route at FUN_100911420(_, province) (the sea zone of a port).
// The plugin adds the sea province of every task force that carries embarked divisions, but only for the task force's own army, and makes a sea province its own launch province.
// Landing picker state (the Land button at sea drives the engine's own invasion planner tool, see docs/amphibious-landing-ui-research.md): while active, the two planner predicates are narrowed to "land provinces next to the task force".
static bool g_pick_active = false; static uintptr_t g_pick_group = 0; static int g_pick_sea = 0; static std::set<int> g_pick_adj;
static std::vector<std::pair<int, uintptr_t>> g_origin_set;   // (sea province id, army group of the task force); rebuilt from the poll, read by the two hooks on the main thread
static void amph_origin_refresh() {
    static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.4) return; t0 = now;
    std::vector<std::pair<int, uintptr_t>> v; std::set<uint64_t> seen;
    for (int i = 0; i < mk_amph_bound_n && i < 256; i++) { uint64_t fk = mk_amph_bound[i][4]; if (!fk || seen.count(fk)) continue; seen.insert(fk); uintptr_t tf = amph_resolve(fk); auto it = g_tf_army.find(fk); if (!tf || it == g_tf_army.end()) continue;
        uintptr_t g = amph_group_ptr(it->second); int pid = amph::pid_of(amph::rq(tf + 0x1f0)); if (g && pid > 0) v.push_back({pid, g}); }
    g_origin_set.swap(v); }
MK_ORIG(amph_origin_ok, char, (uintptr_t province, uintptr_t unused, uintptr_t group, uintptr_t exclude));
MK_HOOK(amph_origin_ok, char, (uintptr_t province, uintptr_t unused, uintptr_t group, uintptr_t exclude)) {
    char r = mkhook_orig_amph_origin_ok(province, unused, group, exclude); if (g_pick_active && group == g_pick_group) return 0;   // no cyan ports, no source change while the landing picker runs
    if (r || g_origin_set.empty() || !province) return r;
    int pid = *(volatile int *)(province + 0x9c);   // the engine passes a live province object
    for (auto &e : g_origin_set) if (e.first == pid && e.second == group) return 1;
    return r; }
MK_ORIG(amph_launch_prov, uintptr_t, (uintptr_t order, uintptr_t province));
MK_HOOK(amph_launch_prov, uintptr_t, (uintptr_t order, uintptr_t province)) {
    if (!g_origin_set.empty() && province) { int pid = *(volatile int *)(province + 0x9c); for (auto &e : g_origin_set) if (e.first == pid) return province; }   // a sea province with a task force is its own launch province
    return mkhook_orig_amph_launch_prov(order, province); }
MK_ORIG(amph_target_valid, char, (uintptr_t order, int province_id));
MK_HOOK(amph_target_valid, char, (uintptr_t order, int province_id)) {
    char r = mkhook_orig_amph_target_valid(order, province_id);
    if (g_pick_active && order && *(volatile int *)(order + 0xb8) == g_pick_sea) return (r && g_pick_adj.count(province_id)) ? 1 : 0;   // only our picker order (its source is the task force sea province)
    return r; }
// State machine (from the idle poll): 1 = view switched, replay the army-header click; 2 = wait for the tool to follow the selection, set mode 3 and create the order; 3 = wait for the destination.
struct PickCtx { int st = 0; uint64_t tfkey = 0; int prev_view = 2; std::chrono::steady_clock::time_point t0, step; uintptr_t order = 0; std::vector<uint64_t> units; };
static PickCtx g_pick;
static uintptr_t amph_tool() { uintptr_t sl = mk_slide(); uint64_t ctrl = amph::rq(0x10372be88ULL + sl); if (!amph::ptr_like(ctrl)) return 0; uint64_t vt = amph::rq(ctrl), fn = amph::ptr_like(vt) ? amph::rq(vt + 0xe8) : 0; if (!amph::ptr_like(fn)) return 0; uint64_t t = ((uint64_t (*)(uint64_t))fn)(ctrl); return amph::ptr_like(t) ? (uintptr_t)t : 0; }
static void amph_pick_finish(const char *why, bool restore_view) {
    uintptr_t sl = mk_slide(); uintptr_t T = amph_tool(); uint64_t ctrl = amph::rq(0x10372be88ULL + sl); uintptr_t tf = amph_resolve(g_pick.tfkey);
    if (T && g_pick.order && amph::rq(T + 0x218) == g_pick.order) {   // our temporary order is still the edited one: delete it exactly like FUN_1025c3480 does (heap command of 0x30 bytes, owned and freed by the funnel, funnel = vfn 0x90 of the tool's controller T+0x50)
        int oid = 0; amph::rd(g_pick.order + 0x214, &oid, 4); uint64_t og = amph::rq(g_pick.order + 0x38), tc = amph::rq(T + 0x50), tvt = amph::ptr_like(tc) ? amph::rq(tc) : 0, fn = amph::ptr_like(tvt) ? amph::rq(tvt + 0x90) : 0;
        if (amph::ptr_like(fn) && amph::ptr_like(og)) { uint64_t funnel = ((uint64_t (*)(uint64_t))fn)(tc); void *c = ::operator new(0x30); memset(c, 0, 0x30); ((void (*)(void *, uint64_t, int))(0x10092dfd0ULL + sl))(c, og, oid); ((uint64_t (*)(uint64_t, void *, int))(0x10284d480ULL + sl))(funnel, c, 0); }
        *(volatile uint64_t *)(T + 0x218) = 0; }
    g_pick_active = false; g_pick_group = 0; g_pick_sea = 0; g_pick_adj.clear();
    if (T && amph::rq(T + 0x90) == 3) ((void (*)(uint64_t, int))(0x1025b25e0ULL + sl))(T, 0);
    if (amph::ptr_like(ctrl) && tf) { ((void (*)(uint64_t))(0x1006bd0e0ULL + sl))(ctrl); ((void (*)(uint64_t, uint64_t, int, char))(0x1006bce50ULL + sl))(ctrl, tf, 0, 0); }
    if (restore_view) mk_amph_set_mapmode(g_pick.prev_view);
    mk_log("[amph] landing picker ended: %s", why); g_pick = PickCtx(); }
static bool amph_pick_start(uintptr_t tf, std::string &msg) {
    if (g_pick.st) { msg = "A landing is already being picked (press Esc to cancel)."; return false; }
    uint64_t fk = amph_key_of(tf); auto it = g_tf_army.find(fk); uintptr_t g = it == g_tf_army.end() ? 0 : amph_group_ptr(it->second); if (!g) { msg = "This task force has no army yet (embark a division first)."; return false; }
    uint64_t sp = amph::rq(tf + 0x1f0); if (!amph::ptr_like(sp) || amph::is_land(sp)) { msg = "The task force must be at sea to land on a beach."; return false; }
    uintptr_t any_unit = 0; for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][4] == fk) { any_unit = (uintptr_t)mk_amph_bound[i][1]; break; }
    std::vector<int> adj; amph_prov_adjacent(sp, adj); std::set<int> land; int player = mk::player_country();
    for (int id : adj) { uint64_t pp = amph_province(id); if (!amph::ptr_like(pp) || !amph::is_land(pp)) continue; int ow = 0; amph::rd(pp + 0x188, &ow, 4); if (ow == player || (any_unit && amph_hostile_province(any_unit, pp))) land.insert(id); }   // only your own territory or a country you are at war with
    if (land.empty()) { msg = "There is no coast next to the task force that you can land on (your own territory or a country you are at war with)."; return false; }
    g_pick = PickCtx(); g_pick.st = 1; g_pick.tfkey = fk; g_pick.t0 = g_pick.step = std::chrono::steady_clock::now(); g_pick.prev_view = mk_amph_get_mapmode(); if (g_pick.prev_view < 0 || g_pick.prev_view > 3) g_pick.prev_view = 2;
    g_pick_group = g; g_pick_sea = amph::pid_of(sp); g_pick_adj = land;
    for (int i = 0; i < mk_amph_bound_n && i < 256; i++) if (mk_amph_bound[i][4] == fk) g_pick.units.push_back(mk_amph_bound[i][6]);
    mk_amph_set_mapmode(0); msg = "Right-click one of the marked coastal provinces to land there (Esc cancels)."; mk_log("[amph] landing picker: started for task force %llx, sea province %d, %zu candidate coast(s)", (unsigned long long)tf, g_pick_sea, land.size()); return true; }
__attribute__((visibility("default"))) void mk_amph_test_pickclick(int province_id) {   // lab: the right click of the planner on a province (FUN_1025c7ff0 = destination semantics)
    uintptr_t T = amph_tool(); uint64_t pv = amph_province(province_id); if (!T || !amph::ptr_like(pv)) { mk_log("[amph] pickclick: no tool or province"); return; } ((void (*)(uint64_t, uint64_t))(0x1025c7ff0ULL + mk_slide()))(T, pv); mk_log("[amph] pickclick: right click sent on %d", province_id); }
__attribute__((visibility("default"))) void mk_amph_test_pickdump() {
    uintptr_t T = amph_tool(); if (!T) { mk_log("[amph] pickdump: no tool"); return; } uint64_t order = amph::rq(T + 0x218); int nt = 0, src = 0; if (amph::ptr_like(order)) { amph::rd(order + 0x7c, &nt, 4); amph::rd(order + 0xb8, &src, 4); }
    mk_log("[amph] pickdump: state %d, tool mode %llu, army %llx (picker group %llx), edited order %llx (source %d, targets %d), hover %llx, mapmode %d, active %d", g_pick.st, (unsigned long long)amph::rq(T + 0x90), (unsigned long long)amph::rq(T + 0x80), (unsigned long long)g_pick_group, (unsigned long long)order, src, nt, (unsigned long long)amph::rq(T + 0x258), mk_amph_get_mapmode(), (int)g_pick_active); }
static void amph_pick_tick() {
    if (!g_pick.st) return; auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - g_pick.step).count() < 0.15) return; g_pick.step = now; uintptr_t sl = mk_slide();
    uintptr_t tf = amph_resolve(g_pick.tfkey); auto it = g_tf_army.find(g_pick.tfkey); uintptr_t g = it == g_tf_army.end() ? 0 : amph_group_ptr(it->second); uintptr_t T = amph_tool(); uint64_t ctrl = amph::rq(0x10372be88ULL + sl);
    if (!tf || !g || !T || !amph::ptr_like(ctrl)) { amph_pick_finish("task force, army or tool lost", true); return; }
    g_pick_group = g; double age = std::chrono::duration<double>(now - g_pick.t0).count();
    if (g_pick.st == 1) {   // the view switch cleared the selection; replay the army header click: clear, select the army's divisions, tell the tool
        ((void (*)(uint64_t))(0x1006bd0e0ULL + sl))(ctrl); ((void (*)(uint64_t, uint64_t, int, char, uint64_t))(0x1025bd090ULL + sl))(T, g, 0, 0, 0); ((void (*)(uint64_t, uint64_t))(0x1025b9920ULL + sl))(T, g); g_pick.st = 2; return; }
    if (g_pick.st == 2) {
        if (amph::rq(T + 0x80) != g) { if (age > 3.0) { amph_notify_text("Could not start the landing picker."); amph_pick_finish("the tool did not take the army", true); } return; }
        ((void (*)(uint64_t, int))(0x1025b25e0ULL + sl))(T, 3); *(volatile uint8_t *)(T + 0x212) = 0;
        alignas(16) uint8_t c[0x80]; memset(c, 0, sizeof c); uint64_t emptyvec[4] = {0, 0, 0, 0}; ((void (*)(void *, uint64_t, int, uint8_t, void *, int, int))(0x100947b50ULL + sl))(c, g, g_pick_sea, 0, emptyvec, 0, 0);
        char ok = ((char (*)(void *, int))(0x1009480c0ULL + sl))(c, 0); mk_log("[amph] landing picker: create order IsValid = %d", (int)ok); if (!ok) { amph_notify_text("The invasion plan limit is reached: delete a plan first."); amph_pick_finish("order creation refused", true); return; }
        ((void (*)(void *))(0x100947e30ULL + sl))(c); uintptr_t order = (uintptr_t)amph::rq(T + 0x218); if (!amph::ptr_like(order)) { amph_pick_finish("the order was not created", true); return; }
        g_pick.order = order; g_pick_active = true; g_pick.st = 3; mk_log("[amph] landing picker: order %llx created (source %d), tool mode %llu", (unsigned long long)order, g_pick_sea, (unsigned long long)amph::rq(T + 0x90)); return; }
    if (g_pick.st == 3) {
        if (amph::rq(T + 0x90) != 3 || amph::rq(T + 0x218) != g_pick.order) { amph_pick_finish("cancelled (tool left planning mode)", true); return; }
        int nt = 0; amph::rd(g_pick.order + 0x7c, &nt, 4); if (nt < 1) return; uint64_t ta = amph::rq(g_pick.order + 0x70); int target = 0; if (amph::ptr_like(ta)) amph::rd(ta, &target, 4); if (target <= 0) return;
        std::vector<uintptr_t> units; for (uint64_t uk : g_pick.units) { uintptr_t u = amph_resolve(uk); if (amph::ptr_like(u) && amph::bound_index_of_unit(u) >= 0) units.push_back(u); }
        char b[2048]; amph_land_units(units, target, b, sizeof b); mk_log("[amph] landing picker: target %d chosen: %s", target, b); amph_notify_text(std::string(b).substr(0, std::string(b).find('\n')));
        amph_pick_finish("destination chosen", true); } }
__attribute__((visibility("default"))) void mk_amph_poll() {
    if (g_amph_load_flag) { g_amph_load_flag = false; g_mode_tf = 0; g_mode_armed = false; g_all_items.clear(); g_chip_items.clear(); g_mis_items.clear(); g_mis_sig.clear(); g_dim_state.clear(); g_dim_pending.clear(); g_tf_army.clear(); g_dim_active = false; { std::lock_guard<std::mutex> g(g_loss_mu); g_losses.clear(); } mk_log("[amph] a game was loaded: bindings and map-counter registries reset"); }
    { static auto tr0 = std::chrono::steady_clock::now(); auto nw = std::chrono::steady_clock::now();
      if (!g_amph_rebound && !g_amph_load_flag && g_amph_load_finished && std::chrono::duration<double>(nw - g_amph_load_done).count() > 1.5 && std::chrono::duration<double>(nw - tr0).count() > 0.5 && mk::hours() > 0) { tr0 = nw; amph_rebind_from_sidecar(); } }   // right after a load, from the poll: a paused game has no transfer ticks to do it
    PerfScope _all(PF_POLL_ALL);
    { PerfScope p(PF_POLL_OTHER); amph::remember_selection(); mode_tick(); }
    { PerfScope p(PF_POLL_CHIP); chip_poll(); }
    { PerfScope p(PF_POLL_DIM); dim_poll(); }
    { PerfScope p(PF_POLL_ROWS); amph_army_sync(); amph_origin_refresh(); amph_pick_tick(); amph_land_poll(); amph_rows_poll(); amph_process_losses(); amph_toast_poll(); }
    static auto t_log = std::chrono::steady_clock::now(); auto nw = std::chrono::steady_clock::now();
    if (mk_amph_perf_log && std::chrono::duration<double>(nw - t_log).count() >= 10.0) { double secs = std::chrono::duration<double>(nw - t_log).count(); t_log = nw; std::string l;
        for (int i = 0; i < PF_N; i++) { uint64_t ns = g_pf_ns[i].exchange(0), c = g_pf_calls[i].exchange(0); char b[100]; snprintf(b, sizeof b, " | %s: %llu calls, %.1f ms (%.2f%%)", PF_NAME[i], (unsigned long long)c, ns / 1e6, ns / 1e9 / secs * 100.0); l += b; }
        mk_log("[amph] perf per %.0f s%s | counters known %zu, chip items %zu, table rows %d", secs, l.c_str(), g_all_items.size(), g_chip_items.size(), mk_amph_bound_n); } }
// state of a task force for the UI: lift capacity, embarked weight, embarked divisions
__attribute__((visibility("default"))) void mk_amph_tf_state(uintptr_t tf, double *cap, double *used, int *count) {   // called by the task force list refresh of the missile UI for every entry: cached for a moment (module scans are not cheap)
    struct E { double cap, used; int count; std::chrono::steady_clock::time_point t; }; static std::map<uintptr_t, E> cache; auto now = std::chrono::steady_clock::now(); auto it = cache.find(tf);
    if (it != cache.end() && std::chrono::duration<double>(now - it->second.t).count() < 1.5 && it->second.count == amph::tf_bound_count(tf)) { *cap = it->second.cap; *used = it->second.used; *count = it->second.count; return; }
    *cap = amph::tf_capacity(tf); *used = amph::tf_used(tf); *count = amph::tf_bound_count(tf); if (cache.size() > 512) cache.clear(); cache[tf] = E{*cap, *used, *count, now}; }
// ---- Beach landing through the engine's own mover (docs/amphibious-landing-research.md, option A) ----
// A landing job waits the preparation time (plugin timer: the engine formula of 1008fafe0 without an order), then converts the bound transfer of each unit in place into an invasion transfer
// (+0x5c = 1, target +0x50 = beach, path [sea, beach]) and gives the unit the one-hop path [beach]. The engine mover 1019231c0 then runs the landing hop (AMPHIBIOUS_INVADE_MOVEMENT_COST, speed
// AMPHIBIOUS_INVADE_SPEED_BASE), the combat modifiers and on_naval_invasion by itself. A unit that ends up at sea without a transfer is put on the beach with SetLocation (never stranded).
struct LandJob { uint64_t ukey, fkey; int P, L; long ready_hour, conv_hour; bool conv; int64_t org; long last_log; };
static std::vector<LandJob> g_land_jobs;
__attribute__((visibility("default"))) volatile int mk_amph_land_engine = 1;   // 0: old instant teleport (lab fallback)
__attribute__((visibility("default"))) volatile int mk_amph_land_prep = 1;
__attribute__((visibility("default"))) volatile int mk_amph_land_prep_pct = 20;   // embarked troops are already next to the beach: only this percentage of the engine preparation time (NAVAL_INVASION_PREPARE_DAYS = 60 in the base game) is waited     // 0: no preparation wait
static void amph_prov_adjacent(uint64_t prov, std::vector<int> &out) { uint64_t ps = amph::rq(prov + 0xb8); if (!amph::ptr_like(ps)) return; uint64_t arr = amph::rq(ps + 0x68); uint32_t cnt = 0; amph::rd(ps + 0x74, &cnt, 4); if (!amph::ptr_like(arr) || cnt > 64) return; for (uint32_t k = 0; k < cnt; k++) { int id = 0; if (amph::rd(arr + 0x30ULL * k + 8, &id, 4) && id > 0) out.push_back(id); } }
static uint64_t amph_province(int id) { uint64_t gp = amph::rq(0x10372bf00ULL + mk_slide()), vt = amph::rq(gp), fn = amph::rq(vt + 0x50); return amph::ptr_like(fn) ? ((uint64_t (*)(uint64_t, int))fn)(gp, id) : 0; }
__attribute__((visibility("default"))) volatile int mk_amph_force_hostile = 0;   // lab only: treat every foreign province as hostile (no war needed to test the landing)
__attribute__((visibility("default"))) volatile int mk_amph_lab_S = 0, mk_amph_lab_L = 0;
static bool amph_hostile_province(uintptr_t unit, uint64_t prov) {
    if (mk_amph_force_hostile) { int ow = 0; amph::rd(prov + 0x188, &ow, 4); return ow > 0 && ow != mk::player_country(); }   // same test as the unit mover: owner of the province is hostile to the owner of the unit (FUN_101230440)
    uintptr_t sl = mk_slide(); int owner = 0; amph::rd(prov + 0x188, &owner, 4); if (owner <= 0) return false;
    uint64_t oc = ((uint64_t (*)(uint64_t))(0x101277ac0ULL + sl))(prov + 0x188); int ref[2] = {0, 0}; amph::rd(unit + 0x1e0, &ref[0], 4); if (ref[0]) ref[1] = ((int (*)(uint64_t))(0x1012781e0ULL + sl))(unit + 0x1e0);
    return ((char (*)(uint64_t, int *))(0x101230440ULL + sl))(oc, ref) != 0; }
static double amph_prep_hours() {   // FUN_1008fafe0 for type 3 without the target-country and leader terms: (NAVAL_INVASION_PREPARE_DAYS*1e5 + modifier 0x184) / 1e5 days x 24
    uintptr_t c = amph::player_country_obj(); if (!c) return 0; uintptr_t sl = mk_slide(); int base = 0; amph::rd(0x1037293f8ULL + sl, &base, 4);
    int64_t v = (int64_t)((uint64_t (*)(uint64_t, uint32_t))(0x10082d910ULL + sl))(c + 0x560, 0x184); double days = ((double)base * 100000.0 + (double)v) / 100000.0; return days < 0 ? 0 : days * 24.0 * (double)mk_amph_land_prep_pct / 100.0; }
__attribute__((visibility("default"))) void mk_amph_test_seaprobe() {   // lab: sea province next to the port of the first bound task force and a coastal land province next to it (foreign owner preferred); results in mk_amph_lab_S / mk_amph_lab_L
    mk_amph_lab_S = mk_amph_lab_L = 0; if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); uintptr_t u = (uintptr_t)mk_amph_bound[0][1]; if (!tf) return; uint64_t p0 = amph::rq(tf + 0x1f0); std::vector<int> adj; amph_prov_adjacent(p0, adj); int bestS = 0, bestL = 0, bestScore = -1;
    for (int sid : adj) { uint64_t sp = amph_province(sid); if (!amph::ptr_like(sp) || amph::is_land(sp)) continue; std::vector<int> a2; amph_prov_adjacent(sp, a2);
        for (int lid : a2) { uint64_t lp = amph_province(lid); if (!amph::ptr_like(lp) || !amph::is_land(lp)) continue; int ow = 0; amph::rd(lp + 0x188, &ow, 4); bool host = amph_hostile_province(u, lp); int score = (host ? 4 : 0) + (ow > 0 && ow != mk::player_country() ? 2 : 0) + (lid != amph::pid_of(p0) ? 1 : 0);
            mk_log("[amph] seaprobe: sea %d land %d owner %d hostile %d score %d", sid, lid, ow, (int)host, score); if (score > bestScore) { bestScore = score; bestS = sid; bestL = lid; } } }
    mk_amph_lab_S = bestS; mk_amph_lab_L = bestL; mk_log("[amph] seaprobe: chosen sea %d land %d (port province %d)", bestS, bestL, amph::pid_of(p0)); }
__attribute__((visibility("default"))) void mk_amph_test_war() {   // lab: global flag read by the submod on_daily hook (declares war on the player's neighbours); same mechanism as the missile handshake
    uintptr_t sl = mk_slide(), gs = amph::rq(0x10372bf00ULL + sl), store = amph::ptr_like(gs) ? amph::rq(gs + 0x220) : 0; static const char *F = "mk_amph_lab_war"; struct { const char *p; size_t n; } sv = {F, strlen(F)};
    if (!amph::ptr_like(store)) return; int id = ((int (*)(void *))(0x102c02480ULL + sl))(&sv); if (!id) { mk_log("[amph] lab war: the game does not know the flag token (submod not loaded?)"); return; }
    ((void (*)(uintptr_t, int, int, int))(0x1006b7a90ULL + sl))(store, id, 1, 3); mk_log("[amph] lab war: flag %s (id %d) set", F, id); }
__attribute__((visibility("default"))) void mk_amph_test_tfpos() { for (int i = 0; i < mk_amph_bound_n; i++) { uintptr_t tf = amph_resolve(mk_amph_bound[i][4]); mk_log("[amph] tfpos: row %d unit prov %d tf prov %d (tf %llx)", i, amph::pid_of(amph::rq((uintptr_t)mk_amph_bound[i][1] + 0x1f0)), tf ? amph::pid_of(amph::rq(tf + 0x1f0)) : -1, (unsigned long long)tf); }
    for (const LandJob &j : g_land_jobs) mk_log("[amph] tfpos: landing job unit key %llx P %d L %d ready %ld converted %d now %ld", (unsigned long long)j.ukey, j.P, j.L, j.ready_hour, (int)j.conv, (long)mk::hours()); }
static void amph_land_log_unit(const char *tag, uintptr_t u, uint64_t tr) {
    int pid = amph::pid_of(amph::rq(u + 0x1f0)), pc = 0, f1fc = 0, nb = 0; int64_t prog = 0, org = 0; uint8_t b5c = 0, b5d = 0, b5e = 0; int tgt = 0, org_p = 0, n = 0; amph::rd(u + 0x20c, &pc, 4); amph::rd(u + 0x1fc, &f1fc, 4); amph::rd(u + 0x1b4, &nb, 4); amph::rd(u + 0x240, &prog, 8); amph::rd(u + 0x420, &org, 8);
    if (amph::ptr_like(tr)) { amph::rd(tr + 0x5c, &b5c, 1); amph::rd(tr + 0x5d, &b5d, 1); amph::rd(tr + 0x5e, &b5e, 1); amph::rd(tr + 0x50, &tgt, 4); amph::rd(tr + 0x54, &org_p, 4); amph::rd(tr + 0x74, &n, 4); }
    mk_log("[amph] land %s: unit %llx prov %d path %d prog %lld org %lld combats %d f1fc %d | transfer %llx inv %d ret %d reval %d target %d origin %d pathn %d", tag, (unsigned long long)u, pid, pc, (long long)prog, (long long)org, nb, f1fc, (unsigned long long)tr, b5c, b5d, b5e, tgt, org_p, n); }
static bool amph_land_convert(LandJob &j, uintptr_t unit, std::string &why) {
    int bi = amph::bound_index_of_unit(unit); if (bi < 0) { why = "not embarked any more"; return false; }
    uint64_t tr = mk_amph_bound[bi][0]; if (!amph::ptr_like(tr) || amph::rq(unit + 0x2f0) != tr) { why = "transfer lost"; return false; }
    uint64_t lp = amph_province(j.L); if (!amph::ptr_like(lp)) { why = "target province missing"; return false; }
    amph_land_log_unit("before", unit, tr);
    int64_t org = 0, hold = (int64_t)mk_amph_bound[bi][3]; amph::rd(unit + 0x420, &org, 8); if (org > hold) hold = org; j.org = hold;
    *(volatile int64_t *)(unit + 0x420) = hold;   // the engine itself takes almost all organisation when the unit comes ashore (observed 21% -> 1%), so the plugin factor is not applied on top
    amph_remove_row(bi); amph_sidecar_write();
    *(volatile uint8_t *)(tr + 0x5c) = 1; *(volatile uint8_t *)(tr + 0x5d) = 0; *(volatile uint8_t *)(tr + 0x5e) = 0; *(volatile int *)(tr + 0x50) = j.L;
    { uint64_t data = amph::rq(tr + 0x68); int cap = 0; amph::rd(tr + 0x70, &cap, 4); if (amph::ptr_like(data) && cap >= 2) { *(volatile int *)(data) = j.P; *(volatile int *)(data + 4) = j.L; *(volatile int *)(tr + 0x74) = 2; } }
    struct { int *data; int cap; int count; uint64_t pad; } vec; int ids[2] = {j.L, 0}; vec.data = ids; vec.cap = 2; vec.count = 1; vec.pad = 0;
    ((void (*)(uintptr_t, void *, char, int))(0x101929b40ULL + mk_slide()))(unit, &vec, 1, 1);
    j.conv = true; j.conv_hour = mk::hours(); j.last_log = 0; amph_land_log_unit("converted", unit, tr); return true; }
static bool amph_land_job_exists(uint64_t ukey) { for (const LandJob &j : g_land_jobs) if (j.ukey == ukey) return true; return false; }
static void amph_land_poll() {
    if (g_land_jobs.empty()) return; static auto t0 = std::chrono::steady_clock::now(); auto now = std::chrono::steady_clock::now(); if (std::chrono::duration<double>(now - t0).count() < 0.5) return; t0 = now;
    long hr = (long)mk::hours();
    for (size_t k = 0; k < g_land_jobs.size();) { LandJob &j = g_land_jobs[k]; uintptr_t unit = amph_resolve(j.ukey); bool drop = false; std::string note;
        if (!unit) { drop = true; note = "a division of the landing was lost"; }
        else if (!j.conv) {
            uintptr_t tf = amph_resolve(j.fkey); int bi = amph::bound_index_of_unit(unit);
            if (!tf || bi < 0) { drop = true; note = "Landing cancelled: the division is not embarked any more."; }
            else if (amph::pid_of(amph::rq(tf + 0x1f0)) != j.P) { drop = true; note = "Landing cancelled: the task force left the landing area."; }
            else if (hr >= j.ready_hour) { std::string why; if (!amph_land_convert(j, unit, why)) { drop = true; note = "Landing failed: " + why + "."; } else if (!g_land_jobs.empty()) { /* started */ } }
        } else {
            int pid = amph::pid_of(amph::rq(unit + 0x1f0)); uint64_t tr = amph::rq(unit + 0x2f0);
            if (hr != j.last_log) { j.last_log = hr; amph_land_log_unit("tick", unit, tr); }
            if (pid == j.L && !amph::ptr_like(tr)) { drop = true; note = "Division landed."; mk_log("[amph] land: unit %llx landed in %d after %ld hours", (unsigned long long)j.ukey, j.L, hr - j.conv_hour); }
            else if (!amph::ptr_like(tr) && pid != j.L) {   // stranded at sea without a transfer: put it on the beach
                uint64_t lp = amph_province(j.L), vt = amph::rq(unit), setloc = amph::rq(vt + 0x138); mk_log("[amph] land: unit %llx stranded in %d without a transfer, placed on the beach %d", (unsigned long long)j.ukey, pid, j.L);
                if (amph::ptr_like(lp) && amph::ptr_like(setloc)) ((void (*)(uintptr_t, uint64_t))setloc)(unit, lp); drop = true; note = "Division landed."; }
            else if (hr - j.conv_hour > 24 * 10) { drop = true; note = "Landing timed out."; mk_log("[amph] land: unit %llx timed out in %d (transfer %llx)", (unsigned long long)j.ukey, pid, (unsigned long long)tr); } }
        if (drop) { if (!note.empty() && note != "Division landed.") amph_notify_text(note); g_land_jobs.erase(g_land_jobs.begin() + k); } else k++; }
}
__attribute__((visibility("default"))) void mk_amph_do_land(int target, char *out, int n) {
    std::vector<uintptr_t> sel, units; amph::selection(sel);
    for (uintptr_t u : sel) { int t = amph::unit_type(u); if (t == 0 && amph::bound_index_of_unit(u) >= 0) units.push_back(u); else if (t == 1) for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][2] == u) units.push_back((uintptr_t)mk_amph_bound[i][1]); }
    amph_land_units(units, target, out, n);
}
static void amph_land_units(const std::vector<uintptr_t> &units, int target, char *out, int n, bool prepared) {
    std::string msg;
    if (units.empty()) { snprintf(out, n, "Select embarked divisions or their task force first."); return; }
    uint64_t tprov = amph_province(target);
    if (target > 0 && amph::pid_of(tprov) == target && !amph::is_land(tprov)) { snprintf(out, n, "Province %d is a sea province.", target); return; }
    if (target <= 0 || amph::pid_of(tprov) != target) { snprintf(out, n, "Province %d does not exist (type province_ids in the console to show the ids on the map).", target); return; }
    { int ow = 0; amph::rd(tprov + 0x188, &ow, 4); if (ow != mk::player_country() && !units.empty() && !amph_hostile_province(units[0], tprov)) { snprintf(out, n, "You can only land in your own territory or in a country you are at war with."); return; } }
    int done = 0, queued = 0; double prep = (mk_amph_land_prep && !prepared) ? amph_prep_hours() : 0.0; long ready = (long)mk::hours() + (long)(prep + 0.999);
    for (uintptr_t u : units) { char nm[64]; snprintf(nm, sizeof nm, "division %llx", (unsigned long long)u); int bi = amph::bound_index_of_unit(u); if (bi < 0) continue;
        for (const LandJob &j : g_land_jobs) if (j.ukey == amph_key_of(u)) { msg += std::string(nm) + ": already landing\n"; goto next_unit; }
        { uintptr_t fl = amph_resolve(mk_amph_bound[bi][4]); uint64_t fprov = fl ? amph::rq(fl + 0x1f0) : 0; int P = amph::pid_of(fprov);
          bool sea = amph::ptr_like(fprov) && !amph::is_land(fprov); std::vector<int> adj; if (sea) amph_prov_adjacent(fprov, adj); bool adjacent = std::find(adj.begin(), adj.end(), target) != adj.end();
          bool hostile = amph_hostile_province(u, tprov);
          if (!mk_amph_land_engine || !sea || !hostile) {   // port or friendly / neutral shore (or lab switch): nothing to fight, instant placement as before
              uint64_t vtu = amph::rq(u), setloc = amph::rq(vtu + 0x138); if (!amph::ptr_like(setloc)) continue;
              ((void (*)(uintptr_t, uint64_t))setloc)(u, tprov); if (mk_amph_disembark(u, 1)) { done++; msg += std::string(nm) + " landed in province " + std::to_string(target) + "\n"; } continue; }
          if (!adjacent) { std::string ids; for (int id : adj) { uint64_t pp = amph_province(id); if (amph::is_land(pp)) ids += " " + std::to_string(id); } msg += std::string(nm) + ": province " + std::to_string(target) + " is not next to the task force's sea province " + std::to_string(P) + ". Coastal land provinces there:" + ids + "\n"; continue; }
          LandJob j{amph_key_of(u), mk_amph_bound[bi][4], P, target, ready, 0, false, 0, 0}; g_land_jobs.push_back(j); queued++; msg += std::string(nm) + ": landing in province " + std::to_string(target) + " ordered\n"; }
        next_unit:; }
    char head[160]; if (queued) snprintf(head, sizeof head, "%d division(s) will land in province %d after %.0f hours of preparation (the engine landing: amphibious speed, penalties and combat apply). %d landed at once.\n", queued, target, prep, done); else snprintf(head, sizeof head, "Landed %d of %zu division(s).\n", done, units.size());
    snprintf(out, n, "%s%s", head, msg.c_str());
}
__attribute__((visibility("default"))) void mk_amph_do_report(char *out, int n) {
    std::vector<uintptr_t> tfs; amph::player_tfs(tfs); std::string msg; int shown = 0; char b[256];
    for (uintptr_t tf : tfs) { double cap = amph::tf_capacity(tf); if (cap <= 0) continue; shown++; double used = amph::tf_used(tf);
        snprintf(b, sizeof b, "Task force %llx in province %d: capacity %.2f, embarked %.2f (%d division(s)), free %.2f\n", (unsigned long long)tf, amph::pid_of(amph::rq(tf + 0x1f0)), cap, used, amph::tf_bound_count(tf), cap - used); msg += b; }
    if (!shown) msg = "No amphibious task force (a helicopter operator hull with an Amphibious Transport Dock, Multipurpose Helicopter Assault or Landing Helicopter Assault deck).\n";
    snprintf(out, n, "%s", msg.c_str());
}
}  // extern "C"


extern "C" __attribute__((visibility("default"))) void mk_amph_do_debug(char *out, int n) {
    std::vector<uintptr_t> tfs; amph::player_tfs(tfs); std::string msg; char b[320]; snprintf(b, sizeof b, "%zu task forces\n", tfs.size()); msg += b;
    for (size_t i = 0; i < tfs.size() && i < 14; i++) { uintptr_t tf = tfs[i]; int sc = -1; amph::rd(tf + 0x34c, &sc, 4);
        snprintf(b, sizeof b, " tf %llx type %d province %d ships %d capacity %.2f\n", (unsigned long long)tf, amph::unit_type(tf), amph::pid_of(amph::rq(tf + 0x1f0)), sc, amph::tf_capacity(tf)); msg += b; }
    snprintf(out, n, "%s", msg.c_str());
}
// Repair: divisions that are in a naval transfer but not bound to any task force (the snapshot file of that save is gone, or an older save) are bound to the selected task force: their transfer is told to request no convoys, as in a normal embark.
extern "C" __attribute__((visibility("default"))) void mk_amph_do_adopt(char *out, int n) {   // repair: the selected divisions that sit in a naval transfer are bound to the player's task force in the same province with the most free lift (the engine does not allow a mixed task force + division selection)
    std::vector<uintptr_t> sel; amph::selection(sel); std::vector<uintptr_t> divs, tfs; for (uintptr_t u : sel) if (amph::unit_type(u) == 0) divs.push_back(u);
    if (divs.empty()) { snprintf(out, n, "Select the divisions that are in a naval transfer (orange anchor counters) first."); return; }
    amph::player_tfs(tfs); typedef void (*req_t)(uintptr_t, int); uintptr_t sl = mk_slide(); int done = 0, skipped = 0;
    for (uintptr_t u : divs) { uint64_t tr = amph::rq(u + 0x2f0); if (!amph::ptr_like(tr) || amph::bound_index_of_unit(u) >= 0) { skipped++; continue; }
        uint64_t prov = amph::rq(u + 0x1f0); uintptr_t best = 0; double bestfree = -1, w = amph::unit_weight(u);
        for (uintptr_t tf : tfs) { if (amph::rq(tf + 0x1f0) != prov) continue; double cap = amph::tf_capacity(tf); if (cap <= 0) continue; double fr = cap - amph::tf_used(tf); if (fr >= w - 1e-9 && fr > bestfree) { bestfree = fr; best = tf; } }
        if (!best) { skipped++; continue; }
        ((req_t)(0x1001bb1a0ULL + sl))(tr + 0x88, 0); mk_amph_bind(tr, u, best); done++; }
    snprintf(out, n, "Adopted %d division(s) by a task force in the same province (%d skipped: not in a transfer, already embarked, or no task force with free lift there).", done, skipped); }
MK_COMMAND(adopt, "mk_adopt", "Repair: bind the selected divisions that are in a naval transfer to the selected task force (use when embarked divisions lost their link after loading an old save).", mk::NoArgs) { char b[4096]; mk_amph_do_adopt(b, sizeof b); reply.say("%s", b); }
MK_COMMAND(embark, "mk_embark", "Embark the selected divisions on an amphibious task force in the same port.", mk::NoArgs) { char b[4096]; mk_amph_do_embark(b, sizeof b); reply.say("%s", b); }
MK_COMMAND(disembark, "mk_disembark", "Disembark the selected embarked divisions (or the divisions of the selected task force) in one of your ports.", mk::NoArgs) { char b[4096]; mk_amph_do_disembark(b, sizeof b); reply.say("%s", b); }
MK_COMMAND(land, "mk_land", "mk_land <province id>: land the selected embarked divisions in that province (experimental instant landing, organisation penalty).", mk::TakesArgs) { long p = 0; if (!args.first_int(&p)) { reply.fail("Usage: mk_land <province id>"); return; } char b[4096]; mk_amph_do_land((int)p, b, sizeof b); reply.say("%s", b); }
MK_COMMAND(amph, "mk_amph", "Report: amphibious task forces with their lift capacity from the ship modules, embarked weight and free capacity.", mk::NoArgs) { char b[4096]; mk_amph_do_report(b, sizeof b); reply.say("%s", b); }
