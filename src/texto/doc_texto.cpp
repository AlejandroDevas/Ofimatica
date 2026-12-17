#include <algorithm>
#include "doc_texto.h"

namespace estilo {

const char* const VINETA = "\xE2\x80\xA2 ";

char codigo(int parrafo, int bits, bool ortografia) {
    int linea = (bits & SUBRAYADO) ? 1 : (ortografia ? 2 : 0);   // el subrayado gana a la marca de ortografia
    return static_cast<char>('A' + parrafo * 12 + linea * 4 + (bits & (NEGRITA | CURSIVA)));
}

static int indice(char c) {
    int i = static_cast<unsigned char>(c) - 'A';
    return (i < 0 || i >= CANT_ESTILOS) ? 0 : i;
}

int parrafo(char c) { return indice(c) / 12; }
int bits(char c) {
    int i = indice(c) % 12;
    return (i & 3) | ((i / 4) == 1 ? SUBRAYADO : 0);
}
bool ortografia(char c) { return (indice(c) % 12) / 4 == 2; }
char conParrafo(char c, int p) { return codigo(p, bits(c), ortografia(c)); }
char conBits(char c, int b) { return codigo(parrafo(c), b, ortografia(c)); }
char conOrtografia(char c, bool e) { return codigo(parrafo(c), bits(c), e); }

}  // namespace estilo

void DocTexto::ponerTextoPlano(const std::string& t) {
    texto = t;
    estilos.assign(t.size(), estilo::codigo(estilo::NORMAL, 0));
}

std::vector<DocTexto::Parrafo> DocTexto::parrafos() const {
    std::vector<Parrafo> v;
    size_t i = 0;
    for (;;) {
        size_t fin = texto.find('\n', i);
        if (fin == std::string::npos) fin = texto.size();
        Parrafo p;
        p.inicio = i;
        p.fin = fin;
        p.tipo = fin > i ? estilo::parrafo(estilos[i]) : estilo::NORMAL;
        p.lista = texto.compare(i, estilo::LARGO_VINETA, estilo::VINETA) == 0;
        v.push_back(p);
        if (fin >= texto.size()) break;
        i = fin + 1;
    }
    return v;
}

std::vector<DocTexto::Tramo> DocTexto::tramos(size_t inicio, size_t fin) const {
    std::vector<Tramo> v;
    size_t i = inicio;
    while (i < fin) {
        int b = estilo::bits(estilos[i]);
        size_t j = i + 1;
        while (j < fin && estilo::bits(estilos[j]) == b) j++;
        v.push_back({i, j, b});
        i = j;
    }
    return v;
}

void DocTexto::agregar(const std::string& t, int parrafo, int bits) {
    texto += t;
    estilos.append(t.size(), estilo::codigo(parrafo, bits));
}

void DocTexto::normalizar() {
    estilos.resize(texto.size(), estilo::codigo(estilo::NORMAL, 0));
    size_t i = 0;
    while (i < texto.size()) {
        size_t fin = texto.find('\n', i);
        if (fin == std::string::npos) fin = texto.size();
        int tipo = fin > i ? estilo::parrafo(estilos[i]) : estilo::NORMAL;
        for (size_t j = i; j < fin; j++) estilos[j] = estilo::conParrafo(estilos[j], tipo);
        if (fin < texto.size()) estilos[fin] = estilo::codigo(tipo, 0);
        i = fin + 1;
    }
}

namespace {

size_t caracteres(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n;
}

}  // namespace

bool tablaComoTexto(const std::string& tsv, std::string& salida) {
    // filas y celdas (un campo entre comillas puede tener tabuladores o saltos)
    std::vector<std::vector<std::string>> filas(1);
    std::string campo;
    bool comillas = false;
    for (size_t i = 0; i < tsv.size(); i++) {
        char c = tsv[i];
        if (comillas) {
            if (c == '"') {
                if (i + 1 < tsv.size() && tsv[i + 1] == '"') { campo += '"'; i++; }
                else comillas = false;
            } else campo += (c == '\n' || c == '\t') ? ' ' : c;
        } else if (c == '"' && campo.empty()) comillas = true;
        else if (c == '\t') { filas.back().push_back(campo); campo.clear(); }
        else if (c == '\r') {}
        else if (c == '\n') { filas.back().push_back(campo); campo.clear(); filas.emplace_back(); }
        else campo += c;
    }
    if (!campo.empty() || !filas.back().empty()) filas.back().push_back(campo);
    while (!filas.empty() && filas.back().empty()) filas.pop_back();
    if (filas.size() < 2) return false;
    size_t columnas = filas[0].size();
    if (columnas < 2) return false;
    for (const auto& f : filas) if (f.size() != columnas) return false;

    const size_t TAB = 8;
    std::vector<size_t> ancho(columnas, 0);   // en tabuladores
    for (const auto& f : filas)
        for (size_t c = 0; c + 1 < columnas; c++) ancho[c] = std::max(ancho[c], caracteres(f[c]) / TAB + 1);
    std::string r;
    for (const auto& f : filas) {
        for (size_t c = 0; c < columnas; c++) {
            r += f[c];
            if (c + 1 < columnas) r += std::string(ancho[c] - caracteres(f[c]) / TAB, '\t');
        }
        // sin espacios al final: el ultimo campo vacio no deja tabuladores colgando
        while (!r.empty() && r.back() == '\t') r.pop_back();
        r += '\n';
    }
    salida = r;
    return true;
}
