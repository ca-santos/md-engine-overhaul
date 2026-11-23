// Turns the amphibious-ops lift scan off in the running game: its hooks read the environment variable MK_AMPH on every call and return early when it is "off".
#include <stdlib.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) { setenv("MK_AMPH", "off", 1); mk_log("INJ ampoff: MK_AMPH=off set in the game process (amphibious-ops hooks return early)"); }
