// P0 probe (WRITES to the game, test copy only): relocate the embarked unit (address in /private/tmp/nf_amph_unit) with CUnit::SetLocation (vtable slot 0x138 of the unit)
// to the province that is `ahead` hops forward on its own path, while it stays in its CNavalUnitTransfer. Province objects come from the gamestate singleton vfn +0x50 (id -> province), as in 0x100b3add0's caller.
// Step is read from /private/tmp/nf_amph_step: "A <ahead>" = relocate along the path. Output lines start with "INJ A0v".
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    FILE *f = fopen("/private/tmp/nf_amph_unit", "r"); unsigned long long u = 0; if (!f || fscanf(f, "%llx", &u) != 1) { mk_log("INJ A0v no unit"); return; } fclose(f);
    char step = 0; int ahead = 0; f = fopen("/private/tmp/nf_amph_step", "r"); if (!f || fscanf(f, " %c %d", &step, &ahead) < 1) { mk_log("INJ A0v no step file"); return; } fclose(f); unlink("/private/tmp/nf_amph_step");
    uint64_t gsp = 0; mag::rd(0x10372bf00ULL + env->slide, &gsp, 8); uint64_t gs = 0; mag::rd(gsp, &gs, 8); (void)gs;
    uint64_t gvt = 0; mag::rd(gsp, &gvt, 8); uint64_t fn = 0; mag::rd(gvt + 0x50, &fn, 8);
    int pcount = 0; uint64_t pathd = 0; mag::rd(u + 0x20c, &pcount, 4); mag::rd(u + 0x200, &pathd, 8);
    if (step == 'A') {
        if (ahead < 0 || ahead >= pcount) { mk_log("INJ A0v ahead %d out of range (pathcount %d)", ahead, pcount); return; }
        int id = 0; mag::rd(pathd + 4 * (uint64_t)ahead, &id, 4);
        typedef uint64_t (*by_id_t)(uint64_t, int); uint64_t prov = ((by_id_t)(uintptr_t)fn)(gsp, id); int chk = -1; if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &chk, 4);
        mk_log("INJ A0v province for id %d -> %llx (its +0x9c = %d)", id, (unsigned long long)prov, chk); if (!mag::ptr_like(prov) || chk != id) return;
        uint64_t uvt = 0; mag::rd(u, &uvt, 8); uint64_t setloc = 0; mag::rd(uvt + 0x138, &setloc, 8); mk_log("INJ A0v SetLocation = %llx (expect 10008df40+slide %llx)", (unsigned long long)setloc, (unsigned long long)(0x10008df40ULL + env->slide));
        typedef void (*setloc_t)(uint64_t, uint64_t); ((setloc_t)(uintptr_t)setloc)(u, prov); mk_log("INJ A0v SetLocation called: unit now at province %d", id);
    }
    if (step == 'C') {   // reset the unit's path to a single entry = its current province (FUN_101923df0), keeping the transfer
        uint64_t cur = 0; mag::rd(u + 0x1f0, &cur, 8); int cid = -1; if (mag::ptr_like(cur)) mag::rd(cur + 0x9c, &cid, 4);
        typedef void (*reset_t)(uint64_t, uint64_t); ((reset_t)(uintptr_t)(0x101923df0ULL + env->slide))(u, cur); mk_log("INJ A0v path reset to current province %d", cid);
    }
}
