// Prints where each launcher ship's fleet is: province pointer and its owner field (+0x188), to tell "in port" from "at sea".
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); for (auto &s : ships) {
        uint64_t fl = 0, prov = 0; int owner = -9, id = -9; mag::rd(s.ship + 0x6f0, &fl, 8); if (mag::ptr_like(fl)) mag::rd(fl + 0x1f0, &prov, 8); if (mag::ptr_like(prov)) { mag::rd(prov + 0x188, &owner, 4); mag::rd(prov + 0x9c, &id, 4); }
        uint8_t b0 = 0, b1 = 0; if (mag::ptr_like(fl)) { mag::rd(fl + 0x1ec, &b0, 1); mag::rd(fl + 0x1f8, &b1, 1); }
        mk_log("INJ ship '%s' fleet %p province %p id %d owner %d", s.name.c_str(), (void *)fl, (void *)prov, id, owner); }
}
