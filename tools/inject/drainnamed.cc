// Takes 120 missiles from the ship whose name contains "Nitze" (one ship of a big fleet), to test that only that ship goes to port.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships); for (auto &s : ships) if (s.name.find("Nitze") != std::string::npos) { long left = 120, took = 0; for (auto &w : s.wings) { if (left <= 0) break; int t = mag::wing_take(w.wp, (int)left); left -= t; took += t; } mk_log("INJ drained %ld missiles from '%s' (had %ld)", took, s.name.c_str(), s.total); return; }
}
