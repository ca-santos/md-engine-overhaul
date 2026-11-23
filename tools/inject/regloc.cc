// Read-only: localisation of strategic region keys for the region of the first launcher ship.
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) {
    for (int id : {118, 119, 117, 1, 2}) { char k[48]; snprintf(k, sizeof k, "STRATEGICREGION_%d", id); mk_log("INJ regloc: %s -> '%s'", k, strike::loc_text(k).c_str()); }
    for (int id : {1562}) { char k[48]; snprintf(k, sizeof k, "VICTORY_POINTS_%d", id); mk_log("INJ regloc: %s -> '%s'", k, strike::loc_text(k).c_str()); }
}
