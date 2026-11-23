// Read-only debug of the interceptor lookup with the raid panel open on a target: target state and region, and the mission wings of the target owner with their regions.
#include "mk_magazine.h"
#include "nf_inject.h"
#include "mk_strike.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; int step = -1; mag::rd(mgr + 0x48, &step, 4); uint64_t type = 0; mag::rd(mgr + 0x50, &type, 8); if (step < 1 || !mag::ptr_like(type)) { mk_log("INJ intdbg: open the raid panel on a target first (step %d)", step); return; }
    strike::g_k = 6325.56; int tag = 0; bool ow = strike::target_owner(mgr + 0x58, &tag); typedef uintptr_t (*f1)(uintptr_t); uintptr_t state = ((f1)(uintptr_t)(0x101547540 + sl))(mgr + 0x58); uintptr_t region = mag::ptr_like(state) ? ((f1)(uintptr_t)(0x10129ccd0 + sl))(state) : 0;
    uint64_t tw[5]; for (int i = 0; i < 5; i++) mag::rd(mgr + 0x58 + 8 * i, &tw[i], 8); mk_log("INJ intdbg: owner ok %d tag %d state %p region %p; target words %llx %llx %llx %llx %llx", (int)ow, tag, (void *)state, (void *)region, (unsigned long long)tw[0], (unsigned long long)tw[1], (unsigned long long)tw[2], (unsigned long long)tw[3], (unsigned long long)tw[4]);
    std::vector<strike::Def> out; long n = strike::enum_interceptors(tag, mgr + 0x58, out); mk_log("INJ intdbg: enum_interceptors -> %ld aircraft, %zu entries", n, out.size());
}
