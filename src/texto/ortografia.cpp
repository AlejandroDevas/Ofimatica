#include "ortografia.h"
#include <cstdlib>
#include <FL/Fl.H>
#include <algorithm>
#include <cctype>
#include <string>
#include "archivo.h"
#include "config.h"
#include "doc_texto.h"

Ortografia::Ortografia(Fl_Text_Display* vista, Fl_Text_Buffer* estilos) : vista_(vista), estilos_(estilos) {}

Ortografia::~Ortografia() { Fl::remove_timeout(cb_trabajar, this); }

bool Ortografia::activar() {
    if (hunspell_.cargado()) return true;
    if (!hunspell_.cargar(Config::global().texto("texto.diccionario"), error_)) return false;
    revisarTodo();
    return true;
}

void Ortografia::desactivar() {
    Fl::remove_timeout(cb_trabajar, this);
    pendienteIni_ = pendienteFin_ = -1;
    hunspell_.descargar();
    marcar(0, estilos_->length(), false);
}

void Ortografia::revisarTodo() {
    if (!hunspell_.cargado()) return;
    pendiente(0, estilos_->length());
}

void Ortografia::cambio(int pos, int nInsertados) {
    if (!hunspell_.cargado()) return;
    Fl_Text_Buffer* b = vista_->buffer();
    pendiente(b->line_start(pos), b->line_end(std::min(pos + nInsertados, b->length())));
}

void Ortografia::pendiente(int ini, int fin) {
    if (pendienteIni_ < 0) { pendienteIni_ = ini; pendienteFin_ = fin; }
    else { pendienteIni_ = std::min(pendienteIni_, ini); pendienteFin_ = std::max(pendienteFin_, fin); }
    Fl::remove_timeout(cb_trabajar, this);
    Fl::add_timeout(0.3, cb_trabajar, this);   // espera a que el usuario deje de escribir
}

// Revisa un trozo (unos 4 KB) y vuelve a programarse si falta mas.
void Ortografia::cb_trabajar(void* v) {
    Ortografia* o = static_cast<Ortografia*>(v);
    if (!o->hunspell_.cargado() || o->pendienteIni_ < 0) return;
    Fl_Text_Buffer* b = o->vista_->buffer();
    int largo = b->length();
    int ini = std::min(o->pendienteIni_, largo), fin = std::min(o->pendienteFin_, largo);
    int corte = std::min(fin, ini + 4096);
    if (corte < fin) corte = b->line_end(corte);   // no cortar a mitad de palabra
    o->revisarRango(ini, corte);
    if (corte >= fin) o->pendienteIni_ = o->pendienteFin_ = -1;
    else { o->pendienteIni_ = corte; Fl::add_timeout(0.01, cb_trabajar, o); }
}

void Ortografia::revisarRango(int ini, int fin) {
    Fl_Text_Buffer* b = vista_->buffer();
    // lineas enteras: asi no se corta una palabra y se borran las marcas viejas del tramo
    ini = b->line_start(ini);
    fin = b->line_end(fin);
    if (fin <= ini) return;
    char* t = b->text_range(ini, fin);
    std::string texto(t);
    free(t);
    marcar(ini, fin, false);
    corrector::palabras(texto, [&](size_t a, size_t z) {
        if (!hunspell_.bien(texto.substr(a, z - a))) marcar(ini + static_cast<int>(a), ini + static_cast<int>(z), true);
    });
}

void Ortografia::marcar(int ini, int fin, bool error) {
    if (ini >= fin) return;
    char* s = estilos_->text_range(ini, fin);
    bool cambio = false;
    for (int k = 0; k < fin - ini; k++) {
        char n = estilo::conOrtografia(s[k], error);
        if (n != s[k]) { s[k] = n; cambio = true; }
    }
    if (cambio) {
        estilos_->replace(ini, fin, s);
        vista_->redisplay_range(ini, fin);
    }
    free(s);
}
