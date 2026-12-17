#include <FL/Fl.H>
#include "medicion.h"
#include "editor.h"

int main(int argc, char** argv) {
    Editor editor(800, 600, "Mi Ofimatica");
    editor.mostrar(argc, argv);
    if (argc > 1) editor.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}