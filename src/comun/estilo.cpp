#include "estilo.h"
#include <cstring>
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Tooltip.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>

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

void aplicar(Modulo m) {
    Fl::scheme("gleam");
    // un gris un poco mas claro que el de FLTK: se lee mejor en pantallas viejas (TN, poco contraste)
    Fl::background(236, 236, 236);
    Fl::set_color(FL_SELECTION_COLOR, 52, 101, 164);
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
