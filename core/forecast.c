/* Ephemerides — el pronóstico y el Sol del día. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "forecast.h"
#include "json.h"
#include "sastime.h"

void fc_openmeteo_url(double lat, double lon, const char *date, const char *end, char *out, size_t n)
{
    snprintf(out, n,
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&hourly=cloud_cover,cloud_cover_low,cloud_cover_mid,cloud_cover_high,temperature_2m,"
             "relative_humidity_2m,dew_point_2m,wind_speed_10m&start_date=%s&end_date=%s&timezone=GMT"
             "&wind_speed_unit=kmh",
             lat, lon, date, end);
}

void fc_seventimer_url(double lat, double lon, char *out, size_t n)
{
    snprintf(out, n, "https://www.7timer.info/bin/astro.php?lon=%.3f&lat=%.3f&ac=0&unit=metric&output=json&tzshift=0",
             lon, lat);
}

int fc_in_range(double from, double to, double now) { return from - now <= FC_DAYS && to >= now - 1; }
int fc_seeing_in_range(double from, double now) { return from - now < 3; }

static int inum(const JVal *a, int i) { const JVal *v = json_at(a, i); return json_is(v, J_NUM) ? (int)lround(v->num) : -1; }
static double dnum(const JVal *a, int i) { const JVal *v = json_at(a, i); return json_is(v, J_NUM) ? v->num : NAN; }

int fc_parse_openmeteo(const char *path, double from, double to, Forecast *f)
{
    JVal *o = json_load(path);
    if (!o) return -1;
    JVal *h = json_get(o, "hourly"), *times = json_get(h, "time");
    if (!json_is(times, J_ARR)) { json_free(o); return -1; }
    /* con timezone=GMT las horas vienen en UTC; si no, se corrige con utc_offset_seconds */
    double off = json_num(json_get(o, "utc_offset_seconds"), 0) / 86400.0;
    JVal *cc = json_get(h, "cloud_cover"), *lo = json_get(h, "cloud_cover_low"), *mi = json_get(h, "cloud_cover_mid");
    JVal *hi = json_get(h, "cloud_cover_high"), *t = json_get(h, "temperature_2m"), *rh = json_get(h, "relative_humidity_2m");
    JVal *dw = json_get(h, "dew_point_2m"), *w = json_get(h, "wind_speed_10m");
    f->nhours = 0;
    for (int i = 0; i < json_len(times) && f->nhours < FC_MAX_HOURS; i++) {
        int y, mo, d, hh, mm;
        if (sscanf(json_str(json_at(times, i), ""), "%d-%d-%dT%d:%d", &y, &mo, &d, &hh, &mm) != 5) continue;
        double jd = sas_jd(y, mo, d, hh, mm, 0) - off;
        if (jd < from - 1.0 / 24 || jd > to + 1.0 / 24) continue;
        f->hour[f->nhours++] = (FcHour){ jd, inum(cc, i), inum(lo, i), inum(mi, i), inum(hi, i),
                                         dnum(t, i), dnum(rh, i), dnum(dw, i), dnum(w, i) };
    }
    json_free(o);
    return f->nhours;
}

int fc_parse_seventimer(const char *path, double from, double to, Forecast *f)
{
    JVal *o = json_load(path);
    if (!o) return -1;
    const char *init = json_str(json_get(o, "init"), "");
    int y, mo, d, h;
    JVal *a = json_get(o, "dataseries");
    if (sscanf(init, "%4d%2d%2d%2d", &y, &mo, &d, &h) != 4 || !json_is(a, J_ARR)) { json_free(o); return -1; }
    double j0 = sas_jd(y, mo, d, h, 0, 0);
    f->nseeing = 0;
    for (int i = 0; i < json_len(a) && f->nseeing < FC_MAX_SEEING; i++) {
        JVal *p = json_at(a, i);
        double jd = j0 + json_num(json_get(p, "timepoint"), 0) / 24.0;
        int s = (int)json_num(json_get(p, "seeing"), 0);
        if (s < 1 || s > 8 || jd < from - 3.0 / 24 || jd > to + 3.0 / 24) continue;
        f->seeing[f->nseeing++] = (FcSeeing){ jd, s, (int)json_num(json_get(p, "transparency"), 0),
                                              (int)json_num(json_get(p, "cloudcover"), 0) };
    }
    json_free(o);
    return f->nseeing;
}

double fc_seeing_arcsec(int i)
{
    static const double A[] = { 0.4, 0.62, 0.87, 1.12, 1.37, 1.75, 2.25, 2.8 };
    return A[i < 1 ? 0 : i > 8 ? 7 : i - 1];
}

int fc_dew_risk(const FcHour *h) { return !isnan(h->temp) && !isnan(h->dew) && h->temp - h->dew < 2.5; }

const FcHour *fc_hour_at(const Forecast *f, double jd)
{
    const FcHour *b = NULL;
    for (int i = 0; i < f->nhours; i++)
        if (!b || fabs(f->hour[i].jd - jd) < fabs(b->jd - jd)) b = &f->hour[i];
    return b && fabs(b->jd - jd) <= 1.5 / 24 ? b : NULL;
}

const FcSeeing *fc_seeing_at(const Forecast *f, double jd)
{
    const FcSeeing *b = NULL;
    for (int i = 0; i < f->nseeing; i++)
        if (!b || fabs(f->seeing[i].jd - jd) < fabs(b->jd - jd)) b = &f->seeing[i];
    return b && fabs(b->jd - jd) <= 3.0 / 24 ? b : NULL;
}

/* ------------------------------------------------------------------ el Sol */
int fc_parse_regions(const char *path, FcSolar *s)
{
    JVal *a = json_load(path);
    if (!json_is(a, J_ARR)) { json_free(a); return -1; }
    const char *last = "";
    for (int i = 0; i < json_len(a); i++) {
        const char *d = json_str(json_get(json_at(a, i), "observed_date"), "");
        if (strcmp(d, last) > 0) last = d;
    }
    snprintf(s->date, sizeof s->date, "%s", last);
    s->nregions = 0;
    for (int i = 0; i < json_len(a) && s->nregions < 48; i++) {
        JVal *o = json_at(a, i);
        if (strcmp(json_str(json_get(o, "observed_date"), ""), last)) continue;
        int num = (int)json_num(json_get(o, "region"), 0), dup = 0;
        if (num <= 0) continue;
        for (int k = 0; k < s->nregions; k++) dup |= s->region[k].number == num;
        if (dup) continue;
        FcRegion *r = &s->region[s->nregions++];
        r->number = num;
        snprintf(r->location, sizeof r->location, "%s", json_str(json_get(o, "location"), ""));
        JVal *sp = json_get(o, "number_spots");
        if (!json_is(sp, J_NUM)) sp = json_get(o, "spot_count");
        r->spots = json_is(sp, J_NUM) ? (int)sp->num : -1;
        JVal *ar = json_get(o, "area");
        r->area = json_is(ar, J_NUM) ? (int)ar->num : -1;
        snprintf(r->cls, sizeof r->cls, "%s", json_str(json_get(o, "spot_class"), ""));
    }
    json_free(a);
    return s->nregions;
}

int fc_parse_predicted(const char *path, const char *month, FcSolar *s)
{
    s->predicted_ssn = NAN;
    JVal *a = json_load(path);
    if (!json_is(a, J_ARR)) { json_free(a); return 0; }
    for (int i = 0; i < json_len(a); i++) {
        JVal *o = json_at(a, i);
        if (!strncmp(json_str(json_get(o, "time-tag"), ""), month, strlen(month))) {
            s->predicted_ssn = json_num(json_get(o, "predicted_ssn"), NAN);
            break;
        }
    }
    json_free(a);
    return !isnan(s->predicted_ssn);
}
