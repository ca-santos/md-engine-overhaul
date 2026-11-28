// Read-only: what the game knows about the target of the open raid, with the same calls as the success modifiers (NRaids::CRaidSuccessChanceStandardModifier vfn10, 0x101532a40):
// anti_air = FUN_101299530(state), radar = country(owner)+0xe90 holds the state (FUN_10097e070), intel = FUN_101546fd0(target, &actor tag). target = raid manager + 0x58 (= raid + 0x98).
// Needs the raid setup window open on a target (step 1). Compare "intel" with the "Target Information" of the Create Raid window.
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) { mk_log("INJ INTEL no raid manager"); return; }
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8); if (step != 1 || !mag::ptr_like(type)) { mk_log("INJ INTEL raid manager idle (step %d): open the setup window on a target first", step); return; }
    uintptr_t target = mgr + 0x58; int me = mk::player_country(), owner = 0; bool ok = strike::target_owner(target, &owner);
    typedef uintptr_t (*f_state)(uintptr_t); typedef int (*f_aa)(uintptr_t); typedef long (*f_intel)(uintptr_t, int *); typedef void *(*f_country)(int *); typedef uintptr_t (*f_find)(uintptr_t, uintptr_t);
    uintptr_t st = ((f_state)(uintptr_t)(0x101547540 + sl))(target); mk_log("INJ INTEL target %p owner %d (ok %d) actor %d state %p", (void *)target, owner, ok, me, (void *)st);
    if (st) { mk_log("INJ INTEL anti_air %d (x1e5 = %d)", ((f_aa)(uintptr_t)(0x101299530 + sl))(st), ((f_aa)(uintptr_t)(0x101299530 + sl))(st) * 100000);
        if (ok) { int t = owner; void *c = ((f_country)(uintptr_t)(0x101277ac0 + sl))(&t); if (c) { uintptr_t hit = ((f_find)(uintptr_t)(0x10097e070 + sl))((uintptr_t)c + 0xe90, st); mk_log("INJ INTEL radar in state: %s (%p)", hit ? "YES" : "no", (void *)hit); } } }
    int a = me; long in = ((f_intel)(uintptr_t)(0x101546fd0 + sl))(target, &a); mk_log("INJ INTEL intel raw %ld (%.2f)", in, in / 1e5);
}
