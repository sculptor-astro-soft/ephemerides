/* Ephemerides — la hoja de calendario de un plan. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "plancell.h"
#include "app.h"
#include "i18n.h"
#include "../core/plan.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define ROW_H 74
#define CAL_W 54
#define CAL_H 60
#define ICON 16

typedef struct {
    GtkCellRenderer parent;
    const EpPlan *plan;
    char *title;
    gboolean south_up;
} PlanCell;

typedef struct { GtkCellRendererClass parent; } PlanCellClass;

enum { PROP_0, PROP_PLAN, PROP_TITLE, PROP_SOUTH_UP };

G_DEFINE_TYPE(PlanCell, plan_cell, GTK_TYPE_CELL_RENDERER)

static void plan_cell_init(PlanCell *c) { (void)c; }

static void set_prop(GObject *o, guint id, const GValue *v, GParamSpec *ps)
{
    PlanCell *c = (PlanCell *)o;
    switch (id) {
    case PROP_PLAN: c->plan = g_value_get_pointer(v); break;
    case PROP_TITLE: g_free(c->title); c->title = g_value_dup_string(v); break;
    case PROP_SOUTH_UP: c->south_up = g_value_get_boolean(v); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, ps);
    }
}

static void get_prop(GObject *o, guint id, GValue *v, GParamSpec *ps)
{
    PlanCell *c = (PlanCell *)o;
    switch (id) {
    case PROP_PLAN: g_value_set_pointer(v, (gpointer)c->plan); break;
    case PROP_TITLE: g_value_set_string(v, c->title); break;
    case PROP_SOUTH_UP: g_value_set_boolean(v, c->south_up); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, ps);
    }
}

static void finalize(GObject *o)
{
    g_free(((PlanCell *)o)->title);
    G_OBJECT_CLASS(plan_cell_parent_class)->finalize(o);
}

static void get_size(GtkCellRenderer *r, GtkWidget *w, GdkRectangle *area, gint *x, gint *y, gint *wd, gint *ht)
{
    PlanCell *c = (PlanCell *)r;
    (void)w; (void)area;
    if (x) *x = 0;
    if (y) *y = 0;
    if (wd) *wd = 180;
    if (ht) *ht = c->plan ? ROW_H : 26;
}

static void rgb(cairo_t *cr, const GdkColor *g, double a)
{
    cairo_set_source_rgba(cr, g->red / 65535.0, g->green / 65535.0, g->blue / 65535.0, a);
}

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

/* Texto con Pango en (x, y); devuelve el ancho. */
static int text(cairo_t *cr, GtkWidget *w, double x, double y, const char *markup, double scale, int max_w, int center)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    PangoFontDescription *fd = pango_font_description_copy(w->style->font_desc);
    pango_font_description_set_size(fd, (int)(pango_font_description_get_size(fd) * scale));
    pango_layout_set_font_description(l, fd);
    pango_layout_set_markup(l, markup, -1);
    if (max_w > 0) {
        pango_layout_set_width(l, max_w * PANGO_SCALE);
        pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
    }
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, center ? x - tw / 2.0 : x, y);
    pango_cairo_show_layout(cr, l);
    cairo_new_path(cr);   /* show_layout deja el punto actual: el próximo arco no tiene que salir de ahí */
    pango_font_description_free(fd);
    g_object_unref(l);
    return tw;
}

/* ---------- los íconos (16 px, en la grilla de la familia) ---------- */

static void icon_moon(cairo_t *cr, double x, double y, double frac, int waxing, int south_up, const GdkColor *fg)
{
    double cx = x + 8, cy = y + 8, r = 7;
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    rgb(cr, fg, 0.25);
    cairo_fill(cr);
    cairo_save(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, 0.99, 0.85, 0.45);
    double k = 2 * frac - 1;
    int lit_left = waxing ? south_up : !south_up;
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
}

static void gold(cairo_t *cr) { cairo_set_source_rgb(cr, 0.93, 0.72, 0.25); }

static void icon_planet(cairo_t *cr, double x, double y)
{
    gold(cr);
    cairo_arc(cr, x + 8, y + 8, 4.2, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_save(cr);
    cairo_translate(cr, x + 8, y + 8);
    cairo_rotate(cr, -0.4);
    cairo_scale(cr, 1, 0.32);
    cairo_arc(cr, 0, 0, 7.5, 0, 2 * M_PI);
    cairo_restore(cr);
    cairo_set_line_width(cr, 1.4);
    cairo_stroke(cr);
}

static void icon_galaxy(cairo_t *cr, double x, double y)
{
    cairo_save(cr);
    cairo_translate(cr, x + 8, y + 8);
    cairo_rotate(cr, -0.5);
    cairo_scale(cr, 1, 0.38);
    cairo_arc(cr, 0, 0, 7.5, 0, 2 * M_PI);
    cairo_restore(cr);
    cairo_set_source_rgba(cr, 0.93, 0.72, 0.25, 0.55);
    cairo_fill(cr);
    gold(cr);
    cairo_arc(cr, x + 8, y + 8, 2, 0, 2 * M_PI);
    cairo_fill(cr);
}

static void star(cairo_t *cr, double cx, double cy, double r)
{
    cairo_move_to(cr, cx, cy - r);
    cairo_curve_to(cr, cx, cy, cx, cy, cx + r, cy);
    cairo_curve_to(cr, cx, cy, cx, cy, cx, cy + r);
    cairo_curve_to(cr, cx, cy, cx, cy, cx - r, cy);
    cairo_curve_to(cr, cx, cy, cx, cy, cx, cy - r);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static void icon_doubles(cairo_t *cr, double x, double y)
{
    gold(cr);
    star(cr, x + 6, y + 9.5, 5.5);
    star(cr, x + 12.5, y + 4, 3.2);
}

static void icon_meteor(cairo_t *cr, double x, double y)
{
    gold(cr);
    cairo_set_line_width(cr, 1.4);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, x + 2, y + 2);
    cairo_line_to(cr, x + 11, y + 11);
    cairo_stroke(cr);
    cairo_move_to(cr, x + 6, y + 1.5);
    cairo_line_to(cr, x + 10, y + 5.5);
    cairo_stroke(cr);
    cairo_arc(cr, x + 12, y + 12, 2.3, 0, 2 * M_PI);
    cairo_fill(cr);
}

static void icon_phenomena(cairo_t *cr, double x, double y)
{
    /* una Luna creciente con una estrella: conjunciones, ocultaciones, eclipses */
    gold(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_arc(cr, x + 7, y + 9, 6, 0, 2 * M_PI);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + 9.5, y + 7.5, 5, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_WINDING);
    star(cr, x + 13, y + 3.5, 3);
}

static void icon_comet(cairo_t *cr, double x, double y)
{
    cairo_move_to(cr, x + 1, y + 2);
    cairo_line_to(cr, x + 11, y + 9.5);
    cairo_line_to(cr, x + 9.5, y + 11);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.93, 0.72, 0.25, 0.6);
    cairo_fill(cr);
    gold(cr);
    cairo_arc(cr, x + 11.5, y + 11.5, 3, 0, 2 * M_PI);
    cairo_fill(cr);
}

static void icon_sun(cairo_t *cr, double x, double y)
{
    gold(cr);
    cairo_arc(cr, x + 8, y + 8, 3.6, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.3);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (int i = 0; i < 8; i++) {
        double a = i * M_PI / 4;
        cairo_move_to(cr, x + 8 + 5.3 * cos(a), y + 8 + 5.3 * sin(a));
        cairo_line_to(cr, x + 8 + 7.2 * cos(a), y + 8 + 7.2 * sin(a));
    }
    cairo_stroke(cr);
}

static void icon_pin(cairo_t *cr, double x, double y, const GdkColor *fg)
{
    rgb(cr, fg, 0.75);
    cairo_arc(cr, x + 5, y + 5, 3.6, M_PI * 0.85, M_PI * 2.15);
    cairo_line_to(cr, x + 5, y + 12);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_arc(cr, x + 5, y + 5, 1.4, 0, 2 * M_PI);
    cairo_fill(cr);
}

/* ---------- la fila ---------- */

static void render(GtkCellRenderer *r, GdkWindow *win, GtkWidget *w, GdkRectangle *bg, GdkRectangle *cell,
                   GdkRectangle *expose, GtkCellRendererState flags)
{
    PlanCell *c = (PlanCell *)r;
    (void)bg;
    cairo_t *cr = gdk_cairo_create(win);
    gdk_cairo_rectangle(cr, expose);
    cairo_clip(cr);
    GtkStateType st = (flags & GTK_CELL_RENDERER_SELECTED)
                          ? (gtk_widget_has_focus(w) ? GTK_STATE_SELECTED : GTK_STATE_ACTIVE) : GTK_STATE_NORMAL;
    const GdkColor *fg = &w->style->text[st];
    if (!c->plan) {
        rgb(cr, fg, 1);
        text(cr, w, cell->x + cell->width / 2.0, cell->y + 4, c->title ? c->title : "", 1.0, 0, 1);
        cairo_destroy(cr);
        return;
    }
    const EpPlan *p = c->plan;
    int y = 0, mo = 0, d = 0;
    sscanf(p->date, "%d-%d-%d", &y, &mo, &d);
    double jd0 = sas_jd(y, mo > 0 ? mo : 1, d > 0 ? d : 1, 12, 0, 0);
    int wd = ((int)floor(jd0 + 0.5) % 7 + 7) % 7;   /* 0 lunes */

    /* la hoja de calendario */
    double x0 = cell->x + 4, y0 = cell->y + (cell->height - CAL_H) / 2.0;
    rounded(cr, x0 + 0.5, y0 + 0.5, CAL_W, CAL_H, 5);
    cairo_set_source_rgb(cr, 0.07, 0.10, 0.20);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.62, 0.52, 0.30);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_save(cr);
    rounded(cr, x0 + 0.5, y0 + 0.5, CAL_W, CAL_H, 5);
    cairo_clip(cr);
    cairo_rectangle(cr, x0, y0, CAL_W + 1, 17);
    cairo_set_source_rgb(cr, 0.17, 0.24, 0.45);
    cairo_fill(cr);
    cairo_restore(cr);
    char buf[256];
    char *up = g_utf8_strup(mo >= 1 && mo <= 12 ? ep_month_abbr(mo - 1) : "?", -1);
    cairo_set_source_rgb(cr, 0.98, 0.90, 0.70);
    snprintf(buf, sizeof buf, "<b>%s</b>", up);
    text(cr, w, x0 + CAL_W / 2.0 + 0.5, y0 + 1.5, buf, 0.78, 0, 1);
    g_free(up);
    cairo_set_source_rgb(cr, 0.95, 0.95, 0.97);
    snprintf(buf, sizeof buf, "%d", d);
    text(cr, w, x0 + CAL_W / 2.0 + 0.5, y0 + 17, buf, 1.85, 0, 1);
    cairo_set_source_rgb(cr, 0.75, 0.78, 0.85);
    text(cr, w, x0 + CAL_W / 2.0 + 0.5, y0 + CAL_H - 15, ep_weekday_abbr(wd), 0.78, 0, 1);

    /* el nombre, el horario y el lugar */
    double tx = x0 + CAL_W + 9, ty = cell->y + 4;
    int tw = cell->x + cell->width - (int)tx - 4;
    rgb(cr, fg, 1);
    char *m = g_markup_printf_escaped("<b>%s</b>", p->name[0] ? p->name : _("Noche de observación"));
    text(cr, w, tx, ty, m, 1.0, tw, 0);
    g_free(m);
    int h0 = atoi(p->start), h1 = atoi(p->end);
    snprintf(buf, sizeof buf, _("%02d – %02d h"), h0, h1);
    rgb(cr, fg, 0.85);
    text(cr, w, tx, ty + 17, buf, 0.85, tw, 0);
    icon_pin(cr, tx, ty + 32, fg);
    m = g_markup_escape_text(p->place[0] ? p->place : _("sin lugar"), -1);
    rgb(cr, fg, 0.85);
    text(cr, w, tx + 13, ty + 31, m, 0.85, tw - 13, 0);
    g_free(m);

    /* lo que tiene la noche */
    double ix = tx, iy = ty + 49;
    EpSite site;
    plan_site(p, &site);
    double from, to;
    plan_window(p, &from, &to);
    EpMoonPhase ph;
    ep_moon_phase((from + to) / 2, &ph);
    if (p->topics & TOPIC_MOON) {
        icon_moon(cr, ix, iy, ph.fraction, ph.waxing, c->south_up, fg);
        snprintf(buf, sizeof buf, "%.0f %%", ph.fraction * 100);
        rgb(cr, fg, 0.85);
        ix += ICON + 2 + text(cr, w, ix + ICON + 2, iy + 1, buf, 0.78, 0, 0) + 6;
    }
    struct { int on; void (*f)(cairo_t *, double, double); } ic[] = {
        { p->topics & TOPIC_PLANETS, icon_planet }, { p->topics & TOPIC_DEEPSKY, icon_galaxy },
        { p->topics & TOPIC_DOUBLES, icon_doubles }, { p->topics & TOPIC_METEORS, icon_meteor },
        { p->topics & TOPIC_PHENOMENA, icon_phenomena }, { p->topics & TOPIC_COMETS, icon_comet },
        { p->solar, icon_sun },
    };
    for (size_t i = 0; i < G_N_ELEMENTS(ic); i++) {
        if (!ic[i].on || ix + ICON > cell->x + cell->width) continue;
        cairo_save(cr);
        ic[i].f(cr, ix, iy);
        cairo_restore(cr);
        ix += ICON + 4;
    }
    cairo_destroy(cr);
}

static void plan_cell_class_init(PlanCellClass *k)
{
    GObjectClass *o = G_OBJECT_CLASS(k);
    o->set_property = set_prop;
    o->get_property = get_prop;
    o->finalize = finalize;
    GTK_CELL_RENDERER_CLASS(k)->get_size = get_size;
    GTK_CELL_RENDERER_CLASS(k)->render = render;
    g_object_class_install_property(o, PROP_PLAN, g_param_spec_pointer("plan", "plan", "plan", G_PARAM_READWRITE));
    g_object_class_install_property(o, PROP_TITLE, g_param_spec_string("title", "title", "title", NULL, G_PARAM_READWRITE));
    g_object_class_install_property(o, PROP_SOUTH_UP,
                                    g_param_spec_boolean("south-up", "south-up", "south-up", FALSE, G_PARAM_READWRITE));
}

GtkCellRenderer *plan_cell_new(void) { return g_object_new(plan_cell_get_type(), NULL); }
