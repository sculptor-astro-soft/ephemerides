/* Ephemerides — lo que se calcula de entrada para el sitio, como en Ephem Calc: los eclipses de Sol y de Luna de los
 * próximos años, con cómo se ven desde ahí.
 * - De Sol: «visible desde tu sitio» (alguna fase con el Sol arriba), «visible cerca» (el más cercano a menos de
 *   3000 km donde se ve, con la distancia, el rumbo y la magnitud) o «no visible desde tu región».
 * - De Luna: visible si la Luna está sobre el horizonte durante la fase umbral (o la penumbral, si es penumbral).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_OUTLOOK_H
#define EP_OUTLOOK_H

#include "ephem.h"
#include "lunecl.h"
#include "solecl.h"

typedef enum { OUT_SOLAR, OUT_LUNAR } OutKind;
typedef enum { VIS_SITE, VIS_NEAR, VIS_NONE } OutVisibility;

typedef struct {
    OutKind kind;
    double  jd;                 /* máximo general (UTC) */
    OutVisibility vis;
    /* de Sol */
    const SolEclipse *sol;
    SolLocal local;
    int      local_ok;          /* la penumbra pasa por el sitio */
    double   near_km, near_bearing, near_mag;   /* con VIS_NEAR */
    /* de Luna */
    LunEclipse lun;
    double   moon_up_from, moon_up_to;          /* la parte de la fase principal con la Luna arriba (NAN si nada) */
    double   moon_alt_max;      /* altura de la Luna en el máximo */
    int      penumbral_only;    /* de un eclipse umbral solo se ve algo de la fase penumbral (VIS_NONE) */
} OutEclipse;

/* Los eclipses entre from y to (JD UTC) en orden; devuelve cuántos (a lo sumo max). */
int  outlook_eclipses(const EpSite *s, double from, double to, OutEclipse *out, int max);
/* Un eclipse de Sol: dónde se ve más cerca del sitio. */
void outlook_solar(const EpSite *s, const SolEclipse *e, OutEclipse *o);
void outlook_lunar(const EpSite *s, const LunEclipse *e, OutEclipse *o);

#endif
