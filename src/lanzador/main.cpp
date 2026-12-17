// mi_ofimatica: pantalla de inicio. Abre cada programa en su propio proceso y se
// cierra (en un equipo con 2 GB no tiene sentido que quede abierta).
//
//   mi_ofimatica                 muestra la pantalla de inicio
//   mi_ofimatica archivo.ods     abre el archivo con el programa que corresponde
#include <cstdio>
#include <string>
#include <vector>
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include "archivo.h"
#include "config.h"
#include "estilo.h"
#include "medicion.h"
#include "plataforma.h"

namespace {

// gris fijo: FL_DARK3 se aclara cuando el tema cambia el color de fondo
const Fl_Color GRIS = 0x60606000;

std::string dirPropio() { return archivo::directorio(plataforma::rutaEjecutable()); }

// Que programa abre cada extension.
const char* programaPara(const std::string& ruta) {
    std::string e = archivo::extension(ruta);
    if (e == "ods" || e == "ots" || e == "csv" || e == "xlsx") return "mi_ofimatica_calc";
    if (e == "odp" || e == "otp" || e == "pptx") return "mi_ofimatica_presenta";
    return "mi_ofimatica_texto";
}

// Reemplaza este proceso por el programa (primero el de la misma carpeta, luego el PATH).
void ejecutar(const char* programa, const std::string& ruta) {
#ifdef _WIN32
    std::string exe = std::string(programa) + ".exe";
#else
    std::string exe = programa;
#endif
    std::string junto = dirPropio() + "/" + exe;
    std::vector<std::string> args = {exe};
    if (!ruta.empty()) args.push_back(ruta);
    Fl::flush();
    if (archivo::existe(junto)) plataforma::reemplazarPor(junto, args);
    plataforma::reemplazarPor(exe, args);
    fl_alert("No se encontró el programa %s.", programa);
}

// Boton grande con un dibujo del color del programa a la izquierda.
class BotonModulo : public Fl_Button {
public:
    BotonModulo(int x, int y, int w, int h, const char* titulo, const char* detalle, estilo_visual::Modulo m)
        : Fl_Button(x, y, w, h), titulo_(titulo), detalle_(detalle), m_(m) {
        box(FL_FLAT_BOX);
        color(FL_WHITE);
        down_color(fl_color_average(estilo_visual::colorDe(m), FL_WHITE, 0.2f));
        visible_focus(1);
    }
    void draw() override {
        Fl_Color fondo = value() ? down_color() : (Fl::belowmouse() == this ? fl_rgb_color(244, 246, 250) : FL_WHITE);
        fl_color(fondo);
        fl_rectf(x(), y(), w(), h());
        fl_color(FL_LIGHT1);
        fl_rect(x(), y(), w(), h());
        fl_color(estilo_visual::colorDe(m_));
        fl_rectf(x() + 14, y() + (h() - 40) / 2, 40, 40);
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA_BOLD, 22);
        const char* letra = m_ == estilo_visual::TEXTO ? "T" : (m_ == estilo_visual::CALC ? "C" : "P");
        fl_draw(letra, x() + 14, y() + (h() - 40) / 2, 40, 40, FL_ALIGN_CENTER);
        fl_color(FL_BLACK);
        fl_font(FL_HELVETICA_BOLD, 16);
        fl_draw(titulo_, x() + 70, y() + h() / 2 - 3);
        fl_color(GRIS);
        fl_font(FL_HELVETICA, 12);
        fl_draw(detalle_, x() + 70, y() + h() / 2 + 15);
        if (Fl::focus() == this) draw_focus();
    }
    int handle(int e) override {
        if (e == FL_ENTER || e == FL_LEAVE) { redraw(); return 1; }
        return Fl_Button::handle(e);
    }

private:
    const char* titulo_;
    const char* detalle_;
    estilo_visual::Modulo m_;
};

std::vector<std::string> recientes;

}  // namespace

int main(int argc, char** argv) {
    plataforma::argumentosUtf8(argc, argv);
    if (argc > 1 && argv[argc - 1][0] != '-') {   // abrir un archivo: ir directo al programa
        std::string ruta = argv[argc - 1];
        ejecutar(programaPara(ruta), ruta);
        return 1;
    }
    estilo_visual::aplicar(estilo_visual::LANZADOR);

    Fl_Window ventana(460, 440, "Mi Ofimática");
    if (estilo_visual::contraste() == estilo_visual::NORMAL) ventana.color(fl_rgb_color(246, 246, 246));
    Fl_Box titulo(20, 12, 420, 34, "Mi Ofimática");
    titulo.labelfont(FL_HELVETICA_BOLD);
    titulo.labelsize(22);
    titulo.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    Fl_Box sub(20, 42, 420, 20, "¿Qué quieres crear?");
    sub.labelsize(13);
    sub.labelcolor(estilo_visual::tenue());
    sub.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);

    BotonModulo bTexto(20, 70, 420, 58, "Documento de texto", "Cartas, tareas, informes (ODT, DOCX, Markdown)", estilo_visual::TEXTO);
    BotonModulo bCalc(20, 134, 420, 58, "Hoja de cálculo", "Cuentas, listas, presupuestos (ODS, CSV, XLSX)", estilo_visual::CALC);
    BotonModulo bPresenta(20, 198, 420, 58, "Presentación", "Diapositivas para exponer (ODP, PDF)", estilo_visual::PRESENTA);
    bTexto.callback([](Fl_Widget*, void*) { ejecutar("mi_ofimatica_texto", ""); });
    bCalc.callback([](Fl_Widget*, void*) { ejecutar("mi_ofimatica_calc", ""); });
    bPresenta.callback([](Fl_Widget*, void*) { ejecutar("mi_ofimatica_presenta", ""); });
    bTexto.shortcut('1');
    bCalc.shortcut('2');
    bPresenta.shortcut('3');

    Fl_Box tRec(20, 266, 300, 20, "Abiertos hace poco");
    tRec.labelfont(FL_HELVETICA_BOLD);
    tRec.labelsize(13);
    tRec.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    Fl_Hold_Browser lista(20, 288, 420, 104);
    lista.textsize(13);
    for (const std::string& r : Config::global().recientes()) {
        if (!archivo::existe(r)) continue;
        recientes.push_back(r);
        std::string linea = archivo::nombre(r) + "\t@C" + std::to_string(estilo_visual::tenue()) + "@." + archivo::directorio(r);
        lista.add(linea.c_str());
    }
    static int columnas[] = {190, 0};
    lista.column_widths(columnas);
    if (recientes.empty()) lista.add("@i@C39(todavía no hay archivos recientes)");
    lista.callback([](Fl_Widget* w, void*) {
        Fl_Hold_Browser* b = static_cast<Fl_Hold_Browser*>(w);
        int i = b->value();
        // doble clic o Enter
        if (i >= 1 && i <= static_cast<int>(recientes.size()) && (Fl::event_clicks() > 0 || Fl::event_key() == FL_Enter))
            ejecutar(programaPara(recientes[i - 1]), recientes[i - 1]);
    });
    lista.when(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY_ALWAYS);

    Fl_Button abrir(20, 402, 150, 28, "Abrir archivo...");
    abrir.callback([](Fl_Widget*, void*) {
        std::string dir = Config::global().texto("general.ultimo_dir", "");
        const char* r = fl_file_chooser("Abrir", "Documentos (*.{odt,docx,md,txt,ods,csv,xlsx,odp,pptx})\tTodos los archivos (*)", dir.c_str());
        if (r) ejecutar(programaPara(r), r);
    });
    Fl_Button acces(180, 402, 130, 28, "Accesibilidad...");
    acces.callback([](Fl_Widget*, void*) { estilo_visual::dialogoAccesibilidad(); });
    Fl_Button salir(360, 402, 80, 28, "Salir");
    salir.callback([](Fl_Widget* w, void*) { w->window()->hide(); });
    ventana.end();
    estilo_visual::ajustarVentana(&ventana);
    ventana.show();
    bTexto.take_focus();
    medirArranqueSiSePide();
    return Fl::run();
}
