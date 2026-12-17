#ifndef DIBUJO_H
#define DIBUJO_H

#include <map>
#include <memory>
#include <string>
#include <FL/Fl_Image.H>
#include "presentacion.h"

// Dibuja diapositivas en el dispositivo actual (pantalla, imagen o PDF).
// Guarda las imagenes ya decodificadas y sus copias escaladas: escalar una foto
// en un C-60 tarda, asi que se hace una vez por tamano.
// 0xRRGGBB -> color de FLTK
Fl_Color colorFl(long c);

class Dibujante {
public:
    explicit Dibujante(const Presentacion* p) : p_(p) {}

    // Dibuja la diapositiva en el rectangulo (que debe ser 16:9).
    // marcos: dibuja el contorno de los cuadros vacios (para el editor).
    void dibujar(const Diapositiva& d, int X, int Y, int W, int H, bool marcos = false);
    void olvidar();                       // tras abrir otro archivo
    Fl_RGB_Image* imagen(const std::string& nombre);   // decodificada, o nullptr

    // Rectangulo 16:9 mas grande que cabe centrado en (X, Y, W, H).
    static void ajustar(int X, int Y, int W, int H, int& x, int& y, int& w, int& h);

private:
    const Presentacion* p_;
    std::map<std::string, std::unique_ptr<Fl_RGB_Image>> originales_;
    std::map<std::string, std::unique_ptr<Fl_Image>> escaladas_;   // "nombre@WxH"

    void dibujarTexto(const Caja& c, int X, int Y, int W, int H, double escala);
    void dibujarImagen(const Caja& c, int X, int Y, int W, int H, bool marcos);
};

// Parte el texto en lineas que caben en "ancho" con la fuente actual.
std::vector<std::string> envolverTexto(const std::string& parrafo, int ancho);

#endif
