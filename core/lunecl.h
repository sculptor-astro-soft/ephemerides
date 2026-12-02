/* Eclipses de Luna: la Luna contra la sombra de la Tierra, con el Sol y la Luna del motor preciso (VSOP87A y ELP/MPP02)
 * y el agrandamiento de la sombra de Danjon (1/85 de la paralaje de la Luna), como en el Astronomical Almanac. Es el
 * método de Phenomena.kt (Star Planner y Ephem Calc) sobre el motor de esta app.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_LUNECL_H
#define EP_LUNECL_H

typedef enum { LUNECL_PENUMBRAL, LUNECL_PARTIAL, LUNECL_TOTAL } LunEclKind;

typedef struct {
    LunEclKind kind;
    double max;                       /* JD UTC del máximo */
    double umbral_mag, penumbral_mag; /* la umbral es negativa en un eclipse penumbral */
    /* contactos (JD UTC; NAN si no ocurren): penumbra P1/P4, umbra U1/U4, totalidad U2/U3 */
    double p1, u1, u2, u3, u4, p4;
} LunEclipse;

/* La Luna frente a la sombra: desplazamientos al este y al norte del centro de la sombra y radios (′). */
typedef struct { double east, north, umbra, penumbra, moon_r; } LunEclGeometry;

/* Un eclipse con el máximo a menos de un día de jd; 1 si lo hay. */
int  lunecl_around(double jd, LunEclipse *out);
/* Los eclipses entre from y to (JD UTC), revisando cada Luna llena; devuelve cuántos escribió (a lo sumo max). */
int  lunecl_between(double from, double to, LunEclipse *out, int max);
void lunecl_geometry(double jd, LunEclGeometry *out);

#endif
