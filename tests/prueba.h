#ifndef PRUEBA_H
#define PRUEBA_H

// Mini framework de pruebas: sin dependencias, sin pantalla.
//
//   PRUEBA(nombre) { CHECK(cond); CHECK_EQ(a, b); }
//
// Cada PRUEBA se registra sola; tests/main.cpp las corre todas.

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "../src/comun/plataforma.h"

// Archivo en la carpeta temporal (/tmp en Linux, %TEMP% en Windows).
inline std::string temporal(const std::string& nombre) { return plataforma::dirTemporal() + "/" + nombre; }

namespace prueba {

struct Caso { const char* nombre; std::function<void()> fn; };

inline std::vector<Caso>& casos() { static std::vector<Caso> v; return v; }
inline int& fallos() { static int n = 0; return n; }
inline int& chequeos() { static int n = 0; return n; }

struct Registro {
    Registro(const char* nombre, std::function<void()> fn) { casos().push_back({nombre, std::move(fn)}); }
};

template <class T> std::string texto(const T& v) { std::ostringstream o; o << v; return o.str(); }

inline void fallar(const char* archivo, int linea, const std::string& msg) {
    fallos()++;
    std::cerr << archivo << ":" << linea << ": FALLO: " << msg << "\n";
}

}  // namespace prueba

#define PRUEBA_CAT2(a, b) a##b
#define PRUEBA_CAT(a, b) PRUEBA_CAT2(a, b)
#define PRUEBA(nombre)                                                              \
    static void PRUEBA_CAT(prueba_fn_, __LINE__)();                                 \
    static prueba::Registro PRUEBA_CAT(prueba_reg_, __LINE__)(nombre, PRUEBA_CAT(prueba_fn_, __LINE__)); \
    static void PRUEBA_CAT(prueba_fn_, __LINE__)()

#define CHECK(cond) do { prueba::chequeos()++; \
    if (!(cond)) prueba::fallar(__FILE__, __LINE__, #cond); } while (0)

#define CHECK_EQ(a, b) do { prueba::chequeos()++; auto va_ = (a); auto vb_ = (b); \
    if (!(va_ == vb_)) prueba::fallar(__FILE__, __LINE__, std::string(#a " == " #b "  ->  [") + \
        prueba::texto(va_) + "] != [" + prueba::texto(vb_) + "]"); } while (0)

#endif
