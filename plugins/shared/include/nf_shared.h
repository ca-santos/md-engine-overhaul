// nf_shared.h: header-only client bridge to plugins/shared/shared.dylib.
// Any plugin that needs an engine hook or GUI helper shared with another plugin includes this header and registers callbacks at startup (or lazily).
// Because plugins are loaded with RTLD_LOCAL, symbols are resolved from ../shared/shared.dylib relative to the calling plugin dylib (RTLD_NOLOAD).
// All functions are safe no-ops if the shared plugin is absent or inactive.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

namespace nf {
namespace shared {

typedef void (*idle_cb_t)();
typedef void (*tf_ctor_cb_t)(uintptr_t entry, uintptr_t cont);
typedef void (*tf_refresh_cb_t)(uintptr_t entry);
typedef void (*row_ctor_cb_t)(uintptr_t row, uintptr_t cont);
typedef void (*row_refresh_cb_t)(uintptr_t row, uintptr_t ship);
typedef bool (*row_tooltip_cb_t)(uintptr_t row, uintptr_t hovered, void *tooltip_obj);
typedef void (*mapmode_cb_t)(uint32_t mode);

inline void *handle() {
    static void *h = nullptr;
    if (h) return h;
    Dl_info di;
    if (dladdr((void *)&handle, &di) && di.dli_fname) {
        std::string p = di.dli_fname;
        size_t a = p.rfind('/');
        if (a != std::string::npos) {
            std::string dir = p.substr(0, a);
            size_t b = dir.rfind('/');
            if (b != std::string::npos) {
                h = dlopen((dir.substr(0, b) + "/shared/shared.dylib").c_str(), RTLD_NOLOAD | RTLD_NOW);
            }
        }
    }
    return h;
}

template <typename Fn>
inline Fn sym(const char *name) {
    void *h = handle();
    return h ? (Fn)dlsym(h, name) : nullptr;
}

inline bool available() { return handle() != nullptr; }

inline bool on_idle(idle_cb_t cb) { auto f = sym<void (*)(idle_cb_t)>("nf_shared_on_idle"); if (!f) return false; f(cb); return true; }
inline bool on_tf_ctor(tf_ctor_cb_t cb) { auto f = sym<void (*)(tf_ctor_cb_t)>("nf_shared_on_tf_ctor"); if (!f) return false; f(cb); return true; }
inline bool on_tf_refresh_pre(tf_refresh_cb_t cb) { auto f = sym<void (*)(tf_refresh_cb_t)>("nf_shared_on_tf_refresh_pre"); if (!f) return false; f(cb); return true; }
inline bool on_tf_refresh(tf_refresh_cb_t cb) { auto f = sym<void (*)(tf_refresh_cb_t)>("nf_shared_on_tf_refresh"); if (!f) return false; f(cb); return true; }
inline bool on_row_ctor(row_ctor_cb_t cb) { auto f = sym<void (*)(row_ctor_cb_t)>("nf_shared_on_row_ctor"); if (!f) return false; f(cb); return true; }
inline bool on_row_refresh(row_refresh_cb_t cb) { auto f = sym<void (*)(row_refresh_cb_t)>("nf_shared_on_row_refresh"); if (!f) return false; f(cb); return true; }
inline bool on_row_refresh_late(row_refresh_cb_t cb) { auto f = sym<void (*)(row_refresh_cb_t)>("nf_shared_on_row_refresh_late"); if (!f) return false; f(cb); return true; }
inline bool on_row_tooltip_pre(row_tooltip_cb_t cb) { auto f = sym<void (*)(row_tooltip_cb_t)>("nf_shared_on_row_tooltip_pre"); if (!f) return false; f(cb); return true; }
inline bool on_row_tooltip_post(row_tooltip_cb_t cb) { auto f = sym<void (*)(row_tooltip_cb_t)>("nf_shared_on_row_tooltip_post"); if (!f) return false; f(cb); return true; }
inline bool on_mapmode(mapmode_cb_t cb) { auto f = sym<void (*)(mapmode_cb_t)>("nf_shared_on_mapmode"); if (!f) return false; f(cb); return true; }

inline bool rd(uintptr_t a, void *b, size_t n) {
    mach_vm_size_t g = 0;
    return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n;
}

inline uintptr_t vfn(uintptr_t obj, int off) {
    uintptr_t vt = 0, f = 0;
    if (!rd(obj, &vt, 8) || !vt || !rd(vt + off, &f, 8)) return 0;
    return f;
}

inline uintptr_t find_in(uintptr_t cont, int vfn_off, const char *name, int flag = 1) {
    auto f = sym<uintptr_t (*)(uintptr_t, int, const char *, int)>("nf_shared_find_in");
    if (f) return f(cont, vfn_off, name, flag);
    uintptr_t fn = vfn(cont, vfn_off);
    if (!fn) return 0;
    uintptr_t r = ((uintptr_t (*)(uintptr_t, const char *, int, int))fn)(cont, name, (int)strlen(name), flag);
    return (r && !(r & 7)) ? r : 0;
}

inline uintptr_t bind_button(uintptr_t cont, uintptr_t owner, const char *name, uintptr_t handler, bool with_tooltip_owner = true) {
    auto f = sym<uintptr_t (*)(uintptr_t, uintptr_t, const char *, uintptr_t, int)>("nf_shared_bind_button");
    return f ? f(cont, owner, name, handler, with_tooltip_owner ? 1 : 0) : 0;
}

inline uintptr_t bind_widget(uintptr_t cont, uintptr_t owner, int vfn_off, const char *name, uintptr_t handler) {   // click listener on an icon (vfn_off 0xa8) or a button (0x88)
    auto f = sym<uintptr_t (*)(uintptr_t, uintptr_t, int, const char *, uintptr_t)>("nf_shared_bind_widget");
    return f ? f(cont, owner, vfn_off, name, handler) : 0;
}

inline void set_visible(uintptr_t el, bool show) {
    auto f = sym<void (*)(uintptr_t, int)>("nf_shared_set_visible");
    if (f) f(el, show ? 1 : 0);
}

inline void show_widget(uintptr_t el, bool show) {
    auto f = sym<void (*)(uintptr_t, int)>("nf_shared_show_widget");
    if (f) f(el, show ? 1 : 0);
}

inline void set_text(uintptr_t tb, const std::string &t) {
    auto f = sym<void (*)(uintptr_t, const char *)>("nf_shared_set_text");
    if (f) f(tb, t.c_str());
}

inline std::string loc(const char *key) {
    auto f = sym<int (*)(const char *, char *, size_t)>("nf_shared_loc");
    if (!f || !key) return "";
    char buf[2048];
    int n = f(key, buf, sizeof buf);
    return n > 0 ? std::string(buf, (size_t)n) : std::string();
}

}  // namespace shared
}  // namespace nf
