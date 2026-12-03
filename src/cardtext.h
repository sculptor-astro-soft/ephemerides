/* Ephemerides — las fichas de un plan en palabras (traducidas), para la ventana y la línea de comandos.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_CARDTEXT_H
#define EP_CARDTEXT_H

#include <glib.h>
#include "../core/forecast.h"
#include "../core/planner.h"

/* El título: "La Luna", "Júpiter", "Cúmulos abiertos (8)", "Conjunción de la Luna y Antares"… */
void card_title(const PlReport *r, const PlCard *c, char *out, size_t n);
/* Una línea con lo esencial. */
void card_summary(const PlReport *r, const PlCard *c, char *out, size_t n);
/* El detalle, en varias líneas; con markup = 1, con marcas de Pango (<b>, <i>). */
void card_detail(const PlReport *r, const PlCard *c, GString *out, int markup);

/* Los objetos de las vistas de la noche. */
void card_inst_name(const PlReport *r, int j, char *out, size_t n);          /* "Binoculares 10×50", "Kasai 80 mm" */
void card_obj_name(const PlReport *r, const PlObject *o, char *out, size_t n);
void card_obj_sub(const PlReport *r, const PlObject *o, char *out, size_t n); /* una línea corta: "mag 6.5 · fácil" */
void card_obj_detail(const PlReport *r, const PlObject *o, GString *out, int markup);
const char *card_difficulty_name(int d);

/* El nombre de un cuerpo o estrella de las conjunciones ("moon", "Antares"…), traducido. */
const char *card_body_name(const char *key);

/* El pronóstico a la hora jd en una línea ("" si no hay datos). */
void card_forecast_line(const Forecast *f, double jd, char *out, size_t n);
/* Un resumen del pronóstico de toda la noche (nubes, rocío, viento, seeing), en varias líneas. */
void card_forecast_summary(const PlReport *r, const Forecast *f, GString *out, int markup);
/* El Sol del día con los datos de la NOAA. */
void card_solar_summary(const FcSolar *s, GString *out, int markup);

#endif
