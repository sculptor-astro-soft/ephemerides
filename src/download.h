/* Ephemerides — bajar un conjunto de datos con curl o wget externos (como el resto de la familia), validarlo e
 * instalarlo como la copia del usuario (core/datasets).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_DOWNLOAD_H
#define EP_DOWNLOAD_H

#include <glib.h>
#include "../core/datasets.h"

/* ok = 1 si se bajó, validó e instaló; si no, msg dice por qué. */
typedef void (*DlDone)(const Dataset *d, int ok, const char *msg, gpointer data);

/* Sin esperar: done se llama en el bucle de GTK al terminar. FALSE si no se pudo empezar (sin curl ni wget). */
gboolean dl_fetch_async(const Dataset *d, DlDone done, gpointer data);
/* Esperando (para la línea de comandos). 1 si se pudo; si no, err. */
int      dl_fetch_sync(const Dataset *d, char *err, size_t n);
/* Si el conjunto se debería bajar al iniciar: se baja al iniciar, y no hay copia del usuario o la que hay venció. */
int      dl_wanted_at_start(const Dataset *d);

/* Bajar cualquier dirección a un archivo (el pronóstico, la NOAA), sin validar: dest se reemplaza solo si la bajada
 * terminó bien y no está vacía. done(ok) se llama en el bucle de GTK. FALSE si no se pudo empezar. */
typedef void (*DlUrlDone)(const char *dest, int ok, gpointer data);
gboolean dl_url_async(const char *url, const char *dest, DlUrlDone done, gpointer data);
/* ~/.cache/ephemerides/<name> (crea la carpeta). Hay que liberarlo con g_free. */
char    *dl_cache_path(const char *name);
/* Si el archivo existe y tiene menos de max_age segundos. */
int      dl_fresh(const char *path, double max_age);

#endif
