#ifndef VISTA_TABLA_H
#define VISTA_TABLA_H

#include <functional>
#include <FL/Fl_Table.H>
#include "hoja.h"

// Dibuja la hoja como cuadricula (encabezados A..Z y 1..200), lleva la celda
// seleccionada y traduce teclado y raton en peticiones que atiende Calculo.
class VistaTabla : public Fl_Table {
public:
    VistaTabla(int x, int y, int w, int h, const Hoja* hoja);

    int filaSel() const { return fSel_; }
    int colSel() const { return cSel_; }
    void seleccionar(int fila, int col);   // marca la celda y la deja visible

    std::function<void(int, int)> alMover;      // el usuario quiere ir a (fila, col)
    std::function<void()> alEditar;             // Enter / F2 / doble clic: editar lo que ya hay
    std::function<void()> alEscribir;           // tecla imprimible: empezar a escribir desde cero
    std::function<void()> alBorrar;             // Supr / Retroceso

    int handle(int e) override;

protected:
    void draw_cell(TableContext contexto, int R, int C, int X, int Y, int W, int H) override;

private:
    const Hoja* hoja_;
    int fSel_, cSel_;

    bool teclado();
    void asegurarVisible();
};

#endif
