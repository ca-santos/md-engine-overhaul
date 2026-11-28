// AI launcher ships: create the missing missile wings (empty, marked with a missile type) so that the engine fills them from the country's stock as the AI produces missiles.
// Evidence (docs/missile-ai-research.md): the AI never creates a second wing, 109 of 568 launcher bases had no wing at all, the engine refills any marked wing from the stockpile,
// and the command queue accepts CDeployAirWingCommand for another country (tools: dev/inject/aicreate.cc; first try crashed because the 4th argument is the base OBJECT, not its key).
// Rules, once per game day per country, a few countries per idle tick (6 ms budget):
//   * a ship base (kind 1) gets wings up to ceil(cells / 4), at most MK_AI_WINGS_MAX (default 6): strike cells (ship+0x350, stat 73) -> attack wings, anti-air cells (ship+0x340, stat 71) -> SAM wings;
//   * missing wings are posted as the rocket picker does: pool with the variant at amount 0, FUN_100202100 + FUN_10284d480, at most 2 per base per day;
//   * variant per class: the best variant of the country's production lines, else stock, else an existing wing; attack = guided/hypersonic first, ballistic second;
//   * deterrence: a submarine of a country that has a nuclear missile variant gets one nuclear wing when (ship pointer / 16) % 3 == 0 (about every third boat).
// Switch: `mk_ai_wings` (exported, 0 = off) or env MK_AI_WINGS=off. Only other countries than the player; main thread only (called from raids::tick).
#pragma once
#include <chrono>
#include <algorithm>
#include <set>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include <new>
#include <cstring>
#include "mk_magazine.h"
#include "mk_strike.h"

extern "C" volatile int mk_ai_wings = 1;
extern "C" volatile int mk_ai_wings_max = 0;   // 0 = max_wings_per_base of data/balance.json (6); a value above 0 overrides it (injector aiw_switch.cc)
namespace aiw {
enum Cls { C_SAM = 0, C_ATT = 1, C_NUC = 2, C_NONE = 3 };
struct Best { uintptr_t v = 0; int rank = -1; int64_t cost = -1; };
struct Protos { Best b[3]; };
static inline int rank_of(const std::string &k, Cls *c) {
    if (k.compare(0, 11, "sam_missile") == 0) { *c = C_SAM; return 1; }
    if (k.compare(0, 24, "nuclear_ballistic_missil") == 0) { *c = C_NUC; return 3; }
    if (k.compare(0, 7, "nuclear") == 0) { *c = C_NUC; return 2; }
    if (k.compare(0, 6, "guided") == 0 || k.compare(0, 10, "hypersonic") == 0) { *c = C_ATT; return 3; }
    if (k.compare(0, 9, "ballistic") == 0) { *c = C_ATT; return 2; }
    *c = C_NONE; return -1;
}
static inline void offer(Protos &p, uintptr_t v, int64_t cost) {
    if (!mag::ptr_like(v)) return; Cls c; int r = rank_of(strike::vkey(v), &c); if (c == C_NONE) return; Best &b = p.b[c]; if (r > b.rank || (r == b.rank && cost > b.cost)) { b.v = v; b.rank = r; b.cost = cost; }
}
static inline uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static inline int ri(uintptr_t a) { int v = -1; mag::rd(a, &v, 4); return v; }

// Best missile variants of a country: production lines first (E+0x58 array, E+0x64 count, line+0x88 variant, line+0x28 unit cost), then the stockpile (E+0x200 map).
static inline void protos_of(void *cp, Protos &p) {
    uint64_t E = rq((uintptr_t)cp + 0xd10); if (!mag::ptr_like(E)) return;
    int n = ri(E + 0x64); uint64_t arr = rq(E + 0x58); if (n > 0 && n < 2000 && mag::ptr_like(arr)) for (int i = 0; i < n; i++) { uint64_t ln = rq(arr + 8 * (uint64_t)i); if (mag::ptr_like(ln)) offer(p, (uintptr_t)rq(ln + 0x88), (int64_t)rq(ln + 0x28)); }
    uint64_t sa = rq(E + 0x200 + 0x20); int sn = ri(E + 0x200 + 0x2c);
    if (mag::ptr_like(sa) && sn > 0 && sn < 20000) for (int e = 0; e < sn; e++) { uint64_t ent[2]; if (mag::rd(sa + 16 * (uint64_t)e, ent, 16) && (int64_t)ent[1] > 0) offer(p, (uintptr_t)ent[0], 0); }
}

// Posts CDeployAirWingCommand for `tag` on a launcher base with an empty wing of `variant` (see dev/inject/aicreate.cc). The pool's two small arrays are not freed (about 64 bytes per command).
static inline bool post_deploy(int tag, uintptr_t base, uintptr_t variant) {
    uintptr_t sl = mk_slide();
    typedef void (*pool_ctor_t)(void *); typedef void (*pool_add_t)(void *, uintptr_t, long); typedef void (*cmd_ctor_t)(void *, const int *, const int *, uintptr_t, long, void *, long, uint8_t, long); typedef uintptr_t (*get_q_t)(uintptr_t); typedef uint64_t (*post_t)(uintptr_t, void *, int);
    uintptr_t qobj = (uintptr_t)rq(0x10372be88 + sl); if (!mag::ptr_like(qobj)) return false; uintptr_t vt = (uintptr_t)rq(qobj); if (!mag::ptr_like(vt)) return false; uintptr_t getq = (uintptr_t)rq(vt + 0x90); if (!mag::ptr_like(getq)) return false;
    alignas(16) unsigned char pool[0x80]; memset(pool, 0, sizeof pool); ((pool_ctor_t)(uintptr_t)(0x1011df0f0 + sl))(pool); ((pool_add_t)(uintptr_t)(0x1011e1e90 + sl))(pool, variant, 0); pool[0x38] = 1;
    uintptr_t queue = ((get_q_t)getq)(qobj); if (!mag::ptr_like(queue)) return false; int exile = 0, tg = tag;
    void *cmd = ::operator new(0xa8); memset(cmd, 0, 0xa8); ((cmd_ctor_t)(uintptr_t)(0x100202100 + sl))(cmd, &tg, &exile, base, 0, pool, 0, 1, 0);
    return (((post_t)(uintptr_t)(0x10284d480 + sl))(queue, cmd, 0) & 0xff) != 0;
}

static std::map<uintptr_t, int> g_posted;   // base -> game hour of the last command (a command runs on the next tick; do not post twice)
static long g_total = 0;

// One country. Returns the number of commands posted.
static inline int country(int tag, int hour, bool log_it) {
    uintptr_t sl = mk_slide(); int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) return 0; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return 0;
    uint64_t arr = rq((uintptr_t)cont + 0x28); int n = ri((uintptr_t)cont + 0x28 + 0xc); if (!mag::ptr_like(arr) || n <= 0 || n > 20000) return 0;
    Protos pr; bool have_protos = false; int posted = 0; strike::tune(); const int mw0 = mk_ai_wings_max > 0 ? mk_ai_wings_max : strike::AI_MAX_WINGS; const int maxw = mw0 < 1 ? 1 : mw0 > 40 ? 40 : mw0; const int cpw = strike::AI_CELLS_PER_WING;
    for (int i = 0; i < n; i++) {
        uint64_t b = rq(arr + 8 * (uint64_t)i); if (!mag::ptr_like(b) || rq(b + 0x68) != 0 || ri(b + 0x7c) != 1) continue;   // ship launcher bases only
        int cap = ri(b + 0x78); if (cap <= 0 || cap > 4096) continue; int total_t = (cap + cpw - 1) / cpw; if (total_t > maxw) total_t = maxw;
        std::vector<mag::Wing> w; mag::base_wings((uintptr_t)b, w, true); std::set<uintptr_t> seen; int have[3] = {0, 0, 0}; int nw = 0;
        for (auto &x : w) { if (!seen.insert(x.wp).second) continue; nw++; Cls c = C_ATT; if (x.equip) { Cls cc; rank_of(strike::vkey(x.equip), &cc); if (cc != C_NONE) c = cc; } have[c]++; }
        if (nw >= total_t) continue;
        auto pi = g_posted.find((uintptr_t)b); if (pi != g_posted.end() && hour - pi->second < 20) continue;
        uintptr_t ship = mag::ship_of_base((uintptr_t)b); if (!ship) continue; int64_t s71 = 0, s73 = 0; uint8_t f0 = 0; mag::rd(ship + 0x340, &s71, 8); mag::rd(ship + 0x350, &s73, 8); mag::rd(ship + 0x5f0, &f0, 1);
        int c71 = (int)(s71 / 100000), c73 = (int)(s73 / 100000); if (c71 < 0) c71 = 0; if (c73 < 0) c73 = 0;
        int tsam = (c71 + cpw - 1) / cpw, tatt = (c73 + cpw - 1) / cpw; if (tsam + tatt == 0) tatt = total_t; if (tsam + tatt > total_t) { tsam = tsam > 0 ? std::max(1, tsam * total_t / (tsam + tatt)) : 0; tatt = total_t - tsam; }
        if (!have_protos) { protos_of(cp, pr); have_protos = true; }
        bool sub = (f0 & 0x80) != 0; bool deter = sub && pr.b[C_NUC].v && c73 >= strike::AI_NUC_MIN_CELLS && ((ship >> 4) % strike::AI_NUC_EVERY) == 0;
        int need_nuc = deter && have[C_NUC] == 0 ? 1 : 0; int need_att = tatt - have[C_ATT] - (deter ? have[C_NUC] : 0) - need_nuc; if (need_att < 0) need_att = 0; int need_sam = tsam - have[C_SAM]; if (need_sam < 0) need_sam = 0;
        Cls order[3]; int cnt[3]; int k = 0; if (need_nuc) { order[k] = C_NUC; cnt[k++] = need_nuc; } if (need_att) { order[k] = C_ATT; cnt[k++] = need_att; } if (need_sam) { order[k] = C_SAM; cnt[k++] = need_sam; }
        int left = std::min(strike::AI_WINGS_PER_STEP, total_t - nw); bool did = false;   // never above the target (first test: 16 Russian ships got a 7th wing)
        for (int j = 0; j < k && left > 0; j++) { uintptr_t v = pr.b[order[j]].v; if (!v) continue; int m = cnt[j] < left ? cnt[j] : left;
            for (int q = 0; q < m; q++) { if (post_deploy(tag, (uintptr_t)b, v)) { left--; posted++; did = true; g_total++; if (log_it) { static int lg = 40; if (lg-- > 0) mk_log("P61 AI tag %d ship '%s' (cells strike %d, AA %d, wings %d of %d): new %s wing '%s'", tag, mag::ship_name(ship).c_str(), c73, c71, nw, total_t, order[j] == C_NUC ? "nuclear" : order[j] == C_SAM ? "SAM" : "attack", mag::variant_name(v).c_str()); } } } }
        if (did) g_posted[(uintptr_t)b] = hour;
    }
    return posted;
}

// Called from the idle tick: about every 300 ms, up to 12 countries with a 6 ms budget, each country once per game day.
static inline void step() {
    static const bool env_off = getenv("MK_AI_WINGS") && !strcmp(getenv("MK_AI_WINGS"), "off"); if (env_off || !mk_ai_wings) return;
    int pc = mk::player_country(), h = mk::hours(); if (pc <= 0 || h <= 0) return;
    static int cursor = 1; static int last_day[400]; static int last_h = 0; if (h < last_h - 24) { memset(last_day, 0, sizeof last_day); g_posted.clear(); } last_h = h;   // a loaded older save: start again
    auto t0 = std::chrono::steady_clock::now(); int cmds = 0; int today = h / 24 + 1;
    for (int k = 0; k < 12; k++) { if (k > 0 && std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(6)) break; if (cursor >= 400) cursor = 1; int tag = cursor++; if (tag == pc || last_day[tag] == today) continue; last_day[tag] = today; cmds += country(tag, h, true); if (cmds >= 24) break; }
    static long last_total = 0; static int last_log_day = 0; if (g_total != last_total && today - last_log_day >= 5) { last_log_day = today; last_total = g_total; mk_log("P61 AI wings: %ld command(s) posted so far", g_total); }
}
}  // namespace aiw
