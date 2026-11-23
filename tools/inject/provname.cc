// Read-only: does the localisation know province names ("PROV<id>") for the provinces of the land bases?
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int ids[3] = {11178, 16089, 14996}; for (int id : ids) { char key[32]; snprintf(key, sizeof key, "PROV%d", id); alignas(16) unsigned char buf[64] = {0};
        ((void (*)(void *, const char *, uintptr_t, uintptr_t))(uintptr_t)(0x10281c840 + env->slide))(buf, key, 0, 0); std::string s; if (buf[0] & 1) { uint64_t n = *(uint64_t *)(buf + 8); const char *p = *(const char **)(buf + 16); s.assign(p, n > 80 ? 80 : n); } else s.assign((const char *)buf + 1, buf[0] >> 1);
        mk_log("INJ provname: %s -> \"%s\"", key, s.c_str()); }
}
