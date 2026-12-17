#include <FL/Fl.H>
#include "editor.h"
#include "medicion.h"

int main(int argc, char** argv) {
    Editor editor(800, 560, "Mi Texto");
    editor.mostrar(argc, argv);
    if (!editor.ofrecerRecuperacion() && argc > 1) editor.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}
