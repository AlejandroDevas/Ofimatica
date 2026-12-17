#include <FL/Fl.H>
#include "medicion.h"
#include "calculo.h"

int main(int argc, char** argv) {
    Calculo hoja(880, 540, "Mi Hoja de Cálculo");
    hoja.mostrar(argc, argv);
    if (!hoja.ofrecerRecuperacion() && argc > 1) hoja.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}
