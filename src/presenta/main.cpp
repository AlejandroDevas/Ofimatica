#include <cstdio>
#include <cstring>
#include <FL/Fl.H>
#include <FL/Fl_Shared_Image.H>
#include "editor.h"
#include "formatos_presenta.h"
#include "archivo.h"
#include "estilo.h"
#include "medicion.h"
#include "plataforma.h"

int main(int argc, char** argv) {
    plataforma::argumentosUtf8(argc, argv);
    // mi_ofimatica_presenta --pdf entrada.(odp|pptx) salida.pdf  (sin ventana)
    if (argc == 4 && std::strcmp(argv[1], "--pdf") == 0) {
        fl_register_images();
        Presentacion p;
        std::string error;
        std::string aviso;
        bool pptx = archivo::extension(argv[2]) == "pptx";
        bool ok = pptx ? formatos::abrirPptx(argv[2], p, error, aviso) : formatos::abrirOdp(argv[2], p, error);
        if (!aviso.empty()) std::fprintf(stderr, "%s\n", aviso.c_str());
        if (ok && pptx) EditorPresenta::reducirImagenes(p);
        if (!ok || !EditorPresenta::exportarPdfA(p, argv[3], error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        return 0;
    }
    estilo_visual::aplicar(estilo_visual::PRESENTA);
    EditorPresenta ed(1000, 600, "Mis Presentaciones");
    ed.mostrar();
    if (!ed.ofrecerRecuperacion() && argc > 1) ed.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}
