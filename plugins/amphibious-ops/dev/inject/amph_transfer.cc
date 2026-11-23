// P0 probe (read-only): enumerate every live CNavalUnitTransfer (vtable 0x103510980 + slide) and print its fields with OBJECT-based offsets; dump raw words and the first unit for the first few.
// Output lines start with "INJ A0t".
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::vector<uint64_t> scan_word(uint64_t want, size_t cap) {
    std::vector<uint64_t> out; const size_t CH = 4u << 20; uint8_t *buf = (uint8_t *)malloc(CH + 16); if (!buf) return out;
    mach_vm_address_t addr = 0; natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0; vm_region_submap_info_data_64_t info; mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }
        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) && (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
            mach_vm_size_t want_n = addr + size - p < CH ? addr + size - p : CH, got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), p, want_n, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want_n) continue;
            for (size_t o = 0; o + 8 <= want_n; o += 8) { uint64_t v; memcpy(&v, buf + o, 8); if (v == want && out.size() < cap) out.push_back(p + o); }
        }
        addr += size;
    }
    free(buf); return out;
}
static void raw(const char *tag, uint64_t base, int from, int to) {
    for (int off = from; off < to; off += 0x20) { char line[300] = ""; for (int k = 0; k < 4; k++) { uint64_t v = 0; mag::rd(base + off + 8 * k, &v, 8); char t[24]; snprintf(t, sizeof t, " %llx", (unsigned long long)v); strcat(line, t); }
        mk_log("INJ A0t %s %+#x:%s", tag, off, line); }
}
extern "C" void nf_inject_main(const NfEnv *env) {
    auto ts = scan_word(0x103510980ULL + env->slide, 5000); mk_log("INJ A0t transfers (vtable scan): %zu", ts.size()); int shown = 0;
    for (uint64_t t : ts) {
        int tgt = -1, org = -1, ctry = -1, cnt = -1, cd = -1; uint8_t inv = 0, ret = 0; uint64_t ud = 0; mag::rd(t + 0x50, &tgt, 4); mag::rd(t + 0x54, &org, 4); mag::rd(t + 0x58, &ctry, 4); mag::rd(t + 0x5c, &inv, 1); mag::rd(t + 0x5d, &ret, 1);
        mag::rd(t + 0x38, &ud, 8); mag::rd(t + 0x44, &cnt, 4); mag::rd(t + 0x60, &cd, 4);
        if (shown < 14) mk_log("INJ A0t transfer %llx country %d target %d origin %d invasion %d returning %d units %d(data %llx) cooldown %d", (unsigned long long)t, ctry, tgt, org, inv, ret, cnt, (unsigned long long)ud, cd);
        if (ctry == 133 && shown < 3) { raw("T", t, 0, 0xb0);
            for (int k = 0; k < cnt && k < 2 && mag::ptr_like(ud); k++) { uint64_t uh = 0; mag::rd(ud + 8 * (uint64_t)k, &uh, 8); mk_log("INJ A0t  unit handle %llx", (unsigned long long)uh);
                if (mag::ptr_like(uh)) { raw("U-handle", uh, 0, 0x20); uint64_t vt = 0; mag::rd(uh - 0x10, &vt, 8); mk_log("INJ A0t  word@handle-0x10 %llx (CArmy vtable? %d)", (unsigned long long)vt, vt == 0x1034ace60ULL + env->slide); raw("U@2f0", uh - 0x10, 0x2e0, 0x300); } } }
        shown++;
    }
}
