#include "calculo.h"
#include <cstring>
#include <FL/Fl.H>
#include <FL/fl_ask.H>
#include "archivo.h"

int EntradaFormula::handle(int e) {
    if (e == FL_KEYBOARD) {
        int dentro = Fl::event_state(FL_CTRL | FL_ALT | FL_META);
        if (!dentro) {
            switch (Fl::event_key()) {
                case FL_Enter:
                case FL_KP_Enter: if (alConfirmar) alConfirmar(1, 0); return 1;
                case FL_Down:     if (alConfirmar) alConfirmar(1, 0); return 1;
                case FL_Up:       if (alConfirmar) alConfirmar(-1, 0); return 1;
                case FL_Tab:      if (alConfirmar) alConfirmar(0, (Fl::event_state() & FL_SHIFT) ? -1 : 1); return 1;
                case FL_Escape:   if (alCancelar) alCancelar(); return 1;
            }
        }
    }
    return Fl_Input::handle(e);
}

Calculo::Calculo(int w, int h, const char* titulo) : editando_(false) {
    window_ = new Fl_Window(w, h);

    menu_ = new Fl_Menu_Bar(0, 0, w, 25);

    etiquetaCelda_ = new Fl_Box(0, 25, 60, 25, "A1");
    etiquetaCelda_->box(FL_THIN_DOWN_BOX);
    etiquetaCelda_->labelfont(FL_HELVETICA_BOLD);

    entrada_ = new EntradaFormula(60, 25, w - 60, 25);
    entrada_->when(FL_WHEN_CHANGED);
    entrada_->callback(cb_cambio, this);

    tabla_ = new VistaTabla(0, 50, w, h - 50, &hoja_);

    window_->resizable(tabla_);
    window_->end();

    auto cargarCsv = [this](const std::string& ruta, std::string& err) {
        std::string csv;
        if (!archivo::leer(ruta, csv)) { err = "No se pudo leer el archivo."; return false; }
        editando_ = false;
        int perdidas = hoja_.deCsv(0, csv);
        tabla_->seleccionar(0, 0);
        actualizarBarra();
        tabla_->redraw();
        if (perdidas > 0)
            err = "Este archivo es más grande que la hoja. " + std::to_string(perdidas) +
                  " celdas con datos no caben y se perderán si guardas.";
        return true;
    };
    auto guardarCsv = [this](const std::string& ruta, std::string& err) {
        if (!archivo::escribir(ruta, hoja_.aCsv(0))) { err = "No se pudo escribir (¿disco lleno o sin permiso?)."; return false; }
        return true;
    };
    std::vector<FormatoArchivo> formatos = {{"Valores separados por comas", "csv", cargarCsv, guardarCsv}};
    gestor_.reset(new GestorArchivo(window_, titulo, "calc", formatos, [this]() {
        editando_ = false;
        hoja_.vaciar();
        tabla_->seleccionar(0, 0);
        actualizarBarra();
        tabla_->redraw();
    }));
    // guardar: primero se confirma lo que haya a medio escribir en la barra
    gestor_->antesDeGuardar([this]() { confirmarEdicion(); });
    gestor_->agregarMenuArchivo(menu_);
    gestor_->agregarSalir(menu_);

    tabla_->alMover   = [this](int f, int c) { irA(f, c); };
    tabla_->alEditar  = [this]() { empezarEdicion(true); };
    tabla_->alEscribir = [this]() { empezarEdicion(false); };
    tabla_->alBorrar  = [this]() { borrarCelda(); };
    entrada_->alConfirmar = [this](int df, int dc) {
        int f = tabla_->filaSel(), c = tabla_->colSel();
        irA(f + df, c + dc);
        tabla_->take_focus();
    };
    entrada_->alCancelar = [this]() { cancelarEdicion(); };

    actualizarBarra();
}

Calculo::~Calculo() {
    delete window_;   // destruye menu_, barra y tabla antes que hoja_ (la tabla la lee al dibujar)
}

void Calculo::mostrar(int argc, char** argv) {
    (void)argc; (void)argv;   // los argumentos son archivos, no opciones de FLTK
    window_->show();
    tabla_->take_focus();
}

// Lo que escribe el usuario en la barra: desde ese momento hay cambios sin confirmar.
void Calculo::cb_cambio(Fl_Widget*, void* v) {
    Calculo* c = static_cast<Calculo*>(v);
    c->editando_ = true;
    c->gestor_->marcarModificado();
}

void Calculo::irA(int fila, int col) {
    confirmarEdicion();   // si habia algo a medio escribir, se queda en la celda de donde sales
    tabla_->seleccionar(fila, col);
    actualizarBarra();
}

void Calculo::confirmarEdicion() {
    if (!editando_) return;
    editando_ = false;
    int f = tabla_->filaSel(), c = tabla_->colSel();
    std::string nuevo = entrada_->value();
    if (nuevo != hoja_.crudo(0, f, c)) {
        hoja_.poner(0, f, c, nuevo);
        tabla_->redraw();
    }
}

void Calculo::cancelarEdicion() {
    editando_ = false;
    actualizarBarra();
    tabla_->take_focus();
}

void Calculo::borrarCelda() {
    int f = tabla_->filaSel(), c = tabla_->colSel();
    if (hoja_.crudo(0, f, c).empty()) return;
    hoja_.poner(0, f, c, "");
    gestor_->marcarModificado();
    actualizarBarra();
    tabla_->redraw();
}

void Calculo::actualizarBarra() {
    int f = tabla_->filaSel(), c = tabla_->colSel();
    etiquetaCelda_->copy_label(Libro::nombreCelda(f, c).c_str());
    entrada_->value(hoja_.crudo(0, f, c).c_str());
}

void Calculo::empezarEdicion(bool conservarTexto) {
    if (!conservarTexto) entrada_->value("");
    entrada_->take_focus();
    entrada_->insert_position(static_cast<int>(std::strlen(entrada_->value())));
}
