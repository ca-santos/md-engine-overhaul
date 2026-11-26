// Set the raid-map switches of the running plugin: edit the three values below and inject. mk_raidmap_filter 1/0, mk_raidmap_show 0/2/7, mk_raidmap_silo / mk_raidmap_port 1/0.
#include "mk_magazine.h"
#include "nf_inject.h"
#include <dlfcn.h>
extern "C" void nf_inject_main(const NfEnv *env) {
    (void)env; const char *names[] = {"mk_raidmap_filter"}; int vals[] = {1};
    for (int i = 0; i < 1; i++) { void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/phase12_combat_probe.dylib", RTLD_NOLOAD | RTLD_NOW); void *p = h ? dlsym(h, names[i]) : nullptr; if (!p) { mk_log("INJ RAIDMAP %s not found", names[i]); continue; } *(volatile int *)p = vals[i]; mk_log("INJ RAIDMAP %s = %d", names[i], vals[i]); }
}
