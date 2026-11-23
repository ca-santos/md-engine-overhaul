// Tests the defence reading on the player's own country (it has SAM wings on a land base): bases scanned, SAM found, distance from the SAM base to the raid target now selected in the raid panel.
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
#include "mk_strike.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) return; int step = -1; mag::rd(mgr + 0x48, &step, 4); uint64_t type = 0; mag::rd(mgr + 0x50, &type, 8); if (step < 1 || !mag::ptr_like(type)) { mk_log("INJ samtest: open the raid panel on a target first"); return; }
    strike::g_k = 6325.56; int pc = mk::player_country(); std::vector<strike::Def> defs; long n = strike::enum_sam(pc, mgr + 0x58, defs);
    mk_log("INJ samtest: country %d: %ld SAM missiles in range, %zu wings; scanned %d bases, %d with SAM, %ld SAM anywhere, nearest SAM base %.0f km", pc, n, defs.size(), strike::g_info.bases, strike::g_info.sam_bases, strike::g_info.sam_all, strike::g_info.nearest_km);
    { void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + env->slide))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + env->slide))(cp); uint64_t arr = 0; int nb = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &nb, 4); int shown = 0, land = 0;
      for (int i = 0; i < nb; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8)) continue; uint64_t prov = 0; mag::rd(base + 0x68, &prov, 8); std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); if (prov) land++; if (!w.empty() && shown < 6) { shown++; std::string ks; for (size_t k = 0; k < w.size() && k < 3; k++) ks += strike::vkey(w[k].equip) + "(" + std::to_string(w[k].count) + ") "; mk_log("INJ samtest: base %p prov %p wings %zu: %s", (void *)base, (void *)prov, w.size(), ks.c_str()); } }
      mk_log("INJ samtest: %d land bases of %d", land, nb); }
    int tag = 0; if (strike::target_owner(mgr + 0x58, &tag)) mk_log("INJ samtest: owner of the target = %d", tag);
}
