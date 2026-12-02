/* Ephemerides — escribir JSON a mano: cadenas con escapes y números como los escribiría una persona.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_JSONOUT_H
#define EP_JSONOUT_H

#include <stdio.h>

void jw_str(FILE *f, const char *s);
void jw_num(FILE *f, double v);
/* «, "key": valor» (sin la coma si *first), y nada si v es NAN. */
void jw_field_num(FILE *f, int *first, const char *key, double v);
void jw_field_str(FILE *f, int *first, const char *key, const char *v);

#endif
