#include "dibujo.h"
#include <algorithm>
#include <cmath>
#include <FL/Fl_Device.H>
#include <FL/Fl_JPEG_Image.H>
#include "imagen_info.h"
#include <FL/Fl_PNG_Image.H>
#include <FL/fl_draw.H>

Fl_Color colorFl(long c) {
    return fl_rgb_color(static_cast<uchar>((c >> 16) & 0xff), static_cast<uchar>((c >> 8) & 0xff), static_cast<uchar>(c & 0xff));
}

void Dibujante::ajustar(int X, int Y, int W, int H, int& x, int& y, int& w, int& h) {
    w = W;
    h = W * Presentacion::ALTO / Presentacion::ANCHO;
    if (h > H) { h = H; w = H * Presentacion::ANCHO / Presentacion::ALTO; }
    x = X + (W - w) / 2;
    y = Y + (H - h) / 2;
}

void Dibujante::olvidar() {
    originales_.clear();
    escaladas_.clear();
}

Fl_RGB_Image* Dibujante::imagen(const std::string& nombre) {
    auto it = originales_.find(nombre);
    if (it != originales_.end()) return it->second.get();
    auto bytes = p_->imagenes.find(nombre);
    if (bytes == p_->imagenes.end()) return nullptr;
    const std::string& b = bytes->second;
    const unsigned char* datos = reinterpret_cast<const unsigned char*>(b.data());
    Fl_RGB_Image* img = nullptr;
    std::string error;
    if (!imagen_info::aceptable(b, error)) { originales_[nombre].reset(); return nullptr; }   // ni se intenta
    if (b.size() > 8 && b.compare(0, 4, "\x89PNG") == 0) img = new Fl_PNG_Image(nombre.c_str(), datos, static_cast<int>(b.size()));
    else if (b.size() > 3 && b.compare(0, 3, "\xFF\xD8\xFF") == 0) img = new Fl_JPEG_Image(nombre.c_str(), datos, static_cast<int>(b.size()));
    if (img && (img->fail() || img->w() <= 0)) { delete img; img = nullptr; }
    originales_[nombre].reset(img);   // tambien se recuerda el fallo
    return img;
}

std::vector<std::string> envolverTexto(const std::string& parrafo, int ancho) {
    std::vector<std::string> lineas;
    std::string actual;
    size_t i = 0;
    while (i <= parrafo.size()) {
        size_t fin = parrafo.find(' ', i);
        if (fin == std::string::npos) fin = parrafo.size();
        std::string palabra = parrafo.substr(i, fin - i);
        std::string prueba = actual.empty() ? palabra : actual + " " + palabra;
        if (!actual.empty() && fl_width(prueba.c_str()) > ancho) {
            lineas.push_back(actual);
            actual = palabra;
        } else actual = prueba;
        i = fin + 1;
    }
    lineas.push_back(actual);
    return lineas;
}

namespace {

// Tramos de un parrafo con el mismo formato: se mide y se dibuja tramo por tramo.
struct Escritura {
    const Caja& c;
    int px;
    Fl_Font fuente(int bits) const {
        return FL_HELVETICA + ((c.negrita || (bits & Caja::NEGRITA)) ? 1 : 0) + ((bits & Caja::CURSIVA) ? 2 : 0);
    }
    template <class F> void tramos(size_t a, size_t b, F fn) const {
        while (a < b) {
            int bits = c.bits(a);
            size_t e = a + 1;
            while (e < b && c.bits(e) == bits) e++;
            fn(a, e, bits);
            a = e;
        }
    }
    int ancho(size_t a, size_t b) const {
        double w = 0;
        tramos(a, b, [&](size_t i, size_t j, int bits) {
            fl_font(fuente(bits), px);
            w += fl_width(c.texto.c_str() + i, static_cast<int>(j - i));
        });
        return static_cast<int>(w + 0.5);
    }
    void dibujar(size_t a, size_t b, int x, int base) const {
        double xx = x;
        tramos(a, b, [&](size_t i, size_t j, int bits) {
            fl_font(fuente(bits), px);
            double w = fl_width(c.texto.c_str() + i, static_cast<int>(j - i));
            fl_draw(c.texto.c_str() + i, static_cast<int>(j - i), static_cast<int>(xx), base);
            if (bits & Caja::SUBRAYADO) {
                int grosor = std::max(1, px / 18);
                fl_rectf(static_cast<int>(xx), base + std::max(1, px / 9), static_cast<int>(w + 0.5), grosor);
            }
            xx += w;
        });
    }
};

}  // namespace

void Dibujante::dibujarTexto(const Caja& c, int X, int Y, int W, int H, double escala) {
    int px = std::max(1, static_cast<int>(std::lround(c.tamano * escala)));
    Escritura e{c, px};
    int alto = static_cast<int>(px * 1.25);
    int sangria = c.vinetas ? static_cast<int>(px * 1.1) : 0;
    int disponible = W - sangria;
    int y = Y;
    fl_push_clip(X, Y, W, H);
    fl_color(c.color == Caja::SIN_COLOR ? FL_BLACK : colorFl(c.color));
    const std::string& t = c.texto;
    size_t ini = 0;
    while (y <= Y + H) {
        size_t fin = t.find('\n', ini);
        if (fin == std::string::npos) fin = t.size();
        // lineas: se agregan palabras mientras quepan (una palabra larga va sola)
        bool primera = true;
        size_t linea = ini;
        for (;;) {
            size_t corte = linea, sig = linea;   // fin de la linea y donde empieza la siguiente
            size_t p = linea;
            while (p < fin) {
                size_t finPalabra = t.find(' ', p);
                if (finPalabra == std::string::npos || finPalabra > fin) finPalabra = fin;
                if (corte > linea && e.ancho(linea, finPalabra) > disponible) break;
                corte = finPalabra;
                p = finPalabra;
                while (p < fin && t[p] == ' ') p++;
                sig = p;
            }
            if (corte == linea) sig = fin;   // linea vacia
            if (y > Y + H) break;
            int base = y + px;   // linea de base aproximada
            if (c.vinetas && primera) { fl_font(e.fuente(0), px); fl_draw("•", X + px / 6, base); }
            int x = X + sangria;
            if (c.alineacion == Caja::CENTRO) x += (disponible - e.ancho(linea, corte)) / 2;
            e.dibujar(linea, corte, x, base);
            y += alto;
            primera = false;
            linea = sig;
            if (linea >= fin) break;
        }
        if (c.vinetas) y += alto / 4;   // un poco de aire entre puntos
        if (fin >= t.size()) break;
        ini = fin + 1;
    }
    fl_pop_clip();
}

void Dibujante::dibujarImagen(const Caja& c, int X, int Y, int W, int H, bool marcos) {
    Fl_RGB_Image* img = c.imagen.empty() ? nullptr : imagen(c.imagen);
    if (!img) {
        if (marcos) {
            fl_color(FL_DARK2);
            fl_line_style(FL_DASH);
            fl_rect(X, Y, W, H);
            fl_line_style(0);
            fl_font(FL_HELVETICA, 12);
            fl_draw(c.imagen.empty() ? "Insertar → Imagen" : "(imagen dañada)", X, Y, W, H, FL_ALIGN_CENTER);
        }
        return;
    }
    // la imagen se ajusta al cuadro sin deformarse
    int w = W, h = img->h() * W / img->w();
    if (h > H) { h = H; w = img->w() * H / img->h(); }
    int x = X + (W - w) / 2, y = Y + (H - h) / 2;
    if (w <= 0 || h <= 0) return;
    if (Fl_Surface_Device::surface() != Fl_Display_Device::display_device()) {
        // PDF o impresora: la imagen completa, que el dispositivo la escale
        img->scale(w, h, 0, 1);
        img->draw(x, y);
        return;
    }
    std::string clave = c.imagen + "@" + std::to_string(w) + "x" + std::to_string(h);
    auto it = escaladas_.find(clave);
    if (it == escaladas_.end()) {
        if (escaladas_.size() > 64) escaladas_.clear();   // no acumular copias de tamanos viejos
        Fl_RGB_Image::RGB_scaling(FL_RGB_SCALING_BILINEAR);
        it = escaladas_.emplace(clave, std::unique_ptr<Fl_Image>(img->copy(w, h))).first;
    }
    it->second->draw(x, y);
}

void Dibujante::dibujar(const Diapositiva& d, int X, int Y, int W, int H, bool marcos) {
    fl_color(d.fondo == Caja::SIN_COLOR ? FL_WHITE : colorFl(d.fondo));
    fl_rectf(X, Y, W, H);
    double escala = static_cast<double>(W) / Presentacion::ANCHO;
    for (const Caja& c : d.cajas) {
        int x = X + static_cast<int>(std::lround(c.x * escala));
        int y = Y + static_cast<int>(std::lround(c.y * escala));
        int w = static_cast<int>(std::lround(c.w * escala));
        int h = static_cast<int>(std::lround(c.h * escala));
        if (c.tipo == Caja::IMAGEN) dibujarImagen(c, x, y, w, h, marcos);
        else {
            if (marcos && c.texto.empty()) {
                fl_color(FL_DARK2);
                fl_line_style(FL_DOT);
                fl_rect(x, y, w, h);
                fl_line_style(0);
            }
            dibujarTexto(c, x, y, w, h, escala);
        }
    }
}
