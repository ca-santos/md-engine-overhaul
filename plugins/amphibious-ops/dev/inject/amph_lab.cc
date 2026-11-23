// Embarkation lab (WRITES to the game; test copy only). One snippet, commands read from /private/tmp/nf_lab_cmd (first line):
//   embark            pick the fleet of 'Bonhomme Richard', embark 3 divisions standing in its province + 1 control division, bind them to the fleet (plugin amphibious-ops)
//   watch             print fleet/unit/control provinces, transfer pointers, path counts, plugin counters and raw-word diffs of a bound unit and the control unit vs the baseline
//   movetf <prov>     build the engine's CNavalMoveCommand for the fleet (FUN_10087a320) to province <prov>, IsValid, then Execute
//   unbind            clear the plugin's bound table (the engine takes the transfers over again)
//   goto <prov>       call the console handler goto_province (camera)
//   stats             plugin counters
// Output lines start with "INJ LAB". State file: /private/tmp/nf_lab_state.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <dlfcn.h>
#include <unistd.h>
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
static int pid_of(uint64_t prov) { int id = -1; if (mag::ptr_like(prov)) mag::rd(prov + 0x9c, &id, 4); return id; }
static uint64_t rdq(uint64_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
struct State { uint64_t fleet = 0; std::vector<uint64_t> bound, trs; uint64_t control = 0; };
static State load_state() { State s; FILE *f = fopen("/private/tmp/nf_lab_state", "r"); if (!f) return s; char t; unsigned long long a, b;
    while (fscanf(f, " %c %llx %llx", &t, &a, &b) >= 2) { if (t == 'F') s.fleet = a; else if (t == 'B') { s.bound.push_back(a); s.trs.push_back(b); } else if (t == 'C') s.control = a; } fclose(f); return s; }
static void stats_line(const char *tag, uint64_t u) { int64_t org = 0, str = 0, exp = 0, sr = 0, ms = 0; mag::rd(u + 0x420, &org, 8); mag::rd(u + 0x418, &str, 8); mag::rd(u + 0x428, &exp, 8); mag::rd(u + 0x600, &sr, 8); mag::rd(u + 0x5f0, &ms, 8);
    mk_log("INJ LAB   %s stats: org %.3f str %.3f exp %.3f supply_ratio %.3f max_supply %.3f", tag, org / 1e5, str / 1e5, exp / 1e5, sr / 1e5, ms / 1e5); }
static void snap_path(uint64_t u, char *p, size_t n) { snprintf(p, n, "/private/tmp/nf_lab_base_%llx.bin", (unsigned long long)u); }
static void diff_unit(const char *tag, uint64_t u) {
    static const int N = 0x600; uint8_t cur[N]; if (!mag::rd(u, cur, N)) { mk_log("INJ LAB %s diff: unreadable", tag); return; }
    char path[128]; snap_path(u, path, sizeof path); FILE *f = fopen(path, "rb");
    if (!f) { f = fopen(path, "wb"); if (f) { fwrite(cur, 1, N, f); fclose(f); } mk_log("INJ LAB %s baseline saved", tag); return; }
    uint8_t base[N]; size_t got = fread(base, 1, N, f); fclose(f); if (got != (size_t)N) return;
    char line[900] = ""; int shown = 0; for (int o = 0; o < N && shown < 24; o += 8) { uint64_t a, b; memcpy(&a, base + o, 8); memcpy(&b, cur + o, 8); if (a != b) { char t[48]; snprintf(t, sizeof t, " +%x:%llx>%llx", o, (unsigned long long)a, (unsigned long long)b); strcat(line, t); shown++; } }
    mk_log("INJ LAB %s diff(%d):%s", tag, shown, line);
}
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide; char cmd[64] = ""; int arg = 0; FILE *cf = fopen("/private/tmp/nf_lab_cmd", "r"); if (!cf || fscanf(cf, "%63s %d", cmd, &arg) < 1) { mk_log("INJ LAB no command"); return; } fclose(cf);
    typedef void (*bind_t)(uint64_t, uint64_t, uint64_t); typedef void (*unb_t)();
    void *h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features-amphibious/build/game/modkit/plugins/amphibious-ops/amphibious_ops.dylib", RTLD_NOLOAD | RTLD_NOW); if (!h) h = RTLD_DEFAULT;
    auto bindf = (bind_t)dlsym(h, "mk_amph_bind"); auto unbf = (unb_t)dlsym(h, "mk_amph_unbind_all"); auto stat = (volatile uint64_t *)dlsym(h, "mk_amph_stat");
    auto blockmode = (volatile int *)dlsym(h, "mk_amph_block_mode"); auto cmdlog = (uint32_t (*)[3])dlsym(h, "mk_amph_cmdlog"); auto cmdn = (volatile unsigned *)dlsym(h, "mk_amph_cmdlog_n");
    auto table = (uint64_t (*)[8])dlsym(h, "mk_amph_bound"); auto tablen = (volatile int *)dlsym(h, "mk_amph_bound_n"); typedef int (*dis_t)(uint64_t, int); auto disf = (dis_t)dlsym(h, "mk_amph_disembark");
    mk_log("INJ LAB command '%s' %d (plugin symbols: bind %p unbind %p stat %p)", cmd, arg, (void *)bindf, (void *)unbf, (void *)stat);
    if (!strcmp(cmd, "stats")) { if (stat) mk_log("INJ LAB stats ticks %llu skipped %llu relocations %llu failures %llu", (unsigned long long)stat[0], (unsigned long long)stat[1], (unsigned long long)stat[2], (unsigned long long)stat[3]); return; }
    if (!strcmp(cmd, "table")) { int n = tablen ? *tablen : -1; mk_log("INJ LAB plugin table: %d bound", n);
        for (int i = 0; i < n && i < 32 && table; i++) { uint64_t u = table[i][1], fl = table[i][2]; int64_t org = 0; mag::rd(u + 0x420, &org, 8); mk_log("INJ LAB   [%d] unit %llx province %d transfer %llx | fleet %llx province %d | org %.3f hold %.3f", i, (unsigned long long)u, pid_of(rdq(u + 0x1f0)), (unsigned long long)rdq(u + 0x2f0), (unsigned long long)fl, pid_of(rdq(fl + 0x1f0)), org / 1e5, (int64_t)table[i][3] / 1e5); }
        if (stat) mk_log("INJ LAB stats ticks %llu skipped %llu relocations %llu failures %llu org-restored %llu rebound %llu landings %llu", (unsigned long long)stat[0], (unsigned long long)stat[1], (unsigned long long)stat[2], (unsigned long long)stat[3], (unsigned long long)stat[4], (unsigned long long)stat[5], (unsigned long long)stat[6]); return; }
    if (!strcmp(cmd, "tf_bound")) {   // send the fleet of the first bound unit (from the plugin table, valid after a reload) to province arg
        if (!tablen || *tablen < 1 || !table) { mk_log("INJ LAB tf_bound: nothing bound"); return; } typedef void (*ctor_t)(void *, uint64_t, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *);
        alignas(16) uint8_t c[0x80]; memset(c, 0, sizeof c); ((ctor_t)(uintptr_t)(0x10087a320ULL + sl))(c, table[0][2], arg, 0, 0); char v = ((valid_t)(uintptr_t)(0x10087b520ULL + sl))(c, 0); mk_log("INJ LAB tf_bound IsValid=%d fleet %llx -> %d", (int)v, (unsigned long long)table[0][2], arg); if (v) ((exec_t)(uintptr_t)(0x10087a8d0ULL + sl))(c); return; }
    if (!strcmp(cmd, "dis_beach") || !strcmp(cmd, "dis_port")) {
        State st2 = load_state(); if ((size_t)arg >= st2.bound.size() || !disf) { mk_log("INJ LAB disembark: bad index or no plugin"); return; } uint64_t u = st2.bound[arg]; int64_t before = 0, after = 0; mag::rd(u + 0x420, &before, 8);
        int r = disf(u, !strcmp(cmd, "dis_beach")); mag::rd(u + 0x420, &after, 8); mk_log("INJ LAB %s unit %llx: unbound=%d org %.3f -> %.3f (factor %d%%)", cmd, (unsigned long long)u, r, before / 1e5, after / 1e5, 50); return; }
    if (!strcmp(cmd, "block")) { if (blockmode) *blockmode = arg; mk_log("INJ LAB block mode = %d", arg); return; }
    if (!strcmp(cmd, "cmdlog")) { unsigned n = cmdn ? *cmdn : 0; mk_log("INJ LAB command log: %u entries touching bound units", n); for (unsigned i = 0; i < n && i < 40 && cmdlog; i++) mk_log("INJ LAB   token %#x vtable-low %#x flags %u", cmdlog[i][0], cmdlog[i][1], cmdlog[i][2]); return; }
    if (!strcmp(cmd, "unbind")) { if (unbf) unbf(); mk_log("INJ LAB unbound all"); return; }
    if (!strcmp(cmd, "goto")) {   // same virtual call as ConsoleCmd_goto_province (0x100162820): camera controller global 0x10372be80, vfn +0x1d8(controller, provinceId)
        uint64_t gp = rdq(0x10372be80ULL + sl); uint64_t vt = rdq(gp); uint64_t fn = rdq(vt + 0x1d8); uint64_t gs = rdq(0x10372bf00ULL + sl); int pcount = 0; mag::rd(gs + 0x284, &pcount, 4);
        if (!mag::ptr_like(gp) || !mag::ptr_like(fn) || arg <= 0 || arg >= pcount) { mk_log("INJ LAB goto %d refused (controller %llx fn %llx provinces %d)", arg, (unsigned long long)gp, (unsigned long long)fn, pcount); return; }
        ((void (*)(uint64_t, int))(uintptr_t)fn)(gp, arg); mk_log("INJ LAB goto %d done", arg); return; }
    State st = load_state();
    if (!strcmp(cmd, "embark")) {
        auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t fleet = 0;
        for (uint64_t s : ships) { if (mag::ship_name(s).find("Bonhomme Richard") == std::string::npos) continue; fleet = rdq(s + 0x6f0); break; }
        if (!mag::ptr_like(fleet)) { mk_log("INJ LAB fleet not found"); return; }
        uint64_t fprov = rdq(fleet + 0x1f0); int fid = pid_of(fprov); mk_log("INJ LAB fleet %llx province %d", (unsigned long long)fleet, fid);
        auto units = scan_word(0x1034ace60ULL + sl, 100000); std::vector<uint64_t> pick; uint64_t ctl = 0;
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); if (type != 0 || owner != 133 || rdq(u + 0x1f0) != fprov || rdq(u + 0x2f0) != 0) continue; if (pick.size() < 3) pick.push_back(u); else if (!ctl) ctl = u; }
        mk_log("INJ LAB candidates in province %d: embark %zu, control %llx", fid, pick.size(), (unsigned long long)ctl);
        typedef void (*ctor_t)(void *, uint64_t, int, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *); typedef void (*reset_t)(uint64_t, uint64_t);
        int dest = 865; FILE *sf = fopen("/private/tmp/nf_lab_state", "w"); fprintf(sf, "F %llx 0\n", (unsigned long long)fleet); if (ctl) fprintf(sf, "C %llx 0\n", (unsigned long long)ctl);
        for (uint64_t u : pick) { alignas(16) uint8_t c[0x60]; memset(c, 0, sizeof c); ((ctor_t)(uintptr_t)(0x100b3adc0ULL + sl))(c, u, fid, dest, 0, 0);
            char v = ((valid_t)(uintptr_t)(0x100b3ae20ULL + sl))(c, 0); if (!v) { mk_log("INJ LAB transport IsValid=0 for %llx", (unsigned long long)u); continue; }
            ((exec_t)(uintptr_t)(0x100b3add0ULL + sl))(c); uint64_t tr = rdq(u + 0x2f0); mk_log("INJ LAB unit %llx embarked: transfer %llx", (unsigned long long)u, (unsigned long long)tr);
            if (mag::ptr_like(tr) && bindf) { bindf(tr, u, fleet); ((reset_t)(uintptr_t)(0x101923df0ULL + sl))(u, rdq(u + 0x1f0)); mk_log("INJ LAB bound %llx to fleet, path reset", (unsigned long long)u); fprintf(sf, "B %llx %llx\n", (unsigned long long)u, (unsigned long long)tr); } }
        fclose(sf); return;
    }
    if (!strcmp(cmd, "orgtest")) {   // does the engine's transport command itself lower organisation? read it before/after Execute in the same call, with and without the path reset
        auto ships = scan_word(0x10351a380ULL + sl, 20000); uint64_t fleet = 0; for (uint64_t sh : ships) { if (mag::ship_name(sh).find("Bonhomme Richard") == std::string::npos) continue; fleet = rdq(sh + 0x6f0); break; }
        uint64_t fprov = rdq(fleet + 0x1f0); int fid = pid_of(fprov); auto units = scan_word(0x1034ace60ULL + sl, 100000); std::vector<uint64_t> pick;
        for (uint64_t u : units) { int type = -1, owner = -1; mag::rd(u + 8, &type, 4); mag::rd(u + 0x1e0, &owner, 4); if (type == 0 && owner == 133 && rdq(u + 0x1f0) == fprov && rdq(u + 0x2f0) == 0 && pick.size() < 2) pick.push_back(u); }
        typedef void (*ctor_t)(void *, uint64_t, int, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *); typedef void (*reset_t)(uint64_t, uint64_t);
        for (size_t i = 0; i < pick.size(); i++) { uint64_t u = pick[i]; stats_line("before", u); alignas(16) uint8_t c[0x60]; memset(c, 0, sizeof c); ((ctor_t)(uintptr_t)(0x100b3adc0ULL + sl))(c, u, fid, 865, 0, 0);
            if (!((valid_t)(uintptr_t)(0x100b3ae20ULL + sl))(c, 0)) { mk_log("INJ LAB orgtest IsValid=0"); continue; }
            ((exec_t)(uintptr_t)(0x100b3add0ULL + sl))(c); stats_line("after Execute", u);
            if (i == 1) { ((reset_t)(uintptr_t)(0x101923df0ULL + sl))(u, rdq(u + 0x1f0)); stats_line("after path reset", u); } mk_log("INJ LAB orgtest unit %llx variant %s done (transfer %llx)", (unsigned long long)u, i ? "execute+reset" : "execute only", (unsigned long long)rdq(u + 0x2f0)); }
        return;
    }
    if (!strcmp(cmd, "submit_test")) {   // submit a CTransportUnitCommand through the engine funnel FUN_10284d480 for (arg=1) the first bound unit and (arg=0) the control unit
        uint64_t u = arg ? (st.bound.empty() ? 0 : st.bound[0]) : st.control; if (!u) { mk_log("INJ LAB submit_test: no unit"); return; }
        uint64_t gobj = rdq(0x10372be88ULL + sl), vt = rdq(gobj); uint64_t getif = rdq(vt + 0x90); if (!mag::ptr_like(getif)) { mk_log("INJ LAB no command interface"); return; }
        uint64_t iface = ((uint64_t (*)(uint64_t))(uintptr_t)getif)(gobj); mk_log("INJ LAB command interface %llx", (unsigned long long)iface);
        void *c = malloc(0x60); memset(c, 0, 0x60); typedef void (*ctor_t)(void *, uint64_t, int, int, uint8_t, uint8_t);
        ((ctor_t)(uintptr_t)(0x100b3adc0ULL + sl))(c, u, pid_of(rdq(u + 0x1f0)), 865, 0, 0);
        uint64_t r = ((uint64_t (*)(uint64_t, void *, int))(uintptr_t)(0x10284d480ULL + sl))(iface, c, 0); mk_log("INJ LAB submit_test (%s unit %llx): funnel returned %llu; unit transfer now %llx", arg ? "BOUND" : "control", (unsigned long long)u, (unsigned long long)r, (unsigned long long)rdq(u + 0x2f0)); return;
    }
    if (!strcmp(cmd, "watch")) {
        uint64_t fp = rdq(st.fleet + 0x1f0); mk_log("INJ LAB fleet province %d", pid_of(fp));
        for (size_t i = 0; i < st.bound.size(); i++) { uint64_t u = st.bound[i]; int pc = -1; mag::rd(u + 0x20c, &pc, 4); mk_log("INJ LAB bound %zu unit %llx province %d transfer %llx (saved %llx) pathcount %d", i, (unsigned long long)u, pid_of(rdq(u + 0x1f0)), (unsigned long long)rdq(u + 0x2f0), (unsigned long long)st.trs[i], pc); stats_line("bound", u); }
        if (st.control) { int pc = -1; mag::rd(st.control + 0x20c, &pc, 4); mk_log("INJ LAB control %llx province %d transfer %llx pathcount %d", (unsigned long long)st.control, pid_of(rdq(st.control + 0x1f0)), (unsigned long long)rdq(st.control + 0x2f0), pc); stats_line("control", st.control); }
        if (stat) mk_log("INJ LAB stats ticks %llu skipped %llu relocations %llu failures %llu", (unsigned long long)stat[0], (unsigned long long)stat[1], (unsigned long long)stat[2], (unsigned long long)stat[3]);
        if (!st.bound.empty()) diff_unit("bound0", st.bound[0]); if (st.control) diff_unit("control", st.control); return;
    }
    if (!strcmp(cmd, "movetf")) {
        typedef void (*ctor_t)(void *, uint64_t, int, uint8_t, uint8_t); typedef char (*valid_t)(void *, int); typedef void (*exec_t)(void *);
        alignas(16) uint8_t c[0x80]; memset(c, 0, sizeof c); ((ctor_t)(uintptr_t)(0x10087a320ULL + sl))(c, st.fleet, arg, 0, 0);
        char v = ((valid_t)(uintptr_t)(0x10087b520ULL + sl))(c, 0); mk_log("INJ LAB CNavalMoveCommand IsValid=%d (fleet %llx -> province %d)", (int)v, (unsigned long long)st.fleet, arg);
        if (v) { ((exec_t)(uintptr_t)(0x10087a8d0ULL + sl))(c); mk_log("INJ LAB CNavalMoveCommand Execute done"); } return;
    }
    mk_log("INJ LAB unknown command");
}
