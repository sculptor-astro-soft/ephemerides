/* Ephemerides — el pronóstico de la noche de un plan y el Sol del día: Open-Meteo (nubes por capa, temperatura,
 * humedad, rocío y viento, hasta 15 días), 7Timer (seeing y transparencia, 3 días) y las regiones activas y el número
 * de manchas previsto de la NOAA SWPC. Aquí solo se arman las direcciones y se leen las respuestas; la ventana las
 * baja con curl o wget (src/download) a ~/.cache/ephemerides/. Lo de Star Planner (Net.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_FORECAST_H
#define EP_FORECAST_H

#include <stddef.h>

#define FC_DAYS 15            /* días que pronostica Open-Meteo */
#define FC_MAX_HOURS 96
#define FC_MAX_SEEING 32

typedef struct {
    double jd;                                /* UTC */
    int    cloud, low, mid, high;             /* % ; −1 si falta */
    double temp, rh, dew, wind;               /* °C, %, °C, km/h; NAN si falta */
} FcHour;

typedef struct {
    double jd;
    int    seeing, transparency, cloud;       /* índices de 7Timer: 1 el mejor … 8 el peor (nubes 1–9) */
} FcSeeing;

typedef struct {
    FcHour   hour[FC_MAX_HOURS];
    int      nhours;
    FcSeeing seeing[FC_MAX_SEEING];
    int      nseeing;
    double   fetched;                         /* JD de la bajada; NAN si no hay */
} Forecast;

/* Las direcciones. date y end: "AAAA-MM-DD" (días locales de la noche). */
void fc_openmeteo_url(double lat, double lon, const char *date, const char *end, char *out, size_t n);
void fc_seventimer_url(double lat, double lon, char *out, size_t n);
#define FC_NOAA_REGIONS "https://services.swpc.noaa.gov/json/solar_regions.json"
#define FC_NOAA_CYCLE "https://services.swpc.noaa.gov/json/solar-cycle/predicted-solar-cycle.json"

/* Si vale la pena pedir el pronóstico de una noche [from, to] ahora (no más de FC_DAYS adelante, no pasada). */
int fc_in_range(double from, double to, double now);
int fc_seeing_in_range(double from, double now);   /* 7Timer: 3 días */

/* Leen las respuestas (archivos JSON) y se quedan con lo que cae entre from y to (con una hora de margen; tres
 * para 7Timer). Cuántos datos; −1 si el archivo no sirve. */
int fc_parse_openmeteo(const char *path, double from, double to, Forecast *f);
int fc_parse_seventimer(const char *path, double from, double to, Forecast *f);

/* El seeing de un índice de 7Timer (″). */
double fc_seeing_arcsec(int index);
/* Riesgo de rocío: temperatura a menos de 2.5 °C del punto de rocío. */
int fc_dew_risk(const FcHour *h);
/* El dato más cercano a jd (NULL si no hay a menos de 1.5 h, o de 3 h para el seeing). */
const FcHour   *fc_hour_at(const Forecast *f, double jd);
const FcSeeing *fc_seeing_at(const Forecast *f, double jd);

/* ------------------------------------------------------------------ el Sol (NOAA SWPC) */
typedef struct { int number; char location[12]; int spots, area; char cls[8]; } FcRegion;   /* −1 si falta */

typedef struct {
    char     date[16];        /* la fecha de las observaciones */
    FcRegion region[48];
    int      nregions;
    double   predicted_ssn;   /* del mes del plan; NAN si no se sabe */
} FcSolar;

/* Las regiones de la última fecha observada. −1 si el archivo no sirve. */
int fc_parse_regions(const char *path, FcSolar *s);
/* El número de manchas previsto para month ("2026-12"). 1 si estaba. */
int fc_parse_predicted(const char *path, const char *month, FcSolar *s);

#endif
