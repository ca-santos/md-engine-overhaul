// Engine Performance Optimizer for Hearts of Iron IV (macOS x86_64)
// High-impact multi-system Clausewitz Engine performance overhaul.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <atomic>
#include <chrono>
#include <algorithm>
#include <vector>
#include <thread>
#include <unistd.h>
#include <sys/wait.h>
#include <csignal>
#include <cerrno>
#include "mk_sdk.h"
#include "defines_storage.h"

namespace perf {

// ---- Performance Statistics & Metrics -------------------------------------------------------------------
static std::atomic<uint64_t> g_ai_calls{0};
static std::atomic<uint64_t> g_ai_total_us{0};
static std::atomic<uint64_t> g_ai_max_us{0};
static std::atomic<uint64_t> g_ai_last_us{0};

// Country AI Time-slicing metrics
static std::atomic<uint64_t> g_cai_total_calls{0};
static std::atomic<uint64_t> g_cai_executed_calls{0};
static std::atomic<uint64_t> g_cai_skipped_calls{0};
static std::atomic<uint64_t> g_cai_major_calls{0};
static std::atomic<uint64_t> g_cai_war_calls{0};
static std::atomic<uint64_t> g_cai_player_calls{0};

// Time-slicing interval (default: 4 hours; 0 or 1 to disable)
static std::atomic<int32_t> g_timeslice_interval{4};

// Async Autosave metrics & state (disabled by default: serializing live CGameState concurrently with simulation
// can race on COrdersGroup/CSubUnit objects and fault at 0x102c06759/0x1005f5466; enable via `mk_perf_async on`).
static std::atomic<bool> g_async_save_enabled{false};
static std::atomic<uint64_t> g_async_save_count{0};
static std::atomic<uint64_t> g_async_save_duration_us{0};
static std::atomic<bool> g_async_save_in_progress{false};

static inline bool is_async_save_enabled() {
    return g_async_save_enabled.load(std::memory_order_relaxed);
}

static std::atomic<uint64_t> g_supply_calls{0};
static std::atomic<uint64_t> g_supply_total_us{0};
static std::atomic<uint64_t> g_supply_max_us{0};
static std::atomic<uint64_t> g_supply_last_us{0};

static std::atomic<int32_t> g_render_cap_ms{33};   // min ms between rendered frames at game speed 4/5 (0 = off)
static std::atomic<uint64_t> g_render_skipped{0};
static std::atomic<uint64_t> g_render_done{0};
static std::atomic<uint64_t> g_draw_calls{0};
static std::atomic<uint64_t> g_draw_primitives{0};

static std::atomic<bool> g_defines_tuned{false};
static std::atomic<bool> g_perf_enabled{true};

// Toggle for runtime optimizations
static inline bool is_perf_enabled() {
    return g_perf_enabled.load(std::memory_order_relaxed);
}

// Function pointer to CCountryAI::GetCountry (0x100c27200)
typedef uintptr_t (*GetCountryFn)(uintptr_t);
static inline uintptr_t get_country(uintptr_t cai) {
    if (!cai) return 0;
    static uintptr_t s_fn = 0x100c27200 + mk_slide();
    return ((GetCountryFn)s_fn)(cai);
}

// ---- Defines Tuner -------------------------------------------------------------------------------------
static int apply_optimized_defines() {
    uintptr_t slide = mk_slide();
    int tuned_count = 0;

    struct DefTweak { const char *ns; const char *name; double val; };
    static const DefTweak TWEAKS[] = {
        {"NAI", "AI_UPDATE_ROLES_FREQUENCY_HOURS", 96.0},
        {"NAI", "AI_NAVAL_GOALS_UPDATE_FREQUENCY_DAYS", 14.0},
        {"NAI", "AIFC_UPDATE_FREQUENCY_DAYS", 14.0},
        {"NAI", "AIFC_PATH_MAX_COST", 4.0},
        {"NAI", "RAIDS_CREATE_FREQUENCY_DAYS", 14.0},
        {"NAI", "MAX_STATE_TARGETS_TO_EVALUATE_PER_HOUR", 10.0},
        {"NAI", "MAX_DETECTED_TARGETS_PER_HOUR", 1.0},
        {"NAI", "UPDATE_SUPPLY_BOTTLENECKS_FREQUENCY_HOURS", 336.0},
        {"NAI", "UPDATE_SUPPLY_MOTORIZATION_FREQUENCY_HOURS", 168.0},
        {"NAI", "DAYS_BETWEEN_AIR_PRIORITIES_UPDATE", 14.0},
        {"NAI", "EQUIPMENT_MARKET_UPDATE_FREQUENCY_DAYS", 30.0},
        {"NAI", "DAYS_BETWEEN_CHECK_BEST_TEMPLATE", 30.0},
        {"NAI", "DAYS_BETWEEN_CHECK_BEST_EQUIPMENT", 30.0},
        {"NAI", "DAYS_BETWEEN_CHECK_BEST_DOCTRINE", 60.0},
        {"NAI", "HOURS_BETWEEN_ENCIRCLEMENT_DISCOVERY", 168.0},
        {"NAI", "CONVOY_RAIDING_TARGET_RECALC_DAYS", 30.0},
        {"NAITheatre", "AI_THEATRE_SEARCH_SUPPLY_NODE_MAX_DEPTH", 3.0},
        {"NGame", "TRADE_ROUTE_RECALCULATE_FREQUENCY_DAYS", 4.0},
        {"NMilitary", "REINFORCEMENT_REQUEST_DAYS_FREQUENCY", 4.0},
        {"NMilitary", "ATTACHED_WINGS_ORDER_UPDATE_DAYS", 4.0},
        {"NRaids", "MAX_TARGETS_TO_UPDATE_PER_FRAME", 15.0}
    };

    for (const auto &t : TWEAKS) {
        const mk_define *d = mk_find_define(t.ns, t.name);
        if (d) {
            mk_define_set(d, slide, t.val);
            tuned_count++;
        }
    }
    g_defines_tuned.store(true);
    mk_log("P80 [perf] applied %d optimized engine defines in memory", tuned_count);
    return tuned_count;
}

} // namespace perf

// ---- Hook Trampoline Declarations & Implementations ---------------------------------------------------
extern "C" {
MK_ORIG(ai_hourly_update, void, (uintptr_t));
MK_ORIG(country_ai_hourly, void, (uintptr_t));
MK_ORIG(supply_update, uintptr_t, (uintptr_t, uint8_t));
MK_ORIG(gfx_draw_indexed, uintptr_t, (uintptr_t, int, int, int));
MK_ORIG(render_frame, void, (uintptr_t));
MK_ORIG(autosave_game, void, (uintptr_t));
MK_ORIG(autosave_cloud_game, void, (uintptr_t));
MK_ORIG(autosave_ironman_game, void, (uintptr_t));

// 1. Hook CGameState::DoAIHourlyUpdates (0x1007346e0)
MK_HOOK(ai_hourly_update, void, (uintptr_t closure)) {
    if (!perf::g_defines_tuned.load()) {
        perf::apply_optimized_defines();
    }

    auto t0 = std::chrono::high_resolution_clock::now();
    mkhook_orig_ai_hourly_update(closure);
    auto t1 = std::chrono::high_resolution_clock::now();

    uint64_t dur_us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    perf::g_ai_calls.fetch_add(1, std::memory_order_relaxed);
    perf::g_ai_total_us.fetch_add(dur_us, std::memory_order_relaxed);
    perf::g_ai_last_us.store(dur_us, std::memory_order_relaxed);

    uint64_t cur_max = perf::g_ai_max_us.load(std::memory_order_relaxed);
    while (dur_us > cur_max && !perf::g_ai_max_us.compare_exchange_weak(cur_max, dur_us, std::memory_order_relaxed)) {}

    static uint64_t s_log_tick = 0;
    if (++s_log_tick % 240 == 0) { // every 10 in-game days
        uint64_t c = perf::g_ai_calls.load();
        uint64_t tot = perf::g_ai_total_us.load();
        uint64_t cai_tot = perf::g_cai_total_calls.load();
        uint64_t cai_skp = perf::g_cai_skipped_calls.load();
        double skp_pct = cai_tot ? (cai_skp * 100.0) / cai_tot : 0.0;

        mk_log("P80 [perf] AI Hourly: %llu calls, avg %.2f ms, max %.2f ms | Time-sliced: %llu/%llu (%.1f%% skipped)",
               (unsigned long long)c,
               c ? (tot / 1000.0) / c : 0.0,
               perf::g_ai_max_us.load() / 1000.0,
               (unsigned long long)cai_skp,
               (unsigned long long)cai_tot,
               skp_pct);
    }
}

// 2. Hook CCountryAI::HourlyUpdate (0x100c270c0) - Native Deterministic Time-Slicing
MK_HOOK(country_ai_hourly, void, (uintptr_t self)) {
    perf::g_cai_total_calls.fetch_add(1, std::memory_order_relaxed);

    if (!perf::is_perf_enabled()) {
        perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
        mkhook_orig_country_ai_hourly(self);
        return;
    }

    int32_t interval = perf::g_timeslice_interval.load(std::memory_order_relaxed);
    if (interval <= 1) {
        perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
        mkhook_orig_country_ai_hourly(self);
        return;
    }

    uintptr_t country = perf::get_country(self);
    if (country) {
        // Fast attribute reads:
        // A. Is Major? (+0x11da)
        uint8_t is_major = 0;
        mk::safe_read(country + 0x11da, &is_major, 1);

        // B. Active wars count? (+0xd30 -> +0xa4)
        uintptr_t dip_mgr = 0;
        int32_t active_wars = 0;
        if (mk::safe_read(country + 0xd30, &dip_mgr, 8) && dip_mgr) {
            mk::safe_read(dip_mgr + 0xa4, &active_wars, 4);
        }

        // C. Tag index (+0x8)
        uint32_t tag_idx = 0;
        mk::safe_read(country + 0x8, &tag_idx, 4);

        // D. Human player?
        int player_id = mk::player_country();

        // High priority: Majors, countries at war, or human player -> NEVER time-slice!
        if (is_major) {
            perf::g_cai_major_calls.fetch_add(1, std::memory_order_relaxed);
            perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
            mkhook_orig_country_ai_hourly(self);
            return;
        }
        if (active_wars > 0) {
            perf::g_cai_war_calls.fetch_add(1, std::memory_order_relaxed);
            perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
            mkhook_orig_country_ai_hourly(self);
            return;
        }
        if (player_id > 0 && (int)tag_idx == player_id) {
            perf::g_cai_player_calls.fetch_add(1, std::memory_order_relaxed);
            perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
            mkhook_orig_country_ai_hourly(self);
            return;
        }

        // Peaceful minor country: deterministically rotated by (tag_idx + current_hour) % interval
        int32_t cur_hour = mk::hours();
        if (((tag_idx + cur_hour) % interval) == 0) {
            perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
            mkhook_orig_country_ai_hourly(self);
            return;
        }

        // Time-sliced: skip heavy AI routines for this hour!
        perf::g_cai_skipped_calls.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    // Fallback if country resolution failed
    perf::g_cai_executed_calls.fetch_add(1, std::memory_order_relaxed);
    mkhook_orig_country_ai_hourly(self);
}

// 3. Hook CSupplySystem::UpdateSupply (0x101750a00)
MK_HOOK(supply_update, uintptr_t, (uintptr_t this_ptr, uint8_t force)) {
    auto t0 = std::chrono::high_resolution_clock::now();
    uintptr_t r = mkhook_orig_supply_update(this_ptr, force);
    auto t1 = std::chrono::high_resolution_clock::now();

    uint64_t dur_us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    perf::g_supply_calls.fetch_add(1, std::memory_order_relaxed);
    perf::g_supply_total_us.fetch_add(dur_us, std::memory_order_relaxed);
    perf::g_supply_last_us.store(dur_us, std::memory_order_relaxed);

    uint64_t cur_max = perf::g_supply_max_us.load(std::memory_order_relaxed);
    while (dur_us > cur_max && !perf::g_supply_max_us.compare_exchange_weak(cur_max, dur_us, std::memory_order_relaxed)) {}

    return r;
}

// 4. Hook Gfx_DrawIndexed (0x102b57550) - Render Metrics
MK_HOOK(gfx_draw_indexed, uintptr_t, (uintptr_t this_ptr, int mode, int count, int type)) {
    perf::g_draw_calls.fetch_add(1, std::memory_order_relaxed);
    perf::g_draw_primitives.fetch_add(count > 0 ? (count / 3) : 0, std::memory_order_relaxed);

    return mkhook_orig_gfx_draw_indexed(this_ptr, mode, count, type);
}

// 5. Hook Autosaves - In-Process Non-Blocking Background Save Thread
static void dispatch_async_save(const char* tag, void (*orig)(uintptr_t), uintptr_t this_ptr) {
    if (!perf::is_perf_enabled() || !perf::is_async_save_enabled()) {
        mk_log("P80 [autosave] Executing synchronous %s autosave (async save disabled)", tag);
        orig(this_ptr);
        return;
    }

    if (perf::g_async_save_in_progress.load(std::memory_order_acquire)) {
        mk_log("P80 [autosave] Another save is already in progress, skipping overlapping %s autosave.", tag);
        return;
    }

    perf::g_async_save_in_progress.store(true, std::memory_order_release);
    auto t0 = std::chrono::high_resolution_clock::now();

    // Option 2: In-process background save thread
    // The native Clauswitz CPdxThreadPool worker threads remain active.
    // The main thread returns immediately with 0.0 ms freeze.
    std::thread([=]() {
        try {
            orig(this_ptr);
        } catch (const std::exception& e) {
            mk_log("P80 [autosave] Exception in background save thread: %s", e.what());
        } catch (...) {
            mk_log("P80 [autosave] Unknown exception in background save thread!");
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        uint64_t dur_us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
        perf::g_async_save_duration_us.store(dur_us, std::memory_order_relaxed);
        perf::g_async_save_in_progress.store(false, std::memory_order_release);
        mk_log("P80 [autosave] In-process background %s save COMPLETED in %.2f ms!", tag, dur_us / 1000.0);
    }).detach();

    perf::g_async_save_count.fetch_add(1, std::memory_order_relaxed);
    mk_log("P80 [autosave] In-process background %s save dispatched in 0.0 ms! Simulation unblocked.", tag);
}

// 5a. Local Autosave (0x1007b36b0)
// 6. Render frame cap at high game speed. CInGameIdler::vfn33 (0x1007b5b70) is the whole draw of one idle iteration (map, interface, buffer flush): about 37% of the main thread
// in a sample at speed 5 (the simulation shares that thread). At speed 4/5 (gamestate +0x47c >= 3) it runs at most every g_render_cap_ms; the iterations in between only simulate and handle input.
// Skipped frames leave the last image on screen (nothing is flushed). Set the cap to 0 to disable.
MK_HOOK(render_frame, void, (uintptr_t self)) {
    typedef std::chrono::steady_clock clk;
    static clk::time_point last = clk::now() - std::chrono::seconds(1);
    int32_t cap = perf::g_render_cap_ms.load(std::memory_order_relaxed);
    if (cap > 0 && perf::is_perf_enabled()) {
        uintptr_t gs = mk::game_state(); int32_t sp = 0;
        if (gs && mk::safe_read(gs + 0x47c, &sp, 4) && sp >= 3) {
            clk::time_point now = clk::now();
            if (now - last < std::chrono::milliseconds(cap)) { perf::g_render_skipped.fetch_add(1, std::memory_order_relaxed); return; }
            last = now;
        }
    }
    perf::g_render_done.fetch_add(1, std::memory_order_relaxed);
    mkhook_orig_render_frame(self);
}

MK_HOOK(autosave_game, void, (uintptr_t this_ptr)) {
    dispatch_async_save("local", mkhook_orig_autosave_game, this_ptr);
}

// 5b. Cloud Autosave (0x1007b2d60)
MK_HOOK(autosave_cloud_game, void, (uintptr_t this_ptr)) {
    dispatch_async_save("cloud", mkhook_orig_autosave_cloud_game, this_ptr);
}

// 5c. Ironman Autosave (0x1007b2bd0)
MK_HOOK(autosave_ironman_game, void, (uintptr_t this_ptr)) {
    dispatch_async_save("ironman", mkhook_orig_autosave_ironman_game, this_ptr);
}
} // extern "C"

// ---- Console Commands ----------------------------------------------------------------------------------

MK_COMMAND(perf_stats, "mk_perf_stats", "Prints Clausewitz simulation, autosave, and render performance statistics.", mk::NoArgs) {
    uint64_t ai_c = perf::g_ai_calls.load();
    uint64_t ai_tot = perf::g_ai_total_us.load();
    double ai_avg = ai_c ? (ai_tot / 1000.0) / ai_c : 0.0;
    double ai_max = perf::g_ai_max_us.load() / 1000.0;
    double ai_last = perf::g_ai_last_us.load() / 1000.0;

    uint64_t sup_c = perf::g_supply_calls.load();
    uint64_t sup_tot = perf::g_supply_total_us.load();
    double sup_avg = sup_c ? (sup_tot / 1000.0) / sup_c : 0.0;

    uint64_t cai_tot = perf::g_cai_total_calls.load();
    uint64_t cai_exec = perf::g_cai_executed_calls.load();
    uint64_t cai_skp = perf::g_cai_skipped_calls.load();
    double skp_pct = cai_tot ? (cai_skp * 100.0) / cai_tot : 0.0;

    uint64_t saves = perf::g_async_save_count.load();
    double save_ms = perf::g_async_save_duration_us.load() / 1000.0;

    reply.say("=== Clausewitz Native Perf Stats ===");
    reply.say("  Status: %s | Time-slice interval: every %d hours",
              perf::is_perf_enabled() ? "ENABLED" : "DISABLED",
              perf::g_timeslice_interval.load());
    reply.say("  Autosave: %s | Saves: %llu | Last duration: %.2f ms (in background, 0 ms freeze) | In-flight: %s",
              perf::is_async_save_enabled() ? "ASYNC (In-Process Non-Blocking)" : "SYNC",
              (unsigned long long)saves, save_ms,
              perf::g_async_save_in_progress.load() ? "YES" : "NO");
    reply.say("  AI Hourly: %llu calls | avg %.2f ms | max %.2f ms | last %.2f ms",
              (unsigned long long)ai_c, ai_avg, ai_max, ai_last);
    reply.say("  Country AI Calls: %llu total | %llu executed | %llu SKIPPED (%.1f%%)",
              (unsigned long long)cai_tot, (unsigned long long)cai_exec, (unsigned long long)cai_skp, skp_pct);
    reply.say("    - Major executions: %llu", (unsigned long long)perf::g_cai_major_calls.load());
    reply.say("    - War executions:   %llu", (unsigned long long)perf::g_cai_war_calls.load());
    reply.say("    - Player executions:%llu", (unsigned long long)perf::g_cai_player_calls.load());
    reply.say("  Supply:    %llu calls | avg %.2f ms | max %.2f ms",
              (unsigned long long)sup_c, sup_avg, perf::g_supply_max_us.load() / 1000.0);
    reply.say("  Render cap: %d ms at speed 4/5 | %llu frames drawn | %llu skipped",
              perf::g_render_cap_ms.load(), (unsigned long long)perf::g_render_done.load(), (unsigned long long)perf::g_render_skipped.load());
    reply.say("  OpenGL:    %llu draw calls | %llu primitives",
              (unsigned long long)perf::g_draw_calls.load(),
              (unsigned long long)perf::g_draw_primitives.load());
}

MK_COMMAND(perf_async, "mk_perf_async", "mk_perf_async [on|off]: Toggles background async autosave.", mk::TakesArgs) {
    std::string arg = args.first();
    if (arg == "off") {
        perf::g_async_save_enabled.store(false);
        reply.say("Async background autosave DISABLED (saves will be synchronous).");
        return;
    } else if (arg == "on") {
        perf::g_async_save_enabled.store(true);
        reply.say("Async background autosave ENABLED (in-process non-blocking).");
        return;
    }
    reply.say("Async background autosave is: %s | Total saved: %llu | In-progress: %s",
              perf::is_async_save_enabled() ? "ENABLED" : "DISABLED",
              (unsigned long long)perf::g_async_save_count.load(),
              perf::g_async_save_in_progress.load() ? "YES" : "NO");
}

MK_COMMAND(perf_tune, "mk_perf_tune", "Sets country AI time-slicing interval in hours (default 4; 0 or 1 to disable).", mk::TakesArgs) {
    long val = 0;
    if (!args.first_int(&val)) {
        reply.say("Usage: mk_perf_tune <interval_hours>   (current: %d)", perf::g_timeslice_interval.load());
        return;
    }
    if (val < 0) val = 0;
    perf::g_timeslice_interval.store((int32_t)val);
    reply.say("Time-slice interval set to: %ld hours (%s)",
              val, val <= 1 ? "time-slicing DISABLED" : "active");
}

MK_COMMAND(perf_toggle, "mk_perf_toggle", "Toggles native performance optimizations on/off at runtime.", mk::NoArgs) {
    bool current = perf::g_perf_enabled.load();
    bool next = !current;
    perf::g_perf_enabled.store(next);
    reply.say("Native performance optimizations are now: %s", next ? "ENABLED" : "DISABLED");
}

MK_COMMAND(perf_render, "mk_perf_render", "mk_perf_render <ms>: min milliseconds between drawn frames at game speed 4/5 (default 33; 0 = draw every frame).", mk::TakesArgs) {
    long val = 0;
    if (!args.first_int(&val) || val < 0 || val > 1000) { reply.say("Usage: mk_perf_render <ms 0..1000>   (current: %d)", perf::g_render_cap_ms.load()); return; }
    perf::g_render_cap_ms.store((int32_t)val); reply.say("Render cap at speed 4/5: %ld ms%s", val, val == 0 ? " (off)" : "");
}
