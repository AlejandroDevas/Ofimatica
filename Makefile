# Mi Ofimatica - suite ligera para computadoras viejas.
#
#   make            compila todos los programas
#   make test       compila y corre las pruebas (no necesitan pantalla)
#   make asan       las mismas pruebas con AddressSanitizer y UBSan (lento; detecta
#                   lecturas fuera de rango que una prueba normal no ve)
#   make OPT=-Os    compila optimizando tamano en vez de velocidad
#   make install    instala en $(PREFIX) (por defecto /usr/local; respeta DESTDIR)
#   make uninstall  quita lo instalado
#   make dist       empaqueta el codigo fuente en dist/
#   make estatico   programas con FLTK y libstdc++ incluidos, para otras distros
#
# -march=x86-64 a proposito: el AMD C-60 no tiene SSE4.1 ni AVX, asi que
# nunca usar -march=native en la maquina de desarrollo.

CXX      ?= g++
OPT      ?= -O2
# FLTK: el de terceros/fltk si se compilo con scripts/fltk_ligero.sh (sin pango ni
# cairo: arranca mas rapido y usa menos memoria), si no el del sistema.
FLTK_CONFIG ?= $(if $(wildcard terceros/fltk/bin/fltk-config),terceros/fltk/bin/fltk-config,fltk-config)
# De fltk-config solo tomamos rutas y definiciones: sus otras banderas son las
# de compilacion de la distro (-g, -flto...) e inflan los binarios.
FLTK_CXX := $(filter -I% -D%,$(shell $(FLTK_CONFIG) --use-images --cxxflags))
# En PC, codigo para cualquier x86-64 (ver arriba); en ARM, el de la arquitectura.
ARQ      := $(shell $(CXX) -dumpmachine)
MARCH     = $(if $(findstring x86_64,$(ARQ)),-march=x86-64 -mtune=generic,)
# -pthread: el autoguardado comprime y escribe en otro hilo (glibc < 2.34 lo necesita)
CXXFLAGS  = -std=c++17 $(MARCH) $(OPT) -pthread -Wall -Wextra -MMD -MP -Isrc/comun $(FLTK_CXX) $(CXX_PLATAFORMA)
LDFLAGS  ?= -s -Wl,--as-needed

ifeq ($(OS),Windows_NT)
# Windows (MSYS2, UCRT64 o CLANGARM64): un .exe por programa, sin DLL de FLTK,
# libjpeg ni zlib (todo estatico).
EXE             = .exe
WINDRES        ?= windres
CXX_PLATAFORMA  = -D_USE_MATH_DEFINES
LIBS            = $(shell $(FLTK_CONFIG) --use-images --ldstaticflags) -ljpeg -lz -pthread -static
LIBS_PRUEBAS    = -ljpeg -lz -lshell32 -static
# icono y version de cada .exe
RES_LANZADOR    = datos/windows/lanzador.o
RES_TEXTO       = datos/windows/texto.o
RES_CALC        = datos/windows/calc.o
RES_PRESENTA    = datos/windows/presenta.o
VER_PARTES      = $(subst ., ,$(VERSION))
datos/windows/%.o: datos/windows/%.rc $(wildcard datos/windows/*.ico)
	$(WINDRES) --codepage=65001 -I datos/windows -DVER_MAYOR=$(word 1,$(VER_PARTES)) \
		-DVER_MENOR=$(word 2,$(VER_PARTES)) -DVER_PARCHE=$(word 3,$(VER_PARTES)) $< -o $@
else
EXE             =
CXX_PLATAFORMA  =
LIBS            = $(shell $(FLTK_CONFIG) --use-images --ldflags) -ljpeg -lz -ldl -pthread
LIBS_PRUEBAS    = -ljpeg -lz -ldl
endif

# Codigo compartido por todos los modulos (biblioteca estatica: cada programa
# solo enlaza los objetos que usa).
COMUN     = $(wildcard src/comun/*.cpp)
LIBCOMUN  = src/comun/libcomun.a

TEXTO     = $(wildcard src/texto/*.cpp)
CALC      = $(wildcard src/calc/*.cpp)
PRESENTA  = $(wildcard src/presenta/*.cpp)
LANZADOR  = $(wildcard src/lanzador/*.cpp)

OBJ_COMUN = $(COMUN:.cpp=.o)
OBJ_TEXTO = $(TEXTO:.cpp=.o)
OBJ_CALC  = $(CALC:.cpp=.o)
OBJ_PRESENTA = $(PRESENTA:.cpp=.o)
OBJ_LANZADOR = $(LANZADOR:.cpp=.o)

# Pruebas: un solo ejecutable con todas las pruebas. Solo enlazan los modelos
# (codigo sin FLTK), por eso la lista de objetos de cada modulo es explicita.
PRUEBAS     = $(wildcard tests/*.cpp)
OBJ_PRUEBAS = $(PRUEBAS:.cpp=.o)
MODELOS     = src/calc/formula.o src/calc/libro.o src/calc/ods.o src/calc/xlsx.o src/calc/grafico_datos.o src/calc/busqueda.o src/texto/doc_texto.o src/texto/odt.o src/texto/markdown.o src/texto/docx.o src/texto/corrector.o \
              src/presenta/presentacion.o src/presenta/odp.o src/presenta/pptx.o

OBJETOS   = $(OBJ_COMUN) $(OBJ_TEXTO) $(OBJ_CALC) $(OBJ_PRESENTA) $(OBJ_LANZADOR) $(OBJ_PRUEBAS) tools/muestras.o
DEPS      = $(OBJETOS:.o=.d)

PROGRAMAS = mi_ofimatica$(EXE) mi_ofimatica_texto$(EXE) mi_ofimatica_calc$(EXE) mi_ofimatica_presenta$(EXE)

all: $(PROGRAMAS)

$(LIBCOMUN): $(OBJ_COMUN)
	ar rcs $@ $^

mi_ofimatica$(EXE): $(OBJ_LANZADOR) $(RES_LANZADOR) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

mi_ofimatica_texto$(EXE): $(OBJ_TEXTO) $(RES_TEXTO) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

mi_ofimatica_calc$(EXE): $(OBJ_CALC) $(RES_CALC) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

mi_ofimatica_presenta$(EXE): $(OBJ_PRESENTA) $(RES_PRESENTA) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

tests/bin/pruebas$(EXE): $(OBJ_PRUEBAS) $(MODELOS) $(LIBCOMUN)
	@mkdir -p tests/bin
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS_PRUEBAS)

tools/muestras$(EXE): tools/muestras.o $(MODELOS) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS_PRUEBAS)

test: tests/bin/pruebas$(EXE)
	./tests/bin/pruebas$(EXE)

# Compila todo de nuevo en un solo paso, sin tocar los .o normales.
SAN = -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1
asan:
	@mkdir -p tests/bin
	$(CXX) -std=c++17 $(SAN) -Isrc/comun $(FLTK_CXX) -o tests/bin/pruebas_asan \
		$(OBJ_PRUEBAS:.o=.cpp) $(MODELOS:.o=.cpp) $(COMUN) $(LIBS)
	UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./tests/bin/pruebas_asan

%.o: %.cpp
	@echo "  CXX $<"
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJETOS) $(DEPS) $(LIBCOMUN) datos/windows/*.o $(PROGRAMAS) tests/bin/pruebas$(EXE) tests/bin/pruebas_asan tools/muestras$(EXE)
	rm -rf dist/estatico

# ---- instalacion y paquetes -------------------------------------------------

VERSION ?= 0.9.0
PREFIX  ?= /usr/local
BINDIR   = $(DESTDIR)$(PREFIX)/bin
APPDIR   = $(DESTDIR)$(PREFIX)/share/applications
ICONDIR  = $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps
DOCDIR   = $(DESTDIR)$(PREFIX)/share/doc/mi-ofimatica

install: all
	install -d $(BINDIR) $(APPDIR) $(ICONDIR) $(DOCDIR)
	install -m 755 $(PROGRAMAS) $(BINDIR)/
	install -m 644 datos/*.desktop $(APPDIR)/
	install -m 644 datos/iconos/*.svg $(ICONDIR)/
	install -m 644 docs/manual.md $(DOCDIR)/
	@echo "Instalado en $(DESTDIR)$(PREFIX). Para que el menu y el administrador de"
	@echo "archivos lo vean ya:  update-desktop-database $(PREFIX)/share/applications"

uninstall:
	rm -f $(addprefix $(BINDIR)/,$(PROGRAMAS))
	rm -f $(APPDIR)/mi-ofimatica*.desktop $(ICONDIR)/mi-ofimatica*.svg
	rm -rf $(DOCDIR)

dist:
	@mkdir -p dist
	git archive --prefix=mi-ofimatica-$(VERSION)/ -o dist/mi-ofimatica-$(VERSION).tar.gz HEAD
	@echo "dist/mi-ofimatica-$(VERSION).tar.gz (lo que esta commiteado)"

# FLTK y la biblioteca de C++ van dentro del binario; X11, cairo, pango y
# fontconfig siguen siendo del sistema (estan en cualquier escritorio). Para que
# funcione en distros viejas, compilar en la mas vieja que se quiera soportar
# (por ejemplo Debian estable): glibc solo es compatible hacia adelante.
LIBS_ESTATICAS = $(shell $(FLTK_CONFIG) --use-images --ldstaticflags) -lz -ldl -pthread -static-libstdc++ -static-libgcc

estatico: $(OBJ_LANZADOR) $(OBJ_TEXTO) $(OBJ_CALC) $(OBJ_PRESENTA) $(LIBCOMUN)
	@mkdir -p dist/estatico
	$(CXX) $(LDFLAGS) -o dist/estatico/mi_ofimatica $(OBJ_LANZADOR) $(LIBCOMUN) $(LIBS_ESTATICAS)
	$(CXX) $(LDFLAGS) -o dist/estatico/mi_ofimatica_texto $(OBJ_TEXTO) $(LIBCOMUN) $(LIBS_ESTATICAS)
	$(CXX) $(LDFLAGS) -o dist/estatico/mi_ofimatica_calc $(OBJ_CALC) $(LIBCOMUN) $(LIBS_ESTATICAS)
	$(CXX) $(LDFLAGS) -o dist/estatico/mi_ofimatica_presenta $(OBJ_PRESENTA) $(LIBCOMUN) $(LIBS_ESTATICAS)
	@ls -la dist/estatico

# Con -MMD cada .o genera un .d que lista los .h de los que depende,
# asi que al editar un encabezado se recompila lo que lo usa.
-include $(DEPS)

.PHONY: asan all clean test install uninstall dist estatico
