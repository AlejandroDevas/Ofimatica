#include "utf8.h"

namespace utf8 {

namespace {

const unsigned long REEMPLAZO = 0xFFFD;

// Lee el caracter que empieza en s[i]: su largo en bytes, o 0 si la secuencia no
// es UTF-8 valido (byte suelto, incompleta, forma larga, sustituto, > U+10FFFF).
size_t leer(const std::string& s, size_t i, unsigned long& cp) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) { cp = c; return 1; }
    size_t largo;
    unsigned long minimo;
    if (c >= 0xC2 && c <= 0xDF) { largo = 2; cp = c & 0x1F; minimo = 0x80; }
    else if (c >= 0xE0 && c <= 0xEF) { largo = 3; cp = c & 0x0F; minimo = 0x800; }
    else if (c >= 0xF0 && c <= 0xF4) { largo = 4; cp = c & 0x07; minimo = 0x10000; }
    else return 0;
    if (i + largo > s.size()) return 0;
    for (size_t k = 1; k < largo; k++) {
        unsigned char d = static_cast<unsigned char>(s[i + k]);
        if ((d & 0xC0) != 0x80) return 0;
        cp = (cp << 6) | (d & 0x3F);
    }
    if (cp < minimo || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    return largo;
}

// Lo que no va en un documento ni en XML 1.0: controles (salvo tab, salto de
// linea y retorno), U+FFFE y U+FFFF.
bool prohibido(unsigned long cp) {
    return (cp < 0x20 && cp != '\t' && cp != '\n' && cp != '\r') || cp == 0xFFFE || cp == 0xFFFF;
}

void dos(std::string& s, size_t i, unsigned long cp) {   // reescribe un caracter de 2 bytes
    s[i] = static_cast<char>(0xC0 | (cp >> 6));
    s[i + 1] = static_cast<char>(0x80 | (cp & 0x3F));
}

// Mayuscula y minuscula de un caracter de 2 bytes (U+0080..U+07FF); el
// resultado tambien ocupa 2 bytes. Lo que no tiene pareja queda igual.
unsigned long aMayuscula(unsigned long cp) {
    if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) return cp - 0x20;
    if (cp == 0xFF) return 0x178;
    if (cp >= 0x100 && cp <= 0x17F) {
        if (cp == 0x130 || cp == 0x131 || cp == 0x138 || cp == 0x149 || cp == 0x178 || cp == 0x17F) return cp;
        bool imparEsMayuscula = (cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E);
        bool esMinuscula = imparEsMayuscula ? (cp % 2 == 0) : (cp % 2 == 1);
        return esMinuscula ? cp - 1 : cp;
    }
    if (cp >= 0x3B1 && cp <= 0x3C9 && cp != 0x3C2) return cp - 0x20;   // griego (la sigma final queda)
    if (cp >= 0x430 && cp <= 0x44F) return cp - 0x20;                  // cirilico
    if (cp >= 0x450 && cp <= 0x45F) return cp - 0x50;
    return cp;
}

unsigned long aMinuscula(unsigned long cp) {
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 0x20;
    if (cp == 0x178) return 0xFF;
    if (cp >= 0x100 && cp <= 0x17F) {
        if (cp == 0x130 || cp == 0x131 || cp == 0x138 || cp == 0x149 || cp == 0x17F) return cp;
        bool imparEsMayuscula = (cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E);
        bool esMayuscula = imparEsMayuscula ? (cp % 2 == 1) : (cp % 2 == 0);
        return esMayuscula ? cp + 1 : cp;
    }
    if (cp >= 0x391 && cp <= 0x3A9 && cp != 0x3A2) return cp + 0x20;
    if (cp >= 0x410 && cp <= 0x42F) return cp + 0x20;
    if (cp >= 0x400 && cp <= 0x40F) return cp + 0x50;
    return cp;
}

template <class F>
std::string cambiar(std::string s, F f) {
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            s[i] = static_cast<char>(f(c));
            i++;
            continue;
        }
        unsigned long cp;
        size_t n = leer(s, i, cp);
        if (n == 2) dos(s, i, f(cp));
        i += n ? n : 1;
    }
    return s;
}

unsigned long mayusculaAscii(unsigned long c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
unsigned long minusculaAscii(unsigned long c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

// Windows-1252, 0x80..0x9F (el resto coincide con Latin-1). 0 = sin asignar.
const unsigned short TABLA_CP1252[32] = {
    0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
    0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};

// Letra base de U+0100..U+017F, para ordenar sin tildes.
const char LATIN_A[] =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
static_assert(sizeof(LATIN_A) == 129, "una letra por caracter de U+0100 a U+017F");

std::string desdeUtf16(const std::string& b, size_t desde, bool bigEndian) {
    std::string out;
    out.reserve(b.size() / 2 + b.size() / 8);
    auto unidad = [&](size_t i) -> unsigned long {
        unsigned char x = static_cast<unsigned char>(b[i]), y = static_cast<unsigned char>(b[i + 1]);
        return bigEndian ? (x << 8 | y) : (y << 8 | x);
    };
    for (size_t i = desde; i + 1 < b.size(); i += 2) {
        unsigned long u = unidad(i);
        if (u >= 0xD800 && u <= 0xDBFF && i + 3 < b.size()) {
            unsigned long v = unidad(i + 2);
            if (v >= 0xDC00 && v <= 0xDFFF) {
                agregar(out, 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00));
                i += 2;
                continue;
            }
        }
        if (u >= 0xD800 && u <= 0xDFFF) u = REEMPLAZO;   // sustituto suelto
        agregar(out, u);
    }
    return out;
}

void unidad16(std::string& out, unsigned long u, bool bigEndian) {
    char a = static_cast<char>(u >> 8), b = static_cast<char>(u & 0xFF);
    if (bigEndian) { out += a; out += b; } else { out += b; out += a; }
}

}  // namespace

// ---- validar y convertir -------------------------------------------------------------

bool valido(const std::string& s) {
    unsigned long cp;
    for (size_t i = 0; i < s.size();) {
        if (static_cast<unsigned char>(s[i]) < 0x80) { i++; continue; }
        size_t n = leer(s, i, cp);
        if (!n) return false;
        i += n;
    }
    return true;
}

bool limpio(const std::string& s) {
    unsigned long cp;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0x20 && c < 0x80) { i++; continue; }
        size_t n = leer(s, i, cp);
        if (!n || prohibido(cp)) return false;
        i += n;
    }
    return true;
}

size_t copiarCaracter(const std::string& s, size_t i, std::string& out) {
    unsigned long cp;
    size_t n = leer(s, i, cp);
    if (!n) { agregar(out, REEMPLAZO); return 1; }
    if (!prohibido(cp)) out.append(s, i, n);
    return n;
}

std::string sanear(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    unsigned long cp;
    for (size_t i = 0; i < s.size();) {
        size_t n = leer(s, i, cp);
        if (!n) { agregar(out, REEMPLAZO); i++; continue; }
        if (!prohibido(cp)) out.append(s, i, n);
        i += n;
    }
    return out;
}

void agregar(std::string& out, unsigned long cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF) || prohibido(cp)) return;
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::string desdeCp1252(const std::string& bytes) {
    std::string out;
    out.reserve(bytes.size() + bytes.size() / 8);
    for (char ch : bytes) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x80) agregar(out, c);
        else if (c < 0xA0) agregar(out, TABLA_CP1252[c - 0x80] ? TABLA_CP1252[c - 0x80] : REEMPLAZO);
        else agregar(out, c);
    }
    return out;
}

std::string deArchivo(const std::string& b, Codificacion& cod) {
    auto empieza = [&](const char* p, size_t n) { return b.size() >= n && b.compare(0, n, p, n) == 0; };
    if (empieza("\xEF\xBB\xBF", 3)) { cod = UTF8_BOM; return sanear(b.substr(3)); }
    if (empieza("\xFF\xFE", 2)) { cod = UTF16LE; return desdeUtf16(b, 2, false); }
    if (empieza("\xFE\xFF", 2)) { cod = UTF16BE; return desdeUtf16(b, 2, true); }
    // UTF-16 sin BOM: en texto latino, la mitad de los bytes son ceros, todos del
    // mismo lado
    if (b.size() >= 4) {
        size_t pares = b.size() / 2, cerosPar = 0, cerosImpar = 0;
        for (size_t i = 0; i + 1 < b.size(); i += 2) { cerosPar += b[i] == 0; cerosImpar += b[i + 1] == 0; }
        if (cerosImpar * 10 > pares * 4 && cerosPar * 10 < pares) { cod = UTF16LE; return desdeUtf16(b, 0, false); }
        if (cerosPar * 10 > pares * 4 && cerosImpar * 10 < pares) { cod = UTF16BE; return desdeUtf16(b, 0, true); }
    }
    if (valido(b)) { cod = UTF8; return sanear(b); }
    cod = CP1252;
    return sanear(desdeCp1252(b));
}

std::string deArchivo(const std::string& bytes) {
    Codificacion c;
    return deArchivo(bytes, c);
}

std::string aArchivo(const std::string& t, Codificacion cod, bool& perdido) {
    perdido = false;
    if (cod == UTF8) return t;
    if (cod == UTF8_BOM) return "\xEF\xBB\xBF" + t;
    std::string out;
    unsigned long cp;
    if (cod == UTF16LE || cod == UTF16BE) {
        bool be = cod == UTF16BE;
        out.reserve(t.size() * 2 + 2);
        unidad16(out, 0xFEFF, be);
        for (size_t i = 0; i < t.size();) {
            size_t n = leer(t, i, cp);
            if (!n) { cp = REEMPLAZO; n = 1; }
            if (cp >= 0x10000) {
                cp -= 0x10000;
                unidad16(out, 0xD800 + (cp >> 10), be);
                unidad16(out, 0xDC00 + (cp & 0x3FF), be);
            } else unidad16(out, cp, be);
            i += n;
        }
        return out;
    }
    out.reserve(t.size());
    for (size_t i = 0; i < t.size();) {
        size_t n = leer(t, i, cp);
        if (!n) { cp = '?'; n = 1; perdido = true; }
        i += n;
        if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) { out += static_cast<char>(cp); continue; }
        int k = 0;
        while (k < 32 && TABLA_CP1252[k] != cp) k++;
        if (k < 32) out += static_cast<char>(0x80 + k);
        else { out += '?'; perdido = true; }
    }
    return out;
}

bool aSaltosUnix(std::string& s) {
    if (s.find('\r') == std::string::npos) return false;
    bool crlf = false;
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '\r') { out += s[i]; continue; }
        if (i + 1 < s.size() && s[i + 1] == '\n') { crlf = true; i++; }
        out += '\n';
    }
    s.swap(out);
    return crlf;
}

std::string aSaltosWindows(const std::string& s) {
    std::string out;
    out.reserve(s.size() + s.size() / 20);
    for (char c : s) {
        if (c == '\n') out += '\r';
        out += c;
    }
    return out;
}

// ---- mayusculas, comparar y ordenar --------------------------------------------------

std::string mayusculas(std::string s) {
    return cambiar(std::move(s), [](unsigned long cp) { return cp < 0x80 ? mayusculaAscii(cp) : aMayuscula(cp); });
}

std::string minusculas(std::string s) {
    return cambiar(std::move(s), [](unsigned long cp) { return cp < 0x80 ? minusculaAscii(cp) : aMinuscula(cp); });
}

bool igualesSinMayusculas(const std::string& a, const std::string& b) {
    return a.size() == b.size() && minusculas(a) == minusculas(b);
}

std::string claveOrden(const std::string& s) {
    std::string k;
    k.reserve(s.size());
    unsigned long cp;
    for (size_t i = 0; i < s.size();) {
        size_t n = leer(s, i, cp);
        if (!n) { k += '\xEF'; i++; continue; }   // byte suelto: despues de las letras
        i += n;
        if (cp < 0x80) { k += static_cast<char>(minusculaAscii(cp)); continue; }
        cp = aMinuscula(cp);
        if (cp == 0xF1) { k += "n\x7f"; continue; }   // ñ: despues de toda la n, antes de la o
        if (cp >= 0xDF && cp <= 0xFF) {
            static const char* const BASE[] = {"ss", "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e",
                                               "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", nullptr,
                                               "o", "u", "u", "u", "u", "y", "th", "y"};
            if (const char* b = BASE[cp - 0xDF]) { k += b; continue; }
        }
        if (cp >= 0x100 && cp <= 0x17F) {
            if (cp == 0x153) { k += "oe"; continue; }
            k += static_cast<char>(minusculaAscii(static_cast<unsigned char>(LATIN_A[cp - 0x100])));
            continue;
        }
        agregar(k, cp);   // otros alfabetos y signos: despues de las letras latinas
    }
    return k;
}

int comparar(const std::string& a, const std::string& b) {
    int r = claveOrden(a).compare(claveOrden(b));
    if (r == 0) r = mayusculas(a).compare(mayusculas(b));
    return r < 0 ? -1 : (r > 0 ? 1 : 0);
}

}  // namespace utf8
