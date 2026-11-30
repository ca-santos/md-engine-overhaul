// Diagnostic and lab helper exports compiled into spectator-lab (included inside extern "C").
// Nothing runs unless invoked by a lab injector snippet or console command.

__attribute__((visibility("default")))
int mk_spec_hours() {
    return (int)mk::hours();
}

__attribute__((visibility("default")))
int mk_spec_player_country() {
    return mk::player_country();
}

__attribute__((visibility("default")))
int mk_spec_observe_now() {
    if (!mk::game_state()) return -1;
    auto res = spec_lab::toggle_observe();
    mk_log("SPEC observe: ok=%d msg='%s'", (int)res.ok, res.msg.c_str());
    return res.ok ? 1 : 0;
}

__attribute__((visibility("default")))
int mk_spec_set_global_flag(const char *name, int days) {
    int r = spec_lab::set_global_flag_days(name, days);
    if (r > 0) {
        mk_log("SPEC flag: set global flag %s (token %d) for %d days", name, r, days);
    } else {
        mk_log("SPEC flag: failed for %s (err=%d)", name ? name : "(null)", r);
    }
    return r;
}
