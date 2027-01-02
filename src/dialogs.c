/* Ephemerides — diálogos: mensajes, preferencias (sitio, hora local, idioma, tema), teclas y acerca de.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "about.h"
#include "app.h"
#include "../core/sastime.h"
#include "mapview.h"
#include "i18n.h"
#include "version.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void ep_message(App *a, GtkMessageType t, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(a && a->win ? GTK_WINDOW(a->win) : NULL, GTK_DIALOG_MODAL, t,
                                          GTK_BUTTONS_CLOSE, "%s", s);
    gtk_window_set_title(GTK_WINDOW(d), "Sculptor Ephemerides");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_free(s);
}

int ep_confirm(App *a, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(a && a->win ? GTK_WINDOW(a->win) : NULL, GTK_DIALOG_MODAL,
                                          GTK_MESSAGE_QUESTION, GTK_BUTTONS_OK_CANCEL, "%s", s);
    gtk_window_set_title(GTK_WINDOW(d), "Sculptor Ephemerides");
    int r = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
    gtk_widget_destroy(d);
    g_free(s);
    return r;
}

static GtkWidget *row(GtkWidget *table, int r, const char *label, GtkWidget *w)
{
    GtkWidget *l = gtk_label_new(label);
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    gtk_table_attach(GTK_TABLE(table), l, 0, 1, r, r + 1, GTK_FILL, GTK_FILL, 4, 3);
    gtk_table_attach(GTK_TABLE(table), w, 1, 2, r, r + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 3);
    return w;
}

static GtkWidget *number_entry(double v, const char *fmt)
{
    GtkWidget *e = gtk_entry_new();
    char b[32];
    snprintf(b, sizeof b, fmt, v);
    gtk_entry_set_text(GTK_ENTRY(e), b);
    gtk_entry_set_width_chars(GTK_ENTRY(e), 12);
    return e;
}

/* Un número del campo; acepta coma decimal. */
static int read_number(GtkWidget *e, double lo, double hi, double *out)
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

static void on_auto_tz(GtkToggleButton *b, GtkWidget *spin)
{
    gtk_widget_set_sensitive(spin, !gtk_toggle_button_get_active(b));
}

/* Los campos del sitio, para llenarlos desde la lista de sitios guardados. */
typedef struct {
    App *a;
    GtkWidget *combo, *name, *lat, *lon, *alt, *autotz, *spin, *remove;
    char   tz_name[48];     /* el huso con nombre del sitio («America/Montevideo»), mientras no se cambie la hora */
    double tz_shown;        /* la diferencia con UTC de hoy que se muestra para ese huso */
} SiteForm;

static void set_number(GtkWidget *e, const char *fmt, double v)
{
    char b[32];
    snprintf(b, sizeof b, fmt, v);
    gtk_entry_set_text(GTK_ENTRY(e), b);
}

static void fill_site(SiteForm *f, const EpSite *s)
{
    gtk_entry_set_text(GTK_ENTRY(f->name), s->name);
    set_number(f->lat, "%.4f", s->lat);
    set_number(f->lon, "%.4f", s->lon);
    set_number(f->alt, "%.0f", s->height);
    snprintf(f->tz_name, sizeof f->tz_name, "%s", s->tz_name);
    double tz = s->tz_name[0] ? ep_site_offset(s, sas_jd_now()) : s->tz_hours;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(f->autotz), !isfinite(tz));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(f->spin), isfinite(tz) ? tz : -3);
    f->tz_shown = gtk_spin_button_get_value(GTK_SPIN_BUTTON(f->spin));
    gtk_widget_set_sensitive(f->spin, isfinite(tz));
    gtk_widget_set_tooltip_text(f->spin, s->tz_name[0] ? s->tz_name : NULL);
}

static void fill_combo(SiteForm *f)
{
    const SasProfile *p = &f->a->st.profile;
    GtkListStore *m = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(f->combo)));
    gtk_list_store_clear(m);
    for (int i = 0; i < p->nsites; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(f->combo), p->sites[i].name);
    gtk_combo_box_set_active(GTK_COMBO_BOX(f->combo), p->current);
    gtk_widget_set_sensitive(f->combo, p->nsites > 0);
    gtk_widget_set_sensitive(f->remove, p->nsites > 0);
}

static void on_site_pick(GtkComboBox *c, SiteForm *f)
{
    int i = gtk_combo_box_get_active(c);
    const SasProfile *p = &f->a->st.profile;
    if (i < 0 || i >= p->nsites) return;
    const SasSite *e = &p->sites[i];
    EpSite s;
    memset(&s, 0, sizeof s);
    snprintf(s.name, sizeof s.name, "%s", e->name);
    s.lat = e->lat;
    s.lon = e->lon;
    s.height = e->height;
    s.tz_hours = e->tz_hours;
    snprintf(s.tz_name, sizeof s.tz_name, "%s", e->tz);
    fill_site(f, &s);
}

static void on_site_remove(GtkButton *b, SiteForm *f)
{
    (void)b;
    int i = gtk_combo_box_get_active(GTK_COMBO_BOX(f->combo));
    if (i < 0) return;
    sas_profile_remove_site(&f->a->st.profile, i);
    fill_combo(f);
}

int ep_prefs_dialog(App *a)
{
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Preferencias"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    GtkWidget *box = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(dlg)->vbox), box, TRUE, TRUE, 0);
    /* se edita una copia: con Cancelar, los sitios quitados vuelven */
    SasProfile saved = a->st.profile;
    size_t bytes = sizeof(SasSite) * (size_t)(a->st.profile.nsites ? a->st.profile.nsites : 1);
    saved.sites = malloc(bytes);
    if (saved.sites && a->st.profile.sites) memcpy(saved.sites, a->st.profile.sites, sizeof(SasSite) * (size_t)a->st.profile.nsites);
    int saved_n = a->st.profile.nsites, saved_cur = a->st.profile.current;

    GtkWidget *f = gtk_frame_new(_("Observador y sitio de siempre (compartidos con las otras apps de la familia)"));
    GtkWidget *t = gtk_table_new(8, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    GtkWidget *fh = gtk_hbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(fh), t, FALSE, FALSE, 0);
    MapView *map = mapview_new();
    gtk_widget_set_size_request(mapview_widget(map), 420, 280);
    gtk_box_pack_start(GTK_BOX(fh), mapview_widget(map), TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(fh), 4);
    gtk_container_add(GTK_CONTAINER(f), fh);
    gtk_box_pack_start(GTK_BOX(box), f, FALSE, FALSE, 0);
    SiteForm sf = { a, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "", 0 };
    int r = 0;
    GtkWidget *observer = row(t, r++, _("Observador:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(observer), a->st.profile.observer);
    GtkWidget *sh = gtk_hbox_new(FALSE, 4);
    sf.combo = gtk_combo_box_new_text();
    sf.remove = gtk_button_new_with_label(_("Quitar"));
    gtk_widget_set_tooltip_text(sf.remove, _("Quita el sitio elegido de la lista"));
    gtk_box_pack_start(GTK_BOX(sh), sf.combo, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(sh), sf.remove, FALSE, FALSE, 0);
    row(t, r++, _("Sitios guardados:"), sh);
    sf.name = row(t, r++, _("Nombre:"), gtk_entry_new());
    gtk_widget_set_tooltip_text(sf.name, _("Con otro nombre se guarda como un sitio nuevo"));
    sf.lat = row(t, r++, _("Latitud (°, sur negativa):"), number_entry(0, "%.4f"));
    sf.lon = row(t, r++, _("Longitud (°, oeste negativa):"), number_entry(0, "%.4f"));
    sf.alt = row(t, r++, _("Altura (m):"), number_entry(0, "%.0f"));
    sf.autotz = gtk_check_button_new_with_label(_("La hora local del sistema"));
    row(t, r++, _("Hora local:"), sf.autotz);
    sf.spin = gtk_spin_button_new_with_range(-12, 14, 0.25);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(sf.spin), 2);
    g_signal_connect(sf.autotz, "toggled", G_CALLBACK(on_auto_tz), sf.spin);
    row(t, r++, _("Diferencia con UTC (h):"), sf.spin);
    fill_site(&sf, &a->st.site);
    fill_combo(&sf);
    mapview_bind_entries(map, sf.lat, sf.lon, sf.name);
    if (a->st.has_site) {
        mapview_show(map, a->st.site.lat, a->st.site.lon, 12);
        mapview_set_pin(map, a->st.site.lat, a->st.site.lon);
    } else {
        /* todavía sin ubicación: nada de proponer una, se elige */
        gtk_entry_set_text(GTK_ENTRY(sf.name), "");
        gtk_entry_set_text(GTK_ENTRY(sf.lat), "");
        gtk_entry_set_text(GTK_ENTRY(sf.lon), "");
        gtk_entry_set_text(GTK_ENTRY(sf.alt), "0");
        mapview_show(map, -20, -60, 120);
    }
    g_signal_connect(sf.combo, "changed", G_CALLBACK(on_site_pick), &sf);
    g_signal_connect(sf.remove, "clicked", G_CALLBACK(on_site_remove), &sf);

    f = gtk_frame_new(_("Programa"));
    t = gtk_table_new(4, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    gtk_container_add(GTK_CONTAINER(f), t);
    gtk_box_pack_start(GTK_BOX(box), f, FALSE, FALSE, 0);
    r = 0;
    GtkWidget *lang = row(t, r++, _("Idioma:"), i18n_combo_new());
    GtkWidget *south = gtk_check_button_new_with_label(_("Sur arriba (hemisferio sur)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(south), a->st.south_up);
    row(t, r++, "", south);
    GtkWidget *classic = gtk_check_button_new_with_label(_("Tema «Clásico Unix» (Motif / NeXT)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(classic), a->st.classic_theme);
    row(t, r++, "", classic);
    GtkWidget *splash = gtk_check_button_new_with_label(_("Mostrar la presentación al iniciar"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(splash), a->st.splash);
    row(t, r++, "", splash);

    gtk_widget_show_all(dlg);
    int changed = 0, done = 0;
    while (!done && gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        EpSite n = a->st.site;
        if (!gtk_entry_get_text(GTK_ENTRY(sf.lat))[0] || !gtk_entry_get_text(GTK_ENTRY(sf.lon))[0]) {
            ep_message(a, GTK_MESSAGE_WARNING, _("Elegí tu ubicación: un clic en el mapa o sus coordenadas."));
            continue;
        }
        if (!read_number(sf.lat, -90, 90, &n.lat) || !read_number(sf.lon, -180, 360, &n.lon) ||
            !read_number(sf.alt, -500, 9000, &n.height)) {
            ep_message(a, GTK_MESSAGE_WARNING, _("Revisá la latitud (−90 a 90), la longitud (−180 a 180) y la altura."));
            continue;
        }
        if (n.lon > 180) n.lon -= 360;
        snprintf(n.name, sizeof n.name, "%s", gtk_entry_get_text(GTK_ENTRY(sf.name)));
        g_strstrip(n.name);
        if (!n.name[0]) snprintf(n.name, sizeof n.name, "%.3f, %.3f", n.lat, n.lon);
        n.tz_hours = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(sf.autotz)) ? NAN :
                     gtk_spin_button_get_value(GTK_SPIN_BUTTON(sf.spin));
        memset(n.tz_name, 0, sizeof n.tz_name);
        /* el huso con nombre sigue si no se tocó la diferencia (así vale también con el horario de verano) */
        if (sf.tz_name[0] && isfinite(n.tz_hours) && n.tz_hours == sf.tz_shown) {
            snprintf(n.tz_name, sizeof n.tz_name, "%s", sf.tz_name);
            n.tz_hours = NAN;
        }
        int south_up = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(south));
        changed = memcmp(&n, &a->st.site, sizeof n) != 0 || !a->st.has_site || a->st.south_up != south_up;
        a->st.site = n;
        a->st.has_site = 1;
        a->st.south_up = south_up;
        a->st.classic_theme = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(classic));
        a->st.splash = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(splash));
        snprintf(a->st.profile.observer, sizeof a->st.profile.observer, "%s", gtk_entry_get_text(GTK_ENTRY(observer)));
        settings_save(&a->st);
        if (!settings_save_profile(&a->st))
            ep_message(a, GTK_MESSAGE_WARNING, _("No se pudo guardar el perfil compartido en %s."), sas_profile_path());
        if (i18n_combo_apply(lang)) i18n_restart_notice(GTK_WINDOW(dlg));
        done = 1;
    }
    if (!done) {
        /* cancelado: los sitios como estaban */
        free(a->st.profile.sites);
        a->st.profile.sites = saved.sites;
        a->st.profile.nsites = saved_n;
        a->st.profile.current = saved_cur;
    } else free(saved.sites);
    gtk_widget_destroy(dlg);
    return changed;
}

void ep_keys_dialog(App *a)
{
    static const char *K[][2] = {
        { "H", N_("Inicio: los eclipses para tu sitio") },
        { "N", N_("planificar una noche de observación") },
        { "E", N_("editar el plan abierto") },
        { N_("Supr"), N_("eliminar el plan abierto") },
        { N_("↑ / ↓"), N_("el evento anterior / siguiente de la noche") },
        { "S", N_("el sitio y la hora local") },
        { "Q", N_("el equipo") },
        { N_("clic en la franja"), N_("el evento más cercano a esa hora") },
        { N_("P / F11"), N_("pantalla completa") },
        { N_("Esc"), N_("salir de la pantalla completa, soltar el evento o volver de un eclipse a Inicio") }, { "Ctrl+Q", N_("salir") },
    };
    GString *s = g_string_new("");
    for (size_t i = 0; i < sizeof K / sizeof *K; i++) {
        char *k = g_markup_escape_text(_(K[i][0]), -1), *v = g_markup_escape_text(_(K[i][1]), -1);
        g_string_append_printf(s, "<tt><b>%-18s</b></tt> %s\n", k, v);
        g_free(k);
        g_free(v);
    }
    g_string_append(s, _("\nLas teclas de una letra no actúan mientras se escribe en un campo."));
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE, NULL);
    gtk_window_set_title(GTK_WINDOW(d), _("Teclas"));
    gtk_message_dialog_set_markup(GTK_MESSAGE_DIALOG(d), s->str);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_string_free(s, TRUE);
}

/* La guía de uso: docs/ayuda/<idioma>.txt, metida en el programa por tools/make_help.sh. */
#include "help_text.h"
void ep_help_dialog(App *a) { help_show(GTK_WINDOW(a->win), HELP_DOCS); }

void ep_about_dialog(App *a)
{
    const AboutText t = { "ephemerides", "Ephemerides", EP_VERSION,
        "Ephemerides, eclipses, occultations and observing-night planning",
        _("Los eclipses de Sol y de Luna para tu sitio, y las noches de observación que planifiques: "
                 "crepúsculos, la Luna y los planetas. Une Star Planner y Ephem Calc de Android.\n"
                 "\n"
                 "La Luna de ELP/MPP02 (Chapront y Francou) y los planetas de VSOP87A (Bretagnon y Francou). "
                 "Libración, anillos de Saturno y lunas de Júpiter según J. Meeus, Astronomical Algorithms. Eclipses "
                 "de Sol con los elementos besselianos de Fred Espenak (NASA GSFC). Mapas de Natural Earth.") };
    about_show(GTK_WINDOW(a->win), &t, NULL, NULL, NULL);
}
