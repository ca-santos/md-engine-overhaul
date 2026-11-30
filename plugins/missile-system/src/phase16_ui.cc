// Phase 16: UI features (plans/ui-plan.md). Switch: MK_UI=off disables everything.
//  1. Task-force header (CTaskForceViewEntry): the aircraft button ("air_base", handler FUN_101e14d60) lists only HANGAR bases; a NEW missile button ("air_base_missile", added to the MD
//     naviesview.gui) lists only LAUNCHER bases. Each is shown only when the fleet has ships of that kind (the game's own icon state function FUN_100acefa0 is answered accordingly while the
//     entry refreshes, so the aircraft button never turns into the rocket icon).
//  2. Ship row (CShipEntryDetailed): NEW buttons "btn_ship_air" / "btn_ship_missile": the Air Wings by Base screen for THIS ship only, filtered to aircraft / missiles; shown per ship.
//  3. Ship details "Air Wings" list: wings with 0 planes/missiles are hidden; console `mk_ui_empty show|hide`.
//  The screen is driven through the game's own selection build (FUN_1007b5b00/FUN_1007b5900) while a filter flag is set; the add-base-to-selection function (FUN_10225d220) skips the others.
#include <mutex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dlfcn.h>
#include <execinfo.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
#include "nf_shared.h"
#include "mk_magazine.h"
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static bool ui_on() { static const bool off = getenv("MK_UI") && !strcmp(getenv("MK_UI"), "off"); return !off; }
static int g_filter = 0;                         // 0 none, 1 aircraft (hangar bases), 2 missiles (launcher bases); set only while a click handler runs
static uintptr_t g_only_base = 0;                // when set, only this base is added to the selection (per-ship buttons)
static bool g_hide_empty = !(getenv("MK_UI_EMPTY") && !strcmp(getenv("MK_UI_EMPTY"), "show"));
static std::unordered_set<uintptr_t> g_skip_rows; static int g_log = 60; static int g_bt = 6;
static void log_bt(const char *what) { if (g_bt <= 0) return; g_bt--; void *fr[12]; int n = backtrace(fr, 12); char line[600]; int l = snprintf(line, sizeof line, "P27 backtrace (%s):", what);
    for (int i = 1; i < n && l < 560; i++) l += snprintf(line + l, sizeof line - l, " %llx", (unsigned long long)((uintptr_t)fr[i] - mk_slide())); mk_log("%s", line); }
typedef uintptr_t (*find_fn)(uintptr_t self, const char *name, int len, int flag);
typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void (*add_listener_fn)(uintptr_t self, uintptr_t sig);
typedef void (*vcall0)(uintptr_t);
static uintptr_t vfn(uintptr_t obj, int off) { uintptr_t vt = 0, f = 0; if (!rd(obj, &vt, 8) || !vt || !rd(vt + off, &f, 8)) return 0; return f; }
// look up a gui child by name in a container (vtable +0x88 = button, +0xa8 = icon) and give it a click signal that calls `handler(owner)`
static uintptr_t bind_button(uintptr_t container, uintptr_t owner, const char *name, uintptr_t handler) {
    uintptr_t f = vfn(container, 0x88); if (!f) return 0; uintptr_t btn = ((find_fn)f)(container, name, (int)strlen(name), 1); if (!btn || (btn & 7)) return 0;
    uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!rd(btn + 0x70, &vt70, 8) || !vt70 || !rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig);
    uintptr_t own = vfn(btn, 0x240); if (own) ((void (*)(uintptr_t, uintptr_t))own)(btn, owner);
    return btn;
}
static uintptr_t bind_button_plain(uintptr_t container, uintptr_t owner, const char *name, uintptr_t handler) {   // like bind_button without registering the owner as tooltip handler
    uintptr_t f = vfn(container, 0x88); if (!f) return 0; uintptr_t btn = ((find_fn)f)(container, name, (int)strlen(name), 1); if (!btn || (btn & 7)) return 0;
    uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!rd(btn + 0x70, &vt70, 8) || !vt70 || !rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig); return btn;
}
static void set_shown_flag(uintptr_t el, bool show) {   // the game's own pattern: hide = vfn 0x80 + flag 0x10 at +0x65; show = clear the flag, then vfn 0x78
    uint8_t fl = 0; if (!rd(el + 0x65, &fl, 1)) return; if (show) { *(uint8_t *)(el + 0x65) = fl & 0xef; uintptr_t f = vfn(el, 0x78); if (f) ((void (*)(uintptr_t))f)(el); } else { uintptr_t f = vfn(el, 0x80); if (f) ((void (*)(uintptr_t))f)(el); *(uint8_t *)(el + 0x65) = fl | 0x10; }
}
static void set_visible(uintptr_t btn, bool show) { uintptr_t f = vfn(btn, show ? 0x78 : 0x80); if (f) ((vcall0)f)(btn); }
struct Kinds { bool air = false, missile = false, air_wings = false, missile_wings = false; };
static Kinds fleet_kinds(uintptr_t fleet, uintptr_t ctx) {   // same walk as the game's FUN_100acefa0, but reporting both kinds
    Kinds k; uintptr_t sl = mk_slide(); int n = 0; uint64_t arr = 0; if (!rd(fleet + 0x34c, &n, 4) || !rd(fleet + 0x340, &arr, 8) || n < 1 || n > 512 || !arr) return k;
    for (int i = 0; i < n; i++) { uint64_t ship = 0; if (!rd(arr + 8 * (uint64_t)i, &ship, 8) || !ship) continue;
        if (!((char (*)(long))(uintptr_t)(0x1009d7ba0 + sl))((long)ship)) continue; uint64_t base = 0; if (!rd(ship + 0x6f8, &base, 8) || !base) continue;
        if (!((char (*)(long, long))(uintptr_t)(0x1009e9ee0 + sl))((long)base, (long)ctx)) continue; int kind = -1; rd(base + 0x7c, &kind, 4);
        bool w = ((char (*)(long, long))(uintptr_t)(0x1009eb7a0 + sl))((long)base, (long)ctx) != 0;
        if (kind == 0) { k.air = true; k.air_wings |= w; } else if (kind == 1) { k.missile = true; k.missile_wings |= w; } }
    return k;
}
static Kinds ship_kinds(uintptr_t ship) {
    Kinds k; uint64_t base = 0; if (!ship || !rd(ship + 0x6f8, &base, 8) || !base) return k; int kind = -1; rd(base + 0x7c, &kind, 4); if (kind == 0) k.air = true; else if (kind == 1) k.missile = true; return k;
}
static bool shift_down() { typedef uint64_t (*fn)(int); static fn f = (fn)dlsym(RTLD_DEFAULT, "CGEventSourceFlagsState"); if (!f) return false; return (f(1) & 0x20000ULL) != 0; }   // kCGEventFlagMaskShift
static thread_local bool g_in_block = false;
static bool g_shift_empty = false;   // inside the Air Wings by Base block builder (per thread) / Shift was held on the opening click: show empty wings this time
// the block builder (FUN_101c099e0) asks FUN_1009ea270(base, ctx) for the base's pools; while it runs we answer with copies of the pools whose wing arrays leave out the empty wings
static void *g_ring[64]; static int g_ring_i = 0;
static int base_kind(uintptr_t base) { int k = -1; if (base && rd(base + 0x7c, &k, 4)) return k; return -1; }
static int wing_base_kind(uintptr_t wing) {   // CAirWing +0x78 = key of its CAirBase
    uint32_t key[2] = {0, 0}; if (!wing || !rd(wing + 0x78, key, 8) || (!key[0] && !key[1])) return -1; uintptr_t b = (uintptr_t)((void *(*)(const void *))(uintptr_t)(0x10280ef30 + mk_slide()))(key); int k = base_kind(b); if (k < 0 && b) { uintptr_t ab = 0; if (rd(b + 0x6f8, &ab, 8) && ab) k = base_kind(ab); }   // a launcher ship's base key resolves to the ship (+0x6f8 = its CAirBase)
    return k;
}
static std::mutex g_ring_mx;
static bool ww_group_on() { static const char *e = getenv("MK_WW"); return ui_on() && !(e && !strcmp(e, "off")) && !(e && !strcmp(e, "log")); }   // launcher ships: one row per missile type (owner request 2026-11-26)
static uintptr_t wing_variant(uintptr_t wp) {   // the wing's own variant, the one the row shows: FUN_10004f830(wing) = FUN_1011e5670(wing+0x1c8) (the entry with an amount, else entry 0)
    return ((uintptr_t (*)(uintptr_t))(uintptr_t)(0x10004f830 + mk_slide()))(wp);
}
static uintptr_t filtered_pools(uintptr_t real, bool group = false) {
    int n = 0; uintptr_t data = 0; if (!real || !rd(real + 0xc, &n, 4) || !rd(real, &data, 8) || n < 1 || n > 16 || !data) return real;
    size_t total = 0x20 + 16 * 8 + 16 * 0x40; int cnt[16]; uintptr_t pools[16], arrs[16];
    for (int i = 0; i < n; i++) { pools[i] = 0; arrs[i] = 0; cnt[i] = 0; if (!rd(data + 8 * (uintptr_t)i, &pools[i], 8) || !pools[i]) return real; int wn = 0; if (!rd(pools[i] + 0x34, &wn, 4) || wn < 0 || wn > 4096 || !rd(pools[i] + 0x28, &arrs[i], 8)) return real; cnt[i] = wn; total += 8 * (size_t)(wn + 1); }
    uint8_t *blk = (uint8_t *)calloc(1, total); if (!blk) return real; std::vector<uintptr_t> seen_v; uint8_t *cur = blk + 0x20 + 16 * 8 + 16 * 0x40;
    for (int i = 0; i < n; i++) { uint8_t *fp = blk + 0x20 + 16 * 8 + i * 0x40; if (!rd(pools[i], fp, 0x40)) { free(blk); return real; }   // copy of the real pool object (only +0x28 / +0x34 are used by the builder)
        uint64_t *wa = (uint64_t *)cur; int kept = 0; for (int w = 0; w < cnt[i]; w++) { uint64_t wp = 0; if (!rd(arrs[i] + 8 * (uintptr_t)w, &wp, 8) || !wp) continue; int c = 1; rd(wp + 0x74, &c, 4);
            if (group) { if (c <= 0) continue; {  uintptr_t v = wing_variant(wp); if (v) { bool dup = false; for (uintptr_t sv : seen_v) if (sv == v) { dup = true; break; } if (dup) continue; seen_v.push_back(v); } } wa[kept++] = wp; }   // launcher: one row per missile type, empty wings are not listed (owner 2026-11-27)
            else if (c > 0) wa[kept++] = wp; }
        if (group) { static int gl = 10; if (gl > 0) { gl--; mk_log("P29 pools grouped: pool %d wings %d -> rows %d", i, cnt[i], kept); } }
        *(uint64_t *)(fp + 0x28) = (uint64_t)(uintptr_t)wa; *(int32_t *)(fp + 0x34) = kept; cur += 8 * (size_t)(cnt[i] + 1); *(uint64_t *)(blk + 0x20 + i * 8) = (uint64_t)(uintptr_t)fp; }
    *(uint64_t *)blk = (uint64_t)(uintptr_t)(blk + 0x20); *(int32_t *)(blk + 0xc) = n;
    { std::lock_guard<std::mutex> lk(g_ring_mx); free(g_ring[g_ring_i]); g_ring[g_ring_i] = blk; g_ring_i = (g_ring_i + 1) % 64; }   // the ring is shared by every thread that builds a base list (an unlocked double free crashed the game 15:44)
    return (uintptr_t)blk;
}
static thread_local uintptr_t g_cur_tf_entry = 0; static thread_local Kinds g_cur_kinds; static thread_local bool g_in_tf_refresh = false;
static std::unordered_map<uintptr_t, uintptr_t> g_tf_missile_btn, g_row_air_btn, g_row_missile_btn, g_row_ship;
extern "C" {
// ---- the original aircraft click handler (CTaskForceViewEntry): aircraft filter
MK_ORIG(ui_fleet_click, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_fleet_click, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (!ui_on()) return mkhook_orig_ui_fleet_click(a, b, c, d, e, f);
    g_filter = 1; g_only_base = 0; g_shift_empty = shift_down(); if (g_log-- > 0) mk_log("P27 aircraft button of the task force: listing HANGAR bases only%s", g_shift_empty ? " (Shift: empty wings shown)" : "");
    uintptr_t r = mkhook_orig_ui_fleet_click(a, b, c, d, e, f); g_filter = 0; return r;
}
MK_ORIG(ui_sel_add, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_sel_add, uintptr_t, (uintptr_t sel, uintptr_t base, uintptr_t mode, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (g_filter && base) { int kind = -1; bool ok = rd(base + 0x7c, &kind, 4) && ((g_filter == 1) ? (kind == 0) : (kind == 1)); if (ok && g_only_base && base != g_only_base) ok = false;
        if (!ok) { if (g_log-- > 0) mk_log("P27   base %p (kind %d) not listed by the filter", (void *)base, kind); return 0; } }
    return mkhook_orig_ui_sel_add(sel, base, mode, d, e, f);
}
// ---- Back button: a snapshot (map mode + selected objects) taken right before the jump to the Air Wings by Base screen, restored by the button
struct NavSnap { uint32_t mode; std::vector<uintptr_t> objs; };
static std::vector<NavSnap> g_nav; static bool g_back_running = false;
static uintptr_t nav_ctx() { uintptr_t c = 0; rd(0x10372be88ULL + mk_slide(), &c, 8); return c; }
static uintptr_t nav_inst() { return ((uintptr_t (*)())(uintptr_t)(0x10081aac0 + mk_slide()))(); }
static bool nav_mode(uint32_t *m) { uintptr_t i = nav_inst(), p = 0; return i && rd(i + 8, &p, 8) && p && rd(p, m, 4); }
static void nav_push() {
    uint32_t m = 0; uintptr_t ctx = nav_ctx(); if (!ctx || !nav_mode(&m) || m == 1) return;   // already on the air screen: nothing new to remember
    NavSnap sn; sn.mode = m; int n = 0; uintptr_t node = 0; if (!rd(ctx + 0x540, &n, 4) || !rd(ctx + 0x530, &node, 8) || n < 0 || n > 512) return;
    for (int i = 0; i < n && node; i++) { uintptr_t obj = 0, nx = 0; if (!rd(node, &obj, 8) || !rd(node + 0x10, &nx, 8)) break; if (obj) sn.objs.push_back(obj); node = nx; }
    g_nav.push_back(sn); if (g_nav.size() > 8) g_nav.erase(g_nav.begin()); static int nl = 12; if (nl-- > 0) mk_log("P31 back: snapshot mode %u, %zu objects", m, sn.objs.size());   // an empty selection is fine (map icon route): Back then only restores the map mode
}
static void back_click(uintptr_t) {
    if (g_nav.empty()) return; NavSnap sn = g_nav.back(); g_nav.pop_back(); uintptr_t ctx = nav_ctx(), sl = mk_slide(); if (!ctx) return;
    g_back_running = true;
    ((void (*)(uintptr_t, uint32_t, int))(uintptr_t)(0x10081a1c0 + sl))(nav_inst(), sn.mode, 0);   // back to the fleet map mode
    ((void (*)(uintptr_t))(uintptr_t)(0x1006bd0e0 + sl))(ctx);
    for (uintptr_t o : sn.objs) ((void (*)(uintptr_t, uintptr_t, int, char))(uintptr_t)(0x1006bce50 + sl))(ctx, o, 0, 0);
    g_back_running = false; static int rl = 12; if (rl-- > 0) mk_log("P31 back: restored mode %u, %zu objects", sn.mode, sn.objs.size());
}
// Click on an air base map icon (CAirBaseMapIcon, FUN_101af5800) opens the Air Wings by Base screen without going through FUN_1007b5900: take the Back snapshot here too (owner 2026-11-26: no Back after this route)
MK_ORIG(ui_icon_click, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_icon_click, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { if (!ui_on()) return mkhook_orig_ui_icon_click(a, b, c, d, e, f); nav_push(); bool pr = g_back_running; g_back_running = true; uintptr_t r = mkhook_orig_ui_icon_click(a, b, c, d, e, f); g_back_running = pr; return r; }   // map mode changes made by the click itself must not clear the snapshot
MK_ORIG(ui_sel_build, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_sel_build, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { if (!ui_on()) return mkhook_orig_ui_sel_build(a, b, c, d, e, f); nav_push(); bool pr = g_back_running; g_back_running = true; uintptr_t r = mkhook_orig_ui_sel_build(a, b, c, d, e, f); g_back_running = pr; return r; }
}
static void open_screen(uintptr_t fleet_minus10, int filter, uintptr_t only_base) {
    g_shift_empty = shift_down();   // what FUN_101e14d60 does: FUN_1007b5b00(DAT_10372be88, fleet-0x10)
    uintptr_t ctx = 0; rd(0x10372be88ULL + mk_slide(), &ctx, 8); if (!ctx || !fleet_minus10) return;
    g_filter = filter; g_only_base = only_base; ((void (*)(uintptr_t, uintptr_t))(uintptr_t)(0x1007b5b00 + mk_slide()))(ctx, fleet_minus10); g_filter = 0; g_only_base = 0;
}
// handler of the new missile button of the task-force header: same lookup as FUN_101e14d60 (entry+0x18 = fleet key), launcher filter
static void tf_missile_click(uintptr_t entry) {
    uint32_t key[2] = {0, 0}; if (!rd(entry + 0x18, key, 8) || (!key[0] && !key[1])) return; uintptr_t fleet = (uintptr_t)((void *(*)(const void *))(uintptr_t)(0x10280ef30 + mk_slide()))(key); if (!fleet) return;
    if (g_log-- > 0) mk_log("P27 missile button of the task force: listing LAUNCHER bases only"); open_screen(fleet - 0x10, 2, 0);
}
static void row_air_click(uintptr_t row) { auto it = g_row_ship.find(row); if (it == g_row_ship.end()) return; uint64_t base = 0, fl = 0; rd(it->second + 0x6f8, &base, 8); rd(it->second + 0x6f0, &fl, 8); if (g_log-- > 0) mk_log("P27 ship button (aircraft) of ship %p", (void *)it->second); open_screen((uintptr_t)fl, 1, (uintptr_t)base); }
static void row_missile_click(uintptr_t row) { auto it = g_row_ship.find(row); if (it == g_row_ship.end()) return; uint64_t base = 0, fl = 0; rd(it->second + 0x6f8, &base, 8); rd(it->second + 0x6f0, &fl, 8); if (g_log-- > 0) mk_log("P27 ship button (missiles) of ship %p", (void *)it->second); open_screen((uintptr_t)fl, 2, (uintptr_t)base); }
// ---- callbacks registered on the shared plugin dispatcher
static void ms_tf_ctor(uintptr_t a, uintptr_t cont) {
    if (!ui_on() || !a || !cont) return;
    uintptr_t btn = bind_button(cont, a, "air_base_missile", (uintptr_t)tf_missile_click);
    if (btn) { g_tf_missile_btn[a] = btn; if (g_log-- > 0) mk_log("P27 task-force entry %p: missile button %p bound", (void *)a, (void *)btn); }
    else if (g_log-- > 0) mk_log("P27 task-force entry %p: missile button not found in the gui (interface/naviesview.gui)", (void *)a);
}
static void ms_tf_refresh_pre(uintptr_t a) {
    if (!ui_on()) return;
    g_in_tf_refresh = true; g_cur_tf_entry = a; g_cur_kinds = Kinds();
}
static void ms_tf_refresh_post(uintptr_t a) {
    if (!ui_on()) return;
    g_in_tf_refresh = false;
    auto it = g_tf_missile_btn.find(a); if (it != g_tf_missile_btn.end()) set_visible(it->second, g_cur_kinds.missile);
}
static void ms_row_ctor(uintptr_t a, uintptr_t cont) {
    if (!ui_on() || !a || !cont) return;
    uintptr_t b1 = bind_button(cont, a, "btn_ship_air", (uintptr_t)row_air_click), b2 = bind_button(cont, a, "btn_ship_missile", (uintptr_t)row_missile_click);
    if (b1) g_row_air_btn[a] = b1; if (b2) g_row_missile_btn[a] = b2; if (g_log-- > 0) mk_log("P27 ship row %p: buttons air=%p missile=%p", (void *)a, (void *)b1, (void *)b2);
}
static void ms_row_refresh(uintptr_t a, uintptr_t b) {
    if (!ui_on() || !b) return;
    g_row_ship[a] = b;
    auto ia = g_row_air_btn.find(a), im = g_row_missile_btn.find(a);
    if (ia != g_row_air_btn.end() || im != g_row_missile_btn.end()) { Kinds k = ship_kinds(b); if (ia != g_row_air_btn.end()) set_visible(ia->second, k.air); if (im != g_row_missile_btn.end()) set_visible(im->second, k.missile); }
}
static bool ms_row_tooltip_pre(uintptr_t a, uintptr_t b, void *c) {
    if (!b || !c || !ui_on()) return false;
    const char *key = nullptr;
    auto ia = g_row_air_btn.find(a); if (ia != g_row_air_btn.end() && ia->second == b) key = "MK_UI_SHIP_AIR_TT";
    auto im = g_row_missile_btn.find(a); if (im != g_row_missile_btn.end() && im->second == b) key = "MK_UI_SHIP_MISSILE_TT";
    if (!key) return false;
    uint64_t str[3] = {0, 0, 0}; ((void (*)(uint64_t *, const char *, long, long))(uintptr_t)(0x10281c840 + mk_slide()))(str, key, 0, 0);
    uint64_t *t = (uint64_t *)c; if (t[3] & 1) ::operator delete((void *)t[5]); t[3] = str[0]; t[4] = str[1]; t[5] = str[2];
    return true;
}
static void ms_mapmode(uint32_t mode) {
    if (ui_on() && !g_back_running && mode != 1) g_nav.clear();   // the user left the air screen by hand: Back would be stale
}
__attribute__((constructor)) static void p16_shared_reg() {
    nf::shared::on_tf_ctor(ms_tf_ctor);
    nf::shared::on_tf_refresh_pre(ms_tf_refresh_pre);
    nf::shared::on_tf_refresh(ms_tf_refresh_post);
    nf::shared::on_row_ctor(ms_row_ctor);
    nf::shared::on_row_refresh(ms_row_refresh);
    nf::shared::on_row_tooltip_pre(ms_row_tooltip_pre);
    nf::shared::on_mapmode(ms_mapmode);
}
extern "C" {
MK_ORIG(ui_fleet_state, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_fleet_state, uintptr_t, (uintptr_t fleet, uintptr_t ctx, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (!g_in_tf_refresh) return mkhook_orig_ui_fleet_state(fleet, ctx, c, d, e, f);
    g_cur_kinds = fleet_kinds(fleet, ctx); return g_cur_kinds.air ? (g_cur_kinds.air_wings ? 2 : 1) : 0;   // aircraft button only for hangar ships (0 = hidden); never the rocket icon
}
// ---- Back button binding: every base header of the Air Wings by Base screen has one next to its close button (item setup FUN_101bfefb0 builds the header)
MK_ORIG(ui_item_setup, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_item_setup, uintptr_t, (uintptr_t item, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_item_setup(item, b, c, d, e, f); if (!ui_on() || !item) return r;
    uintptr_t cont = 0; if (rd(item + 0x58, &cont, 8) && cont) { bind_button_plain(cont, item, "mk_back", (uintptr_t)back_click); bind_button_plain(cont, item, "mk_back_air", (uintptr_t)back_click); }
    return r;
}
// ---- phase 19: the "+" button (new_btn, item+0x1170) of a launcher ship opens the engine window Create new Air Wing (the game's handler FUN_101bfed50); MK_WW=off|log keeps it untouched
static void ww_item_refresh(uintptr_t item, uintptr_t base) {
    static const char *e = getenv("MK_WW"); if (e && !strcmp(e, "off")) return; bool log_only = e && !strcmp(e, "log");
    if (!item || !base || base_kind(base) != 1) return;
    uintptr_t btn = 0; if (!rd(item + 0x1170, &btn, 8) || !btn || (btn & 7)) return;
    uint8_t fl = 0; int st = 0; rd(btn + 0x65, &fl, 1); rd(btn + 0x9c, &st, 4);
    static int lg = 30; if (lg > 0) { lg--; mk_log("P29 new_btn of launcher item %p: btn %p flags65 %02x state9c %d", (void *)item, (void *)btn, fl, st); }
    if (log_only) return;
    if (fl & 0x10) set_shown_flag(btn, true);
    if (st == 3) { uintptr_t en = vfn(btn, 0x2a0); if (en) ((void (*)(uintptr_t))en)(btn); rd(btn + 0x9c, &st, 4); if (st == 3) { uintptr_t en2 = vfn(btn, 0x2a8); if (en2) ((void (*)(uintptr_t))en2)(btn); rd(btn + 0x9c, &st, 4); } if (lg > 0) mk_log("P29 new_btn state after enable: %d", st); }
}
// ---- Air Wings by Base screen: wings used / slots in the header of a missile ship (FUN_101bffa80 refreshes one base entry)
MK_ORIG(ui_base_refresh, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_base_refresh, uintptr_t, (uintptr_t item, uintptr_t base, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_base_refresh(item, base, c, d, e, f); if (!ui_on() || !item || !base) return r;
    ww_item_refresh(item, base);   // phase19: "+" button of a launcher ship opens the engine window Create new Air Wing
    uintptr_t cont = 0; if (!rd(item + 0x58, &cont, 8) || !cont) return r;
    { uintptr_t gb = vfn(cont, 0x88); if (gb) { int bk = base_kind(base); uintptr_t b1 = ((find_fn)gb)(cont, "mk_back", 7, 1), b2 = ((find_fn)gb)(cont, "mk_back_air", 11, 1); if (b1 && !(b1 & 7)) set_shown_flag(b1, !g_nav.empty() && bk != 0); if (b2 && !(b2 & 7)) set_shown_flag(b2, !g_nav.empty() && bk == 0); } }   // missile ships: right next to the close button like the game's own Back; hangar bases have icons there, so the button sits to their left
    uintptr_t g = vfn(cont, 0x98); if (!g) return r;
    uintptr_t txt = ((find_fn)g)(cont, "mk_wings_count", 14, 1); if (!txt || (txt & 7)) return r;
    if (base_kind(base) != 1) { set_visible(txt, false); return r; }
    uintptr_t sl = mk_slide(); uint32_t country = ((uint32_t (*)(long))(uintptr_t)(0x1009f0cc0 + sl))((long)base); uint64_t key = country;
    uintptr_t pv = ((uintptr_t (*)(long, long))(uintptr_t)(0x1009ea270 + sl))((long)base, (long)&key); int wings = 0;
    int pn = 0; uintptr_t pd = 0; if (pv && rd(pv + 0xc, &pn, 4) && rd(pv, &pd, 8) && pn > 0 && pn <= 16 && pd) for (int i = 0; i < pn; i++) { uintptr_t pool = 0; int wn = 0; if (rd(pd + 8 * (uintptr_t)i, &pool, 8) && pool && rd(pool + 0x34, &wn, 4) && wn > 0 && wn < 1000) wings += wn; }
    int slots = ((int (*)(long))(uintptr_t)(0x1009e99a0 + sl))((long)base);
    std::string t = "Wings " + std::to_string(wings) + "/" + std::to_string(slots);
    ((void (*)(uintptr_t, std::string *))(uintptr_t)(0x1029624a0 + sl))(txt, &t); set_visible(txt, true);
    return r;
}
// ---- Air Wings by Base screen: hide empty wings (the block builder and the pool query)
MK_ORIG(ui_block, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_block, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) { bool prev = g_in_block; g_in_block = true; uintptr_t r = mkhook_orig_ui_block(a, b, c, d, e, f); g_in_block = prev; return r; }
static std::unordered_map<uintptr_t, uintptr_t> g_wing_base;   // wing -> its launcher base, noted when the block builder asks for the pools (the wing's own key is not reliable for ships)
static void note_wings(uintptr_t real, uintptr_t base) {
    int n = 0; uintptr_t data = 0; if (!real || !rd(real + 0xc, &n, 4) || !rd(real, &data, 8) || n < 1 || n > 16 || !data) return;
    if (g_wing_base.size() > 20000) g_wing_base.clear();
    for (int i = 0; i < n; i++) { uintptr_t pool = 0, arr = 0; int wn = 0; if (!rd(data + 8 * (uintptr_t)i, &pool, 8) || !pool || !rd(pool + 0x34, &wn, 4) || !rd(pool + 0x28, &arr, 8) || wn < 1 || wn > 4096 || !arr) continue; for (int w = 0; w < wn; w++) { uintptr_t wp = 0; if (rd(arr + 8 * (uintptr_t)w, &wp, 8) && wp) g_wing_base[wp] = base; } }
}
MK_ORIG(ui_pools, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_pools, uintptr_t, (uintptr_t base, uintptr_t ctx, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t ra = (uintptr_t)__builtin_return_address(0) - mk_slide();
    bool in_block = g_in_block && ra >= 0x101c099e0ULL && ra < 0x101c099e0ULL + 1706;
    static int dl = 12; if (dl > 0 && in_block) { dl--; mk_log("P29 pools: base %p kind %d group_on %d hide_empty %d shift %d", (void *)base, base_kind(base), ww_group_on(), g_hide_empty, g_shift_empty); }
    uintptr_t r = mkhook_orig_ui_pools(base, ctx, c, d, e, f); if (in_block && ui_on() && g_hide_empty && !g_shift_empty && base_kind(base) == 0) return filtered_pools(r); if (in_block && ww_group_on() && base_kind(base) == 1) { note_wings(r, base); return filtered_pools(r, true); } return r;   // launcher (kind 1) wings with 0 missiles are the "marked" slots (type chosen, waiting for stock): always shown
}

// ---- Air Wings by Base screen, launcher ships: one row per missile type. The row refresh FUN_101c05870(item, wing) fills the row (the count text goes through FUN_101c06120(item, count, max), textbox
// at item+0x1588). For a launcher wing the count reads "N missiles in M wings" (all wings of the ship with that variant) and the mission grid / aggressiveness / day-night widgets are hidden.
static uintptr_t g_row_wing = 0;
static void group_totals(uintptr_t wing, int *missiles, int *wings) {   // all wings of the ship with the same variant as `wing`: missiles (wing+0x74) and number of wings
    *missiles = 0; *wings = 0; auto it = g_wing_base.find(wing); uintptr_t base = it == g_wing_base.end() ? 0 : it->second;
    if (!base) { uint32_t key[2] = {0, 0}; if (rd(wing + 0x78, key, 8)) { uintptr_t obj = (uintptr_t)((void *(*)(const void *))(uintptr_t)(0x10280ef30 + mk_slide()))(key); uintptr_t ab = 0; if (obj && base_kind(obj) == 1) base = obj; else if (obj && rd(obj + 0x6f8, &ab, 8) && ab) base = ab; } }
    uintptr_t v0 = wing_variant(wing); static int lg = 8;
    if (!base || !v0) { if (lg > 0) { lg--; mk_log("P29 group totals: wing %p base %p variant %p (no base or variant)", (void *)wing, (void *)base, (void *)v0); } return; }
    std::vector<mag::Wing> w; mag::base_wings(base, w, false); std::unordered_set<uintptr_t> seen;
    for (auto &x : w) { if (!seen.insert(x.wp).second) continue; int c = 0; if (!rd(x.wp + 0x74, &c, 4) || c <= 0 || wing_variant(x.wp) != v0) continue; *missiles += c; (*wings)++; }
    if (lg > 0 && *missiles == 0) { lg--; mk_log("P29 group totals empty: wing %p base %p wings found %zu variant %p", (void *)wing, (void *)base, w.size(), (void *)v0); }
}
extern "C" {
// FUN_101c17bc0(item, wing) refreshes one row of a launcher wing (class CRocketWingsSelectionItem, gui rocket_selection_item): container item+0x58, count textbox item+0x1b58, wing item+0x2018.
MK_ORIG(ui_awrow, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_awrow, uintptr_t, (uintptr_t item, uintptr_t wing, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_awrow(item, wing, c, d, e, f); if (!ww_group_on() || !item || !wing) return r;
    int cnt = 0; if (!rd(wing + 0x74, &cnt, 4) || cnt <= 0) return r;   // empty marked slots keep their "Select a rocket" look
    uintptr_t cont = 0; if (!rd(item + 0x58, &cont, 8) || !cont) return r; static int lg = 10; uintptr_t el; int hid = 0;
    static const struct { const char *n; int off; } W[] = {{"mission_background", 0xa8}, {"nuclear_button", 0x88}, {"mission_icon", 0xa8}, {"mission_targets", 0x88}, {"btn_hold", 0x88}};
    for (auto &w : W) { uintptr_t g = vfn(cont, w.off); if (g && (el = ((find_fn)g)(cont, w.n, (int)strlen(w.n), 1)) && !(el & 7)) { set_shown_flag(el, false); hid++; } }
    int m = 0, n = 0; group_totals(wing, &m, &n); uintptr_t tb = 0;
    if (m > 0 && n > 0 && rd(item + 0x1b58, &tb, 8) && tb && !(tb & 7)) {
        std::string t; t += '\x11'; t += 'W'; t += std::to_string(m) + (m == 1 ? " missile in " : " missiles in ") + std::to_string(n) + (n == 1 ? " wing" : " wings"); t += '\x11'; t += '!';
        ((void (*)(uintptr_t, std::string *))(uintptr_t)(0x1029624a0 + mk_slide()))(tb, &t);
    }
    if (lg > 0) { lg--; mk_log("P29 row of launcher wing %p: %d widgets hidden, text %d missiles in %d wings", (void *)wing, hid, m, n); }
    return r;
}
}
// ---- ship details Air Wings list: hide empty wings
MK_ORIG(ui_wing_row, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_wing_row, uintptr_t, (uintptr_t list, uintptr_t wing, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t row = mkhook_orig_ui_wing_row(list, wing, c, d, e, f);
    if (ui_on() && g_hide_empty && row && wing && wing_base_kind(wing) == 0) { int cnt = 1; if (rd(wing + 0x74, &cnt, 4) && cnt <= 0) { g_skip_rows.insert(row); if (g_skip_rows.size() > 4096) g_skip_rows.clear(); } }
    return row;
}
MK_ORIG(ui_list_add, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_list_add, uintptr_t, (uintptr_t list, uintptr_t row, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (!g_skip_rows.empty()) { auto it = g_skip_rows.find(row); if (it != g_skip_rows.end()) { g_skip_rows.erase(it); return 0; } }
    return mkhook_orig_ui_list_add(list, row, c, d, e, f);
}
}
MK_COMMAND(ui_empty, "mk_ui_empty", "Ship Air Wings list: mk_ui_empty show | hide (empty wings are hidden by default; applies the next time a ship panel is opened).", mk::TakesArgs) {
    std::string w = args.first(); if (w == "show") g_hide_empty = false; else if (w == "hide") g_hide_empty = true;
    reply.say("mk_ui_empty: empty wings are %s in the ship Air Wings list (use 'show' or 'hide')", g_hide_empty ? "HIDDEN" : "SHOWN");
}
