#include <algorithm>
#include "xml.h"
#include "utf8.h"
#include <cstdlib>
#include <cstring>
#include <utility>

namespace xml {

std::string escapar(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        char c = s[i];
        switch (c) {
            case '&': r += "&amp;"; break;
            case '<': r += "&lt;"; break;
            case '>': r += "&gt;"; break;
            case '"': r += "&quot;"; break;
            default:
                if (static_cast<unsigned char>(c) >= 0x20 && static_cast<unsigned char>(c) < 0x80) { r += c; break; }
                // XML 1.0 no admite caracteres de control (salvo tab y saltos de linea), y
                // con un solo byte que no sea UTF-8 valido (un texto en Latin-1) otros
                // programas no abren el archivo: eso pasa a U+FFFD
                i += utf8::copiarCaracter(s, i, r);
                continue;
        }
        i++;
    }
    return r;
}

// ---- Nodo ------------------------------------------------------------------

const std::string* Nodo::attr(const std::string& n) const {
    for (const auto& a : attrs) if (a.first == n) return &a.second;
    return nullptr;
}

std::string Nodo::attr(const std::string& n, const std::string& defecto) const {
    const std::string* v = attr(n);
    return v ? *v : defecto;
}

const Nodo* Nodo::hijo(const std::string& n) const {
    for (const Nodo& h : hijos) if (h.nombre == n) return &h;
    return nullptr;
}

std::vector<const Nodo*> Nodo::hijosLlamados(const std::string& n) const {
    std::vector<const Nodo*> v;
    for (const Nodo& h : hijos) if (h.nombre == n) v.push_back(&h);
    return v;
}

const Nodo* Nodo::buscar(const std::string& n) const {
    for (const Nodo& h : hijos) {
        if (h.nombre == n) return &h;
        if (const Nodo* r = h.buscar(n)) return r;
    }
    return nullptr;
}

std::string Nodo::textoTodo() const {
    if (esTexto()) return texto;
    std::string r;
    for (const Nodo& h : hijos) r += h.textoTodo();
    return r;
}

// ---- Analizador --------------------------------------------------------------

namespace {

class Analizador {
public:
    Analizador(const std::string& s, size_t maxNodos) : s_(s), maxNodos_(maxNodos) {}

    bool documento(Nodo& raiz, std::string& error) {
        saltarProlog();
        if (p_ >= s_.size() || s_[p_] != '<') { error = "El XML no tiene elemento raíz."; return false; }
        if (!elemento(raiz, 0)) { error = error_.empty() ? "El XML está mal formado." : error_; return false; }
        return true;
    }

private:
    const std::string& s_;
    size_t p_ = 0;
    size_t maxNodos_, nodos_ = 0;
    std::string error_;

    bool otroNodo() {
        if (++nodos_ <= maxNodos_) return true;
        error_ = "El documento es demasiado grande para abrirlo en este equipo.";
        return false;
    }

    bool empieza(const char* t) const { return s_.compare(p_, std::strlen(t), t) == 0; }
    void espacios() { while (p_ < s_.size() && std::strchr(" \t\r\n", s_[p_])) p_++; }

    bool saltarHasta(const char* fin) {
        size_t q = s_.find(fin, p_);
        if (q == std::string::npos) { p_ = s_.size(); return false; }
        p_ = q + std::strlen(fin);
        return true;
    }

    // Declaracion, comentarios, DOCTYPE e instrucciones antes del elemento raiz.
    void saltarProlog() {
        if (empieza("\xEF\xBB\xBF")) p_ += 3;
        for (;;) {
            espacios();
            if (empieza("<?")) saltarHasta("?>");
            else if (empieza("<!--")) saltarHasta("-->");
            else if (empieza("<!DOCTYPE")) {
                // puede tener [ ... ] con declaraciones internas
                size_t corchete = s_.find('[', p_), cierre = s_.find('>', p_);
                if (corchete != std::string::npos && corchete < cierre) { p_ = corchete; saltarHasta("]"); }
                saltarHasta(">");
            } else return;
        }
    }

    std::string nombre() {
        size_t ini = p_;
        while (p_ < s_.size() && !std::strchr(" \t\r\n/>=", s_[p_])) p_++;
        return s_.substr(ini, p_ - ini);
    }

    void decodificar(size_t ini, size_t fin, std::string& out) {
        out.reserve(out.size() + (fin - ini));
        for (size_t i = ini; i < fin; i++) {
            char c = s_[i];
            if (c != '&') { out += c; continue; }
            // el ';' tiene que estar cerca: buscarlo en todo el documento seria cuadratico
            size_t pc = std::string::npos;
            size_t lejos = std::min(fin, i + 13);
            for (size_t k = i + 1; k < lejos; k++) if (s_[k] == ';') { pc = k; break; }
            if (pc == std::string::npos || pc > fin || pc - i > 12) { out += c; continue; }
            std::string ent = s_.substr(i + 1, pc - i - 1);
            if (ent == "lt") out += '<';
            else if (ent == "gt") out += '>';
            else if (ent == "amp") out += '&';
            else if (ent == "quot") out += '"';
            else if (ent == "apos") out += '\'';
            else if (!ent.empty() && ent[0] == '#') {
                unsigned long cp = (ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X'))
                    ? std::strtoul(ent.c_str() + 2, nullptr, 16) : std::strtoul(ent.c_str() + 1, nullptr, 10);
                utf8::agregar(out, cp);   // sin &#0;, controles ni sustitutos: cortarian el texto
            } else { out += c; continue; }   // entidad desconocida: se deja tal cual
            i = pc;
        }
    }

    bool elemento(Nodo& n, int profundidad) {
        if (profundidad > 1000) { error_ = "El XML está anidado demasiado profundo."; return false; }
        p_++;   // '<'
        n.nombre = nombre();
        if (n.nombre.empty()) return false;
        // atributos
        for (;;) {
            espacios();
            if (p_ >= s_.size()) return false;
            if (s_[p_] == '/') {
                if (!empieza("/>")) return false;
                p_ += 2;
                return true;
            }
            if (s_[p_] == '>') { p_++; break; }
            std::string a = nombre();
            espacios();
            if (p_ >= s_.size() || s_[p_] != '=') return false;
            p_++;
            espacios();
            if (p_ >= s_.size() || (s_[p_] != '"' && s_[p_] != '\'')) return false;
            char comilla = s_[p_++];
            size_t fin = s_.find(comilla, p_);
            if (fin == std::string::npos) return false;
            std::string v;
            decodificar(p_, fin, v);
            n.attrs.emplace_back(std::move(a), std::move(v));
            p_ = fin + 1;
        }
        // contenido
        for (;;) {
            if (p_ >= s_.size()) { error_ = "El XML termina antes de cerrar <" + n.nombre + ">."; return false; }
            if (s_[p_] == '<') {
                if (empieza("</")) {
                    p_ += 2;
                    std::string cierre = nombre();
                    espacios();
                    if (p_ >= s_.size() || s_[p_] != '>') return false;
                    p_++;
                    if (cierre != n.nombre) { error_ = "Se esperaba </" + n.nombre + "> y llegó </" + cierre + ">."; return false; }
                    return true;
                }
                if (empieza("<!--")) { saltarHasta("-->"); continue; }
                if (empieza("<?")) { saltarHasta("?>"); continue; }
                if (empieza("<![CDATA[")) {
                    size_t ini = p_ + 9, fin = s_.find("]]>", ini);
                    if (fin == std::string::npos) return false;
                    agregarTexto(n, s_.substr(ini, fin - ini));
                    p_ = fin + 3;
                    continue;
                }
                if (!otroNodo()) return false;
                n.hijos.emplace_back();
                if (!elemento(n.hijos.back(), profundidad + 1)) return false;
            } else {
                size_t fin = s_.find('<', p_);
                if (fin == std::string::npos) fin = s_.size();
                std::string t;
                decodificar(p_, fin, t);
                if (!t.empty() && (n.hijos.empty() || !n.hijos.back().esTexto()) && !otroNodo()) return false;
                agregarTexto(n, t);
                p_ = fin;
            }
        }
    }

    static void agregarTexto(Nodo& n, const std::string& t) {
        if (t.empty()) return;
        if (!n.hijos.empty() && n.hijos.back().esTexto()) n.hijos.back().texto += t;
        else { n.hijos.emplace_back(); n.hijos.back().texto = t; }
    }
};

}  // namespace

bool analizar(const std::string& doc, Nodo& raiz, std::string& error, size_t maxNodos) {
    raiz = Nodo();
    // Un XML con bytes nulos o que no son UTF-8 (hecho a mano, o dañado) se lee
    // saneado: asi ningun texto llega cortado ni con bytes invalidos al documento.
    std::string saneado;
    const std::string* fuente = &doc;
    if (!utf8::limpio(doc)) {
        saneado = utf8::sanear(doc);
        fuente = &saneado;
    }
    bool ok = Analizador(*fuente, maxNodos).documento(raiz, error);
    if (!ok) raiz = Nodo();   // no dejar medio arbol ocupando memoria
    return ok;
}

// ---- Escritor ----------------------------------------------------------------

Escritor::Escritor(bool declaracion) {
    if (declaracion) out_ = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
}

Escritor& Escritor::abrir(const std::string& nombre) {
    if (etiquetaAbierta_) out_ += '>';
    out_ += '<';
    out_ += nombre;
    pila_.push_back(nombre);
    etiquetaAbierta_ = true;
    tieneContenido_ = false;
    return *this;
}

Escritor& Escritor::attr(const std::string& nombre, const std::string& valor) {
    out_ += ' ';
    out_ += nombre;
    out_ += "=\"";
    out_ += escapar(valor);
    out_ += '"';
    return *this;
}

Escritor& Escritor::texto(const std::string& t) {
    if (t.empty()) return *this;
    if (etiquetaAbierta_) { out_ += '>'; etiquetaAbierta_ = false; }
    out_ += escapar(t);
    tieneContenido_ = true;
    return *this;
}

Escritor& Escritor::cerrar() {
    if (pila_.empty()) return *this;
    if (etiquetaAbierta_) {
        out_ += "/>";
        etiquetaAbierta_ = false;
    } else {
        out_ += "</";
        out_ += pila_.back();
        out_ += '>';
    }
    pila_.pop_back();
    tieneContenido_ = true;
    return *this;
}

const std::string& Escritor::resultado() {
    while (!pila_.empty()) cerrar();
    return out_;
}

}  // namespace xml
