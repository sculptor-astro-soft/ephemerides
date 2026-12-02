/* Los eclipses para el sitio (ver outlook.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "outlook.h"

#include <stdlib.h>
#include <string.h>

#define D PR_D2R
#define R_EARTH 6371.0

/* El punto a dist km del sitio con rumbo az (° desde el norte por el este), por el círculo máximo. */
static void destination(double lat, double lon, double dist, double az, double *la, double *lo)
{
    double d = dist / R_EARTH, p1 = lat * D, l1 = lon * D, b = az * D;
    double p2 = asin(sin(p1) * cos(d) + cos(p1) * sin(d) * cos(b));
    double l2 = l1 + atan2(sin(b) * sin(d) * cos(p1), cos(d) - sin(p1) * sin(p2));
    *la = p2 / D;
    *lo = fmod(l2 / D + 540.0, 360.0) - 180.0;
}

void outlook_solar(const EpSite *s, const SolEclipse *e, OutEclipse *o)
{
    memset(o, 0, sizeof *o);
    o->kind = OUT_SOLAR;
    o->sol = e;
    o->jd = solecl_greatest(e);
    o->local_ok = solecl_local(e, s->lat, s->lon, s->height, &o->local);
    o->moon_up_from = o->moon_up_to = NAN;
    if (o->local_ok && solecl_local_visible(&o->local)) { o->vis = VIS_SITE; return; }
    /* el anillo más cercano donde se ve, de 250 a 3000 km */
    static const double RINGS[] = { 250, 500, 750, 1000, 1500, 2000, 2500, 3000 };
    for (size_t r = 0; r < sizeof RINGS / sizeof RINGS[0]; r++) {
        double best = 0, best_az = 0;
        for (int k = 0; k < 24; k++) {
            double la, lo;
            destination(s->lat, s->lon, RINGS[r], k * 15.0, &la, &lo);
            double m = solecl_max_visible_mag(e, la, lo);
            if (m > best) { best = m; best_az = k * 15.0; }
        }
        /* un roce de menos de un centésimo del diámetro no cuenta */
        if (best >= 0.01) {
            o->vis = VIS_NEAR;
            o->near_km = RINGS[r];
            o->near_bearing = best_az;
            o->near_mag = best;
            return;
        }
    }
    o->vis = VIS_NONE;
}

void outlook_lunar(const EpSite *s, const LunEclipse *e, OutEclipse *o)
{
    memset(o, 0, sizeof *o);
    o->kind = OUT_LUNAR;
    o->lun = *e;
    o->jd = e->max;
    o->moon_up_from = o->moon_up_to = NAN;
    /* la fase principal: la umbral, o la penumbral si no toca la umbra */
    double a = e->kind == LUNECL_PENUMBRAL ? e->p1 : e->u1, b = e->kind == LUNECL_PENUMBRAL ? e->p4 : e->u4;
    if (isnan(a) || isnan(b)) { a = e->max - 0.02; b = e->max + 0.02; }
    for (double t = a; t <= b + 1e-9; t += 5.0 / 1440) {
        if (ep_altitude(EP_MOON, t, s) > 0) {
            if (isnan(o->moon_up_from)) o->moon_up_from = t;
            o->moon_up_to = t;
        }
    }
    o->moon_alt_max = ep_altitude(EP_MOON, e->max, s);
    o->vis = isnan(o->moon_up_from) ? VIS_NONE : VIS_SITE;
    if (o->vis == VIS_NONE && e->kind != LUNECL_PENUMBRAL && !isnan(e->p1) && !isnan(e->p4))
        for (double t = e->p1; t <= e->p4; t += 5.0 / 1440)
            if (ep_altitude(EP_MOON, t, s) > 0) { o->penumbral_only = 1; break; }
}

static int cmp(const void *x, const void *y)
{
    const OutEclipse *a = x, *b = y;
    return a->jd < b->jd ? -1 : a->jd > b->jd;
}

int outlook_eclipses(const EpSite *s, double from, double to, OutEclipse *out, int max)
{
    int n = 0;
    for (int i = 0; i < solecl_count() && n < max; i++) {
        const SolEclipse *e = solecl_at(i);
        double g = solecl_greatest(e);
        if (g >= from && g <= to) outlook_solar(s, e, &out[n++]);
    }
    LunEclipse le[64];
    int m = lunecl_between(from, to, le, 64);
    for (int i = 0; i < m && n < max; i++) outlook_lunar(s, &le[i], &out[n++]);
    qsort(out, (size_t)n, sizeof *out, cmp);
    return n;
}
