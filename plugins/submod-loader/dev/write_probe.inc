// Write probe (manual, switch NF_SL_WRITE=1, scratch folder NF_SL_SCRATCH). In memory only: after the playset read
// calls the game's own add-mod function (mkhook_orig_sl_mod_add = 10266a560) once with a .mod file outside the
// user folder, then logs the mod list before and after. Writes no file. Once per run.
// Hook-safety: the call happens after the original playset read returned (no lock held, not re-entrant).
// The argument is a std::string* (libc++ layout, same as the game); the callee must only read it.
static void sl_write_probe(uintptr_t self) {
    static bool done = false;
    if (done) return;
    const char *on = getenv("NF_SL_WRITE");
    const char *dir = getenv("NF_SL_SCRATCH");
    if (!on || strcmp(on, "1") != 0 || !dir || !*dir) return;
    done = true;
    std::string path = std::string(dir) + "/addon_probe.mod";
    mk_log("SLW write probe: add \"%s\" (this=0x%llx)", path.c_str(), (unsigned long long)self);
    sl_dump_nodes(self, "write probe (before add)");
    mkhook_orig_sl_mod_add(self, (uintptr_t)&path);
    sl_dump_nodes(self, "write probe (after add)");
}
