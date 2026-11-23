// Name of the raid type: FUN_102c101e0(x) = FUN_102c02710(*(int*)(x+8)) returns the string of a token; FUN_10151f600 uses it on the raid type to build the key "raid_type_<name>".
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) return; int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8);
    if (step < 1 || !mag::ptr_like(type)) { mk_log("INJ typename: open the raid panel on a target first"); return; }
    int id = 0; mag::rd(type + 8, &id, 4); uintptr_t sp = ((uintptr_t(*)(int))(uintptr_t)(0x102c02710 + env->slide))(id);
    mk_log("INJ typename: type %p token id %d string object %p -> \"%s\"", (void *)type, id, (void *)sp, mag::ptr_like(sp) ? mag::read_std_string(sp).c_str() : "?");
}
