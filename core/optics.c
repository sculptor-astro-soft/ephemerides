/* Ephemerides — la óptica del equipo. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "optics.h"

double op_dawes(double d) { return 116.0 / d; }
double op_max_useful(double d) { return d * 2.0; }
double op_limiting_mag(double d, double nelm) { return nelm + 5 * log10(d / 7.0) - 0.25; }

static int by_mag(const void *a, const void *b)
{
    double x = ((const OpCombo *)a)->mag, y = ((const OpCombo *)b)->mag;
    return x < y ? -1 : x > y;
}

int op_combos(const SasGear *scope, const SasGear *gear, int ngear, OpCombo *out)
{
    if (!scope || !(scope->focal > 0)) return 0;
    int n = 0;
    for (int i = 0; i < ngear; i++) {
        const SasGear *e = &gear[i];
        if (strcmp(e->kind, "eyepiece") || !(e->focal > 0)) continue;
        for (int j = -1; j < ngear && n < OP_MAX_COMBOS; j++) {
            const SasGear *b = j < 0 ? NULL : &gear[j];
            if (b && (strcmp(b->kind, "barlow") || !(b->factor > 0))) continue;
            OpCombo *c = &out[n++];
            c->eyepiece = e;
            c->barlow = b;
            c->mag = scope->focal * (b ? b->factor : 1.0) / e->focal;
            c->field = e->afov > 0 ? e->afov / c->mag : NAN;
        }
    }
    qsort(out, n, sizeof *out, by_mag);
    return n;
}

void op_combo_label(const OpCombo *c, char *out, int n)
{
    if (c->barlow) snprintf(out, n, "%s + %s", c->eyepiece->name, c->barlow->name);
    else snprintf(out, n, "%s", c->eyepiece->name);
}
