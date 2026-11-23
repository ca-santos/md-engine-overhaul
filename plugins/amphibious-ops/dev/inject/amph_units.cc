// P0 probe (read-only): enumerate CArmy objects (vtable 0x1034ace60 + slide), print owner/province/transfer/weight fields for the player's units and the player's naval-transfer list.
// Unit-based offsets under test: +8 type, +0x1e0 owner tag (int), +0x1f0 province object (+0x9c id), +0x2f0 owning CNavalUnitTransfer, +0x138 -> +0x2a0 transport weight (x1e5).
// Output lines start with "INJ A0u". Writes nothing to the game.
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
extern "C" void nf_inject_main(const NfEnv *env) {
    auto units = scan_word(0x1034ace60ULL + env->slide, 100000);
    int total = (int)units.size(), mine = 0, intr = 0, shown = 0; int player = 133;
    mk_log("INJ A0u scan: %d CArmy-vtable objects", total);
    for (uint64_t u : units) {
        int type = -1, owner = -1, tr_ok = 0; uint64_t prov = 0, tr = 0, st = 0, w = 0; int pid = -1;
        mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); mag::rd(u + 0x1f0, &prov, 8); mag::rd(u + 0x2f0, &tr, 8);
        if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &pid, 4);
        if (tr) intr++;
        if (owner != player) continue; mine++;
        if (mag::rd(u + 0x138, &st, 8) && mag::ptr_like(st)) { mag::rd(st + 0x2a0, &w, 8); tr_ok = 1; }
        if (shown < 12) { mk_log("INJ A0u unit %llx type %d owner %d prov %llx id %d transfer %llx weight %.2f(%d)", (unsigned long long)u, type, owner, (unsigned long long)prov, pid, (unsigned long long)tr, (double)(int64_t)w / 100000.0, tr_ok); shown++; }
    }
    mk_log("INJ A0u player units %d, with transfer pointer set (all owners) %d", mine, intr);
    // player's naval transfer list: country +0x130 data / +0x13c count
    typedef void *(*cf)(const int *); int id = player; void *c = ((cf)(uintptr_t)(0x101277c20ULL + env->slide))(&id);
    uint64_t data = 0; int n = -1; if (c) { mag::rd((uintptr_t)c + 0x130, &data, 8); mag::rd((uintptr_t)c + 0x13c, &n, 4); }
    mk_log("INJ A0u country %p transfers: data %llx count %d", c, (unsigned long long)data, n);
    for (int i = 0; i < n && i < 10; i++) { uint64_t t = 0; if (!mag::rd(data + 8 * (uint64_t)i, &t, 8)) break; int tgt = -1, org = -1, cnt = -1; uint8_t inv = 0; mag::rd(t + 0x50, &tgt, 4); mag::rd(t + 0x54, &org, 4); mag::rd(t + 0x44, &cnt, 4); mag::rd(t + 0x5c, &inv, 1);
        mk_log("INJ A0u  transfer %llx target %d origin %d units %d invasion %d", (unsigned long long)t, tgt, org, cnt, inv); }
    mk_log("INJ A0u done");
}
