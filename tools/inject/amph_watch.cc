// P0 probe (read-only): watch the unit picked by amph_exec.cc (address in /private/tmp/nf_amph_unit): its transfer pointer, province (id and sea/land bits), path, progress, and the transfer's fields.
// Output lines start with "INJ A0w".
#include <cstdio>
#include <cstring>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    FILE *f = fopen("/private/tmp/nf_amph_unit", "r"); if (!f) { mk_log("INJ A0w no unit file"); return; } unsigned long long u = 0; if (fscanf(f, "%llx", &u) != 1) u = 0; fclose(f); if (!u) return;
    uint64_t tr = 0, pv = 0, prev = 0; int pid = -1, ppid = -1, pcount = -1, owner = -1, type = -1; int64_t prog = 0; uint8_t b0 = 0, b1 = 0;
    mag::rd(u + 0x2f0, &tr, 8); mag::rd(u + 0x1f0, &pv, 8); mag::rd(u + 0x1f8, &prev, 8); mag::rd(u + 0x20c, &pcount, 4); mag::rd(u + 0x240, &prog, 8); mag::rd(u + 0x1e0, &owner, 4); mag::rd(u + 8, &type, 4);
    if (mag::ptr_like(pv)) { mag::rd(pv + 0x9c, &pid, 4); uint64_t b = 0; mag::rd(pv + 0xb8, &b, 8); if (mag::ptr_like(b)) { mag::rd(b + 0xca, &b0, 1); } }
    if (mag::ptr_like(prev)) mag::rd(prev + 0x9c, &ppid, 4);
    uint64_t pathd = 0; mag::rd(u + 0x200, &pathd, 8); char path[200] = ""; for (int i = 0; i < pcount && i < 12 && mag::ptr_like(pathd); i++) { int v = 0; mag::rd(pathd + 4 * (uint64_t)i, &v, 4); char t[16]; snprintf(t, sizeof t, " %d", v); strcat(path, t); }
    mk_log("INJ A0w unit %llx owner %d type %d prov %d (prev %d) provbyte@ca %02x pathcount %d progress %lld path:%s transfer %llx", u, owner, type, pid, ppid, b0, pcount, (long long)prog, path, (unsigned long long)tr);
    if (mag::ptr_like(tr)) { int tgt = -1, org = -1, ctry = -1, cnt = -1, cd = -1, conv = -1, sub = -1; uint8_t inv = 0, ret = 0; mag::rd(tr + 0x50, &tgt, 4); mag::rd(tr + 0x54, &org, 4); mag::rd(tr + 0x58, &ctry, 4); mag::rd(tr + 0x5c, &inv, 1); mag::rd(tr + 0x5d, &ret, 1); mag::rd(tr + 0x44, &cnt, 4); mag::rd(tr + 0x60, &cd, 4); mag::rd(tr + 0x90, &conv, 4); mag::rd(tr + 0x88 + 8, &sub, 4);
        uint64_t vt = 0; mag::rd(tr, &vt, 8); mk_log("INJ A0w  transfer vtable %llx (expect %llx) country %d target %d origin %d invasion %d returning %d units %d cooldown %d convoys@90 %d sub+8 %d", (unsigned long long)vt, (unsigned long long)(0x103510980ULL + env->slide), ctry, tgt, org, inv, ret, cnt, cd, conv, sub); }
}
