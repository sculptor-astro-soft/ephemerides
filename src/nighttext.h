/* Ephemerides — la noche en palabras: horas locales, eventos y resúmenes de la Luna y los planetas, para la
 * ventana y la línea de comandos (traducidos).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_NIGHTTEXT_H
#define EP_NIGHTTEXT_H

#include "../core/night.h"
#include <stddef.h>

/* "21:47" en la hora del sitio; "—" si jd es NAN. */
void ep_fmt_local(double jd, const EpSite *s, char *out, size_t n);
/* "2026-12-24" de la tarde de la noche. */
void ep_fmt_night_date(const EpNightPlan *p, char *out, size_t n);
/* "UTC−3" o "UTC+5:30". */
void ep_fmt_utc_offset(double hours, char *out, size_t n);
/* "−34.900°, −56.160°, 30 m". */
void ep_fmt_site(const EpSite *s, char *out, size_t n);

/* Un acimut redondeado a decimals cifras, en [0, 360): 359.97 se escribe 0.0, no 360.0. */
double ep_az_round(double az, int decimals);
/* El nombre del objeto de un evento, traducido ("" para los crepúsculos). */
const char *ep_event_object(const EpEvent *e);
/* La Luna de la noche en una línea: fase, edad, colongitud, libración y culminación. */
void ep_moon_summary(const EpNightPlan *p, char *out, size_t n);
/* Un planeta en una línea: magnitud, tamaño, fase, mejor hora, altura y el intervalo sobre 10°. */
void ep_planet_summary(const EpNightPlan *p, const EpNightPlanet *np, char *out, size_t n);
/* Júpiter (meridianos centrales y lunas) o Saturno (anillos) a la mejor hora; "" para los demás. */
void ep_planet_detail(const EpNightPlanet *np, char *out, size_t n);

#endif
