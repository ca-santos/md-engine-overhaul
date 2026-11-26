// Read-only probe (hoi4nf inject): dumps what the combat-effects work needs from the running game. Output lines start with "INJ MOD".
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
    uint64_t sl = env->slide;
    uint32_t mul = 0; mag::rd(0x1037077e0ULL + sl, &mul, 4);
    mk_log("INJ MOD DAT_1037077e0 = %u (non-zero: combat modifiers multiply, zero: they add)", mul);
    uint64_t S = rdq(0x103475ad8ULL + sl);
    if (!mag::ptr_like(S)) { mk_log("INJ MOD definitions object not found (%llx)", (unsigned long long)S); }
    else {
        uint64_t data = rdq(S); int count = 0; mag::rd(S + 0xc, &count, 4);
        mk_log("INJ MOD table: data %llx count %d", (unsigned long long)data, count);
        typedef const void *(*name_fn)(int);
        name_fn nm = (name_fn)(uintptr_t)(0x102c02710ULL + sl);
        for (int id = 0; id < count && id < 1400; id++) {
            uint64_t e = data + 0x60ULL * (uint64_t)id; int tok = 0; mag::rd(e + 0x58, &tok, 4);
            std::string s0 = mag::read_std_string(e);   // the std::string at entry+0 (if the name is stored there)
            std::string s1; if (tok > 0 && tok < 0x100000) { const void *p = nm(tok); if (mag::ptr_like((uintptr_t)p)) s1 = mag::read_std_string((uintptr_t)p); }
            mk_log("INJ MOD id %d (0x%x) token %d name '%s' / '%s'", id, id, tok, s1.c_str(), s0.c_str());
        }
    }
    int player = 133, shown = 0; auto units = scan_word(0x1034ace60ULL + sl, 100000);
    for (uint64_t u : units) {
        int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4);
        if (type != 0 || owner != player) continue;
        uint64_t st = rdq(u + 0x138); if (!mag::ptr_like(st)) continue;
        std::string line; char b[40];
        for (int idx = 0; idx <= 0x45; idx++) { int64_t v = (int64_t)rdq(st + 0x88 + 8ULL * idx); snprintf(b, sizeof b, " %x=%.3f", idx, (double)v / 100000.0); line += b; }
        mk_log("INJ MOD division %llx stats:%s", (unsigned long long)u, line.c_str());
        if (++shown >= 2) break;
    }
    mk_log("INJ MOD done");
}
