/* Ephemerides — escribir JSON (ver jsonout.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "jsonout.h"

#include <math.h>

void jw_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *c = (const unsigned char *)(s ? s : ""); *c; c++) {
        if (*c == '"' || *c == '\\') fprintf(f, "\\%c", *c);
        else if (*c == '\n') fputs("\\n", f);
        else if (*c == '\t') fputs("\\t", f);
        else if (*c == '\r') fputs("\\r", f);
        else if (*c < 0x20) fprintf(f, "\\u%04x", *c);
        else fputc(*c, f);
    }
    fputc('"', f);
}

void jw_num(FILE *f, double v)
{
    if (v == floor(v) && fabs(v) < 1e15) fprintf(f, "%.0f", v);
    else fprintf(f, "%.17g", v);
}

static void key(FILE *f, int *first, const char *k)
{
    fputs(*first ? "" : ", ", f);
    *first = 0;
    jw_str(f, k);
    fputs(": ", f);
}

void jw_field_num(FILE *f, int *first, const char *k, double v)
{
    if (isnan(v)) return;
    key(f, first, k);
    jw_num(f, v);
}

void jw_field_str(FILE *f, int *first, const char *k, const char *v)
{
    key(f, first, k);
    jw_str(f, v);
}
