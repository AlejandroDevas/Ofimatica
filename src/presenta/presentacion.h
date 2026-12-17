#ifndef PRESENTACION_H
#define PRESENTACION_H

#include <map>
#include <string>
#include <vector>

// Modelo de una presentacion (sin FLTK).
//
// Las coordenadas son logicas, en una diapositiva de ANCHO x ALTO (16:9); la
// vista las escala a la pantalla o al papel. Los tamanos de letra tambien son
// logicos (unidades de la diapositiva), asi se ven igual a cualquier escala.
struct Caja {
    enum Tipo { TEXTO, IMAGEN };
    enum Alineacion { IZQUIERDA, CENTRO };
    Tipo tipo = TEXTO;
    int x = 0, y = 0, w = 0, h = 0;
    std::string texto;        // un parrafo por linea
    int tamano = 40;          // alto de la letra en unidades de la diapositiva
    bool negrita = false;
    bool vinetas = false;     // cada parrafo con su viñeta
    Alineacion alineacion = IZQUIERDA;
    std::string imagen;       // nombre dentro de Presentacion::imagenes ("Pictures/img1.png")
    long color = SIN_COLOR;   // de la letra, 0xRRGGBB (sin color: negro)

    static constexpr long SIN_COLOR = -1;

    bool operator==(const Caja& o) const {
        return tipo == o.tipo && x == o.x && y == o.y && w == o.w && h == o.h && texto == o.texto &&
               tamano == o.tamano && negrita == o.negrita && vinetas == o.vinetas &&
               alineacion == o.alineacion && imagen == o.imagen && color == o.color;
    }
};

struct Diapositiva {
    std::vector<Caja> cajas;
    long fondo = Caja::SIN_COLOR;   // 0xRRGGBB (sin color: blanco)
    std::string notas;              // notas del orador (no se muestran al presentar)
    bool operator==(const Diapositiva& o) const { return cajas == o.cajas && fondo == o.fondo && notas == o.notas; }
};

class Presentacion {
public:
    static const int ANCHO = 1600;
    static const int ALTO = 900;

    enum Plantilla { SOLO_TITULO, TITULO_Y_VINETAS, TITULO_E_IMAGEN, DOS_COLUMNAS, VACIA };

    std::vector<Diapositiva> diapositivas;
    std::map<std::string, std::string> imagenes;   // nombre -> bytes (PNG o JPEG)

    Presentacion() { vaciar(); }
    void vaciar();   // una diapositiva de titulo

    static Diapositiva dePlantilla(Plantilla p);
    // Guarda los bytes de una imagen y devuelve su nombre ("Pictures/img3.jpg").
    std::string agregarImagen(const std::string& bytes, const std::string& extension);
    // Quita del mapa las imagenes que ya no usa ninguna caja.
    void limpiarImagenes();
};

#endif
