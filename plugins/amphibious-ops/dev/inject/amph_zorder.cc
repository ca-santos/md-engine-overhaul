// Draw/hit order probe (read-only, safe reads): finds the children array of non_hq_view that contains division_equipment_btn and lists, in order, which known widgets come after it
// (the later a widget is declared the higher it is drawn and hit-tested). View address from /private/tmp/nf_des_view. Output lines start with "INJ ZORDER".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
typedef uintptr_t (*find_fn_t)(uintptr_t, const char *, int, int);
static uintptr_t fin(uintptr_t c, int vo, const char *n) { uintptr_t f = rq(rq(c) + vo); if (!f) return 0; return ((find_fn_t)f)(c, n, (int)strlen(n), 1); }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ ZORDER no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16), root = rq(view + 0x68), nhq = fin(root, 0x1f8, "non_hq_view");
    std::map<uintptr_t, std::string> known;
    struct N { const char *n; int vo; } L[] = {{"division_equipment_btn", 0x88}, {"priority_button_1", 0x88}, {"priority_button_2", 0x88}, {"priority_button_3", 0x88}, {"niche_button", 0x88}, {"div_templ_symbol_button", 0x88},
        {"equipment_warning", 0xa8}, {"mk_amph_equip_icon", 0xa8}, {"can_paradrop_icon", 0xa8}, {"special_forces_icon", 0xa8}, {"mk_amph_cap_no", 0xa8}, {"mk_amph_cap_yes", 0xa8}, {"mk_amph_pri_prio_icon", 0xa8}, {"mk_amph_sec_prio_icon", 0xa8},
        {"division_priority_bg", 0xa8}, {"division_priority_icon", 0xa8}, {"niche_icon_bg", 0xa8}, {"niche_icon_disabled", 0xa8}, {"division_icon_bg", 0xa8}, {"composition_icon", 0xa8}, {"mk_amph_cw_text", 0x98}, {"mk_amph_pri_none", 0x98}, {"mk_amph_sec_none", 0x98},
        {"mk_amph_role_dd", 0xc0}, {"mk_amph_sec_role_dd", 0xc0}, {"divisions", 0xc0}};
    for (auto &e : L) { uintptr_t w = fin(nhq, e.vo, e.n); if (w > 0x10000) known[w] = e.n; }
    uintptr_t eqb = 0; for (auto &kv : known) if (kv.second == "division_equipment_btn") eqb = kv.first;
    mk_log("INJ ZORDER nhq %lx equipment button %lx known widgets %zu", (unsigned long)nhq, (unsigned long)eqb, known.size());
    int shown = 0;
    for (int o = 0; o < 0x800 && !shown; o += 8) {
        uintptr_t arr = rq(nhq + o); if (arr < 0x10000) continue;
        int pos = -1; for (int i = 0; i < 256; i++) { uintptr_t q = 0; if (!mag::rd(arr + 8 * i, &q, 8)) break; if (q == eqb) { pos = i; break; } }
        if (pos < 0) continue;
        mk_log("INJ ZORDER children array at nhq+0x%x, equipment button is entry %d; entries after it:", o, pos);
        for (int i = pos + 1; i < pos + 80; i++) { uintptr_t q = 0; if (!mag::rd(arr + 8 * i, &q, 8) || q < 0x10000) break; auto it = known.find(q); mk_log("INJ ZORDER   +%d %lx %s", i - pos, (unsigned long)q, it == known.end() ? "(not in my list)" : it->second.c_str()); }
        shown = 1;
    }
    if (!shown) mk_log("INJ ZORDER children array not found in nhq+0..0x800");
}
