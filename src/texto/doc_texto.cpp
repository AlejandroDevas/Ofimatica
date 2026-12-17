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
