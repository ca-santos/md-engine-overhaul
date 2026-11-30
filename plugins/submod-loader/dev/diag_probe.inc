// Diagnostic observers for the folder listing (switch NF_SL_DIAG=1, default OFF). Read-only: call the original,
// log the result, change nothing. Ghidra addresses (unslid): FUN_102c737d0 = the check that chooses the disk root
// or the PhysFS root for a listing; FUN_102c62750 = the walker wrapper that takes the root list.
#include <cstdio>
extern "C" {
static int sl_diag_on() { const char *e = getenv("NF_SL_DIAG"); return e && strcmp(e, "1") == 0; }
static int sl_diag_check_calls = 0, sl_diag_walk_calls = 0;
MK_ORIG(sl_diag_check, uint64_t, (uintptr_t, int, uintptr_t));
MK_HOOK(sl_diag_check, uint64_t, (uintptr_t root, int a2, uintptr_t folder)) {
    uint64_t r = mkhook_orig_sl_diag_check(root, a2, folder);
    const char *force = getenv("NF_SL_FORCE_CHECK");
    if (force && strcmp(force, "1") == 0) r = 1;  // experiment: take the PhysFS branch for listings
    if (sl_diag_on() && sl_diag_check_calls < 60) {
        sl_diag_check_calls++;
        mk_log("SLD check FUN_102c737d0 root=0x%llx arg2=%d folder=0x%llx -> %llu", (unsigned long long)root, a2,
               (unsigned long long)folder, (unsigned long long)r);
    }
    return r;
}
MK_ORIG(sl_diag_walk, void, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, int));
MK_HOOK(sl_diag_walk, void, (uintptr_t root, uintptr_t a2, uintptr_t a3, uintptr_t path, uintptr_t roots, int flag)) {
    if (sl_diag_on() && sl_diag_walk_calls < 60) {
        sl_diag_walk_calls++;
        long n = roots ? *(long *)(roots + 8) : -1;
        mk_log("SLD walk FUN_102c62750 root=0x%llx path_obj=0x%llx roots=%ld flag=%d", (unsigned long long)root,
               (unsigned long long)path, n, flag);
    }
    mkhook_orig_sl_diag_walk(root, a2, a3, path, roots, flag);
}
}
