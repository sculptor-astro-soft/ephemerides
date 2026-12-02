/* Ephemerides — la óptica del equipo de un plan: límite de Dawes, aumento útil, magnitud límite y los aumentos que
 * dan los oculares con y sin Barlow. El Optics de Star Planner (Model.kt).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_OPTICS_H
#define EP_OPTICS_H

#include "profile.h"

/* Límite de Dawes (″). */
double op_dawes(double aperture_mm);
/* Aumento útil más alto: unas 2 veces la abertura en mm. */
double op_max_useful(double aperture_mm);
/* Magnitud límite estelar de un instrumento bajo un cielo de magnitud límite a ojo nelm (pupila de 7 mm). */
double op_limiting_mag(double aperture_mm, double nelm);

/* Un aumento: un ocular, con una Barlow o sin ella (barlow NULL); field, el campo real (°), NAN si no se sabe. */
typedef struct {
    const SasGear *eyepiece, *barlow;
    double mag, field;
} OpCombo;

#define OP_MAX_COMBOS 64

/* Todos los aumentos del telescopio con los oculares y Barlows de gear (los demás tipos se ignoran), de menor a
 * mayor. Cuántos (a lo sumo OP_MAX_COMBOS); 0 si el telescopio no tiene focal. */
int op_combos(const SasGear *scope, const SasGear *gear, int ngear, OpCombo *out);
/* "Vixen 15mm + Barlow 2×" */
void op_combo_label(const OpCombo *c, char *out, int n);

#endif
