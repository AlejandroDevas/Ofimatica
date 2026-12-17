#ifndef ESTILO_H
#define ESTILO_H

#include <FL/Enumerations.H>

class Fl_Window;

// Aspecto comun a todos los programas: tema de FLTK, colores, dialogos en
// español e icono de la ventana. Cada main() lo llama antes de crear ventanas.
namespace estilo_visual {

enum Modulo { LANZADOR, TEXTO, CALC, PRESENTA };

void aplicar(Modulo m);
Fl_Color colorDe(Modulo m);   // el color de cada programa (iconos, lanzador)

// ---- accesibilidad (se guarda en config: general.escala y general.contraste)
enum Contraste { NORMAL, ALTO_CLARO, ALTO_OSCURO };
Contraste contraste();               // el guardado en la configuracion
Contraste contrasteAplicado();       // el que esta en uso (para dibujar)
int escala();                         // tamaño de la interfaz en %, 100 a 200
void aplicarAccesibilidad(int escalaPorciento, Contraste c);   // en caliente, a todas las ventanas
Fl_Color tenue();                     // texto secundario: gris, o el normal si hay alto contraste
// Achica la ventana si con la escala elegida no entra en la pantalla.
void ajustarVentana(Fl_Window* w);
void dialogoAccesibilidad();          // elegir, aplicar y guardar

}  // namespace estilo_visual

#endif
