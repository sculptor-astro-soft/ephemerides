/* Ephemerides — una noche de observación planificada, con los mismos datos que el plan.json de Star Planner: el lugar,
 * la fecha y el horario, el equipo, el cielo y qué mirar. Guarda solo lo que se eligió; todo lo demás se recalcula.
 * Los planes del usuario van en ~/.local/share/ephemerides/plans/<id>.json.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_PLAN_H
#define EP_PLAN_H

#include <stdio.h>
#include "ephem.h"
#include "profile.h"

enum { PLAN_SKY_URBAN, PLAN_SKY_SUBURBAN, PLAN_SKY_RURAL };

/* qué mirar (las claves de Star Planner) */
enum {
    TOPIC_MOON = 1 << 0, TOPIC_PLANETS = 1 << 1, TOPIC_DEEPSKY = 1 << 2, TOPIC_DOUBLES = 1 << 3,
    TOPIC_METEORS = 1 << 4, TOPIC_PHENOMENA = 1 << 5, TOPIC_COMETS = 1 << 6,
};
#define TOPIC_ALL 0x7f

typedef struct {
    char     id[48];
    char     name[128];
    char     place[96];
    double   lat, lon, height;
    char     tz[48];              /* "America/Montevideo"; vacío: la hora del sistema */
    char     date[16];            /* "2026-11-23": la tarde de la noche */
    char     start[6], end[6];    /* "21:00", "02:00" (hora local) */
    int      ngear;
    SasGear *gear;                /* el equipo elegido para esta noche */
    int      sky;                 /* PLAN_SKY_* */
    int      bortle;              /* 1–9; 0 si no se dio */
    double   seeing;              /* ″; NAN si no se dio */
    unsigned topics;
    int      solar;               /* el Sol de día, con filtro */
    char     notes[1024];
    char     organizer[96];
    long long created;            /* ms */
} EpPlan;

void plan_init(EpPlan *p);        /* hoy, 21–02 h, cielo suburbano, todo */
void plan_free(EpPlan *p);
void plan_copy(EpPlan *dst, const EpPlan *src);

/* Desde y hacia JSON (el plan.json de Star Planner). json: un JVal *. 1 si se pudo. */
int  plan_from_json(const void *json, EpPlan *p);
int  plan_write_json(const EpPlan *p, FILE *f);
int  plan_load(const char *path, EpPlan *p);
/* Guarda en dir/<id>.json (le inventa un id si no tiene). 1 si se pudo. */
int  plan_save(EpPlan *p, const char *dir);
const char *plan_dir(void);       /* ~/.local/share/ephemerides/plans */

/* Todos los planes de dir, ordenados por fecha; *out hay que liberarlo con plan_list_free. */
int  plan_list(const char *dir, EpPlan **out);
void plan_list_free(EpPlan *list, int n);

/* El sitio del plan (con su huso). */
void plan_site(const EpPlan *p, EpSite *s);
/* El horario como JD UTC. Una hora de inicio antes de las 08:00 es de la madrugada siguiente, como en Star Planner. */
void plan_window(const EpPlan *p, double *from, double *to);

/* El equipo: el instrumento principal (telescopio o binocular; NULL: a simple vista). */
const SasGear *plan_instrument(const EpPlan *p);
/* Magnitud límite a ojo según el cielo (o la clase de Bortle). */
double plan_nelm(const EpPlan *p);

const char *plan_sky_name(int sky);       /* "Urbano"… en español, para _() */

#endif
