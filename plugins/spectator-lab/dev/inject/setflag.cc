// Sets a GLOBAL flag natively (the same two game calls the plugin uses for mk_salvo_levels, mk_raids.h set_flag_value): name in /private/tmp/nf_flag_name, 30 game days.
// The token must appear in a loaded script, otherwise the game does not know it.
#include <stdio.h>
#include <string.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    char name[96] = {0}; if (FILE *f = fopen("/private/tmp/nf_flag_name", "r")) { if (fscanf(f, "%95s", name) != 1) name[0] = 0; fclose(f); } if (!name[0]) { mk_log("INJ FLAG no name"); return; }
    uintptr_t sl = env->slide, gs = 0; if (!mag::rd(0x10372bf00ULL + sl, &gs, 8) || !mag::ptr_like(gs)) { mk_log("INJ FLAG no gamestate"); return; } uintptr_t store = 0; if (!mag::rd(gs + 0x220, &store, 8) || !mag::ptr_like(store)) { mk_log("INJ FLAG no store"); return; }
    struct { const char *p; size_t n; } sv = {name, strlen(name)}; int id = ((int (*)(void *))(uintptr_t)(0x102c02480 + sl))(&sv); if (id == 0) { mk_log("INJ FLAG token %s is unknown to the game (script not loaded)", name); return; }
    ((void (*)(uintptr_t, int, int, int))(uintptr_t)(0x1006b7a90 + sl))(store, id, 1, 30); mk_log("INJ FLAG set global flag %s (token %d) for 30 days", name, id);
}
