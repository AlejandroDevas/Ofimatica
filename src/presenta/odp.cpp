// Formato ODP (OpenDocument Presentation): el subconjunto que maneja el editor.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include "formatos_presenta.h"
#include "odf.h"
#include <cstdio>
#include <cctype>
#include <utility>

namespace formatos {

namespace {

// La diapositiva mide 28 x 15,75 cm (16:9, como la de LibreOffice).
const double ANCHO_PT = 28.0 / 2.54 * 72.0;
const double UNIDAD_PT = ANCHO_PT / Presentacion::ANCHO;   // puntos por unidad logica

std::string medida(int unidades) { return odf::cm(unidades * UNIDAD_PT); }

std::string pt(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1fpt", v);
    return buf;
}

std::vector<std::string> lineas(const std::string& t) {
    std::vector<std::string> v;
    size_t ini = 0;
    for (;;) {
        size_t p = t.find('\n', ini);
        v.push_back(t.substr(ini, p == std::string::npos ? std::string::npos : p - ini));
        if (p == std::string::npos) break;
        ini = p + 1;
    }
    return v;
}

// Texto de un parrafo con los espacios repetidos como text:s (si no, se pierden).
void textoConEspacios(xml::Escritor& w, const std::string& t) {
    std::string tramo;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == ' ' && i + 1 < t.size() && t[i + 1] == ' ') {
            tramo += ' ';
            size_t n = 0;
            while (i + 1 < t.size() && t[i + 1] == ' ') { n++; i++; }
            if (!tramo.empty()) w.texto(tramo);
            tramo.clear();
            w.abrir("text:s").attr("text:c", std::to_string(n)).cerrar();
        } else tramo += t[i];
    }
    if (!tramo.empty()) w.texto(tramo);
}

}  // namespace

bool guardarOdp(const Presentacion& p, const std::string& ruta, std::string& error) {
    // estilos de parrafo: uno por combinacion de tamano, negrita y alineacion
    std::map<std::string, std::string> estilos;
    auto claveEstilo = [](const Caja& c) {
        return std::to_string(c.tamano) + (c.negrita ? "b" : "") + (c.alineacion == Caja::CENTRO ? "c" : "") +
               (c.color == Caja::SIN_COLOR ? "" : "#" + std::to_string(c.color));
    };
    std::vector<const Caja*> modelos;
    for (const Diapositiva& d : p.diapositivas)
        for (const Caja& c : d.cajas)
            if (c.tipo == Caja::TEXTO && !estilos.count(claveEstilo(c))) {
                estilos[claveEstilo(c)] = "P" + std::to_string(estilos.size() + 1);
                modelos.push_back(&c);
            }

    // estilos de texto para las partes con formato: uno por combinacion de bits (T1..T7)
    auto nombreTramo = [](int bits) { return "T" + std::to_string(bits); };
    bool tramos[8] = {false};
    for (const Diapositiva& d : p.diapositivas)
        for (const Caja& c : d.cajas)
            for (size_t i = 0; i < c.estilos.size(); i++) tramos[c.bits(i)] = true;

    xml::Escritor w;
    w.abrir("office:document-content");
    odf::espaciosDeNombres(w);
    w.abrir("office:automatic-styles");
    w.abrir("style:style").attr("style:name", "dp1").attr("style:family", "drawing-page").cerrar();
    // un estilo de pagina por cada color de fondo
    std::map<long, std::string> fondos;
    for (const Diapositiva& d : p.diapositivas)
        if (d.fondo != Caja::SIN_COLOR && !fondos.count(d.fondo)) {
            std::string nombre = "dp" + std::to_string(fondos.size() + 2);
            fondos[d.fondo] = nombre;
            w.abrir("style:style").attr("style:name", nombre).attr("style:family", "drawing-page");
            w.abrir("style:drawing-page-properties").attr("draw:fill", "solid").attr("draw:fill-color", odf::color(d.fondo))
             .attr("presentation:background-visible", "true").cerrar();
            w.cerrar();
        }
    w.abrir("style:style").attr("style:name", "gr1").attr("style:family", "graphic");
    w.abrir("style:graphic-properties").attr("draw:stroke", "none").attr("draw:fill", "none")
     .attr("draw:textarea-vertical-align", "top").attr("draw:auto-grow-height", "false")
     .attr("fo:padding-top", "0cm").attr("fo:padding-bottom", "0cm")
     .attr("fo:padding-left", "0cm").attr("fo:padding-right", "0cm").cerrar();
    w.cerrar();
    for (const Caja* c : modelos) {
        w.abrir("style:style").attr("style:name", estilos[claveEstilo(*c)]).attr("style:family", "paragraph");
        w.abrir("style:paragraph-properties").attr("fo:text-align", c->alineacion == Caja::CENTRO ? "center" : "start").cerrar();
        w.abrir("style:text-properties").attr("fo:font-size", pt(c->tamano * UNIDAD_PT))
         .attr("fo:font-weight", c->negrita ? "bold" : "normal");
        if (c->color != Caja::SIN_COLOR) w.attr("fo:color", odf::color(c->color));
        w.cerrar();
        w.cerrar();
    }
    for (int b = 1; b < 8; b++) {
        if (!tramos[b]) continue;
        w.abrir("style:style").attr("style:name", nombreTramo(b)).attr("style:family", "text");
        w.abrir("style:text-properties");
        if (b & Caja::NEGRITA) w.attr("fo:font-weight", "bold");
        if (b & Caja::CURSIVA) w.attr("fo:font-style", "italic");
        if (b & Caja::SUBRAYADO) w.attr("style:text-underline-style", "solid").attr("style:text-underline-width", "auto")
                                  .attr("style:text-underline-color", "font-color");
        w.cerrar().cerrar();
    }
    w.abrir("text:list-style").attr("style:name", "L1");
    w.abrir("text:list-level-style-bullet").attr("text:level", "1").attr("text:bullet-char", "•");
    w.abrir("style:list-level-properties").attr("text:space-before", "0cm").attr("text:min-label-width", "0.8cm").cerrar();
    w.cerrar().cerrar();
    w.cerrar();   // automatic-styles

    w.abrir("office:body").abrir("office:presentation");
    int n = 0;
    for (const Diapositiva& d : p.diapositivas) {
        n++;
        w.abrir("draw:page").attr("draw:name", "page" + std::to_string(n))
         .attr("draw:style-name", d.fondo == Caja::SIN_COLOR ? std::string("dp1") : fondos[d.fondo])
         .attr("draw:master-page-name", "Default");
        for (const Caja& c : d.cajas) {
            w.abrir("draw:frame").attr("draw:style-name", "gr1").attr("svg:x", medida(c.x)).attr("svg:y", medida(c.y))
             .attr("svg:width", medida(c.w)).attr("svg:height", medida(c.h));
            if (c.tipo == Caja::IMAGEN) {
                if (!c.imagen.empty())
                    w.abrir("draw:image").attr("xlink:href", c.imagen).attr("xlink:type", "simple")
                     .attr("xlink:show", "embed").attr("xlink:actuate", "onLoad").cerrar();
                else
                    w.abrir("draw:text-box").cerrar();   // marco vacio de la plantilla
                w.cerrar();
                continue;
            }
            std::string est = estilos[claveEstilo(c)];
            w.abrir("draw:text-box");
            if (c.vinetas) w.abrir("text:list").attr("text:style-name", "L1");
            for (size_t ini = 0;;) {
                size_t fin = c.texto.find('\n', ini);
                if (fin == std::string::npos) fin = c.texto.size();
                if (c.vinetas) w.abrir("text:list-item");
                w.abrir("text:p").attr("text:style-name", est);
                for (size_t a = ini; a < fin;) {   // tramos con el mismo formato
                    int bits = c.bits(a);
                    size_t b = a + 1;
                    while (b < fin && c.bits(b) == bits) b++;
                    if (bits) w.abrir("text:span").attr("text:style-name", nombreTramo(bits));
                    textoConEspacios(w, c.texto.substr(a, b - a));
                    if (bits) w.cerrar();
                    a = b;
                }
                w.cerrar();
                if (c.vinetas) w.cerrar();
                if (fin >= c.texto.size()) break;
                ini = fin + 1;
            }
            if (c.vinetas) w.cerrar();
            w.cerrar().cerrar();   // text-box, frame
        }
        if (!d.notas.empty()) {
            // como LibreOffice: la miniatura de la diapositiva y el cuadro de notas (en A4 vertical)
            w.abrir("presentation:notes");
            w.abrir("draw:page-thumbnail").attr("draw:layer", "layout").attr("svg:width", "14cm").attr("svg:height", "7.875cm")
             .attr("svg:x", "3.5cm").attr("svg:y", "2.5cm").attr("draw:page-number", std::to_string(n))
             .attr("presentation:class", "page").cerrar();
            w.abrir("draw:frame").attr("draw:layer", "layout").attr("svg:width", "17cm").attr("svg:height", "14cm")
             .attr("svg:x", "2cm").attr("svg:y", "12cm").attr("presentation:class", "notes")
             .attr("presentation:placeholder", "false");
            w.abrir("draw:text-box");
            for (const std::string& l : lineas(d.notas)) {
                w.abrir("text:p");
                textoConEspacios(w, l);
                w.cerrar();
            }
            w.cerrar().cerrar().cerrar();   // text-box, frame, notes
        }
        w.cerrar();   // page
    }
    w.cerrar().cerrar();

    xml::Escritor s;
    s.abrir("office:document-styles");
    odf::espaciosDeNombres(s);
    s.abrir("office:automatic-styles");
    s.abrir("style:page-layout").attr("style:name", "PM1");
    s.abrir("style:page-layout-properties").attr("fo:margin-top", "0cm").attr("fo:margin-bottom", "0cm")
     .attr("fo:margin-left", "0cm").attr("fo:margin-right", "0cm").attr("fo:page-width", "28cm")
     .attr("fo:page-height", "15.75cm").attr("style:print-orientation", "landscape").cerrar();
    s.cerrar();
    s.cerrar();
    s.abrir("office:master-styles");
    s.abrir("style:master-page").attr("style:name", "Default").attr("style:page-layout-name", "PM1").cerrar();
    s.cerrar();
    s.cerrar();

    std::vector<zip::Entrada> extras;
    for (auto& kv : p.imagenes) extras.push_back({kv.first, kv.second, false});
    return odf::guardar(ruta, odf::MIME_PRESENTACION, w.resultado(), s.resultado(), extras, error);
}

// ---- lectura -------------------------------------------------------------------------

namespace {

struct EstiloTexto {
    double tamanoPt = 0;
    int negrita = -1, cursiva = -1, subrayado = -1, centro = -1;
    long color = Caja::SIN_COLOR, fondo = Caja::SIN_COLOR;
};

// Un parrafo leido: el texto y un estilo por byte (ver Caja::estilos).
struct ParrafoLeido { std::string texto, estilos; };

struct LectorOdp {
    std::map<std::string, EstiloTexto> estilos;
    double escala = 1;   // unidades logicas por punto

    void leerEstilos(const xml::Nodo* cont) {
        if (!cont) return;
        for (const xml::Nodo& n : cont->hijos) {
            if (n.nombre != "style:style") continue;
            EstiloTexto e;
            auto padre = estilos.find(n.attr("style:parent-style-name", ""));
            if (padre != estilos.end()) e = padre->second;
            if (const xml::Nodo* t = n.hijo("style:text-properties")) {
                if (const std::string* fs = t->attr("fo:font-size"))
                    if (fs->find('%') == std::string::npos) e.tamanoPt = odf::aPuntos(*fs);
                if (const std::string* fw = t->attr("fo:font-weight")) e.negrita = *fw == "bold" || std::atoi(fw->c_str()) >= 600;
                if (const std::string* fc = t->attr("fo:color")) e.color = odf::colorDe(*fc);
                if (const std::string* fs = t->attr("fo:font-style")) e.cursiva = *fs == "italic" || *fs == "oblique";
                if (const std::string* us = t->attr("style:text-underline-style")) e.subrayado = *us != "none";
            }
            if (const xml::Nodo* dp = n.hijo("style:drawing-page-properties"))
                if (dp->attr("draw:fill", "") == "solid") e.fondo = odf::colorDe(dp->attr("draw:fill-color", ""));
            if (const xml::Nodo* pp = n.hijo("style:paragraph-properties"))
                if (const std::string* a = pp->attr("fo:text-align")) e.centro = *a == "center";
            estilos[n.attr("style:name", "")] = e;
        }
    }

    // Aplica a la caja lo que digan los estilos de un parrafo y sus tramos.
    void aplicar(const xml::Nodo& p, Caja& c, bool& tamanoVisto) {
        auto usar = [&](const std::string& nombre) {
            auto it = estilos.find(nombre);
            if (it == estilos.end()) return;
            if (it->second.tamanoPt > 0 && !tamanoVisto) {
                c.tamano = std::max(8, static_cast<int>(std::lround(it->second.tamanoPt * escala)));
                tamanoVisto = true;
            }
            if (it->second.centro >= 0) c.alineacion = it->second.centro ? Caja::CENTRO : Caja::IZQUIERDA;
            if (it->second.color != Caja::SIN_COLOR) c.color = it->second.color;
        };
        usar(p.attr("text:style-name", ""));
        for (const xml::Nodo& h : p.hijos) if (h.nombre == "text:span") usar(h.attr("text:style-name", ""));
    }

    int bitsCon(int bits, const std::string& estilo) const {
        auto it = estilos.find(estilo);
        if (it == estilos.end()) return bits;
        auto poner = [&](int valor, int bit) { if (valor > 0) bits |= bit; else if (valor == 0) bits &= ~bit; };
        poner(it->second.negrita, Caja::NEGRITA);
        poner(it->second.cursiva, Caja::CURSIVA);
        poner(it->second.subrayado, Caja::SUBRAYADO);
        return bits;
    }

    void textoParrafo(const xml::Nodo& p, int bits, ParrafoLeido& out) const {
        auto agregar = [&](const std::string& t) {
            out.texto += t;
            out.estilos.append(t.size(), static_cast<char>(Caja::ESTILO_BASE + bits));
        };
        for (const xml::Nodo& h : p.hijos) {
            if (h.esTexto()) agregar(h.texto);
            else if (h.nombre == "text:s") agregar(std::string(std::max(1, std::min(1000, std::atoi(h.attr("text:c", "1").c_str()))), ' '));
            else if (h.nombre == "text:tab") agregar("\t");
            else if (h.nombre == "text:line-break") agregar(" ");
            else if (h.nombre == "text:span") textoParrafo(h, bitsCon(bits, h.attr("text:style-name", "")), out);
            else textoParrafo(h, bits, out);
        }
    }

    void parrafos(const xml::Nodo& n, Caja& c, std::vector<ParrafoLeido>& out, bool& tamanoVisto, bool enLista) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "text:p" || h.nombre == "text:h") {
                aplicar(h, c, tamanoVisto);
                ParrafoLeido pl;
                textoParrafo(h, bitsCon(0, h.attr("text:style-name", "")), pl);
                out.push_back(std::move(pl));
                if (enLista) c.vinetas = true;
            } else if (h.nombre == "text:list" || h.nombre == "text:list-item") {
                parrafos(h, c, out, tamanoVisto, true);
            }
        }
    }
};

int unidades(const std::string& m, double escala) { return static_cast<int>(std::lround(odf::aPuntos(m) * escala)); }

}  // namespace

bool abrirOdp(const std::string& ruta, Presentacion& p, std::string& error) {
    zip::Lector paquete;
    xml::Nodo content, styles;
    if (!odf::abrir(ruta, odf::MIME_PRESENTACION, paquete, content, styles, error)) return false;
    const xml::Nodo* pres = content.buscar("office:presentation");
    if (!pres) { error = "El archivo no tiene diapositivas."; return false; }

    LectorOdp l;
    // el ancho de pagina define la escala (LibreOffice usa 28 cm; las viejas 4:3, 25,4 cm)
    double anchoPagina = ANCHO_PT;
    if (const xml::Nodo* pl = styles.buscar("style:page-layout-properties"))
        if (const std::string* w = pl->attr("fo:page-width")) anchoPagina = odf::aPuntos(*w);
    if (anchoPagina <= 0) anchoPagina = ANCHO_PT;
    l.escala = Presentacion::ANCHO / anchoPagina;
    l.leerEstilos(styles.hijo("office:styles"));
    l.leerEstilos(styles.hijo("office:automatic-styles"));
    l.leerEstilos(content.hijo("office:automatic-styles"));

    p.diapositivas.clear();
    p.imagenes.clear();
    for (const xml::Nodo& pag : pres->hijos) {
        if (pag.nombre != "draw:page") continue;
        Diapositiva d;
        auto ep = l.estilos.find(pag.attr("draw:style-name", ""));
        if (ep != l.estilos.end()) d.fondo = ep->second.fondo;
        for (const xml::Nodo& f : pag.hijos) {
            if (f.nombre == "presentation:notes") {
                // LibreOffice a veces quita presentation:class="notes": vale cualquier cuadro
                // de texto de la pagina de notas (la miniatura es draw:page-thumbnail)
                for (const xml::Nodo& nf : f.hijos) {
                    if (nf.nombre != "draw:frame") continue;
                    std::string clase = nf.attr("presentation:class", "notes");
                    if (clase != "notes" && clase != "outline" && clase != "text") continue;
                    const xml::Nodo* tb = nf.hijo("draw:text-box");
                    if (!tb) continue;
                    Caja tmp;
                    bool visto = false;
                    std::vector<ParrafoLeido> ps;
                    l.parrafos(*tb, tmp, ps, visto, false);
                    for (size_t i = 0; i < ps.size(); i++) d.notas += (i ? "\n" : "") + ps[i].texto;
                }
                continue;
            }
            if (f.nombre != "draw:frame") continue;
            Caja c;
            c.x = unidades(f.attr("svg:x", "0"), l.escala);
            c.y = unidades(f.attr("svg:y", "0"), l.escala);
            c.w = std::max(20, unidades(f.attr("svg:width", "0"), l.escala));
            c.h = std::max(20, unidades(f.attr("svg:height", "0"), l.escala));
            std::string clase = f.attr("presentation:class", "");
            if (const xml::Nodo* img = f.hijo("draw:image")) {
                c.tipo = Caja::IMAGEN;
                std::string href = img->attr("xlink:href", "");
                std::string bytes;
                if (!href.empty() && paquete.leer(href, bytes)) {
                    std::string ext = href.substr(href.rfind('.') + 1);
                    for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (ext == "jpeg") ext = "jpg";
                    c.imagen = p.agregarImagen(bytes, ext);
                }
                d.cajas.push_back(c);
                continue;
            }
            const xml::Nodo* tb = f.hijo("draw:text-box");
            if (!tb) continue;
            // valores por defecto de LibreOffice para las clases de su plantilla
            if (clase == "title") { c.tamano = 60; c.negrita = false; }
            else c.tamano = 40;
            bool tamanoVisto = false;
            std::vector<ParrafoLeido> ps;
            l.parrafos(*tb, c, ps, tamanoVisto, false);
            if (clase == "outline") c.vinetas = true;
            if (ps.empty() && clase.empty()) {
                // marco vacio de imagen (asi guardamos los de la plantilla Título e imagen)
                c.tipo = Caja::IMAGEN;
                d.cajas.push_back(c);
                continue;
            }
            for (size_t i = 0; i < ps.size(); i++) {
                if (i) { c.texto += '\n'; c.estilos += Caja::ESTILO_BASE; }
                c.texto += ps[i].texto;
                c.estilos += ps[i].estilos;
            }
            c.negrita = false;   // la negrita (del parrafo o de tramos) vino en los estilos
            c.normalizarEstilos();
            d.cajas.push_back(c);
        }
        p.diapositivas.push_back(d);
    }
    if (p.diapositivas.empty()) p.diapositivas.push_back(Presentacion::dePlantilla(Presentacion::VACIA));
    return true;
}

}  // namespace formatos
