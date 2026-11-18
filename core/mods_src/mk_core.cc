// mk_core: the single owner of the game's console-command table hook. Mods register commands through mk_register_command()
// (libmodkit, or the MK_COMMAND macro in mk_sdk.h); this mod appends them when the game builds its command table.
// Mechanism (addresses from the original binary; evidence in plans/phase5-notes.md): FUN_100136020 appends the game's command
// groups to the static array at 0x103718bf8 ({records*, capacity @+8, count @+0xc}, 0x168-byte records) BEFORE the registry
// copies it. After the original runs we clone an existing record (copy constructor FUN_10019e770) per registered command, set
// name/help/handler, set rec[0]=1 (skips the developer-only check at 0x102bfe1fb) and insert with FUN_10019dee0.
#include <cstdint>
#include <cstring>
#include <string>
#include <pthread.h>
#include <unistd.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
extern "C" {
#include "modkit.h"
}
static const uintptr_t ARRAY = 0x103718bf8, REC = 0x168;
typedef void (*insert_fn)(void *arr, int idx, const void *src, int cnt);    // FUN_10019dee0
typedef void (*copy_fn)(void *dst, const void *src);                        // FUN_10019e770
typedef void (*dtor_fn)(void *rec);                                         // FUN_102aa9f30
static int g_added = 0;
extern "C" {
MK_ORIG(ext_cmds, void, (void));
MK_HOOK(ext_cmds, void, (void)) {
    mkhook_orig_ext_cmds();
    uintptr_t s = mk_slide();
    uint8_t *arr = (uint8_t *)(ARRAY + s);
    int before = *(int *)(arr + 0xc);
    for (int i = 0, n = mk_command_count(); i < n; i++) {
        const char *name, *help, *tmpl; void *handler;
        if (mk_command_at(i, &name, &help, &tmpl, &handler)) continue;
        uintptr_t base = *(uintptr_t *)arr; int count = *(int *)(arr + 0xc);
        const uint8_t *tr = nullptr;
        for (int k = 0; k < count && !tr; k++) { const std::string *nm = (const std::string *)(base + (uintptr_t)k * REC + 8); if (*nm == tmpl) tr = (const uint8_t *)(base + (uintptr_t)k * REC); }
        if (!tr) { mk_log("core: FAIL: template record `%s` for `%s` not found in %d records", tmpl, name, count); continue; }
        alignas(16) uint8_t rec[REC];
        ((copy_fn)(uintptr_t)(0x10019e770 + s))(rec, tr);
        rec[0] = 1;
        ((std::string *)(rec + 8))->assign(name);
        ((std::string *)(rec + 0x40))->assign(help);
        *(void **)(rec + 0x58) = handler;
        ((insert_fn)(uintptr_t)(0x10019dee0 + s))(arr, *(int *)(arr + 0xc), rec, 1);
        ((dtor_fn)(uintptr_t)(0x102aa9f30 + s))(rec);
        g_added++;
    }
    mk_log("core: appended %d command records (array count %d -> %d)", g_added, before, *(int *)(arr + 0xc));
}
}

// Diagnostic: once the game's registry is populated and stable, look every registered command up with the game's own
// case-insensitive lookup (FUN_102bfdf20) and log whether it is there with our handler. Gives modders a clear yes/no in modkit.log.
static const uintptr_t REGISTRY_PTR = 0x1037f2e28;
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
static void *verify(void *) {
    uintptr_t s = mk_slide();
    for (int i = 0; i < 1200; i++) {
        usleep(500000);
        uintptr_t reg = 0; if (!rd(REGISTRY_PTR + s, &reg, 8) || !reg) continue;
        int c1 = 0, c2 = 0; rd(reg + 0xc, &c1, 4); usleep(1500000); rd(reg + 0xc, &c2, 4);
        if (c2 == 0 || c1 != c2) continue;
        typedef void *(*lookup_fn)(void *, const std::string *);
        lookup_fn find = (lookup_fn)(uintptr_t)(0x102bfdf20 + s);
        int ok = 0, n = mk_command_count();
        for (int k = 0; k < n; k++) {
            const char *name, *help, *tmpl; void *h; if (mk_command_at(k, &name, &help, &tmpl, &h)) continue;
            std::string nm(name); uint8_t *rec = (uint8_t *)find((void *)reg, &nm);
            bool good = rec && *(void **)(rec + 0x58) == h;
            mk_log("core: command `%s` %s in the registry", name, good ? "is registered" : "is MISSING");
            ok += good;
        }
        mk_log("core: %d of %d mod commands registered (registry size %d)", ok, n, c2);
        return nullptr;
    }
    mk_log("core: registry never became ready");
    return nullptr;
}
__attribute__((constructor)) static void start() { pthread_t t; pthread_create(&t, nullptr, verify, nullptr); pthread_detach(t); }
