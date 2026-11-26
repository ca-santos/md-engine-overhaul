// shared.cc: central dispatcher for engine hooks and GUI helpers shared across multiple plugins.
// Always pass-through when no callbacks are registered. Single player, macOS x86_64.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"

namespace {

static std::mutex g_reg_mx;

typedef void (*idle_cb_t)();
typedef void (*tf_ctor_cb_t)(uintptr_t entry, uintptr_t cont);
typedef void (*tf_refresh_cb_t)(uintptr_t entry);
typedef void (*row_ctor_cb_t)(uintptr_t row, uintptr_t cont);
typedef void (*row_refresh_cb_t)(uintptr_t row, uintptr_t ship);
typedef bool (*row_tooltip_cb_t)(uintptr_t row, uintptr_t hovered, void *tooltip_obj);
typedef void (*mapmode_cb_t)(uint32_t mode);

static std::vector<idle_cb_t> g_idle_cbs;
static std::vector<tf_ctor_cb_t> g_tf_ctor_cbs;
static std::vector<tf_refresh_cb_t> g_tf_refresh_pre_cbs;
static std::vector<tf_refresh_cb_t> g_tf_refresh_post_cbs;
static std::vector<row_ctor_cb_t> g_row_ctor_cbs;
static std::vector<row_refresh_cb_t> g_row_refresh_cbs;
static std::vector<row_refresh_cb_t> g_row_refresh_late_cbs;   // run after all the others: a plugin that hides a widget another plugin shows
static std::vector<row_tooltip_cb_t> g_row_tt_pre_cbs;
static std::vector<row_tooltip_cb_t> g_row_tt_post_cbs;
static std::vector<mapmode_cb_t> g_mapmode_cbs;

static bool safe_rd(uintptr_t a, void *b, size_t n) {
    mach_vm_size_t g = 0;
    return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n;
}

static uintptr_t vfn_of(uintptr_t obj, int off) {
    uintptr_t vt = 0, f = 0;
    if (!obj || !safe_rd(obj, &vt, 8) || !vt || !safe_rd(vt + off, &f, 8)) return 0;
    return f;
}

template <typename T>
static void add_unique(std::vector<T> &vec, T cb) {
    if (!cb) return;
    std::lock_guard<std::mutex> lk(g_reg_mx);
    for (T x : vec) if (x == cb) return;
    vec.push_back(cb);
}

template <typename T>
static std::vector<T> snapshot(const std::vector<T> &vec) {
    std::lock_guard<std::mutex> lk(g_reg_mx);
    return vec;
}

}  // namespace

extern "C" {

// ---- Registration API ---------------------------------------------------------------------------------------------------
__attribute__((visibility("default"))) void nf_shared_on_idle(idle_cb_t cb) { add_unique(g_idle_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_tf_ctor(tf_ctor_cb_t cb) { add_unique(g_tf_ctor_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_tf_refresh_pre(tf_refresh_cb_t cb) { add_unique(g_tf_refresh_pre_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_tf_refresh(tf_refresh_cb_t cb) { add_unique(g_tf_refresh_post_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_row_ctor(row_ctor_cb_t cb) { add_unique(g_row_ctor_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_row_refresh(row_refresh_cb_t cb) { add_unique(g_row_refresh_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_row_refresh_late(row_refresh_cb_t cb) { add_unique(g_row_refresh_late_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_row_tooltip_pre(row_tooltip_cb_t cb) { add_unique(g_row_tt_pre_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_row_tooltip_post(row_tooltip_cb_t cb) { add_unique(g_row_tt_post_cbs, cb); }
__attribute__((visibility("default"))) void nf_shared_on_mapmode(mapmode_cb_t cb) { add_unique(g_mapmode_cbs, cb); }

// ---- Shared GUI Utilities -----------------------------------------------------------------------------------------------
__attribute__((visibility("default"))) uintptr_t nf_shared_find_in(uintptr_t cont, int vfn_off, const char *name, int flag) {
    if (!cont || !name) return 0;
    uintptr_t f = vfn_of(cont, vfn_off);
    if (!f) return 0;
    uintptr_t r = ((uintptr_t (*)(uintptr_t, const char *, int, int))f)(cont, name, (int)strlen(name), flag);
    return (r && !(r & 7)) ? r : 0;
}

__attribute__((visibility("default"))) uintptr_t nf_shared_bind_button(uintptr_t cont, uintptr_t owner, const char *name, uintptr_t handler, int with_tooltip_owner) {
    if (!cont || !owner || !name || !handler) return 0;
    uintptr_t btn = nf_shared_find_in(cont, 0x88, name, 1);
    if (!btn) return 0;
    typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
    uintptr_t sig = (uintptr_t)calloc(1, 0x500);
    if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900ULL + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0;
    if (!safe_rd(btn + 0x70, &vt70, 8) || !vt70 || !safe_rd(vt70 + 0x10, &add, 8) || !add) return 0;
    ((void (*)(uintptr_t, uintptr_t))add)(btn + 0x70, sig);
    if (with_tooltip_owner) {
        uintptr_t own = vfn_of(btn, 0x240);
        if (own) ((void (*)(uintptr_t, uintptr_t))own)(btn, owner);
    }
    return btn;
}

// Click listener on any CButton-derived widget found with the given finder (0x88 button, 0xa8 icon: CIcon derives from CButton, so the signal list at +0x70 is the same). No tooltip owner.
__attribute__((visibility("default"))) uintptr_t nf_shared_bind_widget(uintptr_t cont, uintptr_t owner, int vfn_off, const char *name, uintptr_t handler) {
    if (!cont || !owner || !name || !handler) return 0;
    uintptr_t w = nf_shared_find_in(cont, vfn_off, name, 1);
    if (!w) return 0;
    typedef void (*sig_ctor)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
    uintptr_t sig = (uintptr_t)calloc(1, 0x500);
    if (!sig) return 0;
    ((sig_ctor)(uintptr_t)(0x101e1b900ULL + mk_slide()))(sig, owner, handler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uintptr_t vt70 = 0, add = 0;
    if (!safe_rd(w + 0x70, &vt70, 8) || !vt70 || !safe_rd(vt70 + 0x10, &add, 8) || !add) return 0;
    ((void (*)(uintptr_t, uintptr_t))add)(w + 0x70, sig);
    return w;
}

__attribute__((visibility("default"))) void nf_shared_set_visible(uintptr_t el, int show) {
    if (!el) return;
    uintptr_t f = vfn_of(el, show ? 0x78 : 0x80);
    if (f) ((void (*)(uintptr_t))f)(el);
}

__attribute__((visibility("default"))) void nf_shared_show_widget(uintptr_t el, int show) {
    uint8_t fl = 0;
    if (!el || !safe_rd(el + 0x65, &fl, 1)) return;
    if (show) {
        *(volatile uint8_t *)(el + 0x65) = fl & 0xef;
        uintptr_t f = vfn_of(el, 0x78);
        if (f) ((void (*)(uintptr_t))f)(el);
    } else {
        uintptr_t f = vfn_of(el, 0x80);
        if (f) ((void (*)(uintptr_t))f)(el);
        if (safe_rd(el + 0x65, &fl, 1)) *(volatile uint8_t *)(el + 0x65) = fl | 0x10;
    }
}

__attribute__((visibility("default"))) void nf_shared_set_text(uintptr_t tb, const char *text) {
    if (!tb || !text) return;
    std::string c(text);
    ((void (*)(uintptr_t, std::string *))(uintptr_t)(0x1029624a0ULL + mk_slide()))(tb, &c);
}

__attribute__((visibility("default"))) int nf_shared_loc(const char *key, char *out, size_t cap) {
    if (!key || !out || cap == 0) return 0;
    uint64_t str[3] = {0, 0, 0};
    ((void (*)(uint64_t *, const char *, long, long))(uintptr_t)(0x10281c840ULL + mk_slide()))(str, key, 0, 0);
    bool lng = (str[0] & 1) != 0;
    const char *d = lng ? (const char *)str[2] : (const char *)str + 1;
    size_t n = lng ? (size_t)str[1] : (size_t)((str[0] & 0xff) >> 1);
    std::string r(d ? d : "", d ? n : 0);
    if (lng && str[2]) ::operator delete((void *)str[2]);
    if (r == key || r.empty()) {
        out[0] = 0;
        return 0;
    }
    size_t copy_n = r.size() < cap - 1 ? r.size() : cap - 1;
    memcpy(out, r.data(), copy_n);
    out[copy_n] = 0;
    return (int)copy_n;
}

// ---- Shared Engine Hooks ------------------------------------------------------------------------------------------------
MK_ORIG(idle_tick, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(idle_tick, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)) {
    uintptr_t r = mkhook_orig_idle_tick(a, b, c, d);
    for (idle_cb_t cb : snapshot(g_idle_cbs)) cb();
    return r;
}

MK_ORIG(ui_tf_ctor, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_tf_ctor, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_tf_ctor(a, b, c, d, e, f);
    if (!a) return r;
    uintptr_t cont = 0;
    if (safe_rd(a + 0x26f0, &cont, 8) && cont) {
        for (tf_ctor_cb_t cb : snapshot(g_tf_ctor_cbs)) cb(a, cont);
    }
    return r;
}

MK_ORIG(ui_tf_refresh, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_tf_refresh, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    for (tf_refresh_cb_t cb : snapshot(g_tf_refresh_pre_cbs)) cb(a);
    uintptr_t r = mkhook_orig_ui_tf_refresh(a, b, c, d, e, f);
    for (tf_refresh_cb_t cb : snapshot(g_tf_refresh_post_cbs)) cb(a);
    return r;
}

MK_ORIG(ui_row_ctor, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_row_ctor, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_row_ctor(a, b, c, d, e, f);
    if (!a) return r;
    uintptr_t cont = 0;
    if (safe_rd(a + 0x38, &cont, 8) && cont) {
        for (row_ctor_cb_t cb : snapshot(g_row_ctor_cbs)) cb(a, cont);
    }
    return r;
}

MK_ORIG(ui_row_refresh, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_row_refresh, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_ui_row_refresh(a, b, c, d, e, f);
    if (!a || !b) return r;
    for (row_refresh_cb_t cb : snapshot(g_row_refresh_cbs)) cb(a, b);
    for (row_refresh_cb_t cb : snapshot(g_row_refresh_late_cbs)) cb(a, b);
    return r;
}

MK_ORIG(ui_row_tooltip, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_row_tooltip, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    if (b && c) {
        for (row_tooltip_cb_t cb : snapshot(g_row_tt_pre_cbs)) {
            if (cb(a, b, (void *)c)) return 1;
        }
    }
    uintptr_t res = mkhook_orig_ui_row_tooltip(a, b, c, d, e, f);
    if (c) {
        for (row_tooltip_cb_t cb : snapshot(g_row_tt_post_cbs)) {
            if (cb(a, b, (void *)c)) res = 1;
        }
    }
    return res;
}

MK_ORIG(ui_mapmode, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ui_mapmode, uintptr_t, (uintptr_t inst, uintptr_t mode, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    for (mapmode_cb_t cb : snapshot(g_mapmode_cbs)) cb((uint32_t)mode);
    return mkhook_orig_ui_mapmode(inst, mode, c, d, e, f);
}

__attribute__((visibility("default"))) int nf_selftest(char *msg, size_t cap) {
    uintptr_t sl = mk_slide();
    uintptr_t addrs[] = {0x101e1b900ULL, 0x10281c840ULL, 0x1029624a0ULL};
    for (uintptr_t a : addrs) {
        uint8_t b = 0;
        if (!safe_rd(a + sl, &b, 1)) {
            snprintf(msg, cap, "unreadable helper address 0x%llx", (unsigned long long)a);
            return 1;
        }
    }
    return 0;
}

}  // extern "C"

MK_COMMAND(shared, "mk_shared", "Show registered listeners in the shared hook dispatcher.", mk::NoArgs) {
    std::lock_guard<std::mutex> lk(g_reg_mx);
    reply.say("shared listeners: idle=%zu tf_ctor=%zu tf_pre=%zu tf_post=%zu row_ctor=%zu row_ref=%zu row_tt_pre=%zu row_tt_post=%zu mapmode=%zu",
        g_idle_cbs.size(), g_tf_ctor_cbs.size(), g_tf_refresh_pre_cbs.size(), g_tf_refresh_post_cbs.size(),
        g_row_ctor_cbs.size(), g_row_refresh_cbs.size(), g_row_tt_pre_cbs.size(), g_row_tt_post_cbs.size(), g_mapmode_cbs.size());
}
