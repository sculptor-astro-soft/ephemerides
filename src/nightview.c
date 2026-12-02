/* Ephemerides — la noche de un plan: la franja de las horas con el cielo, la Luna, los planetas y el pronóstico; las
 * fichas de Star Planner (la Luna, los planetas, el cielo profundo, las dobles, los meteoros…) y la lista de salidas y
 * puestas; a la derecha, el plan, el pronóstico, la Luna y los planetas.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "cardtext.h"
#include "download.h"
#include "nighttext.h"
#include "../core/sastime.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { EV_COL_TIME, EV_COL_EVENT, EV_COL_OBJECT, EV_COL_ALT, EV_COL_AZ, EV_COL_INDEX, EV_NCOL };
enum { CD_COL_TIME, CD_COL_TEXT, CD_COL_INDEX, CD_NCOL };
enum { TAB_CARDS, TAB_EVENTS };

static int cards_tab(App *a) { return gtk_notebook_get_current_page(GTK_NOTEBOOK(a->night_nb)) == TAB_CARDS; }

GdkPixbuf *ep_pixbuf_of(cairo_surface_t *sf);

/* ---------- la franja de las horas ---------- */

typedef struct { double r, g, b; } Rgb;

/* día, civil, náutico, astronómico, noche; de día y en visión nocturna */
static const Rgb SKY[2][5] = {
    { { 0.56, 0.70, 0.85 }, { 0.35, 0.47, 0.66 }, { 0.20, 0.27, 0.43 }, { 0.11, 0.16, 0.28 }, { 0.04, 0.07, 0.13 } },
    { { 0.35, 0.00, 0.00 }, { 0.23, 0.00, 0.00 }, { 0.15, 0.00, 0.00 }, { 0.09, 0.00, 0.00 }, { 0.02, 0.00, 0.00 } },
};

static const Rgb PLANET_COLOR[EP_NIGHT_PLANETS] = {
    { 0.75, 0.75, 0.75 }, { 1.00, 0.95, 0.75 }, { 0.95, 0.45, 0.30 }, { 0.90, 0.75, 0.55 },
    { 0.85, 0.70, 0.33 }, { 0.55, 0.85, 0.90 }, { 0.45, 0.60, 1.00 },
};

typedef struct {
    double t0, t1;          /* el tramo dibujado (JD UTC) */
    double x0, x1, y0, y1;  /* el rectángulo del cielo; y1 es el horizonte */
} BandGeom;

static double band_x(const BandGeom *g, double jd) { return g->x0 + (jd - g->t0) / (g->t1 - g->t0) * (g->x1 - g->x0); }
static double band_y(const BandGeom *g, double alt) { return g->y1 - alt / 90.0 * (g->y1 - g->y0); }

/* El valor de una serie de muestras parejas en el instante jd. */
static double sample_at(const double *t, const double *v, int n, double jd)
{
    if (jd <= t[0]) return v[0];
    if (jd >= t[n - 1]) return v[n - 1];
    double u = (jd - t[0]) / (t[1] - t[0]);
    int i = (int)u;
    if (i >= n - 1) i = n - 2;
    double f = u - i;
    return v[i] * (1 - f) + v[i + 1] * f;
}

/* La franja: el horario del plan, con media hora de margen. */
static void band_range(const EpNightPlan *p, double *t0, double *t1)
{
    double a = p->win_from - 0.5 / 24, b = p->win_to + 0.5 / 24;
    *t0 = a < p->n.from ? p->n.from : a;
    *t1 = b > p->n.to ? p->n.to : b;
}

static void curve(cairo_t *cr, const BandGeom *g, const double *t, const double *alt, int n)
{
    int pen = 0;
    for (int i = 0; i < n; i++) {
        if (t[i] < g->t0 - 0.01 || t[i] > g->t1 + 0.01) { pen = 0; continue; }
        double y = band_y(g, alt[i] < 0 ? 0 : alt[i]), x = band_x(g, t[i]);
        if (alt[i] < 0) {
            /* hasta el horizonte, interpolando el cruce */
            if (pen && i > 0 && alt[i - 1] >= 0) {
                double f = alt[i - 1] / (alt[i - 1] - alt[i]);
                cairo_line_to(cr, band_x(g, t[i - 1] + f * (t[i] - t[i - 1])), g->y1);
            }
            pen = 0;
            continue;
        }
        if (!pen) {
            if (i > 0 && alt[i - 1] < 0) {
                double f = alt[i - 1] / (alt[i - 1] - alt[i]);
                cairo_move_to(cr, band_x(g, t[i - 1] + f * (t[i] - t[i - 1])), g->y1);
                cairo_line_to(cr, x, y);
            } else cairo_move_to(cr, x, y);
            pen = 1;
        } else cairo_line_to(cr, x, y);
    }
}

static void text_at(cairo_t *cr, const char *s, double x, double y, double size, int center)
{
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    cairo_move_to(cr, center ? x - e.width / 2 - e.x_bearing : x, y);
    cairo_show_text(cr, s);
}

/* El cielo coloreado por la altura del Sol, la cuadrícula de horas locales y la Luna. Lo usan la vista y las fichas. */
static void draw_sky(cairo_t *cr, const BandGeom *g, const double *t, const double *sun, int n, int night)
{
    for (double x = g->x0; x < g->x1; x += 1) {
        double jd = g->t0 + (x - g->x0) / (g->x1 - g->x0) * (g->t1 - g->t0);
        Rgb c = SKY[night][ep_sky_of(sample_at(t, sun, n, jd))];
        cairo_set_source_rgb(cr, c.r, c.g, c.b);
        cairo_rectangle(cr, x, g->y0, 1.2, g->y1 - g->y0);
        cairo_fill(cr);
    }
}


static void draw_band(App *a, cairo_t *cr, int W, int H)
{
    const EpNightPlan *p = &a->plan;
    int night = a->st.night;
    BandGeom g;
    band_range(p, &g.t0, &g.t1);
    g.x0 = 34; g.x1 = W - 10; g.y0 = 14; g.y1 = H - 26;
    cairo_set_source_rgb(cr, night ? 0 : 0.04, night ? 0 : 0.05, night ? 0 : 0.08);
    cairo_paint(cr);
    draw_sky(cr, &g, p->t, p->sun_alt, EP_NIGHT_SAMPLES, night);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    Rgb ink = night ? (Rgb){ 0.85, 0.15, 0.15 } : (Rgb){ 0.82, 0.86, 0.92 };
    /* alturas: 30° y 60° */
    cairo_set_line_width(cr, 1);
    for (int h = 30; h <= 60; h += 30) {
        double y = floor(band_y(&g, h)) + 0.5;
        cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.18);
        cairo_move_to(cr, g.x0, y);
        cairo_line_to(cr, g.x1, y);
        cairo_stroke(cr);
        cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.8);
        char s[8];
        snprintf(s, sizeof s, "%d°", h);
        text_at(cr, s, 4, y + 4, 10, 0);
    }
    /* horas locales */
    double off = ep_site_offset(&p->site, p->n.from) / 24.0;
    double first = ceil((g.t0 + off) * 24 - 1e-9) / 24 - off;
    for (double jd = first; jd <= g.t1 + 1e-9; jd += 1.0 / 24) {
        double x = floor(band_x(&g, jd)) + 0.5;
        cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.15);
        cairo_move_to(cr, x, g.y0);
        cairo_line_to(cr, x, g.y1);
        cairo_stroke(cr);
        char s[16];
        int hour = (int)lround(fmod((jd + off) * 24 + 12, 24) + 24) % 24;
        snprintf(s, sizeof s, "%d", hour);
        cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.85);
        text_at(cr, s, x, H - 10, 10, 1);
    }
    /* el horizonte */
    cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.6);
    cairo_move_to(cr, g.x0, g.y1 + 0.5);
    cairo_line_to(cr, g.x1, g.y1 + 0.5);
    cairo_stroke(cr);
    /* los planetas: líneas finas, con el nombre en lo más alto de la noche */
    for (int k = 0; k < EP_NIGHT_PLANETS; k++) {
        Rgb c = night ? (Rgb){ 0.75, 0.1, 0.1 } : PLANET_COLOR[k];
        cairo_set_source_rgb(cr, c.r, c.g, c.b);
        cairo_set_line_width(cr, 1.3);
        curve(cr, &g, p->t, p->planet_alt[k], EP_NIGHT_SAMPLES);
        cairo_stroke(cr);
        const EpNightPlanet *np = &p->planets[k];
        if (!isnan(np->best) && np->best_alt > 4 && np->best >= g.t0 && np->best <= g.t1) {
            double x = band_x(&g, np->best), y = band_y(&g, np->best_alt);
            cairo_arc(cr, x, y, 2.5, 0, 2 * M_PI);
            cairo_fill(cr);
            text_at(cr, _(ep_body_name(np->body)), x + 5, y - 4, 10, 0);
        }
    }
    /* la Luna: más gruesa, con su fase */
    Rgb mc = night ? (Rgb){ 1.0, 0.25, 0.25 } : (Rgb){ 0.96, 0.92, 0.80 };
    cairo_set_source_rgb(cr, mc.r, mc.g, mc.b);
    cairo_set_line_width(cr, 2.6);
    curve(cr, &g, p->t, p->moon_alt, EP_NIGHT_SAMPLES);
    cairo_stroke(cr);
    {
        int imax = -1;
        for (int i = 0; i < EP_NIGHT_SAMPLES; i++)
            if (p->t[i] >= g.t0 && p->t[i] <= g.t1 && p->moon_alt[i] > 3 && (imax < 0 || p->moon_alt[i] > p->moon_alt[imax]))
                imax = i;
        if (imax >= 0) {
            char s[64];
            snprintf(s, sizeof s, _("Luna %d %%"), (int)lround(p->phase.fraction * 100));
            double x = band_x(&g, p->t[imax]), y = band_y(&g, p->moon_alt[imax]);
            text_at(cr, s, x, y - 7, 11, 1);
        }
    }
    /* el pronóstico: una tira arriba con la nubosidad de cada hora (más blanca, más nubes) y una gota con rocío */
    if (a->has_fc && a->fc.nhours) {
        for (int i = 0; i < a->fc.nhours; i++) {
            const FcHour *h = &a->fc.hour[i];
            double xa = band_x(&g, h->jd - 0.5 / 24), xb = band_x(&g, h->jd + 0.5 / 24);
            if (xb < g.x0 || xa > g.x1 || h->cloud < 0) continue;
            if (xa < g.x0) xa = g.x0;
            if (xb > g.x1) xb = g.x1;
            cairo_set_source_rgba(cr, 0.85, 0.87, 0.90, 0.15 + 0.8 * h->cloud / 100.0);
            cairo_rectangle(cr, xa, g.y0, xb - xa, 9);
            cairo_fill(cr);
            if (fc_dew_risk(h)) {
                cairo_set_source_rgb(cr, 0.45, 0.75, 1.0);
                cairo_arc(cr, (xa + xb) / 2, g.y0 + 14, 2.2, 0, 2 * M_PI);
                cairo_fill(cr);
            }
        }
    }
    /* las fichas: marcas sobre el horizonte */
    for (int i = 0; i < a->rep->ncards; i++) {
        const PlCard *c = &a->rep->card[i];
        if (c->jd < g.t0 || c->jd > g.t1) continue;
        double x = floor(band_x(&g, c->jd)) + 0.5;
        int sel = i == a->sel_card && cards_tab(a);
        cairo_set_source_rgba(cr, 0.98, 0.80, 0.35, sel ? 1.0 : 0.75);
        cairo_move_to(cr, x, g.y1 - (sel ? 9 : 6));
        cairo_line_to(cr, x - (sel ? 5 : 3.5), g.y1);
        cairo_line_to(cr, x + (sel ? 5 : 3.5), g.y1);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
    /* el evento o la ficha elegidos, y el puntero */
    double chosen = NAN;
    if (cards_tab(a)) {
        if (a->sel_card >= 0 && a->sel_card < a->rep->ncards) chosen = a->rep->card[a->sel_card].jd;
    } else if (a->selected >= 0 && a->selected < p->nev) chosen = p->ev[a->selected].jd;
    double marks[2] = { chosen, a->pointer_jd };
    for (int m = 0; m < 2; m++) {
        if (isnan(marks[m]) || marks[m] < g.t0 || marks[m] > g.t1) continue;
        double x = floor(band_x(&g, marks[m])) + 0.5;
        if (m == 0) cairo_set_source_rgb(cr, night ? 1.0 : 0.95, night ? 0.2 : 0.5, night ? 0.2 : 0.1);
        else cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.7);
        cairo_set_line_width(cr, m == 0 ? 1.6 : 1);
        cairo_move_to(cr, x, g.y0);
        cairo_line_to(cr, x, g.y1);
        cairo_stroke(cr);
        char s[16];
        ep_fmt_local(marks[m], &p->site, s, sizeof s);
        text_at(cr, s, x, g.y0 - 3, 10, 1);
    }
}

static gboolean on_band_expose(GtkWidget *w, GdkEventExpose *e, App *a)
{
    (void)e;
    cairo_t *cr = gdk_cairo_create(w->window);
    draw_band(a, cr, w->allocation.width, w->allocation.height);
    cairo_destroy(cr);
    return TRUE;
}

static double band_jd_at(App *a, double x)
{
    double t0, t1;
    band_range(&a->plan, &t0, &t1);
    int W = a->band->allocation.width;
    double x0 = 34, x1 = W - 10;
    if (x < x0 || x > x1) return NAN;
    return t0 + (x - x0) / (x1 - x0) * (t1 - t0);
}

static void pointer_info(App *a)
{
    const EpNightPlan *p = &a->plan;
    if (isnan(a->pointer_jd)) return;
    char t[16];
    ep_fmt_local(a->pointer_jd, &p->site, t, sizeof t);
    double sun = sample_at(p->t, p->sun_alt, EP_NIGHT_SAMPLES, a->pointer_jd);
    double moon = sample_at(p->t, p->moon_alt, EP_NIGHT_SAMPLES, a->pointer_jd);
    static const char *SKYNAME[] = { N_("de día"), N_("crepúsculo civil"), N_("crepúsculo náutico"),
                                     N_("crepúsculo astronómico"), N_("noche cerrada") };
    GString *s = g_string_new(NULL);
    g_string_append_printf(s, _("%s · Sol a %.1f° (%s) · Luna a %.0f°"), t, sun, _(SKYNAME[ep_sky_of(sun)]), moon);
    for (int k = 0; k < EP_NIGHT_PLANETS; k++) {
        double alt = sample_at(p->t, p->planet_alt[k], EP_NIGHT_SAMPLES, a->pointer_jd);
        if (alt > 0) g_string_append_printf(s, " · %s %.0f°", _(ep_body_name(EP_MERCURY + k)), alt);
    }
    if (a->has_fc) {
        char fl[256];
        card_forecast_line(&a->fc, a->pointer_jd, fl, sizeof fl);
        if (fl[0]) g_string_append_printf(s, " · %s", fl);
    }
    gtk_label_set_text(GTK_LABEL(a->info_label), s->str);
    g_string_free(s, TRUE);
}

static gboolean on_band_motion(GtkWidget *w, GdkEventMotion *e, App *a)
{
    (void)w;
    a->pointer_jd = band_jd_at(a, e->x);
    pointer_info(a);
    gtk_widget_queue_draw(a->band);
    return TRUE;
}

static gboolean on_band_leave(GtkWidget *w, GdkEventCrossing *e, App *a)
{
    (void)w; (void)e;
    a->pointer_jd = NAN;
    gtk_widget_queue_draw(a->band);
    return FALSE;
}

/* Un clic en la franja elige el evento más cercano en el tiempo. */
static gboolean on_band_press(GtkWidget *w, GdkEventButton *e, App *a)
{
    gtk_widget_grab_focus(w);
    double jd = band_jd_at(a, e->x);
    if (isnan(jd)) return TRUE;
    if (cards_tab(a)) {
        if (!a->rep->ncards) return TRUE;
        int best = 0;
        for (int i = 1; i < a->rep->ncards; i++)
            if (fabs(a->rep->card[i].jd - jd) < fabs(a->rep->card[best].jd - jd)) best = i;
        GtkTreePath *path = gtk_tree_path_new_from_indices(best, -1);
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(a->cards_view), path, NULL, FALSE);
        gtk_tree_path_free(path);
        return TRUE;
    }
    if (!a->plan.nev) return TRUE;
    int best = 0;
    for (int i = 1; i < a->plan.nev; i++)
        if (fabs(a->plan.ev[i].jd - jd) < fabs(a->plan.ev[best].jd - jd)) best = i;
    GtkTreePath *path = gtk_tree_path_new_from_indices(best, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(a->events_view), path, NULL, FALSE);
    gtk_tree_path_free(path);
    return TRUE;
}

/* ---------- la noche ---------- */

static void event_info(App *a)
{
    const EpNightPlan *p = &a->plan;
    if (a->selected < 0 || a->selected >= p->nev) { gtk_label_set_text(GTK_LABEL(a->info_label), ""); return; }
    const EpEvent *e = &p->ev[a->selected];
    char t[16], line[640];
    ep_fmt_local(e->jd, &p->site, t, sizeof t);
    GString *s = g_string_new(NULL);
    g_string_append_printf(s, "%s · %s", t, _(ep_event_name(e->kind)));
    if (e->kind >= EV_RISE) g_string_append_printf(s, " · %s", _(ep_body_name(e->body)));
    double az = ep_az_round(e->az, 1);
    g_string_append_printf(s, _(" · altura %.1f°, acimut %.1f° (%s)"), e->alt, az, ep_compass(az, ep_spanish_compass()));
    if (e->body >= EP_MERCURY) {
        const EpNightPlanet *np = &p->planets[e->body - EP_MERCURY];
        ep_planet_summary(p, np, line, sizeof line);
        g_string_append_printf(s, " — %s", line);
    } else if (e->body == EP_MOON) {
        ep_moon_summary(p, line, sizeof line);
        g_string_append_printf(s, " — %s", line);
    }
    gtk_label_set_text(GTK_LABEL(a->info_label), s->str);
    g_string_free(s, TRUE);
}

static void on_event_row(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    GtkTreeModel *m;
    if (a->filling) return;
    if (gtk_tree_selection_get_selected(sel, &m, &it)) gtk_tree_model_get(m, &it, EV_COL_INDEX, &a->selected, -1);
    else a->selected = -1;
    event_info(a);
    gtk_widget_queue_draw(a->band);
}

/* El plan: la noche, el lugar, el equipo y el cielo. */
static void plan_side(App *a)
{
    const EpNightPlan *p = &a->plan;
    const EpPlan *pl = &a->plans[a->cur_plan];
    char day[48], tz[24], site[96], f[16], t[16];
    ep_fmt_day(p->n.from, &p->site, day, sizeof day);
    ep_fmt_utc_offset(ep_site_offset(&p->site, p->n.from), tz, sizeof tz);
    ep_fmt_site(&p->site, site, sizeof site);
    ep_fmt_local(p->win_from, &p->site, f, sizeof f);
    ep_fmt_local(p->win_to, &p->site, t, sizeof t);
    GString *s = g_string_new(NULL);
    char *m = g_markup_printf_escaped(_("<b>%s</b>\n%s (%s) · %s – %s\n%s · %s\nhora local %s"),
                                      pl->name[0] ? pl->name : _("Noche de observación"), day, pl->date, f, t,
                                      pl->place[0] ? pl->place : _("sin nombre"), site, tz);
    g_string_append(s, m);
    g_free(m);
    if (pl->organizer[0]) {
        m = g_markup_printf_escaped(_("\nOrganiza: %s"), pl->organizer);
        g_string_append(s, m);
        g_free(m);
    }
    /* el equipo */
    const SasGear *ins = plan_instrument(pl);
    GString *acc = g_string_new(NULL);
    for (int i = 0; i < pl->ngear; i++)
        if (&pl->gear[i] != ins && (!strcmp(pl->gear[i].kind, "eyepiece") || !strcmp(pl->gear[i].kind, "barlow")))
            g_string_append_printf(acc, "%s%s", acc->len ? ", " : "", pl->gear[i].name);
    if (!ins) m = g_markup_printf_escaped(_("\n<b>A simple vista</b>"));
    else if (!strcmp(ins->kind, "binoculars"))
        m = g_markup_printf_escaped(_("\n<b>%s</b> · binoculares %.0f×%.0f"), ins->name, ins->magnification, ins->aperture);
    else
        m = g_markup_printf_escaped(_("\n<b>%s</b> · %.0f/%.0f mm (f/%.1f) · Dawes %.2f″"), ins->name, ins->aperture,
                                    ins->focal, ins->focal / ins->aperture, 116.0 / ins->aperture);
    g_string_append(s, m);
    g_free(m);
    if (acc->len) {
        m = g_markup_printf_escaped("\n%s", acc->str);
        g_string_append(s, m);
        g_free(m);
    }
    g_string_free(acc, TRUE);
    /* el cielo */
    char sk[96];
    if (pl->bortle) snprintf(sk, sizeof sk, _("%s (Bortle %d)"), _(plan_sky_name(pl->sky)), pl->bortle);
    else snprintf(sk, sizeof sk, "%s", _(plan_sky_name(pl->sky)));
    m = g_markup_printf_escaped(_("\nCielo %s · a ojo hasta mag %.1f"), sk, plan_nelm(pl));
    g_string_append(s, m);
    g_free(m);
    if (!isnan(pl->seeing)) g_string_append_printf(s, _(" · seeing %.1f″"), pl->seeing);
    if (pl->notes[0]) {
        m = g_markup_printf_escaped("\n<i>%s</i>", pl->notes);
        g_string_append(s, m);
        g_free(m);
    }
    gtk_label_set_markup(GTK_LABEL(a->plan_label), s->str);
    g_string_free(s, TRUE);
}

void nightview_side(App *a)
{
    const EpNightPlan *p = &a->plan;
    char line[640];
    char *m;
    if (a->cur_plan < 0) return;
    plan_side(a);

    ep_moon_summary(p, line, sizeof line);
    char rise[16], set[16];
    ep_fmt_local(p->n.moonrise, &p->site, rise, sizeof rise);
    ep_fmt_local(p->n.moonset, &p->site, set, sizeof set);
    m = g_markup_printf_escaped(_("%s.\nSale %s · se pone %s"), line, rise, set);
    gtk_label_set_markup(GTK_LABEL(a->moon_label), m);
    g_free(m);

    GString *s = g_string_new(NULL);
    for (int k = 0; k < EP_NIGHT_PLANETS; k++) {
        const EpNightPlanet *np = &p->planets[k];
        ep_planet_summary(p, np, line, sizeof line);
        char *e = g_markup_printf_escaped("<b>%s</b> %s", _(ep_body_name(np->body)), line);
        g_string_append(s, e);
        g_free(e);
        ep_planet_detail(np, line, sizeof line);
        if (line[0]) {
            e = g_markup_printf_escaped("\n<small>%s</small>", line);
            g_string_append(s, e);
            g_free(e);
        }
        if (k + 1 < EP_NIGHT_PLANETS) g_string_append(s, "\n");
    }
    gtk_label_set_markup(GTK_LABEL(a->planets_label), s->str);
    g_string_free(s, TRUE);
}

static void refresh_events(App *a)
{
    const EpNightPlan *p = &a->plan;
    a->filling++;
    gtk_list_store_clear(a->events);
    int es = ep_spanish_compass();
    for (int i = 0; i < p->nev; i++) {
        const EpEvent *e = &p->ev[i];
        char t[16], alt[16], az[24];
        ep_fmt_local(e->jd, &p->site, t, sizeof t);
        snprintf(alt, sizeof alt, "%.1f°", e->alt);
        double z = ep_az_round(e->az, 0);
        snprintf(az, sizeof az, "%.0f° %s", z, ep_compass(z, es));
        GtkTreeIter it;
        gtk_list_store_append(a->events, &it);
        gtk_list_store_set(a->events, &it, EV_COL_TIME, t, EV_COL_EVENT, _(ep_event_name(e->kind)),
                           EV_COL_OBJECT, ep_event_object(e), EV_COL_ALT, alt, EV_COL_AZ, az, EV_COL_INDEX, i, -1);
    }
    a->filling--;
    a->selected = -1;
    gtk_label_set_text(GTK_LABEL(a->info_label), "");
}

/* ---------- las fichas ---------- */

/* Un GtkTextView con lo poco de Pango que usan las fichas: <b>, <i> y las entidades de escape. */
static void text_set_markup(GtkWidget *tv, const char *m)
{
    GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    gtk_text_buffer_set_text(b, "", -1);
    GtkTextIter end;
    int bold = 0, ital = 0;
    GString *run = g_string_new(NULL);
#define FLUSH()                                                                                                  \
    do {                                                                                                         \
        if (run->len) {                                                                                          \
            gtk_text_buffer_get_end_iter(b, &end);                                                               \
            gtk_text_buffer_insert_with_tags_by_name(b, &end, run->str, run->len, bold ? "b" : NULL,             \
                                                     ital ? "i" : NULL, NULL);                                   \
            g_string_truncate(run, 0);                                                                           \
        }                                                                                                        \
    } while (0)
    for (const char *p = m; *p;) {
        if (*p == '<') {
            FLUSH();
            if (!strncmp(p, "<b>", 3)) bold = 1;
            else if (!strncmp(p, "</b>", 4)) bold = 0;
            else if (!strncmp(p, "<i>", 3)) ital = 1;
            else if (!strncmp(p, "</i>", 4)) ital = 0;
            const char *q = strchr(p, '>');
            p = q ? q + 1 : p + 1;
        } else if (*p == '&') {
            static const struct { const char *e, *c; } E[] = { { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" },
                                                               { "&quot;", "\"" }, { "&apos;", "'" }, { "&#39;", "'" } };
            size_t k;
            for (k = 0; k < G_N_ELEMENTS(E); k++)
                if (!strncmp(p, E[k].e, strlen(E[k].e))) break;
            if (k < G_N_ELEMENTS(E)) { g_string_append(run, E[k].c); p += strlen(E[k].e); }
            else g_string_append_c(run, *p++);
        } else g_string_append_c(run, *p++);
    }
    FLUSH();
#undef FLUSH
    g_string_free(run, TRUE);
}

static void card_info(App *a)
{
    const PlReport *r = a->rep;
    if (a->sel_card < 0 || a->sel_card >= r->ncards) {
        text_set_markup(a->card_text, _("Elegí una ficha para ver el detalle. Las marcas amarillas sobre el horizonte de "
                                        "la franja son las fichas; un clic en la franja elige la más cercana."));
        return;
    }
    const PlCard *c = &r->card[a->sel_card];
    char title[256], t[16];
    card_title(r, c, title, sizeof title);
    ep_fmt_local(c->jd, &r->site, t, sizeof t);
    GString *s = g_string_new(NULL);
    char *h = g_markup_printf_escaped("<b>%s</b> · %s\n\n", title, t);
    g_string_append(s, h);
    g_free(h);
    card_detail(r, c, s, 1);
    if (c->kind == CARD_SUN && a->has_sol) {
        g_string_append(s, "\n");
        card_solar_summary(&a->sol, s, 1);
    }
    char fl[256];
    card_forecast_line(a->has_fc ? &a->fc : NULL, c->jd, fl, sizeof fl);
    if (fl[0]) {
        h = g_markup_printf_escaped(_("\n<i>Pronóstico a esa hora: %s</i>\n"), fl);
        g_string_append(s, h);
        g_free(h);
    }
    text_set_markup(a->card_text, s->str);
    g_string_free(s, TRUE);
    char sum[512];
    card_summary(r, c, sum, sizeof sum);
    char *line = g_strdup_printf("%s · %s — %s", t, title, sum);
    gtk_label_set_text(GTK_LABEL(a->info_label), line);
    g_free(line);
}

static void on_card_row(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    GtkTreeModel *m;
    if (a->filling) return;
    if (gtk_tree_selection_get_selected(sel, &m, &it)) gtk_tree_model_get(m, &it, CD_COL_INDEX, &a->sel_card, -1);
    else a->sel_card = -1;
    card_info(a);
    gtk_widget_queue_draw(a->band);
}

static void refresh_cards(App *a)
{
    const PlReport *r = a->rep;
    a->filling++;
    gtk_list_store_clear(a->cards);
    for (int i = 0; i < r->ncards; i++) {
        const PlCard *c = &r->card[i];
        char t[16], title[256], sum[512];
        ep_fmt_local(c->jd, &r->site, t, sizeof t);
        card_title(r, c, title, sizeof title);
        card_summary(r, c, sum, sizeof sum);
        char *m = g_markup_printf_escaped("<b>%s</b>\n<small>%s</small>", title, sum);
        GtkTreeIter it;
        gtk_list_store_append(a->cards, &it);
        gtk_list_store_set(a->cards, &it, CD_COL_TIME, t, CD_COL_TEXT, m, CD_COL_INDEX, i, -1);
        g_free(m);
    }
    a->filling--;
    a->sel_card = -1;
    card_info(a);
}

/* ---------- el pronóstico ---------- */

typedef struct { App *a; unsigned serial; int kind; } FcJob;   /* kind: 0 Open-Meteo, 1 7Timer, 2 regiones, 3 ciclo */

static char *fc_file(const EpPlan *pl, const char *what)
{
    char *name = g_strdup_printf("%s-%s.json", pl->id[0] ? pl->id : "plan", what);
    char *p = dl_cache_path(name);
    g_free(name);
    return p;
}

static void forecast_side(App *a)
{
    if (a->cur_plan < 0) return;
    double now = sas_jd_now();
    GString *s = g_string_new(NULL);
    if (!fc_in_range(a->rep->from, a->rep->to, now))
        g_string_append(s, a->rep->to < now ? _("La noche ya pasó: no hay pronóstico.")
                                             : _("Hay pronóstico hasta 15 días antes; para el seeing, 3 días."));
    else if (a->has_fc && (a->fc.nhours || a->fc.nseeing)) {
        card_forecast_summary(a->rep, &a->fc, s, 1);
        if (!fc_seeing_in_range(a->rep->from, now))
            g_string_append(s, _("El seeing de 7Timer llega 3 días antes.\n"));
        g_string_append(s, _("<small>Open-Meteo y 7Timer. Arriba de la franja, las nubes de cada hora; los puntos "
                             "celestes, riesgo de rocío.</small>"));
    } else if (a->fc_pending) g_string_append(s, _("Pidiendo el pronóstico…"));
    else g_string_append(s, _("Sin pronóstico: no hay red, o curl y wget faltan."));
    gtk_label_set_markup(GTK_LABEL(a->fc_label), s->str);
    g_string_free(s, TRUE);
}

static void fc_reparse(App *a)
{
    const EpPlan *pl = &a->plans[a->cur_plan];
    char *om = fc_file(pl, "openmeteo"), *st = fc_file(pl, "7timer"), *rg = fc_file(pl, "noaa-regions"),
         *cy = fc_file(pl, "noaa-cycle");
    memset(&a->fc, 0, sizeof a->fc);
    int n1 = g_file_test(om, G_FILE_TEST_EXISTS) ? fc_parse_openmeteo(om, a->rep->from, a->rep->to, &a->fc) : -1;
    int n2 = g_file_test(st, G_FILE_TEST_EXISTS) ? fc_parse_seventimer(st, a->rep->from, a->rep->to, &a->fc) : -1;
    a->has_fc = n1 > 0 || n2 > 0;
    memset(&a->sol, 0, sizeof a->sol);
    a->sol.predicted_ssn = NAN;
    a->sol.nregions = -1;
    int n3 = pl->solar && g_file_test(rg, G_FILE_TEST_EXISTS) ? fc_parse_regions(rg, &a->sol) : -1;
    char month[8];   /* el mes del plan: "2026-12" */
    snprintf(month, sizeof month, "%.7s", pl->date);
    if (pl->solar && g_file_test(cy, G_FILE_TEST_EXISTS)) fc_parse_predicted(cy, month, &a->sol);
    a->has_sol = n3 >= 0 || !isnan(a->sol.predicted_ssn);
    g_free(om); g_free(st); g_free(rg); g_free(cy);
}

static void on_fc_done(const char *dest, int ok, gpointer p)
{
    FcJob *j = p;
    App *a = j->a;
    (void)dest; (void)ok;
    if (j->serial == a->fc_serial && a->cur_plan >= 0) {
        if (a->fc_pending > 0) a->fc_pending--;
        fc_reparse(a);
        forecast_side(a);
        card_info(a);
        gtk_widget_queue_draw(a->band);
    }
    g_free(j);
}

static void fc_request(App *a, const char *url, const char *dest, int kind)
{
    FcJob *j = g_new0(FcJob, 1);
    j->a = a;
    j->serial = a->fc_serial;
    j->kind = kind;
    if (dl_url_async(url, dest, on_fc_done, j)) a->fc_pending++;
    else g_free(j);
}

void nightview_forecast(App *a, int force)
{
    if (a->cur_plan < 0) return;
    const EpPlan *pl = &a->plans[a->cur_plan];
    a->fc_serial++;
    a->fc_pending = 0;
    fc_reparse(a);
    double now = sas_jd_now();
    if (fc_in_range(a->rep->from, a->rep->to, now)) {
        char url[600];
        char *om = fc_file(pl, "openmeteo"), *st = fc_file(pl, "7timer");
        /* los días locales de la noche */
        char d0[16], d1[16];
        int y, mo, d, h, mi;
        double sec;
        double off = ep_site_offset(&a->rep->site, a->rep->from) / 24;
        sas_cal(a->rep->from + off, &y, &mo, &d, &h, &mi, &sec);
        snprintf(d0, sizeof d0, "%04d-%02d-%02d", y, mo, d);
        sas_cal(a->rep->to + off, &y, &mo, &d, &h, &mi, &sec);
        snprintf(d1, sizeof d1, "%04d-%02d-%02d", y, mo, d);
        if (force || !dl_fresh(om, 3600)) {
            fc_openmeteo_url(pl->lat, pl->lon, d0, d1, url, sizeof url);
            fc_request(a, url, om, 0);
        }
        if (fc_seeing_in_range(a->rep->from, now) && (force || !dl_fresh(st, 3600))) {
            fc_seventimer_url(pl->lat, pl->lon, url, sizeof url);
            fc_request(a, url, st, 1);
        }
        g_free(om);
        g_free(st);
    }
    if (pl->solar && a->rep->to >= now - 1) {
        char *rg = fc_file(pl, "noaa-regions"), *cy = fc_file(pl, "noaa-cycle");
        if (force || !dl_fresh(rg, 6 * 3600)) fc_request(a, FC_NOAA_REGIONS, rg, 2);
        if (force || !dl_fresh(cy, 7 * 86400)) fc_request(a, FC_NOAA_CYCLE, cy, 3);
        g_free(rg);
        g_free(cy);
    }
    forecast_side(a);
    if (force && !a->fc_pending) app_status(a, "%s", _("No se pudo pedir el pronóstico: hacen falta curl o wget."));
}

/* ---------- la miniatura ---------- */

GdkPixbuf *ep_pixbuf_of(cairo_surface_t *sf)
{
    int w = cairo_image_surface_get_width(sf), h = cairo_image_surface_get_height(sf);
    GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, w, h);
    const unsigned char *src = cairo_image_surface_get_data(sf);
    int ss = cairo_image_surface_get_stride(sf), ds = gdk_pixbuf_get_rowstride(pb);
    unsigned char *dst = gdk_pixbuf_get_pixels(pb);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            guint32 v = *(const guint32 *)(src + y * ss + 4 * x);
            dst[y * ds + 3 * x] = (v >> 16) & 255;
            dst[y * ds + 3 * x + 1] = (v >> 8) & 255;
            dst[y * ds + 3 * x + 2] = v & 255;
        }
    return pb;
}

#define THUMB_W 96
#define THUMB_H 32
#define THUMB_N 41     /* a lo largo del horario del plan */

/* La miniatura de un plan: el cielo por la altura del Sol y la Luna en su horario, sin los planetas (que costarían
 * más), y la fase en la esquina. */
GdkPixbuf *nightview_thumb(App *a, const EpPlan *pl)
{
    EpSite site;
    plan_site(pl, &site);
    double from, to;
    plan_window(pl, &from, &to);
    double t[THUMB_N], sun[THUMB_N], moon[THUMB_N];
    for (int i = 0; i < THUMB_N; i++) {
        t[i] = from + (to - from) * i / (THUMB_N - 1);
        sun[i] = ep_altitude(EP_SUN, t[i], &site);
        moon[i] = ep_altitude(EP_MOON, t[i], &site);
    }
    EpMoonPhase ph;
    ep_moon_phase((from + to) / 2, &ph);
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, THUMB_W, THUMB_H);
    cairo_t *cr = cairo_create(sf);
    BandGeom g = { from, to, 0, THUMB_W, 1, THUMB_H - 1 };
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    draw_sky(cr, &g, t, sun, THUMB_N, a->st.night);
    Rgb mc = a->st.night ? (Rgb){ 1.0, 0.25, 0.25 } : (Rgb){ 0.96, 0.92, 0.80 };
    cairo_set_source_rgb(cr, mc.r, mc.g, mc.b);
    cairo_set_line_width(cr, 1.4);
    curve(cr, &g, t, moon, THUMB_N);
    cairo_stroke(cr);
    /* la fase, en la esquina */
    double r = 5, cx = THUMB_W - 8, cy = 8;
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.15, 0.17, 0.22);
    cairo_fill(cr);
    cairo_save(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, mc.r, mc.g, mc.b);
    /* la parte iluminada: un semidisco y una semielipse */
    double k = 2 * ph.fraction - 1;   /* −1 nueva, +1 llena */
    int lit_left = ph.waxing ? a->st.south_up : !a->st.south_up;
    cairo_new_path(cr);
    if (lit_left) cairo_arc_negative(cr, cx, cy, r, -M_PI / 2, M_PI / 2);
    else cairo_arc(cr, cx, cy, r, -M_PI / 2, M_PI / 2);
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, fabs(k) < 1e-3 ? 1e-3 : fabs(k), 1);
    if ((k > 0) == lit_left) cairo_arc_negative(cr, 0, 0, r, M_PI / 2, -M_PI / 2);
    else cairo_arc(cr, 0, 0, r, M_PI / 2, -M_PI / 2);
    cairo_restore(cr);
    cairo_fill(cr);
    cairo_restore(cr);
    cairo_destroy(cr);
    cairo_surface_flush(sf);
    GdkPixbuf *pb = ep_pixbuf_of(sf);
    cairo_surface_destroy(sf);
    return pb;
}


/* ---------- armar y abrir ---------- */

static gboolean on_band_key(GtkWidget *w, GdkEventKey *e, App *a)
{
    (void)w;
    return nightview_key(a, e);
}

static void add_text_column(GtkWidget *tv, const char *title, int col, double xalign)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", xalign, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv), c);
}

static void on_tab_switch(GtkNotebook *nb, gpointer page, guint n, App *a)
{
    (void)nb; (void)page; (void)n;
    gtk_widget_queue_draw(a->band);
}

GtkWidget *nightview_build(App *a)
{
    GtkWidget *vp = gtk_vpaned_new();
    a->band = gtk_drawing_area_new();
    gtk_widget_set_size_request(a->band, -1, 200);
    gtk_widget_set_can_focus(a->band, TRUE);
    gtk_widget_add_events(a->band, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK |
                                   GDK_KEY_PRESS_MASK);
    g_signal_connect(a->band, "expose-event", G_CALLBACK(on_band_expose), a);
    g_signal_connect(a->band, "motion-notify-event", G_CALLBACK(on_band_motion), a);
    g_signal_connect(a->band, "leave-notify-event", G_CALLBACK(on_band_leave), a);
    g_signal_connect(a->band, "button-press-event", G_CALLBACK(on_band_press), a);
    g_signal_connect(a->band, "key-press-event", G_CALLBACK(on_band_key), a);
    gtk_paned_pack1(GTK_PANED(vp), a->band, TRUE, FALSE);

    a->night_nb = gtk_notebook_new();
    /* las fichas: la lista y, abajo, el detalle */
    GtkWidget *cp = gtk_vpaned_new();
    a->cards = gtk_list_store_new(CD_NCOL, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    a->cards_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->cards));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(a->cards_view), TRUE);
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->cards_view), FALSE);
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "yalign", 0.0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->cards_view),
                                gtk_tree_view_column_new_with_attributes(_("Hora"), r, "text", CD_COL_TIME, NULL));
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(_("Ficha"), r, "markup", CD_COL_TEXT, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->cards_view), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)), "changed", G_CALLBACK(on_card_row), a);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), a->cards_view);
    gtk_paned_pack1(GTK_PANED(cp), sc, TRUE, FALSE);
    a->card_text = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(a->card_text), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(a->card_text), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(a->card_text), GTK_WRAP_WORD);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(a->card_text), 6);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(a->card_text), 6);
    GtkTextBuffer *tb = gtk_text_view_get_buffer(GTK_TEXT_VIEW(a->card_text));
    gtk_text_buffer_create_tag(tb, "b", "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_text_buffer_create_tag(tb, "i", "style", PANGO_STYLE_ITALIC, NULL);
    sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), a->card_text);
    gtk_paned_pack2(GTK_PANED(cp), sc, TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(cp), 190);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->night_nb), cp, gtk_label_new_with_mnemonic(_("_Fichas")));

    /* las salidas y puestas */
    a->events = gtk_list_store_new(EV_NCOL, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                   G_TYPE_INT);
    a->events_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->events));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(a->events_view), TRUE);
    add_text_column(a->events_view, _("Hora"), EV_COL_TIME, 0.5);
    add_text_column(a->events_view, _("Evento"), EV_COL_EVENT, 0);
    add_text_column(a->events_view, _("Objeto"), EV_COL_OBJECT, 0);
    add_text_column(a->events_view, _("Altura"), EV_COL_ALT, 1);
    add_text_column(a->events_view, _("Acimut"), EV_COL_AZ, 1);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->events_view)), "changed", G_CALLBACK(on_event_row), a);
    sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), a->events_view);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->night_nb), sc, gtk_label_new_with_mnemonic(_("_Horarios")));
    g_signal_connect_after(a->night_nb, "switch-page", G_CALLBACK(on_tab_switch), a);

    gtk_paned_pack2(GTK_PANED(vp), a->night_nb, TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(vp), 200);
    return vp;
}

void nightview_open(App *a, int i)
{
    if (i < 0 || i >= a->nplans) return;
    a->cur_plan = i;
    const EpPlan *pl = &a->plans[i];
    EpSite site;
    plan_site(pl, &site);
    double from, to;
    plan_window(pl, &from, &to);
    GdkCursor *c = gdk_cursor_new(GDK_WATCH);
    if (a->win->window) gdk_window_set_cursor(a->win->window, c);
    while (gtk_events_pending()) gtk_main_iteration();
    ep_night_plan_window(&site, from, to, &a->plan);
    planner_build(pl, a->rep);
    if (a->win->window) gdk_window_set_cursor(a->win->window, NULL);
    gdk_cursor_unref(c);
    refresh_events(a);
    refresh_cards(a);
    app_show_page(a, PAGE_NIGHT);
    nightview_side(a);
    nightview_forecast(a, 0);
    gtk_widget_queue_draw(a->band);
}

static void move_selection(App *a, int d)
{
    int cards = cards_tab(a), n = cards ? a->rep->ncards : a->plan.nev, cur = cards ? a->sel_card : a->selected;
    if (!n) return;
    int i = cur < 0 ? (d > 0 ? 0 : n - 1) : cur + d;
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    GtkTreePath *path = gtk_tree_path_new_from_indices(i, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(cards ? a->cards_view : a->events_view), path, NULL, FALSE);
    gtk_tree_path_free(path);
}

int nightview_key(App *a, GdkEventKey *e)
{
    if (a->cur_plan < 0) return 0;
    switch (e->keyval) {
    case GDK_Up: move_selection(a, -1); return 1;
    case GDK_Down: move_selection(a, 1); return 1;
    case GDK_Escape:
        if (cards_tab(a) && a->sel_card >= 0) {
            gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)));
            return 1;
        }
        if (!cards_tab(a) && a->selected >= 0) {
            gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->events_view)));
            return 1;
        }
        return 0;
    default: return 0;
    }
}
