// Read-only timing of the work behind mk_aiwings.h without posting anything: for every country the same loop as aiw::country() (bases of the launcher list, wings of each ship base, class counts),
// reporting the total, the slowest country and the number of ship bases visited. Run it a few times; the real step does one country per game day, 12 countries per call at most.
#include <chrono>
#include <algorithm>
#include "mk_aiwings.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); double total = 0, worst = 0; int worst_tag = 0, bases = 0, countries = 0, below = 0;
    for (int tag = 1; tag < 400; tag++) { if (tag == pc) continue; auto t0 = std::chrono::steady_clock::now(); int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); void *cont = cp ? ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp) : nullptr; if (!cont) continue;
        uint64_t arr = aiw::rq((uintptr_t)cont + 0x28); int n = aiw::ri((uintptr_t)cont + 0x28 + 0xc); if (!mag::ptr_like(arr) || n <= 0 || n > 20000) continue; countries++;
        for (int i = 0; i < n; i++) { uint64_t b = aiw::rq(arr + 8 * (uint64_t)i); if (!mag::ptr_like(b) || aiw::rq(b + 0x68) != 0 || aiw::ri(b + 0x7c) != 1) continue; bases++; int cap = aiw::ri(b + 0x78); if (cap <= 0) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)b, w, true); int nw = 0; std::set<uintptr_t> seen; for (auto &x : w) if (seen.insert(x.wp).second) nw++; if (nw < std::min(6, (cap + 3) / 4)) below++; }
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); total += ms; if (ms > worst) { worst = ms; worst_tag = tag; } }
    mk_log("INJ AIT %d countries with a launcher list, %d ship launcher bases, %d still below their wing target; total %.1f ms, slowest country %d: %.2f ms, mean per country %.3f ms", countries, bases, below, total, worst_tag, worst, countries ? total / countries : 0.0);
}
