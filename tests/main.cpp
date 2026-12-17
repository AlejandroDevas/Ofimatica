#include <cstring>
#include "prueba.h"

// Uso: pruebas [filtro]   (solo corre las pruebas cuyo nombre contiene el filtro)
int main(int argc, char** argv) {
    const char* filtro = argc > 1 ? argv[1] : "";
    int corridas = 0;
    for (auto& c : prueba::casos()) {
        if (!std::strstr(c.nombre, filtro)) continue;
        int antes = prueba::fallos();
        c.fn();
        corridas++;
        if (prueba::fallos() != antes) std::cerr << "  en: " << c.nombre << "\n";
    }
    std::cout << corridas << " pruebas, " << prueba::chequeos() << " chequeos, "
              << prueba::fallos() << " fallos\n";
    return prueba::fallos() ? 1 : 0;
}
