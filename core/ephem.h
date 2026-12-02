/* Ephemerides — el cielo de la noche desde el sitio: Sol, Luna, planetas, salidas y puestas, crepúsculos, fase y
 * libración de la Luna, Júpiter con sus lunas y los anillos de Saturno.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Une el Ephem.kt de Star Planner y de Ephem Calc (que eran iguales) con el motor preciso de Ephem Calc:
 * - el Sol y los planetas salen de VSOP87A y la Luna de ELP/MPP02, con precesión, nutación, aberración y tiempo
 *   de luz (core/precise): décimas de segundo de arco, donde Ephem.kt usaba Meeus cap. 47 (~10″) y los elementos
 *   keplerianos del JPL (minutos de arco);
 * - la libración (Meeus cap. 53, parte óptica), los anillos de Saturno (cap. 45), Júpiter y sus lunas (caps. 43 y
 *   44, baja precisión), las magnitudes (cap. 41) y las salidas y puestas son los de Ephem.kt.
 * Hay que cargar las series antes (ep_load).
 */
#ifndef EP_EPHEM_H
#define EP_EPHEM_H

#include "precise.h"

typedef enum {
    EP_SUN, EP_MOON, EP_MERCURY, EP_VENUS, EP_MARS, EP_JUPITER, EP_SATURN, EP_URANUS, EP_NEPTUNE, EP_NBODY
} EpBody;

/* El nombre en español, sin traducir (para la interfaz: _(ep_body_name(b))). */
const char *ep_body_name(EpBody b);
/* "sun", "moon", "mercury"…: para archivos y la línea de comandos. */
const char *ep_body_key(EpBody b);
int         ep_body_from_key(const char *key);

/* El observador. Latitud y longitud en grados (Este positiva), altura en metros. La hora local: el huso con nombre
 * tz_name ("America/Montevideo") si lo hay; si no, tz_hours (la diferencia con UTC), o la del sistema si es NAN. */
typedef struct {
    char   name[64];
    double lat, lon, height;
    double tz_hours;
    char   tz_name[48];
} EpSite;

/* La diferencia de la hora local del sitio con UTC (horas) en jd_utc. */
double ep_site_offset(const EpSite *s, double jd_utc);

/* Lee la Luna, los planetas y los segundos intercalares (core/datasets: la copia del usuario o la de DATADIR). 1 si
 * se pudo. */
int  ep_load(const char *datadir, char *err, int errlen);

/* Dónde está un cuerpo, visto desde el sitio. */
typedef struct {
    double ra, dec;       /* topocéntricas, ecuador verdadero de la fecha (°) */
    double alt, az;       /* altura geométrica (sin refracción) y acimut desde el norte por el este (°) */
    double dist_km;       /* distancia desde el sitio */
    double geo[3];        /* geocéntrico aparente, ecuador de la fecha, radios terrestres (el Sol: dirección × UA) */
} EpPos;

void   ep_position(EpBody b, double jd_utc, const EpSite *s, EpPos *out);
/* Solo la altura geométrica (°): lo que usan las salidas, las puestas y la franja de las horas. */
double ep_altitude(EpBody b, double jd_utc, const EpSite *s);

/* Refracción (°) que se suma a una altura geométrica (Saemundsson). */
double ep_refraction(double alt);
/* Punto cardinal de un acimut: "N", "NNE"…; en español O por W. */
const char *ep_compass(double az, int spanish);

/* ------------------------------------------------------------------ la Luna */
typedef struct {
    double fraction;      /* iluminada, 0–1 */
    int    waxing;
    double phase_angle;   /* ° */
    double elongation;    /* ° */
    double age;           /* días desde la Luna nueva (aproximada por la elongación) */
} EpMoonPhase;

void ep_moon_phase(double jd_utc, EpMoonPhase *out);

/* Libración óptica y el Sol sobre la Luna (Meeus cap. 53). l, b: longitud y latitud selenográficas del centro del
 * disco; colongitude: colongitud del Sol; b0: latitud selenográfica del Sol (°). */
typedef struct { double l, b, colongitude, b0; } EpLibration;

void   ep_libration(double jd_utc, EpLibration *out);
/* Altura del Sol (°) sobre un punto de la Luna (latitud y longitud selenográficas, Este positiva). */
double ep_sun_on_moon(const EpLibration *lib, double lat, double lon);

/* ------------------------------------------------------------------ los planetas */
typedef struct {
    EpBody body;
    double lon, lat;          /* eclípticas geocéntricas de la fecha (°) */
    double delta, r, r_earth; /* planeta–Tierra, planeta–Sol, Tierra–Sol (UA) */
    double phase_angle;       /* ° */
    double elongation;        /* ° */
    double fraction;          /* iluminada */
    double diameter;          /* diámetro ecuatorial aparente (″) */
    double magnitude;
    double t;                 /* siglos de TT desde J2000 */
} EpPlanet;

void ep_planet(EpBody b, double jd_utc, EpPlanet *out);

/* Los anillos de Saturno (Meeus cap. 45): b, inclinación hacia la Tierra (°, + = cara norte); a, b_axis: ejes mayor
 * y menor del borde exterior del anillo A (″, ejes enteros). */
typedef struct { double b, a, b_axis; } EpRings;

void ep_saturn_rings(const EpPlanet *saturn, EpRings *out);

/* Una luna galileana vista desde la Tierra: x en radios de Júpiter hacia el oeste (+) o el este (−), y hacia el norte. */
typedef struct {
    double x, y;
    int front;        /* entre Júpiter y nosotros */
    int transit, occulted, shadow_on_disk, eclipsed;
} EpGalilean;

/* Meridianos centrales (Sistemas I y II, °), inclinación del ecuador de Júpiter y las cuatro lunas (Ío … Calisto). */
typedef struct { double omega1, omega2, de; EpGalilean moons[4]; } EpJupiter;

void ep_jupiter(double jd_utc, EpJupiter *out);

/* ------------------------------------------------------------------ salidas, puestas y la noche */
typedef double (*EpFunc)(double jd, void *data);

/* Instantes en que f cruza h0 entre from y to (pasos de step días, refinados a ~0.1 s). rising[i] = 1 si sube.
 * Devuelve cuántos encontró (a lo sumo max). */
int ep_crossings(EpFunc f, void *data, double h0, double from, double to, double step, double *at, int *rising, int max);

/* Los eventos de una noche, del mediodía local de la fecha de la tarde al mediodía siguiente. NAN = no ocurre. */
typedef struct {
    double from, to;
    double sunset, civil_dusk, nautical_dusk, astro_dusk;
    double astro_dawn, nautical_dawn, civil_dawn, sunrise;
    double moonrise, moonset;
} EpNight;

/* La noche que contiene jd_utc (antes del mediodía local pertenece a la noche anterior). */
void   ep_night(double jd_utc, const EpSite *s, EpNight *out);
/* Mediodía local (como JD UTC) de la fecha de la tarde de jd_utc. */
double ep_evening_noon(double jd_utc, const EpSite *s);

typedef enum { EP_SKY_DAY, EP_SKY_CIVIL, EP_SKY_NAUTICAL, EP_SKY_ASTRONOMICAL, EP_SKY_DARK } EpSky;
EpSky  ep_sky_of(double sun_alt);

/* Salida, tránsito (culminación superior) y puesta de un cuerpo en la noche [from, to]; NAN si no ocurre.
 * h0: altura del cruce (−0.5667 para una estrella o un planeta con refracción). */
void   ep_rise_transit_set(EpBody b, const EpSite *s, double from, double to, double h0,
                           double *rise, double *transit, double *set, double *transit_alt);

/* Longitud eclíptica del Sol referida a J2000 (°): así se tabulan las lluvias de meteoros. */
double ep_solar_longitude_j2000(double jd_utc);

/* ------------------------------------------------------------------ objetos fijos */
/* Para muchas posiciones de catálogo (J2000) en un mismo instante: la precesión y la nutación a la fecha y la vertical
 * del sitio, calculadas una vez. Sin aberración ni movimiento propio (≲ 20″): alcanza para alturas y horarios. */
typedef struct { double m[3][3], up[3], east[3], north[3]; double jd; } EpFrame;

void ep_frame(double jd_utc, const EpSite *s, EpFrame *f);
/* Altura geométrica y acimut (°) de una posición J2000 (°). az puede ser NULL. */
void ep_frame_altaz(const EpFrame *f, double ra, double dec, double *alt, double *az);

/* Separación angular entre dos posiciones ecuatoriales (°). */
double ep_separation(double ra1, double dec1, double ra2, double dec2);
/* Qué tanto mira a la Tierra un punto de la Luna: 1 en el centro del disco, 0 en el limbo, negativo detrás. */
double ep_moon_facing(const EpLibration *lib, double lat, double lon);
/* Ángulo de posición (°) del limbo iluminado de un cuerpo: hacia el Sol, desde el norte por el este. */
double ep_bright_limb(EpBody b, double jd_utc);
/* Semidiámetro del Sol (°) y distancia Tierra–Sol (UA). */
double ep_sun_semidiameter(double jd_utc, double *r_au);

#endif
