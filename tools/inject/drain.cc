// Takes 40 missiles from the first launcher ship (all variants) to test whether something refills them by itself.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships); if (ships.empty()) { mk_log("INJ drain: no ships"); return; }
    auto &s = ships[0]; long left = 40, took = 0; for (auto &w : s.wings) { if (left <= 0) break; int t = mag::wing_take(w.wp, (int)left); left -= t; took += t; }
    mk_log("INJ drain: took %ld missiles from '%s' (had %ld)", took, s.name.c_str(), s.total);
}
