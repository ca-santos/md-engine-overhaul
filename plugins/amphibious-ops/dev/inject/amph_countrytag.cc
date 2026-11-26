// Country tag probe (read-only, safe reads): finds where a country object keeps its 3-letter tag. Country id from /private/tmp/nf_country_id (default 133).
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int id = 133; FILE *f = fopen("/private/tmp/nf_country_id", "r"); if (f) { if (fscanf(f, "%d", &id) != 1) id = 133; fclose(f); }
    typedef void *(*cf)(const int *); void *c = ((cf)(0x101277c20ULL + env->slide))(&id);
    mk_log("INJ COUNTRYTAG id %d object %p", id, c);
    {   // the tag string of a country id: FUN_101278270(&id) returns the std::string (gamestate+800 array, stride 0x18)
        typedef uintptr_t (*ts_t)(const int *); uintptr_t sp = ((ts_t)(0x101278270ULL + env->slide))(&id);
        uint8_t b[24] = {0}; if (sp > 0x10000 && mag::rd(sp, b, 24)) { std::string t; if (b[0] & 1) { uint64_t n = *(uint64_t *)(b + 8), p = *(uint64_t *)(b + 16); char tmp[16] = {0}; if (n < 12) mag::rd(p, tmp, n); t = tmp; } else t.assign((char *)b + 1, b[0] >> 1); mk_log("INJ COUNTRYTAG id %d tag string '%s'", id, t.c_str()); }
    }
    if (!c) return;
    uint8_t blk[0x1000]; if (!mag::rd((uintptr_t)c, blk, sizeof blk)) { mk_log("INJ COUNTRYTAG read failed"); return; }
    int shown = 0;
    for (int o = 0; o + 3 <= (int)sizeof blk && shown < 12; o++) {
        bool up = true; for (int k = 0; k < 3; k++) if (!(blk[o + k] >= 'A' && blk[o + k] <= 'Z')) up = false;
        if (!up) continue;
        if (o + 3 < (int)sizeof blk && blk[o + 3] >= 'A' && blk[o + 3] <= 'Z') continue;   // longer words
        if (o > 0 && blk[o - 1] >= 'A' && blk[o - 1] <= 'Z') continue;
        mk_log("INJ COUNTRYTAG +0x%x '%c%c%c' next bytes %02x %02x", o, blk[o], blk[o + 1], blk[o + 2], blk[o + 3], blk[o + 4]); shown++;
    }
    mk_log("INJ COUNTRYTAG done");
}
