# Ephemerides — diseño

Lo común a la familia de escritorio (C + GTK2, ventana tipo Sylpheed, visión nocturna, barra de 20 px, módulos
comunes, idiomas, forma de trabajo) está en el documento de la familia; acá va lo propio de Ephemerides.

## Qué es

Planificar la noche y sus eventos: objetos y horarios para el sitio del observador, la Luna y los crepúsculos, eclipses
de Sol y de Luna, y ocultaciones. Junta Star Planner (`starplanner-android`) y Ephem Calc (`ephemcalc-android`).

**No va acá:** la bitácora (app aparte, en espera), las integraciones numéricas (Mechanica) y el registro de campo de
dobles, variables y novas (en espera).

## Decidido (2-dic-2026)

- **Medallón**: el Sol y la Luna sobre el arco del día, un reloj de arena al centro y el horizonte abajo, en el aro de
  astrolabio dorado (#d9b054 sobre #0b1220). `tools/medallion.py` lo dibuja.
- **Lema**: «The night ahead, computed».
- **La noche como lista con detalle** (GTK2 clásico): arriba la franja de las horas dibujada, debajo la lista de
  eventos en orden horario; al elegir uno, su detalle abajo y la marca en la franja.
- **Cronometraje de ocultaciones**: por ahora solo predicción; el cronometraje queda en el teléfono (Ephem Calc) y en la
  bitácora futura. Se puede retomar en la 0.5 sin cambiar la arquitectura.

## Arquitectura

- `core/` sin GTK:
  - `sastime`: fechas julianas, ISO, TT − UTC, hora local. Viene de Heliographia (`hg_jd`…) con el prefijo de la
    familia, para que las otras apps puedan pasar a usarlo.
  - `elp`, `vsop`, `precise`: el motor de Ephem Calc (ELP/MPP02, VSOP87A, reducciones).
  - `ephem`: el `Ephem.kt` de las dos apps (eran iguales) sobre ese motor: posiciones topocéntricas, fase, libración,
    planetas, Júpiter, Saturno, salidas y puestas, la noche.
  - `night`: la noche armada (eventos, franja, mejor hora de cada planeta). Los planetas se interpolan con tres nodos
    en la noche (fracciones de segundo de arco) para que una noche entera se calcule en ~0.15 s.
- `src/`: la ventana, la línea de comandos (`--night`), preferencias, textos de la noche.
- Una sola versión de cada cálculo: donde Star Planner y Ephem Calc tenían dos (`Eclipses.kt`, `EclipseDraw.kt`,
  `Phenomena.kt`), se porta la de Ephem Calc.

## Ventana

- Izquierda, «Noches»: fichas de las próximas tres semanas, con la miniatura (cielo por el crepúsculo, curva de la
  Luna, fase). Más adelante, las noches planificadas, agrupadas por mes o por lugar, y la pestaña «Eventos» (eclipses
  y ocultaciones).
- Centro: la franja de las horas y la lista de eventos.
- Derecha: la noche (fecha, anterior, siguiente, esta noche), el sitio, la Luna y los planetas.
- Abajo: el evento elegido o lo que hay bajo el puntero, y la barra de estado.

## Datos

- **Perfil compartido** (decidido el 2-dic-2026): `~/.config/sculptor-astro-soft/profile.json`, con el formato del
  `sculptor_profile.json` de Android (`format: sculptor-profile`, versión 1: observador y equipo) más `sites` (nombre,
  lat, lon, height, tz opcional) y `site`, el sitio en uso. Lo maneja `core/profile.{c,h}`, sin GLib, pensado como
  módulo común de la familia: cada app lo lee al iniciar y lo guarda entero, conservando las claves que no conoce. El
  sitio que había en `desktop.ini` se pasa al perfil la primera vez.
- **Catálogos** (decidido el 2-dic-2026): los chicos vienen con el programa en `DATADIR` (ELP, VSOP, OpenNGC, HYG
  hasta 4.5, dobles, formaciones lunares de la IAU, lluvias de la IMO, elementos besselianos: menos de 1 MB en total);
  los mapas de detalle de Natural Earth para los eclipses (~4.5 MB) se bajan con `curl` la primera vez que hacen falta,
  a `~/.local/share/ephemerides/`.

## Hoja de ruta

- **0.1**: motor unificado con sus pruebas (hecho); sitio; la noche con crepúsculos, Luna, franja, planetas, Júpiter y
  Saturno (hecho); cielo profundo con visibilidad estricta para 80 mm (fácil, moderado, difícil), dobles y meteoros;
  fichas de noches planificadas; `--night` (hecho).
- **0.2**: eclipses de Sol y de Luna con contactos locales y mapa de la franja; la zona en detalle con Natural Earth.
- **0.3**: ocultaciones por la Luna con el mapa de la zona; catálogo XZ80Q.
- **0.4**: pronóstico (Open-Meteo, 7Timer), los dos PDF y `.starplan` compatible con Android.
- **0.5**: cronometraje, si se decide; perfil de limbo; ocultaciones por asteroides; reportes IOTA.
