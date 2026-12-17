#include "estilo.h"
#include <algorithm>
#include <cstring>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Return_Button.H>
#include "config.h"
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Tooltip.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>
#if !defined(_WIN32) && !defined(__APPLE__)
#include <fontconfig/fontconfig.h>
#endif

namespace estilo_visual {

Fl_Color colorDe(Modulo m) {
    switch (m) {
        case TEXTO: return fl_rgb_color(41, 98, 186);
        case CALC: return fl_rgb_color(33, 140, 72);
        case PRESENTA: return fl_rgb_color(214, 98, 31);
        default: return fl_rgb_color(110, 72, 170);
    }
}

namespace {

// Icono de 32x32 dibujado por codigo (sin archivos): una hoja blanca con la
// esquina doblada sobre un cuadrado del color del programa, y un dibujo
// distinto para cada uno (lineas, cuadricula, rectangulo).
unsigned char pixeles[32 * 32 * 4];

void punto(int x, int y, unsigned char r, unsigned char g, unsigned char b) {
    if (x < 0 || y < 0 || x >= 32 || y >= 32) return;
    unsigned char* p = pixeles + (y * 32 + x) * 4;
    p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
}

Fl_RGB_Image* crearIcono(Modulo m) {
    std::memset(pixeles, 0, sizeof pixeles);
    unsigned char r, g, b;
    Fl::get_color(colorDe(m), r, g, b);
    for (int y = 2; y < 30; y++)
        for (int x = 2; x < 30; x++) {
            bool esquina = (x < 4 || x > 27) && (y < 4 || y > 27);   // esquinas redondeadas
            if (!esquina) punto(x, y, r, g, b);
        }
    for (int y = 6; y < 26; y++)               // hoja blanca
        for (int x = 9; x < 23; x++)
            if (!(x > 18 && y < 6 + (x - 18))) punto(x, y, 255, 255, 255);
    for (int x = 19; x < 23; x++) punto(x, 6 + (x - 19), 200, 200, 200);   // doblez
    switch (m) {
        case TEXTO:
            for (int y = 10; y < 24; y += 3)
                for (int x = 11; x < (y == 22 ? 17 : 21); x++) punto(x, y, r, g, b);
            break;
        case CALC:
            for (int y = 10; y <= 23; y++)
                for (int x = 11; x <= 20; x++)
                    if ((y - 10) % 4 == 0 || (x - 11) % 3 == 0) punto(x, y, r, g, b);
            break;
        case PRESENTA:
            for (int y = 11; y < 19; y++)
                for (int x = 11; x < 21; x++) punto(x, y, r, g, b);
            for (int x = 11; x < 21; x++) punto(x, 21, r, g, b);
            break;
        default:
            for (int k = 0; k < 4; k++)
                for (int y = 0; y < 4; y++)
                    for (int x = 0; x < 4; x++) punto(11 + (k % 2) * 6 + x, 10 + (k / 2) * 7 + y, r, g, b);
            break;
    }
    return new Fl_RGB_Image(pixeles, 32, 32, 4);
}

}  // namespace

Contraste contraste() {
    int c = Config::global().entero("general.contraste", NORMAL);
    return c == ALTO_CLARO || c == ALTO_OSCURO ? static_cast<Contraste>(c) : NORMAL;
}

int escala() { return std::max(100, std::min(200, Config::global().entero("general.escala", 100))); }

namespace {
Contraste contrasteActual = NORMAL;   // el que esta aplicado
}

Contraste contrasteAplicado() { return contrasteActual; }

Fl_Color tenue() { return contrasteActual == NORMAL ? fl_rgb_color(96, 96, 96) : FL_FOREGROUND_COLOR; }

void aplicarAccesibilidad(int escalaPorciento, Contraste c) {
    contrasteActual = c;
    switch (c) {
        case NORMAL:
            Fl::scheme("gleam");
            // un gris un poco mas claro que el de FLTK: se lee mejor en pantallas viejas (TN, poco contraste)
            Fl::background(236, 236, 236);
            Fl::background2(255, 255, 255);
            Fl::foreground(0, 0, 0);
            Fl::set_color(FL_SELECTION_COLOR, 52, 101, 164);
            break;
        case ALTO_CLARO:
            // blanco y negro puros; "base" dibuja los bordes con lineas, que se ven mejor que los degradados
            Fl::scheme("base");
            Fl::background(255, 255, 255);
            Fl::background2(255, 255, 255);
            Fl::foreground(0, 0, 0);
            Fl::set_color(FL_SELECTION_COLOR, 0, 0, 160);
            break;
        case ALTO_OSCURO:
            Fl::scheme("base");
            Fl::background(0, 0, 0);
            Fl::background2(0, 0, 0);
            Fl::foreground(255, 255, 255);
            Fl::set_color(FL_SELECTION_COLOR, 255, 220, 0);   // amarillo: el texto elegido va en negro
            break;
    }
    Fl_Tooltip::color(c == ALTO_OSCURO ? FL_BLACK : fl_rgb_color(255, 255, 225));
    Fl_Tooltip::textcolor(c == ALTO_OSCURO ? FL_WHITE : FL_BLACK);
    float f = std::max(100, std::min(200, escalaPorciento)) / 100.0f;
    for (int i = 0; i < Fl::screen_count(); i++) Fl::screen_scale(i, f);
    Fl::redraw();
}

void ajustarVentana(Fl_Window* w) {
    int X, Y, W, H;
    Fl::screen_work_area(X, Y, W, H);   // en unidades de FLTK (ya divididas por la escala)
    int ancho = std::min(w->w(), W - 10), alto = std::min(w->h(), H - 40);
    if (ancho != w->w() || alto != w->h()) w->size(std::max(200, ancho), std::max(150, alto));
}

void dialogoAccesibilidad() {
    Fl_Window d(400, 170, "Accesibilidad");
    Fl_Choice tam(190, 20, 190, 28, "Tamaño de la interfaz:");
    const int pasos[] = {100, 125, 150, 175, 200};
    for (int p : pasos) tam.add((std::to_string(p) + " %").c_str());
    int actual = escala();
    tam.value(0);
    for (int i = 0; i < 5; i++) if (pasos[i] <= actual) tam.value(i);
    Fl_Choice con(190, 58, 190, 28, "Contraste:");
    con.add("Normal");
    con.add("Alto (fondo blanco)");
    con.add("Alto (fondo negro)");
    con.value(contraste());
    Fl_Box nota(20, 92, 360, 30, "Vale para todos los programas de Mi Ofimática.");
    nota.labelsize(12);
    nota.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    Fl_Button cancelar(190, 128, 90, 28, "Cancelar");
    Fl_Return_Button aceptar(290, 128, 90, 28, "Aceptar");
    int r = 0;
    cancelar.callback([](Fl_Widget* w, void* v) { *static_cast<int*>(v) = 1; w->window()->hide(); }, &r);
    aceptar.callback([](Fl_Widget* w, void* v) { *static_cast<int*>(v) = 2; w->window()->hide(); }, &r);
    d.end();
    d.set_modal();
    d.show();
    while (d.shown()) Fl::wait();
    if (r != 2) return;
    int e = pasos[std::max(0, tam.value())];
    Contraste c = static_cast<Contraste>(std::max(0, con.value()));
    Config::global().ponerEntero("general.escala", e);
    Config::global().ponerEntero("general.contraste", c);
    aplicarAccesibilidad(e, c);
}

void aplicar(Modulo m) {
    // FLTK con Xft y sin pango no inicia fontconfig, y fontconfig avisa en la terminal
#if !defined(_WIN32) && !defined(__APPLE__)
    FcInit();
#endif
    aplicarAccesibilidad(escala(), contraste());
    Fl_Tooltip::size(12);
    Fl_Tooltip::delay(0.6f);

    fl_yes = "Sí";
    fl_no = "No";
    fl_ok = "Aceptar";
    fl_cancel = "Cancelar";
    fl_close = "Cerrar";
    fl_message_title_default("Mi Ofimática");

    Fl_File_Chooser::add_favorites_label = "Agregar a favoritos";
    Fl_File_Chooser::all_files_label = "Todos los archivos (*)";
    Fl_File_Chooser::custom_filter_label = "Filtro personalizado";
    Fl_File_Chooser::existing_file_label = "Ese archivo ya existe. ¿Reemplazarlo?";
    Fl_File_Chooser::favorites_label = "Favoritos";
    Fl_File_Chooser::filename_label = "Nombre:";
    Fl_File_Chooser::filesystems_label = "Discos";
    Fl_File_Chooser::manage_favorites_label = "Organizar favoritos";
    Fl_File_Chooser::new_directory_label = "Nombre de la carpeta nueva:";
    Fl_File_Chooser::new_directory_tooltip = "Crear una carpeta";
    Fl_File_Chooser::preview_label = "Vista previa";
    Fl_File_Chooser::save_label = "Guardar";
    Fl_File_Chooser::show_label = "Mostrar:";
    Fl_File_Chooser::hidden_label = "Mostrar archivos ocultos";

    static Fl_RGB_Image* icono = crearIcono(m);
    Fl_Window::default_icon(icono);
}

}  // namespace estilo_visual
