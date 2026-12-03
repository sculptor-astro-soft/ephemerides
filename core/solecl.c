/* Eclipses de Sol con elementos besselianos (ver solecl.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "solecl.h"
#include "gettext.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAD (M_PI / 180.0)
#define FLAT 0.99664719     /* 1 − achatamiento de la Tierra */
#define E2 0.00669438       /* excentricidad² de la figura de la Tierra */

static SolEclipse *list;
static int nlist;

int solecl_count(void) { return nlist; }
const SolEclipse *solecl_at(int i) { return i >= 0 && i < nlist ? &list[i] : NULL; }

int solecl_load(const char *path, char *err, int errlen)
{
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(err, (size_t)errlen, _("no se pudo abrir: %s"), path); return 0; }
    free(list);
    list = NULL;
    nlist = 0;
    int cap = 0;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        SolEclipse e;
        memset(&e, 0, sizeof e);
        char type;
        double v[31];
        int n = sscanf(line, "%d,%d,%d,%c,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,"
                       "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%d",
                       &e.year, &e.month, &e.day, &type, &e.dt, &e.jd_ge, &e.t0,
                       &e.x[0], &e.x[1], &e.x[2], &e.x[3], &e.y[0], &e.y[1], &e.y[2], &e.y[3],
                       &e.d[0], &e.d[1], &e.d[2], &e.mu[0], &e.mu[1], &e.mu[2],
                       &e.l1[0], &e.l1[1], &e.l1[2], &e.l2[0], &e.l2[1], &e.l2[2],
                       &e.tanf1, &e.tanf2, &e.tmin, &e.tmax, &e.gamma, &e.magnitude, &e.lat_ge, &e.lon_ge,
                       &e.path_width, &e.duration_s, &e.saros);
        (void)v;
        if (n != 38) continue;
        e.type = type;
        e.jd0 = floor(e.jd_ge - 0.5) + 0.5 + e.t0 / 24.0;
        if (nlist == cap) {
            cap = cap ? 2 * cap : 256;
            SolEclipse *q = realloc(list, sizeof *q * (size_t)cap);
            if (!q) break;
            list = q;
        }
        list[nlist++] = e;
    }
    fclose(f);
    if (nlist < 100) { snprintf(err, (size_t)errlen, _("%s: línea %d mal formada"), path, nlist); return 0; }
    return 1;
}

double solecl_jd(const SolEclipse *e, double t) { return e->jd0 + t / 24.0 - e->dt / 86400.0; }
double solecl_greatest(const SolEclipse *e) { return e->jd_ge - e->dt / 86400.0; }

/* ------------------------------------------------------------------ el observador en el plano fundamental */
typedef struct { double lat, lon, rs, rc; } Site;

static Site site_of(double lat, double lon, double height)
{
    Site s = { lat, lon, 0, 0 };
    double u = atan(FLAT * tan(lat * RAD));
    s.rs = FLAT * sin(u) + height / 6378140.0 * sin(lat * RAD);
    s.rc = cos(u) + height / 6378140.0 * cos(lat * RAD);
    return s;
}

typedef struct { double u, v, a, b, l1, l2, sun_alt, sun_az; } St;

static double poly(const double *c, int n, double t)
{
    double r = 0;
    for (int i = n - 1; i >= 0; i--) r = r * t + c[i];
    return r;
}

static double dpoly(const double *c, int n, double t)
{
    double r = 0;
    for (int i = n - 1; i >= 1; i--) r = r * t + i * c[i];
    return r;
}

static St state(const SolEclipse *e, double t, const Site *s)
{
    double x = poly(e->x, 4, t), xp = dpoly(e->x, 4, t);
    double y = poly(e->y, 4, t), yp = dpoly(e->y, 4, t);
    double d = poly(e->d, 3, t) * RAD, dp = dpoly(e->d, 3, t) * RAD;
    double mu = poly(e->mu, 3, t), mup = dpoly(e->mu, 3, t) * RAD;
    double l1 = poly(e->l1, 3, t), l2 = poly(e->l2, 3, t);
    double h = (mu + s->lon - 0.00417807 * e->dt) * RAD;
    double xi = s->rc * sin(h);
    double eta = s->rs * cos(d) - s->rc * cos(h) * sin(d);
    double zeta = s->rs * sin(d) + s->rc * cos(h) * cos(d);
    double xip = mup * s->rc * cos(h);
    double etap = mup * xi * sin(d) - zeta * dp;
    double lat = s->lat * RAD;
    double sa = sin(d) * sin(lat) + cos(d) * cos(lat) * cos(h);
    double alt = asin(sa > 1 ? 1 : sa < -1 ? -1 : sa) / RAD;
    double az = atan2(-cos(d) * sin(h), sin(d) * cos(lat) - cos(d) * sin(lat) * cos(h)) / RAD;
    St st = { x - xi, y - eta, xp - xip, yp - etap, l1 - zeta * e->tanf1, l2 - zeta * e->tanf2, alt,
              fmod(az + 360, 360) };
    return st;
}

static double mag_at(const St *s) { return (s->l1 - hypot(s->u, s->v)) / (s->l1 + s->l2); }

double ecl_obscuration(double d, double rs, double rm)
{
    if (d >= rs + rm) return 0;
    if (d <= fabs(rm - rs)) return rm >= rs ? 1 : (rm * rm) / (rs * rs);
    double c1 = (d * d + rs * rs - rm * rm) / (2 * d * rs), c2 = (d * d + rm * rm - rs * rs) / (2 * d * rm);
    c1 = c1 > 1 ? 1 : c1 < -1 ? -1 : c1;
    c2 = c2 > 1 ? 1 : c2 < -1 ? -1 : c2;
    double a1 = rs * rs * acos(c1), a2 = rm * rm * acos(c2);
    double k = (-d + rs + rm) * (d + rs - rm) * (d - rs + rm) * (d + rs + rm);
    double a3 = 0.5 * sqrt(k > 0 ? k : 0);
    return (a1 + a2 - a3) / (M_PI * rs * rs);
}

static SolContact contact_at(const SolEclipse *e, double t, const Site *s)
{
    St c = state(e, t, s);
    SolContact k = { solecl_jd(e, t), c.sun_alt, c.sun_az, 1 };
    return k;
}

static SolContact contact(const SolEclipse *e, const Site *s, double t, int outer, int first)
{
    SolContact none = { 0, 0, 0, 0 };
    double tc = t;
    for (int it = 0; it < 10; it++) {
        St c = state(e, tc, s);
        double n = sqrt(c.a * c.a + c.b * c.b);
        double l = outer ? c.l1 : fabs(c.l2);
        double q = (c.a * c.v - c.u * c.b) / (n * l);
        if (fabs(q) >= 1) return none;
        double tau = -(c.u * c.a + c.v * c.b) / (n * n) + (first ? -1 : 1) * l / n * sqrt(1 - q * q);
        tc += tau;
        if (fabs(tau) < 1e-7) break;
    }
    return contact_at(e, tc, s);
}

int solecl_local(const SolEclipse *e, double lat, double lon, double height, SolLocal *out)
{
    memset(out, 0, sizeof *out);
    Site s = site_of(lat, lon, height);
    double t = (e->jd_ge - e->jd0) * 24.0;
    for (int it = 0; it < 8; it++) {
        St st = state(e, t, &s);
        double tau = -(st.u * st.a + st.v * st.b) / (st.a * st.a + st.b * st.b);
        t += tau;
        if (fabs(tau) < 1e-7) break;
    }
    St st = state(e, t, &s);
    double m = hypot(st.u, st.v);
    if (m >= st.l1) return 0;
    out->central = m < fabs(st.l2) ? (st.l2 < 0 ? 'T' : 'A') : 0;
    out->magnitude = out->central ? (st.l1 - st.l2) / (st.l1 + st.l2) : (st.l1 - m) / (st.l1 + st.l2);
    double rsun = (st.l1 + st.l2) / 2, rmoon = (st.l1 - st.l2) / 2;
    out->c1 = contact(e, &s, t, 1, 1);
    out->c4 = contact(e, &s, t, 1, 0);
    if (out->central) {
        out->c2 = contact(e, &s, t, 0, 1);
        out->c3 = contact(e, &s, t, 0, 0);
        if (out->c2.ok && out->c3.ok) out->duration_s = (out->c3.jd - out->c2.jd) * 86400.0;
    }
    out->max = contact_at(e, t, &s);
    out->obscuration = ecl_obscuration(m, rsun, rmoon);
    out->ratio = rmoon / rsun;
    out->position_angle = fmod(atan2(st.u, st.v) / RAD + 360, 360);
    return 1;
}

int solecl_local_visible(const SolLocal *l)
{
    return (l->c1.ok && l->c1.sun_alt > -0.8) || l->max.sun_alt > -0.8 || (l->c4.ok && l->c4.sun_alt > -0.8);
}

double solecl_max_visible_mag(const SolEclipse *e, double lat, double lon)
{
    Site s = site_of(lat, lon, 0);
    double t = (e->jd_ge - e->jd0) * 24.0;
    St st = state(e, t, &s);
    for (int it = 0; it < 4; it++) {
        double tau = -(st.u * st.a + st.v * st.b) / (st.a * st.a + st.b * st.b);
        t += tau;
        t = t < e->tmin ? e->tmin : t > e->tmax ? e->tmax : t;
        st = state(e, t, &s);
    }
    double m = mag_at(&st);
    if (m <= 0) return 0;
    if (st.sun_alt > -0.8) return m;
    /* el máximo ocurre con el Sol bajo: lo que se ve después de la salida o antes de la puesta */
    double best = 0;
    for (double tt = e->tmin; tt <= e->tmax; tt += 1.0 / 12) {
        St x = state(e, tt, &s);
        if (x.sun_alt > -0.8) {
            double mm = mag_at(&x);
            if (mm > best) best = mm;
        }
    }
    return best;
}

void solecl_view(const SolEclipse *e, double t, double lat, double lon, double height, SolView *v)
{
    Site s = site_of(lat, lon, height);
    St st = state(e, t, &s);
    double m = hypot(st.u, st.v), rsun = (st.l1 + st.l2) / 2, rmoon = (st.l1 - st.l2) / 2;
    v->jd = solecl_jd(e, t);
    /* en la fase central, la magnitud es el cociente de diámetros (como en solecl_local) */
    v->magnitude = m < fabs(st.l2) ? (st.l1 - st.l2) / (st.l1 + st.l2) : mag_at(&st);
    v->obscuration = ecl_obscuration(m, rsun, rmoon);
    v->ratio = rmoon / rsun;
    v->sep = m / rsun;
    v->position_angle = fmod(atan2(st.u, st.v) / RAD + 360, 360);
    v->sun_alt = st.sun_alt;
    v->sun_az = st.sun_az;
}

int solecl_outline(const SolEclipse *e, double t, int umbra, int n, double *lat, double *lon)
{
    double x = poly(e->x, 4, t), y = poly(e->y, 4, t);
    double l = poly(umbra ? e->l2 : e->l1, 3, t), tf = umbra ? e->tanf2 : e->tanf1;
    /* el radio del cono a la altura zeta de la Tierra (en el centro de la sombra; para la umbra es lo que importa) */
    double zz = 1 - x * x - y * y, zeta = zz > 0 ? sqrt(zz) : 0;
    double r = fabs(l - zeta * tf);
    int k = 0;
    for (int i = 0; i < n; i++) {
        double a = 2 * M_PI * i / n;
        if (solecl_on_earth(e, t, x + r * cos(a), y + r * sin(a), &lat[i], &lon[i])) k++;
        else lat[i] = lon[i] = NAN;
    }
    return k;
}

int solecl_on_earth(const SolEclipse *e, double t, double x, double y, double *lat, double *lon)
{
    double d = poly(e->d, 3, t) * RAD, mu = poly(e->mu, 3, t);
    double w = 1.0 / sqrt(1 - E2 * cos(d) * cos(d));
    double y1 = w * y, b1 = w * sin(d), b2 = FLAT * w * cos(d);
    double bb = 1 - x * x - y1 * y1;
    if (bb < 0) return 0;
    double b = sqrt(bb);
    double s = b * b1 + y1 * b2;
    double phi1 = asin(s > 1 ? 1 : s < -1 ? -1 : s);
    double h = atan2(x, b * b2 - y1 * b1) / RAD;
    *lat = atan(1.00336409 * tan(phi1)) / RAD;
    double l = -(mu - h - 0.00417807 * e->dt);
    l = fmod(l + 540.0, 360.0) - 180.0;
    *lon = l;
    return 1;
}

int solecl_center(const SolEclipse *e, double t, double *lat, double *lon)
{
    if (e->type == 'P') return 0;
    return solecl_on_earth(e, t, poly(e->x, 4, t), poly(e->y, 4, t), lat, lon);
}
