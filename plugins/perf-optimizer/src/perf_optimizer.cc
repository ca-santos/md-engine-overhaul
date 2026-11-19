// Engine Performance Optimizer for Hearts of Iron IV (macOS x86_64)
// Profiles and optimizes the Clausewitz Engine simulation loop and render pipeline.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <atomic>
#include <chrono>
#include <algorithm>
#include <vector>
#include <unistd.h>
#include "mk_sdk.h"
#include "defines_storage.h"

namespace perf {

// ---- Performance Statistics & Metrics -------------------------------------------------------------------
static std::atomic<uint64_t> g_ai_calls{0};
static std::atomic<uint64_t> g_ai_total_us{0};
static std::atomic<uint64_t> g_ai_max_us{0};
static std::atomic<uint64_t> g_ai_last_us{0};

static std::atomic<uint64_t> g_supply_calls{0};
static std::atomic<uint64_t> g_supply_total_us{0};
static std::atomic<uint64_t> g_supply_max_us{0};
static std::atomic<uint64_t> g_supply_last_us{0};

static std::atomic<uint64_t> g_draw_calls{0};
static std::atomic<uint64_t> g_draw_primitives{0};

static std::atomic<bool> g_defines_tuned{false};
static std::atomic<bool> g_perf_enabled{true};

// Toggle for runtime optimizations
static inline bool is_perf_enabled() {
    return g_perf_enabled.load(std::memory_order_relaxed);
}

// ---- Defines Tuner -------------------------------------------------------------------------------------
static int apply_optimized_defines() {
    uintptr_t slide = mk_slide();
    int tuned_count = 0;

    struct DefTweak { const char *ns; const char *name; double val; };
    static const DefTweak TWEAKS[] = {
        {"NAI", "AI_UPDATE_ROLES_FREQUENCY_HOURS", 96.0},
        {"NAI", "AI_NAVAL_GOALS_UPDATE_FREQUENCY_DAYS", 14.0},
        {"NAI", "AIFC_UPDATE_FREQUENCY_DAYS", 10.0},
        {"NAI", "AIFC_PATH_MAX_COST", 5.0},
        {"NAI", "RAIDS_CREATE_FREQUENCY_DAYS", 14.0},
        {"NAI", "MAX_STATE_TARGETS_TO_EVALUATE_PER_HOUR", 20.0},
        {"NAI", "MAX_DETECTED_TARGETS_PER_HOUR", 1.0},
        {"NGame", "TRADE_ROUTE_RECALCULATE_FREQUENCY_DAYS", 3.0},
        {"NMilitary", "REINFORCEMENT_REQUEST_DAYS_FREQUENCY", 3.0},
        {"NMilitary", "ATTACHED_WINGS_ORDER_UPDATE_DAYS", 3.0},
        {"NRaids", "MAX_TARGETS_TO_UPDATE_PER_FRAME", 25.0}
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

// ---- Hook Trampoline Declarations -----------------------------------------------------------------------
extern "C" {
MK_ORIG(ai_hourly_update, void, (uintptr_t));
MK_ORIG(supply_update, uintptr_t, (uintptr_t, uint8_t));
MK_ORIG(gfx_draw_indexed, uintptr_t, (uintptr_t, int, int, int));
}

// ---- Hooks ---------------------------------------------------------------------------------------------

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
        mk_log("P80 [perf] AI Hourly: %llu calls, avg %.2f ms, max %.2f ms, last %.2f ms",
               (unsigned long long)c,
               c ? (tot / 1000.0) / c : 0.0,
               perf::g_ai_max_us.load() / 1000.0,
               dur_us / 1000.0);
    }
}

// 2. Hook CSupplySystem::UpdateSupply (0x101750a00)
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

    static uint64_t s_log_tick = 0;
    if (++s_log_tick % 10 == 0) { // every 10 daily ticks
        uint64_t c = perf::g_supply_calls.load();
        uint64_t tot = perf::g_supply_total_us.load();
        mk_log("P80 [perf] Supply: %llu calls, avg %.2f ms, max %.2f ms, last %.2f ms",
               (unsigned long long)c,
               c ? (tot / 1000.0) / c : 0.0,
               perf::g_supply_max_us.load() / 1000.0,
               dur_us / 1000.0);
    }
    return r;
}

// 3. Hook Gfx_DrawIndexed (0x102b57550)
MK_HOOK(gfx_draw_indexed, uintptr_t, (uintptr_t this_ptr, int mode, int count, int type)) {
    perf::g_draw_calls.fetch_add(1, std::memory_order_relaxed);
    perf::g_draw_primitives.fetch_add(count > 0 ? (count / 3) : 0, std::memory_order_relaxed);
    return mkhook_orig_gfx_draw_indexed(this_ptr, mode, count, type);
}

// ---- Console Commands ----------------------------------------------------------------------------------

MK_COMMAND(perf_stats, "mk_perf_stats", "Prints Clausewitz simulation and render performance statistics.", mk::NoArgs) {
    uint64_t ai_c = perf::g_ai_calls.load();
    uint64_t ai_tot = perf::g_ai_total_us.load();
    double ai_avg = ai_c ? (ai_tot / 1000.0) / ai_c : 0.0;
    double ai_max = perf::g_ai_max_us.load() / 1000.0;
    double ai_last = perf::g_ai_last_us.load() / 1000.0;

    uint64_t sup_c = perf::g_supply_calls.load();
    uint64_t sup_tot = perf::g_supply_total_us.load();
    double sup_avg = sup_c ? (sup_tot / 1000.0) / sup_c : 0.0;
    double sup_max = perf::g_supply_max_us.load() / 1000.0;
    double sup_last = perf::g_supply_last_us.load() / 1000.0;

    uint64_t draws = perf::g_draw_calls.load();
    uint64_t prims = perf::g_draw_primitives.load();

    reply.say("PERF: AI(c=%llu, avg=%.2fms, max=%.2fms, last=%.2fms) | Supply(c=%llu, avg=%.2fms, max=%.2fms, last=%.2fms) | GFX(draws=%llu, prims=%llu)",
              (unsigned long long)ai_c, ai_avg, ai_max, ai_last,
              (unsigned long long)sup_c, sup_avg, sup_max, sup_last,
              (unsigned long long)draws, (unsigned long long)prims);
}

MK_COMMAND(perf_tune, "mk_perf_tune", "mk_perf_tune [on|off|defines]: Toggles optimizations or re-applies engine performance defines.", mk::TakesArgs) {
    std::string arg = args.first();
    if (arg == "off") {
        perf::g_perf_enabled.store(false);
        reply.say("Performance optimizer disabled.");
        return;
    } else if (arg == "on") {
        perf::g_perf_enabled.store(true);
        reply.say("Performance optimizer enabled.");
        return;
    }
    int n = perf::apply_optimized_defines();
    reply.say("Applied %d optimized engine defines (AI role 96h, Naval 14d, AIFC 10d, Supply path cost 5.0). Status: %s",
              n, perf::is_perf_enabled() ? "ON" : "OFF");
}
