// Importar libros de Excel (.xlsx, Office Open XML). Solo lectura.
//
// Se lee: hojas y sus nombres, textos compartidos, numeros, booleanos, formulas
// (incluidas las compartidas), formatos de numero (fecha, %, moneda, decimales),
// negrita y anchos de columna. Lo que no entendemos se reemplaza por el valor
// que Excel dejo calculado.
#include <cmath>
#include <cstdlib>
#include <map>
#include <utility>
#include "formatos_calc.h"
#include "xml.h"
#include "zip.h"
#include <algorithm>

namespace formatos {

namespace {

std::string rutaRelativa(const std::string& base, const std::string& destino) {
    if (!destino.empty() && destino[0] == '/') return destino.substr(1);   // absoluta dentro del paquete
    std::string dir = base.substr(0, base.rfind('/') + 1);
    std::string r = dir + destino;
    // resolver "../"
    size_t p;
    while ((p = r.find("/../")) != std::string::npos) {
        size_t antes = r.rfind('/', p - 1);
        r.erase(antes == std::string::npos ? 0 : antes + 1, p + 4 - (antes == std::string::npos ? 0 : antes + 1));
    }
    return r;
}

// Texto de un <si> o un <is>: <t> directo, o varios <r><t> con formato.
std::string textoRico(const xml::Nodo& n) {
    std::string t;
    for (const xml::Nodo& h : n.hijos) {
        if (h.nombre == "t") t += h.textoTodo();
        else if (h.nombre == "r") { if (const xml::Nodo* tt = h.hijo("t")) t += tt->textoTodo(); }
    }
    return t;
}

// Formato a partir del codigo de formato de numero de Excel.
Formato formatoDeCodigo(int id, const std::string& codigo) {
    Formato f;
    // formatos internos de Excel
    if (id >= 14 && id <= 22) { f.tipo = Formato::FECHA; return f; }
    if (id == 9 || id == 10) { f.tipo = Formato::PORCENTAJE; f.decimales = id == 9 ? 0 : 2; return f; }
    if (id >= 5 && id <= 8) { f.tipo = Formato::MONEDA; f.decimales = id >= 7 ? 2 : 0; return f; }
    if (id == 1 || id == 3) { f.tipo = Formato::NUMERO; f.decimales = 0; return f; }
    if (id == 2 || id == 4) { f.tipo = Formato::NUMERO; f.decimales = 2; return f; }
    if (id == 49) { f.tipo = Formato::TEXTO; return f; }
    if (codigo.empty() || codigo == "General") return f;
    // codigo propio: se mira fuera de comillas y corchetes
    std::string limpio;
    bool comillas = false;
    int corchete = 0;
    for (char c : codigo) {
        if (c == '"') { comillas = !comillas; continue; }
        if (comillas) { if (c == '$') limpio += '$'; continue; }   // "$"#,##0.00
        if (c == '[') { corchete++; continue; }
        if (c == ']') { corchete--; continue; }
        if (corchete) { if (c == '$') limpio += '$'; continue; }   // [$€-...] o [$$-409]
        if (c == '\\') continue;
        limpio += c;
    }
    std::string seccion = limpio.substr(0, limpio.find(';'));
    auto tiene = [&](const char* cs) { return seccion.find_first_of(cs) != std::string::npos; };
    size_t punto = seccion.find('.');
    int dec = 0;
    if (punto != std::string::npos) while (punto + 1 + dec < seccion.size() && (seccion[punto + 1 + dec] == '0' || seccion[punto + 1 + dec] == '#')) dec++;
    if (seccion == "@") f.tipo = Formato::TEXTO;
    else if (tiene("%")) { f.tipo = Formato::PORCENTAJE; f.decimales = dec; }
    else if (tiene("$")) { f.tipo = Formato::MONEDA; f.decimales = dec; }
    else if (tiene("dmyDMY") && !tiene("0#")) f.tipo = Formato::FECHA;
    else if (tiene("0#")) { f.tipo = Formato::NUMERO; f.decimales = dec; }
    return f;
}

struct LectorXlsx {
    zip::Lector& z;
    Libro& libro;
    std::vector<std::string> textos;
    std::vector<Formato> estilos;    // por indice de cellXfs
    int descartadas = 0, formulasPerdidas = 0;

    LectorXlsx(zip::Lector& zz, Libro& l) : z(zz), libro(l) {}

    void leerTextos() {
        std::string datos, err;
        xml::Nodo raiz;
        if (!z.leer("xl/sharedStrings.xml", datos) || !xml::analizar(datos, raiz, err)) return;
        for (const xml::Nodo& si : raiz.hijos) if (si.nombre == "si") textos.push_back(textoRico(si));
    }

    void leerEstilos() {
        std::string datos, err;
        xml::Nodo raiz;
        if (!z.leer("xl/styles.xml", datos) || !xml::analizar(datos, raiz, err)) return;
        std::map<int, std::string> codigos;
        if (const xml::Nodo* nf = raiz.hijo("numFmts"))
            for (const xml::Nodo& n : nf->hijos)
                if (n.nombre == "numFmt") codigos[std::atoi(n.attr("numFmtId", "0").c_str())] = n.attr("formatCode", "");
        // "FFRRGGBB" (ARGB) -> 0xRRGGBB. Los colores del tema (theme="4") no se
        // resuelven sin leer el tema: quedan sin color.
        auto color = [](const xml::Nodo* c) -> long {
            if (!c) return Formato::SIN_COLOR;
            std::string rgb = c->attr("rgb", "");
            if (rgb.size() == 8) rgb = rgb.substr(2);
            if (rgb.size() != 6) return Formato::SIN_COLOR;
            char* fin = nullptr;
            long v = std::strtol(rgb.c_str(), &fin, 16);
            return (fin && *fin == 0) ? v : Formato::SIN_COLOR;
        };
        std::vector<bool> negritas;
        std::vector<long> coloresLetra;
        if (const xml::Nodo* fs = raiz.hijo("fonts"))
            for (const xml::Nodo& f : fs->hijos)
                if (f.nombre == "font") {
                    const xml::Nodo* b = f.hijo("b");
                    negritas.push_back(b && b->attr("val", "1") != "0" && b->attr("val", "1") != "false");
                    long c = color(f.hijo("color"));
                    coloresLetra.push_back(c == 0 ? Formato::SIN_COLOR : c);   // negro explicito = el de siempre
                }
        std::vector<long> fondos;
        if (const xml::Nodo* fs = raiz.hijo("fills"))
            for (const xml::Nodo& f : fs->hijos)
                if (f.nombre == "fill") {
                    const xml::Nodo* p = f.hijo("patternFill");
                    bool solido = p && p->attr("patternType", "") == "solid";
                    fondos.push_back(solido ? color(p->hijo("fgColor")) : Formato::SIN_COLOR);
                }
        std::vector<int> bordes;
        if (const xml::Nodo* bs = raiz.hijo("borders"))
            for (const xml::Nodo& b : bs->hijos)
                if (b.nombre == "border") {
                    int m = 0;
                    auto lado = [&](const char* n, int bit) {
                        const xml::Nodo* x = b.hijo(n);
                        if (x && !x->attr("style", "").empty() && x->attr("style", "") != "none") m |= bit;
                    };
                    lado("top", Formato::ARRIBA);
                    lado("bottom", Formato::ABAJO);
                    lado("left", Formato::IZQ);
                    lado("right", Formato::DER);
                    bordes.push_back(m);
                }
        if (const xml::Nodo* xfs = raiz.hijo("cellXfs"))
            for (const xml::Nodo& xf : xfs->hijos) {
                if (xf.nombre != "xf") continue;
                int id = std::atoi(xf.attr("numFmtId", "0").c_str());
                Formato f = formatoDeCodigo(id, codigos.count(id) ? codigos[id] : "");
                size_t fuente = static_cast<size_t>(std::atoi(xf.attr("fontId", "0").c_str()));
                if (fuente < negritas.size()) { f.negrita = negritas[fuente]; f.colorLetra = coloresLetra[fuente]; }
                size_t relleno = static_cast<size_t>(std::atoi(xf.attr("fillId", "0").c_str()));
                if (relleno < fondos.size()) f.fondo = fondos[relleno];
                size_t borde = static_cast<size_t>(std::atoi(xf.attr("borderId", "0").c_str()));
                if (borde < bordes.size()) f.bordes = bordes[borde];
                if (const xml::Nodo* al = xf.hijo("alignment")) {
                    std::string h = al->attr("horizontal", "");
                    if (h == "left") f.alineacion = Formato::IZQUIERDA;
                    else if (h == "center") f.alineacion = Formato::CENTRO;
                    else if (h == "right") f.alineacion = Formato::DERECHA;
                }
                estilos.push_back(f);
            }
    }

    std::string numero(const std::string& v) {
        std::string s = v;
        if (libro.regional.comaDecimal) for (char& c : s) if (c == '.') c = ',';
        return s;
    }

    // Excel escribe las formulas en ingles con coma: se traducen a nuestra sintaxis local.
    bool formula(const std::string& f, std::string& crudo, int df = 0, int dc = 0) {
        Regional excel;   // punto decimal y coma como separador
        std::string t = f;
        if (t.compare(0, 6, "_xlfn.") == 0) t = t.substr(6);
        Formula fx = Formula::compilar(t, excel);
        // funciones que no conocemos: mejor el valor que Excel calculo
        if (!fx.valida() || !fx.todoConocido()) return false;
        crudo = "=" + (df || dc ? fx.desplazada(df, dc, libro.regional) : fx.texto(libro.regional));
        return true;
    }

    void hoja(const std::string& ruta, int h) {
        std::string datos, err;
        xml::Nodo raiz;
        if (!z.leer(ruta, datos) || !xml::analizar(datos, raiz, err)) return;
        if (const xml::Nodo* cols = raiz.hijo("cols"))
            for (const xml::Nodo& c : cols->hijos) {
                if (c.nombre != "col" || !c.attr("width")) continue;
                int a = std::atoi(c.attr("min", "1").c_str()) - 1, b = std::atoi(c.attr("max", "1").c_str()) - 1;
                double ancho = std::strtod(c.attr("width", "0").c_str(), nullptr);
                if (b - a > 100) continue;   // "todas las columnas": se deja el ancho por defecto
                for (int k = std::max(0, a); k <= b && k < Libro::COLUMNAS; k++)
                    libro.ponerAnchoColumna(h, k, static_cast<int>(ancho * 7 + 5));
            }
        // <sheetViews><sheetView><pane ySplit="1" state="frozen"/>: la primera fila fija
        if (const xml::Nodo* sv = raiz.hijo("sheetViews"))
            for (const xml::Nodo& v : sv->hijos)
                if (const xml::Nodo* pane = v.nombre == "sheetView" ? v.hijo("pane") : nullptr) {
                    std::string estado = pane->attr("state", "split");
                    if ((estado == "frozen" || estado == "frozenSplit") && std::atof(pane->attr("ySplit", "0").c_str()) == 1.0)
                        libro.ponerFilaFija(h, true);
                }
        const xml::Nodo* sd = raiz.hijo("sheetData");
        if (!sd) return;
        struct Compartida { int f, c; std::string texto; };
        std::map<std::string, Compartida> compartidas;
        for (const xml::Nodo& fila : sd->hijos) {
            if (fila.nombre != "row") continue;
            for (const xml::Nodo& c : fila.hijos) {
                if (c.nombre != "c") continue;
                int f, col;
                if (!Formula::leerCelda(c.attr("r", ""), f, col)) {
                    if (c.hijo("v") || c.hijo("f") || c.hijo("is")) descartadas++;
                    continue;
                }
                std::string tipo = c.attr("t", "n");
                const xml::Nodo* v = c.hijo("v");
                std::string valor = v ? v->textoTodo() : "";
                size_t s = static_cast<size_t>(std::atoi(c.attr("s", "0").c_str()));
                Formato fmt = s < estilos.size() ? estilos[s] : Formato();
                if (fmt != Formato()) libro.ponerFormato(h, f, col, fmt);

                std::string crudo;
                bool listo = false;
                if (const xml::Nodo* fx = c.hijo("f")) {
                    std::string texto = fx->textoTodo();
                    if (fx->attr("t", "") == "shared") {
                        std::string si = fx->attr("si", "");
                        if (!texto.empty()) compartidas[si] = {f, col, texto};
                        else if (compartidas.count(si)) {
                            const Compartida& base = compartidas[si];
                            listo = formula(base.texto, crudo, f - base.f, col - base.c);
                        }
                    }
                    if (!listo && !texto.empty()) listo = formula(texto, crudo);
                    if (!listo) formulasPerdidas++;
                }
                if (!listo) {
                    if (tipo == "s") {
                        size_t i = static_cast<size_t>(std::atoi(valor.c_str()));
                        crudo = i < textos.size() ? textos[i] : "";
                    } else if (tipo == "inlineStr") {
                        if (const xml::Nodo* is = c.hijo("is")) crudo = textoRico(*is);
                    } else if (tipo == "str" || tipo == "e") crudo = valor;
                    else if (tipo == "b") crudo = valor == "1" ? "=VERDADERO" : "=FALSO";
                    else crudo = numero(valor);
                    // un texto que pareceria numero o formula se marca como texto
                    double d;
                    if ((tipo == "s" || tipo == "inlineStr" || tipo == "str") && !crudo.empty() &&
                        (crudo[0] == '=' || crudo[0] == '\'' || libro.esNumero(crudo, d)))
                        crudo = "'" + crudo;
                }
                if (!crudo.empty()) libro.poner(h, f, col, crudo);
            }
        }
        // celdas combinadas: <mergeCells><mergeCell ref="A1:C2"/>
        if (const xml::Nodo* mc = raiz.hijo("mergeCells"))
            for (const xml::Nodo& m : mc->hijos) {
                if (m.nombre != "mergeCell") continue;
                std::string ref = m.attr("ref", "");
                size_t dos = ref.find(':');
                int f1, c1, f2, c2;
                if (dos == std::string::npos || !Formula::leerCelda(ref.substr(0, dos), f1, c1) ||
                    !Formula::leerCelda(ref.substr(dos + 1), f2, c2)) continue;
                if (f2 < f1) std::swap(f1, f2);
                if (c2 < c1) std::swap(c1, c2);
                if (static_cast<long long>(f2 - f1 + 1) * (c2 - c1 + 1) > 100000 || libro.combinadaEn(h, f1, c1)) continue;
                libro.combinar(h, f1, c1, f2, c2);
            }
    }
};

}  // namespace

bool abrirXlsx(const std::string& ruta, Libro& libro, std::string& error, std::string& aviso) {
    zip::Lector z;
    if (!z.abrir(ruta, error)) return false;
    std::string datos, err;
    xml::Nodo wb, rels;
    if (!z.leer("xl/workbook.xml", datos) || !xml::analizar(datos, wb, err)) {
        error = "No es un libro de Excel (.xlsx) o está dañado.";
        return false;
    }
    std::map<std::string, std::string> destinos;   // r:id -> ruta de la hoja
    if (z.leer("xl/_rels/workbook.xml.rels", datos) && xml::analizar(datos, rels, err))
        for (const xml::Nodo& r : rels.hijos)
            if (r.nombre == "Relationship") destinos[r.attr("Id", "")] = rutaRelativa("xl/workbook.xml", r.attr("Target", ""));
    const xml::Nodo* hojas = wb.hijo("sheets");
    if (!hojas) { error = "El libro no tiene hojas."; return false; }

    libro.vaciar();
    LectorXlsx l(z, libro);
    l.leerTextos();
    l.leerEstilos();
    bool primera = true;
    int n = 0;
    for (const xml::Nodo& s : hojas->hijos) {
        if (s.nombre != "sheet") continue;
        n++;
        std::string id = s.attr("r:id", "");
        std::string destino = destinos.count(id) ? destinos[id] : "xl/worksheets/sheet" + std::to_string(n) + ".xml";
        if (!z.existe(destino)) continue;   // hojas de graficos, macros...
        int h;
        if (primera) { h = 0; libro.renombrarHoja(0, s.attr("name", "Hoja1")); primera = false; }
        else h = libro.agregarHoja(s.attr("name", ""));
        l.hoja(destino, h);
    }
    std::string a;
    if (l.descartadas) a += std::to_string(l.descartadas) + " celdas con datos no caben en la hoja y se perderán si guardas. ";
    if (l.formulasPerdidas) a += std::to_string(l.formulasPerdidas) + " fórmulas usan funciones que este programa no tiene: se conserva el último valor que calculó Excel.";
    aviso = a;
    return true;
}

}  // namespace formatos
