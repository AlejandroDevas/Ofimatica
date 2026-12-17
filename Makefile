# Mi Ofimatica - suite ligera para computadoras viejas.
#
#   make            compila todos los programas
#   make test       compila y corre las pruebas (no necesitan pantalla)
#   make OPT=-Os    compila optimizando tamano en vez de velocidad
#
# -march=x86-64 a proposito: el AMD C-60 no tiene SSE4.1 ni AVX, asi que
# nunca usar -march=native en la maquina de desarrollo.

CXX      ?= g++
OPT      ?= -O2
# De fltk-config solo tomamos rutas y definiciones: sus otras banderas son las
# de compilacion de la distro (-g, -flto...) e inflan los binarios.
FLTK_CXX := $(filter -I% -D%,$(shell fltk-config --use-images --cxxflags))
CXXFLAGS  = -std=c++17 -march=x86-64 -mtune=generic $(OPT) -Wall -Wextra -MMD -MP -Isrc/comun $(FLTK_CXX)
LDFLAGS  ?= -s -Wl,--as-needed
LIBS      = $(shell fltk-config --use-images --ldflags) -lz -ldl

# Codigo compartido por todos los modulos (biblioteca estatica: cada programa
# solo enlaza los objetos que usa).
COMUN     = $(wildcard src/comun/*.cpp)
LIBCOMUN  = src/comun/libcomun.a

TEXTO     = $(wildcard src/texto/*.cpp)
CALC      = $(wildcard src/calc/*.cpp)
PRESENTA  = $(wildcard src/presenta/*.cpp)

OBJ_COMUN = $(COMUN:.cpp=.o)
OBJ_TEXTO = $(TEXTO:.cpp=.o)
OBJ_CALC  = $(CALC:.cpp=.o)
OBJ_PRESENTA = $(PRESENTA:.cpp=.o)

# Pruebas: un solo ejecutable con todas las pruebas. Solo enlazan los modelos
# (codigo sin FLTK), por eso la lista de objetos de cada modulo es explicita.
PRUEBAS     = $(wildcard tests/*.cpp)
OBJ_PRUEBAS = $(PRUEBAS:.cpp=.o)
MODELOS     = src/calc/formula.o src/calc/libro.o src/calc/ods.o src/calc/xlsx.o src/texto/doc_texto.o src/texto/odt.o src/texto/markdown.o src/texto/docx.o \
              src/presenta/presentacion.o src/presenta/odp.o

OBJETOS   = $(OBJ_COMUN) $(OBJ_TEXTO) $(OBJ_CALC) $(OBJ_PRESENTA) $(OBJ_PRUEBAS)
DEPS      = $(OBJETOS:.o=.d)

PROGRAMAS = mi_ofimatica_texto mi_ofimatica_calc mi_ofimatica_presenta

all: $(PROGRAMAS)

$(LIBCOMUN): $(OBJ_COMUN)
	ar rcs $@ $^

mi_ofimatica_texto: $(OBJ_TEXTO) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

mi_ofimatica_calc: $(OBJ_CALC) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

mi_ofimatica_presenta: $(OBJ_PRESENTA) $(LIBCOMUN)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

tests/bin/pruebas: $(OBJ_PRUEBAS) $(MODELOS) $(LIBCOMUN)
	@mkdir -p tests/bin
	$(CXX) $(LDFLAGS) -o $@ $^ -lz

test: tests/bin/pruebas
	./tests/bin/pruebas

%.o: %.cpp
	@echo "  CXX $<"
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJETOS) $(DEPS) $(LIBCOMUN) $(PROGRAMAS) tests/bin/pruebas

# Con -MMD cada .o genera un .d que lista los .h de los que depende,
# asi que al editar un encabezado se recompila lo que lo usa.
-include $(DEPS)

.PHONY: all clean test
