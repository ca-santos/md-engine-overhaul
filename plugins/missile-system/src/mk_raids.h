// Raids from missile ships (phase A + launch debit). Included at the end of phase12_combat_probe.cc so the hooks live in the same dylib as the idle tick that refreshes the snapshot.
// Facts (docs/raid-engine-notes-*.md): a raid unit is ONE air wing; unit_requirements.equipment is tested by FUN_10152bec0(req, composition) against the composition of that wing (wing+0x1b8):
//   comp+0x08/+0x14 = list of {archetype group*, ?, amount>0}, comp+0x20/+0x2c = list of {variant*, amount x1e5}; the sum of the variants whose archetype group matches the requirement is compared with req+0xe0 (flag +0xe4).
// Missile raids of the base mod consume nothing; the launch point is FUN_101538f60(raid). The requirement is re-tested every raid tick and a failure cancels the raid.
// Behaviour: a wing that belongs to a launcher ship of the player is tested against the POOL of all launcher ships in the same strategic region (a fake composition with the pooled variants);
// at launch the missiles of the requirement (its minimum) are debited from those ships, proportionally to what each holds.
#pragma once
#include "mk_magazine.h"
#include <mutex>
#include <algorithm>
#include <set>
#include <atomic>
#include <execinfo.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#include "nf_inject.h"

static uintptr_t g_reload_fleet = 0;   // the fleet the game is updating right now when it contains ships that must reload (set by hook fleet_update)
namespace raids {
struct Snap { std::vector<mag::Ship> ships; std::vector<uintptr_t> region; std::map<uintptr_t, int> wing_ship; long stamp = 0; };
static std::atomic<long> g_version{0};   // bumped when the set of launcher ships or their missiles changed
static std::mutex g_rmx; static Snap g_snap; static long g_tick = 0; static int g_budget = 300, g_lbudget = 200;
struct Pending { uintptr_t type = 0; uint64_t target[5] = {0, 0, 0, 0, 0}; std::map<uintptr_t, int> qty; std::set<uintptr_t> ships_on; long need = 0; bool valid = false; };
static Pending g_pending;
// Missiles taken from the ships when a raid planned from the panel is CREATED (so combat or reloads cannot drain them during the preparation); refunded if the raid is canceled before launch.
struct Take { uintptr_t ship; uintptr_t equip; int n; };
struct SalvoKey { uintptr_t type; uint64_t t[5]; bool operator<(const SalvoKey &o) const { if (type != o.type) return type < o.type; return memcmp(t, o.t, sizeof t) < 0; } };
struct Reservation { uintptr_t wing = 0; std::vector<Take> takes; SalvoKey key{}; long need = 0, reserved = 0; };
static std::map<uintptr_t, Reservation> g_resv;   // by raid pointer   // the selection confirmed in the salvo panel (mk_raidui.h)
// Salvo size of the raids planned from the panel, kept after launch (the success roll happens later): key = raid type + target words, value = selected missiles / requirement.
static std::map<SalvoKey, double> g_salvo;
// Wings that were detached from their base by a raid (the engine removes the raid unit from the base lists at creation): wing -> owning ship. They keep passing the pooled requirement until they are back in a base.
static std::map<uintptr_t, uintptr_t> g_committed;
static inline int ship_index_for_wing(const Snap &s, uintptr_t wp) {
    auto it = s.wing_ship.find(wp); if (it != s.wing_ship.end()) return it->second;
    auto c = g_committed.find(wp); if (c == g_committed.end()) return -1;
    for (size_t i = 0; i < s.ships.size(); i++) if (s.ships[i].ship == c->second) return (int)i; return -1;
}
static std::map<uintptr_t, int> g_wlast;
static std::set<uintptr_t> g_needy;   // ships that START a reload trip
static std::map<uintptr_t, int> g_trip;   // ships on a reload trip -> game hour it started (kept until their missiles are back to 90% or 20 game days passed)
static std::set<uintptr_t> g_keep;   // trip ships that are not full yet: the repair activity must not end for them (rebuilt hourly)
static std::set<uintptr_t> g_needy_unused;   // launcher ships that should go to port to reload (low on missiles, not in port, not committed to a raid); rebuilt hourly by guard_tick, read by the repair hooks
static inline int fleet_needy_count(uintptr_t fleet, int *total) {   // ships of the fleet that are in g_needy; total = ships in the fleet
    int n = 0; uint64_t arr = 0; if (!mag::rd(fleet + 0x34c, &n, 4) || !mag::rd(fleet + 0x340, &arr, 8) || n < 1 || n > 512 || !mag::ptr_like(arr)) { if (total) *total = 0; return 0; }
    if (total) *total = n; int c = 0; std::lock_guard<std::mutex> l(g_rmx); for (int i = 0; i < n; i++) { uint64_t sh = 0; if (mag::rd(arr + 8 * (uint64_t)i, &sh, 8) && g_needy.count(sh)) c++; } return c;
}   // last seen missile count per launcher-ship wing (for the no-automatic-resupply guard)
static inline void refund(const std::vector<Take> &takes) {
    std::vector<mag::Ship> all; mag::player_ships(all, true); int cap = 4; mag::rd(0x103728588ULL + mk_slide(), &cap, 4); if (cap < 1 || cap > 64) cap = 4; long back = 0, tot = 0;
    for (auto &t : takes) { tot += t.n; int left = t.n; for (auto &sh : all) { if (sh.ship != t.ship) continue; for (auto &w : sh.wings) { if (left <= 0) break; if (w.equip != t.equip) continue; int g = mag::wing_give(w.wp, left, cap); left -= g; back += g; int nc = 0; if (g > 0 && mag::rd(w.wp + 0x74, &nc, 4)) g_wlast[w.wp] = nc; } } }
    mk_log("P51 raid canceled before launch: %ld of %ld reserved missiles returned to the ships", back, tot);
}
struct LastVar { uintptr_t equip = 0, group = 0; }; static LastVar g_last;

static inline uintptr_t group_of(uintptr_t variant) { uint64_t p = 0, g = 0; if (!mag::rd(variant + 0x3e0, &p, 8) || !mag::ptr_like(p) || !mag::rd(p + 0x4f8, &g, 8)) return 0; return (uintptr_t)g; }
static inline uintptr_t region_of(uintptr_t fleet) { if (!fleet) return 0; typedef uintptr_t (*fn)(uintptr_t); return ((fn)(uintptr_t)(0x100ac2c30 + mk_slide()))(fleet); }

// Main thread only (idle tick).
static inline void refresh() {
    Snap s; if (!mag::player_ships(s.ships, true)) { std::lock_guard<std::mutex> l(g_rmx); g_snap = Snap(); return; }
    for (size_t i = 0; i < s.ships.size(); i++) { s.region.push_back(region_of(s.ships[i].fleet)); for (auto &w : s.ships[i].wings) s.wing_ship[w.wp] = (int)i; }
    static int lg = 8; if (lg > 0 && !s.ships.empty()) { lg--; mk_log("P50 snapshot: %zu ships, %zu wings, regions %p %p %p", s.ships.size(), s.wing_ship.size(), s.region.size() > 0 ? (void *)s.region[0] : nullptr, s.region.size() > 1 ? (void *)s.region[1] : nullptr, s.region.size() > 2 ? (void *)s.region[2] : nullptr); }
    { uint64_t h = 1469598103934665603ULL; for (auto &sh : s.ships) { h = (h ^ (uint64_t)sh.ship) * 1099511628211ULL; h = (h ^ (uint64_t)sh.total) * 1099511628211ULL; } static uint64_t last = 0; if (h != last) { last = h; g_version++; } }
    std::lock_guard<std::mutex> l(g_rmx); for (auto it = g_committed.begin(); it != g_committed.end();) { if (s.wing_ship.count(it->first)) it = g_committed.erase(it); else ++it; } if (g_committed.size() > 200) g_committed.clear(); g_snap = std::move(s);
}
// Developer check (once): are the wings of the launcher ships part of the list the raid unit enumeration walks (country container +0x58 pools -> +0x28 wings)?
static inline void check_enumeration() {
    static bool done = false; if (done) return; Snap s; { std::lock_guard<std::mutex> l(g_rmx); s = g_snap; } if (s.ships.empty()) return; done = true;
    int pc = mk::player_country(); typedef void *(*cf)(const int *); typedef void *(*kf)(void *); void *cp = ((cf)(uintptr_t)(0x101277ac0 + mk_slide()))(&pc); if (!cp) return; uintptr_t cont = (uintptr_t)((kf)(uintptr_t)(0x1012553d0 + mk_slide()))(cp); if (!cont) return;
    uint64_t arr = 0; int n = 0; mag::rd(cont + 0x58, &arr, 8); mag::rd(cont + 0x64, &n, 4); long total = 0, ours = 0; int pools = 0;
    for (int i = 0; i < n && i < 4096 && mag::ptr_like(arr); i++) { uint64_t pool = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &pool, 8) || !mag::ptr_like(pool)) continue; pools++; uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (wn < 0 || wn > 100000 || !mag::ptr_like(wd)) continue;
        for (int k = 0; k < wn; k++) { uint64_t wp = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8)) continue; total++; if (s.wing_ship.count(wp)) ours++; } }
    mk_log("P50 raid enumeration: container list +0x58 holds %d pool(s) and %ld wing(s); %ld of them are wings of our %zu launcher ship(s) (%zu such wings exist)", pools, total, ours, s.ships.size(), s.wing_ship.size());
}
static void guard_tick();
static inline void set_flag_value(const char *name, int value, int days);
static inline void tick() { if ((++g_tick % 20) == 1) { refresh(); check_enumeration(); } if ((g_tick % 4) == 2) guard_tick(); }

// Ships that share the region (or, when unknown, the fleet) with ship index i.
static inline std::vector<int> pool_of(const Snap &s, int i) {
    std::vector<int> r; for (size_t j = 0; j < s.ships.size(); j++) { bool same = s.region[i] ? s.region[j] == s.region[i] : s.ships[j].fleet == s.ships[i].fleet; if (same) r.push_back((int)j); } return r;
}
static inline std::map<uintptr_t, long> pooled(const Snap &s, const std::vector<int> &pool) {
    std::map<uintptr_t, long> m; for (int j : pool) for (auto &w : s.ships[j].wings) if (w.equip && w.count > 0) m[w.equip] += w.count; return m;
}

// Fake composition (layout above) with the pooled variants. The buffers must outlive the original call.
struct Fake { uint8_t comp[0x40]; uint64_t l1[64 * 3]; uint64_t l2[64 * 2]; };
static inline void build_fake(Fake &f, const std::map<uintptr_t, long> &pool, long min_amount_x1e5) {
    memset(&f, 0, sizeof f); int n1 = 0, n2 = 0; std::vector<uintptr_t> seen;
    for (auto &kv : pool) { if (n2 >= 64) break; uintptr_t g = group_of(kv.first); if (!g) continue; long amt = kv.second * 100000L; f.l2[2 * n2] = kv.first; f.l2[2 * n2 + 1] = (uint64_t)amt; n2++;
        if (std::find(seen.begin(), seen.end(), g) == seen.end() && n1 < 64) { seen.push_back(g); f.l1[3 * n1] = g; f.l1[3 * n1 + 1] = 0; f.l1[3 * n1 + 2] = (uint64_t)amt; n1++; } }
    if (n2 == 0 && g_last.equip && g_last.group) { f.l2[0] = g_last.equip; f.l2[1] = (uint64_t)min_amount_x1e5; f.l1[0] = g_last.group; f.l1[2] = (uint64_t)min_amount_x1e5; n1 = n2 = 1; }
    else if (n2 > 0) { g_last.equip = (uintptr_t)f.l2[0]; g_last.group = (uintptr_t)f.l1[0]; }
    *(uint64_t *)(f.comp + 8) = (uint64_t)(uintptr_t)f.l1; *(int *)(f.comp + 0x14) = n1; *(uint64_t *)(f.comp + 0x20) = (uint64_t)(uintptr_t)f.l2; *(int *)(f.comp + 0x2c) = n2;
}
}  // namespace raids

extern "C" {
MK_ORIG(raid_amt, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_amt, uintptr_t, (uintptr_t req, uintptr_t comp, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (comp > 0x1c8) {
        { static int dbg = 3; if (dbg > 0) { std::lock_guard<std::mutex> l(raids::g_rmx); auto &m = raids::g_snap.wing_ship; if (!m.empty()) { auto it = m.upper_bound(comp); if (it != m.begin()) { --it; long df = (long)comp - (long)it->first; if (df >= 0 && df < 0x1000) { dbg--; int mv = 0; uint8_t mf = 0; mag::rd(req + 0xe0, &mv, 4); mag::rd(req + 0xe4, &mf, 1); mk_log("P50 raid_amt composition inside a launcher-ship wing: comp=%p wing=%p offset=0x%lx req min=%d(%d)", (void *)comp, (void *)it->first, df, mv, (int)mf); } } } } }
        uintptr_t wp = comp - 0x1c8; raids::Fake fk; bool use = false; std::map<uintptr_t, long> pool; int minv = 0; uint8_t minf = 0;
        { std::lock_guard<std::mutex> l(raids::g_rmx); int si = raids::ship_index_for_wing(raids::g_snap, wp); if (si >= 0) { pool = raids::pooled(raids::g_snap, raids::pool_of(raids::g_snap, si)); use = true; } }
        bool reserved = false; { std::lock_guard<std::mutex> l(raids::g_rmx); for (auto &kv : raids::g_resv) if (kv.second.wing == wp) { reserved = true; break; } }
        if (reserved) {   // missiles were already taken at creation: the requirement is met by definition (a fake composition with exactly the minimum)
            mag::rd(req + 0xe0, &minv, 4); mag::rd(req + 0xe4, &minf, 1); long mn = (long)(minf ? minv : 1) * 100000L; raids::Fake fk2; std::map<uintptr_t, long> none; raids::build_fake(fk2, none, mn);
            if (fk2.l2[0]) { fk2.l2[1] = (uint64_t)mn; fk2.l1[2] = (uint64_t)mn; }
            return mkhook_orig_raid_amt(req, (uintptr_t)fk2.comp, c, d, e, f);
        }
        if (use) {
            mag::rd(req + 0xe0, &minv, 4); mag::rd(req + 0xe4, &minf, 1);
            raids::build_fake(fk, pool, (long)(minf ? minv : 1) * 100000L);
            uintptr_t r = mkhook_orig_raid_amt(req, (uintptr_t)fk.comp, c, d, e, f);
            { static int rl = 40; uint32_t rk = 0; mag::rd(wp + 0x9c4, &rk, 4); if (rk && rl-- > 0) { long tot = 0; for (auto &kv : pool) tot += kv.second; mk_log("P53 requirement check of an ASSIGNED wing %p (raid key %08x): min %d(%d), pool %zu variants / %ld missiles, fake lists %d/%d -> %d", (void *)wp, rk, minv, (int)minf, pool.size(), tot, *(int *)(fk.comp + 0x14), *(int *)(fk.comp + 0x2c), (int)(r & 0xff)); } }
            { static int cl = 40; bool com = false; { std::lock_guard<std::mutex> l(raids::g_rmx); com = raids::g_committed.count(wp) > 0 && !raids::g_snap.wing_ship.count(wp); } if (com && cl-- > 0) mk_log("P53 requirement check of a COMMITTED wing %p: min %d, pool variants %zu -> %d", (void *)wp, minv, pool.size(), (int)(r & 0xff)); }
            { static int dbg2 = 20; if (dbg2-- > 0) mk_log("P50 pooled call: variants=%zu min=%d -> %d", pool.size(), minv, (int)(r & 0xff)); }
            if (raids::g_budget > 0 && (r & 0xff) != 0) { raids::g_budget--; mk_log("P50 raid requirement met by the pool of a launcher ship (min %d, variants %zu)", minv, pool.size()); }
            return r;
        }
    }
    return mkhook_orig_raid_amt(req, comp, c, d, e, f);
} }

// Launch: debit the minimum of the requirement from the pool, then let the game start the raid.
extern "C" {
MK_ORIG(raid_launch, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_launch, uintptr_t, (uintptr_t raid, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    using namespace raids;
    { static int ll = 30; if (ll-- > 0) { uint64_t t0 = 0; uint32_t k0[2] = {0, 0}; mag::rd(raid + 0x90, &t0, 8); mag::rd(raid + 0xc8, k0, 8); mk_log("P53 raid launch called: raid %p type %p unit key %08x %08x; pending valid %d", (void *)raid, (void *)t0, k0[0], k0[1], (int)raids::g_pending.valid); } }
    { long left = -1; { std::lock_guard<std::mutex> l(g_rmx); auto it = g_resv.find(raid); if (it != g_resv.end()) { left = 0; for (auto &t : it->second.takes) left += t.n; } }
      if (left >= 0) { set_flag_value("mk_salvo_missiles", (int)left, 20); static int rl2 = 20; if (rl2-- > 0) mk_log("P51 raid launch: its missiles were reserved at creation, nothing more to debit"); return mkhook_orig_raid_launch(raid, b, c, d, e, f); } }   // the original is called with the lock released (it re-enters hooks that take it)
    uint64_t type = 0; uint32_t key[2] = {0, 0};
    if (mag::rd(raid + 0x90, &type, 8) && mag::ptr_like(type) && mag::rd(raid + 0xc8, key, 8) && (key[0] || key[1])) {
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(key); if (wp > 0x10) wp -= 0x10;   // the key resolves to the object header +0x10
        Snap snap; int idx = -1; { std::lock_guard<std::mutex> l(g_rmx); int si = ship_index_for_wing(g_snap, wp); if (si >= 0) { snap = g_snap; idx = si; } }
        uint64_t tgt[5] = {0, 0, 0, 0, 0}; for (int i = 0; i < 5; i++) mag::rd(raid + 0x98 + 8 * i, &tgt[i], 8);
        if (g_pending.valid && g_pending.type == (uintptr_t)type && memcmp(tgt, g_pending.target, sizeof tgt) == 0) {   // salvo chosen in the panel: debit exactly those missiles from the ships that were switched on
            std::vector<mag::Ship> all, ships; mag::player_ships(all); for (auto &sh : all) if (g_pending.ships_on.count(sh.ship)) ships.push_back(sh);
            long debited = 0; for (auto &kv : g_pending.qty) debited += mag::take_variant(ships, kv.first, kv.second, 0);
            if (g_lbudget-- > 0) mk_log("P51 raid launch with the panel selection: %ld missiles debited from %zu ship(s)", debited, ships.size());
            g_pending = Pending(); refresh(); return mkhook_orig_raid_launch(raid, b, c, d, e, f);
        }
        if (idx >= 0) {
            std::vector<int> pl = pool_of(snap, idx); std::vector<mag::Ship> ships; for (int j : pl) ships.push_back(snap.ships[j]);
            uint64_t arr = 0; int n = 0; mag::rd(type + 0x8f8, &arr, 8); mag::rd(type + 0x904, &n, 4);
            long debited = 0; int reqs = 0;
            for (int i = 0; i < n && i < 8 && mag::ptr_like(arr); i++) {            // requirement groups (0x58 bytes each); the unit has to meet one of them: use the first that holds equipment requirements
                uint64_t eq = 0; int ne = 0; if (!mag::rd(arr + 0x58 * (uint64_t)i, &eq, 8) || !mag::rd(arr + 0x58 * (uint64_t)i + 0xc, &ne, 4) || !mag::ptr_like(eq) || ne < 1 || ne > 8) continue;
                for (int j = 0; j < ne; j++) {
                    uintptr_t req = eq + 0xf0 * (uint64_t)j; int minv = 0; uint8_t minf = 0; mag::rd(req + 0xe0, &minv, 4); mag::rd(req + 0xe4, &minf, 1); if (!minf || minv <= 0) continue; reqs++;
                    auto pool = pooled(snap, pl); std::vector<std::pair<long, uintptr_t>> match;
                    for (auto &kv : pool) { uintptr_t g = group_of(kv.first); typedef uint8_t (*mf)(uintptr_t, uintptr_t); if (g && ((mf)(uintptr_t)(0x1011a0700 + mk_slide()))(req + 8, g)) match.push_back({kv.second, kv.first}); }
                    std::sort(match.rbegin(), match.rend()); long need = minv;
                    for (auto &m : match) { if (need <= 0) break; std::vector<std::pair<uintptr_t, int>> per; long got = mag::take_variant(ships, m.second, std::min(need, m.first), 0, &per); need -= got; debited += got; }
                    if (need > 0 && g_budget-- > 0) mk_log("P51 raid launch: %ld of %d missiles missing in the pool", need, minv);
                }
                if (reqs) break;
            }
            if (g_lbudget-- > 0) mk_log("P51 raid launch from the pool of %zu ship(s): %ld missiles debited (%d requirement(s))", ships.size(), debited, reqs);
            refresh();
        }
    }
    return mkhook_orig_raid_launch(raid, b, c, d, e, f);
} }

// Success chance (docs/raid-engine-notes-success-range.md): the "unit air defence" term of a raid is read from the wing, and a missile wing has almost none (-19% in the test). For raids planned from the salvo panel this term is
// computed from the salvo instead: neutral (0) when the selected missiles equal the requirement, up to half of the way to the full bonus of the term when twice the requirement is sent.
// Hook: CRaidSuccessChanceStandardModifier slot 11 (0x101533200): (modifier, country, raidType, unit, target) -> source value x1e5. Modifier: kind +8 (0x2eb6 = air_defence), weight +0x10, reference +0x18, start_reference +0x20, start_weight +0x28.
extern "C" {
MK_ORIG(raid_slot11, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_slot11, uintptr_t, (uintptr_t mod, uintptr_t country, uintptr_t type, uintptr_t unit, uintptr_t target)) {
    int kind = 0; if (!raids::g_salvo.empty() && mag::rd(mod + 8, &kind, 4) && kind == 0x2eb6) {
        raids::SalvoKey k; k.type = type; bool ok = true; for (int i = 0; i < 5; i++) ok = ok && mag::rd(target + 8 * i, &k.t[i], 8);
        auto it = ok ? raids::g_salvo.find(k) : raids::g_salvo.end();
        if (it != raids::g_salvo.end()) {
            int64_t w = 0, ref = 0, sref = 0, sw = 0; mag::rd(mod + 0x10, &w, 8); mag::rd(mod + 0x18, &ref, 8); mag::rd(mod + 0x20, &sref, 8); mag::rd(mod + 0x28, &sw, 8);
            double tn = (w != sw) ? (0.0 - (double)sw) / (double)(w - sw) : 0.5; if (tn < 0) tn = 0; if (tn > 1) tn = 1;
            double over = it->second - 1.0; if (over < -1) over = -1; if (over > 1) over = 1; double t = over >= 0 ? tn + (1.0 - tn) * 0.5 * over : tn + tn * over;
            return (uintptr_t)(int64_t)((double)sref + t * (double)(ref - sref));
        } }
    return mkhook_orig_raid_slot11(mod, country, type, unit, target);
} }

// End of a raid (FUN_101537ca0(raid, outcome); outcome 5 = canceled): who ended it.
extern "C" {
MK_ORIG(raid_end, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_end, uintptr_t, (uintptr_t raid, uintptr_t outcome, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    static int el = 30; if (el-- > 0) { void *fr[9]; int n = backtrace(fr, 9); char bt[260] = ""; for (int i = 1; i < n; i++) { char t[24]; snprintf(t, sizeof t, " %llx", (unsigned long long)((uintptr_t)fr[i] - mk_slide())); strncat(bt, t, sizeof bt - strlen(bt) - 1); }
        int st = 0, risk = 0; mag::rd(raid + 0x38, &st, 4); mag::rd(raid + 0x40, &risk, 4); mk_log("P53 raid end: raid %p outcome %d state %d | bt%s", (void *)raid, (int)(outcome & 0xffffffff), st, bt); }
    { std::vector<raids::Take> back; bool had = false; { std::lock_guard<std::mutex> l(raids::g_rmx); auto it = raids::g_resv.find(raid); if (it != raids::g_resv.end()) { had = true; int st = 0; mag::rd(raid + 0x38, &st, 4); if ((outcome & 0xffffffff) == 5 && st < 4) back = it->second.takes; raids::g_committed.erase(it->second.wing); raids::g_resv.erase(it); } } if (had && !back.empty()) raids::refund(back); }
    return mkhook_orig_raid_end(raid, outcome, c, d, e, f);
} }

// Per-tick validity of a raid (FUN_1015399f0, false => "raid_canceled_no_unit"): when it fails for a raid planned from the panel, log which sub-check failed.
extern "C" {
MK_ORIG(raid_valid, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_valid, uintptr_t, (uintptr_t raid, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_raid_valid(raid, b, c, d, e, f);
    static int vl = 12; if ((r & 0xff) == 0 && vl > 0 && raids::g_pending.valid) { vl--; uintptr_t sl = mk_slide(); typedef uintptr_t (*f1)(uintptr_t); typedef uintptr_t (*f2)(uintptr_t, uintptr_t);
        uintptr_t src = raid + 0xd0, unit = raid + 0xc0, type = 0; mag::rd(raid + 0x90, &type, 8);
        int a_src = (int)(((f1)(0x10153e1a0 + sl))(src) & 0xff); uintptr_t loc = ((f1)(0x10153e7a0 + sl))(src); int owner = -1, actor = -1; if (loc) mag::rd(loc + 0x188, &owner, 4); uint64_t ac = 0; if (mag::rd(raid + 0x58, &ac, 8) && ac) mag::rd(ac + 8, &actor, 4);
        int a_tgt = (int)(((f1)(0x101546c60 + sl))(raid + 0x98) & 0xff), a_unit = (int)(((f1)(0x101551290 + sl))(unit) & 0xff), a_bound = (int)(((f2)(0x101551430 + sl))(unit, raid) & 0xff), a_req = type ? (int)(((f2)(0x101523090 + sl))(type, unit) & 0xff) : -1;
        { uintptr_t comp = ((f1)(0x101551680 + sl))(unit); uint32_t uk[4] = {0, 0, 0, 0}; mag::rd(unit, uk, 16); uintptr_t wpn = comp > 0x1c8 ? comp - 0x1c8 : 0; bool insnap, committed; { std::lock_guard<std::mutex> l(raids::g_rmx); insnap = raids::g_snap.wing_ship.count(wpn) > 0; committed = raids::g_committed.count(wpn) > 0; }
          uint32_t rk = 0; if (wpn) mag::rd(wpn + 0x9c4, &rk, 4); mk_log("P53   unit refs %08x %08x | %08x %08x; composition %p => wing %p in snapshot %d committed %d (committed entries %zu), wing+0x9c4=%08x", uk[0], uk[1], uk[2], uk[3], (void *)comp, (void *)wpn, (int)insnap, (int)committed, raids::g_committed.size(), rk); }
        mk_log("P53 raid invalid: source valid %d, location %p (owner %d, actor %d), target ok %d, unit ok %d, unit bound to raid %d, requirement %d", a_src, (void *)loc, owner, actor, a_tgt, a_unit, a_bound, a_req); }
    return r;
} }

// The raid status cache (CPlayerStatusCache, updated by FUN_101500340(cache, flag) from the idle function) keeps the list of valid units per raid type and only re-evaluates a few types per tick.
// When the missile inventory of the ships changed, set its own "dirty" byte (+0x132) so the next update re-evaluates everything with the pooled requirement.
extern "C" {
MK_ORIG(cache_update, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(cache_update, uintptr_t, (uintptr_t cache, uintptr_t flag, uintptr_t c, uintptr_t d)) {
    static long forced = -1; long v = raids::g_version.load();
    if (v != forced && cache > 0x10000) { forced = v; uint8_t one = 1; *(uint8_t *)(cache + 0x132) = one; static int cl = 10; if (cl-- > 0) mk_log("P53 raid status cache invalidated (inventory version %ld)", v); }
    return mkhook_orig_cache_update(cache, flag, c, d);
} }

// Developer injector (see nf_inject.h): /private/tmp/nf_inject/go holds the path of a dylib to load; the next idle frame loads it and calls nf_inject_main once.
namespace raids {
static uintptr_t g_inject_mgr = 0;   // set by mk_raidui.h
static inline void inject_tick() {
    static const char *go = "/private/tmp/nf_inject/go"; struct stat st; if (stat(go, &st) != 0) return;
    char path[512] = ""; FILE *f = fopen(go, "r"); if (f) { if (!fgets(path, sizeof path, f)) path[0] = 0; fclose(f); } unlink(go); size_t n = strlen(path); while (n && (path[n - 1] == '\n' || path[n - 1] == '\r' || path[n - 1] == ' ')) path[--n] = 0; if (!n) return;
    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL); if (!h) { mk_log("INJ dlopen failed: %s", dlerror()); return; }
    typedef void (*fn)(const NfEnv *); fn m = (fn)dlsym(h, "nf_inject_main"); if (!m) { mk_log("INJ no nf_inject_main in %s", path); return; }
    NfEnv env; env.slide = mk_slide(); env.mgr = g_inject_mgr; env.pending = &g_pending; env.salvo = &g_salvo; env.committed = &g_committed; env.snapshot = &g_snap;
    mk_log("INJ run %s", path); m(&env); mk_log("INJ done");
}
}

// Raid creation (FUN_10151d780(raidData, type, target*, source*, unit*, risk) -> raid): when it is the raid planned in the salvo panel, take the selected missiles from the switched-on ships now and remember them.
extern "C" {
MK_ORIG(raid_create, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(raid_create, uintptr_t, (uintptr_t data, uintptr_t type, uintptr_t target, uintptr_t source, uintptr_t unit, uintptr_t risk)) {
    uintptr_t raid = mkhook_orig_raid_create(data, type, target, source, unit, risk);
    using namespace raids; uint64_t tgt[5] = {0, 0, 0, 0, 0}; for (int i = 0; i < 5; i++) mag::rd(target + 8 * i, &tgt[i], 8);
    if (mag::ptr_like(raid) && g_pending.valid && g_pending.type == type && memcmp(tgt, g_pending.target, sizeof tgt) == 0) {
        uint32_t uk[4] = {0, 0, 0, 0}; mag::rd(unit, uk, 16);
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + mk_slide()))(uk + 2); if (wp > 0x10) wp -= 0x10;
        std::vector<mag::Ship> all, ships; mag::player_ships(all); for (auto &sh : all) if (g_pending.ships_on.count(sh.ship)) ships.push_back(sh);
        Reservation rv; rv.wing = wp; rv.need = g_pending.need; rv.key.type = type; for (int i = 0; i < 5; i++) rv.key.t[i] = tgt[i]; long total = 0;
        for (auto &kv : g_pending.qty) { std::vector<std::pair<uintptr_t, int>> per; long got = mag::take_variant(ships, kv.first, kv.second, 0, &per); total += got; for (auto &pr : per) rv.takes.push_back({pr.first, kv.first, pr.second}); }
        rv.reserved = total; { std::lock_guard<std::mutex> l(g_rmx); g_resv[raid] = rv; g_committed[wp] = rv.takes.empty() ? 0 : rv.takes[0].ship; }
        mk_log("P51 raid %p created from the panel: %ld missiles reserved from %zu ship(s)", (void *)raid, total, ships.size()); g_pending = Pending(); refresh();
    }
    return raid;
} }

// ---- No automatic resupply (user rule): launcher ships get missiles back only in a friendly port. The game refills wings from the stockpile anywhere, so every increase of a wing's count while the ship is not in port is
// undone here and the equipment is returned to the stockpile. "In port" = the fleet's province has an owner (a sea province has none; confirmed owner 0 at sea). Missiles taken by raids are not an increase.
namespace raids {
static inline bool ship_in_port(uintptr_t ship) {   // the fleet sits in a land province (a port) owned by us or by a country of our faction; at sea the province has no owner
    uint64_t fl = 0, prov = 0; int owner = 0; if (!mag::rd(ship + 0x6f0, &fl, 8) || !mag::ptr_like(fl) || !mag::rd(fl + 0x1f0, &prov, 8) || !mag::ptr_like(prov) || !mag::rd(prov + 0x188, &owner, 4)) return true;
    if (owner == 0) return false; int pc = mk::player_country(); if (owner == pc) return true;
    typedef void *(*cf)(const int *); typedef uint8_t (*sf)(void *, const int *); void *oc = ((cf)(uintptr_t)(0x101277ac0 + mk_slide()))(&owner); if (!oc) return false;
    return ((sf)(uintptr_t)(0x1012560c0 + mk_slide()))(oc, &pc) != 0;   // same faction
}
static inline void stock_add(uintptr_t equip, long n) {
    int pc = mk::player_country(); if (pc <= 0 || !equip) return; typedef void *(*cf)(const int *); void *cp = ((cf)(uintptr_t)(0x101277ac0 + mk_slide()))(&pc); if (!cp) return; uint64_t E = 0; if (!mag::rd((uintptr_t)cp + 0xd10, &E, 8) || !mag::ptr_like(E)) return;
    uint64_t sa = 0; int sn = 0; if (!mag::rd(E + 0x200 + 0x20, &sa, 8) || !mag::rd(E + 0x200 + 0x2c, &sn, 4) || !mag::ptr_like(sa) || sn < 0 || sn > 100000) return;
    for (int e = 0; e < sn; e++) { uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || ent[0] != equip) continue; *(int64_t *)(sa + 16 * (uint64_t)e + 8) = (int64_t)ent[1] + (int64_t)n * 100000; return; }
}
// Global flag with a value (the submod's scripts read it; the token must be mentioned by a script, otherwise the game does not know it and nothing is set).
static inline void set_flag_value(const char *name, int value, int days) {
    uintptr_t sl = mk_slide(), gs = 0; if (!mag::rd(0x10372bf00ULL + sl, &gs, 8) || !mag::ptr_like(gs)) return; uintptr_t store = 0; if (!mag::rd(gs + 0x220, &store, 8) || !mag::ptr_like(store)) return;
    struct { const char *p; size_t n; } sv = {name, strlen(name)}; int id = ((int (*)(void *))(uintptr_t)(0x102c02480 + sl))(&sv); if (id == 0) { static int b = 3; if (b-- > 0) mk_log("P54 flag token `%s` is unknown to the game (the submod scripts are not loaded)", name); return; }
    ((void (*)(uintptr_t, int, int, int))(uintptr_t)(0x1006b7a90 + sl))(store, id, value, days);
}
static uintptr_t g_frozen[2][4096]; static std::atomic<int> g_frozen_idx{0};
static inline bool wing_frozen(uintptr_t wp) { const uintptr_t *t = g_frozen[g_frozen_idx.load(std::memory_order_acquire)]; uint32_t h = (uint32_t)((wp >> 4) * 2654435761u) & 4095; for (int i = 0; i < 64; i++) { uintptr_t v = t[(h + i) & 4095]; if (v == wp) return true; if (v == 0) return false; } return false; }
static void guard_tick() {
    static const bool revert = getenv("MK_GUARD_REVERT") && !strcmp(getenv("MK_GUARD_REVERT"), "1");
    std::vector<mag::Ship> ships; if (!mag::player_ships(ships, true)) return; std::set<uintptr_t> alive_wings, alive_ships; static int gl = 25;
    { int nxt = 1 - g_frozen_idx.load(); memset(g_frozen[nxt], 0, sizeof g_frozen[nxt]); for (auto &sh : ships) if (!ship_in_port(sh.ship)) for (auto &w : sh.wings) { uint32_t h = (uint32_t)((w.wp >> 4) * 2654435761u) & 4095; for (int i = 0; i < 64; i++) { uintptr_t &slot = g_frozen[nxt][(h + i) & 4095]; if (slot == 0) { slot = w.wp; break; } } } g_frozen_idx.store(nxt, std::memory_order_release); }
    for (auto &sh : ships) { alive_ships.insert(sh.ship); bool port = ship_in_port(sh.ship);
        for (auto &w : sh.wings) { alive_wings.insert(w.wp); auto it = g_wlast.find(w.wp); if (it == g_wlast.end()) { g_wlast[w.wp] = w.count; continue; } int cur = w.count;
            if (revert && cur > it->second && !port) { int d = cur - it->second, t = mag::wing_take(w.wp, d); if (t > 0 && w.equip) stock_add(w.equip, t); cur -= t; if (gl-- > 0) mk_log("P54 '%s' at sea: %d missile(s) added to a wing by the game were returned to the stockpile (resupply only in port)", sh.name.c_str(), t); }
            g_wlast[w.wp] = cur; } }
    for (auto it = g_wlast.begin(); it != g_wlast.end();) { if (!alive_wings.count(it->first)) it = g_wlast.erase(it); else ++it; }
    // Launcher ships that must go to a friendly port to reload (low on missiles, not in port, not committed to a raid, have carried missiles before): rebuilt once per game hour and handed to the game's own automatic
    // port trip (hooks fleet_update / repair_count / repair_detach / port_find at the end of this file). No order is issued from here. Threshold: fraction of the ship's missile slots (MK_IDLE_RETURN_BELOW, default 0.5); MK_IDLE_RETURN=off disables.
    { static int last_h = 0; static const bool off = getenv("MK_IDLE_RETURN") && !strcmp(getenv("MK_IDLE_RETURN"), "off"); static const double below = getenv("MK_IDLE_RETURN_BELOW") ? atof(getenv("MK_IDLE_RETURN_BELOW")) : 0.5;
      int h = mk::hours(); if (!off && h > 0 && h != last_h) { last_h = h; int cap = 4; mag::rd(0x103728588ULL + mk_slide(), &cap, 4); if (cap < 1 || cap > 64) cap = 4; std::set<uintptr_t> committed_ships; { std::lock_guard<std::mutex> l(g_rmx); for (auto &kv : g_resv) for (auto &t : kv.second.takes) committed_ships.insert(t.ship); }
        static std::map<uintptr_t, long> peak; for (auto &sh : ships) if (sh.total > peak[sh.ship]) peak[sh.ship] = sh.total;   // only ships that have carried missiles are sent back (a launcher with empty slots by design stays put)
        std::set<uintptr_t> needy_next; static int dl = 40;
        for (auto &sh : ships) { double full = (double)sh.wings.size() * cap; if (sh.wings.empty() || full <= 0 || (double)sh.total / full >= below || peak[sh.ship] <= 0) continue; bool inport = ship_in_port(sh.ship), comm = committed_ships.count(sh.ship) > 0;
            if (dl-- > 0) mk_log("P55 check '%s': %ld of %.0f missiles, in port %d, committed %d%s", sh.name.c_str(), sh.total, full, (int)inport, (int)comm, (inport || comm) ? " -> not sent" : " -> needs to reload");
            if (!inport && !comm) needy_next.insert(sh.ship); }
        std::set<uintptr_t> keep_next; { std::lock_guard<std::mutex> l(g_rmx); for (auto it = g_trip.begin(); it != g_trip.end();) { bool alive = false, full = false; for (auto &sh : ships) if (sh.ship == it->first) { alive = true; double fl = (double)sh.wings.size() * cap; full = fl > 0 && (double)sh.total / fl >= 0.9; } if (!alive || full || h - it->second > 480) { if (alive && full) { static int tl = 15; if (tl-- > 0) mk_log("P55 ship %p is full again: reload trip finished", (void *)it->first); } it = g_trip.erase(it); } else { keep_next.insert(it->first); ++it; } } }
        { std::lock_guard<std::mutex> l(g_rmx); g_needy = needy_next; g_keep = keep_next; } } }
    // ships destroyed before a raid launched: their reserved missiles are lost, the salvo is weaker, no ship left = canceled
    std::vector<uintptr_t> to_cancel; { std::lock_guard<std::mutex> l(g_rmx);
        for (auto &kv : g_resv) { auto &rv = kv.second; long lost = 0; std::vector<Take> keep; for (auto &t : rv.takes) { if (alive_ships.count(t.ship)) keep.push_back(t); else lost += t.n; }
            if (lost > 0) { rv.takes = keep; long left = 0; for (auto &t : keep) left += t.n; double ratio = rv.need > 0 ? (double)left / (double)rv.need : 1.0; g_salvo[rv.key] = ratio; mk_log("P54 raid %p: %ld reserved missile(s) lost with destroyed ship(s); %ld left (%.0f%% of the requirement)", (void *)kv.first, lost, left, ratio * 100.0); if (keep.empty()) to_cancel.push_back(kv.first); } } }
    for (uintptr_t r : to_cancel) { mk_log("P54 raid %p canceled: every ship that carried its missiles was destroyed", (void *)r); mkhook_orig_raid_end(r, 5, 0, 0, 0, 0); }
}
}

// Wing capacity (FUN_10004dc20(wing) -> int): the game asks every wing for missiles while its count is below this value ("deploying from stockpile"). For launcher-ship wings of a ship that is NOT in a friendly port the capacity
// is reported as the current count, so nothing is requested; in port the real capacity applies and the game resupplies the wing as usual.
extern "C" {
MK_ORIG(wing_cap, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(wing_cap, uintptr_t, (uintptr_t wing, uintptr_t b, uintptr_t c, uintptr_t d)) {
    uintptr_t r = mkhook_orig_wing_cap(wing, b, c, d); int cap = (int)(r & 0xffffffff), cnt = 0;
    { uintptr_t ra = (uintptr_t)__builtin_return_address(0) - mk_slide(); if (ra >= 0x101000000ULL) return r; }   // interface code (ship and base screens, picker) always sees the real capacity; only the game's own supply code is told "full"
    { static struct stat stl; if (stat("/private/tmp/nf_cap_log", &stl) == 0 && cap > 0 && raids::wing_frozen(wing)) { static std::set<uintptr_t> seen; static std::mutex mx; uintptr_t ra = (uintptr_t)__builtin_return_address(0) - mk_slide(); int c0 = -1; mag::rd(wing + 0x74, &c0, 4);
          std::lock_guard<std::mutex> l(mx); uintptr_t key = ra * 8 + (c0 == 0 ? 1 : 0); if (seen.size() < 200 && seen.insert(key).second) mk_log("P56 wing_cap of a frozen wing called from %llx (count %d, cap %d)", (unsigned long long)ra, c0, cap); } }
    // Only the game's supply code (priority of the request, "can receive", the two receive routines) is told "full"; the hourly update that drops a wing without capacity keeps seeing the real value, so an empty slot stays 0/4.
    { static const struct { uintptr_t lo, n; } demand[] = {{0x100054ad0, 71}, {0x100054b20, 430}, {0x100055640, 435}, {0x100055810, 365}}; uintptr_t ra = (uintptr_t)__builtin_return_address(0) - mk_slide(); bool dem = false; for (auto &x : demand) if (ra >= x.lo && ra < x.lo + x.n) { dem = true; break; }
      if (dem && cap > 0 && raids::wing_frozen(wing) && mag::rd(wing + 0x74, &cnt, 4) && cnt >= 0 && cnt < cap) return (uintptr_t)(uint32_t)cnt; }
    return r;
} }

// Port finder of the repair order (FUN_100ad3a50(fleet, flag) -> port object or 0): it counts the damaged ships of the fleet and finds no port when there are none. While g_force_port is set (our return-to-port command)
// the same search is run with one damaged ship (FUN_100ad7420(fleet, fleet+0x1d8, province id, damaged count, flag) -> port id; the id is turned into the port object by gamestate vfn +0x58, like the original).
extern "C" {
MK_ORIG(port_find, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(port_find, uintptr_t, (uintptr_t fleet, uintptr_t flag, uintptr_t c, uintptr_t d)) {
    if (!::g_force_port && ::g_reload_fleet != fleet) return mkhook_orig_port_find(fleet, flag, c, d);
    uintptr_t sl = mk_slide(); uint64_t prov = 0; int pid = 0; if (!mag::rd(fleet + 0x1f0, &prov, 8) || !mag::ptr_like(prov) || !mag::rd(prov + 0x9c, &pid, 4)) return 0;
    int port = ((int (*)(uintptr_t, uintptr_t, int, int, uint8_t))(uintptr_t)(0x100ad7420 + sl))(fleet, fleet + 0x1d8, pid, 1, (uint8_t)(flag & 0xff)); static int pl = 10;
    if (port == 0) { if (pl-- > 0) mk_log("P55 no friendly port found for fleet %p", (void *)fleet); return 0; }
    uint64_t gs = 0, vt = 0, fn = 0; if (!mag::rd(0x10372bf00ULL + sl, &gs, 8) || !mag::ptr_like(gs) || !mag::rd(gs, &vt, 8) || !mag::rd(vt + 0x58, &fn, 8) || !fn) return 0;
    uintptr_t obj = ((uintptr_t (*)(uint64_t, int))fn)(gs, port); if (pl-- > 0) mk_log("P55 port %d (%p) chosen for the idle fleet %p", port, (void *)obj, (void *)fleet); return obj;
} }

// The game's own automatic port trip for ships (fleet update FUN_100ac78e0, activity "none"): FUN_100ad1250(fleet) counts the ships that want repair; when it is above 0 the whole fleet goes to the nearest friendly port
// (FUN_100ad1c60) if the fleet's "detach" option (+0x4ec) is off or every ship is counted; otherwise FUN_100ad14d0(fleet, n) detaches the n MOST DAMAGED ships (weight = max strength - strength) into their own force that sails
// to a repair port alone. The same machinery now serves a launcher ship that must reload (set g_needy): while its fleet is being updated (hook fleet_update) the needy ships are counted, the detach option is switched on (and restored
// afterwards) so ONLY those ships leave, they weigh as the most damaged during the detach call (current strength lowered to half of the maximum and restored right after), and the port finder answers although nothing is damaged.
static inline int needy_in_fleet(uintptr_t fleet, std::vector<uintptr_t> *out, int *total) {
    int n = 0; uint64_t arr = 0; if (total) *total = 0; if (!mag::rd(fleet + 0x34c, &n, 4) || !mag::rd(fleet + 0x340, &arr, 8) || n < 1 || n > 512 || !mag::ptr_like(arr)) return 0; if (total) *total = n;
    std::lock_guard<std::mutex> l(raids::g_rmx); if (raids::g_needy.empty()) return 0; int c = 0; for (int i = 0; i < n; i++) { uint64_t sh = 0; if (mag::rd(arr + 8 * (uint64_t)i, &sh, 8) && raids::g_needy.count(sh)) { c++; if (out) out->push_back(sh); } } return c;
}
extern "C" {
MK_ORIG(fleet_update, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(fleet_update, uintptr_t, (uintptr_t fleet, uintptr_t b, uintptr_t c, uintptr_t d)) {
    std::vector<uintptr_t> nd; int tot = 0; if (needy_in_fleet(fleet, &nd, &tot) == 0) return mkhook_orig_fleet_update(fleet, b, c, d);
    uint8_t flag = 0; mag::rd(fleet + 0x4ec, &flag, 1); bool set = false; if ((int)nd.size() < tot && !flag) { *(uint8_t *)(fleet + 0x4ec) = 1; set = true; }
    ::g_reload_fleet = fleet; uintptr_t r = mkhook_orig_fleet_update(fleet, b, c, d); ::g_reload_fleet = 0; if (set) *(uint8_t *)(fleet + 0x4ec) = flag; return r;
} }
extern "C" {
MK_ORIG(repair_count, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(repair_count, uintptr_t, (uintptr_t fleet, uintptr_t b, uintptr_t c, uintptr_t d)) {
    uintptr_t r = mkhook_orig_repair_count(fleet, b, c, d); if ((int)(r & 0xffffffff) > 0 || ::g_reload_fleet != fleet) return r;
    std::vector<uintptr_t> nd; int tot = 0; int n = needy_in_fleet(fleet, &nd, &tot); if (n > 0) { { int hh = mk::hours(); std::lock_guard<std::mutex> l(raids::g_rmx); for (uintptr_t x : nd) if (!raids::g_trip.count(x)) raids::g_trip[x] = hh; } static int rl = 15; if (rl-- > 0) mk_log("P55 fleet %p: %d of %d ship(s) must reload; the game's automatic port trip is used", (void *)fleet, n, tot); return (uintptr_t)(uint32_t)n; }
    return r;
} }
extern "C" {
MK_ORIG(repair_detach, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(repair_detach, uintptr_t, (uintptr_t fleet, uintptr_t n, uintptr_t c, uintptr_t d)) {
    if (::g_reload_fleet != fleet) return mkhook_orig_repair_detach(fleet, n, c, d);
    std::vector<uintptr_t> nd; int tot = 0; needy_in_fleet(fleet, &nd, &tot); struct Sv { uintptr_t ship; int64_t cur; }; std::vector<Sv> sv; uintptr_t sl = mk_slide();
    for (uintptr_t sh : nd) { int64_t cur = 0; if (!mag::rd(sh + 0x6c0, &cur, 8)) continue; int64_t mx = ((int64_t (*)(uintptr_t))(uintptr_t)(0x1009d7bf0 + sl))(sh); if (mx <= 0) continue; sv.push_back({sh, cur}); *(int64_t *)(sh + 0x6c0) = mx / 2; }
    uintptr_t r = mkhook_orig_repair_detach(fleet, n, c, d);
    for (auto &x : sv) *(int64_t *)(x.ship + 0x6c0) = x.cur;
    static int dl = 15; if (dl-- > 0) mk_log("P55 fleet %p: %zu ship(s) detached to reload (result %d)", (void *)fleet, nd.size(), (int)(r & 0xff)); return r;
} }

// Per-tick handler of the repair activity (FUN_100ad1ca0(fleet)): it ends the activity and sends the ship back to its fleet as soon as no ship of the force is damaged (strength below max) or has a damaged critical part (ship+0x8c4).
// For a ship on a reload trip that is not full yet, ship+0x8c4 is raised for the duration of the call, so the game keeps the trip going: the ship sails to the port, stays while the wings refill (the supply code sees the real
// capacity there) and only then rejoins.
extern "C" {
MK_ORIG(repair_tick, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(repair_tick, uintptr_t, (uintptr_t fleet, uintptr_t b, uintptr_t c, uintptr_t d)) {
    int n = 0; uint64_t arr = 0; if (!mag::rd(fleet + 0x34c, &n, 4) || !mag::rd(fleet + 0x340, &arr, 8) || n < 1 || n > 512 || !mag::ptr_like(arr)) return mkhook_orig_repair_tick(fleet, b, c, d);
    struct Sv { uintptr_t ship; int32_t v; }; std::vector<Sv> sv; bool any = false;
    { std::lock_guard<std::mutex> l(raids::g_rmx); if (!raids::g_keep.empty() || !raids::g_needy.empty()) { any = true;
        for (int i = 0; i < n; i++) { uint64_t sh = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &sh, 8)) continue; if (!raids::g_keep.count(sh) && !raids::g_needy.count(sh)) continue; int32_t v = 0; if (mag::rd(sh + 0x8c4, &v, 4) && v == 0) sv.push_back({sh, v}); } } }
    if (!any || sv.empty()) return mkhook_orig_repair_tick(fleet, b, c, d);   // the original is never called while the lock is held: it can re-enter the fleet hooks, which take the same lock
    for (auto &x : sv) *(int32_t *)(x.ship + 0x8c4) = 1;
    uintptr_t r = mkhook_orig_repair_tick(fleet, b, c, d); for (auto &x : sv) *(int32_t *)(x.ship + 0x8c4) = x.v; return r;
} }
