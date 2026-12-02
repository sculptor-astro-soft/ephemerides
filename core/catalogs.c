/* Ephemerides — los catálogos del plan. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "catalogs.h"
#include "gettext.h"

#include "catalog_tables.h"

#define COUNT(a) ((int)(sizeof a / sizeof a[0]))

/* ------------------------------------------------------------------ cielo profundo */
static CatDso *dso;
static int ndso;

/* Magnitudes visuales de galaxias brillantes cuyo valor en OpenNGC es fotográfico o falta (como en Star Planner). */
static const struct { const char *id; double v; } VMAG[] = {
    { "NGC0253", 7.1 }, { "NGC0055", 7.9 }, { "NGC0300", 8.1 }, { "NGC0247", 9.1 }, { "NGC5236", 7.5 },
    { "NGC5128", 6.8 }, { "NGC4594", 8.0 }, { "NGC0598", 5.7 }, { "NGC1316", 8.5 }, { "NGC1365", 9.6 },
    { "NGC7793", 9.1 }, { "NGC4945", 8.4 }, { "NGC3115", 8.9 }, { "NGC2997", 9.4 }, { "NGC4697", 9.2 },
    { "NGC5055", 8.6 }, { "NGC4736", 8.2 }, { "NGC3031", 6.9 },
};

static int kind_of(const char *t, DsoKind *k)
{
    if (!strcmp(t, "OCl")) *k = DSO_OPEN_CLUSTER;
    else if (!strcmp(t, "GCl")) *k = DSO_GLOBULAR;
    else if (!strcmp(t, "PN")) *k = DSO_PLANETARY;
    else if (!strcmp(t, "G")) *k = DSO_GALAXY;
    else if (!strcmp(t, "HII") || !strcmp(t, "EmN") || !strcmp(t, "Neb") || !strcmp(t, "RfN") || !strcmp(t, "SNR") ||
             !strcmp(t, "Cl+N")) *k = DSO_NEBULA;
    else return 0;
    return 1;
}

/* Parte una línea CSV con comillas; devuelve cuántos campos. */
static int split_csv(char *s, char **f, int max)
{
    int n = 0, q = 0;
    char *w = s;
    f[n++] = w;
    for (char *r = s; *r && *r != '\n' && *r != '\r'; r++) {
        if (*r == '"') { q = !q; continue; }
        if (*r == ',' && !q) {
            *w++ = 0;
            if (n < max) f[n++] = w;
            continue;
        }
        *w++ = *r;
    }
    *w = 0;
    return n;
}

static double num(const char *s) { char *e; double v = strtod(s, &e); return e == s ? NAN : v; }

int cat_dso_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    cat_dso_free();
    char line[512];
    int cap = 0;
    if (!fgets(line, sizeof line, f)) { fclose(f); return -1; }
    while (fgets(line, sizeof line, f)) {
        char *c[16];
        if (split_csv(line, c, 16) < 13) continue;
        DsoKind k;
        if (!kind_of(c[3], &k)) continue;
        double ra = num(c[4]), dec = num(c[5]);
        if (isnan(ra) || isnan(dec)) continue;
        if (ndso == cap) {
            cap = cap ? cap * 2 : 1024;
            CatDso *nd = realloc(dso, cap * sizeof *dso);
            if (!nd) break;
            dso = nd;
        }
        CatDso *o = &dso[ndso++];
        memset(o, 0, sizeof *o);
        snprintf(o->id, sizeof o->id, "%s", c[0]);
        snprintf(o->type, sizeof o->type, "%s", c[3]);
        o->kind = k;
        o->ra = ra;
        o->dec = dec;
        o->mag = num(c[6]);
        for (int i = 0; i < COUNT(VMAG); i++)
            if (!strcmp(VMAG[i].id, o->id)) o->mag = VMAG[i].v;
        o->maj = num(c[7]);
        o->min = num(c[8]);
        snprintf(o->messier, sizeof o->messier, "%s", c[10]);
        snprintf(o->caldwell, sizeof o->caldwell, "%s", c[11]);
        snprintf(o->common, sizeof o->common, "%s", c[12]);
    }
    fclose(f);
    return ndso;
}

int cat_dso_count(void) { return ndso; }
const CatDso *cat_dso_at(int i) { return i >= 0 && i < ndso ? &dso[i] : NULL; }
void cat_dso_free(void) { free(dso); dso = NULL; ndso = 0; }

void cat_dso_label(const CatDso *o, char *out, int n)
{
    if (o->messier[0]) { snprintf(out, n, "M %s", o->messier); return; }
    const char *p = o->id;
    int ic = !strncmp(p, "IC", 2);
    p += ic ? 2 : 3;
    while (*p == '0' && p[1]) p++;
    snprintf(out, n, "%s %s", ic ? "IC" : "NGC", p);
}

double cat_dso_surface(const CatDso *o)
{
    if (isnan(o->mag) || isnan(o->maj)) return NAN;
    double b = isnan(o->min) ? o->maj : o->min;
    double a = log10(M_PI / 4 * o->maj * b);
    return o->mag + 2.5 * (a > 0 ? a : 0);
}

const char *cat_dso_kind_name(DsoKind k)
{
    switch (k) {
    case DSO_OPEN_CLUSTER: return N_("Cúmulo abierto");
    case DSO_GLOBULAR: return N_("Cúmulo globular");
    case DSO_NEBULA: return N_("Nebulosa");
    case DSO_PLANETARY: return N_("Nebulosa planetaria");
    default: return N_("Galaxia");
    }
}

/* ------------------------------------------------------------------ dobles, Luna, lluvias */
int cat_double_count(void) { return COUNT(DOUBLES); }
const CatDouble *cat_double_at(int i) { return i >= 0 && i < COUNT(DOUBLES) ? &DOUBLES[i] : NULL; }

int cat_lunar_count(void) { return COUNT(LUNAR); }
const CatLunar *cat_lunar_at(int i) { return i >= 0 && i < COUNT(LUNAR) ? &LUNAR[i] : NULL; }

const char *cat_lunar_kind_name(LunKind k)
{
    switch (k) {
    case LUN_CRATER: return N_("cráter");
    case LUN_MOUNTAIN: return N_("montaña");
    case LUN_MARE: return N_("mar");
    case LUN_RILLE: return N_("grieta");
    case LUN_SCARP: return N_("escarpa");
    case LUN_VALLEY: return N_("valle");
    case LUN_PROMONTORY: return N_("promontorio");
    case LUN_RIDGE: return N_("dorsal");
    default: return N_("domo");
    }
}

static const CatClair CLAIR[] = {
    { "Lunar X (Werner)", 358.6, 1.2, -25.0, 1.0 },
    { "Lunar V (Ukert)", 358.6, 1.2, 8.0, 1.0 },
};

int cat_clair_count(void) { return COUNT(CLAIR); }
const CatClair *cat_clair_at(int i) { return i >= 0 && i < COUNT(CLAIR) ? &CLAIR[i] : NULL; }

int cat_shower_count(void) { return COUNT(SHOWERS); }
const CatShower *cat_shower_at(int i) { return i >= 0 && i < COUNT(SHOWERS) ? &SHOWERS[i] : NULL; }
