/* Ephemerides — cometas (Comets.kt de Star Planner). Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "comets.h"
#include "precise.h"
#include "sastime.h"
#include "vsop.h"

#define D (M_PI / 180.0)
#define GAUSS 0.01720209895

static Comet *list;
static int ncomets;

static double jd_of(int y, int m, double d)
{
    if (m <= 2) { y -= 1; m += 12; }
    int a = y / 100, b = 2 - a + a / 4;
    return floor(365.25 * (y + 4716)) + floor(30.6001 * (m + 1)) + d + b - 1524.5;
}

/* Columnas fijas (1 a n, inclusive) de una línea. */
static void col(const char *line, int len, int a, int b, char *out, int n)
{
    out[0] = 0;
    if (a > len) return;
    if (b > len) b = len;
    int k = 0;
    for (int i = a - 1; i < b && k < n - 1; i++) out[k++] = line[i];
    out[k] = 0;
    /* sin espacios a los lados */
    char *s = out;
    while (*s == ' ') s++;
    memmove(out, s, strlen(s) + 1);
    for (int i = (int)strlen(out) - 1; i >= 0 && (out[i] == ' ' || out[i] == '\n' || out[i] == '\r'); i--) out[i] = 0;
}

static int num(const char *s, double *v)
{
    char *e;
    if (!*s) return 0;
    *v = strtod(s, &e);
    return e != s;
}

static int parse_line(const char *line, Comet *c)
{
    int len = (int)strlen(line);
    if (len < 105) return 0;
    char b[80];
    double y, mo, d;
    col(line, len, 15, 18, b, sizeof b); if (!num(b, &y)) return 0;
    col(line, len, 20, 21, b, sizeof b); if (!num(b, &mo)) return 0;
    col(line, len, 23, 29, b, sizeof b); if (!num(b, &d)) return 0;
    c->tp = jd_of((int)y, (int)mo, d);
    col(line, len, 31, 39, b, sizeof b); if (!num(b, &c->q)) return 0;
    col(line, len, 42, 49, b, sizeof b); if (!num(b, &c->e)) return 0;
    col(line, len, 52, 59, b, sizeof b); if (!num(b, &c->w)) return 0;
    col(line, len, 62, 69, b, sizeof b); if (!num(b, &c->node)) return 0;
    col(line, len, 72, 79, b, sizeof b); if (!num(b, &c->inc)) return 0;
    col(line, len, 92, 95, b, sizeof b); if (!num(b, &c->h)) c->h = 99;
    col(line, len, 97, 100, b, sizeof b); if (!num(b, &c->k)) c->k = 4;
    col(line, len, 103, 158, c->name, sizeof c->name);
    return c->q > 0 && c->e >= 0;
}

int comets_count_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[512];
    int n = 0;
    Comet c;
    while (fgets(line, sizeof line, f)) n += parse_line(line, &c);
    fclose(f);
    return n;
}

int comets_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    comets_free();
    char line[512];
    int cap = 0;
    Comet c;
    while (fgets(line, sizeof line, f)) {
        if (!parse_line(line, &c)) continue;
        if (ncomets == cap) {
            cap = cap ? cap * 2 : 1024;
            Comet *nl = realloc(list, cap * sizeof *list);
            if (!nl) break;
            list = nl;
        }
        list[ncomets++] = c;
    }
    fclose(f);
    return ncomets;
}

int comets_count(void) { return ncomets; }
const Comet *comets_at(int i) { return i >= 0 && i < ncomets ? &list[i] : NULL; }
void comets_free(void) { free(list); list = NULL; ncomets = 0; }

void comets_helio(const Comet *c, double jde, double out[3])
{
    double dt = jde - c->tp, nu, r;
    if (fabs(c->e - 1.0) < 1e-4) {   /* parábola: ecuación de Barker */
        double wv = 3 * GAUSS / sqrt(2.0) / (c->q * sqrt(c->q)) * dt;
        double y = cbrt(wv / 2 + sqrt(wv * wv / 4 + 1)), s = y - 1 / y;
        nu = 2 * atan(s);
        r = c->q * (1 + s * s);
    } else if (c->e < 1.0) {
        double a = c->q / (1 - c->e), m = remainder(GAUSS / (a * sqrt(a)) * dt, 2 * M_PI);
        double ea = c->e > 0.8 ? M_PI * (m < 0 ? -1 : 1) : m;
        for (int i = 0; i < 50; i++) ea -= (ea - c->e * sin(ea) - m) / (1 - c->e * cos(ea));
        nu = 2 * atan(sqrt((1 + c->e) / (1 - c->e)) * tan(ea / 2));
        r = a * (1 - c->e * cos(ea));
    } else {
        double a = c->q / (c->e - 1), m = GAUSS / (a * sqrt(a)) * dt, hh = asinh(m / c->e);
        for (int i = 0; i < 60; i++) hh -= (c->e * sinh(hh) - hh - m) / (c->e * cosh(hh) - 1);
        nu = 2 * atan(sqrt((c->e + 1) / (c->e - 1)) * tanh(hh / 2));
        r = a * (c->e * cosh(hh) - 1);
    }
    double u = c->w * D + nu, o = c->node * D, i = c->inc * D;
    out[0] = r * (cos(o) * cos(u) - sin(o) * sin(u) * cos(i));
    out[1] = r * (sin(o) * cos(u) + cos(o) * sin(u) * cos(i));
    out[2] = r * sin(u) * sin(i);
}

int comets_seen(const Comet *c, double jd, CometSeen *s)
{
    double jde = jd + sas_tt_utc(jd) / 86400.0, e[3], p[3], g[3];
    vsop_helio(VSOP_EARTH, (jde - SAS_J2000) / 365250.0, e);
    comets_helio(c, jde, p);
    pr_sub(p, e, g);
    double delta = pr_len(g);
    comets_helio(c, jde - 0.0057755183 * delta, p);   /* tiempo de luz */
    pr_sub(p, e, g);
    delta = pr_len(g);
    double r = pr_len(p), re = pr_len(e);
    if (!(delta > 0) || !(r > 0)) return 0;
    double q[3], ra, dec;
    pr_ecl_to_eq(g, q);
    pr_radec(q, &ra, &dec);
    s->c = c;
    s->ra = fmod(ra / D + 360.0, 360.0);
    s->dec = dec / D;
    s->r = r;
    s->delta = delta;
    s->elongation = acos(fmax(-1, fmin(1, (re * re + delta * delta - r * r) / (2 * re * delta)))) / D;
    s->mag = c->h + 5 * log10(delta) + 2.5 * c->k * log10(r);
    return !isnan(s->mag);
}

int comets_tail(const CometSeen *s) { return s->r < 2.0; }
