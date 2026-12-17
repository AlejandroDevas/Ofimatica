#ifndef EDITOR_H
#define EDITOR_H

#include <functional>
#include <memory>
#include <string>
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/Fl_Window.H>
#include "buscar.h"
#include "doc_texto.h"
#include "gestor_archivo.h"

// Area de texto que avisa cuando se mueve el cursor y hace zoom con Ctrl+rueda.
class AreaTexto : public Fl_Text_Editor {
public:
    AreaTexto(int x, int y, int w, int h) : Fl_Text_Editor(x, y, w, h) {}
    std::function<void()> alMoverCursor;
    std::function<void(int)> alZoom;   // +1 / -1
    int handle(int e) override;
};

class Ortografia;

// Modulo de texto. Se ocupa de la ventana, los menus, la barra de formato y el
// area de texto; abrir, guardar, recientes y autoguardado los resuelve GestorArchivo.
//
// El formato vive en un segundo buffer (estilos_) con un byte de estilo por cada
// byte de texto (ver doc_texto.h); Fl_Text_Display lo usa para dibujar.
class Editor {
public:
    Editor(int w, int h, const char* titulo);
    ~Editor();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

    DocTexto documento() const;
    void ponerDocumento(const DocTexto& d);

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    Fl_Group* barra_;
    Fl_Toggle_Button* bNegrita_;
    Fl_Toggle_Button* bCursiva_;
    Fl_Toggle_Button* bSubrayado_;
    Fl_Choice* tipoParrafo_;
    AreaTexto* textEditor_;
    Fl_Text_Buffer* buffer_;
    Fl_Text_Buffer* estilos_;
    Fl_Box* estado_;
    std::unique_ptr<GestorArchivo> gestor_;
    std::unique_ptr<DialogoBuscar> buscar_;
    std::unique_ptr<Ortografia> ortografia_;
    Fl_Text_Display::Style_Table_Entry tabla_[estilo::CANT_ESTILOS];

    bool cargando_;          // true mientras cambiamos el buffer por codigo (no cuenta como edicion)
    bool sinFormato_;        // lo que se inserta ahora va sin negrita/cursiva (viñetas)
    int bitsPendientes_;     // formato de lo proximo que se escriba
    int ultimaPos_ = -1;     // donde estaba el cursor la ultima vez
    int tipoLineaFinal_ = 0; // tipo elegido para la ultima linea cuando todavia esta vacia
    bool contarPalabras_;
    int palabras_;
    int fuente_, tamano_;
    std::string textoEstado_;

    static void cb_modificado(int pos, int nInserted, int nDeleted,
                              int nRestyled, const char* deleted, void* v);
    static void cb_estado(void* v);

    void crearMenus();
    void crearBarra(int w);
    void aplicarFuente();
    void cambiarTamano(int delta);   // 0 = volver al tamano normal
    void programarEstado();
    void actualizarEstado();
    void cursorMovido();
    void irALinea();

    // Formato
    void alternarBits(int bit);
    void ponerTipoParrafo(int tipo);
    void alternarLista();
    void rangoDeLineas(int& ini, int& fin) const;   // lineas tocadas por la seleccion o el cursor
    void normalizarLinea(int pos);                   // el parrafo toma el tipo de su primer caracter
    int tipoDeLinea(int pos, int excluirIni, int excluirFin) const;

    void imprimir();
    void exportarPdf();
};

#endif
