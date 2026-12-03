/* Eclipses de Sol con los elementos besselianos del Five Millennium Canon (Espenak y Meeus, NASA GSFC), 2000–2100,
 * leídos de DATADIR/eclipse/besselian.csv. Es el método clásico (Explanatory Supplement): la sombra de la Luna sobre el
 * plano fundamental, con polinomios en horas desde t0 (TDT), y el observador proyectado sobre ese plano. Portado de
 * Ephem Calc (Eclipses.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_SOLECL_H
#define EP_SOLECL_H

typedef struct {
    int    year, month, day;
    char   type;              /* 'T' total, 'A' anular, 'H' híbrido, 'P' parcial */
    double dt;                /* TT − UT (s) */
    double jd_ge;             /* máximo general (JD, TDT) */
    double t0;                /* hora de t = 0 (TDT) */
    double x[4], y[4], d[3], mu[3], l1[3], l2[3];
    double tanf1, tanf2, tmin, tmax;
    double gamma, magnitude, lat_ge, lon_ge, path_width, duration_s;
    int    saros;
    double jd0;               /* JD (TDT) de t = 0 */
} SolEclipse;

int  solecl_load(const char *path, char *err, int errlen);
int  solecl_count(void);
const SolEclipse *solecl_at(int i);

/* JD UTC del máximo general. */
double solecl_greatest(const SolEclipse *e);
/* JD UTC de la hora t (horas desde t0). */
double solecl_jd(const SolEclipse *e, double t);

typedef struct { double jd, sun_alt, sun_az; int ok; } SolContact;

/* Lo que ve un observador (latitud, longitud Este en grados, altura en m). */
typedef struct {
    SolContact c1, c2, max, c3, c4;   /* ok = 0 si ese contacto no ocurre */
    double magnitude;                 /* fracción del diámetro del Sol cubierta en el máximo */
    double obscuration;               /* fracción del área */
    char   central;                   /* 'T' o 'A' si el sitio está en la franja; 0 si no */
    double duration_s;                /* de la totalidad o la anularidad */
    double ratio, position_angle;     /* diámetros Luna/Sol; ángulo de posición de la Luna desde el Sol (°) */
} SolLocal;

/* 1 si la penumbra pasa por el sitio (aunque sea con el Sol bajo el horizonte). */
int    solecl_local(const SolEclipse *e, double lat, double lon, double height, SolLocal *out);
/* Alguna fase con el Sol sobre el horizonte. */
int    solecl_local_visible(const SolLocal *l);
/* La mayor magnitud vista desde el sitio con el Sol sobre el horizonte (0 si nada). */
double solecl_max_visible_mag(const SolEclipse *e, double lat, double lon);

/* Lo que ve el observador a la hora t (horas desde t0): para seguir el eclipse minuto a minuto. */
typedef struct {
    double jd;                        /* JD UTC */
    double magnitude;                 /* ≤ 0: todavía (o ya) sin eclipse */
    double obscuration;
    double ratio;                     /* diámetros Luna/Sol */
    double sep;                       /* distancia entre los centros, en radios del Sol */
    double position_angle;            /* de la Luna desde el Sol (°) */
    double sun_alt, sun_az;
} SolView;
void   solecl_view(const SolEclipse *e, double t, double lat, double lon, double height, SolView *v);

/* El borde de la penumbra (umbra = 0) o de la umbra (umbra = 1) sobre la Tierra a la hora t, en n puntos: lat y lon NAN
 * donde el borde cae fuera de la Tierra. Devuelve cuántos caen sobre ella. */
int    solecl_outline(const SolEclipse *e, double t, int umbra, int n, double *lat, double *lon);

/* Fracción del disco de radio rs tapada por otro de radio rm con los centros a d. */
double ecl_obscuration(double d, double rs, double rm);

/* Un punto del plano fundamental (x, y) en la Tierra a la hora t: latitud y longitud Este (°). 0 si cae fuera. */
int    solecl_on_earth(const SolEclipse *e, double t, double x, double y, double *lat, double *lon);
/* La línea central a la hora t (0 si no toca la Tierra o el eclipse es parcial). */
int    solecl_center(const SolEclipse *e, double t, double *lat, double *lon);

#endif
