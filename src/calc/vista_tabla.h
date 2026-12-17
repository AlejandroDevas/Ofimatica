#ifndef VISTA_TABLA_H
#define VISTA_TABLA_H

#include <functional>
#include <FL/Fl_Table.H>
#include "libro.h"

// Dibuja una hoja del libro como cuadricula, lleva la celda activa y el rango
// seleccionado, y traduce teclado y raton en peticiones que atiende Calculo.
//
// Seleccion: el "ancla" es donde empezo la seleccion y el cursor la celda activa;
// Shift + flechas o arrastrar con el raton mueven solo el cursor. El cuadradito
// de la esquina del rango (el asa) se arrastra para rellenar.
class VistaTabla : public Fl_Table {
public:
    VistaTabla(int x, int y, int w, int h, Libro* libro);

    int hoja() const { return hoja_; }
    void ponerHoja(int h);                 // cambia de hoja y aplica sus anchos de columna
    void recargarAnchos();
    // La fila 1 queda siempre a la vista (se dibuja debajo de las letras).
    void fijarPrimeraFila(bool si);
    bool primeraFilaFija() const { return fija_; }                 // relee los anchos sin mover la seleccion ni el desplazamiento

    int filaSel() const { return fSel_; }
    int colSel() const { return cSel_; }
    void seleccionar(int fila, int col, bool extender = false);   // y la deja visible
    void seleccionarRango(int f1, int c1, int f2, int c2);
    void rango(int& f1, int& c1, int& f2, int& c2) const;          // ordenado
    bool rangoMultiple() const { return fSel_ != fAnc_ || cSel_ != cAnc_; }
    // A donde se llega desde la celda activa moviendose (df, dc): una combinada se salta entera.
    void vecina(int df, int dc, int& f, int& c) const;

    std::function<void(int, int, bool)> alMover;   // ir a (fila, col); extender la seleccion
    std::function<void()> alEditar;                // Enter / F2 / doble clic
    std::function<void()> alEscribir;              // tecla imprimible: escribir desde cero
    std::function<void()> alBorrar;                // Supr / Retroceso
    std::function<void(int, int)> alRellenar;      // asa soltada en (fila, col)
    std::function<void(const char*)> alPegar;      // llego texto del portapapeles
    std::function<void()> alCambiarAncho;          // el usuario redimensiono columnas
    std::function<void(int, int)> alMenuContextual; // clic derecho en (x, y) de pantalla

    int handle(int e) override;

protected:
    void draw_cell(TableContext contexto, int R, int C, int X, int Y, int W, int H) override;
    void draw() override;

private:
    Libro* libro_;
    int hoja_ = 0;
    int fSel_ = 0, cSel_ = 0, fAnc_ = 0, cAnc_ = 0;
    bool arrastrando_ = false;        // arrastre de seleccion con el raton
    bool rellenando_ = false;         // arrastre del asa
    bool fija_ = false;               // primera fila fija
    // (R, C)-(R2, C2): la celda, o la combinada entera si R2/C2 son mayores
    void dibujarCelda(int R, int C, int X, int Y, int W, int H, int R2 = -1, int C2 = -1);
    // La parte de una combinada que cae en la celda (R, C) dibujada en X, Y, W, H.
    void dibujarParte(const Libro::Combinada& m, int R, int C, int X, int Y, int W, int H, bool soloFila);
    int fRell_ = 0, cRell_ = 0;       // hasta donde llega el relleno

    bool teclado();
    void asegurarVisible(int fila, int col);
    bool sobreAsa() const;            // el raton esta sobre el asa del rango
    void celdaBajoRaton(int& f, int& c);   // aunque este fuera de la tabla (arrastre)
    void guardarAnchos();
    void anchosPorDefecto();
};

#endif
