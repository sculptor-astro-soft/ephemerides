/* Ephemerides — los datos del programa (ver datasets.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "datasets.h"
#include "almanac.h"
#include "comets.h"
#include "sastime.h"
#include "gettext.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ------------------------------------------------------------------ validaciones */
static int check_leap(const char *path, char *info, size_t n, double *expires)
{
    double jd[64], v[64];
    int k = sas_leap_parse(path, jd, v, 64, expires);
    if (!k) return 0;
    int y, mo, d, h, mi;
    double s;
    sas_cal(jd[k - 1], &y, &mo, &d, &h, &mi, &s);
    snprintf(info, n, _("TAI − UTC = %.0f s desde el %04d-%02d-%02d"), v[k - 1], y, mo, d);
    return 1;
}

/* Un archivo de texto con al menos min líneas de datos que empiezan con prefix (o cualquier línea si es NULL). */
/* what: el formato del resumen, con %d (marcado con N_). */
static int count_lines(const char *path, const char *prefix, int min, const char *what, char *info, size_t n)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[512];
    int k = 0;
    while (fgets(line, sizeof line, f))
        if (line[0] != '#' && line[0] != '\n' && (!prefix || !strncmp(line, prefix, strlen(prefix)))) k++;
    fclose(f);
    if (k < min) return 0;
    snprintf(info, n, _(what), k);
    return 1;
}

static int check_elp(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, NULL, 2000, N_("%d términos"), info, n);
}

static int check_vsop(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, "earth ", 500, N_("%d términos"), info, n) &&
           count_lines(path, NULL, 5000, N_("%d términos"), info, n);
}

static int check_besselian(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, NULL, 200, N_("%d eclipses de Sol"), info, n);
}

static int check_world(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, "L ", 100, N_("%d costas"), info, n);
}

static int check_detail(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, "P ", 100, N_("%d localidades"), info, n);
}

static int check_dso(const char *path, char *info, size_t n, double *expires)
{
    *expires = NAN;
    return count_lines(path, NULL, 500, N_("%d objetos"), info, n);
}

static int check_grs(const char *path, char *info, size_t n, double *expires)
{
    PhenGrs g;
    if (!phen_grs_parse(path, sas_jd_now(), &g, expires)) return 0;
    snprintf(info, n, _("%.0f° (Sistema II), %+.1f° por mes; %s"), g.ref_lon, g.drift, g.source);
    return 1;
}

static int check_comets(const char *path, char *info, size_t n, double *expires)
{
    int k = comets_count_file(path);
    if (k < 100) return 0;
    struct stat sb;
    /* los elementos cambian (cometas nuevos, órbitas mejoradas): se renuevan cada semana */
    *expires = stat(path, &sb) == 0 ? sb.st_mtime / 86400.0 + 2440587.5 + 7 : NAN;
    snprintf(info, n, _("%d cometas"), k);
    return 1;
}

static const Dataset SETS[] = {
    { "moon", N_("La Luna: ELP/MPP02 truncada"), "Chapront & Francou 2003; tools/elp_trim.py", "moon/elpmpp02.txt",
      NULL, DS_BUNDLED, check_elp },
    { "planets", N_("Los planetas: VSOP87A truncada"), "Bretagnon & Francou 1988; tools/vsop_trim.py",
      "planets/vsop87a.txt", NULL, DS_BUNDLED, check_vsop },
    { "eclipses", N_("Eclipses de Sol: elementos besselianos 2000–2100"),
      "Espenak & Meeus, Five Millennium Canon (NASA GSFC)", "eclipse/besselian.csv", NULL, DS_BUNDLED, check_besselian },
    { "world", N_("Mapa del mundo (costas y fronteras)"), "Natural Earth 1:110m", "eclipse/world.txt", NULL, DS_BUNDLED,
      check_world },
    { "detail", N_("Mapas de detalle (costas, límites, lagos y localidades)"), "Natural Earth 1:10m", "eclipse/detail.txt",
      NULL, DS_BUNDLED, check_detail },
    { "dso", N_("Cielo profundo: OpenNGC (el recorte de Star Planner)"), "OpenNGC (M. Verga), CC BY-SA 4.0",
      "sky/dso.csv", NULL, DS_BUNDLED, check_dso },
    { "grs", N_("La Gran Mancha Roja de Júpiter: longitud y deriva (JUPOS)"), "Bill Gray, Project Pluto (JUPOS)",
      "sky/grs_lon.txt", "https://www.projectpluto.com/grs_lon.txt", DS_ON_START, check_grs },
    { "comets", N_("Cometas: elementos orbitales del Minor Planet Center"), "MPC, CometEls.txt", "sky/CometEls.txt",
      "https://www.minorplanetcenter.net/iau/MPCORB/CometEls.txt", DS_ON_START, check_comets },
    { "leap-seconds", N_("Segundos intercalares (TAI − UTC)"), "IERS, Bulletin C", "time/Leap_Second.dat",
      "https://hpiers.obspm.fr/iers/bul/bulc/Leap_Second.dat", DS_ON_START, check_leap },
};

int ds_count(void) { return (int)(sizeof SETS / sizeof SETS[0]); }
const Dataset *ds_at(int i) { return i >= 0 && i < ds_count() ? &SETS[i] : NULL; }

const Dataset *ds_find(const char *id)
{
    for (int i = 0; i < ds_count(); i++)
        if (!strcmp(SETS[i].id, id)) return &SETS[i];
    return NULL;
}

/* ------------------------------------------------------------------ carpetas */
static char bundled_dir[1024] = "data", user_dir[1024];

void ds_set_dirs(const char *bundled, const char *user)
{
    if (bundled) snprintf(bundled_dir, sizeof bundled_dir, "%s", bundled);
    if (user) snprintf(user_dir, sizeof user_dir, "%s", user);
}

const char *ds_bundled_dir(void) { return bundled_dir; }

const char *ds_user_dir(void)
{
    if (!user_dir[0]) {
        const char *x = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
        if (x && x[0] == '/') snprintf(user_dir, sizeof user_dir, "%s/ephemerides/data", x);
        else snprintf(user_dir, sizeof user_dir, "%s/.local/share/ephemerides/data", home ? home : ".");
    }
    return user_dir;
}

static void user_path(const Dataset *d, char *buf, size_t n) { snprintf(buf, n, "%s/%s", ds_user_dir(), d->rel); }
static void bundled_path(const Dataset *d, char *buf, size_t n) { snprintf(buf, n, "%s/%s", bundled_dir, d->rel); }

const char *ds_path(const Dataset *d, char *buf, size_t n)
{
    char info[160];
    double exp;
    user_path(d, buf, n);
    if (access(buf, R_OK) == 0 && d->check(buf, info, sizeof info, &exp)) return buf;
    bundled_path(d, buf, n);
    return buf;
}

void ds_status(const Dataset *d, DsStatus *st)
{
    memset(st, 0, sizeof *st);
    st->expires = NAN;
    char p[1200];
    user_path(d, p, sizeof p);
    if (access(p, R_OK) == 0 && d->check(p, st->info, sizeof st->info, &st->expires)) st->user = 1;
    else bundled_path(d, p, sizeof p);
    snprintf(st->path, sizeof st->path, "%s", p);
    struct stat sb;
    st->exists = stat(p, &sb) == 0;
    if (st->exists) {
        st->mtime = sb.st_mtime;
        st->size = (long)sb.st_size;
        if (!st->user) st->valid = d->check(p, st->info, sizeof st->info, &st->expires);
        else st->valid = 1;
    }
}

int ds_expired(const DsStatus *st)
{
    return isfinite(st->expires) && st->expires < sas_jd_now();
}

static int mkdirs(const char *path)
{
    char d[1200];
    snprintf(d, sizeof d, "%s", path);
    char *slash = strrchr(d, '/');
    if (!slash) return 1;
    *slash = 0;
    for (char *c = d + 1; *c; c++)
        if (*c == '/') {
            *c = 0;
            if (mkdir(d, 0755) && errno != EEXIST) return 0;
            *c = '/';
        }
    return !mkdir(d, 0755) || errno == EEXIST;
}

int ds_install(const Dataset *d, const char *src, char *err, size_t n)
{
    char info[160];
    double exp;
    if (!d->check(src, info, sizeof info, &exp)) {
        snprintf(err, n, _("%s no es un archivo válido de «%s»"), src, _(d->name));
        return 0;
    }
    char dst[1200], tmp[1210];
    user_path(d, dst, sizeof dst);
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    if (!mkdirs(dst)) { snprintf(err, n, _("no se pudo crear la carpeta de %s"), dst); return 0; }
    FILE *in = fopen(src, "rb"), *out = in ? fopen(tmp, "wb") : NULL;
    if (!in || !out) {
        if (in) fclose(in);
        snprintf(err, n, _("no se pudo escribir %s"), tmp);
        return 0;
    }
    char buf[65536];
    size_t k;
    int ok = 1;
    while ((k = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, k, out) != k) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (!ok || rename(tmp, dst)) {
        unlink(tmp);
        snprintf(err, n, _("no se pudo escribir %s"), dst);
        return 0;
    }
    ds_apply(d);
    return 1;
}

int ds_revert(const Dataset *d)
{
    char p[1200];
    user_path(d, p, sizeof p);
    int r = unlink(p) == 0 || errno == ENOENT;
    ds_apply(d);
    return r;
}

void ds_apply(const Dataset *d)
{
    char p[1200];
    if (!strcmp(d->id, "leap-seconds")) sas_leap_load(ds_path(d, p, sizeof p));
    /* la Luna y los planetas se leen al iniciar (ep_load) */
}
