#include <algorithm>
#include <cmath>
#include <cstring>
#include "doc_texto.h"

namespace estilo {

const char* const VINETA = "\xE2\x80\xA2 ";

size_t prefijoLista(const std::string& t, size_t i, int* numero) {
    if (numero) *numero = 0;
    if (t.compare(i, LARGO_VINETA, VINETA) == 0) return LARGO_VINETA;
    size_t j = i;
    int n = 0;
    while (j < t.size() && j - i < 4 && t[j] >= '0' && t[j] <= '9') n = n * 10 + (t[j++] - '0');
    // 1 a 3 cifras ("2024. " es una fecha, no una lista), sin ceros a la izquierda
    if (j == i || j - i > 3 || n == 0 || t[i] == '0') return 0;
    if (j + 1 >= t.size() || t[j] != '.' || t[j + 1] != ' ') return 0;
    if (numero) *numero = n;
    return j + 2 - i;
}

std::string prefijoNumero(int n) { return std::to_string(n) + ". "; }

char codigo(int parrafo, int bits, bool ortografia) {
    int linea = (bits & SUBRAYADO) ? 1 : (ortografia ? 2 : 0);   // el subrayado gana a la marca de ortografia
    return static_cast<char>('A' + parrafo * 12 + linea * 4 + (bits & (NEGRITA | CURSIVA)));
}

static int indice(char c) {
    int i = static_cast<unsigned char>(c) - 'A';
    return (i < 0 || i >= CANT_ESTILOS) ? 0 : i;
}

// Saltos de linea con interlineado o sangria: grupo g = formato / 4 (1 a 11) y
// resto = parrafo * 4 + alineacion. Los grupos 1-8 van en 128..255 y los 9-11 en
// 16..63; el texto usa 'A'..'p', asi que nunca se confunden.
char codigoSalto(int p, int f) {
    f = std::clamp(f, 0, CANT_FORMATOS - 1);
    int g = f / 4, r = p * 4 + (f & 3);
    if (g == 0) return codigo(p, f & 3);
    if (g <= 8) return static_cast<char>(128 + (g - 1) * 16 + r);
    return static_cast<char>(16 + (g - 9) * 16 + r);
}

static bool salto(char c, int& p, int& f) {
    int u = static_cast<unsigned char>(c), g, r;
    if (u >= 128) { g = 1 + (u - 128) / 16; r = (u - 128) % 16; }
    else if (u >= 16 && u < 64) { g = 9 + (u - 16) / 16; r = (u - 16) % 16; }
    else return false;
    p = r / 4;
    f = g * 4 + r % 4;
    return true;
}

int parrafo(char c) {
    int p, f;
    return salto(c, p, f) ? p : indice(c) / 12;
}
int bits(char c) {
    int p, f;
    if (salto(c, p, f)) return f & 3;
    int i = indice(c) % 12;
    return (i & 3) | ((i / 4) == 1 ? SUBRAYADO : 0);
}
bool ortografia(char c) {
    int p, f;
    return !salto(c, p, f) && (indice(c) % 12) / 4 == 2;
}
char conParrafo(char c, int np) {
    int p, f;
    return salto(c, p, f) ? codigoSalto(np, f) : codigo(np, bits(c), ortografia(c));
}
char conBits(char c, int b) {
    int p, f;
    return salto(c, p, f) ? c : codigo(parrafo(c), b, ortografia(c));
}
char conOrtografia(char c, bool e) {
    int p, f;
    return salto(c, p, f) ? c : codigo(parrafo(c), bits(c), e);
}
int formato(char c) {
    int p, f;
    return salto(c, p, f) ? f : bits(c) & (NEGRITA | CURSIVA);
}
char conFormato(char c, int f) { return codigoSalto(parrafo(c), f); }
int alineacion(char c) { return formato(c) & 3; }
char conAlineacion(char c, int a) { return conFormato(c, (formato(c) & ~3) | (a & 3)); }
int indiceVista(char c) {
    int p, f;
    return salto(c, p, f) ? p * 12 : indice(c);
}

double factorInterlineado(int i) { return i == DOBLE ? 2.0 : (i == UNO_Y_MEDIO ? 1.5 : 1.0); }
int sangriaEnNiveles(int s) { return s == IZQUIERDA_2 ? 2 : (s == IZQUIERDA_1 ? 1 : 0); }

void FormatoLeido::heredar(const FormatoLeido& h) {
    if (h.alineacion >= 0) alineacion = h.alineacion;
    if (h.interlineado > 0) interlineado = h.interlineado;
    if (h.margen > -1e8) margen = h.margen;
    if (h.primera > -1e8) primera = h.primera;
}

int FormatoLeido::formato(bool lista) const {
    int alin = alineacion >= 0 ? alineacion : IZQUIERDA;
    int inter = interlineado < 1.25 ? SENCILLO : (interlineado < 1.75 ? UNO_Y_MEDIO : DOBLE);
    int s = SIN_SANGRIA;
    if (!lista) {   // las listas ya tienen su sangria (la de la viñeta)
        int niveles = margen > -1e8 ? static_cast<int>(std::lround(margen / CM_SANGRIA)) : 0;
        if (niveles >= 2) s = IZQUIERDA_2;
        else if (niveles == 1) s = IZQUIERDA_1;
        else if (primera > 0.3) s = PRIMERA_LINEA;
    }
    return formatoCon(alin, inter, s);
}

double cmDeLargo(const std::string& v) {
    // a mano: strtod depende del idioma del sistema (coma decimal)
    size_t i = 0;
    double signo = 1, n = 0, escala = 1;
    if (i < v.size() && (v[i] == '-' || v[i] == '+')) signo = v[i++] == '-' ? -1 : 1;
    bool hay = false, decimal = false;
    for (; i < v.size(); i++) {
        char c = v[i];
        if (c >= '0' && c <= '9') {
            hay = true;
            if (decimal) { escala /= 10; n += (c - '0') * escala; }
            else n = n * 10 + (c - '0');
        } else if (c == '.' && !decimal) decimal = true;
        else break;
    }
    if (!hay) return -1e9;
    std::string u = v.substr(i);
    double r = signo * n;
    if (u == "cm") return r;
    if (u == "mm") return r / 10;
    if (u == "in") return r * 2.54;
    if (u == "pt") return r * 2.54 / 72;
    if (u == "pc") return r * 2.54 / 6;
    if (u == "px") return r * 2.54 / 96;
    return -1e9;
}

}  // namespace estilo

namespace estilo {

bool esFila(const std::string& t, size_t ini, size_t fin) {
    fin = std::min(fin, t.size());
    return ini < fin && std::memchr(t.data() + ini, CELDA, fin - ini) != nullptr;
}

int cantidadCeldas(const std::string& t, size_t ini, size_t fin) {
    fin = std::min(fin, t.size());
    int n = 1;
    for (size_t i = ini; i < fin; i++) if (t[i] == CELDA) n++;
    return n;
}

std::string sinCeldas(std::string s) {
    for (char& c : s) if (c == CELDA) c = ' ';
    return s;
}

std::string celdasComoTab(std::string s) {
    for (char& c : s) if (c == CELDA) c = '\t';
    return s;
}

std::string tablaVacia(int filas, int columnas) {
    std::string fila(std::max(1, columnas) - 1, CELDA), r;
    for (int i = 0; i < filas; i++) {
        if (i) r += '\n';
        r += fila;
    }
    return r;
}

}  // namespace estilo

void DocTexto::ponerTextoPlano(const std::string& t) {
    texto = estilo::sinCeldas(t);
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
        p.fila = estilo::esFila(texto, i, fin);
        p.prefijo = fin > i && !p.fila ? estilo::prefijoLista(texto, i, &p.numero) : 0;
        // "1. Introducción" como titulo es un titulo numerado a mano, no una lista
        if (p.numero && p.tipo != estilo::NORMAL) { p.prefijo = 0; p.numero = 0; }
        p.lista = p.prefijo > 0;
        p.formato = fin < texto.size() ? estilo::formato(estilos[fin]) : formatoFinal;
        // las listas tienen su propia sangria (la de la viñeta o el numero)
        if (p.lista) p.formato = estilo::formatoCon(estilo::alineacionDe(p.formato), estilo::interlineadoDe(p.formato), 0);
        if (p.fila) p.formato = estilo::alineacionDe(p.formato);   // en las celdas solo vale la alineacion
        p.alineacion = estilo::alineacionDe(p.formato);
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
    for (char c : t) {
        texto += c == estilo::CELDA ? ' ' : c;
        estilos += c == '\n' ? estilo::codigoSalto(parrafo, formatoFinal) : estilo::codigo(parrafo, bits);
    }
}

void DocTexto::agregarCelda() {
    texto += estilo::CELDA;
    estilos += estilo::codigo(estilo::NORMAL, 0);
}

void DocTexto::normalizar() {
    estilos.resize(texto.size(), estilo::codigo(estilo::NORMAL, 0));
    size_t i = 0;
    while (i < texto.size()) {
        size_t fin = texto.find('\n', i);
        if (fin == std::string::npos) fin = texto.size();
        int tipo = fin > i ? estilo::parrafo(estilos[i]) : estilo::NORMAL;
        for (size_t j = i; j < fin; j++) estilos[j] = estilo::conParrafo(estilos[j], tipo);
        if (fin < texto.size()) estilos[fin] = estilo::codigoSalto(tipo, estilo::formato(estilos[fin]));
        i = fin + 1;
    }
}

bool tablaDeTsv(const std::string& tsv, std::string& salida) {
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
    std::string r;
    for (size_t i = 0; i < filas.size(); i++) {
        if (i) r += '\n';
        for (size_t c = 0; c < columnas; c++) {
            if (c) r += estilo::CELDA;
            r += estilo::sinCeldas(filas[i][c]);
        }
    }
    salida = r;
    return true;
}
