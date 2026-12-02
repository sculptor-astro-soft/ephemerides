/* Ephemerides — ventana principal.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_APP_H
#define EP_APP_H

#include <gtk/gtk.h>
#include "../core/night.h"
#include "settings.h"
#include "../core/datasets.h"

#define EP_CARD_NIGHTS 21   /* las fichas de las próximas noches */

typedef struct {
    GtkWidget *win, *menubar, *toolbar, *statusbar, *info_label;
    GtkWidget *paned_l, *paned_r, *left_nb, *right_scroll, *center;
    GtkWidget *band;                 /* la franja de las horas */
    GtkWidget *events_view, *cards_view;
    GtkListStore *events, *cards;
    GtkWidget *date_entry, *title_label, *site_label, *moon_label, *planets_label;
    GtkActionGroup *actions;
    GtkUIManager *ui;

    Settings st;
    EpNightPlan plan;
    double night_jd;                 /* un instante de la noche mostrada (UTC) */
    double today_jd;                 /* la tarde de hoy, para las fichas */
    int    selected;                 /* evento elegido, −1 ninguno */
    double pointer_jd;               /* el puntero sobre la franja, NAN fuera */
    guint  cards_idle;
    int    cards_done;
    int    full, filling;
    char   rc_default[8][512];
    int    n_rc_default;
} App;

/* dialogs.c */
void ep_message(App *a, GtkMessageType t, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  ep_prefs_dialog(App *a);       /* 1 si cambió el sitio */
void ep_keys_dialog(App *a);
void ep_about_dialog(App *a);
/* datadlg.c: Archivo → Datos */
void ep_data_dialog(App *a);

/* app.c */
void app_apply_theme(App *a);
void app_set_night(App *a, double jd);
/* Después de bajar, cargar o volver al incluido un conjunto de datos: lo pone en uso y recalcula lo que dependa. */
void app_data_changed(App *a, const Dataset *d);

#endif
