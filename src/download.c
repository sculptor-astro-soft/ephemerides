/* Ephemerides — bajar datos con curl o wget.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "download.h"
#include "i18n.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../core/sas_compat.h"

/* El comando para bajar url a dest: curl si está, si no wget. NULL si no hay ninguno. */
static char **command(const char *url, const char *dest)
{
    char *curl = g_find_program_in_path("curl"), *wget = curl ? NULL : g_find_program_in_path("wget");
    char **argv = NULL;
    if (curl) {
        const char *a[] = { curl, "-fsSL", "--max-time", "60", "-o", dest, url, NULL };
        argv = g_strdupv((char **)a);
    } else if (wget) {
        const char *a[] = { wget, "-q", "-T", "60", "-O", dest, url, NULL };
        argv = g_strdupv((char **)a);
    }
    g_free(curl);
    g_free(wget);
    return argv;
}

/* Lanza la descarga sin esperar.  En Windows, sin ventana de consola (g_spawn le abre una a curl). */
static gboolean spawn_bg(char **argv, GPid *pid)
{
#ifdef _WIN32
    void *proc = NULL;
    int errfd = -1;
    if (sas_spawn_hidden(argv, &proc, &errfd) != 0) return FALSE;
    if (errfd >= 0) close(errfd);             /* el avance no se usa: se cierra y curl escribe a nada */
    *pid = proc;
    return TRUE;
#else
    return g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDOUT_TO_DEV_NULL |
                         G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, pid, NULL);
#endif
}

static char *temp_path(const Dataset *d)
{
    char *dir = g_build_filename(ds_user_dir(), "tmp", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *base = g_path_get_basename(d->rel);
    char *p = g_strdup_printf("%s/%s.%d.part", dir, base, (int)getpid());
    g_free(base);
    g_free(dir);
    return p;
}

/* Valida e instala lo bajado; borra el temporal. */
static int finish(const Dataset *d, const char *tmp, int status, char *err, size_t n)
{
    int ok = 0;
    char info[160];
    double exp;
    if (status != 0) snprintf(err, n, _("no se pudo bajar %s (sin red, o el servidor no respondió)"), d->url);
    else if (!d->check(tmp, info, sizeof info, &exp))
        snprintf(err, n, _("lo que llegó de %s no es un archivo válido de «%s»; sigue la copia anterior"), d->url,
                 _(d->name));
    else ok = ds_install(d, tmp, err, n);
    unlink(tmp);
    return ok;
}

typedef struct {
    const Dataset *d;
    char *tmp;
    DlDone done;
    gpointer data;
} Job;

static void on_child(GPid pid, gint status, gpointer p)
{
    Job *j = p;
    g_spawn_close_pid(pid);
    char err[512] = "";
    int ok = finish(j->d, j->tmp, WIFEXITED(status) ? WEXITSTATUS(status) : 1, err, sizeof err);
    j->done(j->d, ok, ok ? "" : err, j->data);
    g_free(j->tmp);
    g_free(j);
}

gboolean dl_fetch_async(const Dataset *d, DlDone done, gpointer data)
{
    if (!d->url) return FALSE;
    char *tmp = temp_path(d);
    char **argv = command(d->url, tmp);
    if (!argv) { g_free(tmp); return FALSE; }
    GPid pid;
    gboolean ok = spawn_bg(argv, &pid);
    g_strfreev(argv);
    if (!ok) { g_free(tmp); return FALSE; }
    Job *j = g_new0(Job, 1);
    j->d = d;
    j->tmp = tmp;
    j->done = done;
    j->data = data;
    g_child_watch_add(pid, on_child, j);
    return TRUE;
}

int dl_fetch_sync(const Dataset *d, char *err, size_t n)
{
    if (!d->url) { snprintf(err, n, _("«%s» viene con el programa y no se baja"), _(d->name)); return 0; }
    char *tmp = temp_path(d);
    char **argv = command(d->url, tmp);
    if (!argv) {
        snprintf(err, n, _("hace falta curl o wget para bajar datos"));
        g_free(tmp);
        return 0;
    }
    int status = 1;
#ifdef _WIN32
    status = sas_run(argv);                   /* sin ventana de consola */
    gboolean ran = status >= 0;
#else
    gboolean ran = g_spawn_sync(NULL, argv, NULL, G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL,
                                NULL, NULL, &status, NULL);
#endif
    g_strfreev(argv);
    int ok = finish(d, tmp, ran && WIFEXITED(status) ? WEXITSTATUS(status) : 1, err, n);
    g_free(tmp);
    return ok;
}

int dl_wanted_at_start(const Dataset *d)
{
    if (d->policy != DS_ON_START || !d->url) return 0;
    DsStatus st;
    ds_status(d, &st);
    return !st.user || ds_expired(&st);
}

/* ------------------------------------------------------------------ cualquier dirección */
typedef struct {
    char *dest, *tmp;
    DlUrlDone done;
    gpointer data;
} UrlJob;

static void on_url_child(GPid pid, gint status, gpointer p)
{
    UrlJob *j = p;
    g_spawn_close_pid(pid);
    struct stat sb;
    int ok = WIFEXITED(status) && WEXITSTATUS(status) == 0 && stat(j->tmp, &sb) == 0 && sb.st_size > 0 &&
             rename(j->tmp, j->dest) == 0;
    if (!ok) unlink(j->tmp);
    j->done(j->dest, ok, j->data);
    g_free(j->dest);
    g_free(j->tmp);
    g_free(j);
}

gboolean dl_url_async(const char *url, const char *dest, DlUrlDone done, gpointer data)
{
    char *tmp = g_strdup_printf("%s.%d.part", dest, (int)getpid());
    char **argv = command(url, tmp);
    if (!argv) { g_free(tmp); return FALSE; }
    GPid pid;
    gboolean ok = spawn_bg(argv, &pid);
    g_strfreev(argv);
    if (!ok) { g_free(tmp); return FALSE; }
    UrlJob *j = g_new0(UrlJob, 1);
    j->dest = g_strdup(dest);
    j->tmp = tmp;
    j->done = done;
    j->data = data;
    g_child_watch_add(pid, on_url_child, j);
    return TRUE;
}

char *dl_cache_path(const char *name)
{
    char base[700];                           /* en Windows, la de GLib es la caché de Internet Explorer */
    char *dir = g_build_filename(sas_user_cache_dir(base, sizeof base), "ephemerides", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *p = g_build_filename(dir, name, NULL);
    g_free(dir);
    return p;
}

int dl_fresh(const char *path, double max_age)
{
    struct stat sb;
    return stat(path, &sb) == 0 && sb.st_size > 0 && difftime(time(NULL), sb.st_mtime) < max_age;
}
