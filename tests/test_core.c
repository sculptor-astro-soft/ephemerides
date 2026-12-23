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
#include "../core/planner.h"
#include "../core/forecast.h"
#include <math.h>
#include "../core/sastime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/sas_compat.h"

static int fails, checks;

/* Los archivos de las pruebas van en una carpeta propia de cada corrida (mkdtemp), no en nombres fijos de
 * /tmp: así no chocan con los que dejó otro usuario o una corrida anterior. */
static char tmpdir[512];

static const char *tmp(const char *name)
{
    static char buf[16][600];
    static int i;
    i = (i + 1) % 16;
    snprintf(buf[i], sizeof buf[i], "%s/%s", tmpdir, name);
    return buf[i];
}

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
    const char *path = tmp("test-profile.json");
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
    SasSite s = { "El Pinar", -34.80, -55.91, 20, NAN, "", "", 0, 0, 0 };
    sas_profile_set_site(&p, &s);
    SasSite s2 = { "Montevideo", -34.90, -56.16, 30, -3, "", "", 0, 0, 0 };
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

/* El perfil de la versión 2 (los nombres de Android) y la conversión del de escritorio de la versión 1. */
static size_t slurp(const char *path, char *buf, size_t n)
{
    FILE *f = fopen(path, "r");
    size_t k = f ? fread(buf, 1, n - 1, f) : 0;
    buf[k] = 0;
    if (f) fclose(f);
    return k;
}

static void test_profile_v2(void)
{
    const char *path = tmp("test-profile2.json");
    char buf[8192];
    SasProfile p;
    /* el de Observatory (ProfileTest.kt), con claves que el escritorio no conoce en cada nivel */
    FILE *f = fopen(path, "w");
    fputs("{\"format\":\"sculptor-profile\",\"version\":2,\"updated\":1766500000000,\"source\":\"observatory\",\"observer\":\"Yo\","
          "\"codes\":{\"aavso\":\"ABC\"},\"window\":{\"from\":\"21:00\",\"to\":\"03:00\"},"
          "\"gear\":[{\"id\":\"b1\",\"kind\":\"binocular\",\"name\":\"10x50\",\"aperture\":50,\"magnification\":10,\"tfov\":6.5},"
          "{\"id\":\"c1\",\"kind\":\"camera\",\"name\":\"SV205\",\"pixel_um\":1.45}],"
          "\"places\":[{\"id\":\"p1\",\"name\":\"El Pinar\",\"lat\":-34.8,\"lon\":-55.9,\"elev\":20,\"tz\":\"America/Montevideo\",\"bortle\":5,\"min_alt\":20},"
          "{\"id\":\"p2\",\"name\":\"Paranal\",\"lat\":-24.63,\"lon\":-70.4,\"elev\":2635,\"tz\":\"GMT-04:30\",\"default\":true}]}", f);
    fclose(f);
    ok("perfil v2: se lee", sas_profile_load(&p, path));
    ok("perfil v2: dos lugares y el de por defecto en uso", p.nsites == 2 && p.current == 1);
    near("perfil v2: elev", p.sites[1].height, 2635, 0);
    ok("perfil v2: el huso con nombre", !strcmp(p.sites[0].tz, "America/Montevideo") && isnan(p.sites[0].tz_hours));
    near("perfil v2: el huso fijo", p.sites[1].tz_hours, -4.5, 0);
    ok("perfil v2: los prismáticos", !strcmp(p.gear[0].kind, "binoculars") && p.gear[0].afov == 6.5);
    SasSite s = { "El Pinar", -34.81, -55.9, 21, NAN, "America/Montevideo", "", 0, 0, 0 };
    sas_profile_set_site(&p, &s);
    ok("perfil v2: al cambiar un lugar conserva el id", !strcmp(p.sites[0].id, "p1") && p.current == 0);
    ok("perfil v2: se guarda", sas_profile_save(&p, path, "ephemerides"));
    sas_profile_free(&p);
    slurp(path, buf, sizeof buf);
    ok("perfil v2: versión 2, sin sites", strstr(buf, "\"version\": 2") && !strstr(buf, "sites") && !strstr(buf, "\"site\""));
    ok("perfil v2: el lugar entero", strstr(buf, "{\"id\": \"p1\", \"name\": \"El Pinar\", \"lat\": -34.81, \"lon\": -55.9, \"elev\": 21, "
       "\"tz\": \"America/Montevideo\", \"default\": true, \"bortle\": 5, \"min_alt\": 20}") != NULL);
    ok("perfil v2: el huso fijo, como lo entiende Android", strstr(buf, "\"tz\": \"GMT-04:30\"}") != NULL);
    ok("perfil v2: binocular con tfov", strstr(buf, "\"kind\": \"binocular\"") && strstr(buf, "\"tfov\": 6.5") && !strstr(buf, "afov"));
    ok("perfil v2: las claves de un equipo", strstr(buf, "\"pixel_um\": 1.45") != NULL);
    ok("perfil v2: códigos y franja", strstr(buf, "\"codes\": {\"aavso\": \"ABC\"}") && strstr(buf, "\"window\""));

    /* el de escritorio de la versión 1 */
    f = fopen(path, "w");
    fputs("{\"format\":\"sculptor-profile\",\"version\":1,\"observer\":\"Yo\","
          "\"gear\":[{\"id\":\"b\",\"kind\":\"binoculars\",\"name\":\"7x50\",\"aperture\":50,\"magnification\":7,\"afov\":7.1}],"
          "\"sites\":[{\"name\":\"Montevideo\",\"lat\":-34.9,\"lon\":-56.16,\"height\":30,\"tz\":-3},"
          "{\"name\":\"Rocha\",\"lat\":-34.48,\"lon\":-54.33,\"height\":18}],\"site\":\"Rocha\","
          "\"places\":[{\"id\":\"m\",\"name\":\"Montevideo\",\"lat\":-34.9,\"lon\":-56.16,\"elev\":43,\"default\":true}]}", f);
    fclose(f);
    ok("perfil v1 de escritorio: se lee", sas_profile_load(&p, path));
    ok("perfil v1: sites se suma a places sin repetir", p.nsites == 2 && !strcmp(p.sites[0].id, "m") && p.sites[0].height == 43);
    ok("perfil v1: el sitio en uso y su id nuevo", p.current == 1 && !strcmp(p.sites[1].name, "Rocha") && p.sites[1].id[0]);
    ok("perfil v1: se guarda", sas_profile_save(&p, path, "ephemerides"));
    sas_profile_free(&p);
    slurp(path, buf, sizeof buf);
    ok("perfil v1: pasa a places", !strstr(buf, "sites") && strstr(buf, "\"elev\": 18, \"default\": true}") && strstr(buf, "\"tfov\": 7.1"));
    ok("perfil v1: vuelve a leerse igual", sas_profile_load(&p, path) && p.nsites == 2 && p.current == 1 && p.gear[0].afov == 7.1);
    sas_profile_free(&p);
    unlink(path);
}

static void test_datasets(const char *data)
{
    ds_set_dirs(data, tmp("test-data"));
    const Dataset *d = ds_find("leap-seconds");
    ok("datos: los segundos intercalares están registrados", d && d->url && d->policy == DS_ON_START);
    DsStatus st;
    ds_status(d, &st);
    ok("datos: la tabla incluida es válida, sin vencimiento", st.exists && st.valid && !st.user && isnan(st.expires));
    near("datos: TT − UTC con la tabla incluida", (sas_leap_load(st.path), sas_tt_utc(sas_jd(2026, 1, 1, 0, 0, 0))), 69.184, 0);
    /* una copia «bajada» con la línea de vencimiento y un segundo intercalar imaginario en 2030 */
    const char *src = tmp("test-leap.dat");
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
        if (!strcmp(ds_at(i)->id, "grs") || !strcmp(ds_at(i)->id, "comets")) continue;   /* se baja al iniciar; sin copia, la referencia del programa */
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
    {
        /* minuto a minuto: en el máximo local, lo mismo que solecl_local; la umbra a esa hora rodea Dallas */
        SolLocal L;
        solecl_local(e, 32.7767, -96.7970, 0, &L);
        double t = e->tmin + (L.max.jd - solecl_jd(e, e->tmin)) * 24;
        SolView v;
        solecl_view(e, t, 32.7767, -96.7970, 0, &v);
        ok("Dallas 2024: vista en el máximo dentro de la sombra", v.sep < fabs(1 - v.ratio) + 0.01 && v.ratio > 1);
        near("Dallas 2024: Sol en el máximo (vista)", v.sun_alt, L.max.sun_alt, 0.1);
        double la[72], lo[72];
        int nu = solecl_outline(e, t, 1, 72, la, lo);
        double dmin = 1e9, dmax = 0;
        for (int i = 0; i < 72; i++) {
            double dd = hypot(la[i] - 32.7767, (lo[i] + 96.797) * cos(32.8 * M_PI / 180)) * 111;
            if (dd < dmin) dmin = dd;
            if (dd > dmax) dmax = dd;
        }
        ok("Dallas 2024: la umbra entera sobre la Tierra", nu == 72);
        ok("Dallas 2024: la umbra mide ~200 km y rodea Dallas", dmin > 20 && dmax < 250);
        int np = solecl_outline(e, t, 0, 72, la, lo);
        ok("Dallas 2024: la penumbra (radio ~0,55 de la Tierra) cae sobre la Tierra", np > 60);
        solecl_view(e, e->tmin, 32.7767, -96.7970, 0, &v);
        ok("Dallas 2024: al principio, sin eclipse en Dallas", v.magnitude <= 0);
    }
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
    ok("starplan: se escribe", starplan_write(&p, tmp("test.starplan"), err, sizeof err));
    EpPlan q;
    ok("starplan: el escrito se lee", starplan_read(tmp("test.starplan"), &q, err, sizeof err));
    ok("starplan: ida y vuelta", !strcmp(q.notes, p.notes) && q.ngear == 2 && q.created == p.created &&
       q.lat == p.lat && q.lon == p.lon && !strcmp(q.id, p.id));
    plan_free(&q);
    /* y en la carpeta de planes */
    ok("plan: se guarda", plan_save(&p, tmp("test-plans")));
    EpPlan *list;
    int n = plan_list(tmp("test-plans"), &list);
    ok("plan: se lista", n >= 1 && !strcmp(list[0].name, "Star Party test"));
    plan_list_free(list, n);
    plan_free(&p);
    ok("starplan: un archivo que no es ZIP no se lee", !starplan_read("data/time/Leap_Second.dat", &p, err, sizeof err));
    /* huso con nombre */
    near("America/Montevideo en 2026: UTC−3", sas_utc_offset_zone(sas_jd(2026, 7, 1, 0, 0, 0), "America/Montevideo"), -3, 0);
}

/* minutos entre jd y una hora local de Montevideo (UTC−3) en una fecha */
static double mvd_min(double jd, int y, int mo, int d, int h, int m) { return (jd - sas_jd(y, mo, d, h + 3, m, 0)) * 1440; }

static const PlCard *find_card(const PlReport *r, CardKind k, int index)
{
    for (int i = 0; i < r->ncards; i++)
        if (r->card[i].kind == k && r->card[i].index == index) return &r->card[i];
    return NULL;
}

static void test_planner(const char *data)
{
    /* el calendario contra Meeus: Luna nueva 1977-02-18 03:37:42 TD (ej. 49.a) y solsticio de junio 1962-06-21
     * 21:24:42 TD (ej. 27.a); TT − UTC era 48.2 s y 34.2 s */
    AlmMoment m[16];
    int n = alm_moments(sas_jd(1977, 2, 17, 0, 0, 0), sas_jd(1977, 2, 19, 0, 0, 0), m, 16);
    ok("almanaque: una Luna nueva el 18-feb-1977", n == 1 && m[0].kind == ALM_NEW_MOON);
    if (n == 1) near("Luna nueva 1977-02-18 (Meeus 49.a, s)", (m[0].jd - sas_jd(1977, 2, 18, 3, 37, 42 - 48.2)) * 86400, 0, 5);
    n = alm_moments(sas_jd(1962, 6, 20, 0, 0, 0), sas_jd(1962, 6, 23, 0, 0, 0), m, 16);
    int k = -1;
    for (int i = 0; i < n; i++)
        if (m[i].kind == ALM_JUNE_SOLSTICE) k = i;
    ok("almanaque: el solsticio de junio de 1962", k >= 0);
    if (k >= 0) near("solsticio 1962-06-21 (Meeus 27.a, s)", (m[k].jd - sas_jd(1962, 6, 21, 21, 24, 42 - 34.2)) * 86400, 0, 5);
    n = alm_moments(sas_jd(2027, 1, 1, 0, 0, 0), sas_jd(2027, 1, 6, 0, 0, 0), m, 16);
    k = -1;
    for (int i = 0; i < n; i++)
        if (m[i].kind == ALM_PERIHELION) k = i;
    ok("almanaque: perihelio a comienzos de enero de 2027", k >= 0 && m[k].value > 0.983 && m[k].value < 0.984);

    /* las fichas contra el PDF de Star Planner (El Pinar, 23-nov-2026, Kasai 80/1200 y Vixen 15 mm) */
    char path[1024];
    snprintf(path, sizeof path, "%s/sky/dso.csv", data);
    ok("cielo profundo: OpenNGC se lee", cat_dso_load(path) > 900);
    EpPlan p;
    char err[256];
    if (!starplan_read("tests/data/star-party-test.starplan", &p, err, sizeof err)) { ok("planner: el plan", 0); return; }
    PlReport *r = calloc(1, sizeof *r);
    planner_build(&p, r);
    ok("planner: el instrumento es el Kasai", r->scope && r->scope->aperture == 80);
    ok("planner: muestras de 15:00 a 05:00 incluidas", r->nsamples == 85 && fabs(r->t[84] - r->to) < 1e-6);
    ok("planner: ficha del Sol de 15:00 a 18:40", r->has_sun && fabs(mvd_min(r->sun.from, 2026, 11, 23, 15, 0)) < 1 &&
       fabs(mvd_min(r->sun.to, 2026, 11, 23, 18, 40)) < 1);
    /* los planetas: los siete, con Mercurio al borde (05:00, máxima elongación del 20-nov) y Urano en oposición */
    ok("planner: siete planetas", r->nplanets == 7);
    const PlPlanet *mer = NULL, *nep = NULL, *jup = NULL, *ura = NULL;
    for (int i = 0; i < r->nplanets; i++) {
        if (r->planet[i].body == EP_MERCURY) mer = &r->planet[i];
        if (r->planet[i].body == EP_NEPTUNE) nep = &r->planet[i];
        if (r->planet[i].body == EP_JUPITER) jup = &r->planet[i];
        if (r->planet[i].body == EP_URANUS) ura = &r->planet[i];
    }
    ok("planner: Mercurio a las 05:00, cerca de la máxima elongación (19.6° el 20-nov)",
       mer && fabs(mvd_min(mer->jd, 2026, 11, 24, 5, 0)) < 1 && mer->at_greatest && fabs(mer->greatest.angle - 19.6) < 0.1 &&
       !mer->greatest.east);
    ok("planner: Neptuno mejor a las 20:40", nep && fabs(mvd_min(nep->jd, 2026, 11, 23, 20, 40)) < 1);
    ok("planner: Urano en oposición el 25-nov", ura && !isnan(ura->opposition) &&
       fabs(ura->opposition - sas_jd(2026, 11, 25, 12, 0, 0)) < 1);
    if (jup) {
        near("planner: Júpiter, meridiano central II a las 05:00 (PDF 158°)", jup->jup.omega2, 158, 1);
        static const int HM[3][2] = { { 2, 58 }, { 3, 32 }, { 4, 2 } };   /* Ío se oculta, Europa reaparece, Ío sale de la sombra */
        ok("planner: tres fenómenos de las lunas de Júpiter", jup->njev == 3);
        for (int i = 0; i < jup->njev && i < 3; i++)
            near("planner: lunas de Júpiter contra Star Planner (min)", mvd_min(jup->jev[i].jd, 2026, 11, 24, HM[i][0], HM[i][1]), 0, 2);
    } else ok("planner: Júpiter", 0);
    /* las dobles: 21, la primera 41 Aquarii, 18 se separan; Algieba, Meissa y Acrux no */
    ok("planner: 21 dobles", r->has_doubles && r->doubles.n == 21);
    int split = 0;
    for (int i = 0; i < r->doubles.n; i++) split += r->doubles.item[i].split != SPLIT_NO;
    ok("planner: 18 dobles se separan", split == 18);
    ok("planner: la primera doble, 41 Aquarii a las 20:10", r->doubles.n && !strcmp(r->doubles.item[0].d->name, "41 Aquarii") &&
       fabs(mvd_min(r->doubles.item[0].jd, 2026, 11, 23, 20, 10)) < 1);
    ok("planner: Algieba no se separa", r->doubles.n == 21 && r->doubles.item[18].split == SPLIT_NO &&
       strstr(r->doubles.item[18].d->name, "Algieba"));
    /* el cielo profundo: 12 abiertos (IC 2391 primero), 8 nebulosas (M 42 moderada primero), los globulares del PDF */
    const PlDsoList *oc = NULL, *gc = NULL, *neb = NULL;
    for (int i = 0; i < r->ndso; i++) {
        if (r->dso[i].kind == DSO_OPEN_CLUSTER) oc = &r->dso[i];
        if (r->dso[i].kind == DSO_GLOBULAR) gc = &r->dso[i];
        if (r->dso[i].kind == DSO_NEBULA) neb = &r->dso[i];
    }
    ok("planner: 12 cúmulos abiertos, IC 2391 primero", oc && oc->n == 12 && !strcmp(oc->item[0].o->id, "IC2391"));
    ok("planner: 8 nebulosas, M 42 primero y moderada", neb && neb->n == 8 && !strcmp(neb->item[0].o->messier, "42") &&
       neb->item[0].difficulty == 1);
    near("planner: magnitud límite del telescopio en el mejor momento (PDF 10.0)", oc ? oc->limit : 0, 10.0, 0.06);
    static const char *GC[] = { "NGC7078", "NGC7089", "NGC6752", "NGC0104", "NGC0362", "NGC5139" };
    int found = 0;
    for (int g = 0; gc && g < 6; g++)
        for (int i = 0; i < gc->n; i++) found += !strcmp(gc->item[i].o->id, GC[g]);
    ok("planner: los seis globulares del PDF (M 15, M 2, NGC 6752, 104, 362, 5139)", found == 6);
    /* la lluvia: Táuridas del Norte, THZ 3, a las 03:30 */
    ok("planner: Táuridas del Norte a las 03:30, THZ 3", r->nshowers == 1 && !strcmp(r->showers[0].shower->code, "NTA") &&
       fabs(r->showers[0].zhr - 3) < 0.5 && fabs(mvd_min(r->showers[0].best, 2026, 11, 24, 3, 30)) < 1);
    ok("planner: la Luna llena sin formaciones en el terminador", r->has_moon && r->moon.nfeat == 0 &&
       find_card(r, CARD_MOON, 0));
    ok("planner: las fichas en orden horario", r->ncards > 10);
    for (int i = 1; i < r->ncards; i++)
        if (r->card[i].jd < r->card[i - 1].jd) { ok("planner: orden", 0); break; }
    /* las vistas: cada objeto con su ventana; los fenómenos de Júpiter también */
    ok("planner: objetos para las vistas", r->nobj > 40);
    int win_ok = 1;
    for (int i = 0; i < r->nobj; i++)
        if (r->obj[i].from > r->obj[i].to || r->obj[i].best < r->obj[i].from - 0.01 || r->obj[i].best > r->obj[i].to + 0.01)
            win_ok = 0;
    ok("planner: la mejor hora de cada objeto dentro de su ventana", win_ok);
    ok("planner: a simple vista y el Kasai como instrumentos", r->ninst == 2 && r->inst[0].kind == INST_EYE &&
       r->inst[1].kind == INST_TELESCOPE && r->main_inst == 1);
    free(r);

    /* con binoculares además: M 41 se ve con los tres; las dobles cerradas, solo con el telescopio */
    SasGear *g2 = realloc(p.gear, (size_t)(p.ngear + 1) * sizeof *g2);
    if (g2) {
        p.gear = g2;
        SasGear *b = &p.gear[p.ngear++];
        memset(b, 0, sizeof *b);
        snprintf(b->id, sizeof b->id, "bino");
        snprintf(b->kind, sizeof b->kind, "binoculars");
        snprintf(b->name, sizeof b->name, "10x50");
        b->aperture = 50;
        b->magnification = 10;
        r = calloc(1, sizeof *r);
        planner_build(&p, r);
        ok("planner: tres instrumentos, el telescopio sigue siendo el principal",
           r->ninst == 3 && r->inst[1].kind == INST_BINOCULARS && r->main_inst == 2);
        int m41 = 0, close_eye = 0;   /* con Luna llena: IC 2391 (mag 2.5); M 41 no llega a simple vista */
        for (int i = 0; i < r->nobj; i++) {
            const PlObject *o = &r->obj[i];
            if (o->cat == CAT_OPEN && !strcmp(r->dso[r->card[o->card].index].item[o->item].o->id, "IC2391"))
                m41 = o->mask == 7u;
            if (o->cat == CAT_DOUBLE && r->doubles.item[o->item].d->sep < 10 && (o->mask & 3u)) close_eye = 1;
        }
        ok("planner: IC 2391 a simple vista, con binoculares y con el telescopio", m41);
        ok("planner: las dobles de menos de 10″ no se separan a ojo ni con binoculares", !close_eye);
        free(r);
    }
    plan_free(&p);

    /* la Luna en cuarto creciente: formaciones cerca del terminador; la X lunar el 2026-12-17 (colongitud ~358.6°) */
    EpPlan q;
    plan_init(&q);
    q.lat = -34.9;
    q.lon = -56.16;
    snprintf(q.tz, sizeof q.tz, "America/Montevideo");
    snprintf(q.date, sizeof q.date, "2026-12-17");
    snprintf(q.start, sizeof q.start, "20:00");
    snprintf(q.end, sizeof q.end, "02:00");
    q.topics = TOPIC_MOON;
    r = calloc(1, sizeof *r);
    planner_build(&q, r);
    ok("planner: cuarto creciente con formaciones en el terminador", r->has_moon && r->moon.nfeat >= 10);
    free(r);
    plan_free(&q);
    cat_dso_free();
}

static void test_comets(void)
{
    /* Halley en 1986 (como en Star Planner): 0.587 UA en el perihelio; el 10-mar r entre 0.7 y 0.9, mag 1–5 */
    Comet c = { "1P/Halley", 2446470.95, 0.5871, 0.9673, 111.8657, 58.8601, 162.2422, 5.5, 8.0 };
    double p[3];
    comets_helio(&c, c.tp, p);
    near("cometas: Halley en el perihelio (UA)", sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]), 0.5871, 1e-4);
    CometSeen s;
    ok("cometas: Halley el 10-mar-1986", comets_seen(&c, sas_jd(1986, 3, 10, 0, 0, 0), &s) && s.r > 0.7 && s.r < 0.9 &&
       s.mag > 1 && s.mag < 5 && comets_tail(&s));
    /* el 10-mar-1986 Halley estaba en Sagitario/Capricornio, unos 20° S de declinación (de madrugada) */
    ok("cometas: Halley en el sur", s.dec < -10 && s.dec > -30);
    /* una línea con el formato del MPC */
    FILE *f = fopen(tmp("comets.txt"), "w");
    fputs("    PK13A010  2015 07  6.7500  1.330400  0.666280  255.1350  248.8290    3.8000  20250101  10.0  4.0  1P/Halley-like test                                       MPC 12345\n", f);
    fclose(f);
    ok("cometas: una línea del MPC se lee", comets_count_file(tmp("comets.txt")) == 1);
}

static void test_forecast(void)
{
    /* respuestas de muestra con el formato de Open-Meteo (timezone=GMT) y de 7Timer */
    FILE *f = fopen(tmp("om.json"), "w");
    fputs("{\"utc_offset_seconds\":0,\"hourly\":{\"time\":[\"2026-12-24T23:00\",\"2026-12-25T00:00\",\"2026-12-25T01:00\"],"
          "\"cloud_cover\":[10,null,80],\"cloud_cover_low\":[0,0,50],\"cloud_cover_mid\":[5,0,20],\"cloud_cover_high\":[5,0,10],"
          "\"temperature_2m\":[18.5,17.0,16.2],\"relative_humidity_2m\":[70,85,92],\"dew_point_2m\":[13.0,14.6,15.0],"
          "\"wind_speed_10m\":[12,8,5]}}", f);
    fclose(f);
    f = fopen(tmp("7t.json"), "w");
    fputs("{\"init\":\"2026122418\",\"dataseries\":[{\"timepoint\":3,\"cloudcover\":2,\"seeing\":3,\"transparency\":4},"
          "{\"timepoint\":6,\"cloudcover\":1,\"seeing\":0,\"transparency\":3},{\"timepoint\":9,\"cloudcover\":1,\"seeing\":5,\"transparency\":2}]}", f);
    fclose(f);
    Forecast fc;
    memset(&fc, 0, sizeof fc);
    double from = sas_jd(2026, 12, 24, 23, 0, 0), to = sas_jd(2026, 12, 25, 3, 0, 0);
    ok("pronóstico: Open-Meteo se lee", fc_parse_openmeteo(tmp("om.json"), from, to, &fc) == 3);
    ok("pronóstico: nube que falta = −1", fc.hour[1].cloud == -1 && fc.hour[0].cloud == 10);
    ok("pronóstico: rocío a la 01 UT (16.2 y 15.0)", fc_dew_risk(&fc.hour[2]) && !fc_dew_risk(&fc.hour[0]));
    ok("pronóstico: 7Timer se lee y descarta el seeing 0", fc_parse_seventimer(tmp("7t.json"), from, to, &fc) == 2);
    near("pronóstico: seeing 3 de 7Timer (″)", fc_seeing_arcsec(fc.seeing[0].seeing), 0.87, 0);
    ok("pronóstico: el dato más cercano", fc_hour_at(&fc, sas_jd(2026, 12, 25, 0, 20, 0)) == &fc.hour[1]);
    ok("pronóstico: un archivo que no es JSON no sirve", fc_parse_openmeteo("data/sky/dso.csv", from, to, &fc) < 0);
}

int main(int argc, char **argv)
{
    /* los datos del repositorio, o los del zip de Windows (share\ephemerides) */
    const char *data = argc > 1 ? argv[1] : access("data", 0) == 0 || access("share/ephemerides", 0) != 0 ? "data"
                                                                                                    : "share/ephemerides";
    char err[512];
    const char *base = getenv("TMPDIR");
    snprintf(tmpdir, sizeof tmpdir, "%s/ephemerides-test-XXXXXX", base && *base ? base : "/tmp");
    if (!mkdtemp(tmpdir)) {
        printf("no se pudo crear la carpeta temporal %s\n", tmpdir);
        return 1;
    }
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
    test_profile_v2();
    test_datasets(data);
    test_eclipses();
    test_plans();
    test_planner(data);
    test_forecast();
    test_comets();
    printf("%d comprobaciones, %d fallas\n", checks, fails);
    if (sas_rmtree(tmpdir) != 0) printf("no se pudo borrar %s\n", tmpdir);
    return fails ? 1 : 0;
}
