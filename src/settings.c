/* Ephemerides — preferencias y carpeta de los datos del programa.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "settings.h"

#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../core/sas_compat.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share/ephemerides"
#endif

void settings_default(Settings *s)
{
    memset(s, 0, sizeof *s);
    s->splash = 1;
    s->south_up = 1;
    /* nada se baja sin que el usuario lo pida o lo acepte */
    s->data_at_start = DATA_ASK;
    s->forecast_on_open = 0;
    /* hasta que se elija uno en Preferencias */
    snprintf(s->site.name, sizeof s->site.name, "Montevideo");
    s->site.lat = -34.90;
    s->site.lon = -56.16;
    s->site.height = 30;
    s->site.tz_hours = NAN;
    s->profile.current = -1;
}

static char *ini_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "ephemerides", "desktop.ini", NULL);
}

static int geti(GKeyFile *k, const char *g, const char *key, int def)
{
    GError *e = NULL;
    int v = g_key_file_get_integer(k, g, key, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}

static double getd(GKeyFile *k, const char *g, const char *key, double def)
{
    GError *e = NULL;
    double v = g_key_file_get_double(k, g, key, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}

static void site_from_profile(Settings *s)
{
    const SasProfile *p = &s->profile;
    if (p->current < 0) return;
    const SasSite *e = &p->sites[p->current];
    snprintf(s->site.name, sizeof s->site.name, "%s", e->name);
    s->site.lat = e->lat;
    s->site.lon = e->lon;
    s->site.height = e->height;
    s->site.tz_hours = e->tz_hours;
    snprintf(s->site.tz_name, sizeof s->site.tz_name, "%s", e->tz);
    s->has_site = 1;
}

static void site_to_profile(Settings *s)
{
    SasSite e;
    memset(&e, 0, sizeof e);
    snprintf(e.name, sizeof e.name, "%s", s->site.name);
    e.lat = s->site.lat;
    e.lon = s->site.lon;
    e.height = s->site.height;
    e.tz_hours = s->site.tz_hours;
    snprintf(e.tz, sizeof e.tz, "%s", s->site.tz_name);
    sas_profile_set_site(&s->profile, &e);
}

void settings_load(Settings *s)
{
    settings_default(s);
    char *p = ini_path();
    GKeyFile *k = g_key_file_new();
    int ini_site = 0;
    if (g_key_file_load_from_file(k, p, G_KEY_FILE_NONE, NULL)) {
        s->splash = geti(k, "app", "splash", s->splash);
        s->classic_theme = geti(k, "app", "theme", s->classic_theme);
        s->night = geti(k, "app", "night", s->night);
        s->south_up = geti(k, "app", "south_up", s->south_up);
        /* antes era una casilla que venía marcada: si se desmarcó, se respeta; si no, se vuelve a preguntar */
        if (!geti(k, "data", "auto_download", 1)) s->data_at_start = DATA_NEVER;
        s->data_at_start = geti(k, "data", "at_start", s->data_at_start);
        if (s->data_at_start < DATA_NEVER || s->data_at_start > DATA_AUTO) s->data_at_start = DATA_ASK;
        s->forecast_on_open = geti(k, "data", "forecast_on_open", s->forecast_on_open) != 0;
        /* el sitio estuvo en desktop.ini antes del perfil compartido: se pasa al perfil una vez */
        ini_site = geti(k, "site", "set", 0);
        if (ini_site) {
            char *v = g_key_file_get_string(k, "site", "name", NULL);
            if (v) { snprintf(s->site.name, sizeof s->site.name, "%s", v); g_free(v); }
            s->site.lat = getd(k, "site", "lat", s->site.lat);
            s->site.lon = getd(k, "site", "lon", s->site.lon);
            s->site.height = getd(k, "site", "height", s->site.height);
            v = g_key_file_get_string(k, "site", "tz", NULL);
            if (v && strcmp(v, "auto")) s->site.tz_hours = g_ascii_strtod(v, NULL);
            g_free(v);
        }
    }
    g_key_file_free(k);
    g_free(p);
    sas_profile_load(&s->profile, sas_profile_path());
    if (s->profile.current >= 0) site_from_profile(s);
    else if (ini_site) {
        s->has_site = 1;
        settings_save_profile(s);
    }
}

void settings_save(const Settings *s)
{
    char *p = ini_path(), *dir = g_path_get_dirname(p);
    g_mkdir_with_parents(dir, 0755);
    GKeyFile *k = g_key_file_new();
    g_key_file_set_integer(k, "app", "splash", s->splash);
    g_key_file_set_integer(k, "app", "theme", s->classic_theme);
    g_key_file_set_integer(k, "app", "night", s->night);
    g_key_file_set_integer(k, "app", "south_up", s->south_up);
    g_key_file_set_integer(k, "data", "at_start", s->data_at_start);
    g_key_file_set_integer(k, "data", "forecast_on_open", s->forecast_on_open);
    gsize len;
    char *data = g_key_file_to_data(k, &len, NULL);
    g_file_set_contents(p, data, (gssize)len, NULL);
    g_free(data);
    g_key_file_free(k);
    g_free(dir);
    g_free(p);
}

int settings_save_profile(Settings *s)
{
    /* lo que otra app haya cambiado mientras tanto (equipo, observador, otros sitios) se conserva */
    SasProfile fresh;
    if (sas_profile_load(&fresh, sas_profile_path())) {
        char observer[sizeof s->profile.observer];
        snprintf(observer, sizeof observer, "%s", s->profile.observer);
        int nsites = s->profile.nsites;
        SasSite *sites = s->profile.sites;
        s->profile.sites = NULL;
        sas_profile_free(&s->profile);
        s->profile = fresh;
        /* los sitios y el observador son los que se editaron acá */
        free(s->profile.sites);
        s->profile.sites = sites;
        s->profile.nsites = nsites;
        s->profile.current = -1;
        snprintf(s->profile.observer, sizeof s->profile.observer, "%s", observer);
    } else {
        sas_profile_free(&fresh);
    }
    if (s->has_site) site_to_profile(s);
    return sas_profile_save(&s->profile, sas_profile_path(), "ephemerides");
}

int settings_save_profile_gear(Settings *s)
{
    SasProfile fresh;
    if (sas_profile_load(&fresh, sas_profile_path())) {
        free(fresh.gear);
        fresh.gear = s->profile.gear;
        fresh.ngear = s->profile.ngear;
        s->profile.gear = NULL;
        s->profile.ngear = 0;
        sas_profile_free(&s->profile);
        s->profile = fresh;
    }
    return sas_profile_save(&s->profile, sas_profile_path(), "ephemerides");
}

static int has_data(const char *dir)
{
    char p[1200];
    struct stat st;
    snprintf(p, sizeof p, "%s/moon/elpmpp02.txt", dir);
    return stat(p, &st) == 0;
}

static char datadir[1024];

void app_set_datadir(const char *dir)
{
    snprintf(datadir, sizeof datadir, "%s", dir);
}

const char *app_datadir(void)
{
    if (datadir[0]) return datadir;
    const char *env = getenv("EPHEMERIDES_SHARE");
    if (env && has_data(env)) { snprintf(datadir, sizeof datadir, "%s", env); return datadir; }
    char exe[1024];
#ifdef _WIN32
    ssize_t n = -1;                     /* Windows: share\ephemerides junto a bin\, abajo */
#else
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) n = readlink("/proc/curproc/exe", exe, sizeof exe - 1);
#endif
    if (n > 0) {
        exe[n] = 0;
        char *d = g_path_get_dirname(exe);
        const char *rel[] = { "data", "../data", "../share/ephemerides" };
        for (int i = 0; i < 3; i++) {
            char *c = g_build_filename(d, rel[i], NULL);
            if (has_data(c)) {
                char *r = realpath(c, NULL);
                snprintf(datadir, sizeof datadir, "%s", r ? r : c);
                free(r);
                g_free(c);
                g_free(d);
                return datadir;
            }
            g_free(c);
        }
        g_free(d);
    }
    if (has_data("data")) { snprintf(datadir, sizeof datadir, "data"); return datadir; }
    char top[400];                      /* Windows: …\share\ephemerides, junto a bin\ */
    if (sas_prog_dir(top, sizeof top)) snprintf(datadir, sizeof datadir, "%s\\share\\ephemerides", top);
    else snprintf(datadir, sizeof datadir, "%s", DATADIR);
    return datadir;
}
