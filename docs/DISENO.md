# Ephemerides — diseño

Lo común a la familia de escritorio (C + GTK2, ventana tipo Sylpheed, visión nocturna, barra de 20 px, módulos
comunes, idiomas, forma de trabajo) está en el documento de la familia; acá va lo propio de Ephemerides. Excepción:
Ephemerides **no tiene visión nocturna**, porque no es una app para usar en el telescopio (decidido el 2-dic-2026).

## Qué es

Las efemérides en el escritorio, como Ephem Calc de Android (decidido el 2-dic-2026): dado el sitio, lo único que se
calcula de entrada son **los eclipses de Sol y de Luna**; lo demás lo **genera el usuario** con **Nuevo** y queda en la
barra de la izquierda:

- **Planificar noche de observación**: todo Star Planner (las fichas de la Luna, los planetas, el cielo profundo, las
  dobles, los meteoros, las conjunciones y eclipses, el calendario, los cometas y el Sol, y el pronóstico), con el
  lugar, el horario y **el instrumento** (a simple vista, binoculares o telescopio) y los oculares de esa noche. Se
  importa y exporta como `.starplan`.
- **Efemérides de precisión y planetarias** (próximas versiones): ocultaciones por la Luna y por asteroides; fases y
  perihelios; lunas de Júpiter, Gran Mancha Roja y diagramas en S; anillos de Saturno (inclinación y estaciones);
  fases y máximas elongaciones de Venus y Mercurio; Marte (visibilidad, oposiciones, cara visible); la resolución
  simulada según la abertura y el seeing.
- Todo se exporta a PDF para imprimir o tipo infografía, como en Android.

Junta Star Planner (`starplanner-android`) y Ephem Calc (`ephemcalc-android`).

**No va acá:** la bitácora (app aparte, en espera), las integraciones numéricas (Mechanica) y el registro de campo de
dobles, variables y novas (en espera).

## Decidido (2-dic-2026)

- **Medallón**: el Sol y la Luna sobre el arco del día, un reloj de arena al centro y el horizonte abajo, en el aro de
  astrolabio dorado (#d9b054 sobre #0b1220). `tools/medallion.py` lo dibuja.
- **Lema**: «The night ahead, computed».
- **La noche como lista con detalle** (GTK2 clásico): arriba la franja de las horas dibujada, debajo la lista de
  eventos en orden horario; al elegir uno, su detalle abajo y la marca en la franja.
- **Inicio con los eclipses, no con las noches** (como Ephem Calc): ya no hay fichas automáticas de las próximas
  semanas a la izquierda; ahí van los planes y lo que el usuario genere.
- **«Visible cerca de tu ubicación»**: para un eclipse de Sol que no se ve desde el sitio se busca la mayor magnitud
  visible (con el Sol arriba) en anillos de 250 a 3000 km y 24 rumbos; desde 0.01 se informa a cuántos km y hacia
  dónde.
- **La ubicación se elige, no se supone** (decidido el 3-dic-2026): sin ubicación, Inicio no calcula eclipses y la
  pide (un clic en la ficha abre Sitio, con el mapa); cada plan nuevo empieza sin lugar y no se acepta sin uno (un sitio
  guardado, un clic en el mapa o las coordenadas). El sitio de siempre es sólo el círculo de referencia del mapa.
- **Un mapa con zoom** (`src/mapview.{c,h}`, 3-dic-2026), el mismo para elegir un lugar (Sitio, el plan) y para los
  eclipses de Sol: equirrectangular con la escala del paralelo central; Natural Earth 1:110m de lejos y, desde 7 px por
  grado, costas, límites, lagos y pueblos de 1:10m (la tierra se rellena con esa misma costa, cerrada en polígonos por
  `tools/land_rings.py`); rueda o + y − (alrededor del puntero), arrastrar para mover, un clic
  pone el pin. Enlazado a un formulario, el clic llena latitud, longitud y el nombre (el pueblo más cercano a menos de
  25 km, «cerca de …» desde 3 km).
- **El eclipse de Sol en el mapa**: la magnitud visible en bandas de 0,1 calculada para lo que se ve (celdas de 8 px), la
  franja de la umbra, la línea central con un punto cada 10 minutos y la hora UT, y a la hora de un deslizador (con ▶)
  la penumbra punteada y la umbra llena; un pin recalcula los contactos (en UT) y la vista simulada, que sigue al
  deslizador. Núcleo: `solecl_view` (lo que se ve a una hora) y `solecl_outline` (los bordes de la sombra).
- **La agenda en columnas finas** (3-dic-2026): los bloques que comparten horario van en carriles de 24 px con el nombre
  vertical; el elegido se abre a 132 px con el nombre horizontal.
- **Varios instrumentos por noche** (decidido el 2-dic-2026): el plan lleva todo el equipo marcado; a simple vista
  siempre cuenta. Cada objeto dice con qué se ve: el instrumento principal (el telescopio mayor) sigue el criterio
  de Star Planner, y los demás el suyo (a simple vista y con binoculares, margen menor, pero lo chico no se
  reconoce). El horario va en horas enteras, por omisión de 19 a 05 h.
- **Instrumentos**: en el perfil compartido, con los tipos de Android (telescope, binocular, eyepiece, barlow…; en el
  programa y en los planes, `binoculars`). Cada plan elige un instrumento (ninguno: a simple vista) y
  los oculares y Barlows de esa noche, por id, como Star Planner.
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
    en la noche (fracciones de segundo de arco) para que una noche entera se calcule en ~0.15 s. Con un plan, la noche
    se recorta a su horario (`ep_night_plan_window`).
  - `solecl` (el `Eclipses.kt` de Ephem Calc: elementos besselianos, circunstancias locales, magnitud visible en un
    punto, línea central), `lunecl` (eclipses de Luna con el motor preciso y Danjon) y `outlook` (los eclipses de los
    próximos años para el sitio, con «visible cerca»).
  - `planner` (el Planner.kt de Star Planner: de un plan a sus fichas), con `optics` (Dawes, aumento útil, magnitud
    límite, oculares × Barlows), `catalogs` (OpenNGC, dobles, formaciones lunares, lluvias), `almanac` (estaciones,
    fases, perihelio, elongaciones, oposiciones, la Gran Mancha Roja, las lunas de Júpiter, conjunciones, lluvias),
    `comets` (MPC) y `forecast` (leer Open-Meteo, 7Timer y la NOAA; la ventana baja los archivos). Las alturas de
    muchos objetos fijos en un instante usan `ep_frame` (la precesión y la vertical calculadas una vez): una noche
    entera con ~1000 objetos de cielo profundo tarda ~0.6 s.
  - `plan` (el `plan.json` de Star Planner: leer, escribir, la ventana horaria, el instrumento, la magnitud límite por
    Bortle) y `starplan` (el ZIP de Star Planner, con zlib; se lee por el directorio central porque Android escribe
    descriptores de datos). `jsonout` escribe JSON. Los husos horarios IANA de los planes se resuelven con TZ y tzset.
- `src/`: la ventana (`app`), Inicio y el detalle de los eclipses (`eclview`), la noche de un plan (`nightview`), el
  diálogo del plan (`plandlg`) y el del equipo (`geardlg`), la línea de comandos (`--eclipses`, `--plan`, `--night`),
  la noche ya calculada en JSON para Observatorium (`planjson`, `--plan … --json`),
  preferencias y textos.
- Una sola versión de cada cálculo: donde Star Planner y Ephem Calc tenían dos (`Eclipses.kt`, `EclipseDraw.kt`,
  `Phenomena.kt`), se porta la de Ephem Calc.

## Ventana

- Barra: Inicio, Nuevo (menú: Planificar noche, Importar un .starplan), Editar y Eliminar el plan | Equipo, Sitio.
- Izquierda, «Mis efemérides»: los planes por año, cada uno como una hoja de calendario (mes, día, día de la semana)
  con el nombre, el horario en horas, el lugar y los íconos de sus temas (`src/plancell.c`, un GtkCellRenderer propio);
  abajo, «Planificar noche…».
- Centro, según lo elegido:
  - Inicio: la ficha del próximo eclipse visible y la lista de los eclipses de tres años por año, con su visibilidad.
  - Un eclipse: el título, el dibujo (de Sol: el Sol eclipsado desde el sitio o el pin y el mapa con zoom, el
    deslizador de la hora y Mi sitio; de Luna: el paso por la sombra) y los contactos.
  - Un plan: la franja de las horas (con las nubes del pronóstico arriba y la ventana del objeto elegido sombreada) y
    cuatro pestañas (`src/nightboards.c`, dibujadas con Cairo): **La noche** (agenda: horas hacia abajo, una columna
    por tipo, un bloque por objeto en su mejor momento, lado a lado si coinciden), **Por instrumento** y **Por tipo**
    (tableros con tarjetas en orden horario) y **Horarios** (salidas y puestas). Abajo, el detalle de lo elegido.
    Colores por familia: violeta Luna y planetas, ámbar el Sol, verde agua los cúmulos, coral nebulosas y galaxias,
    gris lo demás; un punto verde, ámbar o rojo, fácil, moderado o difícil.
- Derecha (262 px): según lo elegido, el plan (instrumento con Dawes, cielo, notas, Editar y Exportar), el pronóstico
  por hora (una tabla con ícono del cielo, nubes total y por capas, °C, viento, seeing y transparencia en colores, gota
  de rocío) con Actualizar, la Luna; o el sitio y los eclipses en Inicio.
- Abajo: el evento elegido o lo que hay bajo el puntero, y la barra de estado.

## Datos

- **Perfil compartido** (decidido el 2-dic-2026): `~/.config/sculptor-astro-soft/profile.json`, con el formato del
  `sculptor_profile.json` de Android (`format: sculptor-profile`). Desde el 23-dic-2026, versión 2 con los nombres de
  Android: observador, equipo (`binocular` con `tfov`) y `places` (id, name, lat, lon, elev, tz, `default` el que está
  en uso). Los `sites` de la versión 1 se leen y pasan a `places` al guardar. Lo maneja `core/profile.{c,h}`, sin GLib, pensado como
  módulo común de la familia: cada app lo lee al iniciar y lo guarda entero, conservando las claves que no conoce. El
  sitio que había en `desktop.ini` se pasa al perfil la primera vez.
- **Planes**: `~/.local/share/ephemerides/plans/<id>.json`, con el formato del `plan.json` de Star Planner (se leen y se
  escriben todas las claves que escribe Star Planner). El `.starplan` es el ZIP de Android con
  `manifest.json` y `plan.json`.
- **Datos del programa** (decidido el 2-dic-2026, `core/datasets`):
  - Todo lo que se pueda y cambie poco viene **incluido** en `DATADIR`, y lo renovamos en el repositorio cada tanto
    (con los `tools/*.py` que generan cada archivo).
  - Lo que cambia seguido se **baja con curl o wget**: al iniciar, si la copia en uso venció o falta y el
    usuario lo acepta (pregunta, con «Recordar la respuesta»; en Datos: preguntar, bajarlo sin preguntar o no bajar
    nada), o a demanda (Archivo → Datos, `--update-data`). Nada se conecta sin que el usuario lo pida o lo acepte
    (16-dic-2026, con la política de privacidad).
  - Cualquier conjunto se puede **cargar desde un archivo**. Lo bajado o cargado va a `~/.local/share/ephemerides/data/`
    con la ruta relativa de `DATADIR` y tiene prioridad; «Volver al incluido» lo borra.
  - Cada conjunto tiene su validación: un archivo que no sirve (una página de error, un formato roto) no se instala y
    sigue la copia anterior.
  - Clasificación:
    - Incluidos: ELP/MPP02, VSOP87A, elementos besselianos 2000–2100, Natural Earth (el mundo y el detalle, los
      mismos archivos de Ephem Calc); y cuando lleguen OpenNGC, HYG hasta 4.5, dobles, formaciones lunares de la IAU,
      lluvias de la IMO y XZ80Q.
    - Al iniciar, si venció: segundos intercalares (IERS), la Gran Mancha Roja (JUPOS, 60 días) y los cometas (MPC, una
      semana).
    - Con el botón del pronóstico (o al abrir un plan, si se marcó «Pedirlo al abrir cada plan»): su pronóstico
      (Open-Meteo, 7Timer, que reciben las coordenadas del lugar) y el Sol (NOAA SWPC), guardados en
      `~/.cache/ephemerides/` por una hora (el Sol, seis).
    - A demanda: elementos de asteroides para sus ocultaciones (0.5).
  - La tabla de segundos intercalares incluida no trae vencimiento (no se pudo copiar el archivo del IERS al armarla):
    la primera vez que hay red se baja la del IERS, que sí lo trae.

## Hoja de ruta

- **0.1**: motor unificado con sus pruebas (hecho); sitio (hecho); Inicio con los eclipses de Sol y de Luna, «visible
  cerca» y el detalle con el mapa (hecho); Nuevo ▸ Planificar noche con lugar, horario, instrumento y oculares, la
  noche del plan, `.starplan` (hecho); equipo compartido con binoculares (hecho); `--eclipses`, `--plan`, `--night`
  (hecho).
- **0.2**: Star Planner dentro del plan: cielo profundo con visibilidad estricta para 80 mm (fácil, moderado, difícil),
  dobles, meteoros, cometas, conjunciones, el calendario, el Sol con la NOAA; el pronóstico (Open-Meteo, 7Timer)
  (hecho). Falta el dibujo de los planetas a escala y los dibujos de cada ficha (Júpiter con sus lunas, la Luna con el
  terminador), que entran con los PDF.
- **0.3**: el mapa con zoom para la ubicación y los eclipses de Sol, con pin y la sombra minuto a minuto (hecho); las
  ocultaciones de estrellas y planetas por la Luna en Nuevo; los PDF para imprimir y tipo infografía (planes y
  eclipses).
- **0.4**: en Nuevo, las efemérides planetarias: Júpiter (lunas, GRS, diagramas en S), Saturno (anillos), Venus y
  Mercurio (fases, elongaciones), Marte (oposiciones, cara visible), fases y perihelios; la resolución simulada.
- **0.5**: ocultaciones por la Luna (XZ80Q) y por asteroides (elementos a demanda); cronometraje, si se decide;
  reportes IOTA.
