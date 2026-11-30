#include <chrono>
// Missile salvo panel for raids that start from missile ships. Included at the end of phase12_combat_probe.cc (same dylib as mk_raids.h, so the selection can be shared with the launch hook).
// The panel lives inside the game's `raid_setup_view` window (elements mk_rp_*, mk_rt<i>_*, mk_rs<j>*; see interface/military_raids/country_raids_view.gui of the submod). It covers the unit/origin lists:
//   * missile types (variants that match the raid's equipment requirement) with +/- / +-10 / Max quantities (the type list scrolls: mk_rp_mup/mk_rp_mdn), limited by the missiles of the ships that are switched on;
//   * the ships of the biggest group in one strategic region, each switchable; "Auto" fills the requirement; "Confirm" picks a nominal unit (a wing of a switched-on ship) and that ship as origin through the game's own
//     FUN_1014e7740 (unit) and FUN_1014e7aa0 (source), after which the game's instance window shows success chance and the Create button. At launch (mk_raids.h raid_launch) the selected missiles are debited from the switched-on ships.
// Everything runs on the main thread (UI). Facts: docs/raid-engine-notes-ui.md.
#pragma once
#include "mk_raids.h"
#include "mk_airstrike.h"
#include <set>
#include <atomic>
#include <memory>
#include <functional>
#include <utility>

namespace rui {
typedef uintptr_t (*find_fn)(uintptr_t self, const char *name, int len, int flag);
typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void (*add_listener_fn)(uintptr_t self, uintptr_t sig);
static const int NT = 4, NS = 3;   // variant rows, visible ship rows (the ship list scrolls)
static const int NOPS = 6;         // per variant row: -1, +1, -10, +10, max, clear (element suffixes m, p, m10, p10, max, clr)
static const int NEXTRA = 28;      // buttons after the rows: auto, ok, ship down, ship up, missile down, missile up, ship filter, ship sort, missile filter, missile sort, tab launchers, tab planes, wing auto->manual, wing manual->auto

static inline uintptr_t vfn(uintptr_t obj, int off) { uintptr_t vt = 0, f = 0; if (!mag::rd(obj, &vt, 8) || !vt || !mag::rd(vt + off, &f, 8)) return 0; return f; }
static inline uintptr_t find_btn(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0x88); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
static inline uintptr_t find_cnt(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0x1f8); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }   // container by name (the game does the same for raid_creation_steps)
static inline uintptr_t find_icn(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0xa8); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }   // icon by name (the tech screen does the same with "tech_icon")
// Sets the sprite of an icon by name: FUN_1028ccb30(icon, &name, 0), what the tech screen uses to show "GFX_<tech>_medium" (it keeps position, size and scale of the element).
static inline void set_sprite(uintptr_t icon, const std::string &name) { if (!icon) return; std::string t = name; ((void (*)(uintptr_t, std::string *, uint8_t))(uintptr_t)(0x1028ccb30 + mk_slide()))(icon, &t, 0); }
static inline uintptr_t find_txt(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0x98); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
static inline void show(uintptr_t el, bool on) {
    if (!el) return; uint8_t fl = 0; if (!mag::rd(el + 0x65, &fl, 1)) return;
    if (on) { *(uint8_t *)(el + 0x65) = fl & 0xef; uintptr_t f = vfn(el, 0x78); if (f) ((void (*)(uintptr_t))f)(el); }
    else { uintptr_t f = vfn(el, 0x80); if (f) ((void (*)(uintptr_t))f)(el); *(uint8_t *)(el + 0x65) = fl | 0x10; }
}
static inline void set_text(uintptr_t txt, const std::string &s) { if (!txt) return; std::string t = s; ((void (*)(uintptr_t, std::string *))(uintptr_t)(0x1029624a0 + mk_slide()))(txt, &t); }
static inline std::string rd_str(uintptr_t a) {   // libc++ std::string at a
    uint8_t b0 = 0; if (!mag::rd(a, &b0, 1)) return ""; char buf[64] = {0};
    if (!(b0 & 1)) { size_t n = b0 >> 1; if (n > 22) n = 22; mag::rd(a + 1, buf, n); return std::string(buf, n); }
    uint64_t n = 0, p = 0; mag::rd(a + 8, &n, 8); mag::rd(a + 0x10, &p, 8); if (!mag::ptr_like(p) || n > 60) return ""; mag::rd(p, buf, n); return std::string(buf, n);
}
static const char *FAMS[] = {"guided", "hypersonic", "ballistic"};
static inline std::string variant_key(uintptr_t v) { uint64_t arch = 0, sp = 0; char key[64] = {0}; if (mag::rd(v + 0x3e0, &arch, 8) && mag::ptr_like(arch) && mag::rd(arch + 0x20, &sp, 8) && mag::ptr_like(sp)) mag::rd(sp, key, 63); return key; }
static std::string g_icon_sprite[8];   // sprite last set on the missile icon of each row
static std::string g_row_sprite[8], g_pic_sprite[8];    // sprite last set on the unit icon (mk_rs<j>_ic) of each launcher row
// Enable / disable a button (vfn 0x2a0 / 0x2a8, docs/gui-interface-guide.md): the paging arrows stay on screen and go grey instead of vanishing.
// Colour of a widget: vfn 0xf8 with a colour object (vtable 0x1036b4910, r g b a floats at +0x10). A one-frame sprite has no disabled picture, so a disabled button is also tinted grey and faded (alpha stays above 0.3: near 0 a button became unclickable).
static inline void tint_widget(uintptr_t w, float r, float g, float b, float a) { if (!w) return; uintptr_t f = vfn(w, 0xf8); if (!f) return; alignas(16) uint8_t c[0x20]; memset(c, 0, sizeof c); *(uint64_t *)c = 0x1036b4910ULL + mk_slide(); float rgba[4] = {r, g, b, a}; memcpy(c + 0x10, rgba, 16); ((void (*)(uintptr_t, void *))f)(w, c); }
static inline void enable_btn(uintptr_t b, bool on) { if (!b) return; uintptr_t f = vfn(b, on ? 0x2a0 : 0x2a8); if (f) ((void (*)(uintptr_t))f)(b); if (on) tint_widget(b, 1.f, 1.f, 1.f, 1.f); else tint_widget(b, 0.5f, 0.5f, 0.5f, 0.45f); }
// Filter dropdowns (docs/gui-dropdown.md section 7): real dropDownBoxType with static option cards; the engine opens and closes the list, the plugin fills the texts and binds the cards.
static inline uintptr_t find_dd(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0xc0); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
static inline uintptr_t dd_part(uintptr_t dd, int off) { uint64_t v = 0; if (!dd || !mag::rd(dd + off, &v, 8) || !mag::ptr_like(v)) return 0; return (uintptr_t)v; }   // +0x940 expand button, +0x948 expanded window
static inline void dd_close(uintptr_t dd) { uint8_t fl = 0; if (dd && mag::rd(dd + 0x958, &fl, 1) && fl) ((void (*)(uintptr_t))(uintptr_t)(0x10291b9a0 + mk_slide()))(dd); }
static const char *DD_NAME[2] = {"mk_rp_sflt_dd", "mk_rp_mflt_dd"}, *DD_PFX[2] = {"mk_rp_sf", "mk_rp_mf"}; static const int DD_N[2] = {10, 4};
// Picture of an aircraft model: the std::string at variant+0x440 holds its dds path ("gfx/interface/technologies/USA/AIR/F-14A.dds", Confirmed with dev/inject/planeicon.cc); tools/gen_plane_icon_sprites.py defines one sprite per such file,
// named GFX_mkpl_ + the path after "technologies/" without ".dds", every character outside [A-Za-z0-9] written as "_" + 2 hex digits.
static inline std::string plane_picture_sprite(uintptr_t variant) {
    uint8_t f[24]; if (!variant || !mag::rd(variant + 0x440, f, 24) || !(f[0] & 1)) return ""; uint64_t n = 0, d = 0; memcpy(&n, f + 8, 8); memcpy(&d, f + 16, 8); if (n < 20 || n > 150 || !mag::ptr_like(d)) return "";
    char b[160] = {0}; if (!mag::rd(d, b, n)) return ""; std::string s(b, n); const std::string pre = "gfx/interface/technologies/"; if (s.compare(0, pre.size(), pre) != 0 || s.size() < pre.size() + 5 || s.compare(s.size() - 4, 4, ".dds") != 0) return "";
    std::string r = "GFX_mkpl_"; for (size_t i = pre.size(); i + 4 < s.size(); i++) { unsigned char c = (unsigned char)s[i]; if (isalnum(c)) r += (char)c; else { char h[8]; snprintf(h, sizeof h, "_%02x", c); r += h; } } return r;
}
// Picture of an aircraft: the equipment pictures of the game are per archetype (picture = archetype_<role>_equipment), the sprite is GFX_<picture>_medium. The role comes from the airframe key (cv_ prefix ignored).
static inline std::string plane_sprite(const std::string &k0) {
    std::string k = k0.compare(0, 3, "cv_") == 0 ? k0.substr(3) : k0; const char *r = "fighter";
    if (k.find("helicopter") != std::string::npos) return "GFX_archetype_helicopter_equipment_medium"; if (k.find("transport") != std::string::npos) return "GFX_archetype_support_equipment_medium";
    if (k.find("cas") != std::string::npos || k.find("strike") != std::string::npos || k.find("naval_bomber") != std::string::npos) r = "CAS"; else if (k.find("heavy_fighter") != std::string::npos) r = "heavy_fighter"; else if (k.find("large_plane") != std::string::npos || k.find("medium_plane") != std::string::npos || k.find("bomber") != std::string::npos) r = "strat_bomber";
    return std::string("GFX_archetype_") + r + "_equipment_medium";
}
// Hull id of a ship ("destroyer_hull_3"): the ship's design object is the first entry of the map at ship+0x40 (data +0x60, count +0x6c, 16-byte entries); its hull object is at design+0x3e0 and keeps the id as a std::string at +0x10 (docs/amphibious-engine-notes.md section 7, Confirmed).
static inline std::string ship_hull_id(uintptr_t ship) {
    if (!ship) return ""; uint64_t P = 0, D = 0, H = 0;   // design = *(*(ship+0x60)) (amphibious-ops/src/meu_ships_rt.inc, run-time Confirmed)
    if (!mag::rd(ship + 0x60, &P, 8) || !mag::ptr_like(P) || !mag::rd(P, &D, 8) || !mag::ptr_like(D) || !mag::rd(D + 0x3e0, &H, 8) || !mag::ptr_like(H)) return "";
    uint8_t f[24]; if (!mag::rd(H + 0x10, f, 24)) return ""; char buf[96] = {0};
    if (f[0] & 1) { uint64_t n = 0, d = 0; memcpy(&n, f + 8, 8); memcpy(&d, f + 16, 8); if (!mag::ptr_like(d) || n > 90 || !mag::rd(d, buf, (size_t)n)) return ""; } else memcpy(buf, f + 1, 22);
    for (char *q = buf; *q; ++q) if ((unsigned char)*q < 32 || (unsigned char)*q > 126) return ""; return buf;
}   // sprite last set on the missile icon of each row
static inline int family_of(const std::string &k);
static inline int generation_of(const std::string &k);
static inline std::string variant_key(uintptr_t v);
// Millennium Dawn names the icon of a missile after its generation: guided_missile_equipment_<N> (1..12), hypersonic_missile_equipment_<N> (1..6) and, for the ballistic ones, the tech IRBM<N> (1..12): interface/mdult_missiles.gfx.
static inline std::string missile_sprite(uintptr_t equip) {
    std::string key = variant_key(equip); int fam = family_of(key), gen = generation_of(key); char b[64];
    if (fam == 2) { if (gen < 1) gen = 1; if (gen > 12) gen = 12; snprintf(b, sizeof b, "GFX_IRBM%d_medium", gen); }
    else if (fam == 1) { if (gen < 1) gen = 1; if (gen > 6) gen = 6; snprintf(b, sizeof b, "GFX_hypersonic_missile_equipment_%d_medium", gen); }
    else { if (gen < 1) gen = 1; if (gen > 12) gen = 12; snprintf(b, sizeof b, "GFX_guided_missile_equipment_%d_medium", gen); }
    return b;
}
static inline int family_of(const std::string &k) { for (int i = 0; i < 3; i++) if (k.find(FAMS[i]) == 0) return i; return 0; }
static inline int generation_of(const std::string &k) { size_t p = k.rfind('_'); return p == std::string::npos ? 0 : atoi(k.c_str() + p + 1); }
static const char *CLSN[] = {"carrier", "battleship", "cruiser", "destroyer", "frigate", "corvette", "submarine", "support", "land"};
static const int NCLS = 9;
static inline int class_of(const std::string &t) {
    if (t.find("carrier") != std::string::npos && t.find("battle") == std::string::npos || t.find("helicopter") != std::string::npos) return 0; if (t.find("battleship") != std::string::npos || t.find("battle_cruiser") != std::string::npos) return 1;
    if (t.find("cruiser") != std::string::npos) return 2; if (t.find("destroyer") != std::string::npos) return 3; if (t.find("frigate") != std::string::npos) return 4;
    if (t.find("corvette") != std::string::npos || t.find("patrol") != std::string::npos) return 5; if (t.find("submarine") != std::string::npos) return 6; return 7;
}
static inline double stat(uintptr_t v, int i) { int64_t x = 0; mag::rd(v + 0x108 + 8 * i, &x, 8); return x / 1e5; }
static std::mutex g_tipmx; static std::string g_tip_rt[NT], g_tip_rs[NS], g_tip_tot;     // tooltip texts served by the loc hook (keys MK_TIP_RT<i>, MK_TIP_RS<j>)
static inline uintptr_t bind(uintptr_t cont, const char *name, uintptr_t handler) {   // owner = the window
    uintptr_t btn = find_btn(cont, name); if (!btn) return 0; uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, cont, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!mag::rd(btn + 0x70, &vt70, 8) || !vt70 || !mag::rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig); return btn;
}
// Right click: same signal object, handler in slot 17 (the slot the game fills with OnRightClick in CGlobalAlertIcon and the two OnLeftClick / OnRightClick widgets of FUN_101f6cbe0 / FUN_101f72630; slot 15 is OnLeftClick there).
static inline uintptr_t bind_rc(uintptr_t cont, const char *name, uintptr_t handler) {
    uintptr_t btn = find_btn(cont, name); if (!btn) return 0; uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, cont, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!mag::rd(btn + 0x70, &vt70, 8) || !vt70 || !mag::rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig); return btn;
}
// Move the camera to a province: same virtual call as the console command goto_province (camera controller global 0x10372be80, vfn +0x1d8(controller, province id)), see docs/amphibious-engine-notes.md.
static void center_on_province(int pid) {
    uint64_t gp = 0, vt = 0, fn = 0, gs = 0; int pc = 0; uintptr_t sl = mk_slide();
    if (!mag::rd(0x10372be80ULL + sl, &gp, 8) || !mag::ptr_like(gp) || !mag::rd(gp, &vt, 8) || !mag::rd(vt + 0x1d8, &fn, 8) || !mag::ptr_like(fn) || !mag::rd(0x10372bf00ULL + sl, &gs, 8) || !mag::rd(gs + 0x284, &pc, 4)) return;
    if (pid > 0 && pid < pc) ((void (*)(uint64_t, int))fn)(gp, pid);
}

struct Row { uintptr_t equip; std::string name; long stock; };
struct Model { std::vector<mag::Ship> ships; std::vector<std::pair<bool, double>> dist; std::vector<std::string> loc; std::vector<Row> rows; long need = 0; uintptr_t req = 0; };   // dist[i] = (known, internal distance) from ship i to the target
typedef raids::Pending Pending;
static uintptr_t g_mgr = 0, g_win = 0, g_type = 0; static bool g_bound = false, g_active = false;
static bool g_planes = false;   // tab "Planes": the second list holds air bases with eligible aircraft wings instead of missile launchers (test mode, owner 2026-11-27; missiles are shown but not consumed: PENDING)
// SAM missiles of the country that owns the target, in range of it (cached per target for a few seconds; the panel rebuilds its model on every click).
static bool g_def_radar = false; static double g_def_intel = 0; static uint64_t g_def_seed = 0;   // radar of the target state and the intelligence level on the target (FUN_101546fd0): the radar boosts the defenders in the duel, the intelligence only decides what the panel SHOWS about the defences
static std::vector<strike::Def> g_defs; static long g_def_sam = 0, g_def_air = 0; static int g_def_tag = 0; static uint64_t g_def_key = 0; static std::chrono::steady_clock::time_point g_def_t;
static inline void refresh_defs() {
    if (!g_mgr) return; uint64_t t[5] = {0, 0, 0, 0, 0}; uint64_t key = 1469598103934665603ULL; for (int i = 0; i < 5; i++) { mag::rd(g_mgr + 0x58 + 8 * i, &t[i], 8); key = (key ^ t[i]) * 1099511628211ULL; }
    auto now = std::chrono::steady_clock::now(); if (key == g_def_key && now - g_def_t < std::chrono::seconds(3)) return; g_def_key = key; g_def_t = now; g_defs.clear(); g_def_sam = 0; g_def_air = 0; g_def_tag = 0; g_def_radar = false; g_def_seed = key; g_def_intel = strike::target_intel(g_mgr + 0x58, mk::player_country());
    int tag = 0; if (strike::g_k > 0 && strike::target_owner(g_mgr + 0x58, &tag)) { g_def_tag = tag; g_def_sam = strike::enum_sam(tag, g_mgr + 0x58, g_defs); g_def_air = strike::enum_interceptors(tag, g_mgr + 0x58, g_defs); g_def_radar = strike::apply_radar(g_mgr + 0x58, g_defs); static int dl = 8; if (dl-- > 0) mk_log("P58 defences of country %d in range of the target: %ld SAM missile(s) and %ld interceptor aircraft in %zu entries; scanned %d bases, %d with SAM (%ld SAM missiles anywhere), nearest SAM base %.0f km from the target", tag, g_def_sam, g_def_air, g_defs.size(), strike::g_info.bases, strike::g_info.sam_bases, strike::g_info.sam_all, strike::g_info.nearest_km); } else { static int dl2 = 6; if (dl2-- > 0) mk_log("P58 no defence read: k=%g, owner of the target not found", strike::g_k); }
}

static std::map<uintptr_t, int> g_qty; static std::set<uintptr_t> g_off;     // selection: missiles per variant, switched-off ships
static Model g_model; static int g_log = 60;
struct Snap { std::set<uintptr_t> fleets; std::set<int> silo, port; };   // what the map hooks need, immutable once published (fleet objects of the listed launchers, provinces of land launchers, land provinces of ships = ports)
static std::shared_ptr<const Snap> g_snap;   // published with std::atomic_store by snapshot_fleets (UI thread), read with std::atomic_load by the map hooks (no lock, no copy of the sets)
static inline std::shared_ptr<const Snap> snap() { return std::atomic_load(&g_snap); }

// First equipment requirement of the raid type that has a minimum (type+0x8f8: groups of 0x58 bytes; group+0 = array of requirements (0xf0 bytes each), count at group+0xc).
static inline bool first_req(uintptr_t type, uintptr_t *req, int *minv) {
    uint64_t arr = 0; int n = 0; if (!mag::rd(type + 0x8f8, &arr, 8) || !mag::rd(type + 0x904, &n, 4) || !mag::ptr_like(arr)) return false;
    for (int i = 0; i < n && i < 8; i++) { uint64_t eq = 0; int ne = 0; if (!mag::rd(arr + 0x58 * (uint64_t)i, &eq, 8) || !mag::rd(arr + 0x58 * (uint64_t)i + 0xc, &ne, 4) || !mag::ptr_like(eq) || ne < 1 || ne > 8) continue;
        for (int j = 0; j < ne; j++) { uintptr_t r = eq + 0xf0 * (uint64_t)j; int mv = 0; uint8_t mf = 0; mag::rd(r + 0xe0, &mv, 4); mag::rd(r + 0xe4, &mf, 1); if (mf && mv > 0) { *req = r; *minv = mv; return true; } } }
    return false;
}
static inline bool starts_from_ships(uintptr_t type) { uint64_t arr = 0; int n = 0; if (!mag::rd(type + 0x950, &arr, 8) || !mag::rd(type + 0x95c, &n, 4) || !mag::ptr_like(arr) || n < 1 || n > 8) return false; for (int i = 0; i < n; i++) { int v = 0; if (mag::rd(arr + 4 * (uint64_t)i, &v, 4) && v == 4) return true; } return false; }
static inline bool matches(uintptr_t req, uintptr_t variant) { uintptr_t g = raids::group_of(variant); typedef uint8_t (*mf)(uintptr_t, uintptr_t); return g && ((mf)(uintptr_t)(0x1011a0700 + mk_slide()))(req + 8, g); }

// A wing record counts when it matches the raid requirement and the missile reaches the target from that ship (missiles out of range are not offered).
static inline bool usable(const Model &m, size_t si, const mag::Wing &w) { if (g_planes) return w.equip && w.count > 0; return w.equip && w.count > 0 && matches(m.req, w.equip) && (si >= m.dist.size() || strike::in_range(w.equip, m.dist[si].first, m.dist[si].second)); }

static inline bool build_model_l(uintptr_t type, Model &m);
// Planes tab: air bases (land bases and carriers) that hold an aircraft wing the game lists as an eligible unit of this raid (the list at mgr+0xc8, 16 bytes per unit, wing key at +8).
// ---- Planes tab (Phase 2, docs/missile-air-launch-plan.md): the lists are built from air::bases_of_player (bases -> wings -> aircraft -> missiles per slot) and the stockpile of the country ----
static std::vector<air::BaseRow> g_airrows; static std::vector<air::StockMissile> g_airstock; static std::string g_air_msg;
static bool g_auto_wing = true; typedef std::pair<uintptr_t, uintptr_t> WKey; static std::set<WKey> g_wing_set;   /* a chosen wing = (wing id, aircraft model): one game wing can hold several models, each model is its own card and is chosen on its own */   // Planes tab: automatic wing (the list holds bases, Confirm picks the wing) or manual (the list holds wings, the owner picks one or SEVERAL: their capacities add up; the raid unit is the biggest of them)
struct WRef { size_t bi, wi; }; static std::vector<WRef> g_wrefs; static std::vector<air::WingRow> g_wgroup; static std::vector<std::vector<WKey>> g_wgroup_wps;   // manual mode: one row = the wings of ONE base that hold the same aircraft model (summed in g_wgroup[i]; their wing ids in g_wgroup_wps[i])
   // manual mode: m.ships[i] is the wing g_airrows[g_wrefs[i].bi].wings[g_wrefs[i].wi]; automatic mode: m.ships[i] is the base g_airrows[i]
static inline const air::StockMissile *sm_of(uintptr_t equip) { for (auto &x : g_airstock) if (x.variant == equip) return &x; return nullptr; }
static inline const air::BaseRow *air_row_base(size_t i) { if (g_auto_wing) return i < g_airrows.size() ? &g_airrows[i] : nullptr; return i < g_wrefs.size() && g_wrefs[i].bi < g_airrows.size() ? &g_airrows[g_wrefs[i].bi] : nullptr; }
static inline const air::WingRow *air_row_wing(size_t i) { if (g_auto_wing || i >= g_wgroup.size()) return nullptr; return &g_wgroup[i]; }
static inline bool row_chosen(size_t i) { return !g_auto_wing && i < g_wgroup_wps.size() && !g_wgroup_wps[i].empty() && g_wing_set.count(g_wgroup_wps[i][0]) > 0; }
static inline int wing_cap_for(const air::BaseRow &b, const air::WingRow &w, const air::StockMissile &x) { double p = 0; return (b.dist_known && w.cap[x.family] > 0 && air::reaches(w.plane.radius_km, x.range_km, b.dist_km, &p)) ? w.cap[x.family] : 0; }   // missiles of that variant one wing can launch at the target
static inline int air_row_cap(size_t idx, uintptr_t equip) {   // what row idx (a base, or a wing in manual mode) can launch of one missile variant
    const air::StockMissile *x = sm_of(equip); if (!x) return 0; const air::BaseRow *b = air_row_base(idx); if (!b) return 0; if (g_auto_wing) return air::base_capacity_for(*b, *x); const air::WingRow *w = air_row_wing(idx); return w ? wing_cap_for(*b, *w, *x) : 0;
}
static inline long air_row_have(const Model &m, size_t idx) { long t = 0; for (int f = 0; f < air::NFAM; f++) { int best = 0; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (x && x->family == f) best = std::max(best, air_row_cap(idx, r.equip)); } t += best; } return t; }
// missiles of a family the choice can launch. Automatic: the switched-on bases (per base the best missile of the family). Manual: the chosen wing, or the best wing while none is chosen (the quantity is picked first).
static inline long air_family_cap(const Model &m, int fam, bool only_on) {
    long t = 0, chosen_sum = 0, all_sum = 0; for (size_t i = 0; i < m.ships.size(); i++) { int best = 0; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (x && x->family == fam) best = std::max(best, air_row_cap(i, r.equip)); }
        if (g_auto_wing) { if (only_on && g_off.count(m.ships[i].ship)) continue; t += best; } else { all_sum += best; if (row_chosen(i)) chosen_sum += best; } }
    return g_auto_wing ? t : (g_wing_set.empty() ? all_sum : chosen_sum);   // manual: the chosen wings add up; while none is chosen the quantity is limited by all the listed wings
}
static inline void air_clamp(const Model &m) {   // the selection of a family cannot exceed what the choice launches; each type cannot exceed its stock
    for (auto &r : m.rows) { int &q = g_qty[r.equip]; if (q > r.stock) q = (int)r.stock; if (q < 0) q = 0; }
    for (int f = 0; f < air::NFAM; f++) { long cap = air_family_cap(m, f, true), tot = 0; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (x && x->family == f) tot += g_qty[r.equip]; }
        for (size_t i = m.rows.size(); i-- > 0 && tot > cap;) { const air::StockMissile *x = sm_of(m.rows[i].equip); if (!x || x->family != f) continue; int &q = g_qty[m.rows[i].equip]; long cut = std::min<long>(q, tot - cap); q -= (int)cut; tot -= cut; } }
}
static inline std::set<int> start_kinds(uintptr_t type) { std::set<int> k; uint64_t arr = 0; int n = 0; if (!mag::rd(type + 0x950, &arr, 8) || !mag::rd(type + 0x95c, &n, 4) || !mag::ptr_like(arr) || n < 1 || n > 8) return k; for (int i = 0; i < n; i++) { int v = 0; if (mag::rd(arr + 4 * (uint64_t)i, &v, 4)) k.insert(v); } return k; }   // starting_point kinds of the raid type: 0 air_base, 1 rocket_site, 2 naval_base, 3 carrier, 4 submarine
static inline std::string air_row_tip(const Model &m, size_t idx) {
    const air::BaseRow *b = air_row_base(idx); if (!b) return std::string(); const air::WingRow *w = air_row_wing(idx); bool on = g_auto_wing ? !g_off.count(m.ships[idx].ship) : row_chosen(idx); char hb[260];
    std::string tip = "\x11""H" + (w ? std::string(w->plane.name) + " (" + std::to_string(w->count) + ")" : m.ships[idx].name) + "\x11""!\n" + (b->land ? std::string("Land air base: ") : std::string("Carrier: ")) + b->name + (b->loc.empty() ? std::string() : " (" + b->loc + ")") + "\n";
    if (g_auto_wing) tip += std::string(on ? "Switched ON (click to leave it out)" : "Switched OFF (click to use it)") + "\nRight-click: go to this base on the map\n"; else tip += std::string(on ? "Chosen as a launching wing (click again to clear; several wings can be chosen)" : "Click to add this wing to the launch (several wings can be chosen)") + "\nRight-click: go to its base on the map\n";
    snprintf(hb, sizeof hb, "\nDistance to the target: %s", b->dist_known ? (std::to_string((int)(b->dist_km + 0.5)) + " km").c_str() : "unknown"); tip += hb;
    std::map<uintptr_t, std::pair<int, const air::Plane *>> pt; if (w) pt[w->plane.variant] = {w->count, &w->plane}; else for (auto &x : b->wings) { auto &e = pt[x.plane.variant]; e.first += x.count; e.second = &x.plane; }
    for (auto &kv : pt) { const air::Plane &pl = *kv.second.second; char ln[300]; snprintf(ln, sizeof ln, "\n%d x %s: radius %.0f km, up to %d cruise / %d hypersonic / %d ballistic missile(s) per aircraft", kv.second.first, pl.name.c_str(), pl.radius_km, pl.cap[0], pl.cap[1], pl.cap[2]); tip += ln; }
    for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); int c = air_row_cap(idx, r.equip); if (!x || c <= 0) continue; double mp = 1e18; for (auto &wx : b->wings) { if (w && wx.wp != w->wp) continue; double p = 0; if (air::reaches(wx.plane.radius_km, x->range_km, b->dist_km, &p)) mp = std::min(mp, p); } char ln[300]; snprintf(ln, sizeof ln, "\n%s: up to %d (the aircraft flies out %.0f km before it launches)", r.name.c_str(), c, mp > 1e17 ? 0.0 : mp); tip += ln; }
    return tip;
}
static inline void plane_model(Model &m, uintptr_t type) {
    m.ships.clear(); m.dist.clear(); m.loc.clear(); m.rows.clear(); g_wrefs.clear(); g_wgroup.clear(); g_wgroup_wps.clear(); if (strike::g_k <= 0) air::calibrate_k_from_planes(g_mgr, type);
    air::bases_of_player(g_mgr + 0x58, g_mgr, g_airrows); air::stock_missiles(g_airstock);
    { std::set<int> kinds = start_kinds(type); if (!kinds.empty()) { std::vector<air::BaseRow> ok; for (auto &b : g_airrows) if ((b.land && kinds.count(0)) || (!b.land && kinds.count(3))) ok.push_back(b); g_airrows = ok; } }   // the raid script decides where it may start: air_base = land air bases, carrier = carriers
    for (auto &x : g_airstock) { if (!matches(m.req, x.variant)) continue; int cap = 0; for (auto &b : g_airrows) cap = std::max(cap, air::base_capacity_for(b, x)); if (cap > 0) m.rows.push_back({x.variant, x.name, x.amount}); }
    { std::vector<air::BaseRow> keep; for (auto &b : g_airrows) { bool any = false; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (x && air::base_capacity_for(b, *x) > 0) any = true; } if (any) keep.push_back(b); } g_airrows = keep; }
    // stock of a type: not above what the bases launch (automatic) or what the best wing launches (manual)
    for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); long fc = 0; if (x) { for (auto &b : g_airrows) { long bc = 0; for (auto &w : b.wings) { int c = wing_cap_for(b, w, *x); bc += c; } fc += bc; }   /* the chosen wings add up, so the limit of a type is what all the wings can launch */ } if (r.stock > fc) r.stock = fc; }
    std::sort(m.rows.begin(), m.rows.end(), [](const Row &a, const Row &b) { return a.stock > b.stock; });
    auto add_row = [&](const air::BaseRow &b, const air::WingRow *w, size_t bi, size_t wi, const std::vector<WKey> *wps = nullptr) {
        mag::Ship S; S.base = b.base; S.land = b.land; S.fleet = 0; std::set<uintptr_t> uw;
        if (w) { S.ship = w->wp; S.name = std::to_string(w->count) + " x " + w->plane.name; mag::Wing x; x.wp = w->wp; x.equip = w->plane.variant; x.count = w->count; x.wcount = w->count; S.wings.push_back(x); S.total = w->count; S.nwings = 1; g_wrefs.push_back({bi, wi}); g_wgroup.push_back(*w); g_wgroup_wps.push_back(wps ? *wps : std::vector<WKey>{{w->wp, (uintptr_t)w->plane.variant}}); }
        else { S.ship = b.land ? b.base : b.ship; if (!S.ship) S.ship = b.base; S.name = b.name; S.total = b.aircraft; for (auto &wx : b.wings) { mag::Wing x; x.wp = wx.wp; x.equip = wx.plane.variant; x.count = wx.count; x.wcount = wx.count; S.wings.push_back(x); uw.insert(wx.wp); } S.nwings = (int)uw.size(); }
        m.ships.push_back(S); m.dist.push_back({b.dist_known, b.dist_known ? b.dist_km * strike::g_k : 0.0}); m.loc.push_back(w ? b.name : b.loc); };
    if (g_auto_wing) { for (size_t bi = 0; bi < g_airrows.size(); bi++) add_row(g_airrows[bi], nullptr, bi, 0); air_clamp(m); }
    else {
        // manual: first a clamp with the best wing, then the wings that can launch what is selected (reach with every selected missile, capacity of every selected family), then clamp with the chosen wing
        for (size_t bi = 0; bi < g_airrows.size(); bi++) {   // one card per base and aircraft model: the wings of the same base with the same model are summed
            std::vector<std::vector<size_t>> groups; for (size_t wi = 0; wi < g_airrows[bi].wings.size(); wi++) { bool put = false; for (auto &g : groups) if (g_airrows[bi].wings[g[0]].plane.variant == g_airrows[bi].wings[wi].plane.variant) { g.push_back(wi); put = true; break; } if (!put) groups.push_back({wi}); }
            for (auto &g : groups) { air::WingRow agg = g_airrows[bi].wings[g[0]]; agg.count = 0; for (int f = 0; f < air::NFAM; f++) agg.cap[f] = 0; std::vector<WKey> wps; for (size_t wi : g) { const air::WingRow &w = g_airrows[bi].wings[wi]; agg.count += w.count; for (int f = 0; f < air::NFAM; f++) agg.cap[f] += w.cap[f]; agg.in_game_list = agg.in_game_list || w.in_game_list; wps.push_back({w.wp, (uintptr_t)w.plane.variant}); } add_row(g_airrows[bi], &agg, bi, g[0], &wps); } }
        air_clamp(m);
        long selfam[air::NFAM] = {0, 0, 0}; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (x && g_qty[r.equip] > 0) selfam[x->family] += g_qty[r.equip]; }
        Model keep = m; m.ships.clear(); m.dist.clear(); m.loc.clear(); std::vector<WRef> kr; std::vector<air::WingRow> kg; std::vector<std::vector<WKey>> kw;
        for (size_t i = 0; i < keep.ships.size(); i++) { bool ok = true; for (auto &r : m.rows) { const air::StockMissile *x = sm_of(r.equip); if (!x || g_qty[r.equip] <= 0) continue; const air::BaseRow &b = g_airrows[g_wrefs[i].bi]; const air::WingRow &w = g_wgroup[i]; if (wing_cap_for(b, w, *x) <= 0) { ok = false; break; } }   /* each listed wing can launch every selected missile; the chosen wings add up */
            bool any = false; if (ok) for (auto &r : m.rows) if (air_row_cap(i, r.equip) > 0) any = true; if (!ok || !any) continue; m.ships.push_back(keep.ships[i]); m.dist.push_back(keep.dist[i]); m.loc.push_back(keep.loc[i]); kr.push_back(g_wrefs[i]); kg.push_back(g_wgroup[i]); kw.push_back(g_wgroup_wps[i]); }
        g_wrefs = kr; g_wgroup = kg; g_wgroup_wps = kw; { std::set<WKey> present; for (auto &v : kw) for (auto &w : v) present.insert(w); for (auto it = g_wing_set.begin(); it != g_wing_set.end();) it = present.count(*it) ? std::next(it) : g_wing_set.erase(it); } air_clamp(m);
    }
    static int pl = 8; if (pl-- > 0) mk_log("P52 planes tab (%s wing): %zu row(s) from %zu air base(s), %zu missile type(s) in the stockpile that match and are in reach (k %.2f)", g_auto_wing ? "automatic" : "manual", m.ships.size(), g_airrows.size(), m.rows.size(), strike::g_k);
}
static inline bool build_model(uintptr_t type, Model &m) {
    if (!g_planes) return build_model_l(type, m);
    m = Model(); int mv = 0; if (!first_req(type, &m.req, &mv)) return false; m.need = mv; plane_model(m, type); return true;
}
static inline bool build_model_l(uintptr_t type, Model &m) {
    int mv = 0; if (!first_req(type, &m.req, &mv)) return false; m.need = mv;
    std::vector<mag::Ship> all0, all; if (!strike::player_launchers(all0, true)) return false; { std::set<uintptr_t> seen; for (auto &s : all0) if (seen.insert(s.ship).second) all.push_back(s); }   // the launcher list can hold a ship twice
    if (all.empty()) return false;
    strike::calibrate(g_mgr, type, all); refresh_defs();
    std::vector<std::pair<bool, double>> dall; for (auto &sh : all) { double d = 0; bool ok = g_mgr && strike::dist_from_base(sh.base, g_mgr + 0x58, &d); dall.push_back({ok, d}); }
    // every launcher of the player (ships, submarines, land bases) that holds at least one missile that matches the requirement and reaches the target; the range is per launcher, the pool is not limited to a region
    long best = 0; for (size_t i = 0; i < all.size(); i++) { bool any = false; for (auto &w : all[i].wings) if (w.equip && w.count > 0 && matches(m.req, w.equip) && strike::in_range(w.equip, dall[i].first, dall[i].second)) { any = true; best += w.count; } if (any) { m.ships.push_back(all[i]); m.dist.push_back(dall[i]); m.loc.push_back(strike::base_loc(all[i])); } }
    if (best <= 0) return false;
    { static int dl = 6; if (dl-- > 0) for (size_t i = 0; i < m.ships.size(); i++) mk_log("P57 ship '%s': distance to the target %.0f internal units (%.0f km at k=%g), known %d", m.ships[i].name.c_str(), m.dist[i].second, strike::g_k > 0 ? m.dist[i].second / strike::g_k : 0.0, strike::g_k, (int)m.dist[i].first); }
    std::map<uintptr_t, long> stock; for (size_t si = 0; si < m.ships.size(); si++) { auto &s = m.ships[si]; if (g_off.count(s.ship)) continue; for (auto &w : s.wings) if (usable(m, si, w)) stock[w.equip] += w.count; }
    std::map<uintptr_t, long> all_variants; for (size_t si = 0; si < m.ships.size(); si++) for (auto &w : m.ships[si].wings) if (usable(m, si, w)) all_variants[w.equip] += w.count;
    for (auto &kv : all_variants) m.rows.push_back({kv.first, mag::variant_name(kv.first), stock.count(kv.first) ? stock[kv.first] : 0});
    std::sort(m.rows.begin(), m.rows.end(), [](const Row &a, const Row &b) { return a.stock > b.stock; });
    for (auto &r : m.rows) { int &q = g_qty[r.equip]; if (q > r.stock) q = (int)r.stock; if (q < 0) q = 0; }
    return true;
}
static std::map<uintptr_t, int> g_qty_dummy;
static inline long selected_total(const Model &m) { long t = 0; for (size_t i = 0; i < m.rows.size(); i++) t += g_qty[m.rows[i].equip]; return t; }

static int g_scroll = 0, g_mscroll = 0;   // first visible ship / first visible missile type
static std::string pretty(const std::string &k) { std::string s = k; for (auto &c : s) if (c == '_') c = ' '; return s; }
static inline std::vector<std::pair<uintptr_t, long>> sel_missiles(const Model &m) { std::vector<std::pair<uintptr_t, long>> ms; for (auto &r : m.rows) if (g_qty[r.equip] > 0) ms.push_back({r.equip, g_qty[r.equip]}); return ms; }
static inline strike::Duel sel_duel(const Model &m) { return strike::duel(sel_missiles(m), g_defs); }
static inline double sel_power(const Model &m) { strike::Duel d = sel_duel(m); double n = 0; for (auto &x : d.surv) n += x.second; return n; }   // missiles that get through the SAMs (success ratio = this / required)
static inline double sel_payload(const Model &m) { strike::Duel d = sel_duel(m); int slot = strike::primary_slot(g_type); double p = 0; for (auto &x : d.surv) p += x.second * strike::payload_weight(x.first, slot); return p; }
static inline const char *slot_name(int slot) { return slot == strike::S_GROUND ? "ground attack" : "strategic bombing"; }
static std::string contribution(const Model &m, long own_n, double own_surv, const char *what);
static inline double surv_frac(const Model &m) { long n = selected_total(m); return n > 0 ? sel_power(m) / (double)n : 1.0; }   // share of a selected missile that is expected to get through
static std::string missile_tip(const Row &r, int qty, const Model &m) {
    std::string key = variant_key(r.equip); int fam = family_of(key), gen = generation_of(key); char b[1100]; int slot = strike::primary_slot(g_type);
    const char *fn[] = {"Guided (cruise) missile", "Hypersonic missile", "Ballistic missile"};
    double dmin = 1e18, dmax = 0; for (size_t i = 0; i < m.dist.size(); i++) if (m.dist[i].first && strike::g_k > 0) { double d = m.dist[i].second / strike::g_k; if (d < dmin) dmin = d; if (d > dmax) dmax = d; }
    char dist[120] = ""; if (dmax > 0) snprintf(dist, sizeof dist, "\nDistance to the target: %.0f km", dmin == dmax ? dmin : dmax);
    snprintf(b, sizeof b, "\x11""H%s\x11""!\nType: %s\nGeneration: %d\n\nRange: %.0f km (reaches the target)%s\nSpeed: %.0f km/h\nAgility: %.0f\nReliability: %.0f%%\nNaval strike attack: %.1f\nNaval strike targetting: %.1f\nAir bombing (strategic): %.1f\nGround attack: %.1f\nCost: %.0f IC\n\n%s: %ld\nSelected: %d\nDamage weight per missile: x%.2f (%s %.1f, reference %.0f)", r.name.c_str(), fn[fam], gen,
        stat(r.equip, 43), dist, stat(r.equip, 59), stat(r.equip, 46), stat(r.equip, 62) * 100, stat(r.equip, 49), stat(r.equip, 50), stat(r.equip, 47), stat(r.equip, 51), stat(r.equip, 74), g_planes ? "In the stockpile" : "In the ships", r.stock, qty, strike::payload_weight(r.equip, slot), slot_name(slot), stat(r.equip, slot), strike::REF_ATTACK);
    return std::string(b) + contribution(m, qty, qty * surv_frac(m), "Selected of this type");
}
// ---- What the panel shows about the enemy defences depends on the intelligence on the target (display only: no calculation reads these values).
// Below strike::INTEL_MIN nothing is shown; the reliability goes from 0 at INTEL_MIN to 1 at INTEL_FULL; a shown number is the true one with a stable error (same target, same number) of up to INTEL_MAX_ERR x (1 - reliability).
static inline bool intel_known() { return g_def_intel >= strike::INTEL_MIN; }
static inline double intel_rel() { double span = strike::INTEL_FULL - strike::INTEL_MIN; double r = span > 0 ? (g_def_intel - strike::INTEL_MIN) / span : 1.0; return r < 0 ? 0 : r > 1 ? 1 : r; }
static inline double intel_noise(int salt) { uint64_t h = g_def_seed ^ ((uint64_t)(salt + 1) * 0x9E3779B97F4A7C15ULL); h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ULL; h ^= h >> 33; return (double)(h & 0xFFFFFF) / 8388607.5 - 1.0; }   // stable value in [-1, 1]
static inline double shown(double v, int salt) { double r = intel_rel(); if (r >= 0.98) return v; double x = v * (1.0 + intel_noise(salt) * (1.0 - r) * strike::INTEL_MAX_ERR); return x < 0 ? 0 : x; }
static inline double kill_factor() { double r = intel_rel(); if (r >= 0.98) return 1.0; double k = 1.0 + intel_noise(4) * (1.0 - r) * strike::INTEL_MAX_ERR; return k < 0 ? 0 : k; }   // the one error factor for what the defences intercept (tooltip lines agree)
static inline const char *intel_word() { double r = intel_rel(); return r < 0.34 ? "low" : r < 0.67 ? "medium" : "high"; }
static std::string def_line(const Model &m) {
    char b[560]; if (!intel_known()) { snprintf(b, sizeof b, "\nDefences: unknown (intelligence on the target %.0f, %.0f needed to learn anything).", g_def_intel, strike::INTEL_MIN); return b; }
    bool exact = intel_rel() >= 0.98; const char *ab = exact ? "" : "about "; const char *radar = intel_rel() >= 0.3 ? (g_def_radar ? " Radar: yes." : " Radar: no.") : " Radar: unknown.";
    if (g_def_sam <= 0 && g_def_air <= 0) { snprintf(b, sizeof b, "\nDefences (intelligence %s): no SAM missile or interceptor of the target reported in range.%s", intel_word(), radar); return b; }
    strike::Duel d = sel_duel(m);
    if (d.incoming <= 0) snprintf(b, sizeof b, "\nDefences (intelligence %s): %s%.0f SAM missile(s) and %s%.0f interceptor aircraft reported to cover the target.%s", intel_word(), ab, shown((double)g_def_sam, 1), ab, shown((double)g_def_air, 2), radar);
    else snprintf(b, sizeof b, "\n\x11""RDefences (intelligence %s): %s%.0f SAM missile(s) and %s%.0f interceptor aircraft reported to cover the target.%s Expected: %s%.1f of %.0f missiles intercepted.\x11""!", intel_word(), ab, shown((double)g_def_sam, 1), ab, shown((double)g_def_air, 2), radar, ab, std::min(d.kills * kill_factor(), d.incoming), d.incoming);
    return b;
}
static std::string contribution(const Model &m, long own_n, double own_surv, const char *what) {
    strike::tune();
    // success of the raid (mk_raids.h raid_slot11): the salvo term uses ratio = missiles that get through the SAMs / required missiles (100% = neutral, the full bonus at FULL_RATIO, 0% = the full penalty);
    // agility and reliability are the means of the selected missiles. The attack stats scale the DAMAGE (payload), not the success. What is SHOWN about the defences follows the intelligence on the target (intel_known / shown); the numbers used for the raid are the real ones.
    long need = m.need; double S = sel_power(m), pl = sel_payload(m); int slot = strike::primary_slot(g_type); char b[1100]; bool kn = intel_known(); const char *ab = intel_rel() >= 0.98 ? "" : "about ";
    // The intelligence error only touches what the defences intercept (never invents an interception where there is none): shown lost = true lost x error factor, capped by what was fired; survivors, power and payload follow the same proportion, so the shown numbers agree with each other
    double lost = std::max(0.0, (double)own_n - own_surv), kf = kill_factor();
    double lost_d = std::min((double)own_n, lost * kf), od = (double)own_n - lost_d, prop = own_surv > 1e-9 ? od / own_surv : 0.0;
    double Sd = S * prop, Rd = need > 0 ? Sd / need : 1.0;
    std::string head, thru, st;
    if (kn) { char h[300]; snprintf(h, sizeof h, "%s: %ld missiles, %s%.1f expected to get through (%s%.0f%% of the %ld required)", what, own_n, ab, od, ab, need > 0 ? 100.0 * od / need : 0.0, need); head = h;
        snprintf(h, sizeof h, "Missiles through the defences: %s%.1f / %ld = %s%.0f%% (full bonus at %.0f%%, it keeps growing up to %.0f%%)", ab, Sd, need, ab, 100.0 * Rd, 100.0 * strike::FULL_RATIO, 100.0 * strike::OVER_RATIO_MAX); thru = h;
        st = Rd < 0.995 ? "\x11""Rbelow the requirement: the salvo term is a penalty\x11""!" : Rd <= 1.005 ? "\x11""Yat the requirement: the salvo term is neutral\x11""!" : "\x11""Gabove the requirement: the salvo term is a bonus\x11""!"; }
    else { char h[200]; snprintf(h, sizeof h, "%s: %ld missiles of the %ld required", what, own_n, need); head = h; thru = "Missiles through the defences: unknown (not enough intelligence on the target)"; st = "The effect of the salvo on the success chance is unknown without intelligence on the defences"; }
    std::string dmg; { char h[360]; if (kn) { double pd = pl * prop; snprintf(h, sizeof h, "Damage payload: %s%.1f (%s, reference %.0f) = %s%d building level(s) at %.0f hits per level; x1 limited success, x1.5 success, x2 critical", ab, pd, slot_name(slot), strike::REF_ATTACK, ab, strike::damage_levels(g_type, pd), strike::hits_per_level(g_type)); } else snprintf(h, sizeof h, "Damage payload: unknown without intelligence on the defences (%.0f hits per building level; x1 limited success, x1.5 success, x2 critical)", strike::hits_per_level(g_type)); dmg = h; }
    snprintf(b, sizeof b, "\n\x11""HContribution to the raid\x11""!\n%s\n%s\n%s%s\n%s", head.c_str(), thru.c_str(), st.c_str(), def_line(m).c_str(), dmg.c_str());
    return b;
}
static inline long ship_have(const Model &m, size_t i) { if (g_planes) return air_row_have(m, i); long have = 0; for (auto &w : m.ships[i].wings) if (usable(m, i, w)) have += w.count; return have; }
static std::string total_tip(const Model &m, long sel) {
    // totals of the selected salvo: sums for the attack stats and the cost, shortest range and slowest speed, means weighted by the number of missiles for agility, reliability and speed
    double rng = 1e18, nav = 0, tgt = 0, air = 0, gnd = 0, cost = 0; long n = 0; std::string lines; strike::Totals t; int slot = strike::primary_slot(g_type);
    for (auto &r : m.rows) { int q = g_qty[r.equip]; if (q <= 0) continue; n += q; strike::add(t, r.equip, q, slot); if (stat(r.equip, 43) < rng) rng = stat(r.equip, 43);
        nav += q * stat(r.equip, 49); tgt += q * stat(r.equip, 50); air += q * stat(r.equip, 47); gnd += q * stat(r.equip, 51); cost += q * stat(r.equip, 74); lines += "\n" + r.name + ": " + std::to_string(q); }
    char b[1500]; if (n <= 0) { snprintf(b, sizeof b, "\x11""HSalvo\x11""!\nSelected: 0 / %ld\n\nNo missiles selected.", m.need); return std::string(b) + contribution(m, 0, 0.0, "Selected"); }
    snprintf(b, sizeof b, "\x11""HSalvo\x11""!\nSelected: %ld / %ld%s\n\nRange (shortest): %.0f km\nSpeed (mean): %.0f km/h\nAgility (mean): %.0f\nReliability (mean): %.0f%%\nNaval strike attack: %.1f\nNaval strike targetting: %.1f\nAir bombing (strategic): %.1f\nGround attack: %.1f\nCost: %.0f IC\n\nSuccess inputs of this salvo: agility %.0f, reliability %.0f%%\n", sel, m.need, sel >= m.need ? "  ready" : "", rng, t.speed, t.agi / 1e5, t.rel / 1e5 * 100, nav, tgt, air, gnd, cost, t.agi / 1e5, t.rel / 1e5 * 100);
    return std::string(b) + lines + contribution(m, n, sel_power(m), "Selected");
}
// View of the lists: the ships and missile types shown (filter by class / family, sort by distance / stock). The filters cycle through the kinds that are present (click), the sort buttons flip the direction.
static int g_sflt = -1, g_mflt = -1; static bool g_srev = false, g_mrev = false; static std::vector<int> g_sv, g_rv;
static inline int ship_cls(const Model &m, size_t i) { if (g_planes) { const air::BaseRow *b = air_row_base(i); return (!b || b->land || !b->ship) ? 8 : class_of(rd_str(b->ship + 0x90)); } return m.ships[i].land ? 8 : class_of(rd_str(m.ships[i].ship + 0x90)); }
static const char *CLS_LABEL[] = {"Carriers", "Battleships", "Cruisers", "Destroyers", "Frigates", "Corvettes", "Submarines", "Support ships", "Land launchers"};
static const char *FAM_LABEL[] = {"Guided (cruise) missiles", "Hypersonic missiles", "Ballistic missiles"};
static inline std::vector<int> present_cls(const Model &m) { std::set<int> s; for (size_t i = 0; i < m.ships.size(); i++) s.insert(ship_cls(m, i)); return std::vector<int>(s.begin(), s.end()); }
static inline std::vector<int> present_fam(const Model &m) { std::set<int> s; for (auto &r : m.rows) s.insert(family_of(variant_key(r.equip))); return std::vector<int>(s.begin(), s.end()); }
static inline int next_in(const std::vector<int> &v, int cur) { for (int x : v) if (x > cur) return x; return -1; }   // -1 = all
static inline void make_views(const Model &m) {
    { auto pc = present_cls(m); if (g_sflt >= 0 && std::find(pc.begin(), pc.end(), g_sflt) == pc.end()) g_sflt = -1; auto pf = present_fam(m); if (g_mflt >= 0 && std::find(pf.begin(), pf.end(), g_mflt) == pf.end()) g_mflt = -1; }
    g_sv.clear(); for (size_t i = 0; i < m.ships.size(); i++) if (g_sflt < 0 || ship_cls(m, i) == g_sflt) g_sv.push_back((int)i);
    std::stable_sort(g_sv.begin(), g_sv.end(), [&](int a, int b) { bool ka = m.dist[a].first, kb = m.dist[b].first; if (ka != kb) return ka; if (!ka) return false; return g_srev ? m.dist[a].second > m.dist[b].second : m.dist[a].second < m.dist[b].second; });
    g_rv.clear(); for (size_t i = 0; i < m.rows.size(); i++) if (g_mflt < 0 || family_of(variant_key(m.rows[i].equip)) == g_mflt) g_rv.push_back((int)i);
    std::stable_sort(g_rv.begin(), g_rv.end(), [&](int a, int b) { return g_mrev ? m.rows[a].stock < m.rows[b].stock : m.rows[a].stock > m.rows[b].stock; });
}
static std::string g_tip_flt[4];   // tooltips of the filter / sort buttons (cookies 300..303)
static inline std::string flt_tip(const Model &m) {
    g_tip_flt[0] = std::string("\x11""HLauncher type\x11""!\nShowing: ") + (g_sflt < 0 ? "all launchers" : CLS_LABEL[g_sflt]) + "\nClick to change (only the types you have are offered).";
    g_tip_flt[1] = std::string("\x11""HLauncher order\x11""!\n") + (g_srev ? "Farthest from the target first." : "Nearest to the target first.") + "\nClick to reverse.";
    g_tip_flt[2] = std::string("\x11""HMissile type\x11""!\nShowing: ") + (g_mflt < 0 ? "all missiles" : FAM_LABEL[g_mflt]) + "\nClick to change (only the types you have are offered).";
    g_tip_flt[3] = std::string("\x11""HMissile order\x11""!\n") + (g_mrev ? "Smallest stock first." : "Largest stock first.") + "\nClick to reverse."; (void)m; return std::string();
}
static void snapshot_fleets() {
    auto n = std::make_shared<Snap>();
    if (g_active) for (auto &sh : g_model.ships) {
        if (sh.fleet) { n->fleets.insert(sh.fleet); n->fleets.insert(sh.fleet + 0x10); n->fleets.insert(sh.fleet - 0x10); }
        if (!sh.base) continue; uintptr_t pv = strike::base_province(sh.base); int id = -1; if (!pv || !mag::rd(pv + 0x9c, &id, 4) || id <= 0) continue;
        if (sh.land) n->silo.insert(id); else { uint64_t b = 0; uint8_t fl = 0; if (mag::rd(pv + 0xb8, &b, 8) && mag::ptr_like(b) && mag::rd(b + 0xca, &fl, 1) && (fl & 1)) n->port.insert(id); } }
    std::atomic_store(&g_snap, std::shared_ptr<const Snap>(n));
}
// Cheap run-time counters (P52 perf line every 10 s while the panel is up): calls and total microseconds of the refresh hook, of build_model and of render, to see what the panel costs per second.
struct Perf { uint64_t refresh = 0, refresh_us = 0, model = 0, model_us = 0, render = 0, render_us = 0; std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now(); };
static Perf g_perf;
static inline uint64_t perf_now() { return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void render_impl();
static void render() { uint64_t a = perf_now(); render_impl(); g_perf.render++; g_perf.render_us += perf_now() - a; }
static void render_impl() { snapshot_fleets();
    if (!g_win) return; Model &m = g_model; char nm[48];
    make_views(m); { std::lock_guard<std::mutex> l(g_tipmx); flt_tip(m); }
    long sel = selected_total(m); int nsh = (int)g_sv.size(), nrw = (int)g_rv.size();
    // pages: the lists move by a whole page (NS launchers, NT missile types), so no item shows on two pages; the last page can be short
    if (nsh <= 0) g_scroll = 0; else { if (g_scroll > nsh - 1) g_scroll = ((nsh - 1) / NS) * NS; g_scroll = (g_scroll / NS) * NS; } if (g_scroll < 0) g_scroll = 0;
    if (nrw <= 0) g_mscroll = 0; else { if (g_mscroll > nrw - 1) g_mscroll = ((nrw - 1) / NT) * NT; g_mscroll = (g_mscroll / NT) * NT; } if (g_mscroll < 0) g_mscroll = 0;
    show(find_btn(g_win, "mk_rp_tot"), g_active); show(find_btn(g_win, "mk_rp_bg"), g_active); show(find_btn(g_win, "mk_rp_sbg"), g_active);   // list backgrounds: missiles, ships
    show(find_txt(g_win, "mk_rp_mlbl"), g_active); show(find_btn(g_win, "mk_rp_mup"), g_active); show(find_btn(g_win, "mk_rp_mdn"), g_active); enable_btn(find_btn(g_win, "mk_rp_mup"), g_mscroll > 0); enable_btn(find_btn(g_win, "mk_rp_mdn"), g_mscroll + NT < nrw);
    show(find_txt(g_win, "mk_rp_mlbl_2"), g_active); show(find_txt(g_win, "mk_rp_shiplbl_2"), g_active);
    if (g_active) { set_text(find_txt(g_win, "mk_rp_mlbl"), "Missiles"); set_text(find_txt(g_win, "mk_rp_mlbl_2"), nrw > 0 ? std::to_string(g_mscroll + 1) + "-" + std::to_string(std::min(g_mscroll + NT, nrw)) + " of " + std::to_string(nrw) : std::string("0")); }
    show(find_btn(g_win, "mk_rp_sflt"), g_active); show(find_btn(g_win, "mk_rp_mflt"), g_active); show(find_btn(g_win, "mk_rp_ssort"), g_active && !g_srev); show(find_btn(g_win, "mk_rp_ssort_alt"), g_active && g_srev); show(find_btn(g_win, "mk_rp_msort"), g_active && !g_mrev); show(find_btn(g_win, "mk_rp_msort_alt"), g_active && g_mrev);
    show(find_txt(g_win, "mk_rp_hdr"), g_active); show(find_txt(g_win, "mk_rp_shiplbl"), g_active); show(find_btn(g_win, "mk_rp_auto"), g_active); show(find_btn(g_win, "mk_rp_ok"), g_active);
    show(find_btn(g_win, "mk_rp_up"), g_active); show(find_btn(g_win, "mk_rp_dn"), g_active); enable_btn(find_btn(g_win, "mk_rp_up"), g_scroll > 0); enable_btn(find_btn(g_win, "mk_rp_dn"), g_scroll + NS < nsh);
    show(find_btn(g_win, "mk_rp_tab_l"), g_active && g_planes); show(find_btn(g_win, "mk_rp_tab_l_on"), g_active && !g_planes); show(find_btn(g_win, "mk_rp_tab_p"), g_active && !g_planes); show(find_btn(g_win, "mk_rp_tab_p_on"), g_active && g_planes); show(find_btn(g_win, "mk_rp_wing_auto"), g_active && g_planes && g_auto_wing); show(find_btn(g_win, "mk_rp_wing_man"), g_active && g_planes && !g_auto_wing);
    if (false) {}
    else if (g_active) { set_text(find_txt(g_win, "mk_rp_hdr"), (g_planes && m.ships.empty() && g_auto_wing) ? std::string("No aircraft can launch this raid") : m.rows.empty() ? std::string("No missiles available") : "Salvo: " + std::to_string(sel) + " / " + std::to_string(m.need) + (sel >= m.need ? "  ready" : ""));
        set_text(find_txt(g_win, "mk_rp_shiplbl"), g_planes ? (g_auto_wing ? "Planes" : "Wings") : "Launchers"); set_text(find_txt(g_win, "mk_rp_shiplbl_2"), nsh > 0 ? std::to_string(g_scroll + 1) + "-" + std::to_string(std::min(g_scroll + NS, nsh)) + " of " + std::to_string(nsh) : std::string("0")); }
    for (int d = 0; d < 2; d++) {   // filter dropdowns: expand button visible only while the panel is up; option cards = All + the kinds present, the active one marked
        uintptr_t dd = find_dd(g_win, DD_NAME[d]); if (!dd) continue; uintptr_t eb = dd_part(dd, 0x940), exp = dd_part(dd, 0x948); show(eb, g_active); if (!g_active) { dd_close(dd); continue; } if (!exp) continue;
        std::vector<int> pr = d == 0 ? present_cls(m) : present_fam(m); int cur = d == 0 ? g_sflt : g_mflt;
        for (int i = 0; i < DD_N[d]; i++) { bool on2 = i <= (int)pr.size(); std::string lb; if (on2) { int v = i == 0 ? -1 : pr[i - 1]; lb = (v == cur ? "> " : "") + std::string(i == 0 ? (d == 0 ? "All launchers" : "All missiles") : (d == 0 ? CLS_LABEL[v] : FAM_LABEL[v])); }
            snprintf(nm, sizeof nm, "%s_%d", DD_PFX[d], i); show(find_btn(exp, nm), on2); snprintf(nm, sizeof nm, "%s_t_%d", DD_PFX[d], i); uintptr_t tx = find_txt(exp, nm); show(tx, on2); if (on2) set_text(tx, lb); }
    }
    { std::lock_guard<std::mutex> l(g_tipmx); g_tip_tot = g_active ? total_tip(m, sel) : std::string(); }
    for (int i = 0; i < NT; i++) {
        size_t vi = (size_t)(g_mscroll + i); bool on = g_active && vi < g_rv.size(); size_t ri = on ? (size_t)g_rv[vi] : 0; int fam = on ? family_of(variant_key(m.rows[ri].equip)) : -1; (void)fam;
        snprintf(nm, sizeof nm, "mk_rt%d_card", i); show(find_btn(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rt%d_hov", i); show(find_btn(g_win, nm), on);
        { snprintf(nm, sizeof nm, "mk_rt%d_ic", i); uintptr_t ic = find_icn(g_win, nm); show(ic, on); if (on) { std::string sp = missile_sprite(m.rows[ri].equip); if (sp != g_icon_sprite[i]) { set_sprite(ic, sp); g_icon_sprite[i] = sp; } } }   // one icon per row, its sprite follows the generation of the missile
        snprintf(nm, sizeof nm, "mk_rt%d_name", i); show(find_txt(g_win, nm), on); if (on) set_text(find_txt(g_win, nm), m.rows[ri].name);
        snprintf(nm, sizeof nm, "mk_rt%d_stock", i); show(find_txt(g_win, nm), on); if (on) set_text(find_txt(g_win, nm), "[" + std::to_string(m.rows[ri].stock) + "]");
        snprintf(nm, sizeof nm, "mk_rt%d_q", i); show(find_txt(g_win, nm), on); if (on) set_text(find_txt(g_win, nm), std::to_string(g_qty[m.rows[ri].equip]));
        const char *suf[] = {"m", "p", "m10", "p10", "max", "clr"}; for (const char *s : suf) { snprintf(nm, sizeof nm, "mk_rt%d_%s", i, s); show(find_btn(g_win, nm), on); }
        { std::lock_guard<std::mutex> l(g_tipmx); g_tip_rt[i] = on ? missile_tip(m.rows[ri], g_qty[m.rows[ri].equip], m) : std::string(); }
    }
    for (int j = 0; j < NS; j++) {
        size_t vj = (size_t)(g_scroll + j); bool on = g_active && vj < g_sv.size(); size_t idx = on ? (size_t)g_sv[vj] : 0;
        snprintf(nm, sizeof nm, "mk_rs%d", j); show(find_btn(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_hov", j); show(find_btn(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_txt", j); show(find_txt(g_win, nm), on);
        snprintf(nm, sizeof nm, "mk_rs%d_on", j); show(find_btn(g_win, nm), on && (g_planes && !g_auto_wing ? row_chosen(idx) : !g_off.count(m.ships[idx].ship)));
        snprintf(nm, sizeof nm, "mk_rs%d_cnt", j); show(find_txt(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_loc", j); show(find_txt(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_dist", j); show(find_txt(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_locic", j); show(find_icn(g_win, nm), on);
        std::string tip; int cls = on ? ship_cls(m, idx) : -1;
        { // unit picture: hull sprite of the ship (carrier hull for an air base on a ship), the land tile for a land launcher, the plane sprite of a chosen wing
            bool land = on && (g_planes ? (!air_row_base(idx) || air_row_base(idx)->land || !air_row_base(idx)->ship) : m.ships[idx].land); if (on && g_planes && air_row_wing(idx)) land = false;   /* manual wing choice: every row shows the aircraft picture, also on land bases */ std::string sp;
            bool pic = false; if (on && !land) { const air::WingRow *aw = g_planes ? air_row_wing(idx) : nullptr;
                if (aw) { sp = plane_picture_sprite(aw->plane.variant); pic = !sp.empty(); if (!pic) sp = plane_sprite(aw->plane.type_key); if (g_log-- > 0) mk_log("P52 row %d plane '%s' type '%s' -> %s", j, aw->plane.name.c_str(), aw->plane.type_key.c_str(), sp.c_str()); }   // manual wing choice: the picture of the aircraft model
                else { std::string key = ship_hull_id(g_planes ? air_row_base(idx)->ship : m.ships[idx].ship); if (!key.empty()) sp = "GFX_" + key + "_medium"; } }
            snprintf(nm, sizeof nm, "mk_rs%d_icp", j); { uintptr_t ip = find_icn(g_win, nm); show(ip, pic); if (pic && sp != g_pic_sprite[j]) { set_sprite(ip, sp); g_pic_sprite[j] = sp; } }
            snprintf(nm, sizeof nm, "mk_rs%d_ic", j); uintptr_t ic = find_icn(g_win, nm); show(ic, on && !land && !pic && !sp.empty()); if (!sp.empty() && sp != g_row_sprite[j]) { set_sprite(ic, sp); g_row_sprite[j] = sp; if (g_log-- > 0) mk_log("P52 row %d sprite %s", j, sp.c_str()); } else if (on && !land && sp.empty() && g_log-- > 0) mk_log("P52 row %d: no hull id", j);
            snprintf(nm, sizeof nm, "mk_rs%d_icl", j); show(find_icn(g_win, nm), land && !g_planes); snprintf(nm, sizeof nm, "mk_rs%d_ica", j); show(find_icn(g_win, nm), land && g_planes);   // land launcher tile / air base picture
            snprintf(nm, sizeof nm, "mk_rs%d_roadic", j); show(find_icn(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_misic", j); show(find_icn(g_win, nm), on); }
        if (on) { snprintf(nm, sizeof nm, "mk_rs%d_txt", j); set_text(find_txt(g_win, nm), m.ships[idx].name);
            snprintf(nm, sizeof nm, "mk_rs%d_cnt", j); set_text(find_txt(g_win, nm), std::to_string(ship_have(m, idx))); snprintf(nm, sizeof nm, "mk_rs%d_loc", j); set_text(find_txt(g_win, nm), idx < m.loc.size() ? m.loc[idx] : std::string());
            { char db[40] = "?"; if (idx < m.dist.size() && m.dist[idx].first && strike::g_k > 0) snprintf(db, sizeof db, "%.0f km", m.dist[idx].second / strike::g_k); snprintf(nm, sizeof nm, "mk_rs%d_dist", j); set_text(find_txt(g_win, nm), db); }
            std::map<uintptr_t, long> bv; for (auto &w : m.ships[idx].wings) if (usable(m, idx, w)) bv[w.equip] += w.count;
            if (g_planes) { tip = air_row_tip(m, idx); }
            else {
            tip = "\x11""H" + m.ships[idx].name + "\x11""!\nClass: " + (g_planes ? std::string("aircraft type") : m.ships[idx].land ? std::string("land launcher") : pretty(rd_str(m.ships[idx].ship + 0x90))) + "\n" + (g_off.count(m.ships[idx].ship) ? "Switched OFF (click to use it)" : "Switched ON (click to leave it out)") + "\nRight-click: go to this launcher on the map\n";
            for (auto &kv : bv) tip += "\n" + mag::variant_name(kv.first) + ": " + std::to_string(kv.second);
            bool off = g_off.count(m.ships[idx].ship) > 0; strike::Totals tt; int slot = strike::primary_slot(g_type); for (auto &kv : bv) strike::add(tt, kv.first, kv.second, slot);
            tip += contribution(m, off ? 0 : ship_have(m, idx), off ? 0.0 : ship_have(m, idx) * surv_frac(m), off ? "Missiles from this ship (switched off, not counted)" : "Missiles this ship can supply"); } }
        { std::lock_guard<std::mutex> l(g_tipmx); g_tip_rs[j] = tip; }
    }
}
static void recompute() { Model m; if (g_active && build_model(g_type, m)) g_model = m; render(); }

static void act(int k) {
    if (!g_active) return; Model &m = g_model;
    if (k < NT * NOPS) { int i = k / NOPS, op = k % NOPS; size_t vi = (size_t)(g_mscroll + i); if (vi >= g_rv.size()) return; size_t ri = (size_t)g_rv[vi]; int &q = g_qty[m.rows[ri].equip]; long st = m.rows[ri].stock;
        if (op == 0) q = q > 0 ? q - 1 : 0; else if (op == 1) q = (q + 1 > st) ? (int)st : q + 1; else if (op == 2) q = q > 10 ? q - 10 : 0; else if (op == 3) q = (q + 10 > st) ? (int)st : q + 10; else if (op == 4) q = (int)st; else q = 0; }
    else if (k < NT * NOPS + NS) { int vj = g_scroll + k - NT * NOPS; if (vj < (int)g_sv.size()) { uintptr_t s = m.ships[g_sv[vj]].ship; if (g_planes && !g_auto_wing) { int gi = g_sv[vj]; std::vector<WKey> ws = gi < (int)g_wgroup_wps.size() ? g_wgroup_wps[gi] : std::vector<WKey>{{s, 0}}; bool all = true; for (auto &w : ws) if (!g_wing_set.count(w)) all = false; for (auto &w : ws) { if (all) g_wing_set.erase(w); else g_wing_set.insert(w); } } else if (g_off.count(s)) g_off.erase(s); else g_off.insert(s); } }
    else if (k == NT * NOPS + NS) {            // Auto: fill the requirement with the biggest stocks first
        long need = m.need; for (auto &r : m.rows) g_qty[r.equip] = 0; for (auto &r : m.rows) { if (need <= 0) break; long t = r.stock < need ? r.stock : need; g_qty[r.equip] = (int)t; need -= t; } }
    else if (k == NT * NOPS + NS + 2) { g_scroll += NS; if (g_log-- > 0) mk_log("P52 scroll down -> %d", g_scroll); }
    else if (k == NT * NOPS + NS + 3) { g_scroll -= NS; if (g_log-- > 0) mk_log("P52 scroll up -> %d", g_scroll); }
    else if (k == NT * NOPS + NS + 4) { g_mscroll += NT; }
    else if (k == NT * NOPS + NS + 5) { g_mscroll -= NT; }
    else if (k == NT * NOPS + NS + 6) { g_sflt = next_in(present_cls(m), g_sflt); g_scroll = 0; }
    else if (k >= NT * NOPS + NS + 14 && k < NT * NOPS + NS + 24) { auto pc = present_cls(m); int i = k - (NT * NOPS + NS + 14); if (i == 0) g_sflt = -1; else if (i - 1 < (int)pc.size()) g_sflt = pc[i - 1]; g_scroll = 0; dd_close(find_dd(g_win, DD_NAME[0])); }
    else if (k >= NT * NOPS + NS + 24 && k < NT * NOPS + NS + 28) { auto pf = present_fam(m); int i = k - (NT * NOPS + NS + 24); if (i == 0) g_mflt = -1; else if (i - 1 < (int)pf.size()) g_mflt = pf[i - 1]; g_mscroll = 0; dd_close(find_dd(g_win, DD_NAME[1])); }
    else if (k == NT * NOPS + NS + 7) { g_srev = !g_srev; g_scroll = 0; }
    else if (k == NT * NOPS + NS + 8) { g_mflt = next_in(present_fam(m), g_mflt); g_mscroll = 0; }
    else if (k == NT * NOPS + NS + 9) { g_mrev = !g_mrev; g_mscroll = 0; }
    else if (k == NT * NOPS + NS + 10 || k == NT * NOPS + NS + 11) { bool pl = k == NT * NOPS + NS + 11; if (pl != g_planes) { g_planes = pl; g_scroll = 0; g_sflt = -1; g_wing_set.clear(); if (g_log-- > 0) mk_log("P52 tab %s", pl ? "planes" : "launchers"); } }
    else if (k == NT * NOPS + NS + 12 || k == NT * NOPS + NS + 13) { bool a = k == NT * NOPS + NS + 13; if (a != g_auto_wing) { g_auto_wing = a; g_wing_set.clear(); g_scroll = 0; if (g_log-- > 0) mk_log("P52 wing choice %s", a ? "automatic" : "manual"); } }
    else if (k == NT * NOPS + NS + 1) {        // Confirm
        long sel = selected_total(m); if (sel < m.need || m.ships.empty()) { render(); return; }
        if (g_planes) {   // aircraft salvo (Phase 2): missiles from the country stockpile, raid unit = a wing of a switched-on base whose aircraft reach the target with every selected missile
            g_air_msg.clear(); struct Ch { const air::StockMissile *x; int q; }; std::vector<Ch> chosen; double min_r = 1e18; for (auto &r : m.rows) { int q = g_qty[r.equip]; const air::StockMissile *x = sm_of(r.equip); if (q > 0 && x) { chosen.push_back({x, q}); min_r = std::min(min_r, x->range_km); } }
            const air::WingRow *best = nullptr; const air::BaseRow *best_b = nullptr; long best_score = -1;
            if (!g_auto_wing) {   // manual: the wings the owner chose (one or several); each must reach the target with every selected missile and together they must carry every selected family
                if (g_wing_set.empty()) { g_air_msg = "Choose at least one wing that launches"; if (g_log-- > 0) mk_log("P52 confirm (planes): no wing chosen"); render(); return; }
                long need_f[air::NFAM] = {0, 0, 0}, have_f[air::NFAM] = {0, 0, 0}; for (auto &c : chosen) if (c.x->family >= 0) need_f[c.x->family] += c.q; int nused = 0;
                for (auto &b : g_airrows) { if (!b.dist_known) continue; for (auto &w : b.wings) { if (!g_wing_set.count({w.wp, (uintptr_t)w.plane.variant})) continue; bool ok = true; for (auto &c : chosen) if (c.x->family < 0 || w.cap[c.x->family] <= 0 || !air::reaches(w.plane.radius_km, c.x->range_km, b.dist_km, nullptr)) { ok = false; break; }
                    if (!ok) continue; nused++; for (int f = 0; f < air::NFAM; f++) have_f[f] += w.cap[f]; long score = w.count; if (score > best_score) { best_score = score; best = &w; best_b = &b; } } }
                for (int f = 0; f < air::NFAM; f++) if (need_f[f] > have_f[f]) { g_air_msg = "The chosen wings cannot carry the salvo"; if (g_log-- > 0) mk_log("P52 confirm (planes): family %d needs %ld, the %d usable chosen wing(s) carry %ld", f, need_f[f], nused, have_f[f]); render(); return; }
                if (g_log-- > 0) mk_log("P52 confirm (planes): %d chosen wing(s) usable, nominal %p", nused, best ? (void *)best->wp : nullptr);
            } else
            for (size_t bi = 0; bi < g_airrows.size() && bi < m.ships.size(); bi++) { if (g_off.count(m.ships[bi].ship)) continue; const air::BaseRow &b = g_airrows[bi]; if (!b.dist_known) continue;
                for (auto &w : b.wings) { bool ok = true; for (auto &c : chosen) { if (c.x->family < 0 || w.cap[c.x->family] <= 0 || !air::reaches(w.plane.radius_km, c.x->range_km, b.dist_km, nullptr)) { ok = false; break; } } if (!ok) continue; long score = (w.in_game_list ? 1000000L : 0L) + w.count; if (score > best_score) { best_score = score; best = &w; best_b = &b; } } }
            uint32_t unit[4] = {0, 0, 0, 0}; if (!best || !air::wing_unit_ref(best->wp, unit)) { g_air_msg = "No aircraft wing reaches the target with every selected missile"; if (g_log-- > 0) mk_log("P52 confirm (planes): %s (%s)", g_air_msg.c_str(), best ? "unit reference not found" : "no wing"); render(); return; }
            Pending p; p.air = true; p.air_wing = best->wp; p.need = m.need; p.type = g_type; for (int i = 0; i < 5; i++) mag::rd(g_mgr + 0x58 + 8 * i, &p.target[i], 8); for (auto &c : chosen) p.qty[c.x->variant] = c.q; p.valid = true; uintptr_t sl2 = mk_slide();
            { raids::SalvoKey k; k.type = p.type; for (int i = 0; i < 5; i++) k.t[i] = p.target[i]; std::vector<std::pair<uintptr_t, long>> ms; for (auto &c : chosen) ms.push_back({c.x->variant, c.q}); strike::Duel dd = strike::duel(ms, g_defs); raids::set_salvo(k, p.type, ms, m.need, &dd); }
            { raids::WLock l; raids::g_air_pool.clear(); std::map<uintptr_t, long> pool; for (auto &c : chosen) pool[c.x->variant] = c.q; raids::g_air_pool[best->wp] = pool; for (auto it = raids::g_air_extra.begin(); it != raids::g_air_extra.end();) { bool used = false; for (auto &kv : raids::g_resv) if (kv.second.wing == it->first) used = true; if (!used) it = raids::g_air_extra.erase(it); else ++it; } raids::g_air_extra[best->wp] = min_r; raids::g_air_n.store((int)raids::g_air_extra.size()); }
            raids::g_pending = p; memcpy((void *)(g_mgr + 0x80), unit, 16); *(int *)(g_mgr + 0x48) = 2; uint32_t src[24]; memset(src, 0, sizeof src); ((void (*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153dbe0 + sl2))(src, best_b->base); ((void (*)(uintptr_t, uint32_t *))(uintptr_t)(0x1014e7aa0 + sl2))(g_mgr, src);
            if (g_log-- > 0) mk_log("P52 confirm (planes): %zu missile type(s), %ld missiles from the stockpile; nominal wing %p (%d x %s) of '%s', extra range %.0f km", chosen.size(), sel, (void *)best->wp, best->count, best->plane.name.c_str(), best_b->name.c_str(), min_r); return; }
        Pending p; p.need = m.need; p.type = g_type; for (int i = 0; i < 5; i++) mag::rd(g_mgr + 0x58 + 8 * i, &p.target[i], 8);
        for (auto &r : m.rows) if (g_qty[r.equip] > 0) p.qty[r.equip] = g_qty[r.equip];
        std::set<uintptr_t> on; for (auto &s : m.ships) if (!g_off.count(s.ship)) on.insert(s.ship); p.ships_on = on; p.valid = true;
        // nominal unit: a wing of a switched-on ship that the game lists as an eligible unit
        // the raid unit: the game takes the range of the raid from the wing, so prefer a wing whose missiles all reach the target (second pass: any wing)
        std::set<uintptr_t> bad_wing; for (size_t si = 0; si < m.ships.size(); si++) for (auto &w : m.ships[si].wings) if (w.equip && w.count > 0 && si < m.dist.size() && !strike::in_range(w.equip, m.dist[si].first, m.dist[si].second)) bad_wing.insert(w.wp);
        uint64_t uarr = 0; int un = 0; mag::rd(g_mgr + 0xc8, &uarr, 8); mag::rd(g_mgr + 0xd4, &un, 4); const mag::Ship *own = nullptr; uintptr_t nominal_wp = 0; uint32_t unit[4] = {0, 0, 0, 0};
        for (int pass = 0; pass < 2 && !own; pass++) {
            std::map<uintptr_t, const mag::Ship *> wing_owner; for (auto &s : m.ships) if (on.count(s.ship)) for (auto &w : s.wings) if (pass == 1 || !bad_wing.count(w.wp)) wing_owner[w.wp] = &s;
            for (int i = 0; i < un && i < 20000 && mag::ptr_like(uarr); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16)) continue; if (!u[2] && !u[3]) continue;
                uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(u + 2); if (wp > 0x10) wp -= 0x10; auto it = wing_owner.find(wp); if (it != wing_owner.end()) { own = it->second; nominal_wp = wp; memcpy(unit, u, 16); break; } } }
        if (!own) { if (g_log-- > 0) mk_log("P52 confirm: none of the %zu eligible units is a wing of a switched-on ship", (size_t)un); return; }
        { raids::SalvoKey k; k.type = p.type; for (int i = 0; i < 5; i++) k.t[i] = p.target[i]; std::vector<std::pair<uintptr_t, long>> ms; for (auto &r : m.rows) if (g_qty[r.equip] > 0) ms.push_back({r.equip, g_qty[r.equip]}); strike::Duel dd = strike::duel(ms, g_defs); raids::set_salvo(k, p.type, ms, m.need, &dd); }
        raids::g_pending = p; { raids::WLock l; raids::g_committed[nominal_wp] = own->ship; } uintptr_t sl = mk_slide();
        // Not FUN_1014e7740: it also auto-selects the first origin and resets the manager (clearing unit and target), after which a second origin call would build the raid with a null unit (crash 13:28).
        // So do what it does by hand (store the unit, step 2) and call the origin function once, with the nominal ship.
        memcpy((void *)(g_mgr + 0x80), unit, 16); *(int *)(g_mgr + 0x48) = 2;
        uint32_t src[24]; memset(src, 0, sizeof src); ((void (*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153dbe0 + sl))(src, own->base);
        ((void (*)(uintptr_t, uint32_t *))(uintptr_t)(0x1014e7aa0 + sl))(g_mgr, src);   // origin = the nominal ship
        if (g_log-- > 0) mk_log("P52 confirm: %zu type(s), %ld missiles, %zu ship(s) on; nominal ship '%s'", p.qty.size(), sel, p.ships_on.size(), own->name.c_str());
        return;
    }
    recompute();
}
template <int K> static void handler(uintptr_t) { act(K); }
template <int... Ks> struct Tab { static uintptr_t fn[sizeof...(Ks)]; };
template <int... Ks> uintptr_t Tab<Ks...>::fn[sizeof...(Ks)] = {(uintptr_t)&handler<Ks>...};
template <int N, int... Ks> struct Gen { typedef typename Gen<N - 1, N - 1, Ks...>::type type; };
template <int... Ks> struct Gen<0, Ks...> { typedef Tab<Ks...> type; };
typedef Gen<NT * NOPS + NS + NEXTRA>::type Handlers;
// right click on a launcher row: camera to where the launcher is (the province of its air base: the sea province of a ship, the base province of a land launcher)
template <int J> static void rc_handler(uintptr_t) {
    if (!g_active) return; int vj = g_scroll + J; if (vj < 0 || vj >= (int)g_sv.size()) return; if (g_sv[vj] < 0 || g_sv[vj] >= (int)g_model.ships.size()) return; const mag::Ship &sh = g_model.ships[g_sv[vj]]; if (!sh.base) return;
    uintptr_t prov = strike::base_province(sh.base); int pid = -1; if (prov) mag::rd(prov + 0x9c, &pid, 4);
    if (g_log-- > 0) mk_log("P65 right click on launcher '%s': province %d", sh.name.c_str(), pid);
    center_on_province(pid);
}
template <int... Js> static void bind_rc_rows(uintptr_t cont, std::integer_sequence<int, Js...>) {
    char nm[48]; const char *ic[] = {"", "_hov", "_on"}; (void)nm; (void)ic;
    ((void)([&] { uintptr_t h = (uintptr_t)&rc_handler<Js>; snprintf(nm, sizeof nm, "mk_rs%d", Js); bind_rc(cont, nm, h); snprintf(nm, sizeof nm, "mk_rs%d_hov", Js); bind_rc(cont, nm, h); snprintf(nm, sizeof nm, "mk_rs%d_on", Js); bind_rc(cont, nm, h);
        for (int c = 0; c < NCLS; c++) { snprintf(nm, sizeof nm, "mk_rs%d_ic_%s", Js, CLSN[c]); bind_rc(cont, nm, h); } }()), ...);
}


// Dynamic tooltips. The game's `tooltip = "KEY"` is a static localisation key, so the text cannot change. The game's own dynamic tooltips (e.g. CRepairOrderItem::BindWidgets) build a CButtonWrapper with
// FUN_1028da880(wrapper, container, &name, std::function click, std::function<bool(CGuiObject*, CToolTip&)> tooltip); the tooltip callback appends text to the CToolTip (whose first member is a std::string).
// We pass hand-made libc++ std::function objects: 0x28 bytes, the functor (vtable, cookie) stored inline and f[4] pointing at itself. Vtable of std::__function::__func: 2 clone, 3 clone_into, 4 destroy, 5 destroy_deallocate, 6 operator(), 7 target, 8 target_type.
static std::string tip_by_cookie(uintptr_t k) {
    std::lock_guard<std::mutex> l(g_tipmx);
    if (k < (uintptr_t)NT) return g_tip_rt[k];
    if (k >= 100 && k < 100 + (uintptr_t)NS) return g_tip_rs[k - 100];
    if (k == 200) return g_tip_tot;
    if (k >= 300 && k < 304) return g_tip_flt[k - 300];
    return std::string();
}
static uintptr_t tt_clone(uintptr_t self) { uintptr_t *o = (uintptr_t *)malloc(16); o[0] = ((uintptr_t *)self)[0]; o[1] = ((uintptr_t *)self)[1]; return (uintptr_t)o; }
static void tt_clone_into(uintptr_t self, uintptr_t dst) { ((uintptr_t *)dst)[0] = ((uintptr_t *)self)[0]; ((uintptr_t *)dst)[1] = ((uintptr_t *)self)[1]; }
static void tt_destroy(uintptr_t) {}
static void tt_destroy_dealloc(uintptr_t self) { free((void *)self); }
static uintptr_t tt_target(uintptr_t, uintptr_t) { return 0; }
static uintptr_t tt_target_type(uintptr_t) { return 0; }
static bool tt_call(uintptr_t self, uintptr_t, uintptr_t tip) { std::string s = tip_by_cookie(((uintptr_t *)self)[1]); if (s.empty() || !tip) return false; ((std::string *)tip)->append(s); return true; }
static void tt_click(uintptr_t, uintptr_t, uintptr_t) {}
static uintptr_t g_vt_tip[9], g_vt_click[9];
static void init_vts() {
    if (g_vt_tip[2]) return;
    uintptr_t base[9] = {(uintptr_t)&tt_destroy, (uintptr_t)&tt_destroy_dealloc, (uintptr_t)&tt_clone, (uintptr_t)&tt_clone_into, (uintptr_t)&tt_destroy, (uintptr_t)&tt_destroy_dealloc, 0, (uintptr_t)&tt_target, (uintptr_t)&tt_target_type};
    for (int i = 0; i < 9; i++) { g_vt_tip[i] = base[i]; g_vt_click[i] = base[i]; }
    g_vt_tip[6] = (uintptr_t)&tt_call; g_vt_click[6] = (uintptr_t)&tt_click;
}
static void bind_tip(uintptr_t cont, const char *name, uintptr_t cookie) {
    if (!find_btn(cont, name)) return; init_vts();
    uint64_t *wr = (uint64_t *)calloc(1, 0x600); if (!wr) return; std::string nm(name);
    uint64_t *clk = (uint64_t *)calloc(1, 0x28), *tip = (uint64_t *)calloc(1, 0x28);   // never freed: the wrapper keeps copies, the originals are small
    clk[0] = (uint64_t)(uintptr_t)g_vt_click; clk[4] = (uint64_t)(uintptr_t)clk; tip[0] = (uint64_t)(uintptr_t)g_vt_tip; tip[1] = cookie; tip[4] = (uint64_t)(uintptr_t)tip;
    ((void (*)(void *, uintptr_t, std::string *, void *, void *))(uintptr_t)(0x1028da880 + mk_slide()))(wr, cont, &nm, clk, tip);
}
static void bind_tips(uintptr_t cont) {
    char nm[48]; const char *suf[] = {"m", "p", "m10", "p10", "max", "clr"};
    for (int i = 0; i < NT; i++) { snprintf(nm, sizeof nm, "mk_rt%d_card", i); bind_tip(cont, nm, i); snprintf(nm, sizeof nm, "mk_rt%d_hov", i); bind_tip(cont, nm, i);
        for (const char *x : suf) { snprintf(nm, sizeof nm, "mk_rt%d_%s", i, x); bind_tip(cont, nm, i); } }
    for (int j = 0; j < NS; j++) { snprintf(nm, sizeof nm, "mk_rs%d", j); bind_tip(cont, nm, 100 + j); snprintf(nm, sizeof nm, "mk_rs%d_on", j); bind_tip(cont, nm, 100 + j); snprintf(nm, sizeof nm, "mk_rs%d_hov", j); bind_tip(cont, nm, 100 + j);
        for (int c = 0; c < NCLS; c++) { snprintf(nm, sizeof nm, "mk_rs%d_ic_%s", j, CLSN[c]); bind_tip(cont, nm, 100 + j); } }
    bind_tip(cont, "mk_rp_tot", 200); bind_tip(cont, "mk_rp_sflt", 300); bind_tip(cont, "mk_rp_ssort", 301); bind_tip(cont, "mk_rp_ssort_alt", 301); bind_tip(cont, "mk_rp_mflt", 302); bind_tip(cont, "mk_rp_msort", 303); bind_tip(cont, "mk_rp_msort_alt", 303);
}

static void bind_all() {
    int k = 0; char nm[48]; const char *suf[] = {"m", "p", "m10", "p10", "max", "clr"};
    for (int i = 0; i < NT; i++) for (int s = 0; s < NOPS; s++, k++) { snprintf(nm, sizeof nm, "mk_rt%d_%s", i, suf[s]); bind(g_win, nm, Handlers::fn[k]); }
    for (int j = 0; j < NS; j++, k++) { snprintf(nm, sizeof nm, "mk_rs%d", j); bind(g_win, nm, Handlers::fn[k]); snprintf(nm, sizeof nm, "mk_rs%d_on", j); bind(g_win, nm, Handlers::fn[k]); snprintf(nm, sizeof nm, "mk_rs%d_hov", j); bind(g_win, nm, Handlers::fn[k]); }
    bind(g_win, "mk_rp_auto", Handlers::fn[k++]); bind(g_win, "mk_rp_ok", Handlers::fn[k++]); bind(g_win, "mk_rp_dn", Handlers::fn[k++]); bind(g_win, "mk_rp_up", Handlers::fn[k++]); bind(g_win, "mk_rp_mdn", Handlers::fn[k++]); bind(g_win, "mk_rp_mup", Handlers::fn[k++]); bind(g_win, "mk_rp_sflt", Handlers::fn[k++]); { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_ssort", h); bind(g_win, "mk_rp_ssort_alt", h); } bind(g_win, "mk_rp_mflt", Handlers::fn[k++]); { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_msort", h); bind(g_win, "mk_rp_msort_alt", h); }
    { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_tab_l", h); bind(g_win, "mk_rp_tab_l_on", h); } { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_tab_p", h); bind(g_win, "mk_rp_tab_p_on", h); }
    { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_wing_auto", h); } { uintptr_t h = Handlers::fn[k++]; bind(g_win, "mk_rp_wing_man", h); }
    for (int d = 0; d < 2; d++) { uintptr_t exp = dd_part(find_dd(g_win, DD_NAME[d]), 0x948); if (!exp) continue; for (int i = 0; i < DD_N[d]; i++) { snprintf(nm, sizeof nm, "%s_%d", DD_PFX[d], i); bind(exp, nm, Handlers::fn[NT * NOPS + NS + (d == 0 ? 14 : 24) + i]); } }
    bind_rc_rows(g_win, std::make_integer_sequence<int, NS>());
    bind_tips(g_win);
}

// After the game rebuilt the setup lists (FUN_1014e5ff0): decide whether the panel is shown for the current raid type.
static void after_refresh_impl(uintptr_t mgr);
static void after_refresh(uintptr_t mgr) { uint64_t a = perf_now(); after_refresh_impl(mgr); g_perf.refresh++; g_perf.refresh_us += perf_now() - a;
    if (g_active) { double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_perf.t0).count(); if (s >= 10.0) { mk_log("P52 perf %.0f s: refresh %llu calls %.2f ms avg | build_model %llu calls %.2f ms avg | render %llu calls %.2f ms avg", s, (unsigned long long)g_perf.refresh, g_perf.refresh ? g_perf.refresh_us / 1000.0 / g_perf.refresh : 0.0, (unsigned long long)g_perf.model, g_perf.model ? g_perf.model_us / 1000.0 / g_perf.model : 0.0, (unsigned long long)g_perf.render, g_perf.render ? g_perf.render_us / 1000.0 / g_perf.render : 0.0); g_perf = Perf(); } } }
static void after_refresh_impl(uintptr_t mgr) {
    uintptr_t view = mgr + 0x130, win = 0; if (!mag::rd(view + 0x80, &win, 8) || !mag::ptr_like(win)) return;
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8);
    if (win != g_win) { g_win = win; g_bound = false; for (auto &x : g_icon_sprite) x.clear(); for (auto &x : g_row_sprite) x.clear(); for (auto &x : g_pic_sprite) x.clear(); }
    if (!find_btn(win, "mk_rp_ok")) return;                       // the submod interface file is not loaded: nothing to do
    if (!g_bound) { bind_all(); g_bound = true; }
    g_mgr = mgr; raids::g_inject_mgr = mgr; bool ours = step == 1 && mag::ptr_like(type) && starts_from_ships(type);
    if (ours && type != g_type) { g_planes = false; g_auto_wing = true; g_wing_set.clear(); }   // a new raid type starts on the Launchers tab
    Model m; uint64_t pm0 = perf_now(); bool have = ours && build_model(type, m); if (ours) { g_perf.model++; g_perf.model_us += perf_now() - pm0; } if (ours && !have) { static int nl = 6; if (nl-- > 0) mk_log("P52 raid type %p starts from ships but the model is empty (no matching missiles in one region); the panel is shown empty", (void *)type); }
    if (ours && type != g_type) { g_planes = false; g_qty.clear(); g_off.clear(); g_scroll = 0; g_mscroll = 0; }
    g_type = ours ? (uintptr_t)type : 0; g_active = ours; if (ours) { g_model = Model(); if (have) { g_model = m; } /* a second build_model into g_model appended every ship again: duplicated rows */ else { int mv = 0; first_req(type, &g_model.req, &mv); g_model.need = mv; } }
    uintptr_t steps = 0, prompt = 0; mag::rd(view + 0xa8, &steps, 8); mag::rd(view + 0x98, &prompt, 8); show(steps, !ours); show(prompt, !ours);
    // Hiding a container does not hide its children in this engine (the tab buttons stayed on screen), so the two tab buttons (view+0xb8 Unit, view+0x528 Origin) are hidden one by one.
    // The vanilla unit list is emptied with the call the game itself uses (list vfn 0xb0, then vfn 0xe0 refresh) and is not refilled while the panel is up (hook ui_unit_list below).
    { uintptr_t tu = 0, to = 0, list = 0; mag::rd(view + 0xb8, &tu, 8); mag::rd(view + 0x528, &to, 8); mag::rd(view + 0xa0, &list, 8); show(tu, !ours); show(to, !ours);
      if (ours && mag::ptr_like(list)) { uintptr_t fc = vfn(list, 0xb0), fr = vfn(list, 0xe0); if (fc) ((void (*)(uintptr_t))fc)(list); if (fr) ((void (*)(uintptr_t))fr)(list); } }
    render(); if (ours && g_log-- > 0) mk_log("P52 panel shown: need %ld, %zu variant(s), %zu ship(s)", g_model.need, g_model.rows.size(), g_model.ships.size());
}
// Text for a tooltip key (empty = not ours). Keys: MK_TIP_RT<i> (missile row), MK_TIP_RS<j> (ship row), MK_TIP_TOT (salvo totals).
static inline std::string tip_text(const char *key) {
    if (!key || strncmp(key, "MK_TIP_", 7) != 0) return std::string();
    std::lock_guard<std::mutex> l(g_tipmx);
    if (key[7] == 'R' && key[8] == 'T' && key[9] >= '0' && key[9] < '0' + NT) return g_tip_rt[key[9] - '0'];
    if (key[7] == 'R' && key[8] == 'S' && key[9] >= '0' && key[9] < '0' + NS) return g_tip_rs[key[9] - '0'];
    if (key[7] == 'T' && key[8] == 'O' && key[9] == 'T') return g_tip_tot;
    return std::string();
}
}  // namespace rui

extern "C" {
// Dynamic tooltips: GUI elements use tooltip = "MK_TIP_RT<i>" / "MK_TIP_RS<j>"; the game resolves the key through FUN_10281c840 (localisation lookup / formatter), which we answer with the generated text.
MK_ORIG(loc_lookup, uintptr_t, (uintptr_t, const char *, uintptr_t, uintptr_t));
MK_HOOK(loc_lookup, uintptr_t, (uintptr_t out, const char *key, uintptr_t c, uintptr_t d)) {
    if (key && key[0] == 'M' && key[1] == 'K' && key[2] == '_' && key[3] == 'T' && key[4] == 'I' && key[5] == 'P' && key[6] == '_') {
        std::string s = rui::tip_text(key);
        { static int nb = 8; if (nb-- > 0) mk_log("P53 tooltip key %s -> %zu chars", key, s.size()); }
        if (!s.empty()) { new ((void *)out) std::string(s); return out; }
    }
    return mkhook_orig_loc_lookup(out, key, c, d);
}
// FUN_101039a90(out, keyString*) is what the tooltip builder (FUN_100b22bc0) calls to turn the `tooltip = "KEY"` of a GUI element into text; FUN_10281c840 above is not on that path (no P53 line ever appeared).
MK_ORIG(tip_format, uintptr_t, (uintptr_t, uintptr_t));
MK_HOOK(tip_format, uintptr_t, (uintptr_t out, uintptr_t keystr)) {
    std::string k = rui::rd_str(keystr);
    if (k.compare(0, 7, "MK_TIP_") == 0) { std::string s = rui::tip_text(k.c_str()); { static int nb = 8; if (nb-- > 0) mk_log("P53 tooltip format %s -> %zu chars", k.c_str(), s.size()); } if (!s.empty()) { new ((void *)out) std::string(s); return out; } }
    return mkhook_orig_tip_format(out, keystr);
}
// FUN_1015089a0 = CRaidSetupView unit-tab fill (clear list, add one raid_unit_entry per eligible unit, set tab frames, set prompt). While the salvo panel is up the vanilla list must stay empty.
MK_ORIG(ui_unit_list, void, (uintptr_t));
MK_HOOK(ui_unit_list, void, (uintptr_t view)) { if (rui::g_active && view == rui::g_mgr + 0x130) return; mkhook_orig_ui_unit_list(view); }

// Raid map mode (id 0x26 = 38, set by FUN_1014f0e60) draws no unit counters: the province updater FUN_101b4ec90(gfx, province, settings, flag) leaves gfx+0x1054 (counter kinds mask) at 0 for it.
// While the salvo panel is up the settings copy is patched so that counters are drawn: byte 0x23 = counters allowed, 0xe = not suppressed, 0xa set = mask 2 (variant 2), else mask 7 (variant 7). settings+0 = map mode id.
// mk_raidmap_show: 0 off (vanilla), 2 or 7 = mask variant. Export so the injector can switch it.
__attribute__((visibility("default"))) volatile int mk_raidmap_show = 7;
__attribute__((visibility("default"))) volatile int mk_raidmap_silo = 1;
__attribute__((visibility("default"))) volatile int mk_raidmap_port = 1;   // 1 = port icons (ships in port) of the listed launchers shown in the raid view   // 1 = icons of land launchers shown in the raid view

// mk_raidmap_probe: 1 = log the icon flags of the launcher provinces (P63) and the filter per launcher province (P64); dev use, off by default.
__attribute__((visibility("default"))) volatile int mk_raidmap_probe = 0;
static inline uint32_t map_mode_now() { uintptr_t mp = ((uintptr_t (*)())(uintptr_t)(0x1025871d0ULL + mk_slide()))(); uint32_t m = 0xffffffff; if (mp) mag::rd(mp, &m, 4); return m; }
static void silo_probe(uint32_t mode, uintptr_t gfx, int id, const uint8_t *st) {
    static std::mutex mx; static std::map<uint32_t, int> seen; { std::lock_guard<std::mutex> l(mx); if (seen[mode]++ >= 10) return; }
    uint8_t g[0x20]; char gb[100] = "", sb[100] = ""; if (mag::rd(gfx + 0x1050, g, 0x17)) { int o = 0; for (int i = 0; i < 0x17; i++) o += snprintf(gb + o, sizeof gb - o, "%02x", g[i]); } int o = 0; for (int i = 0; i < 0x2c; i++) o += snprintf(sb + o, sizeof sb - o, "%02x", st[i]);
    mk_log("P63 launcher province %d map mode %u: gfx+0x1050.. %s settings %s", id, mode, gb, sb);
}
// Province icon flags. FUN_101b4ec90(gfx, province, settings, flag) writes gfx+0x1050..0x1066 from the settings struct (settings+0 = map mode id). In the raid view (mode 16) it leaves the counter mask gfx+0x1054 at 0 and the icon flags of launcher provinces off.
// While the salvo panel is up in mode 16: the settings copy allows counters (byte 0x23 counters allowed, 0xe not suppressed, 0xa set = mask 2 (variant 2) else mask 7 (variant 7)), and the icon flags that the army / naval / air views set are forced on for the provinces of the listed launchers.
MK_ORIG(map_prov, void, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(map_prov, void, (uintptr_t gfx, uintptr_t prov, uintptr_t st, uintptr_t flag)) {
    int v = mk_raidmap_show; uint8_t s[0x40]; uint32_t mode = 0;
    if (rui::g_active && v && st && mag::rd(st, s, sizeof s) && (memcpy(&mode, s, 4), mode == 16)) {
        s[0x23] = 1; s[0xe] = 1; s[0xa] = (v == 2) ? 1 : 0; s[9] = 0; s[6] = 0;
        mkhook_orig_map_prov(gfx, prov, (uintptr_t)s, 1);
        int id = -1; auto sn = rui::snap(); if (sn && prov && mag::rd(prov + 0x9c, &id, 4)) {
            if (mk_raidmap_silo && sn->silo.count(id)) { *(volatile uint8_t *)(gfx + 0x1051) = 1; *(volatile uint8_t *)(gfx + 0x105d) = 1; *(volatile uint8_t *)(gfx + 0x1065) = 1; }   // silo: 1 in modes 1 and 2, 0 in mode 16 (P63)
            if (mk_raidmap_port && sn->port.count(id)) { *(volatile uint8_t *)(gfx + 0x1051) = 1; *(volatile uint8_t *)(gfx + 0x1061) = 1; *(volatile uint8_t *)(gfx + 0x1062) = 1; *(volatile uint8_t *)(gfx + 0x1065) = 1; }   // port: naval base icon
            if (mk_raidmap_probe && (sn->silo.count(id) || sn->port.count(id))) silo_probe(mode, gfx, id, s); }
        static std::atomic<int> nl(6); if (mk_raidmap_probe && nl.load() > 0 && nl.fetch_sub(1) > 0) { uint32_t mask = 0; mag::rd(gfx + 0x1054, &mask, 4); mk_log("P61 map mode %u with the salvo panel up: counter mask %u (variant %d)", mode, mask, v); }
        return;
    }
    mkhook_orig_map_prov(gfx, prov, st, flag);
}

// Counters of the listed launchers only. FUN_101b54000(float dt, gfx, province, owner, flags, flag6, reps, prio) sorts the units of one province into buckets (counts uint16[0x26] at 0x1037f6ce0, units 8 bytes each at 0x1037f6d30 + bucket*0x400*8; reps[b] = unit shown by the stack icon (8 bytes each), prio[b] (4 bytes each)). The first argument is a float in xmm0, the integer arguments start at gfx. It runs serially on shared globals, so the filter runs right after it on the same thread.
// mk_raidmap_filter: 1 = keep only the fleets of the listed launchers (while the panel is up in mode 16), 0 = all counters.
__attribute__((visibility("default"))) volatile int mk_raidmap_filter = 1;
MK_ORIG(map_units, void, (float, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(map_units, void, (float dt, uintptr_t gfx, uintptr_t prov, uintptr_t owner, uintptr_t flags, uintptr_t flag6, uintptr_t reps, uintptr_t prio)) {
    mkhook_orig_map_units(dt, gfx, prov, owner, flags, flag6, reps, prio);
    if (!rui::g_active || !mk_raidmap_filter || !reps || !prio || map_mode_now() != 16) return;
    auto sn = rui::snap(); if (!sn) return; const std::set<uintptr_t> &fl = sn->fleets;
    uintptr_t sl = mk_slide(); uint16_t *cnt = (uint16_t *)(0x1037f6ce0ULL + sl); uintptr_t *un = (uintptr_t *)(0x1037f6d30ULL + sl); int kept_all = 0, dropped = 0, total_units = 0;
    int pid = -1; if (mk_raidmap_probe && prov) mag::rd(prov + 0x9c, &pid, 4); bool lp = mk_raidmap_probe && (sn->port.count(pid) || sn->silo.count(pid));
    for (int bk = 0; bk < 0x26; bk++) { int n = cnt[bk]; if (n <= 0 || n > 0x400) continue; int keep = 0;
        for (int i = 0; i < n; i++) { uintptr_t u = un[(size_t)bk * 0x400 + i]; total_units++; if (lp && i < 8) mk_log("P64 launcher province %d: bucket %d unit %p listed %d", pid, bk, (void *)u, (int)fl.count(u)); if (fl.count(u)) un[(size_t)bk * 0x400 + keep++] = u; else dropped++; }
        cnt[bk] = (uint16_t)keep; kept_all += keep; uintptr_t rep = ((uintptr_t *)reps)[bk]; if (rep && !fl.count(rep)) { if (keep > 0) ((uintptr_t *)reps)[bk] = un[(size_t)bk * 0x400]; else { ((uintptr_t *)reps)[bk] = 0; ((int *)prio)[bk] = 0; } } }
    static std::atomic<int> nl(6); if (mk_raidmap_probe && total_units > 0 && nl.load() > 0 && nl.fetch_sub(1) > 0) mk_log("P62 counter filter: province units %d, kept %d, dropped %d, listed fleet keys %zu", total_units, kept_all, dropped, fl.size());
}

// The two tests that keep the raid view (map mode 16) empty of launchers (Confirmed in the code, docs/missile-system.md):
// 1. FUN_1007b4eb0 (controller vfn +0x3b0, "unit counters visible"): false for modes 8, 16 and 27 (mask 0x8010100), otherwise zoom <= DAT_103721318 / DAT_102e9c2ec. The naval base icon empties its ship list when it is false, the province settings take their counters flag from it.
// 2. FUN_101b1bb20 draws the icon groups of a map mode: groups 5, 6, 7 (air bases) only in mode 1 (air view).
// While the salvo panel is up the first returns the zoom test alone, and the second runs with the mode value switched to 1 (only provinces whose air icon flags were forced above have such icons).
MK_ORIG(ctr_visible, uintptr_t, (uintptr_t, uintptr_t));
MK_HOOK(ctr_visible, uintptr_t, (uintptr_t self, uintptr_t state)) {
    uintptr_t r = mkhook_orig_ctr_visible(self, state);
    if ((r & 0xff) || !rui::g_active || !mk_raidmap_show || !state) return r;
    uintptr_t sl = mk_slide(); if (map_mode_now() != 16) return r;
    float zoom = 0, den = 0; int th = 0; if (!mag::rd(state + 0x184, &zoom, 4) || !mag::rd(0x103721318ULL + sl, &th, 4) || !mag::rd(0x102e9c2ecULL + sl, &den, 4) || den == 0) return r;
    float lim = (float)th / den; return (zoom <= lim && lim != zoom) ? 1 : 0;
}
MK_ORIG(icon_groups, void, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(icon_groups, void, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t mp = 0; uint32_t mode = 0xffffffff; if (rui::g_active && mk_raidmap_silo) { mp = ((uintptr_t (*)())(uintptr_t)(0x1025871d0ULL + mk_slide()))(); if (mp && mag::rd(mp, &mode, 4) && mode == 16) { *(volatile uint32_t *)mp = 1; mkhook_orig_icon_groups(a, b, c, d, e, f); *(volatile uint32_t *)mp = 16; return; } }
    mkhook_orig_icon_groups(a, b, c, d, e, f);
}
// Dev switches for the injector (dev/inject/planestab.cc): set the tab (0 launchers, 1 planes) and press a panel button by index (see Handlers; Confirm = NT*NOPS+NS+1). Run on the main thread by the injector.
__attribute__((visibility("default"))) void mk_rui_tab(int planes) { rui::g_planes = planes != 0; rui::g_scroll = 0; rui::recompute(); }
__attribute__((visibility("default"))) void mk_rui_act(int k) { rui::act(k); }
// Dev: the AI aircraft snapshot (Phase 3): per country the wings that can carry attack missiles, their capacity and the missile stock (log lines P72D). Returns the number of wings.
__attribute__((visibility("default"))) int mk_ai_air_dump() {
    std::lock_guard<std::mutex> l(raids::g_rmx); int tot = 0; for (auto &kv : raids::g_airw_of) { int tag = kv.first; long c[3] = {0, 0, 0}; double ext = 0; for (uintptr_t w : kv.second) { auto it = raids::g_airw.find(w); if (it == raids::g_airw.end()) continue; for (int f = 0; f < 3; f++) c[f] += it->second.cap[f]; ext = std::max(ext, it->second.extra_km); }
        long stock = 0; auto sk = raids::g_airstock.find(tag); if (sk != raids::g_airstock.end()) for (auto &m : sk->second) stock += m.amount; mk_log("P72D country %d: %zu aircraft wing(s), capacity %ld cruise / %ld hypersonic / %ld ballistic, longest missile %.0f km, %ld attack missile(s) in stock", tag, kv.second.size(), c[0], c[1], c[2], ext, stock); tot += (int)kv.second.size(); }
    mk_log("P72D total %d aircraft wing(s) in %zu countries", tot, raids::g_airw_of.size()); return tot;
}
__attribute__((visibility("default"))) void mk_rui_wing(int automatic) { rui::act(automatic ? rui::NT * rui::NOPS + rui::NS + 13 : rui::NT * rui::NOPS + rui::NS + 12); }
__attribute__((visibility("default"))) int mk_rui_state(int *nships) { if (nships) *nships = (int)rui::g_model.ships.size(); return rui::g_planes ? 1 : 0; }
MK_ORIG(ui_raid_refresh, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_raid_refresh, uintptr_t, (uintptr_t mgr, uintptr_t b, uintptr_t c, uintptr_t d)) { uintptr_t r = mkhook_orig_ui_raid_refresh(mgr, b, c, d); rui::after_refresh(mgr); return r; } }
