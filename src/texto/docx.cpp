// Importar documentos de Word (.docx, Office Open XML). Solo lectura: se conserva
// el texto, los titulos, las listas y negrita/cursiva/subrayado.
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

struct EstiloW { int titulo = 0; int bits = 0; bool lista = false; std::string padre; };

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
                if (const xml::Nodo* ol = pPr->hijo("w:outlineLvl")) e.titulo = std::atoi(ol->attr("w:val", "0").c_str()) + 1;
                // la numeracion de un estilo de titulo es la de capitulos (1, 1.1...), no una lista
                if (pPr->hijo("w:numPr") && !e.titulo) e.lista = true;
            }
            if (nombre.find("list") != std::string::npos) e.lista = true;
            e.bits = bitsDe(s.hijo("w:rPr"), 0);
            estilos[s.attr("w:styleId", "")] = e;
        }
    }

    void resolver(const std::string& id, int& titulo, int& bits, bool& lista) const {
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
                        if (c.attr("w:type", "") != "page") doc.agregar("\n", tipo, 0);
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
        int titulo = 0, bits = 0;
        bool lista = false;
        if (const xml::Nodo* pPr = p.hijo("w:pPr")) {
            if (const xml::Nodo* ps = pPr->hijo("w:pStyle")) resolver(ps->attr("w:val", ""), titulo, bits, lista);
            if (pPr->hijo("w:numPr")) lista = true;
            if (const xml::Nodo* ol = pPr->hijo("w:outlineLvl")) titulo = std::atoi(ol->attr("w:val", "0").c_str()) + 1;
        }
        if (titulo > 3) titulo = 3;
        if (titulo < 0 || forzarNormal) titulo = 0;
        if (titulo) lista = false;   // titulo numerado (asi guarda LibreOffice los "Heading")
        if (titulo) bits &= ~estilo::NEGRITA;
        nuevoParrafo(titulo);
        if (lista && !forzarNormal) doc.agregar(estilo::VINETA, titulo, 0);
        corridas(p, titulo, bits);
    }

    void bloques(const xml::Nodo& n) {
        for (const xml::Nodo& h : n.hijos) {
            if (h.nombre == "w:p") parrafo(h, false);
            else if (h.nombre == "w:tbl") tabla(h);
            else if (h.nombre == "w:sdt") { if (const xml::Nodo* c = h.hijo("w:sdtContent")) bloques(*c); }
        }
    }

    void tabla(const xml::Nodo& t) {
        for (const xml::Nodo& tr : t.hijos) {
            if (tr.nombre != "w:tr") continue;
            nuevoParrafo(estilo::NORMAL);
            bool primera = true;
            for (const xml::Nodo& tc : tr.hijos) {
                if (tc.nombre != "w:tc") continue;
                if (!primera) doc.agregar("\t", estilo::NORMAL, 0);
                primera = false;
                bool primerP = true;
                for (const xml::Nodo& p : tc.hijos) {
                    if (p.nombre != "w:p") continue;
                    if (!primerP) doc.agregar(" ", estilo::NORMAL, 0);
                    primerP = false;
                    corridas(p, estilo::NORMAL, 0);
                }
            }
        }
    }

private:
    bool primero_ = true;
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
    l.bloques(*cuerpo);
    doc.normalizar();
    return true;
}

}  // namespace formatos
