// Phase 13 (research, read-only): console command `mk_wings`.
// Finds every live CShip (vtable 0x10351a380) and CAirWing (vtable 0x1034ac5f8) by scanning the process' private writable memory for objects whose
// first qword is that vtable, then logs them with guarded reads only ("P13 ..." lines in modkit.log). For ships it follows the path found by static
// analysis (ship+0x6f8 = carrier air-wing container, slots array at +0x30/count +0x3c, each slot a vector {data +0, count +0xc} of CAirWing*, a wing
// has a vector at +0x28 (count +0x34) of entries whose quantity is at +0x74) and for wings it logs the fields named in CAirWing's save writer
// (count +0x74/+0x208, deployment +0x58/+0x5c, equipment +0x1c8). Raw qwords of the first few objects are logged so layouts can be fixed offline.
// Calls no game function and writes nothing. Freezes the game for a few seconds while scanning. Single player.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <set>
#include "mk_sdk.h"
static const uint64_t VT_SHIP = 0x10351a380ULL, VT_WING = 0x1034ac5f8ULL;
static bool rq(uintptr_t a, uint64_t *v) { return mk::safe_read(a, v, 8); }
static bool in_bin(uint64_t w) { uintptr_t s = mk_slide(); return w >= 0x100000000ULL + s && w < 0x104000000ULL + s; }
static bool pl(uint64_t v) { return v > 0x10000 && v < 0x7fffffffffffULL && !(v & 7); }
static unsigned long long vt_of(uint64_t o) { uint64_t w = 0; if (!pl(o) || !rq(o, &w) || !in_bin(w)) return 0; return (unsigned long long)(w - mk_slide()); }
static void raw(const char *tag, uint64_t o, int nbytes) {
    for (int off = 0; off < nbytes; off += 32) {
        uint64_t q[4] = {0, 0, 0, 0}; for (int k = 0; k < 4; k++) rq(o + off + 8 * k, &q[k]);
        mk_log("P13 raw %s %p +0x%02x: %016llx %016llx %016llx %016llx", tag, (void *)o, off, (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3]);
    }
}
static std::string rstr(uintptr_t a) {   // libc++ std::string at a
    uint8_t f[24]; if (!mk::safe_read(a, f, 24)) return ""; char buf[80] = {0};
    if (f[0] & 1) { uint64_t len = 0, d = 0; memcpy(&len, f + 8, 8); memcpy(&d, f + 16, 8); if (!pl(d) || len > 70) return ""; mk::safe_read(d, buf, (size_t)len); }
    else { size_t len = f[0] >> 1; if (len > 22) return ""; memcpy(buf, f + 1, len); }
    for (char *p = buf; *p; ++p) if ((unsigned char)*p < 32) *p = '?';
    return buf;
}
// scan private writable memory for 8-byte aligned qwords equal to t1 / t2
static void scan_vtables(uint64_t t1, uint64_t t2, std::vector<uint64_t> &a, std::vector<uint64_t> &b, size_t cap, uint64_t &bytes_scanned) {
    const size_t CH = 4u << 20; uint8_t *buf = (uint8_t *)malloc(CH + 16); if (!buf) return;
    mach_vm_address_t addr = 0; natural_t depth = 0; bytes_scanned = 0;
    for (;;) {
        mach_vm_size_t size = 0; vm_region_submap_info_data_64_t info; mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }
        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) &&
                  (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
            mach_vm_size_t want = addr + size - p < CH ? addr + size - p : CH, got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), p, want, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want) continue;
            bytes_scanned += want;
            for (size_t o = 0; o + 8 <= want; o += 8) { uint64_t v; memcpy(&v, buf + o, 8); if (v == t1) { if (a.size() < cap) a.push_back(p + o); } else if (v == t2) { if (b.size() < cap) b.push_back(p + o); } }
        }
        addr += size;
    }
    free(buf);
}

// Reverse-reference scan: find every 8-byte aligned qword in private writable memory equal to one of `needles` (pointers or {k0,k1} keys).
struct RefHit { uint64_t addr; int needle; };
static void scan_refs(const std::vector<uint64_t> &needles, std::vector<RefHit> &hits, size_t cap) {
    const size_t CH = 4u << 20; uint8_t *buf = (uint8_t *)malloc(CH + 16); if (!buf) return;
    mach_vm_address_t addr = 0; natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0; vm_region_submap_info_data_64_t info; mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }
        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) && (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
            mach_vm_size_t want = addr + size - p < CH ? addr + size - p : CH, got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), p, want, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want) continue;
            for (size_t o = 0; o + 8 <= want; o += 8) { uint64_t v; memcpy(&v, buf + o, 8); for (size_t n = 0; n < needles.size(); n++) if (v == needles[n] && hits.size() < cap) hits.push_back({p + o, (int)n}); }
        }
        addr += size;
    }
    free(buf);
}

// Generic scan of an object for pdx vectors (allocator pointer == global allocator 0x103716410; data at off-0x10, int count at off-4) and for pointers
// to polymorphic objects; logs raw bytes + every non-empty vector with its first entries (qwords and vtables). Read-only.
static void deep_dump(const char *tag, uint64_t base, size_t len, int logbudget, int depth = 0) {
    uintptr_t sl = mk_slide(); const uint64_t ALLOC = 0x103716410ULL + sl;
    raw(tag, base, (int)len);
    for (size_t off = 0x10; off < len; off += 8) {
        uint64_t a = 0; if (!rq(base + off, &a) || a != ALLOC) continue;
        int n = 0; uint64_t data = 0; rq(base + off - 0x10, &data); mk::safe_read(base + off - 4, &n, 4);
        if (n < 1 || n > 100000 || !pl(data)) continue;
        mk_log("P13 V %s base=%p vec@+0x%zx data=%p n=%d", tag, (void *)base, off - 0x10, (void *)data, n);
        for (int i = 0; i < n && i < 4 && logbudget-- > 0; i++) {
            uint64_t q[2] = {0, 0}; if (!mk::safe_read(data + 16 * (uint64_t)i, q, 16)) break;
            mk_log("P13 V   [%d] q0=0x%llx vt0=0x%llx q1=0x%llx vt1=0x%llx", i, (unsigned long long)q[0], vt_of(q[0]), (unsigned long long)q[1], vt_of(q[1]));
            if (i == 0 && depth > 0 && pl(q[0]) && vt_of(q[0]) && q[0] != base) { std::string t2 = std::string(tag) + ">"; deep_dump(t2.c_str(), q[0], 0x1c0, logbudget, depth - 1); }
        }
    }
}
static void do_dump(char *summary, size_t summary_sz) {
    if (mk::player_country() <= 0) { snprintf(summary, summary_sz, "start a game first"); return; }
    uintptr_t s = mk_slide(); std::vector<uint64_t> ships, wings; uint64_t scanned = 0;
    scan_vtables(VT_SHIP + s, VT_WING + s, ships, wings, 20000, scanned);
    mk_log("P13 ===== mk_wings scanned %.0f MB: %zu CShip, %zu CAirWing candidates", scanned / 1048576.0, ships.size(), wings.size());
    int with_cont = 0, shown = 0, with_slots = 0;
    struct SInfo { uint64_t sp, cont; std::string name; int nn; };
    std::vector<SInfo> cand;
    for (size_t i = 0; i < ships.size(); i++) {
        uint64_t sp = ships[i], cont = 0, nm = 0; rq(sp + 0x6f8, &cont); rq(sp + 0x7c8, &nm);
        if (!pl(cont)) continue; with_cont++;
        uint64_t slots = 0; int sc = 0; rq(cont + 0x30, &slots); mk::safe_read(cont + 0x3c, &sc, 4);
        int nn = 0; if (pl(slots) && sc > 0 && sc <= 4096) for (int k = 0; k < sc; k++) { uint64_t so = 0; if (rq(slots + 8 * (uint64_t)k, &so) && so) nn++; }
        if (nn > 0) with_slots++;
        std::string name = pl(nm) ? rstr(nm + 0x58) : "";
        cand.push_back({sp, cont, name, nn});
    }
    // USS ships first, then any ship with non-empty slots
    for (int pass = 0; pass < 2; pass++) for (auto &c : cand) {
        bool uss = c.name.find("SSGN") != std::string::npos || c.name.find("SSBN") != std::string::npos || c.name.find("Ohio") != std::string::npos; if ((pass == 0) != uss) continue; if (!uss && c.nn == 0) continue; if (shown >= 40) break; shown++;
        uint64_t dsg = 0; rq(c.sp + 0x6f0, &dsg); int32_t def = 0, sid = 0; mk::safe_read(c.sp + 0x88, &def, 4); mk::safe_read(c.sp + 0xc, &sid, 4);
        int64_t str = 0, org = 0; rq(c.sp + 0x6c0, (uint64_t *)&str); rq(c.sp + 0x6c8, (uint64_t *)&org);
        mk_log("P13 ship %p id=%d def=%d str=%.1f org=%.1f name='%s' design=%p container=%p non-empty slots=%d", (void *)c.sp, sid, def, str / 100000.0, org / 100000.0, c.name.c_str(), (void *)dsg, (void *)c.cont, c.nn);
        uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4);
        int logged = 0;
        for (int k = 0; k < sc && k < 4096 && pl(slots) && logged < 6; k++) {
            uint64_t so = 0; if (!rq(slots + 8 * (uint64_t)k, &so) || !so) continue; logged++;
            uint64_t wd = 0; int wn = 0; rq(so, &wd); mk::safe_read(so + 0xc, &wn, 4);
            mk_log("P13   slot[%d]=%p vt=0x%llx as vector: data=%p count=%d", k, (void *)so, vt_of(so), (void *)wd, wn);
            if (shown <= 4 && logged <= 2) raw("slot", so, 0x40);
            for (int w = 0; w < wn && w < 4 && pl(wd); w++) {
                uint64_t wp = 0; if (!rq(wd + 8 * (uint64_t)w, &wp) || !pl(wp)) continue;
                uint64_t ed = 0; int en = 0; rq(wp + 0x28, &ed); mk::safe_read(wp + 0x34, &en, 4); int wc = -1; mk::safe_read(wp + 0x74, &wc, 4);
                mk_log("P13     wing[%d]=%p vt=0x%llx count@0x74=%d entries data=%p n=%d", w, (void *)wp, vt_of(wp), wc, (void *)ed, en);
                for (int e = 0; e < en && e < 4 && pl(ed); e++) {
                    uint64_t ep = 0; if (!rq(ed + 8 * (uint64_t)e, &ep) || !pl(ep)) continue; int q = -1; mk::safe_read(ep + 0x74, &q, 4);
                    mk_log("P13       entry[%d]=%p vt=0x%llx qty(+0x74)=%d", e, (void *)ep, vt_of(ep), q);
                }
            }
        }
    }
    // Cross-reference: the CAirBase (ship+0x6f8) key (qword at +8) against every qword of the first 0x208 bytes of each wing, to find the wing field
    // that names its base ("deployment") and so the wings embarked on each ship.
    {
        struct W { uint64_t wp; uint8_t b[0x208]; bool ok; }; std::vector<W> W_; W_.reserve(wings.size());
        for (auto wp : wings) { W w; w.wp = wp; w.ok = mk::safe_read(wp, w.b, sizeof w.b); W_.push_back(w); }
        int sh = 0, matched_total = 0;
        for (int pass = 0; pass < 2; pass++) for (auto &c : cand) {
            bool pri = c.name.find("SSGN") != std::string::npos || c.name.find("SSBN") != std::string::npos || c.name.find("Ohio") != std::string::npos;
            if ((pass == 0) != pri) continue; if (!pri && c.name.rfind("USS", 0) != 0) continue; if (sh >= 30) break; sh++;
            uint64_t K = 0; rq(c.cont + 8, &K); int m = 0, qty = 0;
            uint32_t k0 = (uint32_t)(K & 0xffffffffu), k1 = (uint32_t)(K >> 32);
            for (auto &w : W_) { if (!w.ok) continue; for (int off = 0x10; off < 0x200; off += 4) { uint32_t d0, d1; memcpy(&d0, w.b + off, 4); memcpy(&d1, w.b + off + 4, 4); if (K && ((d0 == k0 && d1 == k1) || (d0 == k1 && d1 == k0))) {
                int32_t cnt = 0; memcpy(&cnt, w.b + 0x74, 4); matched_total++; m++; qty += cnt > 0 ? cnt : 0;
                if (m <= 4) mk_log("P13 X ship '%s' base-key=%016llx matches wing %p at +0x%x count@0x74=%d", c.name.c_str(), (unsigned long long)K, (void *)w.wp, off, cnt); } } }
            mk_log("P13 X ship '%s' airbase=%p key=%016llx: %d wing refs, total count@0x74=%d", c.name.c_str(), (void *)c.cont, (unsigned long long)K, m, qty);
        }
        mk_log("P13 X matched wing refs total=%d", matched_total);
        int rawn = 0; for (auto &w : W_) { if (!w.ok || rawn >= 3) break; int32_t cnt = 0; memcpy(&cnt, w.b + 0x74, 4); uint64_t vt0; memcpy(&vt0, w.b, 8); if (cnt > 0 && vt0 == VT_WING + mk_slide()) { raw("wingfull", w.wp, 0x1e0); rawn++; } }
    }
    // Wing population: which wings have a non-zero "deployment" (+0x58/+0x5c) and what do those keys look like (type = low dword)?
    {
        int dep = 0, shown_dep = 0; std::vector<std::pair<int,int>> types;
        for (auto wp : wings) {
            uint64_t vt0 = 0; rq(wp, &vt0); if (vt0 != VT_WING + s) continue;
            int32_t d58 = 0, d5c = 0, cnt = 0, k18 = 0, k1c = 0; mk::safe_read(wp + 0x58, &d58, 4); mk::safe_read(wp + 0x5c, &d5c, 4); mk::safe_read(wp + 0x74, &cnt, 4); mk::safe_read(wp + 0x18, &k18, 4); mk::safe_read(wp + 0x1c, &k1c, 4);
            if (d58 || d5c) { dep++; if (shown_dep < 25) { shown_dep++; mk_log("P13 D wing %p key={%d,%d} deployment@0x58={%d,%d} count@0x74=%d", (void *)wp, k18, k1c, d58, d5c, cnt); } }
        }
        mk_log("P13 D wings with non-zero deployment: %d", dep);
    }
    // Exact link found by the reverse-reference scan: a CAirWing holds its CAirBase key at +0x78 and the CCountryAirContainer pointer at +0x80.
    {
        struct WI { uint64_t wp; uint64_t basekey, cptr; int32_t cnt; }; std::vector<WI> wi;
        for (auto wp : wings) { uint64_t vt0 = 0; rq(wp, &vt0); if (vt0 != VT_WING + s) continue; WI w; w.wp = wp; rq(wp + 0x78, &w.basekey); rq(wp + 0x80, &w.cptr); w.cnt = -1; mk::safe_read(wp + 0x74, &w.cnt, 4); wi.push_back(w); }
        int linked = 0, shown_l = 0, ships_with = 0;
        for (auto &c : cand) {
            uint64_t K = 0; rq(c.cont + 8, &K); if (!K) continue; int m = 0, tot = 0;
            for (auto &w : wi) if (w.basekey == K) { m++; tot += w.cnt > 0 ? w.cnt : 0; linked++; }
            if (m) { ships_with++; if (shown_l < 40) { shown_l++; mk_log("P13 L ship '%s' airbase=%p key=%016llx: %d wings, total count@0x74=%d", c.name.c_str(), (void *)c.cont, (unsigned long long)K, m, tot); } }
        }
        mk_log("P13 L linked wings=%d ships_with_wings=%d (of %zu real wings)", linked, ships_with, wi.size());
        int rawn = 0; for (auto &c : cand) { if (rawn >= 3) break; uint64_t K = 0; rq(c.cont + 8, &K); for (auto &w : wi) if (w.basekey == K && K && rawn < 3) { rawn++; mk_log("P13 L wing %p of '%s' count@0x74=%d", (void *)w.wp, c.name.c_str(), w.cnt); raw("linkedwing", w.wp, 0x200); } }
    }
    // CShip `equipment` (+0x40, save token 0x2f4e): assumed to be a stock-style map like the country stockpile (flat array at +0x20, count at +0x2c,
    // 16-byte entries {equipment*, int64 amount x100000}); log it for the USA SSBN/SSGN ships, plus raw bytes to correct the layout offline.
    {
        int n = 0; for (auto &c : cand) {
            bool us = c.name.rfind("USS", 0) == 0 && (c.name.find("SSBN") != std::string::npos || c.name.find("SSGN") != std::string::npos);
            if (!us || n >= 12) continue; n++;
            uint64_t base = c.sp + 0x40; uint64_t arr = 0; int cnt = 0, cap = 0; rq(base + 0x20, &arr); mk::safe_read(base + 0x2c, &cnt, 4); mk::safe_read(base + 0x28, &cap, 4);
            mk_log("P13 E ship '%s' equipment map @%p: data=%p count=%d cap=%d", c.name.c_str(), (void *)base, (void *)arr, cnt, cap);
            if (n <= 3) raw("shipequip", base, 0x80);
            for (int i = 0; i < cnt && i < 10 && pl(arr); i++) {
                uint64_t e[2] = {0, 0}; if (!mk::safe_read(arr + 16 * (uint64_t)i, e, 16)) break;
                mk_log("P13 E   [%d] equipment=%p vt=0x%llx amount=%.2f raw=%llx", i, (void *)e[0], vt_of(e[0]), (int64_t)e[1] / 100000.0, (unsigned long long)e[1]);
            }
        }
    }
    // Deep dump of the CAirBase (ship+0x6f8) and its CCountryAirContainer(133) for the user's ships with missiles assigned, plus an Ohio for contrast.
    {
        int n = 0; for (auto &c : cand) {
            bool tgt = c.name.find("District of Columbia") != std::string::npos || c.name.find("SSBN-826") != std::string::npos || c.name.find("Wisconsin") != std::string::npos || c.name.find("USS Ohio") != std::string::npos;
            if (!tgt || n >= 4) continue; n++;
            mk_log("P13 V ===== '%s' ship=%p airbase=%p", c.name.c_str(), (void *)c.sp, (void *)c.cont);
            deep_dump("airbase", c.cont, 0x100, 40);
            uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4); uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
            if (pl(cc)) deep_dump("ccont", cc, 0x100, 40, 3);
        }
    }
    // Per-ship missile pool: ship -> CAirBase(+0x6f8) -> slot[133] CCountryAirContainer -> +0xb8 vector -> CAirWingPool (vtable 0x1034ac6c0)
    // -> 5 vectors of CAirWing* at +0x28,+0x78,+0xc8,+0x118,+0x168 (data ptr at +off, int count at +off+0xc). Sum the wing counts at +0x74.
    {
        static const int offs[5] = {0x28, 0x78, 0xc8, 0x118, 0x168}; int with_pool = 0, shown_q = 0;
        for (auto &c : cand) {
            if (c.name.rfind("USS", 0) != 0) continue;
            uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4); uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
            if (!pl(cc)) continue;
            uint64_t pd = 0; int pn = 0; rq(cc + 0xb8, &pd); mk::safe_read(cc + 0xc4, &pn, 4);
            if (pn < 1 || pn > 16 || !pl(pd)) continue;
            for (int pi = 0; pi < pn; pi++) {
                uint64_t pool = 0; if (!rq(pd + 8 * (uint64_t)pi, &pool) || !pl(pool) || vt_of(pool) != 0x1034ac6c0ULL) continue; with_pool++;
                if (shown_q >= 40) continue; shown_q++;
                char line[400]; int len = snprintf(line, sizeof line, "P13 Q ship '%s' pool=%p:", c.name.c_str(), (void *)pool);
                for (int v = 0; v < 5; v++) {
                    uint64_t d = 0; int n = 0; rq(pool + offs[v], &d); mk::safe_read(pool + offs[v] + 0xc, &n, 4); int nonnull = 0; long sum = 0;
                    for (int i = 0; i < n && i < 4096 && pl(d); i++) { uint64_t wp = 0; if (!rq(d + 8 * (uint64_t)i, &wp) || !pl(wp)) continue; nonnull++; int cnt = 0; mk::safe_read(wp + 0x74, &cnt, 4); if (cnt > 0 && cnt < 1000000) sum += cnt; }
                    len += snprintf(line + len, sizeof line - len, " v%d[n=%d nonnull=%d sum=%ld]", v, n, nonnull, sum);
                }
                mk_log("%s", line);
            }
        }
        mk_log("P13 Q USA ships with an air-wing pool: %d", with_pool);
    }
    // P18: the missile variant of each wing in the pools of the user's missile ships (find CEquipmentVariant keys inside the wing and dump the variant stat array),
    // plus the raw bytes around the ship's experience field.
    {
        typedef void *(*lk_fn)(const void *key); const uint64_t VT_VARIANT = 0x10357de88ULL + s; int nships = 0;
        for (auto &c : cand) {
            bool tgt = c.name.find("District of Columbia") != std::string::npos || c.name.find("Wisconsin") != std::string::npos || c.name.find("Groton") != std::string::npos || c.name.find("Balao") != std::string::npos || c.name.find("Tench") != std::string::npos;
            if (!tgt || nships >= 5) continue; nships++;
            mk_log("P18 ===== '%s' ship=%p", c.name.c_str(), (void *)c.sp);
            raw("shipexp", c.sp + 0x6b0, 0x60);
            uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4);
            uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
            uint64_t pd = 0; int pn = 0; if (pl(cc)) { rq(cc + 0xb8, &pd); mk::safe_read(cc + 0xc4, &pn, 4); }
            if (pn < 1 || !pl(pd)) continue;
            uint64_t pool = 0; rq(pd, &pool); if (!pl(pool)) continue;
            uint64_t wd = 0; int wn = 0; rq(pool + 0x28, &wd); mk::safe_read(pool + 0x34, &wn, 4); int shown_w = 0;
            for (int i = 0; i < wn && i < 4096 && pl(wd) && shown_w < 6; i++) {
                uint64_t wp = 0; int cnt = 0; if (!rq(wd + 8 * (uint64_t)i, &wp) || !pl(wp)) continue; mk::safe_read(wp + 0x74, &cnt, 4); if (cnt <= 0) continue; shown_w++;
                uint64_t arr = 0; int ec = 0; rq(wp + 0x1c8 + 0x20, &arr); mk::safe_read(wp + 0x1c8 + 0x2c, &ec, 4);
                mk_log("P18   wing %p count=%d equipment map @+0x1c8: data=%p n=%d", (void *)wp, cnt, (void *)arr, ec);
                for (int e = 0; e < ec && e < 4 && pl(arr); e++) {
                    uint64_t en[2] = {0, 0}; if (!mk::safe_read(arr + 16 * (uint64_t)e, en, 16)) break; uint64_t vt = 0; rq(en[0], &vt);
                    std::string stats; if (pl(en[0]) && vt == VT_VARIANT) for (int si = 0; si < 90; si++) { int64_t v = 0; if (!mk::safe_read(en[0] + 0x108 + 8 * si, &v, 8)) break; if (v) { char b[40]; snprintf(b, sizeof b, " [%d]=%.2f", si, v / 100000.0); stats += b; } }
                    mk_log("P18     [%d] equipment=%p vt=0x%llx amount=%.2f variant stats(nonzero):%s", e, (void *)en[0], vt_of(en[0]), (int64_t)en[1] / 100000.0, stats.c_str());
                }
            }
        }
    }
    // P21 (surface VLS probe, read-only): items A, C, D, G of plans/surface-vls-plan.md.
    {
        int shown = 0, sub_l = 0, surf_l = 0, car = 0;
        for (auto &c : cand) {
            uint32_t f5f0 = 0, f5f4 = 0; uint8_t f5f2 = 0; mk::safe_read(c.sp + 0x5f0, &f5f0, 4); mk::safe_read(c.sp + 0x5f4, &f5f4, 4); mk::safe_read(c.sp + 0x5f2, &f5f2, 1);
            bool sub = f5f0 & 0x80, launcher = f5f4 & 0x20, carrier = f5f2 & 0x40;
            { int32_t n = 0; uint64_t arr = 0; if (!launcher && mk::safe_read(c.sp + 0x40 + 0x2c, &n, 4) && rq(c.sp + 0x40 + 0x20, &arr) && n >= 1 && n <= 256 && pl(arr)) for (int i = 0; i < n; i++) { uint64_t ent[2] = {0, 0}, m = 0; if (!mk::safe_read(arr + 16 * (uint64_t)i, ent, 16) || !pl(ent[0]) || !rq(ent[0] + 0x3f8, &m)) break; if ((m & 0x2000000000ULL) && (int64_t)ent[1] > 0) { launcher = true; break; } } }
            int64_t t71 = 0, t73 = 0; rq(c.sp + 0x108 + 8 * 71, (uint64_t *)&t71); rq(c.sp + 0x108 + 8 * 73, (uint64_t *)&t73);
            if (sub && launcher) { sub_l++; continue; }
            if (!launcher && !carrier && t71 <= 0 && t73 <= 0) continue; if (launcher) surf_l++; if (carrier) car++;
            if (shown >= 80) continue; shown++;
            int32_t cap = 0, kind = -1; uint64_t mask = 0; mk::safe_read(c.cont + 0x78, &cap, 4); mk::safe_read(c.cont + 0x7c, &kind, 4); rq(c.cont + 0x88, &mask);
            int64_t s71 = 0, s72 = 0, s73 = 0, s31 = 0, v71 = 0, v72 = 0, v73 = 0, v31 = 0; rq(c.sp + 0x108 + 8 * 71, (uint64_t *)&s71); rq(c.sp + 0x108 + 8 * 72, (uint64_t *)&s72); rq(c.sp + 0x108 + 8 * 73, (uint64_t *)&s73); rq(c.sp + 0x108 + 8 * 31, (uint64_t *)&s31);
            uint64_t var = 0; rq(c.sp + 0x88, &var); if (pl(var)) { rq(var + 0x108 + 8 * 71, (uint64_t *)&v71); rq(var + 0x108 + 8 * 72, (uint64_t *)&v72); rq(var + 0x108 + 8 * 73, (uint64_t *)&v73); rq(var + 0x108 + 8 * 31, (uint64_t *)&v31); }
            uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4); uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
            uint64_t pd = 0; int pn = 0; if (pl(cc)) { rq(cc + 0xb8, &pd); mk::safe_read(cc + 0xc4, &pn, 4); }
            long missiles = 0; int nw = 0; if (pn >= 1 && pl(pd)) { uint64_t pool = 0; rq(pd, &pool); uint64_t wd = 0; int wn = 0; if (pl(pool)) { rq(pool + 0x28, &wd); mk::safe_read(pool + 0x34, &wn, 4); for (int i = 0; i < wn && i < 4096 && pl(wd); i++) { uint64_t wp = 0; int cnt = 0; if (!rq(wd + 8 * (uint64_t)i, &wp) || !pl(wp)) continue; mk::safe_read(wp + 0x74, &cnt, 4); if (cnt > 0) { missiles += cnt; nw++; } } } }
            mk_log("P21 A/G '%s' sub=%d launcher=%d carrier=%d | airbase kind=%d cap=%d mask=%llx | ship stats [71]=%.2f [72]=%.2f [73]=%.2f AA[31]=%.2f | variant stats [71]=%.2f [72]=%.2f [73]=%.2f AA[31]=%.2f | pool entries=%d wings with missiles=%d missiles=%ld",
                   c.name.c_str(), sub, launcher, carrier, kind, cap, (unsigned long long)mask, s71 / 1e5, s72 / 1e5, s73 / 1e5, s31 / 1e5, v71 / 1e5, v72 / 1e5, v73 / 1e5, v31 / 1e5, pn, nw, missiles);
        }
        // U1: pool groups of a few USS ships (UI plan 7.3 b): sub-unit definition pointer, its type mask (+0x570), wing count and the first wing's variant masks.
        {
            int shown_u = 0; for (auto &c : cand) {
                if (c.name.rfind("USS", 0) != 0 || shown_u >= 8) continue; uint32_t f5f4 = 0; uint8_t f5f2 = 0; mk::safe_read(c.sp + 0x5f4, &f5f4, 4); mk::safe_read(c.sp + 0x5f2, &f5f2, 1); if (!(f5f4 & 0x20) && !(f5f2 & 0x40) && c.name.find("DDG") == std::string::npos) continue; shown_u++;
                uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4); uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
                uint64_t pd = 0; int pn = 0; if (pl(cc)) { rq(cc + 0xb8, &pd); mk::safe_read(cc + 0xc4, &pn, 4); }
                mk_log("P26 U1 ship '%s' %p base kind/mask: pools=%d", c.name.c_str(), (void *)c.sp, pn);
                for (int pi = 0; pi < pn && pi < 12 && pl(pd); pi++) { uint64_t pool = 0; if (!rq(pd + 8 * (uint64_t)pi, &pool) || !pl(pool)) continue; uint64_t def = 0; rq(pool + 0x20, &def); uint64_t m570 = 0; if (pl(def)) rq(def + 0x570, &m570);
                    uint64_t wd = 0; int wn = 0; rq(pool + 0x28, &wd); mk::safe_read(pool + 0x34, &wn, 4); long sum = 0; int nz = 0; uint64_t fv = 0; uint64_t f3f8 = 0, f558 = 0, f560 = 0;
                    for (int i = 0; i < wn && i < 4096 && pl(wd); i++) { uint64_t wp = 0; int cnt = 0; if (!rq(wd + 8 * (uint64_t)i, &wp) || !pl(wp)) continue; mk::safe_read(wp + 0x74, &cnt, 4); sum += cnt; if (cnt > 0) nz++;
                        if (!fv) { uint64_t arr = 0; int ec = 0; if (rq(wp + 0x1c8 + 0x20, &arr) && mk::safe_read(wp + 0x1c8 + 0x2c, &ec, 4) && ec >= 1 && pl(arr)) { uint64_t en[2] = {0, 0}; if (rq(arr, &en[0]) && pl(en[0])) { fv = en[0]; rq(fv + 0x3f8, &f3f8); rq(fv + 0x558, &f558); rq(fv + 0x560, &f560); } } } }
                    mk_log("P26 U1   pool %d: def=%p def+0x570=%llx wings=%d (non-empty %d) planes/missiles=%ld | first variant %p +0x3f8=%llx +0x558=%llx +0x560=%llx", pi, (void *)def, (unsigned long long)m570, wn, nz, sum, (void *)fv, (unsigned long long)f3f8, (unsigned long long)f558, (unsigned long long)f560); } }
        }
        mk_log("P21 summary: submarine launchers=%d, SURFACE launchers=%d, carriers (non-sub)=%d, shown=%d", sub_l, surf_l, car, shown);
        // H: ships WITHOUT an air base (+0x6f8 null) that the game's IsCarrier / launcher tests would still select (crash FUN_100acdf00 -> FUN_1009e9ee0 dereferences the base)
        {
            int nb = 0, nbad = 0, shownb = 0;
            for (auto sp : ships) { uint64_t cont = 0; rq(sp + 0x6f8, &cont); if (pl(cont)) continue; nb++;
                uint32_t f5f0 = 0, f5f4 = 0; uint8_t f5f2 = 0; mk::safe_read(sp + 0x5f0, &f5f0, 4); mk::safe_read(sp + 0x5f4, &f5f4, 4); mk::safe_read(sp + 0x5f2, &f5f2, 1);
                bool launcher = f5f4 & 0x20, carrier = f5f2 & 0x40; int32_t n = 0; uint64_t arr = 0;
                if (!launcher && mk::safe_read(sp + 0x40 + 0x2c, &n, 4) && rq(sp + 0x40 + 0x20, &arr) && n >= 1 && n <= 256 && pl(arr)) for (int i = 0; i < n; i++) { uint64_t ent[2] = {0, 0}, m = 0; if (!mk::safe_read(arr + 16 * (uint64_t)i, ent, 16) || !pl(ent[0]) || !rq(ent[0] + 0x3f8, &m)) break; if ((m & 0x2000000000ULL) && (int64_t)ent[1] > 0) { launcher = true; break; } }
                if (!launcher && !carrier) continue; nbad++; if (shownb >= 25) continue; shownb++;
                uint64_t nm = 0; rq(sp + 0x7c8, &nm); int64_t s71 = 0, s73 = 0; rq(sp + 0x108 + 8 * 71, (uint64_t *)&s71); rq(sp + 0x108 + 8 * 73, (uint64_t *)&s73);
                mk_log("P21 H ship %p '%s' has NO air base but launcher=%d carrier=%d sub=%d stats[71]=%.0f [73]=%.0f", (void *)sp, pl(nm) ? rstr(nm + 0x58).c_str() : "", launcher, carrier, (f5f0 & 0x80) ? 1 : 0, s71 / 1e5, s73 / 1e5); }
            mk_log("P21 H summary: ships without air base=%d, of which launcher/carrier by the game's tests=%d (of %zu ships)", nb, nbad, ships.size());
        }
        // D2: find SAM-like variants in memory (naval_strike_attack [47] between 0.5 and 3): dump all nonzero stats once per distinct signature
        {
            std::vector<uint64_t> vs, tmp; uint64_t sc = 0; scan_vtables(0x10357de88ULL + s, VT_WING + s, vs, tmp, 20000, sc); std::set<std::string> seen; int shown2 = 0;
            for (auto v : vs) { int64_t s47 = 0; int64_t s74 = 0; rq(v + 0x108 + 8 * 74, (uint64_t *)&s74); if (!rq(v + 0x108 + 8 * 47, (uint64_t *)&s47) || !((s74 >= 300000000LL && s74 < 3000000000LL) || (s47 >= 50000 && s47 <= 300000 && s74 >= 100000000LL))) continue;
                std::string st; for (int si = 0; si < 90; si++) { int64_t x = 0; if (!mk::safe_read(v + 0x108 + 8 * si, &x, 8)) break; if (x) { char b[40]; snprintf(b, sizeof b, " [%d]=%.2f", si, x / 1e5); st += b; } }
                if (shown2 >= 12 || !seen.insert(st).second) continue; shown2++; uint64_t fl = 0; rq(v + 0x3f8, &fl); mk_log("P21 D2 variant %p flags@0x3f8=%llx stats:%s", (void *)v, (unsigned long long)fl, st.c_str()); }
            mk_log("P21 D2 variants scanned=%zu", vs.size());
        }
        // D: stockpile equipment stats of every entry with stock (SAM / strike variants): nonzero stat indexes
        int pc = mk::player_country();
        if (pc > 0) {
            typedef void *(*country_fn)(const int *id); void *cp = ((country_fn)(uintptr_t)(0x101277ac0 + s))(&pc); uint64_t E = 0;
            if (cp && rq((uintptr_t)cp + 0xd10, &E) && pl(E)) {
                uint64_t sa = 0; int sn = 0; rq(E + 0x200 + 0x20, &sa); mk::safe_read(E + 0x200 + 0x2c, &sn, 4); int dn = 0;
                for (int i = 0; i < sn && i < 100000 && pl(sa) && dn < 40; i++) {
                    uint64_t en[2] = {0, 0}; if (!mk::safe_read(sa + 16 * (uint64_t)i, en, 16) || !pl(en[0]) || (int64_t)en[1] <= 0) continue; uint64_t vt = 0; rq(en[0], &vt); if (vt != 0x10357de88ULL + s) continue;
                    int64_t s47 = 0, s31 = 0; rq(en[0] + 0x108 + 8 * 47, (uint64_t *)&s47); rq(en[0] + 0x108 + 8 * 31, (uint64_t *)&s31);
                    uint64_t flags = 0; rq(en[0] + 0x3f8, &flags);
                    bool interesting = s47 != 0 || s31 != 0 || (flags & 0x2000000000ULL); if (!interesting) continue; dn++;
                    std::string st; for (int si = 0; si < 90; si++) { int64_t v = 0; if (!mk::safe_read(en[0] + 0x108 + 8 * si, &v, 8)) break; if (v) { char b[40]; snprintf(b, sizeof b, " [%d]=%.2f", si, v / 1e5); st += b; } }
                    mk_log("P21 D stock equipment=%p stock=%.0f flags@0x3f8=%llx stats:%s", (void *)en[0], (int64_t)en[1] / 1e5, (unsigned long long)flags, st.c_str());
                }
                mk_log("P21 D stock entries=%d, logged=%d", sn, dn);
            }
        }
    }
    int wshown = 0, wnonzero = 0;
    for (size_t i = 0; i < wings.size(); i++) {
        uint64_t wp = wings[i]; int32_t c74 = 0, c208 = 0, d58 = 0, d5c = 0; uint64_t eq = 0;
        mk::safe_read(wp + 0x74, &c74, 4); mk::safe_read(wp + 0x208, &c208, 4); mk::safe_read(wp + 0x58, &d58, 4); mk::safe_read(wp + 0x5c, &d5c, 4); rq(wp + 0x1c8, &eq);
        if (c74 > 0 || c208 > 0) wnonzero++;
        if (wshown >= 30 || !(c74 > 0 || c208 > 0)) continue; wshown++;
        mk_log("P13 wing %p count@0x74=%d count@0x208=%d deploy@0x58=%d @0x5c=%d equipment@0x1c8=%p vt=0x%llx", (void *)wp, c74, c208, d58, d5c, (void *)eq, vt_of(eq));
        if (wshown <= 4) raw("wing", wp, 0x80);
    }
    mk_log("P13 summary: ships=%zu with_container=%d with_non_empty_slots=%d shown=%d; wings=%zu with_count>0=%d shown=%d", ships.size(), with_cont, with_slots, shown, wings.size(), wnonzero, wshown);
    // Reverse references to the first Ohio-class ships: who points at the ship, its CAirBase, its CCountryAirContainer, or holds their keys?
    {
        std::vector<uint64_t> needles; std::vector<std::string> nlabel; int nships = 0;
        for (auto &c : cand) {
            if (nships >= 6) break; if (c.name.rfind("USS", 0) != 0 || (c.name.find("SSBN-82") == std::string::npos && c.name.find("District of Columbia") == std::string::npos && c.name.find("Wisconsin") == std::string::npos)) continue; nships++;
            uint64_t skey = 0, bkey = 0; rq(c.sp + 8, &skey); rq(c.cont + 8, &bkey);
            uint64_t slots = 0; int sc = 0; rq(c.cont + 0x30, &slots); mk::safe_read(c.cont + 0x3c, &sc, 4); uint64_t cc = 0; if (sc > 133 && pl(slots)) rq(slots + 8 * 133, &cc);
            uint64_t cckey = 0; if (pl(cc)) rq(cc + 8, &cckey);
            mk_log("P13 R target '%s' ship=%p key=%016llx airbase=%p key=%016llx country-container=%p key=%016llx", c.name.c_str(), (void *)c.sp, (unsigned long long)skey, (void *)c.cont, (unsigned long long)bkey, (void *)cc, (unsigned long long)cckey);
            const uint64_t v[6] = {c.sp, skey, c.cont, bkey, cc, cckey}; const char *l[6] = {"ship-ptr", "ship-key", "airbase-ptr", "airbase-key", "ccont-ptr", "ccont-key"};
            for (int k = 0; k < 6; k++) { if (!v[k]) continue; needles.push_back(v[k]); nlabel.push_back(std::string(c.name) + ":" + l[k]); }
        }
        std::vector<RefHit> hits; scan_refs(needles, hits, 400);
        mk_log("P13 R %zu reference hits for %zu needles", hits.size(), needles.size());
        std::vector<int> per(needles.size(), 0);
        for (auto &h : hits) {
            if (per[h.needle]++ >= 8) continue;
            // inspect the 0x100 bytes before the hit for a vtable pointer (object start), log context
            uint64_t base = h.addr - 0x80; uint64_t q[16]; bool got = mk::safe_read(base, q, sizeof q);
            unsigned long long vtb = 0; long vtoff = 0;
            if (got) for (int k = 15; k >= 0; k--) if (in_bin(q[k]) && vt_of(base + 8 * k)) { vtb = vt_of(base + 8 * k); vtoff = (long)(h.addr - (base + 8 * k)); break; }
            mk_log("P13 R hit %s at %p; nearest preceding vtable-object vt=0x%llx at -0x%lx", nlabel[h.needle].c_str(), (void *)h.addr, vtb, vtoff);
        }
    }
    snprintf(summary, summary_sz, "mk_wings: %zu ships (%d with container, %d with non-empty slots), %zu wings (%d with count>0). See modkit.log (P13).", ships.size(), with_cont, with_slots, wings.size(), wnonzero);
}

// mk_find: verifies the temporary China test scenario (history/units/MK_TEST_CHI.txt): lists ships whose name contains "MK Test" (carriers) and counts memory hits of the strike-wing name.
static size_t count_bytes(const char *needle, size_t cap, std::vector<uint64_t> *where) {
    size_t n = strlen(needle), hits = 0; const size_t CH = 4u << 20; uint8_t *buf = (uint8_t *)malloc(CH + n); if (!buf) return 0;
    mach_vm_address_t addr = 0; natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0; vm_region_submap_info_data_64_t info; mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }
        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) && (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
            mach_vm_size_t want = addr + size - p < CH ? addr + size - p : CH, got = 0;
            if (mach_vm_read_overwrite(mach_task_self(), p, want, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want) continue;
            for (size_t o = 0; o + n <= want; o++) if (buf[o] == (uint8_t)needle[0] && !memcmp(buf + o, needle, n)) { hits++; if (where && where->size() < cap) where->push_back(p + o); }
        }
        addr += size;
    }
    free(buf); return hits;
}
static void do_find(char *sum, size_t sumsz) {
    uintptr_t s = mk_slide(); std::vector<uint64_t> ships, wings; uint64_t scanned = 0; scan_vtables(VT_SHIP + s, VT_WING + s, ships, wings, 20000, scanned);
    int found = 0, carriers = 0;
    for (auto sp : ships) { uint64_t nm = 0; rq(sp + 0x7c8, &nm); if (!pl(nm)) continue; std::string name = rstr(nm + 0x58); if (name.find("MK Test") == std::string::npos) continue; found++;
        uint64_t cont = 0; rq(sp + 0x6f8, &cont); uint8_t f5f2 = 0; mk::safe_read(sp + 0x5f2, &f5f2, 1); if (f5f2 & 0x40) carriers++;
        mk_log("P23 ship %p '%s' airbase=%p carrier-flag=%d", (void *)sp, name.c_str(), (void *)cont, (f5f2 & 0x40) ? 1 : 0); }
    { int at547 = 0, n48 = 0; std::string lst;
      for (auto wp : wings) { uint64_t vt0 = 0; rq(wp, &vt0); if (vt0 != VT_WING + s) continue; int32_t d58 = 0, d5c = 0, c = 0; mk::safe_read(wp + 0x58, &d58, 4); mk::safe_read(wp + 0x5c, &d5c, 4); mk::safe_read(wp + 0x74, &c, 4);
        if (d58 == 547 || d5c == 547) { at547++; if (c == 48) n48++; char b[24]; snprintf(b, sizeof b, " %d", c); if (lst.size() < 200) lst += b; } }
      mk_log("P23 wings deployed at state 547 (Beijing): %d (with exactly 48 planes: %d); plane counts:%s | wing objects scanned: %zu", at547, n48, lst.c_str(), wings.size()); }
    std::vector<uint64_t> w; size_t wh = count_bytes("MK Test 1st Strike Wing", 20, &w); size_t wh2 = count_bytes("MK Test Carrier 1", 20, nullptr);
    mk_log("P23 summary: ships=%zu, named 'MK Test': %d (carrier flag: %d); memory hits for the wing name: %zu, for 'MK Test Carrier 1': %zu", ships.size(), found, carriers, wh, wh2);
    snprintf(sum, sumsz, "mk_find: %d ship(s) named 'MK Test' (carriers %d); wing-name hits %zu; see modkit.log, P23", found, carriers, wh);
}
MK_COMMAND(find, "mk_find", "Research: looks for the China test scenario (ships named 'MK Test ...' and the strike-wing name) in memory; see modkit.log, lines P23.", mk::NoArgs) {
    char sum[300]; do_find(sum, sizeof sum); reply.say("%s", sum);
}
MK_COMMAND(wings, "mk_wings", "Research: finds ships and air wings in memory and dumps carrier air-wing data (read-only; see modkit.log, lines P13).", mk::NoArgs) {
    char sum[400]; do_dump(sum, sizeof sum); reply.say("%s", sum);
}
// Automatic run (no console needed): when MK_AUTO_WINGS=1, a background thread waits until a game is running (player country set and the clock
// advancing), lets it settle, then performs the same read-only dump once and logs "P13 AUTO done". Only guarded reads, no game calls.
#include <pthread.h>
#include <unistd.h>
static void *auto_thread(void *) {
    const char *e = getenv("MK_AUTO_WINGS"); if (!e || strcmp(e, "1")) return nullptr;
    for (int i = 0; i < 900; i++) { sleep(2); if (mk::player_country() > 0 && mk::hours() > 0) break; }
    if (mk::player_country() <= 0) { mk_log("P13 AUTO: no game started, giving up"); return nullptr; }
    sleep(25);
    char sum[400]; do_dump(sum, sizeof sum); mk_log("P13 AUTO done: %s", sum); return nullptr;
}
// MK_AUTO_FIND=1: once the game clock has advanced 30+ hours since the first reading (the test OOB loads on the first daily tick), run the China-scenario check once and log P23.
static void *auto_find_thread(void *) {
    for (int i = 0; i < 900; i++) { sleep(2); if (mk::player_country() > 0 && mk::hours() > 0) break; }
    int32_t h0 = mk::hours(); for (int i = 0; i < 1800; i++) { sleep(2); if (mk::hours() >= h0 + 30) break; }
    sleep(5); char sum[300]; do_find(sum, sizeof sum); mk_log("P23 AUTO done: %s", sum); return nullptr;
}
__attribute__((constructor)) static void auto_find_start() { pthread_t t; if (getenv("MK_AUTO_FIND") && pthread_create(&t, nullptr, auto_find_thread, nullptr) == 0) pthread_detach(t); }
__attribute__((constructor)) static void auto_start() { pthread_t t; if (getenv("MK_AUTO_WINGS") && pthread_create(&t, nullptr, auto_thread, nullptr) == 0) pthread_detach(t); }
