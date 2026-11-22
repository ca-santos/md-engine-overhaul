// Phase 12 (research, observe-only): which CNavalCombatant methods run during a naval combat and what stats the combatant holds.
// Wraps 12 methods (pass-through) and logs, deduplicated per (method, hg, lg, torpedo, sub_attack), the combatant's attack stats
// (stat array at combatant+0x180, index i at +0x180+8*i, fixed x100000: lg=25 @0x248, hg=27 @0x258, torpedo=29 @0x268, sub_attack=30 @0x270;
// the design pointer is at +0x130). Counters per method are summarised every 200 calls. Writes nothing.
// Object map (read-only, mach_vm_read only): the first time a combatant is seen, every pointer-like qword of the object is logged with the vtable
// address of what it points to ("P12 obj"), one level deeper for the first few combatants ("P12 obj2"), to find combatant -> ship -> missile wings.
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <mutex>
#include <mach/mach.h>
#include <mach/mach_vm.h>
extern "C" {
#include "modkit.h"
}
#include "mk_sdk.h"
#include "amph_bridge.h"
static std::recursive_mutex g_combat_mx;
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static std::map<std::string, long> calls; static std::set<std::string> seen; static long total = 0, budget = 3000;
static void maybe_dump(uintptr_t self);
static void note(const char *name, uintptr_t self, uintptr_t b, uintptr_t c) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    calls[name]++; total++; maybe_dump(self);
    int64_t lg = 0, hg = 0, hap = 0, tor = 0, sub = 0; uintptr_t design = 0; uint8_t vt[8];
    rd(self + 0x248, &lg, 8); rd(self + 0x258, &hg, 8); rd(self + 0x260, &hap, 8); rd(self + 0x268, &tor, 8); rd(self + 0x270, &sub, 8); rd(self + 0x130, &design, 8);
    char l[300]; snprintf(l, sizeof l, "%s lg=%.2f hg=%.2f hgap=%.2f torp=%.2f sub=%.2f design=%p", name, lg / 100000.0, hg / 100000.0, hap / 100000.0, tor / 100000.0, sub / 100000.0, (void *)design);
    std::string key = l; if (budget > 0 && seen.insert(key).second) { budget--; mk_log("P12 %s self=%p b=%p c=%p", l, (void *)self, (void *)b, (void *)c); }
    if (total % 200 == 0) { std::string s; for (auto &kv : calls) s += kv.first + "=" + std::to_string(kv.second) + " "; mk_log("P12 counters: %s", s.c_str()); }
}

static std::set<uintptr_t> dumped; static int dump_level2 = 0;
static bool in_bin(uint64_t w) { uintptr_t sl = mk_slide(); return w >= 0x100000000ULL + sl && w < 0x104000000ULL + sl; }
static bool ptr_like(uint64_t v) { return v > 0x10000 && v < 0x7fffffffffffULL && !(v & 7); }
// log (offset, pointee, vtable-of-pointee) for every pointer-like qword in [base, base+len)
static void map_object(const char *tag, uintptr_t base, size_t len, int depth) {
    uintptr_t sl = mk_slide();
    for (size_t off = 0; off < len; off += 8) {
        uint64_t v = 0; if (!rd(base + off, &v, 8) || !ptr_like(v)) continue;
        uint64_t w = 0; if (!rd(v, &w, 8)) continue;
        if (in_bin(w)) {
            mk_log("P12 %s base=%p +0x%zx -> %p vtable=0x%llx", tag, (void *)base, off, (void *)v, (unsigned long long)(w - sl));
            if (depth > 0 && off != 0x130) map_object("obj2", v, 0x200, depth - 1);
        }
    }
}

// The combatant (a whole SIDE of the combat, not one ship) holds 7 pdx vectors: data pointer at (alloc_off-0x10), element count (int) at (alloc_off-4),
// alloc_off = 0x30 0x78 0xa8 0xc8 0xf0 0x108 0x120. Log each count and the first entries (16-byte elements: 2 qwords) plus the vtable of any pointee,
// and map the first pointee object of the first non-empty vectors (candidate ship / unit). Read-only.

// Generic pdx-vector scan: a vector's allocator pointer == the global allocator object (0x103716410); data ptr at (off-0x10), int count at (off-4).
// Logs every non-empty vector found in [base, base+len) with its first elements (16-byte stride: 2 qwords + vtable of pointees) and, while depth > 0,
// maps the first pointee object and scans its vectors too. Read-only.
static int gscan_budget = 400;
static void scan_vectors(const char *tag, uintptr_t base, size_t len, int depth) {
    uintptr_t sl = mk_slide(); const uint64_t ALLOC = 0x103716410ULL + sl;
    for (size_t off = 0x10; off < len && gscan_budget > 0; off += 8) {
        uint64_t a = 0; if (!rd(base + off, &a, 8) || a != ALLOC) continue;
        int n = 0; uint64_t data = 0; rd(base + off - 4, &n, 4); rd(base + off - 0x10, &data, 8);
        if (n < 1 || n > 100000 || !ptr_like(data)) continue;
        gscan_budget--; mk_log("P12 gvec %s base=%p vec_off=0x%zx n=%d data=%p", tag, (void *)base, off - 0x10, n, (void *)data);
        for (int i = 0; i < n && i < 2; i++) {
            uint64_t q[2] = {0, 0}; if (!rd(data + 16 * (uint64_t)i, q, 16)) break;
            uint64_t w0 = 0, w1 = 0; if (ptr_like(q[0])) rd(q[0], &w0, 8); if (ptr_like(q[1])) rd(q[1], &w1, 8);
            gscan_budget--; mk_log("P12 gent %s base=%p vec_off=0x%zx [%d] q0=0x%llx vt0=0x%llx q1=0x%llx vt1=0x%llx", tag, (void *)base, off - 0x10, i, (unsigned long long)q[0], in_bin(w0) ? (unsigned long long)(w0 - sl) : 0ULL, (unsigned long long)q[1], in_bin(w1) ? (unsigned long long)(w1 - sl) : 0ULL);
            if (i == 0 && depth > 0 && ptr_like(q[0]) && in_bin(w0)) { map_object("gobj", (uintptr_t)q[0], 0x300, 0); scan_vectors("sub", (uintptr_t)q[0], 0x400, depth - 1); }
        }
    }
}
static int group_scans = 0;
static int vec_maps = 0;
static void dump_vectors(uintptr_t self) {
    static const int allocs[7] = {0x30, 0x78, 0xa8, 0xc8, 0xf0, 0x108, 0x120};
    uintptr_t sl = mk_slide();
    for (int k = 0; k < 7; k++) {
        int n = 0; uint64_t data = 0; rd(self + allocs[k] - 4, &n, 4); rd(self + allocs[k] - 0x10, &data, 8);
        mk_log("P12 vec self=%p v%d data_off=0x%x n=%d data=%p", (void *)self, k, allocs[k] - 0x10, n, (void *)data);
        if (n < 1 || n > 4096 || !ptr_like(data)) continue;
        for (int i = 0; i < n && i < 3; i++) {
            uint64_t q[2] = {0, 0}; if (!rd(data + 16 * (uint64_t)i, q, 16)) break;
            uint64_t w0 = 0, w1 = 0; if (ptr_like(q[0])) rd(q[0], &w0, 8); if (ptr_like(q[1])) rd(q[1], &w1, 8);
            mk_log("P12 vecent self=%p v%d [%d] q0=0x%llx vt0=0x%llx q1=0x%llx vt1=0x%llx", (void *)self, k, i, (unsigned long long)q[0], in_bin(w0) ? (unsigned long long)(w0 - sl) : 0ULL, (unsigned long long)q[1], in_bin(w1) ? (unsigned long long)(w1 - sl) : 0ULL);
            if (i == 0 && vec_maps < 8 && ptr_like(q[0]) && in_bin(w0)) { vec_maps++; map_object("ent", (uintptr_t)q[0], 0x300, 0); }
            if (i == 0 && k == 4 && group_scans < 2 && ptr_like(q[0]) && in_bin(w0)) { group_scans++; scan_vectors("grp", (uintptr_t)q[0], 0x600, 2); }
        }
    }
}
static void maybe_dump(uintptr_t self) {
    if (!self || dumped.size() >= 40 || !dumped.insert(self).second) return;
    uint64_t vt = 0; if (!rd(self, &vt, 8) || !in_bin(vt)) return;   // only real objects (first qword = a vtable)
    mk_log("P12 obj-new self=%p vtable=0x%llx", (void *)self, (unsigned long long)(vt - mk_slide()));
    int deep = dump_level2 < 6 ? 1 : 0; if (deep) dump_level2++;
    map_object("obj", self, 0x2c0, deep);
    dump_vectors(self);
}

// ---- Phase 14 (research): per-ship view of a combat side. Members of the side's groups (self+0xe0 data / +0xec count; group+8 members / +0x14 count; member+8 = ship key
// {k0,k1} resolved with the game's lookup FUN_10280ef30) -> CShip (name +0x7c8->+0x58, id +0xc, strength +0x6c0, org +0x6c8, own stat array at +0x108+8*i: lg 25 @0x1d0,
// hg 27 @0x1e0, torpedo 29 @0x1f0, sub 30 @0x1f8) and the ship's missile count (CAirBase +0x6f8 -> slot[tag] CCountryAirContainer -> +0xb8 vec -> CAirWingPool -> +0x28 vec -> sum of wing+0x74).
typedef void *(*lookup_fn14)(const void *key);
static std::string rstr14(uintptr_t a) {
    uint8_t f[24]; if (!rd(a, f, 24)) return ""; char buf[80] = {0};
    if (f[0] & 1) { uint64_t len = 0, d = 0; memcpy(&len, f + 8, 8); memcpy(&d, f + 16, 8); if (!ptr_like(d) || len > 70) return ""; rd(d, buf, (size_t)len); }
    else { size_t len = f[0] >> 1; if (len > 22) return ""; memcpy(buf, f + 1, len); }
    for (char *q = buf; *q; ++q) if ((unsigned char)*q < 32) *q = '?';
    return buf;
}
// Missiles on a ship: returns -1 if the path is unreadable, 0 if the ship has no pool, else the sum of the wing counts.
static long ship_missiles(uintptr_t ship, int *npool_out = nullptr) {
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return -1;
    uint64_t slots = 0; int sc = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &sc, 4) || !ptr_like(slots) || sc < 1 || sc > 4096) return -1;
    long total = 0; int npool = 0;
    for (int k = 0; k < sc; k++) {
        uint64_t cc = 0; if (!rd(slots + 8 * (uint64_t)k, &cc, 8) || !ptr_like(cc)) continue;
        uint64_t pd = 0; int pn = 0; if (!rd(cc + 0xb8, &pd, 8) || !rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !ptr_like(pd)) continue;
        for (int pi = 0; pi < pn; pi++) {
            uint64_t pool = 0, vt = 0; if (!rd(pd + 8 * (uint64_t)pi, &pool, 8) || !ptr_like(pool) || !rd(pool, &vt, 8) || vt != 0x1034ac6c0ULL + mk_slide()) continue;
            uint64_t wd = 0; int wn = 0; rd(pool + 0x28, &wd, 8); rd(pool + 0x34, &wn, 4); if (wn < 1 || wn > 4096 || !ptr_like(wd)) continue; npool++;
            for (int i = 0; i < wn; i++) { uint64_t wp = 0; int cnt = 0; if (!rd(wd + 8 * (uint64_t)i, &wp, 8) || !ptr_like(wp)) continue; rd(wp + 0x74, &cnt, 4); if (cnt > 0 && cnt < 1000000) total += cnt; }
        }
    }
    if (npool_out) *npool_out = npool; return total;
}
static std::map<uintptr_t, long> side_rounds; static int p14_budget = 1500;
static void dump_side(uintptr_t self, const char *why) {
    if (p14_budget <= 0) return; uintptr_t sl = mk_slide();
    int64_t hg = 0, lg = 0, tor = 0, sub = 0, init = 0, dealt = 0; rd(self + 0x258, &hg, 8); rd(self + 0x248, &lg, 8); rd(self + 0x268, &tor, 8); rd(self + 0x270, &sub, 8); rd(self + 0x170, &init, 8); rd(self + 0x178, &dealt, 8);
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4);
    int nships = 0, nmiss = 0; long sum_hg = 0, sum_lg = 0, sum_t = 0; long sum_missiles = 0;
    std::string lines; 
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) {
        uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue;
        uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) {
            uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue;
            uint32_t key[2] = {0, 0}; rd(mem + 8, key, 8); if (!key[0] && !key[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(key); if (!ptr_like(ship)) continue;
            int64_t sg = 0, sl_ = 0, st = 0, sstr = 0, sorg = 0; rd(ship + 0x1e0, &sg, 8); rd(ship + 0x1d0, &sl_, 8); rd(ship + 0x1f0, &st, 8); rd(ship + 0x6c0, &sstr, 8); rd(ship + 0x6c8, &sorg, 8);
            int sid = 0, state = 0; rd(ship + 0xc, &sid, 4); rd(mem + 0xc0, &state, 4); uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); std::string name = ptr_like(nmo) ? rstr14(nmo + 0x58) : "";
            int np = 0; long ms = ship_missiles(ship, &np); nships++; sum_hg += sg; sum_lg += sl_; sum_t += st; if (ms > 0) { nmiss++; sum_missiles += ms; }
            if (nships <= 30) { char b[260]; snprintf(b, sizeof b, "  ship %p id=%d '%s' state=%d str=%.1f org=%.1f hg=%.2f lg=%.2f torp=%.2f missiles=%ld pools=%d\n", (void *)ship, sid, name.c_str(), state, sstr / 100000.0, sorg / 100000.0, sg / 100000.0, sl_ / 100000.0, st / 100000.0, ms, np); lines += b; }
        }
    }
    p14_budget--; mk_log("P14 side %s %p: stat hg=%.2f lg=%.2f torp=%.2f sub=%.2f | init_strength=%.1f total_dealt=%.1f | groups=%d ships=%d (with missiles %d, total missiles %ld) sum_ship_hg=%.2f sum_ship_lg=%.2f sum_ship_torp=%.2f",
        why, (void *)self, hg / 100000.0, lg / 100000.0, tor / 100000.0, sub / 100000.0, init / 100000.0, dealt / 100000.0, gn, nships, nmiss, sum_missiles, sum_hg / 100000.0, sum_lg / 100000.0, sum_t / 100000.0);
    size_t pos = 0; while (pos < lines.size() && p14_budget > 0) { size_t e = lines.find('\n', pos); if (e == std::string::npos) break; p14_budget--; mk_log("P14 %s", lines.substr(pos, e - pos).c_str()); pos = e + 1; }
}

// ---- Phase 15: missile rules in naval combat (acts on each launcher ship's OWN attack stats, only while its side is in combat; restored afterwards).
//   R4  a launcher ship (design flagged as missile launcher) holding 0 real missiles loses its missile attack (lg and hg stats -> 0) for the combat;
//   buff a launcher ship holding >= 1 real missile has lg and hg multiplied by MK_MISSILE_BUFF (default 3.0);
//   R5  each such ship consumes ONE real missile per combat (first wing of its pool with count > 0 is decremented by 1), never below MK_MISSILE_RESERVE (default 0 kept).
// Disable with MK_MISSILE_RULES=off. Everything is logged as "P15 ..." lines. The ships' stat arrays are not saved in save games (CShip's writer has no stat fields),
// and the original values are restored when the side's combat ends (vfn12) or after 8 s without a round of that side.
#include <chrono>
static bool launcher_ship(uintptr_t a) {   // same test as FUN_1009d8ca0 + FUN_1011e1480 with guarded reads
    uint8_t fl = 0; if (!ptr_like(a) || !rd(a + 0x5f4, &fl, 1)) return false;
    if (fl & 0x20) return true;
    int32_t n = 0; uint64_t arr = 0; if (!rd(a + 0x6c, &n, 4) || !rd(a + 0x60, &arr, 8) || n < 1 || n > 256 || !ptr_like(arr)) return false;
    for (int i = 0; i < n; i++) { uint64_t ent[2]; uint64_t m = 0; if (!rd(arr + 16 * (uint64_t)i, ent, 16) || !ent[0] || !rd(ent[0] + 0x3f8, &m, 8)) return false; if ((m & 0x2000000000ULL) && (int64_t)ent[1] > 0) return true; }
    return false;
}
static bool consume_missile(uintptr_t ship, long *before) {   // decrement the first non-empty wing of the ship's pool by one
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return false;
    uint64_t slots = 0; int sc = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &sc, 4) || !ptr_like(slots) || sc < 1 || sc > 4096) return false;
    for (int k = 0; k < sc; k++) {
        uint64_t cc = 0; if (!rd(slots + 8 * (uint64_t)k, &cc, 8) || !ptr_like(cc)) continue;
        uint64_t pd = 0; int pn = 0; if (!rd(cc + 0xb8, &pd, 8) || !rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !ptr_like(pd)) continue;
        for (int pi = 0; pi < pn; pi++) {
            uint64_t pool = 0, vt = 0; if (!rd(pd + 8 * (uint64_t)pi, &pool, 8) || !ptr_like(pool) || !rd(pool, &vt, 8) || vt != 0x1034ac6c0ULL + mk_slide()) continue;
            uint64_t wd = 0; int wn = 0; rd(pool + 0x28, &wd, 8); rd(pool + 0x34, &wn, 4); if (wn < 1 || wn > 4096 || !ptr_like(wd)) continue;
            for (int i = 0; i < wn; i++) { uint64_t wp = 0; int cnt = 0; if (!rd(wd + 8 * (uint64_t)i, &wp, 8) || !ptr_like(wp)) continue; rd(wp + 0x74, &cnt, 4);
                if (cnt > 0 && cnt < 1000000) { *before = cnt; int nv = cnt - 1; *(int *)(wp + 0x74) = nv; return true; } }
        }
    }
    return false;
}

static bool owned_by_player(uintptr_t ship) {
    int pc = mk::player_country(); if (pc <= 0) return false;
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return false;
    uint64_t slots = 0; int sc = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &sc, 4) || !ptr_like(slots) || pc >= sc) return false;
    uint64_t cc = 0; return rd(slots + 8 * (uint64_t)pc, &cc, 8) && ptr_like(cc);
}
struct SavedShip { uintptr_t ship; int64_t lg, hg, nlg, nhg; };
struct SideRules { std::vector<SavedShip> saved; std::set<uintptr_t> consumed; std::chrono::steady_clock::time_point last; bool applied = false; };
static std::map<uintptr_t, SideRules> g_rules; static int p15_budget = 600;
static bool rules_enabled() { static const bool off = getenv("MK_MISSILE_RULES") && !strcmp(getenv("MK_MISSILE_RULES"), "off"); return !off; }
static double buff_factor() { static double k = getenv("MK_MISSILE_BUFF") ? atof(getenv("MK_MISSILE_BUFF")) : 3.0; return k; }
static void restore_side(uintptr_t side, const char *why) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_rules.find(side); if (it == g_rules.end()) return;
    for (auto &sv : it->second.saved) { if (ptr_like(sv.ship)) { int64_t t; if (rd(sv.ship + 0x1d0, &t, 8)) { *(int64_t *)(sv.ship + 0x1d0) = sv.lg; *(int64_t *)(sv.ship + 0x1e0) = sv.hg; } } }
    if (p15_budget-- > 0) mk_log("P15 restore side %p (%s): %zu ships", (void *)side, why, it->second.saved.size());
    it->second.saved.clear(); it->second.applied = false;
}
static void sweep_stale(uintptr_t except) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto now = std::chrono::steady_clock::now();
    for (auto &kv : g_rules) if (kv.first != except && kv.second.applied && std::chrono::duration_cast<std::chrono::seconds>(now - kv.second.last).count() > 8) restore_side(kv.first, "stale");
}
static void apply_rules(uintptr_t self) {
    if (!rules_enabled()) return; uintptr_t sl = mk_slide();
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    SideRules &R = g_rules[self]; R.last = std::chrono::steady_clock::now();
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4); double K = buff_factor();
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) {
        uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue;
        uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) {
            uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue;
            uint32_t key[2] = {0, 0}; rd(mem + 8, key, 8); if (!key[0] && !key[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(key); if (!ptr_like(ship) || !launcher_ship(ship) || !owned_by_player(ship)) continue;
            bool already = false; for (auto &sv : R.saved) if (sv.ship == ship) { already = true; break; } if (already) continue;
            long ms = ship_missiles(ship); if (ms < 0) continue;
            int64_t lg = 0, hg = 0; if (!rd(ship + 0x1d0, &lg, 8) || !rd(ship + 0x1e0, &hg, 8)) continue;
            R.saved.push_back({ship, lg, hg, lg, hg});
            int64_t nlg = lg, nhg = hg; long before = ms, after = ms; bool used = false;
            if (ms <= 0) { nlg = 0; nhg = 0; }
            else { nlg = (int64_t)(lg * K); nhg = (int64_t)(hg * K);
                if (!R.consumed.count(ship) && consume_missile(ship, &before)) { R.consumed.insert(ship); used = true; after = ship_missiles(ship); } }
            R.saved.back().nlg = nlg; R.saved.back().nhg = nhg; *(int64_t *)(ship + 0x1d0) = nlg; *(int64_t *)(ship + 0x1e0) = nhg; R.applied = true;
            uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); std::string name = ptr_like(nmo) ? rstr14(nmo + 0x58) : "";
            if (p15_budget-- > 0) mk_log("P15 ship '%s' %p missiles=%ld %s: lg %.2f -> %.2f hg %.2f -> %.2f%s", name.c_str(), (void *)ship, ms, ms <= 0 ? "(none: missile attack removed)" : "(buff)", lg / 100000.0, nlg / 100000.0, hg / 100000.0, nhg / 100000.0, used ? " | consumed 1 missile" : "");
            if (used && p15_budget-- > 0) mk_log("P15   missiles left on '%s': %ld", name.c_str(), after);
        }
    }
}


// Experiment: which object holds the attack values the combat really uses? SCachedInfo (inline at member+0x18) has `ship` ref at +0x30 and `equipment_variant`
// ref at +0x48 (2 x int32 keys). Log the resolved variant per member group, and with MK_EXPERIMENT=variant10 multiply its attack stats (lg +0x1d0, hg +0x1e0, torp +0x1f0,
// sub +0x1f8) by 10 for the duration of the side's combat (restored at the end). Shared variants are touched once.
struct SavedVar { uintptr_t obj; int64_t v[4]; };
static std::map<uintptr_t, std::vector<SavedVar>> g_vars; static int p16_budget = 200;
static void probe_variants(uintptr_t self) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    uintptr_t sl = mk_slide(); static const int offs[4] = {0x1d0, 0x1e0, 0x1f0, 0x1f8}; const uint64_t VT_VARIANT = 0x10357de88ULL + sl;
    bool exp = getenv("MK_EXPERIMENT") && !strcmp(getenv("MK_EXPERIMENT"), "variant10") && g_rules.count(self) && !g_rules[self].saved.empty();
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4); std::set<uintptr_t> done; std::set<uint64_t> tried; int logged = 0, members_scanned = 0;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) {
        uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue;
        uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn && members_scanned < 40; m++) {
            uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; members_scanned++;
            uint8_t raw_[0x130]; if (!rd(mem, raw_, sizeof raw_)) continue;
            for (int off = 0x10; off + 8 <= 0x130; off += 4) {
                uint32_t k[2]; memcpy(k, raw_ + off, 8); if (k[0] < 1 || k[0] > 120 || k[1] < 1 || k[1] > 300000) continue;
                uint64_t tk = ((uint64_t)k[0] << 32) | k[1]; if (!tried.insert(tk).second) continue;
                uint64_t obj = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(k); if (!ptr_like(obj)) continue; uint64_t vt = 0; if (!rd(obj, &vt, 8) || !in_bin(vt)) continue;
                if (p16_budget-- > 0 && logged++ < 24) mk_log("P16 member %p +0x%x key={%u,%u} -> %p vt=0x%llx%s", (void *)mem, off, k[0], k[1], (void *)obj, (unsigned long long)(vt - sl), vt == VT_VARIANT ? " [CEquipmentVariant]" : (vt == 0x10351a380ULL + sl ? " [CShip]" : ""));
                if (vt == VT_VARIANT && !done.count(obj)) { done.insert(obj); int64_t st[4] = {0, 0, 0, 0}; for (int i = 0; i < 4; i++) rd(obj + offs[i], &st[i], 8);
                    if (p16_budget-- > 0) mk_log("P16   variant %p stats lg=%.2f hg=%.2f torp=%.2f sub=%.2f", (void *)obj, st[0] / 1e5, st[1] / 1e5, st[2] / 1e5, st[3] / 1e5);
                    if (exp) { SavedVar sv; sv.obj = obj; for (int i = 0; i < 4; i++) { sv.v[i] = st[i]; *(int64_t *)(obj + offs[i]) = st[i] * 10; } g_vars[self].push_back(sv); if (p16_budget-- > 0) mk_log("P16 EXPERIMENT variant %p attack stats x10", (void *)obj); } }
            }
        }
    }
    mk_log("P16 side %p scanned %d members, %zu variants%s", (void *)self, members_scanned, done.size(), exp ? " (experiment x10 applied)" : "");
}
static void restore_variants(uintptr_t self) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_vars.find(self); if (it == g_vars.end()) return; static const int offs[4] = {0x1d0, 0x1e0, 0x1f0, 0x1f8};
    for (auto &sv : it->second) if (ptr_like(sv.obj)) for (int i = 0; i < 4; i++) *(int64_t *)(sv.obj + offs[i]) = sv.v[i];
    if (p16_budget-- > 0) mk_log("P16 restored %zu variants for side %p", it->second.size(), (void *)self); g_vars.erase(it);
}
static int p15_reset_logs = 0;
static void reapply(uintptr_t side, const char *where) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_rules.find(side); if (it == g_rules.end() || !it->second.applied) return; it->second.last = std::chrono::steady_clock::now();
    for (auto &sv : it->second.saved) { if (!ptr_like(sv.ship)) continue; int64_t cl = 0, ch = 0; if (!rd(sv.ship + 0x1d0, &cl, 8) || !rd(sv.ship + 0x1e0, &ch, 8)) continue;
        if (cl != sv.nlg || ch != sv.nhg) { if (p15_reset_logs++ < 60) mk_log("P15 reset seen at %s: ship %p lg %.2f (want %.2f) hg %.2f (want %.2f)", where, (void *)sv.ship, cl / 100000.0, sv.nlg / 100000.0, ch / 100000.0, sv.nhg / 100000.0);
            *(int64_t *)(sv.ship + 0x1d0) = sv.nlg; *(int64_t *)(sv.ship + 0x1e0) = sv.nhg; } }
}

// ---- Phase 17: missile rules via the shared equipment VARIANT (the real source of a member's attack: member+0xa8 = key {70,id} -> CEquipmentVariant, stat array
// at +0x108+8*i: lg 25 @0x1d0, hg 27 @0x1e0). A variant is shared by all ships of a design, so per-ship attack is expressed as a side factor per variant:
//   f = sum(weight of the player's launcher ships using it) / (number of ships using it), weight = MK_MISSILE_BUFF (default 3.0) if the ship holds >= 1 real
//   missile, else 0. The variant's lg and hg are scaled by f for the duration of the combat (re-applied every round, restored at the end with reference counting).
// Each launcher ship with a missile consumes ONE real missile per combat. Only ships of the player's country. Disable with MK_MISSILE_RULES=off.
struct VarState { int64_t orig_lg = 0, orig_hg = 0; std::map<uintptr_t, double> f_by_side; };
static std::map<uintptr_t, VarState> g_var_state; static std::map<uintptr_t, std::set<uintptr_t>> g_side_vars; static std::map<uintptr_t, std::set<uintptr_t>> g_consumed17;
static std::map<uintptr_t, std::chrono::steady_clock::time_point> g_seen17; static int p17_budget = 500;
static double eff_factor(const VarState &v) { if (v.f_by_side.empty()) return 1.0; double s = 0; for (auto &kv : v.f_by_side) s += kv.second; return s / v.f_by_side.size(); }
static void write_variant(uintptr_t var, const VarState &v) { double f = eff_factor(v); *(int64_t *)(var + 0x1d0) = (int64_t)(v.orig_lg * f); *(int64_t *)(var + 0x1e0) = (int64_t)(v.orig_hg * f); }
static void reapply_variants(uintptr_t side) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_side_vars.find(side); if (it == g_side_vars.end()) return; g_seen17[side] = std::chrono::steady_clock::now();
    for (uintptr_t var : it->second) { auto vs = g_var_state.find(var); if (vs == g_var_state.end() || !ptr_like(var)) continue; int64_t cl = 0, ch = 0; if (!rd(var + 0x1d0, &cl, 8) || !rd(var + 0x1e0, &ch, 8)) continue;
        double f = eff_factor(vs->second); int64_t wl = (int64_t)(vs->second.orig_lg * f), wh = (int64_t)(vs->second.orig_hg * f);
        if (cl != wl || ch != wh) { if (p17_budget-- > 0) mk_log("P17 variant %p value changed by the game (lg %.2f hg %.2f), re-applying (lg %.2f hg %.2f)", (void *)var, cl / 1e5, ch / 1e5, wl / 1e5, wh / 1e5); write_variant(var, vs->second); } }
}
static void restore_variants17(uintptr_t side, const char *why) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_side_vars.find(side); if (it == g_side_vars.end()) return;
    for (uintptr_t var : it->second) { auto vs = g_var_state.find(var); if (vs == g_var_state.end()) continue; vs->second.f_by_side.erase(side);
        if (vs->second.f_by_side.empty()) { if (ptr_like(var)) { *(int64_t *)(var + 0x1d0) = vs->second.orig_lg; *(int64_t *)(var + 0x1e0) = vs->second.orig_hg; } if (p17_budget-- > 0) mk_log("P17 variant %p restored (%s): lg %.2f hg %.2f", (void *)var, why, vs->second.orig_lg / 1e5, vs->second.orig_hg / 1e5); g_var_state.erase(vs); }
        else write_variant(var, vs->second); }
    g_side_vars.erase(it); g_consumed17.erase(side);
}
static void sweep_stale17(uintptr_t except) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto now = std::chrono::steady_clock::now(); std::vector<uintptr_t> stale;
    for (auto &kv : g_seen17) if (kv.first != except && std::chrono::duration_cast<std::chrono::seconds>(now - kv.second).count() > 8) stale.push_back(kv.first);
    for (uintptr_t sd : stale) { restore_variants17(sd, "stale"); g_seen17.erase(sd); }
}
static void apply_missile_rules(uintptr_t self) {
    if (!rules_enabled()) return; uintptr_t sl = mk_slide(); const uint64_t VT_VARIANT = 0x10357de88ULL + sl; double K = buff_factor();
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    g_seen17[self] = std::chrono::steady_clock::now();
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4);
    struct G { int cnt = 0; double w = 0; int nmiss = 0, nlauncher = 0; }; std::map<uintptr_t, G> by_var;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) {
        uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue;
        uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) {
            uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue;
            uint32_t sk[2] = {0, 0}, vk[2] = {0, 0}; rd(mem + 8, sk, 8); rd(mem + 0xa8, vk, 8); if ((!sk[0] && !sk[1]) || (!vk[0] && !vk[1])) continue;
            uint64_t var = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(vk); uint64_t vt = 0; if (!ptr_like(var) || !rd(var, &vt, 8) || vt != VT_VARIANT) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue;
            G &gg = by_var[var]; gg.cnt++;
            if (!launcher_ship(ship) || !owned_by_player(ship)) continue;
            gg.nlauncher++; long ms = ship_missiles(ship); if (ms > 0) { gg.w += K; gg.nmiss++; }
            if (ms > 0 && !g_consumed17[self].count(ship)) { long before = 0; if (consume_missile(ship, &before)) { g_consumed17[self].insert(ship); uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); std::string name = ptr_like(nmo) ? rstr14(nmo + 0x58) : "";
                if (p17_budget-- > 0) mk_log("P17 ship '%s' consumed 1 real missile: %ld -> %ld", name.c_str(), ms, ship_missiles(ship)); } }
        }
    }
    for (auto &kv : by_var) { uintptr_t var = kv.first; G &gg = kv.second; if (gg.nlauncher == 0) continue; double f = gg.cnt > 0 ? gg.w / gg.cnt : 1.0;
        auto &vs = g_var_state[var]; if (vs.f_by_side.empty()) { rd(var + 0x1d0, &vs.orig_lg, 8); rd(var + 0x1e0, &vs.orig_hg, 8); }
        vs.f_by_side[self] = f; g_side_vars[self].insert(var); write_variant(var, vs);
        if (p17_budget-- > 0) mk_log("P17 side %p variant %p: %d ships (%d launchers, %d with missiles) -> factor %.3f; lg %.2f -> %.2f hg %.2f -> %.2f", (void *)self, (void *)var, gg.cnt, gg.nlauncher, gg.nmiss, f, vs.orig_lg / 1e5, (vs.orig_lg * eff_factor(vs)) / 1e5, vs.orig_hg / 1e5, (vs.orig_hg * eff_factor(vs)) / 1e5); }
}
static void end_summary(uintptr_t self) {
    int64_t init = 0, dealt = 0; rd(self + 0x170, &init, 8); rd(self + 0x178, &dealt, 8);
    mk_log("P17 combat end side %p: rounds=%ld total_dealt=%.1f init_strength=%.1f", (void *)self, side_rounds.count(self) ? side_rounds[self] : 0L, dealt / 1e5, init / 1e5);
}

// ---- Phase 18: missile doctrine (user spec). Runs at the first round of a side and re-assesses every 10 rounds.
//  1. Threat estimate: enemy strength seen with an error that shrinks with the crews' experience (ship+0x6d0 / 1e5, 0..1).
//  2. The crews use missiles only if needed: threat q = estimate / own strength >= MK_USE_Q (0.5) or the side is losing; otherwise other weapons are used (missile attack weight 0).
//     Salvo size per ship 0..MK_MAX_SALVO (4): +1 for needed, +1 if q >= 1, +1 if losing, +1 if q >= 1.5 or losing badly.
//  3. Missile choice: the weakest available missile (naval_strike_attack = variant stat 47, variant+0x280) that reaches the strength needed for the threat, else the strongest.
//  4. Buff: a firing ship's missile attack (variant hg/lg) weight = (1 + MK_BETA * strike / MK_REF_STRIKE) * (1 + 0.5 * (salvo - 1)); non-firing ships weight 0 (their other weapons are untouched).
//  5. Each fired missile is consumed (decrement of the chosen wing).  Ships with no missile left and weak other weapons are only LOGGED as retreat candidates (retreat/reload not implemented).
#include <random>
#include <algorithm>
struct WingInfo { uint64_t wp; int cnt; double strike; };
static void ship_wings(uintptr_t ship, std::vector<WingInfo> &out) {
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return; uint64_t slots = 0; int sc = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &sc, 4) || !ptr_like(slots) || sc < 1 || sc > 4096) return;
    const uint64_t VTV = 0x10357de88ULL + mk_slide();
    for (int k = 0; k < sc; k++) { uint64_t cc = 0; if (!rd(slots + 8 * (uint64_t)k, &cc, 8) || !ptr_like(cc)) continue; uint64_t pd = 0; int pn = 0; if (!rd(cc + 0xb8, &pd, 8) || !rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !ptr_like(pd)) continue;
        for (int pi = 0; pi < pn; pi++) { uint64_t pool = 0, vt = 0; if (!rd(pd + 8 * (uint64_t)pi, &pool, 8) || !ptr_like(pool) || !rd(pool, &vt, 8) || vt != 0x1034ac6c0ULL + mk_slide()) continue;
            uint64_t wd = 0; int wn = 0; rd(pool + 0x28, &wd, 8); rd(pool + 0x34, &wn, 4); if (wn < 1 || wn > 4096 || !ptr_like(wd)) continue;
            for (int i = 0; i < wn; i++) { uint64_t wp = 0; int cnt = 0; if (!rd(wd + 8 * (uint64_t)i, &wp, 8) || !ptr_like(wp)) continue; rd(wp + 0x74, &cnt, 4); if (cnt <= 0 || cnt >= 1000000) continue;
                double strike = 12.0; uint64_t arr = 0; int ec = 0; if (rd(wp + 0x1c8 + 0x20, &arr, 8) && rd(wp + 0x1c8 + 0x2c, &ec, 4) && ec >= 1 && ptr_like(arr)) { uint64_t en[2] = {0, 0}; if (rd(arr, en, 16) && ptr_like(en[0])) { uint64_t v = 0; int64_t st = 0; if (rd(en[0], &v, 8) && v == VTV && rd(en[0] + 0x108 + 8 * 47, &st, 8) && st > 0) strike = st / 1e5; } }
                out.push_back({wp, cnt, strike}); } } }
}

// Keep the two copies of a wing's quantity consistent: wing+0x74 (count) and the equipment map entry (wing+0x1c8: data +0x20, count +0x2c, entry {variant*, int64 amount x1e5}).
static void wing_add(uint64_t wp, int delta) {
    int cur = 0; if (!rd(wp + 0x74, &cur, 4)) return; int nv = cur + delta; if (nv < 0) nv = 0; *(int *)(wp + 0x74) = nv;
    uint64_t arr = 0; int ec = 0; if (rd(wp + 0x1c8 + 0x20, &arr, 8) && rd(wp + 0x1c8 + 0x2c, &ec, 4) && ec >= 1 && ptr_like(arr)) { int64_t am = 0; if (rd(arr + 8, &am, 8)) { am += (int64_t)delta * 100000; if (am < 0) am = 0; *(int64_t *)(arr + 8) = am; } }
}
// ---- reload after combat (user spec): missiles are put back into the ships' wings from the country stockpile (country+0xd10 -> E; stock map at E+0x200, array +0x20 count +0x2c,
// entries {equipment*, int64 amount x1e5}) once MK_RELOAD_HOURS (default 96) of game time passed since the ship's last combat (the "return to port" is approximated by this delay).
#include <mutex>
#include <thread>
typedef void *(*country_fn18)(const int *id);
static std::mutex g_mx; static std::map<uint64_t, int32_t> g_reload_due; static std::set<uint64_t> g_active_ships; static int p19_budget = 400;
static void reload_ship(uint64_t ship) {
    int pc = mk::player_country(); if (pc <= 0) return; uintptr_t sl = mk_slide(); int cap = 4; rd(0x103728588ULL + sl, &cap, 4); if (cap < 1 || cap > 64) cap = 4;
    void *cp = ((country_fn18)(uintptr_t)(0x101277ac0 + sl))(&pc); if (!cp) return; uint64_t E = 0; if (!rd((uintptr_t)cp + 0xd10, &E, 8) || !ptr_like(E)) return;
    uint64_t sa = 0; int sn = 0; if (!rd(E + 0x200 + 0x20, &sa, 8) || !rd(E + 0x200 + 0x2c, &sn, 4) || !ptr_like(sa) || sn < 0 || sn > 100000) return;
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return; uint64_t slots = 0; int sc = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &sc, 4) || !ptr_like(slots) || sc < 1 || sc > 4096) return;
    uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); std::string name = ptr_like(nmo) ? rstr14(nmo + 0x58) : ""; long before = ship_missiles(ship), added = 0; int dw = 0, dlow = 0, dnoeq = 0, dnostock = 0; long dstock = -1;
    for (int k = 0; k < sc; k++) { uint64_t cc = 0; if (!rd(slots + 8 * (uint64_t)k, &cc, 8) || !ptr_like(cc)) continue; uint64_t pd = 0; int pn = 0; if (!rd(cc + 0xb8, &pd, 8) || !rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !ptr_like(pd)) continue;
        for (int pi = 0; pi < pn; pi++) { uint64_t pool = 0, vt = 0; if (!rd(pd + 8 * (uint64_t)pi, &pool, 8) || !ptr_like(pool) || !rd(pool, &vt, 8) || vt != 0x1034ac6c0ULL + sl) continue;
            uint64_t wd = 0; int wn = 0; rd(pool + 0x28, &wd, 8); rd(pool + 0x34, &wn, 4); if (wn < 1 || wn > 4096 || !ptr_like(wd)) continue;
            for (int i = 0; i < wn; i++) { uint64_t wp = 0; int cnt = 0; if (!rd(wd + 8 * (uint64_t)i, &wp, 8) || !ptr_like(wp)) continue; rd(wp + 0x74, &cnt, 4); dw++; if (cnt < 0 || cnt >= cap) continue; dlow++;
                uint64_t arr = 0; int ec = 0; if (!rd(wp + 0x1c8 + 0x20, &arr, 8) || !rd(wp + 0x1c8 + 0x2c, &ec, 4) || ec < 1 || !ptr_like(arr)) continue; uint64_t equip = 0; rd(arr, &equip, 8); if (!ptr_like(equip)) { dnoeq++; continue; }
                bool fnd = false; for (int e = 0; e < sn; e++) { uint64_t ent[2]; if (!rd(sa + 16 * (uint64_t)e, ent, 16) || ent[0] != equip) continue; fnd = true; long avail = (long)((int64_t)ent[1] / 100000); dstock = avail; int take = cap - cnt; if (take > avail) take = (int)avail; if (take <= 0) break;
                    *(int64_t *)(sa + 16 * (uint64_t)e + 8) = (int64_t)ent[1] - (int64_t)take * 100000; wing_add(wp, take); added += take; break; } if (!fnd) dnostock++; } } }
    if (p19_budget-- > 0) mk_log("P19 reload '%s': %ld -> %ld missiles (+%ld from the country stockpile) [wings %d, below cap %d, no equip %d, equip not in stockpile %d, last stock seen %ld, cap %d]", name.c_str(), before, ship_missiles(ship), added, dw, dlow, dnoeq, dnostock, dstock, cap);
}
static void reload_thread_fn() {
    for (;;) { std::this_thread::sleep_for(std::chrono::seconds(2)); int32_t h = mk::hours(); if (h <= 0) continue; std::vector<uint64_t> due;
        { std::lock_guard<std::mutex> lk(g_mx); for (auto &kv : g_reload_due) if (h >= kv.second && !g_active_ships.count(kv.first)) due.push_back(kv.first); for (auto sh : due) g_reload_due.erase(sh); }
        for (auto sh : due) reload_ship(sh); }
}
__attribute__((constructor)) static void reload_start() { const char *e = getenv("MK_RELOAD"); if (e && !strcmp(e, "off")) return; std::thread(reload_thread_fn).detach(); }
static void schedule_reload(uintptr_t side, const std::set<uintptr_t> &ships) {
    int32_t h = mk::hours(); double add = getenv("MK_RELOAD_HOURS") ? atof(getenv("MK_RELOAD_HOURS")) : 96.0; std::lock_guard<std::mutex> lk(g_mx);
    for (uintptr_t sh : ships) { g_reload_due[sh] = h + (int32_t)add; g_active_ships.erase(sh); }
    if (p19_budget-- > 0 && !ships.empty()) mk_log("P19 side %p: %zu ship(s) scheduled to reload in %.0f game hours", (void *)side, ships.size(), add);
}
struct Side18 { std::set<uintptr_t> retreated; std::map<uintptr_t, int> fired; std::map<uintptr_t, double> strike_sum; std::mt19937 rng; std::map<uintptr_t, long> init_have; bool init = false, disengaged = false; double our_init = 0, en_init = 0; };
static std::map<uintptr_t, Side18> g_side18; static int p18_budget = 800;
static double envd(const char *n, double d) { const char *e = getenv(n); return e ? atof(e) : d; }
// sum of member ship strengths of a side (ships resolved through the member ship key), and count
static double side_strength(uintptr_t side, int *nships) {
    uintptr_t sl = mk_slide(); uint64_t gd = 0; int gn = 0; rd(side + 0xe0, &gd, 8); rd(side + 0xec, &gn, 4); double tot = 0; int n = 0;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) { uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; uint32_t sk[2] = {0, 0}; rd(mem + 8, sk, 8); if (!sk[0] && !sk[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue; int64_t st = 0; if (rd(ship + 0x6c0, &st, 8) && st > 0) { tot += st / 1e5; n++; } } }
    if (nships) *nships = n; return tot;
}
// composition of a side by target type: strength of submarines vs surface ships (ship+0x5f0 bit 7 = submarine)
static void side_comp(uintptr_t side, double *s_sub, double *s_surf) {
    uintptr_t sl = mk_slide(); *s_sub = 0; *s_surf = 0; uint64_t gd = 0; int gn = 0; rd(side + 0xe0, &gd, 8); rd(side + 0xec, &gn, 4);
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) { uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; uint32_t sk[2] = {0, 0}; rd(mem + 8, sk, 8); if (!sk[0] && !sk[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue; int64_t st = 0; if (!rd(ship + 0x6c0, &st, 8) || st <= 0) continue; uint32_t fl = 0; rd(ship + 0x5f0, &fl, 4);
            if (fl & 0x80) *s_sub += st / 1e5; else *s_surf += st / 1e5; } }
}
typedef void (*disengage_fn20)(uintptr_t, char);
static void assess18(uintptr_t self, uintptr_t other, long round) {
    if (!rules_enabled()) return;
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    uintptr_t sl = mk_slide(); const uint64_t VT_VARIANT = 0x10357de88ULL + sl; g_seen17[self] = std::chrono::steady_clock::now();
    Side18 &S = g_side18[self]; if (S.disengaged) return;
    if (!S.init) { S.init = true; S.rng.seed((unsigned)(self ^ 0x9e3779b9u) + (unsigned)std::chrono::steady_clock::now().time_since_epoch().count()); int64_t a = 0, b = 0; rd(self + 0x170, &a, 8); if (ptr_like(other)) rd(other + 0x170, &b, 8); S.our_init = a / 1e5; S.en_init = b / 1e5; }
    const double BETA = envd("MK_BETA", 1.0), REF = envd("MK_REF_STRIKE", 12.0); const int MAXS = (int)envd("MK_MAX_SALVO", 4);
    const double DPR = envd("MK_OTHER_DPR", 0.08), DPS = envd("MK_DMG_PER_STRIKE", 6.0), WIN = envd("MK_WINDOW", 10.0);
    int nours = 0, nen = 0; double S_our = side_strength(self, &nours), S_en = ptr_like(other) ? side_strength(other, &nen) : 0;
    double e_sub = 0, e_surf = 0; if (ptr_like(other)) side_comp(other, &e_sub, &e_surf); double f_sub = (e_sub + e_surf) > 0 ? e_sub / (e_sub + e_surf) : 0, f_surf = 1.0 - f_sub; if (getenv("MK_FORCE_F_SURF")) { f_surf = atof(getenv("MK_FORCE_F_SURF")); f_sub = 1.0 - f_surf; }
    // collect active members (state without the leaving bits 0x38)
    struct M { uint64_t ship, var, mem; double exp; std::string name; std::vector<WingInfo> wings; long have; double p_sub, p_surf, p_base, contrib; int st; }; std::vector<M> ms; std::map<uintptr_t, int> cnt_by_var; double exp_sum = 0, nl_sub = 0, nl_surf = 0;
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4);
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) { uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; int st = 0; rd(mem + 0xc0, &st, 4); if (st & 0x38) continue;
            uint32_t sk[2] = {0, 0}, vk[2] = {0, 0}; rd(mem + 8, sk, 8); rd(mem + 0xa8, vk, 8); if ((!sk[0] && !sk[1]) || (!vk[0] && !vk[1])) continue;
            uint64_t var = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(vk); uint64_t vt = 0; if (!ptr_like(var) || !rd(var, &vt, 8) || vt != VT_VARIANT) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue; cnt_by_var[var]++;
            int64_t su = 0, to = 0, hg = 0, lg = 0; rd(var + 0x1f8, &su, 8); rd(var + 0x1f0, &to, 8); rd(var + 0x1e0, &hg, 8); rd(var + 0x1d0, &lg, 8);
            double p_sub = su / 1e5 * DPR * WIN, p_surf = (to / 1e5) * DPR * WIN;
            if (!launcher_ship(ship) || !owned_by_player(ship)) { nl_sub += p_sub; nl_surf += p_surf + (hg + lg) / 1e5 * DPR * WIN; continue; }
            M x; x.ship = ship; x.var = var; x.mem = mem; x.st = st; int64_t e = 0; rd(ship + 0x6d0, &e, 8); x.exp = e / 1e5; if (x.exp < 0) x.exp = 0; if (x.exp > 1) x.exp = 1; uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); x.name = ptr_like(nmo) ? rstr14(nmo + 0x58) : "";
            ship_wings(ship, x.wings); x.have = 0; double bs = 0; for (auto &w : x.wings) { x.have += w.cnt; if (w.cnt > 0 && w.strike > bs) bs = w.strike; }
            x.p_sub = p_sub; x.p_base = p_surf; x.p_surf = p_surf + std::min<long>(x.have, MAXS) * bs * DPS; x.contrib = f_sub * x.p_sub + f_surf * x.p_surf; exp_sum += x.exp; ms.push_back(x); } }
    for (auto &x : ms) if (!S.init_have.count(x.ship)) S.init_have[x.ship] = x.have;
    if (ms.empty()) return;
    double exp_avg = exp_sum / ms.size(); double sigma = 0.5 * (1.0 - exp_avg); std::normal_distribution<double> nd(0.0, sigma > 0 ? sigma : 1e-6);
    double E_est = S_en * (1.0 + nd(S.rng)); if (E_est < 0) E_est = 0; if (getenv("MK_FORCE_E_EST")) E_est = atof(getenv("MK_FORCE_E_EST")); double q = E_est / (S_our > 1 ? S_our : 1.0);
    double f_our = S.our_init > 0 ? S_our / S.our_init : 1.0, f_en = S.en_init > 0 ? S_en / S.en_init : 1.0; bool losing = f_our < f_en - 0.05; bool badly = f_our < 0.5 * f_en && f_our < 0.6;
    double margin = envd("MK_MARGIN", 1.25) * (badly ? 2.0 : (losing ? 1.5 : 1.0)); double need_all = margin * E_est, need_sub = need_all * f_sub, need_surf = need_all * f_surf;
    // fleet coverage per target type, counting every ship's potential (missiles it still has)
    auto coverage = [&](double ps, double pf, double *cs, double *cf) { *cs = need_sub > 0 ? std::min(1.0, ps / need_sub) : 1.0; *cf = need_surf > 0 ? std::min(1.0, pf / need_surf) : 1.0; return f_sub * *cs + f_surf * *cf; };
    double P_sub = nl_sub, P_surf = nl_surf; for (auto &x : ms) { P_sub += x.p_sub; P_surf += x.p_surf; } double cov_s, cov_f; double C = coverage(P_sub, P_surf, &cov_s, &cov_f);
    const bool retreat_on = !(getenv("MK_RETREAT") && !strcmp(getenv("MK_RETREAT"), "off")); const double LOST_C = envd("MK_LOST_C", 0.35), MIN_FRAC = envd("MK_MIN_CONTRIB_FRAC", 0.5), MAXRET = envd("MK_RETREAT_MAX_FRAC", 0.20);
    if (p19_budget-- > 0) mk_log("P20 side %p round %ld: enemy mix sub %.0f / surface %.0f (f_sub %.2f) need %.0f (sub %.0f surf %.0f) | fleet power sub %.0f surf %.0f -> coverage sub %.2f surf %.2f C=%.2f (lost below %.2f)", (void *)self, round, e_sub, e_surf, f_sub, need_all, need_sub, need_surf, P_sub, P_surf, cov_s, cov_f, C, LOST_C);
    if (retreat_on && C < LOST_C) {   // fleet cannot cover the threat even with everything it has: everybody retreats (engine routine SetDisengage), reload is scheduled at combat end
        ((disengage_fn20)(uintptr_t)(0x10260f160 + sl))(self, 1); S.disengaged = true; for (auto &x : ms) S.retreated.insert(x.ship);
        if (p19_budget-- > 0) mk_log("P20 FLEET RETREAT side %p: coverage %.2f < %.2f -> SetDisengage called, %zu launcher ship(s) will reload", (void *)self, C, LOST_C, ms.size()); return; }
    int retreated_now = 0;
    if (retreat_on && C >= 1.0 && ms.size() >= 2) {   // surplus: the weakest contributors may leave while the fleet still covers the threat without them
        double avg = 0; for (auto &x : ms) avg += x.contrib; avg /= ms.size(); size_t maxn = (size_t)std::ceil(MAXRET * ms.size()); std::vector<size_t> ord; for (size_t i = 0; i < ms.size(); i++) ord.push_back(i);
        std::sort(ord.begin(), ord.end(), [&](size_t a1, size_t b1) { return ms[a1].contrib < ms[b1].contrib; });
        for (size_t oi : ord) { M &x = ms[oi]; if ((size_t)retreated_now >= maxn) break; if (x.contrib >= MIN_FRAC * avg) break; if (x.st != 1 && x.st != 2) continue;
            double cs2, cf2; double C2 = coverage(P_sub - x.p_sub, P_surf - x.p_surf, &cs2, &cf2); if (C2 < 1.0) continue;
            *(int *)(x.mem + 0xc0) = 8; S.retreated.insert(x.ship); retreated_now++; P_sub -= x.p_sub; P_surf -= x.p_surf; x.p_sub = x.p_surf = 0; x.st = 8; cnt_by_var[x.var]--;
            mk_log("P20 retreat '%s': contribution %.0f < %.0f x fleet average %.0f and the fleet stays covered (C %.2f -> %.2f)", x.name.c_str(), x.contrib, MIN_FRAC, avg, C, C2); C = C2; }
        std::vector<M> keep; for (auto &x : ms) if (x.st != 8) keep.push_back(x); ms.swap(keep); if (ms.empty()) return; }
    // missile need: only the surface part, after what the other weapons already cover
    double need_cap = need_surf - nl_surf; for (auto &x : ms) need_cap -= x.p_base; if (need_cap < 0) need_cap = 0;
    if (getenv("MK_FORCE_CAPACITY")) need_cap = atof(getenv("MK_FORCE_CAPACITY"));
    double other_cap = nl_surf; for (auto &x : ms) other_cap += x.p_base; double want = q < 0.3 ? 0.0 : (q > 2.3 ? 1.0 : (q - 0.3) / 2.0);
    double minS = 1e9, maxS = 0; for (auto &x : ms) for (auto &w : x.wings) { if (w.strike < minS) minS = w.strike; if (w.strike > maxS) maxS = w.strike; }
    double need_strike = minS + want * (maxS - minS);
    std::vector<size_t> order; for (size_t i = 0; i < ms.size(); i++) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](size_t a1, size_t b1) { if (ms[a1].exp != ms[b1].exp) return ms[a1].exp > ms[b1].exp; return ms[a1].have > ms[b1].have; });
    std::map<uintptr_t, double> wsum; int firing = 0, silent = 0; long consumed_now = 0; double remaining = need_cap; std::map<uint64_t, int> fired_now;
    for (int pass = 0; pass < MAXS && remaining > 0; pass++) {
        bool any = false;
        for (size_t oi : order) { if (remaining <= 0) break; M &x = ms[oi]; if (S.fired[x.ship] >= MAXS) continue;
            WingInfo *best = nullptr; for (auto &w : x.wings) { if (w.cnt <= 0) continue; if (!best) best = &w; else { bool bo = best->strike >= need_strike, wo = w.strike >= need_strike; if (wo && !bo) best = &w; else if (wo && bo && w.strike < best->strike) best = &w; else if (!wo && !bo && w.strike > best->strike) best = &w; } }
            if (!best) continue; int cur = 0; rd(best->wp + 0x74, &cur, 4); if (cur <= 0) { best->cnt = 0; continue; }
            wing_add(best->wp, -1); best->cnt = cur - 1; S.fired[x.ship]++; S.strike_sum[x.ship] += best->strike; fired_now[x.ship]++; consumed_now++; remaining -= best->strike * DPS; any = true; }
        if (!any) break;
    }
    for (auto &x : ms) {
        int total = S.fired[x.ship]; double avg_strike = total > 0 ? S.strike_sum[x.ship] / total : 0;
        double w = total > 0 ? (1.0 + BETA * avg_strike / REF) * (1.0 + 0.5 * (total - 1)) : 0.0; wsum[x.var] += w; if (total > 0) firing++; else silent++;
        long left = 0; for (auto &ww : x.wings) left += ww.cnt;
        if (p18_budget-- > 0 && fired_now[x.ship] > 0) mk_log("P18 ship '%s' exp=%.2f fired %d now (salvo total %d, %ld missiles left) weight=%.2f", x.name.c_str(), x.exp, fired_now[x.ship], total, left, w);
    }
    { std::lock_guard<std::mutex> lk(g_mx); for (auto &x : ms) g_active_ships.insert(x.ship); }
    if (p18_budget-- > 0) mk_log("P18 side %p round %ld: ours=%.0f (%d ships, %.0f%% of start) enemy=%.0f est=%.0f (%d ships, %.0f%% of start) exp_avg=%.2f sigma=%.2f q=%.2f losing=%d | missile need %.0f = margin %.2f x est x f_surf - non-missile surface power %.0f | one missile = %.0f at strike %.1f; fired %ld missile(s) from %d ship(s) now, total firing %d, silent %d, retreated now %d",
        (void *)self, round, S_our, nours, f_our * 100, S_en, E_est, nen, f_en * 100, exp_avg, sigma, q, losing ? 1 : 0, need_cap, margin, other_cap, need_strike * DPS, need_strike, consumed_now, (int)fired_now.size(), firing, silent, retreated_now);
    // apply the variant factors
    for (auto &kv : cnt_by_var) { uintptr_t var = kv.first; if (!wsum.count(var)) continue; double f = kv.second > 0 ? wsum[var] / kv.second : 1.0; auto &vs = g_var_state[var]; if (vs.f_by_side.empty()) { rd(var + 0x1d0, &vs.orig_lg, 8); rd(var + 0x1e0, &vs.orig_hg, 8); }
        vs.f_by_side[self] = f; g_side_vars[self].insert(var); write_variant(var, vs); if (p18_budget-- > 0) mk_log("P18 variant %p: %d ships -> factor %.3f (hg %.2f -> %.2f)", (void *)var, kv.second, f, vs.orig_hg / 1e5, vs.orig_hg * eff_factor(vs) / 1e5); }
}
// ---- P21 probe (items B, F of plans/surface-vls-plan.md): air threat and anti-air facts at the start of a naval combat; read-only except the optional MK_AA_TEST multiplier.
typedef long (*aa_fn21)(long ship, uintptr_t ctx); typedef char (*iscar_fn21)(long ship);
static std::map<uintptr_t, int> g_par; static long g_pcnt = 0; static int g_cur_par = 0;   // paired design for MK_AA_TEST_ENEMY: combats alternate between parity 0 (normal) and 1 (enemy AA multiplied)
static int par_of(uintptr_t side) {
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    auto it = g_par.find(side); if (it == g_par.end()) { int p = (int)((g_pcnt++ / 2) % 2); if (g_par.size() > 4000) g_par.clear(); g_par[side] = p; return p; } return it->second;
}
static int p21_budget = 60; static long g_aa_calls = 0; static double g_aa_test = 0, g_aa_test_enemy = 0; static std::map<uint64_t, bool> g_own_cache; static int p24_budget = 400;
static void side_air21(uintptr_t side, const char *tag, int *planes_out) {
    uint64_t gd = 0; int gn = 0; rd(side + 0xe0, &gd, 8); rd(side + 0xec, &gn, 4); int groups = 0, wings = 0, alive = 0, maxp = 0, cas = 0;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; groups++;
        uint64_t ad = 0; int an = 0; rd(grp + 0x58, &ad, 8); rd(grp + 0x64, &an, 4); if (an < 0 || an > 4096 || !ptr_like(ad)) continue;
        for (int a = 0; a < an; a++) { uint64_t air = 0; if (!rd(ad + 8 * (uint64_t)a, &air, 8) || !ptr_like(air)) continue; int mx = 0, al = 0, ca = 0; rd(air + 0x58, &mx, 4); rd(air + 0x5c, &al, 4); rd(air + 0x60, &ca, 4); wings++; alive += al; maxp += mx; cas += ca; } }
    int64_t pool = 0, pos = 0; rd(side + 0x168, &pool, 8); rd(side + 0x150, &pos, 8); if (planes_out) *planes_out = alive;
    mk_log("P21 B %s side %p: groups=%d air entries=%d planes alive=%d max=%d casualties=%d | side+0x168 (AA pool)=%.2f side+0x150=%.2f", tag, (void *)side, groups, wings, alive, maxp, cas, pool / 1e5, pos / 1e5);
}
static void probe_air21(uintptr_t self, uintptr_t other, long round) {
    if (round != 0 || p21_budget <= 0) return; uintptr_t sl = mk_slide(); p21_budget--; int pl_us = 0, pl_en = 0; side_air21(self, "own", &pl_us); if (ptr_like(other)) side_air21(other, "enemy", &pl_en);
    static bool defs = false; if (!defs) { defs = true; const struct { const char *n; uint64_t a; } D[] = {{"MAX_ANTI_AIR_REDUCTION_EFFECT_ON_INCOMING_AIR_DAMAGE", 0x10372a1a8}, {"ANTI_AIR_POW_ON_INCOMING_AIR_DAMAGE", 0x10372a198}, {"ANTI_AIR_MULT_ON_INCOMING_AIR_DAMAGE", 0x10372a188}, {"ANTI_AIR_ATTACK_TO_AMOUNT", 0x103729218}, {"ANTI_AIR_TARGETING", 0x103729568}, {"ANTI_AIR_TARGETTING_TO_CHANCE", 0x103729208}, {"SHIP_TO_FLEET_ANTI_AIR_RATIO", 0x10372a178}, {"carrier air-target weights a/b/c/d", 0x10372a5a8}, {"", 0x10372a558}, {"", 0x10372a598}, {"", 0x10372a548}, {"carrier aggressiveness factor", 0x103729198}};
        for (auto &d : D) { int64_t v = 0; double dv = 0; rd(d.a + sl, &v, 8); memcpy(&dv, &v, 8); mk_log("P21 B define %s @%llx = raw %lld (/1e5 %.4f) as-double %.6g", d.n, (unsigned long long)d.a, (long long)v, v / 1e5, dv); } }
    // our ships: anti-air getter value, per-ship stat, IsCarrier answer (item F)
    uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4); int shown = 0, nl = 0; double tot_aa = 0;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) { uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; uint32_t sk[2] = {0, 0}; rd(mem + 8, sk, 8); if (!sk[0] && !sk[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue; long aa = ((aa_fn21)(uintptr_t)(0x1009d9290 + sl))((long)ship, 0); tot_aa += aa / 1e5; nl++;
            bool L = launcher_ship(ship); uint32_t f5f0 = 0; rd(ship + 0x5f0, &f5f0, 4); bool sub = f5f0 & 0x80; char iscar = ((iscar_fn21)(uintptr_t)(0x1009d7ba0 + sl))((long)ship); int64_t s200 = 0; rd(ship + 0x200, &s200, 8); uint64_t var = 0; rd(ship + 0x88, &var, 8); int64_t v200 = 0; if (ptr_like(var)) rd(var + 0x200, &v200, 8);
            if (shown < 6 || (L && !sub && shown < 14)) { shown++; uint64_t nmo = 0; rd(ship + 0x7c8, &nmo, 8); std::string nm = ptr_like(nmo) ? rstr14(nmo + 0x58) : ""; mk_log("P21 B ship '%s' sub=%d launcher=%d IsCarrier=%d | AA getter=%.2f ship+0x200=%.2f variant+0x200=%.2f", nm.c_str(), sub, L, (int)iscar, aa / 1e5, s200 / 1e5, v200 / 1e5); } } }
    mk_log("P21 B own fleet: %d ships, sum of AA getter = %.2f; enemy planes alive %d, own planes alive %d", nl, tot_aa, pl_en, pl_us);
}
// P24 (item B, shoot-down series): per round, planes alive/casualties of this side's air entries and the opponent's total anti-air as the (hooked) getter reports it.
static double aa_sum_side(uintptr_t side, int *nships) {
    uintptr_t sl = mk_slide(); uint64_t gd = 0; int gn = 0; rd(side + 0xe0, &gd, 8); rd(side + 0xec, &gn, 4); double tot = 0; int n = 0;
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t md = 0; int mn = 0; rd(grp + 8, &md, 8); rd(grp + 0x14, &mn, 4); if (mn < 0 || mn > 2000 || !ptr_like(md)) continue;
        for (int m = 0; m < mn; m++) { uint64_t mem = 0; if (!rd(md + 8 * (uint64_t)m, &mem, 8) || !ptr_like(mem)) continue; uint32_t sk[2] = {0, 0}; rd(mem + 8, sk, 8); if (!sk[0] && !sk[1]) continue;
            uint64_t ship = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(sk); if (!ptr_like(ship)) continue; tot += ((aa_fn21)(uintptr_t)(0x1009d9290 + sl))((long)ship, 0) / 1e5; n++; } }
    if (nships) *nships = n; return tot;
}
static void series24(uintptr_t self, uintptr_t other, long round) {
    if (p24_budget <= 0 || round % 2) return; int alive = 0, cas = 0, mx = 0; uint64_t gd = 0; int gn = 0; rd(self + 0xe0, &gd, 8); rd(self + 0xec, &gn, 4);
    for (int g = 0; g < gn && g < 8 && ptr_like(gd); g++) { uint64_t grp = 0; if (!rd(gd + 8 * (uint64_t)g, &grp, 8) || !ptr_like(grp)) continue; uint64_t ad = 0; int an = 0; rd(grp + 0x58, &ad, 8); rd(grp + 0x64, &an, 4); if (an < 0 || an > 4096 || !ptr_like(ad)) continue;
        for (int a = 0; a < an; a++) { uint64_t air = 0; if (!rd(ad + 8 * (uint64_t)a, &air, 8) || !ptr_like(air)) continue; int m = 0, al = 0, ca = 0; rd(air + 0x58, &m, 4); rd(air + 0x5c, &al, 4); rd(air + 0x60, &ca, 4); alive += al; cas += ca; mx += m; } }
    if (mx <= 0 || !ptr_like(other)) return; int ne = 0; double aa = aa_sum_side(other, &ne); int64_t pool = 0; rd(other + 0x168, &pool, 8); p24_budget--;
    mk_log("P24 combat %p parity %d round %ld: planes alive %d/%d casualties %d | opponent: %d ships, AA sum %.1f, side pool %.2f", (void *)self, par_of(self), round, alive, mx, cas, ne, aa, pool / 1e5);
}
extern "C" { MK_ORIG(aa_get, long, (long, uintptr_t));
    MK_HOOK(aa_get, long, (long ship, uintptr_t ctx)) {
        long r = mkhook_orig_aa_get(ship, ctx);
        std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
        g_aa_calls++;
        if ((g_aa_test > 0 || g_aa_test_enemy > 0) && !side_rounds.empty()) {
            auto it = g_own_cache.find((uint64_t)ship); bool own; if (it == g_own_cache.end()) { own = owned_by_player((uint64_t)ship); if (g_own_cache.size() > 20000) g_own_cache.clear(); g_own_cache[(uint64_t)ship] = own; } else own = it->second;
            if (own) { uint32_t f = 0; rd((uintptr_t)ship + 0x5f4, &f, 4); if (g_aa_test > 0 && (f & 0x20)) r = (long)(r * g_aa_test); }   // player launcher ships (MK_AA_TEST)
            else if (g_aa_test_enemy > 0 && g_cur_par == 1) r = (long)(r * g_aa_test_enemy);                                                                   // every non-player ship (MK_AA_TEST_ENEMY): tests that the hook changes the shoot-down
        } return r; } }
__attribute__((constructor)) static void aa_test_init() { const char *e = getenv("MK_AA_TEST"); if (e) g_aa_test = atof(e); e = getenv("MK_AA_TEST_ENEMY"); if (e) g_aa_test_enemy = atof(e); }
extern "C" { MK_ORIG(cb_vfn33, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
    MK_HOOK(cb_vfn33, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
        note("vfn33", a, b, c);
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            long r = side_rounds[a]++; if (r == 0 || r == 5 || r % 60 == 0) dump_side(a, r == 0 ? "first" : "round");
            g_cur_par = par_of(a); sweep_stale17(a); probe_air21(a, b, r); series24(a, b, r); if (r == 0 || r % 10 == 0) assess18(a, b, r);
            reapply_variants(a);
        }
        uintptr_t r33 = mkhook_orig_cb_vfn33(a, b, c, d);
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            reapply_variants(a);
        }
        return r33; } }
// ---- return to port (spec f): ships that retreated or fired missiles are detached from their fleet and sent to port through the game's own
// CNavyDetachShipsAndRepairCommand::Execute (FUN_1008703b0), run on the main thread right after a normal idle frame (never inside the combat tick).
// The command only reads: cmd+0x28 = pointer to an array of 8-byte ship keys, cmd+0x34 = count, cmd+0x40 = fleet key (lookup returns fleet+0x10).
// Validated in real battles (2026-11-17): ON by default, MK_RETURN=off disables. A ship goes home when it retreated, or when its missiles are down to MK_RETURN_BELOW (default 0.25) of what it started the combat with.
struct RtbReq { uint32_t key[2]; uintptr_t fleet; };
static std::vector<RtbReq> g_rtb; static int p25_budget = 120;
static bool rtb_enabled() { static const bool off = getenv("MK_RETURN") && !strcmp(getenv("MK_RETURN"), "off"); return !off; }   // validated 2026-11-17: on by default, MK_RETURN=off disables
static void rtb_queue(uintptr_t ship) {
    if (!rtb_enabled()) return; uint32_t sk[2] = {0, 0}; uint64_t fl = 0; if (!rd(ship + 8, sk, 8) || !rd(ship + 0x6f0, &fl, 8) || !ptr_like(fl) || (!sk[0] && !sk[1])) return;
    std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
    for (auto &r : g_rtb) if (r.key[0] == sk[0] && r.key[1] == sk[1]) return; g_rtb.push_back({{sk[0], sk[1]}, (uintptr_t)fl});
}
static bool g_force_port = false;   // set while our own return-to-port command runs: the game's port finder then treats the fleet as damaged (it returns no port for undamaged ships)
static void rtb_run() {
    uintptr_t fleet = 0; std::vector<uint32_t> keys;
    {
        std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
        if (g_rtb.empty()) return;   // runs after an idle frame (outside the simulation tick); other combats may be running, the engine's own detach command is also used by the UI at any time
        fleet = g_rtb[0].fleet; std::vector<RtbReq> rest;
        for (auto &r : g_rtb) { if (r.fleet == fleet) { keys.push_back(r.key[0]); keys.push_back(r.key[1]); } else rest.push_back(r); }
        g_rtb.swap(rest);
    }
    uintptr_t sl = mk_slide();
    // the fleet's reference key: the lookup of the right key returns fleet+0x10 (the command compares ship+0x6f0 with lookup-0x10); try the reference-object header (+0x18) first, then the saved-key slot (+0x1d8)
    uint32_t fk[2] = {0, 0}; bool okk = false; const int offs[4] = {0x18, 0x1d8, 0x20, 0x10};
    for (int o : offs) { uint32_t k[2] = {0, 0}; if (!rd(fleet + o, k, 8) || (!k[0] && !k[1])) continue; uint64_t b = (uint64_t)((lookup_fn14)(uintptr_t)(0x10280ef30 + sl))(k);
        if (p25_budget > 0) mk_log("P25   candidate fleet key at +0x%x = {%u,%u} -> lookup %p (want %p)", o, k[0], k[1], (void *)b, (void *)(fleet + 0x10)); if (b == fleet + 0x10) { fk[0] = k[0]; fk[1] = k[1]; okk = true; break; } }
    if (!okk) { if (p25_budget-- > 0) mk_log("P25 return to port aborted: no key of fleet %p resolves to fleet+0x10", (void *)fleet); return; }
    // A fleet with a single ship (the usual case for a launcher on patrol) is sent with the game's move command (CNavalMoveCommand::Execute FUN_10087a8d0: +0x28 fleet keys, +0x34 count, +0x40 target province id, +0x44/+0x45 flags),
    // which is what a manual move order does and which a patrol mission does not undo; the port is found like the game's repair order does (FUN_100ad7420 with one damaged ship; the port id is the province id of the naval base).
    { int nsh = 0; rd(fleet + 0x34c, &nsh, 4); uint64_t prov = 0; int pid = 0; if (nsh == 1 && rd(fleet + 0x1f0, &prov, 8) && ptr_like(prov) && rd(prov + 0x9c, &pid, 4)) {
        int port = ((int (*)(uintptr_t, uintptr_t, int, int, uint8_t))(uintptr_t)(0x100ad7420 + sl))(fleet, fleet + 0x1d8, pid, 1, 0);
        if (port > 0) { uint32_t fkeys[2] = {fk[0], fk[1]}; uint8_t mc[0x100]; memset(mc, 0, sizeof mc); *(uint64_t *)(mc + 0x28) = (uint64_t)(uintptr_t)fkeys; *(int32_t *)(mc + 0x34) = 1; *(int32_t *)(mc + 0x40) = port;
            if (p25_budget-- > 0) mk_log("P25 return to port: fleet %p (one ship) <- move order to port province %d", (void *)fleet, port);
            ((void (*)(void *))(uintptr_t)(0x10087a8d0 + sl))(mc); return; } } }
    uint8_t cmd[0x80]; memset(cmd, 0, sizeof cmd); *(uint64_t *)(cmd + 0x28) = (uint64_t)(uintptr_t)keys.data(); *(int32_t *)(cmd + 0x34) = (int32_t)(keys.size() / 2); *(uint32_t *)(cmd + 0x40) = fk[0]; *(uint32_t *)(cmd + 0x44) = fk[1];
    uint64_t nm = 0, hb = 0; rd(fleet + 0xd0, &hb, 8); (void)nm;
    if (p25_budget-- > 0) mk_log("P25 return to port: fleet %p (home base key %llx) <- detach %zu ship(s) and send them to repair at port", (void *)fleet, (unsigned long long)hb, keys.size() / 2);
    g_force_port = true; ((void (*)(void *))(uintptr_t)(0x1008703b0 + sl))(cmd); g_force_port = false;
    if (p25_budget-- > 0) mk_log("P25 return to port: command executed");
}
// ---- Handshake with the submod (hoi4-new-features step 2): while this plugin runs, the global flag `mk_native_missile_vls_active` is kept alive. It is set with a 3 day expiry and refreshed
// every game day from the main-thread idle hook, so a save loaded WITHOUT the plugin loses it within 3 game days and the submod can warn the player (a submod on_action checks the flag).
// Mechanism (FUN_100172560 = console set_global_flag, FUN_1010d1e90 = the script effect): flag id = FUN_102c02480(&{const char *, size_t}) (0 = token unknown to the game, i.e. no script mentions the flag,
// which is the case when the submod is not loaded); SetGlobalFlag = FUN_1006b7a90(*(gamestate+0x220), id, value, days) with gamestate = *DAT_10372bf00. Disable with MK_HANDSHAKE=off.
static const char *HS_FLAG = "mk_native_missile_vls_active";
static void handshake_tick() {
    static int last_day = -1, budget = 12; static const bool off = getenv("MK_HANDSHAKE") && !strcmp(getenv("MK_HANDSHAKE"), "off"); if (off) return;
    if (mk::player_country() <= 0) return; int h = mk::hours(); if (h <= 0 || h / 24 == last_day) return; last_day = h / 24;
    uintptr_t sl = mk_slide(), gs = 0; if (!rd(0x10372bf00ULL + sl, &gs, 8) || !ptr_like(gs)) return; uintptr_t store = 0; if (!rd(gs + 0x220, &store, 8) || !ptr_like(store)) return;
    struct { const char *p; size_t n; } sv = {HS_FLAG, strlen(HS_FLAG)};   // the lookup takes a (pointer, length) view, not a std::string (the first attempt crashed)
    int id = ((int (*)(void *))(uintptr_t)(0x102c02480 + sl))(&sv);
    if (id == 0) { if (budget-- > 0) mk_log("P32 handshake: the game does not know the flag token `%s` (the submod scripts that mention it are not loaded); nothing set", HS_FLAG); return; }
    ((void (*)(uintptr_t, int, int, int))(uintptr_t)(0x1006b7a90 + sl))(store, id, 1, 3);
    if (budget-- > 0) mk_log("P32 handshake: global flag `%s` (id %d) set for 3 game days (day %d)", HS_FLAG, id, h / 24);
}
#include "mk_magazine.h"
#include "mk_raids.h"
#include "mk_raidui.h"
#include <sys/stat.h>
#include <unistd.h>
// Developer dump of the missile magazine: create /private/tmp/nf_mag_dump and the next idle frame writes MAG lines to modkit.log (the file is removed).
static void mag_dump_tick() { struct stat st; if (stat("/private/tmp/nf_mag_dump", &st) != 0) return; unlink("/private/tmp/nf_mag_dump"); mag::dump(mk_log); }
extern "C" { MK_ORIG(idle_tick, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
    MK_HOOK(idle_tick, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) { uintptr_t r = mkhook_orig_idle_tick(a, b, c, d); static long ticks = 0; if (++ticks == 1 || ticks == 600) mk_log("P25 idle hook tick %ld (return to port %s)", ticks, rtb_enabled() ? "ON" : "off"); rtb_run(); handshake_tick(); amph_poll(); mag_dump_tick(); raids::tick(); raids::inject_tick(); return r; } }
extern "C" { MK_ORIG(cb_vfn12, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
    MK_HOOK(cb_vfn12, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
        note("vfn12", a, b, c);
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            if (side_rounds.count(a)) end_summary(a);
            restore_variants17(a, "combat end");
            auto it = g_side18.find(a);
            if (it != g_side18.end()) {
                std::set<uintptr_t> sh;
                for (auto &kv : it->second.fired) if (kv.second > 0) sh.insert(kv.first);
                for (auto r : it->second.retreated) sh.insert(r);
                schedule_reload(a, sh);
                double below = getenv("MK_RETURN_BELOW") ? atof(getenv("MK_RETURN_BELOW")) : 0.25;
                for (auto sh1 : sh) {
                    bool ret = it->second.retreated.count(sh1) > 0;
                    if (!ret) {
                        long left = ship_missiles(sh1), start = it->second.init_have.count(sh1) ? it->second.init_have[sh1] : 0;
                        ret = start > 0 && left <= (long)(below * start);
                    }
                    if (ret) rtb_queue(sh1);
                }
            }
            g_side18.erase(a);
            g_seen17.erase(a);
            side_rounds.erase(a);
        }
        return mkhook_orig_cb_vfn12(a, b, c, d);
    }
}
extern "C" { MK_ORIG(cb_vfn23, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
    MK_HOOK(cb_vfn23, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            note("vfn23", a, b, c);
            g_cur_par = par_of(a);
            reapply_variants(a);
        }
        uintptr_t r = mkhook_orig_cb_vfn23(a, b, c, d);
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            reapply_variants(a);
        }
        return r;
    }
}
extern "C" { MK_ORIG(cb_vfn20, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
    MK_HOOK(cb_vfn20, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            note("vfn20", a, b, c);
            g_cur_par = par_of(a);
            reapply_variants(a);
        }
        uintptr_t r = mkhook_orig_cb_vfn20(a, b, c, d);
        {
            std::lock_guard<std::recursive_mutex> lk(g_combat_mx);
            reapply_variants(a);
        }
        return r;
    }
}
#define CB_HOOK(n) \
    extern "C" { MK_ORIG(cb_##n, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t)); \
    MK_HOOK(cb_##n, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) { note(#n, a, b, c); return mkhook_orig_cb_##n(a, b, c, d); } }
CB_HOOK(vfn3) CB_HOOK(vfn5) CB_HOOK(vfn8) CB_HOOK(vfn13) CB_HOOK(vfn16) CB_HOOK(vfn17) CB_HOOK(vfn31)
