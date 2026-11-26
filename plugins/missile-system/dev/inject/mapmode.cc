// Read-only: the current map mode id, from the dispatcher instance (GetInstance 0x10081aac0, *(*(inst+8))) and from FUN_1025871d0 (the pointer the province updater reads).
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; uintptr_t inst = ((uintptr_t (*)())(uintptr_t)(0x10081aac0 + sl))(), p = 0; uint32_t m1 = 0xffffffff, m2 = 0xffffffff;
    if (inst && mag::rd(inst + 8, &p, 8) && p) mag::rd(p, &m1, 4);
    uintptr_t q = ((uintptr_t (*)())(uintptr_t)(0x1025871d0 + sl))(); if (q) mag::rd(q, &m2, 4);
    mk_log("INJ MAPMODE dispatcher=%u updater=%u", m1, m2);
}
