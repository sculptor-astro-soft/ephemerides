/* El cielo de la noche desde el sitio (ver ephem.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "ephem.h"
#include "datasets.h"
#include "elp.h"
#include "sastime.h"
#include "solecl.h"
#include "gettext.h"

#include <stdio.h>
#include <string.h>

#define D PR_D2R
#define MOON_RADIUS_KM 1737.4

static const char *NAME[EP_NBODY] = {
    N_("Sol"), N_("Luna"), N_("Mercurio"), N_("Venus"), N_("Marte"), N_("Júpiter"), N_("Saturno"), N_("Urano"),
    N_("Neptuno")
};
static const char *KEY[EP_NBODY] = {
    "sun", "moon", "mercury", "venus", "mars", "jupiter", "saturn", "uranus", "neptune"
};

const char *ep_body_name(EpBody b) { return (unsigned)b < EP_NBODY ? NAME[b] : "?"; }
const char *ep_body_key(EpBody b) { return (unsigned)b < EP_NBODY ? KEY[b] : "?"; }

int ep_body_from_key(const char *key)
{
    for (int b = 0; b < EP_NBODY; b++)
        if (!strcmp(key, KEY[b])) return b;
    return -1;
}

static VsopBody vsop_of(EpBody b)
{
    switch (b) {
    case EP_MERCURY: return VSOP_MERCURY;
    case EP_VENUS: return VSOP_VENUS;
    case EP_MARS: return VSOP_MARS;
    case EP_JUPITER: return VSOP_JUPITER;
    case EP_SATURN: return VSOP_SATURN;
    case EP_URANUS: return VSOP_URANUS;
    case EP_NEPTUNE: return VSOP_NEPTUNE;
    default: return VSOP_EARTH;
    }
}

int ep_load(const char *datadir, char *err, int errlen)
{
    char path[1200];
    ds_set_dirs(datadir, NULL);
    /* las copias bajadas o cargadas por el usuario tienen prioridad sobre las incluidas */
    if (!elp_loaded() && !elp_load(ds_path(ds_find("moon"), path, sizeof path), err, errlen)) return 0;
    if (!vsop_loaded() && !vsop_load(ds_path(ds_find("planets"), path, sizeof path), err, errlen)) return 0;
    ds_apply(ds_find("leap-seconds"));
    if (!solecl_count() && !solecl_load(ds_path(ds_find("eclipses"), path, sizeof path), err, errlen)) return 0;
    return 1;
}

static double norm360(double a)
{
    a = fmod(a, 360.0);
    return a < 0 ? a + 360.0 : a;
}

static double norm180(double a)
{
    a = norm360(a);
    return a > 180.0 ? a - 360.0 : a;
}

static double sind(double x) { return sin(x * D); }
static double cosd(double x) { return cos(x * D); }
static double asind(double x) { return asin(x > 1 ? 1 : x < -1 ? -1 : x) / D; }
static double acosd(double x) { return acos(x > 1 ? 1 : x < -1 ? -1 : x) / D; }
static double atan2d(double y, double x) { return atan2(y, x) / D; }

/* geocéntrico aparente de la fecha, en radios terrestres */
static void geocentric(EpBody b, double jd, double out[3], double *sun_au)
{
    double t = sas_centuries_tt(jd), vel[3];
    if (b == EP_SUN) {
        double r;
        pr_sun(jd, t, out, &r);
        pr_scale(out, r * PR_AU_KM / PR_A_E, out);
        if (sun_au) *sun_au = r;
        return;
    }
    pr_earth_velocity(t, vel);
    if (b == EP_MOON) pr_moon(jd, vel, t, out);
    else pr_planet(vsop_of(b), jd, vel, t, out);
}

void ep_position(EpBody b, double jd, const EpSite *s, EpPos *out)
{
    double g[3], o[3], d[3], up[3];
    geocentric(b, jd, g, NULL);
    memcpy(out->geo, g, sizeof g);
    double gast = pr_gast(jd);
    pr_site(s->lat, s->lon, s->height, gast, o);
    pr_sub(g, o, d);
    pr_up(s->lat, s->lon, gast, up);
    out->alt = pr_altitude(d, up);
    double th = gast + s->lon * D, p = s->lat * D;
    double east[3] = { -sin(th), cos(th), 0 };
    double north[3] = { -sin(p) * cos(th), -sin(p) * sin(th), cos(p) };
    out->az = norm360(atan2d(pr_dot(d, east), pr_dot(d, north)));
    double ra, dec;
    pr_radec(d, &ra, &dec);
    out->ra = ra / D;
    out->dec = dec / D;
    out->dist_km = pr_len(d) * PR_A_E;
}

double ep_altitude(EpBody b, double jd, const EpSite *s)
{
    EpPos p;
    ep_position(b, jd, s, &p);
    return p.alt;
}

double ep_refraction(double h)
{
    if (h < -1.0) return 0.0;
    return 1.02 / tan((h + 10.3 / (h + 5.11)) * D) / 60.0;
}

const char *ep_compass(double az, int spanish)
{
    static const char *en[16] = { "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                  "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW" };
    static const char *es[16] = { "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                  "S", "SSO", "SO", "OSO", "O", "ONO", "NO", "NNO" };
    int i = (int)floor((norm360(az) + 11.25) / 22.5) % 16;
    return spanish ? es[i] : en[i];
}

/* ------------------------------------------------------------------ la Luna */
void ep_moon_phase(double jd, EpMoonPhase *out)
{
    double t = sas_centuries_tt(jd), sd[3], rs, m[3], vel[3];
    pr_sun(jd, t, sd, &rs);
    pr_earth_velocity(t, vel);
    pr_moon(jd, vel, t, m);
    double elong = pr_angle(m, sd) / D;
    double rs_km = rs * PR_AU_KM, rm_km = pr_len(m) * PR_A_E;
    double i = atan2d(rs_km * sind(elong), rm_km - rs_km * cosd(elong));
    double ls, bs, lm, bm;
    pr_ecliptic_of_date(sd, t, &ls, &bs);
    pr_ecliptic_of_date(m, t, &lm, &bm);
    double dl = norm360((lm - ls) / D);
    out->fraction = (1.0 + cosd(i)) / 2.0;
    out->waxing = dl < 180.0;
    out->phase_angle = i;
    out->elongation = elong;
    out->age = dl / 360.0 * 29.530589;
}

#define MOON_I 1.54242

static void selenographic(double lambda, double beta, double dpsi, double t, double *l, double *b)
{
    double om = 125.0445479 - 1934.1362891 * t + 0.0020754 * t * t;
    double f = 93.2720950 + 483202.0175233 * t - 0.0036539 * t * t;
    double w = lambda - dpsi - om;
    double a = atan2d(sind(w) * cosd(beta) * cosd(MOON_I) - sind(beta) * sind(MOON_I), cosd(w) * cosd(beta));
    *l = norm180(a - f);
    *b = asind(-sind(w) * cosd(beta) * sind(MOON_I) - sind(beta) * cosd(MOON_I));
}

void ep_libration(double jd, EpLibration *out)
{
    double t = sas_centuries_tt(jd), sd[3], rs, m[3], vel[3], dpsi, deps, eps0;
    pr_sun(jd, t, sd, &rs);
    pr_earth_velocity(t, vel);
    pr_moon(jd, vel, t, m);
    pr_nutation(t, &dpsi, &deps, &eps0);
    double ls, bs, lm, bm;
    pr_ecliptic_of_date(sd, t, &ls, &bs);
    pr_ecliptic_of_date(m, t, &lm, &bm);
    ls /= D; lm /= D; bm /= D;
    double dist = pr_len(m) * PR_A_E, rkm = rs * PR_AU_KM;
    double l, b, l0, b0;
    selenographic(lm, bm, dpsi / D, t, &l, &b);
    double lh = ls + 180.0 + (dist / rkm) * 57.296 * cosd(bm) * sind(ls - lm);
    double bh = (dist / rkm) * bm;
    selenographic(lh, bh, dpsi / D, t, &l0, &b0);
    out->l = l;
    out->b = b;
    out->colongitude = norm360(90.0 - l0);
    out->b0 = b0;
}

double ep_sun_on_moon(const EpLibration *lib, double lat, double lon)
{
    return asind(sind(lib->b0) * sind(lat) + cosd(lib->b0) * cosd(lat) * sind(lib->colongitude + lon));
}

/* ------------------------------------------------------------------ los planetas */
void ep_planet(EpBody b, double jd, EpPlanet *p)
{
    memset(p, 0, sizeof *p);
    p->body = b;
    double t = sas_centuries_tt(jd), e[3], h[3], g[3], tau = 0, v[3], vel[3];
    vsop_helio(VSOP_EARTH, t / 10.0, e);
    for (int k = 0; k < 3; k++) {
        vsop_helio(vsop_of(b), (t - tau / 36525.0) / 10.0, h);
        pr_sub(h, e, g);
        tau = pr_len(g) * PR_AU_KM / PR_C_KMS / 86400.0;
    }
    pr_earth_velocity(t, vel);
    pr_planet(vsop_of(b), jd, vel, t, v);
    double lon, lat;
    pr_ecliptic_of_date(v, t, &lon, &lat);
    p->lon = lon / D;
    p->lat = lat / D;
    p->delta = pr_len(g);
    p->r = pr_len(h);
    p->r_earth = pr_len(e);
    double r = p->r, de = p->delta, re = p->r_earth;
    p->phase_angle = acosd((r * r + de * de - re * re) / (2 * r * de));
    p->elongation = acosd((re * re + de * de - r * r) / (2 * re * de));
    p->fraction = (1.0 + cosd(p->phase_angle)) / 2.0;
    p->t = t;
    double sd;
    switch (b) {
    case EP_MERCURY: sd = 3.36; break;
    case EP_VENUS: sd = 8.41; break;
    case EP_MARS: sd = 4.68; break;
    case EP_JUPITER: sd = 98.44; break;
    case EP_SATURN: sd = 82.73; break;
    case EP_URANUS: sd = 35.02; break;
    case EP_NEPTUNE: sd = 33.50; break;
    default: sd = 0;
    }
    p->diameter = 2 * sd / de;
    double l5 = 5 * log10(r * de), i = p->phase_angle;
    switch (b) {
    case EP_MERCURY: p->magnitude = -0.42 + l5 + 0.0380 * i - 0.000273 * i * i + 0.000002 * i * i * i; break;
    case EP_VENUS: p->magnitude = -4.40 + l5 + 0.0009 * i + 0.000239 * i * i - 0.00000065 * i * i * i; break;
    case EP_MARS: p->magnitude = -1.52 + l5 + 0.016 * i; break;
    case EP_JUPITER: p->magnitude = -9.40 + l5 + 0.005 * i; break;
    case EP_SATURN: {
        EpRings rg;
        ep_saturn_rings(p, &rg);
        p->magnitude = -8.88 + l5 - 2.60 * sind(fabs(rg.b)) + 1.25 * sind(rg.b) * sind(rg.b);
        break;
    }
    case EP_URANUS: p->magnitude = -7.19 + l5; break;
    case EP_NEPTUNE: p->magnitude = -6.87 + l5; break;
    default: break;
    }
}

void ep_saturn_rings(const EpPlanet *p, EpRings *out)
{
    double tt = p->t;
    double i = 28.075216 - 0.012998 * tt + 0.000004 * tt * tt;
    double om = 169.508470 + 1.394681 * tt + 0.000412 * tt * tt;
    out->b = asind(sind(i) * cosd(p->lat) * sind(p->lon - om) - cosd(i) * sind(p->lat));
    out->a = 375.35 / p->delta;
    out->b_axis = out->a * sind(fabs(out->b));
}

static void galilean(double u, double rad, double de, double psi, EpGalilean *g)
{
    g->x = rad * sind(u);
    g->y = -rad * cosd(u) * sind(de);
    g->front = cosd(u) < 0;
    int on_disk = g->x * g->x + (g->y * 1.071) * (g->y * 1.071) < 1.0;
    double uh = u - psi;   /* visto desde el Sol */
    int sun_disk = fabs(rad * sind(uh)) < 1.0;
    g->transit = g->front && on_disk;
    g->occulted = !g->front && on_disk;
    g->shadow_on_disk = sun_disk && cosd(uh) < 0;
    g->eclipsed = sun_disk && cosd(uh) > 0;
}

void ep_jupiter(double jd, EpJupiter *out)
{
    double jde = jd + sas_tt_utc(jd) / 86400.0;
    double d = jde - SAS_J2000;
    double v = 172.74 + 0.00111588 * d;
    double m = 357.529 + 0.9856003 * d;
    double n = 20.020 + 0.0830853 * d + 0.329 * sind(v);
    double j = 66.115 + 0.9025179 * d - 0.329 * sind(v);
    double a = 1.915 * sind(m) + 0.020 * sind(2 * m);
    double b = 5.555 * sind(n) + 0.168 * sind(2 * n);
    double k = j + a - b;
    double rr = 1.00014 - 0.01671 * cosd(m) - 0.00014 * cosd(2 * m);
    double r = 5.20872 - 0.25208 * cosd(n) - 0.00611 * cosd(2 * n);
    double delta = sqrt(r * r + rr * rr - 2 * r * rr * cosd(k));
    double psi = asind(rr / delta * sind(k));
    double dd = d - delta / 173.0;
    out->omega1 = norm360(210.98 + 877.8169088 * dd + psi - b);
    out->omega2 = norm360(187.23 + 870.1869088 * dd + psi - b);
    double lambda = 34.35 + 0.083091 * d + 0.329 * sind(v) + b;
    double ds = 3.12 * sind(lambda + 42.8);
    double de = ds - 2.22 * sind(psi) * cosd(lambda + 22.0) - 1.30 * (r - delta) / delta * sind(lambda - 100.5);
    out->de = de;
    double u1 = 163.8069 + 203.4058646 * dd + psi - b;
    double u2 = 358.4140 + 101.2916335 * dd + psi - b;
    double u3 = 5.7176 + 50.2345180 * dd + psi - b;
    double u4 = 224.8092 + 21.4879800 * dd + psi - b;
    double g = 331.18 + 50.310482 * dd;
    double h = 87.45 + 21.569231 * dd;
    double c1 = 0.473 * sind(2 * (u1 - u2));
    double c2 = 1.065 * sind(2 * (u2 - u3));
    double c3 = 0.165 * sind(g);
    double c4 = 0.843 * sind(h);
    double r1 = 5.9057 - 0.0244 * cosd(2 * (u1 - u2));
    double r2 = 9.3966 - 0.0882 * cosd(2 * (u2 - u3));
    double r3 = 14.9883 - 0.0216 * cosd(g);
    double r4 = 26.3627 - 0.1939 * cosd(h);
    galilean(u1 + c1, r1, de, psi, &out->moons[0]);
    galilean(u2 + c2, r2, de, psi, &out->moons[1]);
    galilean(u3 + c3, r3, de, psi, &out->moons[2]);
    galilean(u4 + c4, r4, de, psi, &out->moons[3]);
}

/* ------------------------------------------------------------------ salidas, puestas y la noche */
int ep_crossings(EpFunc f, void *data, double h0, double from, double to, double step, double *at, int *rising, int max)
{
    int n = 0;
    double t0 = from, v0 = f(t0, data) - h0;
    while (t0 < to && n < max) {
        double t1 = t0 + step < to ? t0 + step : to;
        double v1 = f(t1, data) - h0;
        if (v0 == 0.0 || (v0 < 0) != (v1 < 0)) {
            double a = t0, b = t1, va = v0;
            for (int k = 0; k < 22; k++) {
                double mid = (a + b) / 2, vm = f(mid, data) - h0;
                if ((va < 0) == (vm < 0)) { a = mid; va = vm; } else b = mid;
            }
            at[n] = (a + b) / 2;
            rising[n] = v1 > v0;
            n++;
        }
        t0 = t1;
        v0 = v1;
    }
    return n;
}

double ep_site_offset(const EpSite *s, double jd)
{
    if (s->tz_name[0]) return sas_utc_offset_zone(jd, s->tz_name);
    return sas_utc_offset(jd, s->tz_hours);
}

double ep_evening_noon(double jd, const EpSite *s)
{
    double off = ep_site_offset(s, jd);
    double lj = jd + off / 24.0;
    double midnight = floor(lj - 0.5) + 0.5;
    if ((lj - midnight) * 24.0 < 12.0) midnight -= 1.0;
    double noon = midnight + 0.5;
    /* el desfasaje del mediodía mismo, por si entre medio cambió la hora de verano */
    off = ep_site_offset(s, noon - off / 24.0);
    return noon - off / 24.0;
}

typedef struct { EpBody body; const EpSite *site; } AltArg;

static double alt_of(double jd, void *data)
{
    AltArg *a = data;
    return ep_altitude(a->body, jd, a->site);
}

/* la Luna: el limbo superior con la refracción */
static double moon_limb(double jd, void *data)
{
    AltArg *a = data;
    EpPos p;
    ep_position(EP_MOON, jd, a->site, &p);
    return p.alt + asind(MOON_RADIUS_KM / p.dist_km) + 0.5667;
}

#define STEP (10.0 / 1440.0)
#define MAXC 8

static double first_of(const double *at, const int *rising, int n, int want)
{
    for (int i = 0; i < n; i++)
        if (rising[i] == want) return at[i];
    return NAN;
}


/* La altura del Sol en toda la noche, una vez cada STEP: los cuatro umbrales salen de esta misma tabla, y solo se
 * refina (por bisección) donde la altura cruza uno. */
void ep_night(double jd, const EpSite *s, EpNight *out)
{
    out->from = ep_evening_noon(jd, s);
    out->to = out->from + 1.0;
    AltArg sun = { EP_SUN, s }, moon = { EP_MOON, s };
    enum { NS = 145 };
    double alt[NS];
    for (int i = 0; i < NS; i++) alt[i] = alt_of(out->from + i * STEP, &sun);
    const double h0[4] = { -0.833, -6.0, -12.0, -18.0 };
    double *down[4] = { &out->sunset, &out->civil_dusk, &out->nautical_dusk, &out->astro_dusk };
    double *up[4] = { &out->sunrise, &out->civil_dawn, &out->nautical_dawn, &out->astro_dawn };
    for (int k = 0; k < 4; k++) {
        *down[k] = *up[k] = NAN;
        for (int i = 0; i + 1 < NS; i++) {
            double v0 = alt[i] - h0[k], v1 = alt[i + 1] - h0[k];
            if ((v0 < 0) == (v1 < 0)) continue;
            double a = out->from + i * STEP, b = a + STEP, va = v0;
            for (int it = 0; it < 22; it++) {
                double m = (a + b) / 2, vm = alt_of(m, &sun) - h0[k];
                if ((va < 0) == (vm < 0)) { a = m; va = vm; } else b = m;
            }
            if (v1 > v0) *up[k] = (a + b) / 2;                       /* el último amanecer */
            else if (isnan(*down[k])) *down[k] = (a + b) / 2;        /* el primer anochecer */
        }
    }
    double at[MAXC];
    int rising[MAXC];
    int n = ep_crossings(moon_limb, &moon, 0.0, out->from, out->to, STEP, at, rising, MAXC);
    out->moonrise = first_of(at, rising, n, 1);
    out->moonset = first_of(at, rising, n, 0);
}

EpSky ep_sky_of(double a)
{
    if (a > -0.833) return EP_SKY_DAY;
    if (a > -6) return EP_SKY_CIVIL;
    if (a > -12) return EP_SKY_NAUTICAL;
    if (a > -18) return EP_SKY_ASTRONOMICAL;
    return EP_SKY_DARK;
}

/* ángulo horario topocéntrico (°, −180..180): cruza 0 subiendo en la culminación superior */
static double hour_angle(double jd, void *data)
{
    AltArg *a = data;
    EpPos p;
    ep_position(a->body, jd, a->site, &p);
    return norm180(pr_gast(jd) / D + a->site->lon - p.ra);
}

void ep_rise_transit_set(EpBody b, const EpSite *s, double from, double to, double h0,
                         double *rise, double *transit, double *set, double *transit_alt)
{
    AltArg a = { b, s };
    double at[MAXC];
    int rising[MAXC], n;
    if (rise || set) {
        n = ep_crossings(alt_of, &a, h0, from, to, STEP, at, rising, MAXC);
        if (rise) *rise = first_of(at, rising, n, 1);
        if (set) *set = first_of(at, rising, n, 0);
    }
    if (transit || transit_alt) {
        n = ep_crossings(hour_angle, &a, 0.0, from, to, STEP, at, rising, MAXC);
        double tr = NAN;
        /* sube por 0 en la culminación; el salto de +180 a −180 es una bajada y no cuenta */
        for (int i = 0; i < n; i++)
            if (rising[i]) { tr = at[i]; break; }
        if (transit) *transit = tr;
        if (transit_alt) *transit_alt = isnan(tr) ? NAN : ep_altitude(b, tr, s);
    }
}

double ep_solar_longitude_j2000(double jd)
{
    double t = sas_centuries_tt(jd), d[3], lon, lat;
    pr_sun(jd, t, d, NULL);
    pr_ecliptic_of_date(d, t, &lon, &lat);
    return norm360(lon / D - 1.3969713 * t);
}

/* ------------------------------------------------------------------ objetos fijos */
void ep_frame(double jd, const EpSite *s, EpFrame *f)
{
    double t = sas_centuries_tt(jd);
    for (int k = 0; k < 3; k++) {
        double e[3] = { k == 0, k == 1, k == 2 }, o[3];
        pr_to_date(e, t, o);
        for (int i = 0; i < 3; i++) f->m[i][k] = o[i];
    }
    double gast = pr_gast(jd);
    pr_up(s->lat, s->lon, gast, f->up);
    double th = gast + s->lon * D, p = s->lat * D;
    f->east[0] = -sin(th); f->east[1] = cos(th); f->east[2] = 0;
    f->north[0] = -sin(p) * cos(th); f->north[1] = -sin(p) * sin(th); f->north[2] = cos(p);
    f->jd = jd;
}

void ep_frame_altaz(const EpFrame *f, double ra, double dec, double *alt, double *az)
{
    double u[3] = { cosd(dec) * cosd(ra), cosd(dec) * sind(ra), sind(dec) }, v[3];
    for (int i = 0; i < 3; i++) v[i] = f->m[i][0] * u[0] + f->m[i][1] * u[1] + f->m[i][2] * u[2];
    *alt = asind(pr_dot(v, f->up));
    if (az) *az = norm360(atan2d(pr_dot(v, f->east), pr_dot(v, f->north)));
}

double ep_separation(double ra1, double dec1, double ra2, double dec2)
{
    double a[3] = { cosd(dec1) * cosd(ra1), cosd(dec1) * sind(ra1), sind(dec1) };
    double b[3] = { cosd(dec2) * cosd(ra2), cosd(dec2) * sind(ra2), sind(dec2) };
    return pr_angle(a, b) / D;
}

double ep_moon_facing(const EpLibration *lib, double lat, double lon)
{
    return sind(lib->b) * sind(lat) + cosd(lib->b) * cosd(lat) * cosd(lon - lib->l);
}

double ep_bright_limb(EpBody b, double jd)
{
    double g[3], sd[3];
    geocentric(b, jd, g, NULL);
    pr_sun(jd, sas_centuries_tt(jd), sd, NULL);
    return pr_position_angle(g, sd);
}

double ep_sun_semidiameter(double jd, double *r_au)
{
    double sd[3], r;
    pr_sun(jd, sas_centuries_tt(jd), sd, &r);
    if (r_au) *r_au = r;
    return 0.266563 / r;
}
