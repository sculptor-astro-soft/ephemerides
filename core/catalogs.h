/* Ephemerides — de dónde elige el plan: el cielo profundo (OpenNGC, el mismo recorte de Uranographia y Star Planner),
 * las estrellas dobles de muestra, las formaciones de la Luna, los efectos de claroscuro y las lluvias de meteoros.
 * El Catalogs.kt de Star Planner y las lluvias de su Phenomena.kt. Posiciones J2000 en grados.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_CATALOGS_H
#define EP_CATALOGS_H

/* ------------------------------------------------------------------ cielo profundo */
typedef enum { DSO_OPEN_CLUSTER, DSO_GLOBULAR, DSO_NEBULA, DSO_PLANETARY, DSO_GALAXY } DsoKind;

typedef struct {
    char    id[12];          /* "NGC0253" */
    char    type[6];         /* el tipo de OpenNGC: "OCl", "GCl", "PN", "G", "HII"… */
    DsoKind kind;
    double  ra, dec;
    double  mag;             /* visual; NAN si no se sabe */
    double  maj, min;        /* ejes (′); NAN si no se saben */
    char    messier[4], caldwell[4];
    char    common[48];
} CatDso;

/* Lee sky/dso.csv (id,cat,num,type,ra,dec,mag,maj,min,pa,messier,caldwell,common). Cuántos; −1 si no se pudo. */
int  cat_dso_load(const char *path);
int  cat_dso_count(void);
const CatDso *cat_dso_at(int i);
void cat_dso_free(void);
/* "M 42", o "NGC 253" / "IC 2602". */
void cat_dso_label(const CatDso *o, char *out, int n);
/* Brillo superficial medio (mag/′²); NAN si faltan el tamaño o la magnitud. */
double cat_dso_surface(const CatDso *o);
/* "Cúmulo abierto"… en español, para _(). */
const char *cat_dso_kind_name(DsoKind k);

/* ------------------------------------------------------------------ estrellas dobles */
typedef struct {
    const char *name;
    double ra, dec, mag_a, mag_b, sep, pa;   /* sep (″) y ángulo de posición (°), valores de 2026 del WDS */
    const char *note;                        /* "binary", "triple", "multiple", "doubledouble", "unequal" o "" */
} CatDouble;

int cat_double_count(void);
const CatDouble *cat_double_at(int i);

/* ------------------------------------------------------------------ la Luna */
typedef enum { LUN_CRATER, LUN_MOUNTAIN, LUN_MARE, LUN_RILLE, LUN_SCARP, LUN_VALLEY, LUN_PROMONTORY, LUN_RIDGE, LUN_DOME } LunKind;

typedef struct {
    const char *name;
    double lat, lon, size;                   /* selenográficas (Este +, °); tamaño (km) */
    LunKind kind;
    const char *note_en, *note_es;           /* "" si no hay */
} CatLunar;

int cat_lunar_count(void);
const CatLunar *cat_lunar_at(int i);
const char *cat_lunar_kind_name(LunKind k);   /* "cráter"… para _() */

/* La X y la V lunares: duran unas horas con la colongitud del Sol cerca de un valor. */
typedef struct { const char *name; double colongitude, half_width, lat, lon; } CatClair;
int cat_clair_count(void);
const CatClair *cat_clair_at(int i);

/* ------------------------------------------------------------------ lluvias de meteoros (lista de trabajo de la IMO) */
typedef struct {
    const char *code, *name_en, *name_es;
    double begin, end, peak;                 /* longitudes del Sol J2000 (°) */
    double ra, dec, dra, ddec;               /* radiante en el pico y su deriva por grado de longitud */
    double zhr, speed, r, sharp;             /* THZ, km/s, índice de población, cuán agudo es el pico (dex/°) */
    const char *parent_en, *parent_es;
} CatShower;

int cat_shower_count(void);
const CatShower *cat_shower_at(int i);

#endif
