/* Ephemerides — cómo se ve un plan en la barra de la izquierda: una hoja de calendario con el día, el nombre, el
 * horario, el lugar y los íconos de lo que tiene la noche (la fase de la Luna, planetas, cielo profundo, dobles,
 * meteoros, fenómenos, cometas, el Sol), como en Star Planner. Las filas de año son un título.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_PLANCELL_H
#define EP_PLANCELL_H

#include <gtk/gtk.h>

/* Propiedades: "plan" (const EpPlan *, NULL en una fila de año), "title" (el texto de una fila de año), "south-up". */
GtkCellRenderer *plan_cell_new(void);

#endif
