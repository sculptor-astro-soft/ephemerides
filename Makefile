# Ephemerides — la noche y sus eventos: objetos y horarios para el sitio, la Luna y los crepúsculos, eclipses y
# ocultaciones. GTK 2.24 + Cairo. Compila en Slackware 15.0 (también 32 bits) y en cualquier Linux o BSD con GTK 2.24.
#
#   make            programa
#   make test       pruebas del núcleo (no necesitan GTK)
#   make asan       pruebas con AddressSanitizer y UBSan
#   make install    PREFIX=/usr/local, DESTDIR para paquetes

PREFIX    ?= /usr/local
DATADIR   ?= $(PREFIX)/share/ephemerides
LOCALEDIR ?= $(PREFIX)/share/locale
DESTDIR   ?=
CC        ?= cc
CFLAGS    ?= -O2 -g
CFLAGS    += -std=gnu99 -Wall -Wextra -Wno-unused-parameter
# Archivos de más de 2 GB también en sistemas de 32 bits.
CPPFLAGS  += -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE
LDLIBS    += -lz -lm

# zlib (los .starplan son ZIP): la usan también las pruebas.
ifneq ($(filter clean pot,$(or $(MAKECMDGOALS),all)),$(or $(MAKECMDGOALS),all))
ifneq ($(shell printf '\043include <zlib.h>\n' | $(CC) -E - >/dev/null 2>&1 && echo si),si)
$(error Falta zlib.h. Debian/Ubuntu: sudo apt install zlib1g-dev ; Fedora: sudo dnf install zlib-devel ; Slackware 15: paquete zlib)
endif
endif

# Sin los archivos de desarrollo de GTK 2, pkg-config no devuelve nada y el compilador se detiene en
# «glib.h: No such file or directory». Se avisa antes, solo si se compila el programa (las pruebas no usan GTK).
ifneq ($(if $(MAKECMDGOALS),$(filter all ephemerides install,$(MAKECMDGOALS)),si),)
ifneq ($(shell pkg-config --exists gtk+-2.0 2>/dev/null && echo si),si)
$(error Faltan pkg-config o los archivos de desarrollo de GTK 2 (gtk+-2.0). Debian/Ubuntu: sudo apt install build-essential pkg-config libgtk2.0-dev zlib1g-dev gettext ; Fedora: sudo dnf install gcc make pkgconf-pkg-config gtk2-devel zlib-devel gettext ; Slackware 15: vienen con gtk+2)
endif
ifeq ($(shell command -v msgfmt 2>/dev/null),)
$(error Falta msgfmt para compilar las traducciones. Debian/Ubuntu: sudo apt install gettext ; Fedora: sudo dnf install gettext ; Slackware 15: paquete gettext-tools)
endif
endif

GTK_CFLAGS := $(shell pkg-config --cflags gtk+-2.0)
GTK_LIBS   := $(shell pkg-config --libs gtk+-2.0)

# Idiomas: el texto de las fuentes está en español; po/<idioma>.po lo traduce.
LINGUAS = en fr pt
MO      = $(LINGUAS:%=locale/%/LC_MESSAGES/ephemerides.mo)
I18N    = -DGETTEXT_PACKAGE='"ephemerides"' -DLOCALEDIR='"$(LOCALEDIR)"'

APP  = ephemerides
# core/: sin GTK. sastime viene de Heliographia; elp, vsop y precise de Ephem Calc; ephem une el Ephem.kt de las dos
# apps Android con ese motor; night es el plan de la noche; json viene de Uranographia; profile es el perfil del
# observador compartido por la familia (~/.config/sculptor-astro-soft/profile.json).
CORE = core/sastime.o core/elp.o core/vsop.o core/precise.o core/ephem.o core/night.o core/json.o core/profile.o core/datasets.o core/solecl.o core/lunecl.o core/outlook.o core/jsonout.o core/plan.o core/starplan.o core/optics.o core/catalogs.o core/almanac.o core/planner.o core/forecast.o core/comets.o
SRC  = src/settings.o src/nighttext.o src/cardtext.o src/plancell.o src/mapview.o src/nightboards.o src/cli.o src/dialogs.o src/splash.o src/app_icon.o src/about.o src/sculptor_icons.o \
       src/ep_icons.o src/i18n.o src/download.o src/datadlg.o src/nightview.o src/eclview.o src/plandlg.o src/geardlg.o src/app.o

all: $(APP) $(MO)

$(APP): $(CORE) $(SRC)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(GTK_LIBS) $(LDLIBS)

core/%.o: core/%.c core/*.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(I18N) -c -o $@ $<

src/%.o: src/%.c src/*.h core/*.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wno-deprecated-declarations -DDATADIR='"$(DATADIR)"' $(I18N) $(GTK_CFLAGS) -c -o $@ $<

locale/%/LC_MESSAGES/ephemerides.mo: po/%.po
	@mkdir -p $(dir $@)
	msgfmt -c -o $@ $<

# po/ephemerides.pot desde las fuentes, y las traducciones al día con él
pot:
	xgettext --from-code=UTF-8 -k_ -kN_ -kC_:1c,2 -kNC_:1c,2 --add-comments=TRANSLATORS: --package-name=Ephemerides \
	  --msgid-bugs-address=https://github.com/sculptor-astro-soft/ephemerides/issues -o po/ephemerides.pot core/*.c src/*.c
update-po: pot
	for l in $(LINGUAS); do msgmerge -q --backup=none -U po/$$l.po po/ephemerides.pot; msgattrib --no-obsolete -o po/$$l.po po/$$l.po; done

tests/test_core: tests/test_core.c $(CORE:.o=.c) core/*.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ tests/test_core.c $(CORE:.o=.c) $(LDLIBS)

test: tests/test_core
	./tests/test_core data

asan:
	$(CC) $(CPPFLAGS) -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
	    -o tests/test_core_asan tests/test_core.c $(CORE:.o=.c) -lz -lm
	./tests/test_core_asan data

# Sin «install -D» (GNU): así también anda con el install de los BSD.
SHARE = $(DESTDIR)$(PREFIX)/share
install: $(APP) $(MO)
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(DATADIR)/themes $(DESTDIR)$(DATADIR)/fonts \
	  $(DESTDIR)$(DATADIR)/moon $(DESTDIR)$(DATADIR)/planets $(DESTDIR)$(DATADIR)/time $(DESTDIR)$(DATADIR)/eclipse $(DESTDIR)$(DATADIR)/sky $(SHARE)/applications $(SHARE)/doc/ephemerides
	install -m 755 $(APP) $(DESTDIR)$(PREFIX)/bin/$(APP)
	install -m 644 data/themes/classic.gtkrc $(DESTDIR)$(DATADIR)/themes/
	install -m 644 data/fonts/* $(DESTDIR)$(DATADIR)/fonts/
	install -m 644 data/moon/* $(DESTDIR)$(DATADIR)/moon/
	install -m 644 data/planets/* $(DESTDIR)$(DATADIR)/planets/
	install -m 644 data/time/* $(DESTDIR)$(DATADIR)/time/
	install -m 644 data/eclipse/* $(DESTDIR)$(DATADIR)/eclipse/
	install -m 644 data/sky/* $(DESTDIR)$(DATADIR)/sky/
	for l in $(LINGUAS); do mkdir -p $(DESTDIR)$(LOCALEDIR)/$$l/LC_MESSAGES; \
	  install -m 644 locale/$$l/LC_MESSAGES/ephemerides.mo $(DESTDIR)$(LOCALEDIR)/$$l/LC_MESSAGES/; done
	install -m 644 ephemerides.desktop $(SHARE)/applications/
	# El ícono de la app (el dibujo del medallón, art/icon), en el tema hicolor.
	for s in 16 22 24 32 48 64 128 256; do if [ -f art/icon/ephemerides-$$s.png ]; then \
	  mkdir -p $(SHARE)/icons/hicolor/$${s}x$${s}/apps; \
	  install -m 644 art/icon/ephemerides-$$s.png $(SHARE)/icons/hicolor/$${s}x$${s}/apps/ephemerides.png; fi; done
	mkdir -p $(SHARE)/icons/hicolor/scalable/apps
	install -m 644 art/icon/ephemerides.svg $(SHARE)/icons/hicolor/scalable/apps/
	install -m 755 uninstall.sh $(DESTDIR)$(DATADIR)/uninstall.sh
# si ya hay una caché de íconos en este PREFIX, se rehace: con una caché vieja el menú no ve el ícono nuevo
	if [ -z "$(DESTDIR)" ] && { [ -f $(PREFIX)/share/icons/hicolor/index.theme ] || \
	     [ -f $(PREFIX)/share/icons/hicolor/icon-theme.cache ]; }; then \
	  gtk-update-icon-cache -q -f -t $(PREFIX)/share/icons/hicolor || true; fi
	install -m 644 README.md docs/DISENO.md $(SHARE)/doc/ephemerides/
	install -m 755 uninstall.sh $(DESTDIR)$(DATADIR)/uninstall.sh

# Lo instalado, sin preguntar y sin tocar los archivos del usuario (para eso, ./uninstall.sh).
# Con un PREFIX en la carpeta personal, deja la carpeta de datos si también tiene archivos del usuario.
uninstall:
	sh uninstall.sh --prefix $(DESTDIR)$(PREFIX) --keep-data --yes

clean:
	rm -rf locale
	rm -f $(APP) core/*.o src/*.o tests/test_core tests/test_core_asan

# Redibuja art/icon y src/app_icon_img.h desde el medallón (necesita rsvg-convert)
icon:
	python3 tools/app_icon.py art/splash/ephemerides.svg ephemerides art/icon && mv art/icon/app_icon_img.h src/

.PHONY: icon all test asan install uninstall clean pot update-po
