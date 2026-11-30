// Developer-only spectator lab plugin: console helpers, load-time self-test, and exported dev entry points.
// Uses zero engine hooks (safe alongside all feature plugins; manual activation only).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "mk_sdk.h"

namespace spec_lab {

static constexpr uintptr_t ADDR_CONSOLE_OBSERVE = 0x10015b3f0ULL;
static constexpr uintptr_t ADDR_INTERN_STR      = 0x102c02480ULL;
static constexpr uintptr_t ADDR_SET_GLOBAL_FLAG = 0x1006b7a90ULL;
static constexpr uintptr_t GS_FLAG_STORE_OFF    = 0x220ULL;

struct ObserveResult {
    bool ok;
    std::string msg;
};

static ObserveResult toggle_observe() {
    uintptr_t sl = mk_slide();
    alignas(16) unsigned char out[64];
    std::memset(out, 0, sizeof out);
    auto fn = reinterpret_cast<void (*)(void *)>(ADDR_CONSOLE_OBSERVE + sl);
    fn(out);
    bool ok = out[0] != 0;
    const char *msg = "";
    if (out[8] & 1) {
        const char *p = *reinterpret_cast<const char **>(out + 24);
        if (p) msg = p;
    } else {
        msg = reinterpret_cast<const char *>(out + 9);
    }
    return {ok, msg ? msg : ""};
}

static int set_global_flag_days(const char *name, int days) {
    if (!name || !name[0] || days <= 0) return -1;
    uintptr_t gs = mk::game_state();
    if (!gs) return -2;
    uintptr_t store = 0;
    if (!mk::safe_read(gs + GS_FLAG_STORE_OFF, &store, 8) || !store) return -3;
    uintptr_t sl = mk_slide();
    struct { const char *p; size_t n; } sv = {name, std::strlen(name)};
    int id = reinterpret_cast<int (*)(void *)>(ADDR_INTERN_STR + sl)(&sv);
    if (id == 0) return 0; // token unknown to the loaded scripts
    reinterpret_cast<void (*)(uintptr_t, int, int, int)>(ADDR_SET_GLOBAL_FLAG + sl)(store, id, 1, days);
    return id;
}

} // namespace spec_lab

MK_COMMAND(spec_status, "mk_spec_status", "Prints game clock, date, and current player/observer country id.", mk::NoArgs) {
    int32_t h = mk::hours();
    int p = mk::player_country();
    reply.say("spectator-lab: hours=%d date=%s player_id=%d",
              (int)h, mk::format_date(h).c_str(), p);
}

MK_COMMAND(spec_observe, "mk_spec_observe", "Calls ConsoleCmd_observe (0x10015b3f0) to enter or leave observer mode.", mk::NoArgs) {
    if (!mk::game_state()) {
        reply.fail("no active game state");
        return;
    }
    auto res = spec_lab::toggle_observe();
    mk_log("SPEC observe: ok=%d msg='%s'", (int)res.ok, res.msg.c_str());
    if (res.ok) reply.say("%s", res.msg.c_str());
    else reply.fail("observe failed: %s", res.msg.c_str());
}

MK_COMMAND(spec_flag, "mk_spec_flag", "mk_spec_flag <flag_name>: sets a known global script flag for 30 game days.", mk::TakesArgs) {
    std::string name = args.first();
    if (name.empty()) {
        reply.fail("usage: mk_spec_flag <global_flag_name>");
        return;
    }
    int id = spec_lab::set_global_flag_days(name.c_str(), 30);
    if (id > 0) {
        mk_log("SPEC flag: %s (token %d) set for 30 days", name.c_str(), id);
        reply.say("global flag %s (token %d) set for 30 days", name.c_str(), id);
    } else if (id == 0) {
        reply.fail("unknown script token: %s", name.c_str());
    } else {
        reply.fail("cannot set flag (no active game state, err=%d)", id);
    }
}

extern "C" {

__attribute__((visibility("default")))
int nf_selftest(char *msg, size_t cap) {
    uintptr_t sl = mk_slide();
    uintptr_t gs_ptr = 0;
    uint8_t b_obs[4] = {0}, b_int[4] = {0}, b_flg[4] = {0};
    if (!mk::safe_read(mk::addr::GAME_STATE_PTR + sl, &gs_ptr, sizeof gs_ptr)) {
        snprintf(msg, cap, "cannot read GAME_STATE_PTR");
        return 1;
    }
    if (!mk::safe_read(spec_lab::ADDR_CONSOLE_OBSERVE + sl, b_obs, sizeof b_obs) ||
        !mk::safe_read(spec_lab::ADDR_INTERN_STR + sl, b_int, sizeof b_int) ||
        !mk::safe_read(spec_lab::ADDR_SET_GLOBAL_FLAG + sl, b_flg, sizeof b_flg)) {
        snprintf(msg, cap, "cannot read engine function prologues (build mismatch?)");
        return 2;
    }
    snprintf(msg, cap, "spectator-lab self-test ok (observe/intern/flag prologues readable)");
    return 0;
}

#include "../dev/spectator_dev.inc"

} // extern "C"
