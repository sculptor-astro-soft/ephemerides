/* Ephemerides — las fichas de un plan en palabras. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "cardtext.h"
#include "i18n.h"
#include "nighttext.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int spanish(void) { return strcmp(i18n_lang(), "en") != 0; }
static const char *compass(double az) { return ep_compass(az, spanish()); }
static int lang_es(void) { return !strcmp(i18n_lang(), "es"); }

static void hm(const PlReport *r, double jd, char *out, size_t n) { ep_fmt_local(jd, &r->site, out, n); }

/* Negrita (o nada sin markup), con el texto escapado. */
static void bold(GString *s, const char *text, int markup)
{
    if (!markup) { g_string_append(s, text); return; }
    char *e = g_markup_escape_text(text, -1);
    g_string_append_printf(s, "<b>%s</b>", e);
    g_free(e);
}

static void plain(GString *s, const char *text, int markup)
{
    if (!markup) { g_string_append(s, text); return; }
    char *e = g_markup_escape_text(text, -1);
    g_string_append(s, e);
    g_free(e);
}

/* Un printf que escapa el resultado si hace falta (los formatos traducidos no llevan marcas). */
static void add(GString *s, int markup, const char *fmt, ...) G_GNUC_PRINTF(3, 4);
static void add(GString *s, int markup, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *t = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    plain(s, t, markup);
    g_free(t);
}

const char *card_body_name(const char *key)
{
    int b = ep_body_from_key(key);
    if (b >= 0) return _(ep_body_name((EpBody)b));
    static const struct { const char *key, *name; } S[] = {
        { "Aldebaran", N_("Aldebarán") }, { "Regulus", N_("Régulo") }, { "Spica", N_("Espiga") },
        { "Antares", N_("Antares") }, { "Pollux", N_("Pólux") }, { "Pleiades", N_("las Pléyades") },
    };
    for (size_t i = 0; i < G_N_ELEMENTS(S); i++)
        if (!strcmp(S[i].key, key)) return _(S[i].name);
    return key;
}

static void combo_text(const OpCombo *c, char *out, size_t n)
{
    char l[160];
    op_combo_label(c, l, sizeof l);
    if (!isnan(c->field)) snprintf(out, n, _("%s: %.0f×, campo de %.2f°"), l, c->mag, c->field);
    else snprintf(out, n, _("%s: %.0f×"), l, c->mag);
}

static const char *difficulty_name(int d)
{
    return d == 0 ? _("fácil") : d == 1 ? _("moderado") : _("difícil");
}

static const char *split_name(PlSplit s)
{
    switch (s) {
    case SPLIT_EASY: return _("se separa fácil");
    case SPLIT_GOOD: return _("se separa");
    case SPLIT_HARD: return _("al límite");
    default: return _("no se separa con este equipo");
    }
}

static const char *double_note(const char *n)
{
    if (!strcmp(n, "binary")) return _("binaria con órbita rápida");
    if (!strcmp(n, "triple")) return _("triple");
    if (!strcmp(n, "multiple")) return _("múltiple");
    if (!strcmp(n, "doubledouble")) return _("la «doble doble»");
    if (!strcmp(n, "unequal")) return _("muy desiguales");
    return "";
}

static const char *dso_list_name(DsoKind k)
{
    switch (k) {
    case DSO_OPEN_CLUSTER: return _("Cúmulos abiertos");
    case DSO_GLOBULAR: return _("Cúmulos globulares");
    case DSO_GALAXY: return _("Galaxias");
    default: return _("Nebulosas");
    }
}

static const char *lunar_eclipse_name(LunEclKind k)
{
    return k == LUNECL_TOTAL ? _("Eclipse total de Luna") : k == LUNECL_PARTIAL ? _("Eclipse parcial de Luna")
                                                                               : _("Eclipse penumbral de Luna");
}

static const char *solar_eclipse_name(char t)
{
    return t == 'T' ? _("Eclipse total de Sol") : t == 'A' ? _("Eclipse anular de Sol")
           : t == 'H' ? _("Eclipse híbrido de Sol") : _("Eclipse parcial de Sol");
}

/* ------------------------------------------------------------------ título y resumen */
void card_title(const PlReport *r, const PlCard *c, char *out, size_t n)
{
    switch (c->kind) {
    case CARD_ALMANAC:
    case CARD_MOON_PHASE:
        snprintf(out, n, "%s", _(alm_kind_name(r->moments[c->index].kind)));
        break;
    case CARD_PLANET: {
        const PlPlanet *p = &r->planet[c->index];
        if (!isnan(p->opposition) && p->p.elongation >= 165)
            snprintf(out, n, _("%s · oposición"), _(ep_body_name(p->body)));
        else if (p->at_greatest) snprintf(out, n, _("%s · máxima elongación"), _(ep_body_name(p->body)));
        else snprintf(out, n, "%s", _(ep_body_name(p->body)));
        break;
    }
    case CARD_CLAIR:
        snprintf(out, n, "%s", r->clair[c->index].c->name);
        break;
    case CARD_OPEN_CLUSTERS:
    case CARD_GLOBULARS:
    case CARD_NEBULAE:
    case CARD_GALAXIES:
        snprintf(out, n, "%s (%d)", dso_list_name(r->dso[c->index].kind), r->dso[c->index].n);
        break;
    case CARD_DOUBLES:
        snprintf(out, n, _("Estrellas dobles (%d)"), r->doubles.n);
        break;
    case CARD_METEORS: {
        const CatShower *s = r->showers[c->index].shower;
        snprintf(out, n, "%s", lang_es() ? s->name_es : s->name_en);
        break;
    }
    case CARD_CONJUNCTION: {
        const PhenConj *k = &r->conj[c->index].c;
        snprintf(out, n, k->occultation ? _("Ocultación: %s y %s") : _("Conjunción: %s y %s"), card_body_name(k->a),
                 card_body_name(k->b));
        break;
    }
    case CARD_LUNAR_ECLIPSE:
        snprintf(out, n, "%s", lunar_eclipse_name(r->lecl.e.kind));
        break;
    case CARD_SOLAR_ECLIPSE:
        snprintf(out, n, "%s", solar_eclipse_name(r->secl.e->type));
        break;
    case CARD_COMETS:
        snprintf(out, n, _("Cometas (%d)"), r->comets.n);
        break;
    default:
        snprintf(out, n, "%s", _(planner_card_name(c->kind)));
    }
}

void card_summary(const PlReport *r, const PlCard *c, char *out, size_t n)
{
    char t[16], a[16], b[16];
    hm(r, c->jd, t, sizeof t);
    switch (c->kind) {
    case CARD_ALMANAC:
    case CARD_MOON_PHASE: {
        const AlmMoment *m = &r->moments[c->index];
        if (m->kind == ALM_PERIHELION || m->kind == ALM_APHELION)
            snprintf(out, n, _("%s · a %.6f UA del Sol"), t, m->value);
        else snprintf(out, n, "%s", t);
        break;
    }
    case CARD_MOON: {
        const PlMoon *m = &r->moon;
        snprintf(out, n, _("%.0f %% iluminada · más alta a las %s (%.0f°) · %d formaciones cerca del terminador"),
                 m->phase.fraction * 100, t, m->alt, m->nfeat);
        break;
    }
    case CARD_CLAIR:
        snprintf(out, n, _("%s · la Luna a %.0f°"), t, r->clair[c->index].alt);
        break;
    case CARD_PLANET: {
        const PlPlanet *p = &r->planet[c->index];
        hm(r, p->vis_from, a, sizeof a);
        hm(r, p->vis_to, b, sizeof b);
        if (p->vis_to - p->vis_from < 15.0 / 1440)
            snprintf(out, n, _("mag %.1f · %.1f″ · solo hacia las %s, a %.0f° %s"), p->p.magnitude, p->p.diameter, t,
                     p->alt, compass(p->az));
        else
            snprintf(out, n, _("mag %.1f · %.1f″ · mejor a las %s (%.0f° %s) · bien ubicado de %s a %s"), p->p.magnitude,
                     p->p.diameter, t, p->alt, compass(p->az), a, b);
        break;
    }
    case CARD_SUN:
        hm(r, r->sun.from, a, sizeof a);
        hm(r, r->sun.to, b, sizeof b);
        snprintf(out, n, _("sobre 8° de %s a %s · con filtro"), a, b);
        break;
    case CARD_OPEN_CLUSTERS:
    case CARD_GLOBULARS:
    case CARD_NEBULAE:
    case CARD_GALAXIES: {
        const PlDsoList *l = &r->dso[c->index];
        GString *s = g_string_new("");
        for (int i = 0; i < l->n && i < 5; i++) {
            char lab[32];
            cat_dso_label(l->item[i].o, lab, sizeof lab);
            g_string_append_printf(s, "%s%s", i ? ", " : "", lab);
        }
        if (l->n > 5) g_string_append(s, "…");
        snprintf(out, n, "%s", s->str);
        g_string_free(s, TRUE);
        break;
    }
    case CARD_DOUBLES: {
        int ok = 0;
        for (int i = 0; i < r->doubles.n; i++) ok += r->doubles.item[i].split != SPLIT_NO;
        snprintf(out, n, _("%d se separan con este equipo; la primera a las %s"), ok, t);
        break;
    }
    case CARD_METEORS: {
        const PhenShower *s = &r->showers[c->index];
        snprintf(out, n, _("THZ %.0f esta noche · unos %.0f por hora a las %s (radiante a %.0f°)"), s->zhr, s->rate, t,
                 s->alt);
        break;
    }
    case CARD_CONJUNCTION: {
        const PlConj *k = &r->conj[c->index];
        snprintf(out, n, _("%s · a %.2f° · alturas %.0f° y %.0f°"), t, k->c.sep, k->alt_a, k->alt_b);
        break;
    }
    case CARD_LUNAR_ECLIPSE:
        snprintf(out, n, _("máximo a las %s · la Luna a %.0f°"), t, r->lecl.moon_alt_max);
        break;
    case CARD_SOLAR_ECLIPSE:
        snprintf(out, n, _("máximo a las %s · magnitud %.2f (%.0f %% del Sol)"), t, r->secl.l.magnitude,
                 r->secl.l.obscuration * 100);
        break;
    case CARD_COMETS: {
        GString *g = g_string_new("");
        for (int i = 0; i < r->comets.n && i < 3; i++)
            g_string_append_printf(g, "%s%s (%.1f)", i ? ", " : "", r->comets.item[i].s.c->name, r->comets.item[i].s.mag);
        if (r->comets.n > 3) g_string_append(g, "…");
        snprintf(out, n, "%s", g->str);
        g_string_free(g, TRUE);
        break;
    }
    default:
        snprintf(out, n, "%s", t);
    }
}

/* ------------------------------------------------------------------ el detalle */
static void detail_moon(const PlReport *r, GString *s, int mk)
{
    const PlMoon *m = &r->moon;
    char t[16];
    hm(r, m->jd, t, sizeof t);
    add(s, mk, _("%.0f %% iluminada, %s, %.1f días · diámetro %.1f′\n"), m->phase.fraction * 100,
        m->phase.waxing ? _("creciente") : _("menguante"), m->phase.age, m->diameter / 60);
    add(s, mk, _("Más alta a las %s: %.0f° al %s\n"), t, m->alt, compass(m->az));
    add(s, mk, _("Colongitud del Sol %.1f° · libración %+.1f° en longitud, %+.1f° en latitud\n"), m->lib.colongitude,
        m->lib.l, m->lib.b);
    if (!m->nfeat) {
        if (m->phase.fraction > 0.9)
            add(s, mk, "%s", _("\nLuna casi llena: el Sol está alto sobre casi todo el disco y aplana el relieve; no es buena "
                               "noche para cráteres (sí para mares, rayos y libración).\n"));
        else add(s, mk, "%s", _("\nNinguna formación conocida cerca del terminador esta noche.\n"));
        return;
    }
    g_string_append(s, "\n");
    bold(s, _("Cerca del terminador (el Sol a pocos grados: el mejor relieve)"), mk);
    g_string_append(s, "\n");
    for (int i = 0; i < m->nfeat; i++) {
        const PlFeature *f = &m->feat[i];
        const char *note = lang_es() ? f->f->note_es : f->f->note_en;
        add(s, mk, _("• %s (%s, %.0f km): el Sol a %.1f°"), f->f->name, _(cat_lunar_kind_name(f->f->kind)), f->f->size,
            f->sun_alt);
        if (note[0]) add(s, mk, " — %s", note);
        g_string_append(s, "\n");
    }
}

static void detail_planet(const PlReport *r, const PlPlanet *p, GString *s, int mk)
{
    char t[16], a[16], b[16], buf[256];
    hm(r, p->jd, t, sizeof t);
    hm(r, p->vis_from, a, sizeof a);
    hm(r, p->vis_to, b, sizeof b);
    add(s, mk, _("Magnitud %.1f · diámetro %.1f″ · %.0f %% iluminado · a %.2f UA\n"), p->p.magnitude, p->p.diameter,
        p->p.fraction * 100, p->p.delta);
    if (p->vis_to - p->vis_from < 15.0 / 1440)
        add(s, mk, _("Bien ubicado solo hacia las %s, a %.0f° al %s (bajo, o al borde del horario del plan)\n"), t,
            p->alt, compass(p->az));
    else add(s, mk, _("Mejor a las %s: %.0f° al %s · bien ubicado de %s a %s\n"), t, p->alt, compass(p->az), a, b);
    add(s, mk, _("Elongación %.0f° · limbo iluminado hacia %.0f°\n"), p->p.elongation, p->limb_pa);
    if (p->has_combo) {
        combo_text(&p->combo, buf, sizeof buf);
        add(s, mk, _("Aumento sugerido (abertura y seeing): %s\n"), buf);
    }
    if (!isnan(p->opposition)) {
        ep_fmt_local(p->opposition, &r->site, t, sizeof t);
        char d[32];
        int y, mo, dd, h, mi;
        double sec;
        sas_cal(p->opposition + ep_site_offset(&r->site, p->opposition) / 24, &y, &mo, &dd, &h, &mi, &sec);
        snprintf(d, sizeof d, "%04d-%02d-%02d", y, mo, dd);
        add(s, mk, p->p.elongation >= 165
                       ? _("En oposición (%s): opuesto al Sol, visible toda la noche, en su mayor tamaño y brillo del año\n")
                       : _("Cerca de la oposición (%s): el mejor momento del año\n"), d);
    }
    if (p->has_greatest) {
        int y, mo, dd, h, mi;
        double sec;
        sas_cal(p->greatest.jd + ep_site_offset(&r->site, p->greatest.jd) / 24, &y, &mo, &dd, &h, &mi, &sec);
        add(s, mk, p->greatest.east ? _("Máxima elongación al este (de tarde) el %04d-%02d-%02d: %.1f°%s\n")
                                    : _("Máxima elongación al oeste (de madrugada) el %04d-%02d-%02d: %.1f°%s\n"),
            y, mo, dd, p->greatest.angle, p->at_greatest ? _(" · esta noche está cerca") : "");
    }
    if (p->body == EP_SATURN)
        add(s, mk, _("Anillos inclinados %+.1f° (%s) · %.1f″ × %.1f″\n"), p->rings.b,
            p->rings.b >= 0 ? _("se ve la cara norte") : _("se ve la cara sur"), p->rings.a, p->rings.b_axis);
    if (p->body == EP_JUPITER) {
        add(s, mk, _("Meridianos centrales a las %s: Sistema I %.1f°, Sistema II %.1f°\n"), t, p->jup.omega1,
            p->jup.omega2);
        PhenGrs g;
        phen_grs_model(&g);
        add(s, mk, _("Gran Mancha Roja en %.0f° (Sistema II; %s)"), p->grs_lon, g.source);
        if (!p->ngrs) add(s, mk, "%s", _(": no pasa por el meridiano central en estas horas\n"));
        else {
            g_string_append(s, _(": pasa por el centro a las"));
            for (int i = 0; i < p->ngrs; i++) {
                hm(r, p->grs[i], a, sizeof a);
                g_string_append_printf(s, "%s %s", i ? "," : "", a);
            }
            g_string_append(s, _(" (se ve bien unos 50 min antes y después)\n"));
        }
        if (p->njev) {
            g_string_append(s, "\n");
            bold(s, _("Las lunas de Júpiter"), mk);
            g_string_append(s, "\n");
            for (int i = 0; i < p->njev; i++) {
                hm(r, p->jev[i].jd, a, sizeof a);
                add(s, mk, "%s  %s %s\n", a, _(phen_moon_name(p->jev[i].moon)), _(phen_jup_kind_name(p->jev[i].kind)));
            }
        }
    }
}

static void detail_dso(const PlReport *r, const PlDsoList *l, GString *s, int mk)
{
    if (r->instrument)
        add(s, mk, _("Magnitud límite del instrumento en el mejor momento: %.1f (a ojo %.1f). Visibilidad estricta: lo "
                     "extendido tiene que estar bastante por encima del límite.\n\n"), l->limit, l->nelm);
    else add(s, mk, _("A simple vista, con el cielo de magnitud límite %.1f en el mejor momento.\n\n"), l->nelm);
    for (int i = 0; i < l->n; i++) {
        const PlDso *h = &l->item[i];
        char lab[32], t[16], buf[200];
        cat_dso_label(h->o, lab, sizeof lab);
        hm(r, h->jd, t, sizeof t);
        GString *name = g_string_new(lab);
        if (h->o->common[0]) g_string_append_printf(name, " (%s)", h->o->common);
        else if (h->o->messier[0]) {
            char id[32];
            const char *q = h->o->id;
            int ic = !strncmp(q, "IC", 2);
            q += ic ? 2 : 3;
            while (*q == '0' && q[1]) q++;
            snprintf(id, sizeof id, " (%s %s)", ic ? "IC" : "NGC", q);
            g_string_append(name, id);
        }
        g_string_append(s, "• ");
        bold(s, name->str, mk);
        g_string_free(name, TRUE);
        add(s, mk, _(" — %s, mag %.1f"), _(cat_dso_kind_name(h->o->kind)), h->o->mag);
        if (!isnan(h->o->maj)) add(s, mk, _(", %.0f′"), h->o->maj);
        add(s, mk, _(" · %s, %.0f° al %s · %s"), t, h->alt, compass(h->az), difficulty_name(h->difficulty));
        if (h->has_combo) {
            combo_text(&h->combo, buf, sizeof buf);
            add(s, mk, " · %s", buf);
        }
        g_string_append(s, "\n");
    }
}

static void detail_doubles(const PlReport *r, GString *s, int mk)
{
    const PlDoubles *d = &r->doubles;
    if (!isnan(d->dawes)) add(s, mk, _("Límite de Dawes %.2f″"), d->dawes);
    else add(s, mk, "%s", r->instrument ? _("Instrumento sin abertura conocida") : _("A simple vista"));
    if (!isnan(d->seeing)) add(s, mk, _(" · seeing esperado %.1f″"), d->seeing);
    g_string_append(s, _(". El aumento mínimo para separar un par es unas 480 veces su separación en segundos.\n\n"));
    for (int i = 0; i < d->n; i++) {
        const PlDoubleHit *h = &d->item[i];
        char t[16], buf[200];
        hm(r, h->jd, t, sizeof t);
        g_string_append(s, "• ");
        bold(s, h->d->name, mk);
        add(s, mk, _(" — %.1f y %.1f, a %.1f″ en %.0f° · %s, a %.0f° · %s"), h->d->mag_a, h->d->mag_b, h->d->sep,
            h->d->pa, t, h->alt, split_name(h->split));
        if (h->has_combo) {
            combo_text(&h->combo, buf, sizeof buf);
            add(s, mk, " · %s", buf);
        } else if (h->split != SPLIT_NO) add(s, mk, _(" · desde %.0f×"), h->min_mag);
        if (h->d->note[0]) add(s, mk, " · %s", double_note(h->d->note));
        g_string_append(s, "\n");
    }
}

static void detail_meteors(const PlReport *r, const PhenShower *m, GString *s, int mk)
{
    char t[16];
    hm(r, m->best, t, sizeof t);
    const CatShower *sh = m->shower;
    add(s, mk, _("Código IMO %s · THZ %.0f en el pico, %.0f esta noche (%+.1f días del pico)\n"), sh->code, sh->zhr,
        m->zhr, m->days_from_peak);
    add(s, mk, _("Radiante a %.0f° al %s a las %s: unos %.0f meteoros por hora para un observador bajo este cielo\n"),
        m->alt, compass(m->az), t, m->rate);
    add(s, mk, _("Velocidad %.0f km/s · índice de población %.1f\n"), sh->speed, sh->r);
    const char *par = lang_es() ? sh->parent_es : sh->parent_en;
    if (par[0]) add(s, mk, _("Cuerpo progenitor: %s\n"), par);
    add(s, mk, "%s", _("Mirá a 40–50° del radiante y a unos 50° de altura; acostado, sin instrumentos.\n"));
    EpMoonPhase mp;
    ep_moon_phase(m->best, &mp);
    if (mp.fraction > 0.5 && ep_altitude(EP_MOON, m->best, &r->site) > 0)
        add(s, mk, _("La Luna (%.0f %%) aclara el cielo.\n"), mp.fraction * 100);
}

static void detail_solar(const PlReport *r, GString *s, int mk)
{
    const SolLocal *l = &r->secl.l;
    const SolContact *c[5] = { &l->c1, &l->c2, &l->max, &l->c3, &l->c4 };
    const char *name[5] = { "C1", "C2", _("Máximo"), "C3", "C4" };
    for (int i = 0; i < 5; i++) {
        if (!c[i]->ok) continue;
        char t[16];
        hm(r, c[i]->jd, t, sizeof t);
        add(s, mk, _("%-7s %s · el Sol a %.0f° al %s\n"), name[i], t, c[i]->sun_alt, compass(c[i]->sun_az));
    }
    add(s, mk, _("Magnitud %.3f · %.0f %% del Sol cubierto\n"), l->magnitude, l->obscuration * 100);
    g_string_append(s, "\n");
    bold(s, _("Nunca mires el Sol sin un filtro certificado delante del objetivo. Tapá el buscador."), mk);
    g_string_append(s, "\n");
}

static void detail_lunar(const PlReport *r, GString *s, int mk)
{
    const LunEclipse *e = &r->lecl.e;
    const double at[7] = { e->p1, e->u1, e->u2, e->max, e->u3, e->u4, e->p4 };
    const char *name[7] = { "P1", "U1", "U2", _("Máx."), "U3", "U4", "P4" };
    for (int i = 0; i < 7; i++) {
        if (isnan(at[i])) continue;
        char t[16];
        hm(r, at[i], t, sizeof t);
        add(s, mk, _("%-5s %s · la Luna a %.0f°\n"), name[i], t, ep_altitude(EP_MOON, at[i], &r->site));
    }
    add(s, mk, _("Magnitud umbral %.3f · penumbral %.3f\n"), e->umbral_mag, e->penumbral_mag);
}

void card_detail(const PlReport *r, const PlCard *c, GString *s, int mk)
{
    char t[16];
    hm(r, c->jd, t, sizeof t);
    switch (c->kind) {
    case CARD_ALMANAC:
    case CARD_MOON_PHASE: {
        const AlmMoment *m = &r->moments[c->index];
        add(s, mk, _("A las %s (hora local).\n"), t);
        if (m->kind == ALM_PERIHELION) add(s, mk, _("La Tierra está a %.6f UA del Sol, lo más cerca del año.\n"), m->value);
        if (m->kind == ALM_APHELION) add(s, mk, _("La Tierra está a %.6f UA del Sol, lo más lejos del año.\n"), m->value);
        break;
    }
    case CARD_MOON: detail_moon(r, s, mk); break;
    case CARD_CLAIR:
        add(s, mk, _("Un efecto de luz y sombra que dura pocas horas, con la colongitud del Sol cerca de %.1f°. "
                     "A las %s, la Luna a %.0f°. Cerca de %.0f° de latitud y %.0f° de longitud selenográficas.\n"),
            r->clair[c->index].c->colongitude, t, r->clair[c->index].alt, r->clair[c->index].c->lat,
            r->clair[c->index].c->lon);
        break;
    case CARD_PLANET: detail_planet(r, &r->planet[c->index], s, mk); break;
    case CARD_SUN: {
        char a[16], b[16];
        hm(r, r->sun.from, a, sizeof a);
        hm(r, r->sun.to, b, sizeof b);
        hm(r, r->sun.best, t, sizeof t);
        add(s, mk, _("Sobre 8° de %s a %s; más alto a las %s (%.0f°) · diámetro %.1f′\n\n"), a, b, t, r->sun.alt,
            r->sun.diameter);
        bold(s, _("Solo con un filtro solar certificado delante del objetivo (o una cuña de Herschel). Tapá el buscador."),
             mk);
        g_string_append(s, "\n");
        break;
    }
    case CARD_OPEN_CLUSTERS:
    case CARD_GLOBULARS:
    case CARD_NEBULAE:
    case CARD_GALAXIES: detail_dso(r, &r->dso[c->index], s, mk); break;
    case CARD_DOUBLES: detail_doubles(r, s, mk); break;
    case CARD_METEORS: detail_meteors(r, &r->showers[c->index], s, mk); break;
    case CARD_CONJUNCTION: {
        const PlConj *k = &r->conj[c->index];
        add(s, mk, _("A las %s, %s y %s a %.2f° (%.0f′)%s.\n"), t, card_body_name(k->c.a), card_body_name(k->c.b),
            k->c.sep, k->c.sep * 60, k->c.occultation ? _(": uno tapa al otro") : "");
        add(s, mk, _("Alturas: %s %.0f°, %s %.0f°.\n"), card_body_name(k->c.a), k->alt_a, card_body_name(k->c.b), k->alt_b);
        break;
    }
    case CARD_LUNAR_ECLIPSE: detail_lunar(r, s, mk); break;
    case CARD_COMETS:
        add(s, mk, _("Hasta magnitud %.1f (la luz de un cometa está repartida). Magnitudes con la absoluta y la pendiente "
                     "del MPC: pueden errar por una o dos.\n\n"), r->comets.limit);
        for (int i = 0; i < r->comets.n; i++) {
            const PlCometHit *h = &r->comets.item[i];
            hm(r, h->jd, t, sizeof t);
            g_string_append(s, "• ");
            bold(s, h->s.c->name, mk);
            add(s, mk, _(" — mag %.1f · a %.2f UA del Sol y %.2f de la Tierra · elongación %.0f° · %s, %.0f° al %s%s\n"),
                h->s.mag, h->s.r, h->s.delta, h->s.elongation, t, h->alt, compass(h->az),
                comets_tail(&h->s) ? _(" · puede mostrar cola") : "");
        }
        break;
    case CARD_SOLAR_ECLIPSE: detail_solar(r, s, mk); break;
    default: break;
    }
}

/* ------------------------------------------------------------------ el pronóstico y el Sol */
void card_forecast_line(const Forecast *f, double jd, char *out, size_t n)
{
    out[0] = 0;
    const FcHour *h = f ? fc_hour_at(f, jd) : NULL;
    const FcSeeing *s = f ? fc_seeing_at(f, jd) : NULL;
    GString *g = g_string_new("");
    if (h && h->cloud >= 0) g_string_append_printf(g, _("nubes %d %%"), h->cloud);
    if (h && !isnan(h->temp)) g_string_append_printf(g, _("%s%.0f °C"), g->len ? " · " : "", h->temp);
    if (h && !isnan(h->rh)) g_string_append_printf(g, _("%s%.0f %% de humedad"), g->len ? " · " : "", h->rh);
    if (h && fc_dew_risk(h)) g_string_append_printf(g, "%s%s", g->len ? " · " : "", _("rocío"));
    if (h && !isnan(h->wind)) g_string_append_printf(g, _("%sviento %.0f km/h"), g->len ? " · " : "", h->wind);
    if (s) g_string_append_printf(g, _("%sseeing %.1f″"), g->len ? " · " : "", fc_seeing_arcsec(s->seeing));
    snprintf(out, n, "%s", g->str);
    g_string_free(g, TRUE);
}

void card_forecast_summary(const PlReport *r, const Forecast *f, GString *s, int mk)
{
    if (!f || (!f->nhours && !f->nseeing)) return;
    int n = 0, dew = 0;
    double cloud = 0, wmax = 0, tmin = 1e9;
    for (int i = 0; i < f->nhours; i++) {
        const FcHour *h = &f->hour[i];
        if (h->jd < r->from || h->jd > r->to) continue;
        if (h->cloud >= 0) { cloud += h->cloud; n++; }
        dew |= fc_dew_risk(h);
        if (!isnan(h->wind) && h->wind > wmax) wmax = h->wind;
        if (!isnan(h->temp) && h->temp < tmin) tmin = h->temp;
    }
    if (n) add(s, mk, _("Nubes: %.0f %% en promedio en el horario del plan\n"), cloud / n);
    if (tmin < 1e8) add(s, mk, _("Mínima %.0f °C · viento hasta %.0f km/h%s\n"), tmin, wmax, dew ? _(" · riesgo de rocío") : "");
    double sb = 1e9;
    int ts = 9;
    for (int i = 0; i < f->nseeing; i++) {
        const FcSeeing *x = &f->seeing[i];
        if (x->jd < r->from - 1.5 / 24 || x->jd > r->to + 1.5 / 24) continue;
        if (fc_seeing_arcsec(x->seeing) < sb) sb = fc_seeing_arcsec(x->seeing);
        if (x->transparency > 0 && x->transparency < ts) ts = x->transparency;
    }
    if (sb < 1e8) add(s, mk, _("Seeing (7Timer): el mejor %.1f″ · transparencia %d de 8 (1 la mejor)\n"), sb, ts);
}

void card_solar_summary(const FcSolar *sol, GString *s, int mk)
{
    if (!sol) return;
    if (sol->nregions >= 0 && sol->date[0]) {
        int spots = 0;
        for (int i = 0; i < sol->nregions; i++) spots += sol->region[i].spots > 0 ? sol->region[i].spots : 0;
        add(s, mk, _("NOAA SWPC, %s: %d regiones activas, %d manchas\n"), sol->date, sol->nregions, spots);
        for (int i = 0; i < sol->nregions; i++) {
            const FcRegion *g = &sol->region[i];
            add(s, mk, _("• AR %d en %s"), g->number, g->location);
            if (g->spots >= 0) add(s, mk, _(" · %d manchas"), g->spots);
            if (g->area >= 0) add(s, mk, _(" · área %d"), g->area);
            if (g->cls[0]) add(s, mk, " · %s", g->cls);
            g_string_append(s, "\n");
        }
    }
    if (!isnan(sol->predicted_ssn)) add(s, mk, _("Número de manchas previsto para el mes: %.0f\n"), sol->predicted_ssn);
}

/* ------------------------------------------------------------------ los objetos de las vistas */
const char *card_difficulty_name(int d) { return d < 0 ? "" : difficulty_name(d); }

void card_inst_name(const PlReport *r, int j, char *out, size_t n)
{
    const PlInst *in = &r->inst[j];
    if (in->kind == INST_EYE) snprintf(out, n, "%s", _("A simple vista"));
    else if (in->kind == INST_BINOCULARS)
        snprintf(out, n, _("%s %.0f×%.0f"), in->g->name[0] ? in->g->name : _("Binoculares"), in->mag, in->aperture);
    else snprintf(out, n, _("%s %.0f mm"), in->g->name[0] ? in->g->name : _("Telescopio"), in->aperture);
}

static void dso_name(const CatDso *o, char *out, size_t n)
{
    char lab[32];
    cat_dso_label(o, lab, sizeof lab);
    if (o->common[0]) snprintf(out, n, "%s %s", lab, o->common);
    else snprintf(out, n, "%s", lab);
}

void card_obj_name(const PlReport *r, const PlObject *o, char *out, size_t n)
{
    const PlCard *c = &r->card[o->card];
    switch (o->cat) {
    case CAT_OPEN:
    case CAT_GLOBULAR:
    case CAT_NEBULA:
    case CAT_GALAXY: dso_name(r->dso[c->index].item[o->item].o, out, n); return;
    case CAT_DOUBLE: snprintf(out, n, "%s", r->doubles.item[o->item].d->name); return;
    case CAT_COMET: snprintf(out, n, "%s", r->comets.item[o->item].s.c->name); return;
    default: break;
    }
    if (c->kind == CARD_PLANET && o->item >= PL_GRS) { snprintf(out, n, "%s", _("La Gran Mancha Roja en el centro")); return; }
    if (c->kind == CARD_PLANET && o->item >= 0) {
        const JupEvent *e = &r->planet[c->index].jev[o->item];
        snprintf(out, n, "%s %s", _(phen_moon_name(e->moon)), _(phen_jup_kind_name(e->kind)));
        return;
    }
    card_title(r, c, out, n);
}

void card_obj_sub(const PlReport *r, const PlObject *o, char *out, size_t n)
{
    const PlCard *c = &r->card[o->card];
    char a[16], b[16];
    hm(r, o->from, a, sizeof a);
    hm(r, o->to, b, sizeof b);
    switch (o->cat) {
    case CAT_OPEN:
    case CAT_GLOBULAR:
    case CAT_NEBULA:
    case CAT_GALAXY: {
        const PlDso *h = &r->dso[c->index].item[o->item];
        snprintf(out, n, _("mag %.1f · %s · %s–%s"), h->o->mag, difficulty_name(h->difficulty), a, b);
        return;
    }
    case CAT_DOUBLE: {
        const PlDoubleHit *h = &r->doubles.item[o->item];
        snprintf(out, n, _("%.1f″ · %s · %s–%s"), h->d->sep, split_name(h->split), a, b);
        return;
    }
    case CAT_COMET: snprintf(out, n, _("mag %.1f · %s–%s"), r->comets.item[o->item].s.mag, a, b); return;
    case CAT_PLANET:
        if (o->item < 0) {
            const PlPlanet *p = &r->planet[c->index];
            snprintf(out, n, _("mag %.1f · %.1f″ · %s–%s"), p->p.magnitude, p->p.diameter, a, b);
            return;
        }
        break;
    case CAT_MOON: snprintf(out, n, _("%.0f %% · %s–%s"), r->moon.phase.fraction * 100, a, b); return;
    case CAT_METEOR: snprintf(out, n, _("THZ %.0f · %s–%s"), r->showers[c->index].zhr, a, b); return;
    default: break;
    }
    if (o->to - o->from > 1.0 / 1440) snprintf(out, n, "%s–%s", a, b);
    else snprintf(out, n, "%s", a);
}

static void inst_lines(const PlReport *r, const PlObject *o, GString *s, int mk)
{
    if (!o->mask) return;
    const PlCard *c = &r->card[o->card];
    g_string_append(s, "\n");
    bold(s, _("Con qué se ve"), mk);
    g_string_append(s, "\n");
    for (int j = 0; j < r->ninst; j++) {
        if (!(o->mask & (1u << j))) continue;
        char name[96], buf[200];
        card_inst_name(r, j, name, sizeof name);
        add(s, mk, "• %s", name);
        int is_dso = o->cat == CAT_OPEN || o->cat == CAT_GLOBULAR || o->cat == CAT_NEBULA || o->cat == CAT_GALAXY;
        if (is_dso) {
            const PlDso *h = &r->dso[c->index].item[o->item];
            if (h->diff[j] >= 0) add(s, mk, " · %s", difficulty_name(h->diff[j]));
            if (h->has_icombo & (1u << j)) {
                combo_text(&h->icombo[j], buf, sizeof buf);
                add(s, mk, " · %s", buf);
                double size = isnan(h->o->maj) ? 0 : h->o->maj / 60.0;
                if (!isnan(h->icombo[j].field) && size > h->icombo[j].field)
                    add(s, mk, "%s", _(" · no entra entero en el campo"));
            }
        }
        g_string_append(s, "\n");
    }
}

void card_obj_detail(const PlReport *r, const PlObject *o, GString *s, int mk)
{
    const PlCard *c = &r->card[o->card];
    char name[200], t[16], a[16], b[16];
    card_obj_name(r, o, name, sizeof name);
    hm(r, o->best, t, sizeof t);
    hm(r, o->from, a, sizeof a);
    hm(r, o->to, b, sizeof b);
    bold(s, name, mk);
    if (o->to - o->from > 1.0 / 1440) add(s, mk, _(" · en su mejor momento de %s a %s (lo mejor a las %s)\n\n"), a, b, t);
    else add(s, mk, " · %s\n\n", t);
    switch (o->cat) {
    case CAT_OPEN:
    case CAT_GLOBULAR:
    case CAT_NEBULA:
    case CAT_GALAXY: {
        const PlDso *h = &r->dso[c->index].item[o->item];
        add(s, mk, _("%s · magnitud %.1f"), _(cat_dso_kind_name(h->o->kind)), h->o->mag);
        if (!isnan(h->o->maj)) add(s, mk, _(" · %.0f′"), h->o->maj);
        if (!isnan(h->o->maj) && !isnan(h->o->min) && h->o->min != h->o->maj) add(s, mk, " × %.0f′", h->o->min);
        add(s, mk, _("\nA las %s, %.0f° al %s · %s\n"), t, h->alt, compass(h->az), difficulty_name(h->difficulty));
        break;
    }
    case CAT_DOUBLE: {
        const PlDoubleHit *h = &r->doubles.item[o->item];
        add(s, mk, _("Magnitudes %.1f y %.1f, separadas %.1f″ en %.0f° · %s\n"), h->d->mag_a, h->d->mag_b, h->d->sep,
            h->d->pa, split_name(h->split));
        add(s, mk, _("Aumento mínimo para separarlas: unos %.0f×"), h->min_mag);
        if (h->has_combo) {
            char buf[200];
            combo_text(&h->combo, buf, sizeof buf);
            add(s, mk, " · %s", buf);
        }
        g_string_append(s, "\n");
        if (h->d->note[0]) add(s, mk, "%s\n", double_note(h->d->note));
        break;
    }
    case CAT_COMET: {
        const PlCometHit *h = &r->comets.item[o->item];
        add(s, mk, _("Magnitud %.1f · a %.2f UA del Sol y %.2f de la Tierra · elongación %.0f°%s\n"), h->s.mag, h->s.r,
            h->s.delta, h->s.elongation, comets_tail(&h->s) ? _(" · puede mostrar cola") : "");
        add(s, mk, _("A las %s, %.0f° al %s\n"), t, h->alt, compass(h->az));
        break;
    }
    default:
        if (c->kind == CARD_PLANET && o->item >= 0) {
            if (o->item >= PL_GRS)
                add(s, mk, _("La Gran Mancha Roja cruza el meridiano central de Júpiter: se ve bien unos 50 min antes y "
                             "después.\n"));
            else add(s, mk, "%s\n", _("Un fenómeno de las lunas de Júpiter: con un telescopio, desde unos 60×."));
        } else card_detail(r, c, s, mk);
    }
    inst_lines(r, o, s, mk);
}
