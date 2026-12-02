/* Ephemerides — la noche en palabras.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "nighttext.h"
#include "i18n.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void ep_fmt_local(double jd, const EpSite *s, char *out, size_t n)
{
    if (isnan(jd)) { snprintf(out, n, "—"); return; }
    sas_fmt_hm(jd + sas_utc_offset(jd, s->tz_hours) / 24.0, out, (int)n, 0);
}

void ep_fmt_night_date(const EpNightPlan *p, char *out, size_t n)
{
    int y, mo, d, h, mi;
    double sec;
    sas_cal(p->n.from + sas_utc_offset(p->n.from, p->site.tz_hours) / 24.0, &y, &mo, &d, &h, &mi, &sec);
    snprintf(out, n, "%04d-%02d-%02d", y, mo, d);
}

void ep_fmt_utc_offset(double hours, char *out, size_t n)
{
    int m = (int)lround(fabs(hours) * 60);
    const char *sign = hours < 0 ? "−" : "+";
    if (m % 60) snprintf(out, n, "UTC%s%d:%02d", sign, m / 60, m % 60);
    else snprintf(out, n, "UTC%s%d", sign, m / 60);
}

void ep_fmt_site(const EpSite *s, char *out, size_t n)
{
    snprintf(out, n, "%s%.3f°, %s%.3f°, %.0f m", s->lat < 0 ? "−" : "", fabs(s->lat), s->lon < 0 ? "−" : "",
             fabs(s->lon), s->height);
}

double ep_az_round(double az, int decimals)
{
    double k = pow(10, decimals), r = floor(az * k + 0.5) / k;
    return r >= 360 ? r - 360 : r < 0 ? r + 360 : r;
}

const char *ep_event_object(const EpEvent *e)
{
    return e->kind >= EV_RISE ? _(ep_body_name(e->body)) : "";
}

void ep_moon_summary(const EpNightPlan *p, char *out, size_t n)
{
    char tr[16];
    ep_fmt_local(p->moon_transit, &p->site, tr, sizeof tr);
    const EpMoonPhase *f = &p->phase;
    const EpLibration *l = &p->lib;
    int pct = (int)lround(f->fraction * 100);
    char cul[96] = "";
    if (!isnan(p->moon_transit) && p->moon_transit_alt > 0)
        snprintf(cul, sizeof cul, _("; culmina a las %s a %.0f°"), tr, p->moon_transit_alt);
    snprintf(out, n, _("%d %% iluminada, %s, %.1f días; colongitud %.1f°; libración %+.1f° en longitud y %+.1f° en "
                       "latitud%s"),
             pct, f->waxing ? _("creciente") : _("menguante"), f->age, l->colongitude, l->l, l->b, cul);
}

void ep_planet_summary(const EpNightPlan *p, const EpNightPlanet *np, char *out, size_t n)
{
    const EpPlanet *q = &np->p;
    char best[16], a[16], b[16], up[64] = "";
    ep_fmt_local(np->best, &p->site, best, sizeof best);
    if (!isnan(np->up_from)) {
        ep_fmt_local(np->up_from, &p->site, a, sizeof a);
        ep_fmt_local(np->up_to, &p->site, b, sizeof b);
        snprintf(up, sizeof up, _("; sobre 10°: %s–%s"), a, b);
    }
    if (isnan(np->best))
        snprintf(out, n, _("mag %+.1f, %.1f″, %.0f %%; bajo el horizonte de noche (elongación %.0f°)"),
                 q->magnitude, q->diameter, q->fraction * 100, q->elongation);
    else
        snprintf(out, n, _("mag %+.1f, %.1f″, %.0f %%; mejor a las %s a %.0f° (%s)%s"), q->magnitude, q->diameter,
                 q->fraction * 100, best, np->best_alt, ep_compass(ep_az_round(np->best_az, 0), !strcmp(i18n_lang(), "es") ||
                 !strcmp(i18n_lang(), "fr") || !strcmp(i18n_lang(), "pt")), up);
}

void ep_planet_detail(const EpNightPlanet *np, char *out, size_t n)
{
    out[0] = 0;
    double when = isnan(np->best) ? NAN : np->best;
    if (np->body == EP_JUPITER && !isnan(when)) {
        static const char *M[4] = { N_("Ío"), N_("Europa"), N_("Ganímedes"), N_("Calisto") };
        EpJupiter j;
        ep_jupiter(when, &j);
        int k = snprintf(out, n, _("ω I %.1f°, ω II %.1f°; lunas (radios de Júpiter, + al oeste):"), j.omega1, j.omega2);
        for (int i = 0; i < 4 && k > 0 && (size_t)k < n; i++) {
            const EpGalilean *g = &j.moons[i];
            const char *st = g->transit ? _(" en tránsito") : g->occulted ? _(" oculta") : g->eclipsed ? _(" eclipsada") : "";
            k += snprintf(out + k, n - (size_t)k, " %s %+.1f%s%s", _(M[i]), g->x, st,
                          g->shadow_on_disk ? _(", su sombra en el disco") : "");
        }
    } else if (np->body == EP_SATURN) {
        EpRings r;
        ep_saturn_rings(&np->p, &r);
        snprintf(out, n, _("anillos inclinados %+.2f° hacia la Tierra; eje mayor %.1f″, menor %.1f″"), r.b, r.a, r.b_axis);
    }
}
