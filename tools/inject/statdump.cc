// Prints the non-zero stat slots (variant+0x108+8*i, x1e5) of every missile variant held by the launcher ships, with its archetype key.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships); for (auto &v : mag::by_variant(ships)) {
        uint64_t arch = 0, sp = 0; char key[64] = {0}; mag::rd(v.equip + 0x3e0, &arch, 8); if (mag::ptr_like(arch) && mag::rd(arch + 0x20, &sp, 8) && mag::ptr_like(sp)) mag::rd(sp, key, 63);
        char line[1400]; line[0] = 0; for (int i = 0; i < 110; i++) { int64_t x = 0; if (!mag::rd(v.equip + 0x108 + 8 * i, &x, 8) || x == 0) continue; char t[40]; snprintf(t, sizeof t, " %d:%.3f", i, x / 1e5); strcat(line, t); }
        mk_log("INJ stats '%s' [%s]:%s", v.name.c_str(), key, line); }
}
