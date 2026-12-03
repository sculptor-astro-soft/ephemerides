/* Ephemerides — de un plan a sus fichas: la Luna con las formaciones cerca del terminador, cada planeta en su mejor
 * hora (con la Gran Mancha Roja y las lunas de Júpiter), el Sol de día, el cielo profundo al alcance del instrumento,
 * las dobles que se separan, las lluvias de meteoros, las conjunciones, los eclipses y el calendario. El Planner.kt
 * de Star Planner, sin red (el pronóstico se agrega aparte). Tiempos en JD UTC.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_PLANNER_H
#define EP_PLANNER_H

#include "almanac.h"
#include "catalogs.h"
#include "comets.h"
#include "lunecl.h"
#include "optics.h"
#include "plan.h"
#include "solecl.h"

typedef enum {
    CARD_ALMANAC, CARD_MOON_PHASE, CARD_MOON, CARD_CLAIR, CARD_PLANET, CARD_SUN,
    CARD_OPEN_CLUSTERS, CARD_GLOBULARS, CARD_NEBULAE, CARD_GALAXIES, CARD_DOUBLES, CARD_METEORS,
    CARD_CONJUNCTION, CARD_LUNAR_ECLIPSE, CARD_SOLAR_ECLIPSE, CARD_COMETS, CARD_NKINDS
} CardKind;

/* Una ficha: su mejor momento (o cuándo ocurre) y el índice en el arreglo de su tipo. */
typedef struct { CardKind kind; double jd; int index; } PlCard;

typedef struct { const CatLunar *f; double sun_alt, facing; } PlFeature;

/* Los instrumentos de la noche: a simple vista siempre (el primero), y los binoculares y telescopios del plan. */
#define PL_MAX_INST 8
typedef enum { INST_EYE, INST_BINOCULARS, INST_TELESCOPE } PlInstKind;

typedef struct {
    PlInstKind kind;
    const SasGear *g;                       /* NULL a simple vista */
    double aperture;                        /* mm (la pupila, 7, a simple vista) */
    double mag;                             /* aumento fijo (binoculares, 1 a ojo); NAN en un telescopio */
    OpCombo combos[OP_MAX_COMBOS];          /* de un telescopio, con los oculares y Barlows del plan */
    int ncombos;
} PlInst;

typedef struct {
    double jd, alt, az, diameter;           /* la mejor hora, la Luna entonces; diámetro (″) */
    EpMoonPhase phase;
    EpLibration lib;
    PlFeature feat[18];
    int nfeat;
} PlMoon;

typedef struct { const CatClair *c; double jd, alt; } PlClair;

typedef struct {
    EpBody body;
    EpPlanet p;
    double jd, alt, az;                     /* la mejor hora */
    double vis_from, vis_to;                /* bien ubicado: sobre 8° (3° Mercurio y Venus) de noche */
    int has_combo;
    OpCombo combo;                          /* el aumento más alto que vale la pena esta noche */
    double limb_pa;
    double opposition;                      /* NAN si no está cerca */
    unsigned mask;                          /* con qué instrumentos se ve */
    int has_greatest, at_greatest;
    AlmElongation greatest;
    EpRings rings;                          /* Saturno */
    EpJupiter jup;                          /* Júpiter */
    double grs_lon;
    double grs[8];
    int ngrs;
    JupEvent jev[48];
    int njev;
} PlPlanet;

typedef struct { double from, to, best, alt, diameter; } PlSun;   /* diámetro (′) */

typedef struct {
    const CatDso *o;
    double jd, alt, az;
    int has_combo;
    OpCombo combo;                          /* con el instrumento principal */
    int difficulty;                         /* 0 fácil, 1 moderado, 2 difícil: con el que mejor lo muestra */
    double from, to;                        /* bien ubicado: alto y con el cielo oscuro */
    unsigned mask;                          /* con qué instrumentos se ve (bit = índice en PlReport.inst) */
    signed char diff[PL_MAX_INST];          /* la dificultad con cada uno; −1 no se ve */
    OpCombo icombo[PL_MAX_INST];            /* el aumento que lo encuadra en cada telescopio */
    unsigned has_icombo;
} PlDso;

typedef struct {
    DsoKind kind;
    PlDso item[12];
    int n;
    double limit, nelm;                     /* la magnitud límite del instrumento y a ojo en el mejor momento */
} PlDsoList;

typedef enum { SPLIT_EASY, SPLIT_GOOD, SPLIT_HARD, SPLIT_NO } PlSplit;

typedef struct {
    const CatDouble *d;
    double jd, alt, min_mag, limit;         /* aumento mínimo (480/sep) y la separación que alcanza el equipo */
    int has_combo;
    OpCombo combo;
    PlSplit split;                          /* con el instrumento que mejor la separa */
    double from, to;
    unsigned mask;                          /* con qué instrumentos se separa */
} PlDoubleHit;

typedef struct {
    PlDoubleHit item[25];
    int n;
    double dawes, seeing;                   /* NAN si no se saben */
} PlDoubles;

typedef struct { PhenConj c; double alt_a, alt_b; } PlConj;

/* Lo que muestran las vistas de la noche (agenda, por instrumento, por tipo): cada objeto o fenómeno con su ventana. */
typedef enum {
    CAT_MOON, CAT_PLANET, CAT_SUN, CAT_OPEN, CAT_GLOBULAR, CAT_NEBULA, CAT_GALAXY, CAT_DOUBLE, CAT_COMET, CAT_METEOR,
    CAT_EVENT, CAT_N
} PlCat;

typedef struct {
    PlCat cat;
    int card;                               /* índice en PlReport.card */
    int item;                               /* el objeto dentro de la ficha (cielo profundo, dobles, cometas); −1 toda */
    double from, to, best;                  /* un fenómeno puntual tiene from = to */
    unsigned mask;
    int difficulty;                         /* −1 si no corresponde */
} PlObject;

typedef struct { CometSeen s; double jd, alt, az, from, to; unsigned mask; } PlCometHit;
typedef struct { PlCometHit item[10]; int n; double limit; } PlComets;   /* limit: la magnitud que se pide */

typedef struct { LunEclipse e; double moon_alt_max; } PlLunarEclipse;
typedef struct { const SolEclipse *e; SolLocal l; } PlSolarEclipse;

#define PL_MAX_SAMPLES 289                   /* hasta 48 h cada 10 min */

typedef struct {
    double from, to;
    EpSite site;
    const SasGear *scope;                   /* el telescopio (NULL: binoculares o a simple vista) */
    const SasGear *instrument;              /* telescopio o binoculares; NULL: a simple vista */
    double nelm;
    int nsamples;
    double t[PL_MAX_SAMPLES], sun_alt[PL_MAX_SAMPLES], moon_alt[PL_MAX_SAMPLES];

    AlmMoment moments[16];    int nmoments;
    PlMoon moon;              int has_moon;
    PlClair clair[2];         int nclair;
    PlPlanet planet[7];       int nplanets;
    PlSun sun;                int has_sun;
    PlDsoList dso[4];         int ndso;
    PlDoubles doubles;        int has_doubles;
    PhenShower showers[8];    int nshowers;
    PlConj conj[16];          int nconj;
    PlLunarEclipse lecl;      int has_lecl;
    PlSolarEclipse secl;      int has_secl;
    PlComets comets;          int has_comets;

    PlCard card[96];
    int ncards;

    PlInst inst[PL_MAX_INST];
    int ninst, main_inst;                   /* main_inst: el de las fichas (el telescopio mayor, o binoculares, u ojo) */
    PlObject obj[256];
    int nobj;
} PlReport;

/* Arma la noche del plan. Hay que haber cargado las series (ep_load), el cielo profundo (cat_dso_load) y los eclipses.
 * El PlReport es grande (~100 kB): mejor en el montón. */
void planner_build(const EpPlan *p, PlReport *r);

/* La magnitud límite a ojo en t: la del cielo, menos el crepúsculo y la Luna. */
double planner_nelm_at(const PlReport *r, double jd);

const char *planner_card_name(CardKind k);   /* "La Luna"… para _() */
const char *planner_cat_name(PlCat c);       /* "Cúmulos abiertos"… para _() */
/* Los fenómenos de Júpiter van como objetos de la ficha de Júpiter: item = evento de sus lunas, o PL_GRS + paso. */
#define PL_GRS 1000

#endif
