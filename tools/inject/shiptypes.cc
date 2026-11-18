// Lists the launcher ships with the hull flags that tell submarines from surface ships (+0x5f0 bit 0x80 = submarine, +0x5f4 bit 0x20 = launcher, +0x5f2 bit 0x40 = carrier hull), read on the ship and on its design.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); int subs = 0;
    for (auto &s : ships) { uint8_t f0 = 0, f4 = 0; mag::rd(s.ship + 0x5f0, &f0, 1); mag::rd(s.ship + 0x5f4, &f4, 1); bool sub = f0 & 0x80; subs += sub; mk_log("INJ %s '%s': flags5f0=%02x flags5f4=%02x%s", sub ? "SUBMARINE" : "surface", s.name.c_str(), f0, f4, ""); }
    mk_log("INJ %zu launcher ship(s), %d submarine(s)", ships.size(), subs);
}
