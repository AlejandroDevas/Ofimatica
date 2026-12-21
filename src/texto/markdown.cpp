// Markdown: titulos (#, ##, ###), listas (- y 1.), **negrita**, *cursiva*, <u>subrayado</u>
// y tablas con barras (| a | b |, la segunda linea | --- | --- |).
// Cada parrafo se escribe separado por una linea en blanco, como pide Markdown.
#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>
#include "formatos_texto.h"

namespace formatos {

namespace {

// Escapa lo que Markdown interpretaria como formato (en una celda, tambien la barra).
std::string escapar(const std::string& s, bool celda = false) {
    std::string r;
    for (char c : s) {
        if (c == '*' || c == '_' || c == '\\' || c == '`' || c == '<' || (celda && c == '|')) r += '\\';
        r += c;
    }
    return r;
}

void marcas(std::string& out, int bits, bool abrir) {
    if (abrir) {
        if (bits & estilo::SUBRAYADO) out += "<u>";
        if (bits & estilo::NEGRITA) out += "**";
        if (bits & estilo::CURSIVA) out += "*";
    } else {
        if (bits & estilo::CURSIVA) out += "*";
        if (bits & estilo::NEGRITA) out += "**";
        if (bits & estilo::SUBRAYADO) out += "</u>";
    }
}

}  // namespace

std::string aMarkdown(const DocTexto& doc) {
    std::string out;
    auto ps = doc.parrafos();
    // texto de [ini, fin) con sus marcas de formato
    auto enLineaMd = [&](std::string& linea, size_t ini, size_t fin, bool celda) {
        for (const DocTexto::Tramo& t : doc.tramos(ini, fin)) {
            std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
            if (celda) for (char& c : s) if (c == '\t') c = ' ';
            // los espacios de los bordes van fuera de las marcas ("** a**" no es negrita)
            size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
            if (!t.bits || a == std::string::npos) { linea += escapar(s, celda); continue; }
            linea += s.substr(0, a);
            marcas(linea, t.bits, true);
            linea += escapar(s.substr(a, b - a + 1), celda);
            marcas(linea, t.bits, false);
            linea += s.substr(b + 1);
        }
    };
    int columnas = 0;
    for (size_t k = 0; k < ps.size(); k++) {
        const DocTexto::Parrafo& p = ps[k];
        size_t ini = p.inicio;
        std::string linea;
        if (p.fila) {
            // tabla: la primera fila es la de los titulos; todas con las mismas columnas
            bool primera = k == 0 || !ps[k - 1].fila;
            if (primera) {
                columnas = 0;
                for (size_t j = k; j < ps.size() && ps[j].fila; j++)
                    columnas = std::max(columnas, estilo::cantidadCeldas(doc.texto, ps[j].inicio, ps[j].fin));
            }
            linea = "|";
            int c = 0;
            for (size_t a = p.inicio;; c++) {
                size_t b = std::min(doc.texto.find(estilo::CELDA, a), p.fin);
                linea += ' ';
                enLineaMd(linea, a, b, true);
                linea += " |";
                if (b >= p.fin) { c++; break; }
                a = b + 1;
            }
            for (; c < columnas; c++) linea += "  |";
            out += linea + "\n";
            if (primera) {
                out += "|";
                for (int i = 0; i < columnas; i++) out += " --- |";
                out += "\n";
            }
            if (k + 1 < ps.size() && !ps[k + 1].fila) out += '\n';
            continue;
        }
        if (p.lista && p.numero) { linea = estilo::prefijoNumero(p.numero); ini += p.prefijo; }
        else if (p.lista) { linea = "- "; ini += p.prefijo; }
        else if (p.tipo != estilo::NORMAL) linea = std::string(p.tipo, '#') + " ";
        else if (ini < p.fin && std::strchr("#->+|0123456789", doc.texto[ini])) linea = "\\";   // no confundir con sintaxis

        enLineaMd(linea, ini, p.fin, false);
        out += linea;
        out += '\n';
        // Entre parrafos, linea en blanco; los elementos de una lista van juntos.
        bool siguienteLista = k + 1 < ps.size() && ps[k + 1].lista;
        if (k + 1 < ps.size() && !(p.lista && siguienteLista)) out += '\n';
    }
    return out;
}

namespace {

// Interpreta el formato en linea de un parrafo de Markdown.
void enLinea(DocTexto& doc, const std::string& s, int tipo) {
    int bits = 0;
    std::string acumulado;
    auto vaciar = [&]() { doc.agregar(acumulado, tipo, bits); acumulado.clear(); };
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        // las cifras tambien: el parrafo "\\2024. Fue..." no es una lista (asi lo escribe aMarkdown)
        if (c == '\\' && i + 1 < s.size() && std::strchr("\\`*_{}[]()#+-.!<>|0123456789", s[i + 1])) {
            acumulado += s[++i];
        } else if ((c == '*' || c == '_') && i + 1 < s.size() && s[i + 1] == c) {
            vaciar(); bits ^= estilo::NEGRITA; i++;
        } else if (c == '*' || (c == '_' && (i == 0 || !std::isalnum(static_cast<unsigned char>(s[i - 1]))
                                             || (bits & estilo::CURSIVA)))) {
            vaciar(); bits ^= estilo::CURSIVA;
        } else if (s.compare(i, 3, "<u>") == 0) {
            vaciar(); bits |= estilo::SUBRAYADO; i += 2;
        } else if (s.compare(i, 4, "</u>") == 0) {
            vaciar(); bits &= ~estilo::SUBRAYADO; i += 3;
        } else if (c == '`') {
            // codigo: se queda el texto tal cual
            size_t fin = s.find('`', i + 1);
            if (fin == std::string::npos) { acumulado += c; continue; }
            acumulado += s.substr(i + 1, fin - i - 1);
            i = fin;
        } else {
            acumulado += c;
        }
    }
    vaciar();
}

// Celdas de una fila de tabla: "| a | b |" (las barras de los bordes son opcionales;
// "\\|" es una barra dentro de la celda y se queda escapada para enLinea).
std::vector<std::string> celdasMd(const std::string& l) {
    std::string s = l;
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    if (a == std::string::npos) return {};
    s = s.substr(a, b - a + 1);
    if (!s.empty() && s[0] == '|') s.erase(0, 1);
    if (s.size() >= 1 && s.back() == '|' && (s.size() < 2 || s[s.size() - 2] != '\\')) s.pop_back();
    std::vector<std::string> v(1);
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) { v.back() += s[i]; v.back() += s[++i]; }
        else if (s[i] == '|') v.emplace_back();
        else v.back() += s[i];
    }
    for (std::string& c : v) {
        size_t x = c.find_first_not_of(' '), y = c.find_last_not_of(' ');
        c = x == std::string::npos ? std::string() : c.substr(x, y - x + 1);
    }
    return v;
}

// "| --- | :---: |": solo barras, guiones, dos puntos y espacios, con algun guion.
bool esSeparadorMd(const std::string& l) {
    if (l.find('-') == std::string::npos || l.find('|') == std::string::npos) return false;
    for (char c : l) if (!std::strchr("|-: \t", c)) return false;
    return true;
}

}  // namespace

DocTexto deMarkdown(const std::string& md) {
    DocTexto doc;
    bool primero = true;
    std::string parrafo;   // lineas seguidas de un parrafo normal se juntan con un espacio
    auto nuevo = [&](int tipo) { if (!primero) doc.agregar("\n", tipo, 0); primero = false; };
    auto cerrarParrafo = [&]() {
        if (parrafo.empty()) return;
        nuevo(estilo::NORMAL);
        enLinea(doc, parrafo, estilo::NORMAL);
        parrafo.clear();
    };

    int numeroAnterior = 0;   // las listas "1. 1. 1." de Markdown se numeran seguidas
    size_t i = 0;
    while (i <= md.size()) {
        size_t fin = md.find('\n', i);
        if (fin == std::string::npos) fin = md.size();
        std::string l = md.substr(i, fin - i);
        i = fin + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();

        size_t sangria = l.find_first_not_of(' ');
        if (sangria == std::string::npos) { cerrarParrafo(); if (fin >= md.size()) break; continue; }
        std::string t = l.substr(sangria);

        // tabla: una linea con barras seguida de la linea de separacion
        if (t.find('|') != std::string::npos && fin < md.size()) {
            size_t fin2 = md.find('\n', i);
            if (fin2 == std::string::npos) fin2 = md.size();
            std::string sep = md.substr(i, fin2 - i);
            if (!sep.empty() && sep.back() == '\r') sep.pop_back();
            std::vector<std::string> titulos = celdasMd(t);
            if (esSeparadorMd(sep) && titulos.size() >= 2) {
                cerrarParrafo();
                numeroAnterior = 0;
                size_t columnas = titulos.size();
                auto fila = [&](std::vector<std::string> celdas) {
                    celdas.resize(columnas);
                    nuevo(estilo::NORMAL);
                    for (size_t c = 0; c < columnas; c++) {
                        if (c) doc.agregarCelda();
                        enLinea(doc, celdas[c], estilo::NORMAL);
                    }
                };
                fila(titulos);
                i = fin2 + 1;
                // las filas siguen hasta una linea en blanco o un titulo (como en GitHub)
                while (i < md.size()) {
                    size_t f = md.find('\n', i);
                    if (f == std::string::npos) f = md.size();
                    std::string r = md.substr(i, f - i);
                    if (!r.empty() && r.back() == '\r') r.pop_back();
                    size_t q = r.find_first_not_of(" \t");
                    if (q == std::string::npos || r[q] == '#') break;
                    fila(celdasMd(r));
                    i = f + 1;
                }
                if (i >= md.size()) break;
                continue;
            }
        }
        int numero = 0;
        size_t prefijoNum = estilo::prefijoLista(t, 0, &numero);
        if (!numero) prefijoNum = 0;
        else if (numeroAnterior) numero = numeroAnterior + 1;
        numeroAnterior = 0;

        size_t almohadillas = 0;
        while (almohadillas < t.size() && t[almohadillas] == '#') almohadillas++;
        if (almohadillas > 0 && almohadillas <= 6 && almohadillas < t.size() && t[almohadillas] == ' ') {
            cerrarParrafo();
            int tipo = almohadillas > 3 ? 3 : static_cast<int>(almohadillas);
            std::string titulo = t.substr(almohadillas + 1);
            while (!titulo.empty() && (titulo.back() == '#' || titulo.back() == ' ')) titulo.pop_back();
            nuevo(tipo);
            enLinea(doc, titulo, tipo);
        } else if (t.size() >= 2 && std::strchr("-*+", t[0]) && t[1] == ' ') {
            cerrarParrafo();
            nuevo(estilo::NORMAL);
            doc.agregar(estilo::VINETA, estilo::NORMAL, 0);
            enLinea(doc, t.substr(2), estilo::NORMAL);
        } else if (prefijoNum) {
            cerrarParrafo();
            nuevo(estilo::NORMAL);
            doc.agregar(estilo::prefijoNumero(numero), estilo::NORMAL, 0);
            enLinea(doc, t.substr(prefijoNum), estilo::NORMAL);
            numeroAnterior = numero;
        } else if (t.compare(0, 2, "> ") == 0) {
            cerrarParrafo();
            nuevo(estilo::NORMAL);
            enLinea(doc, t.substr(2), estilo::NORMAL);
        } else if (t == "---" || t == "***" || t == "___") {
            cerrarParrafo();
        } else {
            if (!parrafo.empty()) parrafo += ' ';
            parrafo += t;
        }
        if (fin >= md.size()) break;
    }
    cerrarParrafo();
    doc.normalizar();
    return doc;
}

}  // namespace formatos
