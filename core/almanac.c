/* Ephemerides — el calendario y los fenómenos de la noche. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "almanac.h"
#include "gettext.h"
#include "precise.h"
#include "sastime.h"

#define D (M_PI / 180.0)
#define HOUR (1.0 / 24)
#define MINUTE (1.0 / 1440)

static double norm360(double a) { a = fmod(a, 360.0); return a < 0 ? a + 360.0 : a; }
static double norm180(double a) { a = norm360(a); return a > 180.0 ? a - 360.0 : a; }

static double sun_lon(double jd, double *r)
{
    double t = sas_centuries_tt(jd), sd[3], rr, lon, lat;
    pr_sun(jd, t, sd, &rr);
    if (r) *r = rr;
    pr_ecliptic_of_date(sd, t, &lon, &lat);
    return norm360(lon / D);   /* aparente: pr_sun ya incluye la aberración */
}

static double moon_lon(double jd)
{
    double t = sas_centuries_tt(jd), vel[3], m[3], lon, lat;
    pr_earth_velocity(t, vel);
    pr_moon(jd, vel, t, m);
    pr_ecliptic_of_date(m, t, &lon, &lat);
    return norm360(lon / D);
}

/* ------------------------------------------------------------------ el calendario */
typedef double (*AngleF)(double jd);

static double f_sun(double jd) { return sun_lon(jd, NULL); }
static double f_elong(double jd) { return moon_lon(jd) - sun_lon(jd, NULL); }

/* Cuándo f (un ángulo) pasa por target subiendo. */
static int crossings(AngleF f, double target, double from, double to, double step, double *out, int max)
{
    int n = 0;
    double t0 = from, v0 = norm180(f(t0) - target);
    while (t0 < to && n < max) {
        double t1 = fmin(t0 + step, to), v1 = norm180(f(t1) - target);
        if (v0 < 0 && v1 >= 0 && v1 - v0 < 90) {
            double a = t0, b = t1;
            for (int i = 0; i < 24; i++) {
                double m = (a + b) / 2;
                if (norm180(f(m) - target) < 0) a = m; else b = m;
            }
            out[n++] = (a + b) / 2;
        }
        t0 = t1;
        v0 = v1;
    }
    return n;
}

static int by_jd(const void *a, const void *b)
{
    double x = ((const AlmMoment *)a)->jd, y = ((const AlmMoment *)b)->jd;
    return x < y ? -1 : x > y;
}

static double sun_r(double jd) { double r; sun_lon(jd, &r); return r; }

int alm_moments(double from, double to, AlmMoment *out, int max)
{
    int n = 0;
    double at[16];
    for (int k = 0; k < 4; k++) {
        int c = crossings(f_sun, 90.0 * k, from, to, 6 * HOUR, at, 16);
        for (int i = 0; i < c && n < max; i++) out[n++] = (AlmMoment){ ALM_MARCH_EQUINOX + k, at[i], 0 };
    }
    for (int k = 0; k < 4; k++) {
        int c = crossings(f_elong, 90.0 * k, from, to, HOUR, at, 16);
        for (int i = 0; i < c && n < max; i++) out[n++] = (AlmMoment){ ALM_NEW_MOON + k, at[i], 0 };
    }
    /* perihelio y afelio: los extremos de la distancia Tierra–Sol */
    double step = 6 * HOUR, t = from - 2 * step;
    double prev = sun_r(t), cur = sun_r(t + step);
    t += step;
    while (t < to + 2 * step && n < max) {
        double next = sun_r(t + step);
        if ((cur < prev && cur <= next) || (cur > prev && cur >= next)) {
            int mn = cur < prev;
            double a = t - step, b = t + step;
            for (int i = 0; i < 40; i++) {
                double m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
                if ((sun_r(m1) < sun_r(m2)) == mn) b = m2; else a = m1;
            }
            double tm = (a + b) / 2;
            if (tm >= from && tm <= to) out[n++] = (AlmMoment){ mn ? ALM_PERIHELION : ALM_APHELION, tm, sun_r(tm) };
        }
        prev = cur;
        cur = next;
        t += step;
    }
    qsort(out, n, sizeof *out, by_jd);
    return n;
}

const char *alm_kind_name(AlmKind k)
{
    switch (k) {
    case ALM_MARCH_EQUINOX: return N_("Equinoccio de marzo");
    case ALM_JUNE_SOLSTICE: return N_("Solsticio de junio");
    case ALM_SEPTEMBER_EQUINOX: return N_("Equinoccio de septiembre");
    case ALM_DECEMBER_SOLSTICE: return N_("Solsticio de diciembre");
    case ALM_PERIHELION: return N_("La Tierra en el perihelio");
    case ALM_APHELION: return N_("La Tierra en el afelio");
    case ALM_NEW_MOON: return N_("Luna nueva");
    case ALM_FIRST_QUARTER: return N_("Cuarto creciente");
    case ALM_FULL_MOON: return N_("Luna llena");
    default: return N_("Cuarto menguante");
    }
}

static double elong(EpBody b, double jd) { EpPlanet p; ep_planet(b, jd, &p); return p.elongation; }

int alm_greatest_elongation(EpBody b, double around, int days, AlmElongation *out)
{
    double best = NAN;
    double t = around - days, p0 = elong(b, t - 1), p1 = elong(b, t);
    while (t <= around + days) {
        double p2 = elong(b, t + 1);
        if (p1 >= p0 && p1 > p2 && (isnan(best) || fabs(t - around) < fabs(best - around))) best = t;
        p0 = p1;
        p1 = p2;
        t += 1;
    }
    if (isnan(best)) return 0;
    double a = best - 1, c = best + 1;
    for (int i = 0; i < 30; i++) {
        double m1 = a + (c - a) / 3, m2 = c - (c - a) / 3;
        if (elong(b, m1) > elong(b, m2)) c = m2; else a = m1;
    }
    double tm = (a + c) / 2;
    EpPlanet p;
    ep_planet(b, tm, &p);
    out->jd = tm;
    out->angle = p.elongation;
    out->east = norm180(p.lon - sun_lon(tm, NULL)) > 0;
    return 1;
}

double alm_opposition(EpBody b, double around)
{
    double best = around, be = -1;
    for (double t = around - 70; t <= around + 70; t += 1) {
        double e = elong(b, t);
        if (e > be) { be = e; best = t; }
    }
    if (be < 170) return NAN;
    double a = best - 1, c = best + 1;
    for (int i = 0; i < 30; i++) {
        double m1 = a + (c - a) / 3, m2 = c - (c - a) / 3;
        if (elong(b, m1) > elong(b, m2)) c = m2; else a = m1;
    }
    return (a + c) / 2;
}

/* ------------------------------------------------------------------ la Gran Mancha Roja */
static PhenGrs grs = { 2461192.5, 91.0, 2.0, "Sky & Telescope" };   /* 2026-06-01 0 h UT */

void phen_grs_model(PhenGrs *out) { *out = grs; }

double phen_grs_longitude(double jd) { return norm360(grs.ref_lon + grs.drift * (jd - grs.ref_jd) / 30.4375); }

int phen_grs_parse(const char *path, double now, PhenGrs *out, double *expires)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    enum { MAXP = 4096 };
    static double pj[MAXP], pl[MAXP];
    int n = 0;
    char line[256];
    while (fgets(line, sizeof line, f) && n < MAXP) {
        int y, mo, d;
        double lon;
        if (sscanf(line, "%d %d %d %lf", &y, &mo, &d, &lon) != 4 || y < 1900 || mo < 1 || mo > 12 || d < 1 || d > 31)
            continue;
        double jd = sas_jd(y, mo, d, 0, 0, 0);
        if (jd > now + 30) continue;
        pj[n] = jd;
        pl[n++] = lon;
    }
    fclose(f);
    if (n < 2) return 0;
    int last = 0;
    for (int i = 1; i < n; i++)
        if (pj[i] > pj[last]) last = i;
    int older = -1;
    for (int i = 0; i < n; i++)   /* la medida más nueva con al menos 9 meses de diferencia */
        if (pj[last] - pj[i] >= 9 * 30.4375 && (older < 0 || pj[i] > pj[older])) older = i;
    if (older < 0)
        for (int i = 0; i < n; i++)
            if (i != last && (older < 0 || pj[i] > pj[older])) older = i;
    if (older < 0 || pj[last] == pj[older]) return 0;
    double drift = (pl[last] - pl[older]) / ((pj[last] - pj[older]) / 30.4375);
    if (isnan(drift) || fabs(drift) > 8) return 0;
    int y, mo, d, h, mi;
    double s;
    sas_cal(pj[last], &y, &mo, &d, &h, &mi, &s);
    out->ref_jd = pj[last];
    out->ref_lon = norm360(pl[last]);
    out->drift = drift;
    snprintf(out->source, sizeof out->source, "JUPOS %04d-%02d", y, mo);
    if (expires) *expires = pj[last] + 60;
    return 1;
}

int phen_grs_load(const char *path, double now)
{
    PhenGrs g;
    if (!phen_grs_parse(path, now, &g, NULL)) return 0;
    grs = g;
    return 1;
}

static double grs_off(double jd, double lon)
{
    EpJupiter j;
    ep_jupiter(jd, &j);
    return norm180(j.omega2 - lon);
}

int phen_grs_transits(double from, double to, double lon, double *out, int max)
{
    int n = 0;
    double t0 = from, v0 = grs_off(t0, lon);
    while (t0 < to && n < max) {
        double t1 = fmin(t0 + 10 * MINUTE, to), v1 = grs_off(t1, lon);
        if (v0 <= 0 && v1 > 0 && v1 - v0 < 90) {
            double a = t0, b = t1;
            for (int i = 0; i < 20; i++) {
                double m = (a + b) / 2;
                if (grs_off(m, lon) <= 0) a = m; else b = m;
            }
            out[n++] = (a + b) / 2;
        }
        t0 = t1;
        v0 = v1;
    }
    return n;
}

int phen_jupiter_events(double from, double to, JupEvent *out, int max)
{
    int n = 0;
    EpJupiter prev, now;
    ep_jupiter(from, &prev);
    for (double t = from; t < to && n < max;) {
        double t1 = fmin(t + 2 * MINUTE, to);
        ep_jupiter(t1, &now);
        for (int i = 0; i < 4; i++) {
            const EpGalilean *a = &prev.moons[i], *b = &now.moons[i];
            int was[4] = { a->transit, a->shadow_on_disk, a->occulted, a->eclipsed };
            int is[4] = { b->transit, b->shadow_on_disk, b->occulted, b->eclipsed };
            for (int k = 0; k < 4 && n < max; k++) {
                if (!was[k] && is[k]) out[n++] = (JupEvent){ t1, i, (JupKind)(2 * k) };
                else if (was[k] && !is[k] && n < max) out[n++] = (JupEvent){ t1, i, (JupKind)(2 * k + 1) };
            }
        }
        prev = now;
        t = t1;
    }
    return n;
}

const char *phen_jup_kind_name(JupKind k)
{
    switch (k) {
    case JUP_TRANSIT_START: return N_("entra al disco");
    case JUP_TRANSIT_END: return N_("sale del disco");
    case JUP_SHADOW_START: return N_("su sombra entra al disco");
    case JUP_SHADOW_END: return N_("su sombra sale del disco");
    case JUP_OCC_START: return N_("se oculta detrás de Júpiter");
    case JUP_OCC_END: return N_("reaparece detrás de Júpiter");
    case JUP_ECL_START: return N_("entra en la sombra de Júpiter");
    default: return N_("sale de la sombra de Júpiter");
    }
}

const char *phen_moon_name(int i)
{
    static const char *N[] = { N_("Ío"), N_("Europa"), N_("Ganimedes"), N_("Calisto") };
    return i >= 0 && i < 4 ? N[i] : "?";
}

/* ------------------------------------------------------------------ conjunciones */
static const struct { const char *name; double ra, dec; } BRIGHT[] = {
    { "Aldebaran", 68.98, 16.51 }, { "Regulus", 152.09, 11.97 }, { "Spica", 201.30, -11.16 },
    { "Antares", 247.35, -26.43 }, { "Pollux", 116.33, 28.03 }, { "Pleiades", 56.75, 24.12 },
};
#define NBRIGHT ((int)(sizeof BRIGHT / sizeof BRIGHT[0]))
static const EpBody CONJ_BODIES[] = { EP_MOON, EP_MERCURY, EP_VENUS, EP_MARS, EP_JUPITER, EP_SATURN };
#define NCB 6
#define NC (NCB + NBRIGHT)

static const char *conj_name(int i) { return i < NCB ? ep_body_key(CONJ_BODIES[i]) : BRIGHT[i - NCB].name; }

/* posiciones topocéntricas de la fecha (°) y radio aparente (°) */
static void conj_positions(double jd, const EpSite *s, double *ra, double *dec, double *rad)
{
    for (int i = 0; i < NCB; i++) {
        EpPos p;
        ep_position(CONJ_BODIES[i], jd, s, &p);
        ra[i] = p.ra;
        dec[i] = p.dec;
        rad[i] = CONJ_BODIES[i] == EP_MOON ? asin(1737.4 / p.dist_km) / D : 0;
    }
    double t = sas_centuries_tt(jd);
    for (int k = 0; k < NBRIGHT; k++) {
        double u[3] = { cos(BRIGHT[k].dec * D) * cos(BRIGHT[k].ra * D), cos(BRIGHT[k].dec * D) * sin(BRIGHT[k].ra * D),
                        sin(BRIGHT[k].dec * D) }, v[3], r, d;
        pr_to_date(u, t, v);
        pr_radec(v, &r, &d);
        ra[NCB + k] = r / D;
        dec[NCB + k] = d / D;
        rad[NCB + k] = 0;
    }
}

static double conj_limit(int a, int b)
{
    int sa = a >= NCB, sb = b >= NCB, ma = a == 0, mb = b == 0;
    if (sa && sb) return -1;
    if (ma || mb) return (sa || sb) ? 2.5 : 5.0;
    if (sa || sb) return 1.5;
    return 3.0;
}

static double pair_sep(int a, int b, double jd, const EpSite *s, double *radii)
{
    double ra[NC], dec[NC], rad[NC];
    conj_positions(jd, s, ra, dec, rad);
    if (radii) *radii = rad[a] + rad[b];
    return ep_separation(ra[a], dec[a], ra[b], dec[b]);
}

static int by_conj(const void *x, const void *y)
{
    double a = ((const PhenConj *)x)->jd, b = ((const PhenConj *)y)->jd;
    return a < b ? -1 : a > b;
}

int phen_conjunctions(double from, double to, const EpSite *s, PhenConj *out, int max)
{
    const double step = 10 * MINUTE;
    double best_t[NC][NC], best_s[NC][NC];
    for (int i = 0; i < NC; i++)
        for (int j = 0; j < NC; j++) best_s[i][j] = 1e9, best_t[i][j] = from;
    for (double t = from; t <= to + 1e-9; t += step) {
        double ra[NC], dec[NC], rad[NC];
        conj_positions(t, s, ra, dec, rad);
        for (int i = 0; i < NC; i++)
            for (int j = i + 1; j < NC; j++) {
                double d = ep_separation(ra[i], dec[i], ra[j], dec[j]);
                if (d < best_s[i][j]) { best_s[i][j] = d; best_t[i][j] = t; }
            }
    }
    int n = 0;
    for (int i = 0; i < NC; i++)
        for (int j = i + 1; j < NC && n < max; j++) {
            if (best_s[i][j] > conj_limit(i, j)) continue;
            double a = fmax(from, best_t[i][j] - step), b = fmin(to, best_t[i][j] + step);
            for (int k = 0; k < 16; k++) {
                double m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
                if (pair_sep(i, j, m1, s, NULL) < pair_sep(i, j, m2, s, NULL)) b = m2; else a = m1;
            }
            double tm = (a + b) / 2, radii;
            double sep = pair_sep(i, j, tm, s, &radii);
            PhenConj *c = &out[n++];
            snprintf(c->a, sizeof c->a, "%s", conj_name(i));
            snprintf(c->b, sizeof c->b, "%s", conj_name(j));
            c->jd = tm;
            c->sep = sep;
            c->occultation = sep < radii;
        }
    qsort(out, n, sizeof *out, by_conj);
    return n;
}

double phen_body_altitude(const char *name, double jd, const EpSite *s)
{
    int b = ep_body_from_key(name);
    if (b >= 0) return ep_altitude((EpBody)b, jd, s);
    for (int k = 0; k < NBRIGHT; k++)
        if (!strcmp(BRIGHT[k].name, name)) {
            EpFrame f;
            double alt;
            ep_frame(jd, s, &f);
            ep_frame_altaz(&f, BRIGHT[k].ra, BRIGHT[k].dec, &alt, NULL);
            return alt;
        }
    return NAN;
}

/* ------------------------------------------------------------------ lluvias */
static int in_range(double l, double a, double b) { return a <= b ? (l >= a && l <= b) : (l >= a || l <= b); }

int phen_showers(double from, double to, const EpSite *s, PhenNelm nelm, void *data, PhenShower *out, int max)
{
    double mid = (from + to) / 2, l = ep_solar_longitude_j2000(mid);
    int n = 0;
    for (int i = 0; i < cat_shower_count() && n < max; i++) {
        const CatShower *sh = cat_shower_at(i);
        if (!in_range(l, sh->begin, sh->end)) continue;
        double dl = norm180(l - sh->peak);
        PhenShower *o = &out[n++];
        o->shower = sh;
        o->zhr = sh->zhr * pow(10.0, -sh->sharp * fabs(dl));
        o->ra = norm360(sh->ra + sh->dra * dl);
        o->dec = fmax(-90, fmin(90, sh->dec + sh->ddec * dl));
        o->best = from;
        o->alt = -90;
        o->az = 0;
        double best_rate = -1;
        for (double t = from; t <= to + 1e-9; t += 15 * MINUTE) {
            EpFrame f;
            double h, az;
            ep_frame(t, s, &f);
            ep_frame_altaz(&f, o->ra, o->dec, &h, &az);
            int sun_up = ep_altitude(EP_SUN, t, s) > -12;
            double rate = (h <= 0 || sun_up) ? 0 : o->zhr * sin(h * D) / pow(sh->r, 6.5 - nelm(t, data));
            if (rate > best_rate || (rate == 0 && best_rate == 0 && h > o->alt)) {
                best_rate = rate;
                o->best = t;
                o->alt = h;
                o->az = az;
            }
        }
        o->rate = fmax(best_rate, 0);
        o->days_from_peak = dl / 0.9856;
    }
    return n;
}
