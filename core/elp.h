/* La Luna de ELP/MPP02 (Chapront y Francou 2003, A&A 404, 735), con los parámetros ajustados a DE405/DE406,
 * según la versión en C++ de Yuk Tung Liu. La serie está truncada para 1900–2100 por tools/elp_trim.py
 * (2569 de 35901 términos; contra la serie completa, a lo sumo 0.07″ en longitud, 0.03″ en latitud y 0.5 km
 * en distancia) y se lee de DATADIR/moon/elpmpp02.txt. Portada de Ephem Calc (Elp.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_ELP_H
#define EP_ELP_H

/* Lee la serie; 1 si se pudo. Si no, err dice por qué. */
int  elp_load(const char *path, char *err, int errlen);
int  elp_loaded(void);
void elp_free(void);

/* Posición geocéntrica de la Luna (km), en la eclíptica y el equinoccio medios de J2000, a t siglos julianos de
 * TDB (≈ TT) desde J2000.0. Geométrica: sin tiempo de luz ni aberración. */
void elp_position(double t, double out[3]);

#endif
