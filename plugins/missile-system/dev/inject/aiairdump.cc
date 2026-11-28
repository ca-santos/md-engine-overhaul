// Read-only: prints the AI aircraft snapshot of the plugin (P72D lines in modkit.log; Phase 3, docs/missile-air-launch-plan.md): per country the aircraft wings that can carry attack missiles, the capacity per family and the missile stock.
#include <dlfcn.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    (void)env; void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/phase12_combat_probe.dylib", RTLD_NOLOAD | RTLD_LAZY); if (!h) { mk_log("INJ AIAIR dylib not loaded"); return; }
    auto dump = (int (*)())dlsym(h, "mk_ai_air_dump"); if (!dump) { mk_log("INJ AIAIR export missing"); return; } mk_log("INJ AIAIR wings %d", dump());
}
