// Read-only: success chance of a live raid, factor by factor, using the game's own functions (docs/raid-engine-notes-success-range.md section 1).
// The raid pointer is read from /private/tmp/nf_raid (hex, from the "P51 raid 0x... created" log line); default = last such line is NOT searched here, write the file first.
#include <stdio.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t raid = 0; { FILE *f = fopen("/private/tmp/nf_raid", "r"); if (f) { unsigned long long v = 0; if (fscanf(f, "%llx", &v) == 1) raid = (uintptr_t)v; fclose(f); } }
    if (!mag::ptr_like(raid)) { mk_log("INJ CHANCE no raid pointer in /private/tmp/nf_raid"); return; }
    uintptr_t sl = env->slide; int st = 0, risk = 0; uint64_t type = 0, unit0 = 0, unit1 = 0; mag::rd(raid + 0x38, &st, 4); mag::rd(raid + 0x40, &risk, 4); mag::rd(raid + 0x90, &type, 8); mag::rd(raid + 0xc0, &unit0, 8); mag::rd(raid + 0xc8, &unit1, 8);
    mk_log("INJ CHANCE raid %p state %d risk %d type %p unit refs %llx %llx", (void *)raid, st, risk, (void *)type, (unsigned long long)unit0, (unsigned long long)unit1);
    if (!mag::ptr_like(type)) return;
    typedef int (*f_chance)(uintptr_t, uintptr_t); typedef int (*f_risk)(int);
    int S = ((f_chance)(uintptr_t)(0x101531b30 + sl))(type + 0x890, raid), C = ((f_chance)(uintptr_t)(0x101531c30 + sl))(type + 0x890, raid), D = ((f_chance)(uintptr_t)(0x101531cb0 + sl))(type + 0x890, raid), R = ((f_risk)(uintptr_t)(0x1015329c0 + sl))(risk);
    mk_log("INJ CHANCE success(sum of factors) %.2f%% + risk modifier %.2f%% ; disaster %.2f%% ; critical %.2f%%", S / 1000.0, R / 1000.0, D / 1000.0, C / 1000.0);
    int64_t base = 0; uint64_t vec = 0; int cnt = 0; mag::rd(type + 0x898, &base, 8); mag::rd(type + 0x8a0, &vec, 8); mag::rd(type + 0x8ac, &cnt, 4);
    mk_log("INJ CHANCE base %.2f%%, %d modifier(s), vector %p", base / 1000.0, cnt, (void *)vec);
    for (int i = 0; i < cnt && i < 24 && mag::ptr_like(vec); i++) {
        uint64_t m = 0; mag::rd(vec + 8 * (uint64_t)i, &m, 8); if (!mag::ptr_like(m)) { mk_log("INJ CHANCE   [%d] entry %llx is not a pointer", i, (unsigned long long)m); continue; }
        uint64_t vt = 0, fn = 0; int kind = 0; int64_t w = 0, ref = 0; mag::rd(m, &vt, 8); mag::rd(m + 8, &kind, 4); mag::rd(m + 0x10, &w, 8); mag::rd(m + 0x18, &ref, 8); if (!mag::ptr_like(vt) || !mag::rd(vt + 0x40, &fn, 8) || !mag::ptr_like(fn)) { mk_log("INJ CHANCE   [%d] modifier %p vtable %llx unusable", i, (void *)m, (unsigned long long)vt); continue; }
        int c = ((int (*)(uintptr_t, uintptr_t))fn)(m, raid); uint64_t fs = 0; int rawv = 0; if (mag::rd(vt + 0x50, &fs, 8) && mag::ptr_like(fs)) rawv = (int)((int64_t (*)(uintptr_t, uintptr_t))fs)(m, raid);
        mk_log("INJ CHANCE   [%d] kind 0x%x weight %.2f reference %.2f source value %.2f -> contribution %.2f%%", i, kind, w / 1e5, ref / 1e5, rawv / 1e5, c / 1000.0);
    }
    mk_log("INJ CHANCE done");
}
