/* Una noche armada (ver night.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "night.h"
#include "sastime.h"
#include "gettext.h"

#include <stdlib.h>
#include <string.h>

#define D PR_D2R
#define STEPS (10.0 / 1440.0)   /* la franja */
#define STEP5 (5.0 / 1440.0)    /* la búsqueda de la mejor hora */
#define H0_STAR (-0.5667)       /* salida y puesta de un punto con la refracción */

static const char *EVNAME[EV_NKIND] = {
    N_("Puesta del Sol"), N_("Fin del crepúsculo civil"), N_("Fin del crepúsculo náutico"),
    N_("Fin del crepúsculo astronómico"), N_("Comienzo del crepúsculo astronómico"),
    N_("Comienzo del crepúsculo náutico"), N_("Comienzo del crepúsculo civil"), N_("Salida del Sol"),
    N_("Salida"), N_("Tránsito"), N_("Puesta"),
};

const char *ep_event_name(EpEventKind k) { return (unsigned)k < EV_NKIND ? EVNAME[k] : "?"; }

/* ------------------------------------------------------------------ un planeta interpolado en la noche
 * La ascensión recta y la declinación aparentes de un planeta cambian a lo sumo un par de grados en un día, de
 * modo suave: con tres nodos (mediodía, medianoche y mediodía) la parábola queda a fracciones de segundo de arco.
 * La paralaje de los planetas (a lo sumo 30″ la de Venus) no cambia ni un segundo las horas. */
typedef struct { double jd0, span, ra[3], dec[3]; double lat, lon; } Track;

static void track_init(Track *k, EpBody b, double from, double to, const EpSite *s)
{
    k->jd0 = from;
    k->span = to - from;
    k->lat = s->lat;
    k->lon = s->lon;
    for (int i = 0; i < 3; i++) {
        double jd = from + k->span * i / 2.0, t = sas_centuries_tt(jd), vel[3], v[3], ra, dec;
        pr_earth_velocity(t, vel);
        pr_planet(b == EP_MERCURY ? VSOP_MERCURY : b == EP_VENUS ? VSOP_VENUS : b == EP_MARS ? VSOP_MARS :
                  b == EP_JUPITER ? VSOP_JUPITER : b == EP_SATURN ? VSOP_SATURN : b == EP_URANUS ? VSOP_URANUS :
                  VSOP_NEPTUNE, jd, vel, t, v);
        pr_radec(v, &ra, &dec);
        k->ra[i] = ra / D;
        k->dec[i] = dec / D;
    }
    /* sin el salto de 360° a 0° entre nodos */
    for (int i = 1; i < 3; i++) {
        while (k->ra[i] - k->ra[i - 1] > 180) k->ra[i] -= 360;
        while (k->ra[i] - k->ra[i - 1] < -180) k->ra[i] += 360;
    }
}

static double lagrange(const double *y, double u)   /* nodos en u = 0, 1/2, 1 */
{
    double l0 = 2 * (u - 0.5) * (u - 1), l1 = -4 * u * (u - 1), l2 = 2 * u * (u - 0.5);
    return y[0] * l0 + y[1] * l1 + y[2] * l2;
}

static void track_at(const Track *k, double jd, double *ra, double *dec, double *alt, double *az, double *ha)
{
    double u = (jd - k->jd0) / k->span;
    double a = lagrange(k->ra, u), d = lagrange(k->dec, u);
    double h = pr_gast(jd) / D + k->lon - a;
    double p = k->lat * D;
    double sa = sin(p) * sin(d * D) + cos(p) * cos(d * D) * cos(h * D);
    if (ra) *ra = fmod(fmod(a, 360) + 360, 360);
    if (dec) *dec = d;
    if (alt) *alt = asin(sa > 1 ? 1 : sa < -1 ? -1 : sa) / D;
    if (az) {
        double z = atan2(sin(h * D), cos(h * D) * sin(p) - tan(d * D) * cos(p)) / D + 180;
        *az = fmod(z + 360, 360);
    }
    if (ha) { h = fmod(h + 540, 360) - 180; *ha = h; }
}

static double track_alt(double jd, void *data)
{
    double alt;
    track_at(data, jd, NULL, NULL, &alt, NULL, NULL);
    return alt;
}

static double track_ha(double jd, void *data)
{
    double ha;
    track_at(data, jd, NULL, NULL, NULL, NULL, &ha);
    return ha;
}

/* ------------------------------------------------------------------ la noche */
static void add(EpNightPlan *p, double jd, EpEventKind k, EpBody b, double alt, double az)
{
    if (isnan(jd) || p->nev >= EP_NIGHT_MAXEV) return;
    EpEvent *e = &p->ev[p->nev++];
    e->jd = jd;
    e->kind = k;
    e->body = b;
    e->alt = alt;
    e->az = az;
}

static void add_pos(EpNightPlan *p, double jd, EpEventKind k, EpBody b)
{
    if (isnan(jd)) return;
    EpPos pos;
    ep_position(b, jd, &p->site, &pos);
    add(p, jd, k, b, pos.alt, pos.az);
}

static int cmp_ev(const void *x, const void *y)
{
    const EpEvent *a = x, *b = y;
    return a->jd < b->jd ? -1 : a->jd > b->jd;
}

static int in(double jd, double a, double b) { return !isnan(jd) && jd >= a && jd <= b; }

static void plan_night(const EpSite *s, double jd, double wfrom, double wto, EpNightPlan *p);

void ep_night_plan(double jd, const EpSite *s, EpNightPlan *p)
{
    plan_night(s, jd, NAN, NAN, p);
}

void ep_night_plan_window(const EpSite *s, double from, double to, EpNightPlan *p)
{
    /* la noche del mediodía local anterior al comienzo; un horario que empieza de mañana es de la noche anterior */
    plan_night(s, from + 1e-6, from, to, p);
}

static void plan_night(const EpSite *s, double jd, double wfrom, double wto, EpNightPlan *p)
{
    memset(p, 0, sizeof *p);
    p->site = *s;
    ep_night(jd, s, &p->n);
    const EpNight *n = &p->n;
    double w0 = isnan(n->sunset) ? n->from : n->sunset;
    double w1 = isnan(n->sunrise) ? n->to : n->sunrise;
    if (!isnan(wfrom)) { w0 = wfrom < n->from ? n->from : wfrom; w1 = wto > n->to ? n->to : wto; }
    p->win_from = w0;
    p->win_to = w1;
    p->dark_from = !isnan(n->civil_dusk) ? n->civil_dusk : w0;
    p->dark_to = !isnan(n->civil_dawn) ? n->civil_dawn : w1;
    /* la mejor hora, dentro del horario */
    if (p->dark_from < w0) p->dark_from = w0;
    if (p->dark_to > w1) p->dark_to = w1;
    if (p->dark_to <= p->dark_from) { p->dark_from = w0; p->dark_to = w1; }
    double mid = (p->dark_from + p->dark_to) / 2;
    ep_moon_phase(mid, &p->phase);
    ep_libration(mid, &p->lib);

    /* la franja: el Sol y la Luna con el motor completo */
    for (int i = 0; i < EP_NIGHT_SAMPLES; i++) {
        p->t[i] = n->from + i * STEPS;
        p->sun_alt[i] = ep_altitude(EP_SUN, p->t[i], s);
        p->moon_alt[i] = ep_altitude(EP_MOON, p->t[i], s);
    }

    /* los crepúsculos (en un horario de plan, también los de un rato antes y después) */
    double t0 = isnan(wfrom) ? n->from : w0 - 1.0 / 24, t1 = isnan(wfrom) ? n->to : w1 + 1.0 / 24;
    const double tw[8] = { n->sunset, n->civil_dusk, n->nautical_dusk, n->astro_dusk,
                           n->astro_dawn, n->nautical_dawn, n->civil_dawn, n->sunrise };
    for (int k = 0; k < 8; k++)
        if (in(tw[k], t0, t1)) add_pos(p, tw[k], (EpEventKind)(EV_SUNSET + k), EP_SUN);

    /* la Luna */
    if (in(n->moonrise, w0, w1)) add_pos(p, n->moonrise, EV_RISE, EP_MOON);
    if (in(n->moonset, w0, w1)) add_pos(p, n->moonset, EV_SET, EP_MOON);
    ep_rise_transit_set(EP_MOON, s, n->from, n->to, 0, NULL, &p->moon_transit, NULL, &p->moon_transit_alt);
    if (in(p->moon_transit, w0, w1) && p->moon_transit_alt > 0) add_pos(p, p->moon_transit, EV_TRANSIT, EP_MOON);

    /* los planetas */
    for (int k = 0; k < EP_NIGHT_PLANETS; k++) {
        EpBody b = (EpBody)(EP_MERCURY + k);
        EpNightPlanet *np = &p->planets[k];
        np->body = b;
        Track tr;
        track_init(&tr, b, n->from, n->to, s);
        for (int i = 0; i < EP_NIGHT_SAMPLES; i++) track_at(&tr, p->t[i], NULL, NULL, &p->planet_alt[k][i], NULL, NULL);
        double at[8];
        int up[8];
        int m = ep_crossings(track_alt, &tr, H0_STAR, n->from, n->to, 10.0 / 1440, at, up, 8);
        for (int i = 0; i < m; i++)
            if (in(at[i], w0, w1)) {
                double alt, az;
                track_at(&tr, at[i], NULL, NULL, &alt, &az, NULL);
                add(p, at[i], up[i] ? EV_RISE : EV_SET, b, alt, az);
            }
        double transit = NAN;
        m = ep_crossings(track_ha, &tr, 0, n->from, n->to, 10.0 / 1440, at, up, 8);
        for (int i = 0; i < m; i++)
            if (up[i]) { transit = at[i]; break; }
        if (in(transit, w0, w1)) {
            double alt, az;
            track_at(&tr, transit, NULL, NULL, &alt, &az, NULL);
            if (alt > 0) add(p, transit, EV_TRANSIT, b, alt, az);
        }
        /* la mejor hora: el tránsito si cae de noche; si no, el momento más alto de la noche oscura */
        np->best = NAN;
        np->best_alt = -90;
        if (in(transit, p->dark_from, p->dark_to)) {
            np->best = transit;
            track_at(&tr, transit, NULL, NULL, &np->best_alt, NULL, NULL);
        } else {
            for (double t = p->dark_from; t <= p->dark_to + 1e-9; t += STEP5) {
                double alt;
                track_at(&tr, t, NULL, NULL, &alt, NULL, NULL);
                if (alt > np->best_alt) { np->best_alt = alt; np->best = t; }
            }
        }
        if (np->best_alt <= 0) np->best = NAN;
        double when = isnan(np->best) ? mid : np->best;
        track_at(&tr, when, &np->ra, &np->dec, isnan(np->best) ? &np->best_alt : NULL, &np->best_az, NULL);
        ep_planet(b, when, &np->p);
        /* el intervalo más largo sobre 10° con el Sol bajo −6° */
        np->up_from = np->up_to = NAN;
        double best_len = 0;
        int i0 = -1;
        for (int i = 0; i <= EP_NIGHT_SAMPLES; i++) {
            int ok = i < EP_NIGHT_SAMPLES && p->sun_alt[i] < -6 && p->planet_alt[k][i] > 10 && in(p->t[i], w0, w1);
            if (ok && i0 < 0) i0 = i;
            if (!ok && i0 >= 0) {
                double len = p->t[i - 1] - p->t[i0];
                if (len >= best_len) { best_len = len; np->up_from = p->t[i0]; np->up_to = p->t[i - 1]; }
                i0 = -1;
            }
        }
    }
    qsort(p->ev, (size_t)p->nev, sizeof p->ev[0], cmp_ev);
}
