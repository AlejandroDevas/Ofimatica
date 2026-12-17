#include "gestor_archivo.h"
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/fl_ask.H>
#include <FL/filename.H>
#include <fstream>

GestorArchivo::GestorArchivo(Fl_Window* ventana, const std::string& tituloBase,
                             const std::string& filtro, ObtenerTexto obtener, PonerTexto poner)
    : ventana_(ventana), tituloBase_(tituloBase), filtro_(filtro),
      obtener_(std::move(obtener)), poner_(std::move(poner)) {
    ventana_->callback(cb_salir, this);  // la X de la ventana tambien pregunta por cambios
    actualizarTitulo();
}

void GestorArchivo::agregarMenuArchivo(Fl_Menu_Bar* menu) {
    menu->add("Archivo/Nuevo",        FL_COMMAND + 'n',            cb_nuevo,       this);
    menu->add("Archivo/Abrir",        FL_COMMAND + 'o',            cb_abrir,       this);
    menu->add("Archivo/Guardar",      FL_COMMAND + 's',            cb_guardar,     this);
    menu->add("Archivo/Guardar como", FL_COMMAND + FL_SHIFT + 's', cb_guardarComo, this, FL_MENU_DIVIDER);
    menu->add("Archivo/Salir",        FL_COMMAND + 'q',            cb_salir,       this);
}

// ---- callbacks estaticos -------------------------------------------------

void GestorArchivo::cb_nuevo(Fl_Widget*, void* v)       { static_cast<GestorArchivo*>(v)->nuevo(); }
void GestorArchivo::cb_abrir(Fl_Widget*, void* v)       { static_cast<GestorArchivo*>(v)->abrir(); }
void GestorArchivo::cb_guardar(Fl_Widget*, void* v)     { static_cast<GestorArchivo*>(v)->guardar(); }
void GestorArchivo::cb_guardarComo(Fl_Widget*, void* v) { static_cast<GestorArchivo*>(v)->guardarComo(); }

void GestorArchivo::cb_salir(Fl_Widget*, void* v) {
    // Escape tambien dispara el callback de la ventana; no queremos cerrar por eso.
    if (Fl::event() == FL_SHORTCUT && Fl::event_key() == FL_Escape) return;
    static_cast<GestorArchivo*>(v)->salir();
}

// ---- acciones --------------------------------------------------------------

void GestorArchivo::marcarModificado() {
    if (documento_.modificado()) return;
    documento_.setModificado(true);
    actualizarTitulo();
}

void GestorArchivo::nuevo() {
    if (!confirmarDescartar()) return;
    poner_("");
    rutaActual_.clear();
    documento_.setContenido("");
    documento_.setModificado(false);
    actualizarTitulo();
}

void GestorArchivo::abrir() {
    if (!confirmarDescartar()) return;
    const char* f = fl_file_chooser("Abrir archivo", filtro_.c_str(), rutaActual_.c_str());
    if (!f) return;
    abrirRuta(f);   // copia el texto: el puntero de fl_file_chooser es un buffer interno reutilizado
}

bool GestorArchivo::abrirRuta(const std::string& ruta) {
    if (!documento_.abrir(ruta)) {
        fl_alert("No se pudo abrir el archivo:\n%s", ruta.c_str());
        return false;
    }
    poner_(documento_.contenido());
    rutaActual_ = ruta;
    documento_.setModificado(false);
    actualizarTitulo();
    return true;
}

bool GestorArchivo::guardar() {
    if (rutaActual_.empty()) return guardarComo();
    if (!escribirEn(rutaActual_)) return false;
    actualizarTitulo();
    return true;
}

bool GestorArchivo::guardarComo() {
    const char* f = fl_file_chooser("Guardar como", filtro_.c_str(), rutaActual_.c_str());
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

void GestorArchivo::salir() {
    if (confirmarDescartar()) ventana_->hide();
}

// ---- ayudantes -------------------------------------------------------------

bool GestorArchivo::escribirEn(const std::string& ruta) {
    documento_.setContenido(obtener_());
    if (!documento_.guardar(ruta)) {
        fl_alert("No se pudo guardar el archivo:\n%s", ruta.c_str());
        return false;                    // modificado() sigue en true: no se pierde el aviso
    }
    return true;
}

bool GestorArchivo::confirmarDescartar() {
    if (!documento_.modificado()) return true;
    int r = fl_choice("El documento tiene cambios sin guardar.",
                      "Cancelar", "Guardar", "Descartar");
    if (r == 1) return guardar();        // si guardar se cancela o falla, no seguimos
    return r == 2;
}

void GestorArchivo::actualizarTitulo() {
    std::string nombre = rutaActual_.empty() ? "Sin título" : fl_filename_name(rutaActual_.c_str());
    tituloVentana_ = std::string(documento_.modificado() ? "*" : "") + nombre + " - " + tituloBase_;
    ventana_->label(tituloVentana_.c_str());
}
