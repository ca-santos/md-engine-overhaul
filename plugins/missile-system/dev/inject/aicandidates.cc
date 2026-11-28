// Read-only: for every country (tag 1..420, the player excluded) the aircraft wings that can carry attack missiles (capacity from balance.json), the attack missiles in its stockpile and the number of launcher SHIPS (strike::missile_ships_of),
// plus any 3-letter upper-case text found in the country object (the tag as a name, to write a war script). Lines INJ CAND. Purpose: pick countries whose AI has to use aircraft for a missile raid (aircraft and stock, no launcher ships).
#include <string.h>
#include "mk_airstrike.h"
#include "nf_inject.h"
static std::string tag3(uintptr_t cp) {   // a 3-letter upper-case word inline or behind a pointer in the first 0x400 bytes of the country object
    uint8_t b[0x400]; if (!mag::rd(cp, b, sizeof b)) return ""; for (int i = 0; i + 3 <= (int)sizeof b; i++) { if (b[i] >= 'A' && b[i] <= 'Z' && b[i + 1] >= 'A' && b[i + 1] <= 'Z' && b[i + 2] >= 'A' && b[i + 2] <= 'Z' && (i + 3 == (int)sizeof b || b[i + 3] == 0) && (i == 0 || b[i - 1] == 0 || b[i - 1] < 0x20)) return std::string((char *)b + i, 3); }
    for (int i = 0; i + 8 <= (int)sizeof b; i += 8) { uint64_t p = 0; memcpy(&p, b + i, 8); if (!mag::ptr_like(p)) continue; char c[4] = {0}; if (mag::rd(p, c, 4) && c[0] >= 'A' && c[0] <= 'Z' && c[1] >= 'A' && c[1] <= 'Z' && c[2] >= 'A' && c[2] <= 'Z' && c[3] == 0) return std::string(c, 3); } return "";
}
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country();
    for (int tag = 1; tag < 420; tag++) { if (tag == pc) continue; int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue;
        std::vector<air::BaseRow> rows; air::bases_of_tag(tag, 0, 0, rows, nullptr, false); std::vector<air::StockMissile> st; air::stock_missiles_of(tag, st); std::vector<mag::Ship> ships; strike::missile_ships_of(tag, ships);
        long cap[3] = {0, 0, 0}; int wings = 0; std::string types; std::set<std::string> seen; for (auto &b : rows) for (auto &w : b.wings) { bool any = w.cap[0] || w.cap[1] || w.cap[2]; if (!any) continue; wings++; for (int f = 0; f < 3; f++) cap[f] += w.cap[f]; if (seen.insert(w.plane.name).second && seen.size() <= 4) types += " " + w.plane.name + ";"; }
        long stock[3] = {0, 0, 0}; for (auto &m : st) stock[m.family] += m.amount; if (!wings && ships.empty() && st.empty()) continue;
        mk_log("INJ CAND tag %d '%s': %d capable wing(s) cap %ld/%ld/%ld | stock %ld/%ld/%ld | launcher ships %zu |%s", tag, tag3((uintptr_t)cp).c_str(), wings, cap[0], cap[1], cap[2], stock[0], stock[1], stock[2], ships.size(), types.c_str()); }
    mk_log("INJ CAND done");
}
