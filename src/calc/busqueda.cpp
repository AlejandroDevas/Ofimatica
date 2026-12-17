#include "busqueda.h"
#include <algorithm>
#include <cctype>
#include <vector>
#include <utility>

namespace busqueda {

namespace {

// Minusculas ASCII y de las letras acentuadas y la ñ (UTF-8, C3 80..9E -> C3 A0..BE).
std::string minusculas(std::string s) {
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char d = static_cast<unsigned char>(s[i + 1]);
            if (d >= 0x80 && d <= 0x9E && d != 0x97) s[i + 1] = static_cast<char>(d + 0x20);
            i++;
        } else if (c < 0x80) s[i] = static_cast<char>(std::tolower(c));
    }
    return s;
}

std::string dondeBuscar(Libro& l, const Opciones& o, int h, int f, int c) {
    return o.enFormulas ? l.crudo(h, f, c) : l.mostrar(h, f, c);
}

// Posiciones donde aparece "que" en "en" (sin solaparse).
std::vector<size_t> apariciones(const std::string& en, const Opciones& o) {
    std::vector<size_t> r;
    if (o.texto.empty()) return r;
    std::string a = o.mayusculas ? en : minusculas(en), b = o.mayusculas ? o.texto : minusculas(o.texto);
    // minusculas() no cambia los largos: las posiciones valen para el original
    if (o.celdaEntera) { if (a == b) r.push_back(0); return r; }
    for (size_t p = a.find(b); p != std::string::npos; p = a.find(b, p + b.size())) r.push_back(p);
    return r;
}

bool antes(const Posicion& a, const Posicion& b) {
    if (a.h != b.h) return a.h < b.h;
    if (a.f != b.f) return a.f < b.f;
    return a.c < b.c;
}

}  // namespace

bool coincide(Libro& l, const Opciones& o, int h, int f, int c) {
    return !apariciones(dondeBuscar(l, o, h, f, c), o).empty();
}

bool siguiente(Libro& l, const Opciones& o, Posicion desde, bool atras, Posicion& r, bool& dioLaVuelta) {
    dioLaVuelta = false;
    if (o.texto.empty()) return false;
    std::vector<Posicion> todas;
    for (int h = 0; h < l.hojas(); h++) {
        if (!o.todasLasHojas && h != desde.h) continue;
        std::vector<Posicion> deHoja;
        l.recorrer(h, [&](int f, int c, const std::string& crudo, const Formato&) {
            if (!crudo.empty()) deHoja.push_back({h, f, c});
        });
        for (const Posicion& p : deHoja)
            if (coincide(l, o, p.h, p.f, p.c)) todas.push_back(p);
    }
    if (todas.empty()) return false;
    std::sort(todas.begin(), todas.end(), antes);
    if (!atras) {
        auto it = std::upper_bound(todas.begin(), todas.end(), desde, antes);
        if (it == todas.end()) { dioLaVuelta = true; it = todas.begin(); }
        r = *it;
    } else {
        auto it = std::lower_bound(todas.begin(), todas.end(), desde, antes);
        if (it == todas.begin()) { dioLaVuelta = true; it = todas.end(); }
        r = *(it - 1);
    }
    return true;
}

bool reemplazarEn(Libro& l, const Opciones& o, int h, int f, int c, const std::string& por,
                  std::string& nuevo, int& veces) {
    veces = 0;
    if (!o.enFormulas && l.esFormula(h, f, c)) return false;
    const std::string crudo = l.crudo(h, f, c);
    std::vector<size_t> ap = apariciones(crudo, o);
    if (ap.empty()) return false;
    if (o.celdaEntera) { nuevo = por; veces = 1; return true; }
    nuevo.clear();
    size_t ultimo = 0;
    for (size_t p : ap) {
        nuevo += crudo.substr(ultimo, p - ultimo);
        nuevo += por;
        ultimo = p + o.texto.size();
    }
    nuevo += crudo.substr(ultimo);
    veces = static_cast<int>(ap.size());
    return true;
}

int reemplazarTodo(Libro& l, const Opciones& o, int h, const std::string& por, int& celdas) {
    int total = 0;
    celdas = 0;
    for (int hh = 0; hh < l.hojas(); hh++) {
        if (!o.todasLasHojas && hh != h) continue;
        // primero juntar, despues cambiar: poner() mientras se recorre invalidaria el recorrido
        std::vector<std::pair<Posicion, std::string>> cambios;
        l.recorrer(hh, [&](int f, int c, const std::string& crudo, const Formato&) {
            if (!crudo.empty()) cambios.push_back({{hh, f, c}, ""});
        });
        for (auto& cb : cambios) {
            int veces;
            std::string nuevo;
            if (!reemplazarEn(l, o, cb.first.h, cb.first.f, cb.first.c, por, nuevo, veces)) continue;
            l.poner(cb.first.h, cb.first.f, cb.first.c, nuevo);
            total += veces;
            celdas++;
        }
    }
    return total;
}

}  // namespace busqueda
