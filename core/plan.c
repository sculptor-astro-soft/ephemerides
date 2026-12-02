/* Ephemerides — una noche planificada (ver plan.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "plan.h"
#include "json.h"
#include "jsonout.h"
#include "sastime.h"
#include "gettext.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static const char *TOPIC_KEY[] = { "moon", "planets", "deepsky", "doubles", "meteors", "phenomena", "comets" };
static const char *SKY_KEY[] = { "urban", "suburban", "rural" };
static const char *SKY_NAME[] = { N_("Urbano"), N_("Suburbano"), N_("Rural") };

const char *plan_sky_name(int sky) { return SKY_NAME[sky >= 0 && sky <= 2 ? sky : 1]; }

static long long now_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

void plan_init(EpPlan *p)
{
    memset(p, 0, sizeof *p);
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    /* antes de las 8 de la mañana, la noche que empezó ayer */
    if (lt.tm_hour < 8) { t -= 86400; localtime_r(&t, &lt); }
    strftime(p->date, sizeof p->date, "%Y-%m-%d", &lt);
    snprintf(p->start, sizeof p->start, "21:00");
    snprintf(p->end, sizeof p->end, "02:00");
    p->sky = PLAN_SKY_SUBURBAN;
    p->seeing = NAN;
    p->topics = TOPIC_ALL;
    p->created = now_ms();
}

void plan_free(EpPlan *p)
{
    free(p->gear);
    p->gear = NULL;
    p->ngear = 0;
}

void plan_copy(EpPlan *dst, const EpPlan *src)
{
    *dst = *src;
    dst->gear = NULL;
    if (src->ngear) {
        dst->gear = malloc(sizeof *dst->gear * (size_t)src->ngear);
        if (dst->gear) memcpy(dst->gear, src->gear, sizeof *dst->gear * (size_t)src->ngear);
        else dst->ngear = 0;
    }
}

static void copy(char *dst, size_t n, const char *src) { snprintf(dst, n, "%s", src ? src : ""); }

static double num_or_nan(const JVal *o, const char *key)
{
    const JVal *v = json_get(o, key);
    return json_is(v, J_NUM) ? v->num : NAN;
}

int plan_from_json(const void *json, EpPlan *p)
{
    const JVal *o = json;
    if (!json_is(o, J_OBJ) || !json_is(json_get(o, "lat"), J_NUM) || !json_is(json_get(o, "lon"), J_NUM) ||
        !json_is(json_get(o, "date"), J_STR))
        return 0;
    plan_init(p);
    copy(p->id, sizeof p->id, json_str(json_get(o, "id"), ""));
    copy(p->name, sizeof p->name, json_str(json_get(o, "name"), ""));
    copy(p->place, sizeof p->place, json_str(json_get(o, "place"), ""));
    p->lat = json_num(json_get(o, "lat"), 0);
    p->lon = json_num(json_get(o, "lon"), 0);
    p->height = json_num(json_get(o, "height"), 0);
    copy(p->tz, sizeof p->tz, json_str(json_get(o, "tz"), ""));
    copy(p->date, sizeof p->date, json_str(json_get(o, "date"), ""));
    copy(p->start, sizeof p->start, json_str(json_get(o, "start"), "21:00"));
    copy(p->end, sizeof p->end, json_str(json_get(o, "end"), "02:00"));
    const JVal *g = json_get(o, "gear");
    int ng = json_is(g, J_ARR) ? json_len(g) : 0;
    p->gear = calloc((size_t)(ng ? ng : 1), sizeof *p->gear);
    for (int i = 0; i < ng; i++) {
        const JVal *e = json_at(g, i);
        if (!json_is(e, J_OBJ)) continue;
        SasGear *x = &p->gear[p->ngear++];
        copy(x->id, sizeof x->id, json_str(json_get(e, "id"), ""));
        copy(x->kind, sizeof x->kind, json_str(json_get(e, "kind"), "other"));
        copy(x->name, sizeof x->name, json_str(json_get(e, "name"), ""));
        x->aperture = num_or_nan(e, "aperture");
        x->focal = num_or_nan(e, "focal");
        x->afov = num_or_nan(e, "afov");
        x->factor = num_or_nan(e, "factor");
        x->magnification = num_or_nan(e, "magnification");
    }
    const char *sky = json_str(json_get(o, "sky"), "suburban");
    for (int i = 0; i < 3; i++)
        if (!strcmp(sky, SKY_KEY[i])) p->sky = i;
    p->bortle = (int)json_num(json_get(o, "bortle"), 0);
    p->seeing = num_or_nan(o, "seeing");
    const JVal *t = json_get(o, "topics");
    if (json_is(t, J_ARR)) {
        p->topics = 0;
        for (int i = 0; i < json_len(t); i++) {
            const char *k = json_str(json_at(t, i), "");
            for (int j = 0; j < 7; j++)
                if (!strcmp(k, TOPIC_KEY[j])) p->topics |= 1u << j;
        }
    }
    const JVal *sol = json_get(o, "solar");
    p->solar = json_is(sol, J_BOOL) ? sol->num != 0 : 0;
    copy(p->notes, sizeof p->notes, json_str(json_get(o, "notes"), ""));
    copy(p->organizer, sizeof p->organizer, json_str(json_get(o, "organizer"), ""));
    double c = json_num(json_get(o, "created"), 0);
    if (c > 0) p->created = (long long)c;
    return 1;
}

int plan_write_json(const EpPlan *p, FILE *f)
{
    int first = 1;
    fputs("{", f);
    jw_field_str(f, &first, "id", p->id);
    jw_field_str(f, &first, "name", p->name);
    jw_field_str(f, &first, "place", p->place);
    jw_field_num(f, &first, "lat", p->lat);
    jw_field_num(f, &first, "lon", p->lon);
    if (p->height != 0) jw_field_num(f, &first, "height", p->height);
    jw_field_str(f, &first, "tz", p->tz);
    jw_field_str(f, &first, "date", p->date);
    jw_field_str(f, &first, "start", p->start);
    jw_field_str(f, &first, "end", p->end);
    fputs(", \"gear\": [", f);
    for (int i = 0; i < p->ngear; i++) {
        const SasGear *g = &p->gear[i];
        int gf = 1;
        fputs(i ? ", {" : "{", f);
        jw_field_str(f, &gf, "id", g->id);
        jw_field_str(f, &gf, "kind", g->kind);
        jw_field_str(f, &gf, "name", g->name);
        jw_field_num(f, &gf, "aperture", g->aperture);
        jw_field_num(f, &gf, "focal", g->focal);
        jw_field_num(f, &gf, "afov", g->afov);
        jw_field_num(f, &gf, "factor", g->factor);
        jw_field_num(f, &gf, "magnification", g->magnification);
        fputs("}", f);
    }
    fputs("]", f);
    jw_field_str(f, &first, "sky", SKY_KEY[p->sky >= 0 && p->sky <= 2 ? p->sky : 1]);
    if (p->bortle >= 1 && p->bortle <= 9) jw_field_num(f, &first, "bortle", p->bortle);
    jw_field_num(f, &first, "seeing", p->seeing);
    fputs(", \"topics\": [", f);
    int k = 0;
    for (int j = 0; j < 7; j++)
        if (p->topics & (1u << j)) { fputs(k++ ? ", " : "", f); jw_str(f, TOPIC_KEY[j]); }
    fputs("]", f);
    fprintf(f, ", \"solar\": %s", p->solar ? "true" : "false");
    jw_field_str(f, &first, "notes", p->notes);
    fprintf(f, ", \"created\": %lld", p->created);
    jw_field_str(f, &first, "organizer", p->organizer);
    fputs("}\n", f);
    return !ferror(f);
}

int plan_load(const char *path, EpPlan *p)
{
    JVal *j = json_load(path);
    if (!j) return 0;
    int ok = plan_from_json(j, p);
    json_free(j);
    return ok;
}

const char *plan_dir(void)
{
    static char dir[1024];
    if (!dir[0]) {
        const char *x = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
        if (x && x[0] == '/') snprintf(dir, sizeof dir, "%s/ephemerides/plans", x);
        else snprintf(dir, sizeof dir, "%s/.local/share/ephemerides/plans", home ? home : ".");
    }
    return dir;
}

static int mkdirs(const char *dir)
{
    char d[1024];
    snprintf(d, sizeof d, "%s", dir);
    for (char *c = d + 1; *c; c++)
        if (*c == '/') {
            *c = 0;
            if (mkdir(d, 0755) && errno != EEXIST) return 0;
            *c = '/';
        }
    return !mkdir(d, 0755) || errno == EEXIST;
}

int plan_save(EpPlan *p, const char *dir)
{
    if (!p->id[0]) {
        struct timeval tv;
        gettimeofday(&tv, NULL);
        snprintf(p->id, sizeof p->id, "%08lx-%04lx", (unsigned long)tv.tv_sec, (unsigned long)(tv.tv_usec & 0xffff));
    }
    if (!mkdirs(dir)) return 0;
    char path[1200], tmp[1210];
    snprintf(path, sizeof path, "%s/%s.json", dir, p->id);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    int ok = plan_write_json(p, f);
    if (fclose(f)) ok = 0;
    if (!ok || rename(tmp, path)) { unlink(tmp); return 0; }
    return 1;
}

static int cmp_plan(const void *x, const void *y)
{
    const EpPlan *a = x, *b = y;
    int c = strcmp(a->date, b->date);
    return c ? c : strcmp(a->start, b->start);
}

int plan_list(const char *dir, EpPlan **out)
{
    *out = NULL;
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0, cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l < 6 || strcmp(e->d_name + l - 5, ".json")) continue;
        char path[1200];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        EpPlan p;
        if (!plan_load(path, &p)) continue;
        if (n == cap) {
            cap = cap ? 2 * cap : 16;
            EpPlan *q = realloc(*out, sizeof *q * (size_t)cap);
            if (!q) { plan_free(&p); break; }
            *out = q;
        }
        (*out)[n++] = p;
    }
    closedir(d);
    if (n) qsort(*out, (size_t)n, sizeof **out, cmp_plan);
    return n;
}

void plan_list_free(EpPlan *list, int n)
{
    for (int i = 0; i < n; i++) plan_free(&list[i]);
    free(list);
}

void plan_site(const EpPlan *p, EpSite *s)
{
    memset(s, 0, sizeof *s);
    snprintf(s->name, sizeof s->name, "%.63s", p->place);
    s->lat = p->lat;
    s->lon = p->lon;
    s->height = p->height;
    s->tz_hours = NAN;
    copy(s->tz_name, sizeof s->tz_name, p->tz);
}

/* La hora local hh:mm del día (local) date + extra días, como JD UTC. */
static double local_jd(const EpPlan *p, const EpSite *s, const char *hm, int extra)
{
    int y = 2000, mo = 1, d = 1, h = 21, mi = 0;
    sscanf(p->date, "%d-%d-%d", &y, &mo, &d);
    sscanf(hm, "%d:%d", &h, &mi);
    double lj = sas_jd(y, mo, d, h, mi, 0) + extra;
    double jd = lj - ep_site_offset(s, lj) / 24.0;
    return lj - ep_site_offset(s, jd) / 24.0;
}

void plan_window(const EpPlan *p, double *from, double *to)
{
    EpSite s;
    plan_site(p, &s);
    int early = strcmp(p->start, "08:00") < 0;
    *from = local_jd(p, &s, p->start, early);
    *to = local_jd(p, &s, p->end, strcmp(p->end, p->start) <= 0 || early);
    if (*to <= *from) *to += 1;
}

const SasGear *plan_instrument(const EpPlan *p)
{
    for (int i = 0; i < p->ngear; i++)
        if (!strcmp(p->gear[i].kind, "telescope")) return &p->gear[i];
    for (int i = 0; i < p->ngear; i++)
        if (!strcmp(p->gear[i].kind, "binoculars")) return &p->gear[i];
    return NULL;
}

double plan_nelm(const EpPlan *p)
{
    static const double BORTLE[] = { 7.6, 7.2, 6.8, 6.3, 5.8, 5.3, 4.8, 4.3, 4.0 };
    if (p->bortle >= 1 && p->bortle <= 9) return BORTLE[p->bortle - 1];
    return p->sky == PLAN_SKY_URBAN ? 4.5 : p->sky == PLAN_SKY_RURAL ? 6.6 : 5.6;
}
