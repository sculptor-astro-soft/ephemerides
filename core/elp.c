/* ELP/MPP02 truncada (ver elp.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "elp.h"
#include "gettext.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SEC (M_PI / 648000.0)
#define DEG (M_PI / 180.0)

typedef struct { int n, cap; int *i; double *a; } Main;               /* 4 multiplicadores por término */
typedef struct { int n, cap; int *i; double *a, *ph; } Pert;          /* 13 multiplicadores por término */

enum { M_LONG, M_LAT, M_DIST, NMAIN };
enum { P_LONG0, P_LONG1, P_LONG2, P_LONG3, P_LAT0, P_LAT1, P_LAT2, P_DIST0, P_DIST1, P_DIST2, P_DIST3, NPERT };
static const char *MAIN_NAME[NMAIN] = { "long", "lat", "dist" };
static const char *PERT_NAME[NPERT] = { "longT0", "longT1", "longT2", "longT3", "latT0", "latT1", "latT2",
                                        "distT0", "distT1", "distT2", "distT3" };

static Main mains[NMAIN];
static Pert perts[NPERT];
static int loaded;

static double Cw2_1, Cw3_1;

/* parámetros ajustados a DE405/DE406 */
#define Dw1_0  (-0.07008)
#define Dw2_0  0.20794
#define Dw3_0  (-0.07215)
#define Deart_0 (-0.00033)
#define Dperi  (-0.00749)
#define Dw1_1  (-0.35106)
#define Dgam   0.00085
#define De     (-0.00006)
#define Deart_1 0.00732
#define Dep    0.00224
#define Dw2_1  0.08017
#define Dw3_1  (-0.04317)
#define Dw1_2  (-0.03743)
#define Dw1_3  (-0.00018865)
#define Dw1_4  (-0.00001024)
#define Dw2_2  0.00470602
#define Dw2_3  (-0.00025213)
#define Dw3_2  (-0.00261070)
#define Dw3_3  (-0.00010712)

static void init_constants(void)
{
    const double am = 0.074801329, alpha = 0.002571881, xa = 2.0 * alpha / 3.0;
    const double bp[5][2] = { { 0.311079095, -0.103837907 }, { -0.004482398, 0.000668287 },
        { -0.001102485, -0.001298072 }, { 0.001056062, -0.000178028 }, { 0.000050928, -0.000037342 } };
    double w11 = (1732559343.73604 + Dw1_1) * SEC;
    double w21 = (14643420.3171 + Dw2_1) * SEC;
    double w31 = (-6967919.5383 + Dw3_1) * SEC;
    double x2 = w21 / w11, x3 = w31 / w11;
    double y2 = am * bp[0][0] + xa * bp[4][0], y3 = am * bp[0][1] + xa * bp[4][1];
    Cw2_1 = (x2 - y2) * Dw1_1 + y2 / am * Deart_1 + w11 * bp[1][0] * Dgam + w11 * bp[2][0] * De + w11 * bp[3][0] * Dep;
    Cw3_1 = (x3 - y3) * Dw1_1 + y3 / am * Deart_1 + w11 * bp[1][1] * Dgam + w11 * bp[2][1] * De + w11 * bp[3][1] * Dep;
}

void elp_free(void)
{
    for (int k = 0; k < NMAIN; k++) { free(mains[k].i); free(mains[k].a); }
    for (int k = 0; k < NPERT; k++) { free(perts[k].i); free(perts[k].a); free(perts[k].ph); }
    memset(mains, 0, sizeof mains);
    memset(perts, 0, sizeof perts);
    loaded = 0;
}

int elp_loaded(void) { return loaded; }

static int grow(void **p, int cap, size_t size)
{
    void *q = realloc(*p, (size_t)cap * size);
    if (!q) return 0;
    *p = q;
    return 1;
}

int elp_load(const char *path, char *err, int errlen)
{
    elp_free();
    init_constants();
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(err, (size_t)errlen, _("no se pudo abrir: %s"), path); return 0; }
    char line[512];
    int lineno = 0, ok = 1;
    while (ok && fgets(line, sizeof line, f)) {
        lineno++;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        char kind, name[16];
        int pos;
        if (sscanf(line, " %c %15s%n", &kind, name, &pos) != 2) { ok = 0; break; }
        const char *p = line + pos;
        if (kind == 'M') {
            int k;
            for (k = 0; k < NMAIN && strcmp(name, MAIN_NAME[k]); k++) {}
            if (k == NMAIN) { ok = 0; break; }
            Main *m = &mains[k];
            if (m->n == m->cap) {
                m->cap = m->cap ? 2 * m->cap : 256;
                if (!grow((void **)&m->i, 4 * m->cap, sizeof(int)) || !grow((void **)&m->a, m->cap, sizeof(double))) {
                    ok = 0; break;
                }
            }
            int *ii = m->i + 4 * m->n;
            if (sscanf(p, "%d %d %d %d %lf", ii, ii + 1, ii + 2, ii + 3, m->a + m->n) != 5) { ok = 0; break; }
            m->n++;
        } else if (kind == 'P') {
            int k;
            for (k = 0; k < NPERT && strcmp(name, PERT_NAME[k]); k++) {}
            if (k == NPERT) { ok = 0; break; }
            Pert *s = &perts[k];
            if (s->n == s->cap) {
                s->cap = s->cap ? 2 * s->cap : 256;
                if (!grow((void **)&s->i, 13 * s->cap, sizeof(int)) || !grow((void **)&s->a, s->cap, sizeof(double)) ||
                    !grow((void **)&s->ph, s->cap, sizeof(double))) { ok = 0; break; }
            }
            int *ii = s->i + 13 * s->n;
            char *e;
            for (int j = 0; j < 13; j++) {
                long v = strtol(p, &e, 10);
                if (e == p) { ok = 0; break; }
                ii[j] = (int)v;
                p = e;
            }
            if (!ok) break;
            s->a[s->n] = strtod(p, &e);
            if (e == p) { ok = 0; break; }
            p = e;
            s->ph[s->n] = strtod(p, &e);
            if (e == p) { ok = 0; break; }
            s->n++;
        } else ok = 0;
    }
    fclose(f);
    if (!ok || mains[M_LONG].n == 0 || mains[M_DIST].n == 0) {
        snprintf(err, (size_t)errlen, _("%s: línea %d mal formada"), path, lineno);
        elp_free();
        return 0;
    }
    loaded = 1;
    return 1;
}

static double mod2pi(double x)
{
    return x - 2 * M_PI * floor((x + M_PI) / (2 * M_PI));
}

/* Argumentos: W1, D, F, l, l', luego Me Ve EM Ma Ju Sa Ur Ne zeta (el orden de los multiplicadores del archivo). */
static void arguments(double t, double a[14])
{
    double t2 = t * t, t3 = t * t2, t4 = t2 * t2;
    double w1 = (-142.0 + 18.0 / 60.0 + (59.95571 + Dw1_0) / 3600.0) * DEG + mod2pi((1732559343.73604 + Dw1_1) * t * SEC) +
        mod2pi((-6.8084 + Dw1_2) * t2 * SEC) + mod2pi((0.006604 + Dw1_3) * t3 * SEC) + mod2pi((-3.169e-5 + Dw1_4) * t4 * SEC);
    double w2 = (83.0 + 21.0 / 60.0 + (11.67475 + Dw2_0) / 3600.0) * DEG + mod2pi((14643420.3171 + Dw2_1 + Cw2_1) * t * SEC) +
        mod2pi((-38.2631 + Dw2_2) * t2 * SEC) + mod2pi((-0.045047 + Dw2_3) * t3 * SEC) + mod2pi(0.00021301 * t4 * SEC);
    double w3 = (125.0 + 2.0 / 60.0 + (40.39816 + Dw3_0) / 3600.0) * DEG + mod2pi((-6967919.5383 + Dw3_1 + Cw3_1) * t * SEC) +
        mod2pi((6.359 + Dw3_2) * t2 * SEC) + mod2pi((0.007625 + Dw3_3) * t3 * SEC) + mod2pi(-3.586e-5 * t4 * SEC);
    double ea = (100.0 + 27.0 / 60.0 + (59.13885 + Deart_0) / 3600.0) * DEG + mod2pi((129597742.293 + Deart_1) * t * SEC) +
        mod2pi(-0.0202 * t2 * SEC) + mod2pi(9e-6 * t3 * SEC) + mod2pi(1.5e-7 * t4 * SEC);
    double pomp = (102.0 + 56.0 / 60.0 + (14.45766 + Dperi) / 3600.0) * DEG + mod2pi(1161.24342 * t * SEC) +
        mod2pi(0.529265 * t2 * SEC) + mod2pi(-1.1814e-4 * t3 * SEC) + mod2pi(1.1379e-5 * t4 * SEC);
#define PL(d, m, s, n) mod2pi(((d) + (m) / 60.0 + (s) / 3600.0) * DEG + mod2pi((n) * t * SEC))
    a[0] = mod2pi(w1);
    a[1] = mod2pi(w1 - ea + M_PI);
    a[2] = mod2pi(w1 - w3);
    a[3] = mod2pi(w1 - w2);
    a[4] = mod2pi(ea - pomp);
    a[5] = PL(-108.0, 15.0, 3.216919, 538101628.66888);
    a[6] = PL(-179.0, 58.0, 44.758419, 210664136.45777);
    a[7] = PL(100.0, 27.0, 59.13885, 129597742.293);
    a[8] = PL(-5.0, 26.0, 3.642778, 68905077.65936);
    a[9] = PL(34.0, 21.0, 5.379392, 10925660.57335);
    a[10] = PL(50.0, 4.0, 38.902495, 4399609.33632);
    a[11] = PL(-46.0, 3.0, 4.354234, 1542482.57845);
    a[12] = PL(-56.0, 20.0, 56.808371, 786547.897);
    a[13] = mod2pi(w1 + 0.02438029560881907 * t);
#undef PL
}

static double main_sum(const Main *s, const double *a, int cosine)
{
    double sum = 0;
    for (int k = 0; k < s->n; k++) {
        const int *i = s->i + 4 * k;
        double ph = i[0] * a[1] + i[1] * a[2] + i[2] * a[3] + i[3] * a[4];
        sum += s->a[k] * (cosine ? cos(ph) : sin(ph));
    }
    return sum;
}

static double pert_sum(int key, const double *a)
{
    const Pert *s = &perts[key];
    double sum = 0;
    for (int k = 0; k < s->n; k++) {
        double ph = s->ph[k];
        const int *i = s->i + 13 * k;
        for (int j = 0; j < 13; j++)
            if (i[j]) ph += i[j] * a[j + 1];
        sum += s->a[k] * sin(ph);
    }
    return sum;
}

void elp_position(double t, double out[3])
{
    double a[14];
    arguments(t, a);
    double t2 = t * t, t3 = t2 * t, t4 = t2 * t2, t5 = t2 * t3;
    double lon = a[0] + main_sum(&mains[M_LONG], a, 0) + pert_sum(P_LONG0, a) + mod2pi(pert_sum(P_LONG1, a) * t) +
        mod2pi(pert_sum(P_LONG2, a) * t2) + mod2pi(pert_sum(P_LONG3, a) * t3);
    double lat = main_sum(&mains[M_LAT], a, 0) + pert_sum(P_LAT0, a) + mod2pi(pert_sum(P_LAT1, a) * t) +
        mod2pi(pert_sum(P_LAT2, a) * t2);
    double ra0 = 384747.961370173 / 384747.980674318;
    double r = ra0 * (main_sum(&mains[M_DIST], a, 1) + pert_sum(P_DIST0, a) + pert_sum(P_DIST1, a) * t +
        pert_sum(P_DIST2, a) * t2 + pert_sum(P_DIST3, a) * t3);
    double x0 = r * cos(lon) * cos(lat), y0 = r * sin(lon) * cos(lat), z0 = r * sin(lat);
    /* de la eclíptica de la fecha de la teoría a la eclíptica J2000 (precesión de Laskar) */
    double p = 0.10180391e-4 * t + 0.47020439e-6 * t2 - 0.5417367e-9 * t3 - 0.2507948e-11 * t4 + 0.463486e-14 * t5;
    double q = -0.113469002e-3 * t + 0.12372674e-6 * t2 + 0.12654170e-8 * t3 - 0.1371808e-11 * t4 - 0.320334e-14 * t5;
    double sq = sqrt(1 - p * p - q * q);
    out[0] = (1 - 2 * p * p) * x0 + 2 * p * q * y0 + 2 * p * sq * z0;
    out[1] = 2 * p * q * x0 + (1 - 2 * q * q) * y0 - 2 * q * sq * z0;
    out[2] = -2 * p * sq * x0 + 2 * q * sq * y0 + (1 - 2 * p * p - 2 * q * q) * z0;
}
