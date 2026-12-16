#include "editor.h"
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <FL/filename.H>
#include <cstdlib>
#include <fstream>

Editor::Editor(int w, int h, const char* titulo)
    : rutaActual_(""), tituloBase_(titulo), cargando_(false) {
    window_ = new Fl_Window(w, h);
    window_->callback(cb_salir, this);  // la X de la ventana tambien pregunta por cambios

    menu_ = new Fl_Menu_Bar(0, 0, w, 25);
    menu_->add("Archivo/Nuevo",        FL_COMMAND + 'n',             cb_nuevo,       this);
    menu_->add("Archivo/Abrir",        FL_COMMAND + 'o',             cb_abrir,       this);
    menu_->add("Archivo/Guardar",      FL_COMMAND + 's',             cb_guardar,     this);
    menu_->add("Archivo/Guardar como", FL_COMMAND + FL_SHIFT + 's',  cb_guardarComo, this, FL_MENU_DIVIDER);
    menu_->add("Archivo/Salir",        FL_COMMAND + 'q',             cb_salir,       this);

    buffer_ = new Fl_Text_Buffer();
    buffer_->add_modify_callback(cb_modificado, this);
    textEditor_ = new Fl_Text_Editor(0, 25, w, h - 25);
    textEditor_->buffer(buffer_);

    window_->resizable(textEditor_);
    window_->end();
    actualizarTitulo();
}

Editor::~Editor() {
    buffer_->remove_modify_callback(cb_modificado, this);
    delete window_;   // destruye menu_ y textEditor_ (el editor se desengancha del buffer)
    delete buffer_;   // el buffer es nuestro: Fl_Text_Editor no lo libera
}

void Editor::mostrar(int argc, char** argv) {
    window_->show(argc, argv);
}

// ---- callbacks estaticos -------------------------------------------------

void Editor::cb_nuevo(Fl_Widget*, void* v)       { static_cast<Editor*>(v)->nuevo(); }
void Editor::cb_abrir(Fl_Widget*, void* v)       { static_cast<Editor*>(v)->abrir(); }
void Editor::cb_guardar(Fl_Widget*, void* v)     { static_cast<Editor*>(v)->guardar(); }
void Editor::cb_guardarComo(Fl_Widget*, void* v) { static_cast<Editor*>(v)->guardarComo(); }

void Editor::cb_salir(Fl_Widget*, void* v) {
    // Escape tambien dispara el callback de la ventana; no queremos cerrar por eso.
    if (Fl::event() == FL_SHORTCUT && Fl::event_key() == FL_Escape) return;
    static_cast<Editor*>(v)->salir();
}

void Editor::cb_modificado(int, int nInserted, int nDeleted, int, const char*, void* v) {
    Editor* e = static_cast<Editor*>(v);
    if (e->cargando_) return;
    if ((nInserted || nDeleted) && !e->documento_.modificado()) {
        e->documento_.setModificado(true);
        e->actualizarTitulo();
    }
}

// ---- acciones --------------------------------------------------------------

void Editor::nuevo() {
    if (!confirmarDescartar()) return;
    ponerTexto("");
    rutaActual_.clear();
    documento_.setContenido("");
    documento_.setModificado(false);
    actualizarTitulo();
}

void Editor::abrir() {
    if (!confirmarDescartar()) return;
    const char* f = fl_file_chooser("Abrir archivo", "*", rutaActual_.c_str());
    if (!f) return;
    std::string ruta = f;  // el puntero de fl_file_chooser es un buffer interno reutilizado
    if (documento_.abrir(ruta)) {
        ponerTexto(documento_.contenido().c_str());
        rutaActual_ = ruta;
        documento_.setModificado(false);
        actualizarTitulo();
    } else {
        fl_alert("No se pudo abrir el archivo:\n%s", ruta.c_str());
    }
}

bool Editor::guardar() {
    if (rutaActual_.empty()) return guardarComo();
    if (!escribirEn(rutaActual_)) return false;
    actualizarTitulo();
    return true;
}

bool Editor::guardarComo() {
    const char* f = fl_file_chooser("Guardar como", "*", rutaActual_.c_str());
    if (!f) return false;
    std::string ruta = f;

    if (ruta != rutaActual_ && std::ifstream(ruta).good()) {
        if (fl_choice("El archivo ya existe:\n%s\n\n¿Quieres reemplazarlo?",
                      "Cancelar", "Reemplazar", 0, ruta.c_str()) != 1)
            return false;
    }
    if (!escribirEn(ruta)) return false;
    rutaActual_ = ruta;
    actualizarTitulo();
    return true;
}

void Editor::salir() {
    if (confirmarDescartar()) window_->hide();
}

// ---- ayudantes -------------------------------------------------------------

bool Editor::escribirEn(const std::string& ruta) {
    char* texto = buffer_->text();       // copia nueva: hay que liberarla con free()
    documento_.setContenido(texto);
    free(texto);
    if (!documento_.guardar(ruta)) {
        fl_alert("No se pudo guardar el archivo:\n%s", ruta.c_str());
        return false;                    // modificado() sigue en true: no se pierde el aviso
    }
    return true;
}

bool Editor::confirmarDescartar() {
    if (!documento_.modificado()) return true;
    int r = fl_choice("El documento tiene cambios sin guardar.",
                      "Cancelar", "Guardar", "Descartar");
    if (r == 1) return guardar();        // si guardar se cancela o falla, no seguimos
    return r == 2;
}

void Editor::ponerTexto(const char* texto) {
    cargando_ = true;                    // reemplazar el contenido no es una edicion del usuario
    buffer_->text(texto);
    cargando_ = false;
}

void Editor::actualizarTitulo() {
    std::string nombre = rutaActual_.empty() ? "Sin título" : fl_filename_name(rutaActual_.c_str());
    tituloVentana_ = std::string(documento_.modificado() ? "*" : "") + nombre + " - " + tituloBase_;
    window_->label(tituloVentana_.c_str());
}
