#include "buscar_calc.h"
#include <FL/Fl_Return_Button.H>

DialogoBuscarCalc::DialogoBuscarCalc() {
    ventana_ = new Fl_Window(440, 176, "Buscar");
    buscar_ = new Fl_Input(95, 10, 335, 25, "Buscar:");
    reemplazar_ = new Fl_Input(95, 40, 335, 25, "Reemplazar:");
    mayusculas_ = new Fl_Check_Button(95, 70, 180, 22, "Distinguir mayúsculas");
    entera_ = new Fl_Check_Button(280, 70, 150, 22, "Celda entera");
    formulas_ = new Fl_Check_Button(95, 94, 180, 22, "Buscar en las fórmulas");
    hojas_ = new Fl_Check_Button(280, 94, 150, 22, "Todas las hojas");
    formulas_->tooltip("Sin marcar se busca lo que se ve en la celda, y al reemplazar no se tocan las fórmulas.");
    Fl_Return_Button* bSig = new Fl_Return_Button(10, 142, 95, 25, "Siguiente");
    Fl_Button* bAnt = new Fl_Button(110, 142, 75, 25, "Anterior");
    bReemplazar_ = new Fl_Button(190, 142, 90, 25, "Reemplazar");
    bTodo_ = new Fl_Button(285, 142, 80, 25, "Todos");
    Fl_Button* bCerrar = new Fl_Button(370, 142, 60, 25, "Cerrar");
    ventana_->end();
    ventana_->set_non_modal();

    bSig->callback([](Fl_Widget*, void* v) { auto d = static_cast<DialogoBuscarCalc*>(v); if (d->alBuscar) d->alBuscar(false); }, this);
    bAnt->callback([](Fl_Widget*, void* v) { auto d = static_cast<DialogoBuscarCalc*>(v); if (d->alBuscar) d->alBuscar(true); }, this);
    bReemplazar_->callback([](Fl_Widget*, void* v) { auto d = static_cast<DialogoBuscarCalc*>(v); if (d->alReemplazar) d->alReemplazar(); }, this);
    bTodo_->callback([](Fl_Widget*, void* v) { auto d = static_cast<DialogoBuscarCalc*>(v); if (d->alReemplazarTodo) d->alReemplazarTodo(); }, this);
    bCerrar->callback([](Fl_Widget*, void* v) { static_cast<DialogoBuscarCalc*>(v)->ventana_->hide(); }, this);
    ventana_->callback([](Fl_Widget* w, void*) { w->hide(); });
}

DialogoBuscarCalc::~DialogoBuscarCalc() { delete ventana_; }

void DialogoBuscarCalc::mostrar(bool conReemplazo, Fl_Window* sobre) {
    if (conReemplazo) { reemplazar_->show(); bReemplazar_->show(); bTodo_->show(); ventana_->label("Reemplazar"); }
    else { reemplazar_->hide(); bReemplazar_->hide(); bTodo_->hide(); ventana_->label("Buscar"); }
    // sin el campo de reemplazo, lo de abajo sube para no dejar un hueco
    int sube = conReemplazo ? 0 : 30;
    mayusculas_->position(95, 70 - sube);
    entera_->position(280, 70 - sube);
    formulas_->position(95, 94 - sube);
    hojas_->position(280, 94 - sube);
    for (int i = 6; i < ventana_->children(); i++)   // los botones (despues de campos y casillas)
        ventana_->child(i)->position(ventana_->child(i)->x(), 142 - sube);
    ventana_->size(440, 176 - sube);
    if (!ventana_->shown()) ventana_->hotspot(sobre);
    ventana_->show();
    buscar_->take_focus();
    buscar_->insert_position(0, buscar_->size());
}

busqueda::Opciones DialogoBuscarCalc::opciones() const {
    busqueda::Opciones o;
    o.texto = buscar_->value();
    o.mayusculas = mayusculas_->value() != 0;
    o.celdaEntera = entera_->value() != 0;
    o.enFormulas = formulas_->value() != 0;
    o.todasLasHojas = hojas_->value() != 0;
    return o;
}
