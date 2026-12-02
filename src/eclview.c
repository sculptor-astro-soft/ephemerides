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

/* ------------------------------------------------------------------ el mapa del mundo */
typedef struct { int n; float *xy; } Poly;
static Poly *world;
static int nworld;

static void load_world(void)
{
    if (world) return;
    char path[1200];
    FILE *f = fopen(ds_path(ds_find("world"), path, sizeof path), "r");
    if (!f) return;
    char *line = NULL;
    size_t cap = 0;
    int pcap = 0;
    while (getline(&line, &cap, f) > 0) {
        if (line[0] != 'L' && line[0] != 'B') continue;
        int n = 0, xcap = 64;
        float *xy = malloc(sizeof(float) * 2 * (size_t)xcap);
        char *p = line + 1;
        float lo, la;
        int used;
        while (xy && sscanf(p, " %f,%f%n", &lo, &la, &used) == 2) {
            if (n == xcap) { xcap *= 2; float *q = realloc(xy, sizeof(float) * 2 * (size_t)xcap); if (!q) break; xy = q; }
            xy[2 * n] = lo;
            xy[2 * n + 1] = la;
            n++;
            p += used;
        }
        if (nworld == pcap) { pcap = pcap ? 2 * pcap : 256; world = realloc(world, sizeof *world * (size_t)pcap); }
        world[nworld].n = line[0] == 'B' ? -n : n;   /* negativo: frontera (solo trazo) */
        world[nworld].xy = xy;
        nworld++;
    }
    free(line);
    fclose(f);
}

typedef struct { double lon0, lon1, lat0, lat1, x0, y0, w, h; } MapGeom;

static void map_xy(const MapGeom *g, double lat, double lon, double *x, double *y)
{
    double c = (g->lon0 + g->lon1) / 2, l = lon;
    while (l < c - 180) l += 360;
    while (l > c + 180) l -= 360;
    *x = g->x0 + (l - g->lon0) / (g->lon1 - g->lon0) * g->w;
    *y = g->y0 + (g->lat1 - lat) / (g->lat1 - g->lat0) * g->h;
}

static void draw_world(cairo_t *cr, const MapGeom *g, Rgb land, Rgb line)
{
    load_world();
    for (int k = 0; k < nworld; k++) {
        int n = abs(world[k].n);
        double px = 0;
        for (int i = 0; i < n; i++) {
            double x, y;
            map_xy(g, world[k].xy[2 * i + 1], world[k].xy[2 * i], &x, &y);
            if (i == 0 || fabs(x - px) > g->w / 2) cairo_move_to(cr, x, y);
            else cairo_line_to(cr, x, y);
            px = x;
        }
        if (world[k].n > 0) {
            cairo_set_source_rgb(cr, land.r, land.g, land.b);
            cairo_fill_preserve(cr);
        }
        cairo_set_source_rgba(cr, line.r, line.g, line.b, world[k].n > 0 ? 0.7 : 0.35);
        cairo_set_line_width(cr, 0.6);
        cairo_stroke(cr);
    }
}

/* Dónde se ve un eclipse de Sol: la mayor magnitud con el Sol arriba, en una grilla de 3°; la línea central; el sitio. */
static void draw_solar_map(App *a, cairo_t *cr, const OutEclipse *o, double x0, double y0, double w, double h)
{
    const SolEclipse *e = o->sol;
    int night = a->st.night;
    /* el mundo de −180° a 180°: Natural Earth viene cortado en el antimeridiano */
    MapGeom g = { -180, 180, -90, 90, x0, y0, w, h };
    Rgb sea = night ? (Rgb){ 0.03, 0, 0 } : (Rgb){ 0.06, 0.09, 0.17 };
    Rgb land = night ? (Rgb){ 0.12, 0, 0 } : (Rgb){ 0.20, 0.24, 0.33 };
    Rgb ink = night ? (Rgb){ 0.8, 0.15, 0.15 } : (Rgb){ 0.85, 0.69, 0.33 };
    cairo_rectangle(cr, x0, y0, w, h);
    cairo_set_source_rgb(cr, sea.r, sea.g, sea.b);
    cairo_fill(cr);
    draw_world(cr, &g, land, night ? (Rgb){ 0.5, 0.1, 0.1 } : (Rgb){ 0.55, 0.62, 0.75 });
    /* la grilla se calcula una vez por eclipse */
    enum { NLA = 60, NLO = 120 };
    static float grid[NLA][NLO];
    static const SolEclipse *grid_of;
    const double step = 3;
    if (grid_of != e) {
        for (int i = 0; i < NLA; i++)
            for (int j = 0; j < NLO; j++)
                grid[i][j] = (float)solecl_max_visible_mag(e, -88.5 + i * step, -180 + step / 2 + j * step);
        grid_of = e;
    }
    for (int i = 0; i < NLA; i++)
        for (int j = 0; j < NLO; j++) {
            double la = -88.5 + i * step, lo = -180 + step / 2 + j * step, m = grid[i][j];
            if (m <= 0) continue;
            double x, y;
            map_xy(&g, la + step / 2, lo - step / 2, &x, &y);
            cairo_rectangle(cr, x, y, step / 360 * w + 0.5, step / 180 * h + 0.5);
            cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, 0.12 + 0.45 * (m > 1 ? 1 : m));
            cairo_fill(cr);
        }
    /* la línea central */
    cairo_set_source_rgb(cr, night ? 1 : 1, night ? 0.3 : 1, night ? 0.3 : 1);
    cairo_set_line_width(cr, 1.4);
    double px = 0;
    int pen = 0;
    for (double t = e->tmin; t <= e->tmax; t += 1.0 / 60) {
        double la, lo, x, y;
        if (!solecl_center(e, t, &la, &lo)) { pen = 0; continue; }
        map_xy(&g, la, lo, &x, &y);
        if (!pen || fabs(x - px) > w / 2) cairo_move_to(cr, x, y);
        else cairo_line_to(cr, x, y);
        pen = 1;
        px = x;
    }
    cairo_stroke(cr);
    /* el máximo general y el sitio */
    double x, y;
    map_xy(&g, e->lat_ge, e->lon_ge, &x, &y);
    cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
    cairo_move_to(cr, x - 4, y); cairo_line_to(cr, x + 4, y); cairo_move_to(cr, x, y - 4); cairo_line_to(cr, x, y + 4);
    cairo_stroke(cr);
    map_xy(&g, a->st.site.lat, a->st.site.lon, &x, &y);
    cairo_set_source_rgb(cr, night ? 1 : 1, night ? 0.4 : 1, night ? 0.4 : 1);
    cairo_arc(cr, x, y, 4, 0, 2 * M_PI);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    cairo_arc(cr, x, y, 1.2, 0, 2 * M_PI);
    cairo_fill(cr);
}

/* ------------------------------------------------------------------ cómo se ve */
static void moon_disk(cairo_t *cr, double cx, double cy, double r)
{
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
}

/* El Sol en el máximo, con la Luna delante: norte arriba y este a la izquierda, o al revés con el sur arriba. */
static void draw_solar_view(App *a, cairo_t *cr, const OutEclipse *o, double cx, double cy, double R)
{
    int night = a->st.night;
    const SolLocal *l = &o->local;
    cairo_arc(cr, cx, cy, R, 0, 2 * M_PI);
    if (night) cairo_set_source_rgb(cr, 0.8, 0.15, 0.1);
    else cairo_set_source_rgb(cr, 0.98, 0.85, 0.45);
    cairo_fill(cr);
    double rm = R * l->ratio;
    double d = R * (1 + l->ratio - 2 * l->magnitude);
    if (l->central) d = 0.02 * R;
    double pa = l->position_angle * M_PI / 180;
    double sx = -sin(pa) * d, sy = -cos(pa) * d;
    if (a->st.south_up) { sx = -sx; sy = -sy; }
    moon_disk(cr, cx + sx, cy + sy, rm);
    cairo_set_source_rgb(cr, night ? 0.05 : 0.08, night ? 0 : 0.1, night ? 0 : 0.16);
    cairo_fill(cr);
}

/* La Luna atravesando la sombra de la Tierra: la penumbra, la umbra y la Luna en cada contacto y en el máximo. */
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
        double side = H < W * 0.32 ? H : W * 0.32;
        if (o->local_ok) {
            draw_solar_view(a, cr, o, side / 2 + 10, H / 2.0 - 8, side * 0.36);
            cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
            cairo_move_to(cr, 10, H - 8);
            cairo_show_text(cr, orient);
        }
        double mx = o->local_ok ? side + 24 : 10, mw = W - mx - 10;
        double mh = mw / 2 > H - 20 ? H - 20 : mw / 2;
        mw = mh * 2;
        draw_solar_map(a, cr, o, mx, (H - mh) / 2, mw, mh);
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
    a->ecl_draw = gtk_drawing_area_new();
    gtk_widget_set_size_request(a->ecl_draw, -1, 300);
    g_signal_connect(a->ecl_draw, "expose-event", G_CALLBACK(on_ecl_expose), a);
    gtk_box_pack_start(GTK_BOX(box), a->ecl_draw, TRUE, TRUE, 0);
    a->ecl_text = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->ecl_text), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(a->ecl_text), TRUE);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sc), a->ecl_text);
    gtk_widget_set_size_request(sc, -1, 220);
    gtk_box_pack_start(GTK_BOX(box), sc, FALSE, TRUE, 0);
    return box;
}

/* ------------------------------------------------------------------ el detalle */
static void solar_contact(GString *s, const EpSite *site, const char *name, const SolContact *c, int es)
{
    if (!c->ok) return;
    char t[16];
    sas_fmt_hm(c->jd + ep_site_offset(site, c->jd) / 24.0, t, sizeof t, 1);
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

void eclview_open(App *a, int i)
{
    if (i < 0 || i >= a->necl) return;
    a->cur_ecl = i;
    const OutEclipse *o = &a->ecl[i];
    const EpSite *site = &a->st.site;
    int es = ep_spanish_compass();
    char when[96], vis[256], tz[24];
    fmt_when(o->kind == OUT_SOLAR && o->vis == VIS_SITE ? o->local.max.jd : o->jd, site, when, sizeof when);
    visibility(a, o, vis, sizeof vis);
    ep_fmt_utc_offset(ep_site_offset(site, o->jd), tz, sizeof tz);
    char *m = g_markup_printf_escaped("<big><b>%s</b></big> · %s\n%s", kind_of(o), when, vis);
    gtk_label_set_markup(GTK_LABEL(a->ecl_title), m);
    g_free(m);
    GString *s = g_string_new(NULL);
    m = g_markup_printf_escaped(_("<b>Visto desde %s</b> (hora local %s)\n"), site->name, tz);
    g_string_append(s, m);
    g_free(m);
    if (o->kind == OUT_SOLAR) {
        const SolEclipse *e = o->sol;
        if (o->local_ok) {
            const SolLocal *l = &o->local;
            solar_contact(s, site, _("C1"), &l->c1, es);
            solar_contact(s, site, _("C2"), &l->c2, es);
            solar_contact(s, site, _("Máximo"), &l->max, es);
            solar_contact(s, site, _("C3"), &l->c3, es);
            solar_contact(s, site, _("C4"), &l->c4, es);
            g_string_append_printf(s, _("Magnitud %.3f · %.0f %% del Sol cubierto"), l->magnitude, l->obscuration * 100);
            if (l->central) {
                char d[32];
                fmt_duration(l->duration_s, d, sizeof d);
                g_string_append_printf(s, l->central == 'T' ? _(" · el sitio está en la franja: %s de totalidad")
                                                             : _(" · el sitio está en la franja: %s de anillo"), d);
            }
            if (!solecl_local_visible(l)) g_string_append(s, _(" · <i>con el Sol bajo el horizonte</i>"));
            g_string_append(s, "\n");
        } else g_string_append(s, _("La sombra de la Luna no pasa por el sitio.\n"));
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
        g_string_append(s, _("\nMapa: sombreado donde se ve con el Sol arriba (más claro, mayor magnitud); línea blanca, "
                             "la central; cruz, el máximo general; círculo, tu sitio."));
        g_string_append(s, _("\nPredicciones de eclipses de Fred Espenak, NASA GSFC (elementos besselianos del Five "
                             "Millennium Canon).\n<b>Nunca mires el Sol sin un filtro certificado delante del objetivo (o "
                             "una cuña de Herschel). Tapá el buscador.</b>"));
    } else {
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
    }
    gtk_label_set_markup(GTK_LABEL(a->ecl_text), s->str);
    g_string_free(s, TRUE);
    app_show_page(a, PAGE_ECLIPSE);
    eclview_side(a);
    gtk_widget_queue_draw(a->ecl_draw);
}

void eclview_side(App *a)
{
    const EpSite *s = &a->st.site;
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
