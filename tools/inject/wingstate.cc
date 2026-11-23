// Read-only: state of the raid unit wing of a launched raid (key from the P53 "raid launch called" log line): missile count, range field, equipment entries.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uint32_t key[2] = {0x45, 0xd27}; uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + env->slide))(key); if (wp > 0x10) wp -= 0x10; if (!mag::ptr_like(wp)) { mk_log("INJ wingstate: key not found"); return; }
    int cnt = -1; int64_t r4c0 = 0; mag::rd(wp + 0x74, &cnt, 4); mag::rd(wp + 0x4c0, &r4c0, 8); mk_log("INJ wingstate: wing %p count %d wing+0x4c0 %lld", (void *)wp, cnt, (long long)r4c0);
    uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); for (int e = 0; e < ec && e < 12 && mag::ptr_like(ea); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &ep, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(ep)) mk_log("INJ wingstate:   entry %d %s amount %.2f", e, mag::variant_name(ep).c_str(), am / 1e5); }
}
