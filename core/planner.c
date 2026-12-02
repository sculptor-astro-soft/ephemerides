/* Ephemerides — de un plan a sus fichas (Planner.kt de Star Planner).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "gettext.h"
#include "planner.h"
#include "sastime.h"

#define D (M_PI / 180.0)
#define MINUTE (1.0 / 1440)
#define STEP (10 * MINUTE)

static double sind(double x) { return sin(x * D); }
static double clamp(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double norm180(double a) { a = fmod(a, 360.0); if (a < 0) a += 360; return a > 180 ? a - 360 : a; }

static void add_card(PlReport *r, CardKind k, double jd, int index)
{
    if (r->ncards < (int)(sizeof r->card / sizeof r->card[0])) r->card[r->ncards++] = (PlCard){ k, jd, index };
}

static double aperture_of(const SasGear *g) { return g && g->aperture > 0 ? g->aperture : NAN; }

/* ------------------------------------------------------------------ el cielo: crepúsculo y Luna */
static double moon_fraction_mid;

double planner_nelm_at(const PlReport *r, double jd)
{
    int i = (int)lround((jd - r->from) / STEP);
    if (i < 0) i = 0;
    if (i >= r->nsamples) i = r->nsamples - 1;
    double n = r->nelm, sa = r->sun_alt[i], ma = r->moon_alt[i];
    if (sa > -18) n -= clamp((sa + 18) / 6.0, 0, 3);
    if (ma > 0) n -= 1.8 * moon_fraction_mid * fmin(1.0, clamp(sind(ma), 0, 1) * 1.6);
    return n;
}

static double nelm_cb(double jd, void *data) { return planner_nelm_at(data, jd); }

/* ------------------------------------------------------------------ la Luna */
static int by_feature(const void *a, const void *b)
{
    const PlFeature *x = a, *y = b;
    double kx = fabs(x->sun_alt - 4.5) - log10(x->f->size) * 1.5 - x->facing;
    double ky = fabs(y->sun_alt - 4.5) - log10(y->f->size) * 1.5 - y->facing;
    return kx < ky ? -1 : kx > ky;
}

static void moon(PlReport *r)
{
    int best = -1;
    for (int i = 0; i < r->nsamples; i++)
        if (r->moon_alt[i] > 5 && (best < 0 || r->moon_alt[i] > r->moon_alt[best])) best = i;
    if (best < 0) return;
    PlMoon *m = &r->moon;
    m->jd = r->t[best];
    ep_moon_phase(m->jd, &m->phase);
    if (m->phase.fraction < 0.03) return;
    ep_libration(m->jd, &m->lib);
    EpPos p;
    ep_position(EP_MOON, m->jd, &r->site, &p);
    m->alt = p.alt;
    m->az = p.az;
    m->diameter = 2 * asin(1737.4 / p.dist_km) / D * 3600;
    static PlFeature all[256];
    int n = 0;
    for (int i = 0; i < cat_lunar_count() && n < 256; i++) {
        const CatLunar *f = cat_lunar_at(i);
        double h = ep_sun_on_moon(&m->lib, f->lat, f->lon), face = ep_moon_facing(&m->lib, f->lat, f->lon);
        double maxh = f->kind == LUN_MARE ? 14.0 : 11.0;
        if (h <= 0.3 || h > maxh || face < 0.18) continue;
        all[n++] = (PlFeature){ f, h, face };
    }
    qsort(all, n, sizeof *all, by_feature);
    m->nfeat = n < 18 ? n : 18;
    memcpy(m->feat, all, m->nfeat * sizeof *all);
    r->has_moon = 1;
    add_card(r, CARD_MOON, m->jd, 0);
    /* la X y la V lunares: la colongitud pasa por su valor con la Luna arriba */
    for (int c = 0; c < cat_clair_count(); c++) {
        const CatClair *cc = cat_clair_at(c);
        int hit = -1;
        double bd = 1e9;
        for (int i = 0; i < r->nsamples; i++) {
            if (r->moon_alt[i] <= 5) continue;
            EpLibration l;
            ep_libration(r->t[i], &l);
            double d = fabs(norm180(l.colongitude - cc->colongitude));
            if (d < bd) { bd = d; hit = i; }
        }
        if (hit >= 0 && bd <= cc->half_width && r->nclair < 2) {
            r->clair[r->nclair] = (PlClair){ cc, r->t[hit], r->moon_alt[hit] };
            add_card(r, CARD_CLAIR, r->t[hit], r->nclair++);
        }
    }
}

/* ------------------------------------------------------------------ los planetas */
/* El aumento más alto que tiene sentido: hasta 2×D y ~250/seeing; los discos grandes, un poco menos. */
static int planet_combo(const EpPlan *p, const SasGear *scope, double diam, OpCombo *out)
{
    double d = aperture_of(scope);
    if (isnan(d)) return 0;
    OpCombo all[OP_MAX_COMBOS];
    int n = op_combos(scope, p->gear, p->ngear, all);
    if (!n) return 0;
    double cap = op_max_useful(d);
    if (p->seeing > 0) cap = fmin(cap, 250.0 / fmax(p->seeing, 0.5));
    double target = diam > 30 ? cap * 0.85 : cap;
    int best = -1;
    for (int i = 0; i < n; i++)
        if (all[i].mag <= target * 1.05) best = i;
    *out = all[best < 0 ? 0 : best];
    return 1;
}

static void planets(const EpPlan *p, PlReport *r)
{
    for (EpBody b = EP_MERCURY; b <= EP_NEPTUNE; b++) {
        int inner = b == EP_MERCURY || b == EP_VENUS;
        int first = -1, last = -1, best = -1;
        double balt = -90;
        for (int i = 0; i < r->nsamples; i++) {
            if (i % 2 && i != r->nsamples - 1) continue;
            double h = ep_altitude(b, r->t[i], &r->site);
            int ok = inner ? h > 3 && r->sun_alt[i] < -2 : h > 8 && r->sun_alt[i] < -5;
            if (!ok) continue;
            if (first < 0) first = i;
            last = i;
            if (h > balt) { balt = h; best = i; }
        }
        if (best < 0) continue;
        PlPlanet *pl = &r->planet[r->nplanets];
        memset(pl, 0, sizeof *pl);
        pl->body = b;
        pl->jd = r->t[best];
        ep_planet(b, pl->jd, &pl->p);
        EpPos pos;
        ep_position(b, pl->jd, &r->site, &pos);
        pl->alt = pos.alt;
        pl->az = pos.az;
        pl->vis_from = r->t[first];
        pl->vis_to = r->t[last];
        pl->has_combo = r->scope && planet_combo(p, r->scope, pl->p.diameter, &pl->combo);
        pl->limb_pa = ep_bright_limb(b, pl->jd);
        pl->opposition = b >= EP_MARS && pl->p.elongation >= 150 ? alm_opposition(b, pl->jd) : NAN;
        if (inner && alm_greatest_elongation(b, pl->jd, b == EP_MERCURY ? 25 : 45, &pl->greatest)) {
            pl->has_greatest = 1;
            pl->at_greatest = fabs(pl->greatest.jd - pl->jd) <= (b == EP_MERCURY ? 5.0 : 12.0);
        }
        if (b == EP_SATURN) ep_saturn_rings(&pl->p, &pl->rings);
        if (b == EP_JUPITER) {
            const double good = 50 * MINUTE;
            ep_jupiter(pl->jd, &pl->jup);
            pl->grs_lon = phen_grs_longitude(pl->jd);
            double a = pl->vis_from, z = pl->vis_to + 20 * MINUTE, tr[16];
            int n = phen_grs_transits(a - good, z + good, pl->grs_lon, tr, 16);
            for (int i = 0; i < n && pl->ngrs < 8; i++)
                if (tr[i] + good >= a && tr[i] - good <= z) pl->grs[pl->ngrs++] = tr[i];
            JupEvent ev[96];
            n = phen_jupiter_events(a, z, ev, 96);
            for (int i = 0; i < n && pl->njev < 48; i++)
                if (ep_altitude(EP_JUPITER, ev[i].jd, &r->site) > 8 && ep_altitude(EP_SUN, ev[i].jd, &r->site) < -5)
                    pl->jev[pl->njev++] = ev[i];
        }
        add_card(r, CARD_PLANET, pl->jd, r->nplanets++);
    }
}

/* ------------------------------------------------------------------ el Sol */
static void sun(PlReport *r)
{
    int first = -1, last = -1, best = -1;
    for (int i = 0; i < r->nsamples; i++) {
        if (r->sun_alt[i] <= 8) continue;
        if (first < 0) first = i;
        last = i;
        if (best < 0 || r->sun_alt[i] > r->sun_alt[best]) best = i;
    }
    if (best < 0) return;
    r->sun = (PlSun){ r->t[first], r->t[last], r->t[best], r->sun_alt[best], 2 * ep_sun_semidiameter(r->t[best], NULL) * 60 };
    r->has_sun = 1;
    add_card(r, CARD_SUN, r->t[first], 0);
}

/* ------------------------------------------------------------------ cielo profundo */
typedef struct { PlDso h; double score; } Scored;

static int by_score(const void *a, const void *b)
{
    double x = ((const Scored *)a)->score, y = ((const Scored *)b)->score;
    return x > y ? -1 : x < y;
}

static int by_time(const void *a, const void *b)
{
    double x = ((const PlDso *)a)->jd, y = ((const PlDso *)b)->jd;
    return x < y ? -1 : x > y;
}

/* El aumento que encuadra el objeto: el más alto con un campo de al menos 1.6 veces su tamaño. */
static int field_combo(const OpCombo *c, int n, double size_deg, DsoKind k, OpCombo *out)
{
    if (!n) return 0;
    int best = -1;
    if (k == DSO_PLANETARY) {
        for (int i = 0; i < n; i++)
            if (isnan(c[i].field) || c[i].field >= size_deg * 3) best = i;
        *out = c[best < 0 ? n - 1 : best];
        return 1;
    }
    for (int i = 0; i < n; i++)
        if (!isnan(c[i].field) && c[i].field >= size_deg * 1.6) best = i;
    *out = c[best < 0 ? 0 : best];
    return 1;
}

static void deep_sky(const EpPlan *p, PlReport *r)
{
    int idx[PL_MAX_SAMPLES], n = 0;
    for (int i = 0; i < r->nsamples; i++)
        if (r->sun_alt[i] < -15) idx[n++] = i;
    if (!n)
        for (int i = 0; i < r->nsamples; i++)
            if (r->sun_alt[i] < -10) idx[n++] = i;
    if (!n || !cat_dso_count()) return;
    /* cada media hora, y el último */
    int step[PL_MAX_SAMPLES], ns = 0;
    for (int i = 0; i < n; i += 3) step[ns++] = idx[i];
    if (step[ns - 1] != idx[n - 1]) step[ns++] = idx[n - 1];
    static EpFrame fr[PL_MAX_SAMPLES];
    double nelm[PL_MAX_SAMPLES];
    for (int k = 0; k < ns; k++) {
        ep_frame(r->t[step[k]], &r->site, &fr[k]);
        nelm[k] = planner_nelm_at(r, r->t[step[k]]);
    }
    double ap = aperture_of(r->instrument);
    if (isnan(ap)) ap = 7.0;   /* a simple vista: la pupila */
    OpCombo all[OP_MAX_COMBOS], combos[OP_MAX_COMBOS];
    int na = r->scope ? op_combos(r->scope, p->gear, p->ngear, all) : 0, nc = 0;
    for (int i = 0; i < na; i++)
        if (all[i].mag <= ap * 1.6) combos[nc++] = all[i];

    static Scored by_kind[5][1200];
    int nk[5] = { 0 };
    double best_limit = 0, best_nelm = 0;
    for (int i = 0; i < cat_dso_count(); i++) {
        const CatDso *o = cat_dso_at(i);
        int bk = -1;
        double bh = -90, bq = -99, baz = 0;
        for (int k = 0; k < ns; k++) {
            double h, az;
            ep_frame_altaz(&fr[k], o->ra, o->dec, &h, &az);
            if (h < 25) continue;
            double q = nelm[k] - 0.3 / sind(h);
            if (q > bq) { bq = q; bh = h; bk = k; baz = az; }
        }
        if (bk < 0) continue;
        double ne = nelm[bk], lim = op_limiting_mag(ap, ne);
        if (lim > best_limit) { best_limit = lim; best_nelm = ne; }
        if (isnan(o->mag)) continue;
        /* lo extendido se ve bien por encima del límite estelar; el brillo superficial bajo lo hace más difícil */
        double margin = o->kind == DSO_PLANETARY ? 2.5 : (o->kind == DSO_NEBULA || o->kind == DSO_GALAXY) ? 3.5 : 3.0;
        double spare = (lim - margin) - o->mag, sb = cat_dso_surface(o);
        if (!isnan(sb) && o->kind != DSO_OPEN_CLUSTER && o->kind != DSO_PLANETARY) {
            double sbl = 12.2 + 0.6 * (ne - 5.0) + 1.2 * log10(ap / 80.0);
            if (sb > sbl + 1.5) continue;
            if (sb > sbl) spare -= sb - sbl;
        }
        if (o->kind != DSO_PLANETARY && (isnan(o->maj) ? 5.0 : o->maj) < 1.5) spare -= 0.7;
        if (spare < 0) continue;
        double famous = (o->messier[0] ? 2.5 : 0) + (o->caldwell[0] ? 1.5 : 0) + (o->common[0] ? 1.0 : 0);
        int kk = o->kind == DSO_PLANETARY ? DSO_NEBULA : o->kind;   /* las planetarias van con las nebulosas */
        if (nk[kk] >= 1200) continue;
        Scored *s = &by_kind[kk][nk[kk]++];
        memset(s, 0, sizeof *s);
        s->score = famous + spare * 0.8 + (bh - 25) / 20.0;
        s->h.o = o;
        s->h.jd = r->t[step[bk]];
        s->h.alt = bh;
        s->h.az = baz;
        s->h.difficulty = spare >= 2.0 ? 0 : spare >= 1.0 ? 1 : 2;
        s->h.has_combo = field_combo(combos, nc, (isnan(o->maj) ? 5.0 : o->maj) / 60.0, o->kind, &s->h.combo);
    }
    static const DsoKind ORDER[4] = { DSO_OPEN_CLUSTER, DSO_GLOBULAR, DSO_NEBULA, DSO_GALAXY };
    static const CardKind CARD[4] = { CARD_OPEN_CLUSTERS, CARD_GLOBULARS, CARD_NEBULAE, CARD_GALAXIES };
    for (int k = 0; k < 4; k++) {
        int kk = ORDER[k];
        qsort(by_kind[kk], nk[kk], sizeof(Scored), by_score);
        PlDsoList *l = &r->dso[r->ndso];
        memset(l, 0, sizeof *l);
        l->kind = ORDER[k];
        for (int i = 0; i < nk[kk] && l->n < 12; i++) {
            const PlDso *h = &by_kind[kk][i].h;
            int dup = 0;   /* partes de un mismo complejo (M 42 con NGC 1973, 1975…) cuentan una vez */
            for (int j = 0; j < l->n && !dup; j++)
                dup = ep_separation(l->item[j].o->ra, l->item[j].o->dec, h->o->ra, h->o->dec) < 0.35;
            if (!dup) l->item[l->n++] = *h;
        }
        if (!l->n) continue;
        qsort(l->item, l->n, sizeof l->item[0], by_time);
        l->limit = best_limit;
        l->nelm = best_nelm;
        add_card(r, CARD[k], l->item[0].jd, r->ndso++);
    }
}

/* ------------------------------------------------------------------ estrellas dobles */
static int by_alt_desc(const void *a, const void *b)
{
    double x = ((const PlDoubleHit *)a)->alt, y = ((const PlDoubleHit *)b)->alt;
    return x > y ? -1 : x < y;
}

static int by_easy(const void *a, const void *b)
{
    const PlDoubleHit *x = a, *y = b;
    double kx = x->alt + (x->d->mag_a < 3.5 ? 15 : 0), ky = y->alt + (y->d->mag_a < 3.5 ? 15 : 0);
    return kx > ky ? -1 : kx < ky;
}

static int by_sep_desc(const void *a, const void *b)
{
    double x = ((const PlDoubleHit *)a)->d->sep, y = ((const PlDoubleHit *)b)->d->sep;
    return x > y ? -1 : x < y;
}

static int by_dtime(const void *a, const void *b)
{
    double x = ((const PlDoubleHit *)a)->jd, y = ((const PlDoubleHit *)b)->jd;
    return x < y ? -1 : x > y;
}

static void doubles(const EpPlan *p, PlReport *r)
{
    int step[PL_MAX_SAMPLES], ns = 0, n = 0, idx[PL_MAX_SAMPLES];
    for (int i = 0; i < r->nsamples; i++)
        if (r->sun_alt[i] < -6) idx[n++] = i;
    if (!n) return;
    for (int i = 0; i < n; i += 3) step[ns++] = idx[i];
    if (step[ns - 1] != idx[n - 1]) step[ns++] = idx[n - 1];
    static EpFrame fr[PL_MAX_SAMPLES];
    for (int k = 0; k < ns; k++) ep_frame(r->t[step[k]], &r->site, &fr[k]);

    double ap = aperture_of(r->instrument);
    double dawes = isnan(ap) ? NAN : op_dawes(ap);
    OpCombo combos[OP_MAX_COMBOS];
    int nc = r->scope ? op_combos(r->scope, p->gear, p->ngear, combos) : 0;
    double max_useful = isnan(ap) ? 1e9 : op_max_useful(ap) * 1.1;
    /* unos binoculares tienen un solo aumento; a simple vista, ~1× */
    double fixed_mag = r->scope ? NAN : r->instrument && r->instrument->magnification > 0 ? r->instrument->magnification : 1;

    static PlDoubleHit hits[128];
    int nh = 0;
    for (int i = 0; i < cat_double_count() && nh < 128; i++) {
        const CatDouble *d = cat_double_at(i);
        int bk = -1;
        double bh = -90;
        for (int k = 0; k < ns; k++) {
            double h;
            ep_frame_altaz(&fr[k], d->ra, d->dec, &h, NULL);
            if (h > bh) { bh = h; bk = k; }
        }
        if (bk < 0 || bh < 20) continue;
        PlDoubleHit *x = &hits[nh++];
        memset(x, 0, sizeof *x);
        x->d = d;
        x->jd = r->t[step[bk]];
        x->alt = bh;
        double dm = fabs(d->mag_b - d->mag_a);
        double base = (isnan(dawes) ? (isnan(ap) ? 60.0 : 1.6) : dawes) * (1.0 + 0.25 * fmax(0, dm - 1.0));
        x->limit = fmax(base, p->seeing > 0 ? p->seeing : 0);
        x->min_mag = 480.0 / d->sep;
        /* el aumento más bajo que llega a 480/sep sin pasarse del útil; si no hay, el más alto si llega al 80 % */
        int ci = -1, cj = -1;
        for (int k = 0; k < nc; k++) {
            if (combos[k].mag > max_useful) continue;
            if (combos[k].mag >= x->min_mag && (ci < 0 || combos[k].mag < combos[ci].mag)) ci = k;
            if (cj < 0 || combos[k].mag > combos[cj].mag) cj = k;
        }
        if (ci < 0 && cj >= 0 && combos[cj].mag >= x->min_mag * 0.8) ci = cj;
        if (ci >= 0) { x->has_combo = 1; x->combo = combos[ci]; }
        double used = x->has_combo ? x->combo.mag : fixed_mag;
        if (d->sep < x->limit * 0.85) x->split = SPLIT_NO;
        else if (nc > 0 && !x->has_combo) x->split = SPLIT_NO;
        else if (!isnan(fixed_mag) && fixed_mag < x->min_mag * 0.8) x->split = SPLIT_NO;
        else if (d->sep < x->limit * 1.3) x->split = SPLIT_HARD;
        else if (d->sep < x->limit * 2.5 || (!isnan(used) && used < x->min_mag)) x->split = SPLIT_GOOD;
        else x->split = SPLIT_EASY;
    }
    if (!nh) return;
    static PlDoubleHit close[128], easy[128], no[128];
    int ncl = 0, ne = 0, nn = 0;
    for (int i = 0; i < nh; i++) {
        if (hits[i].split == SPLIT_NO) no[nn++] = hits[i];
        else if (hits[i].split == SPLIT_EASY) easy[ne++] = hits[i];
        else close[ncl++] = hits[i];
    }
    qsort(close, ncl, sizeof *close, by_alt_desc);
    qsort(easy, ne, sizeof *easy, by_easy);
    qsort(no, nn, sizeof *no, by_sep_desc);
    PlDoubles *o = &r->doubles;
    o->n = 0;
    for (int i = 0; i < ncl && i < 9; i++) o->item[o->n++] = close[i];
    for (int i = 0; i < ne && i < 13; i++) o->item[o->n++] = easy[i];
    qsort(o->item, o->n, sizeof o->item[0], by_dtime);
    for (int i = 0; i < nn && i < 3; i++) o->item[o->n++] = no[i];
    if (!o->n) return;
    o->dawes = dawes;
    o->seeing = p->seeing > 0 ? p->seeing : NAN;
    r->has_doubles = 1;
    add_card(r, CARD_DOUBLES, o->item[0].jd, 0);
}

/* ------------------------------------------------------------------ cometas */
static int by_cmag(const void *a, const void *b)
{
    double x = ((const PlCometHit *)a)->s.mag, y = ((const PlCometHit *)b)->s.mag;
    return x < y ? -1 : x > y;
}

static int by_ctime(const void *a, const void *b)
{
    double x = ((const PlCometHit *)a)->jd, y = ((const PlCometHit *)b)->jd;
    return x < y ? -1 : x > y;
}

static void comets(const EpPlan *p, PlReport *r)
{
    if (!comets_count()) return;
    int idx[PL_MAX_SAMPLES], n = 0;
    for (int i = 0; i < r->nsamples; i++)
        if (r->sun_alt[i] < -12) idx[n++] = i;
    if (!n)
        for (int i = 0; i < r->nsamples; i++)
            if (r->sun_alt[i] < -6) idx[n++] = i;
    if (!n) return;
    double mid = r->t[idx[n / 2]];
    /* la luz de un cometa está repartida: bastante por encima del límite estelar del instrumento (o del ojo) */
    double ap = aperture_of(r->instrument);
    double limit = isnan(ap) ? plan_nelm(p) - 1.0 : fmin(12.0, op_limiting_mag(ap, plan_nelm(p)) - 1.5);
    int step[PL_MAX_SAMPLES], ns = 0;
    for (int i = 0; i < n; i += 3) step[ns++] = idx[i];
    if (step[ns - 1] != idx[n - 1]) step[ns++] = idx[n - 1];
    static EpFrame fr[PL_MAX_SAMPLES];
    for (int k = 0; k < ns; k++) ep_frame(r->t[step[k]], &r->site, &fr[k]);
    static PlCometHit hits[256];
    int nh = 0;
    for (int i = 0; i < comets_count() && nh < 256; i++) {
        const Comet *c = comets_at(i);
        CometSeen s;
        if (c->h > 30 || !comets_seen(c, mid, &s) || s.mag > limit || s.elongation < 20) continue;
        double bh = -90, baz = 0, bt = mid;
        for (int k = 0; k < ns; k++) {
            double h, az;
            ep_frame_altaz(&fr[k], s.ra, s.dec, &h, &az);
            if (h > bh) { bh = h; baz = az; bt = r->t[step[k]]; }
        }
        if (bh < 12) continue;
        hits[nh++] = (PlCometHit){ s, bt, bh, baz };
    }
    if (!nh) return;
    qsort(hits, nh, sizeof *hits, by_cmag);
    PlComets *o = &r->comets;
    o->n = nh < 10 ? nh : 10;
    memcpy(o->item, hits, o->n * sizeof *hits);
    qsort(o->item, o->n, sizeof *hits, by_ctime);
    o->limit = limit;
    r->has_comets = 1;
    add_card(r, CARD_COMETS, o->item[0].jd, 0);
}

/* ------------------------------------------------------------------ conjunciones y eclipses */
static void phenomena(PlReport *r, double day_start)
{
    PhenConj c[32];
    int n = phen_conjunctions(r->from, r->to, &r->site, c, 32);
    for (int i = 0; i < n && r->nconj < 16; i++) {
        double ha = phen_body_altitude(c[i].a, c[i].jd, &r->site), hb = phen_body_altitude(c[i].b, c[i].jd, &r->site);
        if (ha < 0 && hb < 0) continue;
        r->conj[r->nconj] = (PlConj){ c[i], ha, hb };
        add_card(r, CARD_CONJUNCTION, c[i].jd, r->nconj++);
    }
    /* eclipses: alguna parte en la fecha del plan o en su horario (uno de Sol es de día) */
    double day_end = fmax(r->to, day_start + 1);
    LunEclipse e;
    if (lunecl_around((day_start + day_end) / 2, &e)) {
        double a = !isnan(e.p1) ? e.p1 : e.max, z = !isnan(e.p4) ? e.p4 : e.max;
        if (z >= day_start && a <= day_end) {
            r->lecl.e = e;
            r->lecl.moon_alt_max = ep_altitude(EP_MOON, e.max, &r->site);
            r->has_lecl = 1;
            add_card(r, CARD_LUNAR_ECLIPSE, e.max, 0);
        }
    }
    for (int i = 0; i < solecl_count() && !r->has_secl; i++) {
        const SolEclipse *se = solecl_at(i);
        double g = solecl_greatest(se);
        if (g < day_start - 0.5 || g > day_end + 0.5) continue;
        SolLocal l;
        if (!solecl_local(se, r->site.lat, r->site.lon, r->site.height, &l) || !solecl_local_visible(&l)) continue;
        double a = l.c1.ok ? l.c1.jd : l.max.jd, z = l.c4.ok ? l.c4.jd : l.max.jd;
        if (z < day_start || a > day_end) continue;
        r->secl = (PlSolarEclipse){ se, l };
        r->has_secl = 1;
        add_card(r, CARD_SOLAR_ECLIPSE, l.max.jd, 0);
    }
}

/* ------------------------------------------------------------------ todo */
static int by_card(const void *a, const void *b)
{
    const PlCard *x = a, *y = b;
    if (x->jd != y->jd) return x->jd < y->jd ? -1 : 1;
    return x->kind - y->kind;
}

void planner_build(const EpPlan *p, PlReport *r)
{
    memset(r, 0, sizeof *r);
    plan_site(p, &r->site);
    plan_window(p, &r->from, &r->to);
    if (r->to - r->from > 2) r->to = r->from + 2;
    r->instrument = plan_instrument(p);
    r->scope = r->instrument && !strcmp(r->instrument->kind, "telescope") ? r->instrument : NULL;
    /* entre varios telescopios, el de mayor abertura (como Star Planner) */
    for (int i = 0; i < p->ngear; i++)
        if (!strcmp(p->gear[i].kind, "telescope") && (!r->scope || p->gear[i].aperture > r->scope->aperture))
            r->scope = r->instrument = &p->gear[i];
    r->nelm = plan_nelm(p);
    /* cada 10 min, con el final del horario incluido (por índice: sumar pasos acumula error) */
    int ns = (int)floor((r->to - r->from) / STEP + 1e-6) + 1;
    if (ns > PL_MAX_SAMPLES) ns = PL_MAX_SAMPLES;
    for (int i = 0; i < ns; i++) {
        double t = r->from + i * STEP;
        r->nsamples++;
        r->t[i] = t;
        r->sun_alt[i] = ep_altitude(EP_SUN, t, &r->site);
        r->moon_alt[i] = ep_altitude(EP_MOON, t, &r->site);
    }
    EpMoonPhase mp;
    ep_moon_phase((r->from + r->to) / 2, &mp);
    moon_fraction_mid = mp.fraction;

    /* el calendario: desde el comienzo del día del plan */
    int y = 0, mo = 0, d = 0;
    double day_start = r->from;
    if (sscanf(p->date, "%d-%d-%d", &y, &mo, &d) == 3) {
        double j0 = sas_jd(y, mo, d, 0, 0, 0);
        day_start = j0 - ep_site_offset(&r->site, j0) / 24.0;
    }
    r->nmoments = alm_moments(fmin(day_start, r->from), r->to, r->moments, 16);
    for (int i = 0; i < r->nmoments; i++)
        add_card(r, r->moments[i].kind >= ALM_NEW_MOON ? CARD_MOON_PHASE : CARD_ALMANAC, r->moments[i].jd, i);

    if (p->topics & TOPIC_MOON) moon(r);
    if (p->topics & TOPIC_PLANETS) planets(p, r);
    if (p->solar) sun(r);
    if (p->topics & TOPIC_DEEPSKY) deep_sky(p, r);
    if (p->topics & TOPIC_DOUBLES) doubles(p, r);
    if (p->topics & TOPIC_COMETS) comets(p, r);
    if (p->topics & TOPIC_METEORS) {
        PhenShower s[8];
        int n = phen_showers(r->from, r->to, &r->site, nelm_cb, r, s, 8);
        for (int i = 0; i < n; i++)
            if (s[i].zhr >= 2.0) {
                r->showers[r->nshowers] = s[i];
                add_card(r, CARD_METEORS, s[i].best, r->nshowers++);
            }
    }
    if (p->topics & TOPIC_PHENOMENA) phenomena(r, day_start);
    qsort(r->card, r->ncards, sizeof r->card[0], by_card);
}

const char *planner_card_name(CardKind k)
{
    switch (k) {
    case CARD_ALMANAC: return N_("Calendario");
    case CARD_MOON_PHASE: return N_("Fase de la Luna");
    case CARD_MOON: return N_("La Luna");
    case CARD_CLAIR: return N_("Claroscuro en la Luna");
    case CARD_PLANET: return N_("Planeta");
    case CARD_SUN: return N_("El Sol");
    case CARD_OPEN_CLUSTERS: return N_("Cúmulos abiertos");
    case CARD_GLOBULARS: return N_("Cúmulos globulares");
    case CARD_NEBULAE: return N_("Nebulosas");
    case CARD_GALAXIES: return N_("Galaxias");
    case CARD_DOUBLES: return N_("Estrellas dobles");
    case CARD_METEORS: return N_("Meteoros");
    case CARD_CONJUNCTION: return N_("Conjunción");
    case CARD_LUNAR_ECLIPSE: return N_("Eclipse de Luna");
    case CARD_SOLAR_ECLIPSE: return N_("Eclipse de Sol");
    case CARD_COMETS: return N_("Cometas");
    default: return "";
    }
}
