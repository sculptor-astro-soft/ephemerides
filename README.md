# Ephemerides

<img src="docs/banner.png" alt="Ephemerides: la pantalla con la que arranca" width="600">

*The night ahead, computed*

**Ephemerides** es la app de las efemérides para el escritorio (GNU/Linux, BSD y Windows). Funciona como Ephem Calc de
Android: dado el sitio, lo único que calcula de entrada son **los eclipses de Sol y de Luna**; todo lo demás lo
**genera el usuario** con **Nuevo**: una noche de observación planificada (lo que era Star Planner), y más adelante
las efemérides de precisión y planetarias. Lo generado queda en la barra de la izquierda, «Mis efemérides». El nombre
viene de los anuarios astronómicos con las posiciones y los eventos del año. No es una app para usar en el telescopio:
no tiene visión nocturna.

Es parte de la suite [Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium) de Sculptor Astro
Soft, que reúne los programas de escritorio. Junta dos apps Android de la familia, **Star Planner** y **Ephem Calc**.
Está pensada para aficionados y para estudiantes de liceo y de los primeros años de facultad. Está escrita en C con
GTK2 y Cairo, sin otras dependencias que zlib (para los `.starplan`).

**Página oficial:** [sculptor-astro.net/escritorio/ephemerides.html](https://sculptor-astro.net/escritorio/ephemerides.html)

![Ephemerides 0.1: Inicio con los eclipses desde Montevideo](docs/captura.png)

![La noche de un plan como agenda: las horas hacia abajo y un bloque por objeto en su mejor momento](docs/captura-plan.png)

![La misma noche por instrumento: qué se ve a simple vista y qué con el telescopio](docs/captura-instrumentos.png)

![El eclipse anular de febrero de 2027 en el mapa con zoom: la franja, la línea central con la hora UT y la umbra a la hora del deslizador](docs/captura-eclipse.png)

## Qué hace (versión 0.1, en desarrollo)

- **Inicio: los eclipses para tu sitio**, sin internet, una vez que elegiste tu ubicación (en el mapa, con zoom, o con
  sus coordenadas; hasta entonces Inicio la pide). Los eclipses de Sol y de Luna de los próximos tres años, por año, con
  una ficha para el próximo que se ve desde el sitio:
  - de Sol: si se ve desde el sitio (magnitud, fracción cubierta, duración de la fase central si el sitio está en la
    franja) o, si no, si **se ve cerca de tu ubicación**: a cuántos km y hacia dónde (se buscan hasta 3000 km);
  - de Luna: si se ve, si se ve en parte (de qué hora a qué hora está la Luna arriba) o si la Luna está bajo el
    horizonte.
- **El detalle de cada eclipse** (doble clic): los contactos en hora local con la altura y el acimut del Sol o de la
  Luna y el Sol eclipsado como se ve desde el sitio (sur arriba en el hemisferio sur). Los de Sol, en **un mapa con
  zoom** (rueda, + y −; de cerca, costas, límites, lagos y pueblos de Natural Earth 1:10m): sombreado por la magnitud
  visible en pasos de 0,1, la franja de la umbra, la línea central con la hora UT, el máximo general y el sitio; un
  **deslizador con ▶** mueve la penumbra y la umbra minuto a minuto, y **un clic pone un pin** y recalcula los
  contactos y la vista simulada desde ese punto (Mi sitio vuelve al tuyo). De los de Luna, el paso por la sombra con
  P1, U1, el máximo, U4 y P4.
- **Mis efemérides**, a la izquierda: cada plan como una hoja de calendario (el mes, el día grande y el día de la
  semana), con el nombre, el horario, el lugar y los íconos de lo que tiene la noche, como en Star Planner.
- **Nuevo ▸ Planificar noche de observación** (N), lo que era Star Planner: el nombre, quién organiza, la fecha y el
  horario en horas (por omisión de 19 a 05 h); **el lugar de esa noche**, que no se hereda: un sitio guardado, un clic
  en el mapa (pone las coordenadas y el pueblo más cercano) o a mano, con su huso horario; **todo lo
  que se lleva esa noche** (telescopios, binoculares, oculares y Barlows; a simple vista siempre cuenta); el cielo
  (urbano, suburbano o rural, Bortle, seeing) y qué mirar. La noche del plan se ve de tres maneras:
  - **La noche**, como una agenda: las horas hacia abajo, una columna por tipo (Luna, Sol y planetas; cúmulos;
    nebulosas y galaxias; dobles y cometas; meteoros y fenómenos) y un bloque por objeto desde que está en su mejor
    momento hasta que deja de estarlo; los que coinciden van lado a lado, en columnas finas con el nombre vertical, y
    el elegido se abre con el nombre horizontal;
  - **Por instrumento**: una columna por lo que se lleva, y en cada una lo que se ve con él (las Pléyades a simple
    vista, con binoculares y con el telescopio; una doble cerrada, solo con el telescopio), con el aumento que lo
    encuadra;
  - **Por tipo**: una columna por tipo de objeto, en orden horario;
  - y **Horarios**, las salidas y puestas.
  Al elegir un objeto, abajo va su detalle (con qué se ve, cuándo y cómo) y su ventana se marca en la franja. Lo que
  hay en la noche:
  - **la Luna** en su mejor hora, con las formaciones cerca del terminador (el Sol a pocos grados) y la X y la V lunares;
  - **cada planeta** en su mejor hora, con el aumento que vale la pena según la abertura y el seeing, la oposición o la
    máxima elongación cuando está cerca, los anillos de Saturno, y de Júpiter los meridianos centrales, los pasos de
    la Gran Mancha Roja y los fenómenos de sus lunas (tránsitos, sombras, ocultaciones y eclipses);
  - **el cielo profundo** al alcance del instrumento bajo ese cielo (OpenNGC: cúmulos abiertos y globulares,
    nebulosas, galaxias), con visibilidad **estricta** (fácil, moderado, difícil) y el ocular que lo encuadra;
  - **las estrellas dobles** que se separan con ese equipo y seeing (y unas que no), con el aumento mínimo;
  - **las lluvias de meteoros** activas, con la tasa que puede ver un observador bajo ese cielo y esa Luna;
  - **las conjunciones**, los eclipses, las fases exactas de la Luna, equinoccios, solsticios, perihelio y afelio;
  - **los cometas** más brillantes que el instrumento alcanza (elementos del MPC);
  - **el Sol** de día, con las regiones activas y el número de manchas previsto de la NOAA.
  Además, **el pronóstico por hora**, a la derecha, hasta 15 días antes: el cielo de cada hora con un ícono, la
  nubosidad total y por capas, la temperatura, el viento, una gota si hay riesgo de rocío (Open-Meteo) y, hasta 3
  días antes, el seeing y la transparencia en colores (7Timer). Las nubes de cada hora también van arriba de la franja.
  El pronóstico se pide con un botón, porque envía las coordenadas del lugar del plan; con la casilla «Pedirlo al
  abrir cada plan», se pide solo.
- **Planes de Star Planner**: **Importar** y **Exportar un `.starplan`**, el mismo archivo que comparte Star Planner
  entre teléfonos (`ephemerides plan.starplan` también lo abre). Los planes quedan en
  `~/.local/share/ephemerides/plans/`, con el formato del `plan.json` de Star Planner.
- **El equipo** (Q): telescopios, binoculares (aumento, abertura y campo), oculares y Barlows, en el perfil compartido
  con las otras apps de la familia y con las de Android.
- **Sitios y observador compartidos** con las otras apps de la familia (`~/.config/sculptor-astro-soft/profile.json`),
  con varios sitios guardados para elegir.
- **Una tecla por control** (F1 las lista), **pantalla completa** (P o F11).
- **Guía de uso** en el menú Ayuda, en los cuatro idiomas. El texto está en `docs/ayuda/` y entra en el programa al compilar (`tools/make_help.sh`).
- Español, inglés, francés y portugués (Preferencias → Idioma, el mismo para todas las apps de la familia).

Próximos pasos: los PDF para imprimir o tipo infografía, y en **Nuevo** las efemérides de precisión: ocultaciones por
la Luna y por asteroides, fases y perihelios, las lunas de Júpiter y la Gran Mancha Roja con los diagramas en S, los
anillos de Saturno, las fases y elongaciones de Venus y Mercurio, Marte (oposiciones y la cara visible) y la resolución
simulada según la abertura y el seeing.

### El motor de efemérides

Une el de las dos apps Android y se queda con lo más preciso de cada una:

- **La Luna de ELP/MPP02** (Chapront y Francou 2003, parámetros ajustados a DE405), truncada a 2569 términos para
  1900–2100: a lo sumo 0.07″ contra la serie completa.
- **El Sol y los planetas de VSOP87A** (Bretagnon y Francou 1988), truncada: 0.07″ en las direcciones geocéntricas.
- **Reducciones**: precesión IAU 1976, nutación, aberración anual, tiempo de luz, sitio WGS 84 con altura, TT − UTC con
  los segundos intercalares. A la Luna no se le suma la aberración anual: con el tiempo de luz geocéntrico ya es la
  dirección aparente (Meeus cap. 47).
- La libración (Meeus cap. 53), los anillos de Saturno (cap. 45), Júpiter y sus lunas (caps. 43 y 44) y las
  magnitudes (Astronomical Almanac) son los de Star Planner.
- **Eclipses de Sol** con los elementos besselianos del *Five Millennium Canon* de Fred Espenak (2000–2100): las
  circunstancias locales y la magnitud visible en cualquier punto, como en Ephem Calc. **Eclipses de Luna** con el
  motor preciso y la sombra de la Tierra agrandada según Danjon.

`make test` lo comprueba contra los ejemplos resueltos de Meeus (el Sol 25.b, la Luna 47.a, Venus 33.a, Saturno 45.a,
Júpiter 43.a y 44.a, la libración 53.a), contra las series completas de ELP/MPP02 y VSOP87A en varias fechas, y los
crepúsculos contra un cálculo independiente de baja precisión. Los eclipses y las noches se comparan con los PDF de
Ephem Calc y de Star Planner (el eclipse anular de febrero de 2027 desde La Paloma, una noche en El Pinar): los
contactos dentro del minuto y los crepúsculos y la Luna dentro de 1.5 min; las fichas de esa noche (las 21 dobles, los
cúmulos y nebulosas, los planetas, los fenómenos de las lunas de Júpiter al minuto, la lluvia) coinciden con las de
Star Planner. La Luna nueva y el solsticio de los ejemplos 49.a y 27.a de Meeus salen a pocos segundos.

## Instalar

| Sistema | Cómo |
|---|---|
| **Windows** 7, 8, 8.1, 10 y 11 | [**Bajar el instalador**](https://sculptor-astro.net/escritorio/ephemerides.html) y abrirlo ([más abajo](#windows-7-8-81-10-y-11)) |
| **GNU/Linux**: Slackware, Debian, Ubuntu, Fedora… | [con la suite](#con-la-suite) (`./install.sh ephemerides`) o [compilando](#gnulinux) |
| **BSD**: FreeBSD (y GhostBSD), NetBSD | [con la suite](#con-la-suite) o [compilando con `gmake`](#bsd) |

### Windows 7, 8, 8.1, 10 y 11

El instalador y la versión portable para **Windows 7 en adelante** (7, 8, 8.1, 10 y 11, de 32 bits; anda también en
los de 64) se consiguen en la [página de Ephemerides](https://sculptor-astro.net/escritorio/ephemerides.html), junto
con el instalador de toda la suite. Instala en `Archivos de programa\Sculptor Observatorium\Ephemerides`, con acceso
en el menú Inicio (carpeta «Sculptor Observatorium»), y se desinstala desde **Agregar o quitar programas**. Como no
está firmado, Windows puede avisar al abrir el instalador: «Más información» → «Ejecutar de todas formas».

- **`ephemerides-win7-setup.exe`**, el instalador: pone el programa en *Program Files\Sculptor Observatorium\Ephemerides*,
  con el acceso en el grupo *Sculptor Observatorium* del menú Inicio (y, si se elige, en el escritorio).
- **`ephemerides-win7-i686.zip`**, la versión portable: se descomprime en cualquier carpeta y se abre
  `bin\ephemerides.exe`; no instala nada. `pruebas.cmd` corre las pruebas del núcleo.

Trae todo lo que necesita: GTK 2, las traducciones y su propio `curl.exe` para los datos y el pronóstico (Windows 7 no
lo trae). Tus archivos van en `%LOCALAPPDATA%\ephemerides`, y lo que comparten las apps de la suite, en
`%LOCALAPPDATA%\sculptor-astro-soft`. Se desinstala desde *Agregar o quitar programas*: pregunta si se borran también
tus archivos (por omisión, no) y nunca toca lo compartido.

Se arma desde Linux. La acción [`windows.yml`](.github/workflows/windows.yml) compila la pila de GTK 2 para Windows 7
de [observatorium](https://github.com/sculptor-astro-soft/observatorium/tree/main/windows), el zip con su
`windows/make-app.sh` y el instalador con NSIS (`windows/installer.nsi`). A mano, con observatorium al lado:

```sh
sudo apt install gcc-mingw-w64-i686 g++-mingw-w64-i686 mingw-w64-tools autoconf automake libtool gettext \
                 autopoint pkg-config zip nsis libglib2.0-dev-bin && pip install meson ninja
sh ../observatorium/windows/build-deps.sh                       # la pila, una sola vez (unos 10 minutos)
sh ../observatorium/windows/make-app.sh ephemerides "$PWD"      # el zip
makensis -DSRC="$PWD/../observatorium/windows/build/i686/ephemerides-win7-i686" \
         -DOUT="$PWD/ephemerides-win7-setup.exe" windows/installer.nsi   # el instalador
```

### Con la suite

Ephemerides se puede instalar sola o junto con las demás apps con el instalador de
[Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium):

```sh
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium
./install.sh ephemerides          # solo Ephemerides; sin nombres, todas las apps
```

### Compilar desde el código

```sh
make            # el programa
make test       # las pruebas del núcleo, sin GTK
make asan       # las mismas con AddressSanitizer y UBSan
make install    # en /usr/local; PREFIX=/usr para /usr, DESTDIR para armar paquetes
```

Hace falta GTK 2.24 (con Cairo y Pango), gettext (`msgfmt`), zlib y un compilador de C99.
`curl` (o `wget`) baja los datos que cambian seguido.

**Si falta algo**, `make` lo avisa antes de compilar y dice qué paquete instalar. Para comprobarlo a mano:

```sh
pkg-config --modversion gtk+-2.0      # tiene que decir 2.24.x
msgfmt --version                      # viene con gettext
```

Las pruebas (`make test`) no necesitan GTK: alcanza con un compilador de C y zlib.

#### GNU/Linux

**Slackware 15.0** (también de 32 bits): en una instalación completa está todo.

**Debian y Ubuntu:** GTK 2 sigue en los repositorios (Debian 12 y 13, Ubuntu 22.04 y 24.04).

```sh
sudo apt install build-essential pkg-config libgtk2.0-dev gettext git curl zlib1g-dev
git clone https://github.com/sculptor-astro-soft/ephemerides.git
cd ephemerides
make
make test
sudo make install          # o ./ephemerides sin instalar
```

**Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git curl zlib-devel`

#### BSD

**FreeBSD** (y GhostBSD), con GNU make (zlib viene con el sistema; `curl`, para los datos y el pronóstico, es un
paquete):

```sh
pkg install gtk2 pkgconf gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/ephemerides.git
cd ephemerides
gmake
gmake test
gmake install              # en /usr/local
```

**NetBSD**, con los paquetes de pkgsrc (`pkgin`) y GNU make. GTK y gettext quedan en `/usr/pkg`, y el
Makefile los busca ahí solo:

```sh
pkgin install gtk2+ pkg-config gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/ephemerides.git
cd ephemerides
gmake
gmake test
gmake install              # en /usr/local, como root (su, sudo o doas)
```

**OpenBSD y DragonFly:** lo mismo, con GTK 2 de sus paquetes (en OpenBSD, `pkg_add gtk+2 gettext-tools gmake git`) y
`gmake`.

### Desinstalar

```sh
./uninstall.sh                                   # desde el código fuente
/usr/local/share/ephemerides/uninstall.sh    # sin el código: make install deja una copia
```

Borra **solo Ephemerides**: el programa, sus datos, las traducciones, la entrada del menú, el ícono y la documentación.
Después **pregunta si se borran también tus archivos de Ephemerides** (`~/.local/share/ephemerides`, `~/.config/ephemerides`,
`~/.cache/ephemerides`); por omisión se conservan. Si hace falta, pide `sudo` (o `doas`) solo; los archivos que borra son
los del usuario que lo llamó.

**Nunca toca lo que comparten todas las apps** (`~/.config/sculptor-astro-soft`: el idioma y el perfil del
observador). Eso se ofrece borrar solo al desinstalar la suite entera, con `observatorium/uninstall.sh`.

Busca solo dónde está instalada (si no, en `/usr/local`); para otro lugar, `--prefix`. Sin preguntas: `--purge` borra
también tus archivos y `--keep-data` los conserva; `--dry-run` muestra lo que borraría. `make uninstall` borra solo
lo instalado.

## Uso

### Línea de comandos

```
ephemerides --eclipses                   # los eclipses de los próximos 3 años desde el sitio de Preferencias
ephemerides --eclipses 10 --site -34.66,-54.16
ephemerides --plan star-party.starplan   # la noche de un plan, en su lugar y su horario, con sus fichas
ephemerides --plan star-party.starplan --json noche.json   # lo mismo, ya calculado, para otra app
ephemerides --night 2026-12-24 --site -34.90,-56.16,30
ephemerides --night "2026-12-24 23:00" --tz -3
ephemerides star-party.starplan          # abre la ventana e importa el plan
```

El JSON de `--plan … --json` trae cada objeto con la hora en que está bien ubicado, la mejor y con qué se ve. Es lo que
lee **Observatorium** para mostrar el plan al lado de la bitácora; el formato está en `src/planjson.h`.

La fecha es la de la tarde en que empieza la noche, en hora local. `--site LAT,LON[,ALT]` (longitud Este positiva) o el
sitio de Preferencias; `--tz HORAS` fija la diferencia con UTC (si no, la del sistema); `--data DIR` usa otra carpeta de
datos. Lo que se escribe en archivos (los planes, los `.starplan`) no se traduce.

## Datos y archivos

**Lo que cambia poco viene incluido** y se renueva en el repositorio cada tanto. **Lo que cambia seguido se baja**:
al iniciar, si la copia en uso venció y aceptás bajarla (o elegiste que se baje sin preguntar), o cuando se pide. Cualquier conjunto se puede **cargar desde un
archivo**. Todo eso se ve y se maneja en **Archivo → Datos**: qué copia está en uso (la incluida o la propia), qué
contiene, cuándo vence, y los botones para bajarla, cargarla o volver a la incluida. Todo archivo se valida antes de
usarlo: si lo que llega es una página de error, sigue la copia anterior.

| Datos | Se renueva | Dónde |
|---|---|---|
| La Luna (ELP/MPP02 truncada), los planetas (VSOP87A truncada) | con el programa | `data/moon`, `data/planets` |
| Elementos besselianos de los eclipses de Sol 2000–2100 (Espenak) | con el programa | `data/eclipse/besselian.csv` |
| Natural Earth: el mundo (costas y fronteras) y el detalle (costas, límites, lagos, localidades) | con el programa | `data/eclipse/world.txt`, `detail.txt` |
| Cielo profundo: OpenNGC (el recorte de Star Planner y Uranographia, ~1000 objetos) | con el programa | `data/sky/dso.csv` |
| Estrellas dobles (WDS), formaciones lunares (IAU) y lluvias de meteoros (IMO) | con el programa | en el código, `core/catalog_tables.h` |
| Segundos intercalares (IERS, Bulletin C) | al iniciar, si venció | `data/time/Leap_Second.dat` |
| La Gran Mancha Roja: longitud y deriva (JUPOS, tabla de Project Pluto); sin ella, una referencia del programa | al iniciar, si venció (60 días) | `sky/grs_lon.txt` (solo la copia propia) |
| Cometas: elementos orbitales del MPC (CometEls.txt, ~1 MB) | al iniciar, cada semana | `sky/CometEls.txt` (solo la copia propia) |
| El pronóstico de cada plan (Open-Meteo, 7Timer) y el Sol (NOAA SWPC) | con el botón del pronóstico; o al abrir el plan, si se eligió y tiene más de una hora | `~/.cache/ephemerides/` |

Más adelante van **incluidos** HYG hasta 4.5 y XZ80Q (para las ocultaciones), y los elementos de asteroides se bajan
**a demanda**.

```
~/.config/sculptor-astro-soft/profile.json   el perfil compartido por la familia: observador, equipo y sitios
~/.config/ephemerides/desktop.ini            preferencias de esta app (tema, bajar al iniciar, pronóstico)
~/.local/share/ephemerides/plans/            los planes de noches (el plan.json de Star Planner)
~/.local/share/ephemerides/data/             las copias propias (bajadas o cargadas), con la ruta de DATADIR
DATADIR/                                     los datos incluidos
```

En Windows, todo eso va en `%LOCALAPPDATA%\ephemerides` (las preferencias, los planes, las copias propias, la caché
del pronóstico y, si el programa se cierra por un error, `error.txt`) y en `%LOCALAPPDATA%\sculptor-astro-soft` (el
perfil compartido y el idioma); los datos incluidos, en `share\ephemerides` junto a `bin\`.

```
ephemerides --data-status                    qué copia usa de cada conjunto, contenido y vencimiento
ephemerides --update-data                    baja todo lo que se baja (o --update-data leap-seconds)
```

El **perfil compartido** tiene el mismo formato que el `sculptor_profile.json` de las apps Android (`"format":
"sculptor-profile"`, versión 2: el observador, el equipo y los lugares, con el de por defecto); el detalle está en
`core/profile.h`. Las apps de escritorio de la familia lo leen y lo guardan entero, conservando las claves que no
conocen. El de la versión 1, con `sites`, se lee igual y pasa a la 2 al guardar; las versiones anteriores de Ephemerides
y Telescopium no ven los lugares del nuevo, así que conviene actualizar las dos juntas.

El idioma se elige una vez para todas las apps de la suite y se guarda en `~/.config/sculptor-astro-soft/`.

## Créditos

- La Luna: ELP/MPP02, J. Chapront y G. Francou (2003), *A&A* 404, 735, según la versión en C++ de Yuk Tung Liu.
- Los planetas: VSOP87, P. Bretagnon y G. Francou (1988), *A&A* 202, 309.
- Los eclipses de Sol: F. Espenak y J. Meeus, *Five Millennium Canon of Solar Eclipses* (NASA TP-2006-214141),
  elementos besselianos de NASA GSFC. Los mapas: Natural Earth (dominio público).
- J. Meeus, *Astronomical Algorithms*, 2.ª ed. (Willmann-Bell, 1998).
- Cielo profundo: OpenNGC, M. Verga (CC BY-SA 4.0). Dobles: valores aproximados del *Washington Double Star Catalog*.
  Formaciones lunares: IAU, *Gazetteer of Planetary Nomenclature*. Lluvias: lista de trabajo de la IMO.
- Cometas: Minor Planet Center. La Gran Mancha Roja: mediciones de JUPOS, tabla de Bill Gray (Project Pluto).
- Pronóstico: Open-Meteo (CC BY 4.0) y 7Timer. El Sol: NOAA Space Weather Prediction Center.
- El motor viene de las apps Android Star Planner y Ephem Calc; las fechas julianas, de Heliographia.
- Fuentes de la presentación: Marcellus SC y EB Garamond (SIL Open Font License, ver `data/fonts`).
- Módulos comunes de la familia (iguales en todas las apps): `src/splash.*` y `src/splash_img.h` (el medallón de
  `art/splash/`, compilado con `tools/png2c.py`), `src/i18n.*` y `core/gettext.h`; `src/app_icon.*` y
  `src/app_icon_img.h`, el ícono de la ventana (el dibujo del medallón sin el anillo, `art/icon/`, se rehace con
  `make icon`), que `make install` pone en el tema hicolor como `ephemerides`;
  `src/sculptor_icons.*`, la barra de herramientas.
- El perfil compartido, `core/profile`, nació en Ephemerides; `core/json` viene de Uranographia.
- Para Windows: `core/sas_compat` (común de la familia), la pila de GTK 2 de
  [observatorium](https://github.com/sculptor-astro-soft/observatorium/tree/main/windows) y el instalador hecho con
  [NSIS](https://nsis.sourceforge.io) (licencia zlib/libpng). Para los BSD: `tools/sas-bsd.mk`, copia de
  `observatorium/bsd/`.

## Autor

**MSc. Santiago Roland**, astrónomo, [Sculptor Astro Soft](https://sculptor-astro.net).

Para el desarrollo de esta aplicación se utilizó la asistencia de herramientas de inteligencia artificial.

## Licencia

GNU General Public License, versión 3 o posterior (ver [`LICENSE`](LICENSE)). © 2026 Santiago Roland, Sculptor Astro Soft.

Los datos de terceros conservan su licencia: OpenNGC (CC BY-SA 4.0), los pronósticos de Open-Meteo (CC BY 4.0) y
Natural Earth (dominio público).
