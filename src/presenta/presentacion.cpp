#include "presentacion.h"
#include <set>

namespace {

Caja titulo(int y, int h, int tamano, bool centrado) {
    Caja c;
    c.x = 100; c.y = y; c.w = Presentacion::ANCHO - 200; c.h = h;
    c.tamano = tamano;
    c.negrita = true;
    c.alineacion = centrado ? Caja::CENTRO : Caja::IZQUIERDA;
    c.texto = "Título";
    return c;
}

Caja cuerpo(int x, int w, bool vinetas) {
    Caja c;
    c.x = x; c.y = 230; c.w = w; c.h = 600;
    c.tamano = 40;
    c.vinetas = vinetas;
    c.texto = vinetas ? "Primer punto\nSegundo punto" : "Texto";
    return c;
}

}  // namespace

void Presentacion::vaciar() {
    diapositivas.clear();
    imagenes.clear();
    diapositivas.push_back(dePlantilla(SOLO_TITULO));
}

Diapositiva Presentacion::dePlantilla(Plantilla p) {
    Diapositiva d;
    switch (p) {
        case SOLO_TITULO: {
            d.cajas.push_back(titulo(300, 160, 80, true));
            Caja sub = titulo(480, 100, 44, true);
            sub.negrita = false;
            sub.texto = "Subtítulo";
            d.cajas.push_back(sub);
            break;
        }
        case TITULO_Y_VINETAS:
            d.cajas.push_back(titulo(60, 130, 60, false));
            d.cajas.push_back(cuerpo(100, ANCHO - 200, true));
            break;
        case TITULO_E_IMAGEN: {
            d.cajas.push_back(titulo(60, 130, 60, false));
            Caja img;
            img.tipo = Caja::IMAGEN;
            img.x = 400; img.y = 230; img.w = 800; img.h = 600;   // marco vacio: Insertar/Imagen lo llena
            d.cajas.push_back(img);
            break;
        }
        case DOS_COLUMNAS:
            d.cajas.push_back(titulo(60, 130, 60, false));
            d.cajas.push_back(cuerpo(100, 660, true));
            d.cajas.push_back(cuerpo(840, 660, true));
            break;
        case VACIA:
            break;
    }
    return d;
}

std::string Presentacion::agregarImagen(const std::string& bytes, const std::string& extension) {
    // si ya esta (la misma imagen insertada dos veces), se reutiliza
    for (auto& kv : imagenes) if (kv.second == bytes) return kv.first;
    for (int i = 1;; i++) {
        std::string n = "Pictures/img" + std::to_string(i) + "." + extension;
        if (!imagenes.count(n)) {
            imagenes[n] = bytes;
            return n;
        }
    }
}

void Presentacion::limpiarImagenes() {
    std::set<std::string> usadas;
    for (const Diapositiva& d : diapositivas)
        for (const Caja& c : d.cajas) if (c.tipo == Caja::IMAGEN && !c.imagen.empty()) usadas.insert(c.imagen);
    for (auto it = imagenes.begin(); it != imagenes.end();) {
        if (usadas.count(it->first)) ++it;
        else it = imagenes.erase(it);
    }
}
