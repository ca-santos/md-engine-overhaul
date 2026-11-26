// Sets the AI wing creation switch of mk_aiwings.h: value in /private/tmp/nf_aiw_value (0 = off, 1 = on, default 0). The global is exported by the missile-system plugin (phase12_combat_probe.dylib).
#include <dlfcn.h>
#include <stdio.h>
#include "nf_inject.h"
extern "C" void mk_log(const char *fmt, ...);
extern "C" void nf_inject_main(const NfEnv *) {
    int v = 0; if (FILE *f = fopen("/private/tmp/nf_aiw_value", "r")) { if (fscanf(f, "%d", &v) != 1) v = 0; fclose(f); }
    void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/phase12_combat_probe.dylib", RTLD_NOLOAD | RTLD_LAZY); volatile int *p = h ? (volatile int *)dlsym(h, "mk_ai_wings") : nullptr; if (!p) { mk_log("INJ AIW switch not found"); return; } mk_log("INJ AIW switch was %d, now %d", *p, v); *p = v;
}
