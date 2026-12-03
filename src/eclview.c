/* Ephemerides — Inicio: los eclipses de Sol y de Luna de los próximos años para el sitio, como en Ephem Calc; y el
 * detalle de un eclipse: los contactos con la altura del Sol o de la Luna, cómo se ve y dónde se ve.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "nighttext.h"
#include "../core/datasets.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { EC_TEXT, EC_VIS, EC_INDEX, EC_N };

typedef struct { double r, g, b; } Rgb;

/* ------------------------------------------------------------------ textos */
static const char *solar_kind(char type)
{
    switch (type) {
    case 'T': return _("Eclipse total de Sol");
    case 'A': return _("Eclipse anular de Sol");
    case 'H': return _("Eclipse híbrido de Sol");
    default: return _("Eclipse parcial de Sol");
    }
}

static const char *lunar_kind(LunEclKind k)
{
    switch (k) {
    case LUNECL_TOTAL: return _("Eclipse total de Luna");
    case LUNECL_PARTIAL: return _("Eclipse parcial de Luna");
    default: return _("Eclipse penumbral de Luna");
    }
}

static const char *kind_of(const OutEclipse *o)
{
    return o->kind == OUT_SOLAR ? solar_kind(o->sol->type) : lunar_kind(o->lun.kind);
}

/* "sáb 6 feb 2027 · 12:40" en la hora del sitio */
static void fmt_when(double jd, const EpSite *s, char *out, size_t n)
{
    char day[48], hm[16];
    int y, mo, d, h, mi;
    double sec;
    ep_fmt_day(jd, s, day, sizeof day);
    sas_cal(jd + ep_site_offset(s, jd) / 24.0, &y, &mo, &d, &h, &mi, &sec);
    ep_fmt_local(jd, s, hm, sizeof hm);
    snprintf(out, n, "%s %d · %s", day, y, hm);
}

static void fmt_duration(double s, char *out, size_t n)
{
    int t = (int)lround(s);
    if (t >= 60) snprintf(out, n, _("%d min %d s"), t / 60, t % 60);
    else snprintf(out, n, _("%d s"), t);
}

/* Lo que dice la lista de cada eclipse sobre cómo se ve desde el sitio. */
static void visibility(const App *a, const OutEclipse *o, char *out, size_t n)
{
    const EpSite *s = &a->st.site;
    int es = ep_spanish_compass();
    if (o->kind == OUT_SOLAR) {
        if (o->vis == VIS_SITE) {
            char dur[48] = "";
            if (o->local.central) {
                char d[32];
                fmt_duration(o->local.duration_s, d, sizeof d);
                snprintf(dur, sizeof dur, o->local.central == 'T' ? _(" · totalidad %s") : _(" · anularidad %s"), d);
            }
            snprintf(out, n, _("visible desde tu sitio · magnitud %.2f (%.0f %% del Sol)%s"), o->local.magnitude,
                     o->local.obscuration * 100, dur);
        } else if (o->vis == VIS_NEAR)
            snprintf(out, n, _("visible cerca de tu ubicación: a unos %.0f km al %s (magnitud %.2f)"), o->near_km,
                     ep_compass(o->near_bearing, es), o->near_mag);
        else snprintf(out, n, "%s", _("no visible desde tu región"));
    } else {
        if (o->vis == VIS_SITE) {
            if (o->moon_alt_max > 0) snprintf(out, n, _("visible · la Luna a %.0f° en el máximo"), o->moon_alt_max);
            else {
                char f[16], t[16];
                ep_fmt_local(o->moon_up_from, s, f, sizeof f);
                ep_fmt_local(o->moon_up_to, s, t, sizeof t);
                snprintf(out, n, _("visible en parte: la Luna está arriba de %s a %s"), f, t);
            }
        } else if (o->penumbral_only)
            snprintf(out, n, "%s", _("solo el comienzo o el final de la fase penumbral, con la Luna baja"));
        else snprintf(out, n, "%s", _("no visible: la Luna está bajo el horizonte"));
    }
}

/* ------------------------------------------------------------------ Inicio */
static void on_ecl_row(GtkTreeView *tv, GtkTreePath *path, GtkTreeViewColumn *col, App *a)
{
    (void)col;
    GtkTreeIter it;
    int i;
    if (!gtk_tree_model_get_iter(gtk_tree_view_get_model(tv), &it, path)) return;
    gtk_tree_model_get(gtk_tree_view_get_model(tv), &it, EC_INDEX, &i, -1);
    if (i >= 0) eclview_open(a, i);
}

static void on_next_clicked(GtkButton *b, App *a)
{
    (void)b;
    if (!a->st.has_site) { app_choose_site(a); return; }
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(a->home_next), "eclipse"));
    if (i >= 0 && i < a->necl) eclview_open(a, i);
}

/* El texto de la visibilidad se corta al ancho que queda, sin barra horizontal */
static void on_list_size(GtkWidget *sc, GtkAllocation *al, gpointer renderer)
{
    GtkWidget *view = gtk_bin_get_child(GTK_BIN(sc));
    GtkTreeViewColumn *c0 = gtk_tree_view_get_column(GTK_TREE_VIEW(view), 0);
    int w = al->width - gtk_tree_view_column_get_width(c0) - 40;
    if (w < 200) w = 200;
    int old;
    g_object_get(renderer, "wrap-width", &old, NULL);
    if (abs(old - w) > 8) {
        g_object_set(renderer, "wrap-width", w, NULL);
        gtk_tree_view_columns_autosize(GTK_TREE_VIEW(view));
    }
}

GtkWidget *eclview_home_build(App *a)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_HALF);
    gtk_widget_set_can_focus(btn, FALSE);
    a->home_next = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->home_next), 0, 0.5);
    gtk_misc_set_padding(GTK_MISC(a->home_next), 6, 6);
    gtk_container_add(GTK_CONTAINER(btn), a->home_next);
    g_object_set_data(G_OBJECT(a->home_next), "eclipse", GINT_TO_POINTER(-1));
    g_signal_connect(btn, "clicked", G_CALLBACK(on_next_clicked), a);
    gtk_box_pack_start(GTK_BOX(box), btn, FALSE, FALSE, 0);
    a->home_sub = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->home_sub), 0, 0.5);
    gtk_label_set_line_wrap(GTK_LABEL(a->home_sub), TRUE);
    gtk_box_pack_start(GTK_BOX(box), a->home_sub, FALSE, FALSE, 0);
    a->ecl_store = gtk_tree_store_new(EC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    a->ecl_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->ecl_store));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(a->ecl_view), TRUE);
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *c0 = gtk_tree_view_column_new_with_attributes(_("Eclipse"), r, "markup", EC_TEXT, NULL);
    gtk_tree_view_column_set_min_width(c0, 240);   /* que el ajuste de la otra columna no la achique */
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->ecl_view), c0);
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "wrap-mode", PANGO_WRAP_WORD, "wrap-width", 360, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->ecl_view),
                                gtk_tree_view_column_new_with_attributes(_("Desde tu sitio"), r, "markup", EC_VIS, NULL));
    g_signal_connect(a->ecl_view, "row-activated", G_CALLBACK(on_ecl_row), a);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), a->ecl_view);
    g_signal_connect(sc, "size-allocate", G_CALLBACK(on_list_size), r);
    gtk_box_pack_start(GTK_BOX(box), sc, TRUE, TRUE, 0);
    return box;
}

void eclview_fill(App *a)
{
    const EpSite *s = &a->st.site;
    gtk_tree_store_clear(a->ecl_store);
    GtkTreeIter year_it, it;
    int last_year = 0, next = -1;
    for (int i = 0; i < a->necl; i++) {
        const OutEclipse *o = &a->ecl[i];
        int y, mo, d, h, mi;
        double sec;
        sas_cal(o->jd + ep_site_offset(s, o->jd) / 24.0, &y, &mo, &d, &h, &mi, &sec);
        if (y != last_year) {
            char ys[16];
            snprintf(ys, sizeof ys, "<b>%d</b>", y);
            gtk_tree_store_append(a->ecl_store, &year_it, NULL);
            gtk_tree_store_set(a->ecl_store, &year_it, EC_TEXT, ys, EC_VIS, "", EC_INDEX, -1, -1);
            last_year = y;
        }
        char when[96], vis[256];
        /* de un eclipse de Sol que se ve desde el sitio, la hora del máximo ahí; si no, la del máximo general */
        fmt_when(o->kind == OUT_SOLAR && o->vis == VIS_SITE ? o->local.max.jd : o->jd, s, when, sizeof when);
        visibility(a, o, vis, sizeof vis);
        char *t = g_markup_printf_escaped("<b>%s</b>\n<small>%s</small>", kind_of(o), when);
        char *v = g_markup_printf_escaped(o->vis == VIS_SITE ? "<b>%s</b>" : "%s", vis);
        gtk_tree_store_append(a->ecl_store, &it, &year_it);
        gtk_tree_store_set(a->ecl_store, &it, EC_TEXT, t, EC_VIS, v, EC_INDEX, i, -1);
        g_free(t);
        g_free(v);
        if (next < 0 && o->vis == VIS_SITE) next = i;
    }
    gtk_tree_view_expand_all(GTK_TREE_VIEW(a->ecl_view));
    char *m;
    if (!a->st.has_site) {
        gtk_label_set_markup(GTK_LABEL(a->home_next),
                             _("<big><b>¿Desde dónde observás?</b></big>\nElegí tu ubicación en el mapa (clic acá o "
                               "Sitio…) y se calculan los eclipses de Sol y de Luna que se ven desde ahí."));
        g_object_set_data(G_OBJECT(a->home_next), "eclipse", GINT_TO_POINTER(-1));
        gtk_label_set_markup(GTK_LABEL(a->home_sub),
                             _("Es la ubicación de siempre. Cada noche que planifiques con <b>Nuevo</b> lleva la suya."));
        return;
    }
    if (next >= 0) {
        char when[96];
        const OutEclipse *o = &a->ecl[next];
        /* la hora del máximo visto desde el sitio, si es de Sol */
        fmt_when(o->kind == OUT_SOLAR ? o->local.max.jd : o->jd, s, when, sizeof when);
        m = g_markup_printf_escaped(_("<small>Próximo eclipse visible desde tu sitio</small>\n<big><b>%s</b></big>\n%s"),
                                    kind_of(o), when);
    } else m = g_markup_printf_escaped(_("<small>Próximo eclipse visible desde tu sitio</small>\n<big><b>ninguno en %d años</b></big>"),
                                       EP_OUTLOOK_YEARS);
    gtk_label_set_markup(GTK_LABEL(a->home_next), m);
    g_free(m);
    g_object_set_data(G_OBJECT(a->home_next), "eclipse", GINT_TO_POINTER(next));
    m = g_markup_printf_escaped(_("Eclipses de Sol y de Luna de los próximos %d años vistos desde <b>%s</b>. Los de Sol que "
                                  "no se ven desde el sitio dicen si se ven cerca (hasta 3000 km). Doble clic para el detalle; "
                                  "lo demás se genera con <b>Nuevo</b>."), EP_OUTLOOK_YEARS, s->name);
    gtk_label_set_markup(GTK_LABEL(a->home_sub), m);
    g_free(m);
}

/* ------------------------------------------------------------------ el eclipse de Sol en el mapa */
static const SolEclipse *cur_solar(const App *a)
{
    if (a->cur_ecl < 0 || a->cur_ecl >= a->necl || a->ecl[a->cur_ecl].kind != OUT_SOLAR) return NULL;
    return a->ecl[a->cur_ecl].sol;
}

/* Un trazo de puntos lat/lon (NAN corta), sin cruzar el mapa de lado a lado. */
static void trace(MapView *m, cairo_t *cr, const double *la, const double *lo, int n, int closed)
{
    double px = 0;
    int pen = 0;
    double W = mapview_width(m);
    for (int k = 0; k < n + (closed ? 1 : 0); k++) {
        int i = k % n;
        if (isnan(la[i])) { pen = 0; continue; }
        double x, y;
        mapview_xy(m, la[i], lo[i], &x, &y);
        if (!pen || fabs(x - px) > W / 2) cairo_move_to(cr, x, y);
        else cairo_line_to(cr, x, y);
        pen = 1;
        px = x;
    }
}

/* La magnitud máxima con el Sol arriba, en celdas de 8 píxeles de lo que se ve; se recalcula al mover o hacer zoom. */
static void shade_magnitude(MapView *m, cairo_t *cr, const SolEclipse *e)
{
    enum { CELL = 8 };
    static float *grid;
    static int gw, gh;
    static double key[5];
    static const SolEclipse *of;
    int W = mapview_width(m), H = mapview_height(m);
    double la0, la1, lo0, lo1;
    mapview_bounds(m, &la0, &la1, &lo0, &lo1);
    double k[5] = { la0, la1, lo0, lo1, (double)W * 10000 + H };
    int nw = W / CELL + 1, nh = H / CELL + 1;
    if (of != e || memcmp(k, key, sizeof k) || !grid) {
        free(grid);
        grid = malloc(sizeof(float) * (size_t)nw * (size_t)nh);
        gw = nw;
        gh = nh;
        for (int j = 0; j < nh; j++)
            for (int i = 0; i < nw; i++) {
                double lat, lon;
                mapview_latlon(m, i * CELL + CELL / 2.0, j * CELL + CELL / 2.0, &lat, &lon);
                grid[j * nw + i] = lat < -89.9 || lat > 89.9 ? 0 : (float)solecl_max_visible_mag(e, lat, lon);
            }
        memcpy(key, k, sizeof k);
        of = e;
    }
    /* en bandas de 0,1: los bordes de las bandas hacen de curvas de igual magnitud */
    for (int j = 0; j < gh; j++)
        for (int i = 0; i < gw; i++) {
            double mg = grid[j * gw + i];
            if (mg <= 0) continue;
            double b = floor(fmin(mg, 1) * 10) / 10;
            cairo_rectangle(cr, i * CELL, j * CELL, CELL, CELL);
            cairo_set_source_rgba(cr, 0.85, 0.42, 0.05, 0.07 + 0.38 * b);
            cairo_fill(cr);
        }
}

static void solar_overlay(MapView *m, cairo_t *cr, gpointer data)
{
    App *a = data;
    const SolEclipse *e = cur_solar(a);
    if (!e) return;
    shade_magnitude(m, cr, e);
    double sc = mapview_scale(m);
    /* la franja de la sombra: la umbra minuto a minuto */
    enum { NO = 48 };
    double la[NO], lo[NO];
    if (e->type != 'P') {
        cairo_new_path(cr);
        for (double t = e->tmin; t <= e->tmax; t += 1.0 / 60) {
            if (solecl_outline(e, t, 1, NO, la, lo) < NO) continue;
            trace(m, cr, la, lo, NO, 1);
            cairo_close_path(cr);
        }
        cairo_set_fill_rule(cr, CAIRO_FILL_RULE_WINDING);
        cairo_set_source_rgba(cr, 0.25, 0.10, 0.35, 0.22);
        cairo_fill(cr);
        /* la línea central, con marcas cada 10 minutos y la hora UT cada media hora (de cerca) */
        double px = 0;
        int pen = 0;
        cairo_set_source_rgb(cr, 0.35, 0.10, 0.45);
        cairo_set_line_width(cr, 1.3);
        for (double t = e->tmin; t <= e->tmax; t += 1.0 / 120) {
            double lt, ln, x, y;
            if (!solecl_center(e, t, &lt, &ln)) { pen = 0; continue; }
            mapview_xy(m, lt, ln, &x, &y);
            if (!pen || fabs(x - px) > mapview_width(m) / 2.0) cairo_move_to(cr, x, y);
            else cairo_line_to(cr, x, y);
            pen = 1;
            px = x;
        }
        cairo_stroke(cr);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 10);
        double jd0 = solecl_jd(e, e->tmin);
        double first = ceil(jd0 * 144) / 144;   /* la primera hora redonda de 10 minutos */
        for (double jd = first; jd <= solecl_jd(e, e->tmax); jd += 1.0 / 144) {
            double t = e->tmin + (jd - jd0) * 24, lt, ln, x, y;
            if (!solecl_center(e, t, &lt, &ln)) continue;
            mapview_xy(m, lt, ln, &x, &y);
            cairo_arc(cr, x, y, 2, 0, 2 * M_PI);
            cairo_fill(cr);
            int mins = (int)lround(fmod(jd + 0.5, 1.0) * 1440);
            if (sc >= 4 && mins % 30 == 0) {
                char lab[16];
                snprintf(lab, sizeof lab, "%02d:%02d", mins / 60 % 24, mins % 60);
                cairo_move_to(cr, x + 4, y - 4);
                cairo_show_text(cr, lab);
            }
        }
    }
    /* la sombra a la hora del deslizador: la penumbra (trazo) y la umbra (llena) */
    if (!isnan(a->ecl_t)) {
        enum { NP = 120 };
        double pla[NP], plo[NP];
        if (solecl_outline(e, a->ecl_t, 0, NP, pla, plo)) {
            cairo_new_path(cr);
            trace(m, cr, pla, plo, NP, 1);
            cairo_set_source_rgba(cr, 0.15, 0.10, 0.25, 0.85);
            cairo_set_line_width(cr, 1.4);
            double dash[] = { 5, 3 };
            cairo_set_dash(cr, dash, 2, 0);
            cairo_stroke(cr);
            cairo_set_dash(cr, NULL, 0, 0);
        }
        if (e->type != 'P' && solecl_outline(e, a->ecl_t, 1, NO, la, lo) == NO) {
            cairo_new_path(cr);
            trace(m, cr, la, lo, NO, 1);
            cairo_close_path(cr);
            cairo_set_source_rgba(cr, 0.10, 0.02, 0.15, 0.85);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
            /* si la umbra es un punto a esta escala, una marca para encontrarla */
            double cx = 0, cy = 0;
            int n = 0;
            for (int i = 0; i < NO; i++) {
                double x, y;
                mapview_xy(m, la[i], lo[i], &x, &y);
                cx += x;
                cy += y;
                n++;
            }
            cairo_arc(cr, cx / n, cy / n, 6, 0, 2 * M_PI);
            cairo_set_source_rgb(cr, 0.10, 0.02, 0.15);
            cairo_set_line_width(cr, 1.5);
            cairo_stroke(cr);
        }
    }
    /* el máximo general */
    double x, y;
    mapview_xy(m, e->lat_ge, e->lon_ge, &x, &y);
    cairo_set_source_rgb(cr, 0.55, 0.05, 0.05);
    cairo_set_line_width(cr, 2);
    cairo_move_to(cr, x - 5, y - 5); cairo_line_to(cr, x + 5, y + 5);
    cairo_move_to(cr, x - 5, y + 5); cairo_line_to(cr, x + 5, y - 5);
    cairo_stroke(cr);
}

/* ------------------------------------------------------------------ cómo se ve */
static void moon_disk(cairo_t *cr, double cx, double cy, double r)
{
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
}

/* El Sol con la Luna delante, a la hora del deslizador, desde el pin o el sitio: norte arriba y este a la izquierda, o
 * al revés con el sur arriba. */
static void draw_solar_view(App *a, cairo_t *cr, const SolView *v, double cx, double cy, double R)
{
    int night = a->st.night;
    int up = v->sun_alt > -0.8;
    cairo_arc(cr, cx, cy, R, 0, 2 * M_PI);
    if (night) cairo_set_source_rgba(cr, 0.8, 0.15, 0.1, up ? 1 : 0.35);
    else cairo_set_source_rgba(cr, 0.98, 0.85, 0.45, up ? 1 : 0.35);
    cairo_fill(cr);
    if (v->sep >= 1 + v->ratio) return;   /* la Luna no toca el Sol */
    double pa = v->position_angle * M_PI / 180;
    double sx = -sin(pa) * v->sep * R, sy = -cos(pa) * v->sep * R;
    if (a->st.south_up) { sx = -sx; sy = -sy; }
    moon_disk(cr, cx + sx, cy + sy, R * v->ratio);
    cairo_set_source_rgb(cr, night ? 0.05 : 0.08, night ? 0 : 0.1, night ? 0 : 0.16);
    cairo_fill(cr);
}

static void draw_lunar_diagram(App *a, cairo_t *cr, const OutEclipse *o, double cx, double cy, double size)
{
    int night = a->st.night;
    const LunEclipse *e = &o->lun;
    LunEclGeometry g0;
    lunecl_geometry(e->max, &g0);
    double reach = g0.penumbra + g0.moon_r * 2.4;
    double k = size / 2 / reach;
    int flip = a->st.south_up ? -1 : 1;
    cairo_arc(cr, cx, cy, g0.penumbra * k, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, night ? 0.12 : 0.22, night ? 0 : 0.25, night ? 0 : 0.33);
    cairo_fill(cr);
    cairo_arc(cr, cx, cy, g0.umbra * k, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, night ? 0.3 : 0.45, night ? 0 : 0.12, night ? 0 : 0.06);
    cairo_fill(cr);
    const double ts[] = { e->p1, e->u1, e->max, e->u4, e->p4 };
    const char *names[] = { "P1", "U1", "", "U4", "P4" };
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10);
    double lx = 0, ly = 0;
    int have = 0;
    for (int i = 0; i < 5; i++) {
        if (isnan(ts[i])) continue;
        LunEclGeometry g;
        lunecl_geometry(ts[i], &g);
        double x = cx - flip * g.east * k, y = cy - flip * g.north * k;
        if (have) {
            cairo_move_to(cr, lx, ly);
            cairo_line_to(cr, x, y);
            cairo_set_source_rgba(cr, 0.8, 0.8, 0.8, 0.4);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
        }
        moon_disk(cr, x, y, g.moon_r * k);
        if (i == 2) cairo_set_source_rgba(cr, night ? 0.9 : 0.95, night ? 0.2 : 0.55, night ? 0.2 : 0.35, 0.9);
        else cairo_set_source_rgba(cr, night ? 0.9 : 0.95, night ? 0.2 : 0.92, night ? 0.2 : 0.8, 0.55);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.5);
        cairo_set_line_width(cr, 0.6);
        cairo_stroke(cr);
        if (names[i][0]) {
            cairo_set_source_rgb(cr, night ? 0.9 : 0.85, night ? 0.2 : 0.86, night ? 0.2 : 0.9);
            cairo_move_to(cr, x - 7, y + g.moon_r * k + 12);
            cairo_show_text(cr, names[i]);
        }
        lx = x;
        ly = y;
        have = 1;
    }
}


/* La hora del punto desde el que se mira: la local del sitio, o UT desde un pin. */
static void point_time(const App *a, double jd, char *out, size_t n, int secs)
{
    if (a->ecl_pin) {
        char t[16];
        sas_fmt_hm(jd, t, sizeof t, secs);
        snprintf(out, n, "%s UT", t);
    } else sas_fmt_hm(jd + ep_site_offset(&a->ecl_point, jd) / 24.0, out, n, secs);
}

static void update_time_label(App *a)
{
    const SolEclipse *e = cur_solar(a);
    if (!e || isnan(a->ecl_t)) return;
    SolView v;
    const EpSite *p = &a->ecl_point;
    solecl_view(e, a->ecl_t, p->lat, p->lon, p->height, &v);
    char t[24];
    point_time(a, v.jd, t, sizeof t, 0);
    char *m;
    if (v.magnitude <= 0) m = g_markup_printf_escaped(_("<b>%s</b> · sin eclipse ahí a esa hora"), t);
    else if (v.sun_alt < -0.8) m = g_markup_printf_escaped(_("<b>%s</b> · magnitud %.2f, con el Sol bajo el horizonte"),
                                                           t, v.magnitude);
    else m = g_markup_printf_escaped(_("<b>%s</b> · magnitud %.2f (%.0f %%) · Sol a %.0f°"), t, v.magnitude,
                                     v.obscuration * 100, v.sun_alt);
    gtk_label_set_markup(GTK_LABEL(a->ecl_tlabel), m);
    g_free(m);
}

static void on_time_changed(GtkRange *r, App *a)
{
    a->ecl_t = gtk_range_get_value(r);
    update_time_label(a);
    gtk_widget_queue_draw(a->ecl_draw);
    mapview_redraw(a->ecl_map);
}

static void set_time(App *a, double t)
{
    a->ecl_t = t;
    gtk_range_set_value(GTK_RANGE(a->ecl_scale), t);
    update_time_label(a);
    gtk_widget_queue_draw(a->ecl_draw);
    mapview_redraw(a->ecl_map);
}

/* ▶: la sombra avanza 2 minutos cada 0,1 s */
static gboolean on_play_tick(gpointer data)
{
    App *a = data;
    const SolEclipse *e = cur_solar(a);
    if (!e || a->ecl_t + 2.0 / 60 > e->tmax) {
        a->ecl_timer = 0;
        gtk_button_set_label(GTK_BUTTON(a->ecl_play), "▶");
        return FALSE;
    }
    set_time(a, a->ecl_t + 2.0 / 60);
    return TRUE;
}

static void stop_play(App *a)
{
    if (a->ecl_timer) g_source_remove(a->ecl_timer);
    a->ecl_timer = 0;
    if (a->ecl_play) gtk_button_set_label(GTK_BUTTON(a->ecl_play), "▶");
}

static void on_play(GtkButton *b, App *a)
{
    (void)b;
    const SolEclipse *e = cur_solar(a);
    if (!e) return;
    if (a->ecl_timer) { stop_play(a); return; }
    if (a->ecl_t + 2.0 / 60 > e->tmax) set_time(a, e->tmin);
    gtk_button_set_label(GTK_BUTTON(a->ecl_play), "❚❚");
    a->ecl_timer = g_timeout_add(100, on_play_tick, a);
}

static void fill_text(App *a);

/* Mirar desde (lat, lon): los contactos de ahí y el deslizador en su máximo (o en el general si no le llega). */
static void look_from(App *a, const EpSite *p, int pin)
{
    const SolEclipse *e = cur_solar(a);
    if (!e) return;
    a->ecl_point = *p;
    a->ecl_pin = pin;
    a->ecl_local_ok = solecl_local(e, p->lat, p->lon, p->height, &a->ecl_local);
    double jd = a->ecl_local_ok ? a->ecl_local.max.jd : solecl_greatest(e);
    double t = e->tmin + (jd - solecl_jd(e, e->tmin)) * 24;
    set_time(a, fmin(fmax(t, e->tmin), e->tmax));
    gtk_widget_set_sensitive(a->ecl_back, pin && a->st.has_site);
    mapview_set_pin(a->ecl_map, p->lat, p->lon);
    fill_text(a);
}

static void on_map_pick(MapView *m, double lat, double lon, gpointer data)
{
    (void)m;
    App *a = data;
    EpSite p;
    memset(&p, 0, sizeof p);
    p.lat = lat;
    p.lon = lon;
    p.tz_hours = 0;
    double km;
    const char *town = mapview_nearest_town(lat, lon, 25, &km);
    if (town && km < 3) snprintf(p.name, sizeof p.name, "%s", town);
    else if (town) snprintf(p.name, sizeof p.name, _("cerca de %s"), town);
    else p.name[0] = 0;   /* lejos de todo pueblo: sólo las coordenadas */
    look_from(a, &p, 1);
}

static void on_back_home(GtkButton *b, App *a)
{
    (void)b;
    look_from(a, &a->st.site, 0);
}

static gboolean on_ecl_expose(GtkWidget *w, GdkEventExpose *ev, App *a)
{
    (void)ev;
    cairo_t *cr = gdk_cairo_create(w->window);
    int W = w->allocation.width, H = w->allocation.height;
    int night = a->st.night;
    cairo_set_source_rgb(cr, night ? 0 : 0.04, night ? 0 : 0.05, night ? 0 : 0.08);
    cairo_paint(cr);
    if (a->cur_ecl < 0 || a->cur_ecl >= a->necl) { cairo_destroy(cr); return TRUE; }
    const OutEclipse *o = &a->ecl[a->cur_ecl];
    Rgb ink = night ? (Rgb){ 0.85, 0.15, 0.15 } : (Rgb){ 0.82, 0.86, 0.92 };
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10);
    const char *orient = a->st.south_up ? _("sur arriba, como se ve a ojo desde el hemisferio sur")
                                        : _("norte arriba, como se ve a ojo desde el hemisferio norte");
    if (o->kind == OUT_SOLAR) {
        const SolEclipse *e = o->sol;
        SolView v;
        const EpSite *p = &a->ecl_point;
        solecl_view(e, isnan(a->ecl_t) ? e->tmin : a->ecl_t, p->lat, p->lon, p->height, &v);
        double R = fmin(W, H - 50) * 0.36;
        draw_solar_view(a, cr, &v, W / 2.0, 14 + R * 1.15, R);
        cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
        char t[24];
        point_time(a, v.jd, t, sizeof t, 0);
        char *line = v.magnitude <= 0 ? g_strdup_printf(_("%s · sin eclipse"), t)
                     : v.sun_alt < -0.8 ? g_strdup_printf(_("%s · el Sol bajo el horizonte"), t)
                                        : g_strdup_printf(_("%s · %.0f %% tapado"), t, v.obscuration * 100);
        cairo_text_extents_t te;
        char where[128];
        if (p->name[0]) snprintf(where, sizeof where, "%s", p->name);
        else snprintf(where, sizeof where, "%.3f°, %.3f°", p->lat, p->lon);
        cairo_text_extents(cr, where, &te);
        cairo_move_to(cr, (W - te.x_advance) / 2, H - 34);
        cairo_show_text(cr, where);
        cairo_text_extents(cr, line, &te);
        cairo_move_to(cr, (W - te.x_advance) / 2, H - 21);
        cairo_show_text(cr, line);
        g_free(line);
        cairo_set_font_size(cr, 9);
        cairo_text_extents(cr, orient, &te);
        cairo_move_to(cr, fmax(4, (W - te.x_advance) / 2), H - 7);
        cairo_show_text(cr, orient);
    } else {
        double side = H - 24 < W / 2.0 ? H - 24 : W / 2.0;
        draw_lunar_diagram(a, cr, o, side / 2 + 10, side / 2 + 6, side);
        cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
        cairo_move_to(cr, 10, H - 8);
        cairo_show_text(cr, orient);
    }
    cairo_destroy(cr);
    return TRUE;
}

GtkWidget *eclview_detail_build(App *a)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    a->ecl_title = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->ecl_title), 0, 0.5);
    gtk_box_pack_start(GTK_BOX(box), a->ecl_title, FALSE, FALSE, 0);
    a->ecl_row = gtk_hbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(box), a->ecl_row, TRUE, TRUE, 0);
    a->ecl_draw = gtk_drawing_area_new();
    gtk_widget_set_size_request(a->ecl_draw, 250, 300);
    g_signal_connect(a->ecl_draw, "expose-event", G_CALLBACK(on_ecl_expose), a);
    gtk_box_pack_start(GTK_BOX(a->ecl_row), a->ecl_draw, FALSE, TRUE, 0);
    /* el mapa con la sombra y, abajo, la hora */
    a->ecl_mapbox = gtk_vbox_new(FALSE, 4);
    a->ecl_map = mapview_new();
    mapview_set_overlay(a->ecl_map, solar_overlay, a);
    mapview_set_picked(a->ecl_map, on_map_pick, a);
    gtk_box_pack_start(GTK_BOX(a->ecl_mapbox), mapview_widget(a->ecl_map), TRUE, TRUE, 0);
    GtkWidget *hb = gtk_hbox_new(FALSE, 4);
    a->ecl_play = gtk_button_new_with_label("▶");
    gtk_widget_set_tooltip_text(a->ecl_play, _("Ver avanzar la sombra"));
    g_signal_connect(a->ecl_play, "clicked", G_CALLBACK(on_play), a);
    gtk_box_pack_start(GTK_BOX(hb), a->ecl_play, FALSE, FALSE, 0);
    a->ecl_scale = gtk_hscale_new_with_range(0, 1, 1.0 / 60);
    gtk_scale_set_draw_value(GTK_SCALE(a->ecl_scale), FALSE);
    gtk_widget_set_size_request(a->ecl_scale, 160, -1);
    g_signal_connect(a->ecl_scale, "value-changed", G_CALLBACK(on_time_changed), a);
    gtk_box_pack_start(GTK_BOX(hb), a->ecl_scale, TRUE, TRUE, 0);
    a->ecl_back = gtk_button_new_with_label(_("Mi sitio"));
    gtk_widget_set_tooltip_text(a->ecl_back, _("Volver a mirar desde tu sitio"));
    g_signal_connect(a->ecl_back, "clicked", G_CALLBACK(on_back_home), a);
    gtk_box_pack_start(GTK_BOX(hb), a->ecl_back, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->ecl_mapbox), hb, FALSE, FALSE, 0);
    a->ecl_tlabel = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->ecl_tlabel), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(a->ecl_tlabel), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(a->ecl_mapbox), a->ecl_tlabel, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->ecl_row), a->ecl_mapbox, TRUE, TRUE, 0);
    gtk_widget_set_no_show_all(a->ecl_mapbox, TRUE);
    a->ecl_t = NAN;
    a->ecl_text = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->ecl_text), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(a->ecl_text), TRUE);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sc), a->ecl_text);
    gtk_widget_set_size_request(sc, -1, 190);
    gtk_box_pack_start(GTK_BOX(box), sc, FALSE, TRUE, 0);
    return box;
}

/* ------------------------------------------------------------------ el detalle */
static void solar_contact(const App *a, GString *s, const char *name, const SolContact *c, int es)
{
    if (!c->ok) return;
    char t[24];
    point_time(a, c->jd, t, sizeof t, 1);
    char *m = g_markup_printf_escaped(_("<tt>%-8s</tt> %s · Sol a %.0f° %s\n"), name, t, c->sun_alt,
                                      ep_compass(c->sun_az, es));
    g_string_append(s, m);
    g_free(m);
}

static void lunar_contact(GString *s, const EpSite *site, const char *name, double jd)
{
    if (isnan(jd)) return;
    char t[16];
    sas_fmt_hm(jd + ep_site_offset(site, jd) / 24.0, t, sizeof t, 1);
    double alt = ep_altitude(EP_MOON, jd, site);
    char *m = alt > 0 ? g_markup_printf_escaped(_("<tt>%-8s</tt> %s · Luna a %.0f°\n"), name, t, alt)
                      : g_markup_printf_escaped(_("<tt>%-8s</tt> %s · <i>la Luna bajo el horizonte</i>\n"), name, t);
    g_string_append(s, m);
    g_free(m);
}

/* El texto del eclipse de Sol, visto desde el sitio o el pin. */
static void fill_text(App *a)
{
    const SolEclipse *e = cur_solar(a);
    if (!e) return;
    int es = ep_spanish_compass();
    const EpSite *p = &a->ecl_point;
    GString *s = g_string_new(NULL);
    char *m;
    if (a->ecl_pin && p->name[0])
        m = g_markup_printf_escaped(_("<b>Visto desde el pin: %s</b> (%.3f°, %.3f°; horas UT)\n"), p->name, p->lat, p->lon);
    else if (a->ecl_pin) m = g_markup_printf_escaped(_("<b>Visto desde el pin</b> (%.3f°, %.3f°; horas UT)\n"), p->lat, p->lon);
    else {
        char tz[24];
        ep_fmt_utc_offset(ep_site_offset(p, solecl_greatest(e)), tz, sizeof tz);
        m = g_markup_printf_escaped(_("<b>Visto desde %s</b> (hora local %s)\n"), p->name, tz);
    }
    g_string_append(s, m);
    g_free(m);
    if (a->ecl_local_ok) {
        const SolLocal *l = &a->ecl_local;
        solar_contact(a, s, _("C1"), &l->c1, es);
        solar_contact(a, s, _("C2"), &l->c2, es);
        solar_contact(a, s, _("Máximo"), &l->max, es);
        solar_contact(a, s, _("C3"), &l->c3, es);
        solar_contact(a, s, _("C4"), &l->c4, es);
        g_string_append_printf(s, _("Magnitud %.3f · %.0f %% del Sol cubierto"), l->magnitude, l->obscuration * 100);
        if (l->central) {
            char d[32];
            fmt_duration(l->duration_s, d, sizeof d);
            g_string_append_printf(s, l->central == 'T' ? _(" · en la franja: %s de totalidad")
                                                         : _(" · en la franja: %s de anillo"), d);
        }
        if (!solecl_local_visible(l)) g_string_append(s, _(" · <i>con el Sol bajo el horizonte</i>"));
        g_string_append(s, "\n");
    } else g_string_append(s, _("La sombra de la Luna no pasa por ahí.\n"));
    char ge[32];
    sas_fmt_hm(solecl_greatest(e), ge, sizeof ge, 0);
    g_string_append_printf(s, _("\n<b>En la Tierra</b>: magnitud %.3f; máximo general %s UT en %.1f° %s, %.1f° %s · Saros %d"),
                           e->magnitude, ge, fabs(e->lat_ge), e->lat_ge < 0 ? "S" : "N", fabs(e->lon_ge),
                           e->lon_ge < 0 ? (es ? "O" : "W") : "E", e->saros);
    if (e->type != 'P') {
        char d[32];
        fmt_duration(e->duration_s, d, sizeof d);
        g_string_append_printf(s, _("; franja de hasta %.0f km, fase central de hasta %s"), e->path_width, d);
    }
    g_string_append(s, _("\nMapa: naranja donde se ve con el Sol arriba (más oscuro, mayor magnitud, en pasos de 0,1); "
                         "violeta, la franja de la umbra y la línea central con puntos cada 10 minutos y la hora UT; "
                         "a la hora del deslizador, la penumbra punteada y la umbra llena; cruz, el máximo general; "
                         "círculo, tu sitio. Un clic pone el pin y calcula el eclipse desde ahí; la rueda hace zoom."));
    g_string_append(s, _("\nPredicciones de eclipses de Fred Espenak, NASA GSFC (elementos besselianos del Five "
                         "Millennium Canon).\n<b>Nunca mires el Sol sin un filtro certificado delante del objetivo (o "
                         "una cuña de Herschel). Tapá el buscador.</b>"));
    gtk_label_set_markup(GTK_LABEL(a->ecl_text), s->str);
    g_string_free(s, TRUE);
}

void eclview_open(App *a, int i)
{
    if (i < 0 || i >= a->necl) return;
    stop_play(a);
    a->cur_ecl = i;
    const OutEclipse *o = &a->ecl[i];
    const EpSite *site = &a->st.site;
    char when[96], vis[256];
    fmt_when(o->kind == OUT_SOLAR && o->vis == VIS_SITE ? o->local.max.jd : o->jd, site, when, sizeof when);
    visibility(a, o, vis, sizeof vis);
    char *m = g_markup_printf_escaped("<big><b>%s</b></big> · %s\n%s", kind_of(o), when, vis);
    gtk_label_set_markup(GTK_LABEL(a->ecl_title), m);
    g_free(m);
    if (o->kind == OUT_SOLAR) {
        const SolEclipse *e = o->sol;
        gtk_box_set_child_packing(GTK_BOX(a->ecl_row), a->ecl_draw, FALSE, TRUE, 0, GTK_PACK_START);
        gtk_widget_set_size_request(a->ecl_draw, 250, 300);
        gtk_widget_set_no_show_all(a->ecl_mapbox, FALSE);
        gtk_widget_show_all(a->ecl_mapbox);
        gtk_range_set_range(GTK_RANGE(a->ecl_scale), e->tmin, e->tmax);
        mapview_set_home(a->ecl_map, site->lat, site->lon);
        /* de lejos, que se vea toda la zona del eclipse; si se ve desde el sitio, alrededor del sitio */
        if (o->vis == VIS_SITE) mapview_show(a->ecl_map, site->lat, site->lon, 70);
        else mapview_show(a->ecl_map, e->lat_ge, e->lon_ge, 160);
        look_from(a, site, 0);
    } else {
        gtk_widget_hide(a->ecl_mapbox);
        gtk_widget_set_no_show_all(a->ecl_mapbox, TRUE);
        gtk_box_set_child_packing(GTK_BOX(a->ecl_row), a->ecl_draw, TRUE, TRUE, 0, GTK_PACK_START);
        char tz[24];
        ep_fmt_utc_offset(ep_site_offset(site, o->jd), tz, sizeof tz);
        GString *s = g_string_new(NULL);
        m = g_markup_printf_escaped(_("<b>Visto desde %s</b> (hora local %s)\n"), site->name, tz);
        g_string_append(s, m);
        g_free(m);
        const LunEclipse *e = &o->lun;
        lunar_contact(s, site, _("P1"), e->p1);
        lunar_contact(s, site, _("U1"), e->u1);
        lunar_contact(s, site, _("U2"), e->u2);
        lunar_contact(s, site, _("Máximo"), e->max);
        lunar_contact(s, site, _("U3"), e->u3);
        lunar_contact(s, site, _("U4"), e->u4);
        lunar_contact(s, site, _("P4"), e->p4);
        g_string_append_printf(s, _("Magnitud umbral %.3f · penumbral %.3f"), e->umbral_mag, e->penumbral_mag);
        if (!isnan(e->u2) && !isnan(e->u3)) {
            char d[32];
            fmt_duration((e->u3 - e->u2) * 86400, d, sizeof d);
            g_string_append_printf(s, _(" · totalidad de %s"), d);
        }
        g_string_append(s, _("\nP1 y P4: la Luna entra y sale de la penumbra (apenas se nota); U1 y U4: de la umbra; U2 y "
                             "U3: la totalidad. Sombra agrandada según Danjon, como en el Astronomical Almanac."));
        gtk_label_set_markup(GTK_LABEL(a->ecl_text), s->str);
        g_string_free(s, TRUE);
    }
    app_show_page(a, PAGE_ECLIPSE);
    eclview_side(a);
    gtk_widget_queue_draw(a->ecl_draw);
}

void eclview_side(App *a)
{
    const EpSite *s = &a->st.site;
    if (!a->st.has_site) {
        gtk_label_set_markup(GTK_LABEL(a->site_label), _("<b>Sin ubicación</b>\nElegila con Sitio…"));
        gtk_label_set_text(GTK_LABEL(a->ecl_side_label), "");
        return;
    }
    char site[96], tz[24];
    ep_fmt_site(s, site, sizeof site);
    ep_fmt_utc_offset(ep_site_offset(s, sas_jd_now()), tz, sizeof tz);
    char *m = g_markup_printf_escaped(_("<b>%s</b>\n%s\nhora local %s"), s->name, site, tz);
    gtk_label_set_markup(GTK_LABEL(a->site_label), m);
    g_free(m);
    int solar = 0, lunar = 0, seen = 0;
    for (int i = 0; i < a->necl; i++) {
        if (a->ecl[i].kind == OUT_SOLAR) solar++;
        else lunar++;
        if (a->ecl[i].vis == VIS_SITE) seen++;
    }
    m = g_markup_printf_escaped(_("Próximos %d años: %d eclipses de Sol y %d de Luna; %d se ven desde el sitio."),
                                EP_OUTLOOK_YEARS, solar, lunar, seen);
    gtk_label_set_markup(GTK_LABEL(a->ecl_side_label), m);
    g_free(m);
}
