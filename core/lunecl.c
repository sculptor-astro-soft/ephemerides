/* Eclipses de Luna (ver lunecl.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "lunecl.h"
#include "ephem.h"
#include "sastime.h"

#include <string.h>

#define D PR_D2R
#define MOON_RADIUS_KM 1737.4
#define MIN (1.0 / 1440.0)

typedef struct { double sep, umbra, penumbra, moon_r; double anti[3], moon[3]; } Shadow;

static Shadow shadow(double jd)
{
    Shadow s;
    double t = sas_centuries_tt(jd), sun[3], r_au, vel[3];
    pr_sun(jd, t, sun, &r_au);
    pr_earth_velocity(t, vel);
    pr_moon(jd, vel, t, s.moon);
    pr_scale(sun, -1.0, s.anti);
    double dist = pr_len(s.moon);                       /* radios terrestres */
    double pi_m = asin(1.0 / dist) / D;
    double pi_s = 8.794 / 3600.0 / r_au;
    double s_s = 959.63 / 3600.0 / r_au;
    s.moon_r = asin(MOON_RADIUS_KM / (dist * PR_A_E)) / D;
    s.umbra = pi_m + pi_s - s_s + pi_m / 85.0;
    s.penumbra = pi_m + pi_s + s_s + pi_m / 85.0;
    s.sep = pr_angle(s.anti, s.moon) / D;
    return s;
}

void lunecl_geometry(double jd, LunEclGeometry *out)
{
    Shadow s = shadow(jd);
    double ra1, de1, ra2, de2;
    pr_radec(s.anti, &ra1, &de1);
    pr_radec(s.moon, &ra2, &de2);
    double dra = fmod(ra2 - ra1 + 3 * M_PI, 2 * M_PI) - M_PI;
    out->east = dra / D * cos(de1) * 60;
    out->north = (de2 - de1) / D * 60;
    out->umbra = s.umbra * 60;
    out->penumbra = s.penumbra * 60;
    out->moon_r = s.moon_r * 60;
}

static double lvl_pen(const Shadow *s) { return s->sep - (s->penumbra + s->moon_r); }
static double lvl_umb(const Shadow *s) { return s->sep - (s->umbra + s->moon_r); }
static double lvl_tot(const Shadow *s) { return s->sep - (s->umbra - s->moon_r); }

static double contact(double (*level)(const Shadow *), double tm, const Shadow *at_max, int before)
{
    if (level(at_max) > 0) return NAN;
    double lo = before ? tm - 4.0 / 24 : tm, hi = before ? tm : tm + 4.0 / 24;
    for (int i = 0; i < 26; i++) {
        double m = (lo + hi) / 2;
        Shadow s = shadow(m);
        int inside = level(&s) <= 0;
        if (before) { if (inside) hi = m; else lo = m; }
        else { if (inside) lo = m; else hi = m; }
    }
    return (lo + hi) / 2;
}

int lunecl_around(double around, LunEclipse *out)
{
    EpMoonPhase ph;
    ep_moon_phase(around, &ph);
    if (ph.elongation < 150) return 0;
    double tmin = around - 1, smin = 1e9;
    for (double t = around - 1; t <= around + 1; t += 10 * MIN) {
        Shadow s = shadow(t);
        double d = lvl_pen(&s);
        if (d < smin) { smin = d; tmin = t; }
    }
    if (smin > 0) return 0;
    double a = tmin - 10 * MIN, b = tmin + 10 * MIN;
    for (int i = 0; i < 30; i++) {
        double m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
        if (shadow(m1).sep < shadow(m2).sep) b = m2; else a = m1;
    }
    double tm = (a + b) / 2;
    Shadow s = shadow(tm);
    memset(out, 0, sizeof *out);
    out->max = tm;
    out->umbral_mag = (s.umbra + s.moon_r - s.sep) / (2 * s.moon_r);
    out->penumbral_mag = (s.penumbra + s.moon_r - s.sep) / (2 * s.moon_r);
    out->kind = out->umbral_mag >= 1 ? LUNECL_TOTAL : out->umbral_mag > 0 ? LUNECL_PARTIAL : LUNECL_PENUMBRAL;
    out->p1 = contact(lvl_pen, tm, &s, 1);
    out->u1 = contact(lvl_umb, tm, &s, 1);
    out->u2 = contact(lvl_tot, tm, &s, 1);
    out->u3 = contact(lvl_tot, tm, &s, 0);
    out->u4 = contact(lvl_umb, tm, &s, 0);
    out->p4 = contact(lvl_pen, tm, &s, 0);
    return 1;
}

int lunecl_between(double from, double to, LunEclipse *out, int max)
{
    int n = 0;
    EpMoonPhase ph;
    ep_moon_phase(from - 1, &ph);
    double a = ph.elongation;
    ep_moon_phase(from, &ph);
    double b = ph.elongation;
    for (double t = from; t < to && n < max; t += 1) {
        ep_moon_phase(t + 1, &ph);
        double c = ph.elongation;
        if (b >= a && b >= c && b > 170) {
            LunEclipse e;
            if (lunecl_around(t, &e) && (n == 0 || fabs(out[n - 1].max - e.max) > 5)) out[n++] = e;
        }
        a = b;
        b = c;
    }
    return n;
}
