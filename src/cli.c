/* Ephemerides — línea de comandos sin ventana.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "cli.h"
#include "download.h"
#include "i18n.h"
#include "nighttext.h"
#include "planjson.h"
#include "settings.h"
#include "version.h"
#include "../core/sastime.h"
#include "../core/outlook.h"
#include "../core/starplan.h"
#include "../core/catalogs.h"
#include "../core/planner.h"
#include "cardtext.h"

#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *f)
{
    fprintf(f,
        _("Ephemerides %s — la noche y sus eventos.\n\n"
        "Uso: ephemerides [opciones]          (sin acciones abre la ventana)\n\n"
        "  --eclipses [AÑOS]           los eclipses de Sol y de Luna de los próximos años (3) desde el sitio\n"
        "  --plan ARCHIVO              la noche de un plan (.starplan de Star Planner o un plan guardado)\n"
        "  --plan ARCHIVO --json [SALIDA]\n"
        "                              lo mismo ya calculado, en JSON, para otra app (lo usa Observatorium)\n"
        "  --night [FECHA]             la noche: crepúsculos, la Luna y los planetas con sus salidas,\n"
        "                              tránsitos y puestas, y la mejor hora de cada planeta\n"
        "  --site LAT,LON[,ALT]        sitio del observador (por defecto el de Preferencias)\n"
        "  --tz HORAS                  diferencia de la hora local con UTC (por defecto la del sistema)\n"
        "  --data DIR                  carpeta de los datos incluidos (series de la Luna y los planetas)\n"
        "  --data-status               qué datos usa: la copia incluida o la propia, su contenido y vencimiento\n"
        "  --update-data [ID]          baja los datos que cambian seguido (todos, o solo ID) con curl o wget\n"
        "  --version, --help\n\n"
        "FECHA: 2026-12-24 (la noche que empieza esa tarde) o \"2026-12-24 23:30\" (hora local); por defecto, hoy.\n"
        "Longitudes del sitio positivas al Este (Montevideo: -34.90,-56.16).\n"), EP_VERSION);
}

int ep_cli_wants(int argc, char **argv)
{
    static const char *acts[] = { "--night", "--eclipses", "--plan", "--data-status", "--update-data", "--version", "--help", "-h", NULL };
    for (int i = 1; i < argc; i++)
        for (int k = 0; acts[k]; k++)
            if (!strcmp(argv[i], acts[k])) return 1;
    return 0;
}

static const char *opt(int argc, char **argv, const char *name)
{
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], name)) return argv[i + 1];
    return NULL;
}

static int flag(int argc, char **argv, const char *name)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], name)) return 1;
    return 0;
}

/* El argumento que sigue a una opción, si no es otra opción. */
static const char *arg_after(int argc, char **argv, const char *name)
{
    const char *v = opt(argc, argv, name);
    return v && v[0] != '-' ? v : NULL;
}

static int parse_site(const char *s, EpSite *site)
{
    double lat, lon, alt = 0;
    int n = sscanf(s, "%lf,%lf,%lf", &lat, &lon, &alt);
    if (n < 2 || fabs(lat) > 90 || fabs(lon) > 360) return 0;
    site->lat = lat;
    site->lon = lon > 180 ? lon - 360 : lon;
    site->height = alt;
    site->name[0] = 0;   /* sin nombre: se escriben las coordenadas */
    return 1;
}

/* Fecha local de la línea de comandos → JD UTC. Solo la fecha: las 18 h locales de ese día. */
static int parse_local(const char *s, const EpSite *site, double *jd)
{
    double j;
    if (!sas_parse_iso(s, &j)) return 0;
    if (strlen(s) <= 10) j += 18.0 / 24;
    *jd = j - ep_site_offset(site, j) / 24.0;
    /* el desfasaje del instante mismo (por el horario de verano) */
    *jd = j - ep_site_offset(site, *jd) / 24.0;
    return 1;
}

/* Rellena hasta w columnas visibles (las letras con tilde ocupan una columna y dos bytes). */
static void pad(const char *s, int w)
{
    fputs(s, stdout);
    for (int n = (int)g_utf8_strlen(s, -1); n < w; n++) putchar(' ');
}

static int print_night(const EpNightPlan *p)
{
    char d[32], tz[24], site[96], t[16];
    ep_fmt_night_date(p, d, sizeof d);
    ep_fmt_utc_offset(ep_site_offset(&p->site, p->n.from), tz, sizeof tz);
    ep_fmt_site(&p->site, site, sizeof site);
    if (p->site.name[0]) printf(_("Noche del %s · %s (%s) · hora local %s\n\n"), d, p->site.name, site, tz);
    else printf(_("Noche del %s · %s · hora local %s\n\n"), d, site, tz);
    pad(_("Hora"), 7);
    pad(_("Evento"), 38);
    pad(_("Objeto"), 11);
    printf("%s  %s\n", _("Altura"), _("Acimut"));
    int es = strcmp(i18n_lang(), "en") != 0;
    for (int i = 0; i < p->nev; i++) {
        const EpEvent *e = &p->ev[i];
        ep_fmt_local(e->jd, &p->site, t, sizeof t);
        pad(t, 7);
        pad(_(ep_event_name(e->kind)), 38);
        pad(ep_event_object(e), 11);
        double az = ep_az_round(e->az, 1);
        printf("%5.1f°  %5.1f° %s\n", e->alt, az, ep_compass(az, es));
    }
    char line[640];
    ep_moon_summary(p, line, sizeof line);
    printf("\n%s: %s\n", _("Luna"), line);
    printf("\n%s\n", _("Planetas (la mejor hora de la noche):"));
    for (int k = 0; k < EP_NIGHT_PLANETS; k++) {
        const EpNightPlanet *np = &p->planets[k];
        ep_planet_summary(p, np, line, sizeof line);
        printf("  ");
        pad(_(ep_body_name(np->body)), 10);
        printf("%s\n", line);
        ep_planet_detail(np, line, sizeof line);
        if (line[0]) printf("            %s\n", line);
    }
    return 0;
}

static int print_eclipses(const EpSite *site, double years)
{
    double now = sas_jd_now();
    OutEclipse *o = g_new(OutEclipse, 256);
    int n = outlook_eclipses(site, now - 0.5, now + 365.25 * years, o, 256);
    char where[96], tz[24];
    ep_fmt_site(site, where, sizeof where);
    ep_fmt_utc_offset(ep_site_offset(site, now), tz, sizeof tz);
    if (site->name[0])
        printf(_("Eclipses de los próximos %.0f años desde %s (%s) · hora local %s\n\n"), years, site->name, where, tz);
    else
        printf(_("Eclipses de los próximos %.0f años desde %s · hora local %s\n\n"), years, where, tz);
    int es = strcmp(i18n_lang(), "en") != 0;
    for (int i = 0; i < n; i++) {
        const OutEclipse *e = &o[i];
        char t[32];
        double jd = e->kind == OUT_SOLAR && e->local_ok ? e->local.max.jd : e->jd;
        sas_fmt_iso(jd + ep_site_offset(site, jd) / 24.0, t, sizeof t, ' ');
        const char *kind;
        if (e->kind == OUT_SOLAR)
            kind = e->sol->type == 'T' ? _("Sol, total") : e->sol->type == 'A' ? _("Sol, anular") :
                   e->sol->type == 'H' ? _("Sol, híbrido") : _("Sol, parcial");
        else kind = e->lun.kind == LUNECL_TOTAL ? _("Luna, total") : e->lun.kind == LUNECL_PARTIAL ? _("Luna, parcial")
                                                                                                    : _("Luna, penumbral");
        printf("%s  ", t);
        pad(kind, 16);
        if (e->kind == OUT_SOLAR) {
            if (e->vis == VIS_SITE) {
                printf(_("visible desde el sitio: magnitud %.2f, %.0f %%"), e->local.magnitude, e->local.obscuration * 100);
                if (e->local.central) printf(_(", %s %.0f s"), e->local.central == 'T' ? _("totalidad") : _("anularidad"),
                                             e->local.duration_s);
            } else if (e->vis == VIS_NEAR)
                printf(_("visible cerca: a unos %.0f km al %s (magnitud %.2f)"), e->near_km, ep_compass(e->near_bearing, es),
                       e->near_mag);
            else printf("%s", _("no visible desde la región"));
        } else {
            if (e->lun.umbral_mag > 0) printf(_("magnitud umbral %.2f · "), e->lun.umbral_mag);
            else printf(_("magnitud penumbral %.2f · "), e->lun.penumbral_mag);
            if (e->vis == VIS_SITE) printf(_("visible, la Luna a %.0f° en el máximo"), e->moon_alt_max);
            else if (e->penumbral_only) printf("%s", _("solo algo de la fase penumbral"));
            else printf("%s", _("no visible: la Luna bajo el horizonte"));
        }
        printf("\n");
    }
    g_free(o);
    return 0;
}

/* El cielo profundo y la Gran Mancha Roja (si se bajó la tabla de JUPOS). */
static void load_plan_data(void)
{
    char path[1200];
    const Dataset *d = ds_find("dso");
    if (d && cat_dso_load(ds_path(d, path, sizeof path)) < 0)
        fprintf(stderr, _("ephemerides: no se pudo leer el cielo profundo (%s)\n"), path);
    if ((d = ds_find("grs"))) phen_grs_load(ds_path(d, path, sizeof path), sas_jd_now());
    if ((d = ds_find("comets"))) comets_load(ds_path(d, path, sizeof path));
}

static void print_cards(const PlReport *r)
{
    printf("\n");
    for (int i = 0; i < r->ncards; i++) {
        const PlCard *c = &r->card[i];
        char t[16], title[256], sum[512];
        ep_fmt_local(c->jd, &r->site, t, sizeof t);
        card_title(r, c, title, sizeof title);
        card_summary(r, c, sum, sizeof sum);
        printf("%s  %s — %s\n", t, title, sum);
        GString *g = g_string_new("");
        card_detail(r, c, g, 0);
        char **lines = g_strsplit(g->str, "\n", -1);
        for (char **l = lines; *l; l++)
            if (**l) printf("        %s\n", *l);
        g_strfreev(lines);
        g_string_free(g, TRUE);
        printf("\n");
    }
}

static int data_status(void)
{
    for (int i = 0; i < ds_count(); i++) {
        const Dataset *d = ds_at(i);
        DsStatus st;
        ds_status(d, &st);
        char exp[48] = "—";
        if (isfinite(st.expires)) {
            int y, mo, dd, h, mi;
            double s;
            sas_cal(st.expires, &y, &mo, &dd, &h, &mi, &s);
            snprintf(exp, sizeof exp, ds_expired(&st) ? _("venció el %04d-%02d-%02d") : "%04d-%02d-%02d", y, mo, dd);
        }
        printf("%-14s %s\n", d->id, _(d->name));
        printf(_("               copia: %s (%s)\n"), st.user ? _("propia") : _("incluida"), st.path);
        printf(_("               contenido: %s · vence: %s\n"), st.valid ? st.info : _("no válida"), exp);
        if (d->url) printf(_("               se baja de: %s\n"), d->url);
    }
    return 0;
}

static int update_data(const char *id)
{
    int bad = 0, any = 0;
    for (int i = 0; i < ds_count(); i++) {
        const Dataset *d = ds_at(i);
        if (id ? strcmp(id, d->id) : !d->url) continue;
        any = 1;
        char err[512];
        if (dl_fetch_sync(d, err, sizeof err)) printf(_("%s: al día\n"), d->id);
        else { fprintf(stderr, "ephemerides: %s: %s\n", d->id, err); bad = 1; }
    }
    if (!any) { fprintf(stderr, _("ephemerides: no hay datos «%s» (ver --data-status)\n"), id ? id : ""); return 2; }
    return bad;
}

int ep_cli_run(int argc, char **argv)
{
    if (flag(argc, argv, "--help") || flag(argc, argv, "-h")) { usage(stdout); return 0; }
    if (flag(argc, argv, "--version")) { printf("Ephemerides %s\n", EP_VERSION); return 0; }
    Settings st;
    settings_load(&st);
    EpSite site = st.site;
    const char *v;
    if ((v = opt(argc, argv, "--site")) && !parse_site(v, &site)) {
        fprintf(stderr, _("ephemerides: sitio no válido: %s (LAT,LON[,ALT])\n"), v);
        return 2;
    }
    if ((v = opt(argc, argv, "--tz"))) { site.tz_hours = g_ascii_strtod(v, NULL); site.tz_name[0] = 0; }
    char err[512];
    if (!ep_load(app_datadir(), err, sizeof err)) {
        fprintf(stderr, "ephemerides: %s\n", err);
        return 1;
    }
    if (flag(argc, argv, "--data-status")) return data_status();
    if (flag(argc, argv, "--update-data")) return update_data(arg_after(argc, argv, "--update-data"));
    if (flag(argc, argv, "--eclipses")) {
        const char *y = arg_after(argc, argv, "--eclipses");
        double years = y ? g_ascii_strtod(y, NULL) : 3;
        return print_eclipses(&site, years > 0 && years <= 50 ? years : 3);
    }
    if ((v = opt(argc, argv, "--plan"))) {
        EpPlan pl;
        char e2[512];
        size_t l = strlen(v);
        int ok = l > 9 && !strcmp(v + l - 9, ".starplan") ? starplan_read(v, &pl, e2, sizeof e2) : plan_load(v, &pl);
        if (!ok) { fprintf(stderr, _("ephemerides: no se pudo leer el plan %s\n"), v); return 1; }
        EpSite ps;
        plan_site(&pl, &ps);
        if (flag(argc, argv, "--json")) {           /* ya calculada, para otra app: «-» o sin archivo, a la salida */
            const char *to = opt(argc, argv, "--json");
            if (!to || !strncmp(to, "--", 2)) to = "-";
            load_plan_data();
            PlReport *rep = g_new(PlReport, 1);
            planner_build(&pl, rep);
            int done = planjson_write(&pl, rep, to);
            if (!done) fprintf(stderr, _("ephemerides: no se pudo escribir %s\n"), to);
            g_free(rep);
            plan_free(&pl);
            return !done;
        }
        double from, to;
        plan_window(&pl, &from, &to);
        EpNightPlan *p = g_new(EpNightPlan, 1);
        ep_night_plan_window(&ps, from, to, p);
        printf("%s\n", pl.name);
        int r = print_night(p);
        g_free(p);
        load_plan_data();
        PlReport *rep = g_new(PlReport, 1);
        planner_build(&pl, rep);
        print_cards(rep);
        g_free(rep);
        plan_free(&pl);
        return r;
    }
    if (flag(argc, argv, "--night")) {
        double jd = sas_jd_now();
        if ((v = arg_after(argc, argv, "--night")) && !parse_local(v, &site, &jd)) {
            fprintf(stderr, _("ephemerides: fecha no válida: %s\n"), v);
            return 2;
        }
        EpNightPlan *p = g_new(EpNightPlan, 1);
        ep_night_plan(jd, &site, p);
        int r = print_night(p);
        g_free(p);
        return r;
    }
    usage(stderr);
    return 2;
}
