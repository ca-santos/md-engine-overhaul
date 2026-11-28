// nf_balance.h: balance tables and other tunable numbers live in data files next to the plugin, not in the C++ source (docs/balance-data.md, skill hoi4nf-balance-data).
// One JSON file per plugin: plugins/<id>/data/balance.json (copied to <modkit>/plugins/<id>/data/ by ./hoi4nf install; no rebuild needed to change a number, only a reload).
// Resolution order of the file: 1) env NF_DATA_DIR/<file>, 2) the owner's override  ~/Documents/Paradox Interactive/Hearts of Iron IV/nf_data/<plugin>/<file>,
// 3) the data directory next to the dylib that contains `anchor` (the installed copy). A missing or invalid file is not an error for the game: the caller keeps its compiled defaults and logs the reason.
// The file is checked again at most every 2 seconds (mtime): editing the number and opening the window again is enough.
#pragma once
#include <dlfcn.h>
#include <sys/stat.h>
#include <chrono>
#include <cstdlib>
#include <string>
#include "nf_json.h"

namespace nf {
struct DataFile {
    std::string plugin, file, path, error;   // path = the file that was loaded (or tried)
    json::Value root;
    bool loaded = false;                     // true when `root` holds a valid parsed file
    long long mtime = 0, size = 0;
    std::chrono::steady_clock::time_point last_check{};
    unsigned generation = 0;                 // +1 every time the file was (re)loaded: a user caches its derived tables by this number
};
inline std::string data_path(const std::string &plugin, const std::string &file, void *anchor) {
    struct stat st;
    if (const char *e = getenv("NF_DATA_DIR")) { std::string p = std::string(e) + "/" + file; if (stat(p.c_str(), &st) == 0) return p; }
    if (const char *h = getenv("HOME")) { std::string p = std::string(h) + "/Documents/Paradox Interactive/Hearts of Iron IV/nf_data/" + plugin + "/" + file; if (stat(p.c_str(), &st) == 0) return p; }
    Dl_info di; if (anchor && dladdr(anchor, &di) && di.dli_fname) { std::string p = di.dli_fname; size_t sl = p.rfind('/'); if (sl != std::string::npos) return p.substr(0, sl) + "/data/" + file; }
    return "plugins/" + plugin + "/data/" + file;
}
// Reloads when the file changed since the last load. Returns true when the content was (re)loaded now (the caller rebuilds its tables); false when nothing changed or the file is unusable (see f.error, f.loaded).
inline bool data_refresh(DataFile &f, const std::string &plugin, const std::string &file, void *anchor, bool force = false) {
    auto now = std::chrono::steady_clock::now(); if (!force && f.generation && now - f.last_check < std::chrono::seconds(2)) return false; f.last_check = now;
    f.plugin = plugin; f.file = file; std::string p = data_path(plugin, file, anchor); struct stat st;
    if (stat(p.c_str(), &st) != 0) { bool was = f.loaded; f.path = p; f.error = "file not found: " + p; f.loaded = false; if (!f.generation) f.generation = 1; return was; }
    long long mt = (long long)st.st_mtime * 1000000000LL + (long long)st.st_mtimespec.tv_nsec; if (f.loaded && p == f.path && mt == f.mtime && (long long)st.st_size == f.size) return false;
    json::Value root; std::string err; f.path = p; f.mtime = mt; f.size = (long long)st.st_size;
    if (!json::parse_file(p, root, &err) || !root.is_object()) { f.error = err.empty() ? "root must be an object" : err; f.loaded = false; f.generation++; return true; }
    f.root = std::move(root); f.error.clear(); f.loaded = true; f.generation++; return true;
}
// Reads an array of numbers into out[0..n-1]; returns false (out untouched) when the node is missing or shorter than n.
inline bool read_numbers(const json::Value *v, double *out, int n) { if (!v || !v->is_array() || (int)v->arr.size() < n) return false; double t[64]; if (n > 64) return false; for (int i = 0; i < n; i++) { if (!v->arr[i].is_number()) return false; t[i] = v->arr[i].nval; } for (int i = 0; i < n; i++) out[i] = t[i]; return true; }
}  // namespace nf
