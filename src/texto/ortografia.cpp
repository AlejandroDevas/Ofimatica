#include "ortografia.h"
#include <FL/Fl.H>
#include <dlfcn.h>
#include <algorithm>
#include <cctype>
#include <string>
#include "archivo.h"
#include "config.h"
#include "doc_texto.h"

Ortografia::Ortografia(Fl_Text_Display* vista, Fl_Text_Buffer* estilos) : vista_(vista), estilos_(estilos) {}

Ortografia::~Ortografia() {
    Fl::remove_timeout(cb_trabajar, this);
    if (manejador_) destruir_(manejador_);
    if (biblioteca_) dlclose(biblioteca_);
}

bool Ortografia::activar() {
    if (manejador_) return true;
    if (!biblioteca_) {
        for (const char* n : {"libhunspell-1.7.so.0", "libhunspell-1.7.so", "libhunspell.so", "libhunspell-1.6.so.0"}) {
            biblioteca_ = dlopen(n, RTLD_NOW | RTLD_LOCAL);
            if (biblioteca_) break;
        }
        if (!biblioteca_) {
            error_ = "No está instalado el corrector Hunspell.\n"
                     "En Arch: sudo pacman -S hunspell hunspell-es_mx\n"
                     "En Debian/Ubuntu: sudo apt install libhunspell-1.7-0 hunspell-es";
            return false;
        }
        crear_ = reinterpret_cast<void* (*)(const char*, const char*)>(dlsym(biblioteca_, "Hunspell_create"));
        revisar_ = reinterpret_cast<int (*)(void*, const char*)>(dlsym(biblioteca_, "Hunspell_spell"));
        destruir_ = reinterpret_cast<void (*)(void*)>(dlsym(biblioteca_, "Hunspell_destroy"));
        if (!crear_ || !revisar_ || !destruir_) {
            error_ = "La biblioteca Hunspell instalada no es compatible.";
            dlclose(biblioteca_);
            biblioteca_ = nullptr;
            return false;
        }
    }
    // Diccionario: el de la configuracion, o el primero en español que encontremos.
    std::string elegido = Config::global().texto("texto.diccionario");
    std::vector<std::string> candidatos;
    if (!elegido.empty()) candidatos.push_back(elegido);
    for (const char* d : {"es_MX", "es_ES", "es_AR", "es_CO", "es_CL", "es_US", "es", "en_US"}) candidatos.push_back(d);
    for (const std::string& d : candidatos) {
        for (const char* dir : {"/usr/share/hunspell/", "/usr/share/myspell/dicts/", "/usr/share/myspell/"}) {
            std::string base = std::string(dir) + d;
            if (archivo::existe(base + ".aff") && archivo::existe(base + ".dic")) {
                manejador_ = crear_((base + ".aff").c_str(), (base + ".dic").c_str());
                if (manejador_) { revisarTodo(); return true; }
            }
        }
    }
    error_ = "Hunspell está instalado, pero no hay diccionario en español.\n"
             "En Arch: sudo pacman -S hunspell-es_mx (o hunspell-es_any)";
    return false;
}

void Ortografia::desactivar() {
    Fl::remove_timeout(cb_trabajar, this);
    pendienteIni_ = pendienteFin_ = -1;
    if (manejador_) destruir_(manejador_);
    manejador_ = nullptr;
    marcar(0, estilos_->length(), false);
}

void Ortografia::revisarTodo() {
    if (!manejador_) return;
    pendiente(0, estilos_->length());
}

void Ortografia::cambio(int pos, int nInsertados) {
    if (!manejador_) return;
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
    if (!o->manejador_ || o->pendienteIni_ < 0) return;
    Fl_Text_Buffer* b = o->vista_->buffer();
    int largo = b->length();
    int ini = std::min(o->pendienteIni_, largo), fin = std::min(o->pendienteFin_, largo);
    int corte = std::min(fin, ini + 4096);
    if (corte < fin) corte = b->line_end(corte);   // no cortar a mitad de palabra
    o->revisarRango(ini, corte);
    if (corte >= fin) o->pendienteIni_ = o->pendienteFin_ = -1;
    else { o->pendienteIni_ = corte; Fl::add_timeout(0.01, cb_trabajar, o); }
}

static bool esLetra(unsigned char c) { return c >= 0x80 || std::isalpha(c) || c == '\''; }

void Ortografia::revisarRango(int ini, int fin) {
    Fl_Text_Buffer* b = vista_->buffer();
    // empezar al principio de la palabra
    while (ini > 0 && esLetra(static_cast<unsigned char>(b->byte_at(ini - 1)))) ini--;
    int i = ini;
    while (i < fin) {
        while (i < fin && !esLetra(static_cast<unsigned char>(b->byte_at(i)))) i++;
        int p = i;
        while (i < b->length() && esLetra(static_cast<unsigned char>(b->byte_at(i)))) i++;
        if (i <= p) continue;
        char* palabra = b->text_range(p, i);
        bool bien = (i - p) < 2 || revisar_(manejador_, palabra) != 0;
        free(palabra);
        marcar(p, i, !bien);
    }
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
