#include "dialogo_ortografia.h"
#include <FL/Fl.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <algorithm>
#include <cstdlib>
#include "corrector.h"
#include "doc_texto.h"

DialogoOrtografia::DialogoOrtografia(AreaTexto* vista, Ortografia* orto,
                                     std::function<void(int, int, const std::string&)> reemplazar)
    : vista_(vista), orto_(orto), reemplazar_(std::move(reemplazar)) {
    ventana_ = new Fl_Window(470, 262, "Revisar ortografía");
    contexto_ = new Fl_Output(10, 25, 450, 25, "No está en el diccionario:");
    contexto_->align(FL_ALIGN_TOP_LEFT);
    cambio_ = new Fl_Input(10, 75, 310, 25, "Cambiar por:");
    cambio_->align(FL_ALIGN_TOP_LEFT);
    lista_ = new Fl_Hold_Browser(10, 125, 310, 127, "Sugerencias:");
    lista_->align(FL_ALIGN_TOP_LEFT);
    lista_->callback(cb_lista, this);
    lista_->when(FL_WHEN_CHANGED | FL_WHEN_RELEASE_ALWAYS);   // al elegir, y al soltar (doble clic)
    // & marca la letra para Alt (Alt+C cambia, Alt+O omite...)
    const char* etiquetas[] = {"&Cambiar", "Cambiar &todas", "&Omitir", "O&mitir todas", "&Agregar al diccionario"};
    for (int i = 0; i < 5; i++) {
        botones_[i] = i == 0 ? new Fl_Return_Button(330, 75 + 30 * i, 130, 25, etiquetas[i])
                             : new Fl_Button(330, 75 + 30 * i, 130, 25, etiquetas[i]);
        botones_[i]->callback(cb_boton);   // sin dato: argument() y user_data() son lo mismo
        botones_[i]->argument(i);
    }
    Fl_Button* cerrar = new Fl_Button(330, 227, 130, 25, "Cerrar");
    cerrar->callback(cb_cerrar, this);
    ventana_->end();
    ventana_->set_non_modal();
    ventana_->callback(cb_cerrar, this);   // la X y Esc
}

DialogoOrtografia::~DialogoOrtografia() { delete ventana_; }

void DialogoOrtografia::mostrar() {
    if (!orto_->cargar()) {
        fl_alert("%s", orto_->error().c_str());
        return;
    }
    orto_->retener(true);
    Fl_Text_Buffer* b = vista_->buffer();
    int s0, s1;
    inicio_ = b->selection_position(&s0, &s1) && s0 != s1 ? s0 : vista_->insert_position();
    // si el cursor esta a mitad de una palabra, se empieza por esa palabra
    int ls = b->line_start(inicio_);
    char* t = b->text_range(ls, b->line_end(inicio_));
    std::string linea(t);
    free(t);
    size_t a, z;
    if (corrector::palabraEn(linea, static_cast<size_t>(inicio_ - ls), a, z)) inicio_ = ls + static_cast<int>(a);
    vuelta_ = false;
    pos_ = inicio_;
    errores_ = 0;
    ini_ = fin_ = -1;
    ventana_->hotspot(vista_->window());
    ventana_->show();
    buscarSiguiente();
}

void DialogoOrtografia::buscarSiguiente() {
    Fl_Text_Buffer* b = vista_->buffer();
    int ini, fin;
    std::string p;
    if (!vuelta_) {
        if (orto_->siguienteError(pos_, b->length(), ini, fin, p)) {
            ini_ = ini; fin_ = fin; palabra_ = p;
            errores_++;
            mostrarError();
            return;
        }
        vuelta_ = true;   // llego al final: sigue desde el principio
        pos_ = 0;
    }
    if (pos_ < inicio_ && orto_->siguienteError(pos_, inicio_, ini, fin, p)) {
        ini_ = ini; fin_ = fin; palabra_ = p;
        errores_++;
        mostrarError();
        return;
    }
    terminar(true);
}

void DialogoOrtografia::mostrarError() {
    Fl_Text_Buffer* b = vista_->buffer();
    b->select(ini_, fin_);
    vista_->insert_position(fin_);
    vista_->show_insert_position();

    // la frase alrededor, con la palabra entre comillas
    int ls = b->line_start(ini_), le = b->line_end(fin_);
    int a = std::max(ls, ini_ - 45), z = std::min(le, fin_ + 45);
    while (a > ls && (static_cast<unsigned char>(b->byte_at(a)) & 0xC0) == 0x80) a--;   // no cortar una letra
    while (z < le && (static_cast<unsigned char>(b->byte_at(z)) & 0xC0) == 0x80) z++;
    char* antes = b->text_range(a, ini_);
    char* despues = b->text_range(fin_, z);
    std::string c = std::string(a > ls ? "\xE2\x80\xA6" : "") + antes + "\xC2\xAB" + palabra_ + "\xC2\xBB" + despues +
                    (z < le ? "\xE2\x80\xA6" : "");
    free(antes);
    free(despues);
    std::replace(c.begin(), c.end(), '\t', ' ');
    std::replace(c.begin(), c.end(), estilo::CELDA, ' ');
    contexto_->value(c.c_str());
    contexto_->insert_position(0);

    sugerencias_ = orto_->sugerencias(palabra_);
    lista_->clear();
    for (const std::string& s : sugerencias_) lista_->add(s.c_str());
    if (sugerencias_.empty()) {
        lista_->add("(sin sugerencias)");
        lista_->deactivate();
        cambio_->value(palabra_.c_str());
    } else {
        lista_->activate();
        lista_->select(1);
        cambio_->value(sugerencias_[0].c_str());
    }
    cambio_->take_focus();
    cambio_->insert_position(0, cambio_->size());
}

void DialogoOrtografia::terminar(bool avisar) {
    ventana_->hide();
    ini_ = fin_ = -1;
    orto_->retener(false);
    vista_->take_focus();
    if (avisar)
        fl_message(errores_ ? "Terminó la revisión de ortografía." : "No se encontraron errores de ortografía.");
}

bool DialogoOrtografia::sigueAhi() const {
    Fl_Text_Buffer* b = vista_->buffer();
    if (ini_ < 0 || fin_ > b->length()) return false;
    char* t = b->text_range(ini_, fin_);
    bool igual = palabra_ == t;
    free(t);
    return igual;
}

void DialogoOrtografia::desplazarInicio(int pos, int diferencia) {
    if (pos < inicio_) inicio_ += diferencia;
}

void DialogoOrtografia::hacer(Accion accion) {
    if (ini_ < 0) return;
    if (!sigueAhi()) {   // el texto se cambio a mano: se busca de nuevo desde ahi
        pos_ = std::min(ini_, vista_->buffer()->length());
        buscarSiguiente();
        return;
    }
    std::string nuevo = cambio_->value();
    bool cambia = !nuevo.empty() && nuevo != palabra_;
    int dif = static_cast<int>(nuevo.size()) - static_cast<int>(palabra_.size());
    pos_ = fin_;
    switch (accion) {
        case CAMBIAR:
            if (!cambia) break;
            reemplazar_(ini_, fin_, nuevo);
            desplazarInicio(ini_, dif);
            pos_ = ini_ + static_cast<int>(nuevo.size());
            break;
        case CAMBIAR_TODAS: {
            if (!cambia) break;
            char* t = vista_->buffer()->text();
            std::string todo(t);
            free(t);
            std::vector<size_t> ap = corrector::apariciones(todo, palabra_);
            // de atras hacia adelante: las posiciones de las anteriores no cambian
            for (auto it = ap.rbegin(); it != ap.rend(); ++it)
                reemplazar_(static_cast<int>(*it), static_cast<int>(*it + palabra_.size()), nuevo);
            int antesDelError = 0, antesDelInicio = 0;
            for (size_t a : ap) {
                if (static_cast<int>(a) < ini_) antesDelError++;
                if (static_cast<int>(a) < inicio_) antesDelInicio++;
            }
            inicio_ += antesDelInicio * dif;
            pos_ = ini_ + antesDelError * dif + static_cast<int>(nuevo.size());
            break;
        }
        case OMITIR: break;
        case OMITIR_TODAS: orto_->agregar(palabra_, false); break;
        case AGREGAR: orto_->agregar(palabra_, true); break;
    }
    buscarSiguiente();
}

void DialogoOrtografia::cb_boton(Fl_Widget* w, void* v) {
    (void)v;
    static_cast<DialogoOrtografia*>(w->window()->user_data())->hacer(static_cast<Accion>(w->argument()));
}

void DialogoOrtografia::cb_lista(Fl_Widget*, void* v) {
    DialogoOrtografia* d = static_cast<DialogoOrtografia*>(v);
    int i = d->lista_->value();
    if (i < 1 || i > static_cast<int>(d->sugerencias_.size())) return;
    d->cambio_->value(d->sugerencias_[i - 1].c_str());
    if (Fl::event() == FL_RELEASE && Fl::event_clicks()) d->hacer(CAMBIAR);   // doble clic: cambiar de una vez
}

void DialogoOrtografia::cb_cerrar(Fl_Widget*, void* v) { static_cast<DialogoOrtografia*>(v)->terminar(false); }
