/* Ephemerides — la noche calculada, en JSON. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "planjson.h"
#include "cardtext.h"
#include "i18n.h"
#include "../core/jsonout.h"

#include <glib/gstdio.h>
#include <math.h>
#include <string.h>

static const char *const CATEGORY[CAT_N] = { "moon", "planet", "sun", "open", "globular", "nebula", "galaxy", "double", "comet", "meteor", "event" };
static const char *const BODY[] = { "sun", "moon", "mercury", "venus", "mars", "jupiter", "saturn", "uranus", "neptune" };

static void put_ms(FILE *f, const char *key, double jd) { fprintf(f, ", \"%s\": %.0f", key, floor((jd - 2440587.5) * 86400000.0 + 0.5)); }

static void put_str(FILE *f, const char *key, const char *v)
{
    fprintf(f, ", \"%s\": ", key);
    jw_str(f, v);
}

/* El id, igual en cualquier idioma, y el nombre corto: "M 42" y no "M 42 Great Orion Nebula". */
static void ids(const PlReport *r, const PlObject *o, char *id, size_t ni, char *shrt, size_t ns)
{
    const PlCard *c = &r->card[o->card];
    char lab[32];
    shrt[0] = 0;
    switch (o->cat) {
    case CAT_OPEN: case CAT_GLOBULAR: case CAT_NEBULA: case CAT_GALAXY:
        cat_dso_label(r->dso[c->index].item[o->item].o, lab, sizeof lab);
        snprintf(id, ni, "%s", lab);
        snprintf(shrt, ns, "%s", lab);
        return;
    case CAT_DOUBLE: snprintf(id, ni, "%s", r->doubles.item[o->item].d->name); snprintf(shrt, ns, "%s", id); return;
    case CAT_COMET: snprintf(id, ni, "%s", r->comets.item[o->item].s.c->name); snprintf(shrt, ns, "%s", id); return;
    case CAT_MOON: snprintf(id, ni, "moon"); snprintf(shrt, ns, "%s", _(ep_body_name(EP_MOON))); return;
    case CAT_SUN: snprintf(id, ni, "sun"); snprintf(shrt, ns, "%s", _(ep_body_name(EP_SUN))); return;
    case CAT_METEOR: snprintf(id, ni, "meteor:%s", r->showers[c->index].shower->code); break;
    default:
        if (c->kind == CARD_PLANET && o->item < 0) {
            snprintf(id, ni, "%s", BODY[r->planet[c->index].body]);
            snprintf(shrt, ns, "%s", _(ep_body_name(r->planet[c->index].body)));
            return;
        }
        /* un fenómeno: qué es y a qué hora, para que dos planes de la misma noche le den el mismo id */
        if (c->kind == CARD_PLANET && o->item < PL_GRS)
            snprintf(id, ni, "event:jupiter:%d:%d:%.0f", (int)r->planet[c->index].jev[o->item].moon, (int)r->planet[c->index].jev[o->item].kind, floor(o->best * 24));
        else snprintf(id, ni, "event:%d:%.0f", (int)c->kind, floor(o->best * 24));
        if (c->kind == CARD_PLANET) snprintf(shrt, ns, "%s", _(ep_body_name(r->planet[c->index].body)));
    }
}

int planjson_write(const EpPlan *p, const PlReport *r, const char *path)
{
    int out = !strcmp(path, "-");
    char *tmp = out ? NULL : g_strdup_printf("%s.tmp", path);
    FILE *f = out ? stdout : g_fopen(tmp, "wb");
    if (!f) { g_free(tmp); return 0; }
    fputs("{\"format\": \"sculptor-night-plan\", \"version\": 1", f);
    put_str(f, "id", p->id);
    put_str(f, "name", p->name);
    put_str(f, "date", p->date);
    put_str(f, "place", p->place);
    int first = 0;
    jw_field_num(f, &first, "lat", p->lat);
    jw_field_num(f, &first, "lon", p->lon);
    jw_field_num(f, &first, "elev", p->height);
    put_str(f, "tz", p->tz);
    put_str(f, "organizer", p->organizer);
    put_ms(f, "from", r->from);
    put_ms(f, "to", r->to);
    fputs(",\n \"instruments\": [", f);
    for (int j = 0; j < r->ninst; j++) {
        char n[160];
        const PlInst *in = &r->inst[j];
        card_inst_name(r, j, n, sizeof n);
        fprintf(f, "%s{\"kind\": \"%s\"", j ? ", " : "", in->kind == INST_EYE ? "eye" : in->kind == INST_BINOCULARS ? "binoculars" : "telescope");
        put_str(f, "name", in->g ? in->g->name : "");
        put_str(f, "label", n);
        fputc('}', f);
    }
    fputs("],\n \"objects\": [", f);
    for (int i = 0; i < r->nobj; i++) {
        const PlObject *o = &r->obj[i];
        char id[160], shrt[160], name[256], sub[256];
        ids(r, o, id, sizeof id, shrt, sizeof shrt);
        card_obj_name(r, o, name, sizeof name);
        card_obj_sub(r, o, sub, sizeof sub);
        fprintf(f, "%s\n  {\"id\": ", i ? "," : "");
        jw_str(f, id);
        fprintf(f, ", \"category\": \"%s\"", CATEGORY[o->cat]);
        put_str(f, "object", shrt);
        put_str(f, "name", name);
        put_str(f, "detail", sub);
        put_ms(f, "from", o->from);
        put_ms(f, "to", o->to);
        put_ms(f, "best", o->best);
        fprintf(f, ", \"difficulty\": %d, \"instruments\": [", o->difficulty);
        for (int j = 0, k = 0; j < r->ninst; j++) if (o->mask >> j & 1) fprintf(f, "%s%d", k++ ? ", " : "", j);
        fputs("]}", f);
    }
    fputs("\n]}\n", f);
    int ok = !ferror(f);
    if (out) return fflush(f) == 0 && ok;
    ok = fclose(f) == 0 && ok;
    if (ok) {
#ifdef G_OS_WIN32
        g_remove(path);
#endif
        ok = g_rename(tmp, path) == 0;
    }
    if (!ok) g_remove(tmp);
    g_free(tmp);
    return ok;
}
