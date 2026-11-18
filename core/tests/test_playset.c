// Unit test for nf_playset.h with a synthetic user directory (no game needed).  Run: core/tests/run_tests.sh
#include "../src/nf_playset.h"
#include <assert.h>
#include <sys/stat.h>
#include <unistd.h>
static void put(const char *path, const char *text) { FILE *f = fopen(path, "w"); assert(f); fputs(text, f); fclose(f); }
int main(void) {
    char dir[] = "/tmp/nf_playset_testXXXXXX"; assert(mkdtemp(dir)); char p[600];
    snprintf(p, sizeof p, "%s/mod", dir); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/dlc_load.json", dir);
    put(p, "{\n  \"enabled_mods\": [\n    \"mod/base_mod.mod\",\n    \"mod/ugc_42.mod\",\n    \"mod/missing.mod\"\n  ],\n  \"disabled_dlcs\": []\n}");
    snprintf(p, sizeof p, "%s/mod/base_mod.mod", dir); put(p, "version=\"1.0\"\ntags={\n\t\"Gameplay\"\n}\nname=\"Base Mod: A Test\"\npath=\"/x\"\n");
    snprintf(p, sizeof p, "%s/mod/ugc_42.mod", dir); put(p, "name = \"Missile Submod\"\n");
    snprintf(p, sizeof p, "%s/mod/not_enabled.mod", dir); put(p, "name=\"Not Enabled\"\n");
    nf_mod_list l; int n = nf_enabled_mod_names(dir, &l);
    assert(n == 3);
    assert(nf_mod_enabled(&l, "Base Mod: A Test")); assert(nf_mod_enabled(&l, "base_mod"));
    assert(nf_mod_enabled(&l, "Missile Submod")); assert(nf_mod_enabled(&l, "ugc_42")); assert(nf_mod_enabled(&l, "missing"));
    assert(!nf_mod_enabled(&l, "Not Enabled"));
    assert(nf_enabled_mod_names("/tmp/nf_does_not_exist", &l) == -1);
    assert(nf_in_csv("a,missile-system,b", "missile-system")); assert(!nf_in_csv("a,missile-systems", "missile-system")); assert(!nf_in_csv("", "a"));
    char nm[64]; assert(nf_descriptor_name("x=1\nname=\"Q\"\n", nm, sizeof nm) && !strcmp(nm, "Q")); assert(!nf_descriptor_name("filename=\"Q\"\n", nm, sizeof nm));
    puts("playset tests: ok"); return 0;
}
