/* Ephemerides — preferencias (~/.config/ephemerides/desktop.ini) y carpeta de los datos del programa.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_SETTINGS_H
#define EP_SETTINGS_H

#include "../core/ephem.h"

typedef struct {
    int    splash;          /* mostrar la presentación al iniciar */
    int    classic_theme;   /* tema «Clásico Unix» */
    int    night;           /* visión nocturna */
    int    south_up;        /* hemisferio sur: dibujos con el sur arriba */
    int    has_site;        /* 0: el sitio es el de omisión (Montevideo) */
    EpSite site;            /* tz_hours NAN: el huso horario del sistema */
} Settings;

void settings_default(Settings *s);
void settings_load(Settings *s);
void settings_save(const Settings *s);

/* Carpeta de los datos del programa (data/moon, data/planets, data/fonts, data/themes): $EPHEMERIDES_SHARE, junto
 * al ejecutable (data/, ../data, ../share/ephemerides; por /proc/self/exe en Linux y /proc/curproc/exe en los BSD)
 * o DATADIR. */
const char *app_datadir(void);
void        app_set_datadir(const char *dir);

#endif
