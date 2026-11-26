// Takes 4 missiles from the ship whose name contains the text in /private/tmp/nf_shipname (default "Boise") and logs the game hour; used to check that a ship in port refills.
#include <stdio.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    char nm[64] = "Boise"; { FILE *f = fopen("/private/tmp/nf_shipname", "r"); if (f) { if (fscanf(f, "%63s", nm) != 1) strcpy(nm, "Boise"); fclose(f); } }
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); for (auto &s : ships) if (s.name.find(nm) != std::string::npos) { long took = 0; if (!s.wings.empty()) took = mag::wing_take(s.wings[0].wp, 4); mk_log("INJ drained %ld from '%s' (had %ld) at game hour %d", took, s.name.c_str(), s.total, mk::hours()); return; }
}
