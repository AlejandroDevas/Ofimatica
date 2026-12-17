#include "config.h"
#include <algorithm>
#include <cstdlib>
#include "archivo.h"
#include <cstdio>

Config& Config::global() {
    static Config c(archivo::dirConfig() + "/config.ini");
    return c;
}

Config::Config(const std::string& ruta) : ruta_(ruta) { cargar(); }

void Config::cargar() {
    valores_.clear();
    std::string datos;
    if (!archivo::leer(ruta_, datos)) return;
    size_t i = 0;
    while (i < datos.size()) {
        size_t fin = datos.find('\n', i);
        if (fin == std::string::npos) fin = datos.size();
        std::string linea = datos.substr(i, fin - i);
        i = fin + 1;
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        if (linea.empty() || linea[0] == '#' || linea[0] == ';') continue;
        size_t igual = linea.find('=');
        if (igual == std::string::npos) continue;
        valores_[linea.substr(0, igual)] = linea.substr(igual + 1);
    }
}

void Config::guardar() const {
    std::string out = "# Preferencias de Mi Ofimatica (se puede editar a mano)\n";
    for (const auto& kv : valores_) out += kv.first + "=" + kv.second + "\n";
    archivo::crearDirectorios(archivo::directorio(ruta_));
    archivo::escribir(ruta_, out);
}

std::string Config::texto(const std::string& clave, const std::string& defecto) const {
    auto it = valores_.find(clave);
    return it == valores_.end() ? defecto : it->second;
}

int Config::entero(const std::string& clave, int defecto) const {
    auto it = valores_.find(clave);
    if (it == valores_.end() || it->second.empty()) return defecto;
    char* fin = nullptr;
    long v = std::strtol(it->second.c_str(), &fin, 10);
    return (fin && *fin == 0) ? static_cast<int>(v) : defecto;
}

void Config::poner(const std::string& clave, const std::string& valor) {
    cargar();                       // otro modulo pudo haber cambiado algo
    std::string limpio = valor;     // un salto de linea romperia el formato
    std::replace(limpio.begin(), limpio.end(), '\n', ' ');
    valores_[clave] = limpio;
    guardar();
}

std::vector<std::string> Config::recientes() const {
    std::vector<std::string> v;
    for (int i = 0; i < MAX_RECIENTES; i++) {
        std::string r = texto("reciente." + std::to_string(i));
        if (!r.empty()) v.push_back(r);
    }
    return v;
}

void Config::ponerRecientes(const std::vector<std::string>& lista) {
    for (int i = 0; i < MAX_RECIENTES; i++) {
        std::string clave = "reciente." + std::to_string(i);
        if (i < static_cast<int>(lista.size())) valores_[clave] = lista[i];
        else valores_.erase(clave);
    }
    guardar();
}

void Config::agregarReciente(const std::string& ruta) {
    cargar();
    std::vector<std::string> v = recientes();
    v.erase(std::remove(v.begin(), v.end(), ruta), v.end());
    v.insert(v.begin(), ruta);
    if (static_cast<int>(v.size()) > MAX_RECIENTES) v.resize(MAX_RECIENTES);
    ponerRecientes(v);
}

void Config::quitarReciente(const std::string& ruta) {
    cargar();
    std::vector<std::string> v = recientes();
    v.erase(std::remove(v.begin(), v.end(), ruta), v.end());
    ponerRecientes(v);
}
