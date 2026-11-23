// Read-only: strings and index of the two strategic regions in play (target region and the fighters' mission region).
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) {
    uintptr_t regs[2] = {0x7fa26d032e00ULL, 0x7fa26d030740ULL};
    for (uintptr_t r : regs) { int idx = -1; mag::rd(r + 0x58, &idx, 4); mk_log("INJ regionname: region %p index %d", (void *)r, idx);
        for (int off = 0; off < 0x100; off += 8) { std::string s = mag::read_std_string(r + off); bool pr = s.size() >= 3; for (unsigned char c : s) if (c < 32 || c > 126) pr = false; if (pr) mk_log("INJ regionname:   +0x%x \"%s\"", off, s.c_str()); } }
}
