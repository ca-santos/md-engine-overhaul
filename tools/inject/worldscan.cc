// Read-only timing: scans every country (tags 1..400) for ships with missile wings (guided/hypersonic/ballistic variants), like the player_ships scan but for all countries.
#include <set>
#include <map>
#include <chrono>
#include "mk_magazine.h"
#include "nf_inject.h"
#include "mk_strike.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    auto t0 = std::chrono::steady_clock::now(); uintptr_t sl = env->slide; int countries = 0, ships = 0, wings = 0; std::map<int, long> per;
    for (int tag = 1; tag < 400; tag++) { int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue; countries++;
        uint64_t arr = 0; int n = 0; if (!mag::rd((uintptr_t)cont + 0x28, &arr, 8) || !mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4) || !mag::ptr_like(arr) || n < 0 || n > 20000) continue;
        for (int i = 0; i < n; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); bool any = false; for (auto &x : w) if (x.equip && strike::is_missile(x.equip)) { any = true; wings++; per[tag] += x.count; } if (any) ships++; } }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); mk_log("INJ worldscan: %d countries, %d bases with missile wings, %d wing records, %.0f ms", countries, ships, wings, ms);
    int c = 0; for (auto &kv : per) if (c++ < 12) mk_log("INJ worldscan:   country %d: %ld missiles", kv.first, kv.second);
}
