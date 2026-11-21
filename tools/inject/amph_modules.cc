// P0 probe (read-only): how to read the MODULES of a ship's design. For every ship flagged as carrier hull (ship+0x5f2 & 0x40) in the save,
// prints the name and the {pointer, amount, mask@+0x3f8} entries of the map at +0x40 (data +0x60, count +0x6c) of the SHIP and of its variant (ship+0x88),
// plus any readable text found inside each entry object, to find where a module definition keeps its id (e.g. "module_light_flight_deck_1").
// Output lines start with "INJ A0m". Nothing is written to the game.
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
static bool printable(const std::string &s) { if (s.size() < 4) return false; for (char c : s) if ((unsigned char)c < 32 || (unsigned char)c > 126) return false; return true; }
// text inside an object: libc++ std::string at any 8-aligned offset (SSO or long), or a char* to text
static void find_text(const char *tag, uintptr_t obj, int span) {
    int shown = 0;
    for (int off = 0; off < span && shown < 6; off += 8) {
        std::string s = mag::read_std_string(obj + off);
        if (printable(s)) { mk_log("INJ A0m   %s text@+0x%x '%s'", tag, off, s.c_str()); shown++; continue; }
        uint64_t p = 0; if (!mag::rd(obj + off, &p, 8) || !mag::ptr_like(p)) continue;
        char b[64] = {0}; if (!mag::rd(p, b, 48)) continue; std::string t(b); if (printable(t) && t.size() < 48 && t.find(' ') == std::string::npos) { mk_log("INJ A0m   %s cstr@+0x%x '%s'", tag, off, t.c_str()); shown++; }
    }
}
static void dump_map(const char *tag, uintptr_t obj) {
    uint64_t data = 0; int n = 0;
    if (!mag::rd(obj + 0x60, &data, 8) || !mag::rd(obj + 0x6c, &n, 4) || !mag::ptr_like(data) || n < 0 || n > 512) { mk_log("INJ A0m  %s map: none (data %llx n %d)", tag, (unsigned long long)data, n); return; }
    mk_log("INJ A0m  %s map: %d entries", tag, n);
    for (int i = 0; i < n && i < 40; i++) {
        uint64_t ent[2] = {0, 0}; if (!mag::rd(data + 16 * (uint64_t)i, ent, 16)) break;
        uint64_t mask = 0; if (mag::ptr_like(ent[0])) mag::rd(ent[0] + 0x3f8, &mask, 8);
        mk_log("INJ A0m  %s [%d] ptr %llx amount %lld mask@3f8 %llx", tag, i, (unsigned long long)ent[0], (long long)ent[1], (unsigned long long)mask);
        if (mag::ptr_like(ent[0])) find_text(tag, (uintptr_t)ent[0], 0x420);
    }
}
#include <set>
// For each distinct carrier design: hull id (D+0x3e0 -> +0x10) and installed modules (vector at D+0xa8: entries {key, ModuleDef*}, id string at ModuleDef+0x10). Prints raw words around D+0xa8 to find the count.
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t vt = 0x10351a380ULL + env->slide; auto ships = scan_word(vt, 20000); std::set<uint64_t> seen; int shown = 0;
    for (uint64_t s : ships) {
        uint8_t f2 = 0; if (!mag::rd(s + 0x5f2, &f2, 1) || !(f2 & 0x40)) continue;
        uint64_t data = 0; int n = 0; if (!mag::rd(s + 0x60, &data, 8) || !mag::rd(s + 0x6c, &n, 4) || n != 1 || !mag::ptr_like(data)) continue;
        uint64_t ent[2]; if (!mag::rd(data, ent, 16) || !mag::ptr_like(ent[0]) || !seen.insert(ent[0]).second || shown >= 8) continue; uint64_t D = ent[0]; shown++;
        uint64_t h = 0; mag::rd(D + 0x3e0, &h, 8); std::string hull = mag::ptr_like(h) ? mag::read_std_string(h + 0x10) : "?";
        std::string dn = mag::read_std_string(D + 0x28); int cs = 0; mag::rd(s + 0x348, &cs, 4);
        char raw[400] = ""; for (int k = 0; k < 8; k++) { uint64_t v = 0; mag::rd(D + 0xa0 + 8 * k, &v, 8); char t[24]; snprintf(t, sizeof t, " %llx", (unsigned long long)v); strcat(raw, t); }
        mk_log("INJ A0m design '%s' (ship '%s' cs=%d) hull '%s' raw@a0:%s", dn.c_str(), mag::ship_name(s).c_str(), cs, hull.c_str(), raw);
        uint64_t P = 0; mag::rd(D + 0xa8, &P, 8); if (!mag::ptr_like(P)) continue;
        for (int e = 0; e < 24; e++) { uint64_t kv[2] = {0, 0}; if (!mag::rd(P + 16 * (uint64_t)e, kv, 16)) break; if (!mag::ptr_like(kv[1])) { mk_log("INJ A0m   entry %d key %llx val %llx (stop)", e, (unsigned long long)kv[0], (unsigned long long)kv[1]); break; }
            std::string id = mag::read_std_string(kv[1] + 0x10); mk_log("INJ A0m   entry %d key %llx -> '%s'", e, (unsigned long long)kv[0], id.c_str()); }
    }
    mk_log("INJ A0m done");
}
