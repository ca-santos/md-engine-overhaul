// libmodkit (hoi4-new-features loader): runs INSIDE the patched process. It implements no feature.
// Differences from re-lab/modkit/src/loader.c (see docs/architecture.md): plugins are loaded from plugin directories listed in plugins.runtime and only when
// their activation rule holds (always / required mods enabled in the playset / forced by local config or NF_ACTIVATE); an inactive plugin is not loaded at all, so its
// hook slots keep the trampoline (= the game's original behaviour). The core mods (mods/*.dylib, e.g. mk_core) are always loaded. Messages are in English.
// ---- original header (Portuguese) ----
// libmodkit: carregador que roda DENTRO do processo patchado. NAO implementa nenhuma feature.
//
// No carregamento (construtor, antes dos inicializadores do executavel principal):
//   1. confere que o executavel em execucao e o que o manifesto descreve (UUID); se nao, ABORTA (nunca corrompe em silencio);
//   2. para cada hook do manifesto monta um TRAMPOLIM (bytes originais da entrada + jmp de volta), em memoria anonima;
//   3. carrega os mods (mods/*.dylib) e procura neles `mkhook_<nome>` (substituta) e `mkhook_orig_<nome>` (ponteiro p/ original);
//   4. preenche cada slot da tabela: substituta do mod, ou o trampolim (= comportamento original) se nenhum mod a define.
// Sem mods e sem hooks, so grava uma linha no log.
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdbool.h>
#include <dlfcn.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include "../include/modkit.h"
#include "nf_playset.h"

#define MK_MAX_HOOKS 256
#define MK_MAX_STOLEN 32

typedef struct {
    char name[64];
    uintptr_t addr;          // endereco da funcao SEM slide
    int slot;
    uint8_t stolen[MK_MAX_STOLEN];
    int nstolen;
    char spec[1024];         // plano de relocacao (vazio = copia simples); formato em tools/patch.py:spec_string
    void *tramp;
} mk_hook;

static FILE *g_log;
static mk_hook g_hooks[MK_MAX_HOOKS];
static int g_nhooks, g_slot_count;
static char g_uuid[40];
static uintptr_t g_slot_base;
static intptr_t g_slide;
static char g_self_dir[1024];

void mk_log(const char *fmt, ...) {
    if (!g_log) return;
    va_list ap; va_start(ap, fmt);
    time_t t = time(NULL); struct tm tmv; localtime_r(&t, &tmv);
    fprintf(g_log, "[%02d:%02d:%02d] ", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    vfprintf(g_log, fmt, ap);
    fputc('\n', g_log); fflush(g_log);
    va_end(ap);
}

uintptr_t mk_slide(void) { return (uintptr_t)g_slide; }

// ---- command registry for mods (API: mk_register_command). Mods call it from a constructor; the `mk_core` mod's hook on the
// game's command-table initialiser consumes the list. It lives here because libmodkit is always loaded before any mod.
#define MK_MAX_CMDS 64
static struct { char *name, *help, *tmpl; void *handler; } g_cmds[MK_MAX_CMDS];
static int g_ncmds;
int mk_register_command(const char *name, const char *help, const char *template_cmd, void *handler) {
    if (!name || !*name || !handler || g_ncmds >= MK_MAX_CMDS) return -1;
    for (int i = 0; i < g_ncmds; i++) if (!strcasecmp(g_cmds[i].name, name)) { mk_log("AVISO: comando `%s` ja registrado; ignorado", name); return -1; }
    g_cmds[g_ncmds].name = strdup(name); g_cmds[g_ncmds].help = strdup(help ? help : "");
    g_cmds[g_ncmds].tmpl = strdup(template_cmd && *template_cmd ? template_cmd : "test"); g_cmds[g_ncmds].handler = handler;
    return g_ncmds++;
}
int mk_command_count(void) { return g_ncmds; }
int mk_command_at(int i, const char **name, const char **help, const char **template_cmd, void **handler) {
    if (i < 0 || i >= g_ncmds) return -1;
    *name = g_cmds[i].name; *help = g_cmds[i].help; *template_cmd = g_cmds[i].tmpl; *handler = g_cmds[i].handler; return 0;
}

static void mk_fatal(const char *msg) {
    mk_log("FATAL: %s", msg);
    fprintf(stderr, "[modkit] FATAL: %s (ver o log)\n", msg);
    abort();
}

static void open_log(void) {
    const char *p = getenv("MODKIT_LOG");
    char def[1100];
    if (!p) { snprintf(def, sizeof def, "%s/modkit.log", g_self_dir); p = def; }
    g_log = fopen(p, "a");
}

static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static int parse_manifest(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#' || !line[0]) continue;
        char *tok[7] = {0}; int n = 0;
        for (char *s = strtok(line, "\t"); s && n < 7; s = strtok(NULL, "\t")) tok[n++] = s;
        if (n < 2) continue;
        if (!strcmp(tok[0], "exe_uuid")) snprintf(g_uuid, sizeof g_uuid, "%s", tok[1]);
        else if (!strcmp(tok[0], "slot_base")) g_slot_base = (uintptr_t)strtoull(tok[1], NULL, 16);
        else if (!strcmp(tok[0], "slot_count")) g_slot_count = atoi(tok[1]);
        else if (!strcmp(tok[0], "hook") && n >= 5 && g_nhooks < MK_MAX_HOOKS) {
            mk_hook *h = &g_hooks[g_nhooks++];
            snprintf(h->name, sizeof h->name, "%s", tok[1]);
            h->addr = (uintptr_t)strtoull(tok[2], NULL, 16);
            h->slot = atoi(tok[3]);
            size_t L = strlen(tok[4]) / 2;
            if (L > MK_MAX_STOLEN || L < 6) { fclose(f); return -2; }
            for (size_t i = 0; i < L; i++) h->stolen[i] = (uint8_t)(hexval(tok[4][2 * i]) * 16 + hexval(tok[4][2 * i + 1]));
            h->nstolen = (int)L;
            if (n >= 6) snprintf(h->spec, sizeof h->spec, "%s", tok[5]);
        }
    }
    fclose(f);
    return 0;
}

// executavel principal em execucao: slide e UUID
static int find_main_image(char out_uuid[33]) {
    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        const struct mach_header_64 *mh = (const struct mach_header_64 *)_dyld_get_image_header(i);
        if (!mh || mh->magic != MH_MAGIC_64 || mh->filetype != MH_EXECUTE) continue;
        g_slide = _dyld_get_image_vmaddr_slide(i);
        const uint8_t *p = (const uint8_t *)(mh + 1);
        for (uint32_t c = 0; c < mh->ncmds; c++) {
            const struct load_command *lc = (const struct load_command *)p;
            if (lc->cmd == LC_UUID) {
                const uint8_t *u = ((const struct uuid_command *)lc)->uuid;
                for (int k = 0; k < 16; k++) sprintf(out_uuid + 2 * k, "%02x", u[k]);
                return 0;
            }
            p += lc->cmdsize;
        }
    }
    return -1;
}

static void *alloc_exec(size_t n) {
    void *m = mmap(NULL, n, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (m != MAP_FAILED) return m;
    m = mmap(NULL, n, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    return m == MAP_FAILED ? NULL : m;
}

// Emite jmp absoluto: FF 25 00000000 <abs64> (14 bytes)
static uint8_t *emit_jmp_abs(uint8_t *p, uint64_t target) {
    p[0] = 0xFF; p[1] = 0x25; p[2] = p[3] = p[4] = p[5] = 0;
    memcpy(p + 6, &target, 8);
    return p + 14;
}

// Monta o trampolim do hook h em t: reproduz as instrucoes roubadas (relocando o que for relativo) e volta ao original.
// Devolve o numero de bytes usados ou -1 em erro.
static int emit_trampoline(mk_hook *h, uint8_t *t, size_t cap) {
    uint8_t *w = t;
    const uint8_t *src = h->stolen;
    uint64_t addr = h->addr + (uint64_t)g_slide;
    int terminal = 0;
    if (!h->spec[0]) {
        memcpy(w, src, (size_t)h->nstolen); w += h->nstolen;
    } else {
        char buf[1024]; snprintf(buf, sizeof buf, "%s", h->spec);
        char *semi = strchr(buf, ';');
        if (semi) { terminal = (semi[1] == 'T'); *semi = 0; }
        for (char *it = strtok(buf, ","); it; it = strtok(NULL, ",")) {
            char kind = it[0]; char *rest = it + 1;
            int len = (int)strtol(rest, &rest, 10);
            if (len <= 0 || (src - h->stolen) + len > h->nstolen || (size_t)(w - t) + 40 + (size_t)len > cap) return -1;
            if (kind == 'P') {
                memcpy(w, src, (size_t)len); w += len;
            } else if (kind == 'R') {
                int dispoff = (int)strtol(rest + 1, &rest, 10);
                uint64_t target = strtoull(rest + 1, NULL, 16) + (uint64_t)g_slide;
                memcpy(w, src, (size_t)len);
                int64_t nd = (int64_t)target - (int64_t)((uint64_t)(uintptr_t)w + (uint64_t)len);
                if (nd < INT32_MIN || nd > INT32_MAX) { mk_log("ERRO: operando RIP-relativo fora do alcance de rel32 (trampolim longe do executavel)"); return -1; }
                int32_t d32 = (int32_t)nd; memcpy(w + dispoff, &d32, 4);
                w += len;
            } else {                                    // J, C, K: alvo absoluto
                uint64_t target = strtoull(rest + 1, NULL, 16) + (uint64_t)g_slide;
                if (kind == 'J') {
                    w = emit_jmp_abs(w, target);
                } else if (kind == 'C') {
                    int cc = (src[0] == 0x0F) ? (src[1] & 0x0F) : (src[0] & 0x0F);
                    *w++ = (uint8_t)(0x70 | (cc ^ 1)); *w++ = 14;   // condicao invertida pula o jmp absoluto
                    w = emit_jmp_abs(w, target);
                } else if (kind == 'K') {
                    w[0] = 0xFF; w[1] = 0x15; w[2] = 2; w[3] = w[4] = w[5] = 0;   // call [rip+2]
                    w[6] = 0xEB; w[7] = 8;                                        // ao voltar, salta o alvo de 8 bytes
                    memcpy(w + 8, &target, 8); w += 16;
                } else return -1;
            }
            src += len;
        }
        if (src - h->stolen != h->nstolen) return -1;
    }
    if (!terminal) w = emit_jmp_abs(w, addr + (uint64_t)h->nstolen);
    return (int)(w - t);
}

static int build_trampolines(void) {
    if (g_nhooks == 0) return 0;
    size_t cap = 0;
    for (int i = 0; i < g_nhooks; i++) cap += 64 + (size_t)g_hooks[i].nstolen * 24 + 32;
    cap = (cap + 4095) & ~(size_t)4095;
    // arena perto do executavel (rel32 alcanca os dados do jogo: necessario para relocar operandos RIP-relativos)
    uintptr_t hint = ((g_slot_base + (uintptr_t)g_slide) & ~(uintptr_t)0xFFFFF) + 0x4000000;
    uint8_t *mem = mmap((void *)hint, cap, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (mem == MAP_FAILED) mem = alloc_exec(cap);
    if (!mem) return -1;
    mk_log("arena de trampolins: %p (%zu bytes, dica %p)", (void *)mem, cap, (void *)hint);
    size_t used = 0;
    for (int i = 0; i < g_nhooks; i++) {
        mk_hook *h = &g_hooks[i];
        int n = emit_trampoline(h, mem + used, cap - used);
        if (n < 0) return -2;
        h->tramp = mem + used;
        used += (size_t)n;
        used = (used + 15) & ~(size_t)15;
    }
    return 0;
}

static int has_suffix(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && !strcmp(s + a - b, suf);
}

static int cmpstr(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

// ---- plugin registry (read by the console command mk_status through nf_plugin_at)
#define NF_MAX_PLUGINS 32
static struct { char id[64]; int active; char reason[600]; int ndylibs, nhooks; } g_plugins[NF_MAX_PLUGINS];
static int g_nplugins;
static int nf_plugin_add(const char *id, int active, const char *reason) {
    if (g_nplugins >= NF_MAX_PLUGINS) return -1; int i = g_nplugins++;
    snprintf(g_plugins[i].id, sizeof g_plugins[i].id, "%s", id); g_plugins[i].active = active; snprintf(g_plugins[i].reason, sizeof g_plugins[i].reason, "%s", reason); return i;
}
int nf_plugin_count(void) { return g_nplugins; }
int nf_plugin_at(int i, const char **id, int *active, const char **reason, int *ndylibs, int *nhooks) {
    if (i < 0 || i >= g_nplugins) return -1;
    *id = g_plugins[i].id; *active = g_plugins[i].active; *reason = g_plugins[i].reason; *ndylibs = g_plugins[i].ndylibs; *nhooks = g_plugins[i].nhooks; return 0;
}

// loads every *.dylib of `dir` (sorted) in two phases: (1) dlopen all and run the optional self-test `int nf_selftest(char *msg, size_t cap)` exported by a dylib
// (0 = ok); (2) only if every self-test passed, bind the hooks the dylibs define. A failed self-test leaves all hooks of this directory on the original behaviour.
// Returns 0 when loaded, 1 when a self-test failed (the reason is copied to `fail`).
static int load_dir(const char *dir, const char *tag, void **replacement, int *nhooks_out, int *ndylibs_out, char *fail, size_t failcap) {
    if (nhooks_out) *nhooks_out = 0; if (ndylibs_out) *ndylibs_out = 0; if (fail && failcap) fail[0] = 0;
    DIR *d = opendir(dir);
    if (!d) { mk_log("%s: directory missing (%s), nothing loaded", tag, dir); return 0; }
    char *names[256]; int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < 256) if (has_suffix(e->d_name, ".dylib")) names[n++] = strdup(e->d_name);
    closedir(d);
    qsort(names, (size_t)n, sizeof(char *), cmpstr);
    mk_log("%s: %d dylib(s) in %s", tag, n, dir);
    void *hds[256] = {0}; int failed = 0;
    for (int i = 0; i < n; i++) {
        char path[1300]; snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        hds[i] = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!hds[i]) { mk_log("ERROR loading %s: %s", names[i], dlerror()); continue; }
        if (ndylibs_out) (*ndylibs_out)++;
        int (*st)(char *, size_t) = (int (*)(char *, size_t))dlsym(hds[i], "nf_selftest");
        if (st) {
            char msg[400]; msg[0] = 0; int r = st(msg, sizeof msg);
            const char *pe = getenv("NF_PROD"); int prod = (pe && !strcmp(pe, "1"));
            const char *ft = prod ? NULL : getenv("NF_FAIL_SELFTEST"); if (ft && *ft) { char b[256]; snprintf(b, sizeof b, "%s", ft); for (char *t = strtok(b, ","); t; t = strtok(NULL, ",")) if (strstr(tag, t)) { r = 99; snprintf(msg, sizeof msg, "forced to fail by NF_FAIL_SELFTEST=%s (test)", ft); } }
            if (r) { failed = 1; mk_log("%s: SELF-TEST FAILED in %s: %s", tag, names[i], msg[0] ? msg : "(no message)"); if (fail && failcap && !fail[0]) snprintf(fail, failcap, "%s: %s", names[i], msg); }
            else mk_log("%s: self-test ok in %s", tag, names[i]);
        }
    }
    for (int i = 0; i < n; i++) {
        if (hds[i] && !failed) {
            int used = 0;
            for (int k = 0; k < g_nhooks; k++) {
                char sym[160];
                snprintf(sym, sizeof sym, "mkhook_%s", g_hooks[k].name);
                void *fn = dlsym(hds[i], sym);
                if (!fn) continue;
                if (replacement[k]) { mk_log("WARNING: %s already has a replacement; the one in %s was ignored", g_hooks[k].name, names[i]); continue; }
                replacement[k] = fn; used++;
                snprintf(sym, sizeof sym, "mkhook_orig_%s", g_hooks[k].name);
                void **orig = (void **)dlsym(hds[i], sym);
                if (orig) *orig = g_hooks[k].tramp;
                mk_log("hook %s -> %s/%s", g_hooks[k].name, tag, names[i]);
            }
            if (nhooks_out) *nhooks_out += used;
            mk_log("%s: %s loaded (%d hook(s))", tag, names[i], used);
        }
        free(names[i]);
    }
    return failed;
}

static void load_mods(void **replacement) {   // core mods (always) or, without plugins.runtime, the legacy mods directory
    const char *dir = getenv("MODKIT_MODS");
    char def[1100];
    if (!dir) { snprintf(def, sizeof def, "%s/mods", g_self_dir); dir = def; }
    char fail[400]; int nh = 0, nd = 0; if (load_dir(dir, "core", replacement, &nh, &nd, fail, sizeof fail)) mk_log("core: a self-test failed (%s): core hooks stay original", fail);
}

// ---- plugins: <self>/plugins.runtime, written by `hoi4nf install`. Tab separated lines:
//   plugin <id> <activation: always|requires_mods|manual> <dylib directory> <required mod names separated by '|'>
//   force <id>                      (from local/local.json: plugins to run regardless of the playset)
static void load_plugins(void **replacement) {
    char path[1200]; snprintf(path, sizeof path, "%s/plugins.runtime", g_self_dir);
    FILE *f = fopen(path, "r"); if (!f) { mk_log("plugins: no plugins.runtime, no plugin loaded"); return; }
    const char *ud = getenv("NF_USERDIR"); char defud[1100];
    if (!ud) { const char *home = getenv("HOME"); snprintf(defud, sizeof defud, "%s/Documents/Paradox Interactive/Hearts of Iron IV", home ? home : "."); ud = defud; }
    nf_mod_list mods; int cnt = nf_enabled_mod_names(ud, &mods);
    if (cnt < 0) mk_log("plugins: %s/dlc_load.json not found: no mod is considered enabled", ud); else mk_log("plugins: %d enabled mod(s) in the playset, %d name(s) known", cnt, mods.n);
    const char *pe = getenv("NF_PROD"); int prod = (pe && !strcmp(pe, "1"));
    const char *act = prod ? NULL : getenv("NF_ACTIVATE"), *deact = getenv("NF_DEACTIVATE");
    char forced[64][64]; int nforced = 0; char line[4096];
    if (prod) mk_log("plugins: prod mode (NF_PROD=1; local force_active and dev overrides ignored)");
    else {
        while (fgets(line, sizeof line, f)) { line[strcspn(line, "\r\n")] = 0; if (strncmp(line, "force\t", 6)) continue; if (nforced < 64) snprintf(forced[nforced++], 64, "%s", line + 6); }
        rewind(f);
    }
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0; if (strncmp(line, "plugin\t", 7)) continue;
        char *tok[5] = {0}; int n = 0; char *rest = line;
        for (char *t = strsep(&rest, "\t"); t && n < 5; t = strsep(&rest, "\t")) tok[n++] = t;
        if (n < 4) continue;
        const char *id = tok[1], *activation = tok[2], *dir = tok[3], *reqs = n >= 5 ? tok[4] : "";
        int active = 0; char why[600]; why[0] = 0;
        int isforced = (!prod && nf_in_csv(act, id)); for (int i = 0; i < nforced; i++) if (!strcmp(forced[i], id)) isforced = 1;
        if (nf_in_csv(deact, id)) snprintf(why, sizeof why, "disabled by NF_DEACTIVATE");
        else if (isforced) { active = 1; snprintf(why, sizeof why, "forced (local config or NF_ACTIVATE)"); }
        else if (!strcmp(activation, "always")) { active = 1; snprintf(why, sizeof why, "activation=always"); }
        else if (!strcmp(activation, "requires_mods")) {
            char buf[1024]; snprintf(buf, sizeof buf, "%s", reqs); int missing = 0; char *r2 = buf;
            for (char *m = strsep(&r2, "|"); m; m = strsep(&r2, "|")) { if (!*m) continue; if (!nf_mod_enabled(&mods, m)) { missing = 1; snprintf(why, sizeof why, "required mod not enabled: \"%s\"", m); break; } }
            if (!missing) { active = 1; snprintf(why, sizeof why, "all required mods enabled (%s)", reqs); }
        } else snprintf(why, sizeof why, prod ? "activation=%s (disabled in prod)" : "activation=%s (needs forcing)", activation);
        mk_log("plugin %s: %s (%s)", id, active ? "ACTIVE" : "inactive", why);
        int pi = nf_plugin_add(id, active, why);
        if (active) {
            char tag[100]; snprintf(tag, sizeof tag, "plugin %s", id); char fail[400]; int nh = 0, nd = 0;
            int bad = load_dir(dir, tag, replacement, &nh, &nd, fail, sizeof fail);
            if (pi >= 0) { g_plugins[pi].nhooks = nh; g_plugins[pi].ndylibs = nd; }
            if (bad) { mk_log("plugin %s: DISABLED by a failed self-test (%s); its hooks keep the original behaviour", id, fail); if (pi >= 0) { g_plugins[pi].active = 0; snprintf(g_plugins[pi].reason, sizeof g_plugins[pi].reason, "disabled by a failed self-test: %s", fail); } }
        }
    }
    fclose(f);
}

__attribute__((constructor)) static void mk_init(void) {
    Dl_info info;
    if (dladdr((void *)&mk_init, &info) && info.dli_fname) {
        snprintf(g_self_dir, sizeof g_self_dir, "%s", info.dli_fname);
        char *sl = strrchr(g_self_dir, '/'); if (sl) *sl = 0;
    } else snprintf(g_self_dir, sizeof g_self_dir, ".");
    open_log();
    mk_log("modkit carregado (pid %d)", (int)getpid());

    const char *man = getenv("MODKIT_MANIFEST");
    char defman[1100];
    if (!man) { snprintf(defman, sizeof defman, "%s/modkit.manifest", g_self_dir); man = defman; }
    int pr = parse_manifest(man);
    if (pr == -1) mk_fatal("manifesto nao encontrado");
    if (pr < 0) mk_fatal("manifesto invalido");

    char uuid[33];
    if (find_main_image(uuid)) mk_fatal("nao achei o executavel principal");
    if (strcmp(uuid, g_uuid)) { mk_log("UUID em execucao %s != manifesto %s", uuid, g_uuid); mk_fatal("o manifesto nao corresponde a este executavel"); }
    mk_log("executavel confere (UUID %s, slide 0x%lx); %d hook(s) no manifesto", uuid, (long)g_slide, g_nhooks);

    if (g_nhooks == 0) { mk_log("no hook declared: nothing to install"); void *none[MK_MAX_HOOKS] = {0}; load_mods(none); return; }

    if (build_trampolines()) mk_fatal("nao consegui alocar memoria executavel para os trampolins");
    void *replacement[MK_MAX_HOOKS] = {0};
    load_mods(replacement);
    load_plugins(replacement);

    // a tabela de slots fica em dados; se a pagina estiver somente-leitura (ex.: __DATA_CONST), torna gravavel
    uintptr_t slot_addr = g_slot_base + (uintptr_t)g_slide;
    uintptr_t pg = (uintptr_t)getpagesize();
    uintptr_t lo = slot_addr & ~(pg - 1), hi = (slot_addr + 8 * (uintptr_t)g_slot_count + pg - 1) & ~(pg - 1);
    kern_return_t kr = vm_protect(mach_task_self(), (vm_address_t)lo, hi - lo, 0, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY);
    if (kr != KERN_SUCCESS) mk_log("aviso: vm_protect(slots) devolveu %d; tentando gravar mesmo assim", kr);
    void **slots = (void **)slot_addr;
    for (int k = 0; k < g_nhooks; k++) slots[g_hooks[k].slot] = replacement[k] ? replacement[k] : g_hooks[k].tramp;
    mk_log("instalado: %d hook(s) (%s)", g_nhooks, "ver linhas 'hook' acima");
}
