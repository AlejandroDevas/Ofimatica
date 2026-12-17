#include "formula.h"
#include "plataforma.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>

// ---- Regional ------------------------------------------------------------------

Regional Regional::delSistema() {
    // Paises de habla hispana que usan punto decimal; el resto, coma.
    const char* vars[] = {"LC_ALL", "LC_NUMERIC", "LANG"};
    std::string loc;
    for (const char* v : vars) {
        const char* e = std::getenv(v);
        if (e && *e) { loc = e; break; }
    }
    Regional r;
    if (loc.size() >= 5 && (loc.compare(0, 3, "es_") == 0 || loc.compare(0, 3, "pt_") == 0 ||
                            loc.compare(0, 3, "fr_") == 0 || loc.compare(0, 3, "de_") == 0 ||
                            loc.compare(0, 3, "it_") == 0)) {
        std::string pais = loc.substr(3, 2);
        const char* conPunto[] = {"MX", "US", "PR", "GT", "HN", "SV", "NI", "PA", "DO", "CU"};
        r.comaDecimal = true;
        for (const char* p : conPunto) if (pais == p) r.comaDecimal = false;
    }
    return r;
}

// ---- Nombres de celda ------------------------------------------------------------

std::string Formula::nombreColumna(int col) {
    std::string s;
    for (int c = col + 1; c > 0; c = (c - 1) / 26) s.insert(s.begin(), static_cast<char>('A' + (c - 1) % 26));
    return s;
}

std::string Formula::nombreCelda(int fila, int col) { return nombreColumna(col) + std::to_string(fila + 1); }

// "B3", "$B$3", "ab12": true si es una celda dentro de los limites.
static bool leerRef(const std::string& s, Ref& r) {
    size_t i = 0;
    r.absCol = i < s.size() && s[i] == '$';
    if (r.absCol) i++;
    size_t ini = i;
    int col = 0;
    while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) {
        col = col * 26 + (std::toupper(static_cast<unsigned char>(s[i])) - 'A' + 1);
        if (++i - ini > 3) return false;
    }
    if (i == ini) return false;
    r.absFila = i < s.size() && s[i] == '$';
    if (r.absFila) i++;
    size_t dig = i;
    long long fila = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
        fila = fila * 10 + (s[i] - '0');
        if (++i - dig > 7) return false;
    }
    if (i == dig || i != s.size()) return false;
    r.col = col - 1;
    r.fila = static_cast<int>(fila) - 1;
    return r.fila >= 0 && r.col >= 0;   // los limites se revisan al evaluar (#REF!)
}

bool Formula::leerCelda(const std::string& s, int& fila, int& col) {
    Ref r;
    if (!leerRef(s, r) || r.fila >= MAX_FILAS || r.col >= MAX_COLUMNAS) return false;
    fila = r.fila;
    col = r.col;
    return true;
}

// ---- Funciones -------------------------------------------------------------------

namespace {

enum Funcion { F_SUMA, F_PROMEDIO, F_MAX, F_MIN, F_SI, F_Y, F_O, F_NO, F_CONTAR, F_CONTARA,
               F_REDONDEAR, F_ABS, F_HOY, F_CONCATENAR, F_LARGO, F_MAYUSC, F_MINUSC, F_RAIZ,
               F_ENTERO, F_PI, F_SUMARSI, F_CONTARSI, F_BUSCARV, F_SIERROR, F_FECHA, F_AHORA, F_DIA,
               F_MES, F_ANO, F_IZQUIERDA, F_DERECHA, F_EXTRAE, F_ESPACIOS, F_REDMAS, F_REDMENOS,
               F_DESCONOCIDA };

struct InfoFuncion { const char* es; const char* en; Funcion id; int minArgs, maxArgs; };
const InfoFuncion FUNCIONES[] = {
    {"SUMA", "SUM", F_SUMA, 1, 255},           {"PROMEDIO", "AVERAGE", F_PROMEDIO, 1, 255},
    {"MAX", "MAX", F_MAX, 1, 255},             {"MIN", "MIN", F_MIN, 1, 255},
    {"SI", "IF", F_SI, 2, 3},                  {"Y", "AND", F_Y, 1, 255},
    {"O", "OR", F_O, 1, 255},                  {"NO", "NOT", F_NO, 1, 1},
    {"CONTAR", "COUNT", F_CONTAR, 1, 255},     {"CONTARA", "COUNTA", F_CONTARA, 1, 255},
    {"REDONDEAR", "ROUND", F_REDONDEAR, 1, 2}, {"ABS", "ABS", F_ABS, 1, 1},
    {"HOY", "TODAY", F_HOY, 0, 0},             {"CONCATENAR", "CONCATENATE", F_CONCATENAR, 1, 255},
    {"LARGO", "LEN", F_LARGO, 1, 1},           {"MAYUSC", "UPPER", F_MAYUSC, 1, 1},
    {"MINUSC", "LOWER", F_MINUSC, 1, 1},       {"RAIZ", "SQRT", F_RAIZ, 1, 1},
    {"ENTERO", "INT", F_ENTERO, 1, 1},         {"PI", "PI", F_PI, 0, 0},
    {"SUMAR.SI", "SUMIF", F_SUMARSI, 2, 3},    {"CONTAR.SI", "COUNTIF", F_CONTARSI, 2, 2},
    {"BUSCARV", "VLOOKUP", F_BUSCARV, 3, 4},   {"SI.ERROR", "IFERROR", F_SIERROR, 2, 2},
    {"FECHA", "DATE", F_FECHA, 3, 3},          {"AHORA", "NOW", F_AHORA, 0, 0},
    {"DIA", "DAY", F_DIA, 1, 1},               {"MES", "MONTH", F_MES, 1, 1},
    {"A\xC3\x91O", "YEAR", F_ANO, 1, 1},        {"IZQUIERDA", "LEFT", F_IZQUIERDA, 1, 2},
    {"DERECHA", "RIGHT", F_DERECHA, 1, 2},     {"EXTRAE", "MID", F_EXTRAE, 3, 3},
    {"ESPACIOS", "TRIM", F_ESPACIOS, 1, 1},    {"REDONDEAR.MAS", "ROUNDUP", F_REDMAS, 1, 2},
    {"REDONDEAR.MENOS", "ROUNDDOWN", F_REDMENOS, 1, 2},
};

const InfoFuncion* buscarFuncion(const std::string& n) {
    for (const InfoFuncion& f : FUNCIONES) if (n == f.es || n == f.en) return &f;
    return nullptr;
}

// Mayusculas ASCII y tambien las letras acentuadas y la ñ (UTF-8, C3 A0..BE -> C3 80..9E).
std::string mayusculas(std::string s) {
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char d = static_cast<unsigned char>(s[i + 1]);
            if (d >= 0xA0 && d <= 0xBE && d != 0xB7) s[i + 1] = static_cast<char>(d - 0x20);
            i++;
        } else s[i] = static_cast<char>(std::toupper(c));
    }
    return s;
}

// double -> entero sin desbordar (los valores absurdos dan resultados absurdos, no fallos)
long long acotar(double x) {
    if (!(x == x)) return 0;
    return static_cast<long long>(std::max(-1e15, std::min(1e15, x)));
}

// Fecha civil <-> serial de hoja de calculo (dias desde 30/12/1899), sin time_t
// (funciona para cualquier año). Algoritmo de Howard Hinnant.
double serialDeFecha(long long y, long long m, long long d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long long dias1970 = era * 146097 + doe - 719468;
    return static_cast<double>(dias1970 + 25569);
}

void fechaDeSerial(double serial, long long& y, long long& m, long long& d) {
    long long z = acotar(std::floor(serial)) - 25569 + 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y = yoe + era * 400 + (m <= 2);
}

// Subcadena por caracteres (no bytes) de un texto UTF-8.
std::string subUtf8(const std::string& s, long long desde, long long cuantos) {
    std::string r;
    long long i = 0;
    for (size_t k = 0; k < s.size();) {
        size_t largo = 1;
        unsigned char c = static_cast<unsigned char>(s[k]);
        if (c >= 0xF0) largo = 4; else if (c >= 0xE0) largo = 3; else if (c >= 0xC0) largo = 2;
        if (i >= desde && i < desde + cuantos) r += s.substr(k, largo);
        k += largo;
        i++;
    }
    return r;
}

long long largoUtf8(const std::string& s) {
    long long n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n;
}

}  // namespace

// ---- Analizador (texto -> nodos) ------------------------------------------------

class Analizador {
public:
    Analizador(const std::string& s, const Regional& r, Formula& f) : s_(s), reg_(r), f_(f) {}

    void analizar() {
        int raiz = comparacion();
        saltar();
        if (!f_.error_.empty()) return;
        if (pos_ != s_.size()) { falla("Sobra algo al final de la fórmula"); return; }
        f_.raiz_ = raiz;
    }

private:
    const std::string& s_;
    Regional reg_;
    Formula& f_;
    size_t pos_ = 0;
    int nivel_ = 0;

    bool fin() const { return pos_ >= s_.size(); }
    char actual() const { return fin() ? '\0' : s_[pos_]; }
    void saltar() { while (!fin() && std::isspace(static_cast<unsigned char>(s_[pos_]))) pos_++; }
    int falla(const std::string& msg) { if (f_.error_.empty()) f_.error_ = msg; return agregar(Formula::Nodo::ERR); }

    int agregar(Formula::Nodo::Op op, int izq = -1, int der = -1) {
        Formula::Nodo n;
        n.op = op;
        n.izq = izq;
        n.der = der;
        f_.nodos_.push_back(n);
        return static_cast<int>(f_.nodos_.size()) - 1;
    }

    bool esSeparador(char c) const { return c == ';' || (c == ',' && !reg_.comaDecimal); }

    int comparacion() {
        int v = concatenacion();
        for (;;) {
            saltar();
            Formula::Nodo::Op op;
            if (s_.compare(pos_, 2, "<>") == 0) { op = Formula::Nodo::DISTINTO; pos_ += 2; }
            else if (s_.compare(pos_, 2, "<=") == 0) { op = Formula::Nodo::MENORIG; pos_ += 2; }
            else if (s_.compare(pos_, 2, ">=") == 0) { op = Formula::Nodo::MAYORIG; pos_ += 2; }
            else if (actual() == '<') { op = Formula::Nodo::MENOR; pos_++; }
            else if (actual() == '>') { op = Formula::Nodo::MAYOR; pos_++; }
            else if (actual() == '=') { op = Formula::Nodo::IGUAL; pos_++; }
            else return v;
            int d = concatenacion();
            v = agregar(op, v, d);
        }
    }

    int concatenacion() {
        int v = aditiva();
        for (;;) {
            saltar();
            if (actual() != '&') return v;
            pos_++;
            int d = aditiva();
            v = agregar(Formula::Nodo::CONCAT, v, d);
        }
    }

    int aditiva() {
        int v = multiplicativa();
        for (;;) {
            saltar();
            char c = actual();
            if (c != '+' && c != '-') return v;
            pos_++;
            int d = multiplicativa();
            v = agregar(c == '+' ? Formula::Nodo::SUMA : Formula::Nodo::RESTA, v, d);
        }
    }

    int multiplicativa() {
        int v = potencia();
        for (;;) {
            saltar();
            char c = actual();
            if (c != '*' && c != '/') return v;
            pos_++;
            int d = potencia();
            v = agregar(c == '*' ? Formula::Nodo::MULT : Formula::Nodo::DIV, v, d);
        }
    }

    int potencia() {
        int v = unaria();
        for (;;) {
            saltar();
            if (actual() != '^') return v;
            pos_++;
            int d = unaria();
            v = agregar(Formula::Nodo::POT, v, d);
        }
    }

    // Como en las hojas de calculo conocidas, el menos unario va antes que ^: =-2^2 es 4.
    int unaria() {
        saltar();
        if (actual() == '-') { pos_++; int v = unaria(); return agregar(Formula::Nodo::NEG, v); }
        if (actual() == '+') { pos_++; return unaria(); }
        int v = primaria();
        saltar();
        while (actual() == '%') { pos_++; v = agregar(Formula::Nodo::PCT, v); saltar(); }
        return v;
    }

    int primaria() {
        saltar();
        if (fin()) return falla("La fórmula está incompleta");
        if (++nivel_ > 100) return falla("Demasiados paréntesis anidados");
        int r = primariaSinNivel();
        nivel_--;
        return r;
    }

    int primariaSinNivel() {
        char c = actual();
        if (c == '(') {
            pos_++;
            int v = comparacion();
            saltar();
            if (actual() != ')') return falla("Falta cerrar un paréntesis");
            pos_++;
            return agregar(Formula::Nodo::PAREN, v);
        }
        if (c == '"') return textoLiteral();
        if (std::isdigit(static_cast<unsigned char>(c)) || c == reg_.decimal() || (c == '.' && !reg_.comaDecimal))
            return numero();
        if (c == '#') {   // un error escrito a mano o dejado por un desplazamiento: #REF!
            size_t ini = pos_;
            while (!fin() && (std::isalnum(static_cast<unsigned char>(actual())) || std::strchr("#/!?", actual()))) pos_++;
            int n = agregar(Formula::Nodo::ERR);
            f_.nodos_[n].txt = s_.substr(ini, pos_ - ini);
            return n;
        }
        if (c == '\'' || c == '$' || std::isalpha(static_cast<unsigned char>(c)) || c == '_') return nombre();
        return falla(std::string("No se esperaba «") + c + "»");
    }

    int textoLiteral() {
        pos_++;
        std::string t;
        for (;;) {
            if (fin()) return falla("Falta cerrar las comillas");
            char c = s_[pos_++];
            if (c == '"') {
                if (actual() == '"') { t += '"'; pos_++; continue; }
                break;
            }
            t += c;
        }
        int n = agregar(Formula::Nodo::TXT);
        f_.nodos_[n].txt = t;
        return n;
    }

    int numero() {
        std::string t;
        while (!fin() && std::isdigit(static_cast<unsigned char>(actual()))) t += s_[pos_++];
        if (!fin() && actual() == reg_.decimal()) {
            pos_++;
            t += '.';
            while (!fin() && std::isdigit(static_cast<unsigned char>(actual()))) t += s_[pos_++];
        }
        if (!fin() && (actual() == 'e' || actual() == 'E')) {
            size_t guardado = pos_;
            std::string exp = "e";
            pos_++;
            if (actual() == '+' || actual() == '-') exp += s_[pos_++];
            if (std::isdigit(static_cast<unsigned char>(actual()))) {
                while (!fin() && std::isdigit(static_cast<unsigned char>(actual()))) exp += s_[pos_++];
                t += exp;
            } else pos_ = guardado;
        }
        if (t.empty() || t == ".") return falla("Número mal escrito");
        int n = agregar(Formula::Nodo::NUM);
        f_.nodos_[n].num = std::strtod(t.c_str(), nullptr);
        return n;
    }

    // Lee "Hoja2!" o "'Mis datos'!" si lo hay.
    bool prefijoHoja(std::string& hoja) {
        size_t guardado = pos_;
        if (actual() == '\'') {
            pos_++;
            std::string n;
            for (;;) {
                if (fin()) { pos_ = guardado; return false; }
                char c = s_[pos_++];
                if (c == '\'') {
                    if (actual() == '\'') { n += '\''; pos_++; continue; }
                    break;
                }
                n += c;
            }
            if (actual() != '!') { pos_ = guardado; return false; }
            pos_++;
            hoja = n;
            return true;
        }
        size_t i = pos_;
        while (i < s_.size() && (std::isalnum(static_cast<unsigned char>(s_[i])) || s_[i] == '_' ||
                                 static_cast<unsigned char>(s_[i]) >= 0x80)) i++;
        if (i < s_.size() && s_[i] == '!' && i > pos_) {
            hoja = s_.substr(pos_, i - pos_);
            pos_ = i + 1;
            return true;
        }
        return false;
    }

    std::string palabra() {
        size_t ini = pos_;
        while (!fin() && (std::isalnum(static_cast<unsigned char>(actual())) || actual() == '$' ||
                          actual() == '_' || actual() == '.' || static_cast<unsigned char>(actual()) >= 0x80)) pos_++;
        return s_.substr(ini, pos_ - ini);
    }

    int nombre() {
        std::string hoja;
        bool conHoja = prefijoHoja(hoja);
        std::string id = palabra();
        if (id.empty()) return falla("Nombre vacío");
        saltar();
        if (!conHoja && actual() == '(') return funcion(mayusculas(id));
        Ref a;
        if (!leerRef(id, a)) {
            std::string m = mayusculas(id);
            if (!conHoja && (m == "VERDADERO" || m == "TRUE" || m == "FALSO" || m == "FALSE")) {
                int n = agregar(Formula::Nodo::LOG);
                f_.nodos_[n].num = (m == "VERDADERO" || m == "TRUE") ? 1 : 0;
                return n;
            }
            int n = agregar(Formula::Nodo::ERR);
            f_.nodos_[n].txt = "#NOMBRE?";
            return n;
        }
        a.hoja = hoja;
        if (actual() == ':') {
            pos_++;
            saltar();
            std::string hoja2;
            prefijoHoja(hoja2);   // "Hoja2!A1:Hoja2!B3" tambien vale
            std::string id2 = palabra();
            Ref b;
            if (!leerRef(id2, b)) return falla("Rango mal escrito");
            b.hoja = hoja;
            int n = agregar(Formula::Nodo::RANGO);
            f_.nodos_[n].a = a;
            f_.nodos_[n].b = b;
            return n;
        }
        int n = agregar(Formula::Nodo::REF);
        f_.nodos_[n].a = a;
        return n;
    }

    int funcion(const std::string& nombre) {
        pos_++;   // '('
        if (nombre == "VERDADERO" || nombre == "TRUE" || nombre == "FALSO" || nombre == "FALSE") {
            saltar();   // TRUE() de OpenFormula
            if (actual() != ')') return falla("VERDADERO() no lleva argumentos");
            pos_++;
            int n = agregar(Formula::Nodo::LOG);
            f_.nodos_[n].num = (nombre == "VERDADERO" || nombre == "TRUE") ? 1 : 0;
            return n;
        }
        std::vector<int> args;
        saltar();
        if (actual() == ')') pos_++;
        else {
            for (;;) {
                args.push_back(comparacion());
                if (!f_.error_.empty()) return -1;
                saltar();
                if (esSeparador(actual())) { pos_++; continue; }
                if (actual() == ')') { pos_++; break; }
                return falla("Falta «)» o un separador «" + std::string(1, reg_.separadorArgs()) + "» en " + nombre);
            }
        }
        int n = agregar(Formula::Nodo::FUNC);
        f_.nodos_[n].txt = nombre;
        f_.nodos_[n].args = args;
        return n;
    }
};

Formula Formula::compilar(const std::string& texto, const Regional& reg) {
    Formula f;
    Analizador(texto, reg, f).analizar();
    if (f.raiz_ < 0 && f.error_.empty()) f.error_ = "Fórmula vacía";
    return f;
}

// ---- Evaluador --------------------------------------------------------------------

namespace {

std::string numeroATexto(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.15g", v == 0 ? 0.0 : v);
    return buf;
}

// Valor de un rango dentro de una expresion (no en una funcion): solo vale de una celda.
bool comoNumero(const Valor& v, double& out, Valor& error) {
    switch (v.tipo) {
        case Valor::VACIO: out = 0; return true;
        case Valor::NUMERO: case Valor::LOGICO: out = v.num; return true;
        case Valor::ERROR: error = v; return false;
        case Valor::TEXTO: {
            char* fin = nullptr;
            out = std::strtod(v.txt.c_str(), &fin);
            if (!v.txt.empty() && fin && *fin == 0) return true;
            error = Valor::error("#VALOR!");
            return false;
        }
    }
    return false;
}

std::string comoTexto(const Valor& v) {
    switch (v.tipo) {
        case Valor::NUMERO: return numeroATexto(v.num);
        case Valor::LOGICO: return v.num ? "VERDADERO" : "FALSO";
        case Valor::TEXTO: return v.txt;
        default: return "";
    }
}

int comparar(const Valor& a, const Valor& b) {
    // numeros < texto < logicos, como en las hojas conocidas; vacio vale 0 o ""
    auto rango = [](const Valor& v) { return v.tipo == Valor::TEXTO ? 1 : (v.tipo == Valor::LOGICO ? 2 : 0); };
    Valor x = a, y = b;
    if (x.tipo == Valor::VACIO) { if (y.tipo == Valor::TEXTO) x = Valor::texto(""); else x = Valor::numero(0); }
    if (y.tipo == Valor::VACIO) { if (x.tipo == Valor::TEXTO) y = Valor::texto(""); else y = Valor::numero(0); }
    if (rango(x) != rango(y)) return rango(x) < rango(y) ? -1 : 1;
    if (x.tipo == Valor::TEXTO) {
        std::string p = mayusculas(x.txt), q = mayusculas(y.txt);
        return p < q ? -1 : (p > q ? 1 : 0);
    }
    return x.num < y.num ? -1 : (x.num > y.num ? 1 : 0);
}

// Criterio de SUMAR.SI / CONTAR.SI: ">5", "<>0", "=hola", "hola", 7.
bool cumple(const Valor& v, const Valor& criterio) {
    if (criterio.tipo != Valor::TEXTO) return comparar(v, criterio) == 0;
    std::string c = criterio.txt;
    int op = 0;   // 0 =, 1 <>, 2 <, 3 >, 4 <=, 5 >=
    if (c.compare(0, 2, "<>") == 0) { op = 1; c = c.substr(2); }
    else if (c.compare(0, 2, "<=") == 0) { op = 4; c = c.substr(2); }
    else if (c.compare(0, 2, ">=") == 0) { op = 5; c = c.substr(2); }
    else if (!c.empty() && c[0] == '<') { op = 2; c = c.substr(1); }
    else if (!c.empty() && c[0] == '>') { op = 3; c = c.substr(1); }
    else if (!c.empty() && c[0] == '=') { c = c.substr(1); }
    char* fin = nullptr;
    double n = std::strtod(c.c_str(), &fin);
    Valor ref = (!c.empty() && fin && *fin == 0) ? Valor::numero(n) : Valor::texto(c);
    if (v.tipo == Valor::VACIO && op == 0 && c.empty()) return true;
    if ((v.tipo == Valor::TEXTO) != (ref.tipo == Valor::TEXTO) && op != 1) return false;
    int r = comparar(v, ref);
    switch (op) {
        case 0: return r == 0;
        case 1: return r != 0;
        case 2: return r < 0;
        case 3: return r > 0;
        case 4: return r <= 0;
        default: return r >= 0;
    }
}

double hoy() {
    // dias desde el 30/12/1899 (la convencion de todas las hojas de calculo)
    time_t t = time(nullptr);
    tm lt;
    plataforma::tiempoLocal(t, lt);
    tm base{};
    base.tm_year = 70; base.tm_mon = 0; base.tm_mday = 1; base.tm_hour = 12;
    tm hoy{};
    hoy.tm_year = lt.tm_year; hoy.tm_mon = lt.tm_mon; hoy.tm_mday = lt.tm_mday; hoy.tm_hour = 12;
    double dias = std::floor(std::difftime(plataforma::desdeUtc(hoy), plataforma::desdeUtc(base)) / 86400.0 + 0.5);
    return dias + 25569;   // 1970-01-01
}

}  // namespace

class Evaluador {
public:
    Evaluador(const Formula& f, ContextoFormula& ctx, int hoja) : f_(f), ctx_(ctx), hoja_(hoja) {}

    Valor nodo(int i) {
        const Formula::Nodo& n = f_.nodos_[i];
        switch (n.op) {
            case Formula::Nodo::NUM: return Valor::numero(n.num);
            case Formula::Nodo::TXT: return Valor::texto(n.txt);
            case Formula::Nodo::LOG: return Valor::logico(n.num != 0);
            case Formula::Nodo::ERR: return Valor::error(n.txt.empty() ? "#ERROR!" : n.txt.c_str());
            case Formula::Nodo::PAREN: return nodo(n.izq);
            case Formula::Nodo::REF: {
                int h, f, c;
                if (!resolver(n.a, h, f, c)) return Valor::error("#REF!");
                Valor v = ctx_.valorCelda(h, f, c);
                return v;
            }
            case Formula::Nodo::RANGO: return Valor::error("#VALOR!");   // un rango suelto no es un valor
            case Formula::Nodo::NEG: {
                double x; Valor e;
                if (!comoNumero(nodo(n.izq), x, e)) return e;
                return Valor::numero(-x);
            }
            case Formula::Nodo::PCT: {
                double x; Valor e;
                if (!comoNumero(nodo(n.izq), x, e)) return e;
                return Valor::numero(x / 100);
            }
            case Formula::Nodo::CONCAT: {
                Valor a = nodo(n.izq);
                if (a.esError()) return a;
                Valor b = nodo(n.der);
                if (b.esError()) return b;
                return Valor::texto(comoTexto(a) + comoTexto(b));
            }
            case Formula::Nodo::FUNC: return funcion(n);
            default: break;
        }
        Valor a = nodo(n.izq);
        if (a.esError()) return a;
        Valor b = nodo(n.der);
        if (b.esError()) return b;
        if (n.op >= Formula::Nodo::IGUAL) {
            int r = comparar(a, b);
            switch (n.op) {
                case Formula::Nodo::IGUAL: return Valor::logico(r == 0);
                case Formula::Nodo::DISTINTO: return Valor::logico(r != 0);
                case Formula::Nodo::MENOR: return Valor::logico(r < 0);
                case Formula::Nodo::MAYOR: return Valor::logico(r > 0);
                case Formula::Nodo::MENORIG: return Valor::logico(r <= 0);
                default: return Valor::logico(r >= 0);
            }
        }
        double x, y;
        Valor e;
        if (!comoNumero(a, x, e) || !comoNumero(b, y, e)) return e;
        double r = 0;
        switch (n.op) {
            case Formula::Nodo::SUMA: r = x + y; break;
            case Formula::Nodo::RESTA: r = x - y; break;
            case Formula::Nodo::MULT: r = x * y; break;
            case Formula::Nodo::DIV:
                if (y == 0) return Valor::error("#DIV/0!");
                r = x / y;
                break;
            case Formula::Nodo::POT: r = std::pow(x, y); break;
            default: break;
        }
        if (!std::isfinite(r)) return Valor::error("#NUM!");
        return Valor::numero(r);
    }

private:
    const Formula& f_;
    ContextoFormula& ctx_;
    int hoja_;

    bool resolver(const Ref& r, int& h, int& f, int& c) const {
        h = r.hoja.empty() ? hoja_ : ctx_.indiceHoja(r.hoja, hoja_);
        f = r.fila;
        c = r.col;
        return h >= 0 && f >= 0 && c >= 0 && f < Formula::MAX_FILAS && c < Formula::MAX_COLUMNAS;
    }

    // Recorre los valores de un argumento: un rango da sus celdas no vacias, una
    // celda o expresion da un valor. directo=true si vino escrito como valor (no de celdas).
    bool valores(int arg, const std::function<void(const Valor&, bool directo)>& fn, Valor& error) {
        const Formula::Nodo& n = f_.nodos_[arg];
        if (n.op == Formula::Nodo::RANGO) {
            int h, f1, c1, h2, f2, c2;
            if (!resolver(n.a, h, f1, c1) || !resolver(n.b, h2, f2, c2)) { error = Valor::error("#REF!"); return false; }
            ctx_.recorrerRango(h, std::min(f1, f2), std::min(c1, c2), std::max(f1, f2), std::max(c1, c2),
                               [&](const Valor& v) { fn(v, false); });
            return true;
        }
        Valor v = nodo(arg);
        fn(v, n.op != Formula::Nodo::REF);
        return true;
    }

    Valor funcion(const Formula::Nodo& n) {
        const InfoFuncion* info = buscarFuncion(n.txt);
        if (!info) return Valor::error("#NOMBRE?");
        int na = static_cast<int>(n.args.size());
        if (na < info->minArgs || na > info->maxArgs) return Valor::error("#VALOR!");
        Valor err;
        bool hayError = false;
        auto arg = [&](int k) { return nodo(n.args[k]); };

        switch (info->id) {
            case F_SUMA: case F_PROMEDIO: case F_MAX: case F_MIN: case F_CONTAR: {
                double suma = 0, mx = -HUGE_VAL, mn = HUGE_VAL;
                long long cuenta = 0;
                for (int k = 0; k < na && !hayError; k++) {
                    if (!valores(n.args[k], [&](const Valor& v, bool directo) {
                            if (hayError) return;
                            double x;
                            if (v.tipo == Valor::ERROR) { err = v; hayError = true; return; }
                            if (v.tipo == Valor::NUMERO) x = v.num;
                            else if (directo && v.tipo == Valor::LOGICO) x = v.num;
                            else if (directo && v.tipo == Valor::TEXTO && info->id != F_CONTAR) {
                                Valor e;
                                if (!comoNumero(v, x, e)) { err = e; hayError = true; return; }
                            } else return;   // en rangos, el texto y lo vacio se ignoran
                            suma += x; cuenta++;
                            mx = std::max(mx, x); mn = std::min(mn, x);
                        }, err)) return err;
                }
                if (hayError) return err;
                switch (info->id) {
                    case F_SUMA: return Valor::numero(suma);
                    case F_PROMEDIO: return cuenta ? Valor::numero(suma / cuenta) : Valor::error("#DIV/0!");
                    case F_MAX: return Valor::numero(cuenta ? mx : 0);
                    case F_MIN: return Valor::numero(cuenta ? mn : 0);
                    default: return Valor::numero(static_cast<double>(cuenta));
                }
            }
            case F_CONTARA: {
                long long cuenta = 0;
                for (int k = 0; k < na; k++)
                    if (!valores(n.args[k], [&](const Valor& v, bool) { if (v.tipo != Valor::VACIO) cuenta++; }, err)) return err;
                return Valor::numero(static_cast<double>(cuenta));
            }
            case F_SI: {
                Valor c = arg(0);
                if (c.esError()) return c;
                double x; Valor e;
                if (!comoNumero(c, x, e)) return e;
                if (x != 0) return arg(1);
                return na > 2 ? arg(2) : Valor::logico(false);
            }
            case F_Y: case F_O: {
                bool resultado = info->id == F_Y;
                for (int k = 0; k < na && !hayError; k++) {
                    if (!valores(n.args[k], [&](const Valor& v, bool) {
                            if (hayError || v.tipo == Valor::VACIO || v.tipo == Valor::TEXTO) return;
                            if (v.tipo == Valor::ERROR) { err = v; hayError = true; return; }
                            bool b = v.num != 0;
                            resultado = info->id == F_Y ? (resultado && b) : (resultado || b);
                        }, err)) return err;
                }
                return hayError ? err : Valor::logico(resultado);
            }
            case F_NO: {
                double x; Valor e;
                if (!comoNumero(arg(0), x, e)) return e;
                return Valor::logico(x == 0);
            }
            case F_REDONDEAR: {
                double x, d = 0; Valor e;
                if (!comoNumero(arg(0), x, e)) return e;
                if (na > 1 && !comoNumero(arg(1), d, e)) return e;
                double m = std::pow(10.0, std::floor(d));
                double r = std::round(x * m) / m;
                return std::isfinite(r) ? Valor::numero(r) : Valor::error("#NUM!");
            }
            case F_ABS: case F_RAIZ: case F_ENTERO: {
                double x; Valor e;
                if (!comoNumero(arg(0), x, e)) return e;
                if (info->id == F_ABS) return Valor::numero(std::fabs(x));
                if (info->id == F_ENTERO) return Valor::numero(std::floor(x));
                if (x < 0) return Valor::error("#NUM!");
                return Valor::numero(std::sqrt(x));
            }
            case F_PI: return Valor::numero(M_PI);
            case F_HOY: return Valor::numero(hoy());
            case F_AHORA: {
                time_t t = time(nullptr);
                tm lt;
                plataforma::tiempoLocal(t, lt);
                return Valor::numero(serialDeFecha(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) +
                                     (lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec) / 86400.0);
            }
            case F_FECHA: {
                double a, m, d; Valor e;
                if (!comoNumero(arg(0), a, e) || !comoNumero(arg(1), m, e) || !comoNumero(arg(2), d, e)) return e;
                // los meses y dias de mas se pasan al siguiente, como en las hojas conocidas
                long long ai = acotar(a), mi = acotar(m) - 1;
                if (ai < 100) ai += 1900;
                ai += mi >= 0 ? mi / 12 : (mi - 11) / 12;
                mi = ((mi % 12) + 12) % 12;
                double r = serialDeFecha(ai, mi + 1, 1) + std::floor(d) - 1;
                if (r < 0) return Valor::error("#NUM!");
                return Valor::numero(r);
            }
            case F_DIA: case F_MES: case F_ANO: {
                double x; Valor e;
                if (!comoNumero(arg(0), x, e)) return e;
                if (x < 0) return Valor::error("#NUM!");
                long long y, m, d;
                fechaDeSerial(x, y, m, d);
                return Valor::numero(static_cast<double>(info->id == F_DIA ? d : info->id == F_MES ? m : y));
            }
            case F_SIERROR: {
                Valor v = arg(0);
                return v.esError() ? arg(1) : v;
            }
            case F_IZQUIERDA: case F_DERECHA: case F_EXTRAE: {
                Valor v = arg(0);
                if (v.esError()) return v;
                std::string t = comoTexto(v);
                double n = 1, ini = 1; Valor e;
                if (info->id == F_EXTRAE) {
                    if (!comoNumero(arg(1), ini, e) || !comoNumero(arg(2), n, e)) return e;
                    if (ini < 1) return Valor::error("#VALOR!");
                } else if (na > 1 && !comoNumero(arg(1), n, e)) return e;
                if (n < 0) return Valor::error("#VALOR!");
                long long largo = largoUtf8(t), cuantos = acotar(n);
                if (info->id == F_IZQUIERDA) return Valor::texto(subUtf8(t, 0, cuantos));
                if (info->id == F_DERECHA) return Valor::texto(subUtf8(t, std::max(0LL, largo - cuantos), cuantos));
                return Valor::texto(subUtf8(t, acotar(ini) - 1, cuantos));
            }
            case F_ESPACIOS: {
                Valor v = arg(0);
                if (v.esError()) return v;
                std::string t = comoTexto(v), r;
                for (char c : t) {
                    if (c == ' ' && (r.empty() || r.back() == ' ')) continue;
                    r += c;
                }
                while (!r.empty() && r.back() == ' ') r.pop_back();
                return Valor::texto(r);
            }
            case F_REDMAS: case F_REDMENOS: {
                double x, d = 0; Valor e;
                if (!comoNumero(arg(0), x, e)) return e;
                if (na > 1 && !comoNumero(arg(1), d, e)) return e;
                double m = std::pow(10.0, std::floor(d));
                double a = std::fabs(x) * m;
                a = info->id == F_REDMAS ? std::ceil(a - 1e-9) : std::floor(a + 1e-9);   // lejos o cerca del cero
                double r = std::copysign(a / m, x);
                return std::isfinite(r) ? Valor::numero(r) : Valor::error("#NUM!");
            }
            case F_BUSCARV: {
                Valor buscado = arg(0);
                if (buscado.esError()) return buscado;
                const Formula::Nodo& rango = f_.nodos_[n.args[1]];
                if (rango.op != Formula::Nodo::RANGO) return Valor::error("#VALOR!");
                int h, f1, c1, h2, f2, c2;
                if (!resolver(rango.a, h, f1, c1) || !resolver(rango.b, h2, f2, c2)) return Valor::error("#REF!");
                int fa = std::min(f1, f2), ca = std::min(c1, c2), fb = std::max(f1, f2), cb = std::max(c1, c2);
                double col; Valor e;
                if (!comoNumero(arg(2), col, e)) return e;
                if (col < 1) return Valor::error("#VALOR!");
                if (ca + static_cast<int>(col) - 1 > cb) return Valor::error("#REF!");
                bool aproximado = true;
                if (na > 3) {
                    double o;
                    if (!comoNumero(arg(3), o, e)) return e;
                    aproximado = o != 0;
                }
                int encontrada = -1;
                for (int f = fa; f <= fb; f++) {
                    Valor v = ctx_.valorCelda(h, f, ca);
                    if (v.tipo == Valor::VACIO) continue;
                    bool mismoTipo = (v.tipo == Valor::TEXTO) == (buscado.tipo == Valor::TEXTO);
                    int r = comparar(v, buscado);
                    if (!aproximado) { if (mismoTipo && r == 0) { encontrada = f; break; } }
                    else if (mismoTipo) {
                        if (r <= 0) encontrada = f;   // la ultima que no se pasa (datos ordenados)
                        else break;
                    }
                }
                if (encontrada < 0) return Valor::error("#N/A");
                Valor r = ctx_.valorCelda(h, encontrada, ca + static_cast<int>(col) - 1);
                return r.tipo == Valor::VACIO ? Valor::numero(0) : r;
            }
            case F_CONCATENAR: {
                std::string r;
                for (int k = 0; k < na && !hayError; k++)
                    if (!valores(n.args[k], [&](const Valor& v, bool) {
                            if (v.esError()) { err = v; hayError = true; return; }
                            r += comoTexto(v);
                        }, err)) return err;
                return hayError ? err : Valor::texto(r);
            }
            case F_LARGO: {
                Valor v = arg(0);
                if (v.esError()) return v;
                std::string t = comoTexto(v);
                long long n8 = 0;
                for (unsigned char ch : t) if ((ch & 0xC0) != 0x80) n8++;   // caracteres, no bytes
                return Valor::numero(static_cast<double>(n8));
            }
            case F_MAYUSC: case F_MINUSC: {
                Valor v = arg(0);
                if (v.esError()) return v;
                std::string t = comoTexto(v);
                for (char& ch : t) ch = static_cast<char>(info->id == F_MAYUSC ? std::toupper(static_cast<unsigned char>(ch))
                                                                             : std::tolower(static_cast<unsigned char>(ch)));
                return Valor::texto(t);
            }
            case F_SUMARSI: case F_CONTARSI: {
                const Formula::Nodo& rango = f_.nodos_[n.args[0]];
                if (rango.op != Formula::Nodo::RANGO && rango.op != Formula::Nodo::REF) return Valor::error("#VALOR!");
                Valor criterio = arg(1);
                if (criterio.esError()) return criterio;
                Ref a = rango.a, b = rango.op == Formula::Nodo::RANGO ? rango.b : rango.a;
                int h, f1, c1, h2, f2, c2;
                if (!resolver(a, h, f1, c1) || !resolver(b, h2, f2, c2)) return Valor::error("#REF!");
                int fa = std::min(f1, f2), ca = std::min(c1, c2), fb = std::max(f1, f2), cb = std::max(c1, c2);
                // rango a sumar: del mismo tamano, empezando en el tercer argumento
                int hs = h, fs = fa, cs = ca;
                if (info->id == F_SUMARSI && na > 2) {
                    const Formula::Nodo& s = f_.nodos_[n.args[2]];
                    if (s.op != Formula::Nodo::RANGO && s.op != Formula::Nodo::REF) return Valor::error("#VALOR!");
                    if (!resolver(s.a, hs, fs, cs)) return Valor::error("#REF!");
                }
                double suma = 0;
                long long cuenta = 0;
                for (int f = fa; f <= fb; f++)
                    for (int c = ca; c <= cb; c++) {
                        Valor v = ctx_.valorCelda(h, f, c);
                        if (!cumple(v, criterio)) continue;
                        cuenta++;
                        if (info->id == F_SUMARSI) {
                            Valor s = ctx_.valorCelda(hs, fs + (f - fa), cs + (c - ca));
                            if (s.esError()) return s;
                            if (s.tipo == Valor::NUMERO) suma += s.num;
                        }
                    }
                return info->id == F_SUMARSI ? Valor::numero(suma) : Valor::numero(static_cast<double>(cuenta));
            }
            default: break;
        }
        return Valor::error("#NOMBRE?");
    }
};

Valor Formula::evaluar(ContextoFormula& ctx, int hojaActual) const {
    if (!valida()) return Valor::error("#ERROR!");
    Valor v = Evaluador(*this, ctx, hojaActual).nodo(raiz_);
    if (v.tipo == Valor::VACIO) return Valor::numero(0);   // =A1 con A1 vacia da 0
    if (v.tipo == Valor::NUMERO && !std::isfinite(v.num)) return Valor::error("#NUM!");
    return v;
}

std::vector<Formula::Rango> Formula::referencias() const {
    std::vector<Rango> v;
    for (const Nodo& n : nodos_) {
        if (n.op == Nodo::REF) v.push_back({n.a.hoja, n.a.fila, n.a.col, n.a.fila, n.a.col});
        else if (n.op == Nodo::RANGO)
            v.push_back({n.a.hoja, std::min(n.a.fila, n.b.fila), std::min(n.a.col, n.b.col),
                         std::max(n.a.fila, n.b.fila), std::max(n.a.col, n.b.col)});
    }
    return v;
}

bool Formula::todoConocido() const {
    for (const Nodo& n : nodos_) {
        if (n.op == Nodo::FUNC && !buscarFuncion(n.txt)) return false;
        if (n.op == Nodo::ERR && n.txt == "#NOMBRE?") return false;
    }
    return true;
}

bool Formula::esFecha() const {
    return valida() && raiz_ >= 0 && nodos_[raiz_].op == Nodo::FUNC &&
           (nodos_[raiz_].txt == "HOY" || nodos_[raiz_].txt == "TODAY" || nodos_[raiz_].txt == "FECHA" ||
            nodos_[raiz_].txt == "DATE" || nodos_[raiz_].txt == "AHORA" || nodos_[raiz_].txt == "NOW");
}

// ---- Impresor (nodos -> texto) ------------------------------------------------------

class Impresor {
public:
    Impresor(const Formula& f, const Regional& r, bool of, int df = 0, int dc = 0)
        : f_(f), reg_(r), of_(of), df_(df), dc_(dc) {}

    std::string nodo(int i) {
        const Formula::Nodo& n = f_.nodos_[i];
        switch (n.op) {
            case Formula::Nodo::NUM: {
                std::string s = numeroATexto(n.num);
                if (!of_ && reg_.comaDecimal) std::replace(s.begin(), s.end(), '.', ',');
                return s;
            }
            case Formula::Nodo::TXT: {
                std::string s = "\"";
                for (char c : n.txt) { if (c == '"') s += '"'; s += c; }
                return s + "\"";
            }
            case Formula::Nodo::LOG:
                if (of_) return n.num ? "TRUE()" : "FALSE()";
                return n.num ? "VERDADERO" : "FALSO";
            case Formula::Nodo::ERR: return n.txt.empty() ? "#ERROR!" : n.txt;
            case Formula::Nodo::REF: return ref(n.a, nullptr);
            case Formula::Nodo::RANGO: return ref(n.a, &n.b);
            case Formula::Nodo::PAREN: return "(" + nodo(n.izq) + ")";
            case Formula::Nodo::NEG: return "-" + nodo(n.izq);
            case Formula::Nodo::PCT: return nodo(n.izq) + "%";
            case Formula::Nodo::FUNC: {
                const InfoFuncion* info = buscarFuncion(n.txt);
                std::string nombre = info ? (of_ ? info->en : info->es) : n.txt;
                if (of_ && info && info->id == F_SUMARSI) nombre = "SUMIF";
                if (of_ && info && info->id == F_CONTARSI) nombre = "COUNTIF";
                std::string s = nombre + "(";
                char sep = of_ ? ';' : reg_.separadorArgs();
                for (size_t k = 0; k < n.args.size(); k++) {
                    if (k) s += sep;
                    s += nodo(n.args[k]);
                }
                return s + ")";
            }
            default: break;
        }
        const char* op = "";
        switch (n.op) {
            case Formula::Nodo::SUMA: op = "+"; break;
            case Formula::Nodo::RESTA: op = "-"; break;
            case Formula::Nodo::MULT: op = "*"; break;
            case Formula::Nodo::DIV: op = "/"; break;
            case Formula::Nodo::POT: op = "^"; break;
            case Formula::Nodo::CONCAT: op = "&"; break;
            case Formula::Nodo::IGUAL: op = "="; break;
            case Formula::Nodo::DISTINTO: op = "<>"; break;
            case Formula::Nodo::MENOR: op = "<"; break;
            case Formula::Nodo::MAYOR: op = ">"; break;
            case Formula::Nodo::MENORIG: op = "<="; break;
            case Formula::Nodo::MAYORIG: op = ">="; break;
            default: break;
        }
        return nodo(n.izq) + op + nodo(n.der);
    }

private:
    const Formula& f_;
    Regional reg_;
    bool of_;
    int df_, dc_;

public:
    // insertar/eliminar filas o columnas (ver Formula::conEstructura)
    struct Estructura { bool activa = false, filas = true; int desde = 0, n = 0; std::string hoja; bool sinHojaEsEsa = false; };
    Estructura est;
    std::string renombrarDe, renombrarA;   // ver Formula::conHojaRenombrada

private:
    bool aplica(const Ref& r) const {
        if (r.hoja.empty()) return est.sinHojaEsEsa;
        return mayusculas(r.hoja) == mayusculas(est.hoja);
    }

    // Ajusta un tramo [a, b] de filas (o columnas). false si desaparece entero.
    bool ajustar(int& a, int& b) const {
        int p = est.desde, n = est.n;
        int limite = est.filas ? Formula::MAX_FILAS : Formula::MAX_COLUMNAS;
        if (n > 0) {
            if (a >= p) a += n;
            if (b >= p) b += n;
            if (a >= limite) return false;
            b = std::min(b, limite - 1);
            return true;
        }
        int q = p - n;   // se eliminan [p, q)
        int na = a < p ? a : (a >= q ? a + n : p);
        int nb = b < p ? b : (b >= q ? b + n : p - 1);
        if (na > nb) return false;
        a = na;
        b = nb;
        return true;
    }

    bool estructurar(Ref& a, Ref& b, bool rango) const {
        if (!aplica(a)) return true;
        int& x1 = est.filas ? a.fila : a.col;
        int& x2 = est.filas ? b.fila : b.col;
        if (!rango) { int y = x1; if (!ajustar(x1, y)) return false; return true; }
        int lo = std::min(x1, x2), hi = std::max(x1, x2);
        if (!ajustar(lo, hi)) return false;
        x1 = lo; x2 = hi;
        return true;
    }

    // Desplaza una referencia; false si queda fuera de la hoja.
    bool mover(const Ref& r, Ref& out) const {
        out = r;
        if (!r.absFila) out.fila += df_;
        if (!r.absCol) out.col += dc_;
        return out.fila >= 0 && out.col >= 0 && out.fila < Formula::MAX_FILAS && out.col < Formula::MAX_COLUMNAS;
    }

    static std::string celda(const Ref& r) {
        return (r.absCol ? "$" : "") + Formula::nombreColumna(r.col) + (r.absFila ? "$" : "") + std::to_string(r.fila + 1);
    }

    static std::string nombreHoja(const std::string& h) {
        bool simple = !h.empty() && !std::isdigit(static_cast<unsigned char>(h[0]));
        for (unsigned char c : h) if (!(std::isalnum(c) || c == '_' || c >= 0x80)) simple = false;
        if (simple) return h;
        std::string s = "'";
        for (char c : h) { if (c == '\'') s += '\''; s += c; }
        return s + "'";
    }

    std::string ref(const Ref& a0, const Ref* b0) {
        Ref a, b;
        if (!mover(a0, a) || (b0 && !mover(*b0, b))) return "#REF!";
        if (!renombrarDe.empty() && !a.hoja.empty() && mayusculas(a.hoja) == mayusculas(renombrarDe)) {
            a.hoja = renombrarA;
            if (b0) b.hoja = renombrarA;
        }
        if (est.activa) {
            Ref bb = b0 ? b : a;
            if (!estructurar(a, bb, b0 != nullptr)) return "#REF!";
            if (b0) b = bb;
        }
        if (of_) {
            std::string hoja = a.hoja.empty() ? "" : "$" + nombreHoja(a.hoja);
            std::string s = "[" + hoja + "." + celda(a);
            if (b0) s += ":" + hoja + "." + celda(b);
            return s + "]";
        }
        std::string s = a.hoja.empty() ? "" : nombreHoja(a.hoja) + "!";
        s += celda(a);
        if (b0) s += ":" + celda(b);
        return s;
    }
};

std::string Formula::texto(const Regional& reg) const {
    if (!valida()) return "";
    return Impresor(*this, reg, false).nodo(raiz_);
}

std::string Formula::conEstructura(bool filas, int desde, int n, const std::string& hoja, bool sinHojaEsEsa,
                                   const Regional& reg) const {
    if (!valida()) return "";
    Impresor imp(*this, reg, false);
    imp.est.activa = true;
    imp.est.filas = filas;
    imp.est.desde = desde;
    imp.est.n = n;
    imp.est.hoja = hoja;
    imp.est.sinHojaEsEsa = sinHojaEsEsa;
    return imp.nodo(raiz_);
}

std::string Formula::conHojaRenombrada(const std::string& viejo, const std::string& nuevo, const Regional& reg) const {
    if (!valida()) return "";
    Impresor imp(*this, reg, false);
    imp.renombrarDe = viejo;
    imp.renombrarA = nuevo;
    return imp.nodo(raiz_);
}

std::string Formula::desplazada(int df, int dc, const Regional& reg) const {
    if (!valida()) return "";
    return Impresor(*this, reg, false, df, dc).nodo(raiz_);
}

std::string Formula::openFormula() const {
    if (!valida()) return "";
    return "of:=" + Impresor(*this, Regional(), true).nodo(raiz_);
}

// OpenFormula -> nuestra sintaxis: [.A1] -> A1, [$Hoja2.A1:.B3] -> Hoja2!A1:B3,
// TRUE() -> VERDADERO. Separador ';' y punto decimal (Regional por defecto acepta ';').
Formula Formula::deOpenFormula(const std::string& of) {
    std::string s = of;
    if (s.compare(0, 3, "of:") == 0) s = s.substr(3);
    if (!s.empty() && s[0] == '=') s = s.substr(1);
    std::string r;
    bool enTexto = false;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c == '"') { enTexto = !enTexto; r += c; continue; }
        if (enTexto || c != '[') { r += c; continue; }
        size_t fin = s.find(']', i);
        if (fin == std::string::npos) { r += c; continue; }
        std::string dentro = s.substr(i + 1, fin - i - 1);
        i = fin;
        // cada extremo: [$]Hoja.Celda  o  .Celda
        std::string partes[2];
        size_t dos = std::string::npos;
        bool comilla = false;
        for (size_t k = 0; k < dentro.size(); k++) {
            if (dentro[k] == '\'') comilla = !comilla;
            if (dentro[k] == ':' && !comilla) { dos = k; break; }
        }
        partes[0] = dos == std::string::npos ? dentro : dentro.substr(0, dos);
        if (dos != std::string::npos) partes[1] = dentro.substr(dos + 1);
        for (int k = 0; k < 2; k++) {
            std::string& p = partes[k];
            if (p.empty()) continue;
            size_t punto = p.rfind('.');
            std::string hoja = punto == std::string::npos ? "" : p.substr(0, punto);
            std::string cel = punto == std::string::npos ? p : p.substr(punto + 1);
            if (!hoja.empty() && hoja[0] == '$') hoja = hoja.substr(1);
            if (k == 0 && !hoja.empty()) r += hoja + "!";
            if (k == 1) r += ":";
            r += cel;
        }
    }
    Formula f = compilar(r, Regional());
    return f;
}
