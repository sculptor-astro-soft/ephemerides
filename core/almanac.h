/* Ephemerides — los momentos del calendario (estaciones, perihelio y afelio, fases de la Luna, máximas elongaciones,
 * oposiciones) y los fenómenos de una noche (la Gran Mancha Roja y las lunas de Júpiter, conjunciones, lluvias de
 * meteoros). El Almanac y el Phenomena de Star Planner sobre el motor preciso. Tiempos en JD UTC.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_ALMANAC_H
#define EP_ALMANAC_H

#include "ephem.h"
#include "catalogs.h"

/* ------------------------------------------------------------------ el calendario */
typedef enum {
    ALM_MARCH_EQUINOX, ALM_JUNE_SOLSTICE, ALM_SEPTEMBER_EQUINOX, ALM_DECEMBER_SOLSTICE, ALM_PERIHELION, ALM_APHELION,
    ALM_NEW_MOON, ALM_FIRST_QUARTER, ALM_FULL_MOON, ALM_LAST_QUARTER
} AlmKind;

typedef struct { AlmKind kind; double jd; double value; } AlmMoment;   /* value: la distancia (UA) en perihelio y afelio */

/* Los momentos entre from y to, en orden. Cuántos (a lo sumo max). */
int alm_moments(double from, double to, AlmMoment *out, int max);
const char *alm_kind_name(AlmKind k);    /* "Equinoccio de marzo"… para _() */

/* La máxima elongación de Mercurio o Venus más cercana a around, dentro de ±days días: 1 si hay. east: al este
 * del Sol (de tarde). */
typedef struct { double jd, angle; int east; } AlmElongation;
int alm_greatest_elongation(EpBody b, double around, int days, AlmElongation *out);

/* La oposición de un planeta exterior más cercana a around (±70 días), o NAN si no la hay. */
double alm_opposition(EpBody b, double around);

/* ------------------------------------------------------------------ Júpiter */
/* La longitud de la Gran Mancha Roja en el Sistema II: la de referencia (91° el 1-jun-2026, Sky & Telescope, con
 * +2°/mes) o la de la tabla de JUPOS si se cargó (phen_grs_load). */
typedef struct { double ref_jd, ref_lon, drift; char source[32]; } PhenGrs;

void   phen_grs_model(PhenGrs *out);
double phen_grs_longitude(double jd);
/* Lee la tabla de Bill Gray (projectpluto.com/grs_lon.txt: "AAAA MM DD Lon…"). 1 si sirvió; now: para descartar
 * líneas extrapoladas a futuro. Queda en uso hasta la próxima carga. expires: la última medida + 60 días. */
int    phen_grs_parse(const char *path, double now, PhenGrs *out, double *expires);
int    phen_grs_load(const char *path, double now);

/* Los pasos de la Mancha por el meridiano central entre from y to. Cuántos. */
int phen_grs_transits(double from, double to, double grs_lon, double *out, int max);

typedef enum {
    JUP_TRANSIT_START, JUP_TRANSIT_END, JUP_SHADOW_START, JUP_SHADOW_END, JUP_OCC_START, JUP_OCC_END,
    JUP_ECL_START, JUP_ECL_END
} JupKind;

typedef struct { double jd; int moon; JupKind kind; } JupEvent;

/* Tránsitos, sombras, ocultaciones y eclipses de las lunas galileanas (pasos de 2 min). Cuántos. */
int phen_jupiter_events(double from, double to, JupEvent *out, int max);
const char *phen_jup_kind_name(JupKind k);   /* "empieza el tránsito"… para _() */
const char *phen_moon_name(int i);           /* "Ío"… */

/* ------------------------------------------------------------------ conjunciones */
/* Un cuerpo o estrella brillante para las conjunciones: nombre (sin traducir) y posición topocéntrica. */
typedef struct {
    char a[16], b[16];
    double jd, sep;          /* el acercamiento máximo (°) */
    int occultation;
} PhenConj;

/* Los acercamientos de la Luna, los planetas y unas estrellas brillantes entre from y to vistos desde el sitio:
 * hasta 5° Luna–planeta, 2.5° Luna–estrella, 3° entre planetas, 1.5° planeta–estrella. Cuántos. */
int phen_conjunctions(double from, double to, const EpSite *s, PhenConj *out, int max);
/* La altura (°) de uno de esos cuerpos por su nombre. */
double phen_body_altitude(const char *name, double jd, const EpSite *s);

/* ------------------------------------------------------------------ lluvias de meteoros */
typedef struct {
    const CatShower *shower;
    double zhr;              /* la THZ esperada esa noche (perfil simétrico alrededor del pico) */
    double ra, dec;          /* el radiante */
    double best, alt, az;    /* la mejor hora, y la altura y el acimut del radiante entonces */
    double rate;             /* la tasa horaria que puede ver un observador a esa hora */
    double days_from_peak;
} PhenShower;

typedef double (*PhenNelm)(double jd, void *data);

/* Las lluvias activas en la noche [from, to], con lo que ve un observador bajo un cielo de magnitud límite nelm(t). */
int phen_showers(double from, double to, const EpSite *s, PhenNelm nelm, void *data, PhenShower *out, int max);

#endif
