/* Ephemerides — ventana principal (ver app.h): a la izquierda lo que generó el usuario, en el centro Inicio (los
 * eclipses para el sitio), la noche de un plan o un eclipse, y a la derecha los datos de lo que se ve.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "app_icon.h"
#include "cli.h"
#include "download.h"
#include "ep_icons.h"
#include "i18n.h"
#include "nighttext.h"
#include "sculptor_icons.h"
#include "splash.h"
#include "version.h"
#include "plancell.h"
#include "../core/sastime.h"
#include "../core/sastime.h"
#include "../core/starplan.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "splash_img.h"
#include "../core/sas_compat.h"

enum { IT_TEXT, IT_INDEX, IT_N };

/* «mar» es martes y marzo: cada uno con su contexto. Escritos con NC_ a la vista: xgettext no expande macros */
static const char *WEEKDAYS[] = {
    NC_("día de la semana", "lun"), NC_("día de la semana", "mar"), NC_("día de la semana", "mié"),
    NC_("día de la semana", "jue"), NC_("día de la semana", "vie"), NC_("día de la semana", "sáb"),
    NC_("día de la semana", "dom") };
static const char *MONTHS[] = {
    NC_("mes", "ene"), NC_("mes", "feb"), NC_("mes", "mar"), NC_("mes", "abr"), NC_("mes", "may"), NC_("mes", "jun"),
    NC_("mes", "jul"), NC_("mes", "ago"), NC_("mes", "sep"), NC_("mes", "oct"), NC_("mes", "nov"), NC_("mes", "dic") };

const char *ep_weekday_abbr(int i) { return g_dpgettext2(NULL, "día de la semana", WEEKDAYS[((i % 7) + 7) % 7]); }
const char *ep_month_abbr(int i) { return g_dpgettext2(NULL, "mes", MONTHS[((i % 12) + 12) % 12]); }

void app_status(App *a, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    guint id = gtk_statusbar_get_context_id(GTK_STATUSBAR(a->statusbar), "main");
    gtk_statusbar_pop(GTK_STATUSBAR(a->statusbar), id);
    gtk_statusbar_push(GTK_STATUSBAR(a->statusbar), id, s);
    g_free(s);
}

int ep_spanish_compass(void)
{
    return strcmp(i18n_lang(), "en") != 0;
}

void ep_fmt_day(double jd, const EpSite *s, char *out, size_t n)
{
    int y, mo, d, h, mi;
    double sec;
    double lj = jd + ep_site_offset(s, jd) / 24.0;
    sas_cal(lj, &y, &mo, &d, &h, &mi, &sec);
    int wd = (int)fmod(floor(lj + 0.5), 7.0);   /* JD 0 fue lunes */
    snprintf(out, n, "%s %d %s", g_dpgettext2(NULL, "día de la semana", WEEKDAYS[wd]), d,
             g_dpgettext2(NULL, "mes", MONTHS[mo - 1]));
}

/* ---------- tema ---------- */

void app_apply_theme(App *a)
{
    char **files = g_new0(char *, a->n_rc_default + 3);
    int k = 0;
    for (int i = 0; i < a->n_rc_default; i++) files[k++] = g_strdup(a->rc_default[i]);
    if (a->st.classic_theme) files[k++] = g_build_filename(app_datadir(), "themes", "classic.gtkrc", NULL);
    gtk_rc_set_default_files(files);
    gtk_rc_reparse_all_for_settings(gtk_settings_get_default(), TRUE);
    gtk_rc_reset_styles(gtk_settings_get_default());
    g_strfreev(files);
    if (a->band) gtk_widget_queue_draw(a->band);
    if (a->ecl_draw) gtk_widget_queue_draw(a->ecl_draw);
}

/* ---------- páginas ---------- */

static void set_sensitive(App *a, const char *action, int on)
{
    gtk_action_set_sensitive(gtk_action_group_get_action(a->actions, action), on);
}

void app_show_page(App *a, int page)
{
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), page);
    int night = page == PAGE_NIGHT;
    /* los planetas de la noche ya están en las fichas: su marco queda oculto */
    gtk_widget_hide(a->planets_frame);
    gtk_widget_set_no_show_all(a->planets_frame, TRUE);
    GtkWidget *plan_ws[] = { a->plan_frame, a->fc_frame, a->moon_frame };
    for (int i = 0; i < 3; i++) {
        if (night) gtk_widget_show(plan_ws[i]); else gtk_widget_hide(plan_ws[i]);
    }
    if (night) { gtk_widget_hide(a->site_frame); gtk_widget_hide(a->ecl_frame); }
    else { gtk_widget_show(a->site_frame); gtk_widget_show(a->ecl_frame); eclview_side(a); }
    set_sensitive(a, "EditPlan", night);
    set_sensitive(a, "DeletePlan", night);
    set_sensitive(a, "ExportPlan", night);
    if (page != PAGE_NIGHT) {
        a->filling++;
        gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->items_view)));
        a->filling--;
        a->cur_plan = -1;
        gtk_label_set_text(GTK_LABEL(a->info_label), "");
    }
}

void app_refresh_home(App *a)
{
    GdkCursor *c = gdk_cursor_new(GDK_WATCH);
    if (a->win && a->win->window) gdk_window_set_cursor(a->win->window, c);
    while (gtk_events_pending()) gtk_main_iteration();
    double now = sas_jd_now();
    /* los eclipses se calculan para la ubicación del observador: sin ella, Inicio la pide */
    a->necl = a->st.has_site ? outlook_eclipses(&a->st.site, now - 0.5, now + 365.25 * EP_OUTLOOK_YEARS, a->ecl,
                                                EP_MAX_ECLIPSES) : 0;
    a->cur_ecl = -1;
    eclview_fill(a);
    eclview_side(a);
    if (a->win && a->win->window) gdk_window_set_cursor(a->win->window, NULL);
    gdk_cursor_unref(c);
}

/* ---------- la barra izquierda: lo que generó el usuario ---------- */

static void item_cell_data(GtkTreeViewColumn *col, GtkCellRenderer *r, GtkTreeModel *m, GtkTreeIter *it, gpointer data)
{
    App *a = data;
    (void)col;
    int i;
    char *t;
    gtk_tree_model_get(m, it, IT_TEXT, &t, IT_INDEX, &i, -1);
    char *plain = NULL;
    if (t) pango_parse_markup(t, -1, 0, NULL, &plain, NULL, NULL);
    g_object_set(r, "plan", i >= 0 && i < a->nplans ? (gpointer)&a->plans[i] : NULL, "title", plain ? plain : t,
                 "south-up", a->st.south_up, NULL);
    g_free(plain);
    g_free(t);
}

void app_reload_items(App *a, const char *select_id)
{
    plan_list_free(a->plans, a->nplans);
    a->plans = NULL;
    a->nplans = plan_list(plan_dir(), &a->plans);
    a->filling++;
    gtk_tree_store_clear(a->items);
    GtkTreeIter year_it, it, sel_it;
    int last_year = 0, found = -1;
    for (int i = 0; i < a->nplans; i++) {
        const EpPlan *p = &a->plans[i];
        int y = atoi(p->date);
        if (y != last_year) {
            char ys[16];
            snprintf(ys, sizeof ys, "<b>%d</b>", y);
            gtk_tree_store_append(a->items, &year_it, NULL);
            gtk_tree_store_set(a->items, &year_it, IT_TEXT, ys, IT_INDEX, -1, -1);
            last_year = y;
        }
        gtk_tree_store_append(a->items, &it, &year_it);
        gtk_tree_store_set(a->items, &it, IT_TEXT, NULL, IT_INDEX, i, -1);
        if (select_id && !strcmp(select_id, p->id)) { sel_it = it; found = i; }
    }
    gtk_tree_view_expand_all(GTK_TREE_VIEW(a->items_view));
    a->filling--;
    if (found >= 0) {
        gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->items_view)), &sel_it);
        nightview_open(a, found);
    }
}

static void on_item(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    GtkTreeModel *m;
    if (a->filling || !gtk_tree_selection_get_selected(sel, &m, &it)) return;
    int i;
    gtk_tree_model_get(m, &it, IT_INDEX, &i, -1);
    if (i >= 0) nightview_open(a, i);
}

/* ---------- acciones ---------- */

static void act_home(GtkAction *x, App *a) { (void)x; app_show_page(a, PAGE_HOME); }

static void act_new_plan(GtkAction *x, App *a)
{
    (void)x;
    EpPlan p;
    plan_init(&p);
    if (ep_plan_dialog(a, &p, 1)) {
        if (plan_save(&p, plan_dir())) {
            app_reload_items(a, p.id);
            app_status(a, _("Plan guardado: %s"), p.name);
        } else ep_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el plan en %s."), plan_dir());
    }
    plan_free(&p);
}

static void act_edit_plan(GtkAction *x, App *a)
{
    (void)x;
    if (a->cur_plan < 0) return;
    EpPlan p;
    plan_copy(&p, &a->plans[a->cur_plan]);
    if (ep_plan_dialog(a, &p, 0)) {
        if (plan_save(&p, plan_dir())) app_reload_items(a, p.id);
        else ep_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el plan en %s."), plan_dir());
    }
    plan_free(&p);
}

static void act_delete_plan(GtkAction *x, App *a)
{
    (void)x;
    if (a->cur_plan < 0) return;
    const EpPlan *p = &a->plans[a->cur_plan];
    if (!ep_confirm(a, _("¿Eliminar el plan «%s»?"), p->name)) return;
    char *path = g_strdup_printf("%s/%s.json", plan_dir(), p->id);
    if (remove(path)) ep_message(a, GTK_MESSAGE_ERROR, _("No se pudo eliminar %s."), path);
    g_free(path);
    app_show_page(a, PAGE_HOME);
    app_reload_items(a, NULL);
}

static void import_starplan(App *a, const char *file)
{
    EpPlan p;
    char err[512];
    if (!starplan_read(file, &p, err, sizeof err)) { ep_message(a, GTK_MESSAGE_ERROR, "%s", err); return; }
    for (int i = 0; i < a->nplans; i++)
        if (!strcmp(a->plans[i].id, p.id) &&
            !ep_confirm(a, _("Ya tenés el plan «%s». ¿Reemplazarlo por el del archivo?"), a->plans[i].name)) {
            plan_free(&p);
            return;
        }
    if (plan_save(&p, plan_dir())) {
        app_reload_items(a, p.id);
        app_status(a, _("Plan importado: %s (organiza %s)"), p.name, p.organizer[0] ? p.organizer : "—");
    } else ep_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el plan en %s."), plan_dir());
    plan_free(&p);
}

static GtkFileFilter *starplan_filter(void)
{
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("Planes de Star Planner (*.starplan)"));
    gtk_file_filter_add_pattern(f, "*.starplan");
    return f;
}

static void act_import(GtkAction *x, App *a)
{
    (void)x;
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Importar un .starplan"), GTK_WINDOW(a->win), GTK_FILE_CHOOSER_ACTION_OPEN,
                                                GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(fc), starplan_filter());
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
        char *f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
        gtk_widget_destroy(fc);
        import_starplan(a, f);
        g_free(f);
        return;
    }
    gtk_widget_destroy(fc);
}

static void act_export(GtkAction *x, App *a)
{
    (void)x;
    if (a->cur_plan < 0) return;
    const EpPlan *p = &a->plans[a->cur_plan];
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Exportar como .starplan"), GTK_WINDOW(a->win), GTK_FILE_CHOOSER_ACTION_SAVE,
                                                GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(fc), starplan_filter());
    char *name = g_strdup_printf("%s.starplan", p->name[0] ? p->name : p->id);
    for (char *c = name; *c; c++)
        if (*c == '/') *c = '-';
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), name);
    g_free(name);
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
        char *f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
        char err[512];
        if (starplan_write(p, f, err, sizeof err))
            app_status(a, _("Exportado: %s (se abre con Star Planner en el teléfono o con Ephemerides)"), f);
        else ep_message(a, GTK_MESSAGE_ERROR, "%s", err);
        g_free(f);
    }
    gtk_widget_destroy(fc);
}

static void act_quit(GtkAction *x, App *a) { (void)x; (void)a; gtk_main_quit(); }
static void act_data(GtkAction *x, App *a) { (void)x; ep_data_dialog(a); }
static void act_gear(GtkAction *x, App *a) { (void)x; ep_gear_dialog(a); }
static void act_keys(GtkAction *x, App *a) { (void)x; ep_keys_dialog(a); }
static void act_guide(GtkAction *x, App *a) { (void)x; ep_help_dialog(a); }
static void act_about(GtkAction *x, App *a) { (void)x; ep_about_dialog(a); }

void app_data_changed(App *a, const Dataset *d)
{
    ds_apply(d);
    /* la escala de tiempo cambia las horas de todo; las series y los catálogos se leen al iniciar */
    char path[1200];
    if (!strcmp(d->id, "leap-seconds")) {
        app_refresh_home(a);
        if (a->cur_plan >= 0) nightview_open(a, a->cur_plan);
    } else if (!strcmp(d->id, "grs") || !strcmp(d->id, "dso") || !strcmp(d->id, "comets")) {
        if (!strcmp(d->id, "grs")) phen_grs_load(ds_path(d, path, sizeof path), sas_jd_now());
        else if (!strcmp(d->id, "comets")) comets_load(ds_path(d, path, sizeof path));
        else cat_dso_load(ds_path(d, path, sizeof path));
        if (a->cur_plan >= 0) nightview_open(a, a->cur_plan);
    } else app_status(a, _("«%s» se usará la próxima vez que se abra el programa."), _(d->name));
}

static void on_forecast_refresh(App *a) { nightview_forecast(a, 1); }

static void on_forecast_on_open(GtkToggleButton *b, App *a)
{
    a->st.forecast_on_open = gtk_toggle_button_get_active(b);
    settings_save(&a->st);
    if (a->st.forecast_on_open) nightview_forecast(a, 0);
}

/* Lo que cambia seguido, al iniciar: solo lo que falta o venció, y en segundo plano. */
static void on_start_fetched(const Dataset *d, int ok, const char *msg, gpointer p)
{
    App *a = p;
    if (ok) {
        app_data_changed(a, d);
        app_status(a, _("Datos al día: «%s»."), _(d->name));
    } else app_status(a, _("«%s»: %s"), _(d->name), msg);
}

/* El servidor de una dirección, para decir a quién se le pide. */
static void url_host(const char *url, char *out, size_t n)
{
    const char *h = strstr(url, "://");
    h = h ? h + 3 : url;
    size_t k = strcspn(h, "/");
    snprintf(out, n, "%.*s", (int)(k < n ? k : n - 1), h);
}

/* Al iniciar, los datos que cambian seguido y vencieron: se bajan solo si el usuario lo acepta (o eligió que se bajen
 * sin preguntar en Archivo → Datos). */
static gboolean fetch_at_start(gpointer p)
{
    App *a = p;
    const Dataset *want[16];
    int n = 0;
    for (int i = 0; i < ds_count() && n < 16; i++)
        if (dl_wanted_at_start(ds_at(i))) want[n++] = ds_at(i);
    if (!n || a->st.data_at_start == DATA_NEVER) return FALSE;
    if (a->st.data_at_start == DATA_ASK) {
        GString *s = g_string_new(NULL);
        for (int i = 0; i < n; i++) {
            char host[128];
            url_host(want[i]->url, host, sizeof host);
            g_string_append_printf(s, "• %s (%s)\n", _(want[i]->name), host);
        }
        g_string_append(s, _("\nFaltan o vencieron. Son descargas de archivos: no se envía ningún dato tuyo. Sin ellas, "
                             "Ephemerides sigue con lo que tiene."));
        GtkWidget *q = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                              "%s", _("¿Bajar los datos que cambian seguido?"));
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(q), "%s", s->str);
        g_string_free(s, TRUE);
        GtkWidget *keep = gtk_check_button_new_with_mnemonic(_("_Recordar la respuesta (se cambia en Archivo → Datos)"));
        gtk_box_pack_end(GTK_BOX(GTK_DIALOG(q)->vbox), keep, FALSE, FALSE, 4);
        gtk_widget_show(keep);
        gtk_dialog_add_buttons(GTK_DIALOG(q), _("Más _tarde"), GTK_RESPONSE_CANCEL, _("_Bajar"), GTK_RESPONSE_OK, NULL);
        gtk_dialog_set_default_response(GTK_DIALOG(q), GTK_RESPONSE_OK);
        int r = gtk_dialog_run(GTK_DIALOG(q));
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(keep))) {
            a->st.data_at_start = r == GTK_RESPONSE_OK ? DATA_AUTO : DATA_NEVER;
            settings_save(&a->st);
        }
        gtk_widget_destroy(q);
        if (r != GTK_RESPONSE_OK) return FALSE;
    }
    for (int i = 0; i < n; i++) dl_fetch_async(want[i], on_start_fetched, a);
    return FALSE;
}

void app_choose_site(App *a)
{
    if (ep_prefs_dialog(a)) {
        app_refresh_home(a);
        if (a->cur_plan >= 0) nightview_open(a, a->cur_plan);
        else app_show_page(a, PAGE_HOME);
    }
    app_apply_theme(a);
}

static void act_prefs(GtkAction *x, App *a)
{
    (void)x;
    app_choose_site(a);
}

static void set_full(App *a, int on)
{
    a->full = on;
    GtkWidget *ws[] = { a->menubar, a->toolbar, a->left_nb, a->right_scroll };
    for (int i = 0; i < 4; i++) {
        if (on) gtk_widget_hide(ws[i]); else gtk_widget_show(ws[i]);
    }
    if (on) gtk_window_fullscreen(GTK_WINDOW(a->win)); else gtk_window_unfullscreen(GTK_WINDOW(a->win));
}

static void act_full(GtkAction *x, App *a) { (void)x; set_full(a, !a->full); }

/* «Nuevo» en la barra: un menú con lo que se puede generar. */
static void act_new(GtkAction *x, App *a)
{
    (void)x;
    gtk_menu_popup(GTK_MENU(a->new_menu), NULL, NULL, NULL, NULL, 0, gtk_get_current_event_time());
}

static const GtkActionEntry ACTIONS[] = {
    { "FileMenu", NULL, N_("_Archivo"), NULL, NULL, NULL },
    { "NewMenu", NULL, N_("_Nuevo"), NULL, NULL, NULL },
    { "ViewMenu", NULL, N_("_Ver"), NULL, NULL, NULL },
    { "EditMenu", NULL, N_("_Preferencias"), NULL, NULL, NULL },
    { "HelpMenu", NULL, N_("Ay_uda"), NULL, NULL, NULL },
    { "New", GTK_STOCK_NEW, N_("_Nuevo"), NULL, N_("Generar: planificar una noche de observación… (N)"), G_CALLBACK(act_new) },
    { "NewPlan", NULL, N_("_Planificar noche de observación…"), "<control>n",
      N_("Una noche con su lugar, horario y equipo: crepúsculos, la Luna, los planetas (N)"), G_CALLBACK(act_new_plan) },
    { "Import", GTK_STOCK_OPEN, N_("_Importar un .starplan…"), "<control>o", N_("Un plan exportado por Star Planner o por Ephemerides"),
      G_CALLBACK(act_import) },
    { "ExportPlan", GTK_STOCK_SAVE_AS, N_("_Exportar como .starplan…"), "<control>s",
      N_("Para abrirlo en otro teléfono o computadora"), G_CALLBACK(act_export) },
    { "Home", GTK_STOCK_HOME, N_("_Inicio"), NULL, N_("Los eclipses para tu sitio (H)"), G_CALLBACK(act_home) },
    { "EditPlan", GTK_STOCK_EDIT, N_("_Editar el plan…"), NULL, N_("Cambiar el plan abierto (E)"), G_CALLBACK(act_edit_plan) },
    { "DeletePlan", GTK_STOCK_DELETE, N_("E_liminar el plan"), NULL, N_("Eliminar el plan abierto (Supr)"),
      G_CALLBACK(act_delete_plan) },
    { "Data", NULL, N_("_Datos…"), NULL, N_("Los datos del programa: incluidos, bajados o cargados"), G_CALLBACK(act_data) },
    { "Quit", GTK_STOCK_QUIT, N_("_Salir"), "<control>q", NULL, G_CALLBACK(act_quit) },
    { "Site", "ep-site", N_("_Sitio…"), NULL, N_("El lugar del observador y su hora (S)"), G_CALLBACK(act_prefs) },
    { "Gear", "ep-gear", N_("E_quipo…"), NULL, N_("Telescopios, binoculares, oculares y Barlows (Q)"), G_CALLBACK(act_gear) },
    { "Full", GTK_STOCK_FULLSCREEN, N_("_Pantalla completa"), "F11", N_("P o F11; Esc para salir"), G_CALLBACK(act_full) },
    { "Prefs", GTK_STOCK_PREFERENCES, N_("_Preferencias…"), NULL, N_("Sitio, hora local, idioma, tema"), G_CALLBACK(act_prefs) },
    { "Guide", GTK_STOCK_HELP, N_("_Guía de uso"), NULL, NULL, G_CALLBACK(act_guide) },
    { "Keys", NULL, N_("_Teclas"), "F1", NULL, G_CALLBACK(act_keys) },
    { "About", GTK_STOCK_ABOUT, N_("_Acerca de Ephemerides"), NULL, NULL, G_CALLBACK(act_about) },
};

static const char *UI =
    "<ui><menubar name='Menu'>"
    "<menu action='FileMenu'><menu action='NewMenu'><menuitem action='NewPlan'/></menu>"
    "<separator/><menuitem action='Import'/><menuitem action='ExportPlan'/>"
    "<separator/><menuitem action='EditPlan'/><menuitem action='DeletePlan'/>"
    "<separator/><menuitem action='Data'/><separator/><menuitem action='Quit'/></menu>"
    "<menu action='ViewMenu'><menuitem action='Home'/><separator/><menuitem action='Full'/></menu>"
    "<menu action='EditMenu'><menuitem action='Gear'/><menuitem action='Site'/><menuitem action='Prefs'/></menu>"
    "<menu action='HelpMenu'><menuitem action='Guide'/><menuitem action='Keys'/><menuitem action='About'/></menu>"
    "</menubar>"
    "<toolbar name='Tools'><toolitem action='Home'/><toolitem action='New'/><toolitem action='EditPlan'/>"
    "<toolitem action='DeletePlan'/><separator/><toolitem action='Gear'/><toolitem action='Site'/>"
    "</toolbar>"
    "<popup name='NewPopup'><menuitem action='NewPlan'/><separator/><menuitem action='Import'/></popup></ui>";

/* ---------- teclado ---------- */

static gboolean on_key(GtkWidget *w, GdkEventKey *e, App *a)
{
    (void)w;
    GtkWidget *f = gtk_window_get_focus(GTK_WINDOW(a->win));
    if (f && (GTK_IS_ENTRY(f) || GTK_IS_TEXT_VIEW(f))) return FALSE;   /* mientras se escribe, las letras son letras */
    if (e->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) return FALSE;
    int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(a->center));
    if (page == PAGE_NIGHT && nightview_key(a, e)) return TRUE;
    switch (e->keyval) {
    case GDK_h: case GDK_H: case GDK_Home: act_home(NULL, a); return TRUE;
    case GDK_n: case GDK_N: act_new_plan(NULL, a); return TRUE;
    case GDK_e: case GDK_E: if (page == PAGE_NIGHT) act_edit_plan(NULL, a); return TRUE;
    case GDK_Delete: if (page == PAGE_NIGHT) act_delete_plan(NULL, a); return TRUE;
    case GDK_s: case GDK_S: act_prefs(NULL, a); return TRUE;
    case GDK_q: case GDK_Q: act_gear(NULL, a); return TRUE;
    case GDK_p: case GDK_P: case GDK_F11: set_full(a, !a->full); return TRUE;
    case GDK_Escape:
        if (a->full) set_full(a, 0);
        else if (page == PAGE_ECLIPSE) app_show_page(a, PAGE_HOME);
        return TRUE;
    default: return FALSE;
    }
}

/* ---------- construcción ---------- */

static GtkWidget *frame_box(const char *title, GtkWidget *child)
{
    GtkWidget *f = gtk_frame_new(title);
    if (GTK_IS_CONTAINER(child)) gtk_container_set_border_width(GTK_CONTAINER(child), 4);
    else if (GTK_IS_MISC(child)) gtk_misc_set_padding(GTK_MISC(child), 4, 4);
    gtk_container_add(GTK_CONTAINER(f), child);
    return f;
}

static GtkWidget *wrap_label(int width)
{
    GtkWidget *l = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_widget_set_size_request(l, width, -1);
    return l;
}

static GtkWidget *action_button(App *a, const char *name)
{
    GtkWidget *b = gtk_button_new();
    gtk_activatable_set_related_action(GTK_ACTIVATABLE(b), gtk_action_group_get_action(a->actions, name));
    gtk_widget_set_can_focus(b, FALSE);
    return b;
}

static void build(App *a)
{
    a->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(a->win), "Sculptor Ephemerides");
    gtk_window_set_default_size(GTK_WINDOW(a->win), 1280, 820);
    g_signal_connect(a->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(a->win, "key-press-event", G_CALLBACK(on_key), a);

    ep_icons_init();
    a->actions = gtk_action_group_new("main");
    gtk_action_group_set_translation_domain(a->actions, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(a->actions, ACTIONS, G_N_ELEMENTS(ACTIONS), a);
    a->ui = gtk_ui_manager_new();
    gtk_ui_manager_insert_action_group(a->ui, a->actions, 0);
    gtk_ui_manager_add_ui_from_string(a->ui, UI, -1, NULL);
    gtk_window_add_accel_group(GTK_WINDOW(a->win), gtk_ui_manager_get_accel_group(a->ui));
    a->new_menu = gtk_ui_manager_get_widget(a->ui, "/NewPopup");
    /* Etiquetas cortas para la barra en visión nocturna (solo texto). */
    static const char *SHORT[][2] = { { "Home", N_("Inicio") }, { "New", N_("Nuevo") }, { "EditPlan", N_("Editar") },
                                      { "DeletePlan", N_("Eliminar") }, { "Gear", N_("Equipo") }, { "Site", N_("Sitio") } };
    for (size_t i = 0; i < G_N_ELEMENTS(SHORT); i++)
        gtk_action_set_short_label(gtk_action_group_get_action(a->actions, SHORT[i][0]), _(SHORT[i][1]));

    GtkWidget *vbox = gtk_vbox_new(FALSE, 0);
    gtk_container_add(GTK_CONTAINER(a->win), vbox);
    a->menubar = gtk_ui_manager_get_widget(a->ui, "/Menu");
    a->toolbar = gtk_ui_manager_get_widget(a->ui, "/Tools");
    sculptor_toolbar_apply(a->toolbar, 0);   /* 20 px, solo íconos: criterio de la familia */
    gtk_box_pack_start(GTK_BOX(vbox), a->menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), a->toolbar, FALSE, FALSE, 0);

    a->paned_l = gtk_hpaned_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->paned_l, TRUE, TRUE, 0);

    /* Izquierda: lo que generó el usuario, con miniatura, agrupado por año. */
    a->left_nb = gtk_notebook_new();
    gtk_widget_set_size_request(a->left_nb, 230, -1);
    a->items = gtk_tree_store_new(IT_N, G_TYPE_STRING, G_TYPE_INT);
    a->items_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->items));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->items_view), FALSE);
    gtk_tree_view_set_show_expanders(GTK_TREE_VIEW(a->items_view), FALSE);
    gtk_tree_view_set_level_indentation(GTK_TREE_VIEW(a->items_view), 0);
    GtkTreeViewColumn *col = gtk_tree_view_column_new();
    GtkCellRenderer *rc = plan_cell_new();
    gtk_tree_view_column_pack_start(col, rc, TRUE);
    gtk_tree_view_column_set_cell_data_func(col, rc, item_cell_data, a, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->items_view), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->items_view)), "changed", G_CALLBACK(on_item), a);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), a->items_view);
    GtkWidget *lv = gtk_vbox_new(FALSE, 4);
    gtk_box_pack_start(GTK_BOX(lv), sc, TRUE, TRUE, 0);
    GtkWidget *nb = action_button(a, "NewPlan");
    gtk_button_set_label(GTK_BUTTON(nb), _("Planificar noche…"));
    gtk_box_pack_start(GTK_BOX(lv), nb, FALSE, FALSE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->left_nb), lv, gtk_label_new(_("Mis efemérides")));
    gtk_paned_pack1(GTK_PANED(a->paned_l), a->left_nb, FALSE, FALSE);

    a->paned_r = gtk_hpaned_new();
    gtk_paned_pack2(GTK_PANED(a->paned_l), a->paned_r, TRUE, FALSE);

    /* Centro: Inicio, la noche de un plan y un eclipse, sin pestañas. */
    a->center = gtk_notebook_new();
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(a->center), FALSE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(a->center), FALSE);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), eclview_home_build(a), NULL);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), nightview_build(a), NULL);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), eclview_detail_build(a), NULL);
    gtk_paned_pack1(GTK_PANED(a->paned_r), a->center, TRUE, FALSE);

    /* Derecha: según la página. */
    GtkWidget *rv = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(rv), 4);
    a->right_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(a->right_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(a->right_scroll), rv);
    gtk_widget_set_size_request(a->right_scroll, 262, -1);
    gtk_paned_pack2(GTK_PANED(a->paned_r), a->right_scroll, FALSE, FALSE);

    GtkWidget *pb = gtk_vbox_new(FALSE, 3);
    a->plan_label = wrap_label(228);
    gtk_box_pack_start(GTK_BOX(pb), a->plan_label, FALSE, FALSE, 0);
    GtkWidget *hb = gtk_hbox_new(TRUE, 3);
    gtk_box_pack_start(GTK_BOX(hb), action_button(a, "EditPlan"), TRUE, TRUE, 0);
    GtkWidget *xb = action_button(a, "ExportPlan");
    gtk_button_set_label(GTK_BUTTON(xb), _("Exportar…"));
    gtk_box_pack_start(GTK_BOX(hb), xb, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pb), hb, FALSE, FALSE, 0);
    a->plan_frame = frame_box(_("El plan"), pb);
    gtk_box_pack_start(GTK_BOX(rv), a->plan_frame, FALSE, FALSE, 0);

    GtkWidget *fb = gtk_vbox_new(FALSE, 3);
    a->fc_label = wrap_label(228);
    gtk_box_pack_start(GTK_BOX(fb), a->fc_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(fb), nightview_fc_table(a), FALSE, FALSE, 0);
    a->fc_button = gtk_button_new_with_mnemonic(_("_Pedir el pronóstico"));
    gtk_widget_set_tooltip_text(a->fc_button, _("Envía las coordenadas del lugar del plan a Open-Meteo y 7Timer, y baja "
                                                "el Sol del día de la NOAA"));
    g_signal_connect_swapped(a->fc_button, "clicked", G_CALLBACK(on_forecast_refresh), a);
    gtk_box_pack_start(GTK_BOX(fb), a->fc_button, FALSE, FALSE, 0);
    a->fc_on_open = gtk_check_button_new_with_label(_("Pedirlo al abrir cada plan"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(a->fc_on_open), a->st.forecast_on_open);
    g_signal_connect(a->fc_on_open, "toggled", G_CALLBACK(on_forecast_on_open), a);
    gtk_box_pack_start(GTK_BOX(fb), a->fc_on_open, FALSE, FALSE, 0);
    a->fc_frame = frame_box(_("El pronóstico"), fb);
    gtk_box_pack_start(GTK_BOX(rv), a->fc_frame, FALSE, FALSE, 0);

    GtkWidget *sb = gtk_vbox_new(FALSE, 3);
    a->site_label = wrap_label(228);
    gtk_box_pack_start(GTK_BOX(sb), a->site_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(sb), action_button(a, "Site"), FALSE, FALSE, 0);
    a->site_frame = frame_box(_("Tu sitio"), sb);
    gtk_box_pack_start(GTK_BOX(rv), a->site_frame, FALSE, FALSE, 0);

    a->ecl_side_label = wrap_label(228);
    a->ecl_frame = frame_box(_("Eclipses"), a->ecl_side_label);
    gtk_box_pack_start(GTK_BOX(rv), a->ecl_frame, FALSE, FALSE, 0);

    a->moon_label = wrap_label(228);
    a->moon_frame = frame_box(_("La Luna"), a->moon_label);
    gtk_box_pack_start(GTK_BOX(rv), a->moon_frame, FALSE, FALSE, 0);
    a->planets_label = wrap_label(228);
    a->planets_frame = frame_box(_("Planetas"), a->planets_label);
    gtk_box_pack_start(GTK_BOX(rv), a->planets_frame, FALSE, FALSE, 0);

    /* Abajo: información y estado. */
    a->info_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->info_label), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(a->info_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(vbox), frame_box(NULL, a->info_label), FALSE, FALSE, 0);
    a->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->statusbar, FALSE, FALSE, 0);
    gtk_paned_set_position(GTK_PANED(a->paned_l), 250);
}

/* ---------- main ---------- */

int main(int argc, char **argv)
{
    sas_crash_handler("ephemerides"); /* Windows: si se cae, dice dónde */
    sas_args_utf8(&argc, &argv);      /* Windows: los nombres de archivo con tildes, en UTF-8 */
    i18n_init(LOCALEDIR);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--data")) app_set_datadir(argv[i + 1]);
    if (ep_cli_wants(argc, argv)) { sas_attach_console(); return ep_cli_run(argc, argv); }

    App *a = g_new0(App, 1);
    a->selected = -1;
    a->sel_obj = -1;
    a->rep = g_new0(PlReport, 1);
    a->cur_plan = -1;
    a->cur_ecl = -1;
    a->pointer_jd = NAN;
    settings_load(&a->st);
    /* Ephemerides es para planificar, no para usar frente al telescopio: sin visión nocturna (decidido el 2-dic-2026).
     * Los dibujos conservan la paleta roja por si algún día vuelve. */
    a->st.night = 0;
    gtk_init(&argc, &argv);
    app_icon_init();                 /* antes de la primera ventana, la presentación incluida */
    {
        char **def = gtk_rc_get_default_files();
        for (int i = 0; def && def[i] && i < 8; i++) snprintf(a->rc_default[a->n_rc_default++], 512, "%s", def[i]);
    }
    app_apply_theme(a);
    const SplashText st = { "Ephemerides", "Ephemerides, eclipses, occultations and observing-night planning",
        EP_VERSION };
    if (a->st.splash) splash_show(splash_png, sizeof splash_png, &st);
    splash_step(0.2, _("Leyendo la Luna (ELP/MPP02), los planetas (VSOP87) y los eclipses…"));
    char err[512];
    int loaded = ep_load(app_datadir(), err, sizeof err);
    splash_step(0.4, _("Armando la ventana…"));
    build(a);
    if (!loaded) {
        splash_close();
        ep_message(a, GTK_MESSAGE_ERROR, _("No se pudieron leer los datos del programa:\n%s"), err);
        return 1;
    }
    {
        char path[1200];
        const Dataset *d = ds_find("dso");
        if (d && cat_dso_load(ds_path(d, path, sizeof path)) < 0) g_warning("cielo profundo: %s", path);
        if ((d = ds_find("grs"))) phen_grs_load(ds_path(d, path, sizeof path), sas_jd_now());
        if ((d = ds_find("comets"))) comets_load(ds_path(d, path, sizeof path));
    }
    splash_step(0.6, a->st.has_site ? _("Calculando los eclipses para tu sitio…") : _("Preparando…"));
    app_refresh_home(a);
    splash_step(0.9, _("Leyendo tus planes…"));
    app_reload_items(a, NULL);
    splash_close();
    gtk_widget_show_all(a->win);
    app_show_page(a, PAGE_HOME);
    g_idle_add(fetch_at_start, a);   /* con la ventana ya dibujada */
    app_status(a, _("Ephemerides %s — F1 muestra las teclas%s"), EP_VERSION,
               a->st.has_site ? "" : _(" · elegí tu ubicación (Sitio…) para calcular los eclipses"));
    /* un .starplan en la línea de comandos: importarlo */
    for (int i = 1; i < argc; i++) {
        size_t l = strlen(argv[i]);
        if (l > 9 && !strcmp(argv[i] + l - 9, ".starplan")) import_starplan(a, argv[i]);
    }
    gtk_main();
    g_free(a);
    return 0;
}
