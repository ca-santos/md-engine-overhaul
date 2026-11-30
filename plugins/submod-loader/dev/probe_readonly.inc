// Read-only probe of the playset / mod list code (docs/submod-loading-research.md, "Read-only probe").
// Observers only: they read memory with rd() and call the original unchanged. Tags SL1..SL5 in modkit.log.
// Layout used (Confirmed by decompilation): this+0x58 enabled_mods vector data (stride 0x18), this+0x64 uint count;
// this+0xa0 mod list tree (leftmost first, sentinel this+0xa8); node+0x70 flag byte (bit0 0 = SSO, size = byte>>1,
// text at +0x71), node+0x78 size and node+0x80 pointer for the heap case.
static bool sl_rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }

// std::string (libc++ layout) at address a: returns the text, capped at 240 bytes
static std::string sl_string(uintptr_t a) {
    uint8_t h[24] = {0};
    if (!sl_rd(a, h, sizeof h)) return "<unreadable>";
    size_t size; const uint8_t *data = nullptr; std::string heap;
    if ((h[0] & 1) == 0) { size = (h[0] >> 1) & 0x7f; data = h + 1; }
    else {
        uint64_t sz = 0, p = 0; sl_rd(a + 8, &sz, 8); sl_rd(a + 0x10, &p, 8);
        size = (size_t)(sz > 240 ? 240 : sz); heap.resize(size);
        if (size && !sl_rd((uintptr_t)p, &heap[0], size)) return "<bad pointer>";
        return heap;
    }
    return std::string((const char *)data, size);
}

// text stored in a mod list node at node+0x70 (same rule as the enabled check code)
static std::string sl_node_text(uintptr_t node) {
    uint8_t flag = 0; if (!sl_rd(node + 0x70, &flag, 1)) return "<unreadable>";
    if ((flag & 1) == 0) { size_t n = (flag >> 1) & 0x7f; std::string s(n, '\0'); if (n) sl_rd(node + 0x71, &s[0], n); return s; }
    uint64_t sz = 0, p = 0; sl_rd(node + 0x78, &sz, 8); sl_rd(node + 0x80, &p, 8);
    if (sz > 240) sz = 240; std::string s(sz, '\0'); if (sz && !sl_rd((uintptr_t)p, &s[0], sz)) return "<bad pointer>"; return s;
}

static void sl_dump_enabled(uintptr_t self, const char *why) {
    uint64_t data = 0; uint32_t count = 0;
    sl_rd(self + 0x58, &data, 8); sl_rd(self + 0x64, &count, 4);
    mk_log("SL3 %s: enabled_mods count=%u data=0x%llx", why, count, (unsigned long long)data);
    for (uint32_t i = 0; i < count && i < 64; i++) {
        uint8_t raw[24] = {0}; sl_rd((uintptr_t)data + i * 0x18, raw, 24);
        mk_log("SL3   [%u] flag=%02x \"%s\"", i, raw[0], sl_string((uintptr_t)data + i * 0x18).c_str());
    }
}

static void sl_write_probe(uintptr_t self);
static void sl_mount_probe();

static int sl_calls_check = 0, sl_calls_load = 0, sl_calls_add = 0, sl_calls_install = 0;

// the tree walk of the enabled check (same successor rule as 10266afa0 at its end)
static void sl_dump_nodes(uintptr_t self, const char *why) {
    uintptr_t head = self + 0xa8; uintptr_t n = 0; sl_rd(self + 0xa0, &n, 8);
    mk_log("SL1 %s: mod list head=0x%llx sentinel=0x%llx", why, (unsigned long long)n, (unsigned long long)head);
    int k = 0;
    while (n && n != head && k < 128) {
        std::string t = sl_node_text(n);
        mk_log("SL2   node[%d]=0x%llx key(node+0x70)=\"%s\"", k, (unsigned long long)n, t.c_str());
        if (k < 3) {  // raw qwords of the first nodes, to map the layout later
            uint64_t q[24] = {0}; sl_rd(n, q, sizeof q);
            for (int i = 0; i < 24; i += 4)
                mk_log("SL2     +0x%02x: %016llx %016llx %016llx %016llx", i * 8, (unsigned long long)q[i], (unsigned long long)q[i + 1], (unsigned long long)q[i + 2], (unsigned long long)q[i + 3]);
        }
        uintptr_t r = 0; sl_rd(n + 8, &r, 8);
        if (r) { uintptr_t m = r, l = 0; for (;;) { sl_rd(m, &l, 8); if (!l) break; m = l; } n = m; }
        else { uintptr_t p = 0, c = n; sl_rd(n + 0x10, &p, 8); while (p) { uintptr_t pr = 0; sl_rd(p + 8, &pr, 8); if (pr != c) break; c = p; sl_rd(p + 0x10, &p, 8); } n = p; }
        k++;
    }
}

extern "C" {
MK_ORIG(sl_enabled_check, uintptr_t, (uintptr_t, uintptr_t));
MK_HOOK(sl_enabled_check, uintptr_t, (uintptr_t out, uintptr_t self)) {
    const char *diag = getenv("NF_SL_DIAG");
    bool on = diag && strcmp(diag, "1") == 0;
    if (on && sl_calls_check < 8) { sl_calls_check++; sl_dump_nodes(self, "enabled check (before)"); sl_dump_enabled(self, "enabled check (before)"); }
    uintptr_t r = mkhook_orig_sl_enabled_check(out, self);
    if (on && sl_calls_check <= 8) mk_log("SL1 enabled check (after): result vector at 0x%llx", (unsigned long long)r);
    return r;
}
MK_ORIG(sl_enabled_load, void, (uintptr_t, uintptr_t, uintptr_t, const char *, const char *));
MK_HOOK(sl_enabled_load, void, (uintptr_t self, uintptr_t a, uintptr_t b, const char *p4, const char *p5)) {
    sl_calls_load++;
    const char *diag = getenv("NF_SL_DIAG");
    bool on = diag && strcmp(diag, "1") == 0;
    if (on) mk_log("SL1 playset read: this=0x%llx arg2=0x%llx arg3=0x%llx user=\"%s\" file=\"%s\" (call %d)", (unsigned long long)self, (unsigned long long)a, (unsigned long long)b, p4 ? p4 : "", p5 ? p5 : "", sl_calls_load);
    mkhook_orig_sl_enabled_load(self, a, b, p4, p5);
    if (on) sl_dump_enabled(self, "playset read (after)");
    sl_write_probe(self);
    sl_mount_probe();
}
MK_ORIG(sl_mod_add, void, (uintptr_t, uintptr_t));
MK_HOOK(sl_mod_add, void, (uintptr_t self, uintptr_t path)) {
    sl_calls_add++;
    const char *diag = getenv("NF_SL_DIAG");
    if (diag && strcmp(diag, "1") == 0 && sl_calls_add <= 40)
        mk_log("SL4 mod scan: add mod path=\"%s\" (this=0x%llx)", sl_string(path).c_str(), (unsigned long long)self);
    mkhook_orig_sl_mod_add(self, path);
}
MK_ORIG(sl_install, uint64_t, (uintptr_t, uintptr_t, uint32_t, uintptr_t));
MK_HOOK(sl_install, uint64_t, (uintptr_t a, uintptr_t b, uint32_t c, uintptr_t d)) {
    sl_calls_install++;
    const char *diag = getenv("NF_SL_DIAG");
    if (diag && strcmp(diag, "1") == 0)
        mk_log("SL5 workshop install called (%d): arg1=0x%llx arg2=0x%llx arg3=%u arg4=0x%llx", sl_calls_install, (unsigned long long)a, (unsigned long long)b, c, (unsigned long long)d);
    return mkhook_orig_sl_install(a, b, c, d);
}
}
