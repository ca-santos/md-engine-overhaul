// Read-only: for every missile ship of the player, its fleet key (ship+0x6f0), its province and the units listed in that province (province+0xe0 array, count +0xec): pointer, type (unit+8) and whether it equals the ship, the fleet key or key +-0x10. Used to see why a listed ship in port is not matched by the raid-map counter filter.
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    (void)env; int pc = mk::player_country(); std::vector<mag::Ship> ships; strike::missile_ships_of(pc, ships);
    for (auto &s : ships) {
        uintptr_t pv = strike::base_province(s.base); int id = -1; uint64_t b = 0; uint8_t lf = 0xff; if (pv) { mag::rd(pv + 0x9c, &id, 4); if (mag::rd(pv + 0xb8, &b, 8) && mag::ptr_like(b)) mag::rd(b + 0xca, &lf, 1); }
        mk_log("INJ SHIPU ship %p '%s' fleet %p base %p province %d landbyte %02x", (void *)s.ship, s.name.c_str(), (void *)s.fleet, (void *)s.base, id, lf);
        uint64_t arr = 0; int n = 0; if (!pv || !mag::rd(pv + 0xe0, &arr, 8) || !mag::rd(pv + 0xec, &n, 4) || !mag::ptr_like(arr) || n < 0 || n > 400) continue;
        for (int i = 0; i < n; i++) { uint64_t u = 0; int ty = -1; if (!mag::rd(arr + 8 * (uint64_t)i, &u, 8) || !mag::ptr_like(u)) continue; mag::rd(u + 8, &ty, 4);
            const char *m = u == s.ship ? "=SHIP" : u == s.fleet ? "=FLEET" : u == s.fleet + 0x10 ? "=FLEET+10" : u == s.fleet - 0x10 ? "=FLEET-10" : "";
            mk_log("INJ SHIPU   unit %p type %d %s", (void *)u, ty, m); }
    }
    mk_log("INJ SHIPU done");
}
