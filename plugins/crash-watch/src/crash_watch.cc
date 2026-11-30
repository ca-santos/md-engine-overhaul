// Logging only. See README.md of this plugin.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <atomic>
#include <algorithm>
#include <malloc/malloc.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include <set>
#include <utility>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ucontext.h>
#include <unistd.h>
#include "mk_sdk.h"

static int g_fd = -1;
static struct sigaction g_old[4];
static const int SIGS[4] = {SIGSEGV, SIGBUS, SIGABRT, SIGILL};
static thread_local uintptr_t t_self = 0, t_variant = 0;

static void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void out(const char *fmt, ...) {
    char buf[1024]; va_list ap; va_start(ap, fmt); int n = vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    if (n < 0) return; if (n > (int)sizeof buf - 1) n = sizeof buf - 1;
    static std::atomic<long> written{0};   // hard cap: a looping handler once wrote 430 MB
    if (g_fd >= 0 && written.load() < (8L << 20)) { written += n + 1; (void)!write(g_fd, buf, n); (void)!write(g_fd, "\n", 1); }
    mk_log("P60 %s", buf);
}
static void backtrace_out(const char *tag) {
    void *fr[24]; int n = backtrace(fr, 24); uintptr_t sl = mk_slide();
    for (int i = 0; i < n; i++) out("%s frame %d unslid=0x%llx", tag, i, (unsigned long long)((uintptr_t)fr[i] - sl));
}
static std::string rd_str(uintptr_t p) {   // libc++ std::string at p (SSO aware); empty when unreadable
    uint8_t b0 = 0; if (!mk::safe_read(p, &b0, 1)) return "";
    char tmp[96] = {0};
    if (b0 & 1) { uintptr_t d = 0; uint64_t sz = 0; if (!mk::safe_read(p + 16, &d, 8) || !mk::safe_read(p + 8, &sz, 8) || !d) return ""; if (sz > 90) sz = 90; if (!mk::safe_read(d, tmp, sz)) return ""; }
    else { size_t sz = b0 >> 1; if (sz > 22) sz = 22; if (!mk::safe_read(p + 1, tmp, sz)) return ""; }
    return tmp;
}

// ---- sub-unit lookup, replica of FUN_1009f7570 (read only) ----------------------------------------------------------------
template <class T> static bool rd(uintptr_t a, T &v) { return mk::safe_read(a, &v, sizeof v); }
static uintptr_t country_of(uintptr_t unit) {
    uintptr_t gs = mk::game_state(); int idx = 0; if (!gs || !rd(unit + 0x90, idx)) return 0;
    uintptr_t arr = 0; if (!rd(gs + 0x2d8, arr)) return 0;
    long slot = 0;
    if (idx != 0) { uintptr_t tbl = 0; int m = 0; if (!rd(gs + 0x308, tbl) || !rd(tbl + (uintptr_t)idx * 4, m)) return 0; slot = m; }
    uintptr_t c = 0; rd(arr + (uintptr_t)slot * 8, c); return c;
}
static std::string ident_at(uintptr_t p) { std::string s1 = rd_str(p); if (s1.size() < 4) return ""; for (char c : s1) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return ""; return s1; }
static long need_count(uintptr_t entry, uintptr_t arch) {   // FUN_1011e64d0(entry + 0x2f8, arch)
    uintptr_t root = 0; if (!rd(arch + 0x4f8, root)) return -1; char f = 0; if (!rd(root + 0xc, f) || !f) return 0;
    uintptr_t m = entry + 0x2f8, data = 0; unsigned n = 0; if (!rd(m + 8, data) || !rd(m + 0x14, n)) return -1;
    for (unsigned i = 0; i < n && i < 512; i++) { uintptr_t k = 0, v = 0; if (!rd(data + i * 16, k) || !rd(data + i * 16 + 8, v)) return -1; if (k == root) return (long)v; }
    return 0;
}
// Returns the number of entries that would match; logs the country's sub-unit list when log_all or nothing matches.
static int analyze(const char *tag, uintptr_t unit, uintptr_t variant, bool log_all) {
    uintptr_t country = country_of(unit), arch = 0, mask = 0; rd(variant + 0x3e0, arch); rd(variant + 0x3f8, mask);
    uintptr_t list = 0, data = 0; int n = 0;
    if (country) { rd(country + 0xd18, list); if (list) { rd(list + 0x20, data); rd(list + 0x2c, n); } }
    std::string ctag; for (uintptr_t off = 0; country && off < 0x200 && ctag.empty(); off += 4) { unsigned w = 0; if (!rd(country + off, w)) break; char a = w & 0xff, b = (w >> 8) & 0xff, c = (w >> 16) & 0xff; if (a >= 'A' && a <= 'Z' && b >= 'A' && b <= 'Z' && c >= 'A' && c <= 'Z' && (w >> 24) == 0) { ctag = std::string() + a + b + c; ctag += "@+0x" ; char t[8]; snprintf(t, 8, "%zx", (size_t)off); ctag += t; } }
    int match = 0, shown = 0;
    for (int i = 0; i < n && i < 256; i++) {
        uintptr_t e = 0; if (!rd(data + (uintptr_t)i * 8, e) || !e) continue;
        char act = 0; uintptr_t em = 0; rd(e + 0x587, act); rd(e + 0x570, em);
        long need = need_count(e, arch); bool mm = (em & mask) != 0; bool ok = act && mm && need > 0; if (ok) match++;
        if (log_all && (mm || need > 0) && shown < 24) { shown++; std::string nm; uintptr_t o = 0; for (o = 0; o < 0x300 && nm.empty(); o += 8) nm = ident_at(e + o);
            out("%s   entry %d %s active=%d mask=0x%llx mask_match=%d need=%ld%s", tag, i, nm.c_str(), (int)act, (unsigned long long)em, (int)mm, need, ok ? " MATCH" : ""); }
    }
    if (log_all || match == 0) out("%s country=%p tag?=%s sub_units=%d matching=%d variant_mask=0x%llx archetype=\"%s\"", tag, (void *)country, ctag.c_str(), n, match, (unsigned long long)mask, rd_str(arch + 0x10).c_str());
    return match;
}
static void describe_variant(const char *tag, uintptr_t v) {
    uintptr_t arch = 0; uint64_t mask = 0; mk::safe_read(v + 0x3e0, &arch, 8); mk::safe_read(v + 0x3f8, &mask, 8);
    out("%s variant=%p arch_ptr=%p mask=0x%llx", tag, (void *)v, (void *)arch, (unsigned long long)mask);
    for (uintptr_t off = 0; off <= 0x60 && arch; off += 8) {
        uintptr_t q = 0; if (!mk::safe_read(arch + off, &q, 8)) break;
        std::string s1 = rd_str(arch + off); bool ok = s1.size() > 3;
        for (char c : s1) if (c < 32 || c > 126) ok = false;
        if (ok) out("%s   arch+0x%zx string \"%s\"", tag, (size_t)off, s1.c_str());
        else out("%s   arch+0x%zx q=0x%llx", tag, (size_t)off, (unsigned long long)q);
    }
    for (uintptr_t off = 0; off <= 0x40; off += 8) { uintptr_t q = 0; if (mk::safe_read(v + off, &q, 8)) { std::string s1 = rd_str(v + off); bool ok = s1.size() > 3; for (char c : s1) if (c < 32 || c > 126) ok = false; if (ok) out("%s   variant+0x%zx string \"%s\"", tag, (size_t)off, s1.c_str()); } }
}
static void on_signal(int sig, siginfo_t *si, void *uc) {
    static std::atomic<int> count{0};
    if (count++ >= 2) {   // never loop: after two reports hand the signal to the default action
        for (int i = 0; i < 4; i++) if (SIGS[i] == sig) sigaction(sig, &g_old[i], nullptr);
        return;
    }
    uintptr_t sl = mk_slide(); uintptr_t rip = 0;
    if (uc) rip = (uintptr_t)((ucontext_t *)uc)->uc_mcontext->__ss.__rip;
    out("SIGNAL %d fault_addr=%p rip_unslid=0x%llx thread_variant=%p", sig, si ? si->si_addr : nullptr, (unsigned long long)(rip - sl), (void *)t_variant);
    if (t_variant && (sig == SIGSEGV || sig == SIGBUS)) { describe_variant("SIGNAL", t_variant); analyze("SIGNAL", t_self, t_variant, true); }
    backtrace_out("SIGNAL");
    for (int i = 0; i < 4; i++) if (SIGS[i] == sig) {
        struct sigaction o = g_old[i];
        if (o.sa_flags & SA_SIGINFO) { if (o.sa_sigaction) { o.sa_sigaction(sig, si, uc); return; } }
        else if (o.sa_handler != SIG_DFL && o.sa_handler != SIG_IGN && o.sa_handler) { o.sa_handler(sig); return; }
    }
    signal(sig, SIG_DFL); raise(sig);
}
static void install() {
    for (int i = 0; i < 4; i++) {
        struct sigaction cur; if (sigaction(SIGS[i], nullptr, &cur) != 0) continue;
        if ((cur.sa_flags & SA_SIGINFO) && cur.sa_sigaction == on_signal) continue;   // already ours
        g_old[i] = cur;
        struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_signal; sa.sa_flags = SA_SIGINFO | SA_ONSTACK; sigemptyset(&sa.sa_mask);
        sigaction(SIGS[i], &sa, nullptr);
    }
}

// ---- heap watcher: checks the malloc zones inside a game-day window to find WHEN the heap first becomes inconsistent --------
// Default window = the days around 2007-01-25 (day numbers are hours/24, see mk::hours); override with the file /private/tmp/nf_heapwatch
// containing "<from_day> <to_day>". Outside the window the thread only reads the game hour every 250 ms.
static void *heap_thread(void *) {
    long from = 2557580, to = 2557582;
    if (FILE *f = fopen("/private/tmp/nf_heapwatch", "r")) { long a, b; if (fscanf(f, "%ld %ld", &a, &b) == 2) { from = a; to = b; } fclose(f); }
    out("HEAPWATCH armed for game days %ld..%ld", from, to);
    int checks = 0; bool done = false;
    while (!done) {
        usleep(250 * 1000);
        long day = mk::hours() / 24; if (day < from || day > to) { if (day > to && checks) { out("HEAPWATCH window ended after %d checks, heap stayed consistent", checks); done = true; } continue; }
        for (;;) {
            long h = mk::hours(); if (h / 24 > to) break;
            struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
            boolean_t ok = malloc_zone_check(nullptr);
            clock_gettime(CLOCK_MONOTONIC, &t1); checks++;
            double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
            if (!ok) { out("HEAPWATCH CORRUPTION detected at game hour %ld (day %ld, hour-of-day %ld), check #%d took %.0f ms", h, h / 24, h % 24, checks, ms); done = true; break; }
            if (checks <= 3 || checks % 20 == 0) out("HEAPWATCH ok at hour %ld (day %ld, %02ld:00) check #%d %.0f ms", h, h / 24, h % 24, checks, ms);
            usleep(20 * 1000);
        }
    }
    return nullptr;
}
static bool cw_is_prod() {
    static const bool prod = getenv("NF_PROD") && !strcmp(getenv("NF_PROD"), "1");
    return prod;
}
__attribute__((constructor)) static void init() {
    if (!cw_is_prod()) {
        const char *h = getenv("HOME"); char path[1024];
        snprintf(path, sizeof path, "%s/Documents/Paradox Interactive/Hearts of Iron IV/crash_watch.log", h ? h : "/tmp");
        g_fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
        out("---- crash-watch started (slide 0x%llx) ----", (unsigned long long)mk_slide());
        install();
        pthread_t th; if (pthread_create(&th, nullptr, heap_thread, nullptr) == 0) pthread_detach(th);
    }
}

extern "C" {
MK_ORIG(subunit_for_variant, void, (uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(subunit_for_variant, void, (uintptr_t a, uintptr_t variant, uintptr_t c)) {
    if (cw_is_prod()) { mkhook_orig_subunit_for_variant(a, variant, c); return; }
    static thread_local unsigned n = 0; if ((++n & 0x3ff) == 1) install();   // the game may replace the handlers after startup
    t_self = a; t_variant = variant;
    if ((n & 63) == 0) {   // sampled: the lookup costs several syscalls and this function is hot
        static thread_local std::set<std::pair<uintptr_t, uintptr_t>> seen; static std::atomic<int> budget{40};
        uintptr_t c = country_of(a), arch = 0; rd(variant + 0x3e0, arch);
        if (c && seen.insert({c, arch}).second && budget.load() > 0 && analyze("PRECHECK", a, variant, false) == 0) budget--; }
    mkhook_orig_subunit_for_variant(a, variant, c);
}
MK_ORIG(assert_fail, void, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(assert_fail, void, (uintptr_t expr, uintptr_t msg, uintptr_t line, uintptr_t d, uintptr_t e, uintptr_t f)) {
    char ex[160] = {0}, ms[160] = {0};
    mk::safe_read(expr, ex, 159); mk::safe_read(msg, ms, 159);
    out("ASSERT expr=\"%s\" msg=\"%s\" line=%d game_hour=%d", ex, ms, (int)line, (int)mk::hours());
    if (!strcmp(ex, "SubUnitDef") && t_variant) describe_variant("ASSERT", t_variant);
    backtrace_out("ASSERT");
    mkhook_orig_assert_fail(expr, msg, line, d, e, f);
}

// Safeguard: Paradox's std::__introsort (0x1025f0260) on 80-byte CDominanceEntry in CStrategicRegionAirData.
// The engine's quicksort partition loop can advance past bounds when equal elements exist or when recursing,
// calling introsort with first >= last (e.g. first = r15 + 80, last = r15), leading to an unsigned count wrap
// and a runaway insertion sort that faults at the page boundary (SIGSEGV at 0x1025f08ea).
// We replace it with a robust std::stable_sort that enforces strict weak ordering and bounds guards.
struct DominanceEntry {
    uint32_t tag;       // +0x00: country tag index
    uint32_t pad04;     // +0x04
    uint64_t vtable;    // +0x08
    uint64_t val10;     // +0x10
    uint64_t val18;     // +0x18
    int64_t  dominance; // +0x20: air dominance value
    uint64_t val28;     // +0x28
    uint64_t val30;     // +0x30
    uint64_t val38;     // +0x38
    uint64_t val40;     // +0x40
    uint64_t val48;     // +0x48
};
static_assert(sizeof(DominanceEntry) == 80, "DominanceEntry must be 80 bytes");

MK_ORIG(introsort_80, void, (uintptr_t, uintptr_t, int64_t));
MK_HOOK(introsort_80, void, (uintptr_t first, uintptr_t last, int64_t max_depth)) {
    if (!first || !last || first >= last) {
        static std::atomic<long> g_safeguard_count{0};
        long c = ++g_safeguard_count;
        if (c <= 10 || c % 100 == 0) {
            out("SAFEGUARD introsort_80 prevented invalid bounds: first=%p last=%p (diff=%ld)",
                (void *)first, (void *)last, (long)(last - first));
        }
        return;
    }
    uintptr_t diff = last - first;
    if (diff % 80 != 0) {
        return;
    }
    size_t count = diff / 80;
    if (count <= 1) {
        return;
    }

    static std::atomic<bool> g_hook_seen{false};
    if (!g_hook_seen.exchange(true)) {
        out("SAFEGUARD introsort_80 hook active (first call count=%zu)", count);
    }

    DominanceEntry *begin = reinterpret_cast<DominanceEntry *>(first);
    DominanceEntry *end = begin + count;

    // Stable sort descending by air dominance; break ties with country tag for strict weak ordering.
    std::stable_sort(begin, end, [](const DominanceEntry &a, const DominanceEntry &b) {
        if (a.dominance != b.dominance) {
            return a.dominance > b.dominance;
        }
        return a.tag < b.tag;
    });
}

static inline bool cw_ptr_like(uintptr_t v) {
    return v > 0x10000ULL && v < 0x7fffffffffffULL && (v & 7ULL) == 0;
}

// Safeguard 2: ensure ~CAirMission (0x100026650) never leaves a dangling mission* in CountryAirData + 0x98
// if mission+0x30 (pRegion) was swapped or mismatched when ~CAirWing ran.
MK_ORIG(mission_dtor, void, (uintptr_t));
MK_HOOK(mission_dtor, void, (uintptr_t mission)) {
    uintptr_t wing = 0, pool = 0, cad = 0;
    if (cw_ptr_like(mission) && mk::safe_read(mission + 0x28, &wing, 8) && cw_ptr_like(wing) &&
        mk::safe_read(wing + 0x30, &pool, 8) && cw_ptr_like(pool)) {
        mk::safe_read(pool + 0x40, &cad, 8);
    }

    mkhook_orig_mission_dtor(mission);

    if (!cw_ptr_like(cad)) return;
    uintptr_t reg_arr = 0;
    int32_t reg_cnt = 0;
    if (!mk::safe_read(cad + 0x98, &reg_arr, 8) || !mk::safe_read(cad + 0xa4, &reg_cnt, 4) ||
        !cw_ptr_like(reg_arr) || reg_cnt <= 0 || reg_cnt > 4096) {
        return;
    }

    for (int32_t r = 0; r < reg_cnt; r++) {
        uintptr_t slot = reg_arr + static_cast<uintptr_t>(r) * 24ULL;
        uintptr_t mdata = 0;
        int32_t mcnt = 0;
        if (!mk::safe_read(slot, &mdata, 8) || !mk::safe_read(slot + 0xc, &mcnt, 4) ||
            !cw_ptr_like(mdata) || mcnt <= 0 || mcnt > 16384) {
            continue;
        }
        uintptr_t *arr = reinterpret_cast<uintptr_t *>(mdata);
        for (int32_t i = mcnt - 1; i >= 0; i--) {
            if (arr[i] == mission) {
                arr[i] = arr[--mcnt];
                *reinterpret_cast<int32_t *>(slot + 0xc) = mcnt;
                static std::atomic<long> g_scrub_cnt{0};
                long n = ++g_scrub_cnt;
                if (n <= 20 || n % 100 == 0) {
                    out("SAFEGUARD mission_dtor scrubbed dangling mission=%p from cad=%p slot=%d (wing=%p, count=%ld)",
                        (void *)mission, (void *)cad, (int)r, (void *)wing, n);
                }
            }
        }
    }
}

// Safeguard 3: validate CAirMission + CAirWing before CStrategicAirManager::HourlyUpdateThreadedInternal
// calls FUN_10002c0c0 across worker threads (prevents SIGSEGV at 0x10002c15a on freed wing+0x2c).
MK_ORIG(air_mission_active_check, uint8_t, (uintptr_t, uintptr_t));
MK_HOOK(air_mission_active_check, uint8_t, (uintptr_t mission, uintptr_t region)) {
    const uintptr_t sl = mk_slide();
    const uintptr_t expected_mission_vt = 0x1034abcf8ULL + sl;
    const uintptr_t expected_wing_vt = 0x1034ac5f8ULL + sl;

    uintptr_t m_vt = 0, wing = 0, w_vt = 0, pool = 0;
    bool ok = cw_ptr_like(mission) &&
              mk::safe_read(mission, &m_vt, 8) && m_vt == expected_mission_vt &&
              mk::safe_read(mission + 0x28, &wing, 8) && cw_ptr_like(wing) &&
              mk::safe_read(wing, &w_vt, 8) && w_vt == expected_wing_vt &&
              mk::safe_read(wing + 0x30, &pool, 8) && cw_ptr_like(pool);
    if (!ok) {
        static std::atomic<long> g_bad_mission{0};
        long n = ++g_bad_mission;
        if (n <= 20 || n % 100 == 0) {
            out("SAFEGUARD air_mission_active_check skipped invalid mission=%p (m_vt=0x%llx wing=%p w_vt=0x%llx pool=%p, count=%ld)",
                (void *)mission, (unsigned long long)(m_vt ? m_vt - sl : 0),
                (void *)wing, (unsigned long long)(w_vt ? w_vt - sl : 0),
                (void *)pool, n);
        }
        return 0;
    }
    return mkhook_orig_air_mission_active_check(mission, region);
}
}
