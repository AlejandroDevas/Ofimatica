#include <FL/Fl.H>
#include "calculo.h"

int main(int argc, char** argv) {
    Calculo hoja(880, 540, "Mi Hoja de Cálculo");
    hoja.mostrar(argc, argv);
    return Fl::run();
}
