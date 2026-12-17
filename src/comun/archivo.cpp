#include "archivo.h"
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>

namespace archivo {

bool leer(const std::string& ruta, std::string& datos) {
    FILE* f = std::fopen(ruta.c_str(), "rb");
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
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fwrite(datos.data(), 1, datos.size(), f) == datos.size();
    ok = (std::fflush(f) == 0) && ok;
    if (ok) fsync(fileno(f));          // que llegue al disco antes de reemplazar el original
    ok = (std::fclose(f) == 0) && ok;
    if (!ok || std::rename(tmp.c_str(), ruta.c_str()) != 0) {
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

bool existe(const std::string& ruta) {
    struct stat st;
    return stat(ruta.c_str(), &st) == 0;
}

long long tamano(const std::string& ruta) {
    struct stat st;
    if (stat(ruta.c_str(), &st) != 0) return -1;
    return static_cast<long long>(st.st_size);
}

bool borrar(const std::string& ruta) { return std::remove(ruta.c_str()) == 0; }

bool crearDirectorios(const std::string& ruta) {
    if (ruta.empty()) return false;
    for (size_t i = 1; i <= ruta.size(); i++) {
        if (i == ruta.size() || ruta[i] == '/') {
            std::string parte = ruta.substr(0, i);
            if (mkdir(parte.c_str(), 0755) != 0 && errno != EEXIST) return false;
        }
    }
    return true;
}

std::string absoluta(const std::string& ruta) {
    if (ruta.empty() || ruta[0] == '/') return ruta;
    char buf[4096];
    if (!getcwd(buf, sizeof buf)) return ruta;
    std::string r = ruta;
    while (r.compare(0, 2, "./") == 0) r = r.substr(2);
    std::string dir = buf;
    return (dir == "/" ? "" : dir) + "/" + r;
}

std::string nombre(const std::string& ruta) {
    size_t p = ruta.find_last_of('/');
    return p == std::string::npos ? ruta : ruta.substr(p + 1);
}

std::string directorio(const std::string& ruta) {
    size_t p = ruta.find_last_of('/');
    if (p == std::string::npos) return ".";
    return p == 0 ? "/" : ruta.substr(0, p);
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

static std::string dirXdg(const char* var, const char* defecto) {
    const char* v = std::getenv(var);
    std::string base;
    if (v && *v) base = v;
    else {
        const char* home = std::getenv("HOME");
        base = std::string(home ? home : "/tmp") + defecto;
    }
    return base + "/mi_ofimatica";
}

std::string dirConfig() { return dirXdg("XDG_CONFIG_HOME", "/.config"); }
std::string dirDatos() { return dirXdg("XDG_DATA_HOME", "/.local/share"); }

}  // namespace archivo
