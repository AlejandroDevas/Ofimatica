#include "archivo.h"
#include <cctype>
#include <cstdio>
#include "plataforma.h"

namespace archivo {

bool leer(const std::string& ruta, std::string& datos) {
    std::FILE* f = plataforma::abrir(ruta, "rb");
    if (!f) return false;
    datos.clear();
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) datos.append(buf, n);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

bool escribir(const std::string& ruta, const std::string& datos) {
    std::string tmp = ruta + ".tmp~";
    std::FILE* f = plataforma::abrir(tmp, "wb");
    if (!f) return false;
    bool ok = std::fwrite(datos.data(), 1, datos.size(), f) == datos.size();
    ok = (std::fflush(f) == 0) && ok;
    if (ok) plataforma::sincronizar(f);   // que llegue al disco antes de reemplazar el original
    ok = (std::fclose(f) == 0) && ok;
    if (!ok || !plataforma::reemplazar(tmp, ruta)) {
        plataforma::borrar(tmp);
        return false;
    }
    return true;
}

bool existe(const std::string& ruta) { return plataforma::info(ruta, nullptr); }

long long tamano(const std::string& ruta) {
    long long t;
    return plataforma::info(ruta, &t) ? t : -1;
}

bool borrar(const std::string& ruta) { return plataforma::borrar(ruta); }

bool crearDirectorios(const std::string& ruta) {
    if (ruta.empty()) return false;
    for (size_t i = 1; i <= ruta.size(); i++) {
        if (i == ruta.size() || plataforma::esSeparador(ruta[i])) {
            std::string parte = ruta.substr(0, i);
            if (parte.size() == 2 && parte[1] == ':') continue;   // "C:" en Windows
            if (!plataforma::crearDirectorio(parte)) return false;
        }
    }
    return true;
}

static bool esAbsoluta(const std::string& r) {
    if (r.empty()) return false;
    if (plataforma::esSeparador(r[0])) return true;
#ifdef _WIN32
    if (r.size() >= 3 && std::isalpha(static_cast<unsigned char>(r[0])) && r[1] == ':' && plataforma::esSeparador(r[2]))
        return true;
#endif
    return false;
}

std::string absoluta(const std::string& ruta) {
    if (ruta.empty() || esAbsoluta(ruta)) return ruta;
    std::string r = ruta;
    while (r.size() > 2 && r[0] == '.' && plataforma::esSeparador(r[1])) r = r.substr(2);
    std::string dir = plataforma::dirActual();
    while (dir.size() > 1 && plataforma::esSeparador(dir.back())) dir.pop_back();
    return (dir == "/" ? "" : dir) + "/" + r;
}

static size_t ultimoSeparador(const std::string& ruta) {
    for (size_t i = ruta.size(); i-- > 0;)
        if (plataforma::esSeparador(ruta[i])) return i;
    return std::string::npos;
}

std::string nombre(const std::string& ruta) {
    size_t p = ultimoSeparador(ruta);
    return p == std::string::npos ? ruta : ruta.substr(p + 1);
}

std::string directorio(const std::string& ruta) {
    size_t p = ultimoSeparador(ruta);
    if (p == std::string::npos) return ".";
    if (p == 0) return ruta.substr(0, 1);
    if (p == 2 && ruta[1] == ':') return ruta.substr(0, 3);   // "C:/"
    return ruta.substr(0, p);
}

std::string extension(const std::string& ruta) {
    std::string n = nombre(ruta);
    size_t p = n.find_last_of('.');
    if (p == std::string::npos || p == 0) return "";
    std::string e = n.substr(p + 1);
    for (char& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e;
}

std::string cambiarExtension(const std::string& ruta, const std::string& ext) {
    std::string n = nombre(ruta);
    size_t p = n.find_last_of('.');
    std::string base = (p == std::string::npos || p == 0) ? ruta : ruta.substr(0, ruta.size() - (n.size() - p));
    return base + "." + ext;
}

#ifdef _WIN32
// %APPDATA%\mi_ofimatica (configuracion) y %LOCALAPPDATA%\mi_ofimatica (datos)
static std::string dirWindows(const char* var) {
    std::string base = plataforma::variable(var);
    if (base.empty()) base = plataforma::dirTemporal();
    return base + "/mi_ofimatica";
}
std::string dirConfig() { return dirWindows("APPDATA"); }
std::string dirDatos() { return dirWindows("LOCALAPPDATA"); }
#else
static std::string dirXdg(const char* var, const char* defecto) {
    std::string base = plataforma::variable(var);
    if (base.empty()) {
        std::string home = plataforma::variable("HOME");
        base = (home.empty() ? std::string("/tmp") : home) + defecto;
    }
    return base + "/mi_ofimatica";
}
std::string dirConfig() { return dirXdg("XDG_CONFIG_HOME", "/.config"); }
std::string dirDatos() { return dirXdg("XDG_DATA_HOME", "/.local/share"); }
#endif

}  // namespace archivo
