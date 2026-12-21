// Importar documentos de Word (.docx, Office Open XML). Solo lectura: se conserva
// el texto, los titulos, las listas (con viñeta o numeradas, segun numbering.xml)
// y negrita/cursiva/subrayado.
#include <cstdlib>
#include <map>
#include "formatos_texto.h"
#include "xml.h"
#include "zip.h"
#include <cctype>

namespace formatos {

namespace {

// En OOXML <w:b/> es "si", pero <w:b w:val="0"/> o "false" es "no".
bool activado(const xml::Nodo* n) {
    if (!n) return false;
    std::string v = n->attr("w:val", "1");
    return !(v == "0" || v == "false" || v == "off" || v == "none");
}

int bitsDe(const xml::Nodo* rPr, int base) {
    if (!rPr) return base;
    int b = base;
    if (const xml::Nodo* n = rPr->hijo("w:b")) b = activado(n) ? (b | estilo::NEGRITA) : (b & ~estilo::NEGRITA);
    if (const xml::Nodo* n = rPr->hijo("w:i")) b = activado(n) ? (b | estilo::CURSIVA) : (b & ~estilo::CURSIVA);
    if (const xml::Nodo* n = rPr->hijo("w:u")) b = activado(n) ? (b | estilo::SUBRAYADO) : (b & ~estilo::SUBRAYADO);
    return b;
}

struct EstiloW { int titulo = 0; int bits = 0; bool lista = false; estilo::FormatoLeido formato; std::string padre; std::string numId; };

int alineacionW(const xml::Nodo* pPr) {
    const xml::Nodo* jc = pPr ? pPr->hijo("w:jc") : nullptr;
    if (!jc) return -1;
    std::string v = jc->attr("w:val", "");
    if (v == "center") return estilo::CENTRO;
    if (v == "right" || v == "end") return estilo::DERECHA;
    if (v == "both" || v == "distribute" || v.find("Kashida") != std::string::npos || v == "thaiDistribute")
        return estilo::JUSTIFICADO;
    return estilo::IZQUIERDA;
}

// Alineacion, interlineado (w:spacing con w:line en 240avos) y sangria (w:ind,
// en veinteavos de punto: 567 por centimetro) de un w:pPr.
estilo::FormatoLeido formatoW(const xml::Nodo* pPr) {
    estilo::FormatoLeido f;
    if (!pPr) return f;
    f.alineacion = alineacionW(pPr);
    if (const xml::Nodo* sp = pPr->hijo("w:spacing")) {
        std::string regla = sp->attr("w:lineRule", "auto"), linea = sp->attr("w:line", "");
        if (regla == "auto" && !linea.empty()) f.interlineado = std::atoi(linea.c_str()) / 240.0;
    }
    if (const xml::Nodo* ind = pPr->hijo("w:ind")) {
        std::string izq = ind->attr("w:left", ind->attr("w:start", ""));
        if (!izq.empty()) f.margen = std::atoi(izq.c_str()) / 567.0;
        std::string pri = ind->attr("w:firstLine", ""), col = ind->attr("w:hanging", "");
        if (!pri.empty()) f.primera = std::atoi(pri.c_str()) / 567.0;
        if (!col.empty()) f.primera = -std::atoi(col.c_str()) / 567.0;
    }
    return f;
}

class LectorDocx {
public:
    DocTexto& doc;
    std::map<std::string, EstiloW> estilos;
    explicit LectorDocx(DocTexto& d) : doc(d) {}

    void leerEstilos(const xml::Nodo& raiz) {
        for (const xml::Nodo& s : raiz.hijos) {
            if (s.nombre != "w:style") continue;
            EstiloW e;
            std::string nombre;
            if (const xml::Nodo* n = s.hijo("w:name")) nombre = n->attr("w:val", "");
            if (const xml::Nodo* n = s.hijo("w:basedOn")) e.padre = n->attr("w:val", "");
            for (char& c : nombre) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (nombre == "title") e.titulo = 1;
            else if (nombre.compare(0, 8, "heading ") == 0) e.titulo = std::atoi(nombre.c_str() + 8);
            if (const xml::Nodo* pPr = s.hijo("w:pPr")) {
                e.formato = formatoW(pPr);
                if (const xml::Nodo* ol = pPr->hijo("w:outlineLvl")) e.titulo = std::atoi(ol->attr("w:val", "0").c_str()) + 1;
                // la numeracion de un estilo de titulo es la de capitulos (1, 1.1...), no una lista
                if (const xml::Nodo* np = pPr->hijo("w:numPr"))
                    if (!e.titulo) {
                        e.lista = true;
                        if (const xml::Nodo* id = np->hijo("w:numId")) e.numId = id->attr("w:val", "");
                    }
            }
            if (nombre.find("list") != std::string::npos) e.lista = true;
            e.bits = bitsDe(s.hijo("w:rPr"), 0);
            estilos[s.attr("w:styleId", "")] = e;
        }
    }

    void resolver(const std::string& id, int& titulo, int& bits, bool& lista, std::string* numId = nullptr,
                  estilo::FormatoLeido* formato = nullptr) const {
        std::string n = id;
        std::vector<const EstiloW*> cadena;
        for (int i = 0; i < 20 && !n.empty(); i++) {
            auto it = estilos.find(n);
            if (it == estilos.end()) break;
            cadena.push_back(&it->second);
            n = it->second.padre;
        }
        for (auto it = cadena.rbegin(); it != cadena.rend(); ++it) {
            if ((*it)->titulo) titulo = (*it)->titulo;
            bits |= (*it)->bits;
            lista = lista || (*it)->lista;
            if (numId && !(*it)->numId.empty()) *numId = (*it)->numId;
            if (formato) formato->heredar((*it)->formato);
        }
    }

    // numbering.xml: que listas (w:numId) son numeradas y desde que numero empiezan.
    struct Numeracion { bool numerada = false; int inicio = 1; };
    std::map<std::string, Numeracion> numeraciones;
    void leerNumeracion(const xml::Nodo& raiz) {
        std::map<std::string, Numeracion> abstractas;
        for (const xml::Nodo& a : raiz.hijos) {
            if (a.nombre != "w:abstractNum") continue;
            for (const xml::Nodo& lvl : a.hijos) {
                if (lvl.nombre != "w:lvl" || lvl.attr("w:ilvl", "0") != "0") continue;
                Numeracion n;
                if (const xml::Nodo* f = lvl.hijo("w:numFmt")) {
                    std::string v = f->attr("w:val", "");
                    n.numerada = !(v.empty() || v == "bullet" || v == "none");
                }
                if (const xml::Nodo* s = lvl.hijo("w:start")) n.inicio = std::atoi(s->attr("w:val", "1").c_str());
                abstractas[a.attr("w:abstractNumId", "")] = n;
            }
        }
        for (const xml::Nodo& n : raiz.hijos) {
            if (n.nombre != "w:num") continue;
            const xml::Nodo* a = n.hijo("w:abstractNumId");
            if (!a) continue;
            auto it = abstractas.find(a->attr("w:val", ""));
            if (it != abstractas.end()) numeraciones[n.attr("w:numId", "")] = it->second;
        }
    }

    void nuevoParrafo(int tipo) {
        if (!primero_) doc.agregar("\n", tipo, 0);
        primero_ = false;
    }

    void corridas(const xml::Nodo& n, int tipo, int bitsParrafo) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "w:r") {
                int b = bitsDe(h.hijo("w:rPr"), bitsParrafo);
                if (const xml::Nodo* rPr = h.hijo("w:rPr"))
                    if (const xml::Nodo* rs = rPr->hijo("w:rStyle")) {
                        int t = 0, extra = 0; bool l = false;
                        resolver(rs->attr("w:val", ""), t, extra, l);
                        b |= extra;
                    }
                for (const xml::Nodo& c : h.hijos) {
                    if (c.nombre == "w:t") doc.agregar(c.textoTodo(), tipo, b);
                    else if (c.nombre == "w:tab") doc.agregar("\t", tipo, b);
                    else if (c.nombre == "w:br" || c.nombre == "w:cr") {
                        // en una celda no puede haber saltos de linea
                        if (c.attr("w:type", "") != "page") doc.agregar(enCelda_ ? " " : "\n", tipo, enCelda_ ? b : 0);
                    }
                    else if (c.nombre == "w:noBreakHyphen") doc.agregar("-", tipo, b);
                }
            } else if (h.nombre == "w:hyperlink" || h.nombre == "w:smartTag" || h.nombre == "w:ins" ||
                       h.nombre == "w:sdt" || h.nombre == "w:sdtContent" || h.nombre == "w:fldSimple") {
                corridas(h, tipo, bitsParrafo);
            }
            // w:del (texto borrado con control de cambios) y w:pPr se ignoran
        }
    }

    void parrafo(const xml::Nodo& p, bool forzarNormal) {
        int titulo = 0, bits = 0, nivel = 0;
        estilo::FormatoLeido formato;
        bool lista = false;
        std::string numId;
        if (const xml::Nodo* pPr = p.hijo("w:pPr")) {
            if (const xml::Nodo* ps = pPr->hijo("w:pStyle")) resolver(ps->attr("w:val", ""), titulo, bits, lista, &numId, &formato);
            formato.heredar(formatoW(pPr));
            if (const xml::Nodo* np = pPr->hijo("w:numPr")) {
                lista = true;
                if (const xml::Nodo* id = np->hijo("w:numId")) numId = id->attr("w:val", "");
                if (const xml::Nodo* il = np->hijo("w:ilvl")) nivel = std::atoi(il->attr("w:val", "0").c_str());
                if (numId == "0") lista = false;   // numId 0: "sin lista"
            }
            if (const xml::Nodo* ol = pPr->hijo("w:outlineLvl")) titulo = std::atoi(ol->attr("w:val", "0").c_str()) + 1;
        }
        if (titulo > 3) titulo = 3;
        if (titulo < 0 || forzarNormal) titulo = 0;
        if (titulo) lista = false;   // titulo numerado (asi guarda LibreOffice los "Heading")
        if (titulo) bits &= ~estilo::NEGRITA;
        nuevoParrafo(titulo);
        doc.formatoFinal = forzarNormal ? 0 : formato.formato(lista);
        if (lista && !forzarNormal) {
            auto it = numeraciones.find(numId);
            if (it != numeraciones.end() && it->second.numerada && nivel == 0) {
                // Word sigue la numeracion de un mismo numId aunque haya parrafos en medio
                auto c = contadores_.find(numId);
                int n = c == contadores_.end() ? it->second.inicio : c->second + 1;
                if (n < 1) n = 1;
                contadores_[numId] = n;
                doc.agregar(estilo::prefijoNumero(n), titulo, 0);
            } else doc.agregar(estilo::VINETA, titulo, 0);
        }
        corridas(p, titulo, bits);
    }

    void bloques(const xml::Nodo& n) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "w:p") parrafo(h, false);
            else if (h.nombre == "w:tbl") tabla(h);
            else if (h.nombre == "w:sdt") { if (const xml::Nodo* c = h.hijo("w:sdtContent")) bloques(*c); }
        }
    }

    // Parrafos de una celda, tambien los de una tabla dentro de ella (se aplana).
    static void parrafosDe(const xml::Nodo& n, std::vector<const xml::Nodo*>& v) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "w:p") v.push_back(&h);
            else if (h.nombre == "w:tbl" || h.nombre == "w:tr" || h.nombre == "w:tc" || h.nombre == "w:sdt" ||
                     h.nombre == "w:sdtContent")
                parrafosDe(h, v);
        }
    }

    // Cada fila es un parrafo con las celdas separadas (ver estilo::CELDA). Una celda
    // combinada a lo ancho (w:gridSpan) deja celdas vacias a su derecha, asi las
    // columnas siguen alineadas.
    void tabla(const xml::Nodo& t) {
        const int MAX_CELDAS = 64;
        for (const xml::Nodo& tr : t.hijos) {
            if (tr.nombre != "w:tr") continue;
            nuevoParrafo(estilo::NORMAL);
            doc.formatoFinal = 0;
            int celdas = 0;
            for (const xml::Nodo& tc : tr.hijos) {
                if (tc.nombre != "w:tc" || celdas >= MAX_CELDAS) continue;
                if (celdas++) doc.agregarCelda();
                std::vector<const xml::Nodo*> ps;
                parrafosDe(tc, ps);
                enCelda_ = true;
                bool primerP = true;
                for (const xml::Nodo* p : ps) {
                    if (!primerP) doc.agregar(" ", estilo::NORMAL, 0);
                    primerP = false;
                    corridas(*p, estilo::NORMAL, 0);
                }
                enCelda_ = false;
                int span = 1;
                if (const xml::Nodo* pr = tc.hijo("w:tcPr"))
                    if (const xml::Nodo* g = pr->hijo("w:gridSpan")) span = std::atoi(g->attr("w:val", "1").c_str());
                for (int k = 1; k < span && celdas < MAX_CELDAS; k++, celdas++) doc.agregarCelda();
            }
        }
    }

private:
    bool primero_ = true;
    bool enCelda_ = false;
    std::map<std::string, int> contadores_;   // numId -> ultimo numero puesto
};

}  // namespace

bool abrirDocx(const std::string& ruta, DocTexto& doc, std::string& error) {
    zip::Lector z;
    if (!z.abrir(ruta, error)) return false;
    std::string datos;
    if (!z.leer("word/document.xml", datos)) { error = "No es un documento de Word (.docx) válido."; return false; }
    xml::Nodo raiz;
    if (!xml::analizar(datos, raiz, error)) { error = "word/document.xml: " + error; return false; }
    const xml::Nodo* cuerpo = raiz.hijo("w:body");
    if (!cuerpo) { error = "El documento de Word no tiene cuerpo."; return false; }

    doc = DocTexto();
    LectorDocx l(doc);
    xml::Nodo estilos;
    std::string e2;
    if (z.leer("word/styles.xml", datos) && xml::analizar(datos, estilos, e2)) l.leerEstilos(estilos);
    xml::Nodo numeracion;
    if (z.leer("word/numbering.xml", datos) && xml::analizar(datos, numeracion, e2)) l.leerNumeracion(numeracion);
    l.bloques(*cuerpo);
    doc.normalizar();
    return true;
}

}  // namespace formatos
