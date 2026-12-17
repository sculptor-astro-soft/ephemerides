/* Ephemerides — preferencias (~/.config/ephemerides/desktop.ini) y carpeta de los datos del programa.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_SETTINGS_H
#define EP_SETTINGS_H

#include "../core/ephem.h"
#include "../core/profile.h"

typedef struct {
    int    splash;          /* mostrar la presentación al iniciar */
    int    classic_theme;   /* tema «Clásico Unix» */
    int    night;           /* visión nocturna */
    int    south_up;        /* hemisferio sur: dibujos con el sur arriba */
    int    data_at_start;   /* los datos que cambian seguido, si vencieron al iniciar: DATA_ASK, DATA_AUTO o DATA_NEVER */
    int    forecast_on_open; /* pedir el pronóstico (y el Sol) al abrir un plan; si no, solo con el botón */
    int    has_site;        /* 0: el sitio es el de omisión (Montevideo) */
    EpSite site;            /* el sitio en uso; tz_hours NAN: el huso horario del sistema */
    SasProfile profile;     /* el perfil compartido por la familia: observador, equipo y sitios */
} Settings;

enum { DATA_NEVER = 0, DATA_ASK = 1, DATA_AUTO = 2 };

void settings_default(Settings *s);
/* Las preferencias de la app (desktop.ini) y el perfil compartido (profile.json), con el sitio en uso. */
void settings_load(Settings *s);
/* Solo desktop.ini: tema, visión nocturna, presentación, orientación. */
void settings_save(const Settings *s);
/* El perfil compartido, con site como sitio en uso; vuelve a leerlo antes por si otra app lo cambió. 1 si se pudo. */
int  settings_save_profile(Settings *s);
/* Lo mismo para el equipo: guarda el equipo de s->profile y conserva lo demás (sitios, observador) como está en el
 * archivo. 1 si se pudo. */
int  settings_save_profile_gear(Settings *s);

/* Carpeta de los datos del programa (data/moon, data/planets, data/fonts, data/themes): $EPHEMERIDES_SHARE, junto
 * al ejecutable (data/, ../data, ../share/ephemerides; por /proc/self/exe en Linux y /proc/curproc/exe en los BSD)
 * o DATADIR. */
const char *app_datadir(void);
void        app_set_datadir(const char *dir);

#endif
