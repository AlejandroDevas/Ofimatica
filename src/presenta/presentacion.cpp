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

void Caja::normalizarEstilos() {
    if (estilos.empty()) return;
    estilos.resize(texto.size(), ESTILO_BASE);
    bool todoNegrita = false, algo = false;
    for (size_t i = 0; i < texto.size(); i++) {
        if (texto[i] == '\n') continue;
        if (!algo) { todoNegrita = true; algo = true; }
        if (!(bits(i) & NEGRITA)) todoNegrita = false;
    }
    if (todoNegrita) {
        negrita = true;
        for (size_t i = 0; i < estilos.size(); i++) estilos[i] = static_cast<char>(ESTILO_BASE + (bits(i) & ~NEGRITA));
    }
    for (size_t i = 0; i < estilos.size(); i++)
        if (texto[i] != '\n' && bits(i)) return;
    estilos.clear();
}

const std::vector<Tema>& Presentacion::temas() {
    static const std::vector<Tema> t = {
        {"Blanco", Caja::SIN_COLOR, Caja::SIN_COLOR, Caja::SIN_COLOR},
        {"Azul marino", 0x1f3a5f, 0xffffff, 0xdde6f0},
        {"Pizarra", 0x2b2b2b, 0xf2c14e, 0xeeeeee},
        {"Bosque", 0xeef4ea, 0x2e5e2a, 0x333333},
        {"Papel", 0xf6efe0, 0x7a3e1d, 0x3b3024},
        {"Alto contraste", 0x000000, 0xffff00, 0xffffff},
    };
    return t;
}

void Presentacion::aplicarTema(const Tema& t, Diapositiva& d) {
    d.fondo = t.fondo;
    bool primero = true;
    for (Caja& c : d.cajas) {
        if (c.tipo != Caja::TEXTO) continue;
        c.color = primero ? t.titulo : t.texto;
        primero = false;
    }
}

void Presentacion::copiarAspecto(const Diapositiva& de, Diapositiva& a) {
    Tema t{"", de.fondo, Caja::SIN_COLOR, Caja::SIN_COLOR};
    bool primero = true, hayTexto = false;
    for (const Caja& c : de.cajas) {
        if (c.tipo != Caja::TEXTO) continue;
        if (primero) t.titulo = c.color; else if (!hayTexto) { t.texto = c.color; hayTexto = true; }
        primero = false;
    }
    if (!hayTexto) t.texto = t.titulo == Caja::SIN_COLOR ? Caja::SIN_COLOR : t.titulo;
    aplicarTema(t, a);
}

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
