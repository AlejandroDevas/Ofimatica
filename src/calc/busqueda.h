#ifndef BUSQUEDA_H
#define BUSQUEDA_H

#include <string>
#include "libro.h"

// Buscar y reemplazar en el libro (sin FLTK).
//  - Buscar mira lo que se ve en la celda ("$10.50"), o con enFormulas lo escrito
//    ("=SUMA(B2:B3)").
//  - Reemplazar cambia siempre lo escrito. Sin enFormulas no toca las celdas con
//    formula (cambiar "1" por "2" no debe romper "=A1+1").
namespace busqueda {

struct Opciones {
    std::string texto;
    bool mayusculas = false;     // distinguir mayusculas y minusculas
    bool celdaEntera = false;    // la celda tiene que ser exactamente el texto
    bool enFormulas = false;
    bool todasLasHojas = false;
};

struct Posicion { int h = 0, f = 0, c = 0; };

bool coincide(Libro& l, const Opciones& o, int h, int f, int c);

// La siguiente (o anterior) celda que coincide despues de "desde", por filas, y
// dando la vuelta al llegar al final. dioLaVuelta dice si paso por el principio.
bool siguiente(Libro& l, const Opciones& o, Posicion desde, bool atras, Posicion& r, bool& dioLaVuelta);

// Si la celda se puede reemplazar, su contenido nuevo; "veces" cuenta los cambios.
bool reemplazarEn(Libro& l, const Opciones& o, int h, int f, int c, const std::string& por,
                  std::string& nuevo, int& veces);

// Reemplaza en la hoja h (o en todas). Devuelve cuantas veces reemplazo.
int reemplazarTodo(Libro& l, const Opciones& o, int h, const std::string& por, int& celdas);

}  // namespace busqueda

#endif
