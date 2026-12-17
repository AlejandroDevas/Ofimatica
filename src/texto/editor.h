#ifndef EDITOR_H
#define EDITOR_H

#include <memory>
#include <FL/Fl_Window.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Menu_Bar.H>
#include "gestor_archivo.h"

// Modulo de texto plano. Solo se ocupa de la ventana y del area de texto;
// abrir, guardar y avisos de cambios los resuelve GestorArchivo.
class Editor {
public:
    Editor(int w, int h, const char* titulo);
    ~Editor();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    Fl_Text_Editor* textEditor_;
    Fl_Text_Buffer* buffer_;
    std::unique_ptr<GestorArchivo> gestor_;
    bool cargando_;   // true mientras cambiamos el buffer por codigo (no cuenta como edicion)

    static void cb_modificado(int pos, int nInserted, int nDeleted,
                              int nRestyled, const char* deleted, void* v);
};

#endif
