#include "pdf.h"
#include <zlib.h>
#include <utility>
#include <cmath>
#include <cstdio>
#include "archivo.h"

namespace pdf {

namespace {

struct Metricas {
    int asc, desc;
    short anchos[224];   // codigos 32..255
};

const Metricas METRICAS[12] = {
#include "metricas_pdf.inc"
};

const char* NOMBRES[12] = {"Helvetica", "Helvetica-Bold", "Helvetica-Oblique", "Helvetica-BoldOblique",
                           "Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique",
                           "Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic"};

int valida(int f) { return f >= 0 && f < 12 ? f : 0; }

std::string comprimir(const std::string& s) {
    uLongf n = compressBound(static_cast<uLong>(s.size()));
    std::string r(n, '\0');
    if (compress2(reinterpret_cast<Bytef*>(&r[0]), &n, reinterpret_cast<const Bytef*>(s.data()),
                  static_cast<uLong>(s.size()), 6) != Z_OK)
        return std::string();
    r.resize(n);
    return r;
}

}  // namespace

const char* nombreFuente(int f) { return NOMBRES[valida(f)]; }

unsigned char winAnsiDe(unsigned u) {
    if (u == '\t' || u == '\n' || u == '\r') return ' ';
    if (u < 32) return 0;
    if (u < 0x7F) return static_cast<unsigned char>(u);
    if (u >= 0xA0 && u <= 0xFF) return static_cast<unsigned char>(u);
    switch (u) {
        case 0x20AC: return 0x80; case 0x201A: return 0x82; case 0x0192: return 0x83;
        case 0x201E: return 0x84; case 0x2026: return 0x85; case 0x2020: return 0x86;
        case 0x2021: return 0x87; case 0x02C6: return 0x88; case 0x2030: return 0x89;
        case 0x0160: return 0x8A; case 0x2039: return 0x8B; case 0x0152: return 0x8C;
        case 0x017D: return 0x8E; case 0x2018: return 0x91; case 0x2019: return 0x92;
        case 0x201C: return 0x93; case 0x201D: return 0x94; case 0x2022: return 0x95;
        case 0x2013: return 0x96; case 0x2014: return 0x97; case 0x02DC: return 0x98;
        case 0x2122: return 0x99; case 0x0161: return 0x9A; case 0x203A: return 0x9B;
        case 0x0153: return 0x9C; case 0x017E: return 0x9E; case 0x0178: return 0x9F;
        // parecidos que si existen
        case 0x2010: case 0x2011: case 0x2212: return '-';
        case 0x2002: case 0x2003: case 0x2009: case 0x202F: case 0x2007: return ' ';
        case 0x25CF: case 0x2219: case 0x25E6: return 0x95;   // ● ∙ ◦ como viñeta
        default: return 0;
    }
}

std::string aWinAnsi(const std::string& t) {
    std::string r;
    r.reserve(t.size());
    for (size_t i = 0; i < t.size();) {
        unsigned char c = static_cast<unsigned char>(t[i]);
        size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        unsigned u = c;
        if (n > 1) {
            if (i + n > t.size()) { r += '?'; break; }
            u = c & (0x7F >> n);
            for (size_t k = 1; k < n; k++) u = (u << 6) | (static_cast<unsigned char>(t[i + k]) & 0x3F);
        } else if (c >= 0x80) {
            u = 0xFFFD;   // byte suelto: texto que no es UTF-8
        }
        i += n;
        if (u == 0xFE0F || u == 0x200B || u == 0x200D) continue;   // invisibles
        unsigned char w = winAnsiDe(u);
        r += w ? static_cast<char>(w) : '?';
    }
    return r;
}

double anchoCaracter(int f, unsigned char c, double tam) {
    if (c < 32) return 0;
    return METRICAS[valida(f)].anchos[c - 32] * tam / 1000.0;
}

double ancho(int f, const std::string& w, double tam) {
    const Metricas& m = METRICAS[valida(f)];
    long total = 0;
    for (unsigned char c : w)
        if (c >= 32) total += m.anchos[c - 32];
    return total * tam / 1000.0;
}

double ascendente(int f, double tam) { return METRICAS[valida(f)].asc * tam / 1000.0; }
double descendente(int f, double tam) { return -METRICAS[valida(f)].desc * tam / 1000.0; }

std::string num(double v) {
    if (!std::isfinite(v)) v = 0;
    long long m = std::llround(v * 1000);
    std::string r = m < 0 ? "-" : "";
    unsigned long long a = static_cast<unsigned long long>(m < 0 ? -m : m);
    r += std::to_string(a / 1000);
    unsigned long long d = a % 1000;
    if (d) {
        char b[5];
        std::snprintf(b, sizeof b, ".%03llu", d);
        std::string s = b;
        while (s.back() == '0') s.pop_back();
        r += s;
    }
    return r;
}

std::string cadena(const std::string& w) {
    std::string r = "(";
    for (unsigned char c : w) {
        if (c == '(' || c == ')' || c == '\\') { r += '\\'; r += static_cast<char>(c); }
        else if (c < 32 || c >= 127) {
            char b[6];
            std::snprintf(b, sizeof b, "\\%03o", c);
            r += b;
        } else r += static_cast<char>(c);
    }
    return r + ")";
}

// ---- Documento ------------------------------------------------------------------------

void Documento::pagina(double ancho, double alto) { paginas_.push_back({ancho, alto, std::string()}); }

void Documento::op(const std::string& s) {
    if (paginas_.empty()) pagina(612, 792);
    paginas_.back().contenido += s;
    paginas_.back().contenido += '\n';
}

void Documento::colorRelleno(int r, int g, int b) {
    op(num(r / 255.0) + " " + num(g / 255.0) + " " + num(b / 255.0) + " rg");
}

void Documento::colorTrazo(int r, int g, int b) {
    op(num(r / 255.0) + " " + num(g / 255.0) + " " + num(b / 255.0) + " RG");
}

std::string Documento::nombreFuenteUsada(int f) {
    f = valida(f);
    fuentes_[f] = true;
    return "F" + std::to_string(f);
}

void Documento::texto(double x, double y, int f, double tam, const std::string& w) {
    op("BT /" + nombreFuenteUsada(f) + " " + num(tam) + " Tf " + num(x) + " " + num(y) + " Td " + cadena(w) + " Tj ET");
}

std::string Documento::imagen(const std::vector<unsigned char>& px, int ancho, int alto, int canales,
                              const std::vector<unsigned char>& alfa) {
    Imagen im;
    im.ancho = ancho;
    im.alto = alto;
    im.canales = canales == 1 ? 1 : 3;
    im.datos = comprimir(std::string(px.begin(), px.end()));
    if (!alfa.empty()) im.alfa = comprimir(std::string(alfa.begin(), alfa.end()));
    imagenes_.push_back(std::move(im));
    return "Im" + std::to_string(imagenes_.size() - 1);
}

std::string Documento::bytes() const {
    // Numeros de objeto: 1 catalogo, 2 paginas, 3 recursos, 4 info; luego fuentes,
    // imagenes (y su mascara) y por cada pagina su objeto y su contenido.
    std::vector<std::string> objs(4);
    std::map<int, int> objFuente;
    for (const auto& f : fuentes_) {
        objFuente[f.first] = static_cast<int>(objs.size()) + 1;
        objs.push_back(std::string("<< /Type /Font /Subtype /Type1 /BaseFont /") + NOMBRES[f.first] +
                       " /Encoding /WinAnsiEncoding >>");
    }
    std::vector<int> objImagen;
    for (const Imagen& im : imagenes_) {
        int mascara = 0;
        if (!im.alfa.empty()) {
            mascara = static_cast<int>(objs.size()) + 1;
            objs.push_back("<< /Type /XObject /Subtype /Image /Width " + std::to_string(im.ancho) + " /Height " +
                           std::to_string(im.alto) + " /ColorSpace /DeviceGray /BitsPerComponent 8 /Filter /FlateDecode /Length " +
                           std::to_string(im.alfa.size()) + " >>\nstream\n" + im.alfa + "\nendstream");
        }
        objImagen.push_back(static_cast<int>(objs.size()) + 1);
        objs.push_back("<< /Type /XObject /Subtype /Image /Width " + std::to_string(im.ancho) + " /Height " +
                       std::to_string(im.alto) + " /ColorSpace " + (im.canales == 1 ? "/DeviceGray" : "/DeviceRGB") +
                       " /BitsPerComponent 8 /Filter /FlateDecode" +
                       (mascara ? " /SMask " + std::to_string(mascara) + " 0 R" : std::string()) + " /Length " +
                       std::to_string(im.datos.size()) + " >>\nstream\n" + im.datos + "\nendstream");
    }
    std::vector<Pagina> pags = paginas_;
    if (pags.empty()) pags.push_back({612, 792, std::string()});
    std::string kids;
    for (const Pagina& p : pags) {
        int nPag = static_cast<int>(objs.size()) + 1;
        std::string z = comprimir(p.contenido);
        kids += std::to_string(nPag) + " 0 R ";
        objs.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(p.ancho) + " " + num(p.alto) +
                       "] /Resources 3 0 R /Contents " + std::to_string(nPag + 1) + " 0 R >>");
        objs.push_back("<< /Filter /FlateDecode /Length " + std::to_string(z.size()) + " >>\nstream\n" + z + "\nendstream");
    }
    objs[0] = "<< /Type /Catalog /Pages 2 0 R >>";
    objs[1] = "<< /Type /Pages /Count " + std::to_string(pags.size()) + " /Kids [" + kids + "] >>";
    std::string rec = "<< /ProcSet [/PDF /Text /ImageB /ImageC] /Font <<";
    for (const auto& f : objFuente) rec += " /F" + std::to_string(f.first) + " " + std::to_string(f.second) + " 0 R";
    rec += " >> /XObject <<";
    for (size_t i = 0; i < objImagen.size(); i++)
        rec += " /Im" + std::to_string(i) + " " + std::to_string(objImagen[i]) + " 0 R";
    objs[2] = rec + " >> >>";
    std::string info = "<< /Producer (Mi Ofimatica)";
    if (!titulo.empty()) info += " /Title " + cadena(aWinAnsi(titulo));
    objs[3] = info + " >>";

    std::string r = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<size_t> pos;
    for (size_t i = 0; i < objs.size(); i++) {
        pos.push_back(r.size());
        r += std::to_string(i + 1) + " 0 obj\n" + objs[i] + "\nendobj\n";
    }
    size_t xref = r.size();
    r += "xref\n0 " + std::to_string(objs.size() + 1) + "\n0000000000 65535 f \n";
    for (size_t p : pos) {
        char b[24];
        std::snprintf(b, sizeof b, "%010zu 00000 n \n", p);
        r += b;
    }
    r += "trailer\n<< /Size " + std::to_string(objs.size() + 1) + " /Root 1 0 R /Info 4 0 R >>\nstartxref\n" +
         std::to_string(xref) + "\n%%EOF\n";
    return r;
}

bool Documento::guardar(const std::string& ruta, std::string& error) const {
    if (!archivo::escribir(ruta, bytes())) {
        error = "No se pudo escribir " + ruta;
        return false;
    }
    return true;
}

}  // namespace pdf
