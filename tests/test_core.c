/* Pruebas del núcleo (sin GTK): make test.
 * Los ejemplos resueltos de Meeus (Astronomical Algorithms, 2.ª ed.), ELP/MPP02 y VSOP87A contra sus series
 * completas (las mismas referencias que Ephem Calc), las fechas y los crepúsculos.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "../core/ephem.h"
#include "../core/elp.h"
#include "../core/night.h"
#include "../core/profile.h"
#include "../core/datasets.h"
#include "../core/solecl.h"
#include "../core/lunecl.h"
#include "../core/outlook.h"
#include "../core/starplan.h"
#include "../core/sastime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails, checks;

static void near(const char *what, double got, double want, double tol)
{
    checks++;
    if (!(fabs(got - want) <= tol)) {
        fails++;
        printf("FALLA %s: %.6f, se esperaba %.6f ± %g\n", what, got, want, tol);
    }
}

static void ok(const char *what, int cond)
{
    checks++;
    if (!cond) {
        fails++;
        printf("FALLA %s\n", what);
    }
}

/* El JD UTC de un instante dado en TD (los ejemplos de Meeus vienen en TD). */
static double utc_of_td(double jde)
{
    double jd = jde - 60.0 / 86400.0;
    for (int k = 0; k < 3; k++) jd = jde - sas_tt_utc(jd) / 86400.0;
    return jd;
}

static double angdiff(double a, double b)
{
    double d = fmod(a - b + 540.0, 360.0) - 180.0;
    return d;
}

static void test_time(void)
{
    near("JD 1957-10-04.81 (Meeus 7.a)", sas_jd(1957, 10, 4, 19, 26, 24), 2436116.31, 1e-6);
    near("JD de J2000.0", sas_jd(2000, 1, 1, 12, 0, 0), 2451545.0, 1e-9);
    int y, mo, d, h, mi;
    double s;
    sas_cal(2436116.31, &y, &mo, &d, &h, &mi, &s);
    ok("calendario de 2436116.31", y == 1957 && mo == 10 && d == 4 && h == 19 && mi == 26);
    double jd;
    ok("ISO con segundos", sas_parse_iso("2026-12-24 23:30:15.5", &jd));
    sas_cal(jd, &y, &mo, &d, &h, &mi, &s);
    near("ISO: segundos", s, 15.5, 1e-3);
    ok("ISO incompleta rechazada", !sas_parse_iso("2026-12-24 23", &jd));
    char buf[32];
    sas_fmt_iso(sas_jd(2026, 12, 24, 23, 59, 59.6), buf, sizeof buf, 'T');
    ok("ISO con T redondea al segundo", !strcmp(buf, "2026-12-25T00:00:00Z"));
    near("TT − UTC en 2026", sas_tt_utc(sas_jd(2026, 1, 1, 0, 0, 0)), 69.184, 1e-9);
    near("TT − UTC en 1992", sas_tt_utc(sas_jd(1992, 10, 13, 0, 0, 0)), 59.184, 1e-9);
    near("huso fijo", sas_utc_offset(2461000.5, -3), -3, 0);
}

static void test_elp_vsop(void)
{
    /* ELP/MPP02 completa (ajuste DE405), calculada por tools/elp.py, que reproduce los casos de prueba de los
     * autores a 0.01 m */
    static const double ref[5][4] = {
        { 2451545.0, -291608.3230, -274979.8073, 36271.1762 },
        { 2460000.5, 299660.3511, 236798.7008, 1637.1853 },
        { 2461368.25, 237757.4043, 272960.1764, 31552.3811 },
        { 2466000.75, -121318.2772, -344885.2513, 5731.7563 },
        { 2488069.5, -339519.6185, 151148.1184, 7061.5702 },
    };
    for (int k = 0; k < 5; k++) {
        double p[3];
        elp_position((ref[k][0] - SAS_J2000) / 36525.0, p);
        double ang = pr_angle(p, ref[k] + 1) / PR_AS;
        char what[64];
        snprintf(what, sizeof what, "ELP ángulo en %.2f (″)", ref[k][0]);
        near(what, ang, 0, 0.1);
        snprintf(what, sizeof what, "ELP distancia en %.2f (km)", ref[k][0]);
        near(what, pr_len(p), pr_len(ref[k] + 1), 1.0);
    }
    /* VSOP87A completa en 2460000.5 */
    static const struct { VsopBody b; double x[3]; } vr[] = {
        { VSOP_EARTH, { -0.9026749524, 0.4058469400, -0.0000161603 } },
        { VSOP_VENUS, { 0.4827664481, 0.5374496050, -0.0204780587 } },
        { VSOP_MARS, { -0.6588586839, 1.4821908061, 0.0472257705 } },
        { VSOP_JUPITER, { 4.7279075580, 1.4664672531, -0.1118687342 } },
        { VSOP_SATURN, { 8.2982019005, -5.2485009347, -0.2389820709 } },
    };
    double tm = (2460000.5 - SAS_J2000) / 365250.0, e[3];
    vsop_helio(VSOP_EARTH, tm, e);
    for (int k = 0; k < 5; k++) {
        double p[3];
        vsop_helio(vr[k].b, tm, p);
        char what[64];
        for (int i = 0; i < 3; i++) {
            snprintf(what, sizeof what, "VSOP %s[%d]", vsop_name(vr[k].b), i);
            near(what, p[i], vr[k].x[i], 3e-6);
        }
        if (vr[k].b != VSOP_EARTH) {
            double g[3], gr[3];
            pr_sub(p, e, g);
            pr_sub(vr[k].x, vr[0].x, gr);
            snprintf(what, sizeof what, "VSOP %s geocéntrico (″)", vsop_name(vr[k].b));
            near(what, pr_angle(g, gr) / PR_AS, 0, 0.15);
        }
    }
}

static void test_meeus(void)
{
    EpSite geo = { "", 0, 0, 0, 0, "" };
    EpPos p;
    double t, lon, lat, v[3];

    /* 25.b: el Sol de 1992 oct. 13, 0h TD, por VSOP87: α 13h13m30.749s, δ −7°47′01.74″ */
    double jd = utc_of_td(2448908.5);
    t = sas_centuries_tt(jd);
    pr_sun(jd, t, v, NULL);
    double ra, dec;
    pr_radec(v, &ra, &dec);
    near("Sol 25.b α (″)", angdiff(ra / PR_D2R, 198.378121) * 3600 * cos(dec), 0, 1.0);
    near("Sol 25.b δ (″)", (dec / PR_D2R + 7.783817) * 3600, 0, 1.0);

    /* 47.a: la Luna de 1992 abr. 12, 0h TD: λ 133.167265 (aparente), β −3.229126, Δ 368409.7 km,
     * α 134.688470, δ 13.768368 (Meeus usa la serie de 47.A; ELP/MPP02 difiere en algunos segundos de arco) */
    jd = utc_of_td(2448724.5);
    t = sas_centuries_tt(jd);
    double vel[3];
    pr_earth_velocity(t, vel);
    pr_moon(jd, vel, t, v);
    pr_ecliptic_of_date(v, t, &lon, &lat);
    near("Luna 47.a λ (″)", angdiff(lon / PR_D2R, 133.167265) * 3600, 0, 10.0);
    near("Luna 47.a β (″)", (lat / PR_D2R + 3.229126) * 3600, 0, 5.0);
    near("Luna 47.a Δ (km)", pr_len(v) * PR_A_E, 368409.7, 30.0);
    pr_radec(v, &ra, &dec);
    near("Luna 47.a α", ra / PR_D2R, 134.688470, 0.004);
    near("Luna 47.a δ", dec / PR_D2R, 13.768368, 0.003);

    /* 53.a: la libración de la misma fecha: l −1.206, b 4.194 (ópticas), l0 = 67.89 → colongitud 22.11, b0 1.46 */
    EpLibration lib;
    ep_libration(jd, &lib);
    near("libración 53.a l", lib.l, -1.206, 0.05);
    near("libración 53.a b", lib.b, 4.194, 0.05);
    near("libración 53.a colongitud", lib.colongitude, 90 - 67.89, 0.05);
    near("libración 53.a b0", lib.b0, 1.46, 0.05);

    /* 33.a: Venus en 1992 dic. 20, 0h TD: α 21h04m41.454s, δ −18°53′16.84″ (aparentes, con VSOP87 completa) */
    jd = utc_of_td(2448976.5);
    ep_position(EP_VENUS, jd, &geo, &p);
    t = sas_centuries_tt(jd);
    pr_radec(p.geo, &ra, &dec);
    near("Venus 33.a α (″)", angdiff(ra / PR_D2R, 316.172725) * 3600 * cos(dec), 0, 0.5);
    near("Venus 33.a δ (″)", (dec / PR_D2R + 18.888011) * 3600, 0, 0.5);
    EpPlanet ve;
    ep_planet(EP_VENUS, jd, &ve);
    near("Venus 33.a Δ (UA)", ve.delta, 0.910947, 2e-5);
    near("Venus 41.a fase k", ve.fraction, 0.647, 0.002);
    /* la magnitud usa la fórmula del Astronomical Almanac (Mallama), no la vieja de Meeus 41.a (−3.8) */
    near("Venus magnitud (Almanaque)", ve.magnitude, -4.22, 0.02);

    /* 45.a: los anillos de Saturno en 1992 dic. 16, 0h TD: B 16.442, a 35.87″ */
    jd = utc_of_td(2448972.50068);
    EpPlanet sa;
    EpRings rg;
    ep_planet(EP_SATURN, jd, &sa);
    ep_saturn_rings(&sa, &rg);
    near("Saturno 45.a B", rg.b, 16.442, 0.02);
    near("Saturno 45.a a (″)", rg.a, 35.87, 0.05);
    near("Saturno 45.a b (″)", rg.b_axis, 10.15, 0.05);

    /* 43.a y 44.a: Júpiter en la misma fecha (sin la pequeña corrección de fase de Meeus, 0.4°) */
    EpJupiter j;
    ep_jupiter(jd, &j);
    near("Júpiter 43.a ω1", j.omega1, 268.06, 0.5);
    near("Júpiter 43.a ω2", j.omega2, 72.74, 0.5);
    static const double X[4] = { -3.44, 7.44, 1.24, 7.08 }, Y[4] = { 0.21, 0.25, 0.65, 1.10 };
    for (int i = 0; i < 4; i++) {
        char what[32];
        snprintf(what, sizeof what, "Júpiter 44.a X%d", i + 1);
        near(what, j.moons[i].x, X[i], 0.06);
        snprintf(what, sizeof what, "Júpiter 44.a Y%d", i + 1);
        near(what, j.moons[i].y, Y[i], 0.1);
    }
}

/* El Sol de baja precisión del Almanaque (el de Ephem.kt), para comparar los crepúsculos con otro cálculo. */
static double low_sun_alt(double jd, void *data)
{
    const EpSite *s = data;
    double n = jd + 69.184 / 86400.0 - SAS_J2000;
    double l = 280.460 + 0.9856474 * n, g = (357.528 + 0.9856003 * n) * PR_D2R;
    double lon = (l + 1.915 * sin(g) + 0.020 * sin(2 * g)) * PR_D2R;
    double e = (23.439291 - 0.0130042 * n / 36525.0) * PR_D2R;
    double ra = atan2(sin(lon) * cos(e), cos(lon)), dec = asin(sin(e) * sin(lon));
    double tu = (jd - SAS_J2000);
    double gmst = (280.46061837 + 360.98564736629 * tu) * PR_D2R;
    double h = gmst + s->lon * PR_D2R - ra, la = s->lat * PR_D2R;
    return asin(sin(la) * sin(dec) + cos(la) * cos(dec) * cos(h)) / PR_D2R;
}

static void test_night(void)
{
    EpSite mvd = { "Montevideo", -34.9, -56.16, 30, -3, "" };
    double jd = sas_jd(2026, 12, 24, 23, 0, 0);   /* 20 h en Montevideo */
    EpNight n;
    ep_night(jd, &mvd, &n);
    near("mediodía local de la noche", n.from, sas_jd(2026, 12, 24, 15, 0, 0), 1e-9);
    ok("orden de los crepúsculos", n.sunset < n.civil_dusk && n.civil_dusk < n.nautical_dusk &&
       n.nautical_dusk < n.astro_dusk && n.astro_dusk < n.astro_dawn && n.astro_dawn < n.nautical_dawn &&
       n.nautical_dawn < n.civil_dawn && n.civil_dawn < n.sunrise);
    near("altura del Sol en la puesta", ep_altitude(EP_SUN, n.sunset, &mvd), -0.833, 1e-3);
    near("altura del Sol al fin del crepúsculo astronómico", ep_altitude(EP_SUN, n.astro_dusk, &mvd), -18, 1e-3);
    /* contra el Sol de baja precisión: el mismo instante con menos de un minuto de diferencia */
    double at[4];
    int up[4];
    int k = ep_crossings(low_sun_alt, &mvd, -0.833, n.from, n.to, 10.0 / 1440, at, up, 4);
    ok("puesta con el Sol de baja precisión", k >= 1 && !up[0]);
    if (k >= 1) near("puesta: VSOP contra baja precisión (s)", (n.sunset - at[0]) * 86400, 0, 60);
    ok("la Luna sale o se pone esa noche", !isnan(n.moonrise) || !isnan(n.moonset));
    /* el eclipse total de Luna del 3-mar-2026 (máximo 11:33 UT): Luna llena, elongación casi 180° */
    EpMoonPhase ph;
    ep_moon_phase(sas_jd(2026, 3, 3, 11, 33, 0), &ph);
    near("Luna del eclipse del 3-mar-2026: fracción", ph.fraction, 1.0, 0.001);
    near("Luna del eclipse: elongación", ph.elongation, 180, 1.0);
    ep_moon_phase(sas_jd(2026, 3, 3, 0, 0, 0), &ph);
    ok("antes de la llena crece", ph.waxing);

    /* las noches del hemisferio norte en verano no tienen noche astronómica: NAN, no basura */
    EpSite oslo = { "Oslo", 59.91, 10.75, 0, 2, "" };
    ep_night(sas_jd(2026, 6, 21, 20, 0, 0), &oslo, &n);
    ok("Oslo en junio: sin crepúsculo astronómico", isnan(n.astro_dusk) && isnan(n.astro_dawn));
    ok("Oslo en junio: el Sol se pone", !isnan(n.sunset) && !isnan(n.sunrise));

    /* el tránsito de Júpiter: la altura del tránsito es la máxima de la noche */
    double rise, tr, set, ta;
    ep_night(sas_jd(2026, 12, 24, 23, 0, 0), &mvd, &n);
    ep_rise_transit_set(EP_JUPITER, &mvd, n.from, n.to, -0.5667, &rise, &tr, &set, &ta);
    ok("Júpiter culmina en la noche", !isnan(tr));
    if (!isnan(tr)) {
        ok("Júpiter: más bajo 15 min antes del tránsito", ep_altitude(EP_JUPITER, tr - 0.01, &mvd) < ta);
        ok("Júpiter: más bajo 15 min después del tránsito", ep_altitude(EP_JUPITER, tr + 0.01, &mvd) < ta);
    }
}

static void test_plan(void)
{
    EpSite mvd = { "Montevideo", -34.9, -56.16, 30, -3, "" };
    EpNightPlan p;
    ep_night_plan(sas_jd(2026, 12, 24, 23, 0, 0), &mvd, &p);
    ok("la noche tiene eventos", p.nev >= 8);
    int sorted = 1;
    for (int i = 1; i < p.nev; i++)
        if (p.ev[i].jd < p.ev[i - 1].jd) sorted = 0;
    ok("eventos en orden horario", sorted);
    near("la noche para observar empieza con el crepúsculo civil", p.dark_from, p.n.civil_dusk, 0);
    /* las alturas interpoladas de los planetas contra el motor completo */
    for (int k = 0; k < EP_NIGHT_PLANETS; k++)
        for (int i = 0; i < EP_NIGHT_SAMPLES; i += 18) {
            char what[64];
            snprintf(what, sizeof what, "%s: altura interpolada a las %d·10 min", ep_body_name(EP_MERCURY + k), i);
            near(what, p.planet_alt[k][i], ep_altitude(EP_MERCURY + k, p.t[i], &mvd), 0.01);
        }
    for (int i = 0; i < p.nev; i++)
        if (p.ev[i].body >= EP_MERCURY && p.ev[i].kind == EV_RISE)
            near("altura del planeta en su salida", ep_altitude(p.ev[i].body, p.ev[i].jd, &mvd), -0.5667, 0.01);
}

static void test_profile(void)
{
    const char *path = "/tmp/ephemerides-test-profile.json";
    /* uno como el sculptor_profile.json de Android: sin sitios, con una clave que este módulo no conoce */
    FILE *f = fopen(path, "w");
    fputs("{\"format\": \"sculptor-profile\", \"version\": 1, \"updated\": 1764700000000, \"source\": \"starplanner\",\n"
          " \"observer\": \"Observador \\\"del Pinar\\\" Ñandú\",\n"
          " \"gear\": [{\"id\": \"t1\", \"kind\": \"telescope\", \"name\": \"Refractor 80/1200\", \"aperture\": 80, \"focal\": 1200},\n"
          "          {\"id\": \"e1\", \"kind\": \"eyepiece\", \"name\": \"12.5 mm\", \"focal\": 12.5, \"afov\": 52}],\n"
          " \"uranographia\": {\"style\": \"tirion\", \"limits\": [6.5, 9]}}\n", f);
    fclose(f);
    SasProfile p;
    ok("perfil de Android: se lee", sas_profile_load(&p, path));
    ok("perfil de Android: observador con comillas y Ñ", !strcmp(p.observer, "Observador \"del Pinar\" Ñandú"));
    ok("perfil de Android: dos equipos, sin sitios", p.ngear == 2 && p.nsites == 0 && p.current == -1);
    near("perfil: abertura", p.gear[0].aperture, 80, 0);
    ok("perfil: el ocular no tiene abertura", isnan(p.gear[1].aperture));
    SasSite s = { "El Pinar", -34.80, -55.91, 20, NAN };
    sas_profile_set_site(&p, &s);
    SasSite s2 = { "Montevideo", -34.90, -56.16, 30, -3 };
    sas_profile_set_site(&p, &s2);
    s.height = 25;
    sas_profile_set_site(&p, &s);   /* reemplaza por nombre y queda en uso */
    ok("perfil: dos sitios, El Pinar en uso", p.nsites == 2 && p.current == 0);
    ok("perfil: se guarda", sas_profile_save(&p, path, "ephemerides"));
    sas_profile_free(&p);
    ok("perfil: se vuelve a leer", sas_profile_load(&p, path));
    ok("perfil: lo guardó ephemerides", !strcmp(p.source, "ephemerides") && p.updated > 1764700000000LL);
    ok("perfil: el sitio en uso", p.current == 0 && !strcmp(p.sites[0].name, "El Pinar"));
    near("perfil: altura reemplazada", p.sites[0].height, 25, 0);
    ok("perfil: hora del sistema", isnan(p.sites[0].tz_hours));
    near("perfil: huso fijo", p.sites[1].tz_hours, -3, 0);
    near("perfil: focal del ocular", p.gear[1].focal, 12.5, 0);
    ok("perfil: observador intacto", !strcmp(p.observer, "Observador \"del Pinar\" Ñandú"));
    sas_profile_free(&p);
    /* la clave de otra app sigue ahí */
    FILE *g = fopen(path, "r");
    char buf[4096];
    size_t n = fread(buf, 1, sizeof buf - 1, g);
    buf[n] = 0;
    fclose(g);
    ok("perfil: conserva las claves de otras apps", strstr(buf, "\"uranographia\": {\"style\": \"tirion\", \"limits\": [6.5, 9]}") != NULL);
    sas_profile_load(&p, path);
    sas_profile_remove_site(&p, 0);
    ok("perfil: quitar el sitio en uso pasa al otro", p.nsites == 1 && p.current == 0 && !strcmp(p.sites[0].name, "Montevideo"));
    SasGear gb = { "", "barlow", "Barlow 2×", NAN, NAN, NAN, 2, NAN };
    int k = sas_profile_set_gear(&p, &gb);
    ok("perfil: equipo nuevo con id inventado", k == 2 && p.gear[2].id[0]);
    sas_profile_free(&p);
    ok("perfil: un archivo que no es perfil no se lee", !sas_profile_load(&p, "data/moon/elpmpp02.txt"));
    sas_profile_free(&p);
    unlink(path);
}

static void test_datasets(const char *data)
{
    ds_set_dirs(data, "/tmp/ephemerides-test-data");
    const Dataset *d = ds_find("leap-seconds");
    ok("datos: los segundos intercalares están registrados", d && d->url && d->policy == DS_ON_START);
    DsStatus st;
    ds_status(d, &st);
    ok("datos: la tabla incluida es válida, sin vencimiento", st.exists && st.valid && !st.user && isnan(st.expires));
    near("datos: TT − UTC con la tabla incluida", (sas_leap_load(st.path), sas_tt_utc(sas_jd(2026, 1, 1, 0, 0, 0))), 69.184, 0);
    /* una copia «bajada» con la línea de vencimiento y un segundo intercalar imaginario en 2030 */
    const char *src = "/tmp/ephemerides-test-leap.dat";
    FILE *in = fopen(st.path, "r"), *out = fopen(src, "w");
    char line[256];
    fputs("#  File expires on 28 June 2031\n", out);
    while (fgets(line, sizeof line, in)) fputs(line, out);
    fputs("    62683.0    1  7 2030       38\n", out);
    fclose(in);
    fclose(out);
    char err[256];
    ok("datos: se instala la copia nueva", ds_install(d, src, err, sizeof err));
    ds_status(d, &st);
    ok("datos: la copia del usuario tiene prioridad", st.user && st.valid);
    near("datos: vencimiento leído", st.expires, sas_jd(2031, 6, 28, 0, 0, 0), 1e-6);
    ok("datos: no venció", !ds_expired(&st));
    near("datos: TT − UTC en 2031 con la copia nueva", sas_tt_utc(sas_jd(2031, 1, 1, 0, 0, 0)), 70.184, 0);
    near("datos: TT − UTC en 2026 sigue igual", sas_tt_utc(sas_jd(2026, 1, 1, 0, 0, 0)), 69.184, 0);
    /* un archivo que no es una tabla de segundos intercalares no se instala */
    out = fopen(src, "w");
    fputs("<html>Not found</html>\n", out);
    fclose(out);
    ok("datos: una página de error no se instala", !ds_install(d, src, err, sizeof err));
    ds_status(d, &st);
    ok("datos: sigue la copia buena", st.user && st.valid);
    ok("datos: volver al incluido", ds_revert(d));
    ds_status(d, &st);
    ok("datos: de nuevo la incluida", !st.user && st.valid);
    near("datos: TT − UTC en 2031 con la incluida", sas_tt_utc(sas_jd(2031, 1, 1, 0, 0, 0)), 69.184, 0);
    for (int i = 0; i < ds_count(); i++) {
        ds_status(ds_at(i), &st);
        char what[96];
        snprintf(what, sizeof what, "datos: %s incluido y válido", ds_at(i)->id);
        ok(what, st.exists && st.valid);
    }
    unlink(src);
}

static const SolEclipse *solar_of(int y, int m)
{
    for (int i = 0; i < solecl_count(); i++)
        if (solecl_at(i)->year == y && solecl_at(i)->month == m) return solecl_at(i);
    return NULL;
}

static void test_eclipses(void)
{
    ok("eclipses de Sol: el catálogo 2000–2100", solecl_count() > 200);
    const SolEclipse *e = solar_of(2027, 2);
    ok("eclipse del 6-feb-2027: anular", e && e->type == 'A');
    if (!e) return;
    /* máximo general 15:59 UT (NASA) */
    near("6-feb-2027: máximo general (s)", (solecl_greatest(e) - sas_jd(2027, 2, 6, 16, 0, 0)) * 86400, 0, 90);
    /* La Paloma: anularidad 15:37:43 – 15:44:15 UT, 6 min 32 s (circunstancias locales publicadas) */
    SolLocal l;
    ok("La Paloma: el eclipse se ve", solecl_local(e, -34.66869, -54.15197, 0, &l) && solecl_local_visible(&l));
    ok("La Paloma: en la franja anular", l.central == 'A');
    near("La Paloma: C2 (s)", (l.c2.jd - sas_jd(2027, 2, 6, 15, 37, 43)) * 86400, 0, 20);
    near("La Paloma: C3 (s)", (l.c3.jd - sas_jd(2027, 2, 6, 15, 44, 15)) * 86400, 0, 20);
    near("La Paloma: duración (s)", l.duration_s, 392, 15);
    /* Rocha, como lo da Ephem Calc (PDF del 2-dic-2026): C1 10:54, máx. 12:40, C4 14:23 (UTC−3), mag. 0.93, 86 %, 5 min 12 s */
    ok("Rocha: el eclipse se ve", solecl_local(e, -34.48, -54.30, 10, &l));
    near("Rocha: C1 (s)", (l.c1.jd - sas_jd(2027, 2, 6, 13, 54, 0)) * 86400, 0, 60);
    near("Rocha: máximo (s)", (l.max.jd - sas_jd(2027, 2, 6, 15, 40, 0)) * 86400, 0, 60);
    near("Rocha: C4 (s)", (l.c4.jd - sas_jd(2027, 2, 6, 17, 23, 0)) * 86400, 0, 60);
    near("Rocha: magnitud", l.magnitude, 0.93, 0.006);
    near("Rocha: oscurecimiento", l.obscuration, 0.86, 0.006);
    near("Rocha: anularidad (s)", l.duration_s, 312, 6);
    near("Rocha: Sol en el máximo", l.max.sun_alt, 71, 1);
    /* Dallas 2024: totalidad de unos 3 min 50 s, máximo 18:42:35 UT */
    e = solar_of(2024, 4);
    ok("Dallas 2024: total", e && solecl_local(e, 32.7767, -96.7970, 0, &l) && l.central == 'T');
    near("Dallas 2024: máximo (s)", (l.max.jd - sas_jd(2024, 4, 8, 18, 42, 35)) * 86400, 0, 60);
    near("Dallas 2024: totalidad (s)", l.duration_s, 230, 20);
    ok("Dallas 2024 no se ve desde Montevideo", !solecl_local(e, -34.9, -56.16, 0, &l));
    double lat, lon;
    e = solar_of(2027, 2);
    ok("6-feb-2027: la línea central pasa cerca de La Paloma", e != NULL);
    double best = 1e9;
    for (double t = e->tmin; t <= e->tmax; t += 1.0 / 60)
        if (solecl_center(e, t, &lat, &lon)) {
            double dd = hypot(lat + 34.7, lon + 54.2);
            if (dd < best) best = dd;
        }
    near("6-feb-2027: distancia de la línea central a 34.7° S 54.2° O (°)", best, 0, 1.5);

    /* Luna: 2026 total el 3-mar y parcial el 28-ago; 2027, tres penumbrales */
    LunEclipse le[8];
    int n = lunecl_between(sas_jd(2026, 1, 1, 0, 0, 0), sas_jd(2028, 1, 1, 0, 0, 0), le, 8);
    near("eclipses de Luna 2026–2027", n, 5, 0);
    ok("3-mar-2026: total", n > 0 && le[0].kind == LUNECL_TOTAL);
    near("3-mar-2026: máximo (s)", (le[0].max - sas_jd(2026, 3, 3, 11, 33, 0)) * 86400, 0, 300);
    near("3-mar-2026: magnitud umbral", le[0].umbral_mag, 1.15, 0.03);
    near("3-mar-2026: totalidad (min)", (le[0].u3 - le[0].u2) * 1440, 58, 3);
    ok("28-ago-2026: parcial", n > 1 && le[1].kind == LUNECL_PARTIAL);
    near("28-ago-2026: máximo (s)", (le[1].max - sas_jd(2026, 8, 28, 4, 13, 0)) * 86400, 0, 600);
    near("28-ago-2026: magnitud umbral", le[1].umbral_mag, 0.93, 0.03);
    for (int i = 2; i < n; i++) ok("2027: penumbral", le[i].kind == LUNECL_PENUMBRAL);
    LunEclipse x;
    ok("Luna llena del 24-nov-2026: sin eclipse", !lunecl_around(sas_jd(2026, 11, 24, 12, 0, 0), &x));

    /* lo que ve Montevideo en 2026–2027 */
    EpSite mvd = { "Montevideo", -34.9, -56.16, 30, -3, "" };
    OutEclipse o[16];
    int k = outlook_eclipses(&mvd, sas_jd(2026, 1, 1, 0, 0, 0), sas_jd(2028, 1, 1, 0, 0, 0), o, 16);
    int solar = 0, lunar = 0;
    for (int i = 0; i < k; i++) {
        if (o[i].kind == OUT_SOLAR) solar++;
        else lunar++;
    }
    near("2026–2027: eclipses de Luna", lunar, 5, 0);
    near("2026–2027: eclipses de Sol (17-feb y 12-ago-2026, 6-feb y 2-ago-2027)", solar, 4, 0);
    int sorted = 1;
    for (int i = 1; i < k; i++) if (o[i].jd < o[i - 1].jd) sorted = 0;
    ok("eclipses en orden", sorted);
    for (int i = 0; i < k; i++) {
        int y, mo, d, h, mi;
        double sec;
        sas_cal(o[i].jd, &y, &mo, &d, &h, &mi, &sec);
        if (o[i].kind == OUT_SOLAR && y == 2027 && mo == 2) ok("6-feb-2027: visible desde Montevideo", o[i].vis == VIS_SITE);
        /* el total del 12-ago-2026 (España): desde Montevideo, nada cerca */
        if (o[i].kind == OUT_SOLAR && y == 2026 && mo == 8) ok("12-ago-2026: no visible desde la región", o[i].vis == VIS_NONE);
        /* el anular del 17-feb-2026 (Antártida): se ve parcial en el extremo sur de Sudamérica */
        if (o[i].kind == OUT_SOLAR && y == 2026 && mo == 2)
            ok("17-feb-2026: visible cerca (sur de Argentina y Chile)", o[i].vis == VIS_NEAR && o[i].near_km <= 3000);
        /* 3-mar-2026: en Montevideo la Luna se pone (06:4x local) antes de entrar en la umbra (U1 06:49) */
        if (o[i].kind == OUT_LUNAR && y == 2026 && mo == 3)
            ok("3-mar-2026: desde Montevideo, solo el comienzo penumbral", o[i].vis == VIS_NONE && o[i].penumbral_only);
        /* 28-ago-2026: parcial con el máximo a la 01:13 local, la Luna alta */
        if (o[i].kind == OUT_LUNAR && y == 2026 && mo == 8)
            ok("28-ago-2026: visible desde Montevideo", o[i].vis == VIS_SITE && o[i].moon_alt_max > 30);
    }
}

static void test_plans(void)
{
    /* un .starplan exportado por Star Planner (Android) el 2-dic-2026 */
    EpPlan p;
    char err[256];
    ok("starplan de Android: se lee", starplan_read("tests/data/star-party-test.starplan", &p, err, sizeof err));
    ok("starplan: nombre, lugar y huso", !strcmp(p.name, "Star Party test") && !strcmp(p.place, "El Pinar") &&
       !strcmp(p.tz, "America/Montevideo"));
    ok("starplan: fecha y horario", !strcmp(p.date, "2026-11-23") && !strcmp(p.start, "15:00") && !strcmp(p.end, "05:00"));
    ok("starplan: el equipo (Kasai 80/1200 y Vixen 15 mm)", p.ngear == 2 && plan_instrument(&p) &&
       plan_instrument(&p)->aperture == 80 && plan_instrument(&p)->focal == 1200);
    ok("starplan: cielo suburbano, seeing 2″, todo, el Sol", p.sky == PLAN_SKY_SUBURBAN && p.seeing == 2 &&
       p.topics == TOPIC_ALL && p.solar);
    ok("starplan: organizador y notas", !strcmp(p.organizer, "Club de prueba") && !strcmp(p.notes, "Test"));
    near("starplan: magnitud límite a ojo (suburbano)", plan_nelm(&p), 5.6, 0);
    double from, to;
    plan_window(&p, &from, &to);
    char b1[32], b2[32];
    sas_fmt_iso(from, b1, sizeof b1, 'T');
    sas_fmt_iso(to, b2, sizeof b2, 'T');
    ok("starplan: 15:00 a 05:00 en Montevideo son 18:00 a 08:00 UT", !strcmp(b1, "2026-11-23T18:00:00Z") &&
       !strcmp(b2, "2026-11-24T08:00:00Z"));
    /* la noche del plan contra el PDF de Star Planner (El Pinar, 23-nov-2026, hora local): puesta 19:34, salida
     * 05:25; civil 20:03 / 04:56; náutico 20:38 / 04:21; astronómico 21:15 / 03:44; la Luna sale 18:53 y se pone 04:53 */
    {
        EpSite site;
        plan_site(&p, &site);
        EpNightPlan *np = calloc(1, sizeof *np);
        ep_night_plan_window(&site, from, to, np);
        struct { const char *what; double jd; int h, m, next; } R[] = {
            { "puesta del Sol", np->n.sunset, 19, 34, 0 }, { "salida del Sol", np->n.sunrise, 5, 25, 1 },
            { "fin del civil", np->n.civil_dusk, 20, 3, 0 }, { "comienzo del civil", np->n.civil_dawn, 4, 56, 1 },
            { "fin del náutico", np->n.nautical_dusk, 20, 38, 0 }, { "comienzo del náutico", np->n.nautical_dawn, 4, 21, 1 },
            { "fin del astronómico", np->n.astro_dusk, 21, 15, 0 }, { "comienzo del astronómico", np->n.astro_dawn, 3, 44, 1 },
            { "salida de la Luna", np->n.moonrise, 18, 53, 0 }, { "puesta de la Luna", np->n.moonset, 4, 53, 1 },
        };
        for (size_t i = 0; i < sizeof R / sizeof R[0]; i++) {
            char what[96];
            snprintf(what, sizeof what, "El Pinar 23-nov-2026 contra Star Planner: %s (min)", R[i].what);
            double want = sas_jd(2026, 11, 23 + R[i].next, R[i].h + 3, R[i].m, 30);   /* UTC−3; el minuto de Star Planner */
            near(what, (R[i].jd - want) * 1440, 0, 1.5);
        }
        int inside = 1;
        for (int i = 0; i < np->nev; i++)
            if (np->ev[i].kind >= EV_RISE && (np->ev[i].jd < from || np->ev[i].jd > to)) inside = 0;
        ok("plan: los eventos de la Luna y los planetas dentro del horario", inside);
        free(np);
    }
    /* ida y vuelta: guardar como .starplan y volver a leer */
    snprintf(p.notes, sizeof p.notes, "Notas con \"comillas\", ñ y\nsalto de línea");
    ok("starplan: se escribe", starplan_write(&p, "/tmp/ephemerides-test.starplan", err, sizeof err));
    EpPlan q;
    ok("starplan: el escrito se lee", starplan_read("/tmp/ephemerides-test.starplan", &q, err, sizeof err));
    ok("starplan: ida y vuelta", !strcmp(q.notes, p.notes) && q.ngear == 2 && q.created == p.created &&
       q.lat == p.lat && q.lon == p.lon && !strcmp(q.id, p.id));
    plan_free(&q);
    /* y en la carpeta de planes */
    ok("plan: se guarda", plan_save(&p, "/tmp/ephemerides-test-plans"));
    EpPlan *list;
    int n = plan_list("/tmp/ephemerides-test-plans", &list);
    ok("plan: se lista", n >= 1 && !strcmp(list[0].name, "Star Party test"));
    plan_list_free(list, n);
    plan_free(&p);
    ok("starplan: un archivo que no es ZIP no se lee", !starplan_read("data/time/Leap_Second.dat", &p, err, sizeof err));
    /* huso con nombre */
    near("America/Montevideo en 2026: UTC−3", sas_utc_offset_zone(sas_jd(2026, 7, 1, 0, 0, 0), "America/Montevideo"), -3, 0);
}

int main(int argc, char **argv)
{
    const char *data = argc > 1 ? argv[1] : "data";
    char err[512];
    if (!ep_load(data, err, sizeof err)) {
        printf("no se pudieron leer las series: %s\n", err);
        return 1;
    }
    test_time();
    test_elp_vsop();
    test_meeus();
    test_night();
    test_plan();
    test_profile();
    test_datasets(data);
    test_eclipses();
    test_plans();
    printf("%d comprobaciones, %d fallas\n", checks, fails);
    return fails ? 1 : 0;
}
