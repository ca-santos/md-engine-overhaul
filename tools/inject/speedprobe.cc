// Read-only: game speed field of the gamestate (global 0x10372bf00 -> +0x47c, 0..4 = speed 1..5 per FUN_1006fd930) and neighbouring ints (pause flag candidates).
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *) {
    uint64_t gs = 0; mag::rd(0x10372bf00 + mk_slide(), &gs, 8); if (!gs) { mk_log("INJ speed: no gamestate"); return; }
    int sp = -1; mag::rd(gs + 0x47c, &sp, 4); mk_log("INJ speed: gamestate %p speed=%d", (void *)gs, sp);
    for (int off = 0x470; off < 0x490; off += 4) { int v = 0; mag::rd(gs + off, &v, 4); mk_log("INJ speed:   +0x%x = %d", off, v); }
}
