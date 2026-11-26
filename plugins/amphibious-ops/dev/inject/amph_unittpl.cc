// Phase 4 research probe (read-only, safe reads): finds the field of a player division that holds its division template handle.
// For the first divisions of the player (owner 133, type 0) every 4-byte aligned 8-byte word of the unit (0..0x700) is tried with the engine resolver 0x10280ef30
// (a safe table lookup); a word that resolves to an object whose +0x18 holds the template data vptr (0x1034fb688) is a template handle. Output lines start with "INJ UNITTPL".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <map>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rdq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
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
static std::string nm(uint64_t o) { char t[40] = {0}; uint64_t a = rdq(o + 0x20), c = rdq(o + 0x28); if (!(a & 1)) { memcpy(t, (char *)&a + 1, 7); memcpy(t + 7, &c, 8); } else { uint64_t p = rdq(o + 0x30); if (p > 0x10000) mag::rd(p, t, 30); } return std::string(t); }
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide;
    auto units = scan_word(0x1034ace60ULL + sl, 100000);
    typedef uintptr_t (*res_t)(const void *); res_t resolve = (res_t)(0x10280ef30ULL + sl);
    auto tpl_of = [&](uint64_t base, int o1, int o2) -> uintptr_t { uint64_t q = rdq(base + o1); if (q < 0x10000) return 0; uint64_t w = rdq(q + o2); if (!w) return 0; uintptr_t r = resolve(&w); return (r > 0x10000 && rdq(r + 0x18) == 0x1034fb688ULL + sl) ? r : 0; };
    int n = 0, agree = 0, disagree = 0, none_a = 0, none_b = 0; std::map<std::string, int> names;
    for (uint64_t u : units) {
        int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4);
        if (type != 0 || owner != 133) continue;
        uintptr_t a1 = tpl_of(u, 0x338, 0x50), a2 = tpl_of(u, 0x338, 0xf0), a3 = tpl_of(u, 0x338, 0x190), b1 = tpl_of(u, 0x3b0, 0x8);
        if (!a1) none_a++; if (!b1) none_b++;
        if (a1 && b1) { if (a1 == b1) agree++; else { disagree++; if (disagree <= 5) mk_log("INJ UNITTPL unit %llx: +0x338/+0x50 = '%s' but +0x3b0/+0x8 = '%s' (+0x338/+0xf0 '%s', /+0x190 '%s')", (unsigned long long)u, nm(a1).c_str(), nm(b1).c_str(), a2 ? nm(a2).c_str() : "-", a3 ? nm(a3).c_str() : "-"); } }
        if (b1) names[nm(b1)]++;
        n++;
    }
    mk_log("INJ UNITTPL %d player divisions: +0x338/+0x50 and +0x3b0/+0x8 agree %d, differ %d, none via +0x338 %d, none via +0x3b0 %d", n, agree, disagree, none_a, none_b);
    for (auto &kv : names) mk_log("INJ UNITTPL template '%s': %d division(s)", kv.first.c_str(), kv.second);
}
