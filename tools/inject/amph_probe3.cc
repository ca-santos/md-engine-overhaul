// Probe (read-mostly): how to enumerate the player's fleets/ships and read/modify the selection.
// 1 country+0x250/+0x25c = fleets vector (CCountry writer, token 0x1d7); 2 ship+0x6f0 object: vtable, is it in that vector, province +0x1f0, ship list +0x340/+0x34c contains the ship?
// 3 selection object = *(0x10372be88)+0x500: count +0x40, head +0x30, node[0] = unit, node[2] = next; FUN_1009cd110(sel, obj) adds an object to the selection.
// Output lines start with "INJ P3".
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
static uint64_t rdq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static int pid_of(uint64_t prov) { int id = -1; if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &id, 4); return id; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide; typedef void *(*cf)(const int *); int pc = 133; uint64_t country = (uint64_t)((cf)(uintptr_t)(0x101277c20ULL + sl))(&pc);
    uint64_t fd = rdq(country + 0x250); int fn = 0; mag::rd(country + 0x25c, &fn, 4); mk_log("INJ P3 country %llx fleets vector data %llx count %d", (unsigned long long)country, (unsigned long long)fd, fn);
    for (int i = 0; i < fn && i < 6; i++) { uint64_t f = rdq(fd + 8 * (uint64_t)i); int sc = -1; mag::rd(f + 0x34c, &sc, 4); mk_log("INJ P3  fleet[%d] %llx vtable %llx province %d ships@340 count %d", i, (unsigned long long)f, (unsigned long long)rdq(f), pid_of(rdq(f + 0x1f0)), sc); }
    auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t bs = 0; for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { bs = s; break; }
    uint64_t o = rdq(bs + 0x6f0); int in_vec = -1; for (int i = 0; i < fn; i++) if (rdq(fd + 8 * (uint64_t)i) == o) in_vec = i;
    int sc = -1; mag::rd(o + 0x34c, &sc, 4); uint64_t sd = rdq(o + 0x340); bool has = false; for (int i = 0; i < sc && i < 512; i++) if (rdq(sd + 8 * (uint64_t)i) == bs) has = true;
    mk_log("INJ P3 ship %llx +0x6f0 -> %llx vtable %llx (CFleet-like %d) in country fleets vector: %d, province %d, ships@340 count %d contains ship: %d", (unsigned long long)bs, (unsigned long long)o, (unsigned long long)rdq(o), rdq(o) == 0x1034fc698ULL + sl, in_vec, pid_of(rdq(o + 0x1f0)), sc, (int)has);
    uint64_t gobj = rdq(0x10372be88ULL + sl); uint64_t sel = gobj + 0x500; int cnt = -1; mag::rd(sel + 0x40, &cnt, 4); mk_log("INJ P3 selection %llx count %d head %llx", (unsigned long long)sel, cnt, (unsigned long long)rdq(sel + 0x30));
    auto units = scan_word(0x1034ace60ULL + sl, 100000); uint64_t u = 0; for (uint64_t x : units) { int type = -1, owner = -1; mag::rd(x + 8, &type, 4); mag::rd(x + 0x1e0, &owner, 4); if (type == 0 && owner == 133 && rdq(x + 0x2f0) == 0) { u = x; break; } }
    mk_log("INJ P3 adding division %llx to the selection with FUN_1009cd110", (unsigned long long)u);
    ((void (*)(uint64_t, uint64_t))(uintptr_t)(0x1009cd110ULL + sl))(sel, u); mag::rd(sel + 0x40, &cnt, 4); mk_log("INJ P3 selection count now %d", cnt);
    for (uint64_t n = rdq(sel + 0x30), k = 0; n && k < 20; n = rdq(n + 0x10), k++) { uint64_t unit = rdq(n); int type = -1; mag::rd(unit + 8, &type, 4); mk_log("INJ P3  selected node %llx unit %llx type %d province %d", (unsigned long long)n, (unsigned long long)unit, type, pid_of(rdq(unit + 0x1f0))); }
}
