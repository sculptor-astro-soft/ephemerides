/* Ephemerides — las tres vistas de la noche de un plan, dibujadas con Cairo:
 *  - La noche: una agenda con las horas hacia abajo y una columna por tipo; cada objeto es un bloque desde que está
 *    bien ubicado hasta que deja de estarlo, y los que coinciden van lado a lado (como un calendario).
 *  - Por instrumento: un tablero con una columna por lo que se lleva esa noche (a simple vista, binoculares,
 *    telescopios); cada objeto está en todos los que le sirven, en orden horario.
 *  - Por tipo: un tablero con una columna por tipo de objeto, en orden horario.
 * Al elegir un bloque o una tarjeta, su detalle va abajo y su ventana se marca en la franja.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_NIGHTBOARDS_H
#define EP_NIGHTBOARDS_H

#include "app.h"

typedef enum { BOARD_AGENDA, BOARD_INSTRUMENT, BOARD_TYPE, BOARD_N } BoardMode;

/* Una vista: el encabezado de columnas fijo y el cuerpo con barras de desplazamiento. */
GtkWidget *boards_build(App *a, BoardMode mode);
/* Después de armar la noche: vuelve a dibujar las tres y lleva el desplazamiento al comienzo. */
void boards_refresh(App *a);
/* Elegir un objeto (−1 ninguno) desde afuera (teclas, la franja). */
void boards_select(App *a, int obj);

#endif
