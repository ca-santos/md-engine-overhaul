// Mount probe (manual, switch NF_SL_MOUNT=1, folder NF_SL_MOUNT_DIR). Called once after the playset read returns
// (from the sl_enabled_load observer, after the original). Calls the game's own mount wrapper FUN_102c7b0e0
// (dir, mountpoint, append) with the add-on folder at "/" and append = 1 (base files win; nothing is overwritten).
// Logs the return value and a disk check of common/units/New_land_units.txt in that folder (not the game lookup).
// Hook-safety: called after the original returned; this probe takes no lock itself; the mount takes the game's
// own recursive mutex inside. Writes no file. Once per run.
#include <cstdio>
#define MK_SL_MOUNT_WRAPPER 0x102c7b0e0ULL   // FUN_102c7b0e0 (dir, mountpoint, append), Ghidra address (unslid)
#define MK_SL_CACHE_CLEAR 0x102c64e20ULL     // FUN_102c64e20: clears the directory cache used by the file walker (unslid)
typedef int (*sl_mount_fn)(const char *dir, const char *mountpoint, int append);
static void sl_mount_probe() {
    static bool done = false;
    if (done) return;
    const char *on = getenv("NF_SL_MOUNT");
    if (!on || strcmp(on, "1") != 0) return;
    done = true;
    const char *dir = getenv("NF_SL_MOUNT_DIR");
    if (!dir || !*dir) { mk_log("SLM mount probe: NF_SL_MOUNT_DIR not set, nothing mounted"); return; }
    std::string root = dir;
    FILE *before = fopen((root + "/common/units/New_land_units.txt").c_str(), "rb");
    mk_log("SLM disk check before mount: %s/common/units/New_land_units.txt %s", root.c_str(), before ? "present" : "missing");
    if (before) fclose(before);
    uintptr_t slide = mk_slide();
    sl_mount_fn mount = (sl_mount_fn)(MK_SL_MOUNT_WRAPPER + slide);
    int ret = mount(root.c_str(), "/", 1);
    mk_log("SLM mount \"%s\" at \"/\" append=1 -> return %d (slide 0x%llx)", root.c_str(), ret, (unsigned long long)slide);
    // The walker caches directory listings (FUN_102c67040 -> FUN_102c64e20 clears them). Clear after the mount so the
    // next listing of common/* includes the add-on. No lock is held here.
    typedef void (*sl_clear_fn)(void);
    sl_clear_fn clear = (sl_clear_fn)(MK_SL_CACHE_CLEAR + slide);
    clear();
    mk_log("SLM directory cache cleared after the mount (FUN_102c64e20)");
}
