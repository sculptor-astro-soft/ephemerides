/* Ephemerides — Archivo → Datos: qué datos usa el programa, cuál copia está en uso, y bajarlos, cargarlos desde un
 * archivo o volver a los incluidos (core/datasets).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "download.h"
#include "i18n.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { C_NAME, C_COPY, C_INFO, C_EXPIRES, C_POLICY, C_INDEX, C_N };

typedef struct {
    App *a;
    GtkWidget *dlg, *view, *fetch, *load, *revert, *status;
    GtkListStore *store;
    int busy;
} DataDlg;

static const char *policy_text(DsPolicy p)
{
    switch (p) {
    case DS_BUNDLED: return _("con el programa");
    case DS_ON_START: return _("al iniciar, si venció");
    default: return _("a demanda");
    }
}

static void fill(DataDlg *g)
{
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(g->view));
    GtkTreeIter it;
    int keep = -1;
    if (gtk_tree_selection_get_selected(sel, NULL, &it))
        gtk_tree_model_get(GTK_TREE_MODEL(g->store), &it, C_INDEX, &keep, -1);
    gtk_list_store_clear(g->store);
    for (int i = 0; i < ds_count(); i++) {
        const Dataset *d = ds_at(i);
        DsStatus st;
        ds_status(d, &st);
        char *name = g_markup_printf_escaped("<b>%s</b>\n<small>%s</small>", _(d->name), d->source);
        char copy[96], exp[64];
        if (!st.exists) snprintf(copy, sizeof copy, "%s", _("falta"));
        else if (st.user) {
            char day[16];
            strftime(day, sizeof day, "%Y-%m-%d", localtime(&st.mtime));
            snprintf(copy, sizeof copy, _("la propia, del %s"), day);
        } else snprintf(copy, sizeof copy, "%s", _("la incluida"));
        if (!isfinite(st.expires)) snprintf(exp, sizeof exp, "—");
        else {
            int y, mo, dd, h, mi;
            double s;
            sas_cal(st.expires, &y, &mo, &dd, &h, &mi, &s);
            snprintf(exp, sizeof exp, ds_expired(&st) ? _("venció el %04d-%02d-%02d") : "%04d-%02d-%02d", y, mo, dd);
        }
        gtk_list_store_append(g->store, &it);
        gtk_list_store_set(g->store, &it, C_NAME, name, C_COPY, copy, C_INFO, st.valid ? st.info : _("no válida"),
                           C_EXPIRES, exp, C_POLICY, policy_text(d->policy), C_INDEX, i, -1);
        g_free(name);
        if (i == keep) gtk_tree_selection_select_iter(sel, &it);
    }
}

static const Dataset *selected(DataDlg *g)
{
    GtkTreeIter it;
    int i;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(g->view)), NULL, &it)) return NULL;
    gtk_tree_model_get(GTK_TREE_MODEL(g->store), &it, C_INDEX, &i, -1);
    return ds_at(i);
}

static void sync_buttons(DataDlg *g)
{
    const Dataset *d = selected(g);
    DsStatus st;
    if (d) ds_status(d, &st);
    gtk_widget_set_sensitive(g->fetch, d && d->url && !g->busy);
    gtk_widget_set_sensitive(g->load, d && !g->busy);
    gtk_widget_set_sensitive(g->revert, d && st.user && !g->busy);
}

static void on_sel(GtkTreeSelection *s, DataDlg *g) { (void)s; sync_buttons(g); }

static void set_status(DataDlg *g, const char *msg)
{
    gtk_label_set_text(GTK_LABEL(g->status), msg);
}

static void on_fetched(const Dataset *d, int ok, const char *msg, gpointer p)
{
    DataDlg *g = p;
    g->busy = 0;
    if (ok) {
        char *m = g_strdup_printf(_("Se bajó «%s»."), _(d->name));
        set_status(g, m);
        g_free(m);
        app_data_changed(g->a, d);
    } else set_status(g, msg);
    fill(g);
    sync_buttons(g);
}

static void on_fetch(GtkButton *b, DataDlg *g)
{
    (void)b;
    const Dataset *d = selected(g);
    if (!d || g->busy) return;
    if (!dl_fetch_async(d, on_fetched, g)) { set_status(g, _("Hace falta curl o wget para bajar datos.")); return; }
    g->busy = 1;
    char *m = g_strdup_printf(_("Bajando %s…"), d->url);
    set_status(g, m);
    g_free(m);
    sync_buttons(g);
}

static void on_load(GtkButton *b, DataDlg *g)
{
    (void)b;
    const Dataset *d = selected(g);
    if (!d) return;
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Cargar desde un archivo"), GTK_WINDOW(g->dlg),
                                                GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                                GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
        char *f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
        char err[512];
        if (ds_install(d, f, err, sizeof err)) {
            char *m = g_strdup_printf(_("«%s» cargado desde %s."), _(d->name), f);
            set_status(g, m);
            g_free(m);
            app_data_changed(g->a, d);
        } else set_status(g, err);
        g_free(f);
    }
    gtk_widget_destroy(fc);
    fill(g);
    sync_buttons(g);
}

static void on_revert(GtkButton *b, DataDlg *g)
{
    (void)b;
    const Dataset *d = selected(g);
    if (!d) return;
    ds_revert(d);
    app_data_changed(g->a, d);
    set_status(g, _("De vuelta a la copia incluida."));
    fill(g);
    sync_buttons(g);
}

static void add_column(GtkWidget *tv, const char *title, int col, int markup)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, markup ? "markup" : "text", col, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv), c);
}

void ep_data_dialog(App *a)
{
    DataDlg g = { a, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0 };
    g.dlg = gtk_dialog_new_with_buttons(_("Datos"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CLOSE,
                                        GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size(GTK_WINDOW(g.dlg), 980, 360);
    GtkWidget *box = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(g.dlg)->vbox), box, TRUE, TRUE, 0);
    GtkWidget *intro = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(intro), _("<small>Lo que cambia poco viene con el programa y se renueva con él. Lo que "
                                             "cambia seguido se baja (al iniciar o cuando lo pidas), y cualquier conjunto "
                                             "se puede cargar desde un archivo. La copia propia tiene prioridad sobre "
                                             "la incluida.</small>"));
    gtk_label_set_line_wrap(GTK_LABEL(intro), TRUE);
    gtk_misc_set_alignment(GTK_MISC(intro), 0, 0);
    gtk_widget_set_size_request(intro, 940, -1);
    gtk_box_pack_start(GTK_BOX(box), intro, FALSE, FALSE, 0);

    g.store = gtk_list_store_new(C_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    g.view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g.store));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(g.view), TRUE);
    add_column(g.view, _("Datos"), C_NAME, 1);
    add_column(g.view, _("Copia en uso"), C_COPY, 0);
    add_column(g.view, _("Contenido"), C_INFO, 0);
    add_column(g.view, _("Vence"), C_EXPIRES, 0);
    add_column(g.view, _("Se renueva"), C_POLICY, 0);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.view)), "changed", G_CALLBACK(on_sel), &g);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), g.view);
    gtk_box_pack_start(GTK_BOX(box), sc, TRUE, TRUE, 0);

    GtkWidget *bb = gtk_hbox_new(FALSE, 6);
    g.fetch = gtk_button_new_with_label(_("Bajar ahora"));
    g.load = gtk_button_new_with_label(_("Cargar desde un archivo…"));
    g.revert = gtk_button_new_with_label(_("Volver al incluido"));
    g_signal_connect(g.fetch, "clicked", G_CALLBACK(on_fetch), &g);
    g_signal_connect(g.load, "clicked", G_CALLBACK(on_load), &g);
    g_signal_connect(g.revert, "clicked", G_CALLBACK(on_revert), &g);
    gtk_box_pack_start(GTK_BOX(bb), g.fetch, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), g.load, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), g.revert, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);
    GtkWidget *ah = gtk_hbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(ah), gtk_label_new(_("Al iniciar, si lo que cambia seguido venció:")), FALSE, FALSE, 0);
    GtkWidget *autod = gtk_combo_box_new_text();
    /* en el orden de DATA_NEVER, DATA_ASK, DATA_AUTO */
    gtk_combo_box_append_text(GTK_COMBO_BOX(autod), _("no bajar nada"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(autod), _("preguntar"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(autod), _("bajarlo sin preguntar"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(autod), a->st.data_at_start);
    gtk_box_pack_start(GTK_BOX(ah), autod, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ah, FALSE, FALSE, 0);
    char *where = g_strdup_printf(_("Copias propias en %s"), ds_user_dir());
    g.status = gtk_label_new(where);
    g_free(where);
    gtk_misc_set_alignment(GTK_MISC(g.status), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(g.status), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_pack_start(GTK_BOX(box), g.status, FALSE, FALSE, 0);

    fill(&g);
    sync_buttons(&g);
    gtk_widget_show_all(g.dlg);
    /* mientras baja, el diálogo no se cierra: la respuesta llega a esta ventana */
    for (;;) {
        gtk_dialog_run(GTK_DIALOG(g.dlg));
        if (!g.busy) break;
        set_status(&g, _("Esperando que termine la descarga…"));
    }
    a->st.data_at_start = gtk_combo_box_get_active(GTK_COMBO_BOX(autod));
    settings_save(&a->st);
    gtk_widget_destroy(g.dlg);
}
