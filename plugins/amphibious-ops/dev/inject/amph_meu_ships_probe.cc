// Read-only probe: dumps the divisions currently embarked on task force 7f7dd8396c00 (USS San Antonio).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <dlfcn.h>
#include "mk_sdk.h"
#include "nf_inject.h"

static uint64_t rdq(uint64_t a) { uint64_t v = 0; mk::safe_read(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    (void)env;
    uintptr_t u[3] = {0x7f7dadfaee00ULL, 0x7f7dadfd9600ULL, 0x7f7dadfd8600ULL};
    for (int i = 0; i < 3; i++) {
        uint64_t st = rdq(u[i] + 0x138);
        int64_t w = st ? (int64_t)rdq(st + 0x2a0) : 0;
        uint64_t tp = rdq(u[i] + 0x3b0);
        uint64_t tid = tp ? rdq(tp + 0x8) : 0;
        mk_log("INJ EMB | div[%d]=%llx tid=%llx weight=%.3f", i, (unsigned long long)u[i], (unsigned long long)tid, (double)w / 100000.0);
    }
}
