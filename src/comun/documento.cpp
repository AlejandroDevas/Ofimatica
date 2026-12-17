#include "documento.h"
#include <fstream>
#include <sstream>

Documento::Documento() : modificado_(false) {}

bool Documento::abrir(const std::string& ruta) {
    std::ifstream f(ruta, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    contenido_ = ss.str();
    modificado_ = false;
    return true;
}

bool Documento::guardar(const std::string& ruta) {
    std::ofstream f(ruta, std::ios::binary);
    if (!f) return false;
    f << contenido_;
    f.flush();
    if (!f) return false;   // disco lleno, error de escritura, etc.
    modificado_ = false;
    return true;
}

const std::string& Documento::contenido() const { return contenido_; }
void Documento::setContenido(const std::string& texto) { contenido_ = texto; modificado_ = true; }
bool Documento::modificado() const { return modificado_; }
void Documento::setModificado(bool m) { modificado_ = m; }
