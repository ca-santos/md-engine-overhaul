// Calls ConsoleCmd_observe (0x10015b3f0) on the main thread to toggle observer mode cleanly.
#include <cstring>
#include "mk_sdk.h"
#include "nf_inject.h"

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    alignas(16) unsigned char out[64];
    std::memset(out, 0, sizeof out);
    auto fn = reinterpret_cast<void (*)(void *)>(0x10015b3f0ULL + sl);
    fn(out);
    bool ok = out[0] != 0;
    const char *msg = "";
    if (out[8] & 1) {
        const char *p = *reinterpret_cast<const char **>(out + 24);
        if (p) msg = p;
    } else {
        msg = reinterpret_cast<const char *>(out + 9);
    }
    mk_log("INJ observe: ok=%d msg='%s'", (int)ok, msg);
}
