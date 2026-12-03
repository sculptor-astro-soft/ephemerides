/* Ephemerides — las vistas de la noche de un plan. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "nightboards.h"
#include "cardtext.h"
#include "i18n.h"
#include "nighttext.h"
#include "../core/sastime.h"

#include <math.h>
#include <string.h>

#define HEAD_H 24
#define PX_HOUR 66.0           /* agenda: alto de una hora */
#define LANE_MIN 24            /* agenda: ancho de un bloque angosto, con el nombre en vertical */
#define LANE_OPEN 132          /* agenda: el bloque elegido se abre a este ancho, con el nombre en horizontal */
#define COL_MIN 172            /* tableros: ancho mínimo de una columna */
#define CARD_H 38
#define PAD 6
#define MAX_COLS 12
#define MAX_HITS 640

typedef struct { double x, y, w, h; int obj; } Hit;

typedef struct {
    App *a;
    BoardMode mode;
    GtkWidget *head, *area, *sc;
    Hit hit[MAX_HITS];
    int nhit;
    int hover;
} Board;

static Board boards[BOARD_N];

/* ---------- colores: por familia de objetos (los de la familia de apps) ---------- */
typedef struct { double fill[3], line[3], text[3], sub[3]; } Ramp;

static const Ramp PURPLE = { { .933, .929, .996 }, { .498, .467, .867 }, { .235, .204, .537 }, { .325, .290, .718 } };
static const Ramp TEAL = { { .882, .961, .933 }, { .114, .620, .459 }, { .031, .314, .255 }, { .059, .431, .337 } };
static const Ramp CORAL = { { .980, .925, .906 }, { .847, .353, .188 }, { .443, .169, .075 }, { .600, .235, .114 } };
static const Ramp GRAY = { { .945, .937, .910 }, { .533, .529, .502 }, { .267, .267, .255 }, { .373, .369, .353 } };
static const Ramp AMBER = { { .980, .933, .855 }, { .729, .459, .090 }, { .388, .220, .024 }, { .522, .310, .043 } };

static const Ramp *ramp_of(PlCat c)
{
    switch (c) {
    case CAT_MOON: case CAT_PLANET: return &PURPLE;
    case CAT_SUN: return &AMBER;
    case CAT_OPEN: case CAT_GLOBULAR: return &TEAL;
    case CAT_NEBULA: case CAT_GALAXY: return &CORAL;
    default: return &GRAY;
    }
}

static void set3(cairo_t *cr, const double *c, double a) { cairo_set_source_rgba(cr, c[0], c[1], c[2], a); }

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

static PangoLayout *layout(GtkWidget *w, const char *markup, double scale, int width)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    PangoFontDescription *fd = pango_font_description_copy(w->style->font_desc);
    pango_font_description_set_size(fd, (int)(pango_font_description_get_size(fd) * scale));
    pango_layout_set_font_description(l, fd);
    pango_font_description_free(fd);
    pango_layout_set_markup(l, markup, -1);
    if (width > 0) {
        pango_layout_set_width(l, width * PANGO_SCALE);
        pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
    }
    return l;
}

static void show(cairo_t *cr, GtkWidget *w, double x, double y, const char *markup, double scale, int width)
{
    PangoLayout *l = layout(w, markup, scale, width);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, l);
    cairo_new_path(cr);
    g_object_unref(l);
}

/* ---------- los íconos de instrumento (12 px) ---------- */
static void icon_inst(cairo_t *cr, PlInstKind k, double x, double y)
{
    cairo_save(cr);
    cairo_set_line_width(cr, 1.2);
    cairo_new_path(cr);
    if (k == INST_EYE) {
        cairo_move_to(cr, x, y + 6);
        cairo_curve_to(cr, x + 3, y + 1.5, x + 9, y + 1.5, x + 12, y + 6);
        cairo_curve_to(cr, x + 9, y + 10.5, x + 3, y + 10.5, x, y + 6);
        cairo_stroke(cr);
        cairo_arc(cr, x + 6, y + 6, 2, 0, 2 * M_PI);
        cairo_fill(cr);
    } else if (k == INST_BINOCULARS) {
        cairo_arc(cr, x + 3, y + 8, 2.8, 0, 2 * M_PI);
        cairo_stroke(cr);
        cairo_arc(cr, x + 9, y + 8, 2.8, 0, 2 * M_PI);
        cairo_stroke(cr);
        cairo_rectangle(cr, x + 1.5, y + 1.5, 3, 4);
        cairo_rectangle(cr, x + 7.5, y + 1.5, 3, 4);
        cairo_fill(cr);
    } else {
        cairo_save(cr);
        cairo_translate(cr, x + 6, y + 6);
        cairo_rotate(cr, -0.55);
        cairo_rectangle(cr, -6, -2, 10, 4);
        cairo_fill(cr);
        cairo_rectangle(cr, 4, -2.6, 2.5, 5.2);
        cairo_fill(cr);
        cairo_restore(cr);
        cairo_move_to(cr, x + 6, y + 7);
        cairo_line_to(cr, x + 3, y + 12);
        cairo_move_to(cr, x + 6, y + 7);
        cairo_line_to(cr, x + 9, y + 12);
        cairo_stroke(cr);
    }
    cairo_restore(cr);
}

static void difficulty_dot(cairo_t *cr, int d, double x, double y)
{
    if (d < 0) return;
    static const double C[3][3] = { { .231, .427, .067 }, { .729, .459, .090 }, { .639, .176, .176 } };
    cairo_set_source_rgb(cr, C[d][0], C[d][1], C[d][2]);
    cairo_arc(cr, x, y, 3, 0, 2 * M_PI);
    cairo_fill(cr);
}

/* ---------- las columnas de cada vista ---------- */
typedef struct {
    char title[96];
    int obj[256];
    int n;
    int inst;          /* tablero por instrumento: el índice; −1 si no */
} Col;

static int agenda_col(PlCat c)
{
    switch (c) {
    case CAT_MOON: case CAT_PLANET: case CAT_SUN: return 0;
    case CAT_OPEN: case CAT_GLOBULAR: return 1;
    case CAT_NEBULA: case CAT_GALAXY: return 2;
    case CAT_DOUBLE: case CAT_COMET: return 3;
    default: return 4;
    }
}

static int type_col(PlCat c)
{
    switch (c) {
    case CAT_MOON: case CAT_PLANET: case CAT_SUN: return 0;
    case CAT_OPEN: return 1;
    case CAT_GLOBULAR: return 2;
    case CAT_NEBULA: return 3;
    case CAT_GALAXY: return 4;
    case CAT_DOUBLE: return 5;
    case CAT_COMET: return 6;
    case CAT_METEOR: return 7;
    default: return 8;
    }
}

static int columns(const Board *b, Col *col)
{
    const PlReport *r = b->a->rep;
    int nc = 0;
    if (b->mode == BOARD_INSTRUMENT) {
        for (int j = 0; j < r->ninst && nc < MAX_COLS; j++) {
            Col *c = &col[nc++];
            memset(c, 0, sizeof *c);
            card_inst_name(r, j, c->title, sizeof c->title);
            c->inst = j;
            for (int i = 0; i < r->nobj; i++)
                if (r->obj[i].mask & (1u << j)) c->obj[c->n++] = i;
        }
        return nc;
    }
    static const char *AGENDA[5] = { N_("Luna, Sol y planetas"), N_("Cúmulos"), N_("Nebulosas y galaxias"),
                                     N_("Dobles y cometas"), N_("Meteoros y fenómenos") };
    static const char *TYPE[9] = { N_("Luna, Sol y planetas"), N_("Cúmulos abiertos"), N_("Cúmulos globulares"),
                                   N_("Nebulosas"), N_("Galaxias"), N_("Estrellas dobles"), N_("Cometas"),
                                   N_("Meteoros"), N_("Fenómenos") };
    int k = b->mode == BOARD_AGENDA ? 5 : 9;
    Col tmp[9];
    for (int c = 0; c < k; c++) {
        memset(&tmp[c], 0, sizeof tmp[c]);
        snprintf(tmp[c].title, sizeof tmp[c].title, "%s", _(b->mode == BOARD_AGENDA ? AGENDA[c] : TYPE[c]));
        tmp[c].inst = -1;
    }
    for (int i = 0; i < r->nobj; i++) {
        int c = b->mode == BOARD_AGENDA ? agenda_col(r->obj[i].cat) : type_col(r->obj[i].cat);
        tmp[c].obj[tmp[c].n++] = i;
    }
    for (int c = 0; c < k; c++)
        if (tmp[c].n) col[nc++] = tmp[c];
    return nc;
}

/* ---------- la agenda: carriles para los que se solapan ---------- */
typedef struct { double y0, y1; int lane, lanes; } Slot;

static double y_of(const PlReport *r, double jd) { return 8 + (jd - r->from) * 24 * PX_HOUR; }

static int agenda_lanes(const PlReport *r, const Col *c, Slot *slot)
{
    int maxl = 1;
    double lane_end[64];
    int nl = 0, group_start = 0;
    double group_end = -1e9;
    for (int k = 0; k < c->n; k++) {
        const PlObject *o = &r->obj[c->obj[k]];
        double y0 = y_of(r, o->from), y1 = fmax(y_of(r, o->to), y0 + 24);
        if (o->to - o->from < 1.0 / 1440) { y0 = y_of(r, o->best) - 11; y1 = y0 + 22; }
        slot[k].y0 = y0;
        slot[k].y1 = y1;
    }
    /* por orden de comienzo (las columnas vienen por mejor hora: se ordena un índice) */
    int ord[256];
    for (int k = 0; k < c->n; k++) ord[k] = k;
    for (int i = 1; i < c->n; i++)
        for (int j = i; j > 0 && slot[ord[j]].y0 < slot[ord[j - 1]].y0; j--) { int t = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = t; }
    for (int q = 0; q <= c->n; q++) {
        int k = q < c->n ? ord[q] : -1;
        if (k < 0 || slot[k].y0 >= group_end) {   /* cierra el grupo de los que se solapan */
            for (int g = group_start; g < q; g++) slot[ord[g]].lanes = nl;
            if (nl > maxl) maxl = nl;
            nl = 0;
            group_start = q;
            group_end = -1e9;
            if (k < 0) break;
        }
        int l = 0;
        while (l < nl && lane_end[l] > slot[k].y0 + 0.5) l++;
        if (l == nl && nl < 64) nl++;
        lane_end[l] = slot[k].y1;
        slot[k].lane = l;
        if (slot[k].y1 > group_end) group_end = slot[k].y1;
    }
    return maxl;
}

/* El ancho de cada columna (para que en la agenda cada carril tenga al menos LANE_MIN). */
static int widths(const Board *b, const Col *col, int nc, int avail, int *w)
{
    const PlReport *r = b->a->rep;
    int total = 0, need[MAX_COLS];
    for (int c = 0; c < nc; c++) {
        Slot slot[256];
        need[c] = b->mode == BOARD_AGENDA ? (int)fmax(agenda_lanes(r, &col[c], slot) * LANE_MIN, LANE_OPEN) + 8 : COL_MIN;
        total += need[c];
    }
    int x0 = b->mode == BOARD_AGENDA ? 44 : 0;
    int extra = avail - x0 - total;
    for (int c = 0; c < nc; c++) w[c] = need[c] + (extra > 0 ? extra / nc : 0);
    int sum = x0;
    for (int c = 0; c < nc; c++) sum += w[c];
    return sum;
}

/* ---------- dibujar ---------- */
static void draw_block(cairo_t *cr, GtkWidget *w, const PlReport *r, int oi, double x, double y, double bw, double bh,
                       int sel, int hover, int card)
{
    const PlObject *o = &r->obj[oi];
    const Ramp *rp = ramp_of(o->cat);
    rounded(cr, x + 0.5, y + 0.5, bw - 1, bh - 1, 5);
    set3(cr, rp->fill, 1);
    cairo_fill_preserve(cr);
    set3(cr, rp->line, 1);
    cairo_set_line_width(cr, sel ? 2.2 : hover ? 1.4 : 0.8);
    cairo_stroke(cr);
    char name[200], sub[200], t[16];
    card_obj_name(r, o, name, sizeof name);
    card_obj_sub(r, o, sub, sizeof sub);
    char *m;
    if (card) {
        ep_fmt_local(o->best, &r->site, t, sizeof t);
        m = g_markup_printf_escaped("<b>%s</b>  %s", t, name);
    } else m = g_markup_printf_escaped("<b>%s</b>", name);
    set3(cr, rp->text, 1);
    int tw = (int)bw - 12 - (o->difficulty >= 0 ? 8 : 0);
    show(cr, w, x + 6, y + 3, m, 0.85, tw);
    g_free(m);
    if (bh >= 32) {
        m = g_markup_escape_text(sub, -1);
        set3(cr, rp->sub, 1);
        show(cr, w, x + 6, y + 18, m, 0.75, (int)bw - 12 - (card ? 14 * __builtin_popcount(o->mask) : 0));
        g_free(m);
    }
    difficulty_dot(cr, o->difficulty, x + bw - 9, y + 9);
    if (card && bh >= 32) {   /* los instrumentos que le sirven, abajo a la derecha */
        double ix = x + bw - 6;
        set3(cr, rp->sub, 1);
        for (int j = r->ninst - 1; j >= 0; j--)
            if (o->mask & (1u << j)) {
                ix -= 14;
                icon_inst(cr, r->inst[j].kind, ix, y + bh - 15);
            }
    }
}

/* Un bloque angosto de la agenda: el nombre en vertical (se lee de abajo hacia arriba), el punto de dificultad arriba. */
static void draw_vblock(cairo_t *cr, GtkWidget *w, const PlReport *r, int oi, double x, double y, double bw, double bh,
                        int hover)
{
    const PlObject *o = &r->obj[oi];
    const Ramp *rp = ramp_of(o->cat);
    rounded(cr, x + 0.5, y + 0.5, bw - 1, bh - 1, 4);
    set3(cr, rp->fill, 1);
    cairo_fill_preserve(cr);
    set3(cr, rp->line, 1);
    cairo_set_line_width(cr, hover ? 1.4 : 0.8);
    cairo_stroke(cr);
    int dot = o->difficulty >= 0 && bh > 30;
    if (dot) difficulty_dot(cr, o->difficulty, x + bw / 2, y + 7);
    char name[200];
    card_obj_name(r, o, name, sizeof name);
    char *m = g_markup_printf_escaped("<b>%s</b>", name);
    PangoLayout *l = layout(w, m, 0.82, (int)bh - (dot ? 18 : 8));
    g_free(m);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    if (bh > 14 && bw > th - 2) {
        cairo_save(cr);
        cairo_rectangle(cr, x, y, bw, bh);
        cairo_clip(cr);
        cairo_translate(cr, x + (bw - th) / 2.0, y + (dot ? 15 : 4) + tw);   /* de arriba: se ve aunque sea largo */
        cairo_rotate(cr, -M_PI / 2);
        set3(cr, rp->text, 1);
        cairo_move_to(cr, 0, 0);
        pango_cairo_show_layout(cr, l);
        cairo_new_path(cr);
        cairo_restore(cr);
    }
    g_object_unref(l);
}

static gboolean on_head_expose(GtkWidget *w, GdkEventExpose *e, Board *b)
{
    (void)e;
    cairo_t *cr = gdk_cairo_create(w->window);
    GtkStyle *st = w->style;
    gdk_cairo_set_source_color(cr, &st->bg[GTK_STATE_NORMAL]);
    cairo_paint(cr);
    if (!b->a->rep->nobj) { cairo_destroy(cr); return TRUE; }
    Col col[MAX_COLS];
    int nc = columns(b, col), wd[MAX_COLS];
    widths(b, col, nc, b->area->allocation.width, wd);
    double off = gtk_adjustment_get_value(gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(b->sc)));
    double x = (b->mode == BOARD_AGENDA ? 44 : 0) - off;
    gdk_cairo_set_source_color(cr, &st->fg[GTK_STATE_NORMAL]);
    for (int c = 0; c < nc; c++) {
        char *m = g_markup_printf_escaped("<b>%s</b> <small>(%d)</small>", col[c].title, col[c].n);
        if (col[c].inst >= 0) icon_inst(cr, b->a->rep->inst[col[c].inst].kind, x + 6, 6);
        show(cr, w, x + (col[c].inst >= 0 ? 24 : 6), 4, m, 0.95, wd[c] - 30);
        g_free(m);
        x += wd[c];
    }
    cairo_destroy(cr);
    return TRUE;
}

static void draw_agenda(cairo_t *cr, Board *b, const Col *col, int nc, const int *wd)
{
    GtkWidget *w = b->area;
    const PlReport *r = b->a->rep;
    GtkStyle *st = w->style;
    double h = y_of(r, r->to) + 8, total_w = w->allocation.width;
    /* el cielo a la izquierda: claro de día, oscuro de noche */
    for (int i = 0; i < r->nsamples; i++) {
        double s = r->sun_alt[i], k = s > 0 ? 0 : s > -6 ? 0.25 : s > -12 ? 0.5 : s > -18 ? 0.75 : 1;
        cairo_set_source_rgb(cr, 0.55 - 0.48 * k, 0.70 - 0.60 * k, 0.88 - 0.68 * k);
        double y0 = y_of(r, r->t[i]), y1 = y_of(r, r->t[i] + 10.0 / 1440);
        cairo_rectangle(cr, 36, y0, 6, y1 - y0 + 0.5);
        cairo_fill(cr);
    }
    /* las horas */
    cairo_set_line_width(cr, 1);
    for (double t = ceil(r->from * 24 - 1e-6) / 24; t <= r->to + 1e-9; t += 1.0 / 24) {
        double y = floor(y_of(r, t)) + 0.5;
        gdk_cairo_set_source_color(cr, &st->mid[GTK_STATE_NORMAL]);
        cairo_move_to(cr, 44, y);
        cairo_line_to(cr, total_w, y);
        cairo_stroke(cr);
        char hm[16];
        ep_fmt_local(t, &r->site, hm, sizeof hm);
        hm[2] = 0;
        gdk_cairo_set_source_color(cr, &st->text[GTK_STATE_INSENSITIVE]);
        show(cr, w, 8, y - 8, hm, 0.85, 0);
    }
    /* ahora, si la noche es esta */
    double now = sas_jd_now();
    if (now > r->from && now < r->to) {
        cairo_set_source_rgb(cr, 0.85, 0.2, 0.2);
        cairo_set_line_width(cr, 1.5);
        cairo_move_to(cr, 40, y_of(r, now));
        cairo_line_to(cr, total_w, y_of(r, now));
        cairo_stroke(cr);
    }
    double x = 44;
    for (int c = 0; c < nc; c++) {
        gdk_cairo_set_source_color(cr, &st->mid[GTK_STATE_NORMAL]);
        cairo_move_to(cr, floor(x) + 0.5, 0);
        cairo_line_to(cr, floor(x) + 0.5, h);
        cairo_stroke(cr);
        Slot slot[256];
        agenda_lanes(r, &col[c], slot);
        int open = -1;
        for (int k = 0; k < col[c].n; k++) {
            double lw = fmin(LANE_OPEN, (wd[c] - 8) / (double)slot[k].lanes);
            double bx = x + 4 + slot[k].lane * lw, by = slot[k].y0, bh = slot[k].y1 - slot[k].y0;
            int oi = col[c].obj[k];
            if (oi == b->a->sel_obj) open = k;
            if (lw >= 70) draw_block(cr, w, r, oi, bx, by, lw - 2, bh, 0, oi == b->hover, 0);
            else draw_vblock(cr, w, r, oi, bx, by, lw - 2, bh, oi == b->hover);
            if (b->nhit < MAX_HITS) b->hit[b->nhit++] = (Hit){ bx, by, lw - 2, bh, oi };
        }
        if (open >= 0) {   /* el elegido se abre encima de los vecinos, con el nombre y sus datos en horizontal */
            int k = open, oi = col[c].obj[k];
            double lw = fmin(LANE_OPEN, (wd[c] - 8) / (double)slot[k].lanes);
            double bw = fmax(lw - 2, LANE_OPEN), bx = x + 4 + slot[k].lane * lw;
            if (bx + bw > x + wd[c] - 2) bx = fmax(x + 4, x + wd[c] - 2 - bw);
            double by = slot[k].y0, bh = fmax(slot[k].y1 - slot[k].y0, 36);
            draw_block(cr, w, r, oi, bx, by, bw, bh, 1, 0, 0);
            if (b->nhit < MAX_HITS) b->hit[b->nhit++] = (Hit){ bx, by, bw, bh, oi };
        }
        x += wd[c];
    }
}

static void draw_board(cairo_t *cr, Board *b, const Col *col, int nc, const int *wd)
{
    GtkWidget *w = b->area;
    const PlReport *r = b->a->rep;
    double x = 0;
    for (int c = 0; c < nc; c++) {
        if (c) {
            gdk_cairo_set_source_color(cr, &w->style->mid[GTK_STATE_NORMAL]);
            cairo_set_line_width(cr, 1);
            cairo_move_to(cr, floor(x) + 0.5, 0);
            cairo_line_to(cr, floor(x) + 0.5, w->allocation.height);
            cairo_stroke(cr);
        }
        for (int k = 0; k < col[c].n; k++) {
            double bx = x + PAD, by = PAD + k * (CARD_H + 5), bw = wd[c] - 2 * PAD;
            int oi = col[c].obj[k];
            draw_block(cr, w, r, oi, bx, by, bw, CARD_H, oi == b->a->sel_obj, oi == b->hover, 1);
            if (b->nhit < MAX_HITS) b->hit[b->nhit++] = (Hit){ bx, by, bw, CARD_H, oi };
        }
        x += wd[c];
    }
}

/* El tamaño que pide el cuerpo: alto de la noche o de la columna más larga, y ancho de las columnas. */
static void resize(Board *b)
{
    const PlReport *r = b->a->rep;
    Col col[MAX_COLS];
    int nc = columns(b, col), wd[MAX_COLS], maxn = 0;
    int avail = b->sc->allocation.width - 4;
    int width = widths(b, col, nc, avail > 0 ? avail : 400, wd);
    for (int c = 0; c < nc; c++) if (col[c].n > maxn) maxn = col[c].n;
    int height = b->mode == BOARD_AGENDA ? (int)(y_of(r, r->to) + 16) : PAD * 2 + maxn * (CARD_H + 5);
    gtk_widget_set_size_request(b->area, width > avail ? width : -1, height);
}

static gboolean on_area_expose(GtkWidget *w, GdkEventExpose *e, Board *b)
{
    cairo_t *cr = gdk_cairo_create(w->window);
    gdk_cairo_region(cr, e->region);
    cairo_clip(cr);
    gdk_cairo_set_source_color(cr, &w->style->base[GTK_STATE_NORMAL]);
    cairo_paint(cr);
    b->nhit = 0;
    if (!b->a->rep->nobj) {
        gdk_cairo_set_source_color(cr, &w->style->text[GTK_STATE_INSENSITIVE]);
        show(cr, w, 12, 12, _("Nada que mostrar con los temas y el equipo de este plan."), 1.0, 0);
        cairo_destroy(cr);
        return TRUE;
    }
    Col col[MAX_COLS];
    int nc = columns(b, col), wd[MAX_COLS];
    widths(b, col, nc, w->allocation.width, wd);
    if (b->mode == BOARD_AGENDA) draw_agenda(cr, b, col, nc, wd);
    else draw_board(cr, b, col, nc, wd);
    cairo_destroy(cr);
    return TRUE;
}

static int hit_at(Board *b, double x, double y)
{
    for (int i = b->nhit - 1; i >= 0; i--) {
        const Hit *h = &b->hit[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return h->obj;
    }
    return -1;
}

static gboolean on_press(GtkWidget *w, GdkEventButton *e, Board *b)
{
    gtk_widget_grab_focus(w);
    if (e->button == 1) boards_select(b->a, hit_at(b, e->x, e->y));
    return TRUE;
}

static gboolean on_motion(GtkWidget *w, GdkEventMotion *e, Board *b)
{
    int h = hit_at(b, e->x, e->y);
    if (h != b->hover) {
        b->hover = h;
        if (h >= 0) {
            char name[200], sub[200];
            card_obj_name(b->a->rep, &b->a->rep->obj[h], name, sizeof name);
            card_obj_sub(b->a->rep, &b->a->rep->obj[h], sub, sizeof sub);
            char *tip = g_strdup_printf("%s\n%s", name, sub);
            gtk_widget_set_tooltip_text(w, tip);
            g_free(tip);
        } else gtk_widget_set_tooltip_text(w, NULL);
        gtk_widget_queue_draw(w);
    }
    return TRUE;
}

static gboolean on_leave(GtkWidget *w, GdkEventCrossing *e, Board *b)
{
    (void)e;
    if (b->hover >= 0) { b->hover = -1; gtk_widget_queue_draw(w); }
    return TRUE;
}

static void on_hscroll(GtkAdjustment *adj, Board *b)
{
    (void)adj;
    gtk_widget_queue_draw(b->head);
}

static void on_sc_size(GtkWidget *w, GtkAllocation *al, Board *b)
{
    (void)w; (void)al;
    resize(b);
    gtk_widget_queue_draw(b->head);
}

GtkWidget *boards_build(App *a, BoardMode mode)
{
    Board *b = &boards[mode];
    memset(b, 0, sizeof *b);
    b->a = a;
    b->mode = mode;
    b->hover = -1;
    GtkWidget *vb = gtk_vbox_new(FALSE, 0);
    b->head = gtk_drawing_area_new();
    gtk_widget_set_size_request(b->head, -1, HEAD_H);
    g_signal_connect(b->head, "expose-event", G_CALLBACK(on_head_expose), b);
    gtk_box_pack_start(GTK_BOX(vb), b->head, FALSE, FALSE, 0);
    b->area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(b->area, TRUE);
    gtk_widget_add_events(b->area, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(b->area, "expose-event", G_CALLBACK(on_area_expose), b);
    g_signal_connect(b->area, "button-press-event", G_CALLBACK(on_press), b);
    g_signal_connect(b->area, "motion-notify-event", G_CALLBACK(on_motion), b);
    g_signal_connect(b->area, "leave-notify-event", G_CALLBACK(on_leave), b);
    b->sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(b->sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(b->sc), GTK_SHADOW_IN);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(b->sc), b->area);
    g_signal_connect(gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(b->sc)), "value-changed",
                     G_CALLBACK(on_hscroll), b);
    g_signal_connect(b->sc, "size-allocate", G_CALLBACK(on_sc_size), b);
    gtk_box_pack_start(GTK_BOX(vb), b->sc, TRUE, TRUE, 0);
    return vb;
}

void boards_refresh(App *a)
{
    for (int m = 0; m < BOARD_N; m++) {
        Board *b = &boards[m];
        if (!b->area) continue;
        b->hover = -1;
        resize(b);
        GtkAdjustment *v = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(b->sc));
        /* la agenda empieza en el anochecer (el primer objeto), no en la tarde */
        double y = 0;
        if (m == BOARD_AGENDA && a->rep->nobj) {
            double first = a->rep->to;
            for (int i = 0; i < a->rep->nobj; i++)
                if (a->rep->obj[i].cat != CAT_SUN && a->rep->obj[i].from < first) first = a->rep->obj[i].from;
            for (int i = 0; i < a->rep->nsamples; i++)
                if (a->rep->sun_alt[i] < -6) { first = fmin(first, a->rep->t[i]); break; }
            y = fmax(0, y_of(a->rep, first) - 30);
        }
        gtk_adjustment_set_value(v, y);
        gtk_adjustment_set_value(gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(b->sc)), 0);
        gtk_widget_queue_draw(b->area);
        gtk_widget_queue_draw(b->head);
    }
}

void boards_select(App *a, int obj)
{
    a->sel_obj = obj >= 0 && obj < a->rep->nobj ? obj : -1;
    for (int m = 0; m < BOARD_N; m++)
        if (boards[m].area) gtk_widget_queue_draw(boards[m].area);
    nightview_obj_changed(a);
}
