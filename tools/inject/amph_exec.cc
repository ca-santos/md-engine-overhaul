// P0 probe: find a player division standing in a port province and a second port province (fleet positions), then build the engine's own CTransportUnitCommand
// (FUN_100b3adc0(cmd[0x50], CUnit*, fromProvId, toProvId, 0, 0), the recipe of CPendingTransportUnit::vfn7), call IsValid (0x100b3ae20) and, ONLY if the file /private/tmp/nf_amph_exec exists, Execute (0x100b3add0).
// Output lines start with "INJ A0x".
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <unistd.h>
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
static int prov_id_of(uint64_t prov) { int id = -1; if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &id, 4); return id; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide; auto ships = scan_word(0x10351a380ULL + sl, 20000); std::map<int, std::string> port_ships; 
    for (uint64_t s : ships) { uint8_t f2 = 0; if (!mag::rd(s + 0x5f2, &f2, 1) || !(f2 & 0x40)) continue; std::string nm = mag::ship_name(s); if (nm.rfind("USS ", 0) != 0) continue;
        uint64_t fl = 0, pv = 0; mag::rd(s + 0x6f0, &fl, 8); if (!mag::ptr_like(fl)) continue; mag::rd(fl + 0x1f0, &pv, 8); int id = prov_id_of(pv); if (id > 0) port_ships[id] += nm + "; "; }
    for (auto &kv : port_ships) mk_log("INJ A0x fleet province %d: %s", kv.first, kv.second.substr(0, 120).c_str());
    auto units = scan_word(0x1034ace60ULL + sl, 100000); uint64_t pick = 0; int from = -1; std::set<int> ports; for (auto &kv : port_ships) ports.insert(kv.first);
    for (uint64_t u : units) { int type = -1, owner = -1; uint64_t pv = 0; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); mag::rd(u + 0x1f0, &pv, 8); int pid = prov_id_of(pv); if (type == 0 && owner == 133 && ports.count(pid)) { pick = u; from = pid; break; } }
    if (!pick) { mk_log("INJ A0x no player division stands in a province with a USS carrier-flag ship; ports with ships: %zu", ports.size()); }
    int to = -1; for (int p : ports) if (p != from) { to = p; break; }
    mk_log("INJ A0x pick unit %llx from %d to %d", (unsigned long long)pick, from, to); if (!pick || to < 0) return;
    typedef void (*ctor_t)(void *, uint64_t, int, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *);
    alignas(16) uint8_t cmd[0x60]; memset(cmd, 0, sizeof cmd);
    ((ctor_t)(uintptr_t)(0x100b3adc0ULL + sl))(cmd, pick, from, to, 0, 0);
    char v = ((valid_t)(uintptr_t)(0x100b3ae20ULL + sl))(cmd, 0); mk_log("INJ A0x CTransportUnitCommand::IsValid -> %d", (int)v);
    if (access("/private/tmp/nf_amph_exec", F_OK) == 0 && v) { unlink("/private/tmp/nf_amph_exec"); { FILE *f = fopen("/private/tmp/nf_amph_unit", "w"); if (f) { fprintf(f, "%llx\n", (unsigned long long)pick); fclose(f); } } ((exec_t)(uintptr_t)(0x100b3add0ULL + sl))(cmd); mk_log("INJ A0x Execute done for unit %llx (%d -> %d)", (unsigned long long)pick, from, to); }
    else mk_log("INJ A0x dry run (no Execute)");
}
