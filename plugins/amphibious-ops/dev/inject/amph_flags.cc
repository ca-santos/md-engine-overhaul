// Widget flag dump (read-only, safe reads) for the equipment button and reference widgets: bytes 0x60..0xa8 of each widget, to compare flags (hidden, transparent, disabled).
// View address from /private/tmp/nf_des_view. Output lines start with "INJ FLAGS".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
typedef uintptr_t (*find_fn_t)(uintptr_t, const char *, int, int);
static uintptr_t fin(uintptr_t c, int vo, const char *n) { uintptr_t f = rq(rq(c) + vo); if (!f) return 0; return ((find_fn_t)f)(c, n, (int)strlen(n), 1); }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ FLAGS no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16), root = rq(view + 0x68), nhq = fin(root, 0x1f8, "non_hq_view");
    struct N { const char *n; int vo; } L[] = {{"division_equipment_btn", 0x88}, {"priority_button_1", 0x88}, {"niche_button", 0x88}, {"div_templ_symbol_button", 0x88}, {"mk_amph_equip_icon", 0xa8}, {"niche_icon_bg", 0xa8}, {"special_forces_icon", 0xa8}, {"mk_amph_cap_no", 0xa8}};
    for (auto &e : L) {
        uintptr_t w = fin(nhq, e.vo, e.n); if (w < 0x10000) { mk_log("INJ FLAGS %s not found", e.n); continue; }
        char line[400]; int p = 0; uint8_t buf[0x48]; if (!mag::rd(w + 0x60, buf, sizeof buf)) continue;
        for (int i = 0; i < 0x48; i++) p += snprintf(line + p, sizeof line - p, "%02x%s", buf[i], (i % 8 == 7) ? " " : "");
        mk_log("INJ FLAGS %-24s +0x60: %s", e.n, line);
    }
}
