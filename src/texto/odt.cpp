// Formato ODT (OpenDocument Text): el subconjunto que maneja el editor.
//   Parrafos (text:p), titulos 1-3 (text:h), listas con viñeta y numeradas
//   (text:list), negrita / cursiva / subrayado (text:span con estilos
//   automaticos), la alineacion, el interlineado y la sangria de cada parrafo
//   (estilos automaticos "Pal*" con fo:text-align, fo:line-height, fo:margin-left
//   y fo:text-indent), tablas simples (table:table, una fila por parrafo, ver
//   estilo::CELDA) y el numero de pagina al pie (text:page-number en styles.xml).
// Al abrir se toleran muchas mas cosas (tablas, secciones, enlaces, notas...):
// se conserva su texto aunque se pierda el formato que no entendemos.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include "formatos_texto.h"
#include "odf.h"

namespace formatos {

namespace {

const char* NOMBRE_TITULO[] = {"", "Heading_20_1", "Heading_20_2", "Heading_20_3"};
const char* ALINEACION_ODF[] = {"start", "center", "end", "justify"};

// Estilo de parrafo de un parrafo: el de su tipo, o uno automatico con su formato
// (alineacion, interlineado, sangria).
int clavePalineado(const DocTexto::Parrafo& p) {
    int padre = p.tipo != estilo::NORMAL && !p.lista ? p.tipo : 0;
    return padre * estilo::CANT_FORMATOS + p.formato;
}

std::string cm(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2fcm", v);
    return b;
}
std::string nombrePalineado(int clave) { return "Pal" + std::to_string(clave); }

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

std::string stylesXml(bool numerosPagina) {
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
    w.abrir("style:style").attr("style:name", "Footer").attr("style:family", "paragraph")
     .attr("style:parent-style-name", "Standard").attr("style:class", "extra");
    w.abrir("style:paragraph-properties").attr("fo:text-align", "center").cerrar();
    w.abrir("style:text-properties").attr("fo:font-size", "9pt").cerrar();
    w.cerrar();
    w.cerrar();   // office:styles
    w.abrir("office:automatic-styles");
    w.abrir("style:page-layout").attr("style:name", "pm1");
    w.abrir("style:page-layout-properties").attr("fo:page-width", "21.59cm").attr("fo:page-height", "27.94cm")
     .attr("fo:margin-top", "2cm").attr("fo:margin-bottom", "2cm").attr("fo:margin-left", "2.5cm")
     .attr("fo:margin-right", "2.5cm").cerrar();
    w.cerrar();
    w.cerrar();
    w.abrir("office:master-styles");
    w.abrir("style:master-page").attr("style:name", "Standard").attr("style:page-layout-name", "pm1");
    if (numerosPagina) {
        w.abrir("style:footer").abrir("text:p").attr("text:style-name", "Footer");
        w.abrir("text:page-number").attr("text:select-page", "current").texto("1").cerrar();
        w.cerrar().cerrar();
    }
    w.cerrar();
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
    std::vector<DocTexto::Parrafo> parrafos = doc.parrafos();
    std::set<int> alineados;
    for (const DocTexto::Parrafo& p : parrafos) if (p.formato) alineados.insert(clavePalineado(p));
    for (int c : alineados) {
        int padre = c / estilo::CANT_FORMATOS, f = c % estilo::CANT_FORMATOS;
        int alin = estilo::alineacionDe(f), inter = estilo::interlineadoDe(f), sangria = estilo::sangriaDe(f);
        w.abrir("style:style").attr("style:name", nombrePalineado(c)).attr("style:family", "paragraph")
         .attr("style:parent-style-name", padre ? NOMBRE_TITULO[padre] : "Standard");
        w.abrir("style:paragraph-properties");
        if (alin) {
            w.attr("fo:text-align", ALINEACION_ODF[alin]);
            if (alin == estilo::JUSTIFICADO) w.attr("style:justify-single-word", "false");
        }
        if (inter) w.attr("fo:line-height", inter == estilo::DOBLE ? "200%" : "150%");
        if (int n = estilo::sangriaEnNiveles(sangria)) w.attr("fo:margin-left", cm(n * estilo::CM_SANGRIA));
        if (sangria == estilo::PRIMERA_LINEA) w.attr("fo:text-indent", cm(estilo::CM_SANGRIA));
        w.cerrar().cerrar();
    }
    w.abrir("text:list-style").attr("style:name", "L2");   // numerada: 1. 2. 3.
    w.abrir("text:list-level-style-number").attr("text:level", "1").attr("style:num-suffix", ".")
     .attr("style:num-format", "1");
    w.abrir("style:list-level-properties").attr("text:list-level-position-and-space-mode", "label-alignment");
    w.abrir("style:list-level-label-alignment").attr("text:label-followed-by", "listtab")
     .attr("text:list-tab-stop-position", "0.635cm").attr("text:text-indent", "-0.635cm")
     .attr("fo:margin-left", "0.635cm").cerrar();
    w.cerrar().cerrar().cerrar();
    // tablas: a lo ancho de la pagina (21,59 - 2 x 2,5 cm), celdas con borde fino
    w.abrir("style:style").attr("style:name", "Tabla").attr("style:family", "table");
    w.abrir("style:table-properties").attr("style:width", "16.59cm").attr("table:align", "margins").cerrar();
    w.cerrar();
    w.abrir("style:style").attr("style:name", "Celda").attr("style:family", "table-cell");
    w.abrir("style:table-cell-properties").attr("fo:padding", "0.1cm").attr("fo:border", "0.5pt solid #000000").cerrar();
    w.cerrar();
    w.cerrar();   // automatic-styles

    // texto de [ini, fin) con sus negritas, cursivas y subrayados
    auto tramos = [&](size_t ini, size_t fin) {
        bool anteriorEspacio = true;   // los espacios al principio del parrafo se codifican todos
        for (const DocTexto::Tramo& t : doc.tramos(ini, fin)) {
            std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
            if (t.bits) {
                w.abrir("text:span").attr("text:style-name", "T" + std::to_string(t.bits));
                escribirTexto(w, s, anteriorEspacio);
                w.cerrar();
            } else {
                escribirTexto(w, s, anteriorEspacio);
            }
        }
    };

    w.abrir("office:body").abrir("office:text");
    int enLista = 0;      // 0 fuera de lista, 1 viñetas, 2 numerada
    int esperado = 0;     // numero que LibreOffice le daria al proximo elemento
    bool enTabla = false;
    int columnas = 0, tablas = 0;
    for (size_t k = 0; k < parrafos.size(); k++) {
        const DocTexto::Parrafo& p = parrafos[k];
        if (enTabla && !p.fila) { w.cerrar(); enTabla = false; }
        size_t ini = p.inicio;
        int tipoLista = p.lista ? (p.numero ? 2 : 1) : 0;
        if (enLista && enLista != tipoLista) { w.cerrar(); enLista = 0; }
        if (p.fila) {
            if (!enTabla) {
                // las columnas de la tabla: las de su fila mas ancha (las demas se completan)
                columnas = 0;
                for (size_t j = k; j < parrafos.size() && parrafos[j].fila; j++)
                    columnas = std::max(columnas, estilo::cantidadCeldas(doc.texto, parrafos[j].inicio, parrafos[j].fin));
                w.abrir("table:table").attr("table:name", "Tabla" + std::to_string(++tablas))
                 .attr("table:style-name", "Tabla");
                w.abrir("table:table-column").attr("table:number-columns-repeated", std::to_string(columnas)).cerrar();
                enTabla = true;
            }
            std::string estiloCelda = p.formato ? nombrePalineado(clavePalineado(p)) : "Standard";
            w.abrir("table:table-row");
            int c = 0;
            for (size_t a = p.inicio;; c++) {
                size_t b = std::min(doc.texto.find(estilo::CELDA, a), p.fin);
                w.abrir("table:table-cell").attr("table:style-name", "Celda").attr("office:value-type", "string");
                w.abrir("text:p").attr("text:style-name", estiloCelda);
                tramos(a, b);
                w.cerrar().cerrar();
                if (b >= p.fin) { c++; break; }
                a = b + 1;
            }
            for (; c < columnas; c++) {
                w.abrir("table:table-cell").attr("table:style-name", "Celda").attr("office:value-type", "string");
                w.abrir("text:p").attr("text:style-name", "Standard").cerrar();
                w.cerrar();
            }
            w.cerrar();   // table:table-row
            continue;
        }
        if (tipoLista) {
            ini += p.prefijo;
            if (!enLista) {
                w.abrir("text:list").attr("text:style-name", tipoLista == 2 ? "L2" : "L1");
                enLista = tipoLista;
                esperado = 1;
            }
            w.abrir("text:list-item");
            // si el numero no es el que sigue (la lista empieza en 5...), se dice
            if (tipoLista == 2 && p.numero != esperado) w.attr("text:start-value", std::to_string(p.numero));
            esperado = p.numero + 1;
        }
        std::string estiloP = p.formato ? nombrePalineado(clavePalineado(p))
                              : (p.tipo != estilo::NORMAL && !p.lista ? NOMBRE_TITULO[p.tipo] : "Standard");
        if (p.tipo != estilo::NORMAL && !p.lista) {
            w.abrir("text:h").attr("text:style-name", estiloP).attr("text:outline-level", std::to_string(p.tipo));
        } else {
            w.abrir("text:p").attr("text:style-name", estiloP);
        }
        tramos(ini, p.fin);
        w.cerrar();                  // text:p / text:h
        if (p.lista) w.cerrar();     // text:list-item
    }
    if (enLista) w.cerrar();
    if (enTabla) w.cerrar();
    w.cerrar().cerrar();   // office:text, office:body
    return odf::guardar(ruta, odf::MIME_TEXTO, w.resultado(), stylesXml(doc.numerosPagina), {}, error);
}

// ---- Lectura -------------------------------------------------------------------

namespace {

struct InfoEstilo { int bits = 0; int quitar = 0; int titulo = 0; estilo::FormatoLeido formato; std::string padre; };

int alineacionOdf(const std::string& v) {
    if (v == "center") return estilo::CENTRO;
    if (v == "end" || v == "right") return estilo::DERECHA;
    if (v == "justify") return estilo::JUSTIFICADO;
    if (v == "start" || v == "left") return estilo::IZQUIERDA;
    return -1;
}

class LectorOdt {
public:
    DocTexto& doc;
    std::map<std::string, InfoEstilo> estilos;
    std::string error;

    std::map<std::string, bool> listasNumeradas;   // text:list-style -> numerada

    explicit LectorOdt(DocTexto& d) : doc(d) {}

    void leerEstilos(const xml::Nodo* contenedor) {
        if (!contenedor) return;
        for (const xml::Nodo& s : contenedor->hijos) {
            if (s.nombre == "text:list-style") {
                // se mira el primer nivel: numero (1, a, I...) o viñeta / imagen
                bool numerada = false;
                for (const xml::Nodo& nivel : s.hijos)
                    if (nivel.nombre.compare(0, 16, "text:list-level-") == 0) {
                        numerada = nivel.nombre == "text:list-level-style-number" &&
                                   !nivel.attr("style:num-format", "1").empty();
                        break;
                    }
                listasNumeradas[s.attr("style:name", "")] = numerada;
                continue;
            }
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
            if (const xml::Nodo* pp = s.hijo("style:paragraph-properties")) {
                e.formato.alineacion = alineacionOdf(pp->attr("fo:text-align", ""));
                std::string lh = pp->attr("fo:line-height", "");
                if (!lh.empty() && lh.back() == '%') e.formato.interlineado = std::atoi(lh.c_str()) / 100.0;
                else if (lh == "normal") e.formato.interlineado = 1;
                e.formato.margen = estilo::cmDeLargo(pp->attr("fo:margin-left", pp->attr("fo:margin-start", "")));
                e.formato.primera = estilo::cmDeLargo(pp->attr("fo:text-indent", ""));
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
    void resolver(const std::string& nombre, int& bits, int& titulo, estilo::FormatoLeido* formato = nullptr) const {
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
            if (formato) formato->heredar((*it)->formato);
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
                doc.agregar(enCelda_ ? " " : "\n", tipo, 0);   // en una celda no puede haber saltos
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

    // Lista en la que se esta: numerada o no, y el numero del elemento actual (0
    // si su primer parrafo ya lo uso: los demas parrafos del elemento no llevan numero).
    struct Lista { bool numerada; std::string estilo; int numero; };

    void parrafo(const xml::Nodo& p, int tipoForzado, Lista* lista) {
        int bits = 0, titulo = 0;
        estilo::FormatoLeido formato;
        resolver(p.attr("text:style-name", ""), bits, titulo, &formato);
        if (p.nombre == "text:h") {
            int nivel = std::atoi(p.attr("text:outline-level", "1").c_str());
            titulo = nivel < 1 ? 1 : nivel;
        }
        int tipo = tipoForzado >= 0 ? tipoForzado : (titulo > 3 ? 3 : titulo);
        if (tipo != estilo::NORMAL) bits &= ~estilo::NEGRITA;   // los titulos ya son negrita por si mismos
        nuevoParrafo(tipo);
        doc.formatoFinal = formato.formato(lista != nullptr);   // el del parrafo que empieza (el salto de antes ya tiene el suyo)
        ultimoEspacio_ = true;   // los blancos al principio del parrafo no cuentan
        if (lista && !lista->numerada) doc.agregar(estilo::VINETA, tipo, 0);
        else if (lista && lista->numero > 0) {
            doc.agregar(estilo::prefijoNumero(lista->numero), tipo, 0);
            lista->numero = 0;
        }
        contenido(p, tipo, bits);
    }

    void bloques(const xml::Nodo& n, Lista* lista) {
        for (const xml::Nodo& h : n.hijos) {
            const std::string& e = h.nombre;
            if (e == "text:p" || e == "text:h") parrafo(h, lista ? estilo::NORMAL : -1, lista);
            else if (e == "text:list") {
                // una lista anidada sin estilo propio usa el de la de afuera
                std::string est = h.attr("text:style-name", lista ? lista->estilo : "");
                auto it = listasNumeradas.find(est);
                bool numerada = it != listasNumeradas.end() && it->second;
                bool sigue = h.attr("text:continue-numbering", "") == "true" || !h.attr("text:continue-list", "").empty();
                int contador = sigue ? ultimoNumero_ : 0;
                for (const xml::Nodo& item : h.hijos) {
                    if (item.nombre != "text:list-item" && item.nombre != "text:list-header") continue;
                    std::string inicio = item.attr("text:start-value", "");
                    if (!inicio.empty()) contador = std::atoi(inicio.c_str()) - 1;
                    if (contador < 0) contador = 0;
                    Lista l{numerada, est, 0};
                    if (numerada && item.nombre == "text:list-item") l.numero = ++contador;
                    bloques(item, &l);
                }
                if (numerada) ultimoNumero_ = contador;
            } else if (e == "table:table") tabla(h);
            else if (e == "text:section" || e == "text:index-body" || e == "text:table-of-content" ||
                     e == "text:alphabetical-index" || e == "text:illustration-index")
                bloques(h, lista);
            // text:sequence-decls, office:forms, text:index-title-template... se ignoran
        }
    }

    // Parrafos de una celda, tambien los de listas o tablas dentro de ella (se aplanan).
    static void parrafosDe(const xml::Nodo& n, std::vector<const xml::Nodo*>& v) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "text:p" || h.nombre == "text:h") v.push_back(&h);
            else if (h.nombre == "text:list" || h.nombre == "text:list-item" || h.nombre == "text:list-header" ||
                     h.nombre == "text:section" || h.nombre == "table:table" || h.nombre == "table:table-row" ||
                     h.nombre == "table:table-rows" || h.nombre == "table:table-header-rows" ||
                     h.nombre == "table:table-cell")
                parrafosDe(h, v);
        }
    }

    // Cada fila es un parrafo con las celdas separadas (ver estilo::CELDA). La
    // alineacion de la fila es la del primer parrafo de la primera celda.
    void tabla(const xml::Nodo& t) {
        const int MAX_CELDAS = 64;   // las celdas vacias repetidas (de una hoja de calculo) no explotan
        std::vector<const xml::Nodo*> filas;
        for (const xml::Nodo& h : t.hijos) {
            if (h.nombre == "table:table-row") filas.push_back(&h);
            else if (h.nombre == "table:table-header-rows" || h.nombre == "table:table-rows")
                for (const xml::Nodo& f : h.hijos) if (f.nombre == "table:table-row") filas.push_back(&f);
        }
        for (const xml::Nodo* f : filas) {
            nuevoParrafo(estilo::NORMAL);
            doc.formatoFinal = 0;
            int celdas = 0;
            for (const xml::Nodo& c : f->hijos) {
                if (c.nombre != "table:table-cell" && c.nombre != "table:covered-table-cell") continue;
                int repetir = std::atoi(c.attr("table:number-columns-repeated", "1").c_str());
                for (int r = 0; r < std::max(1, repetir) && celdas < MAX_CELDAS; r++) {
                    if (celdas++) doc.agregarCelda();
                    std::vector<const xml::Nodo*> ps;
                    parrafosDe(c, ps);
                    enCelda_ = true;
                    bool primerParrafo = true;
                    for (const xml::Nodo* p : ps) {
                        if (!primerParrafo) doc.agregar(" ", estilo::NORMAL, 0);
                        ultimoEspacio_ = true;
                        int bits = 0, titulo = 0;
                        estilo::FormatoLeido formato;
                        resolver(p->attr("text:style-name", ""), bits, titulo, &formato);
                        if (celdas == 1 && primerParrafo && formato.alineacion > 0) doc.formatoFinal = formato.alineacion;
                        primerParrafo = false;
                        contenido(*p, estilo::NORMAL, bits);
                    }
                    enCelda_ = false;
                }
            }
        }
    }

private:
    bool primero_ = true;
    bool enCelda_ = false;
    bool ultimoEspacio_ = true;
    int ultimoNumero_ = 0;   // para las listas que siguen la numeracion de la anterior
};

// ¿La pagina "Standard" (o la primera) tiene el numero de pagina en el pie o arriba?
bool tieneNumeroPagina(const xml::Nodo& styles) {
    const xml::Nodo* maestras = styles.hijo("office:master-styles");
    if (!maestras) return false;
    for (const xml::Nodo& m : maestras->hijos) {
        if (m.nombre != "style:master-page") continue;
        for (const char* parte : {"style:footer", "style:header"})
            if (const xml::Nodo* f = m.hijo(parte))
                if (f->buscar("text:page-number")) return true;
        return false;   // solo la primera pagina maestra
    }
    return false;
}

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
    l.bloques(*cuerpo, nullptr);
    doc.numerosPagina = tieneNumeroPagina(styles);
    doc.normalizar();
    return true;
}

}  // namespace formatos
