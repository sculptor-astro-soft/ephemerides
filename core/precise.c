/* Reducciones (ver precise.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "precise.h"
#include "elp.h"
#include "sastime.h"

double pr_dut1 = 0.0;

/* oblicuidad de la eclíptica J2000 de ELP/MPP02 y VSOP87 contra el ecuador ICRS */
#define EPS_J2000 (84381.406 * PR_AS)

static void rx(double a, const double *v, double *o)
{
    double c = cos(a), s = sin(a), y = c * v[1] + s * v[2], z = -s * v[1] + c * v[2];
    o[0] = v[0]; o[1] = y; o[2] = z;
}

static void ry(double a, const double *v, double *o)
{
    double c = cos(a), s = sin(a), x = c * v[0] - s * v[2], z = s * v[0] + c * v[2];
    o[0] = x; o[1] = v[1]; o[2] = z;
}

static void rz(double a, const double *v, double *o)
{
    double c = cos(a), s = sin(a), x = c * v[0] + s * v[1], y = -s * v[0] + c * v[1];
    o[0] = x; o[1] = y; o[2] = v[2];
}

void pr_ecl_to_eq(const double v[3], double out[3])
{
    double c = cos(EPS_J2000), s = sin(EPS_J2000), y = c * v[1] - s * v[2], z = s * v[1] + c * v[2];
    out[0] = v[0]; out[1] = y; out[2] = z;
}

void pr_nutation(double t, double *dpsi, double *deps, double *eps0)
{
    double om = (125.04452 - 1934.136261 * t) * PR_D2R;
    double l = (280.4665 + 36000.7698 * t) * PR_D2R;
    double lp = (218.3165 + 481267.8813 * t) * PR_D2R;
    *dpsi = (-17.20 * sin(om) - 1.32 * sin(2 * l) - 0.23 * sin(2 * lp) + 0.21 * sin(2 * om)) * PR_AS;
    *deps = (9.20 * cos(om) + 0.57 * cos(2 * l) + 0.10 * cos(2 * lp) - 0.09 * cos(2 * om)) * PR_AS;
    *eps0 = (84381.448 - 46.8150 * t - 0.00059 * t * t + 0.001813 * t * t * t) * PR_AS;
}

void pr_to_date(const double v[3], double t, double out[3])
{
    double t2 = t * t, t3 = t2 * t;
    double z = (2306.2181 * t + 1.09468 * t2 + 0.018203 * t3) * PR_AS;
    double th = (2004.3109 * t - 0.42665 * t2 - 0.041833 * t3) * PR_AS;
    double ze = (2306.2181 * t + 0.30188 * t2 + 0.017998 * t3) * PR_AS;
    double p[3], dpsi, deps, eps0;
    rz(-ze, v, p);
    ry(th, p, p);
    rz(-z, p, p);
    pr_nutation(t, &dpsi, &deps, &eps0);
    rx(eps0, p, p);
    rz(-dpsi, p, p);
    rx(-(eps0 + deps), p, out);
}

void pr_ecliptic_of_date(const double v[3], double t, double *lon, double *lat)
{
    double dpsi, deps, eps0, e[3];
    pr_nutation(t, &dpsi, &deps, &eps0);
    rx(eps0 + deps, v, e);
    double r = pr_len(e);
    *lon = atan2(e[1], e[0]);
    if (*lon < 0) *lon += 2 * M_PI;
    *lat = asin(e[2] / r);
}

double pr_gast(double jd)
{
    double ju = jd + pr_dut1 / 86400.0;
    double d = ju - SAS_J2000, t = d / 36525.0;
    double g = 280.46061837 + 360.98564736629 * d + 0.000387933 * t * t - t * t * t / 38710000.0;
    double dpsi, deps, eps0;
    pr_nutation(sas_centuries_tt(jd), &dpsi, &deps, &eps0);
    double a = g * PR_D2R + dpsi * cos(eps0 + deps);
    return a - 2 * M_PI * floor(a / (2 * M_PI));
}

void pr_earth_velocity(double t, double out[3])
{
    double tm = t / 10.0, h = 1e-6, a[3], b[3], v[3];
    vsop_helio(VSOP_EARTH, tm - h, a);
    vsop_helio(VSOP_EARTH, tm + h, b);
    double k = PR_AU_KM / (2 * h * 365250.0 * 86400.0);
    for (int i = 0; i < 3; i++) v[i] = (b[i] - a[i]) * k;
    pr_ecl_to_eq(v, out);
}

void pr_aberrate(const double u[3], const double v[3], double out[3])
{
    double n[3], b[3], w[3];
    pr_unit(u, n);
    pr_scale(v, 1.0 / PR_C_KMS, b);
    double d = pr_dot(n, b);
    for (int i = 0; i < 3; i++) w[i] = n[i] + b[i] - d * n[i];
    pr_unit(w, out);
}

void pr_moon(double jd, const double vel[3], double frame, double out[3])
{
    double t = sas_centuries_tt(jd), p[3], m[3], d[3];
    elp_position(t, p);
    pr_ecl_to_eq(p, m);
    double r = pr_len(m);
    elp_position(t - r / PR_C_KMS / 86400.0 / 36525.0, p);
    pr_ecl_to_eq(p, m);
    /* Sin aberración anual: la posición astrométrica es M(t−τ) − E(t) = G(t−τ) − vE·τ, y la aberración le suma
     * +vE·τ; se cancelan, y queda la geocéntrica de t−τ (Meeus cap. 47: a la Luna no se le corrige la aberración).
     * Sumársela la corría ~20″ hacia el ápex del movimiento de la Tierra. */
    (void)vel;
    pr_unit(m, d);
    pr_scale(d, r / PR_A_E, d);
    pr_to_date(d, frame, out);
}

void pr_planet(VsopBody b, double jd, const double vel[3], double frame, double out[3])
{
    double t = sas_centuries_tt(jd), e[3], p[3], g[3] = { 0, 0, 0 }, d[3], tau = 0;
    vsop_helio(VSOP_EARTH, t / 10.0, e);
    for (int k = 0; k < 3; k++) {
        double h[3];
        vsop_helio(b, (t - tau / 36525.0) / 10.0, p);
        pr_sub(p, e, h);
        pr_ecl_to_eq(h, g);
        tau = pr_len(g) * PR_AU_KM / PR_C_KMS / 86400.0;
    }
    double r = pr_len(g) * PR_AU_KM / PR_A_E;
    pr_aberrate(g, vel, d);
    pr_scale(d, r, d);
    pr_to_date(d, frame, out);
}

void pr_sun(double jd, double frame, double out[3], double *r_au)
{
    double t = sas_centuries_tt(jd), e[3], d[3], vel[3], a[3];
    vsop_helio(VSOP_EARTH, t / 10.0, e);
    pr_scale(e, -1.0, e);
    pr_ecl_to_eq(e, d);
    if (r_au) *r_au = pr_len(d);
    /* el Sol visto desde la Tierra, unos 20.5″ atrás por la aberración */
    pr_earth_velocity(t, vel);
    pr_aberrate(d, vel, a);
    pr_to_date(a, frame, out);
}

void pr_star(double ra, double dec, double pm_ra, double pm_dec, double jd, const double vel[3], double frame,
             double out[3])
{
    double years = (jd - SAS_J2000) / 365.25;
    double d = dec + pm_dec * years / 1000.0 * PR_AS;
    double a = ra + pm_ra * years / 1000.0 * PR_AS / cos(dec);
    double s[3] = { cos(d) * cos(a), cos(d) * sin(a), sin(d) }, b[3];
    pr_aberrate(s, vel, b);
    pr_to_date(b, frame, out);
}

void pr_site(double lat, double lon, double height, double gast, double out[3])
{
    double p = lat * PR_D2R;
    double c = 1 / sqrt(cos(p) * cos(p) + (1 - PR_F_E) * (1 - PR_F_E) * sin(p) * sin(p));
    double s = (1 - PR_F_E) * (1 - PR_F_E) * c;
    double th = gast + lon * PR_D2R, h = height / 1000.0;
    out[0] = (PR_A_E * c + h) * cos(p) * cos(th) / PR_A_E;
    out[1] = (PR_A_E * c + h) * cos(p) * sin(th) / PR_A_E;
    out[2] = (PR_A_E * s + h) * sin(p) / PR_A_E;
}

void pr_up(double lat, double lon, double gast, double out[3])
{
    double p = lat * PR_D2R, th = gast + lon * PR_D2R;
    out[0] = cos(p) * cos(th);
    out[1] = cos(p) * sin(th);
    out[2] = sin(p);
}

double pr_altitude(const double d[3], const double up[3])
{
    double u[3];
    pr_unit(d, u);
    double x = pr_dot(u, up);
    if (x > 1) x = 1;
    if (x < -1) x = -1;
    return asin(x) / PR_D2R;
}

void pr_radec(const double v[3], double *ra, double *dec)
{
    double u[3];
    pr_unit(v, u);
    *ra = atan2(u[1], u[0]);
    if (*ra < 0) *ra += 2 * M_PI;
    double z = u[2] > 1 ? 1 : u[2] < -1 ? -1 : u[2];
    *dec = asin(z);
}

double pr_position_angle(const double a[3], const double b[3])
{
    double ra1, de1, ra2, de2;
    pr_radec(a, &ra1, &de1);
    pr_radec(b, &ra2, &de2);
    double y = sin(ra2 - ra1) * cos(de2);
    double x = cos(de1) * sin(de2) - sin(de1) * cos(de2) * cos(ra2 - ra1);
    return fmod(atan2(y, x) / PR_D2R + 360.0, 360.0);
}

double pr_angle(const double a[3], const double b[3])
{
    double ua[3], ub[3];
    pr_unit(a, ua);
    pr_unit(b, ub);
    double c[3] = { ua[1] * ub[2] - ua[2] * ub[1], ua[2] * ub[0] - ua[0] * ub[2], ua[0] * ub[1] - ua[1] * ub[0] };
    return atan2(pr_len(c), pr_dot(ua, ub));
}
