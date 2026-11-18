// Takes the fleet of the first launcher ship out of its naval mission (CNavalMissionMoveCommand with mission id 0) and prints the mission pointer (fleet+0x338) before and after.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); if (ships.empty()) return; auto &s = ships[0]; uint64_t fl = 0; mag::rd(s.ship + 0x6f0, &fl, 8); uintptr_t sl = env->slide;
    uint64_t m0 = 0; mag::rd(fl + 0x338, &m0, 8); uint32_t fk[2] = {0, 0}; bool ok = false; const int offs[4] = {0x18, 0x1d8, 0x20, 0x10};
    for (int o : offs) { uint32_t k[2] = {0, 0}; if (!mag::rd(fl + o, k, 8) || (!k[0] && !k[1])) continue; uint64_t b = (uint64_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); if (b == fl + 0x10) { fk[0] = k[0]; fk[1] = k[1]; ok = true; break; } }
    mk_log("INJ unassign: ship '%s' fleet %p mission pointer before = %p, fleet key %s", s.name.c_str(), (void *)fl, (void *)m0, ok ? "found" : "NOT found");
    if (!ok) return; uint32_t keys[2] = {fk[0], fk[1]}; uint8_t cmd[0x100]; memset(cmd, 0, sizeof cmd); *(uint64_t *)(cmd + 0x28) = (uint64_t)(uintptr_t)keys; *(int32_t *)(cmd + 0x34) = 1; *(uint8_t *)(cmd + 0x40) = 0; *(uint32_t *)(cmd + 0x44) = 0;
    ((void (*)(void *))(uintptr_t)(0x100879030 + sl))(cmd); uint64_t m1 = 0; mag::rd(fl + 0x338, &m1, 8); mk_log("INJ unassign: mission pointer after = %p", (void *)m1);
}
