/* Ephemerides — la noche de un plan ya calculada, en JSON, para otras apps de la suite (Observatorium la muestra como
 * guía de la bitácora). El plan guarda solo lo que se eligió; esto es lo que resulta: cada objeto con su ventana.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_PLANJSON_H
#define EP_PLANJSON_H

#include "../core/planner.h"

/* { "format": "sculptor-night-plan", "version": 1, "id", "name", "date" (la tarde de la noche), "place", "lat", "lon",
 *   "elev", "tz", "organizer", "from", "to",
 *   "instruments": [ { "kind": "eye" | "binoculars" | "telescope", "name", "label" } ],
 *   "objects": [ { "id", "category", "object", "name", "detail", "from", "to", "best", "difficulty", "instruments": [0, 2] } ] }
 * Las horas, en ms desde 1970 (UTC). "id" y "category" no se traducen; "object", el nombre corto, y lo demás, sí.
 * path "-": a la salida. Se escribe en un temporal y se renombra. 1 si se pudo. */
int planjson_write(const EpPlan *p, const PlReport *r, const char *path);

#endif
