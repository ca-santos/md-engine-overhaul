// Read-only. Per player launcher ship: base+0x78 (capacity?), slots FUN_1009e99a0, and every wing of the base with ALL entries of its equipment map (variant, raw amount, +0x74 count).
// Answers: why a ship with one wing shows two wings on the right of the "+" window, and where the missile capacity of a base is stored.
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); int n = 0; typedef int (*slots_t)(long);
    for (auto &s : ships) { if (n++ > 40) break; int cap = 0, cnt7c = 0; mag::rd(s.base + 0x78, &cap, 4); mag::rd(s.base + 0x7c, &cnt7c, 4); int slots = ((slots_t)(uintptr_t)(0x1009e99a0 + env->slide))((long)s.base);
        mk_log("INJ WM ship %-26s base %llx kind %d +0x78=%d slots=%d wings(nonempty)=%zu", s.name.c_str(), (unsigned long long)s.base, cnt7c, cap, slots, s.wings.size());
        std::vector<mag::Wing> all; mag::base_wings(s.base, all, true); uintptr_t last = 0;
        for (auto &w : all) { if (w.wp == last) continue; last = w.wp; uint64_t arr = rq(w.wp + 0x1c8 + 0x20); int ec = 0; mag::rd(w.wp + 0x1c8 + 0x2c, &ec, 4); int c74 = 0; mag::rd(w.wp + 0x74, &c74, 4);
            std::string e; for (int i = 0; i < ec && i < 16; i++) { uint64_t v = rq(arr + 16 * (uint64_t)i), am = rq(arr + 16 * (uint64_t)i + 8); char b[160]; snprintf(b, sizeof b, " [%s x%.2f]", mag::variant_name(v).c_str(), (int64_t)am / 1e5); e += b; }
            mk_log("INJ WM   wing %llx count74=%d entries=%d:%s", (unsigned long long)w.wp, c74, ec, e.c_str()); } }
    mk_log("INJ WM done");
}
