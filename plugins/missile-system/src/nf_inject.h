// Developer injector: a snippet compiled with `./hoi4nf inject file.cc` is loaded by the running game (idle tick, main thread) and its nf_inject_main() runs once.
// Output goes to modkit.log with mk_log (lines start with "INJ"). The snippet may include mk_magazine.h / mk_raids.h / mk_raidui.h for the helpers; those headers keep their own (empty) state in the snippet,
// so read the live state of the plugin through the pointers in NfEnv instead.
#pragma once
#include <cstdint>
struct NfEnv {
    uintptr_t slide;       // ASLR slide of the executable (add to Ghidra addresses)
    uintptr_t mgr;         // CRaidGuiManager of the raid window (0 until the window was used once)
    void *pending;         // raids::Pending* (selection confirmed in the salvo panel)
    void *salvo;           // std::map<raids::SalvoKey,double>*
    void *committed;       // std::map<uintptr_t,uintptr_t>*
    void *snapshot;        // raids::Snap*
};
extern "C" void nf_inject_main(const NfEnv *env);
