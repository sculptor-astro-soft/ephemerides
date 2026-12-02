/* Ephemerides — Preferencias ▸ Equipo: telescopios, binoculares, oculares y Barlows del perfil compartido por la
 * familia (~/.config/sculptor-astro-soft/profile.json), los mismos que usan las apps Android.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { K_TELESCOPE, K_BINOCULARS, K_EYEPIECE, K_BARLOW, K_N };
static const char *KIND_KEY[K_N] = { "telescope", "binoculars", "eyepiece", "barlow" };
static const char *KIND_NAME[K_N] = { N_("Telescopio"), N_("Binoculares"), N_("Ocular"), N_("Barlow") };

enum { C_KIND, C_NAME, C_DETAIL, C_INDEX, C_N };

static int kind_index(const char *k)
{
    for (int i = 0; i < K_N; i++)
        if (!strcmp(k, KIND_KEY[i])) return i;
    return -1;
}

static void detail(const SasGear *g, char *out, size_t n)
{
    switch (kind_index(g->kind)) {
    case K_TELESCOPE:
        snprintf(out, n, _("%.0f mm de abertura, %.0f mm de focal (f/%.1f)"), g->aperture, g->focal, g->focal / g->aperture);
        break;
    case K_BINOCULARS:
        snprintf(out, n, isnan(g->afov) ? _("%.0f×%.0f") : _("%.0f×%.0f, campo de %.1f°"), g->magnification, g->aperture,
                 g->afov);
        break;
    case K_EYEPIECE:
        snprintf(out, n, isnan(g->afov) ? _("%.1f mm") : _("%.1f mm, campo aparente de %.0f°"), g->focal, g->afov);
        break;
    case K_BARLOW: snprintf(out, n, _("%.1f×"), g->factor); break;
    default: snprintf(out, n, _("(lo usan otras apps)")); break;
    }
}

typedef struct {
    App *a;
    GtkWidget *dlg, *view;
    GtkListStore *store;
} GearDlg;

static void fill(GearDlg *g)
{
    gtk_list_store_clear(g->store);
    const SasProfile *p = &g->a->st.profile;
    for (int i = 0; i < p->ngear; i++) {
        char d[160];
        detail(&p->gear[i], d, sizeof d);
        int k = kind_index(p->gear[i].kind);
        GtkTreeIter it;
        gtk_list_store_append(g->store, &it);
        gtk_list_store_set(g->store, &it, C_KIND, k >= 0 ? _(KIND_NAME[k]) : p->gear[i].kind, C_NAME, p->gear[i].name,
                           C_DETAIL, d, C_INDEX, i, -1);
    }
}

typedef struct { GtkWidget *kind, *name, *aperture, *focal, *mag, *afov, *factor; GtkWidget *rows[5][2]; } Form;

static void form_sync(GtkComboBox *c, Form *f)
{
    int k = gtk_combo_box_get_active(c);
    /* qué campos tiene cada tipo: abertura, focal, aumento, campo, factor */
    static const int SHOW[K_N][5] = { { 1, 1, 0, 0, 0 }, { 1, 0, 1, 1, 0 }, { 0, 1, 0, 1, 0 }, { 0, 0, 0, 0, 1 } };
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 2; j++) {
            if (k >= 0 && SHOW[k][i]) gtk_widget_show(f->rows[i][j]);
            else gtk_widget_hide(f->rows[i][j]);
        }
}

static GtkWidget *num_entry(double v)
{
    GtkWidget *e = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(e), 8);
    if (!isnan(v)) {
        char b[32];
        snprintf(b, sizeof b, "%g", v);
        gtk_entry_set_text(GTK_ENTRY(e), b);
    }
    return e;
}

static double read_num(GtkWidget *e)
{
    char *s = g_strdup(gtk_entry_get_text(GTK_ENTRY(e)));
    for (char *p = s; *p; p++)
        if (*p == ',') *p = '.';
    char *end;
    double v = g_ascii_strtod(s, &end);
    int ok = end != s && !*g_strchug(end) && v > 0;
    g_free(s);
    return ok ? v : NAN;
}

/* Un equipo nuevo (g->id vacío) o uno que se edita. 1 si se aceptó. */
static int edit_item(GearDlg *gd, SasGear *g)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(g->id[0] ? _("Editar equipo") : _("Agregar equipo"), GTK_WINDOW(gd->dlg),
                                               GTK_DIALOG_MODAL, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK,
                                               GTK_RESPONSE_OK, NULL);
    GtkWidget *t = gtk_table_new(7, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), t, TRUE, TRUE, 0);
    Form f;
    memset(&f, 0, sizeof f);
    f.kind = gtk_combo_box_new_text();
    for (int i = 0; i < K_N; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(f.kind), _(KIND_NAME[i]));
    int k = kind_index(g->kind);
    gtk_combo_box_set_active(GTK_COMBO_BOX(f.kind), k >= 0 ? k : 0);
    f.name = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(f.name), g->name);
    f.aperture = num_entry(g->aperture);
    f.focal = num_entry(g->focal);
    f.mag = num_entry(g->magnification);
    f.afov = num_entry(g->afov);
    f.factor = num_entry(g->factor);
    const char *labels[] = { N_("Abertura (mm):"), N_("Focal (mm):"), N_("Aumento (×):"), N_("Campo (°):"), N_("Factor (×):") };
    GtkWidget *ws[] = { f.aperture, f.focal, f.mag, f.afov, f.factor };
    GtkWidget *l = gtk_label_new(_("Tipo:"));
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    gtk_table_attach(GTK_TABLE(t), l, 0, 1, 0, 1, GTK_FILL, GTK_FILL, 4, 3);
    gtk_table_attach(GTK_TABLE(t), f.kind, 1, 2, 0, 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 3);
    l = gtk_label_new(_("Nombre:"));
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    gtk_table_attach(GTK_TABLE(t), l, 0, 1, 1, 2, GTK_FILL, GTK_FILL, 4, 3);
    gtk_table_attach(GTK_TABLE(t), f.name, 1, 2, 1, 2, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 3);
    for (int i = 0; i < 5; i++) {
        f.rows[i][0] = gtk_label_new(_(labels[i]));
        gtk_misc_set_alignment(GTK_MISC(f.rows[i][0]), 1, 0.5);
        f.rows[i][1] = ws[i];
        gtk_table_attach(GTK_TABLE(t), f.rows[i][0], 0, 1, i + 2, i + 3, GTK_FILL, GTK_FILL, 4, 3);
        gtk_table_attach(GTK_TABLE(t), ws[i], 1, 2, i + 2, i + 3, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 3);
    }
    gtk_widget_set_tooltip_text(f.afov, _("De un ocular, el campo aparente; de unos binoculares, el campo real"));
    gtk_widget_show_all(d);
    form_sync(GTK_COMBO_BOX(f.kind), &f);
    g_signal_connect(f.kind, "changed", G_CALLBACK(form_sync), &f);
    int ok = 0;
    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        int kk = gtk_combo_box_get_active(GTK_COMBO_BOX(f.kind));
        SasGear n = *g;
        snprintf(n.kind, sizeof n.kind, "%s", KIND_KEY[kk]);
        snprintf(n.name, sizeof n.name, "%s", gtk_entry_get_text(GTK_ENTRY(f.name)));
        n.aperture = n.focal = n.magnification = n.afov = n.factor = NAN;
        const char *bad = NULL;
        switch (kk) {
        case K_TELESCOPE:
            n.aperture = read_num(f.aperture);
            n.focal = read_num(f.focal);
            if (isnan(n.aperture) || isnan(n.focal)) bad = _("Un telescopio necesita la abertura y la focal en mm.");
            break;
        case K_BINOCULARS:
            n.aperture = read_num(f.aperture);
            n.magnification = read_num(f.mag);
            n.afov = read_num(f.afov);
            if (isnan(n.aperture) || isnan(n.magnification)) bad = _("Unos binoculares necesitan el aumento y la abertura (10×50: 10 y 50).");
            break;
        case K_EYEPIECE:
            n.focal = read_num(f.focal);
            n.afov = read_num(f.afov);
            if (isnan(n.focal)) bad = _("Un ocular necesita su focal en mm.");
            break;
        default:
            n.factor = read_num(f.factor);
            if (isnan(n.factor)) bad = _("Una Barlow necesita su factor (2, 2.5, 3…).");
        }
        if (bad) { ep_message(gd->a, GTK_MESSAGE_WARNING, "%s", bad); continue; }
        if (!n.name[0]) {
            if (kk == K_TELESCOPE) snprintf(n.name, sizeof n.name, "%.0f/%.0f", n.aperture, n.focal);
            else if (kk == K_BINOCULARS) snprintf(n.name, sizeof n.name, "%.0f×%.0f", n.magnification, n.aperture);
            else if (kk == K_EYEPIECE) snprintf(n.name, sizeof n.name, "%g mm", n.focal);
            else snprintf(n.name, sizeof n.name, "Barlow %g×", n.factor);
        }
        *g = n;
        ok = 1;
        break;
    }
    gtk_widget_destroy(d);
    return ok;
}

static int selected(GearDlg *g)
{
    GtkTreeIter it;
    int i = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(g->view)), NULL, &it))
        gtk_tree_model_get(GTK_TREE_MODEL(g->store), &it, C_INDEX, &i, -1);
    return i;
}

static void save(GearDlg *g)
{
    if (!settings_save_profile_gear(&g->a->st))
        ep_message(g->a, GTK_MESSAGE_WARNING, _("No se pudo guardar el perfil compartido en %s."), sas_profile_path());
}

static void on_add(GtkButton *b, GearDlg *g)
{
    (void)b;
    SasGear n;
    memset(&n, 0, sizeof n);
    snprintf(n.kind, sizeof n.kind, "telescope");
    n.aperture = n.focal = n.magnification = n.afov = n.factor = NAN;
    if (!edit_item(g, &n)) return;
    sas_profile_set_gear(&g->a->st.profile, &n);
    save(g);
    fill(g);
}

static void on_edit(GtkButton *b, GearDlg *g)
{
    (void)b;
    int i = selected(g);
    if (i < 0 || kind_index(g->a->st.profile.gear[i].kind) < 0) return;
    SasGear n = g->a->st.profile.gear[i];
    if (!edit_item(g, &n)) return;
    sas_profile_set_gear(&g->a->st.profile, &n);
    save(g);
    fill(g);
}

static void on_row(GtkTreeView *tv, GtkTreePath *p, GtkTreeViewColumn *c, GearDlg *g)
{
    (void)tv; (void)p; (void)c;
    on_edit(NULL, g);
}

static void on_remove(GtkButton *b, GearDlg *g)
{
    (void)b;
    int i = selected(g);
    if (i < 0) return;
    if (!ep_confirm(g->a, _("¿Quitar «%s» del equipo? Las otras apps de la familia tampoco lo verán."),
                    g->a->st.profile.gear[i].name)) return;
    sas_profile_remove_gear(&g->a->st.profile, i);
    save(g);
    fill(g);
}

void ep_gear_dialog(App *a)
{
    GearDlg g = { a, NULL, NULL, NULL };
    g.dlg = gtk_dialog_new_with_buttons(_("Equipo"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CLOSE,
                                        GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size(GTK_WINDOW(g.dlg), 640, 360);
    GtkWidget *box = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(g.dlg)->vbox), box, TRUE, TRUE, 0);
    GtkWidget *intro = gtk_label_new(_("El equipo es el mismo para todas las apps de la familia, en el escritorio y en "
                                       "el teléfono. Cada noche se eligen el instrumento y los oculares."));
    gtk_label_set_line_wrap(GTK_LABEL(intro), TRUE);
    gtk_misc_set_alignment(GTK_MISC(intro), 0, 0);
    gtk_box_pack_start(GTK_BOX(box), intro, FALSE, FALSE, 0);
    g.store = gtk_list_store_new(C_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    g.view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g.store));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(g.view), TRUE);
    const char *titles[] = { N_("Tipo"), N_("Nombre"), N_("Datos") };
    for (int i = 0; i < 3; i++)
        gtk_tree_view_append_column(GTK_TREE_VIEW(g.view), gtk_tree_view_column_new_with_attributes(
                                        _(titles[i]), gtk_cell_renderer_text_new(), "text", i, NULL));
    g_signal_connect(g.view, "row-activated", G_CALLBACK(on_row), &g);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), g.view);
    gtk_box_pack_start(GTK_BOX(box), sc, TRUE, TRUE, 0);
    GtkWidget *bb = gtk_hbox_new(FALSE, 6);
    GtkWidget *add = gtk_button_new_from_stock(GTK_STOCK_ADD), *edit = gtk_button_new_from_stock(GTK_STOCK_EDIT),
              *rm = gtk_button_new_from_stock(GTK_STOCK_REMOVE);
    g_signal_connect(add, "clicked", G_CALLBACK(on_add), &g);
    g_signal_connect(edit, "clicked", G_CALLBACK(on_edit), &g);
    g_signal_connect(rm, "clicked", G_CALLBACK(on_remove), &g);
    gtk_box_pack_start(GTK_BOX(bb), add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), edit, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), rm, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);
    fill(&g);
    gtk_widget_show_all(g.dlg);
    gtk_dialog_run(GTK_DIALOG(g.dlg));
    gtk_widget_destroy(g.dlg);
}
