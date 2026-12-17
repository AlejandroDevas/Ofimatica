#ifndef EDITOR_H
#define EDITOR_H

#include <functional>
#include <memory>
#include <string>
#include <FL/Fl_Box.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Window.H>
#include "buscar.h"
#include "gestor_archivo.h"

// Area de texto que avisa cuando se mueve el cursor y hace zoom con Ctrl+rueda.
class AreaTexto : public Fl_Text_Editor {
public:
    AreaTexto(int x, int y, int w, int h) : Fl_Text_Editor(x, y, w, h) {}
    std::function<void()> alMoverCursor;
    std::function<void(int)> alZoom;   // +1 / -1
    int handle(int e) override;
};

// Modulo de texto. Se ocupa de la ventana, los menus y el area de texto;
// abrir, guardar, recientes y autoguardado los resuelve GestorArchivo.
class Editor {
public:
    Editor(int w, int h, const char* titulo);
    ~Editor();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    AreaTexto* textEditor_;
    Fl_Text_Buffer* buffer_;
    Fl_Box* estado_;
    std::unique_ptr<GestorArchivo> gestor_;
    std::unique_ptr<DialogoBuscar> buscar_;
    bool cargando_;          // true mientras cambiamos el buffer por codigo (no cuenta como edicion)
    bool contarPalabras_;    // el texto cambio desde el ultimo conteo
    int palabras_;
    int fuente_, tamano_;
    std::string textoEstado_;

    static void cb_modificado(int pos, int nInserted, int nDeleted,
                              int nRestyled, const char* deleted, void* v);
    static void cb_estado(void* v);

    void crearMenus();
    void aplicarFuente();
    void cambiarTamano(int delta);   // 0 = volver al tamano normal
    void programarEstado();
    void actualizarEstado();
    void irALinea();
    void ponerTexto(const std::string& s);
    std::string sacarTexto() const;
};

#endif
