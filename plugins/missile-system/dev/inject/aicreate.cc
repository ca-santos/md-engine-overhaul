// WRITES to the game (one command). Phase 2 test: post CDeployAirWingCommand for an AI country on one of its launcher bases that has no wing, with an empty marked wing (amount 0),
// exactly like the rocket picker (FUN_101c193c0): pool = FUN_1011df0f0 + FUN_1011e1e90(pool, variant, 0); cmd = operator new(0xa8) + FUN_100202100(cmd, &tag, &exile, base object, 0, &pool, 0, flag, 0); post = FUN_10284d480(queue, cmd, 0)
// with queue = (*(*DAT_10372be88 + 0x90))(DAT_10372be88). Input: /private/tmp/nf_ai_create = "<tag> <substring of the ship name>". The variant is the first SAM or missile variant found in the stockpile of the country (SAM when the ship has AA cells).
// Check afterwards with aiscan.cc that the base has a wing (the command runs on the next game tick, so unpause for a moment) and read error.log / modkit.log for "Dropped command".
#include <stdio.h>
#include <string.h>
#include <new>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
static uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static int ri(uintptr_t a) { int v = -1; mag::rd(a, &v, 4); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int tag = 0; char sub[128] = {0}; { FILE *f = fopen("/private/tmp/nf_ai_create", "r"); if (!f) { mk_log("INJ AIC no input file"); return; } if (fscanf(f, "%d %127[^\n]", &tag, sub) < 2) { fclose(f); mk_log("INJ AIC bad input"); return; } fclose(f); }
    if (tag <= 0 || tag >= 400 || tag == mk::player_country()) { mk_log("INJ AIC refuses tag %d", tag); return; }
    int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); void *cont = cp ? ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp) : nullptr; if (!cont) { mk_log("INJ AIC no country"); return; }
    uint64_t arr = rq((uintptr_t)cont + 0x28); int n = ri((uintptr_t)cont + 0x28 + 0xc); if (!mag::ptr_like(arr) || n <= 0 || n > 20000) { mk_log("INJ AIC no bases"); return; }
    uintptr_t base = 0; uintptr_t ship = 0; (void)ship; int64_t s71 = 0, s73 = 0; std::string nm;
    for (int i = 0; i < n && !base; i++) { uint64_t b = rq(arr + 8 * (uint64_t)i); if (!mag::ptr_like(b) || rq(b + 0x68) != 0 || ri(b + 0x7c) != 1) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)b, w, true); if (!w.empty()) continue;
        uintptr_t s = mag::ship_of_base((uintptr_t)b); if (!s) continue; std::string x = mag::ship_name(s); if (x.find(sub) == std::string::npos) continue; base = (uintptr_t)b; ship = s; nm = x; mag::rd(s + 0x340, &s71, 8); mag::rd(s + 0x350, &s73, 8); }
    if (!base) { mk_log("INJ AIC no wingless launcher base of tag %d matches '%s'", tag, sub); return; }
    bool want_sam = s71 > 0 && s73 == 0; uintptr_t variant = 0; uint64_t E = rq((uintptr_t)cp + 0xd10); uint64_t sa = rq(E + 0x200 + 0x20); int sn = ri(E + 0x200 + 0x2c);
    if (mag::ptr_like(E) && mag::ptr_like(sa) && sn > 0 && sn < 20000) for (int e = 0; e < sn && !variant; e++) { uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || !mag::ptr_like(ent[0]) || (int64_t)ent[1] <= 0) continue; std::string k = strike::vkey(ent[0]);
        if (want_sam ? strike::is_sam(ent[0]) : strike::is_missile(ent[0])) variant = (uintptr_t)ent[0]; }
    if (!variant) { mk_log("INJ AIC no %s variant in the stock of tag %d", want_sam ? "SAM" : "missile", tag); return; }
    uint32_t key[2] = {0, 0}; if (!mag::rd(base + 0x60, key, 8)) { mk_log("INJ AIC base key unreadable"); return; } uint64_t basekey = ((uint64_t)key[1] << 32) | key[0];
    mk_log("INJ AIC tag %d ship '%s' base %p key %08x %08x, stat71 %lld stat73 %lld, variant %p '%s'", tag, nm.c_str(), (void *)base, key[0], key[1], (long long)s71, (long long)s73, (void *)variant, mag::variant_name(variant).c_str());
    typedef void (*pool_ctor_t)(void *); typedef void (*pool_add_t)(void *, uintptr_t, long); typedef void (*cmd_ctor_t)(void *, const int *, const int *, uintptr_t, long, void *, long, uint8_t, long); typedef uintptr_t (*get_q_t)(uintptr_t); typedef uint64_t (*post_t)(uintptr_t, void *, int);
    alignas(16) unsigned char pool[0x80]; memset(pool, 0, sizeof pool); ((pool_ctor_t)(uintptr_t)(0x1011df0f0 + sl))(pool); ((pool_add_t)(uintptr_t)(0x1011e1e90 + sl))(pool, variant, 0); pool[0x38] = 1;   // the picker sets this byte (local_40 = 1) before building the command
    uintptr_t qobj = (uintptr_t)rq(0x10372be88 + sl); uintptr_t vt = (uintptr_t)rq(qobj); uintptr_t getq = (uintptr_t)rq(vt + 0x90); if (!mag::ptr_like(qobj) || !mag::ptr_like(vt) || !getq) { mk_log("INJ AIC queue object unreadable (%p %p)", (void *)qobj, (void *)vt); return; }
    uintptr_t queue = ((get_q_t)getq)(qobj); int exile = 0; int tg = tag;
    void *cmd = ::operator new(0xa8); memset(cmd, 0, 0xa8); ((cmd_ctor_t)(uintptr_t)(0x100202100 + sl))(cmd, &tg, &exile, base, 0, pool, 0, 1, 0);   // 4th argument = the base OBJECT (the ctor reads its reference key at base+8; first try passed the key by value and crashed with SIGBUS at 0x100201eca, fault address = key + 8)
    uint64_t r = ((post_t)(uintptr_t)(0x10284d480 + sl))(queue, cmd, 0); mk_log("INJ AIC posted: result %llu, queue %p", (unsigned long long)r, (void *)queue);
    // the two small arrays of the pool are not freed (the picker frees them through the allocator; a one-off test leaks about 64 bytes)
    mk_log("INJ AIC done");
}
