// Times mag::player_ships (called from the idle tick every 4th/20th tick) on the current save.
#include "mk_magazine.h"
#include "nf_inject.h"
#include <chrono>
extern "C" void nf_inject_main(const NfEnv *env) {
    for (int r = 0; r < 3; r++) { auto t0 = std::chrono::steady_clock::now(); std::vector<mag::Ship> s; bool ok = mag::player_ships(s, true); auto t1 = std::chrono::steady_clock::now();
        mk_log("INJ timeships: run %d ok=%d ships=%zu %.1f ms", r, (int)ok, s.size(), std::chrono::duration<double, std::milli>(t1 - t0).count()); }
}
