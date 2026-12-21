#include "ortografia.h"
#include <cstdlib>
#include <FL/Fl.H>
#include <algorithm>
#include <cctype>
#include <string>
#include "archivo.h"
#include "config.h"
#include "doc_texto.h"

Ortografia::Ortografia(AreaTexto* vista, Fl_Text_Buffer* estilos) : vista_(vista), estilos_(estilos) {}

Ortografia::~Ortografia() { Fl::remove_timeout(cb_trabajar, this); }

bool Ortografia::cargar() {
    if (hunspell_.cargado()) return true;
    if (!hunspell_.cargar(Config::global().texto("texto.diccionario"), error_)) return false;
    std::string datos;
    if (archivo::leer(rutaDiccionario(), datos))
        for (const std::string& p : corrector::palabrasDelDiccionario(datos)) hunspell_.agregar(p);
    for (const std::string& p : omitidas_) hunspell_.agregar(p);
    cache_.clear();
    return true;
}

bool Ortografia::activar() {
    if (!cargar()) return false;
    marcando_ = true;
    revisarTodo();
    return true;
}

void Ortografia::desactivar() {
    Fl::remove_timeout(cb_trabajar, this);
    pendienteIni_ = pendienteFin_ = -1;
    marcando_ = false;
    marcar(0, estilos_->length(), false);
    if (!retenido_) { hunspell_.descargar(); cache_.clear(); }
}

void Ortografia::retener(bool si) {
    retenido_ = si;
    if (!si && !marcando_) { hunspell_.descargar(); cache_.clear(); }
}

bool Ortografia::bien(const std::string& palabra) const {
    auto it = cache_.find(palabra);
    if (it != cache_.end()) return it->second;
    bool b = hunspell_.bien(palabra);
    if (cache_.size() > 50000) cache_.clear();   // tope de memoria
    cache_.emplace(palabra, b);
    return b;
}

// Por tramos de lineas enteras (asi ninguna palabra queda cortada).
bool Ortografia::siguienteError(int desde, int hasta, int& ini, int& fin, std::string& palabra) const {
    if (!hunspell_.cargado()) return false;
    Fl_Text_Buffer* b = vista_->buffer();
    hasta = std::min(hasta, b->length());
    int tramo = b->line_start(std::clamp(desde, 0, b->length()));
    while (tramo < hasta) {
        int corte = b->line_end(std::min(hasta, tramo + 65536));
        char* t = b->text_range(tramo, corte);
        std::string texto(t);
        free(t);
        size_t a, z;
        size_t d = desde > tramo ? static_cast<size_t>(desde - tramo) : 0;
        if (corrector::siguienteError(texto, d, [this](const std::string& p) { return bien(p); }, a, z) &&
            tramo + static_cast<int>(a) < hasta) {
            ini = tramo + static_cast<int>(a);
            fin = tramo + static_cast<int>(z);
            palabra = texto.substr(a, z - a);
            return true;
        }
        tramo = corte + 1;
    }
    return false;
}

void Ortografia::revisarTodo() {
    if (!marcando_) return;
    pendiente(0, estilos_->length());
}

void Ortografia::cambio(int pos, int nInsertados) {
    if (!marcando_) return;
    Fl_Text_Buffer* b = vista_->buffer();
    pendiente(b->line_start(pos), b->line_end(std::min(pos + nInsertados, b->length())));
}

std::string Ortografia::rutaDiccionario() { return archivo::dirConfig() + "/diccionario_personal.txt"; }

bool Ortografia::errorEn(int pos, int& ini, int& fin, std::string& palabra) const {
    if (!marcando_ || !hunspell_.cargado()) return false;   // solo sobre lo que se ve subrayado
    Fl_Text_Buffer* b = vista_->buffer();
    int li = b->line_start(pos), lf = b->line_end(pos);
    char* t = b->text_range(li, lf);
    std::string linea(t);
    free(t);
    size_t a, z;
    if (!corrector::palabraEn(linea, static_cast<size_t>(pos - li), a, z)) return false;
    palabra = linea.substr(a, z - a);
    if (bien(palabra)) return false;
    ini = li + static_cast<int>(a);
    fin = li + static_cast<int>(z);
    return true;
}

void Ortografia::agregar(const std::string& palabra, bool guardar) {
    if (palabra.empty()) return;
    hunspell_.agregar(palabra);
    cache_.erase(palabra);
    if (guardar) {
        std::string datos;
        archivo::leer(rutaDiccionario(), datos);   // si no existe, se crea
        archivo::crearDirectorios(archivo::directorio(rutaDiccionario()));
        archivo::escribir(rutaDiccionario(), corrector::conPalabra(datos, palabra));
    } else {
        omitidas_.insert(palabra);
    }
    revisarTodo();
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
    if (!o->marcando_ || o->pendienteIni_ < 0) return;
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
        if (!bien(texto.substr(a, z - a))) marcar(ini + static_cast<int>(a), ini + static_cast<int>(z), true);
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
