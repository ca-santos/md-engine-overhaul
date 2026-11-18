// nf_status: console command mk_status. Lists the plugins the loader knows with ACTIVE / inactive, the reason, and how many dylibs and hooks each loaded.
// Type it in the game console (key `). The same decisions are in modkit.log (lines "plugin <id>: ...").
#include "mk_sdk.h"
MK_COMMAND(status, "mk_status", "Lists the native plugins (hoi4-new-features): active or not, why, and how many hooks each has.", mk::NoArgs) {
    std::string text; char line[900]; int n = nf_plugin_count();
    snprintf(line, sizeof line, "hoi4-new-features: %d plugin(s)", n); text += line;
    for (int i = 0; i < n; i++) {
        const char *id = "", *reason = ""; int active = 0, nd = 0, nh = 0; if (nf_plugin_at(i, &id, &active, &reason, &nd, &nh)) continue;
        if (active) snprintf(line, sizeof line, "\n  %s: ACTIVE (%d dylib(s), %d hook(s)) - %s", id, nd, nh, reason);
        else snprintf(line, sizeof line, "\n  %s: inactive - %s", id, reason);
        text += line;
    }
    reply.say("%s", text.c_str());
}
