#include <cstdio>
#include <cstring>
#include <FL/Fl.H>
#include "calculo.h"
#include "impresion_calc.h"
#include "estilo.h"
#include "medicion.h"
#include "plataforma.h"

int main(int argc, char** argv) {
    plataforma::argumentosUtf8(argc, argv);
    // mi_ofimatica_calc --pdf entrada.ods salida.pdf  (la primera hoja, sin ventana)
    if (argc == 4 && std::strcmp(argv[1], "--pdf") == 0) {
        Libro libro;
        libro.regional = Regional::delSistema();
        std::string error;
        if (!Calculo::cargarEn(argv[2], libro, error) || !impresion_calc::exportarPdfA(libro, 0, argv[3], error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        return 0;
    }
    estilo_visual::aplicar(estilo_visual::CALC);
    Calculo hoja(880, 560, "Mi Hoja de Cálculo");
    hoja.mostrar();
    if (!hoja.ofrecerRecuperacion() && argc > 1) hoja.abrir(argv[argc - 1]);
    medirArranqueSiSePide();
    return Fl::run();
}
