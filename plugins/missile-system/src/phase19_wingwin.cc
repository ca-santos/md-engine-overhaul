// Phase 19: the engine window "Create new Air Wing in <base>" (air_wing_reorganization, class NAirWingReorganizationUI::CAirWingReorganizationWindow) for launcher ships, filled with missiles.
// Research and evidence levels: docs/missile-wing-window-research.md. Switch: MK_WW=off disables every hook below (MK_WW=log only logs, changes nothing).
//  1. Left list gates. The window builds its cards in FUN_101c2be80 (filter icons + list), FUN_101c29da0 (left cards) and FUN_101c29f00 (right cards). A ship base keeps a variant only if
//     FUN_1011c19b0(type) (display mask), the archetype has interface_overview_category_index >= 0 (FUN_1011c1c70) and (hangar ship, or type+0x420 != 0). Missiles fail some of these on a launcher ship.
//     While one of the three functions runs, the missile types seen in the stockpile copy get type+0x420 = 1 (restored afterwards), FUN_1011c19b0 answers true for them, and a missing category index
//     is replaced by the missile family number (1 guided .. 6 SAM, 7 other) so the filter icons group by family.
//  2. Ok button: FUN_101c2b3b0 / FUN_101c2f6a0 need a manpower sum > 0 (FUN_1009f56d0, variant+0x410). A wing made only of missiles with manpower 0 counts 1.
//  3. Stockpile copy FUN_1011e2410(map, stock, mask): for a launcher base the mask is widened to the missile bits when it has none (logged).
//  4. The "+" button of a launcher ship (item+0x1170, new_btn) is shown by ww_item_refresh() in phase16_ui.cc (a separate dylib: one source = one dylib); its click is the game's own handler (FUN_101bfed50).
//  5. Existing wings (owner request 2026-11-26): opening "+" on a launcher ship fills the RIGHT list with the wings the ship already has (one entry per wing, built with FUN_1011df0f0 + FUN_1011e1e90 +
//     FUN_101c22b60 and appended by FUN_101c304f0, then the right cards are rebuilt). Clicking a right card returns its missiles to the left list (engine code FUN_101c2efa0). Ok (FUN_101c2f6a0):
//     an existing wing whose equipment still matches a right entry is kept (that entry is removed from the array so the engine does not create it again), every other existing wing is deleted with
//     CDeleteAirWingCommand (ctor FUN_100a27030) and the remaining right entries are created by the engine. The Ok button (FUN_101c2d020 decides enable/disable) is kept enabled when the right list is empty but wings exist.
//  6. Capacity (owner 2026-11-26): the right list may not hold more missiles than the missile capacity of the base (base+0x78). The click handler FUN_101c2efa0(window, card) is hooked: after the engine moved
//     a wing to the right, an overflow is undone (the new right entry goes back to the left map and both card lists are rebuilt).
//  7. Filter strip: the item gui airwing_filter_item has a second icon mk_icon (sprite GFX_mk_missile_filter_strip, frame = family); the hook on FUN_101c259c0 shows it for missile categories and hides the plane icon.
//  8. x5 / x10 / ALL buttons on the left cards (gui buttons mk_x5, mk_x10, mk_xall of air_wing_reorganization_equipment_entry_left): bound after every card build; each click repeats the engine's own card click.
// Everything that is logged starts with "P29".
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <execinfo.h>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
#include "mk_magazine.h"
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return a && mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static const uint64_t kMissileMask = 0x1c00010000ULL;   // variant+0x3f8 bits of missile equipment (phase17)
static int ww_mode() { static int m = -1; if (m < 0) { const char *e = getenv("MK_WW"); m = !e ? 1 : !strcmp(e, "off") ? 0 : !strcmp(e, "log") ? 2 : 1; } return m; }   // 0 off, 1 on, 2 log only
static int g_wlog = 120;
static uintptr_t g_open_base = 0; static int g_gate = 0;
static std::unordered_set<uintptr_t> g_types;                // missile equipment types (variant+0x3e0) seen in the stockpile copy
static std::unordered_map<uintptr_t, int> g_arch;            // archetype (type+0x4f8) -> family number
static int base_kind_(uintptr_t base) { int k = -1; if (base && rd(base + 0x7c, &k, 4)) return k; return -1; }
static int family_of_variant(uintptr_t v) {   // same naming rule as phase17 family_of: archetype name at archetype+0x10
    uintptr_t T = 0, A = 0; if (!rd(v + 0x3e0, &T, 8) || !T) return 7; rd(T + 0x4f8, &A, 8); uintptr_t X = A ? A : T; uint8_t f[24]; if (!rd(X + 0x10, f, 24)) return 7; char buf[96] = {0};
    if (f[0] & 1) { uintptr_t d = 0; memcpy(&d, f + 16, 8); if (!d || !rd(d, buf, 90)) return 7; } else { memcpy(buf, f + 1, 22); }
    for (char *p = buf; *p; ++p) { if (*p >= 'A' && *p <= 'Z') *p += 32; if ((unsigned char)*p < 32) return 7; } std::string n = buf;
    if (n.find("sam") != std::string::npos) return 6; if (n.find("hypersonic") != std::string::npos) return 2; if (n.find("nuclear_ballistic") != std::string::npos || n.find("nuclear ballistic") != std::string::npos) return 4;
    if (n.find("nuclear") != std::string::npos) return 5; if (n.find("ballistic") != std::string::npos) return 3; if (n.find("guided") != std::string::npos) return 1; return 7;
}
static bool is_missile_variant(uintptr_t v) { uint64_t m = 0; return v && rd(v + 0x3f8, &m, 8) && (m & kMissileMask); }
static void learn_types(uintptr_t stock) {   // stock = equipment map {+0x20 data, +0x2c count}, entries {variant*, amount}
    uintptr_t data = 0; int n = 0; if (!rd(stock + 0x20, &data, 8) || !rd(stock + 0x2c, &n, 4) || !data || n < 1 || n > 6000) return;
    for (int i = 0; i < n; i++) { uintptr_t v = 0; if (!rd(data + 16 * (uintptr_t)i, &v, 8) || !is_missile_variant(v)) continue; uintptr_t T = 0, A = 0; rd(v + 0x3e0, &T, 8); if (!T) continue; rd(T + 0x4f8, &A, 8);
        if (g_types.insert(T).second && g_wlog > 0) { g_wlog--; mk_log("P29 missile type %p archetype %p family %d", (void *)T, (void *)A, family_of_variant(v)); } if (A) g_arch[A] = family_of_variant(v); }
}
static void learn_variant(uintptr_t v) {   // a variant of an existing wing: its type must pass the gates even when the stockpile holds none (Brazil: no missiles in stock)
    if (!is_missile_variant(v)) return; uintptr_t T = 0, A = 0; rd(v + 0x3e0, &T, 8); if (!T) return; rd(T + 0x4f8, &A, 8); if (g_types.insert(T).second) mk_log("P29 missile type %p learned from a wing (archetype %p family %d)", (void *)T, (void *)A, family_of_variant(v)); if (A) g_arch[A] = family_of_variant(v);
}
// type+0x420 = 1 while a window function runs
struct Gate {
    std::vector<std::pair<uintptr_t, uint8_t>> saved;
    bool on;
    explicit Gate(bool enable = true) : on(enable) { if (!on) return; g_gate++; if (ww_mode() != 1) return; for (uintptr_t T : g_types) { uint8_t old = 0; if (!rd(T + 0x420, &old, 1)) continue; saved.push_back({T, old}); *(uint8_t *)(T + 0x420) = 1; } }
    ~Gate() { if (!on) return; for (auto &p : saved) *(uint8_t *)(p.first + 0x420) = p.second; g_gate--; }
};

// ---- existing wings of the launcher ship in the right list (see note 5)
struct ExWing { uintptr_t wp; std::vector<std::pair<uintptr_t, int>> items; bool kept; };
static std::unordered_map<uintptr_t, uintptr_t> g_wb;   // every window the engine opened (it may open two at once) -> its base
static std::vector<ExWing> g_ex; static uintptr_t g_ex_win = 0, g_ex_base = 0; static uintptr_t g_win = 0, g_base = 0;
typedef std::vector<std::pair<uintptr_t, int>> Sig;
static Sig sig_of_entry(uintptr_t entry) {
    Sig s; uintptr_t data = 0; int n = 0; if (!rd(entry + 0x20, &data, 8) || !rd(entry + 0x2c, &n, 4) || !data || n < 1 || n > 64) return s;
    for (int i = 0; i < n; i++) { uintptr_t v = 0; int64_t am = 0; if (!rd(data + 16 * (uintptr_t)i, &v, 8) || !rd(data + 16 * (uintptr_t)i + 8, &am, 8) || am <= 0) continue; s.push_back({v, (int)((am + 50000) / 100000)}); }
    std::sort(s.begin(), s.end()); return s;
}
static void fill_existing(uintptr_t win, uintptr_t base) {
    g_ex.clear(); g_ex_win = 0; g_ex_base = 0; if (ww_mode() != 1 || base_kind_(base) != 1) return;
    std::vector<mag::Wing> w; mag::base_wings(base, w, false); if (w.empty()) { mk_log("P29 existing wings: none"); return; }
    for (auto &x : w) { if (!x.equip) continue; ExWing *e = nullptr; for (auto &g : g_ex) if (g.wp == x.wp) { e = &g; break; } if (!e) { g_ex.push_back({x.wp, {}, false}); e = &g_ex.back(); } e->items.push_back({x.equip, x.count}); }
    for (auto &g : g_ex) { std::sort(g.items.begin(), g.items.end()); for (auto &it : g.items) learn_variant(it.first);
        int wc = 0; if (g.items.size() == 1 && rd(g.wp + 0x74, &wc, 4) && wc > 0 && wc != g.items[0].second) { mk_log("P29 existing wing %p: wing count %d replaces equipment map amount %d (the header and the row use the wing count)", (void *)g.wp, wc, g.items[0].second); g.items[0].second = wc; } }
    for (auto &g : g_ex) { std::string t; for (auto &it : g.items) { char b[80]; snprintf(b, sizeof b, " [%p x%d]", (void *)it.first, it.second); t += b; } mk_log("P29 existing wing %p:%s", (void *)g.wp, t.c_str()); }
    uintptr_t sl = mk_slide(); typedef void (*pool_ctor_t)(void *); typedef void (*pool_add_t)(void *, uintptr_t, long); typedef void (*entry_t)(void *, void *, uint8_t, long, long, long); typedef uintptr_t (*push_t)(uintptr_t, void *);
    uint8_t flag = 0; rd(win + 0xddd, &flag, 1); int added = 0;
    for (auto &g : g_ex) {
        alignas(16) unsigned char pool[0x80]; alignas(16) unsigned char ent[0x60]; memset(pool, 0, sizeof pool); memset(ent, 0, sizeof ent);
        ((pool_ctor_t)(uintptr_t)(0x1011df0f0 + sl))(pool); for (auto &it : g.items) ((pool_add_t)(uintptr_t)(0x1011e1e90 + sl))(pool, it.first, (long)it.second * 100000L);
        ((entry_t)(uintptr_t)(0x101c22b60 + sl))(ent, pool, flag, 0, 0, 0); ((push_t)(uintptr_t)(0x101c304f0 + sl))(win + 0xd60, ent); added++;   // the temporary pool and entry arrays are not freed (small)
    }
    g_ex_win = win; g_ex_base = base; int nr = 0; rd(win + 0xd6c, &nr, 4);
    mk_log("P29 existing wings %zu appended %d, right entries now %d", g_ex.size(), added, nr);
    typedef void (*card_t)(uintptr_t, uintptr_t, uintptr_t); typedef void (*upd_t)(uintptr_t); uintptr_t rc = 0; rd(win + 0xe50, &rc, 8);
    if (rc) ((card_t)(uintptr_t)(0x101c29f00 + sl))(rc, win + 0xd60, base);   // right cards (hook ww_cardr opens the gates)
    ((upd_t)(uintptr_t)(0x101c2ca40 + sl))(win);
}

// ---- helpers for the capacity check and the card buttons
typedef uintptr_t (*find_fn)(uintptr_t self, const char *name, int len, int flag);
typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void (*add_listener_fn)(uintptr_t self, uintptr_t sig);
static uintptr_t vfn_(uintptr_t obj, int off) { uintptr_t vt = 0, f = 0; if (!rd(obj, &vt, 8) || !vt || !rd(vt + off, &f, 8)) return 0; return f; }
static void shown_(uintptr_t el, bool show) { uint8_t fl = 0; if (!el || (el & 7) || !rd(el + 0x65, &fl, 1)) return; if (show) { *(uint8_t *)(el + 0x65) = fl & 0xef; uintptr_t f = vfn_(el, 0x78); if (f) ((void (*)(uintptr_t))f)(el); } else { uintptr_t f = vfn_(el, 0x80); if (f) ((void (*)(uintptr_t))f)(el); *(uint8_t *)(el + 0x65) = fl | 0x10; } }
static uintptr_t find_in(uintptr_t cont, int vfn_off, const char *name) {   // the engine lookup returns a shared fallback object for a missing name (seen with the gui file absent: same pointer for different names): compare with the answer for an impossible name
    uintptr_t f = vfn_(cont, vfn_off); if (!f) return 0; uintptr_t r = ((find_fn)f)(cont, name, (int)strlen(name), 1); if (!r || (r & 7)) return 0;
    static const char kNone[] = "mk__no_such_widget__"; uintptr_t miss = ((find_fn)f)(cont, kNone, (int)strlen(kNone), 1); if (miss && r == miss) return 0; return r;
}
static uintptr_t bind_btn(uintptr_t btn, uintptr_t owner, uintptr_t handler) {
    uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!rd(btn + 0x70, &vt70, 8) || !vt70 || !rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig); return btn;
}
static int right_count(uintptr_t win) { int n = 0; rd(win + 0xd6c, &n, 4); return n; }
static long right_sum(uintptr_t win) {   // missiles in the right list (one right entry = one wing; its map {+0x20 data, +0x2c count}, entries {variant*, amount x1e5})
    uintptr_t arr = 0; int n = right_count(win); long sum = 0; if (!rd(win + 0xd60, &arr, 8) || !arr || n < 0 || n > 4096) return 0;
    for (int i = 0; i < n; i++) { uintptr_t data = 0; int ec = 0; uintptr_t e = arr + 0x50 * (uintptr_t)i; if (!rd(e + 0x20, &data, 8) || !rd(e + 0x2c, &ec, 4) || !data || ec < 1 || ec > 64) continue; for (int k = 0; k < ec; k++) { int64_t am = 0; if (rd(data + 16 * (uintptr_t)k + 8, &am, 8) && am > 0) sum += (long)((am + 50000) / 100000); } }
    return sum;
}
static int capacity_of(uintptr_t base) { int c = 0; if (!base || !rd(base + 0x78, &c, 4) || c < 1 || c > 100000) return 0; return c; }
static void rebuild_lists(uintptr_t win, uintptr_t base) {
    typedef void (*card_t)(uintptr_t, uintptr_t, uintptr_t); typedef void (*upd_t)(uintptr_t); uintptr_t sl = mk_slide(), lc = 0, rc = 0; rd(win + 0xe48, &lc, 8); rd(win + 0xe50, &rc, 8);
    if (lc) ((card_t)(uintptr_t)(0x101c29c90 + sl))(lc, win + 0xd20, base); if (rc) ((card_t)(uintptr_t)(0x101c29f00 + sl))(rc, win + 0xd60, base); ((upd_t)(uintptr_t)(0x101c2ca40 + sl))(win);
}
static void undo_last_entry(uintptr_t win, uintptr_t base) {   // the last right entry goes back to the left map; both card lists are rebuilt
    typedef void (*add_t)(uintptr_t, uintptr_t, long); int n = right_count(win); if (n < 1) return; uintptr_t arr = 0; rd(win + 0xd60, &arr, 8); uintptr_t e = arr + 0x50 * (uintptr_t)(n - 1); uintptr_t data = 0; int ec = 0;
    if (rd(e + 0x20, &data, 8) && rd(e + 0x2c, &ec, 4) && data && ec > 0 && ec <= 64) for (int k = 0; k < ec; k++) { uintptr_t v = 0; int64_t am = 0; if (rd(data + 16 * (uintptr_t)k, &v, 8) && rd(data + 16 * (uintptr_t)k + 8, &am, 8) && am > 0 && v) ((add_t)(uintptr_t)(0x1011e1e90 + mk_slide()))(win + 0xd20, v, (long)am); }
    *(int *)(win + 0xd6c) = n - 1; rebuild_lists(win, base);
}
static uintptr_t find_left_card(uintptr_t win, uintptr_t variant) {   // active left cards: builder window+0xe48, list at builder+0x28 {array, ..., count at +0xc}, card+0x30 = variant
    uintptr_t b = 0, arr = 0; int n = 0; if (!rd(win + 0xe48, &b, 8) || !b || !rd(b + 0x28, &arr, 8) || !rd(b + 0x28 + 0xc, &n, 4) || !arr || n < 1 || n > 4096) return 0;
    for (int i = 0; i < n; i++) { uintptr_t c = 0, v = 0; if (rd(arr + 8 * (uintptr_t)i, &c, 8) && c && rd(c + 0x30, &v, 8) && v == variant) return c; } return 0;
}
static uintptr_t card_window(uintptr_t card) { uintptr_t w = 0; if (!card || (card & 7) || !rd(card + 0x28, &w, 8) || !w || (w & 7)) return 0; return g_wb.count(w) ? w : 0; }   // card+0x28 = the window (FUN_101c29da0 stores *builder there)
static void qty_click(uintptr_t entry, int want) {
    uintptr_t win = card_window(entry); if (!win || ww_mode() != 1) { mk_log("P29 quantity click ignored: card %p window %p", (void *)entry, (void *)win); return; } uintptr_t variant = 0; if (!rd(entry + 0x30, &variant, 8) || !variant) return;
    { uint32_t bk[2] = {0, 0}; rd(win + 0xd88, bk, 8); if (!bk[0] && !bk[1]) { mk_log("P29 quantity click ignored: window %p has no base key", (void *)win); return; } mk_log("P29 quantity click: card %p window %p variant %p side %d want %d", (void *)entry, (void *)win, (void *)variant, ({ int sd = -1; rd(entry + 0x40, &sd, 4); sd; }), want); }
    typedef void (*move_t)(uintptr_t, uintptr_t); move_t mv = (move_t)(uintptr_t)(0x101c2efa0 + mk_slide()); int moved = 0, guard = want > 0 ? want : 400;
    for (int i = 0; i < guard; i++) {
        uintptr_t c = (i == 0) ? entry : find_left_card(win, variant); if (!c) break; int n0 = right_count(win); mv(win, c); if (right_count(win) <= n0) break; moved++;
    }
    mk_log("P29 quantity click: wanted %d wings, moved %d (right entries %d, missiles %ld, capacity %d)", want, moved, right_count(win), right_sum(win), capacity_of(g_wb[win]));
}
static void qty_x5(uintptr_t e) { qty_click(e, 5); }
static void qty_x10(uintptr_t e) { qty_click(e, 10); }
static void qty_xall(uintptr_t e) { qty_click(e, 0); }
static std::unordered_map<uintptr_t, uintptr_t> g_bound;   // button -> window; entries of a window are dropped when it opens again   // buttons already bound; cleared when a window opens (freed buttons may be reused at the same address)
static void decorate_left_cards(uintptr_t win) {   // bind and show/hide the three quantity buttons of every active left card
    auto &bound = g_bound; uintptr_t b = 0, arr = 0; int n = 0; if (!rd(win + 0xe48, &b, 8) || !b || !rd(b + 0x28, &arr, 8) || !rd(b + 0x28 + 0xc, &n, 4) || !arr || n < 1 || n > 4096) return;
    struct B { const char *name; uintptr_t h; } T[3] = {{"mk_x5", (uintptr_t)qty_x5}, {"mk_x10", (uintptr_t)qty_x10}, {"mk_xall", (uintptr_t)qty_xall}};
    for (int i = 0; i < n; i++) { uintptr_t c = 0, cont = 0, v = 0; if (!rd(arr + 8 * (uintptr_t)i, &c, 8) || !c || !rd(c + 0x10, &cont, 8) || !cont) continue; rd(c + 0x30, &v, 8); bool show = v && is_missile_variant(v);
        for (auto &t : T) { uintptr_t btn = find_in(cont, 0x88, t.name); if (!btn) { static int lg = 6; if (lg > 0) { lg--; mk_log("P29 card button %s not found (card %p)", t.name, (void *)c); } continue; }
            { auto it = bound.find(btn); if (it == bound.end() || it->second != win) { bound[btn] = win; bind_btn(btn, c, t.h); } } shown_(btn, show); } }
}

// ---- family filter bars (both lists), totals, capacity rule (owner 2026-11-27)
struct Bars { int lf = 0, rf = 0; };
static std::unordered_map<uintptr_t, Bars> g_bars;
static std::unordered_map<uintptr_t, uintptr_t> g_barbound;   // widget -> window it was bound for
static bool launcher_win(uintptr_t win, uintptr_t *base_out = nullptr) { auto it = g_wb.find(win); if (it == g_wb.end() || ww_mode() != 1 || base_kind_(it->second) != 1) return false; if (base_out) *base_out = it->second; return true; }
static uintptr_t builder_window(uintptr_t builder) {   // card+0x28 holds *builder (the window); an older reading was **builder: accept both
    uintptr_t w1 = 0, w2 = 0, pp = 0; if (!builder || (builder & 7)) return 0; if (rd(builder, &w1, 8) && w1 && g_wb.count(w1)) return w1;
    if (w1 && !(w1 & 7) && rd(w1, &w2, 8) && w2 && g_wb.count(w2)) return w2; (void)pp; return 0;
}
static bool gate_wanted(uintptr_t bw) { if (bw) return launcher_win(bw); return g_open_base ? base_kind_(g_open_base) == 1 : launcher_win(g_win); }   // unknown window: the one being opened, else the last opened
static int entry_family(uintptr_t entry) {   // family of the first missile of a right entry (0 = none)
    uintptr_t data = 0; int n = 0; if (!rd(entry + 0x20, &data, 8) || !rd(entry + 0x2c, &n, 4) || !data || n < 1 || n > 64) return 0;
    for (int i = 0; i < n; i++) { uintptr_t v = 0; int64_t am = 0; if (rd(data + 16 * (uintptr_t)i, &v, 8) && rd(data + 16 * (uintptr_t)i + 8, &am, 8) && am > 0 && v && is_missile_variant(v)) return family_of_variant(v); }
    return 0;
}
static void set_int_text(uintptr_t tb, int n) { if (!tb || (tb & 7)) return; ((void (*)(uintptr_t, int))(uintptr_t)(0x102962510 + mk_slide()))(tb, n); }
static void apply_bars(uintptr_t win);
template <int S, int F> static void bar_click(uintptr_t win) {
    uintptr_t base = 0; if (!launcher_win(win, &base)) return; Bars &b = g_bars[win]; int &cur = S ? b.rf : b.lf; cur = (cur == F) ? 0 : F;
    static int lg = 12; if (lg > 0) { lg--; mk_log("P29 filter bar click: window %p side %d family %d -> filter %d", (void *)win, S, F, cur); }
    rebuild_lists(win, base); apply_bars(win);
}
#define BC(S, F) (uintptr_t) & bar_click<S, F>
static const uintptr_t kBarH[2][7] = {{BC(0, 1), BC(0, 2), BC(0, 3), BC(0, 4), BC(0, 5), BC(0, 6), BC(0, 7)}, {BC(1, 1), BC(1, 2), BC(1, 3), BC(1, 4), BC(1, 5), BC(1, 6), BC(1, 7)}};
static void bars_visibility(uintptr_t win, bool launcher) {   // launcher windows: my two bars and totals; other windows: the vanilla look
    uintptr_t cont = 0; if (!rd(win + 0x490, &cont, 8) || !cont) return;
    uintptr_t lb = find_in(cont, 0x1f8, "mk_left_bar"), rb = find_in(cont, 0x1f8, "mk_right_bar"), pf = find_in(cont, 0x1f8, "plane_filters"), wi = find_in(cont, 0xa8, "mk_wings_icon"), si = find_in(cont, 0xa8, "mk_stock_icon"), it_ = find_in(cont, 0x98, "mk_inwings_text");
    // hiding a container does not hide its children in this engine: every icon and text of the two bars is hidden / shown one by one (the highlight icons are driven by the filter state)
    for (int sd = 0; sd < 2; sd++) { uintptr_t bar = sd ? rb : lb; if (!bar) continue; const char c = sd ? 'r' : 'l';
        for (int f2 = 1; f2 <= 7; f2++) { char nb[24], nh[24], nt[24], ni[24]; snprintf(nb, sizeof nb, "mk_%cb%d", c, f2); snprintf(nh, sizeof nh, "mk_%ch%d", c, f2); snprintf(nt, sizeof nt, "mk_%ct%d", c, f2); snprintf(ni, sizeof ni, "mk_%ci%d", c, f2);
            uintptr_t e1 = find_in(bar, 0xa8, nb), e2 = find_in(bar, 0xa8, nh), e3 = find_in(bar, 0x98, nt), e4 = find_in(bar, 0xa8, ni);
            if (e1) shown_(e1, launcher); if (e3) shown_(e3, launcher); if (e4) shown_(e4, launcher); if (e2 && !launcher) shown_(e2, false); } }
    if (lb) shown_(lb, launcher); if (rb) shown_(rb, launcher); if (wi) shown_(wi, launcher); if (si) shown_(si, launcher); if (it_) shown_(it_, launcher); if (launcher && pf) shown_(pf, false);
    { static const char *hn[] = {"reinforce_preferences", "prio_container", "reinforcement_preferences_position"}; for (auto n : hn) if (launcher) { uintptr_t h = find_in(cont, 0x1f8, n); if (h) shown_(h, false); }
      static const char *bn[] = {"reinforce_1", "reinforce_2", "reinforce_3", "reinforce_4"}; for (auto n : bn) if (launcher) { uintptr_t h = find_in(cont, 0x88, n); if (h) shown_(h, false); } }
    if (launcher) { uintptr_t w = 0, arr = 0; int cn = 0; if (rd(win + 0xde0, &w, 8) && w && rd(w, &arr, 8) && rd(w + 0xc, &cn, 4) && arr && cn > 0 && cn <= 8) for (int i = 0; i < cn; i++) { uintptr_t el = 0; if (rd(arr + 8 * (uintptr_t)i, &el, 8) && el) shown_(el, false); } }   // the four priority buttons (FUN_101bed780 walks this array)
    if (launcher) { uintptr_t e = 0; if (rd(win + 0xdb8, &e, 8)) shown_(e, false); if (rd(win + 0xda8, &e, 8)) shown_(e, false); if (rd(win + 0xdf0, &e, 8)) shown_(e, false); }
    static int lg = 40; if (lg > 0) { lg--; uint8_t fl = 0, fr = 0, fw = 0; if (lb) rd(lb + 0x65, &fl, 1); if (rb) rd(rb + 0x65, &fr, 1); if (wi) rd(wi + 0x65, &fw, 1); mk_log("P29 bars: window %p launcher %d left bar %p (flags %02x) right bar %p (flags %02x) plane_filters %p wings icon %p (flags %02x) stock icon %p", (void *)win, launcher, (void *)lb, fl, (void *)rb, fr, (void *)pf, (void *)wi, fw, (void *)si); }
}
static void apply_bars(uintptr_t win) {
    uintptr_t base = 0; if (!launcher_win(win, &base)) return; uintptr_t cont = 0; if (!rd(win + 0x490, &cont, 8) || !cont) return;
    bars_visibility(win, true);
    int types[8] = {0}; long miss[8] = {0}, stock = 0; uintptr_t data = 0; int n = 0;
    if (rd(win + 0xd20 + 0x20, &data, 8) && rd(win + 0xd20 + 0x2c, &n, 4) && data && n > 0 && n < 6000) for (int i = 0; i < n; i++) { uintptr_t v = 0; int64_t am = 0; if (!rd(data + 16 * (uintptr_t)i, &v, 8) || !rd(data + 16 * (uintptr_t)i + 8, &am, 8) || am < 99999 || !v || !is_missile_variant(v)) continue; types[family_of_variant(v)]++; stock += (long)(am / 100000); }
    uintptr_t arr = 0; int rn = right_count(win);
    if (rd(win + 0xd60, &arr, 8) && arr && rn > 0 && rn < 4096) for (int i = 0; i < rn; i++) { uintptr_t e = arr + 0x50 * (uintptr_t)i, d2 = 0; int ec = 0; if (!rd(e + 0x20, &d2, 8) || !rd(e + 0x2c, &ec, 4) || !d2 || ec < 1 || ec > 64) continue; int fam = entry_family(e); if (fam < 1) continue;
        for (int k = 0; k < ec; k++) { int64_t am = 0; if (rd(d2 + 16 * (uintptr_t)k + 8, &am, 8) && am > 0) miss[fam] += (long)((am + 50000) / 100000); } }
    Bars &bs = g_bars[win]; uintptr_t bar[2] = {find_in(cont, 0x1f8, "mk_left_bar"), find_in(cont, 0x1f8, "mk_right_bar")};
    for (int s = 0; s < 2; s++) { if (!bar[s]) continue;
        for (int f = 1; f <= 7; f++) { char nb[24], nt[24], nh[24]; const char c = s ? 'r' : 'l'; snprintf(nb, sizeof nb, "mk_%cb%d", c, f); snprintf(nt, sizeof nt, "mk_%ct%d", c, f); snprintf(nh, sizeof nh, "mk_%ch%d", c, f);
            uintptr_t bg = find_in(bar[s], 0xa8, nb), tx = find_in(bar[s], 0x98, nt), hl = find_in(bar[s], 0xa8, nh); if (!bg) { static int lg = 4; if (lg > 0) { lg--; mk_log("P29 bar button %s not found", nb); } continue; }
            auto it = g_barbound.find(bg); if (it == g_barbound.end() || it->second != win) { g_barbound[bg] = win; bind_btn(bg, win, kBarH[s][f - 1]); }
            set_int_text(tx, s ? (int)miss[f] : types[f]); if (hl) shown_(hl, (s ? bs.rf : bs.lf) == f); } }
    { long rs = right_sum(win); int rw = right_count(win); uintptr_t tb = find_in(cont, 0x98, "mk_inwings_text"); if (tb) { std::string t; t += '\x11'; t += 'W'; t += std::to_string(rs) + (rs == 1 ? " missile in " : " missiles in ") + std::to_string(rw) + (rw == 1 ? " wing" : " wings"); t += '\x11'; t += '!'; ((void (*)(uintptr_t, std::string *))(uintptr_t)(0x1029624a0 + mk_slide()))(tb, &t); } }
    uintptr_t t = 0; if (rd(win + 0xdb0, &t, 8)) set_int_text(t, (int)stock);   // second counter = missiles left in the stockpile (the first one, +0xdc0, is the engine's total of the right list)
}
// capacity of a launcher base: free = base+0x78 - D * wings + sum(wing size), the engine's own header value (FUN_101bffa80); D = DAT_103728588 (ship) / DAT_10371efd8 (land). A wing of 4 guided missiles costs nothing, an ICBM wing (1 missile) costs D-1.
static int wing_size_of(uintptr_t base, uintptr_t variant) {   // FUN_1009f7570 as the card click calls it
    uintptr_t sl = mk_slide(); int tag = mk::player_country(); typedef void *(*cf)(const int *); void *cp = ((cf)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return 0;
    uint64_t u10 = ((uint64_t (*)(void *))(uintptr_t)(0x1012553d0 + sl))(cp); int kind = 0; uintptr_t prov = 1; rd(base + 0x68, &prov, 8);
    if (prov == 0) { uint32_t key[2] = {0, 0}; rd(base + 0x60, key, 8); uintptr_t ship = (key[0] || key[1]) ? (uintptr_t)((void *(*)(const void *))(uintptr_t)(0x10280ef30 + sl))(key) : 0; char c = ((char (*)(uintptr_t))(uintptr_t)(0x1009d8cd0 + sl))(ship); kind = 3; if (!c) { uint8_t b = ((uint8_t (*)(uintptr_t))(uintptr_t)(0x1009de460 + sl))(ship); kind = b + 1; } }
    return ((int (*)(uint64_t, uintptr_t, int))(uintptr_t)(0x1009f7570 + sl))(u10, variant, kind);
}
static long free_capacity(uintptr_t win, uintptr_t base, int *cost_last) {
    int D = 0; uintptr_t prov = 1; rd(base + 0x68, &prov, 8); rd((uintptr_t)((prov == 0 ? 0x103728588ULL : 0x10371efd8ULL) + mk_slide()), &D, 4); long free_ = capacity_of(base); int n = right_count(win); uintptr_t arr = 0; if (!rd(win + 0xd60, &arr, 8) || !arr || n < 0 || n > 4096) return free_;
    for (int i = 0; i < n; i++) { uintptr_t e = arr + 0x50 * (uintptr_t)i, data = 0; int ec = 0; if (!rd(e + 0x20, &data, 8) || !rd(e + 0x2c, &ec, 4) || !data || ec < 1 || ec > 64) continue; uintptr_t v = 0;
        for (int k = 0; k < ec; k++) { uintptr_t x = 0; int64_t am = 0; if (rd(data + 16 * (uintptr_t)k, &x, 8) && rd(data + 16 * (uintptr_t)k + 8, &am, 8) && am > 0 && x) { v = x; break; } } if (!v) continue;
        int cost = D - wing_size_of(base, v); free_ -= cost; if (cost_last && i == n - 1) *cost_last = cost; }
    return free_;
}
static std::vector<unsigned char> g_fbuf[4]; static int g_fbuf_i = 0;   // filtered copies handed to the card builders (kept alive: a right card remembers its entry)
static bool post_delete(uintptr_t wing) {
    uintptr_t sl = mk_slide(); typedef void (*dctor_t)(void *, const int *, uintptr_t); typedef uintptr_t (*get_q_t)(uintptr_t); typedef uint64_t (*post_t)(uintptr_t, void *, int); typedef uint64_t (*valid_t)(void *);
    uint64_t qobj = 0; rd(0x10372be88 + sl, &qobj, 8); uint64_t vt = 0, getq = 0; if (!qobj || !rd(qobj, &vt, 8) || !rd(vt + 0x90, &getq, 8) || !getq) return false;
    uintptr_t queue = ((get_q_t)getq)(qobj); if (!queue) return false; int tag = mk::player_country();
    void *cmd = ::operator new(0x48); memset(cmd, 0, 0x48); ((dctor_t)(uintptr_t)(0x100a27030 + sl))(cmd, &tag, wing);
    bool ok = (((valid_t)(uintptr_t)(0x100a27850 + sl))(cmd) & 0xff) != 0; mk_log("P29 delete wing %p: IsValid %d", (void *)wing, ok);
    if (!ok) return false; return (((post_t)(uintptr_t)(0x10284d480 + sl))(queue, cmd, 0) & 0xff) != 0;
}
extern "C" {
// ---- window open: remember the base so the stockpile copy knows it
MK_ORIG(ww_open, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_open, uintptr_t, (uintptr_t win, uintptr_t base, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() == 0) return mkhook_orig_ww_open(win, base, c, d, e, f);
    g_win = win; g_base = base; g_wb[win] = base; for (auto it = g_bound.begin(); it != g_bound.end();) { if (it->second == win) it = g_bound.erase(it); else ++it; } uintptr_t prev = g_open_base; g_open_base = base; int kind = base_kind_(base); uint64_t mask = 0; rd(base + 0x88, &mask, 8);
    mk_log("P29 window open: window %p base %p kind %d mask88 %llx types known %zu", (void *)win, (void *)base, kind, (unsigned long long)mask, g_types.size());
    g_bars.erase(win); uintptr_t r = mkhook_orig_ww_open(win, base, c, d, e, f); g_open_base = prev; fill_existing(win, base); { bool lw = ww_mode() == 1 && base_kind_(base) == 1; bars_visibility(win, lw); if (lw) apply_bars(win); }
    int nl = 0, nr = 0; rd(win + 0xd4c, &nl, 4); rd(win + 0xd6c, &nr, 4); mk_log("P29 window opened: stock entries in window %d, right entries %d, types known %zu", nl, nr, g_types.size());
    return r;
}
// ---- stockpile copy (map, source stock, base type mask)
MK_ORIG(ww_copy, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_copy, uintptr_t, (uintptr_t map, uintptr_t stock, uintptr_t mask, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() == 0 || !g_open_base) return mkhook_orig_ww_copy(map, stock, mask, d, e, f);
    if (stock) learn_types(stock);
    uintptr_t m2 = mask; if (ww_mode() == 1 && base_kind_(g_open_base) == 1 && !(mask & kMissileMask)) m2 = mask | kMissileMask;
    if (g_wlog > 0) { g_wlog--; mk_log("P29 stock copy: base mask %llx -> %llx (launcher %d)", (unsigned long long)mask, (unsigned long long)m2, base_kind_(g_open_base) == 1); }
    return mkhook_orig_ww_copy(map, stock, m2, d, e, f);
}
// ---- the three card builders: gates open while they run
MK_ORIG(ww_filter, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_filter, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { if (ww_mode() == 0) return mkhook_orig_ww_filter(a, b, c, d, e, f); Gate g(gate_wanted(g_wb.count(a) ? a : 0)); return mkhook_orig_ww_filter(a, b, c, d, e, f); }
MK_ORIG(ww_cardl, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_cardl, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() == 0) return mkhook_orig_ww_cardl(a, b, c, d, e, f);
    uintptr_t bw = builder_window(a); int lf = 0; if (bw && launcher_win(bw)) { auto it = g_bars.find(bw); if (it != g_bars.end()) lf = it->second.lf; }
    uintptr_t r; { Gate g(gate_wanted(bw)); unsigned char fake[0x40]; std::vector<uint64_t> keep; uintptr_t arg = b;
        if (lf > 0) { uintptr_t data = 0; int n = 0; if (rd(b + 0x20, &data, 8) && rd(b + 0x2c, &n, 4) && data && n > 0 && n < 6000) { for (int i = 0; i < n; i++) { uint64_t ent[2]; if (rd(data + 16 * (uintptr_t)i, ent, 16) && ent[0] && is_missile_variant(ent[0]) && family_of_variant(ent[0]) == lf) { keep.push_back(ent[0]); keep.push_back(ent[1]); } }
                memset(fake, 0, sizeof fake); *(uintptr_t *)(fake + 0x20) = (uintptr_t)keep.data(); *(int *)(fake + 0x2c) = (int)(keep.size() / 2); arg = (uintptr_t)fake; } }
        r = mkhook_orig_ww_cardl(a, arg, c, d, e, f); }
    if (bw) decorate_left_cards(bw); else if (g_win) decorate_left_cards(g_win); return r; }
MK_ORIG(ww_cardr, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_cardr, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() == 0) return mkhook_orig_ww_cardr(a, b, c, d, e, f);
    uintptr_t bw = builder_window(a); int rf = 0; if (bw && launcher_win(bw)) { auto it = g_bars.find(bw); if (it != g_bars.end()) rf = it->second.rf; }
    uintptr_t arg = b; if (rf > 0 && b == bw + 0xd60) { uintptr_t data = 0; int n = right_count(bw); if (rd(b, &data, 8) && data && n > 0 && n < 4096) {
            std::vector<unsigned char> &buf = g_fbuf[g_fbuf_i]; g_fbuf_i = (g_fbuf_i + 1) % 4; buf.assign(0x20 + 0x50 * (size_t)n, 0); int kept = 0;
            for (int i = 0; i < n; i++) { uintptr_t ent = data + 0x50 * (uintptr_t)i; if (entry_family(ent) == rf) { if (rd(ent, buf.data() + 0x20 + 0x50 * (size_t)kept, 0x50)) kept++; } }
            unsigned char hdr[0x20]; memset(hdr, 0, sizeof hdr); if (rd(b, hdr, 0x20)) { memcpy(buf.data(), hdr, 0x20); *(uintptr_t *)buf.data() = (uintptr_t)(buf.data() + 0x20); *(int *)(buf.data() + 0xc) = kept; arg = (uintptr_t)buf.data(); } } }
    Gate g(gate_wanted(bw)); return mkhook_orig_ww_cardr(a, arg, c, d, e, f);
}
// ---- display mask test of an equipment type
MK_ORIG(ww_disp, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_disp, uintptr_t, (uintptr_t T, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ww_disp(T, b, c, d, e, f); if (!g_gate || ww_mode() == 0 || !g_types.count(T)) return r;
    if (g_wlog > 0 && !(r & 0xff)) { g_wlog--; mk_log("P29 display test of missile type %p was false", (void *)T); }
    return ww_mode() == 1 ? 1 : r;
}
// ---- category index of an archetype (negative = the engine skips the entry)
MK_ORIG(ww_catidx, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_catidx, uintptr_t, (uintptr_t A, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ww_catidx(A, b, c, d, e, f); if (!g_gate || ww_mode() == 0) return r; auto it = g_arch.find(A); if (it == g_arch.end()) return r;
    int idx = (int)r; static int lg = 40; if (lg > 0) { lg--; mk_log("P29 category index of missile archetype %p = %d (family %d)", (void *)A, idx, it->second); }
    if (idx < 0 && ww_mode() == 1) return (uintptr_t)(uint32_t)it->second; return r;
}
// ---- manpower of one right-list entry (Ok needs a sum > 0)
MK_ORIG(ww_manp, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_manp, uintptr_t, (uintptr_t entry, uintptr_t mod, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ww_manp(entry, mod, c, d, e, f); if (ww_mode() == 0 || (int)r > 0 || !entry) return r;
    uintptr_t data = 0; int n = 0; if (!rd(entry + 0x20, &data, 8) || !rd(entry + 0x2c, &n, 4) || !data || n < 1 || n > 64) return r;
    bool all = true, any = false; for (int i = 0; i < n; i++) { uintptr_t v = 0; int64_t am = 0; if (!rd(data + 16 * (uintptr_t)i, &v, 8) || !rd(data + 16 * (uintptr_t)i + 8, &am, 8)) { all = false; break; } if (am <= 0) continue; any = true; if (!is_missile_variant(v)) { all = false; break; } }
    if (!all || !any) return r;
    if (g_wlog > 0) { g_wlog--; mk_log("P29 manpower of a missile-only wing entry was %d -> 1", (int)r); }
    return ww_mode() == 1 ? 1 : r;
}
// ---- Ok: keep the existing wings that are still on the right, delete the others, let the engine create the rest
MK_ORIG(ww_ok, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_ok, uintptr_t, (uintptr_t win, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() != 1 || win != g_ex_win || g_ex.empty()) return mkhook_orig_ww_ok(win, b, c, d, e, f);
    uintptr_t arr = 0; int n = 0; rd(win + 0xd60, &arr, 8); rd(win + 0xd6c, &n, 4); if (!arr || n < 0 || n > 4096) return mkhook_orig_ww_ok(win, b, c, d, e, f);
    std::vector<Sig> sigs; for (int i = 0; i < n; i++) sigs.push_back(sig_of_entry(arr + 0x50 * (uintptr_t)i)); std::vector<char> keep(n, 0);
    for (auto &g : g_ex) { g.kept = false; for (int i = 0; i < n; i++) if (!keep[i] && sigs[i] == g.items) { keep[i] = 1; g.kept = true; break; } }
    int w = 0; for (int i = 0; i < n; i++) if (!keep[i]) { if (i != w) { unsigned char t[0x50]; memcpy(t, (void *)(arr + 0x50 * (uintptr_t)i), 0x50); memcpy((void *)(arr + 0x50 * (uintptr_t)i), (void *)(arr + 0x50 * (uintptr_t)w), 0x50); memcpy((void *)(arr + 0x50 * (uintptr_t)w), t, 0x50); char k = keep[i]; keep[i] = keep[w]; keep[w] = k; } w++; }
    int del = 0; for (auto &g : g_ex) if (!g.kept) { if (post_delete(g.wp)) del++; }
    mk_log("P29 Ok: %zu existing wings, %d kept, %d deleted, %d new entries", g_ex.size(), (int)(n - w), del, w);
    *(int *)(win + 0xd6c) = w; g_ex.clear(); g_ex_win = 0;   // kept entries stay behind the count (the engine frees them with the window)
    if (w == 0) { uintptr_t vt = 0; rd(win, &vt, 8); uintptr_t fn = 0; if (vt && rd(vt + 0x50, &fn, 8) && fn) ((void (*)(uintptr_t))fn)(win); return 0; }   // only deletions: close the window
    return mkhook_orig_ww_ok(win, b, c, d, e, f);
}
// ---- Ok button enable state (FUN_101c2d020): enabled when the right list is empty but the ship has wings (Ok deletes them)
MK_ORIG(ww_btn, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_btn, uintptr_t, (uintptr_t win, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ww_btn(win, b, c, d, e, f); if (ww_mode() != 1 || win != g_ex_win || g_ex.empty()) return r;
    int n = 0; rd(win + 0xd6c, &n, 4); if (n != 0) return r; uintptr_t btn = 0; rd(win + 0xd90, &btn, 8); if (!btn) return r;
    uintptr_t vt = 0, fn = 0; if (rd(btn, &vt, 8) && vt && rd(vt + 0x2a0, &fn, 8) && fn) ((void (*)(uintptr_t))fn)(btn); return r;
}
// ---- click on a card (left: move one wing right; right: move it back). Left clicks on a launcher base may not exceed the missile capacity.
MK_ORIG(ww_move, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_move, uintptr_t, (uintptr_t win, uintptr_t entry, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    auto wbi = g_wb.find(win); uintptr_t wbase = wbi == g_wb.end() ? 0 : wbi->second;
    if (ww_mode() != 1 || !wbase || !entry || base_kind_(wbase) != 1) return mkhook_orig_ww_move(win, entry, c, d, e, f);
    int side = -1; rd(entry + 0x40, &side, 4); if (side != 0) return mkhook_orig_ww_move(win, entry, c, d, e, f);
    int n0 = right_count(win); long free0 = free_capacity(win, wbase, nullptr); uintptr_t r = mkhook_orig_ww_move(win, entry, c, d, e, f); int cap = capacity_of(wbase); int n1 = right_count(win);
    if (cap > 0 && n1 > n0) { long s1 = right_sum(win); int cost = 0; long free1 = free_capacity(win, wbase, &cost);
        bool over_count = s1 > cap, over_free = free1 < 0 && free1 < free0;   // missiles above the cells, or the engine's free capacity (cells - D*wings + wing sizes) below zero and made worse by this wing
        if (over_count || over_free) { mk_log("P29 blocked: right list would hold %ld missiles (capacity %d), free capacity %ld -> %ld (wing cost %d)", s1, cap, free0, free1, cost); undo_last_entry(win, wbase); } }
    return r;
}
// ---- counters update (FUN_101c2ca40(window)): after it, my filter bars and totals
MK_ORIG(ww_upd, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_upd, uintptr_t, (uintptr_t win, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { uintptr_t r = mkhook_orig_ww_upd(win, b, c, d, e, f); if (ww_mode() == 1) { if (launcher_win(win)) apply_bars(win); else if (g_wb.count(win)) bars_visibility(win, false); } return r; }
// ---- the reinforcement preferences widget (the four icons at the top right, FUN_101bed780(widget, byte, visible)) stays hidden in launcher windows
MK_ORIG(ww_prio, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_prio, uintptr_t, (uintptr_t widget, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (ww_mode() == 1 && widget) for (auto &kv : g_wb) { uintptr_t w = 0; if (rd(kv.first + 0xde0, &w, 8) && w == widget && base_kind_(kv.second) == 1) { c &= ~(uintptr_t)0xff; break; } }
    return mkhook_orig_ww_prio(widget, b, c, d, e, f);
}
// ---- filter strip item: missile icon for missile categories (FUN_101c259c0(item, ...): item+0x10 container, item+0x458 -> array whose first element is the archetype)
MK_ORIG(ww_filt, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ww_filt, uintptr_t, (uintptr_t item, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    return mkhook_orig_ww_filt(item, b, c, d, e, f);   // vanilla look in every window: launcher windows hide this strip and use mk_left_bar / mk_right_bar instead
}
}
