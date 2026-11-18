// nf_playset.h: which Hearts of Iron IV mods are enabled? Header only, plain C, no game dependency (unit tested in core/tests/test_playset.c).
//
// The launcher writes the active playset to <userdir>/dlc_load.json:  { "enabled_mods": [ "mod/ugc_123.mod", ... ], ... }
// Each entry is a descriptor file <userdir>/mod/<file>.mod containing a line  name="Mod Name".
// nf_enabled_mod_names() returns those names (and the descriptor file stems, so a plugin can also match "ugc_123").
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NF_MAX_MODS 128
#define NF_NAME_LEN 256

typedef struct { char names[NF_MAX_MODS][NF_NAME_LEN]; int n; } nf_mod_list;

static void nf_add_name(nf_mod_list *l, const char *s) {
    if (!s || !*s || l->n >= NF_MAX_MODS) return;
    for (int i = 0; i < l->n; i++) if (!strcmp(l->names[i], s)) return;
    snprintf(l->names[l->n++], NF_NAME_LEN, "%s", s);
}

static char *nf_read_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > (8 << 20)) { fclose(f); return NULL; }
    char *buf = (char *)malloc((size_t)sz + 1); if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, f); buf[got] = 0; fclose(f); return buf;
}

// value of  name="..."  in a .mod descriptor (first match at the start of a line); returns 0 when absent
static int nf_descriptor_name(const char *text, char *out, size_t cap) {
    const char *p = text;
    while (*p) {
        const char *line = p;
        while (*p && *p != '\n') p++;
        const char *s = line; while (s < p && (*s == ' ' || *s == '\t')) s++;
        if (p - s > 5 && !strncmp(s, "name", 4)) {
            const char *q = s + 4; while (q < p && (*q == ' ' || *q == '\t')) q++;
            if (q < p && *q == '=') { q++; while (q < p && (*q == ' ' || *q == '\t')) q++;
                if (q < p && *q == '"') { q++; const char *e = q; while (e < p && *e != '"') e++;
                    size_t n = (size_t)(e - q); if (n >= cap) n = cap - 1; memcpy(out, q, n); out[n] = 0; return 1; } } }
        if (*p) p++;
    }
    return 0;
}

// fills `l` with the name and the file stem of every enabled mod; returns the number of enabled entries found in dlc_load.json, or -1 if the file is missing
static int nf_enabled_mod_names(const char *userdir, nf_mod_list *l) {
    l->n = 0; char path[1400];
    snprintf(path, sizeof path, "%s/dlc_load.json", userdir);
    char *json = nf_read_file(path); if (!json) return -1;
    char *k = strstr(json, "\"enabled_mods\""); int count = 0;
    if (k) { char *lb = strchr(k, '['), *rb = lb ? strchr(lb, ']') : NULL;
        if (lb && rb) { char *p = lb;
            while (p < rb) { char *q1 = strchr(p, '"'); if (!q1 || q1 >= rb) break; char *q2 = strchr(q1 + 1, '"'); if (!q2 || q2 > rb) break;
                char rel[512]; size_t n = (size_t)(q2 - q1 - 1); if (n >= sizeof rel) n = sizeof rel - 1; memcpy(rel, q1 + 1, n); rel[n] = 0; p = q2 + 1; count++;
                const char *slash = strrchr(rel, '/'); char stem[256]; snprintf(stem, sizeof stem, "%s", slash ? slash + 1 : rel);
                size_t sl = strlen(stem); if (sl > 4 && !strcmp(stem + sl - 4, ".mod")) stem[sl - 4] = 0;
                nf_add_name(l, stem);
                char dpath[1500]; snprintf(dpath, sizeof dpath, "%s/%s", userdir, rel); char *d = nf_read_file(dpath);
                if (d) { char nm[NF_NAME_LEN]; if (nf_descriptor_name(d, nm, sizeof nm)) nf_add_name(l, nm); free(d); } } } }
    free(json); return count;
}

static int nf_mod_enabled(const nf_mod_list *l, const char *wanted) {
    for (int i = 0; i < l->n; i++) if (!strcmp(l->names[i], wanted)) return 1;
    return 0;
}

// comma separated list membership (for NF_ACTIVATE / NF_DEACTIVATE)
static int nf_in_csv(const char *csv, const char *id) {
    if (!csv || !*csv) return 0; size_t L = strlen(id); const char *p = csv;
    while (*p) { const char *e = p; while (*e && *e != ',') e++; if ((size_t)(e - p) == L && !strncmp(p, id, L)) return 1; p = *e ? e + 1 : e; }
    return 0;
}
