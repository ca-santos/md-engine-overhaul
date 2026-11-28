// Switches the salvo panel to the Planes tab (arg file /private/tmp/nf_planes_arg: "tab 1", "tab 0", "confirm"), logs the panel state. Needs the raid window open on a target (step 1).
#include <dlfcn.h>
#include <stdio.h>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    (void)env; void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/phase12_combat_probe.dylib", RTLD_NOLOAD | RTLD_LAZY); if (!h) { mk_log("INJ PLANES dylib not loaded"); return; }
    auto tab = (void (*)(int))dlsym(h, "mk_rui_tab"); auto act = (void (*)(int))dlsym(h, "mk_rui_act"); auto st = (int (*)(int *))dlsym(h, "mk_rui_state"); if (!tab || !act || !st) { mk_log("INJ PLANES exports missing"); return; }
    char cmd[64] = "tab 1"; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (!fgets(cmd, sizeof cmd, f)) cmd[0] = 0; fclose(f); }
    int n = 0; mk_log("INJ PLANES before: planes %d, rows %d, cmd '%s'", st(&n), n, cmd);
    if (!strncmp(cmd, "tab", 3)) tab(atoi(cmd + 4)); else if (!strncmp(cmd, "confirm", 7)) act(4 * 6 + 3 + 1);
    mk_log("INJ PLANES after: planes %d, rows %d", st(&n), n);
}
