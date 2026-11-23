// Read-only: raw dump (int / float / pointer view) of the two strategic regions, to find a position or a list of provinces.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) {
    uintptr_t regs[2] = {0x7fa26d032e00ULL, 0x7fa26d030740ULL};
    for (uintptr_t r : regs) { mk_log("INJ regiondump: region %p", (void *)r); for (int off = 0; off < 0xb0; off += 8) { uint64_t q = 0; mag::rd(r + off, &q, 8); float f0 = 0, f1 = 0; mag::rd(r + off, &f0, 4); mag::rd(r + off + 4, &f1, 4); int i0 = (int)(q & 0xffffffff), i1 = (int)(q >> 32);
            mk_log("INJ regiondump:   +0x%02x  %016llx  ints %d %d  floats %.3f %.3f%s", off, (unsigned long long)q, i0, i1, f0, f1, mag::ptr_like(q) ? "  [ptr]" : ""); } }
}
