// Phase 11: stock marker in the "Select a rocket" list of the ship panel (airselectionview.gui: rocket_selection_window / equipment_entry).
// The list is built by FUN_101c19f10 (CRocketWingsSelectionItem popup); each row's name comes from FUN_1011f0600(string*, equipment) and is
// written to the row's `equipment_name` textbox. While the popup is being built we append the country's stock of that equipment to the
// name as plain text: [N] units in stock, [0] when there is none (colour codes are shown literally in this textbox, tested in game). Read-only.
// Stockpile layout (from FUN_1011e1e90 / add_latest_equipment, medium confidence): country = FUN_101277ac0(&id); E = *(country+0xd10);
// stock map at E+0x200 with a flat entry array at +0x20 (stride 0x10: {equipment*, int64 amount x100000}) and its count at +0x2c.
// Disable with MK_STOCK_MARKER=off. Evidence and caveats: plans/sub-missile-vls-phaseB1.md.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include "mk_sdk.h"
typedef void *(*country_fn)(const int *id);
static bool g_popup = false;
static bool disabled() { static const bool off = getenv("MK_STOCK_MARKER") && !strcmp(getenv("MK_STOCK_MARKER"), "off"); return off; }
static bool stock_of(uintptr_t equip, int64_t *units) {
    int id = mk::player_country(); if (id <= 0) return false;
    uintptr_t s = mk_slide();
    void *c = ((country_fn)(uintptr_t)(0x101277ac0 + s))(&id); if (!c) return false;
    uintptr_t E = 0; if (!mk::safe_read((uintptr_t)c + 0xd10, &E, 8) || !E) return false;
    uintptr_t base = 0; int count = 0;
    if (!mk::safe_read(E + 0x200 + 0x20, &base, 8) || !base || !mk::safe_read(E + 0x200 + 0x2c, &count, 4) || count < 0 || count > 100000) return false;
    *units = 0;
    for (int i = 0; i < count; i++) {
        uint64_t ent[2]; if (!mk::safe_read(base + (uintptr_t)i * 0x10, ent, 16)) return false;
        if (ent[0] == equip) { *units = (int64_t)ent[1] / 100000; return true; }
    }
    return true;   // not in the map = no stock
}
extern "C" {
MK_ORIG(popup_build, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(popup_build, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
    bool prev = g_popup; g_popup = !disabled();
    uintptr_t r = mkhook_orig_popup_build(a, b, c, d);
    g_popup = prev; return r;
}
static std::set<uintptr_t> logged;
MK_ORIG(eq_name, uintptr_t, (uintptr_t, uintptr_t));
MK_HOOK(eq_name, uintptr_t, (uintptr_t out, uintptr_t equip)) {
    uintptr_t r = mkhook_orig_eq_name(out, equip);
    if (g_popup && out && equip) {
        int64_t units = 0;
        if (stock_of(equip, &units)) {
            char b[40]; snprintf(b, sizeof b, "  [%lld]", (long long)(units > 0 ? units : 0));   // plain text: this textbox does not parse colour codes (tested)
            ((std::string *)out)->append(b);
            if (logged.size() < 200 && logged.insert(equip).second) mk_log("P11 stock marker: equipment %p stock %lld", (void *)equip, (long long)units);
        }
    }
    return r;
}
}
