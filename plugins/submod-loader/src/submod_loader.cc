// submod-loader: mounts every addon folder under md-expansion/addon/<id>/ right after the game
// mounts the playset mods (FUN_102667380 -> FUN_102c5ede0), so PhysFS and DAT_1037f2f38 search paths
// place addons ahead of base replace_path entries without editing ~/Documents or the playset.
// Diagnostics remain in dev/ behind NF_SL_* flags (default OFF).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <set>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
#include "sl_toggle.h"
#include "../dev/probe_readonly.inc"
#include "../dev/write_probe.inc"
#include "../dev/lookup_probe.inc"
#include "../dev/mount_probe.inc"
#include "../dev/diag_probe.inc"

#define MK_SL_MOUNT_AND_REFRESH 0x102c5ede0ULL  // FUN_102c5ede0(const char *dir): mounts at "/" append=0 and refreshes DAT_1037f2f38
#define MK_SL_SEARCH_PATHS_PTR  0x1037f2f38ULL  // DAT_1037f2f38: char** NULL-terminated search path list read by FUN_102c67040

static std::string sl_modkit_dir() {
    Dl_info info = {};
    if (!dladdr((const void *)&sl_modkit_dir, &info) || !info.dli_fname) return "";
    std::string p = info.dli_fname;
    // <repo>/build/game/modkit/plugins/submod-loader/submod_loader.dylib -> strip 3 components to reach modkit/
    for (int i = 0; i < 3; i++) {
        size_t s = p.rfind('/');
        if (s == std::string::npos) return "";
        p.resize(s);
    }
    return p;
}

static std::string sl_repo_dir() {
    std::string p = sl_modkit_dir();
    if (p.empty()) return "";
    // <repo>/build/game/modkit -> strip 3 components to reach <repo>
    for (int i = 0; i < 3; i++) {
        size_t s = p.rfind('/');
        if (s == std::string::npos) return "";
        p.resize(s);
    }
    return p;
}

static bool sl_mkdir_p(const std::string &dir) {
    if (dir.empty()) return false;
    std::string cur;
    for (size_t i = 0; i < dir.size(); i++) {
        cur.push_back(dir[i]);
        if ((dir[i] == '/' && i > 0) || i + 1 == dir.size()) {
            struct stat st = {};
            if (stat(cur.c_str(), &st) != 0) {
                if (mkdir(cur.c_str(), 0755) != 0) return false;
            } else if (!S_ISDIR(st.st_mode)) {
                return false;
            }
        }
    }
    return true;
}

static std::string sl_addon_parent_dir() {
    const char *env = getenv("NF_SL_ADDON_ROOT");
    if (env && *env) return env;
    std::string repo = sl_repo_dir();
    return repo.empty() ? "" : repo + "/md-expansion/addon";
}

static std::string sl_toggle_file_path() {
    const char *prod = getenv("NF_PROD");
    if (!(prod && strcmp(prod, "1") == 0)) {
        const char *env = getenv("NF_SL_TOGGLE_FILE");
        if (env && *env) return env;
    }
    std::string repo = sl_repo_dir();
    return repo.empty() ? "" : repo + "/submods.conf";
}

extern "C" {
MK_ORIG(sl_mount_mods, void, (uintptr_t));
MK_HOOK(sl_mount_mods, void, (uintptr_t self)) {
    mkhook_orig_sl_mount_mods(self);
    const char *dis = getenv("NF_SL_DISABLE");
    if (dis && strcmp(dis, "1") == 0) return;

    std::string parent = sl_addon_parent_dir();
    if (parent.empty()) {
        mk_log("submod-loader: could not locate md-expansion/addon");
        return;
    }
    DIR *dp = opendir(parent.c_str());
    if (!dp) {
        mk_log("submod-loader: no addon folder at \"%s\"", parent.c_str());
        return;
    }

    sl_toggle::ParsedConfig cfg;
    std::vector<std::string> toggle_warns;
    std::string toggle_path = sl_toggle_file_path();
    bool has_toggle = !toggle_path.empty() && sl_toggle::parse_config(toggle_path, cfg, &toggle_warns);
    for (const std::string &w : toggle_warns) {
        mk_log("submod-loader: submods.conf %s", w.c_str());
    }
    if (has_toggle) {
        mk_log("submod-loader: loaded %s (%zu disabled, %zu config section(s))",
               toggle_path.c_str(), cfg.disabled.size(), cfg.sections.size());
    }

    std::vector<std::pair<std::string, std::string>> addons;
    while (struct dirent *e = readdir(dp)) {
        if (!e->d_name[0] || e->d_name[0] == '.') continue;
        std::string full = parent + "/" + e->d_name;
        struct stat st = {};
        if (stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            addons.emplace_back(e->d_name, full);
        }
    }
    closedir(dp);
    std::sort(addons.begin(), addons.end(), [](const auto &a, const auto &b) { return a.second < b.second; });

    uintptr_t slide = mk_slide();
    typedef void (*mount_refresh_fn)(const char *);
    mount_refresh_fn mount_and_refresh = (mount_refresh_fn)(MK_SL_MOUNT_AND_REFRESH + slide);

    std::set<std::string> enabled_addons;
    for (const auto &entry : addons) {
        if (cfg.disabled.count(entry.first)) {
            mk_log("submod-loader: skipped disabled addon \"%s\" (submods.conf)", entry.first.c_str());
            continue;
        }
        enabled_addons.insert(entry.first);
        mount_and_refresh(entry.second.c_str());
        mk_log("submod-loader: mounted addon \"%s\"", entry.second.c_str());
    }

    std::string modkit = sl_modkit_dir();
    if (!modkit.empty()) {
        std::string ov_root = modkit + "/submod_conf";
        std::string ov_dir = ov_root + "/common/defines";
        std::string ov_file = ov_dir + "/zzzz_submods_conf.lua";
        std::string nsb_ai_file = ov_root + "/common/decisions/categories/NSB_border_conflict.txt";
        std::string nsb_pl_file = ov_root + "/common/decisions/categories/NSBP_border_conflict.txt";

        std::vector<std::string> ov_warns;
        std::vector<std::string> lua_lines = sl_toggle::build_lua_overrides(cfg, enabled_addons, &ov_warns);
        std::vector<sl_toggle::FileOverride> file_ovs = sl_toggle::build_file_overrides(cfg, enabled_addons);
        for (const std::string &w : ov_warns) {
            mk_log("submod-loader: submods.conf %s", w.c_str());
        }

        // Remove stale overrides first so toggling back to `on` restores the addon files cleanly.
        remove(ov_file.c_str());
        remove(nsb_ai_file.c_str());
        remove(nsb_pl_file.c_str());

        bool mounted_ov = false;
        if (!lua_lines.empty() && sl_mkdir_p(ov_dir)) {
            FILE *fp = std::fopen(ov_file.c_str(), "wb");
            if (fp) {
                std::fprintf(fp, "-- Generated at startup from submods.conf\n");
                for (const std::string &l : lua_lines) {
                    std::fprintf(fp, "%s\n", l.c_str());
                }
                std::fclose(fp);
                mounted_ov = true;
                mk_log("submod-loader: wrote config overrides \"%s\" (%zu line(s))",
                       ov_file.c_str(), lua_lines.size());
            } else {
                mk_log("submod-loader: failed to write \"%s\"", ov_file.c_str());
            }
        }
        for (const auto &fo : file_ovs) {
            std::string dst = ov_root + "/" + fo.rel_path;
            size_t slash = dst.rfind('/');
            if (slash != std::string::npos && sl_mkdir_p(dst.substr(0, slash))) {
                FILE *fp = std::fopen(dst.c_str(), "wb");
                if (fp) {
                    std::fwrite(fo.content.data(), 1, fo.content.size(), fp);
                    std::fclose(fp);
                    mounted_ov = true;
                    mk_log("submod-loader: wrote script override \"%s\"", dst.c_str());
                } else {
                    mk_log("submod-loader: failed to write \"%s\"", dst.c_str());
                }
            }
        }
        if (mounted_ov) {
            mount_and_refresh(ov_root.c_str());
            mk_log("submod-loader: mounted config overrides \"%s\"", ov_root.c_str());
        }
    }

    uintptr_t sp_ptr = 0;
    if (sl_rd(MK_SL_SEARCH_PATHS_PTR + slide, &sp_ptr, 8) && sp_ptr) {
        for (int i = 0; i < 12; i++) {
            uintptr_t str_p = 0;
            if (!sl_rd(sp_ptr + (uintptr_t)i * 8, &str_p, 8) || !str_p) break;
            char buf[256] = {0};
            sl_rd(str_p, buf, sizeof(buf) - 1);
            mk_log("submod-loader: search_path[%d] = \"%s\"", i, buf);
        }
    }
}
}
