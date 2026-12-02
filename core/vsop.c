/* VSOP87A truncada (ver vsop.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "vsop.h"
#include "gettext.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Una coordenada de un cuerpo: los términos A cos(B + C t), cada uno con su potencia de t. */
typedef struct { int n, cap; unsigned char *power; double *a, *b, *c; } Series;

static const char *NAMES[VSOP_N] = { "mercury", "venus", "earth", "mars", "jupiter", "saturn", "uranus", "neptune" };
static Series series[VSOP_N][3];
static int loaded;

const char *vsop_name(VsopBody b) { return (unsigned)b < VSOP_N ? NAMES[b] : "?"; }
int vsop_loaded(void) { return loaded; }

void vsop_free(void)
{
    for (int b = 0; b < VSOP_N; b++)
        for (int k = 0; k < 3; k++) {
            Series *s = &series[b][k];
            free(s->power); free(s->a); free(s->b); free(s->c);
        }
    memset(series, 0, sizeof series);
    loaded = 0;
}

static int push(Series *s, int power, double a, double b, double c)
{
    if (s->n == s->cap) {
        int cap = s->cap ? 2 * s->cap : 256;
        unsigned char *p = realloc(s->power, (size_t)cap);
        if (!p) return 0;
        s->power = p;
        double *q;
        if (!(q = realloc(s->a, (size_t)cap * sizeof *q))) return 0;
        s->a = q;
        if (!(q = realloc(s->b, (size_t)cap * sizeof *q))) return 0;
        s->b = q;
        if (!(q = realloc(s->c, (size_t)cap * sizeof *q))) return 0;
        s->c = q;
        s->cap = cap;
    }
    s->power[s->n] = (unsigned char)power;
    s->a[s->n] = a; s->b[s->n] = b; s->c[s->n] = c;
    s->n++;
    return 1;
}

int vsop_load(const char *path, char *err, int errlen)
{
    vsop_free();
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(err, (size_t)errlen, _("no se pudo abrir: %s"), path); return 0; }
    char line[256], body[16], coord[4];
    int lineno = 0, ok = 1;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        int power;
        double a, b, c;
        if (sscanf(line, "%15s %3s %d %lf %lf %lf", body, coord, &power, &a, &b, &c) != 6 || power < 0 || power > 5 ||
            coord[1] || coord[0] < 'x' || coord[0] > 'z') { ok = 0; break; }
        int k;
        for (k = 0; k < VSOP_N && strcmp(body, NAMES[k]); k++) {}
        if (k == VSOP_N || !push(&series[k][coord[0] - 'x'], power, a, b, c)) { ok = 0; break; }
    }
    fclose(f);
    if (!ok || series[VSOP_EARTH][0].n == 0) {
        snprintf(err, (size_t)errlen, _("%s: línea %d mal formada"), path, lineno);
        vsop_free();
        return 0;
    }
    loaded = 1;
    return 1;
}

static double sum(const Series *s, double tm)
{
    double by_power[6] = { 0 };
    for (int k = 0; k < s->n; k++) by_power[s->power[k]] += s->a[k] * cos(s->b[k] + s->c[k] * tm);
    double r = 0;
    for (int p = 5; p >= 0; p--) r = r * tm + by_power[p];
    return r;
}

void vsop_helio(VsopBody b, double tm, double out[3])
{
    for (int k = 0; k < 3; k++) out[k] = (unsigned)b < VSOP_N ? sum(&series[b][k], tm) : 0;
}
