CXX = g++
CXXFLAGS = -march=x86-64 -mtune=generic -O2 -Wall -Isrc/comun -Isrc/calc -MMD -MP $(shell fltk-config --cxxflags)
LDFLAGS = $(shell fltk-config --ldflags)

# Codigo compartido por todos los modulos
COMUN = src/comun/documento.cpp src/comun/gestor_archivo.cpp

# Un programa por modulo: nombre del ejecutable y sus fuentes propias
TEXTO = src/texto/main.cpp src/texto/editor.cpp
CALC = src/calc/main.cpp src/calc/calculo.cpp src/calc/vista_tabla.cpp src/calc/hoja.cpp

OBJ_COMUN = $(COMUN:.cpp=.o)
OBJ_TEXTO = $(TEXTO:.cpp=.o)
OBJ_CALC = $(CALC:.cpp=.o)
OBJETOS = $(OBJ_COMUN) $(OBJ_TEXTO) $(OBJ_CALC)
DEPS = $(OBJETOS:.o=.d)

PROGRAMAS = mi_ofimatica_texto mi_ofimatica_calc

all: $(PROGRAMAS)

mi_ofimatica_texto: $(OBJ_TEXTO) $(OBJ_COMUN)
	$(CXX) -o $@ $^ $(LDFLAGS)

mi_ofimatica_calc: $(OBJ_CALC) $(OBJ_COMUN)
	$(CXX) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJETOS) $(DEPS) $(PROGRAMAS) mi_ofimatica

# Con -MMD cada .o genera un .d que lista los .h de los que depende,
# asi que al editar un encabezado se recompila lo que lo usa.
-include $(DEPS)

.PHONY: all clean
