/* Ephemerides — una noche armada: los crepúsculos, la Luna y los planetas con sus salidas, tránsitos y puestas en
 * orden horario, la franja de las horas (alturas cada 10 minutos) y la mejor hora de cada planeta. Es lo que
 * Planner.kt de Star Planner hacía para la Luna y los planetas; el cielo profundo, las dobles y los meteoros vienen
 * después. Sin GTK: lo usan la ventana y la línea de comandos.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_NIGHT_H
#define EP_NIGHT_H

#include "ephem.h"

typedef enum {
    EV_SUNSET, EV_CIVIL_DUSK, EV_NAUTICAL_DUSK, EV_ASTRO_DUSK,
    EV_ASTRO_DAWN, EV_NAUTICAL_DAWN, EV_CIVIL_DAWN, EV_SUNRISE,
    EV_RISE, EV_TRANSIT, EV_SET,
    EV_NKIND
} EpEventKind;

typedef struct {
    double jd;            /* UTC */
    EpEventKind kind;
    EpBody body;          /* EP_SUN para los crepúsculos */
    double alt, az;       /* altura geométrica y acimut en ese momento */
} EpEvent;

#define EP_NIGHT_SAMPLES 145   /* de mediodía a mediodía, cada 10 min */
#define EP_NIGHT_PLANETS 7     /* Mercurio … Neptuno */
#define EP_NIGHT_MAXEV 64

typedef struct {
    EpBody body;
    double best;          /* la mejor hora de la noche oscura (JD UTC): el tránsito o el extremo más alto; NAN si
                             no está sobre el horizonte mientras es de noche */
    double best_alt, best_az;
    double ra, dec;       /* a la mejor hora (°, ecuador de la fecha) */
    double up_from, up_to;/* sobre 10° de altura con el Sol bajo −6°: el intervalo más largo; NAN si nunca */
    EpPlanet p;           /* magnitud, diámetro, fase… a la mejor hora (o a medianoche si no hay) */
} EpNightPlanet;

typedef struct {
    EpSite site;
    EpNight n;
    double win_from, win_to;      /* el horario de la noche: el del plan, o de la puesta a la salida del Sol */
    double dark_from, dark_to;    /* la noche para observar: del fin del crepúsculo civil al comienzo del del
                                     amanecer (con el Sol bajo −6°); de la puesta a la salida si no lo hay */
    EpMoonPhase phase;            /* a la mitad de la noche */
    EpLibration lib;
    double moon_transit, moon_transit_alt;
    int    nev;
    EpEvent ev[EP_NIGHT_MAXEV];   /* en orden horario, de la puesta a la salida del Sol */
    double t[EP_NIGHT_SAMPLES];   /* los instantes de la franja */
    double sun_alt[EP_NIGHT_SAMPLES], moon_alt[EP_NIGHT_SAMPLES];
    double planet_alt[EP_NIGHT_PLANETS][EP_NIGHT_SAMPLES];
    EpNightPlanet planets[EP_NIGHT_PLANETS];
} EpNightPlan;

/* La noche que contiene jd_utc (antes del mediodía local, la anterior). Hay que cargar las series (ep_load). */
void ep_night_plan(double jd_utc, const EpSite *s, EpNightPlan *out);
/* La misma, con el horario de un plan (JD UTC): los eventos y la mejor hora de cada planeta, dentro de él. */
void ep_night_plan_window(const EpSite *s, double from, double to, EpNightPlan *out);

/* El nombre del evento, en español sin traducir (la interfaz lo pasa por _()). */
const char *ep_event_name(EpEventKind k);

#endif
