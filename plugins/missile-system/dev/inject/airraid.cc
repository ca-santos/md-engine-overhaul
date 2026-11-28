// Aircraft salvo end to end without the mouse (docs/missile-air-launch-plan.md, Phase 2). Needs the raid setup window open on a target (step 1). Argument file /private/tmp/nf_planes_arg:
//   "show"    switch to the Planes tab and log the model (bases, missiles)           "auto"    press Auto (fills the requirement)       "confirm" press Confirm (sets unit and origin)
//   "pick N"  click row N (0..2) of the second list (manual mode: choose that wing)   "wingauto" / "wingman"  the wing choice toggle
//   "create"  press the Create button of the instance window (step 2)               "stock"   log the stockpile of the attack missiles
// Every step checks the state first: a game call with an idle manager crashes the game.
#include <dlfcn.h>
#include <string.h>
#include "mk_airstrike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; char cmd[64] = "show"; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (fgets(cmd, sizeof cmd, f)) { size_t n = strlen(cmd); while (n && (cmd[n - 1] == '\n' || cmd[n - 1] == ' ')) cmd[--n] = 0; } fclose(f); }
    std::vector<air::StockMissile> st; air::stock_missiles(st); std::string sx; for (auto &m : st) sx += " " + m.name + "=" + std::to_string(m.amount); mk_log("INJ AIRRAID cmd '%s' | stock:%s", cmd, sx.c_str()); if (!strcmp(cmd, "stock")) return;
    int step = -1; uint64_t type = 0; if (mgr) { mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8); } if (!mgr || !mag::ptr_like(type) || (step != 1 && strcmp(cmd, "create"))) { mk_log("INJ AIRRAID manager idle or not at step 1 (step %d): nothing done", step); return; }
    void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/phase12_combat_probe.dylib", RTLD_NOLOAD | RTLD_LAZY); if (!h) { mk_log("INJ AIRRAID dylib not loaded"); return; }
    auto tab = (void (*)(int))dlsym(h, "mk_rui_tab"); auto act = (void (*)(int))dlsym(h, "mk_rui_act"); auto wing = (void (*)(int))dlsym(h, "mk_rui_wing"); if (!tab || !act) { mk_log("INJ AIRRAID exports missing"); return; }
    const int NT = 4, NOPS = 6, NS = 3;   // as in mk_raidui.h: Auto = NT*NOPS+NS, Confirm = +1
    if (!strcmp(cmd, "show")) tab(1); else if (!strcmp(cmd, "auto")) act(NT * NOPS + NS); else if (!strncmp(cmd, "pick", 4)) act(NT * NOPS + atoi(cmd + 4)); else if (!strcmp(cmd, "wingauto") && wing) wing(1); else if (!strcmp(cmd, "wingman") && wing) wing(0); else if (!strcmp(cmd, "confirm")) act(NT * NOPS + NS + 1);
    else if (!strcmp(cmd, "create")) { if (step != 2) { mk_log("INJ AIRRAID create: manager is at step %d, not 2", step); return; } uintptr_t view = 0; mag::rd(mgr + 0x110, &view, 8); if (!mag::ptr_like(view)) { mk_log("INJ AIRRAID no instance view"); return; } ((void (*)(uintptr_t))(uintptr_t)(0x1014f4ef0 + sl))(view); mk_log("INJ AIRRAID Create pressed"); }
    auto stt = (int (*)(int *))dlsym(h, "mk_rui_state"); int nrows = -1, planes = stt ? stt(&nrows) : -1; mk_log("INJ AIRRAID panel state: planes tab %d, %d row(s) in the second list", planes, nrows);
    mk_log("INJ AIRRAID done '%s' (step now %d)", cmd, [&] { int s2 = -1; mag::rd(mgr + 0x48, &s2, 4); return s2; }());
}
