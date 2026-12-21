#include "corrector.h"
#include <cctype>
#include <cstring>
#include <vector>
#include "archivo.h"
#include "plataforma.h"
#include <functional>

namespace corrector {

namespace {

// Decodifica un caracter UTF-8 en t[i]; devuelve su largo en bytes (1 si es invalido).
size_t leer(const std::string& t, size_t i, unsigned& cp) {
    unsigned char c = static_cast<unsigned char>(t[i]);
    size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (n == 0 || i + n > t.size()) { cp = 0xFFFD; return 1; }
    cp = n == 1 ? c : c & (0x7F >> n);
    for (size_t k = 1; k < n; k++) {
        unsigned char d = static_cast<unsigned char>(t[i + k]);
        if ((d >> 6) != 2) { cp = 0xFFFD; return 1; }
        cp = (cp << 6) | (d & 0x3F);
    }
    return n;
}

bool esLetra(unsigned cp) {
    if (cp < 0x80) return std::isalpha(static_cast<int>(cp)) != 0;
    if (cp == 0xAA || cp == 0xB5 || cp == 0xBA) return true;           // ª µ º
    if (cp < 0xC0) return false;                                       // ¿ ¡ « » ° espacio duro...
    if (cp == 0xD7 || cp == 0xF7) return false;                        // × ÷
    if (cp >= 0x2000 && cp <= 0x2BFF) return false;                    // comillas, rayas, flechas, simbolos
    if (cp >= 0x3000 && cp <= 0x303F) return false;                    // puntuacion CJK
    if (cp >= 0xFE00 && cp <= 0xFFFF) return false;                    // variantes, especiales
    return cp != 0xFFFD;
}

bool esApostrofo(unsigned cp) { return cp == '\'' || cp == 0x2019; }

}  // namespace

void palabras(const std::string& t, const std::function<void(size_t, size_t)>& fn) {
    recorrer(t, [&](size_t a, size_t z) { fn(a, z); return true; });
}

void recorrer(const std::string& t, const std::function<bool(size_t, size_t)>& fn) {
    size_t i = 0;
    while (i < t.size()) {
        unsigned cp;
        size_t n = leer(t, i, cp);
        bool digito = cp < 0x80 && std::isdigit(static_cast<int>(cp));
        if (!esLetra(cp) && !digito) { i += n; continue; }
        size_t ini = i, finLetras = i;
        bool conCifras = false;
        int letras = 0;
        while (i < t.size()) {
            n = leer(t, i, cp);
            if (esLetra(cp)) { letras++; i += n; finLetras = i; continue; }
            if (cp < 0x80 && std::isdigit(static_cast<int>(cp))) { conCifras = true; i += n; finLetras = i; continue; }
            if (esApostrofo(cp)) {   // solo si sigue una letra: "don't", no "casa'"
                unsigned sig;
                if (i + n < t.size() && esLetra((leer(t, i + n, sig), sig))) { i += n; continue; }
            }
            break;
        }
        if (!conCifras && letras >= 2 && !fn(ini, finLetras)) return;
    }
}

bool siguienteError(const std::string& t, size_t desde, const std::function<bool(const std::string&)>& bien,
                    size_t& ini, size_t& fin) {
    bool hay = false;
    recorrer(t, [&](size_t a, size_t z) {
        if (a < desde || bien(t.substr(a, z - a))) return true;
        ini = a;
        fin = z;
        hay = true;
        return false;
    });
    return hay;
}

std::vector<size_t> apariciones(const std::string& t, const std::string& palabra) {
    std::vector<size_t> v;
    if (palabra.empty()) return v;
    palabras(t, [&](size_t a, size_t z) {
        if (z - a == palabra.size() && t.compare(a, z - a, palabra) == 0) v.push_back(a);
    });
    return v;
}

bool palabraEn(const std::string& t, size_t pos, size_t& ini, size_t& fin) {
    bool hay = false;
    palabras(t, [&](size_t a, size_t z) {
        if (!hay && a <= pos && pos <= z) { ini = a; fin = z; hay = true; }
    });
    return hay;
}

std::vector<std::string> palabrasDelDiccionario(const std::string& datos) {
    std::vector<std::string> v;
    size_t i = 0;
    while (i < datos.size()) {
        size_t f = datos.find('\n', i);
        if (f == std::string::npos) f = datos.size();
        std::string l = datos.substr(i, f - i);
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
        size_t a = l.find_first_not_of(" \t");
        if (a != std::string::npos && l[a] != '#') v.push_back(l.substr(a));
        i = f + 1;
    }
    return v;
}

std::string conPalabra(const std::string& datos, const std::string& palabra) {
    for (const std::string& p : palabrasDelDiccionario(datos)) if (p == palabra) return datos;
    std::string r = datos;
    if (!r.empty() && r.back() != '\n') r += '\n';
    return r + palabra + '\n';
}

}  // namespace corrector

// ---- Hunspell -------------------------------------------------------------------------

Hunspell::~Hunspell() {
    descargar();
    plataforma::cerrarBiblioteca(biblioteca_);
}

void Hunspell::descargar() {
    if (manejador_) destruir_(manejador_);
    manejador_ = nullptr;
    diccionario_.clear();
}

bool Hunspell::cargar(const std::string& preferido, std::string& error) {
    if (manejador_) return true;
    if (!biblioteca_) {
#ifdef _WIN32
        // junto al programa (el instalador de Windows la trae)
        std::string junto = archivo::directorio(plataforma::rutaEjecutable()) + "/";
        for (std::string n : {junto + "libhunspell-1.7-0.dll", std::string("libhunspell-1.7-0.dll")}) {
            biblioteca_ = plataforma::abrirBiblioteca(n.c_str());
            if (biblioteca_) break;
        }
#else
        for (const char* n : {"libhunspell-1.7.so.0", "libhunspell-1.7.so", "libhunspell.so", "libhunspell-1.6.so.0"}) {
            biblioteca_ = plataforma::abrirBiblioteca(n);
            if (biblioteca_) break;
        }
#endif
        if (!biblioteca_) {
            error = "No está instalado el corrector Hunspell.\n"
                    "En Arch: sudo pacman -S hunspell hunspell-es_mx\n"
                    "En Debian/Ubuntu: sudo apt install libhunspell-1.7-0 hunspell-es";
            return false;
        }
        crear_ = reinterpret_cast<void* (*)(const char*, const char*)>(plataforma::simbolo(biblioteca_, "Hunspell_create"));
        revisar_ = reinterpret_cast<int (*)(void*, const char*)>(plataforma::simbolo(biblioteca_, "Hunspell_spell"));
        destruir_ = reinterpret_cast<void (*)(void*)>(plataforma::simbolo(biblioteca_, "Hunspell_destroy"));
        sugerir_ = reinterpret_cast<int (*)(void*, char***, const char*)>(plataforma::simbolo(biblioteca_, "Hunspell_suggest"));
        liberarLista_ = reinterpret_cast<void (*)(void*, char***, int)>(plataforma::simbolo(biblioteca_, "Hunspell_free_list"));
        agregar_ = reinterpret_cast<int (*)(void*, const char*)>(plataforma::simbolo(biblioteca_, "Hunspell_add"));
        if (!crear_ || !revisar_ || !destruir_) {
            error = "La biblioteca Hunspell instalada no es compatible.";
            plataforma::cerrarBiblioteca(biblioteca_);
            biblioteca_ = nullptr;
            return false;
        }
    }
    auto codificacion = reinterpret_cast<char* (*)(void*)>(plataforma::simbolo(biblioteca_, "Hunspell_get_dic_encoding"));
    // el preferido, o el primero en español (es_any es el "español general" de LibreOffice)
    // la carpeta "diccionarios" junto al programa (paquetes portables y Windows) y las del sistema
    std::vector<std::string> carpetas = {archivo::directorio(plataforma::rutaEjecutable()) + "/diccionarios/",
                                         "/usr/share/hunspell/", "/usr/share/myspell/dicts/", "/usr/share/myspell/"};
    std::vector<std::string> candidatos;
    if (!preferido.empty()) candidatos.push_back(preferido);
    for (const char* d : {"es_MX", "es_ES", "es_AR", "es_CO", "es_CL", "es_US", "es_any", "es"}) candidatos.push_back(d);
    for (const std::string& d : candidatos) {
        for (const std::string& dir : carpetas) {
            std::string base = dir + d;
            if (!archivo::existe(base + ".aff") || !archivo::existe(base + ".dic")) continue;
            manejador_ = crear_((base + ".aff").c_str(), (base + ".dic").c_str());
            if (!manejador_) continue;
            const char* cod = codificacion ? codificacion(manejador_) : "UTF-8";
            latin1_ = cod && (std::strcmp(cod, "ISO8859-1") == 0 || std::strcmp(cod, "ISO8859-15") == 0);
            diccionario_ = d;
            return true;
        }
    }
    error = "Hunspell está instalado, pero no hay diccionario en español.\n"
            "En Arch: sudo pacman -S hunspell-es_mx (o hunspell-es_any)";
    return false;
}

// UTF-8 -> ISO-8859-1; lo que no entra (€, otros alfabetos) no se puede revisar.
bool Hunspell::aLatin1(const std::string& palabra, std::string& l) const {
    l.clear();
    for (size_t i = 0; i < palabra.size(); i++) {
        unsigned char c = static_cast<unsigned char>(palabra[i]);
        if (c < 0x80) l += static_cast<char>(c);
        else if ((c == 0xC2 || c == 0xC3) && i + 1 < palabra.size()) {
            l += static_cast<char>(((c & 3) << 6) | (static_cast<unsigned char>(palabra[i + 1]) & 0x3F));
            i++;
        } else return false;
    }
    return true;
}

bool Hunspell::bien(const std::string& palabra) const {
    if (!manejador_) return true;
    if (!latin1_) return revisar_(manejador_, palabra.c_str()) != 0;
    std::string l;
    if (!aLatin1(palabra, l)) return true;
    return revisar_(manejador_, l.c_str()) != 0;
}

std::vector<std::string> Hunspell::sugerencias(const std::string& palabra, size_t maximo) const {
    std::vector<std::string> v;
    if (!manejador_ || !sugerir_ || !liberarLista_) return v;
    std::string w = palabra;
    if (latin1_ && !aLatin1(palabra, w)) return v;
    char** lista = nullptr;
    int n = sugerir_(manejador_, &lista, w.c_str());
    for (int i = 0; i < n && v.size() < maximo; i++) {
        if (!lista[i]) continue;
        std::string s = lista[i];
        if (latin1_) {   // ISO-8859-1 -> UTF-8
            std::string u;
            for (unsigned char c : s) {
                if (c < 0x80) u += static_cast<char>(c);
                else { u += static_cast<char>(0xC0 | (c >> 6)); u += static_cast<char>(0x80 | (c & 0x3F)); }
            }
            s = u;
        }
        v.push_back(s);
    }
    if (lista) liberarLista_(manejador_, &lista, n);
    return v;
}

void Hunspell::agregar(const std::string& palabra) {
    if (!manejador_ || !agregar_) return;
    std::string w = palabra;
    if (latin1_ && !aLatin1(palabra, w)) return;
    agregar_(manejador_, w.c_str());
}
