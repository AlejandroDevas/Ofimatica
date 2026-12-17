// Formato ODT (OpenDocument Text): el subconjunto que maneja el editor.
//   Parrafos (text:p), titulos 1-3 (text:h), listas con viñeta (text:list),
//   negrita / cursiva / subrayado (text:span con estilos automaticos).
// Al abrir se toleran muchas mas cosas (tablas, secciones, enlaces, notas...):
// se conserva su texto aunque se pierda el formato que no entendemos.
#include <cstdlib>
#include <map>
#include "formatos_texto.h"
#include "odf.h"

namespace formatos {

namespace {

const char* NOMBRE_TITULO[] = {"", "Heading_20_1", "Heading_20_2", "Heading_20_3"};

// Texto de un tramo con los espacios codificados como pide ODF: los espacios
// repetidos (o al principio del parrafo) van como <text:s/>, los tabs como <text:tab/>.
void escribirTexto(xml::Escritor& w, const std::string& t, bool& anteriorEspacio) {
    std::string normal;
    auto vaciar = [&]() { w.texto(normal); normal.clear(); };
    for (size_t i = 0; i < t.size(); i++) {
        char c = t[i];
        if (c == ' ') {
            if (!anteriorEspacio) { normal += ' '; anteriorEspacio = true; continue; }
            size_t n = 1;
            while (i + 1 < t.size() && t[i + 1] == ' ') { n++; i++; }
            vaciar();
            w.abrir("text:s");
            if (n > 1) w.attr("text:c", std::to_string(n));
            w.cerrar();
        } else if (c == '\t') {
            vaciar();
            w.abrir("text:tab").cerrar();
            anteriorEspacio = false;
        } else {
            normal += c;
            anteriorEspacio = false;
        }
    }
    vaciar();
}

std::string stylesXml() {
    xml::Escritor w;
    w.abrir("office:document-styles");
    odf::espaciosDeNombres(w);
    w.abrir("office:font-face-decls");
    w.abrir("style:font-face").attr("style:name", "Liberation Sans").attr("svg:font-family", "'Liberation Sans'")
     .attr("style:font-family-generic", "swiss").cerrar();
    w.cerrar();
    w.abrir("office:styles");
    w.abrir("style:default-style").attr("style:family", "paragraph");
    w.abrir("style:text-properties").attr("style:font-name", "Liberation Sans").attr("fo:font-size", "11pt")
     .attr("fo:language", "es").attr("fo:country", "MX").cerrar();
    w.cerrar();
    w.abrir("style:style").attr("style:name", "Standard").attr("style:family", "paragraph").attr("style:class", "text");
    w.abrir("style:paragraph-properties").attr("fo:margin-top", "0cm").attr("fo:margin-bottom", "0.18cm").cerrar();
    w.cerrar();
    const char* tamanos[] = {"", "20pt", "16pt", "13pt"};
    for (int n = 1; n <= 3; n++) {
        w.abrir("style:style").attr("style:name", NOMBRE_TITULO[n])
         .attr("style:display-name", "Heading " + std::to_string(n))
         .attr("style:family", "paragraph").attr("style:parent-style-name", "Standard")
         .attr("style:next-style-name", "Standard").attr("style:default-outline-level", std::to_string(n))
         .attr("style:class", "text");
        w.abrir("style:paragraph-properties").attr("fo:margin-top", "0.42cm").attr("fo:margin-bottom", "0.21cm")
         .attr("fo:keep-with-next", "always").cerrar();
        w.abrir("style:text-properties").attr("fo:font-size", tamanos[n]).attr("fo:font-weight", "bold").cerrar();
        w.cerrar();
    }
    w.cerrar();   // office:styles
    w.abrir("office:automatic-styles");
    w.abrir("style:page-layout").attr("style:name", "pm1");
    w.abrir("style:page-layout-properties").attr("fo:page-width", "21.59cm").attr("fo:page-height", "27.94cm")
     .attr("fo:margin-top", "2cm").attr("fo:margin-bottom", "2cm").attr("fo:margin-left", "2.5cm")
     .attr("fo:margin-right", "2.5cm").cerrar();
    w.cerrar();
    w.cerrar();
    w.abrir("office:master-styles");
    w.abrir("style:master-page").attr("style:name", "Standard").attr("style:page-layout-name", "pm1").cerrar();
    w.cerrar();
    return w.resultado();
}

}  // namespace

bool guardarOdt(const DocTexto& doc, const std::string& ruta, std::string& error) {
    xml::Escritor w;
    w.abrir("office:document-content");
    odf::espaciosDeNombres(w);

    // Un estilo automatico por cada combinacion de negrita/cursiva/subrayado: T1..T7.
    w.abrir("office:automatic-styles");
    for (int b = 1; b < 8; b++) {
        w.abrir("style:style").attr("style:name", "T" + std::to_string(b)).attr("style:family", "text");
        w.abrir("style:text-properties");
        if (b & estilo::NEGRITA) w.attr("fo:font-weight", "bold").attr("style:font-weight-complex", "bold");
        if (b & estilo::CURSIVA) w.attr("fo:font-style", "italic").attr("style:font-style-complex", "italic");
        if (b & estilo::SUBRAYADO) w.attr("style:text-underline-style", "solid")
                                    .attr("style:text-underline-width", "auto")
                                    .attr("style:text-underline-color", "font-color");
        w.cerrar().cerrar();
    }
    w.abrir("text:list-style").attr("style:name", "L1");
    w.abrir("text:list-level-style-bullet").attr("text:level", "1").attr("text:bullet-char", "\xE2\x80\xA2");
    w.abrir("style:list-level-properties").attr("text:list-level-position-and-space-mode", "label-alignment");
    w.abrir("style:list-level-label-alignment").attr("text:label-followed-by", "listtab")
     .attr("text:list-tab-stop-position", "0.635cm").attr("text:text-indent", "-0.635cm")
     .attr("fo:margin-left", "0.635cm").cerrar();
    w.cerrar().cerrar().cerrar();
    w.cerrar();   // automatic-styles

    w.abrir("office:body").abrir("office:text");
    bool enLista = false;
    for (const DocTexto::Parrafo& p : doc.parrafos()) {
        size_t ini = p.inicio;
        if (p.lista) {
            ini += estilo::LARGO_VINETA;
            if (!enLista) { w.abrir("text:list").attr("text:style-name", "L1"); enLista = true; }
            w.abrir("text:list-item");
        } else if (enLista) {
            w.cerrar();
            enLista = false;
        }
        if (p.tipo != estilo::NORMAL && !p.lista) {
            w.abrir("text:h").attr("text:style-name", NOMBRE_TITULO[p.tipo])
             .attr("text:outline-level", std::to_string(p.tipo));
        } else {
            w.abrir("text:p").attr("text:style-name", "Standard");
        }
        bool anteriorEspacio = true;   // los espacios al principio del parrafo se codifican todos
        for (const DocTexto::Tramo& t : doc.tramos(ini, p.fin)) {
            std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
            if (t.bits) {
                w.abrir("text:span").attr("text:style-name", "T" + std::to_string(t.bits));
                escribirTexto(w, s, anteriorEspacio);
                w.cerrar();
            } else {
                escribirTexto(w, s, anteriorEspacio);
            }
        }
        w.cerrar();                  // text:p / text:h
        if (p.lista) w.cerrar();     // text:list-item
    }
    if (enLista) w.cerrar();
    w.cerrar().cerrar();   // office:text, office:body
    return odf::guardar(ruta, odf::MIME_TEXTO, w.resultado(), stylesXml(), {}, error);
}

// ---- Lectura -------------------------------------------------------------------

namespace {

struct InfoEstilo { int bits = 0; int quitar = 0; int titulo = 0; std::string padre; };

class LectorOdt {
public:
    DocTexto& doc;
    std::map<std::string, InfoEstilo> estilos;
    std::string error;

    explicit LectorOdt(DocTexto& d) : doc(d) {}

    void leerEstilos(const xml::Nodo* contenedor) {
        if (!contenedor) return;
        for (const xml::Nodo& s : contenedor->hijos) {
            if (s.nombre != "style:style") continue;
            InfoEstilo e;
            e.padre = s.attr("style:parent-style-name", "");
            if (const xml::Nodo* tp = s.hijo("style:text-properties")) {
                std::string peso = tp->attr("fo:font-weight", ""), forma = tp->attr("fo:font-style", "");
                std::string sub = tp->attr("style:text-underline-style", "");
                if (peso == "bold" || (peso.size() == 3 && peso >= "600")) e.bits |= estilo::NEGRITA;
                else if (peso == "normal") e.quitar |= estilo::NEGRITA;
                if (forma == "italic" || forma == "oblique") e.bits |= estilo::CURSIVA;
                else if (forma == "normal") e.quitar |= estilo::CURSIVA;
                if (!sub.empty() && sub != "none") e.bits |= estilo::SUBRAYADO;
                else if (sub == "none") e.quitar |= estilo::SUBRAYADO;
            }
            std::string nombre = s.attr("style:name", "");
            std::string visible = s.attr("style:display-name", nombre);
            e.titulo = nivelTitulo(nombre);
            if (!e.titulo) e.titulo = nivelTitulo(visible);
            if (!e.titulo) {
                std::string nivel = s.attr("style:default-outline-level", "");
                if (!nivel.empty()) e.titulo = std::atoi(nivel.c_str());
            }
            estilos[nombre] = e;
        }
    }

    static int nivelTitulo(const std::string& n) {
        if (n == "Title" || n == "Título") return 1;
        for (const char* pre : {"Heading_20_", "Heading ", "Encabezado_20_", "Encabezado "}) {
            size_t l = std::string(pre).size();
            if (n.compare(0, l, pre) == 0 && n.size() > l) return std::atoi(n.c_str() + l);
        }
        return 0;
    }

    // Bits y nivel de titulo de un estilo, siguiendo la cadena de padres.
    void resolver(const std::string& nombre, int& bits, int& titulo) const {
        std::vector<const InfoEstilo*> cadena;
        std::string n = nombre;
        for (int i = 0; i < 20 && !n.empty(); i++) {   // tope por si hay ciclos
            auto it = estilos.find(n);
            if (it == estilos.end()) {
                // estilo que no esta definido (p. ej. falta styles.xml): basta con su nombre
                if (int t = nivelTitulo(n)) titulo = cadena.empty() || !titulo ? t : titulo;
                break;
            }
            cadena.push_back(&it->second);
            n = it->second.padre;
        }
        for (auto it = cadena.rbegin(); it != cadena.rend(); ++it) {   // del mas general al mas especifico
            bits = (bits | (*it)->bits) & ~(*it)->quitar;
            if ((*it)->titulo) titulo = (*it)->titulo;
        }
    }

    void nuevoParrafo(int tipo) {
        if (primero_) { primero_ = false; return; }
        doc.agregar("\n", tipo, 0);
    }

    // Texto con espacios al estilo XML de ODF: los blancos seguidos se juntan en uno.
    void texto(const std::string& t, int tipo, int bits) {
        std::string r;
        for (char c : t) {
            if (c == '\n' || c == '\r' || c == '\t') c = ' ';
            if (c == ' ' && ultimoEspacio_) continue;
            r += c;
            ultimoEspacio_ = (c == ' ');
        }
        doc.agregar(r, tipo, bits);
    }

    void contenido(const xml::Nodo& n, int tipo, int bits) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.esTexto()) { texto(h.texto, tipo, bits); continue; }
            const std::string& e = h.nombre;
            if (e == "text:s") {
                int c = std::atoi(h.attr("text:c", "1").c_str());
                if (c < 1) c = 1;
                if (c > 1000) c = 1000;
                doc.agregar(std::string(c, ' '), tipo, bits);
                ultimoEspacio_ = true;
            } else if (e == "text:tab") {
                doc.agregar("\t", tipo, bits);
                ultimoEspacio_ = false;
            } else if (e == "text:line-break") {
                doc.agregar("\n", tipo, 0);
                ultimoEspacio_ = true;
            } else if (e == "text:span") {
                int b = bits, t = 0;
                resolver(h.attr("text:style-name", ""), b, t);
                contenido(h, tipo, b);
            } else if (e == "text:note") {
                if (const xml::Nodo* c = h.hijo("text:note-citation")) doc.agregar("[" + c->textoTodo() + "]", tipo, bits);
            } else if (e == "office:annotation" || e == "office:annotation-end" || e == "draw:frame" ||
                       e == "text:bookmark" || e == "text:bookmark-start" || e == "text:bookmark-end" ||
                       e == "text:soft-page-break" || e == "text:tracked-changes") {
                // se ignora
            } else {
                contenido(h, tipo, bits);   // text:a, text:date, text:sequence... se queda su texto
            }
        }
    }

    void parrafo(const xml::Nodo& p, int tipoForzado, bool lista) {
        int bits = 0, titulo = 0;
        resolver(p.attr("text:style-name", ""), bits, titulo);
        if (p.nombre == "text:h") {
            int nivel = std::atoi(p.attr("text:outline-level", "1").c_str());
            titulo = nivel < 1 ? 1 : nivel;
        }
        int tipo = tipoForzado >= 0 ? tipoForzado : (titulo > 3 ? 3 : titulo);
        if (tipo != estilo::NORMAL) bits &= ~estilo::NEGRITA;   // los titulos ya son negrita por si mismos
        nuevoParrafo(tipo);
        ultimoEspacio_ = true;   // los blancos al principio del parrafo no cuentan
        if (lista) doc.agregar(estilo::VINETA, tipo, 0);
        contenido(p, tipo, bits);
    }

    void bloques(const xml::Nodo& n, bool enLista) {
        for (const xml::Nodo& h : n.hijos) {
            const std::string& e = h.nombre;
            if (e == "text:p" || e == "text:h") parrafo(h, enLista ? estilo::NORMAL : -1, enLista);
            else if (e == "text:list") {
                for (const xml::Nodo& item : h.hijos)
                    if (item.nombre == "text:list-item" || item.nombre == "text:list-header") bloques(item, true);
            } else if (e == "table:table") tabla(h);
            else if (e == "text:section" || e == "text:index-body" || e == "text:table-of-content" ||
                     e == "text:alphabetical-index" || e == "text:illustration-index")
                bloques(h, enLista);
            // text:sequence-decls, office:forms, text:index-title-template... se ignoran
        }
    }

    // Una tabla se convierte en lineas con las celdas separadas por tabuladores.
    void tabla(const xml::Nodo& t) {
        std::vector<const xml::Nodo*> filas;
        for (const xml::Nodo& h : t.hijos) {
            if (h.nombre == "table:table-row") filas.push_back(&h);
            else if (h.nombre == "table:table-header-rows" || h.nombre == "table:table-rows")
                for (const xml::Nodo& f : h.hijos) if (f.nombre == "table:table-row") filas.push_back(&f);
        }
        for (const xml::Nodo* f : filas) {
            nuevoParrafo(estilo::NORMAL);
            bool primeraCelda = true;
            for (const xml::Nodo& c : f->hijos) {
                if (c.nombre != "table:table-cell" && c.nombre != "table:covered-table-cell") continue;
                if (!primeraCelda) doc.agregar("\t", estilo::NORMAL, 0);
                primeraCelda = false;
                bool primerParrafo = true;
                for (const xml::Nodo& p : c.hijos) {
                    if (p.nombre != "text:p" && p.nombre != "text:h") continue;
                    if (!primerParrafo) doc.agregar(" ", estilo::NORMAL, 0);
                    primerParrafo = false;
                    ultimoEspacio_ = true;
                    int bits = 0, titulo = 0;
                    resolver(p.attr("text:style-name", ""), bits, titulo);
                    contenido(p, estilo::NORMAL, bits);
                }
            }
        }
    }

private:
    bool primero_ = true;
    bool ultimoEspacio_ = true;
};

}  // namespace

bool abrirOdt(const std::string& ruta, DocTexto& doc, std::string& error) {
    zip::Lector paquete;
    xml::Nodo content, styles;
    if (!odf::abrir(ruta, odf::MIME_TEXTO, paquete, content, styles, error)) return false;
    const xml::Nodo* cuerpo = content.buscar("office:text");
    if (!cuerpo) { error = "El documento no tiene cuerpo de texto."; return false; }

    doc = DocTexto();
    LectorOdt l(doc);
    l.leerEstilos(styles.hijo("office:styles"));
    l.leerEstilos(styles.hijo("office:automatic-styles"));
    l.leerEstilos(content.hijo("office:automatic-styles"));
    l.bloques(*cuerpo, false);
    doc.normalizar();
    return true;
}

}  // namespace formatos
