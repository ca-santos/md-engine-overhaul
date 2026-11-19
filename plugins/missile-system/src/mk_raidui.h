// Missile salvo panel for raids that start from missile ships. Included at the end of phase12_combat_probe.cc (same dylib as mk_raids.h, so the selection can be shared with the launch hook).
// The panel lives inside the game's `raid_setup_view` window (elements mk_rp_*, mk_rt<i>_*, mk_rs<j>*; see interface/military_raids/country_raids_view.gui of the submod). It covers the unit/origin lists:
//   * missile types (variants that match the raid's equipment requirement) with +/- / +10 / Max quantities, limited by the missiles of the ships that are switched on;
//   * the ships of the biggest group in one strategic region, each switchable; "Auto" fills the requirement; "Confirm" picks a nominal unit (a wing of a switched-on ship) and that ship as origin through the game's own
//     FUN_1014e7740 (unit) and FUN_1014e7aa0 (source), after which the game's instance window shows success chance and the Create button. At launch (mk_raids.h raid_launch) the selected missiles are debited from the switched-on ships.
// Everything runs on the main thread (UI). Facts: docs/raid-engine-notes-ui.md.
#pragma once
#include "mk_raids.h"
#include <set>
#include <functional>

namespace rui {
typedef uintptr_t (*find_fn)(uintptr_t self, const char *name, int len, int flag);
typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void (*add_listener_fn)(uintptr_t self, uintptr_t sig);
static const int NT = 5, NS = 4;   // variant rows, visible ship rows (the ship list scrolls)
static const int NOPS = 5;         // per variant row: minus, plus, +10, max, clear

static inline uintptr_t vfn(uintptr_t obj, int off) { uintptr_t vt = 0, f = 0; if (!mag::rd(obj, &vt, 8) || !vt || !mag::rd(vt + off, &f, 8)) return 0; return f; }
static inline uintptr_t find_btn(uintptr_t cont, const char *n) { uintptr_t f = vfn(cont, 0x88); if (!f) return 0; uintptr_t b = ((find_fn)f)(cont, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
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
static inline int family_of(const std::string &k) { for (int i = 0; i < 3; i++) if (k.find(FAMS[i]) == 0) return i; return 0; }
static inline int generation_of(const std::string &k) { size_t p = k.rfind('_'); return p == std::string::npos ? 0 : atoi(k.c_str() + p + 1); }
static const char *CLSN[] = {"carrier", "battleship", "cruiser", "destroyer", "frigate", "corvette", "submarine", "support"};
static inline int class_of(const std::string &t) {
    if (t.find("carrier") != std::string::npos && t.find("battle") == std::string::npos || t.find("helicopter") != std::string::npos) return 0; if (t.find("battleship") != std::string::npos || t.find("battle_cruiser") != std::string::npos) return 1;
    if (t.find("cruiser") != std::string::npos) return 2; if (t.find("destroyer") != std::string::npos) return 3; if (t.find("frigate") != std::string::npos) return 4;
    if (t.find("corvette") != std::string::npos || t.find("patrol") != std::string::npos) return 5; if (t.find("submarine") != std::string::npos) return 6; return 7;
}
static inline double stat(uintptr_t v, int i) { int64_t x = 0; mag::rd(v + 0x108 + 8 * i, &x, 8); return x / 1e5; }
static std::mutex g_tipmx; static std::string g_tip_rt[NT], g_tip_rs[NS];     // tooltip texts served by the loc hook (keys MK_TIP_RT<i>, MK_TIP_RS<j>)
static inline uintptr_t bind(uintptr_t cont, const char *name, uintptr_t handler) {   // owner = the window
    uintptr_t btn = find_btn(cont, name); if (!btn) return 0; uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, cont, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!mag::rd(btn + 0x70, &vt70, 8) || !vt70 || !mag::rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig); return btn;
}

struct Row { uintptr_t equip; std::string name; long stock; };
struct Model { std::vector<mag::Ship> ships; std::vector<Row> rows; long need = 0; uintptr_t req = 0; };
typedef raids::Pending Pending;
static uintptr_t g_mgr = 0, g_win = 0, g_type = 0; static bool g_bound = false, g_active = false;
static std::map<uintptr_t, int> g_qty; static std::set<uintptr_t> g_off;     // selection: missiles per variant, switched-off ships
static Model g_model; static int g_log = 60;

// First equipment requirement of the raid type that has a minimum (type+0x8f8: groups of 0x58 bytes; group+0 = array of requirements (0xf0 bytes each), count at group+0xc).
static inline bool first_req(uintptr_t type, uintptr_t *req, int *minv) {
    uint64_t arr = 0; int n = 0; if (!mag::rd(type + 0x8f8, &arr, 8) || !mag::rd(type + 0x904, &n, 4) || !mag::ptr_like(arr)) return false;
    for (int i = 0; i < n && i < 8; i++) { uint64_t eq = 0; int ne = 0; if (!mag::rd(arr + 0x58 * (uint64_t)i, &eq, 8) || !mag::rd(arr + 0x58 * (uint64_t)i + 0xc, &ne, 4) || !mag::ptr_like(eq) || ne < 1 || ne > 8) continue;
        for (int j = 0; j < ne; j++) { uintptr_t r = eq + 0xf0 * (uint64_t)j; int mv = 0; uint8_t mf = 0; mag::rd(r + 0xe0, &mv, 4); mag::rd(r + 0xe4, &mf, 1); if (mf && mv > 0) { *req = r; *minv = mv; return true; } } }
    return false;
}
static inline bool starts_from_ships(uintptr_t type) { uint64_t arr = 0; int n = 0; if (!mag::rd(type + 0x950, &arr, 8) || !mag::rd(type + 0x95c, &n, 4) || !mag::ptr_like(arr) || n < 1 || n > 8) return false; for (int i = 0; i < n; i++) { int v = 0; if (mag::rd(arr + 4 * (uint64_t)i, &v, 4) && v == 4) return true; } return false; }
static inline bool matches(uintptr_t req, uintptr_t variant) { uintptr_t g = raids::group_of(variant); typedef uint8_t (*mf)(uintptr_t, uintptr_t); return g && ((mf)(uintptr_t)(0x1011a0700 + mk_slide()))(req + 8, g); }

static inline bool build_model(uintptr_t type, Model &m) {
    int mv = 0; if (!first_req(type, &m.req, &mv)) return false; m.need = mv;
    std::vector<mag::Ship> all0, all; if (!mag::player_ships(all0, true)) return false; { std::set<uintptr_t> seen; for (auto &s : all0) if (seen.insert(s.ship).second) all.push_back(s); }   // the launcher list can hold a ship twice
    if (all.empty()) return false;
    // group by region; use the group with the most matching missiles
    std::map<uintptr_t, std::vector<size_t>> groups; for (size_t i = 0; i < all.size(); i++) { uintptr_t r = raids::region_of(all[i].fleet); groups[r ? r : all[i].fleet].push_back(i); }
    long best = -1; uintptr_t bk = 0; for (auto &kv : groups) { long t = 0; for (size_t i : kv.second) for (auto &w : all[i].wings) if (w.equip && w.count > 0 && matches(m.req, w.equip)) t += w.count; if (t > best) { best = t; bk = kv.first; } }
    if (best <= 0) return false;
    for (size_t i : groups[bk]) m.ships.push_back(all[i]);
    std::map<uintptr_t, long> stock; for (auto &s : m.ships) { if (g_off.count(s.ship)) continue; for (auto &w : s.wings) if (w.equip && w.count > 0 && matches(m.req, w.equip)) stock[w.equip] += w.count; }
    std::map<uintptr_t, long> all_variants; for (auto &s : m.ships) for (auto &w : s.wings) if (w.equip && w.count > 0 && matches(m.req, w.equip)) all_variants[w.equip] += w.count;
    for (auto &kv : all_variants) m.rows.push_back({kv.first, mag::variant_name(kv.first), stock.count(kv.first) ? stock[kv.first] : 0});
    std::sort(m.rows.begin(), m.rows.end(), [](const Row &a, const Row &b) { return a.stock > b.stock; });
    for (auto &r : m.rows) { int &q = g_qty[r.equip]; if (q > r.stock) q = (int)r.stock; if (q < 0) q = 0; }
    return true;
}
static inline long selected_total(const Model &m) { long t = 0; for (size_t i = 0; i < m.rows.size(); i++) t += g_qty[m.rows[i].equip]; return t; }

static int g_scroll = 0;
static std::string pretty(const std::string &k) { std::string s = k; for (auto &c : s) if (c == '_') c = ' '; return s; }
static std::string missile_tip(const Row &r, int qty) {
    std::string key = variant_key(r.equip); int fam = family_of(key), gen = generation_of(key); char b[900];
    const char *fn[] = {"Guided (cruise) missile", "Hypersonic missile", "Ballistic missile"};
    snprintf(b, sizeof b, "§H%s§!\nType: %s\nGeneration: %d\n\nRange: %.0f km\nSpeed: %.0f km/h\nAgility: %.0f\nReliability: %.0f%%\nNaval strike attack: %.1f\nNaval strike targetting: %.1f\nAir bombing: %.1f\nGround attack: %.1f\nCost: %.0f IC\n\nIn the ships: %ld\nSelected: %d", r.name.c_str(), fn[fam], gen,
        stat(r.equip, 43), stat(r.equip, 59), stat(r.equip, 46), stat(r.equip, 62) * 100, stat(r.equip, 49), stat(r.equip, 50), stat(r.equip, 47), stat(r.equip, 51), stat(r.equip, 74), r.stock, qty);
    return b;
}
static inline long ship_have(const Model &m, size_t i) { long have = 0; for (auto &w : m.ships[i].wings) if (w.equip && w.count > 0 && matches(m.req, w.equip)) have += w.count; return have; }
static void render() {
    if (!g_win) return; Model &m = g_model; char nm[48];
    long sel = selected_total(m); int nsh = (int)m.ships.size(); if (g_scroll > nsh - NS) g_scroll = nsh - NS; if (g_scroll < 0) g_scroll = 0;
    show(find_btn(g_win, "mk_rp_bg"), g_active);
    show(find_txt(g_win, "mk_rp_hdr"), g_active); show(find_txt(g_win, "mk_rp_shiplbl"), g_active); show(find_btn(g_win, "mk_rp_auto"), g_active); show(find_btn(g_win, "mk_rp_ok"), g_active);
    show(find_btn(g_win, "mk_rp_up"), g_active && nsh > NS); show(find_btn(g_win, "mk_rp_dn"), g_active && nsh > NS);
    if (g_active) { set_text(find_txt(g_win, "mk_rp_hdr"), m.rows.empty() ? std::string("No missiles available") : "Salvo: " + std::to_string(sel) + " / " + std::to_string(m.need) + (sel >= m.need ? "  ready" : ""));
        set_text(find_txt(g_win, "mk_rp_shiplbl"), nsh > NS ? "Ships " + std::to_string(g_scroll + 1) + "-" + std::to_string(g_scroll + NS) + " of " + std::to_string(nsh) : "Ships (click: on/off)"); }
    for (int i = 0; i < NT; i++) {
        bool on = g_active && i < (int)m.rows.size(); int fam = on ? family_of(variant_key(m.rows[i].equip)) : -1;
        snprintf(nm, sizeof nm, "mk_rt%d_card", i); show(find_btn(g_win, nm), on);
        for (int f = 0; f < 3; f++) { snprintf(nm, sizeof nm, "mk_rt%d_ic_%s", i, FAMS[f]); show(find_btn(g_win, nm), on && f == fam); }
        snprintf(nm, sizeof nm, "mk_rt%d_name", i); show(find_txt(g_win, nm), on); if (on) set_text(find_txt(g_win, nm), m.rows[i].name + "  [" + std::to_string(m.rows[i].stock) + "]");
        snprintf(nm, sizeof nm, "mk_rt%d_q", i); show(find_txt(g_win, nm), on); if (on) set_text(find_txt(g_win, nm), std::to_string(g_qty[m.rows[i].equip]));
        const char *suf[] = {"m", "p", "p10", "max", "clr"}; for (const char *s : suf) { snprintf(nm, sizeof nm, "mk_rt%d_%s", i, s); show(find_btn(g_win, nm), on); }
        { std::lock_guard<std::mutex> l(g_tipmx); g_tip_rt[i] = on ? missile_tip(m.rows[i], g_qty[m.rows[i].equip]) : std::string(); }
    }
    for (int j = 0; j < NS; j++) {
        size_t idx = (size_t)(g_scroll + j); bool on = g_active && idx < m.ships.size();
        snprintf(nm, sizeof nm, "mk_rs%d", j); show(find_btn(g_win, nm), on); snprintf(nm, sizeof nm, "mk_rs%d_txt", j); show(find_txt(g_win, nm), on);
        snprintf(nm, sizeof nm, "mk_rs%d_on", j); show(find_btn(g_win, nm), on && !g_off.count(m.ships[idx].ship));
        std::string tip; int cls = on ? class_of(rd_str(m.ships[idx].ship + 0x90)) : -1;
        for (int c = 0; c < 8; c++) { snprintf(nm, sizeof nm, "mk_rs%d_ic_%s", j, CLSN[c]); show(find_btn(g_win, nm), on && c == cls); }
        if (on) { snprintf(nm, sizeof nm, "mk_rs%d_txt", j); set_text(find_txt(g_win, nm), m.ships[idx].name + "  " + std::to_string(ship_have(m, idx)));
            std::map<uintptr_t, long> bv; for (auto &w : m.ships[idx].wings) if (w.equip && w.count > 0 && matches(m.req, w.equip)) bv[w.equip] += w.count;
            tip = "§H" + m.ships[idx].name + "§!\nClass: " + pretty(rd_str(m.ships[idx].ship + 0x90)) + "\n" + (g_off.count(m.ships[idx].ship) ? "Switched OFF (click to use it)" : "Switched ON (click to leave it out)") + "\n";
            for (auto &kv : bv) tip += "\n" + mag::variant_name(kv.first) + ": " + std::to_string(kv.second); }
        { std::lock_guard<std::mutex> l(g_tipmx); g_tip_rs[j] = tip; }
    }
}
static void recompute() { Model m; if (g_active && build_model(g_type, m)) g_model = m; render(); }

static void act(int k) {
    if (!g_active) return; Model &m = g_model;
    if (k < NT * NOPS) { int i = k / NOPS, op = k % NOPS; if (i >= (int)m.rows.size()) return; int &q = g_qty[m.rows[i].equip]; long st = m.rows[i].stock;
        if (op == 0) q = q > 0 ? q - 1 : 0; else if (op == 1) q = (q + 1 > st) ? (int)st : q + 1; else if (op == 2) q = (q + 10 > st) ? (int)st : q + 10; else if (op == 3) q = (int)st; else q = 0; }
    else if (k < NT * NOPS + NS) { int j = g_scroll + k - NT * NOPS; if (j < (int)m.ships.size()) { uintptr_t s = m.ships[j].ship; if (g_off.count(s)) g_off.erase(s); else g_off.insert(s); } }
    else if (k == NT * NOPS + NS) {            // Auto: fill the requirement with the biggest stocks first
        long need = m.need; for (auto &r : m.rows) g_qty[r.equip] = 0; for (auto &r : m.rows) { if (need <= 0) break; long t = r.stock < need ? r.stock : need; g_qty[r.equip] = (int)t; need -= t; } }
    else if (k == NT * NOPS + NS + 2) { g_scroll++; if (g_log-- > 0) mk_log("P52 scroll down -> %d", g_scroll); }
    else if (k == NT * NOPS + NS + 3) { g_scroll--; if (g_log-- > 0) mk_log("P52 scroll up -> %d", g_scroll); }
    else if (k == NT * NOPS + NS + 1) {        // Confirm
        long sel = selected_total(m); if (sel < m.need || m.ships.empty()) { render(); return; }
        Pending p; p.need = m.need; p.type = g_type; for (int i = 0; i < 5; i++) mag::rd(g_mgr + 0x58 + 8 * i, &p.target[i], 8);
        for (auto &r : m.rows) if (g_qty[r.equip] > 0) p.qty[r.equip] = g_qty[r.equip];
        std::set<uintptr_t> on; for (auto &s : m.ships) if (!g_off.count(s.ship)) on.insert(s.ship); p.ships_on = on; p.valid = true;
        // nominal unit: a wing of a switched-on ship that the game lists as an eligible unit
        std::map<uintptr_t, const mag::Ship *> wing_owner; for (auto &s : m.ships) if (on.count(s.ship)) for (auto &w : s.wings) wing_owner[w.wp] = &s;
        uint64_t uarr = 0; int un = 0; mag::rd(g_mgr + 0xc8, &uarr, 8); mag::rd(g_mgr + 0xd4, &un, 4); const mag::Ship *own = nullptr; uintptr_t nominal_wp = 0; uint32_t unit[4] = {0, 0, 0, 0};
        for (int i = 0; i < un && i < 20000 && mag::ptr_like(uarr); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16)) continue; if (!u[2] && !u[3]) continue;
            uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(u + 2); if (wp > 0x10) wp -= 0x10; auto it = wing_owner.find(wp); if (it != wing_owner.end()) { own = it->second; nominal_wp = wp; memcpy(unit, u, 16); break; } }
        if (!own) { if (g_log-- > 0) mk_log("P52 confirm: none of the %zu eligible units is a wing of a switched-on ship", (size_t)un); return; }
        { raids::SalvoKey k; k.type = p.type; for (int i = 0; i < 5; i++) k.t[i] = p.target[i]; raids::g_salvo[k] = m.need > 0 ? (double)sel / (double)m.need : 1.0; }
        raids::g_pending = p; { std::lock_guard<std::mutex> l(raids::g_rmx); raids::g_committed[nominal_wp] = own->ship; } uintptr_t sl = mk_slide();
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
typedef Gen<NT * NOPS + NS + 4>::type Handlers;

static void bind_all() {
    int k = 0; char nm[48]; const char *suf[] = {"m", "p", "p10", "max", "clr"};
    for (int i = 0; i < NT; i++) for (int s = 0; s < NOPS; s++, k++) { snprintf(nm, sizeof nm, "mk_rt%d_%s", i, suf[s]); bind(g_win, nm, Handlers::fn[k]); }
    for (int j = 0; j < NS; j++, k++) { snprintf(nm, sizeof nm, "mk_rs%d", j); bind(g_win, nm, Handlers::fn[k]); for (int c = 0; c < 8; c++) { snprintf(nm, sizeof nm, "mk_rs%d_ic_%s", j, CLSN[c]); bind(g_win, nm, Handlers::fn[k]); } }
    bind(g_win, "mk_rp_auto", Handlers::fn[k++]); bind(g_win, "mk_rp_ok", Handlers::fn[k++]); bind(g_win, "mk_rp_dn", Handlers::fn[k++]); bind(g_win, "mk_rp_up", Handlers::fn[k++]);
}

// After the game rebuilt the setup lists (FUN_1014e5ff0): decide whether the panel is shown for the current raid type.
static void after_refresh(uintptr_t mgr) {
    uintptr_t view = mgr + 0x130, win = 0; if (!mag::rd(view + 0x80, &win, 8) || !mag::ptr_like(win)) return;
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8);
    if (win != g_win) { g_win = win; g_bound = false; }
    if (!find_btn(win, "mk_rp_ok")) return;                       // the submod interface file is not loaded: nothing to do
    if (!g_bound) { bind_all(); g_bound = true; }
    g_mgr = mgr; raids::g_inject_mgr = mgr; bool ours = step == 1 && mag::ptr_like(type) && starts_from_ships(type);
    Model m; bool have = ours && build_model(type, m); if (ours && !have) { static int nl = 6; if (nl-- > 0) mk_log("P52 raid type %p starts from ships but the model is empty (no matching missiles in one region); the panel is shown empty", (void *)type); }
    if (ours && type != g_type) { g_qty.clear(); g_off.clear(); g_scroll = 0; }
    g_type = ours ? (uintptr_t)type : 0; g_active = ours; if (ours) { g_model = Model(); if (have) { g_model = m; } /* a second build_model into g_model appended every ship again: duplicated rows */ else { int mv = 0; first_req(type, &g_model.req, &mv); g_model.need = mv; } }
    uintptr_t steps = 0, prompt = 0; mag::rd(view + 0xa8, &steps, 8); mag::rd(view + 0x98, &prompt, 8); show(steps, !ours); show(prompt, !ours);
    render(); if (ours && g_log-- > 0) mk_log("P52 panel shown: need %ld, %zu variant(s), %zu ship(s)", g_model.need, g_model.rows.size(), g_model.ships.size());
}
}  // namespace rui

extern "C" {
// Dynamic tooltips: GUI elements use tooltip = "MK_TIP_RT<i>" / "MK_TIP_RS<j>"; the game resolves the key through FUN_10281c840 (localisation lookup / formatter), which we answer with the generated text.
MK_ORIG(loc_lookup, uintptr_t, (uintptr_t, const char *, uintptr_t, uintptr_t));
MK_HOOK(loc_lookup, uintptr_t, (uintptr_t out, const char *key, uintptr_t c, uintptr_t d)) {
    if (key && key[0] == 'M' && key[1] == 'K' && key[2] == '_' && key[3] == 'T' && key[4] == 'I' && key[5] == 'P' && key[6] == '_') {
        std::string s; { std::lock_guard<std::mutex> l(rui::g_tipmx); if (key[7] == 'R' && key[8] == 'T' && key[9] >= '0' && key[9] < '0' + rui::NT) s = rui::g_tip_rt[key[9] - '0']; else if (key[7] == 'R' && key[8] == 'S' && key[9] >= '0' && key[9] < '0' + rui::NS) s = rui::g_tip_rs[key[9] - '0']; }
        { static int nb = 8; if (nb-- > 0) mk_log("P53 tooltip key %s -> %zu chars", key, s.size()); }
        if (!s.empty()) { new ((void *)out) std::string(s); return out; }
    }
    return mkhook_orig_loc_lookup(out, key, c, d);
}
MK_ORIG(ui_raid_refresh, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_raid_refresh, uintptr_t, (uintptr_t mgr, uintptr_t b, uintptr_t c, uintptr_t d)) { uintptr_t r = mkhook_orig_ui_raid_refresh(mgr, b, c, d); rui::after_refresh(mgr); return r; } }
