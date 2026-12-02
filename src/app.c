/* Ephemerides — ventana principal: las fichas de las noches a la izquierda, la franja de las horas y los eventos de
 * la noche en el centro, los datos de la noche, el sitio, la Luna y los planetas a la derecha.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "app_icon.h"
#include "cli.h"
#include "download.h"
#include "ep_icons.h"
#include "i18n.h"
#include "nighttext.h"
#include "sculptor_icons.h"
#include "splash.h"
#include "version.h"
#include "../core/sastime.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "splash_img.h"

enum { EV_COL_TIME, EV_COL_EVENT, EV_COL_OBJECT, EV_COL_ALT, EV_COL_AZ, EV_COL_INDEX, EV_NCOL };
enum { CARD_PIX, CARD_TEXT, CARD_JD, CARD_N };

/* «mar» es martes y marzo: cada uno con su contexto */
#define WD(s) NC_("día de la semana", s)
#define MO(s) NC_("mes", s)
static const char *WEEKDAYS[] = { WD("lun"), WD("mar"), WD("mié"), WD("jue"), WD("vie"), WD("sáb"), WD("dom") };
static const char *MONTHS[] = { MO("ene"), MO("feb"), MO("mar"), MO("abr"), MO("may"), MO("jun"), MO("jul"), MO("ago"),
                                MO("sep"), MO("oct"), MO("nov"), MO("dic") };

static void status(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void status(App *a, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    guint id = gtk_statusbar_get_context_id(GTK_STATUSBAR(a->statusbar), "main");
    gtk_statusbar_pop(GTK_STATUSBAR(a->statusbar), id);
    gtk_statusbar_push(GTK_STATUSBAR(a->statusbar), id, s);
    g_free(s);
}

static int spanish_compass(void)
{
    return strcmp(i18n_lang(), "en") != 0;
}

/* "mié 24 dic" de la tarde de una noche (jd: su mediodía local, como UTC) */
static void fmt_day(double noon, const EpSite *s, char *out, size_t n)
{
    int y, mo, d, h, mi;
    double sec;
    double lj = noon + sas_utc_offset(noon, s->tz_hours) / 24.0;
    sas_cal(lj, &y, &mo, &d, &h, &mi, &sec);
    int wd = (int)fmod(floor(lj + 0.5), 7.0);   /* JD 0 fue lunes */
    snprintf(out, n, "%s %d %s", g_dpgettext2(NULL, "día de la semana", WEEKDAYS[wd]), d,
             g_dpgettext2(NULL, "mes", MONTHS[mo - 1]));
    (void)y;
}

/* ---------- tema ---------- */

void app_apply_theme(App *a)
{
    char **files = g_new0(char *, a->n_rc_default + 3);
    int k = 0;
    for (int i = 0; i < a->n_rc_default; i++) files[k++] = g_strdup(a->rc_default[i]);
    if (a->st.classic_theme) files[k++] = g_build_filename(app_datadir(), "themes", "classic.gtkrc", NULL);
    if (a->st.night) files[k++] = g_build_filename(app_datadir(), "themes", "night.gtkrc", NULL);
    gtk_rc_set_default_files(files);
    gtk_rc_reparse_all_for_settings(gtk_settings_get_default(), TRUE);
    gtk_rc_reset_styles(gtk_settings_get_default());
    g_strfreev(files);
    if (a->band) gtk_widget_queue_draw(a->band);
}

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

static void band_range(const EpNightPlan *p, double *t0, double *t1)
{
    double a = isnan(p->n.sunset) ? p->n.from : p->n.sunset - 1.5 / 24;
    double b = isnan(p->n.sunrise) ? p->n.to : p->n.sunrise + 1.5 / 24;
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
    double off = sas_utc_offset(p->n.from, p->site.tz_hours) / 24.0;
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
    /* el evento elegido y el puntero */
    double marks[2] = { a->selected >= 0 && a->selected < p->nev ? p->ev[a->selected].jd : NAN, a->pointer_jd };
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
    if (isnan(jd) || !a->plan.nev) return TRUE;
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
    g_string_append_printf(s, _(" · altura %.1f°, acimut %.1f° (%s)"), e->alt, az, ep_compass(az, spanish_compass()));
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

static void refresh_side(App *a)
{
    const EpNightPlan *p = &a->plan;
    char d[32], day[48], tz[24], site[96], line[640];
    ep_fmt_night_date(p, d, sizeof d);
    fmt_day(p->n.from, &p->site, day, sizeof day);
    char *m = g_markup_printf_escaped(_("<b>Noche del %s</b> (%s)"), day, d);
    gtk_label_set_markup(GTK_LABEL(a->title_label), m);
    g_free(m);
    gtk_entry_set_text(GTK_ENTRY(a->date_entry), d);

    ep_fmt_utc_offset(sas_utc_offset(p->n.from, p->site.tz_hours), tz, sizeof tz);
    ep_fmt_site(&p->site, site, sizeof site);
    m = g_markup_printf_escaped(_("<b>%s</b>\n%s\nhora local %s%s"), p->site.name, site, tz,
                                isfinite(p->site.tz_hours) ? "" : _(" (del sistema)"));
    gtk_label_set_markup(GTK_LABEL(a->site_label), m);
    g_free(m);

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
    int es = spanish_compass();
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

void app_set_night(App *a, double jd)
{
    a->night_jd = jd;
    GdkCursor *c = gdk_cursor_new(GDK_WATCH);
    if (a->win->window) gdk_window_set_cursor(a->win->window, c);
    while (gtk_events_pending()) gtk_main_iteration();
    ep_night_plan(jd, &a->st.site, &a->plan);
    if (a->win->window) gdk_window_set_cursor(a->win->window, NULL);
    gdk_cursor_unref(c);
    refresh_events(a);
    refresh_side(a);
    gtk_widget_queue_draw(a->band);
    /* la ficha de esta noche, si está en la lista */
    a->filling++;
    GtkTreeIter it;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view));
    gtk_tree_selection_unselect_all(sel);
    gboolean ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(a->cards), &it);
    while (ok) {
        double cj;
        gtk_tree_model_get(GTK_TREE_MODEL(a->cards), &it, CARD_JD, &cj, -1);
        if (fabs(cj - a->plan.n.from) < 0.1) { gtk_tree_selection_select_iter(sel, &it); break; }
        ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(a->cards), &it);
    }
    a->filling--;
}

static void step_night(App *a, int days)
{
    app_set_night(a, a->plan.n.from + days + 0.25);
}

/* ---------- las fichas de las noches ---------- */

static GdkPixbuf *pixbuf_of(cairo_surface_t *sf)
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
#define THUMB_N 49     /* cada media hora, de mediodía a mediodía */

/* La miniatura de una noche: el cielo por la altura del Sol y la Luna, sin los planetas (que costarían más). */
static GdkPixbuf *night_thumb(App *a, double noon, double *fraction)
{
    double t[THUMB_N], sun[THUMB_N], moon[THUMB_N];
    for (int i = 0; i < THUMB_N; i++) {
        t[i] = noon + i / 48.0;
        sun[i] = ep_altitude(EP_SUN, t[i], &a->st.site);
        moon[i] = ep_altitude(EP_MOON, t[i], &a->st.site);
    }
    EpMoonPhase ph;
    ep_moon_phase(noon + 0.5, &ph);
    *fraction = ph.fraction;
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, THUMB_W, THUMB_H);
    cairo_t *cr = cairo_create(sf);
    BandGeom g = { noon + 4.0 / 24, noon + 20.0 / 24, 0, THUMB_W, 1, THUMB_H - 1 };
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
    GdkPixbuf *pb = pixbuf_of(sf);
    cairo_surface_destroy(sf);
    return pb;
}

/* Una ficha por vez, mientras la ventana no tiene nada que hacer. */
static gboolean cards_step(gpointer p)
{
    App *a = p;
    if (a->cards_done >= EP_CARD_NIGHTS) { a->cards_idle = 0; return FALSE; }
    int i = a->cards_done++;
    double noon = ep_evening_noon(a->today_jd + i, &a->st.site);
    double frac;
    GdkPixbuf *pb = night_thumb(a, noon, &frac);
    char day[48];
    fmt_day(noon, &a->st.site, day, sizeof day);
    char *m = g_markup_printf_escaped(i == 0 ? _("<b>%s</b>\n<small>hoy · Luna %d %%</small>") :
                                               _("<b>%s</b>\n<small>Luna %d %%</small>"), day, (int)lround(frac * 100));
    GtkTreeIter it;
    gtk_list_store_append(a->cards, &it);
    gtk_list_store_set(a->cards, &it, CARD_PIX, pb, CARD_TEXT, m, CARD_JD, noon, -1);
    g_free(m);
    g_object_unref(pb);
    if (fabs(noon - a->plan.n.from) < 0.1) {
        a->filling++;
        gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)), &it);
        a->filling--;
    }
    return TRUE;
}

static void refresh_cards(App *a)
{
    if (a->cards_idle) g_source_remove(a->cards_idle);
    gtk_list_store_clear(a->cards);
    a->today_jd = ep_evening_noon(sas_jd_now(), &a->st.site) + 0.25;
    a->cards_done = 0;
    a->cards_idle = g_idle_add(cards_step, a);
}

static void on_card(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    GtkTreeModel *m;
    if (a->filling || !gtk_tree_selection_get_selected(sel, &m, &it)) return;
    double noon;
    gtk_tree_model_get(m, &it, CARD_JD, &noon, -1);
    app_set_night(a, noon + 0.25);
}

/* ---------- acciones ---------- */

static void on_date_activate(GtkEntry *e, App *a)
{
    double jd;
    const char *s = gtk_entry_get_text(e);
    if (!sas_parse_iso(s, &jd)) {
        status(a, _("Fecha no válida: %s (2026-12-24)"), s);
        return;
    }
    if (strlen(s) <= 10) jd += 18.0 / 24;
    jd -= sas_utc_offset(jd, a->st.site.tz_hours) / 24.0;
    app_set_night(a, jd);
    gtk_widget_grab_focus(a->band);
}

static void act_tonight(GtkAction *x, App *a) { (void)x; app_set_night(a, sas_jd_now()); }
static void act_prev(GtkAction *x, App *a) { (void)x; step_night(a, -1); }
static void act_next(GtkAction *x, App *a) { (void)x; step_night(a, 1); }
static void act_quit(GtkAction *x, App *a) { (void)x; (void)a; gtk_main_quit(); }
static void act_data(GtkAction *x, App *a) { (void)x; ep_data_dialog(a); }

void app_data_changed(App *a, const Dataset *d)
{
    ds_apply(d);
    /* la escala de tiempo cambia las horas de todo; la Luna y los planetas se leen al iniciar */
    if (!strcmp(d->id, "leap-seconds")) app_set_night(a, a->night_jd);
    else status(a, _("«%s» se usará la próxima vez que se abra el programa."), _(d->name));
}

/* Lo que cambia seguido, al iniciar: solo lo que falta o venció, y en segundo plano. */
static void on_start_fetched(const Dataset *d, int ok, const char *msg, gpointer p)
{
    App *a = p;
    if (ok) {
        app_data_changed(a, d);
        status(a, _("Datos al día: «%s»."), _(d->name));
    } else status(a, _("No se pudo bajar «%s»: %s"), _(d->name), msg);
}

static void fetch_at_start(App *a)
{
    if (!a->st.auto_download) return;
    for (int i = 0; i < ds_count(); i++)
        if (dl_wanted_at_start(ds_at(i))) dl_fetch_async(ds_at(i), on_start_fetched, a);
}
static void act_keys(GtkAction *x, App *a) { (void)x; ep_keys_dialog(a); }
static void act_about(GtkAction *x, App *a) { (void)x; ep_about_dialog(a); }

static void act_prefs(GtkAction *x, App *a)
{
    (void)x;
    if (ep_prefs_dialog(a)) {
        refresh_cards(a);
        app_set_night(a, a->night_jd);
    }
    app_apply_theme(a);
}

static void set_full(App *a, int on)
{
    a->full = on;
    GtkWidget *ws[] = { a->menubar, a->toolbar, a->left_nb, a->right_scroll };
    for (int i = 0; i < 4; i++) {
        if (on) gtk_widget_hide(ws[i]); else gtk_widget_show(ws[i]);
    }
    if (on) gtk_window_fullscreen(GTK_WINDOW(a->win)); else gtk_window_unfullscreen(GTK_WINDOW(a->win));
}

static void act_full(GtkAction *x, App *a) { (void)x; set_full(a, !a->full); }

static void act_night(GtkToggleAction *t, App *a)
{
    if (a->filling) return;
    a->st.night = gtk_toggle_action_get_active(t);
    app_apply_theme(a);
    sculptor_toolbar_apply(a->toolbar, a->st.night);
    settings_save(&a->st);
    refresh_cards(a);   /* las miniaturas, en rojo */
}

static const GtkActionEntry ACTIONS[] = {
    { "FileMenu", NULL, N_("_Archivo"), NULL, NULL, NULL },
    { "NightMenu", NULL, N_("_Noche"), NULL, NULL, NULL },
    { "ViewMenu", NULL, N_("_Ver"), NULL, NULL, NULL },
    { "EditMenu", NULL, N_("_Preferencias"), NULL, NULL, NULL },
    { "HelpMenu", NULL, N_("Ay_uda"), NULL, NULL, NULL },
    { "Data", NULL, N_("_Datos…"), NULL, N_("Los datos del programa: incluidos, bajados o cargados"), G_CALLBACK(act_data) },
    { "Quit", NULL, N_("_Salir"), "<control>q", NULL, G_CALLBACK(act_quit) },
    { "Tonight", "ep-tonight", N_("_Esta noche"), NULL, N_("La noche de hoy (T)"), G_CALLBACK(act_tonight) },
    { "Prev", GTK_STOCK_GO_BACK, N_("Noche _anterior"), NULL, N_("La noche anterior (← o RePág)"), G_CALLBACK(act_prev) },
    { "Next", GTK_STOCK_GO_FORWARD, N_("Noche _siguiente"), NULL, N_("La noche siguiente (→ o AvPág)"), G_CALLBACK(act_next) },
    { "Site", "ep-site", N_("_Sitio…"), NULL, N_("El lugar del observador y su hora (S)"), G_CALLBACK(act_prefs) },
    { "Full", GTK_STOCK_FULLSCREEN, N_("_Pantalla completa"), "F11", N_("P o F11; Esc para salir"), G_CALLBACK(act_full) },
    { "Prefs", NULL, N_("_Preferencias…"), NULL, N_("Sitio, hora local, idioma, tema"), G_CALLBACK(act_prefs) },
    { "Keys", NULL, N_("_Teclas"), "F1", NULL, G_CALLBACK(act_keys) },
    { "About", NULL, N_("_Acerca de Ephemerides"), NULL, NULL, G_CALLBACK(act_about) },
};

static const GtkToggleActionEntry TOGGLE_ACTIONS[] = {
    { "Night", "ep-night", N_("Visión _nocturna"), "F12", N_("Rojo sobre negro (V o F12)"), G_CALLBACK(act_night), FALSE },
};

static const char *UI =
    "<ui><menubar name='Menu'>"
    "<menu action='FileMenu'><menuitem action='Data'/><separator/><menuitem action='Quit'/></menu>"
    "<menu action='NightMenu'><menuitem action='Tonight'/><menuitem action='Prev'/><menuitem action='Next'/>"
    "<separator/><menuitem action='Site'/></menu>"
    "<menu action='ViewMenu'><menuitem action='Night'/><menuitem action='Full'/></menu>"
    "<menu action='EditMenu'><menuitem action='Prefs'/></menu>"
    "<menu action='HelpMenu'><menuitem action='Keys'/><menuitem action='About'/></menu>"
    "</menubar>"
    "<toolbar name='Tools'><toolitem action='Prev'/><toolitem action='Tonight'/><toolitem action='Next'/>"
    "<separator/><toolitem action='Site'/><separator/><toolitem action='Night'/></toolbar></ui>";

/* ---------- teclado ---------- */

static void move_selection(App *a, int d)
{
    int n = a->plan.nev;
    if (!n) return;
    int i = a->selected < 0 ? (d > 0 ? 0 : n - 1) : a->selected + d;
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    GtkTreePath *path = gtk_tree_path_new_from_indices(i, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(a->events_view), path, NULL, FALSE);
    gtk_tree_path_free(path);
}

static gboolean on_key(GtkWidget *w, GdkEventKey *e, App *a)
{
    (void)w;
    GtkWidget *f = gtk_window_get_focus(GTK_WINDOW(a->win));
    if (f && (GTK_IS_ENTRY(f) || GTK_IS_TEXT_VIEW(f))) {
        if (e->keyval == GDK_Escape) { gtk_widget_grab_focus(a->band); return TRUE; }
        return FALSE;   /* mientras se escribe, las letras son letras */
    }
    if (e->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) return FALSE;
    switch (e->keyval) {
    case GDK_t: case GDK_T: act_tonight(NULL, a); return TRUE;
    case GDK_Left: case GDK_Page_Up: step_night(a, -1); return TRUE;
    case GDK_Right: case GDK_Page_Down: step_night(a, 1); return TRUE;
    case GDK_Up: move_selection(a, -1); return TRUE;
    case GDK_Down: move_selection(a, 1); return TRUE;
    case GDK_f: case GDK_F: case GDK_slash:
        gtk_widget_grab_focus(a->date_entry);
        gtk_editable_select_region(GTK_EDITABLE(a->date_entry), 0, -1);
        return TRUE;
    case GDK_s: case GDK_S: act_prefs(NULL, a); return TRUE;
    case GDK_p: case GDK_P: case GDK_F11: set_full(a, !a->full); return TRUE;
    case GDK_v: case GDK_V: {
        GtkAction *ac = gtk_action_group_get_action(a->actions, "Night");
        gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(ac), !gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(ac)));
        return TRUE;
    }
    case GDK_Escape:
        if (a->full) set_full(a, 0);
        else gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->events_view)));
        return TRUE;
    default: return FALSE;
    }
}

/* ---------- construcción ---------- */

static GtkWidget *frame_box(const char *title, GtkWidget *child)
{
    GtkWidget *f = gtk_frame_new(title);
    if (GTK_IS_CONTAINER(child)) gtk_container_set_border_width(GTK_CONTAINER(child), 4);
    else if (GTK_IS_MISC(child)) gtk_misc_set_padding(GTK_MISC(child), 4, 4);
    gtk_container_add(GTK_CONTAINER(f), child);
    return f;
}

static GtkWidget *wrap_label(int width)
{
    GtkWidget *l = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_widget_set_size_request(l, width, -1);
    return l;
}

static GtkWidget *action_button(App *a, const char *name)
{
    GtkWidget *b = gtk_button_new();
    gtk_activatable_set_related_action(GTK_ACTIVATABLE(b), gtk_action_group_get_action(a->actions, name));
    gtk_widget_set_can_focus(b, FALSE);
    return b;
}

static void add_text_column(GtkWidget *tv, const char *title, int col, double xalign)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", xalign, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv), c);
}

static void build(App *a)
{
    a->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(a->win), "Ephemerides");
    gtk_window_set_default_size(GTK_WINDOW(a->win), 1280, 820);
    g_signal_connect(a->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(a->win, "key-press-event", G_CALLBACK(on_key), a);

    ep_icons_init();
    a->actions = gtk_action_group_new("main");
    gtk_action_group_set_translation_domain(a->actions, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(a->actions, ACTIONS, G_N_ELEMENTS(ACTIONS), a);
    gtk_action_group_add_toggle_actions(a->actions, TOGGLE_ACTIONS, G_N_ELEMENTS(TOGGLE_ACTIONS), a);
    a->ui = gtk_ui_manager_new();
    gtk_ui_manager_insert_action_group(a->ui, a->actions, 0);
    gtk_ui_manager_add_ui_from_string(a->ui, UI, -1, NULL);
    gtk_window_add_accel_group(GTK_WINDOW(a->win), gtk_ui_manager_get_accel_group(a->ui));
    /* Etiquetas cortas para la barra en visión nocturna (solo texto). */
    static const char *SHORT[][2] = { { "Tonight", N_("Esta noche") }, { "Prev", N_("Anterior") },
                                      { "Next", N_("Siguiente") }, { "Site", N_("Sitio") }, { "Night", N_("Noche") } };
    for (size_t i = 0; i < G_N_ELEMENTS(SHORT); i++)
        gtk_action_set_short_label(gtk_action_group_get_action(a->actions, SHORT[i][0]), _(SHORT[i][1]));

    GtkWidget *vbox = gtk_vbox_new(FALSE, 0);
    gtk_container_add(GTK_CONTAINER(a->win), vbox);
    a->menubar = gtk_ui_manager_get_widget(a->ui, "/Menu");
    a->toolbar = gtk_ui_manager_get_widget(a->ui, "/Tools");
    sculptor_toolbar_apply(a->toolbar, a->st.night);   /* 20 px, solo íconos: criterio de la familia */
    gtk_box_pack_start(GTK_BOX(vbox), a->menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), a->toolbar, FALSE, FALSE, 0);

    a->paned_l = gtk_hpaned_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->paned_l, TRUE, TRUE, 0);

    /* Izquierda: las fichas de las próximas noches. */
    a->left_nb = gtk_notebook_new();
    gtk_widget_set_size_request(a->left_nb, 230, -1);
    a->cards = gtk_list_store_new(CARD_N, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_DOUBLE);
    a->cards_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->cards));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->cards_view), FALSE);
    GtkTreeViewColumn *col = gtk_tree_view_column_new();
    GtkCellRenderer *rp = gtk_cell_renderer_pixbuf_new(), *rt = gtk_cell_renderer_text_new();
    g_object_set(rp, "ypad", 3, NULL);
    g_object_set(rt, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_column_pack_start(col, rp, FALSE);
    gtk_tree_view_column_pack_start(col, rt, TRUE);
    gtk_tree_view_column_add_attribute(col, rp, "pixbuf", CARD_PIX);
    gtk_tree_view_column_add_attribute(col, rt, "markup", CARD_TEXT);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->cards_view), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)), "changed", G_CALLBACK(on_card), a);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), a->cards_view);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->left_nb), sc, gtk_label_new(_("Noches")));
    gtk_paned_pack1(GTK_PANED(a->paned_l), a->left_nb, FALSE, FALSE);

    a->paned_r = gtk_hpaned_new();
    gtk_paned_pack2(GTK_PANED(a->paned_l), a->paned_r, TRUE, FALSE);

    /* Centro: la franja de las horas arriba, los eventos en orden horario debajo. */
    a->center = gtk_vpaned_new();
    a->band = gtk_drawing_area_new();
    gtk_widget_set_size_request(a->band, -1, 220);
    gtk_widget_set_can_focus(a->band, TRUE);
    gtk_widget_add_events(a->band, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK |
                                   GDK_KEY_PRESS_MASK);
    g_signal_connect(a->band, "expose-event", G_CALLBACK(on_band_expose), a);
    g_signal_connect(a->band, "motion-notify-event", G_CALLBACK(on_band_motion), a);
    g_signal_connect(a->band, "leave-notify-event", G_CALLBACK(on_band_leave), a);
    g_signal_connect(a->band, "button-press-event", G_CALLBACK(on_band_press), a);
    gtk_paned_pack1(GTK_PANED(a->center), a->band, TRUE, FALSE);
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
    gtk_paned_pack2(GTK_PANED(a->center), sc, TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(a->center), 300);
    gtk_paned_pack1(GTK_PANED(a->paned_r), a->center, TRUE, FALSE);

    /* Derecha: la noche, el sitio, la Luna y los planetas. */
    GtkWidget *rv = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(rv), 4);
    a->right_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(a->right_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(a->right_scroll), rv);
    gtk_widget_set_size_request(a->right_scroll, 300, -1);
    gtk_paned_pack2(GTK_PANED(a->paned_r), a->right_scroll, FALSE, FALSE);

    GtkWidget *nb = gtk_vbox_new(FALSE, 3);
    a->title_label = wrap_label(260);
    gtk_box_pack_start(GTK_BOX(nb), a->title_label, FALSE, FALSE, 0);
    a->date_entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(a->date_entry), 11);
    gtk_widget_set_tooltip_text(a->date_entry, _("La fecha de la tarde: 2026-12-24 (F)"));
    g_signal_connect(a->date_entry, "activate", G_CALLBACK(on_date_activate), a);
    GtkWidget *bh = gtk_hbox_new(FALSE, 2);
    gtk_box_pack_start(GTK_BOX(bh), action_button(a, "Prev"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bh), a->date_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bh), action_button(a, "Next"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(nb), bh, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(nb), action_button(a, "Tonight"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rv), frame_box(_("Noche"), nb), FALSE, FALSE, 0);

    GtkWidget *sb = gtk_vbox_new(FALSE, 3);
    a->site_label = wrap_label(260);
    gtk_box_pack_start(GTK_BOX(sb), a->site_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(sb), action_button(a, "Site"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rv), frame_box(_("Sitio"), sb), FALSE, FALSE, 0);

    a->moon_label = wrap_label(260);
    gtk_box_pack_start(GTK_BOX(rv), frame_box(_("La Luna"), a->moon_label), FALSE, FALSE, 0);
    a->planets_label = wrap_label(260);
    gtk_box_pack_start(GTK_BOX(rv), frame_box(_("Planetas"), a->planets_label), FALSE, FALSE, 0);

    /* Abajo: información y estado. */
    a->info_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->info_label), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(a->info_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(vbox), frame_box(NULL, a->info_label), FALSE, FALSE, 0);
    a->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->statusbar, FALSE, FALSE, 0);
    gtk_paned_set_position(GTK_PANED(a->paned_l), 240);
}

/* ---------- main ---------- */

int main(int argc, char **argv)
{
    i18n_init(LOCALEDIR);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--data")) app_set_datadir(argv[i + 1]);
    if (ep_cli_wants(argc, argv)) return ep_cli_run(argc, argv);

    App *a = g_new0(App, 1);
    a->selected = -1;
    a->pointer_jd = NAN;
    settings_load(&a->st);
    gtk_init(&argc, &argv);
    app_icon_init();                 /* antes de la primera ventana, la presentación incluida */
    {
        char **def = gtk_rc_get_default_files();
        for (int i = 0; def && def[i] && i < 8; i++) snprintf(a->rc_default[a->n_rc_default++], 512, "%s", def[i]);
    }
    app_apply_theme(a);
    const SplashText st = { "Ephemerides", "The night ahead, computed",
        N_("La noche y sus eventos para el sitio del observador: crepúsculos, la Luna y los planetas, y más adelante "
           "eclipses y ocultaciones."), EP_VERSION };
    if (a->st.splash) splash_show(splash_png, sizeof splash_png, &st);
    splash_step(0.2, _("Leyendo la Luna (ELP/MPP02) y los planetas (VSOP87)…"));
    char err[512];
    int loaded = ep_load(app_datadir(), err, sizeof err);
    splash_step(0.5, _("Armando la ventana…"));
    build(a);
    if (!loaded) {
        splash_close();
        ep_message(a, GTK_MESSAGE_ERROR, _("No se pudieron leer las series de la Luna y los planetas:\n%s"), err);
        return 1;
    }
    splash_step(0.7, _("Calculando la noche…"));
    a->filling++;
    gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(gtk_action_group_get_action(a->actions, "Night")), a->st.night);
    a->filling--;
    double jd = sas_jd_now();
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--date")) {
            double j;
            if (sas_parse_iso(argv[i + 1], &j)) {
                if (strlen(argv[i + 1]) <= 10) j += 18.0 / 24;
                jd = j - sas_utc_offset(j, a->st.site.tz_hours) / 24.0;
            }
        }
    app_set_night(a, jd);
    splash_close();
    gtk_widget_show_all(a->win);
    refresh_cards(a);
    gtk_widget_grab_focus(a->band);
    fetch_at_start(a);
    status(a, _("Ephemerides %s — F1 muestra las teclas%s"), EP_VERSION,
           a->st.has_site ? "" : _(" · sitio de omisión: Montevideo (Sitio… para cambiarlo)"));
    gtk_main();
    g_free(a);
    return 0;
}
