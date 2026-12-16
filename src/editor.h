#ifndef EDITOR_H
#define EDITOR_H

#include <string>
#include <FL/Fl_Window.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Menu_Bar.H>
#include "documento.h"

class Editor {
public:
    Editor(int w, int h, const char* titulo);
    ~Editor();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    Fl_Text_Editor* textEditor_;
    Fl_Text_Buffer* buffer_;
    Documento documento_;
    std::string rutaActual_;
    std::string tituloBase_;
    std::string tituloVentana_;  // FLTK guarda el puntero, debe vivir mientras exista la ventana
    bool cargando_;              // true mientras cambiamos el buffer por codigo (no cuenta como edicion)

    static void cb_nuevo(Fl_Widget*, void*);
    static void cb_abrir(Fl_Widget*, void*);
    static void cb_guardar(Fl_Widget*, void*);
    static void cb_guardarComo(Fl_Widget*, void*);
    static void cb_salir(Fl_Widget*, void*);
    static void cb_modificado(int pos, int nInserted, int nDeleted,
                              int nRestyled, const char* deleted, void* v);

    void nuevo();
    void abrir();
    bool guardar();
    bool guardarComo();
    void salir();

    bool escribirEn(const std::string& ruta);
    bool confirmarDescartar();   // false si el usuario cancela
    void ponerTexto(const char* texto);
    void actualizarTitulo();
};

#endif
