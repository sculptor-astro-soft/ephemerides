/* Ephemerides — Nuevo ▸ Planificar noche de observación (y editar un plan): lo mismo que «Una noche nueva» de Star
 * Planner. La fecha y el horario, el lugar (de los sitios del perfil compartido, o a mano), el instrumento (a simple
 * vista, binoculares o telescopio) con sus oculares y Barlows, el cielo, el seeing y qué mirar.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { G_ON, G_TEXT, G_INDEX, G_N };

typedef struct {
    App *a;
    GtkWidget *dlg, *name, *organizer, *site_combo, *place, *lat, *lon, *height, *tz, *date, *start, *end;
    GtkWidget *instrument, *acc_view, *sky, *bortle, *seeing, *topics[7], *solar, *notes;
    GtkListStore *acc;
    int ninst;
    int inst_index[64];           /* fila del combo → índice en el equipo del perfil (−1: a simple vista) */
} PlanDlg;

static const char *TOPIC_NAME[7] = { N_("La Luna"), N_("Planetas"), N_("Cielo profundo"), N_("Estrellas dobles"),
                                     N_("Meteoros"), N_("Conjunciones, ocultaciones y eclipses"), N_("Cometas") };

/* El huso del sistema con nombre: $TZ, o el destino de /etc/localtime (…/zoneinfo/America/Montevideo). */
static void system_zone(char *out, size_t n)
{
    out[0] = 0;
    const char *tz = getenv("TZ");
    if (tz && *tz && *tz != ':') { snprintf(out, n, "%s", tz); return; }
    char buf[512];
    ssize_t k = readlink("/etc/localtime", buf, sizeof buf - 1);
    if (k > 0) {
        buf[k] = 0;
        const char *z = strstr(buf, "zoneinfo/");
        if (z) snprintf(out, n, "%s", z + 9);
    }
}

static void set_num(GtkWidget *e, const char *fmt, double v)
{
    char b[48];
    snprintf(b, sizeof b, fmt, v);
    gtk_entry_set_text(GTK_ENTRY(e), b);
}

static int get_num(GtkWidget *e, double lo, double hi, double *out)
{
    char *s = g_strdup(gtk_entry_get_text(GTK_ENTRY(e)));
    for (char *p = s; *p; p++)
        if (*p == ',') *p = '.';
    char *end;
    double v = g_ascii_strtod(s, &end);
    int ok = end != s && !*g_strchug(end) && v >= lo && v <= hi;
    g_free(s);
    if (ok) *out = v;
    return ok;
}

static GtkWidget *row(GtkWidget *t, int r, const char *label, GtkWidget *w)
{
    GtkWidget *l = gtk_label_new(label);
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    gtk_table_attach(GTK_TABLE(t), l, 0, 1, r, r + 1, GTK_FILL, GTK_FILL, 4, 2);
    gtk_table_attach(GTK_TABLE(t), w, 1, 2, r, r + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 2);
    return w;
}

static void on_site_pick(GtkComboBox *c, PlanDlg *d)
{
    int i = gtk_combo_box_get_active(c) - 1;      /* 0: «a mano» */
    const SasProfile *p = &d->a->st.profile;
    if (i < 0 || i >= p->nsites) return;
    const SasSite *s = &p->sites[i];
    gtk_entry_set_text(GTK_ENTRY(d->place), s->name);
    set_num(d->lat, "%.5f", s->lat);
    set_num(d->lon, "%.5f", s->lon);
    set_num(d->height, "%.0f", s->height);
}

/* El instrumento y los accesorios, del equipo del perfil. */
static void fill_gear(PlanDlg *d, const EpPlan *p)
{
    const SasProfile *pr = &d->a->st.profile;
    GtkListStore *m = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(d->instrument)));
    gtk_list_store_clear(m);
    d->ninst = 0;
    gtk_combo_box_append_text(GTK_COMBO_BOX(d->instrument), _("A simple vista"));
    d->inst_index[d->ninst++] = -1;
    int active = 0;
    const SasGear *cur = p ? plan_instrument(p) : NULL;
    for (int i = 0; i < pr->ngear && d->ninst < 64; i++) {
        const SasGear *g = &pr->gear[i];
        char label[160];
        if (!strcmp(g->kind, "telescope"))
            snprintf(label, sizeof label, _("%s · telescopio %.0f/%.0f mm"), g->name, g->aperture, g->focal);
        else if (!strcmp(g->kind, "binoculars"))
            snprintf(label, sizeof label, _("%s · binoculares %.0f×%.0f"), g->name, g->magnification, g->aperture);
        else continue;
        gtk_combo_box_append_text(GTK_COMBO_BOX(d->instrument), label);
        if (cur && !strcmp(cur->id, g->id)) active = d->ninst;
        d->inst_index[d->ninst++] = i;
    }
    /* un plan importado puede traer un instrumento que no está en el perfil: se ofrece igual */
    if (cur && !active) {
        char label[160];
        snprintf(label, sizeof label, _("%s · del plan"), cur->name);
        gtk_combo_box_append_text(GTK_COMBO_BOX(d->instrument), label);
        active = d->ninst;
        d->inst_index[d->ninst++] = -2;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(d->instrument), active);
    gtk_list_store_clear(d->acc);
    for (int i = 0; i < pr->ngear; i++) {
        const SasGear *g = &pr->gear[i];
        char label[160];
        if (!strcmp(g->kind, "eyepiece"))
            snprintf(label, sizeof label, isnan(g->afov) ? _("%s · ocular de %.1f mm") : _("%s · ocular de %.1f mm, %.0f°"),
                     g->name, g->focal, g->afov);
        else if (!strcmp(g->kind, "barlow")) snprintf(label, sizeof label, _("%s · Barlow %.1f×"), g->name, g->factor);
        else continue;
        int on = !p;
        for (int k = 0; p && k < p->ngear; k++)
            if (!strcmp(p->gear[k].id, g->id)) on = 1;
        GtkTreeIter it;
        gtk_list_store_append(d->acc, &it);
        gtk_list_store_set(d->acc, &it, G_ON, on, G_TEXT, label, G_INDEX, i, -1);
    }
}

static void on_acc_toggled(GtkCellRendererToggle *r, gchar *path, PlanDlg *d)
{
    (void)r;
    GtkTreeIter it;
    gboolean on;
    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(d->acc), &it, path)) return;
    gtk_tree_model_get(GTK_TREE_MODEL(d->acc), &it, G_ON, &on, -1);
    gtk_list_store_set(d->acc, &it, G_ON, !on, -1);
}

static EpPlan *editing;

static void on_gear(GtkButton *b, PlanDlg *d)
{
    (void)b;
    ep_gear_dialog(d->a);
    fill_gear(d, editing);
}

static int valid_hm(const char *s)
{
    int h, m;
    char extra;
    return sscanf(s, "%d:%d%c", &h, &m, &extra) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60;
}

int ep_plan_dialog(App *a, EpPlan *p, int is_new)
{
    PlanDlg d;
    memset(&d, 0, sizeof d);
    d.a = a;
    editing = p;
    d.dlg = gtk_dialog_new_with_buttons(is_new ? _("Planificar noche de observación") : _("Editar el plan"),
                                        GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                        GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d.dlg), GTK_RESPONSE_OK);
    GtkWidget *cols = gtk_hbox_new(FALSE, 10);
    gtk_container_set_border_width(GTK_CONTAINER(cols), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d.dlg)->vbox), cols, TRUE, TRUE, 0);
    GtkWidget *left = gtk_vbox_new(FALSE, 8), *right = gtk_vbox_new(FALSE, 8);
    gtk_box_pack_start(GTK_BOX(cols), left, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), right, TRUE, TRUE, 0);

    /* la noche */
    GtkWidget *f = gtk_frame_new(_("La noche"));
    GtkWidget *t = gtk_table_new(6, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    gtk_container_add(GTK_CONTAINER(f), t);
    gtk_box_pack_start(GTK_BOX(left), f, FALSE, FALSE, 0);
    int r = 0;
    d.name = row(t, r++, _("Nombre:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(d.name), p->name);
    d.organizer = row(t, r++, _("Organiza:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(d.organizer), p->organizer[0] ? p->organizer : a->st.profile.observer);
    d.date = row(t, r++, _("Fecha (de la tarde):"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(d.date), p->date);
    gtk_widget_set_tooltip_text(d.date, _("2026-12-24: la noche que empieza esa tarde"));
    GtkWidget *hb = gtk_hbox_new(FALSE, 4);
    d.start = gtk_entry_new();
    d.end = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(d.start), 6);
    gtk_entry_set_width_chars(GTK_ENTRY(d.end), 6);
    gtk_entry_set_text(GTK_ENTRY(d.start), p->start);
    gtk_entry_set_text(GTK_ENTRY(d.end), p->end);
    gtk_box_pack_start(GTK_BOX(hb), d.start, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), gtk_label_new(_("a")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), d.end, FALSE, FALSE, 0);
    row(t, r++, _("Horario (hora local):"), hb);

    /* el lugar */
    f = gtk_frame_new(_("El lugar"));
    t = gtk_table_new(6, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    gtk_container_add(GTK_CONTAINER(f), t);
    gtk_box_pack_start(GTK_BOX(left), f, FALSE, FALSE, 0);
    r = 0;
    d.site_combo = row(t, r++, _("Sitio guardado:"), gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(d.site_combo), _("(a mano)"));
    const SasProfile *pr = &a->st.profile;
    for (int i = 0; i < pr->nsites; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(d.site_combo), pr->sites[i].name);
    d.place = row(t, r++, _("Nombre del lugar:"), gtk_entry_new());
    d.lat = row(t, r++, _("Latitud (°, sur negativa):"), gtk_entry_new());
    d.lon = row(t, r++, _("Longitud (°, oeste negativa):"), gtk_entry_new());
    d.height = row(t, r++, _("Altura (m):"), gtk_entry_new());
    d.tz = row(t, r++, _("Huso horario:"), gtk_entry_new());
    gtk_widget_set_tooltip_text(d.tz, _("Como en la base de husos horarios: America/Montevideo, Europe/Madrid…"));
    if (is_new) {
        /* el sitio en uso */
        gtk_entry_set_text(GTK_ENTRY(d.place), a->st.site.name);
        set_num(d.lat, "%.5f", a->st.site.lat);
        set_num(d.lon, "%.5f", a->st.site.lon);
        set_num(d.height, "%.0f", a->st.site.height);
        char z[64];
        system_zone(z, sizeof z);
        gtk_entry_set_text(GTK_ENTRY(d.tz), z);
        gtk_combo_box_set_active(GTK_COMBO_BOX(d.site_combo), pr->current >= 0 ? pr->current + 1 : 0);
    } else {
        gtk_entry_set_text(GTK_ENTRY(d.place), p->place);
        set_num(d.lat, "%.5f", p->lat);
        set_num(d.lon, "%.5f", p->lon);
        set_num(d.height, "%.0f", p->height);
        gtk_entry_set_text(GTK_ENTRY(d.tz), p->tz);
        gtk_combo_box_set_active(GTK_COMBO_BOX(d.site_combo), 0);
    }
    g_signal_connect(d.site_combo, "changed", G_CALLBACK(on_site_pick), &d);

    /* el equipo */
    f = gtk_frame_new(_("El equipo"));
    GtkWidget *eb = gtk_vbox_new(FALSE, 4);
    gtk_container_set_border_width(GTK_CONTAINER(eb), 4);
    gtk_container_add(GTK_CONTAINER(f), eb);
    gtk_box_pack_start(GTK_BOX(right), f, TRUE, TRUE, 0);
    hb = gtk_hbox_new(FALSE, 4);
    gtk_box_pack_start(GTK_BOX(hb), gtk_label_new(_("Instrumento:")), FALSE, FALSE, 0);
    d.instrument = gtk_combo_box_new_text();
    gtk_box_pack_start(GTK_BOX(hb), d.instrument, TRUE, TRUE, 0);
    GtkWidget *gb = gtk_button_new_with_label(_("Equipo…"));
    gtk_widget_set_tooltip_text(gb, _("Agregar o cambiar telescopios, binoculares, oculares y Barlows"));
    g_signal_connect(gb, "clicked", G_CALLBACK(on_gear), &d);
    gtk_box_pack_start(GTK_BOX(hb), gb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(eb), hb, FALSE, FALSE, 0);
    d.acc = gtk_list_store_new(G_N, G_TYPE_BOOLEAN, G_TYPE_STRING, G_TYPE_INT);
    d.acc_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(d.acc));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(d.acc_view), FALSE);
    GtkCellRenderer *tr = gtk_cell_renderer_toggle_new();
    g_signal_connect(tr, "toggled", G_CALLBACK(on_acc_toggled), &d);
    gtk_tree_view_append_column(GTK_TREE_VIEW(d.acc_view), gtk_tree_view_column_new_with_attributes("", tr, "active", G_ON, NULL));
    gtk_tree_view_append_column(GTK_TREE_VIEW(d.acc_view),
                                gtk_tree_view_column_new_with_attributes("", gtk_cell_renderer_text_new(), "text", G_TEXT, NULL));
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sc, 320, 90);
    gtk_container_add(GTK_CONTAINER(sc), d.acc_view);
    GtkWidget *al = gtk_label_new(_("Oculares y Barlows para esta noche:"));
    gtk_misc_set_alignment(GTK_MISC(al), 0, 0.5);
    gtk_box_pack_start(GTK_BOX(eb), al, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(eb), sc, TRUE, TRUE, 0);
    fill_gear(&d, is_new ? NULL : p);

    /* el cielo */
    f = gtk_frame_new(_("El cielo"));
    t = gtk_table_new(3, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    gtk_container_add(GTK_CONTAINER(f), t);
    gtk_box_pack_start(GTK_BOX(right), f, FALSE, FALSE, 0);
    r = 0;
    d.sky = row(t, r++, _("Cielo:"), gtk_combo_box_new_text());
    for (int i = 0; i < 3; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(d.sky), _(plan_sky_name(i)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(d.sky), p->sky);
    d.bortle = row(t, r++, _("Clase de Bortle (0: no sé):"), gtk_spin_button_new_with_range(0, 9, 1));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d.bortle), p->bortle);
    d.seeing = row(t, r++, _("Seeing esperado (″, 0: no sé):"), gtk_spin_button_new_with_range(0, 6, 0.1));
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(d.seeing), 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d.seeing), isnan(p->seeing) ? 0 : p->seeing);

    /* qué mirar */
    f = gtk_frame_new(_("Qué mirar"));
    GtkWidget *tb = gtk_table_new(4, 2, TRUE);
    gtk_container_set_border_width(GTK_CONTAINER(tb), 4);
    gtk_container_add(GTK_CONTAINER(f), tb);
    gtk_box_pack_start(GTK_BOX(left), f, FALSE, FALSE, 0);
    for (int i = 0; i < 7; i++) {
        d.topics[i] = gtk_check_button_new_with_label(_(TOPIC_NAME[i]));
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(d.topics[i]), (p->topics >> i) & 1);
        gtk_table_attach_defaults(GTK_TABLE(tb), d.topics[i], i % 2, i % 2 + 1, i / 2, i / 2 + 1);
    }
    d.solar = gtk_check_button_new_with_label(_("El Sol de día (con filtro)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(d.solar), p->solar);
    gtk_table_attach_defaults(GTK_TABLE(tb), d.solar, 1, 2, 3, 4);

    /* notas */
    f = gtk_frame_new(_("Notas"));
    d.notes = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(d.notes), GTK_WRAP_WORD);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(d.notes)), p->notes, -1);
    sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sc, -1, 60);
    gtk_container_add(GTK_CONTAINER(sc), d.notes);
    gtk_container_add(GTK_CONTAINER(f), sc);
    gtk_box_pack_start(GTK_BOX(right), f, TRUE, TRUE, 0);

    gtk_widget_show_all(d.dlg);
    int ok = 0;
    while (gtk_dialog_run(GTK_DIALOG(d.dlg)) == GTK_RESPONSE_OK) {
        double lat, lon, h, jd;
        const char *date = gtk_entry_get_text(GTK_ENTRY(d.date));
        if (strlen(date) != 10 || !sas_parse_iso(date, &jd)) {
            ep_message(a, GTK_MESSAGE_WARNING, _("La fecha va como 2026-12-24."));
            continue;
        }
        if (!valid_hm(gtk_entry_get_text(GTK_ENTRY(d.start))) || !valid_hm(gtk_entry_get_text(GTK_ENTRY(d.end)))) {
            ep_message(a, GTK_MESSAGE_WARNING, _("El horario va como 21:00 a 02:00."));
            continue;
        }
        if (!get_num(d.lat, -90, 90, &lat) || !get_num(d.lon, -180, 360, &lon) || !get_num(d.height, -500, 9000, &h)) {
            ep_message(a, GTK_MESSAGE_WARNING, _("Revisá la latitud (−90 a 90), la longitud (−180 a 180) y la altura."));
            continue;
        }
        const char *tz = gtk_entry_get_text(GTK_ENTRY(d.tz));
        if (tz[0] && (strchr(tz, ' ') || strlen(tz) >= sizeof p->tz)) {
            ep_message(a, GTK_MESSAGE_WARNING, _("El huso horario va como America/Montevideo (o vacío: el del sistema)."));
            continue;
        }
        snprintf(p->name, sizeof p->name, "%s", gtk_entry_get_text(GTK_ENTRY(d.name)));
        snprintf(p->organizer, sizeof p->organizer, "%s", gtk_entry_get_text(GTK_ENTRY(d.organizer)));
        snprintf(p->date, sizeof p->date, "%s", date);
        unsigned hh, mm;
        sscanf(gtk_entry_get_text(GTK_ENTRY(d.start)), "%u:%u", &hh, &mm);
        snprintf(p->start, sizeof p->start, "%02u:%02u", hh % 24, mm % 60);
        sscanf(gtk_entry_get_text(GTK_ENTRY(d.end)), "%u:%u", &hh, &mm);
        snprintf(p->end, sizeof p->end, "%02u:%02u", hh % 24, mm % 60);
        snprintf(p->place, sizeof p->place, "%s", gtk_entry_get_text(GTK_ENTRY(d.place)));
        p->lat = lat;
        p->lon = lon > 180 ? lon - 360 : lon;
        p->height = h;
        snprintf(p->tz, sizeof p->tz, "%s", tz);
        /* el equipo elegido: el instrumento y los accesorios marcados, copiados del perfil */
        const SasProfile *prof = &a->st.profile;
        int k = gtk_combo_box_get_active(GTK_COMBO_BOX(d.instrument));
        SasGear keep;
        int has_keep = 0;
        if (k >= 0 && k < d.ninst && d.inst_index[k] == -2 && plan_instrument(p)) { keep = *plan_instrument(p); has_keep = 1; }
        SasGear *g = calloc((size_t)prof->ngear + 2, sizeof *g);
        int ng = 0;
        if (has_keep) g[ng++] = keep;
        else if (k >= 0 && k < d.ninst && d.inst_index[k] >= 0) g[ng++] = prof->gear[d.inst_index[k]];
        GtkTreeIter it;
        gboolean more = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(d.acc), &it);
        while (more) {
            gboolean on;
            int idx;
            gtk_tree_model_get(GTK_TREE_MODEL(d.acc), &it, G_ON, &on, G_INDEX, &idx, -1);
            if (on && idx >= 0 && idx < prof->ngear) g[ng++] = prof->gear[idx];
            more = gtk_tree_model_iter_next(GTK_TREE_MODEL(d.acc), &it);
        }
        free(p->gear);
        p->gear = g;
        p->ngear = ng;
        p->sky = gtk_combo_box_get_active(GTK_COMBO_BOX(d.sky));
        p->bortle = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d.bortle));
        double se = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d.seeing));
        p->seeing = se > 0 ? se : NAN;
        p->topics = 0;
        for (int i = 0; i < 7; i++)
            if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(d.topics[i]))) p->topics |= 1u << i;
        p->solar = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(d.solar));
        GtkTextIter s0, s1;
        GtkTextBuffer *tbf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(d.notes));
        gtk_text_buffer_get_bounds(tbf, &s0, &s1);
        char *notes = gtk_text_buffer_get_text(tbf, &s0, &s1, FALSE);
        snprintf(p->notes, sizeof p->notes, "%s", notes);
        g_free(notes);
        if (!p->name[0]) snprintf(p->name, sizeof p->name, _("Noche del %s"), p->date);
        ok = 1;
        break;
    }
    gtk_widget_destroy(d.dlg);
    editing = NULL;
    return ok;
}
