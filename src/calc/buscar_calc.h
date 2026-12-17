#ifndef BUSCAR_CALC_H
#define BUSCAR_CALC_H

#include <functional>
#include <string>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Window.H>
#include "busqueda.h"

// Ventana de Buscar / Reemplazar de la hoja (no modal). El trabajo lo hace
// Calculo a traves de los callbacks.
class DialogoBuscarCalc {
public:
    DialogoBuscarCalc();
    ~DialogoBuscarCalc();

    void mostrar(bool conReemplazo, Fl_Window* sobre);
    busqueda::Opciones opciones() const;
    std::string reemplazo() const { return reemplazar_->value(); }
    bool hayBusqueda() const { return buscar_->size() > 0; }

    std::function<void(bool atras)> alBuscar;
    std::function<void()> alReemplazar;
    std::function<void()> alReemplazarTodo;

private:
    Fl_Window* ventana_;
    Fl_Input* buscar_;
    Fl_Input* reemplazar_;
    Fl_Check_Button *mayusculas_, *entera_, *formulas_, *hojas_;
    Fl_Button *bReemplazar_, *bTodo_;
};

#endif
