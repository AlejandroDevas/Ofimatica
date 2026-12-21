#include "buscar.h"
#include "utf8.h"
#include <FL/Fl.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <cstdlib>
#include <cstring>
#include <strings.h>

DialogoBuscar::DialogoBuscar(AreaTexto* editor) : editor_(editor) {
    ventana_ = new Fl_Window(420, 130, "Buscar");
    buscar_ = new Fl_Input(95, 10, 315, 25, "Buscar:");
    reemplazar_ = new Fl_Input(95, 40, 315, 25, "Reemplazar:");
    mayusculas_ = new Fl_Check_Button(95, 68, 315, 22, "Distinguir mayúsculas");
    Fl_Return_Button* bSig = new Fl_Return_Button(10, 98, 95, 25, "Siguiente");
    Fl_Button* bAnt = new Fl_Button(110, 98, 70, 25, "Anterior");
    bReemplazar_ = new Fl_Button(185, 98, 85, 25, "Reemplazar");
    bTodo_ = new Fl_Button(275, 98, 70, 25, "Todos");
    Fl_Button* bCerrar = new Fl_Button(350, 98, 60, 25, "Cerrar");
    ventana_->end();
    ventana_->set_non_modal();

    bSig->callback(cb_siguiente, this);
    bAnt->callback(cb_anterior, this);
    bReemplazar_->callback(cb_reemplazar, this);
    bTodo_->callback(cb_todo, this);
    bCerrar->callback(cb_cerrar, this);
    ventana_->callback(cb_cerrar, this);
}

DialogoBuscar::~DialogoBuscar() { delete ventana_; }

void DialogoBuscar::mostrar(bool conReemplazo) {
    // Si hay texto seleccionado (de una sola linea) se usa como busqueda.
    Fl_Text_Buffer* b = editor_->buffer();
    if (b->selected()) {
        char* sel = b->selection_text();
        if (sel[0] && !std::strchr(sel, '\n')) buscar_->value(sel);
        free(sel);
    }
    if (conReemplazo) { reemplazar_->show(); bReemplazar_->show(); bTodo_->show(); ventana_->label("Reemplazar"); }
    else { reemplazar_->hide(); bReemplazar_->hide(); bTodo_->hide(); ventana_->label("Buscar"); }
    ventana_->hotspot(editor_->window());
    ventana_->show();
    buscar_->take_focus();
    buscar_->insert_position(0, buscar_->size());
}

bool DialogoBuscar::hayBusqueda() const { return buscar_->size() > 0; }

bool DialogoBuscar::siguiente(bool haciaAtras) {
    const char* que = buscar_->value();
    if (!que[0]) { mostrar(false); return false; }
    Fl_Text_Buffer* b = editor_->buffer();
    bool mayus = mayusculas_->value() != 0;
    int pos = editor_->insert_position(), encontrado = 0;
    bool ok;
    if (haciaAtras) {
        int ini, fin;
        if (b->selection_position(&ini, &fin)) pos = ini;
        ok = pos > 0 && b->search_backward(pos - 1, que, &encontrado, mayus);
        if (!ok) ok = b->search_backward(b->length(), que, &encontrado, mayus);   // dar la vuelta
    } else {
        ok = b->search_forward(pos, que, &encontrado, mayus);
        if (!ok) ok = b->search_forward(0, que, &encontrado, mayus);
    }
    if (!ok) {
        fl_message("No se encontró «%s».", que);
        return false;
    }
    int largo = static_cast<int>(std::strlen(que));
    b->select(encontrado, encontrado + largo);
    editor_->insert_position(haciaAtras ? encontrado : encontrado + largo);
    editor_->show_insert_position();
    return true;
}

void DialogoBuscar::reemplazar() {
    Fl_Text_Buffer* b = editor_->buffer();
    int ini, fin;
    // Si lo seleccionado es justo lo buscado, se reemplaza; si no, primero se busca.
    if (b->selection_position(&ini, &fin)) {
        char* sel = b->selection_text();
        bool coincide = mayusculas_->value() ? std::strcmp(sel, buscar_->value()) == 0
                                             : utf8::igualesSinMayusculas(sel, buscar_->value());   // con tildes: ACCIÓN = acción
        free(sel);
        if (coincide) {
            b->replace_selection(reemplazar_->value());
            editor_->insert_position(ini + static_cast<int>(std::strlen(reemplazar_->value())));
        }
    }
    siguiente();
}

void DialogoBuscar::reemplazarTodo() {
    const char* que = buscar_->value();
    if (!que[0]) return;
    Fl_Text_Buffer* b = editor_->buffer();
    const char* por = reemplazar_->value();
    int largoQue = static_cast<int>(std::strlen(que)), largoPor = static_cast<int>(std::strlen(por));
    int pos = 0, encontrado, cuantos = 0;
    bool mayus = mayusculas_->value() != 0;
    while (b->search_forward(pos, que, &encontrado, mayus)) {
        b->replace(encontrado, encontrado + largoQue, por);
        pos = encontrado + largoPor;
        cuantos++;
    }
    fl_message(cuantos ? "Se reemplazaron %d coincidencias." : "No se encontró nada que reemplazar.", cuantos);
}

void DialogoBuscar::cb_siguiente(Fl_Widget*, void* v) { static_cast<DialogoBuscar*>(v)->siguiente(false); }
void DialogoBuscar::cb_anterior(Fl_Widget*, void* v) { static_cast<DialogoBuscar*>(v)->siguiente(true); }
void DialogoBuscar::cb_reemplazar(Fl_Widget*, void* v) { static_cast<DialogoBuscar*>(v)->reemplazar(); }
void DialogoBuscar::cb_todo(Fl_Widget*, void* v) { static_cast<DialogoBuscar*>(v)->reemplazarTodo(); }
void DialogoBuscar::cb_cerrar(Fl_Widget*, void* v) {
    DialogoBuscar* d = static_cast<DialogoBuscar*>(v);
    d->ventana_->hide();
    d->editor_->take_focus();
}
