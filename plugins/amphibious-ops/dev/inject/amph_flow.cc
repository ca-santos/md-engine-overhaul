// Flow test driver (WRITES to the game; test copy only). Command from /private/tmp/nf_flow_cmd: "sel N" (select N player divisions standing in the province of the 'Bonhomme Richard' task force, not embarked),
// "selbound" (select all bound divisions), "embark", "disembark", "land ID", "report", "table", "tf PROV" (send the first bound unit's task force, or the Bonhomme Richard one, to PROV).
// Calls the exported mk_amph_do_* functions of the plugin (the same code as the console commands mk_embark / mk_disembark / mk_land / mk_amph). Output lines start with "INJ FLOW".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::vector<uint64_t> scan_word(uint64_t want, size_t cap) {
    std::vector<uint64_t> out; const size_t CH = 4u << 20; uint8_t *buf = (uint8_t *)malloc(CH + 16); if (!buf) return out;
    mach_vm_address_t addr = 0; natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0; vm_region_submap_info_data_64_t info; mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }
        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) && (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
            mach_vm_size_t want_n = addr + size - p < CH ? addr + size - p : CH, got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), p, want_n, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want_n) continue;
            for (size_t o = 0; o + 8 <= want_n; o += 8) { uint64_t v; memcpy(&v, buf + o, 8); if (v == want && out.size() < cap) out.push_back(p + o); }
        }
        addr += size;
    }
    free(buf); return out;
}
static uint64_t rdq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static int pid_of(uint64_t prov) { int id = -1; if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &id, 4); return id; }
static void say(const char *text) { std::string t(text); size_t p = 0; while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); if (e > p) mk_log("INJ FLOW | %s", t.substr(p, e - p).c_str()); p = e + 1; } }
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide; char cmd[32] = ""; int arg = 0; FILE *cf = fopen("/private/tmp/nf_flow_cmd", "r"); if (!cf || fscanf(cf, "%31s %d", cmd, &arg) < 1) { mk_log("INJ FLOW no command"); return; } fclose(cf);
    void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/amphibious-ops/amphibious_ops.dylib", RTLD_NOLOAD | RTLD_NOW); if (!h) h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features-amphibious/build/game/modkit/plugins/amphibious-ops/amphibious_ops.dylib", RTLD_NOLOAD | RTLD_NOW); if (!h) { mk_log("INJ FLOW plugin not loaded"); return; }
    typedef void (*doit_t)(char *, int); typedef void (*dol_t)(int, char *, int); static char buf[8192]; buf[0] = 0;
    uint64_t gobj = rdq(0x10372be88ULL + sl), sel = gobj + 0x500;
    auto selected = [&](uint64_t u) { for (uint64_t n = rdq(sel + 0x30), k = 0; n && k < 1024; n = rdq(n + 0x10), k++) if (rdq(n) == u) return true; return false; };
    auto add_sel = [&](uint64_t u) { if (!selected(u)) ((void (*)(uint64_t, uint64_t))(uintptr_t)(0x1009cd110ULL + sl))(sel, u); };
    if (!strcmp(cmd, "sel")) {
        auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t tf = 0; for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { tf = rdq(s + 0x6f0); break; }
        uint64_t prov = rdq(tf + 0x1f0); auto units = scan_word(0x1034ace60ULL + sl, 100000); int n = 0;
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); if (type == 0 && owner == 133 && rdq(u + 0x1f0) == prov && rdq(u + 0x2f0) == 0 && !selected(u) && n < arg) { add_sel(u); n++; } }
        int cnt = 0; mag::rd(sel + 0x40, &cnt, 4); mk_log("INJ FLOW | selected %d division(s) in province %d (selection now %d)", n, pid_of(prov), cnt); return; }
    if (!strcmp(cmd, "meupick")) {   // like "sel" but does not touch the game selection: writes the unit pointers to /private/tmp/nf_meu_units for the Phase 4 lab (the owner clicking in the game cannot change them)
        auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t tf = 0; for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { tf = rdq(s + 0x6f0); break; }
        uint64_t prov = rdq(tf + 0x1f0); auto units = scan_word(0x1034ace60ULL + sl, 100000); int n = 0; FILE *o = fopen("/private/tmp/nf_meu_units", "w");
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); if (o && type == 0 && owner == 133 && rdq(u + 0x1f0) == prov && rdq(u + 0x2f0) == 0 && n < arg) { fprintf(o, "%llx\n", (unsigned long long)u); n++; } }
        if (o) fclose(o); mk_log("INJ FLOW | meupick: %d division(s) of province %d written to /private/tmp/nf_meu_units", n, pid_of(prov)); return; }
    if (!strcmp(cmd, "orgtrace")) { auto v = (volatile int *)dlsym(h, "mk_amph_orgtrace"); if (v) *v = arg > 0 ? arg : 400; mk_log("INJ FLOW | orgtrace armed"); return; }
    if (!strcmp(cmd, "modestart")) { auto fn = (void (*)(char *, int))dlsym(h, "mk_amph_embark_mode_start_auto"); char b[512] = ""; if (fn) fn(b, sizeof b); say(b); return; }
    if (!strcmp(cmd, "modecancel")) { auto fn = (void (*)())dlsym(h, "mk_amph_embark_mode_cancel"); if (fn) fn(); mk_log("INJ FLOW | embark mode cancelled"); return; }
    if (!strcmp(cmd, "dimdiag")) { auto fn = (void (*)())dlsym(h, "mk_amph_dim_diag"); if (fn) fn(); mk_log("INJ FLOW | dimdiag done"); return; }
    if (!strcmp(cmd, "dimhide")) { auto v = (volatile int *)dlsym(h, "mk_amph_dim_hidebg"); if (v) *v = arg; mk_log("INJ FLOW | dim hide bg %d", arg); return; }
    if (!strcmp(cmd, "selclear")) { uint64_t g = 0; mag::rd(0x10372be88ULL + sl, &g, 8); if (g) ((void (*)(uint64_t))(0x1006bd0e0ULL + sl))(g); mk_log("INJ FLOW | selection cleared"); return; }
    if (!strcmp(cmd, "mapmode")) { auto g = (int (*)())dlsym(h, "mk_amph_get_mapmode"); auto st = (void (*)(int))dlsym(h, "mk_amph_set_mapmode"); int before = g ? g() : -2; if (st && arg >= 0) st(arg); mk_log("INJ FLOW | map mode %d -> %d (requested %d)", before, g ? g() : -2, arg); return; }
    if (!strcmp(cmd, "dimmode")) { auto v = (volatile int *)dlsym(h, "mk_amph_dim_mode"); if (v) *v = arg; mk_log("INJ FLOW | dim mode %d", arg); return; }
    if (!strcmp(cmd, "dimalpha")) { auto v = (volatile int *)dlsym(h, "mk_amph_dim_alpha"); if (v) *v = arg; mk_log("INJ FLOW | dim alpha %d", arg); return; }
    if (!strcmp(cmd, "liftloss")) { auto fn = (void (*)(int))dlsym(h, "mk_amph_test_liftloss"); if (fn) fn(arg); mk_log("INJ FLOW | lift loss %d%% queued", arg); return; }
    if (!strcmp(cmd, "gonetest")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_gone"); if (fn) fn(); mk_log("INJ FLOW | task force of the first bound row made unresolvable"); return; }
    if (!strcmp(cmd, "notify")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_notify"); if (fn) fn(); mk_log("INJ FLOW | notify called"); return; }
    if (!strcmp(cmd, "reload")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_reload"); if (fn) fn(); return; }
    if (!strcmp(cmd, "snapshot")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_snapshot"); if (fn) fn(); return; }
    if (!strcmp(cmd, "rows")) { auto fn = (void (*)())dlsym(h, "mk_amph_rows_dump"); if (fn) fn(); return; }
    if (!strcmp(cmd, "chiplog")) { auto v = (volatile int *)dlsym(h, "mk_amph_chip_log"); auto p = (volatile int *)dlsym(h, "mk_amph_perf_log"); if (v) *v = arg; if (p) *p = arg; mk_log("INJ FLOW | chip and perf logging %d", arg); return; }
    if (!strcmp(cmd, "orphan")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_orphan"); if (fn) fn(); return; }
    if (!strcmp(cmd, "orphanadopt")) { auto fo = (void (*)())dlsym(h, "mk_amph_test_orphan"); auto fn = (void (*)(char *, int))dlsym(h, "mk_amph_do_adopt"); char b[512] = ""; if (fo) fo(); if (fn) fn(b, sizeof b); say(b); return; }
    if (!strcmp(cmd, "adopt")) { auto fn = (void (*)(char *, int))dlsym(h, "mk_amph_do_adopt"); char b[512] = ""; if (fn) fn(b, sizeof b); say(b); return; }
    if (!strcmp(cmd, "tiptest")) { auto fn = (void (*)())dlsym(h, "mk_amph_chip_tiptest"); if (fn) fn(); mk_log("INJ FLOW | tiptest done"); return; }
    if (!strcmp(cmd, "chipdump")) { auto fn = (void (*)())dlsym(h, "mk_amph_chip_dump"); if (fn) fn(); mk_log("INJ FLOW | chip dump done"); return; }
    if (!strcmp(cmd, "selbound")) { auto tbl = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tn = (volatile int *)dlsym(h, "mk_amph_bound_n"); int n = 0; for (int i = 0; i < *tn; i++) { add_sel(tbl[i][1]); n++; } mk_log("INJ FLOW | selected %d bound division(s)", n); return; }
    if (!strcmp(cmd, "debug")) { ((doit_t)dlsym(h, "mk_amph_do_debug"))(buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "pick")) {   // what a click on the map does: clear the selection (FUN_1006bd0e0) and select the objects (FUN_1006bce50), like the Back button of the missile plugin
        auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t tf = 0; for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { tf = rdq(s + 0x6f0); break; }
        uint64_t prov = rdq(tf + 0x1f0); auto units = scan_word(0x1034ace60ULL + sl, 100000); std::vector<uint64_t> pick;
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); if (type == 0 && owner == 133 && rdq(u + 0x1f0) == prov && rdq(u + 0x2f0) == 0 && (int)pick.size() < arg) pick.push_back(u); }
        ((void (*)(uint64_t))(uintptr_t)(0x1006bd0e0ULL + sl))(gobj); for (uint64_t u : pick) ((void (*)(uint64_t, uint64_t, int, char))(uintptr_t)(0x1006bce50ULL + sl))(gobj, u, 0, 0);
        int cnt = 0; mag::rd(sel + 0x40, &cnt, 4); mk_log("INJ FLOW | picked %zu division(s) like a map click (selection now %d)", pick.size(), cnt); return; }
    if (!strcmp(cmd, "seltf")) { auto ships = scan_word(0x10351a380ULL + sl, 20000); for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { uint64_t tf = rdq(s + 0x6f0); add_sel(tf); int cnt = 0; mag::rd(sel + 0x40, &cnt, 4); mk_log("INJ FLOW | selected task force %llx (selection now %d)", (unsigned long long)tf, cnt); return; } return; }
    if (!strcmp(cmd, "cam")) { uint64_t gp = rdq(0x10372be80ULL + sl), vt = rdq(gp), fn = rdq(vt + 0x1d8); int pid = arg; if (fn) ((void (*)(uint64_t, int))fn)(gp, pid); mk_log("INJ FLOW | camera to %d", pid); return; }
    if (!strcmp(cmd, "motion")) { auto tbl = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tn = (volatile int *)dlsym(h, "mk_amph_bound_n"); if (*tn < 1) return; uint64_t u = tbl[0][1], tf = tbl[0][2];
        auto show = [&](const char *n, uint64_t o) { int cnt = 0, cap = 0, hop = -1; int64_t prog = 0; mag::rd(o + 0x20c, &cnt, 4); mag::rd(o + 0x208, &cap, 4); uint64_t pa = rdq(o + 0x200); if (pa > 0x100000000ULL && cnt > 0) mag::rd(pa, &hop, 4); mag::rd(o + 0x240, &prog, 8);
            mk_log("INJ FLOW | motion %s prov %d prev %d path-count %d cap %d hop %d progress %lld", n, pid_of(rdq(o + 0x1f0)), pid_of(rdq(o + 0x1f8)), cnt, cap, hop, (long long)prog); };
        show("tf  ", tf); show("unit", u); return; }
    if (!strcmp(cmd, "bucket")) { auto v = (volatile int *)dlsym(h, "mk_amph_bucket_slot"); if (v) *v = arg; mk_log("INJ FLOW | bucket slot set to %d", arg); return; }
    if (!strcmp(cmd, "where")) { auto ships = scan_word(0x10351a380ULL + sl, 20000); for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { uint64_t tf = rdq(s + 0x6f0), pv = rdq(tf + 0x1f0); uint8_t f = 0; uint64_t b = rdq(pv + 0xb8); mag::rd(b + 0xca, &f, 1); int owner = -1; mag::rd(pv + 0x188, &owner, 4); mk_log("INJ FLOW | where %d land-byte %02x owner %d", pid_of(pv), f, owner); return; } return; }
    if (!strcmp(cmd, "embark")) { ((doit_t)dlsym(h, "mk_amph_do_embark"))(buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "disembark")) { ((doit_t)dlsym(h, "mk_amph_do_disembark"))(buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "report")) { ((doit_t)dlsym(h, "mk_amph_do_report"))(buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "land")) { ((dol_t)dlsym(h, "mk_amph_do_land"))(arg, buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "table")) { auto tbl = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tn = (volatile int *)dlsym(h, "mk_amph_bound_n"); mk_log("INJ FLOW | table: %d bound", *tn);
        for (int i = 0; i < *tn && i < 40; i++) { uint64_t u = tbl[i][1], fl = tbl[i][2]; int64_t org = 0; mag::rd(u + 0x420, &org, 8); mk_log("INJ FLOW |  [%d] unit %llx province %d transfer %llx | tf %llx province %d | org %.2f hold %.2f", i, (unsigned long long)u, pid_of(rdq(u + 0x1f0)), (unsigned long long)rdq(u + 0x2f0), (unsigned long long)fl, pid_of(rdq(fl + 0x1f0)), org / 1e5, (int64_t)tbl[i][3] / 1e5); } return; }
    if (!strcmp(cmd, "war")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_war"); if (fn) fn(); return; }
    if (!strcmp(cmd, "unitsea")) {   // every player division that is in a naval transfer: province, transfer fields, whether the plugin has it bound
        auto tbl = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tn = (volatile int *)dlsym(h, "mk_amph_bound_n"); auto units = scan_word(0x1034ace60ULL + sl, 100000); int n = 0;
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); uint64_t tr = rdq(u + 0x2f0); if (type != 0 || owner != 133 || !tr || (tr >> 40) == 0) continue; bool bound = false; for (int i = 0; tn && i < *tn; i++) if (tbl[i][1] == u) bound = true;
            int tgt = 0, org = 0, inv = 0, np = 0; mag::rd(tr + 0x50, &tgt, 4); mag::rd(tr + 0x54, &org, 4); mag::rd(tr + 0x5c, &inv, 1); mag::rd(tr + 0x74, &np, 4); uint64_t key = 0; mag::rd(u + 0x18, &key, 8); int pc = 0; mag::rd(u + 0x20c, &pc, 4); n++;
            { int w[12]; for (int k = 0; k < 12; k++) { w[k] = 0; mag::rd(tr + 0x80 + 4 * k, &w[k], 4); } mk_log("INJ FLOW | unitsea words +0x80: %d %d %d %d %d %d %d %d %d %d %d %d", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]); }
            mk_log("INJ FLOW | unitsea: unit %llx key %llx prov %d bound %d | transfer %llx target %d origin %d inv %d pathn %d unitpath %d", (unsigned long long)u, (unsigned long long)key, pid_of(rdq(u + 0x1f0)), (int)bound, (unsigned long long)tr, tgt, org, inv, np, pc); }
        mk_log("INJ FLOW | unitsea: %d division(s) in a transfer", n); return; }
    if (!strcmp(cmd, "perflog")) { auto v = (volatile int *)dlsym(h, "mk_amph_perf_log"); if (v) *v = arg; mk_log("INJ FLOW | perf log %d", arg); return; }
    if (!strcmp(cmd, "pickclick")) { auto fn = (void (*)(int))dlsym(h, "mk_amph_test_pickclick"); auto vl = (volatile int *)dlsym(h, "mk_amph_lab_L"); if (fn) fn(arg > 0 ? arg : (vl ? *vl : 0)); return; }
    if (!strcmp(cmd, "pickdump")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_pickdump"); if (fn) fn(); return; }
    if (!strcmp(cmd, "seaprobe")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_seaprobe"); if (fn) fn(); return; }
    if (!strcmp(cmd, "tfpos")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_tfpos"); if (fn) fn(); return; }
    if (!strcmp(cmd, "desdump")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_desdump"); if (fn) fn(); return; }
    if (!strcmp(cmd, "destips")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_destips"); if (fn) fn(); return; }
    if (!strcmp(cmd, "unitroles")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_unitroles"); if (fn) fn(); return; }
    if (!strcmp(cmd, "meuroles")) { auto fn = (void (*)(const char *))dlsym(h, "mk_amph_test_meuroles"); if (fn) fn(arg == 1 ? "USA" : "DEFAULT"); return; }
    if (!strcmp(cmd, "meuform")) { auto fn = (void (*)(const char *))dlsym(h, "mk_amph_test_meuform"); if (fn) fn(arg == 1 ? "USA" : "DEFAULT"); return; }
    if (!strcmp(cmd, "meureload")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_meureload"); if (fn) fn(); return; }
    if (!strcmp(cmd, "badgelist")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_badgelist"); if (fn) fn(); return; }
    if (!strcmp(cmd, "badgeclick")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_badgeclick"); if (fn) fn(); return; }
    if (!strcmp(cmd, "meulist")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_meulist"); if (fn) fn(); return; }
    if (!strcmp(cmd, "meudetach")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_meudetach"); if (fn) fn(); return; }
    if (!strcmp(cmd, "meudisband")) { auto fn = (void (*)(int))dlsym(h, "mk_amph_test_meudisband"); if (fn) fn(arg); return; }
    if (!strcmp(cmd, "desrefresh")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_desrefresh"); if (fn) fn(); return; }
    if (!strcmp(cmd, "desrole") || !strcmp(cmd, "dessec")) { auto fn = (void (*)(int, int))dlsym(h, "mk_amph_test_desrole"); if (fn) fn(arg, !strcmp(cmd, "desrole") ? 1 : 2); return; }
    if (!strcmp(cmd, "meueval")) { auto fn = (void (*)())dlsym(h, "mk_amph_test_meueval"); if (fn) fn(); return; }
    if (!strcmp(cmd, "force")) { auto v = (volatile int *)dlsym(h, "mk_amph_force_hostile"); if (v) *v = arg; mk_log("INJ FLOW | force hostile = %d", arg); return; }
    if (!strcmp(cmd, "landprep")) { auto v = (volatile int *)dlsym(h, "mk_amph_land_prep"); if (v) *v = arg; mk_log("INJ FLOW | land prep = %d", arg); return; }
    if (!strcmp(cmd, "tfsea")) { auto vs = (volatile int *)dlsym(h, "mk_amph_lab_S"); arg = vs ? *vs : 0; }
    if (!strcmp(cmd, "landlab")) { auto vl = (volatile int *)dlsym(h, "mk_amph_lab_L"); int L = vl ? *vl : 0; ((void (*)(int, char *, int))dlsym(h, "mk_amph_do_land"))(L, buf, sizeof buf); say(buf); return; }
    if (!strcmp(cmd, "tf") || !strcmp(cmd, "tfsea")) { uint64_t tf = 0; auto tbl = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tn = (volatile int *)dlsym(h, "mk_amph_bound_n"); if (*tn > 0) tf = tbl[0][2];
        else { auto ships = scan_word(0x10351a380ULL + sl, 20000); for (uint64_t s : ships) if (mag::ship_name(s).find("Bonhomme Richard") != std::string::npos) { tf = rdq(s + 0x6f0); break; } }
        typedef void (*ctor_t)(void *, uint64_t, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *); alignas(16) uint8_t c[0x80]; memset(c, 0, sizeof c);
        ((ctor_t)(uintptr_t)(0x10087a320ULL + sl))(c, tf, arg, 0, 0); char v = ((valid_t)(uintptr_t)(0x10087b520ULL + sl))(c, 0); mk_log("INJ FLOW | tf %llx -> %d IsValid=%d", (unsigned long long)tf, arg, (int)v); if (v) ((exec_t)(uintptr_t)(0x10087a8d0ULL + sl))(c); return; }
    mk_log("INJ FLOW unknown command");
}
