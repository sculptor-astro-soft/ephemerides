# Ephemerides

*The night ahead, computed*

**Ephemerides** es la app de [Sculptor Astro Soft](https://github.com/sculptor-astro-soft) para planificar la noche
y sus eventos en el escritorio Unix: los objetos y sus horarios para el sitio del observador, la Luna y los
crepúsculos, y (en las próximas versiones) el cielo profundo, las dobles, los meteoros, los eclipses de Sol y de Luna y
las ocultaciones. Junta dos apps Android de la familia, **Star Planner** y **Ephem Calc**. El nombre viene de los
anuarios astronómicos con las posiciones y los eventos del año.

Es parte de la familia de escritorio, junto con
[Uranographia](https://github.com/sculptor-astro-soft/uranographia) (mapas estelares),
[Photometria](https://github.com/sculptor-astro-soft/photometria) (procesamiento y fotometría),
[Astrographia](https://github.com/sculptor-astro-soft/astrographia) (astrometría),
[Heliographia](https://github.com/sculptor-astro-soft/heliographia) (manchas solares) y
[Selenographia](https://github.com/sculptor-astro-soft/selenographia) (la Luna). Está pensada para aficionados y para
estudiantes de liceo y de los primeros años de facultad.

Está escrita en C con GTK2 y Cairo, sin otras dependencias. Compila en Slackware 15.0 (también de 32 bits) y en
cualquier Linux o BSD con GTK 2.24.

![Ephemerides 0.1: la Nochebuena de 2026 desde Montevideo](docs/captura.png)

## Qué hace (versión 0.1, en desarrollo)

- **La noche desde el sitio**, sin internet: puesta y salida del Sol, los tres crepúsculos, salida, culminación y puesta
  de la Luna y de los planetas, en orden horario, con la altura y el acimut de cada evento.
- **La franja de las horas**: el cielo coloreado según el crepúsculo, en la hora local, con la altura de la Luna (y su
  fase) y la de cada planeta a lo largo de la noche. Al pasar el puntero se ven las alturas de ese momento; un clic
  elige el evento más cercano.
- **La Luna**: fase, edad, colongitud del Sol y libración, y su culminación.
- **Los planetas**: magnitud, diámetro aparente, fase, la mejor hora de la noche (el tránsito, o el momento más alto
  con el Sol bajo −6°) y el intervalo sobre 10°. **Júpiter** con los meridianos centrales de los Sistemas I y II y la
  posición de sus cuatro lunas (en tránsito, ocultas, eclipsadas, con la sombra en el disco); **Saturno** con la
  inclinación de los anillos.
- **Fichas de las próximas tres semanas**, con una miniatura de cada noche (el cielo y la curva de la Luna) y la fase.
- **Sitios y observador compartidos** con las otras apps de la familia (`~/.config/sculptor-astro-soft/profile.json`),
  con varios sitios guardados para elegir.
- **Una tecla por control** (F1 las lista), **visión nocturna** (V o F12), **pantalla completa** (P o F11).
- Español, inglés, francés y portugués (Preferencias → Idioma, el mismo para todas las apps de la familia).

### El motor de efemérides

Une el de las dos apps Android y se queda con lo más preciso de cada una:

- **La Luna de ELP/MPP02** (Chapront y Francou 2003, parámetros ajustados a DE405), truncada a 2569 términos para
  1900–2100: a lo sumo 0.07″ contra la serie completa.
- **El Sol y los planetas de VSOP87A** (Bretagnon y Francou 1988), truncada: 0.07″ en las direcciones geocéntricas.
- **Reducciones**: precesión IAU 1976, nutación, aberración anual, tiempo de luz, sitio WGS 84 con altura, TT − UTC con
  los segundos intercalares.
- La libración (Meeus cap. 53), los anillos de Saturno (cap. 45), Júpiter y sus lunas (caps. 43 y 44) y las
  magnitudes (Astronomical Almanac) son los de Star Planner.

`make test` lo comprueba contra los ejemplos resueltos de Meeus (el Sol 25.b, la Luna 47.a, Venus 33.a, Saturno 45.a,
Júpiter 43.a y 44.a, la libración 53.a), contra las series completas de ELP/MPP02 y VSOP87A en varias fechas, y los
crepúsculos contra un cálculo independiente de baja precisión.

## Línea de comandos

```
ephemerides --night 2026-12-24 --site -34.90,-56.16,30
ephemerides --night                      # esta noche, con el sitio de Preferencias
ephemerides --night "2026-12-24 23:00" --tz -3
ephemerides --date 2026-12-24            # abre la ventana en esa noche
```

La fecha es la de la tarde en que empieza la noche, en hora local. `--site LAT,LON[,ALT]` (longitud Este positiva) o el
sitio de Preferencias; `--tz HORAS` fija la diferencia con UTC (si no, la del sistema); `--data DIR` usa otra carpeta de
datos.

## Datos

**Lo que cambia poco viene incluido** y se renueva en el repositorio cada tanto. **Lo que cambia seguido se baja**:
al iniciar, si la copia en uso venció (se puede apagar), o cuando se pide. Cualquier conjunto se puede **cargar desde un
archivo**. Todo eso se ve y se maneja en **Archivo → Datos**: qué copia está en uso (la incluida o la propia), qué
contiene, cuándo vence, y los botones para bajarla, cargarla o volver a la incluida. Todo archivo se valida antes de
usarlo: si lo que llega es una página de error, sigue la copia anterior.

| Datos | Se renueva | Dónde |
|---|---|---|
| La Luna (ELP/MPP02 truncada), los planetas (VSOP87A truncada) | con el programa | `data/moon`, `data/planets` |
| Segundos intercalares (IERS, Bulletin C) | al iniciar, si venció | `data/time/Leap_Second.dat` |

A medida que lleguen: OpenNGC, HYG hasta 4.5, dobles, formaciones lunares de la IAU, lluvias de la IMO, elementos
besselianos, Natural Earth y XZ80Q van **incluidos**; el pronóstico (Open-Meteo, 7Timer) y las manchas previstas (NOAA)
se bajan **al iniciar**; los elementos de asteroides para sus ocultaciones, **a demanda**.

```
~/.config/sculptor-astro-soft/profile.json   el perfil compartido por la familia: observador, equipo y sitios
~/.config/ephemerides/desktop.ini            preferencias de esta app (tema, visión nocturna, bajar al iniciar)
~/.local/share/ephemerides/data/             las copias propias (bajadas o cargadas), con la ruta de DATADIR
DATADIR/                                     los datos incluidos
```

```
ephemerides --data-status                    qué copia usa de cada conjunto, contenido y vencimiento
ephemerides --update-data                    baja todo lo que se baja (o --update-data leap-seconds)
```

El **perfil compartido** tiene el mismo formato que el `sculptor_profile.json` de las apps Android (`"format":
"sculptor-profile"`, versión 1: el observador y el equipo), más la lista de sitios y el sitio en uso; el detalle está
en `core/profile.h`. Las apps de escritorio de la familia lo leen y lo guardan entero, conservando las claves que no
conocen.

## Compilar

```
make            # programa
make test       # pruebas del núcleo, sin GTK
make asan       # las mismas con AddressSanitizer y UBSan
make install    # PREFIX=/usr/local; DESTDIR para paquetes. Sin «install -D»: anda con el install de los BSD
```

Hace falta GTK 2.24 (con Cairo y Pango), gettext (`msgfmt`) y un compilador de C99. En Slackware 15.0 está todo.
Hay un SlackBuild en `slackware/`.

### Debian y Ubuntu

GTK 2 sigue en los repositorios (Debian 12 y 13, Ubuntu 22.04 y 24.04). Hacen falta el compilador, `pkg-config`,
los archivos de desarrollo de GTK 2 (que traen también los de GLib, Cairo, Pango y Fontconfig), `gettext`, que
compila las traducciones, y `curl`, que usará el pronóstico del tiempo:

```sh
sudo apt install build-essential pkg-config libgtk2.0-dev gettext curl git
git clone https://github.com/sculptor-astro-soft/ephemerides.git
cd ephemerides
make
make test
sudo make install          # o ./ephemerides sin instalar
```

Si falta algo, `make` lo avisa antes de compilar y dice qué paquete instalar. Para comprobarlo a mano:

```sh
pkg-config --modversion gtk+-2.0      # tiene que decir 2.24.x
msgfmt --version                      # viene con gettext
```

Las pruebas (`make test`) no necesitan GTK: alcanza con `build-essential`.

En Fedora: `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext curl git`.

## Créditos

- La Luna: ELP/MPP02, J. Chapront y G. Francou (2003), *A&A* 404, 735, según la versión en C++ de Yuk Tung Liu.
- Los planetas: VSOP87, P. Bretagnon y G. Francou (1988), *A&A* 202, 309.
- J. Meeus, *Astronomical Algorithms*, 2.ª ed. (Willmann-Bell, 1998).
- El motor viene de las apps Android Star Planner y Ephem Calc; las fechas julianas, de Heliographia.
- Fuentes de la presentación: Marcellus SC y EB Garamond (SIL Open Font License, ver `data/fonts`).
- Módulos comunes de la familia (iguales en todas las apps): `src/splash.*` y `src/splash_img.h` (el medallón de
  `art/splash/`, compilado con `tools/png2c.py`), `src/i18n.*` y `core/gettext.h`; `src/app_icon.*` y
  `src/app_icon_img.h`, el ícono de la ventana (la constelación de Sculptor, `art/icon/`, se rehace con
  `tools/app_icon.py`), que `make install` pone en el tema hicolor como `sculptor-astro-soft`;
  `src/sculptor_icons.*`, la barra de herramientas.

## Licencia

GNU General Public License, versión 3 o posterior. © 2026 Sculptor Astro Soft.
