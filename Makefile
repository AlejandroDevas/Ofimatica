CXX = g++
CXXFLAGS = -march=x86-64 -mtune=generic -O2 -Wall -Isrc -MMD -MP $(shell fltk-config --cxxflags)
LDFLAGS = $(shell fltk-config --ldflags)

TARGET = mi_ofimatica
SOURCES = src/main.cpp src/editor.cpp src/documento.cpp
OBJECTS = $(SOURCES:.cpp=.o)
DEPS = $(OBJECTS:.o=.d)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(DEPS) $(TARGET)

# Con -MMD cada .o genera un .d que lista los .h de los que depende,
# asi que al editar un encabezado se recompila lo que lo usa.
-include $(DEPS)

.PHONY: all clean
