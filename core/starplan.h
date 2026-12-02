/* Ephemerides — el archivo .starplan de Star Planner: un ZIP con manifest.json ({"format": "starplan", "version": 1})
 * y plan.json. Quien lo abre recalcula la misma noche con el equipo del organizador, en el teléfono o en el escritorio.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_STARPLAN_H
#define EP_STARPLAN_H

#include "plan.h"

/* Lee un .starplan. 1 si se pudo; si no, err. */
int starplan_read(const char *path, EpPlan *p, char *err, int errlen);
/* Escribe un .starplan (comprimido con deflate, como los de Android). 1 si se pudo. */
int starplan_write(const EpPlan *p, const char *path, char *err, int errlen);

#endif
