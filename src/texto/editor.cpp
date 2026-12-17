#include "editor.h"
#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>
#include <cstdlib>

Editor::Editor(int w, int h, const char* titulo) : cargando_(false) {
    window_ = new Fl_Window(w, h);

    menu_ = new Fl_Menu_Bar(0, 0, w, 25);

    buffer_ = new Fl_Text_Buffer();
    buffer_->add_modify_callback(cb_modificado, this);
    textEditor_ = new Fl_Text_Editor(0, 25, w, h - 25);
    textEditor_->buffer(buffer_);

    window_->resizable(textEditor_);
    window_->end();

    gestor_.reset(new GestorArchivo(
        window_, titulo, "*",
        // sacar el texto del buffer (buffer_->text() es una copia nueva: hay que liberarla)
        [this]() {
            char* t = buffer_->text();
            std::string s(t);
            free(t);
            return s;
        },
        // cargar texto en el buffer: no es una edicion del usuario
        [this](const std::string& s) {
            cargando_ = true;
            buffer_->text(s.c_str());
            cargando_ = false;
        }));
    gestor_->agregarMenuArchivo(menu_);
}

Editor::~Editor() {
    buffer_->remove_modify_callback(cb_modificado, this);
    delete window_;   // destruye menu_ y textEditor_ (el editor se desengancha del buffer)
    delete buffer_;   // el buffer es nuestro: Fl_Text_Editor no lo libera
}

void Editor::mostrar(int argc, char** argv) {
    window_->show(argc, argv);
}

void Editor::cb_modificado(int, int nInserted, int nDeleted, int, const char*, void* v) {
    Editor* e = static_cast<Editor*>(v);
    if (e->cargando_ || !e->gestor_) return;
    if (nInserted || nDeleted) e->gestor_->marcarModificado();
}
