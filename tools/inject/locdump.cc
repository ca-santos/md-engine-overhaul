// Dumps the bytes the game's localisation lookup returns for a key whose text has colour codes ("§HDay§!").
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    const char *keys[] = {"AIRWING_MISSION_DAY_SINGLE", "ALERT_TRADE_IMPORT_UNFULFILLED_INSTANT"};
    for (auto k : keys) { std::string out(32, 0); alignas(16) unsigned char buf[64] = {0};
        ((void (*)(void *, const char *, uintptr_t, uintptr_t))(uintptr_t)(0x10281c840 + env->slide))(buf, k, 0, 0);
        std::string s; if (buf[0] & 1) { uint64_t n = *(uint64_t *)(buf + 8); const char *p = *(const char **)(buf + 16); s.assign(p, n > 80 ? 80 : n); } else { s.assign((const char *)buf + 1, buf[0] >> 1); }
        char hex[400] = ""; for (unsigned char c : s) { char t[8]; snprintf(t, sizeof t, "%02x ", c); strncat(hex, t, sizeof hex - strlen(hex) - 1); }
        mk_log("INJ locdump: %s -> [%s] hex: %s", k, s.c_str(), hex); }
}
