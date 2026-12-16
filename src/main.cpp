#include <FL/Fl.H>
#include "editor.h"

int main(int argc, char** argv) {
    Editor editor(800, 600, "Mi Ofimatica");
    editor.mostrar(argc, argv);
    return Fl::run();
}