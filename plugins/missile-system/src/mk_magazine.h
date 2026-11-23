// Missile magazine model: the missiles carried by the player's launcher ships, grouped per ship and per missile variant.
// Header only and stateless (each plugin dylib includes it; nothing is cached), so it can be used from the raid code, the combat code and the UI.
// All game calls must run on the main thread (the gamestate asserts on other threads). Every pointer read goes through rd().
// Layout facts used (docs/engine-facts.md, plugins/missile-system/docs): CShip +0x6f8 = CAirBase (+0x7c kind, 1 = launcher), base+0x30/+0x3c = slot array,
// slot (CCountryAirContainer) +0xb8/+0xc4 = pools, CAirWingPool (vtable 0x1034ac6c0) +0x28/+0x34 = wings, wing +0x74 = missile count,
// wing +0x1c8 (+0x20 data, +0x2c count) = equipment map {variant*, amount x1e5}, ship +0x7c8 = name object (std::string at +0x58), ship +0x6f0 = fleet.
// The country's launcher bases: FUN_1012553d0(country) -> container, list at container+0x28 {array*, ..., int count at +0xc}; base+0x60 = key resolving to the owner.
#pragma once
#include <set>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"

namespace mag {

static inline bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return a && mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static inline bool ptr_like(uint64_t v) { return v > 0x10000 && v < 0x7fffffffffffULL && !(v & 7); }

// One record per (wing, variant): a wing's equipment map (wing+0x1c8+0x20, entries of 16 bytes: variant*, amount x1e5) lists several variants and the missiles sit in the entries with an amount (entry 0 is often 0).
// `count` = missiles of `equip` in this wing, `wcount` = missiles in the whole wing (wing+0x74).
struct Wing { uintptr_t wp; uintptr_t equip; int count; int wcount; };
struct Ship { uintptr_t ship; uintptr_t base; uintptr_t fleet; std::string name; std::vector<Wing> wings; long total; int nwings = 0; bool land = false; };   // land: a land air base used as a launcher (ship = base pointer, fleet = 0)
struct VariantStock { uintptr_t equip; std::string name; long total; };

typedef void *(*lookup_fn)(const void *key);          // FUN_10280ef30: reference key -> object
typedef void *(*country_fn)(const int *id);           // FUN_101277ac0
typedef void *(*container_fn)(void *country);         // FUN_1012553d0: country air container (lists of bases)

static inline std::string read_std_string(uintptr_t a) {   // libc++ std::string at a
    uint8_t b[24]; if (!rd(a, b, 24)) return "";
    if (b[0] & 1) { uint64_t sz = *(uint64_t *)(b + 8), p = *(uint64_t *)(b + 16); if (sz == 0 || sz > 200 || !ptr_like(p) ) return ""; std::string s(sz, 0); if (!rd(p, &s[0], sz)) return ""; return s; }
    size_t n = b[0] >> 1; if (n > 22) return ""; return std::string((char *)b + 1, n);
}
static inline std::string ship_name(uintptr_t ship) { uint64_t nmo = 0; if (!rd(ship + 0x7c8, &nmo, 8) || !ptr_like(nmo)) return ""; return read_std_string(nmo + 0x58); }

// Wings of a ship that hold at least one missile (count > 0).
static inline void base_wings(uintptr_t ab, std::vector<Wing> &out, bool include_empty = false);   // wings of an air base object (a ship's base or a land air base)
static inline void ship_wings(uintptr_t ship, std::vector<Wing> &out, bool include_empty = false) {
    uint64_t ab = 0; if (!rd(ship + 0x6f8, &ab, 8) || !ptr_like(ab)) return; base_wings((uintptr_t)ab, out, include_empty);
}
// Pointer array read in one call (small ones on the stack): the scans read tens of thousands of small fields per second, one mach_vm_read each (measured 2026-11-23: about 0.5 us when hot, many more reads than needed).
struct PtrArr { uint64_t small[64]; std::vector<uint64_t> big; uint64_t *p = small; bool load(uint64_t a, int n) { if (n < 1) return false; if (n > 64) { big.resize((size_t)n); p = big.data(); } else p = small; return rd(a, p, 8 * (size_t)n); } };
static inline void base_wings(uintptr_t ab, std::vector<Wing> &out, bool include_empty) {
    uint64_t slots = 0; int scount = 0; if (!rd(ab + 0x30, &slots, 8) || !rd(ab + 0x3c, &scount, 4) || !ptr_like(slots) || scount < 1 || scount > 4096) return;
    const uint64_t VP = 0x1034ac6c0ULL + mk_slide(); PtrArr sa; if (!sa.load(slots, scount)) return;
    for (int k = 0; k < scount; k++) {
        uint64_t cc = sa.p[k]; if (!ptr_like(cc)) continue;
        uint64_t pd = 0; int pn = 0; if (!rd(cc + 0xb8, &pd, 8) || !rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !ptr_like(pd)) continue;
        PtrArr pa; if (!pa.load(pd, pn)) continue;
        for (int pi = 0; pi < pn; pi++) {
            uint64_t pool = pa.p[pi], vt = 0; if (!ptr_like(pool) || !rd(pool, &vt, 8) || vt != VP) continue;
            uint64_t wd = 0; int wn = 0; rd(pool + 0x28, &wd, 8); rd(pool + 0x34, &wn, 4); if (wn < 1 || wn > 4096 || !ptr_like(wd)) continue;
            PtrArr wa; if (!wa.load(wd, wn)) continue;
            for (int i = 0; i < wn; i++) {
                uint64_t wp = wa.p[i]; int cnt = 0; if (!ptr_like(wp) || !rd(wp + 0x74, &cnt, 4) || cnt < 0 || cnt >= 1000000 || (cnt == 0 && !include_empty)) continue;
                uint64_t arr = 0; int ec = 0; rd(wp + 0x1c8 + 0x20, &arr, 8); rd(wp + 0x1c8 + 0x2c, &ec, 4); bool have = ptr_like(arr) && ec >= 1 && ec <= 64; size_t before = out.size();
                uint64_t ent[128]; bool got = have && rd(arr, ent, 16 * (size_t)ec);   // all entries (variant*, amount x1e5) in one read
                if (got) for (int e = 0; e < ec; e++) { uint64_t ep = ent[2 * e]; int64_t am = (int64_t)ent[2 * e + 1]; if (!ptr_like(ep) || am <= 0) continue; int amt = (int)((am + 50000) / 100000); if (amt > 0) out.push_back({wp, (uintptr_t)ep, amt, cnt}); }
                if (out.size() == before) { bool ok = got && ptr_like(ent[0]); if (cnt > 0 || include_empty) out.push_back({wp, ok ? (uintptr_t)ent[0] : 0, cnt, cnt}); }   // no entry with an amount: the old reading (entry 0 holds the wing count)
            }
        }
    }
}

// Ship that owns a launcher base: the base key may resolve straight to the ship or to an object that holds the ship key at +8. A candidate is accepted only if its +0x6f8 points back to the base.
static inline uintptr_t ship_of_base(uintptr_t base) {
    uint32_t key[2] = {0, 0}; if (!rd(base + 0x60, key, 8) || (!key[0] && !key[1])) return 0;
    lookup_fn lk = (lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide());
    uintptr_t o = (uintptr_t)lk(key); if (!ptr_like(o)) return 0;
    uint64_t back = 0; if (rd(o + 0x6f8, &back, 8) && back == base) return o;
    uint32_t k2[2] = {0, 0}; if (rd(o + 8, k2, 8) && (k2[0] || k2[1])) { uintptr_t o2 = (uintptr_t)lk(k2); uint64_t b2 = 0; if (ptr_like(o2) && rd(o2 + 0x6f8, &b2, 8) && b2 == base) return o2; }
    return 0;
}

// Every launcher ship of the player with at least one missile. Returns false when no game/country is available.
static inline bool player_ships(std::vector<Ship> &out, bool include_empty = false) {
    int pc = mk::player_country(); if (pc <= 0) return false; uintptr_t sl = mk_slide();
    void *cp = ((country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); if (!cp) return false;
    void *cont = ((container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return false;
    uint64_t arr = 0; int n = 0; if (!rd((uintptr_t)cont + 0x28, &arr, 8) || !rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) || !ptr_like(arr) || n < 0 || n > 20000) return n == 0;
    for (int i = 0; i < n; i++) {
        uint64_t base = 0; if (!rd(arr + 8 * (uint64_t)i, &base, 8) || !ptr_like(base)) continue;
        uint64_t land = 0; if (!rd(base + 0x68, &land, 8) || land != 0) continue;                 // ship bases have no province pointer
        // wings first (ship_of_base verifies that ship+0x6f8 points back to this base, so the base holds the same wings): the ship, its name and fleet are resolved only for the few bases that carry missiles
        Ship s; s.ship = 0; s.base = base; s.fleet = 0; s.total = 0; base_wings((uintptr_t)base, s.wings, include_empty); { std::set<uintptr_t> u; for (auto &w : s.wings) { s.total += w.count; u.insert(w.wp); } s.nwings = (int)u.size(); }
        if (!(s.total > 0 || (include_empty && !s.wings.empty()))) continue;
        uintptr_t ship = ship_of_base(base); if (!ship) continue; s.ship = ship; uint64_t fl = 0; if (rd(ship + 0x6f0, &fl, 8)) s.fleet = (uintptr_t)fl; s.name = ship_name(ship); out.push_back(s);
    }
    return true;
}

static inline std::string variant_name(uintptr_t equip) {
    typedef uintptr_t (*nm_fn)(uintptr_t, uintptr_t);        // FUN_1011f0600 (display name, appends to a std::string)
    std::string s; ((nm_fn)(uintptr_t)(0x1011f0600 + mk_slide()))((uintptr_t)&s, equip); return s;
}

// Missiles of the given ships grouped by variant.
static inline std::vector<VariantStock> by_variant(const std::vector<Ship> &ships) {
    std::map<uintptr_t, long> m; for (auto &s : ships) for (auto &w : s.wings) m[w.equip] += w.count;
    std::vector<VariantStock> v; for (auto &kv : m) v.push_back({kv.first, kv.first ? variant_name(kv.first) : std::string("?"), kv.second}); return v;
}

// Keep the wing quantity (wing+0x74) and the equipment map entry consistent while removing `n` missiles from a wing. Returns the amount removed.
static inline int wing_entry(uintptr_t wp, uintptr_t equip, int64_t *am_out) {   // index of the equipment entry of `equip` (0 = the first entry that holds missiles, else entry 0); -1 when the wing has no map
    uint64_t arr = 0; int ec = 0; if (!rd(wp + 0x1c8 + 0x20, &arr, 8) || !rd(wp + 0x1c8 + 0x2c, &ec, 4) || ec < 1 || ec > 64 || !ptr_like(arr)) return -1; int pick = -1;
    for (int e = 0; e < ec && pick < 0; e++) { uint64_t ep = 0; int64_t am = 0; rd(arr + 16 * (uint64_t)e, &ep, 8); rd(arr + 16 * (uint64_t)e + 8, &am, 8); if (equip ? ep == equip : am > 0) pick = e; }
    if (pick < 0) pick = 0; if (am_out) { int64_t am = 0; rd(arr + 16 * (uint64_t)pick + 8, &am, 8); *am_out = am; } return pick;
}
static inline int wing_take(uintptr_t wp, int n, uintptr_t equip = 0) {
    int cur = 0; if (!rd(wp + 0x74, &cur, 4) || cur <= 0 || n <= 0) return 0; int t = n < cur ? n : cur; int64_t am = 0; int e = wing_entry(wp, equip, &am);
    if (e >= 0 && am > 0 && (int64_t)t * 100000 > am + 50000) t = (int)((am + 50000) / 100000); if (t <= 0) return 0;
    *(int *)(wp + 0x74) = cur - t;
    if (e >= 0) { uint64_t arr = 0; rd(wp + 0x1c8 + 0x20, &arr, 8); int64_t na = am - (int64_t)t * 100000; if (na < 0) na = 0; *(int64_t *)(arr + 16 * (uint64_t)e + 8) = na; }
    return t;
}

// Inverse of wing_take: puts up to `n` missiles back into a wing (never above `cap`). Returns the amount added.
static inline int wing_give(uintptr_t wp, int n, int cap, uintptr_t equip = 0) {
    int cur = 0; if (!rd(wp + 0x74, &cur, 4) || cur < 0 || n <= 0 || cur >= cap) return 0; int t = n < cap - cur ? n : cap - cur; *(int *)(wp + 0x74) = cur + t;
    int64_t am = 0; int e = wing_entry(wp, equip ? equip : 0, &am); if (equip && e >= 0) { uint64_t ep = 0, arr = 0; rd(wp + 0x1c8 + 0x20, &arr, 8); rd(arr + 16 * (uint64_t)e, &ep, 8); if (ep != equip) e = -1; }
    if (e < 0 && !equip) e = 0;
    if (e >= 0) { uint64_t arr = 0; rd(wp + 0x1c8 + 0x20, &arr, 8); *(int64_t *)(arr + 16 * (uint64_t)e + 8) = am + (int64_t)t * 100000; }
    return t;
}

// Takes `want` missiles of one variant from the given ships (all wings of that variant), proportionally to what each ship holds (largest remainder), never below `reserve_per_ship` missiles left on a ship.
// Returns the amount removed. `ships` is the snapshot used for the share computation; wings are re-read before removal.
static inline long take_variant(const std::vector<Ship> &ships, uintptr_t equip, long want, int reserve_per_ship, std::vector<std::pair<uintptr_t, int>> *taken_per_ship = nullptr, uintptr_t protect_wp = 0, long *deferred_out = nullptr) {
    long want0 = want; if (deferred_out) *deferred_out = 0;   // want0: what was asked; the part that only the protected wing could give is reported in deferred_out (still in the wing, counted in the raid, removed at launch)
    auto defer = [&](long done) {
        if (!(protect_wp && deferred_out && done < want0)) return;   // what is left in the protected wing (at least 1 missile) and was asked for: it stays in the wing until launch
        int64_t am = 0; int e = wing_entry(protect_wp, equip, &am); uint64_t ep = 0, arr = 0; if (e >= 0) { rd(protect_wp + 0x1c8 + 0x20, &arr, 8); rd(arr + 16 * (uint64_t)e, &ep, 8); }
        long left = (e >= 0 && ep == equip) ? (long)((am + 50000) / 100000) : 0; long d = want0 - done; if (d > left) d = left; if (d > 0) *deferred_out = d; };
    // protect_wp = the wing the raid is bound to (the raid unit): the game takes its range from that wing's equipment, so it must keep missiles. It is only touched when the other wings cannot cover the amount, and never emptied.
    std::vector<long> avail(ships.size(), 0), pavail(ships.size(), 0); long total = 0, ptotal = 0;
    for (size_t i = 0; i < ships.size(); i++) { long have = 0, any = 0, ph = 0; for (auto &w : ships[i].wings) { any += w.count; if (w.equip == equip) { if (protect_wp && w.wp == protect_wp) ph += w.count; else have += w.count; } }
        long keep = reserve_per_ship > 0 ? (any - have - ph < reserve_per_ship ? reserve_per_ship - (any - have - ph) : 0) : 0; avail[i] = have > keep ? have - keep : 0; total += avail[i];
        if (ph > 0) { int cur = 0; rd(protect_wp + 0x74, &cur, 4); long allow = cur - 1; pavail[i] = allow < ph ? (allow > 0 ? allow : 0) : ph; ptotal += pavail[i]; } }
    long want_all = want < total + ptotal ? want : total + ptotal; if (want > total) want = total; if (want_all <= 0) { defer(0); return 0; }
    std::vector<long> share(ships.size(), 0), rem(ships.size(), 0); long given = 0;
    if (want > 0) {
    for (size_t i = 0; i < ships.size(); i++) { share[i] = avail[i] * want / total; rem[i] = avail[i] * want % total; given += share[i]; }
    while (given < want) { size_t best = 0; long br = -1; for (size_t i = 0; i < ships.size(); i++) if (share[i] < avail[i] && rem[i] > br) { br = rem[i]; best = i; } if (br < 0) break; share[best]++; rem[best] = -1; given++; } }
    long done = 0;
    for (size_t i = 0; i < ships.size(); i++) { long left = share[i], got = 0; for (auto &w : ships[i].wings) { if (left <= 0) break; if (w.equip != equip || (protect_wp && w.wp == protect_wp)) continue; int t = wing_take(w.wp, (int)left, equip); left -= t; got += t; } done += got; if (taken_per_ship && got > 0) taken_per_ship->push_back({ships[i].ship, (int)got}); }
    if (done < want_all && protect_wp) for (size_t i = 0; i < ships.size() && done < want_all; i++) { if (pavail[i] <= 0) continue; long need = want_all - done; if (need > pavail[i]) need = pavail[i]; int t = wing_take(protect_wp, (int)need, equip); done += t; if (taken_per_ship && t > 0) taken_per_ship->push_back({ships[i].ship, t}); }
    defer(done);
    return done;
}

// One log line per ship and one per variant (developer dump).
static inline void dump(void (*logf)(const char *, ...)) {
    std::vector<Ship> ships; if (!player_ships(ships)) { logf("MAG no game or country"); return; }
    long all = 0; for (auto &s : ships) { all += s.total; std::string w; for (auto &x : s.wings) { char t[48]; snprintf(t, sizeof t, " %d", x.count); w += t; } logf("MAG ship %p '%s' fleet %p missiles %ld wings:%s", (void *)s.ship, s.name.c_str(), (void *)s.fleet, s.total, w.c_str()); }
    for (auto &v : by_variant(ships)) logf("MAG variant %p '%s' total %ld", (void *)v.equip, v.name.c_str(), v.total);
    { std::vector<Ship> sl; player_ships(sl, true); for (auto &sh : sl) logf("MAG slots '%s': %zu wings (incl. empty), %ld missiles", sh.name.c_str(), sh.wings.size(), sh.total); }
    logf("MAG %zu launcher ships hold %ld missiles", ships.size(), all);
}

}  // namespace mag
