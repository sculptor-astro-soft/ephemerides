/* La Tierra y los planetas de VSOP87A (Bretagnon y Francou 1988): coordenadas rectangulares heliocéntricas en la
 * eclíptica y el equinoccio J2000 (UA). Truncada para 1900–2100 por tools/vsop_trim.py (contra la serie completa,
 * las direcciones geocéntricas valen 0.07″) y leída de DATADIR/planets/vsop87a.txt. Portada de Ephem Calc (Vsop.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_VSOP_H
#define EP_VSOP_H

typedef enum {
    VSOP_MERCURY, VSOP_VENUS, VSOP_EARTH, VSOP_MARS, VSOP_JUPITER, VSOP_SATURN, VSOP_URANUS, VSOP_NEPTUNE, VSOP_N
} VsopBody;

int  vsop_load(const char *path, char *err, int errlen);
int  vsop_loaded(void);
void vsop_free(void);

/* "mercury" … "neptune", como en el archivo. */
const char *vsop_name(VsopBody b);

/* Posición heliocéntrica (UA, eclíptica J2000) a tm milenios julianos de TDB desde J2000.0. */
void vsop_helio(VsopBody b, double tm, double out[3]);

#endif
