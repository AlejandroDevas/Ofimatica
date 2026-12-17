// Markdown: titulos (#, ##, ###), listas (- ), **negrita**, *cursiva* y <u>subrayado</u>.
// Cada parrafo se escribe separado por una linea en blanco, como pide Markdown.
#include <cctype>
#include <cstring>
#include "formatos_texto.h"

namespace formatos {

namespace {

// Escapa lo que Markdown interpretaria como formato.
std::string escapar(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '*' || c == '_' || c == '\\' || c == '`' || c == '<') r += '\\';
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
    for (size_t k = 0; k < ps.size(); k++) {
        const DocTexto::Parrafo& p = ps[k];
        size_t ini = p.inicio;
        std::string linea;
        if (p.lista) { linea = "- "; ini += estilo::LARGO_VINETA; }
        else if (p.tipo != estilo::NORMAL) linea = std::string(p.tipo, '#') + " ";
        else if (ini < p.fin && std::strchr("#->+0123456789", doc.texto[ini])) linea = "\\";   // no confundir con sintaxis

        for (const DocTexto::Tramo& t : doc.tramos(ini, p.fin)) {
            std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
            // los espacios de los bordes van fuera de las marcas ("** a**" no es negrita)
            size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
            if (!t.bits || a == std::string::npos) { linea += escapar(s); continue; }
            linea += s.substr(0, a);
            marcas(linea, t.bits, true);
            linea += escapar(s.substr(a, b - a + 1));
            marcas(linea, t.bits, false);
            linea += s.substr(b + 1);
        }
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
        if (c == '\\' && i + 1 < s.size() && std::strchr("\\`*_{}[]()#+-.!<>|", s[i + 1])) {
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
