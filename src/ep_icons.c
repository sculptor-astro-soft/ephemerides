/* Ephemerides — íconos de la barra, dibujados con Cairo en 24×24 según el criterio común de la familia
 * (sculptor_icons.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "ep_icons.h"
#include "sculptor_icons.h"

#include <math.h>

#define INK 0.1, 0.1, 0.15

static void disk(cairo_t *cr, double x, double y, double r)
{
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
}

/* Esta noche: una hoja de almanaque con una Luna creciente. */
static void icon_tonight(cairo_t *cr)
{
    cairo_rectangle(cr, 3.5, 4.5, 17, 16);
    cairo_set_source_rgb(cr, 0.97, 0.97, 0.95);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_rectangle(cr, 3.5, 4.5, 17, 4);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, INK);
    for (int i = 0; i < 2; i++) {
        cairo_move_to(cr, 8 + 8 * i, 2.5);
        cairo_line_to(cr, 8 + 8 * i, 6.5);
    }
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    /* la Luna: disco oscuro menos otro corrido */
    disk(cr, 12, 14.5, 4.6);
    cairo_set_source_rgb(cr, 0.95, 0.5, 0.1);
    cairo_fill(cr);
    disk(cr, 14.2, 13.6, 4.2);
    cairo_set_source_rgb(cr, 0.97, 0.97, 0.95);
    cairo_fill(cr);
}

/* El sitio: un alfiler sobre el horizonte. */
static void icon_site(cairo_t *cr)
{
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.2);
    cairo_move_to(cr, 2, 20.5);
    cairo_line_to(cr, 22, 20.5);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 12, 19.5);
    cairo_curve_to(cr, 9, 14, 6.5, 11.5, 6.5, 8.5);
    cairo_arc(cr, 12, 8.5, 5.5, M_PI, 2 * M_PI);
    cairo_curve_to(cr, 17.5, 11.5, 15, 14, 12, 19.5);
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.95, 0.5, 0.1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_stroke(cr);
    disk(cr, 12, 8.5, 2);
    cairo_set_source_rgb(cr, 0.97, 0.97, 0.95);
    cairo_fill(cr);
}

/* Visión nocturna: el mismo dibujo en toda la familia. */
static void icon_night(cairo_t *cr)
{
    cairo_set_source_rgb(cr, 0.75, 0.05, 0.05);
    disk(cr, 12, 12, 8.5);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.1, 0, 0);
    disk(cr, 15.5, 9.5, 7);
    cairo_fill(cr);
}

void ep_icons_init(void)
{
    static const SculptorIcon I[] = {
        { "ep-tonight", icon_tonight }, { "ep-site", icon_site }, { "ep-night", icon_night },
    };
    sculptor_icons_add(I, (int)G_N_ELEMENTS(I));
}
