// Formato ODS (OpenDocument Spreadsheet).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <set>
#include "formatos_calc.h"
#include "plataforma.h"
#include "odf.h"
#include <algorithm>
#include <utility>

namespace formatos {

namespace {

// ---- utilidades -------------------------------------------------------------------

std::string numeroCanonico(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.15g", v);
    return buf;
}

// Numero escrito como lo escribiria el usuario (con su separador decimal).
std::string numeroRegional(double v, const Regional& reg) {
    std::string s = numeroCanonico(v);
    if (reg.comaDecimal) for (char& c : s) if (c == '.') c = ',';
    return s;
}

// Serial de fecha (dias desde 30/12/1899) <-> "AAAA-MM-DD"
std::string fechaIso(double serial) {
    time_t t = static_cast<time_t>((std::floor(serial) - 25569) * 86400.0);
    tm d;
    plataforma::tiempoUtc(t, d);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", d.tm_year + 1900, d.tm_mon + 1, d.tm_mday);
    return buf;
}

double serialDeIso(const std::string& s) {
    tm d{};
    if (std::sscanf(s.c_str(), "%d-%d-%d", &d.tm_year, &d.tm_mon, &d.tm_mday) != 3) return 0;
    d.tm_year -= 1900;
    d.tm_mon -= 1;
    d.tm_hour = 12;
    return std::floor(static_cast<double>(plataforma::desdeUtc(d)) / 86400.0) + 25569;
}

double anchoPxDe(const std::string& medida) { return odf::aPuntos(medida) / 0.75; }   // 96 ppp

std::string colorOdf(long c) { return odf::color(c); }
long colorDeOdf(const std::string& s) { return odf::colorDe(s); }   // -1 == Formato::SIN_COLOR

// ---- escritura ----------------------------------------------------------------------

struct Estilos {
    std::map<std::string, std::string> celdas;   // clave del formato -> "ce1"
    std::map<int, std::string> columnas;         // ancho px -> "co1"
    std::vector<std::pair<std::string, Formato>> listaCeldas;

    static std::string claveDe(const Formato& f) {
        return std::to_string(f.tipo) + "/" + std::to_string(f.decimales) + "/" +
               std::to_string(f.alineacion) + "/" + (f.negrita ? "b" : "") + "/" + std::to_string(f.fondo) + "/" +
               std::to_string(f.colorLetra) + "/" + std::to_string(f.bordes);
    }
    std::string celda(const Formato& f) {
        if (f == Formato()) return "";
        std::string k = claveDe(f);
        auto it = celdas.find(k);
        if (it != celdas.end()) return it->second;
        std::string n = "ce" + std::to_string(celdas.size() + 1);
        celdas[k] = n;
        listaCeldas.emplace_back(n, f);
        return n;
    }
    std::string columna(int px) {
        auto it = columnas.find(px);
        if (it != columnas.end()) return it->second;
        std::string n = "co" + std::to_string(columnas.size() + 1);
        columnas[px] = n;
        return n;
    }
};

void estiloNumero(xml::Escritor& w, const std::string& nombre, const Formato& f) {
    switch (f.tipo) {
        case Formato::NUMERO:
            w.abrir("number:number-style").attr("style:name", nombre);
            w.abrir("number:number").attr("number:decimal-places", std::to_string(f.decimales))
             .attr("number:min-decimal-places", std::to_string(f.decimales))
             .attr("number:min-integer-digits", "1").attr("number:grouping", "true").cerrar();
            w.cerrar();
            break;
        case Formato::PORCENTAJE:
            w.abrir("number:percentage-style").attr("style:name", nombre);
            w.abrir("number:number").attr("number:decimal-places", std::to_string(f.decimales))
             .attr("number:min-decimal-places", std::to_string(f.decimales))
             .attr("number:min-integer-digits", "1").cerrar();
            w.abrir("number:text").texto("%").cerrar();
            w.cerrar();
            break;
        case Formato::MONEDA:
            w.abrir("number:currency-style").attr("style:name", nombre);
            w.abrir("number:currency-symbol").texto("$").cerrar();
            w.abrir("number:number").attr("number:decimal-places", std::to_string(f.decimales))
             .attr("number:min-decimal-places", std::to_string(f.decimales))
             .attr("number:min-integer-digits", "1").attr("number:grouping", "true").cerrar();
            w.cerrar();
            break;
        case Formato::FECHA:
            w.abrir("number:date-style").attr("style:name", nombre);
            w.abrir("number:day").attr("number:style", "long").cerrar();
            w.abrir("number:text").texto("/").cerrar();
            w.abrir("number:month").attr("number:style", "long").cerrar();
            w.abrir("number:text").texto("/").cerrar();
            w.abrir("number:year").attr("number:style", "long").cerrar();
            w.cerrar();
            break;
        case Formato::TEXTO:
            w.abrir("number:text-style").attr("style:name", nombre);
            w.abrir("number:text-content").cerrar();
            w.cerrar();
            break;
        default: break;
    }
}

void escribirCelda(xml::Escritor& w, Libro& libro, int h, int f, int c, const std::string& estilo, int repetir,
                   const Libro::Combinada* unida = nullptr) {
    w.abrir("table:table-cell");
    if (repetir > 1) w.attr("table:number-columns-repeated", std::to_string(repetir));
    if (!estilo.empty()) w.attr("table:style-name", estilo);
    if (unida) {
        w.attr("table:number-columns-spanned", std::to_string(unida->c2 - unida->c1 + 1));
        w.attr("table:number-rows-spanned", std::to_string(unida->f2 - unida->f1 + 1));
    }
    const std::string& crudo = libro.crudo(h, f, c);
    if (crudo.empty()) { w.cerrar(); return; }
    const Formato& fmt = libro.formato(h, f, c);
    Valor v = libro.valor(h, f, c);
    if (libro.esFormula(h, f, c)) {
        Formula fx = Formula::compilar(crudo.substr(1), libro.regional);
        if (fx.valida()) w.attr("table:formula", fx.openFormula());
        else w.attr("table:formula", "of:=" + crudo.substr(1));   // se guarda igual, LibreOffice marcara el error
    }
    std::string mostrado = libro.mostrar(h, f, c);
    switch (v.tipo) {
        case Valor::NUMERO:
            if (fmt.tipo == Formato::FECHA) {
                w.attr("office:value-type", "date").attr("office:date-value", fechaIso(v.num));
            } else if (fmt.tipo == Formato::PORCENTAJE) {
                w.attr("office:value-type", "percentage").attr("office:value", numeroCanonico(v.num));
            } else if (fmt.tipo == Formato::MONEDA) {
                w.attr("office:value-type", "currency").attr("office:currency", "USD").attr("office:value", numeroCanonico(v.num));
            } else {
                w.attr("office:value-type", "float").attr("office:value", numeroCanonico(v.num));
            }
            break;
        case Valor::LOGICO:
            w.attr("office:value-type", "boolean").attr("office:boolean-value", v.num ? "true" : "false");
            break;
        default:
            w.attr("office:value-type", "string");
            break;
    }
    w.abrir("text:p").texto(mostrado).cerrar();
    w.cerrar();
}

}  // namespace

bool guardarOds(Libro& libro, const std::string& ruta, std::string& error) {
    Estilos est;
    // Primero se recorren las hojas para juntar los estilos que hacen falta.
    struct Fila { int f; std::vector<int> cols; };
    for (int h = 0; h < libro.hojas(); h++) {
        libro.recorrer(h, [&](int, int, const std::string&, const Formato& fmt) { est.celda(fmt); });
        for (auto& kv : libro.anchosColumnas(h)) est.columna(kv.second);
    }
    est.columna(Libro::ANCHO_COLUMNA);

    xml::Escritor w;
    w.abrir("office:document-content");
    odf::espaciosDeNombres(w);
    w.abrir("office:automatic-styles");
    for (auto& kv : est.columnas) {
        w.abrir("style:style").attr("style:name", kv.second).attr("style:family", "table-column");
        w.abrir("style:table-column-properties").attr("fo:break-before", "auto")
         .attr("style:column-width", odf::cm(kv.first * 0.75)).cerrar();
        w.cerrar();
    }
    w.abrir("style:style").attr("style:name", "ro1").attr("style:family", "table-row");
    w.abrir("style:table-row-properties").attr("style:row-height", "0.452cm").attr("fo:break-before", "auto")
     .attr("style:use-optimal-row-height", "true").cerrar();
    w.cerrar();
    for (auto& par : est.listaCeldas) {
        const Formato& f = par.second;
        std::string ns = "N" + par.first.substr(2);
        if (f.tipo != Formato::GENERAL) estiloNumero(w, ns, f);
        w.abrir("style:style").attr("style:name", par.first).attr("style:family", "table-cell")
         .attr("style:parent-style-name", "Default");
        if (f.tipo != Formato::GENERAL) w.attr("style:data-style-name", ns);
        // el orden de los hijos lo fija el esquema: celda, parrafo, texto
        if (f.alineacion != Formato::AUTO || f.fondo != Formato::SIN_COLOR || f.bordes) {
            w.abrir("style:table-cell-properties");
            if (f.alineacion != Formato::AUTO) w.attr("style:text-align-source", "fix");
            if (f.fondo != Formato::SIN_COLOR) w.attr("fo:background-color", colorOdf(f.fondo));
            const char* linea = "0.06pt solid #000000";
            if (f.bordes & Formato::ARRIBA) w.attr("fo:border-top", linea);
            if (f.bordes & Formato::ABAJO) w.attr("fo:border-bottom", linea);
            if (f.bordes & Formato::IZQ) w.attr("fo:border-left", linea);
            if (f.bordes & Formato::DER) w.attr("fo:border-right", linea);
            w.cerrar();
        }
        if (f.alineacion != Formato::AUTO) {
            const char* a = f.alineacion == Formato::IZQUIERDA ? "start" : (f.alineacion == Formato::CENTRO ? "center" : "end");
            w.abrir("style:paragraph-properties").attr("fo:text-align", a).cerrar();
        }
        if (f.negrita || f.colorLetra != Formato::SIN_COLOR) {
            w.abrir("style:text-properties");
            if (f.colorLetra != Formato::SIN_COLOR) w.attr("fo:color", colorOdf(f.colorLetra));
            if (f.negrita) w.attr("fo:font-weight", "bold").attr("style:font-weight-asian", "bold").attr("style:font-weight-complex", "bold");
            w.cerrar();
        }
        w.cerrar();
    }
    w.cerrar();   // automatic-styles

    w.abrir("office:body").abrir("office:spreadsheet");
    for (int h = 0; h < libro.hojas(); h++) {
        w.abrir("table:table").attr("table:name", libro.nombreHoja(h));
        int maxF, maxC;
        libro.areaUsada(h, maxF, maxC);
        // tambien las celdas que solo tienen formato
        libro.recorrer(h, [&](int f, int c, const std::string&, const Formato&) { maxF = std::max(maxF, f); maxC = std::max(maxC, c); });
        int ultimaColAncho = -1;
        for (auto& kv : libro.anchosColumnas(h)) ultimaColAncho = std::max(ultimaColAncho, kv.first);
        int columnas = std::max(maxC, ultimaColAncho) + 1;
        // columnas: grupos de anchos iguales
        for (int c = 0; c < columnas;) {
            int ancho = libro.anchoColumna(h, c), n = 1;
            while (c + n < columnas && libro.anchoColumna(h, c + n) == ancho) n++;
            w.abrir("table:table-column").attr("table:style-name", est.columna(ancho));
            if (n > 1) w.attr("table:number-columns-repeated", std::to_string(n));
            w.attr("table:default-cell-style-name", "Default").cerrar();
            c += n;
        }
        if (columnas == 0) w.abrir("table:table-column").attr("table:style-name", est.columna(Libro::ANCHO_COLUMNA)).cerrar();

        // filas: se agrupan las celdas por fila; las combinadas van enteras (la primera
        // celda dice cuanto abarca y las demas son "cubiertas")
        std::map<int, std::set<int>> porFila;
        libro.recorrer(h, [&](int f, int c, const std::string&, const Formato&) { porFila[f].insert(c); });
        for (const Libro::Combinada& m : libro.combinadas(h))
            for (int f = m.f1; f <= m.f2; f++)
                for (int c = m.c1; c <= m.c2; c++) porFila[f].insert(c);
        int fila = 0;
        for (auto& kv : porFila) {
            if (kv.first > fila) {
                w.abrir("table:table-row").attr("table:style-name", "ro1");
                if (kv.first - fila > 1) w.attr("table:number-rows-repeated", std::to_string(kv.first - fila));
                w.abrir("table:table-cell").cerrar().cerrar();
            }
            w.abrir("table:table-row").attr("table:style-name", "ro1");
            int col = 0;
            for (int c : kv.second) {
                if (c > col) {
                    w.abrir("table:table-cell");
                    if (c - col > 1) w.attr("table:number-columns-repeated", std::to_string(c - col));
                    w.cerrar();
                }
                const Libro::Combinada* m = libro.combinadaEn(h, kv.first, c);
                std::string estilo = est.celda(libro.formato(h, kv.first, c));
                if (m && (m->f1 != kv.first || m->c1 != c)) {
                    w.abrir("table:covered-table-cell");
                    if (!estilo.empty()) w.attr("table:style-name", estilo);
                    w.cerrar();
                } else escribirCelda(w, libro, h, kv.first, c, estilo, 1, m);
                col = c + 1;
            }
            w.cerrar();
            fila = kv.first + 1;
        }
        if (porFila.empty()) w.abrir("table:table-row").attr("table:style-name", "ro1").abrir("table:table-cell").cerrar().cerrar();
        w.cerrar();   // table:table
    }
    w.cerrar().cerrar();   // spreadsheet, body

    xml::Escritor s;
    s.abrir("office:document-styles");
    odf::espaciosDeNombres(s);
    s.abrir("office:styles");
    s.abrir("style:style").attr("style:name", "Default").attr("style:family", "table-cell").cerrar();
    s.cerrar();
    s.cerrar();
    // la primera fila fija va en settings.xml, como la guarda LibreOffice
    std::vector<zip::Entrada> extras;
    bool algunaFija = false;
    for (int h = 0; h < libro.hojas(); h++) algunaFija = algunaFija || libro.filaFija(h);
    if (algunaFija) {
        xml::Escritor c;
        c.abrir("office:document-settings").attr("xmlns:office", "urn:oasis:names:tc:opendocument:xmlns:office:1.0")
         .attr("xmlns:config", "urn:oasis:names:tc:opendocument:xmlns:config:1.0").attr("office:version", "1.3");
        c.abrir("office:settings").abrir("config:config-item-set").attr("config:name", "ooo:view-settings");
        c.abrir("config:config-item-map-indexed").attr("config:name", "Views").abrir("config:config-item-map-entry");
        c.abrir("config:config-item").attr("config:name", "ViewId").attr("config:type", "string").texto("view1").cerrar();
        c.abrir("config:config-item-map-named").attr("config:name", "Tables");
        auto item = [&](const char* nombre, const char* tipo, int valor) {
            c.abrir("config:config-item").attr("config:name", nombre).attr("config:type", tipo).texto(std::to_string(valor)).cerrar();
        };
        for (int h = 0; h < libro.hojas(); h++) {
            if (!libro.filaFija(h)) continue;
            c.abrir("config:config-item-map-entry").attr("config:name", libro.nombreHoja(h));
            item("HorizontalSplitMode", "short", 0);
            item("VerticalSplitMode", "short", 2);      // filas: congeladas
            item("HorizontalSplitPosition", "int", 0);
            item("VerticalSplitPosition", "int", 1);    // debajo de la fila 1
            item("ActiveSplitRange", "short", 2);
            item("PositionLeft", "int", 0);
            item("PositionRight", "int", 0);
            item("PositionTop", "int", 0);
            item("PositionBottom", "int", 1);
            c.cerrar();
        }
        c.cerrar().cerrar().cerrar().cerrar().cerrar().cerrar();
        extras.push_back({"settings.xml", c.resultado(), true});
    }
    return odf::guardar(ruta, odf::MIME_HOJA, w.resultado(), s.resultado(), extras, error);
}

// ---- lectura -------------------------------------------------------------------------

namespace {

struct LectorOds {
    Libro& libro;
    std::map<std::string, Formato> numeros;      // estilo de numero -> tipo y decimales
    std::map<std::string, Formato> celdas;       // estilo de celda -> formato
    std::map<std::string, int> columnas;         // estilo de columna -> ancho px
    int descartadas = 0;

    explicit LectorOds(Libro& l) : libro(l) {}

    void leerEstilos(const xml::Nodo* cont) {
        if (!cont) return;
        // estilos de numero primero (las celdas los referencian por nombre)
        for (const xml::Nodo& n : cont->hijos) {
            Formato f;
            if (n.nombre == "number:number-style") f.tipo = Formato::NUMERO;
            else if (n.nombre == "number:percentage-style") f.tipo = Formato::PORCENTAJE;
            else if (n.nombre == "number:currency-style") f.tipo = Formato::MONEDA;
            else if (n.nombre == "number:date-style") f.tipo = Formato::FECHA;
            else if (n.nombre == "number:text-style") f.tipo = Formato::TEXTO;
            else continue;
            if (const xml::Nodo* num = n.hijo("number:number"))
                f.decimales = std::atoi(num->attr("number:decimal-places", "2").c_str());
            else if (f.tipo == Formato::PORCENTAJE) f.decimales = 0;
            // un estilo de numero sin decimales fijos ni separador de miles es "general"
            if (f.tipo == Formato::NUMERO) {
                const xml::Nodo* num = n.hijo("number:number");
                if (num && !num->attr("number:decimal-places") && num->attr("number:grouping", "") != "true")
                    f.tipo = Formato::GENERAL;
            }
            numeros[n.attr("style:name", "")] = f;
        }
        for (const xml::Nodo& n : cont->hijos) {
            if (n.nombre != "style:style") continue;
            std::string familia = n.attr("style:family", ""), nombre = n.attr("style:name", "");
            if (familia == "table-column") {
                if (const xml::Nodo* p = n.hijo("style:table-column-properties")) {
                    std::string w = p->attr("style:column-width", "");
                    if (!w.empty()) columnas[nombre] = static_cast<int>(anchoPxDe(w) + 0.5);
                }
            } else if (familia == "table-cell") {
                Formato f;
                auto padre = celdas.find(n.attr("style:parent-style-name", ""));
                if (padre != celdas.end()) f = padre->second;
                auto num = numeros.find(n.attr("style:data-style-name", ""));
                if (num != numeros.end()) { f.tipo = num->second.tipo; f.decimales = num->second.decimales; }
                if (const xml::Nodo* t = n.hijo("style:text-properties")) {
                    if (t->attr("fo:font-weight", "") == "bold") f.negrita = true;
                    long c = colorDeOdf(t->attr("fo:color", ""));
                    if (c != Formato::SIN_COLOR) f.colorLetra = c;
                }
                if (const xml::Nodo* t = n.hijo("style:table-cell-properties")) {
                    long c = colorDeOdf(t->attr("fo:background-color", ""));
                    if (c != Formato::SIN_COLOR) f.fondo = c;
                    // "fo:border" pone los cuatro lados; "none" o un ancho 0 no es borde
                    auto hay = [&](const char* a) {
                        std::string b = t->attr(a, "");
                        return !b.empty() && b != "none" && b.find("hidden") == std::string::npos;
                    };
                    if (hay("fo:border")) f.bordes = Formato::ARRIBA | Formato::ABAJO | Formato::IZQ | Formato::DER;
                    if (hay("fo:border-top")) f.bordes |= Formato::ARRIBA;
                    if (hay("fo:border-bottom")) f.bordes |= Formato::ABAJO;
                    if (hay("fo:border-left")) f.bordes |= Formato::IZQ;
                    if (hay("fo:border-right")) f.bordes |= Formato::DER;
                }
                if (const xml::Nodo* p = n.hijo("style:paragraph-properties")) {
                    std::string a = p->attr("fo:text-align", "");
                    if (a == "start" || a == "left") f.alineacion = Formato::IZQUIERDA;
                    else if (a == "center") f.alineacion = Formato::CENTRO;
                    else if (a == "end" || a == "right") f.alineacion = Formato::DERECHA;
                }
                celdas[nombre] = f;
            }
        }
    }

    static std::string textoCelda(const xml::Nodo& celda) {
        std::string t;
        bool primero = true;
        for (const xml::Nodo& p : celda.hijos) {
            if (p.nombre != "text:p") continue;
            if (!primero) t += '\n';
            primero = false;
            // text:s (espacios) y text:tab dentro del parrafo
            for (const xml::Nodo& h : p.hijos) {
                if (h.esTexto()) t += h.texto;
                else if (h.nombre == "text:s") t += std::string(std::max(1, std::atoi(h.attr("text:c", "1").c_str())), ' ');
                else if (h.nombre == "text:tab") t += '\t';
                else t += h.textoTodo();
            }
        }
        return t;
    }

    // Lo que hay que escribir en la celda para reproducir su contenido.
    std::string crudoDe(const xml::Nodo& celda, Formato& fmt) {
        std::string formula = celda.attr("table:formula", "");
        if (!formula.empty()) {
            Formula fx = Formula::deOpenFormula(formula);
            if (fx.valida()) return "=" + fx.texto(libro.regional);
            // formula que no entendemos: se conserva el resultado que guardo el otro programa
        }
        std::string tipo = celda.attr("office:value-type", "");
        if (tipo == "float" || tipo == "percentage" || tipo == "currency") {
            double v = std::strtod(celda.attr("office:value", "0").c_str(), nullptr);
            if (tipo == "percentage" && fmt.tipo == Formato::GENERAL) { fmt.tipo = Formato::PORCENTAJE; fmt.decimales = 0; }
            if (tipo == "currency" && fmt.tipo == Formato::GENERAL) { fmt.tipo = Formato::MONEDA; fmt.decimales = 2; }
            return numeroRegional(v, libro.regional);
        }
        if (tipo == "date") {
            if (fmt.tipo == Formato::GENERAL) fmt.tipo = Formato::FECHA;
            return numeroRegional(serialDeIso(celda.attr("office:date-value", "")), libro.regional);
        }
        if (tipo == "boolean") return celda.attr("office:boolean-value", "") == "true" ? "=VERDADERO" : "=FALSO";
        std::string t = textoCelda(celda);
        double d;
        // un texto que pareceria numero o formula se marca como texto
        if (!t.empty() && (t[0] == '=' || t[0] == '\'' || libro.esNumero(t, d))) t = "'" + t;
        return t;
    }

    void tabla(const xml::Nodo& t, int h) {
        std::vector<Libro::Combinada> unidas;
        int col = 0;
        for (const xml::Nodo& n : t.hijos) {
            if (n.nombre == "table:table-column") {
                int rep = std::max(1, std::atoi(n.attr("table:number-columns-repeated", "1").c_str()));
                auto it = columnas.find(n.attr("table:style-name", ""));
                for (int k = 0; k < rep && col < Libro::COLUMNAS; k++, col++)
                    if (it != columnas.end()) libro.ponerAnchoColumna(h, col, it->second);
                if (col >= Libro::COLUMNAS) break;
            } else if (n.nombre == "table:table-columns" || n.nombre == "table:table-header-columns") {
                // columnas agrupadas: se leen igual
                for (const xml::Nodo& cc : n.hijos) {
                    if (cc.nombre != "table:table-column") continue;
                    int rep = std::max(1, std::atoi(cc.attr("table:number-columns-repeated", "1").c_str()));
                    auto it = columnas.find(cc.attr("table:style-name", ""));
                    for (int k = 0; k < rep && col < Libro::COLUMNAS; k++, col++)
                        if (it != columnas.end()) libro.ponerAnchoColumna(h, col, it->second);
                }
            }
        }
        int fila = 0;
        std::vector<const xml::Nodo*> filas;
        for (const xml::Nodo& n : t.hijos) {
            if (n.nombre == "table:table-row") filas.push_back(&n);
            else if (n.nombre == "table:table-rows" || n.nombre == "table:table-header-rows" || n.nombre == "table:table-row-group")
                for (const xml::Nodo& r : n.hijos) if (r.nombre == "table:table-row") filas.push_back(&r);
        }
        for (const xml::Nodo* r : filas) {
            int repFilas = std::max(1, std::atoi(r->attr("table:number-rows-repeated", "1").c_str()));
            bool tieneAlgo = false;
            for (const xml::Nodo& c : r->hijos)
                if ((c.nombre == "table:table-cell" || c.nombre == "table:covered-table-cell") &&
                    (!c.hijos.empty() || c.attr("office:value-type") || c.attr("table:formula") ||
                     c.attr("table:number-columns-spanned") || c.attr("table:number-rows-spanned"))) tieneAlgo = true;
            // una fila con celdas vacias pero con formato (bordes, fondo) tambien cuenta,
            // salvo que se repita mucho: eso es formato de columnas enteras
            if (!tieneAlgo && repFilas <= 64)
                for (const xml::Nodo& c : r->hijos) {
                    auto it = celdas.find(c.attr("table:style-name", ""));
                    if (it != celdas.end() && !(it->second == Formato())) tieneAlgo = true;
                }
            if (!tieneAlgo) { fila += repFilas; continue; }   // LibreOffice repite filas vacias hasta 1 048 576
            for (int k = 0; k < repFilas; k++, fila++) {
                int c = 0;
                for (const xml::Nodo& celda : r->hijos) {
                    if (celda.nombre != "table:table-cell" && celda.nombre != "table:covered-table-cell") continue;
                    int rep = std::max(1, std::atoi(celda.attr("table:number-columns-repeated", "1").c_str()));
                    if (celda.nombre == "table:table-cell") {
                        int ancho = std::atoi(celda.attr("table:number-columns-spanned", "1").c_str());
                        int alto = std::atoi(celda.attr("table:number-rows-spanned", "1").c_str());
                        if ((ancho > 1 || alto > 1) && static_cast<long long>(std::max(ancho, 1)) * std::max(alto, 1) <= 100000)
                            for (int j = 0; j < rep; j++) unidas.push_back({fila, c + j, fila + std::max(alto, 1) - 1, c + j + std::max(ancho, 1) - 1});
                    }
                    bool vacia = celda.hijos.empty() && !celda.attr("office:value-type") && !celda.attr("table:formula");
                    Formato fmt;
                    auto it = celdas.find(celda.attr("table:style-name", ""));
                    if (it != celdas.end()) fmt = it->second;
                    if (vacia && fmt == Formato()) { c += rep; continue; }
                    if (vacia && rep > 64) { c += rep; continue; }   // formato aplicado a columnas enteras: se ignora
                    Formato fmtCelda = fmt;
                    std::string crudo = vacia ? "" : crudoDe(celda, fmtCelda);
                    for (int j = 0; j < rep; j++, c++) {
                        if (fila >= Libro::FILAS || c >= Libro::COLUMNAS) { if (!vacia) descartadas++; continue; }
                        libro.ponerFormato(h, fila, c, fmtCelda);
                        if (!crudo.empty()) libro.poner(h, fila, c, crudo);
                    }
                }
                if (fila >= Libro::FILAS) break;
            }
        }
        // al final, para no vaciar lo que todavia no se leyo
        for (const Libro::Combinada& m : unidas)
            if (m.f1 < Libro::FILAS && m.c1 < Libro::COLUMNAS && !libro.combinadaEn(h, m.f1, m.c1))
                libro.combinar(h, m.f1, m.c1, m.f2, m.c2);
    }
};

}  // namespace

bool abrirOds(const std::string& ruta, Libro& libro, std::string& error, std::string& aviso) {
    zip::Lector paquete;
    xml::Nodo content, styles;
    if (!odf::abrir(ruta, odf::MIME_HOJA, paquete, content, styles, error)) return false;
    const xml::Nodo* hoja = content.buscar("office:spreadsheet");
    if (!hoja) { error = "El archivo no tiene hojas de cálculo."; return false; }

    libro.vaciar();
    LectorOds l(libro);
    l.leerEstilos(styles.hijo("office:styles"));
    l.leerEstilos(styles.hijo("office:automatic-styles"));
    l.leerEstilos(content.hijo("office:automatic-styles"));
    bool primera = true;
    for (const xml::Nodo& t : hoja->hijos) {
        if (t.nombre != "table:table") continue;
        int h;
        if (primera) { h = 0; libro.renombrarHoja(0, t.attr("table:name", "Hoja1")); primera = false; }
        else h = libro.agregarHoja(t.attr("table:name", ""));
        l.tabla(t, h);
    }
    // filas congeladas (settings.xml): solo se entiende "la primera fila"
    std::string datos, err;
    xml::Nodo ajustes;
    if (paquete.leer("settings.xml", datos) && xml::analizar(datos, ajustes, err)) {
        std::vector<const xml::Nodo*> pila = {&ajustes};
        while (!pila.empty()) {
            const xml::Nodo* n = pila.back();
            pila.pop_back();
            if (n->nombre == "config:config-item-map-named" && n->attr("config:name", "") == "Tables") {
                for (const xml::Nodo& e : n->hijos) {
                    if (e.nombre != "config:config-item-map-entry") continue;
                    int modo = 0, pos = 0;
                    for (const xml::Nodo& it : e.hijos) {
                        if (it.nombre != "config:config-item") continue;
                        std::string nombre = it.attr("config:name", "");
                        if (nombre == "VerticalSplitMode") modo = std::atoi(it.textoTodo().c_str());
                        else if (nombre == "VerticalSplitPosition") pos = std::atoi(it.textoTodo().c_str());
                    }
                    int h = libro.buscarHoja(e.attr("config:name", ""));
                    if (h >= 0 && modo == 2 && pos == 1) libro.ponerFilaFija(h, true);
                }
                continue;
            }
            for (const xml::Nodo& h : n->hijos) pila.push_back(&h);
        }
    }
    if (l.descartadas) aviso = std::to_string(l.descartadas) + " celdas con datos no caben en la hoja (" +
                               std::to_string(Libro::FILAS) + " filas x " + std::to_string(Libro::COLUMNAS) +
                               " columnas) y se perderán si guardas.";
    return true;
}

}  // namespace formatos
