// Read-only: logs the in-game date and hour counter (for the Total War 2030 tests). Safe to run any time.
#include "mk_sdk.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) {
    mk_log("INJ tw2030_clock: hours=%d date=%s", (int)mk::hours(), mk::format_date(mk::hours()).c_str());
}
