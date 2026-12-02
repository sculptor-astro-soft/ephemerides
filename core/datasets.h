/* Ephemerides — los datos del programa: qué viene incluido, qué se baja y de dónde, y cuál copia está en uso.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * El criterio (2-dic-2026):
 * - Lo que cambia poco viene **incluido** en DATADIR (las series de la Luna y los planetas, los catálogos, los mapas)
 *   y se renueva en el repositorio cada tanto.
 * - Lo que cambia seguido se **baja**: al iniciar, si la copia en uso venció (y el usuario lo permite), o a demanda
 *   desde Archivo → Datos o con --update-data.
 * - Cualquier conjunto se puede **cargar a mano** desde un archivo (Datos → Cargar desde un archivo…).
 * Lo bajado o cargado queda en ~/.local/share/ephemerides/data/ con la misma ruta relativa que en DATADIR, y tiene
 * prioridad sobre lo incluido; «Volver al incluido» lo borra. Todo archivo se valida antes de usarlo.
 */
#ifndef EP_DATASETS_H
#define EP_DATASETS_H

#include <stddef.h>
#include <time.h>

typedef enum {
    DS_BUNDLED,     /* incluido; se renueva con el programa */
    DS_ON_START,    /* incluido y se baja al iniciar cuando la copia en uso venció */
    DS_ON_DEMAND,   /* se baja cuando el usuario lo pide */
} DsPolicy;

typedef struct Dataset Dataset;

/* Valida un archivo; si sirve, escribe en info un resumen («TAI − UTC = 37 s desde el 2017-01-01») y, si se sabe, el
 * vencimiento (JD; NAN si no vence o no se sabe). 1 si sirve. */
typedef int (*DsCheck)(const char *path, char *info, size_t n, double *expires);

struct Dataset {
    const char *id;         /* "leap-seconds": para la línea de comandos */
    const char *name;       /* en español, para _() */
    const char *source;     /* de dónde viene */
    const char *rel;        /* ruta relativa: "time/Leap_Second.dat" */
    const char *url;        /* NULL si no se baja */
    DsPolicy    policy;
    DsCheck     check;
};

typedef struct {
    int    user;            /* 1: la copia bajada o cargada; 0: la incluida */
    int    exists, valid;
    char   path[1200];
    time_t mtime;
    long   size;
    char   info[160];
    double expires;         /* JD; NAN si no vence */
} DsStatus;

int            ds_count(void);
const Dataset *ds_at(int i);
const Dataset *ds_find(const char *id);

/* Las dos carpetas: la de los datos incluidos (DATADIR) y la del usuario (por omisión
 * $XDG_DATA_HOME/ephemerides/data o ~/.local/share/ephemerides/data). */
void        ds_set_dirs(const char *bundled, const char *user);
const char *ds_bundled_dir(void);
const char *ds_user_dir(void);

/* La ruta en uso: la copia del usuario si existe y es válida, si no la incluida. */
const char *ds_path(const Dataset *d, char *buf, size_t n);
/* El estado de la copia en uso. */
void        ds_status(const Dataset *d, DsStatus *st);
/* La copia en uso venció (expires < ahora). */
int         ds_expired(const DsStatus *st);
/* Valida src y lo copia como la copia del usuario (por temporal y renombre). 1 si se pudo; si no, err. */
int         ds_install(const Dataset *d, const char *src, char *err, size_t n);
/* Borra la copia del usuario: vuelve a la incluida. */
int         ds_revert(const Dataset *d);
/* Pone en uso lo que corresponda después de un cambio (por ejemplo, la tabla de segundos intercalares). */
void        ds_apply(const Dataset *d);

#endif
