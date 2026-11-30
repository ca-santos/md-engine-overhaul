// Localisation lookup probe (manual, switch NF_SL_LOOKUP=1). Read-only: calls the game's localisation formatter
// (loc_lookup, FUN_10281c840; same call as missile-system mk_strike.h) from the shared idle tick, about 300 ticks after the
// start, and logs the text of four keys: two keys that only the add-on defines (fuel_tanker_company, ammunition_company),
// a base control (Military_Police_Bat) and a missing key. A key without text comes back unchanged.
// Writes nothing; takes no lock; the call is made on the same tick path that the missile plugin already uses.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "nf_shared.h"
#define MK_SL_LOC_FN 0x10281c840ULL   // loc_lookup (FUN_10281c840), Ghidra address (unslid)

static std::string sl_loc_text(const char *key) {
    alignas(16) unsigned char buf[64] = {0};
    ((void (*)(void *, const char *, uintptr_t, uintptr_t))(uintptr_t)(MK_SL_LOC_FN + mk_slide()))(buf, key, 0, 0);
    std::string s;
    if (buf[0] & 1) {
        uint64_t n = *(uint64_t *)(buf + 8);
        const char *p = *(const char **)(buf + 16);
        if (p && n < 120) s.assign(p, n);
    } else {
        s.assign((const char *)buf + 1, buf[0] >> 1);
    }
    return s;
}

static void sl_lookup_tick() {
    static int ticks = 0;
    static bool done = false;
    if (done) return;
    if (++ticks < 300) return;
    done = true;
    static const char *keys[] = {"STATE_772", "fuel_tanker_company", "ammunition_company", "logistics_company", "water_purification_company", "zz_sl_missing_key"};
    for (const char *k : keys) {
        std::string t = sl_loc_text(k);
        mk_log("SLU loc key=%s text=\"%s\" (%s)", k, t.c_str(), t == k ? "unchanged: no text" : "has text");
    }
}

__attribute__((constructor)) static void sl_lookup_register() {
    const char *on = getenv("NF_SL_LOOKUP");
    if (on && strcmp(on, "1") == 0) nf::shared::on_idle(sl_lookup_tick);
}
