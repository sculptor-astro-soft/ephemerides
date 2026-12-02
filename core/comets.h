/* Ephemerides — cometas con los elementos orbitales del Minor Planet Center (CometEls.txt): la posición por la órbita
 * (elíptica, parabólica o hiperbólica) y la magnitud con la absoluta y la pendiente del MPC (m = H + 5 log Δ +
 * 2.5 K log r). El Comets.kt de Star Planner, con la Tierra de VSOP87A.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_COMETS_H
#define EP_COMETS_H

typedef struct {
    char   name[64];
    double tp;                      /* paso por el perihelio (JD, TT) */
    double q, e, w, node, inc;      /* UA; °, eclíptica y equinoccio J2000 */
    double h, k;                    /* magnitud absoluta y pendiente; h = 99 si no se sabe */
} Comet;

typedef struct {
    const Comet *c;
    double ra, dec;                 /* J2000, astrométricas (°) */
    double r, delta, mag, elongation;
} CometSeen;

/* Lee CometEls.txt. Cuántos; −1 si no se pudo abrir. */
int  comets_load(const char *path);
int  comets_count(void);
const Comet *comets_at(int i);
void comets_free(void);
/* Cuántos cometas tiene un archivo (para validarlo). */
int  comets_count_file(const char *path);

/* Heliocéntrica eclíptica J2000 (UA) a jde (TT). */
void comets_helio(const Comet *c, double jde, double out[3]);
/* Dónde se ve desde la Tierra en jd_utc; 0 si no se pudo calcular. */
int  comets_seen(const Comet *c, double jd_utc, CometSeen *out);
/* Con cola probable: a menos de unas 2 UA del Sol. */
int  comets_tail(const CometSeen *s);

#endif
