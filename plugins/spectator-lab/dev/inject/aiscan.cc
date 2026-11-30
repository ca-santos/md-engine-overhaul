// Read-only. Phase 0 of the AI missile support (see the plan in the chat of 2026-11-26): what do the countries (AI and player) have at this moment?
// For every country tag 1..399 that has an air container:
//   * the launcher bases of the container list (container+0x28): ship bases (base+0x68 == 0) and land bases with their kind (+0x7c), capacity (+0x78), type mask (+0x88),
//     slot count (+0x3c), wings (empty ones included), missiles per class, ship flags (submarine +0x5f0 & 0x80, launcher +0x5f4 & 0x20, carrier hull +0x5f2 & 0x40),
//     design cell stats (ship +0x340 stat 71 and +0x350 stat 73, raw int64 x1e5), fleet province owner (fleet+0x1f0 -> province+0x188: 0 at sea, the owner tag in port);
//   * the hangar list (container+0x10) size, so that carriers can be told from launchers;
//   * the stockpile (country+0xd10 -> +0x200 map) entries that are missile variants, grouped by class (guided, hypersonic, ballistic, nuclear_ballistic, nuclear, sam) with the variant name.
// Output: one summary line per country with something (INJ AI ...) in modkit.log, and the full table in /private/tmp/nf_ai_scan_<gamehour>.tsv (bases) and ..._stock.tsv (stockpile).
// Run it twice a few game days apart to see the AI production (stock deltas) and any wing creation. Calls only gamestate getters that the plugin already uses; no writes.
#include <stdio.h>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"

static uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static int ri(uintptr_t a) { int v = -1; mag::rd(a, &v, 4); return v; }
static const char *cls_of(const std::string &k) {
    if (k.compare(0, 11, "sam_missile") == 0) return "sam";
    if (k.compare(0, 6, "guided") == 0) return "guided";
    if (k.compare(0, 10, "hypersonic") == 0) return "hyper";
    if (k.compare(0, 24, "nuclear_ballistic_missil") == 0) return "nucballistic";
    if (k.compare(0, 7, "nuclear") == 0) return "nuclear";
    if (k.compare(0, 9, "ballistic") == 0) return "ballistic";
    return nullptr;
}
extern "C" void nf_inject_main(const NfEnv *env) {
    auto t_start = std::chrono::steady_clock::now(); uintptr_t sl = env->slide; int hour = mk::hours(); int player = mk::player_country();
    char p1[96], p2[96]; snprintf(p1, sizeof p1, "/private/tmp/nf_ai_scan_%d.tsv", hour); snprintf(p2, sizeof p2, "/private/tmp/nf_ai_scan_%d_stock.tsv", hour);
    FILE *f1 = fopen(p1, "w"), *f2 = fopen(p2, "w"); if (!f1 || !f2) { mk_log("INJ AI cannot open output files"); if (f1) fclose(f1); if (f2) fclose(f2); return; }
    fprintf(f1, "tag\tplayer\tkind_of_base\tname\tbase_kind\tcap78\tmask88\tslots3c\twings\tempty_wings\tmissiles\tclasses\tsub\tlauncher_flag\tcarrier_hull\tstat71\tstat73\tprov_owner\tvariants\tempty_wing_types\n");
    fprintf(f2, "tag\tplayer\tclass\tvariant\tamount\n");
    int countries = 0, tot_ship_bases = 0, tot_empty_ship_bases = 0, tot_filled_ship_bases = 0, tot_land_filled = 0; long tot_ship_missiles = 0;
    for (int tag = 1; tag < 400; tag++) {
        int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue;
        int shipb = 0, shipb_k1 = 0, shipb_launcher = 0, shipb_filled = 0, shipb_wings = 0, shipb_emptywings = 0, landb = 0, landb_filled = 0, subs = 0, carriers = 0; long ship_missiles = 0, land_missiles = 0; std::map<std::string, long> shipcls, stockcls;
        int hang = -1; mag::rd((uintptr_t)cont + 0x10 + 0xc, &hang, 4);
        uint64_t arr = 0; int n = 0;
        if (mag::rd((uintptr_t)cont + 0x28, &arr, 8) && mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) && mag::ptr_like(arr) && n > 0 && n <= 20000) {
            for (int i = 0; i < n; i++) {
                uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; uint64_t land = rq(base + 0x68); int kind = ri(base + 0x7c), cap = ri(base + 0x78), slots = ri(base + 0x3c); uint64_t mask = rq(base + 0x88);
                std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, true);
                int nw = 0, ne = 0; long miss = 0; std::map<std::string, long> cls; std::string vars, evars; std::set<uintptr_t> seen;
                for (auto &x : w) { if (seen.insert(x.wp).second) { nw++; if (x.wcount <= 0) ne++; } if (x.equip && x.count == 0 && x.wcount <= 0 && evars.size() < 300) evars += mag::variant_name(x.equip) + "<" + strike::vkey(x.equip) + ">; ";
 if (x.equip && x.count > 0) { std::string k = strike::vkey(x.equip); const char *c = cls_of(k); if (c) { cls[c] += x.count; miss += x.count; } if (vars.size() < 300) vars += mag::variant_name(x.equip) + " x" + std::to_string(x.count) + "; "; } }
                std::string cs; for (auto &kv : cls) cs += kv.first + "=" + std::to_string(kv.second) + ",";
                if (land) { landb++; if (miss > 0) { landb_filled++; land_missiles += miss; tot_land_filled++; fprintf(f1, "%d\t%d\tland\t%s\t%d\t%d\t%llx\t%d\t%d\t%d\t%ld\t%s\t-\t-\t-\t-\t-\t-\t%s\n", tag, tag == player, strike::land_name((uintptr_t)base).c_str(), kind, cap, (unsigned long long)mask, slots, nw, ne, miss, cs.c_str(), vars.c_str()); } continue; }
                // ship base
                shipb++; if (kind == 1) shipb_k1++; uintptr_t ship = mag::ship_of_base((uintptr_t)base); uint8_t f0 = 0, f4 = 0, f2 = 0; int64_t s71 = -1, s73 = -1; int owner = -1; std::string nm = "?";
                if (ship) { mag::rd(ship + 0x5f0, &f0, 1); mag::rd(ship + 0x5f4, &f4, 1); mag::rd(ship + 0x5f2, &f2, 1); mag::rd(ship + 0x340, &s71, 8); mag::rd(ship + 0x350, &s73, 8); nm = mag::ship_name(ship);
                    uint64_t fl = rq(ship + 0x6f0); if (mag::ptr_like(fl)) { uint64_t pv = rq(fl + 0x1f0); if (mag::ptr_like(pv)) owner = ri(pv + 0x188); } }
                bool lf = (f4 & 0x20) != 0, sub = (f0 & 0x80) != 0, car = (f2 & 0x40) != 0; if (lf) shipb_launcher++; if (sub) subs++; if (car) carriers++;
                shipb_wings += nw; shipb_emptywings += ne; if (miss > 0) { shipb_filled++; ship_missiles += miss; for (auto &kv : cls) shipcls[kv.first] += kv.second; }
                // log every launcher base (kind 1 or launcher flag); other ship bases (hangars in the list, if any) only counted
                if (lf || kind == 1) fprintf(f1, "%d\t%d\tship\t%s\t%d\t%d\t%llx\t%d\t%d\t%d\t%ld\t%s\t%d\t%d\t%d\t%lld\t%lld\t%d\t%s\t%s\n", tag, tag == player, nm.c_str(), kind, cap, (unsigned long long)mask, slots, nw, ne, miss, cs.c_str(), (int)sub, (int)lf, (int)car, (long long)s71, (long long)s73, owner, vars.c_str(), evars.c_str());
            }
        }
        // stockpile
        uint64_t E = rq((uintptr_t)cp + 0xd10); long stock_total = 0;
        if (mag::ptr_like(E)) { uint64_t sa = rq(E + 0x200 + 0x20); int sn = ri(E + 0x200 + 0x2c);
            if (mag::ptr_like(sa) && sn > 0 && sn < 20000) for (int e = 0; e < sn; e++) { uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || !mag::ptr_like(ent[0]) || (int64_t)ent[1] <= 0) continue;
                std::string k = strike::vkey(ent[0]); const char *c = cls_of(k); if (!c) continue; long amt = (long)((int64_t)ent[1] / 100000); stockcls[c] += amt; stock_total += amt;
                fprintf(f2, "%d\t%d\t%s\t%s\t%ld\n", tag, tag == player, c, (mag::variant_name(ent[0]) + "<" + k + ">").c_str(), amt); } }
        countries++; tot_ship_bases += shipb; tot_filled_ship_bases += shipb_filled; tot_empty_ship_bases += shipb_k1 - shipb_filled; tot_ship_missiles += ship_missiles;
        if (shipb_launcher > 0 || landb_filled > 0 || stock_total > 0) {
            std::string sc, stc; for (auto &kv : shipcls) sc += kv.first + "=" + std::to_string(kv.second) + ","; for (auto &kv : stockcls) stc += kv.first + "=" + std::to_string(kv.second) + ",";
            mk_log("INJ AI tag %d%s: kind-1 ship bases %d (filled %d, subs %d), ship bases %d, carriers %d, hangars %d, ship wings %d (%d empty), ship missiles %ld [%s]; land bases %d (filled %d, %ld missiles); stock %ld [%s]",
                   tag, tag == player ? " (PLAYER)" : "", shipb_k1, shipb_filled, subs, shipb, carriers, hang, shipb_wings, shipb_emptywings, ship_missiles, sc.c_str(), landb, landb_filled, land_missiles, stock_total, stc.c_str()); }
    }
    fclose(f1); fclose(f2);
    mk_log("INJ AI hour %d player %d: %d countries scanned, %d ship bases in launcher lists, %d launcher ships WITH missiles, %d launcher ships WITHOUT missiles, %ld missiles on ships, %d land bases with missiles", hour, player, countries, tot_ship_bases, tot_filled_ship_bases, tot_empty_ship_bases, tot_ship_missiles, tot_land_filled);
    mk_log("INJ AI tables: %s and %s", p1, p2); mk_log("INJ AI scan of all countries took %.0f ms (reads, text, two files)", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_start).count());
}
