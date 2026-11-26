// Read-only dump of the raid target map icons: per province icon record -> target ids -> target spec words and the raid types offered (names).
// Layout (Inferred from FUN_101517470 / FUN_1015186b0 / FUN_101517290, docs/raid-engine-notes-ui.md section "map icons"): M = *(gamestate+0x3b0); *(M+8) = array of target object pointers (spec 5 words at +8);
// *(M+0x148) = records of 0x38 bytes per target id {u16 list data*, count at +0xc}: entries with bit 0x2000 are raid types (low 13 bits = index into *(raidinstance+0xa0)); *(M+0x160) = records of 0x38 bytes per icon (province id)
// {u32 list: bit 0x10000000 + target id}. Everything is read through mag::rd.
#include <stdio.h>
#include <map>
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::string type_name(uintptr_t type, uintptr_t sl) { int id = 0; if (!mag::rd(type + 8, &id, 4) || id <= 0) return "?"; uintptr_t sp = ((uintptr_t(*)(int))(uintptr_t)(0x102c02710 + sl))(id); if (!mag::ptr_like(sp)) return "?"; std::string s = mag::read_std_string(sp); return s.empty() ? "?" : s; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; uint64_t gs = 0, M = 0, ri_slot = 0, ri = 0; int nprov = 0;
    if (!mag::rd(0x10372bf00ULL + sl, &gs, 8) || !mag::ptr_like(gs) || !mag::rd(gs + 0x3b0, &M, 8) || !mag::ptr_like(M)) { mk_log("INJ ICONS no gamestate"); return; }
    mag::rd(gs + 0x284, &nprov, 4); mag::rd(0x103476e68ULL + sl, &ri_slot, 8); if (mag::ptr_like(ri_slot)) mag::rd(ri_slot, &ri, 8);
    uint64_t tarr = 0, trec = 0, irec = 0, types = 0; mag::rd(M + 8, &tarr, 8); mag::rd(M + 0x148, &trec, 8); mag::rd(M + 0x160, &irec, 8); if (mag::ptr_like(ri)) mag::rd(ri + 0xa0, &types, 8);
    mk_log("INJ ICONS gs %p M %p targets %p typerecs %p iconrecs %p raidinstance %p types %p provinces %d", (void *)gs, (void *)M, (void *)tarr, (void *)trec, (void *)irec, (void *)ri, (void *)types, nprov);
    if (!mag::ptr_like(tarr) || !mag::ptr_like(trec) || !mag::ptr_like(irec) || !mag::ptr_like(types)) return;
    std::map<std::string, int> tg_with, tg_only; std::map<int, int> rows_hist, types_hist; int icons_pure = 0, icons_mixed = 0, targets_only_total = 0; std::map<uint32_t, int> seen_in; std::map<uint32_t, std::set<int>> where; int shown = 0, icons = 0;
    for (int p = 0; p < nprov && p < 20000; p++) {
        uint64_t data = 0; int cnt = 0; if (!mag::rd(irec + (uint64_t)p * 0x38, &data, 8) || !mag::rd(irec + (uint64_t)p * 0x38 + 0xc, &cnt, 4) || cnt <= 0 || cnt > 400 || !mag::ptr_like(data)) continue;
        std::vector<uint32_t> ids; for (int k = 0; k < cnt; k++) { uint32_t u = 0; if (mag::rd(data + 4 * (uint64_t)k, &u, 4) && (u & 0x10000000)) ids.push_back(u & 0x7ffffff); }
        if (ids.empty()) continue; icons++; rows_hist[(int)ids.size()]++; for (auto id : ids) { seen_in[id]++; where[id].insert(p); }
        bool ours = false; bool icon_pure = true; std::string line; for (auto id : ids) {
            uint64_t tp = 0; mag::rd(tarr + 8ull * id, &tp, 8); uint64_t sp[5] = {0, 0, 0, 0, 0}; if (mag::ptr_like(tp)) mag::rd(tp + 8, sp, 40);
            uint64_t td = 0; int tc = 0; mag::rd(trec + (uint64_t)id * 0x38, &td, 8); mag::rd(trec + (uint64_t)id * 0x38 + 0xc, &tc, 4); std::string tn; std::vector<std::string> names;
            for (int j = 0; j < tc && j < 64 && mag::ptr_like(td); j++) { uint16_t e = 0; if (!mag::rd(td + 2ull * j, &e, 2)) break; if ((e & 0x2000) == 0) continue; uint64_t ty = 0; mag::rd(types + 8ull * (e & 0x1fff), &ty, 8); std::string n = mag::ptr_like(ty) ? type_name(ty, sl) : "?"; if (n.find("mk_ship_strike") == 0) ours = true; names.push_back(n);  char b[8]; snprintf(b, sizeof b, "%x", (unsigned)(e >> 13)); tn += " " + n + "(f" + b + ")"; }
            int tpid = -1, towner = -1; if (mag::ptr_like(sp[0])) { mag::rd(sp[0] + 0x9c, &tpid, 4); mag::rd(sp[0] + 0x188, &towner, 4); }   /* building targets: spec word 0 = province object */
            types_hist[(int)names.size()]++; bool only = !names.empty(); for (auto &n : names) if (n.find("mk_ship_strike") != 0) only = false; for (auto &n : names) if (n.find("mk_ship_strike") == 0) { tg_with[n]++; if (only) tg_only[n]++; } if (only) targets_only_total++; else icon_pure = false;
            char hb[240]; snprintf(hb, sizeof hb, "   target %u province %d owner %d spec %llx %llx %llx %llx %llx:", id, tpid, towner, (unsigned long long)sp[0], (unsigned long long)sp[1], (unsigned long long)sp[2], (unsigned long long)sp[3], (unsigned long long)sp[4]); line += std::string(hb) + tn + "\n"; }
        if (ours) { if (icon_pure) icons_pure++; else icons_mixed++; }
        if (ours && shown < 60) { shown++; mk_log("INJ ICONS icon province %d: %zu target(s)\n%s", p, ids.size(), line.c_str()); }
    }
    int multi = 0; for (auto &kv : seen_in) if (kv.second > 1) { multi++; if (multi <= 25) { std::string w; for (int p : where[kv.first]) w += " " + std::to_string(p); mk_log("INJ ICONS target %u appears in %d icons (provinces%s)", kv.first, kv.second, w.c_str()); } }
    for (auto &kv : tg_with) mk_log("INJ ICONS tally %-40s targets %4d  of which only ours %4d", kv.first.c_str(), kv.second, tg_only[kv.first]);
    for (auto &kv : rows_hist) mk_log("INJ ICONS rows histogram: %d target row(s) in %d icon(s)", kv.first, kv.second);
    for (auto &kv : types_hist) mk_log("INJ ICONS icons-per-row histogram: %d raid type icon(s) in %d target row(s)", kv.first, kv.second);
    mk_log("INJ ICONS icons with our raids: %d made only of our-only targets (lone clutter), %d mixed; our-only targets total %d", icons_pure, icons_mixed, targets_only_total);
    mk_log("INJ ICONS done: %d icons, %zu distinct targets, %d targets in more than one icon", icons, seen_in.size(), multi);
}
