/* Reducciones para el trabajo fino (ocultaciones, contactos): escalas de tiempo, precesión (IAU 1976) y nutación
 * (términos principales), rotación de la Tierra, aberración anual y tiempo de luz. Sirven a las centésimas de
 * segundo de arco donde importa (la Luna contra la estrella) y a unos metros sobre el terreno. Las posiciones
 * van en el ecuador y el equinoccio verdaderos de la fecha; las longitudes, en radios ecuatoriales terrestres.
 * Portadas de Ephem Calc (Precise.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_PRECISE_H
#define EP_PRECISE_H

#include <math.h>
#include "vsop.h"

#define PR_AS   (M_PI / 648000.0)
#define PR_D2R  (M_PI / 180.0)
#define PR_A_E  6378.137                 /* WGS 84 (km) */
#define PR_F_E  (1 / 298.257223563)
#define PR_C_KMS 299792.458
#define PR_AU_KM 149597870.7
#define PR_K_MOON 0.2725076              /* radio lunar en radios terrestres (IAU) */
#define PR_OMEGA 7.292115e-5             /* rotación de la Tierra (rad/s) */

/* UT1 − UTC (s). El IERS lo mantiene en ±0.9 s; 0 cuesta a lo sumo unos metros de rotación. */
extern double pr_dut1;

static inline double pr_dot(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline double pr_len(const double *a) { return sqrt(pr_dot(a, a)); }
static inline void pr_unit(const double *a, double *o) { double r = pr_len(a); o[0] = a[0] / r; o[1] = a[1] / r; o[2] = a[2] / r; }
static inline void pr_scale(const double *a, double k, double *o) { o[0] = a[0] * k; o[1] = a[1] * k; o[2] = a[2] * k; }
static inline void pr_sub(const double *a, const double *b, double *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }

/* Eclíptica J2000 → ecuador J2000 (ICRS). */
void   pr_ecl_to_eq(const double v[3], double out[3]);
/* Nutación en longitud y oblicuidad y oblicuidad media de la fecha (rad), términos principales (≈ 0.5″). */
void   pr_nutation(double t, double *dpsi, double *deps, double *eps0);
/* Ecuador medio J2000 → ecuador y equinoccio verdaderos de t (siglos de TT). */
void   pr_to_date(const double v[3], double t, double out[3]);
/* Ecuador verdadero de la fecha → eclíptica de la fecha: longitud y latitud (rad). */
void   pr_ecliptic_of_date(const double v[3], double t, double *lon, double *lat);
/* Tiempo sidéreo aparente de Greenwich (rad), con UT1 = UTC + pr_dut1. */
double pr_gast(double jd_utc);

/* Velocidad heliocéntrica de la Tierra (km/s, ecuador J2000) a t siglos de TT. */
void   pr_earth_velocity(double t, double out[3]);
/* Una dirección desplazada por la aberración de un observador que se mueve a v (km/s). Unitaria. */
void   pr_aberrate(const double u[3], const double v[3], double out[3]);

/* Cuerpos aparentes geocéntricos, en el ecuador verdadero de la fecha. vel: pr_earth_velocity; frame: el instante
 * (siglos de TT) de la matriz de precesión y nutación, que cambia centésimas de segundo de arco en un día. */
void   pr_moon(double jd_utc, const double vel[3], double frame, double out[3]);              /* radios terrestres */
void   pr_planet(VsopBody b, double jd_utc, const double vel[3], double frame, double out[3]); /* radios terrestres */
/* El Sol: dirección unitaria y, si r_au no es NULL, su distancia (UA). */
void   pr_sun(double jd_utc, double frame, double out[3], double *r_au);
/* Una estrella de catálogo (ICRS, época J2000, movimiento propio en mas/año, μα* con cos δ). Unitaria. */
void   pr_star(double ra, double dec, double pm_ra, double pm_dec, double jd_utc, const double vel[3], double frame,
               double out[3]);

/* Posición geocéntrica de un sitio (radios terrestres, ecuador verdadero) al tiempo sidéreo gast;
 * latitud y longitud en grados (Este positiva), altura en metros sobre el elipsoide. */
void   pr_site(double lat, double lon, double height, double gast, double out[3]);
/* La vertical local (geodésica) de un sitio, unitaria. */
void   pr_up(double lat, double lon, double gast, double out[3]);
/* Altura (°) de la dirección d vista según la vertical up (sin refracción). */
double pr_altitude(const double d[3], const double up[3]);
/* Ascensión recta y declinación (rad) de un vector. */
void   pr_radec(const double v[3], double *ra, double *dec);
/* Ángulo de posición (°, desde el norte por el este) de la dirección b vista desde a. */
double pr_position_angle(const double a[3], const double b[3]);
/* Ángulo entre dos direcciones (rad), bien condicionado para ángulos chicos. */
double pr_angle(const double a[3], const double b[3]);

#endif
