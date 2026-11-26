// Army header button probe (read-only, safe reads): flags, position fields and the raw words of mk_meu_btn compared with the game's select_all_button. View from /private/tmp/nf_badge_view.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
typedef uintptr_t (*find_fn_t)(uintptr_t, const char *, int, int);
static uintptr_t fin(uintptr_t c, int vo, const char *n) { uintptr_t f = rq(rq(c) + vo); if (!f) return 0; return ((find_fn_t)f)(c, n, (int)strlen(n), 0); }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_badge_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ BTN no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16), cont = rq(view + 0x20);
    uintptr_t dummy = fin(cont, 0x88, "mk_amph_no_such_widget");
    for (const char *n : {"mk_meu_btn", "select_all_button", "unassign_army_button", "army_motorization_priority_button"}) {
        uintptr_t w = fin(cont, 0x88, n); if (w == dummy || w < 0x10000) { mk_log("INJ BTN %s not found", n); continue; }
        uint8_t fl[0x48]; mag::rd(w + 0x60, fl, sizeof fl); char line[400]; int p = 0; for (int i = 0; i < 0x48; i++) p += snprintf(line + p, sizeof line - p, "%02x%s", fl[i], (i % 8 == 7) ? " " : "");
        int st = 0; mag::rd(w + 0x9c, &st, 4);
        int ints[12]; mag::rd(w + 0xe8, ints, sizeof ints);
        mk_log("INJ BTN %-34s %lx state=%d flags %s", n, (unsigned long)w, st, line);
        mk_log("INJ BTN %-34s ints+0xe8: %d %d %d %d %d %d %d %d %d %d %d %d", n, ints[0], ints[1], ints[2], ints[3], ints[4], ints[5], ints[6], ints[7], ints[8], ints[9], ints[10], ints[11]);
        uint64_t q[8]; mag::rd(w + 0xd0, q, sizeof q); mk_log("INJ BTN %-34s qwords+0xd0: %llx %llx %llx %llx %llx %llx %llx %llx", n, (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7]);
    }
}
