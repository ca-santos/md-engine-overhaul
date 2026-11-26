// Read-only: the player's equipment stockpile entries (variant name, amount) so an empty missile stockpile can be told from a reload failure.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int pc = mk::player_country(); typedef void *(*cf)(const int *); void *cp = ((cf)(uintptr_t)(0x101277ac0 + env->slide))(&pc); if (!cp) { mk_log("INJ STOCK no country"); return; }
    uint64_t E = 0; mag::rd((uintptr_t)cp + 0xd10, &E, 8); uint64_t sa = 0; int sn = 0; mag::rd(E + 0x200 + 0x20, &sa, 8); mag::rd(E + 0x200 + 0x2c, &sn, 4);
    mk_log("INJ STOCK country %d entries %d", pc, sn);
    for (int e = 0; e < sn && e < 4000; e++) { uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || !mag::ptr_like(ent[0])) continue; std::string n = mag::variant_name(ent[0]);
        if (n.find("BGM") != std::string::npos || n.find("Tomahawk") != std::string::npos || n.find("issile") != std::string::npos || n.find("SM-") != std::string::npos || n.find("RGM") != std::string::npos) mk_log("INJ STOCK   %s amount %.2f", n.c_str(), (int64_t)ent[1] / 1e5); }
    mk_log("INJ STOCK done");
}
