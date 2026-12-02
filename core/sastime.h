/* Fechas y escalas de tiempo de las apps de escritorio de Sculptor Astro Soft.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Día juliano y calendario gregoriano (Meeus, cap. 7), fechas ISO, TT − UTC y la hora local. Las funciones
 * de fecha vienen de Heliographia (core/ephem.c, hg_jd…); acá llevan el prefijo de la familia para que las
 * apps que se sumen al núcleo común usen el mismo archivo.
 *
 * Todo el programa lleva el tiempo como día juliano UTC (double: la décima de milisegundo).
 */
#ifndef SAS_TIME_H
#define SAS_TIME_H

#define SAS_J2000 2451545.0

/* Día juliano de una fecha y hora del calendario gregoriano. */
double sas_jd(int y, int mo, int d, int h, int mi, double s);
void   sas_cal(double jd, int *y, int *mo, int *d, int *h, int *mi, double *s);

/* "2026-12-01T13:45:00", "2026-12-01 13:45", "2026-12-01 13:45:10.5" o "2026-12-01". 1 si se pudo. */
int    sas_parse_iso(const char *s, double *jd);
/* "2026-12-01T13:45:00Z" (sep = 'T') o "2026-12-01 13:45" (sep = ' ', sin segundos ni Z). */
void   sas_fmt_iso(double jd, char *out, int len, char sep);
/* "13:45" o "13:45:07" (secs = 1); redondeado al minuto o al segundo. */
void   sas_fmt_hm(double jd, char *out, int len, int secs);
double sas_jd_now(void);

/* TT − UTC (s): los segundos intercalares desde 1972 + 32.184 s. */
double sas_tt_utc(double jd_utc);
/* Siglos julianos de TT desde J2000.0. */
double sas_centuries_tt(double jd_utc);

/* Diferencia de la hora local con UTC (horas) en ese instante. tz_hours fijo si es finito; si es NAN, la del
 * sistema (TZ y la base de husos horarios, con el horario de verano donde lo haya). */
double sas_utc_offset(double jd_utc, double tz_hours);

#endif
