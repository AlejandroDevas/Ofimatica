#include "hoja.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

struct ErrorFormula { std::string msg; };

[[noreturn]] void fallar(const char* msg) { throw ErrorFormula{msg}; }

const std::string vacia;

// Interpreta un identificador como referencia de celda.
// 0 = referencia valida, 1 = tiene forma de referencia pero fuera de la hoja, 2 = no es referencia.
int leerRef(const std::string& id, int& fila, int& col) {
    size_t i = 0;
    while (i < id.size() && std::isalpha(static_cast<unsigned char>(id[i]))) i++;
    size_t letras = i;
    if (letras == 0 || i == id.size()) return 2;
    size_t j = i;
    while (j < id.size() && std::isdigit(static_cast<unsigned char>(id[j]))) j++;
    if (j != id.size()) return 2;
    if (letras > 1 || id.size() - i > 6) return 1;
    col = std::toupper(static_cast<unsigned char>(id[0])) - 'A';
    fila = std::atoi(id.c_str() + i) - 1;
    if (col < 0 || col >= Hoja::COLUMNAS || fila < 0 || fila >= Hoja::FILAS) return 1;
    return 0;
}

std::string mayusculas(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Evaluador recursivo de formulas: + - * /, parentesis, numeros, celdas y funciones.
class Analizador {
public:
    Analizador(const Hoja& hoja, const std::string& s, size_t pos) : hoja_(hoja), s_(s), pos_(pos) {}

    double evaluar() {
        double v = expr();
        saltar();
        if (pos_ != s_.size()) fallar("#ERROR!");
        return comprobar(v);
    }

private:
    const Hoja& hoja_;
    const std::string& s_;
    size_t pos_;
    int nivel_ = 0;

    bool fin() const { return pos_ >= s_.size(); }
    char actual() const { return fin() ? '\0' : s_[pos_]; }
    void saltar() { while (!fin() && std::isspace(static_cast<unsigned char>(s_[pos_]))) pos_++; }
    static double comprobar(double v) { if (!std::isfinite(v)) fallar("#NUM!"); return v; }

    struct Nivel {   // limita la profundidad de parentesis anidados
        Analizador& a;
        explicit Nivel(Analizador& x) : a(x) { if (++a.nivel_ > 100) fallar("#ERROR!"); }
        ~Nivel() { --a.nivel_; }
    };

    double expr() {
        Nivel n(*this);
        double v = termino();
        for (;;) {
            saltar();
            char c = actual();
            if (c == '+') { pos_++; v += termino(); }
            else if (c == '-') { pos_++; v -= termino(); }
            else return comprobar(v);
        }
    }

    double termino() {
        double v = factor();
        for (;;) {
            saltar();
            char c = actual();
            if (c == '*') { pos_++; v *= factor(); }
            else if (c == '/') {
                pos_++;
                double d = factor();
                if (d == 0) fallar("#DIV/0!");
                v /= d;
            } else return comprobar(v);
        }
    }

    double factor() {
        saltar();
        char c = actual();
        if (c == '-') { pos_++; return -factor(); }
        if (c == '+') { pos_++; return factor(); }
        return primario();
    }

    double primario() {
        saltar();
        if (fin()) fallar("#ERROR!");
        char c = actual();
        if (c == '(') {
            pos_++;
            double v = expr();
            saltar();
            if (actual() != ')') fallar("#ERROR!");
            pos_++;
            return v;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') return numero();
        if (std::isalpha(static_cast<unsigned char>(c))) {
            std::string id = identificador();
            saltar();
            if (actual() == '(') { pos_++; return funcion(mayusculas(id)); }
            int f, col;
            int r = leerRef(id, f, col);
            if (r == 1) fallar("#REF!");
            if (r == 2) fallar("#NOMBRE?");
            saltar();
            if (actual() == ':') fallar("#ERROR!");   // un rango solo vale dentro de una funcion
            return numeroDeCelda(f, col);
        }
        fallar("#ERROR!");
    }

    std::string identificador() {
        size_t ini = pos_;
        while (!fin() && (std::isalnum(static_cast<unsigned char>(s_[pos_])) || s_[pos_] == '_')) pos_++;
        return s_.substr(ini, pos_ - ini);
    }

    double numero() {
        size_t ini = pos_;
        bool digitos = false;
        while (std::isdigit(static_cast<unsigned char>(actual()))) { pos_++; digitos = true; }
        if (actual() == '.') {
            pos_++;
            while (std::isdigit(static_cast<unsigned char>(actual()))) { pos_++; digitos = true; }
        }
        if (!digitos) fallar("#ERROR!");
        return std::strtod(s_.substr(ini, pos_ - ini).c_str(), nullptr);
    }

    double numeroDeCelda(int f, int c) {
        Valor v = hoja_.valor(f, c);
        switch (v.tipo) {
            case Valor::ERROR:  fallar(v.txt.c_str());
            case Valor::VACIO:  return 0;
            case Valor::NUMERO: return v.num;
            case Valor::TEXTO:  break;
        }
        fallar("#VALOR!");
    }

    // Lee un argumento de funcion: rango (A1:B3), celda suelta (A1) o expresion.
    void argumento(std::vector<double>& nums) {
        saltar();
        size_t inicio = pos_;
        if (std::isalpha(static_cast<unsigned char>(actual()))) {
            std::string a = identificador();
            int f1, c1, f2, c2;
            int r1 = leerRef(a, f1, c1);
            if (r1 != 2) {
                saltar();
                bool rango = false;
                int r2 = 0;
                if (actual() == ':') {
                    pos_++;
                    saltar();
                    std::string b = identificador();
                    r2 = leerRef(b, f2, c2);
                    rango = (r2 != 2);
                    if (!rango) fallar("#ERROR!");
                    saltar();
                }
                char sig = actual();
                if (sig == ',' || sig == ';' || sig == ')') {
                    if (r1 == 1 || (rango && r2 == 1)) fallar("#REF!");
                    if (!rango) { f2 = f1; c2 = c1; }
                    for (int f = std::min(f1, f2); f <= std::max(f1, f2); f++)
                        for (int c = std::min(c1, c2); c <= std::max(c1, c2); c++) {
                            Valor v = hoja_.valor(f, c);
                            if (v.tipo == Valor::ERROR) fallar(v.txt.c_str());
                            if (v.tipo == Valor::NUMERO) nums.push_back(v.num);   // texto y vacias se ignoran
                        }
                    return;
                }
            }
        }
        pos_ = inicio;               // no era rango ni celda sola: es una expresion
        nums.push_back(expr());
    }

    double funcion(const std::string& nombre) {
        enum { SUMA, PROMEDIO, MAXIMO, MINIMO } cual;
        if (nombre == "SUMA" || nombre == "SUM") cual = SUMA;
        else if (nombre == "PROMEDIO" || nombre == "AVERAGE") cual = PROMEDIO;
        else if (nombre == "MAX") cual = MAXIMO;
        else if (nombre == "MIN") cual = MINIMO;
        else fallar("#NOMBRE?");

        std::vector<double> nums;
        saltar();
        if (actual() == ')') {
            pos_++;
        } else {
            for (;;) {
                argumento(nums);
                saltar();
                char c = actual();
                if (c == ',' || c == ';') { pos_++; continue; }
                if (c == ')') { pos_++; break; }
                fallar("#ERROR!");
            }
        }

        double r = 0;
        switch (cual) {
            case SUMA:
                for (double n : nums) r += n;
                break;
            case PROMEDIO:
                if (nums.empty()) fallar("#DIV/0!");
                for (double n : nums) r += n;
                r /= nums.size();
                break;
            case MAXIMO: if (!nums.empty()) r = *std::max_element(nums.begin(), nums.end()); break;
            case MINIMO: if (!nums.empty()) r = *std::min_element(nums.begin(), nums.end()); break;
        }
        return comprobar(r);
    }
};

std::string escaparCsv(const std::string& s) {
    if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
    std::string r = "\"";
    for (char c : s) { if (c == '"') r += '"'; r += c; }
    return r + "\"";
}

}  // namespace

// ---- Hoja ------------------------------------------------------------------

Hoja::Hoja()
    : celdas_(FILAS * COLUMNAS), cache_(FILAS * COLUMNAS), estado_(FILAS * COLUMNAS, 0), profundidad_(0) {}

const std::string& Hoja::crudo(int fila, int col) const {
    if (fila < 0 || fila >= FILAS || col < 0 || col >= COLUMNAS) return vacia;
    return celdas_[indice(fila, col)];
}

void Hoja::poner(int fila, int col, const std::string& texto) {
    if (fila < 0 || fila >= FILAS || col < 0 || col >= COLUMNAS) return;
    celdas_[indice(fila, col)] = texto;
    invalidar();
}

void Hoja::vaciar() {
    for (std::string& c : celdas_) c.clear();
    invalidar();
}

void Hoja::invalidar() {
    std::fill(estado_.begin(), estado_.end(), 0);
}

Valor Hoja::valor(int fila, int col) const {
    if (fila < 0 || fila >= FILAS || col < 0 || col >= COLUMNAS) {
        Valor v; v.tipo = Valor::ERROR; v.txt = "#REF!"; return v;
    }
    int i = indice(fila, col);
    if (estado_[i] == 2) return cache_[i];
    if (estado_[i] == 1) throw ErrorFormula{"#CICLO!"};   // la celda se referencia a si misma

    estado_[i] = 1;
    Valor v;
    if (++profundidad_ > 2000) {   // cadena de dependencias absurdamente larga: evita agotar la pila
        v.tipo = Valor::ERROR; v.txt = "#ERROR!";
    } else {
        try {
            v = calcular(fila, col);
        } catch (const ErrorFormula& e) {
            v = Valor(); v.tipo = Valor::ERROR; v.txt = e.msg;
        }
    }
    --profundidad_;
    estado_[i] = 2;
    cache_[i] = v;
    return v;
}

Valor Hoja::calcular(int fila, int col) const {
    const std::string& s = celdas_[indice(fila, col)];
    Valor v;
    if (s.empty()) return v;
    if (s[0] == '=') {
        v.tipo = Valor::NUMERO;
        v.num = Analizador(*this, s, 1).evaluar();
        return v;
    }
    double d;
    if (esNumero(s, d)) { v.tipo = Valor::NUMERO; v.num = d; }
    else { v.tipo = Valor::TEXTO; v.txt = s; }
    return v;
}

std::string Hoja::mostrar(int fila, int col) const {
    Valor v = valor(fila, col);
    switch (v.tipo) {
        case Valor::VACIO: return "";
        case Valor::TEXTO:
        case Valor::ERROR: return v.txt;
        case Valor::NUMERO: break;
    }
    const std::string& s = crudo(fila, col);
    if (s[0] != '=') return s;           // numero escrito a mano: se ve tal cual lo escribio
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.10g", v.num == 0 ? 0.0 : v.num);
    return buf;
}

std::string Hoja::nombreCelda(int fila, int col) {
    return std::string(1, static_cast<char>('A' + col)) + std::to_string(fila + 1);
}

bool Hoja::esNumero(const std::string& texto, double& out) {
    size_t a = texto.find_first_not_of(" \t");
    if (a == std::string::npos) return false;
    size_t b = texto.find_last_not_of(" \t");
    std::string s = texto.substr(a, b - a + 1);
    if (s.find_first_not_of("0123456789+-.eE") != std::string::npos) return false;   // descarta nan, inf, 0x..
    char* fin = nullptr;
    double d = std::strtod(s.c_str(), &fin);
    if (fin != s.c_str() + s.size() || !std::isfinite(d)) return false;
    out = d;
    return true;
}

// ---- CSV -------------------------------------------------------------------

std::string Hoja::aCsv() const {
    int maxF = -1, maxC = -1;
    for (int f = 0; f < FILAS; f++)
        for (int c = 0; c < COLUMNAS; c++)
            if (!celdas_[indice(f, c)].empty()) { maxF = std::max(maxF, f); maxC = std::max(maxC, c); }

    std::string out;
    for (int f = 0; f <= maxF; f++) {
        for (int c = 0; c <= maxC; c++) {
            if (c > 0) out += ',';
            out += escaparCsv(celdas_[indice(f, c)]);
        }
        out += '\n';
    }
    return out;
}

int Hoja::deCsv(const std::string& csv) {
    vaciar();
    int descartadas = 0;
    int f = 0, c = 0;
    std::string campo;
    bool comillas = false;

    auto cerrarCampo = [&]() {
        if (!campo.empty()) {
            if (f < FILAS && c < COLUMNAS) celdas_[indice(f, c)] = campo;
            else descartadas++;
        }
        campo.clear();
        c++;
    };
    auto cerrarFila = [&]() { cerrarCampo(); f++; c = 0; };

    size_t i = 0;
    if (csv.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;   // BOM de UTF-8 (lo agrega Excel)
    for (; i < csv.size(); i++) {
        char ch = csv[i];
        if (comillas) {
            if (ch == '"') {
                if (i + 1 < csv.size() && csv[i + 1] == '"') { campo += '"'; i++; }
                else comillas = false;
            } else campo += ch;
        } else if (ch == '"' && campo.empty()) {
            comillas = true;
        } else if (ch == ',') {
            cerrarCampo();
        } else if (ch == '\r') {
            if (i + 1 < csv.size() && csv[i + 1] == '\n') i++;
            cerrarFila();
        } else if (ch == '\n') {
            cerrarFila();
        } else {
            campo += ch;
        }
    }
    if (!campo.empty() || c > 0) cerrarFila();   // ultima linea sin salto de linea

    invalidar();
    return descartadas;
}
