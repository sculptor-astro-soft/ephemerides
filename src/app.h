/* Ephemerides — ventana principal.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Como Ephem Calc en Android: al abrir, lo único que se calcula para el sitio son los eclipses de Sol y de Luna
 * (Inicio). Todo lo demás lo genera el usuario con «Nuevo» (por ahora, planificar una noche de observación, que es lo
 * de Star Planner), y queda como ficha en la barra de la izquierda, «Mis efemérides».
 */
#ifndef EP_APP_H
#define EP_APP_H

#include <gtk/gtk.h>
#include "../core/datasets.h"
#include "../core/night.h"
#include "../core/outlook.h"
#include "../core/plan.h"
#include "../core/planner.h"
#include "../core/forecast.h"
#include "settings.h"
#include "mapview.h"

enum { PAGE_HOME, PAGE_NIGHT, PAGE_ECLIPSE };

#define EP_MAX_ECLIPSES 64
#define EP_OUTLOOK_YEARS 3

typedef struct {
    GtkWidget *win, *menubar, *toolbar, *statusbar, *info_label;
    GtkWidget *paned_l, *paned_r, *left_nb, *right_scroll, *center;
    GtkActionGroup *actions;
    GtkUIManager *ui;
    GtkWidget *new_menu;

    /* izquierda: lo que genera el usuario */
    GtkWidget *items_view;
    GtkTreeStore *items;
    EpPlan *plans;
    int nplans, cur_plan;            /* el plan abierto, −1 ninguno */

    /* centro: Inicio (eclipses), la noche de un plan, un eclipse */
    GtkWidget *home_next, *ecl_view, *home_sub;
    GtkTreeStore *ecl_store;
    OutEclipse ecl[EP_MAX_ECLIPSES];
    int necl, cur_ecl;
    GtkWidget *ecl_draw, *ecl_title, *ecl_text;
    /* el eclipse de Sol en el mapa: la sombra a la hora del deslizador, vista desde el pin (o el sitio) */
    MapView *ecl_map;
    GtkWidget *ecl_mapbox, *ecl_scale, *ecl_tlabel, *ecl_play, *ecl_back, *ecl_row;
    double ecl_t;                    /* horas desde t0 de los elementos besselianos */
    guint  ecl_timer;
    int    ecl_pin;                  /* 1: se mira desde el pin, no desde el sitio */
    EpSite ecl_point;                /* desde dónde se mira (el sitio o el pin) */
    SolLocal ecl_local;
    int    ecl_local_ok;

    GtkWidget *band, *events_view, *night_nb;
    GtkListStore *events;
    EpNightPlan plan;                /* la noche calculada del plan abierto */
    int    selected;                 /* evento elegido, −1 ninguno */
    double pointer_jd;               /* el puntero sobre la franja, NAN fuera */

    /* las fichas del plan (Star Planner) y el pronóstico */
    PlReport *rep;
    GtkWidget *card_text;            /* el detalle de lo elegido en las vistas */
    int    sel_obj;                  /* objeto elegido en las vistas (PlReport.obj), −1 ninguno */
    Forecast fc;
    FcSolar  sol;
    int    has_fc, has_sol, fc_pending, fc_asked;
    unsigned fc_serial;              /* para descartar respuestas de un plan que ya no está abierto */

    /* derecha */
    GtkWidget *plan_frame, *plan_label, *site_frame, *site_label, *moon_frame, *moon_label, *planets_frame,
              *planets_label, *ecl_frame, *ecl_side_label, *fc_frame, *fc_label, *fc_table, *fc_button, *fc_on_open;

    Settings st;
    int    full, filling;
    char   rc_default[8][512];
    int    n_rc_default;
} App;

/* app.c */
void app_apply_theme(App *a);
void app_status(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void app_show_page(App *a, int page);
/* Después de bajar, cargar o volver al incluido un conjunto de datos: lo pone en uso y recalcula lo que dependa. */
void app_data_changed(App *a, const Dataset *d);
/* Recalcula los eclipses del sitio y la lista de Inicio. */
void app_refresh_home(App *a);
/* Elegir la ubicación del observador (con el mapa) y recalcular lo que depende de ella. */
void app_choose_site(App *a);
/* Vuelve a leer los planes y la barra izquierda; deja elegido el de id (o ninguno). */
void app_reload_items(App *a, const char *select_id);

/* nightview.c: la noche de un plan */
GtkWidget *nightview_build(App *a);
void nightview_open(App *a, int plan);
void nightview_side(App *a);
int  nightview_key(App *a, GdkEventKey *e);
/* Pide el pronóstico del plan abierto (si la fecha está al alcance); force: aunque haya uno reciente. */
void nightview_forecast(App *a, int force);
/* Cambió el objeto elegido en las vistas de la noche: el detalle y la franja. */
void nightview_obj_changed(App *a);
/* La tabla del pronóstico por hora, para el panel de la derecha. */
GtkWidget *nightview_fc_table(App *a);
/* La miniatura de un plan: el cielo por el crepúsculo, la curva de la Luna y su fase. */
GdkPixbuf *nightview_thumb(App *a, const EpPlan *p);

/* eclview.c: Inicio y un eclipse */
GtkWidget *eclview_home_build(App *a);
GtkWidget *eclview_detail_build(App *a);
void eclview_fill(App *a);
void eclview_open(App *a, int i);
void eclview_side(App *a);

/* dialogs.c */
void ep_message(App *a, GtkMessageType t, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  ep_confirm(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int  ep_prefs_dialog(App *a);       /* 1 si cambió el sitio */
void ep_keys_dialog(App *a);
void ep_help_dialog(App *a);
void ep_about_dialog(App *a);
/* datadlg.c: Archivo → Datos */
void ep_data_dialog(App *a);
/* plandlg.c: un plan nuevo (is_new) o editar uno; 1 si se aceptó */
int  ep_plan_dialog(App *a, EpPlan *p, int is_new);
/* geardlg.c: el equipo del perfil compartido */
void ep_gear_dialog(App *a);

/* textos comunes */
void ep_fmt_day(double jd, const EpSite *s, char *out, size_t n);
const char *ep_weekday_abbr(int i);   /* 0 lunes … 6 domingo, traducido */
const char *ep_month_abbr(int i);     /* 0 enero … 11 diciembre, traducido */   /* "mié 24 dic" en la hora del sitio */
int  ep_spanish_compass(void);

#endif
