/* Ephemerides — diálogos: mensajes, preferencias (sitio, hora local, idioma, tema), teclas y acerca de.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "version.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void ep_message(App *a, GtkMessageType t, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(a && a->win ? GTK_WINDOW(a->win) : NULL, GTK_DIALOG_MODAL, t,
                                          GTK_BUTTONS_CLOSE, "%s", s);
    gtk_window_set_title(GTK_WINDOW(d), "Ephemerides");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_free(s);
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

int ep_prefs_dialog(App *a)
{
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Preferencias"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    GtkWidget *box = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(dlg)->vbox), box, TRUE, TRUE, 0);

    GtkWidget *f = gtk_frame_new(_("Sitio del observador"));
    GtkWidget *t = gtk_table_new(6, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 4);
    gtk_container_add(GTK_CONTAINER(f), t);
    gtk_box_pack_start(GTK_BOX(box), f, FALSE, FALSE, 0);
    const EpSite *s = &a->st.site;
    int r = 0;
    GtkWidget *name = row(t, r++, _("Nombre:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(name), s->name);
    GtkWidget *lat = row(t, r++, _("Latitud (°, sur negativa):"), number_entry(s->lat, "%.4f"));
    GtkWidget *lon = row(t, r++, _("Longitud (°, oeste negativa):"), number_entry(s->lon, "%.4f"));
    GtkWidget *alt = row(t, r++, _("Altura (m):"), number_entry(s->height, "%.0f"));
    GtkWidget *autotz = gtk_check_button_new_with_label(_("La hora local del sistema"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(autotz), !isfinite(s->tz_hours));
    row(t, r++, _("Hora local:"), autotz);
    GtkWidget *spin = gtk_spin_button_new_with_range(-12, 14, 0.25);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), 2);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), isfinite(s->tz_hours) ? s->tz_hours : -3);
    gtk_widget_set_sensitive(spin, isfinite(s->tz_hours));
    g_signal_connect(autotz, "toggled", G_CALLBACK(on_auto_tz), spin);
    row(t, r++, _("Diferencia con UTC (h):"), spin);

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
    int changed = 0;
    while (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        EpSite n = *s;
        if (!read_number(lat, -90, 90, &n.lat) || !read_number(lon, -180, 360, &n.lon) ||
            !read_number(alt, -500, 9000, &n.height)) {
            ep_message(a, GTK_MESSAGE_WARNING, _("Revisá la latitud (−90 a 90), la longitud (−180 a 180) y la altura."));
            continue;
        }
        if (n.lon > 180) n.lon -= 360;
        snprintf(n.name, sizeof n.name, "%s", gtk_entry_get_text(GTK_ENTRY(name)));
        if (!n.name[0]) snprintf(n.name, sizeof n.name, "%.3f, %.3f", n.lat, n.lon);
        n.tz_hours = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(autotz)) ? NAN :
                     gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin));
        changed = memcmp(&n, s, sizeof n) != 0 || !a->st.has_site || a->st.south_up !=
                  gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(south));
        a->st.site = n;
        a->st.has_site = 1;
        a->st.south_up = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(south));
        a->st.classic_theme = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(classic));
        a->st.splash = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(splash));
        settings_save(&a->st);
        if (i18n_combo_apply(lang)) i18n_restart_notice(GTK_WINDOW(dlg));
        break;
    }
    gtk_widget_destroy(dlg);
    return changed;
}

void ep_keys_dialog(App *a)
{
    static const char *K[][2] = {
        { "T", N_("esta noche") },
        { N_("← / →"), N_("la noche anterior / siguiente (también RePág / AvPág)") },
        { N_("↑ / ↓"), N_("el evento anterior / siguiente") },
        { "F /", N_("escribir una fecha") },
        { "S", N_("el sitio y la hora local") },
        { N_("clic en la franja"), N_("el evento más cercano a esa hora") },
        { N_("V / F12"), N_("visión nocturna") }, { N_("P / F11"), N_("pantalla completa") },
        { N_("Esc"), N_("salir de la pantalla completa, o soltar el evento") }, { "Ctrl+Q", N_("salir") },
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

void ep_about_dialog(App *a)
{
    ep_message(a, GTK_MESSAGE_INFO,
               _("Ephemerides %s\nThe night ahead, computed\n\n"
               "La noche y sus eventos para el sitio del observador: crepúsculos, la Luna y los planetas; más adelante, "
               "el cielo profundo, las dobles, los meteoros, los eclipses y las ocultaciones.\n\n"
               "Sculptor Astro Soft · software libre, GPL v3 o posterior.\n"
               "La Luna de ELP/MPP02 (Chapront y Francou) y los planetas de VSOP87A (Bretagnon y Francou), con "
               "precesión, nutación, aberración y tiempo de luz. Libración, anillos de Saturno y lunas de Júpiter "
               "según J. Meeus, Astronomical Algorithms.\n"
               "Une Star Planner y Ephem Calc de Android."),
               EP_VERSION);
}
