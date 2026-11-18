// mk_sdk.h: C++ SDK for native HOI4 mods (macOS x86_64, this build only: UUID C9EFC934-BD4F-38E6-A3B7-366D79A1BD67).
// Header-only. A complete mod that adds a console command:
//
//     #include "mk_sdk.h"
//     MK_COMMAND(hello, "mk_hello", "Prints the date and political power.", mk::NoArgs) {
//         reply.say("date %s, PP %.2f", mk::format_date(mk::hours()).c_str(), mk::political_power());
//     }
//
// Everything here only reads memory through guarded reads and calls game routines whose behaviour was verified in-game
// (see types/classes/CCurrentGameState.json for the evidence and confidence of each field). Single player only.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <string>
#include <mach/mach.h>
#include <mach/mach_vm.h>
extern "C" {
#include "modkit.h"
}

namespace mk {

enum ArgMode { NoArgs, TakesArgs };   // which existing game command record is cloned (arg metadata): `test` or `pp`

inline bool safe_read(uintptr_t a, void *b, size_t n) {
    mach_vm_size_t g = 0;
    return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n;
}

// ---- game state ---------------------------------------------------------------------------------------------------------
namespace addr {   // original-binary addresses (non-PIE; add mk_slide())
static const uintptr_t GAME_STATE_PTR = 0x10372bf00;   // CCurrentGameState singleton
static const uintptr_t COUNTRY_BY_ID = 0x101277c20, POLITICS_OF = 0x10124bf20, ADD_PP = 0x10141bc80;
}
static const uintptr_t GS_HOURS = 0x428, GS_PLAYER_A = 0x4d8, GS_PLAYER_B = 0x4dc, POL_PP = 0xe0;

// CCurrentGameState*, or 0 while no game is loaded.
inline uintptr_t game_state() { uintptr_t g = 0; return (safe_read(addr::GAME_STATE_PTR + mk_slide(), &g, 8) && g) ? g : 0; }
// Hour counter since 5000 BC (the game has no leap years). Returns 0 when no game is running.
inline int32_t hours() { uintptr_t gs = game_state(); int32_t h = 0; return (gs && safe_read(gs + GS_HOURS, &h, 4)) ? h : 0; }
// Player country id (>0), or 0 when none yet (e.g. at the main menu).
inline int player_country() {
    uintptr_t gs = game_state(); int a = 0, b = 0;
    if (!gs || !safe_read(gs + GS_PLAYER_A, &a, 4) || !safe_read(gs + GS_PLAYER_B, &b, 4)) return 0;
    return a > 0 ? a : (b > 0 ? b : 0);
}
// Politics object of a country id (political power etc.), or nullptr.
inline void *politics(int country_id) {
    typedef void *(*cf)(const int *); typedef void *(*pf)(void *);
    if (country_id <= 0) return nullptr;
    uintptr_t s = mk_slide(); void *c = ((cf)(addr::COUNTRY_BY_ID + s))(&country_id); if (!c) return nullptr;
    void *p = ((pf)(addr::POLITICS_OF + s))(c); uint64_t probe;
    return (p && safe_read((uintptr_t)p + POL_PP, &probe, 8)) ? p : nullptr;
}
// Political power of the player (0 if unavailable; check player_country() > 0 to tell the difference).
inline double political_power() { void *p = politics(player_country()); int64_t v = 0; return (p && safe_read((uintptr_t)p + POL_PP, &v, 8)) ? v / 100000.0 : 0; }
// Adds (or subtracts, if negative) political power with the game's own clamped routine. Returns false if there is no player.
inline bool add_political_power(double amount) {
    void *p = politics(player_country()); if (!p) return false;
    typedef void (*af)(void *, int64_t);
    ((af)(addr::ADD_PP + mk_slide()))(p, (int64_t)(amount * 100000.0 + (amount < 0 ? -0.5 : 0.5))); return true;
}
// "1 Jan 2000 12:00". Derived from two observed clock points plus a calendar check, not from the game's own formatter.
inline std::string format_date(int32_t h) {
    static const int ml[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    static const char *mn[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    int64_t days = h / 24; int hour = (int)(h % 24) + 1; int64_t year = -5000 + days / 365; int doy = (int)(days % 365), m = 0;
    while (m < 11 && doy >= ml[m]) { doy -= ml[m]; m++; }
    char b[64]; snprintf(b, sizeof b, "%d %s %lld %02d:00", doy + 1, mn[m], (long long)year, hour); return b;
}

// ---- console command handler helpers ------------------------------------------------------------------------------------
// Only the FIRST argument is supported (the layout of further arguments is not established). Numeric arguments were verified
// in the real console (mk_pp 500); free-text arguments use the libc++ string branches and are UNTESTED.
struct Args {
    const uint8_t *raw;
    int count() const { int c = 0; return (raw && safe_read((uintptr_t)raw + 0xc, &c, 4)) ? c : 0; }
    // First argument as text (see the note above on what was verified). Empty if absent.
    std::string first() const {
        if (count() < 1) return "";
        uintptr_t p = 0; if (!safe_read((uintptr_t)raw, &p, 8) || !p) return "";
        uint8_t f[24]; if (!safe_read(p, f, 24)) return ""; char buf[96] = {0};
        if ((f[0] >= '0' && f[0] <= '9') || f[0] == '-') { safe_read(p, buf, 90); }                    // plain C string (numbers)
        else if (f[0] & 1) { uintptr_t d = 0; memcpy(&d, f + 16, 8); if (!d || !safe_read(d, buf, 90)) return ""; }   // long string
        else { memcpy(buf, f + 1, 22); }                                                               // short string
        return buf;
    }
    bool first_int(long *v) const { std::string s = first(); if (s.empty()) return false; char *e = nullptr; long x = strtol(s.c_str(), &e, 10); if (e == s.c_str()) return false; *v = x; return true; }
    bool first_double(double *v) const { std::string s = first(); if (s.empty()) return false; char *e = nullptr; double x = strtod(s.c_str(), &e); if (e == s.c_str()) return false; *v = x; return true; }
};
struct Reply {   // the game's result object: +0 success byte, +8 std::string shown in the console
    uint8_t *out;
    void say(const char *fmt, ...) __attribute__((format(printf, 2, 3))) { char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); out[0] = 1; ((std::string *)(out + 8))->assign(b); }
    void fail(const char *fmt, ...) __attribute__((format(printf, 2, 3))) { char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); out[0] = 0; ((std::string *)(out + 8))->assign(b); }
};
}  // namespace mk

// Defines and registers a console command `cmdname`. The body sees `args` (mk::Args) and `reply` (mk::Reply).
// Registration happens when the mod is loaded; the command appears in the game's console at startup.
#define MK_COMMAND(ident, cmdname, helptext, argmode) \
    static void mkcmd_##ident(mk::Args &args, mk::Reply &reply); \
    extern "C" __attribute__((visibility("default"))) void *mkcmd_entry_##ident(uint8_t *out, uint8_t *a) { \
        memset(out + 8, 0, 24); out[0] = 1; mk::Args args{a}; mk::Reply reply{out}; mkcmd_##ident(args, reply); return out; } \
    __attribute__((constructor)) static void mkcmd_reg_##ident() { \
        if (mk_register_command(cmdname, helptext, (argmode) == mk::TakesArgs ? "pp" : "test", (void *)&mkcmd_entry_##ident) < 0) \
            mk_log("sdk: could not register command %s", cmdname); } \
    static void mkcmd_##ident(mk::Args &args, mk::Reply &reply)
