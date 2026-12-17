#include "impresion.h"
#include <FL/Fl_PDF_File_Surface.H>
#include <FL/Fl_Printer.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <unordered_map>
#include <vector>

namespace impresion {

namespace {

const int MARGEN = 50;            // puntos, ademas del margen no imprimible del dispositivo
const int TAMANO_BASE = 11;
const int SANGRIA_LISTA = 18;

struct Segmento { std::string texto; Fl_Font fuente; int tamano; bool subrayado; int x; int ancho; };
struct Linea { std::vector<Segmento> segs; int alto = 0; int base = 0; int espacioAntes = 0; };

int tamanoDe(int tipo) {
    switch (tipo) {
        case estilo::TITULO1: return 20;
        case estilo::TITULO2: return 16;
        case estilo::TITULO3: return 13;
        default: return TAMANO_BASE;
    }
}

Fl_Font fuenteDe(Fl_Font familia, int bits, int tipo) {
    int b = bits & (estilo::NEGRITA | estilo::CURSIVA);
    if (tipo != estilo::NORMAL) b |= estilo::NEGRITA;   // los titulos van en negrita
    return familia + b;   // FLTK: base, +1 negrita, +2 cursiva, +3 ambas
}

// Medir texto con pango es caro (~0.2 ms por llamada en el C-60) y en un
// documento las mismas palabras se repiten mucho: se guarda cada medida.
class Medidas {
public:
    int ancho(Fl_Font f, int tamano, const std::string& s) {
        std::string clave = std::to_string(f) + "/" + std::to_string(tamano) + "/" + s;
        auto it = cache_.find(clave);
        if (it != cache_.end()) return it->second;
        fl_font(f, tamano);
        int w = static_cast<int>(fl_width(s.c_str(), static_cast<int>(s.size())) + 0.5);
        cache_.emplace(std::move(clave), w);
        return w;
    }
private:
    std::unordered_map<std::string, int> cache_;
};

// Arma las lineas que caben en "ancho" puntos (corte por palabras).
std::vector<Linea> maquetar(const DocTexto& doc, Fl_Font familia, int ancho) {
    std::vector<Linea> lineas;
    Medidas m;
    for (const DocTexto::Parrafo& p : doc.parrafos()) {
        int tamano = tamanoDe(p.tipo);
        int alto = static_cast<int>(tamano * 1.3);
        Linea actual;
        actual.espacioAntes = lineas.empty() ? 0 : (p.tipo != estilo::NORMAL ? 12 : (p.lista ? 1 : 5));
        int x = 0, sangria = 0;
        size_t ini = p.inicio;
        if (p.lista) {
            fl_font(familia, tamano);
            actual.segs.push_back({"\xE2\x80\xA2", familia, tamano, false, 4, 0});
            ini += estilo::LARGO_VINETA;
            x = sangria = SANGRIA_LISTA;
        }
        auto cerrar = [&]() {
            // juntar palabras seguidas con el mismo formato: dibujar es lo caro
            std::vector<Segmento> juntos;
            for (Segmento& sg : actual.segs) {
                if (!juntos.empty()) {
                    Segmento& u = juntos.back();
                    if (u.fuente == sg.fuente && u.tamano == sg.tamano && u.subrayado == sg.subrayado &&
                        u.x + u.ancho == sg.x) {
                        u.texto += sg.texto;
                        u.ancho += sg.ancho;
                        continue;
                    }
                }
                juntos.push_back(std::move(sg));
            }
            actual.segs = std::move(juntos);
            actual.alto = alto;
            actual.base = static_cast<int>(tamano * 1.0);
            lineas.push_back(actual);
            actual = Linea();
            x = sangria;
        };
        for (const DocTexto::Tramo& t : doc.tramos(ini, p.fin)) {
            Fl_Font f = fuenteDe(familia, t.bits, p.tipo);
            std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
            for (char& c : s) if (c == '\t') c = ' ';
            // palabras con su espacio final
            size_t i = 0;
            while (i < s.size()) {
                size_t fin = s.find(' ', i);
                fin = (fin == std::string::npos) ? s.size() : fin + 1;
                std::string palabra = s.substr(i, fin - i);
                i = fin;
                int w = m.ancho(f, tamano, palabra);
                if (x + w > ancho && x > sangria) cerrar();
                // palabra mas larga que la linea: se parte a la fuerza
                while (w > ancho - sangria && palabra.size() > 1) {
                    fl_font(f, tamano);
                    size_t corte = palabra.size();
                    while (corte > 1 && fl_width(palabra.c_str(), static_cast<int>(corte)) > ancho - x) corte--;
                    while (corte > 1 && (palabra[corte] & 0xC0) == 0x80) corte--;   // no partir un caracter UTF-8
                    actual.segs.push_back({palabra.substr(0, corte), f, tamano, (t.bits & estilo::SUBRAYADO) != 0, x,
                                           m.ancho(f, tamano, palabra.substr(0, corte))});
                    cerrar();
                    palabra = palabra.substr(corte);
                    w = m.ancho(f, tamano, palabra);
                }
                actual.segs.push_back({palabra, f, tamano, (t.bits & estilo::SUBRAYADO) != 0, x, w});
                x += w;
            }
        }
        cerrar();
    }
    return lineas;
}

void dibujarPaginas(const std::vector<Linea>& lineas, Fl_Paged_Device& dev, int ancho, int alto) {
    size_t i = 0;
    int pagina = 0;
    while (i < lineas.size()) {
        dev.begin_page();
        pagina++;
        dev.origin(MARGEN, MARGEN);
        fl_color(FL_BLACK);
        int y = 0;
        bool primera = true;
        while (i < lineas.size()) {
            const Linea& l = lineas[i];
            int antes = primera ? 0 : l.espacioAntes;
            if (!primera && y + antes + l.alto > alto - 20) break;   // 20 pt para el numero de pagina
            y += antes;
            for (const Segmento& s : l.segs) {
                fl_font(s.fuente, s.tamano);
                // sin el espacio final, para que el subrayado no lo cubra
                std::string t = s.texto;
                while (!t.empty() && t.back() == ' ') t.pop_back();
                fl_draw(t.c_str(), s.x, y + l.base);
                if (s.subrayado && !t.empty()) {
                    int w = static_cast<int>(fl_width(t.c_str()));
                    fl_line(s.x, y + l.base + 2, s.x + w, y + l.base + 2);
                }
            }
            y += l.alto;
            primera = false;
            i++;
        }
        fl_font(FL_HELVETICA, 9);
        std::string num = std::to_string(pagina);
        fl_draw(num.c_str(), (ancho - static_cast<int>(fl_width(num.c_str()))) / 2, alto - 4);
        dev.end_page();
    }
}

void imprimirEn(const DocTexto& doc, Fl_Font familia, Fl_Paged_Device& dev) {
    int w, h;
    dev.printable_rect(&w, &h);
    int ancho = w - 2 * MARGEN, alto = h - 2 * MARGEN;
    std::vector<Linea> lineas = maquetar(doc, familia, ancho);
    if (lineas.empty()) lineas.push_back(Linea());
    dibujarPaginas(lineas, dev, ancho, alto);
}

}  // namespace

bool imprimir(const DocTexto& doc, Fl_Font familia, std::string& error) {
    Fl_Printer impresora;
    char* err = nullptr;
    int r = impresora.begin_job(0, nullptr, nullptr, &err);
    if (r == 1) return false;   // cancelado
    if (r != 0) {
        error = err ? err : "No se pudo iniciar la impresión.";
        delete[] err;
        return false;
    }
    imprimirEn(doc, familia, impresora);
    impresora.end_job();
    return true;
}

bool exportarPdf(const DocTexto& doc, Fl_Font familia, const std::string& nombreSugerido, std::string& error) {
    Fl_PDF_File_Surface::format_dialog_title = "Exportar a PDF";
    Fl_PDF_File_Surface::format_dialog_page_size = "Tamaño de página:";
    Fl_PDF_File_Surface::format_dialog_orientation = "Orientación:";
    Fl_PDF_File_Surface::format_dialog_default = "Usar siempre esta opción";
    Fl_PDF_File_Surface pdf;
    char* err = nullptr;
    int r = pdf.begin_job(nombreSugerido.c_str(), &err);
    if (r == 1) return false;
    if (r != 0) {
        error = err ? err : "No se pudo crear el PDF.";
        delete[] err;
        return false;
    }
    imprimirEn(doc, familia, pdf);
    pdf.end_job();
    return true;
}

bool exportarPdfA(const DocTexto& doc, Fl_Font familia, const std::string& ruta, std::string& error) {
    Fl_PDF_File_Surface pdf;
    char* err = nullptr;
    if (pdf.begin_document(ruta.c_str(), Fl_Paged_Device::LETTER, Fl_Paged_Device::PORTRAIT, &err) != 0) {
        error = err ? err : "No se pudo crear el PDF.";
        delete[] err;
        return false;
    }
    imprimirEn(doc, familia, pdf);
    pdf.end_job();
    return true;
}

}  // namespace impresion
