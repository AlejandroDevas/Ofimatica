// Importar PPTX (solo lectura): diapositivas en orden, cuadros de texto (con su
// posicion, tamaño de letra, negrita, centrado y viñetas) e imagenes PNG/JPEG.
// Lo que no sabemos dibujar (tablas, graficos, formas, videos) se cuenta y se avisa.
//
// Posiciones: PowerPoint usa EMU (914 400 por pulgada) y una diapositiva de
// cualquier tamaño; se escala para que entre en 1600 x 900 sin deformarse.
// Un marcador ("placeholder") sin posicion propia la hereda del diseño
// (slideLayout) o del patron (slideMaster).
#include <algorithm>
#include <cstdlib>
#include <map>
#include "archivo.h"
#include "formatos_presenta.h"
#include "imagen_info.h"
#include "xml.h"
#include "zip.h"

namespace formatos {

namespace {

struct Rect { double x = 0, y = 0, w = 0, h = 0; bool hay = false; };

// Transformacion de un grupo: coordenadas de los hijos -> de la diapositiva.
struct Transf {
    double ox = 0, oy = 0, sx = 1, sy = 1;   // x' = ox + x * sx
    Rect aplicar(Rect r) const {
        if (!r.hay) return r;
        r.x = ox + r.x * sx; r.y = oy + r.y * sy; r.w *= sx; r.h *= sy;
        return r;
    }
};

double num(const xml::Nodo* n, const char* a) { return n ? std::atof(n->attr(a, "0").c_str()) : 0; }

Rect rectDe(const xml::Nodo* spPr) {
    Rect r;
    const xml::Nodo* x = spPr ? spPr->hijo("a:xfrm") : nullptr;
    if (!x) return r;
    const xml::Nodo* off = x->hijo("a:off");
    const xml::Nodo* ext = x->hijo("a:ext");
    if (!off || !ext) return r;
    r.x = num(off, "x"); r.y = num(off, "y"); r.w = num(ext, "cx"); r.h = num(ext, "cy");
    r.hay = r.w > 0 && r.h > 0;
    return r;
}

std::string carpeta(const std::string& ruta) {
    size_t p = ruta.rfind('/');
    return p == std::string::npos ? "" : ruta.substr(0, p + 1);
}

// "../media/image1.png" relativo a "ppt/slides/" -> "ppt/media/image1.png"
std::string resolver(const std::string& base, const std::string& destino) {
    if (!destino.empty() && destino[0] == '/') return destino.substr(1);
    std::vector<std::string> partes;
    std::string todo = base + destino, parte;
    for (size_t i = 0; i <= todo.size(); i++) {
        if (i == todo.size() || todo[i] == '/') {
            if (parte == "..") { if (!partes.empty()) partes.pop_back(); }
            else if (!parte.empty() && parte != ".") partes.push_back(parte);
            parte.clear();
        } else parte += todo[i];
    }
    std::string r;
    for (const std::string& p : partes) r += (r.empty() ? "" : "/") + p;
    return r;
}

// <a:solidFill><a:srgbClr val="1F4E79"/></a:solidFill> -> 0x1F4E79. Los colores
// del tema (schemeClr) dependen de la paleta del patron: no se leen.
long colorDe(const xml::Nodo* padre) {
    const xml::Nodo* sf = padre ? padre->hijo("a:solidFill") : nullptr;
    const xml::Nodo* c = sf ? sf->hijo("a:srgbClr") : nullptr;
    if (!c) return Caja::SIN_COLOR;
    std::string v = c->attr("val", "");
    if (v.size() != 6) return Caja::SIN_COLOR;
    char* fin = nullptr;
    long r = std::strtol(v.c_str(), &fin, 16);
    return fin && *fin == 0 ? r : Caja::SIN_COLOR;
}

// Un marcador del diseño o del patron: su posicion, su tipo y su letra por omision.
struct Marcador { std::string tipo, idx; Rect r; int sz = 0; std::string algn; };

// Estilos generales del patron (p:txStyles): tamaño y alineacion por omision.
struct EstilosPatron { int tituloSz = 0, cuerpoSz = 0, otroSz = 0; bool tituloCentrado = false; };

// tamaño (en puntos) y alineacion del primer nivel de una lista de estilos
void primerNivel(const xml::Nodo* lista, int& sz, std::string& algn) {
    const xml::Nodo* l1 = lista ? lista->hijo("a:lvl1pPr") : nullptr;
    if (!l1) return;
    algn = l1->attr("algn", "");
    if (const xml::Nodo* d = l1->hijo("a:defRPr")) sz = std::max(0, std::min(4000, std::atoi(d->attr("sz", "0").c_str()) / 100));
}

struct LectorPptx {
    LectorPptx(zip::Lector& z_, Presentacion& p_) : z(z_), p(p_) {}
    zip::Lector& z;
    Presentacion& p;
    double escala = 1, dx = 0, dy = 0;   // EMU -> unidades de la diapositiva
    int omitidos = 0, imagenesRaras = 0;
    // muchas diapositivas comparten diseño y patron: se leen una sola vez
    std::map<std::string, std::vector<Marcador>> cacheMarcadores;
    std::map<std::string, EstilosPatron> cacheEstilos;

    bool leerXml(const std::string& ruta, xml::Nodo& raiz) {
        std::string datos, err;
        return z.leer(ruta, datos) && xml::analizar(datos, raiz, err);
    }

    // rId -> ruta completa, de las relaciones de "parte"
    std::map<std::string, std::string> relaciones(const std::string& parte) {
        std::map<std::string, std::string> r;
        xml::Nodo raiz;
        std::string rels = carpeta(parte) + "_rels/" + parte.substr(carpeta(parte).size()) + ".rels";
        if (!leerXml(rels, raiz)) return r;
        for (const xml::Nodo& n : raiz.hijos)
            if (n.nombre == "Relationship") {
                if (n.attr("TargetMode", "") == "External") continue;
                r[n.attr("Id", "")] = resolver(carpeta(parte), n.attr("Target", ""));
            }
        return r;
    }

    // Marcadores de un diseño o patron (con posicion).
    std::vector<Marcador> marcadores(const std::string& parte) {
        std::vector<Marcador> v;
        xml::Nodo raiz;
        if (parte.empty() || !leerXml(parte, raiz)) return v;
        const xml::Nodo* arbol = raiz.buscar("p:spTree");
        if (!arbol) return v;
        for (const xml::Nodo& sp : arbol->hijos) {
            if (sp.nombre != "p:sp") continue;
            const xml::Nodo* ph = sp.buscar("p:ph");
            if (!ph) continue;
            Marcador m;
            m.tipo = ph->attr("type", "body");
            m.idx = ph->attr("idx", "");
            m.r = rectDe(sp.hijo("p:spPr"));
            if (const xml::Nodo* cuerpo = sp.hijo("p:txBody")) primerNivel(cuerpo->hijo("a:lstStyle"), m.sz, m.algn);
            v.push_back(m);   // aunque no tenga posicion: puede tener la letra
        }
        return v;
    }

    // El marcador que corresponde: primero por idx, despues por tipo (title y ctrTitle son lo mismo).
    static const Marcador* buscarMarcador(const std::vector<Marcador>& v, const std::string& tipo, const std::string& idx) {
        auto norm = [](const std::string& t) {
            return t == "ctrTitle" ? std::string("title") : t == "subTitle" || t == "obj" ? std::string("body") : t;
        };
        if (!idx.empty()) for (const Marcador& m : v) if (m.idx == idx) return &m;
        for (const Marcador& m : v) if (norm(m.tipo) == norm(tipo)) return &m;
        return nullptr;
    }

    EstilosPatron estilosDe(const std::string& patron) {
        EstilosPatron e;
        xml::Nodo raiz;
        if (patron.empty() || !leerXml(patron, raiz)) return e;
        const xml::Nodo* st = raiz.buscar("p:txStyles");
        if (!st) return e;
        std::string algn;
        primerNivel(st->hijo("p:titleStyle"), e.tituloSz, algn);
        e.tituloCentrado = algn == "ctr";
        primerNivel(st->hijo("p:bodyStyle"), e.cuerpoSz, algn);
        primerNivel(st->hijo("p:otherStyle"), e.otroSz, algn);
        return e;
    }

    // Un archivo dañado puede traer 1e308: pasar eso a int es indefinido, asi que
    // se acota a algo razonable (unas cuantas diapositivas de distancia).
    static int entero(double v) {
        if (!(v > -100000)) return -100000;   // tambien NaN
        if (v > 100000) return 100000;
        return static_cast<int>(v + 0.5);
    }
    void ubicar(Caja& c, const Rect& r) {
        c.x = entero(dx + r.x * escala);
        c.y = entero(dy + r.y * escala);
        c.w = std::max(10, entero(r.w * escala));
        c.h = std::max(10, entero(r.h * escala));
    }

    // szHeredado y algnHeredado: lo que dicen el diseño o el patron para este marcador.
    void texto(const xml::Nodo& sp, Rect r, const std::string& tipoPh, int szHeredado, const std::string& algnHeredado,
               const EstilosPatron& ep, Diapositiva& d) {
        const xml::Nodo* cuerpo = sp.hijo("p:txBody");
        if (!cuerpo) return;
        Caja c;
        c.tipo = Caja::TEXTO;
        std::string t, est;   // texto y un estilo por byte
        int tamanoPt = 0;
        bool centrado = false, primero = true, conVinetas = false, sinVinetas = false;
        long color = Caja::SIN_COLOR;
        for (const xml::Nodo& par : cuerpo->hijos) {
            if (par.nombre != "a:p") continue;
            std::string linea, estLinea;
            auto cerrarLinea = [&]() {
                if (!primero) { t += '\n'; est += Caja::ESTILO_BASE; }
                t += linea; est += estLinea;
                primero = false;
                linea.clear(); estLinea.clear();
            };
            if (const xml::Nodo* pPr = par.hijo("a:pPr")) {
                if (pPr->attr("algn", "") == "ctr" && primero) centrado = true;
                if (pPr->hijo("a:buChar") || pPr->hijo("a:buAutoNum")) conVinetas = true;
                if (pPr->hijo("a:buNone")) sinVinetas = true;
            }
            for (const xml::Nodo& run : par.hijos) {
                if (run.nombre == "a:br") { cerrarLinea(); continue; }
                if (run.nombre != "a:r" && run.nombre != "a:fld") continue;
                int bits = 0;
                if (const xml::Nodo* rPr = run.hijo("a:rPr")) {
                    if (!tamanoPt) tamanoPt = std::max(0, std::min(4000, std::atoi(rPr->attr("sz", "0").c_str()) / 100));
                    if (rPr->attr("b", "0") == "1") bits |= Caja::NEGRITA;
                    if (rPr->attr("i", "0") == "1") bits |= Caja::CURSIVA;
                    if (rPr->attr("u", "none") != "none") bits |= Caja::SUBRAYADO;
                    if (color == Caja::SIN_COLOR) color = colorDe(rPr);
                }
                if (const xml::Nodo* at = run.hijo("a:t")) {
                    std::string r = at->textoTodo();
                    linea += r;
                    estLinea.append(r.size(), static_cast<char>(Caja::ESTILO_BASE + bits));
                }
            }
            cerrarLinea();
        }
        while (!t.empty() && t.back() == '\n') { t.pop_back(); est.pop_back(); }
        if (t.empty()) return;   // marcadores vacios ("Haga clic para agregar texto") no se importan
        bool titulo = tipoPh == "title" || tipoPh == "ctrTitle";
        bool cuerpoPh = tipoPh == "body" || tipoPh == "obj" || (tipoPh.empty() == false && tipoPh != "title" &&
                        tipoPh != "ctrTitle" && tipoPh != "subTitle" && tipoPh != "dt" && tipoPh != "ftr" && tipoPh != "sldNum");
        if (!tamanoPt) tamanoPt = szHeredado;
        if (!tamanoPt) tamanoPt = titulo ? ep.tituloSz : (cuerpoPh || tipoPh == "subTitle") ? ep.cuerpoSz : ep.otroSz;
        if (!tamanoPt) tamanoPt = titulo ? 40 : (tipoPh == "subTitle" ? 24 : cuerpoPh ? 24 : 18);
        if (!centrado && algnHeredado == "ctr") centrado = true;
        if (!centrado && titulo && algnHeredado.empty() && ep.tituloCentrado) centrado = true;
        if (!r.hay) {   // sin posicion en ningun lado: lugares de siempre
            r.hay = true;
            r.x = 0.05 / escala * 1600; r.w = 0.9 / escala * 1600;
            r.y = (titulo ? 40 : 220) / escala; r.h = (titulo ? 150 : 600) / escala;
        }
        ubicar(c, r);
        c.texto = t;
        c.estilos = est;
        c.negrita = false;
        c.normalizarEstilos();
        // 1 punto = 12 700 EMU
        c.tamano = std::max(8, std::min(400, entero(tamanoPt * 12700 * escala)));
        c.negrita = c.negrita || titulo;
        c.alineacion = centrado || tipoPh == "ctrTitle" ? Caja::CENTRO : Caja::IZQUIERDA;
        c.vinetas = conVinetas || (cuerpoPh && !sinVinetas);
        c.color = color == 0 ? Caja::SIN_COLOR : color;   // negro explicito == el de siempre
        d.cajas.push_back(c);
    }

    void imagen(const xml::Nodo& pic, Rect r, const std::map<std::string, std::string>& rels, Diapositiva& d) {
        const xml::Nodo* blip = pic.buscar("a:blip");
        if (!blip || !r.hay) { omitidos++; return; }
        auto it = rels.find(blip->attr("r:embed", ""));
        std::string bytes, err;
        if (it == rels.end() || !z.leer(it->second, bytes)) { omitidos++; return; }
        std::string ext = archivo::extension(it->second);
        if (ext == "jpeg") ext = "jpg";
        int w, h;
        if ((ext != "png" && ext != "jpg") || !imagen_info::aceptable(bytes, err) || !imagen_info::dimensiones(bytes, w, h)) {
            imagenesRaras++;   // EMF, WMF, SVG, TIFF o enorme
            return;
        }
        Caja c;
        c.tipo = Caja::IMAGEN;
        ubicar(c, r);
        c.imagen = p.agregarImagen(bytes, ext);
        d.cajas.push_back(c);
    }

    void arbol(const xml::Nodo& padre, const Transf& tf, const std::map<std::string, std::string>& rels,
               const std::vector<Marcador>& diseno, const std::vector<Marcador>& patron, const EstilosPatron& ep,
               Diapositiva& d, int profundidad) {
        if (profundidad > 32) return;
        for (const xml::Nodo& n : padre.hijos) {
            if (n.nombre == "p:sp") {
                const xml::Nodo* ph = n.buscar("p:ph");
                std::string tipo = ph ? ph->attr("type", "body") : "", idx = ph ? ph->attr("idx", "") : "";
                if (tipo == "dt" || tipo == "ftr" || tipo == "sldNum") continue;   // fecha, pie, numero
                Rect r = tf.aplicar(rectDe(n.hijo("p:spPr")));
                const Marcador* md = ph ? buscarMarcador(diseno, tipo, idx) : nullptr;
                const Marcador* mp = ph ? buscarMarcador(patron, tipo, idx) : nullptr;
                if (!r.hay && md) r = md->r;
                if (!r.hay && mp) r = mp->r;
                int sz = 0;
                std::string algn;
                if (const xml::Nodo* cuerpo = n.hijo("p:txBody")) primerNivel(cuerpo->hijo("a:lstStyle"), sz, algn);
                if (!sz && md) sz = md->sz;
                if (!sz && mp) sz = mp->sz;
                if (algn.empty() && md) algn = md->algn;
                if (algn.empty() && mp) algn = mp->algn;
                texto(n, r, tipo, sz, algn, ep, d);
            } else if (n.nombre == "p:pic") {
                imagen(n, tf.aplicar(rectDe(n.hijo("p:spPr"))), rels, d);
            } else if (n.nombre == "p:grpSp") {
                Transf hijo = tf;
                if (const xml::Nodo* x = n.hijo("p:grpSpPr") ? n.hijo("p:grpSpPr")->hijo("a:xfrm") : nullptr) {
                    const xml::Nodo *off = x->hijo("a:off"), *ext = x->hijo("a:ext"), *coff = x->hijo("a:chOff"), *cext = x->hijo("a:chExt");
                    if (off && ext && coff && cext && num(cext, "cx") > 0 && num(cext, "cy") > 0) {
                        double sx = num(ext, "cx") / num(cext, "cx"), sy = num(ext, "cy") / num(cext, "cy");
                        double ox = num(off, "x") - num(coff, "x") * sx, oy = num(off, "y") - num(coff, "y") * sy;
                        hijo.ox = tf.ox + ox * tf.sx; hijo.oy = tf.oy + oy * tf.sy;
                        hijo.sx = tf.sx * sx; hijo.sy = tf.sy * sy;
                    }
                }
                arbol(n, hijo, rels, diseno, patron, ep, d, profundidad + 1);
            } else if (n.nombre == "p:graphicFrame" || n.nombre == "p:cxnSp" || n.nombre == "mc:AlternateContent") {
                omitidos++;   // tablas, graficos, diagramas, conectores
            }
        }
    }

    // Texto del cuadro de notas (el marcador "body") de una pagina de notas.
    std::string notas(const std::string& parte) {
        xml::Nodo raiz;
        if (parte.empty() || !leerXml(parte, raiz)) return "";
        const xml::Nodo* arbol = raiz.buscar("p:spTree");
        if (!arbol) return "";
        // el marcador "body"; si no hay (LibreOffice guarda a veces un cuadro comun),
        // el primer cuadro de texto que no sea numero, fecha, encabezado ni pie
        for (int pasada = 0; pasada < 2; pasada++)
        for (const xml::Nodo& sp : arbol->hijos) {
            const xml::Nodo* ph = sp.nombre == "p:sp" ? sp.buscar("p:ph") : nullptr;
            const xml::Nodo* cuerpo = sp.nombre == "p:sp" ? sp.hijo("p:txBody") : nullptr;
            if (!cuerpo) continue;
            std::string tipo = ph ? ph->attr("type", "body") : "";
            if (pasada == 0 ? tipo != "body" : (tipo == "sldNum" || tipo == "dt" || tipo == "hdr" || tipo == "ftr" || tipo == "sldImg")) continue;
            std::string t;
            for (const xml::Nodo& par : cuerpo->hijos) {
                if (par.nombre != "a:p") continue;
                std::string linea;
                for (const xml::Nodo& run : par.hijos)
                    if (const xml::Nodo* at = (run.nombre == "a:r" || run.nombre == "a:fld") ? run.hijo("a:t") : nullptr)
                        linea += at->textoTodo();
                t += (t.empty() ? "" : "\n") + linea;
            }
            while (!t.empty() && t.back() == '\n') t.pop_back();
            if (t.empty() && pasada == 1) continue;
            return t;
        }
        return "";
    }

    std::string relacionDeTipo(const std::string& parte, const char* sufijo) {
        xml::Nodo raiz;
        std::string rels = carpeta(parte) + "_rels/" + parte.substr(carpeta(parte).size()) + ".rels";
        if (!leerXml(rels, raiz)) return "";
        for (const xml::Nodo& n : raiz.hijos) {
            std::string tipo = n.attr("Type", "");
            if (n.nombre == "Relationship" && tipo.size() >= std::string(sufijo).size() &&
                tipo.compare(tipo.size() - std::string(sufijo).size(), std::string::npos, sufijo) == 0)
                return resolver(carpeta(parte), n.attr("Target", ""));
        }
        return "";
    }
};

}  // namespace

bool abrirPptx(const std::string& ruta, Presentacion& p, std::string& error, std::string& aviso) {
    zip::Lector z;
    if (!z.abrir(ruta, error)) return false;
    xml::Nodo pres;
    std::string datos;
    if (!z.leer("ppt/presentation.xml", datos) || !xml::analizar(datos, pres, error)) {
        if (error.empty()) error = "No es una presentación de PowerPoint (falta ppt/presentation.xml).";
        return false;
    }
    Presentacion nueva;
    nueva.diapositivas.clear();
    LectorPptx l(z, nueva);
    double cx = 12192000, cy = 6858000;   // 16:9 por defecto
    if (const xml::Nodo* sz = pres.buscar("p:sldSz")) {
        if (num(sz, "cx") > 0) cx = num(sz, "cx");
        if (num(sz, "cy") > 0) cy = num(sz, "cy");
    }
    l.escala = std::min(Presentacion::ANCHO / cx, Presentacion::ALTO / cy);
    l.dx = (Presentacion::ANCHO - cx * l.escala) / 2;   // una diapositiva 4:3 queda centrada
    l.dy = (Presentacion::ALTO - cy * l.escala) / 2;

    auto rels = l.relaciones("ppt/presentation.xml");
    const xml::Nodo* lista = pres.buscar("p:sldIdLst");
    if (lista)
        for (const xml::Nodo& id : lista->hijos) {
            if (id.nombre != "p:sldId") continue;
            auto it = rels.find(id.attr("r:id", ""));
            if (it == rels.end()) continue;
            xml::Nodo diapo;
            if (!l.leerXml(it->second, diapo)) { l.omitidos++; continue; }
            if (diapo.attr("show", "1") == "0") continue;   // diapositiva oculta
            auto relsDiapo = l.relaciones(it->second);
            std::string diseno = l.relacionDeTipo(it->second, "/slideLayout");
            std::string patron = diseno.empty() ? "" : l.relacionDeTipo(diseno, "/slideMaster");
            if (!l.cacheMarcadores.count(diseno)) l.cacheMarcadores[diseno] = l.marcadores(diseno);
            if (!l.cacheMarcadores.count(patron)) l.cacheMarcadores[patron] = l.marcadores(patron);
            if (!l.cacheEstilos.count(patron)) l.cacheEstilos[patron] = l.estilosDe(patron);
            const auto& mDiseno = l.cacheMarcadores[diseno];
            const auto& mPatron = l.cacheMarcadores[patron];
            const EstilosPatron& ep = l.cacheEstilos[patron];
            Diapositiva d;
            if (const xml::Nodo* bg = diapo.buscar("p:bgPr")) d.fondo = colorDe(bg);
            d.notas = l.notas(l.relacionDeTipo(it->second, "/notesSlide"));
            if (const xml::Nodo* arbol = diapo.buscar("p:spTree")) l.arbol(*arbol, Transf(), relsDiapo, mDiseno, mPatron, ep, d, 0);
            nueva.diapositivas.push_back(d);
            if (nueva.diapositivas.size() >= 2000) break;
        }
    if (nueva.diapositivas.empty()) { error = "La presentación no tiene diapositivas que se puedan leer."; return false; }
    p = nueva;
    aviso.clear();
    if (l.omitidos) aviso += std::to_string(l.omitidos) + " elementos (tablas, gráficos, diagramas o formas) no se importaron.\n";
    if (l.imagenesRaras) aviso += std::to_string(l.imagenesRaras) + " imágenes en formatos que no se pueden mostrar (EMF, SVG...) no se importaron.\n";
    if (!aviso.empty()) aviso = "Se abrió la presentación de PowerPoint, pero:\n" + aviso + "Al guardar se usa el formato ODP.";
    return true;
}

}  // namespace formatos
