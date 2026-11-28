// Phase 10 (B2a): per-design missile capacity for launcher ships. After the game computes the composition capacity
// (FUN_1009e8760) a launcher design gets the flat NAir::MISSILE_LAUNCHER_CAPACITY (10) in obj+0x78 whatever its modules.
// This mod replaces that value with the design's submarine_carrier_size stat (= number of VLS cells; the stat lives at design+0x350,
// fixed point x100000). Everything is guarded: only kind 1 (launcher) objects of ship designs flagged as launchers, only when the
// game's own value is still the flat default, only for 1..4096 cells. Disable with MK_LAUNCHER_CAP=off. Evidence: plans/sub-missile-vls-phaseB1.md.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <mach/mach.h>
#include <mach/mach_vm.h>
extern "C" {
#include "modkit.h"
}
#include "defines_storage.h"
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static const uintptr_t D_CAP = 0x103728588;
typedef void *(*lookup_fn)(const void *key);   // FUN_10280ef30
typedef uint8_t (*flag_fn)(void *design);      // FUN_1009d8ca0 (launcher flag)
static std::set<uint64_t> logged;
// B2b experiment: the number of missile slots (rows of wings) is the global define NAir::MISSILE_LAUNCHER_SLOTS (1 in the MD playset).
// Raise it after the game loads its defines so launcher ships get several rows; the per-design capacity above still bounds the total.
// MK_LAUNCHER_SLOTS=<n> forces a global value (debug); the default 0 leaves the define untouched (per-design slots are used instead).
extern "C" {
MK_ORIG(load_defines, void, (int));
MK_HOOK(load_defines, void, (int arg)) {
    mkhook_orig_load_defines(arg);
    const char *e = getenv("MK_LAUNCHER_SLOTS"); int want = e ? atoi(e) : 0;
    const mk_define *d = mk_find_define("NAir", "MISSILE_LAUNCHER_SLOTS");
    // Missiles per launcher slot = size of one submarine missile wing (4). The game clamps this define to >= 10 when it is read from a
    // defines file ("Value 4 is too small; clamping"), so it is written natively after loading. MK_LAUNCHER_PER_SLOT overrides; 0 = untouched.
    const char *e2 = getenv("MK_LAUNCHER_PER_SLOT"); int per = e2 ? atoi(e2) : 4;
    const mk_define *dc = mk_find_define("NAir", "MISSILE_LAUNCHER_CAPACITY");
    if (per > 0 && dc) { int old = (int)mk_define_get(dc, mk_slide()); mk_define_set(dc, mk_slide(), per); mk_log("P10 NAir::MISSILE_LAUNCHER_CAPACITY %d -> %d", old, (int)mk_define_get(dc, mk_slide())); }
    if (want > 0 && d) { int old = (int)mk_define_get(d, mk_slide()); mk_define_set(d, mk_slide(), want); mk_log("P10 NAir::MISSILE_LAUNCHER_SLOTS %d -> %d", old, (int)mk_define_get(d, mk_slide())); }
}
}

// ---- per-design slots (B2b): rows of missile wings = ceil(cells / MISSILE_LAUNCHER_CAPACITY), applied to the 7 readers of the global
// NAir::MISSILE_LAUNCHER_SLOTS define by swapping the define for the duration of each call (UI thread; restored on return).
static const uintptr_t D_SLOTS = 0x103728578;
// Safe re-implementation of FUN_1009d8ca0 (design is a missile launcher) + FUN_1011e1480 (module-list mask test): every pointer is read with
// mach_vm_read, so an object that is not a full ship design (e.g. the argument of window.SetDesign on the missile-assignment screen) cannot crash.
static bool real_carrier(uintptr_t ship);
static bool design_is_launcher(void *x) {
    uintptr_t a = (uintptr_t)x; uint8_t fl = 0;
    if (!a || (a & 7) || !rd(a + 0x5f4, &fl, 1)) return false;
    if (real_carrier(a)) return false;
    if (fl & 0x20) return true;
    int32_t n = 0; uintptr_t arr = 0;
    if (!rd(a + 0x40 + 0x2c, &n, 4) || !rd(a + 0x40 + 0x20, &arr, 8) || n < 1 || n > 256 || !arr) return false;
    for (int i = 0; i < n; i++) {
        uintptr_t ent[2]; uint64_t m = 0;
        if (!rd(arr + 16 * (uintptr_t)i, ent, 16) || !ent[0] || !rd(ent[0] + 0x3f8, &m, 8)) return false;
        if ((m & 0x2000000000ULL) && (int64_t)ent[1] > 0) return true;
    }
    return false;
}
// Cells of a launcher design: strike cells (submarine_carrier_size, index 73 at +0x350) + anti-air cells (strategic_attack, index 71 at +0x340, used as the AA-cell capacity by surface VLS ammo modules).
static int64_t design_cells(void *x) { int64_t a = 0, b = 0; if (!rd((uintptr_t)x + 0x350, &a, 8)) return -1; rd((uintptr_t)x + 0x340, &b, 8); if (a < 0) a = 0; if (b < 0) b = 0; return (a + b) / 100000; }
static int slots_for_design(void *x) {
    if (!x || !design_is_launcher(x)) return -1;
    int64_t cells = design_cells(x); int per = 0; if (cells < 1 || cells > 4096 || !rd(D_CAP + mk_slide(), &per, 4) || per < 1) return -1;
    int s = (int)((cells + per - 1) / per); return s < 1 ? 1 : (s > 256 ? 256 : s);
}
static void *design_by_key(uint32_t k0, uint32_t k1) { if (!k0 && !k1) return nullptr; uint32_t key[2] = {k0, k1}; return ((lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(key); }
static void *design_of_window(uintptr_t win) { uint32_t k0 = 0, k1 = 0; if (!win || !rd(win + 0x93c, &k0, 4) || !rd(win + 0x940, &k1, 4)) return nullptr; return design_by_key(k0, k1); }
static void *design_of_comp(uintptr_t obj) { uint8_t b[0x80]; if (!obj || !rd(obj, b, sizeof b) || *(int32_t *)(b + 0x7c) != 1 || *(uintptr_t *)(b + 0x68) != 0) return nullptr; return design_by_key(*(uint32_t *)(b + 0x60), *(uint32_t *)(b + 0x64)); }
struct SlotSwap { int *p; int old; bool on; SlotSwap(void *design) : p((int *)(D_SLOTS + mk_slide())), old(0), on(false) { int s = slots_for_design(design); if (s > 0) { old = *p; *p = s; on = true; } } ~SlotSwap() { if (on) *p = old; } };
static std::set<int> logged_slots;
static void note_slots(void *design) { int s = slots_for_design(design); if (s > 0 && logged_slots.size() < 50 && logged_slots.insert(s).second) mk_log("P10 per-design slots in use: %d", s); }
#define SLOT_HOOK(name, design_expr) \
    MK_ORIG(name, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t)); \
    MK_HOOK(name, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) { \
        void *dsg = (design_expr); note_slots(dsg); SlotSwap sw(dsg); return mkhook_orig_##name(a, b, c, d); }
extern "C" {
SLOT_HOOK(ui_tooltip, design_of_window(a))        // 0x10200d250 window vfn16
SLOT_HOOK(ui_setdesign, (void *)b)                 // 0x10200cbd0 (window, design)
SLOT_HOOK(ui_refresh, design_of_window(a))         // 0x10200c890 window vfn2
SLOT_HOOK(ui_limits, design_of_window(a))          // 0x10200c170
SLOT_HOOK(ui_entries, (void *)c)                   // 0x10200c6c0 (out, ?, design)
SLOT_HOOK(comp_list, design_of_comp(c))            // 0x1009f8c30 (?, ?, composition object, ?)
MK_ORIG(comp_slots, int, (uintptr_t));
MK_HOOK(comp_slots, int, (uintptr_t obj)) {
    uintptr_t ra = (uintptr_t)__builtin_return_address(0) - mk_slide(); int r = mkhook_orig_comp_slots(obj); int s = slots_for_design(design_of_comp(obj));
    // the Air Wings by Base block builder (FUN_101c099e0, 1706 bytes) appends one empty "Select a rocket" row per unused slot of a launcher base (slots - rows): answer 0 there so no filler rows are added (owner 2026-11-27)
    if (ra >= 0x101c099e0 && ra < 0x101c099e0 + 1706) { const char *u = getenv("MK_UI"), *w = getenv("MK_WW"); int k = -1; if (!(u && !strcmp(u, "off")) && !(w && (!strcmp(w, "off") || !strcmp(w, "log"))) && obj && rd(obj + 0x7c, &k, 4) && k == 1) return 0; }
    return s > 0 ? s : r;
}   // 0x1009e99a0
}
extern "C" {
MK_ORIG(comp_cap, void, (uintptr_t));
// A ship with a real hangar (carrier hull flag +0x5f2 bit 0x40, or carrier_size stat 72 > 0 at +0x348) must never be a launcher: a launcher base ignores the hangar and refuses aircraft wings.
static bool real_carrier(uintptr_t ship) {
    uint8_t f = 0; int64_t cs = 0; if (!rd(ship + 0x5f2, &f, 1)) return false; if (f & 0x40) return true; return rd(ship + 0x348, &cs, 8) && cs > 0;
}
MK_HOOK(comp_cap, void, (uintptr_t obj)) {
    if (getenv("MK_CARRIER_REPAIR") && !strcmp(getenv("MK_CARRIER_REPAIR"), "unsafe")) {   // DISABLED by default (crash 2026-11-17 05:39): flipping kind in place leaves the base in the country's launcher list (FUN_1009ec680) instead of the hangar list (FUN_1009ec880); when the ship is destroyed the stale entry dangles and the daily country update (FUN_1001c4880 -> FUN_1009f15e0) crashes
        uint8_t b0[0x90]; if (obj && rd(obj, b0, sizeof b0)) { int32_t kind0 = *(int32_t *)(b0 + 0x7c); uintptr_t p68 = *(uintptr_t *)(b0 + 0x68); uint32_t key0[2] = {*(uint32_t *)(b0 + 0x60), *(uint32_t *)(b0 + 0x64)};
            if (kind0 == 1 && p68 == 0 && (key0[0] || key0[1])) { void *sh = ((lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(key0);
                if (sh && real_carrier((uintptr_t)sh)) { *(int32_t *)(obj + 0x7c) = 0; uint64_t m = *(uint64_t *)(b0 + 0x88); if ((m & 0x10036fc00ULL) != 0x10036fc00ULL) *(uint64_t *)(obj + 0x88) = m | 0x10036fc00ULL;
                    static int n = 0; if (n < 40 && n++ >= 0) mk_log("P10 carrier hangar restored: ship %p (base %p) was a launcher base", sh, (void *)obj); } } } }
    mkhook_orig_comp_cap(obj);
    static const bool off = getenv("MK_LAUNCHER_CAP") && !strcmp(getenv("MK_LAUNCHER_CAP"), "off");
    if (off || !obj) return;
    uintptr_t s = mk_slide(); uint8_t b[0x80];
    if (!rd(obj, b, sizeof b)) return;
    uint32_t key[2] = {*(uint32_t *)(b + 0x60), *(uint32_t *)(b + 0x64)}; uintptr_t p68 = *(uintptr_t *)(b + 0x68);
    int32_t cap = *(int32_t *)(b + 0x78), kind = *(int32_t *)(b + 0x7c);
    if (kind != 1 || p68 != 0 || (!key[0] && !key[1])) return;
    int flat = 0; if (!rd(D_CAP + s, &flat, 4) || cap != flat) return;                  // only the game's flat default
    void *d = ((lookup_fn)(uintptr_t)(0x10280ef30 + s))(key); if (!d) return;
    if (!design_is_launcher(d)) return;
    int64_t cells = design_cells(d); if (cells < 1 || cells > 4096) return;
    *(int32_t *)(obj + 0x78) = (int32_t)cells;
    uint64_t k = ((uint64_t)key[0] << 32 | key[1]) ^ ((uint64_t)cells << 48);
    if (logged.size() < 500 && logged.insert(k).second) mk_log("P10 launcher design {%u,%u}: capacity %d -> %lld (cells)", key[0], key[1], cap, (long long)cells);
}
}
// IsCarrier guard (crash 2026-11-17 01:52, FUN_100acdf00 -> FUN_1009e9ee0): the game assumes every ship for which IsCarrier (FUN_1009d7ba0) is true owns a CAirBase (ship+0x6f8)
// and dereferences it. Converting the surface VLS modules into launchers makes IsCarrier true for ships whose saved state has no air base (453 ships in the test save), so a
// UI path that lists carriers crashed. A ship (vtable CShip) without a valid air base is never a carrier for the engine.
extern "C" {
MK_ORIG(is_carrier, uint8_t, (uintptr_t));
MK_HOOK(is_carrier, uint8_t, (uintptr_t ship)) {
    uint8_t r = mkhook_orig_is_carrier(ship);
    if (!r) return r;
    uint64_t vt = 0; if (!rd(ship, &vt, 8) || vt != 0x10351a380ULL + mk_slide()) return r;      // only CShip objects (designs are other classes and have no air base)
    uint64_t base = 0; if (rd(ship + 0x6f8, &base, 8) && base > 0x10000 && !(base & 7)) return r;
    static int n = 0; if (n < 5 && n++ >= 0) mk_log("P10 IsCarrier(ship %p) answered false: the ship has no air base", (void *)ship);
    return 0;
}
}

// Never report a real carrier as a missile launcher (FUN_1009d8ca0): base creation, capacity, wing rules and UI all follow this answer.
extern "C" {
MK_ORIG(launcher_flag, uint8_t, (uintptr_t));
MK_HOOK(launcher_flag, uint8_t, (uintptr_t x)) { uint8_t r = mkhook_orig_launcher_flag(x); if (r && x && !(x & 7) && real_carrier(x)) return 0; return r; }
}

// ---- Self-test, run by the loader right after the dylibs of this plugin are opened (before any hook is bound). It checks that the executable still looks like the build
// these offsets were measured on: the vtables of the classes we cast to must point into the executable, and the define storage we write must hold a plausible value.
// If it fails, the loader keeps every hook of this plugin on the game's original behaviour and `mk_status` / modkit.log say why.
extern "C" __attribute__((visibility("default"))) int nf_selftest(char *msg, size_t cap) {
    const uintptr_t s = mk_slide(), lo = 0x100000000ULL + s, hi = 0x104000000ULL + s;
    struct V { const char *n; uintptr_t a; } vt[] = {{"CShip", 0x10351a380}, {"CAirBase", 0x10351a668}, {"CCountryAirContainer", 0x10351a5e8}, {"CAirWing", 0x1034ac5f8}, {"CAirWingPool", 0x1034ac6c0}, {"CEquipmentVariant", 0x10357de88}};
    for (auto &v : vt) { uint64_t w = 0; if (!rd(v.a + s, &w, 8) || w < lo || w >= hi) { snprintf(msg, cap, "vtable %s at 0x%lx does not point into the executable (got 0x%llx): this is not the build the offsets were measured on", v.n, (unsigned long)v.a, (unsigned long long)w); return 1; } }
    int cap_now = -1; if (!rd(D_CAP + s, &cap_now, 4) || cap_now < 0 || cap_now > 4096) { snprintf(msg, cap, "NAir::MISSILE_LAUNCHER_CAPACITY storage at 0x%lx holds %d (expected 0..4096; it is 0 until the defines load)", (unsigned long)D_CAP, cap_now); return 2; }
    snprintf(msg, cap, "6 vtables inside the executable, launcher capacity storage = %d (defines not loaded yet)", cap_now); return 0;
}
