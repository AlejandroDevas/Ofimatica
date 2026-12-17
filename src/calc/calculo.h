#ifndef CALCULO_H
#define CALCULO_H

#include <functional>
#include <memory>
#include <FL/Fl_Box.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Window.H>
#include "gestor_archivo.h"
#include "libro.h"
#include "vista_tabla.h"

// Barra de formulas: Enter confirma y baja, Tab confirma y avanza, Esc cancela.
class EntradaFormula : public Fl_Input {
public:
    EntradaFormula(int x, int y, int w, int h) : Fl_Input(x, y, w, h) {}
    std::function<void(int, int)> alConfirmar;   // (filas, columnas) a moverse despues de confirmar
    std::function<void()> alCancelar;
    int handle(int e) override;
};

// Modulo de hoja de calculo. Solo se ocupa de la ventana y la edicion de celdas;
// abrir, guardar y avisos de cambios los resuelve GestorArchivo (guarda en CSV).
class Calculo {
public:
    Calculo(int w, int h, const char* titulo);
    ~Calculo();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    Fl_Box* etiquetaCelda_;
    EntradaFormula* entrada_;
    VistaTabla* tabla_;
    Libro hoja_;
    std::unique_ptr<GestorArchivo> gestor_;
    bool editando_;   // hay texto escrito en la barra que todavia no se confirmo

    static void cb_cambio(Fl_Widget*, void* v);

    void irA(int fila, int col);
    void confirmarEdicion();
    void cancelarEdicion();
    void borrarCelda();
    void actualizarBarra();
    void empezarEdicion(bool conservarTexto);
};

#endif
