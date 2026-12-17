#include <FL/Fl.H>
#include <cstdio>
#include <cstring>
#include "archivo.h"
#include "editor.h"
#include "formatos_texto.h"
#include "impresion.h"
#include "estilo.h"
#include "medicion.h"
#include "plataforma.h"

// Uso:
//   mi_ofimatica_texto [archivo]
//   mi_ofimatica_texto --pdf entrada.(odt|md|txt|docx) salida.pdf
static int convertirAPdf(const char* entrada, const char* salida) {
    DocTexto d;
    std::string error, ext = archivo::extension(entrada);
    bool ok;
    if (ext == "odt") ok = formatos::abrirOdt(entrada, d, error);
    else if (ext == "docx") ok = formatos::abrirDocx(entrada, d, error);
    else {
        std::string datos;
        ok = archivo::leer(entrada, datos);
        if (!ok) error = "No se pudo leer el archivo.";
        else if (ext == "md") d = formatos::deMarkdown(datos);
        else d.ponerTextoPlano(datos);
    }
    if (ok) ok = impresion::exportarPdfA(d, FL_HELVETICA, salida, error);
    if (!ok) { std::fprintf(stderr, "Error: %s\n", error.c_str()); return 1; }
    return 0;
}

int main(int argc, char** argv) {
    plataforma::argumentosUtf8(argc, argv);
    if (argc == 4 && std::strcmp(argv[1], "--pdf") == 0) return convertirAPdf(argv[2], argv[3]);
    estilo_visual::aplicar(estilo_visual::TEXTO);
    Editor editor(800, 560, "Mi Texto");
    editor.mostrar(argc, argv);
    if (!editor.ofrecerRecuperacion() && argc > 1) editor.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}
