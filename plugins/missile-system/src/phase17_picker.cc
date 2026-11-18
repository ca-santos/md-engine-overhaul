#include <thread>
#include <mutex>
#include <vector>
#include <atomic>
#include <unistd.h>
// Phase 17: missile picker improvements (plans/ui-plan.md section 15). Switch: MK_UI=off disables.
//  1. The "Select a rocket" popup (FUN_101c19f10, set up per row item by FUN_101c16210) gets a filter bar by missile family (row 1) and a quantity bar (row 2), declared in the MD copy of
//     airselectionview.gui (`rocket_selection_window`); the buttons are bound here after the popup is created.
//  2. Filter: while FUN_101c19f10 builds the card list, the list of variants (FUN_1014b9a50(vec, equipmentdata): vec {+0 data, +8 capacity, +0xc count}) is compacted in place to the chosen family
//     (family = name of the variant's equipment archetype *(*(v+0x3e0)+0x4f8); the name offset is read as a std::string at +0x10 and logged the first times, "P28").
//  3. Quantity: picking a missile for an EMPTY slot (item+0x2018 == 0) normally posts one Deploy command (one wing). With x5 / x10 / Fill all selected, or Shift held, the original click handler
//     (FUN_101c193c0) is run once per wing up to the free slots of the base (slots FUN_1009e99a0 minus the wings in the pools); a wing created without stock is filled when the missile arrives.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dlfcn.h>
#include <execinfo.h>
#include <string>
#include <unordered_map>
#include <array>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static bool ui_on() { static const bool off = getenv("MK_UI") && !strcmp(getenv("MK_UI"), "off"); return !off; }
// bisect switch: MK_PK=list,setup,click (comma separated; default all); MK_PK=none disables the three hooks (the gui band stays)
static bool pk_part(const char *part) { static const char *e = getenv("MK_PK"); if (!e) return true; return strstr(e, part) != nullptr; }
static bool shift_down() { typedef uint64_t (*fn)(int); static fn f = (fn)dlsym(RTLD_DEFAULT, "CGEventSourceFlagsState"); if (!f) return false; return (f(1) & 0x20000ULL) != 0; }
static int g_type = 0;      // 0 all, 1 guided, 2 hypersonic, 3 ballistic, 4 nuclear ballistic, 5 nuclear, 6 SAM
static int g_qty = 1;       // wings per click: 1, 5, 10, 0 = fill all free slots
static int g_log = 80; static bool g_in_fill = false;
typedef uintptr_t (*find_fn)(uintptr_t self, const char *name, int len, int flag);
typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef void (*add_listener_fn)(uintptr_t self, uintptr_t sig);
static uintptr_t vfn(uintptr_t obj, int off) { uintptr_t vt = 0, f = 0; if (!rd(obj, &vt, 8) || !vt || !rd(vt + off, &f, 8)) return 0; return f; }
static uintptr_t bind_button(uintptr_t container, uintptr_t owner, const char *name, uintptr_t handler) {
    uintptr_t f = vfn(container, 0x88); if (!f) return 0; uintptr_t btn = ((find_fn)f)(container, name, (int)strlen(name), 1); if (!btn || (btn & 7)) return 0;
    uintptr_t sig = (uintptr_t)calloc(1, 0x500); if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900 + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0; if (!rd(btn + 0x70, &vt70, 8) || !vt70 || !rd(vt70 + 0x10, &add, 8) || !add) return 0; ((add_listener_fn)add)(btn + 0x70, sig);
    // NOT calling btn vfn+0x240(btn, owner) here: it registers the owner as the button's tooltip handler (CTooltipHandler interface); the picker row item is not one (crash 09:44)
    return btn;
}
// rebuild the popup after a filter change: hide it (FUN_101c19f10 toggles) and build it again
static std::unordered_map<uintptr_t, std::array<uintptr_t, 11>> g_ind;   // item -> indicator icons (7 filters, 4 quantities)
static void set_shown(uintptr_t obj, bool show) { uintptr_t f = vfn(obj, show ? 0x78 : 0x80); if (f) ((void (*)(uintptr_t))f)(obj); }   // the check icon is shown only for the active filter / quantity
static void refresh_ind(uintptr_t item) {
    auto it = g_ind.find(item); if (it == g_ind.end()) return; int q = g_qty == 1 ? 0 : g_qty == 5 ? 1 : g_qty == 10 ? 2 : 3;
    for (int i = 0; i < 7; i++) if (it->second[i]) set_shown(it->second[i], i == g_type); for (int i = 0; i < 4; i++) if (it->second[7 + i]) set_shown(it->second[7 + i], i == q);
}
static bool g_rebuilding = false;
static std::mutex g_pm; static std::unordered_map<uintptr_t, std::pair<uintptr_t, uintptr_t>> g_pop;   // item -> (popup, popup vtable) watched by the indicator thread
static void rebuild(uintptr_t item) {
    struct G { G() { g_rebuilding = true; } ~G() { g_rebuilding = false; } } guard;
    uintptr_t popup = 0; if (!rd(item + 0x2008, &popup, 8) || !popup) return; uintptr_t hide = vfn(popup, 0x50); if (hide) ((void (*)(uintptr_t))hide)(popup);
    ((void (*)(uintptr_t))(uintptr_t)(0x101c19f10 + mk_slide()))(item);
}
#define FLT(N, V) static void flt_##N(uintptr_t item) { g_type = V; if (g_log-- > 0) mk_log("P28 filter = %d", V); refresh_ind(item); rebuild(item); refresh_ind(item); }
FLT(all, 0) FLT(guided, 1) FLT(hyper, 2) FLT(ballistic, 3) FLT(nucballistic, 4) FLT(nuclear, 5) FLT(sam, 6)
#define QTY(N, V) static void qty_##N(uintptr_t item) { g_qty = V; if (g_log-- > 0) mk_log("P28 quantity = %d (0 = all)", V); refresh_ind(item); }
QTY(1, 1) QTY(5, 5) QTY(10, 10) QTY(all, 0)
static int family_of(uintptr_t v, std::string *namep) {
    uintptr_t T = 0, A = 0; if (!rd(v + 0x3e0, &T, 8) || !T) return -1; rd(T + 0x4f8, &A, 8); uintptr_t X = A ? A : T; uint8_t f[24]; if (!rd(X + 0x10, f, 24)) return -1; char buf[96] = {0};
    if (f[0] & 1) { uintptr_t d = 0; memcpy(&d, f + 16, 8); if (!d || !rd(d, buf, 90)) return -1; } else { memcpy(buf, f + 1, 22); }
    for (char *p = buf; *p; ++p) { if (*p >= 'A' && *p <= 'Z') *p += 32; if ((unsigned char)*p < 32) return -1; } std::string n = buf; if (namep) *namep = n; if (n.size() < 3) return -1;
    if (n.find("sam") != std::string::npos) return 6; if (n.find("hypersonic") != std::string::npos) return 2; if (n.find("nuclear_ballistic") != std::string::npos || n.find("nuclear ballistic") != std::string::npos) return 4;
    if (n.find("nuclear") != std::string::npos) return 5; if (n.find("ballistic") != std::string::npos) return 3; if (n.find("guided") != std::string::npos) return 1; return 0;
}
static bool in_picker_build() {   // is the caller FUN_101c19f10? (0x101c19f10 .. +1461)
    void *fr[8]; int n = backtrace(fr, 8); uintptr_t sl = mk_slide(); for (int i = 1; i < n; i++) { uintptr_t a = (uintptr_t)fr[i] - sl; if (a >= 0x101c19f10ULL && a < 0x101c19f10ULL + 1461) return true; } return false;
}
extern "C" {
// ---- the list of variants: filter by family
MK_ORIG(pk_list, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(pk_list, uintptr_t, (uintptr_t vec, uintptr_t E, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_pk_list(vec, E, c, d, e, f); if (!ui_on() || !pk_part("list") || !vec || !in_picker_build()) return r;
    uintptr_t data = 0; int n = 0; if (!rd(vec, &data, 8) || !rd(vec + 0xc, &n, 4) || !data || n < 1 || n > 4096) return r;
    static int logged = 0; if (logged < 40) { for (int i = 0; i < n && logged < 40; i++) { uintptr_t v = 0; if (!rd(data + 8 * (uintptr_t)i, &v, 8) || !v) continue; uint64_t m = 0; rd(v + 0x3f8, &m, 8); if (!(m & 0x1c00010000ULL)) continue;   // missile equipment types only
        std::string nm; int fam = family_of(v, &nm); mk_log("P28 missile variant %p +0x3f8=%llx family %d archetype '%s'", (void *)v, (unsigned long long)m, fam, nm.c_str()); logged++; } }
    if (!g_rebuilding) { g_type = 0; g_qty = 1; }   // a fresh opening starts with no filter and one wing per click
    if (g_type == 0) return r;
    int keep = 0; int unreadable = 0; for (int i = 0; i < n; i++) { uintptr_t v = 0; if (!rd(data + 8 * (uintptr_t)i, &v, 8)) continue; int fam = family_of(v, nullptr); if (fam < 0) { unreadable++; keep = -1; break; } }
    if (keep < 0) { if (g_log-- > 0) mk_log("P28 filter %d not applied: the archetype name could not be read (%d)", g_type, unreadable); return r; }
    for (int i = 0; i < n; i++) { uintptr_t v = 0; if (!rd(data + 8 * (uintptr_t)i, &v, 8)) continue; if (family_of(v, nullptr) == g_type) *(uint64_t *)(data + 8 * (uintptr_t)keep++) = v; }
    *(int32_t *)(vec + 0xc) = keep; if (g_log-- > 0) mk_log("P28 picker list filtered to family %d: %d of %d variants", g_type, keep, n); return r;
}
// ---- popup creation: bind the toolbar buttons
MK_ORIG(pk_setup, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(pk_setup, uintptr_t, (uintptr_t item, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_pk_setup(item, b, c, d, e, f); if (!ui_on() || !pk_part("setup") || !item) return r;
    if (!g_rebuilding) { g_type = 0; g_qty = 1; }   // a fresh picker starts with no filter and one wing per click
    uintptr_t popup = 0; if (!rd(item + 0x2008, &popup, 8) || !popup) return r;
    struct B { const char *n; uintptr_t h; } T[] = {{"mk_flt_all", (uintptr_t)flt_all}, {"mk_flt_guided", (uintptr_t)flt_guided}, {"mk_flt_hyper", (uintptr_t)flt_hyper}, {"mk_flt_ballistic", (uintptr_t)flt_ballistic}, {"mk_flt_nucballistic", (uintptr_t)flt_nucballistic}, {"mk_flt_nuclear", (uintptr_t)flt_nuclear}, {"mk_flt_sam", (uintptr_t)flt_sam},
        {"mk_qty_1", (uintptr_t)qty_1}, {"mk_qty_5", (uintptr_t)qty_5}, {"mk_qty_10", (uintptr_t)qty_10}, {"mk_qty_all", (uintptr_t)qty_all}};
    int ok = 0; for (auto &t : T) if (bind_button(popup, item, t.n, t.h)) ok++;
    { static const char *ind[11] = {"mk_ind_flt_all", "mk_ind_flt_guided", "mk_ind_flt_hyper", "mk_ind_flt_ballistic", "mk_ind_flt_nucballistic", "mk_ind_flt_nuclear", "mk_ind_flt_sam", "mk_ind_qty_1", "mk_ind_qty_5", "mk_ind_qty_10", "mk_ind_qty_all"};
      uintptr_t f = vfn(popup, 0x88); std::array<uintptr_t, 11> a; a.fill(0); if (f) for (int i = 0; i < 11; i++) { uintptr_t ic = ((find_fn)f)(popup, ind[i], (int)strlen(ind[i]), 1); if (ic && !(ic & 7)) a[i] = ic; } g_ind[item] = a; { int nf = 0; for (auto x : a) nf += x != 0; static int lg = 0; if (lg++ < 6) mk_log("P28 indicators found %d/11 (first %p, vt78 %p vt80 %p)", nf, (void *)a[0], a[0] ? (void *)vfn(a[0], 0x78) : 0, a[0] ? (void *)vfn(a[0], 0x80) : 0); } refresh_ind(item); { uintptr_t vt0 = 0; rd(popup, &vt0, 8); { std::lock_guard<std::mutex> lk(g_pm); g_pop[item] = {popup, vt0}; } static std::once_flag once; std::call_once(once, []() { std::thread([]() { for (;;) { usleep(150000); std::vector<uintptr_t> items; { std::lock_guard<std::mutex> lk(g_pm); for (auto &kv : g_pop) items.push_back(kv.first); } for (uintptr_t it : items) { std::pair<uintptr_t, uintptr_t> pv; { std::lock_guard<std::mutex> lk(g_pm); auto f = g_pop.find(it); if (f == g_pop.end()) continue; pv = f->second; } uintptr_t cur = 0, vt = 0; if (!rd(it + 0x2008, &cur, 8) || cur != pv.first || !rd(pv.first, &vt, 8) || vt != pv.second) { std::lock_guard<std::mutex> lk(g_pm); g_pop.erase(it); continue; } refresh_ind(it); } } }).detach(); }); } } static int shown = 0; if (shown++ < 3) mk_log("P28 picker popup %p of item %p: %d of %zu toolbar buttons bound", (void *)popup, (void *)item, ok, sizeof T / sizeof T[0]);
    return r;
}
// ---- the click on a missile card: assign it to one slot (original) or to many
MK_ORIG(pk_click, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(pk_click, uintptr_t, (uintptr_t item, uintptr_t variant, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    int q0 = g_qty; bool sh0 = shift_down();   // the click may rebuild the list, which resets the toolbar state
    uintptr_t wing = 0, base = 0; if (item) { rd(item + 0x2018, &wing, 8); rd(item + 0x68, &base, 8); }
    uintptr_t r = mkhook_orig_pk_click(item, variant, c, d, e, f);
    if (!ui_on() || !pk_part("click") || g_in_fill || !item || !base) return r;   // empty slot or an existing wing being re-picked
    bool all = sh0 || q0 == 0; int want = all ? 1000000 : q0; if (want <= 1) return r;
    uintptr_t sl = mk_slide(), G = 0; rd(0x10372bf00ULL + sl, &G, 8); if (!G) return r; int cnt = 0; rd(G + 0x4d8, &cnt, 4); uintptr_t ctx = cnt > 0 ? G + 0x4d8 : G + 0x4dc;
    int slots = ((int (*)(long))(uintptr_t)(0x1009e99a0 + sl))((long)base); int have = 0;
    uintptr_t pv = ((uintptr_t (*)(long, long))(uintptr_t)(0x1009ea270 + sl))((long)base, (long)ctx); if (pv) { int pn = 0; uintptr_t pd = 0; if (rd(pv + 0xc, &pn, 4) && rd(pv, &pd, 8) && pn > 0 && pn <= 16 && pd) for (int i = 0; i < pn; i++) { uintptr_t pool = 0; int wn = 0; if (rd(pd + 8 * (uintptr_t)i, &pool, 8) && pool && rd(pool + 0x34, &wn, 4) && wn > 0) have += wn; } }
    int free_slots = slots - have - (wing ? 0 : 1); if (free_slots < 0) free_slots = 0;   // the click above already posted one wing
    int extra = want - 1 < free_slots ? want - 1 : free_slots; if (g_log-- > 0) mk_log("P28 multi-assign: slots %d, wings %d, extra %d (qty %d%s)", slots, have, extra, q0, sh0 ? " + Shift" : "");
    g_in_fill = true; if (wing) *(uintptr_t *)(item + 0x2018) = 0;   /* act as an empty slot so each extra click creates a new wing */
    for (int i = 0; i < extra; i++) mkhook_orig_pk_click(item, variant, c, d, e, f);
    if (wing) *(uintptr_t *)(item + 0x2018) = wing; g_in_fill = false;
    return r;
}
}
