// Smoke test of the injector: prints the slide and the raid manager pointer (0 until the raid window was used once).
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    mk_log("INJ hello: slide %p, raid manager %p", (void *)env->slide, (void *)env->mgr);
}
