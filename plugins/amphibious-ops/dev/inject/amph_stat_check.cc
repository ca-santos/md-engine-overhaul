// Read-only probe (hoi4nf inject, runs on the main thread): calls the per-stat evaluator FUN_10007a1f0(unit, idx, block, 0) and the org regain FUN_100077200(unit, 0) on player divisions and compares them with the value stored in the unit stat block. Lines start with "INJ STAT".
// Answers: is the evaluator return value the final stat (speed, soft / hard attack, breakthrough, supply use)? what is the per-tick org regain? Nothing is written.
//  1. The modifier definition table (FUN_100833b40 layout: S = *(0x103475ad8), entries at *(S), count at S+0xc, stride 0x60, name token (int) at entry+0x58, FUN_102c02710(token) -> std::string*): id, hex, token, name.
//  2. DAT_1037077e0 (decides whether combat modifiers multiply or add).
//  3. The per-stat values stats+0x88+idx*8 (idx 0..0x45) of the first two player divisions found, to match idx against known designer values (breakthrough, hardness, organisation, supply use).
// Nothing is written to the game; every read goes through mag::rd.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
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

extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide; int player = 133, shown = 0;
    typedef long (*eval_fn)(uint64_t, unsigned, uint64_t, char *); typedef long (*regain_fn)(uint64_t, int);
    eval_fn ev = (eval_fn)(uintptr_t)(0x10007a1f0ULL + sl); regain_fn rg = (regain_fn)(uintptr_t)(0x100077200ULL + sl);
    auto units = scan_word(0x1034ace60ULL + sl, 100000);
    for (uint64_t u : units) {
        int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4);
        if (type != 0 || owner != player) continue; { uint64_t k = rdq(u + 0x18); if ((k >> 32) != 0x26c5 && (k >> 32) != 0x26cd && (k >> 32) != 0x26ce && (k >> 32) != 0x26d2 && (k >> 32) != 0x26d3) continue; }
        uint64_t st = rdq(u + 0x138); if (!mag::ptr_like(st)) continue;
        static const unsigned idxs[] = {2, 4, 5, 0xb, 0x3e, 0x3c};
        std::string line; char b[96];
        for (unsigned idx : idxs) { long stored = (long)rdq(st + 0x88 + 8ULL * idx); long e = ev(u, idx, st, nullptr); snprintf(b, sizeof b, " idx%x stored %.4f eval %.4f |", idx, stored / 100000.0, e / 100000.0); line += b; }
        long reg = rg(u, 0); long org = (long)rdq(u + 0x108);
        mk_log("INJ STAT division %llx:%s org regain per tick %.5f (org field +0x108 = %.3f)", (unsigned long long)u, line.c_str(), reg / 100000.0, org / 100000.0);
        if (++shown >= 3) break;
    }
    mk_log("INJ STAT done (%d divisions)", shown);
}
