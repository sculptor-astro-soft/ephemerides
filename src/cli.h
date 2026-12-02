/* Ephemerides — línea de comandos sin ventana.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_CLI_H
#define EP_CLI_H

int ep_cli_wants(int argc, char **argv);   /* 1 si hay una acción sin ventana */
int ep_cli_run(int argc, char **argv);

#endif
