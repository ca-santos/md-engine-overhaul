// Empties ONE wing (the first with missiles) of the first launcher ship and refunds nothing: used to test what the game does with an empty wing at sea.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); for (auto &s : ships) for (auto &w : s.wings) if (w.count > 0) { int t = mag::wing_take(w.wp, w.count); mk_log("INJ emptied a wing of '%s' (%d missiles), wings now %zu", s.name.c_str(), t, s.wings.size()); return; }
}
