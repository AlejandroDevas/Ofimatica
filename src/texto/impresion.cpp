#include "impresion.h"
#include <FL/Fl_Printer.H>
#include "superficie_pdf.h"
#include <FL/fl_draw.H>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include <utility>

namespace impresion {

namespace {

const int MARGEN = 50;            // puntos, ademas del margen no imprimible del dispositivo
const int TAMANO_BASE = 11;
const int SANGRIA_LISTA = 18;
const int SANGRIA_NUMERO = 22;   // cabe "99." a 11 pt
const int SANGRIA_PARRAFO = static_cast<int>(estilo::CM_SANGRIA / 2.54 * 72 + 0.5);   // 1,25 cm en puntos

struct Segmento { std::string texto; Fl_Font fuente; int tamano; bool subrayado; int x; int ancho; };
// bordes: si es un renglon de una fila de tabla, la x de los bordes de las celdas;
// arriba / abajo: es el primero / el ultimo renglon de la fila (lleva esa raya).
struct Linea {
    std::vector<Segmento> segs;
    int alto = 0, base = 0, espacioAntes = 0;
    std::vector<int> bordes;
    bool arriba = false, abajo = false;
};
const int MARGEN_CELDA = 3;   // puntos entre el borde de una celda y su texto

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

// Corta [ini, fin) en lineas de "anchoP" puntos (corte por palabras) y las agrega a
// "lineas". "actual" puede traer algo ya puesto (la viñeta); x0: donde sigue la
// primera linea; sangria: donde empiezan las demas; izq: se suma a todas las x.
void cortar(const DocTexto& doc, Medidas& m, Fl_Font familia, int tipo, int alineacion, int tamano, int alto,
            size_t ini, size_t fin, int anchoP, int x0, int sangria, int izq, Linea actual, std::vector<Linea>& lineas) {
    int x = x0;
    int inicioX = x0;   // donde empieza el renglon actual
    auto cerrar = [&](bool ultima) {
        // alineacion: se mueve todo, o se reparte lo que sobra entre los espacios
        if (alineacion != estilo::IZQUIERDA && !actual.segs.empty()) {
            const Segmento& u = actual.segs.back();
            std::string sin = u.texto;
            while (!sin.empty() && sin.back() == ' ') sin.pop_back();
            int libre = anchoP - (u.x + m.ancho(u.fuente, u.tamano, sin));
            if (libre > 0 && alineacion == estilo::JUSTIFICADO) {
                int huecos = 0;
                for (size_t i = 0; i + 1 < actual.segs.size(); i++)
                    if (!actual.segs[i].texto.empty() && actual.segs[i].texto.back() == ' ') huecos++;
                if (!ultima && huecos > 0) {
                    int k = 0;
                    for (Segmento& sg : actual.segs) {
                        sg.x += libre * k / huecos;
                        if (!sg.texto.empty() && sg.texto.back() == ' ') k++;
                    }
                }
            } else if (libre > 0) {
                int mover = alineacion == estilo::CENTRO ? libre / 2 : libre;
                for (Segmento& sg : actual.segs) sg.x += mover;
            }
        }
        for (Segmento& sg : actual.segs) sg.x += izq;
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
        x = inicioX = sangria;
    };
    for (const DocTexto::Tramo& t : doc.tramos(ini, fin)) {
        Fl_Font f = fuenteDe(familia, t.bits, tipo);
        std::string s = doc.texto.substr(t.inicio, t.fin - t.inicio);
        for (char& c : s) if (c == '\t') c = ' ';
        // palabras con su espacio final
        size_t i = 0;
        while (i < s.size()) {
            size_t fn = s.find(' ', i);
            fn = (fn == std::string::npos) ? s.size() : fn + 1;
            std::string palabra = s.substr(i, fn - i);
            i = fn;
            int w = m.ancho(f, tamano, palabra);
            if (x + w > anchoP && x > inicioX) cerrar(false);
            // palabra mas larga que la linea: se parte a la fuerza
            while (w > anchoP - x && palabra.size() > 1) {
                fl_font(f, tamano);
                size_t corte = palabra.size();
                while (corte > 1 && fl_width(palabra.c_str(), static_cast<int>(corte)) > anchoP - x) corte--;
                while (corte > 1 && (palabra[corte] & 0xC0) == 0x80) corte--;   // no partir un caracter UTF-8
                actual.segs.push_back({palabra.substr(0, corte), f, tamano, (t.bits & estilo::SUBRAYADO) != 0, x,
                                       m.ancho(f, tamano, palabra.substr(0, corte))});
                cerrar(false);
                palabra = palabra.substr(corte);
                w = m.ancho(f, tamano, palabra);
            }
            actual.segs.push_back({palabra, f, tamano, (t.bits & estilo::SUBRAYADO) != 0, x, w});
            x += w;
        }
    }
    cerrar(true);
}

// Arma las lineas que caben en "ancho" puntos. Una fila de tabla se corta celda por
// celda y sus renglones se juntan: el renglon i de la fila tiene el i de cada celda.
std::vector<Linea> maquetar(const DocTexto& doc, Fl_Font familia, int ancho) {
    std::vector<Linea> lineas;
    Medidas m;
    std::vector<DocTexto::Parrafo> ps = doc.parrafos();
    for (size_t k = 0; k < ps.size(); k++) {
        const DocTexto::Parrafo& p = ps[k];
        int tamano = tamanoDe(p.tipo);
        // interlineado: lo que se agrega va abajo del renglon (como en LibreOffice)
        int sencillo = static_cast<int>(tamano * 1.3);
        int espacio = lineas.empty() ? 0 : (p.tipo != estilo::NORMAL ? 12 : (p.lista ? 1 : 5));
        if (p.fila) {
            int nc = estilo::cantidadCeldas(doc.texto, p.inicio, p.fin);
            std::vector<int> bordes;
            for (int c = 0; c <= nc; c++) bordes.push_back(static_cast<int>(static_cast<long>(ancho) * c / nc));
            std::vector<std::vector<Linea>> celdas(nc);
            size_t a = p.inicio;
            for (int c = 0; c < nc; c++) {
                size_t b = std::min(doc.texto.find(estilo::CELDA, a), p.fin);
                int anchoC = std::max(10, bordes[c + 1] - bordes[c] - 2 * MARGEN_CELDA);
                cortar(doc, m, familia, p.tipo, p.alineacion, tamano, sencillo, a, b, anchoC, 0, 0,
                       bordes[c] + MARGEN_CELDA, Linea(), celdas[c]);
                a = b + 1;
            }
            size_t n = 1;
            for (const auto& v : celdas) n = std::max(n, v.size());
            for (size_t i = 0; i < n; i++) {
                Linea L;
                for (const auto& v : celdas)
                    if (i < v.size()) L.segs.insert(L.segs.end(), v[i].segs.begin(), v[i].segs.end());
                L.alto = sencillo;
                L.base = tamano;
                L.bordes = bordes;
                if (i == 0) {
                    L.arriba = true;
                    L.alto += MARGEN_CELDA;
                    L.base += MARGEN_CELDA;
                    L.espacioAntes = k > 0 && ps[k - 1].fila ? 0 : espacio;   // las filas van pegadas
                }
                if (i + 1 == n) { L.abajo = true; L.alto += MARGEN_CELDA; }
                lineas.push_back(std::move(L));
            }
            continue;
        }
        int alto = static_cast<int>(sencillo * estilo::factorInterlineado(estilo::interlineadoDe(p.formato)) + 0.5);
        int sangriaP = estilo::sangriaDe(p.formato);
        int izq = estilo::sangriaEnNiveles(sangriaP) * SANGRIA_PARRAFO;   // todo el parrafo entra
        Linea actual;
        actual.espacioAntes = espacio;
        int x0 = sangriaP == estilo::PRIMERA_LINEA ? SANGRIA_PARRAFO : 0, sangria = 0;
        size_t ini = p.inicio;
        if (p.lista) {
            // la viñeta o el numero ("12.") quedan colgando a la izquierda
            std::string marca = p.numero ? std::to_string(p.numero) + "." : "\xE2\x80\xA2";
            actual.segs.push_back({marca, familia, tamano, false, p.numero ? 0 : 4, m.ancho(familia, tamano, marca)});
            ini += p.prefijo;
            x0 = sangria = p.numero ? SANGRIA_NUMERO : SANGRIA_LISTA;
        }
        cortar(doc, m, familia, p.tipo, p.alineacion, tamano, alto, ini, p.fin, ancho - izq, x0, sangria, izq,
               actual, lineas);
    }
    return lineas;
}

void dibujarPaginas(const std::vector<Linea>& lineas, Fl_Paged_Device& dev, int ancho, int alto, bool numeros) {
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
            if (!l.bordes.empty()) {
                // bordes de la tabla; una fila partida entre dos paginas se cierra
                // abajo y se vuelve a abrir arriba
                int x1 = l.bordes.back();
                if (l.arriba || primera) fl_line(l.bordes.front(), y, x1, y);
                for (int bx : l.bordes) fl_line(bx, y, bx, y + l.alto);
                bool siguePagina = i + 1 < lineas.size() && !lineas[i + 1].bordes.empty() && !lineas[i + 1].arriba &&
                                   y + l.alto + lineas[i + 1].alto > alto - 20;
                if (l.abajo || siguePagina) fl_line(l.bordes.front(), y + l.alto, x1, y + l.alto);
            }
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
        if (numeros) {
            fl_font(FL_HELVETICA, 9);
            std::string num = std::to_string(pagina);
            fl_draw(num.c_str(), (ancho - static_cast<int>(fl_width(num.c_str()))) / 2, alto - 4);
        }
        dev.end_page();
    }
}

void imprimirEn(const DocTexto& doc, Fl_Font familia, Fl_Paged_Device& dev) {
    int w, h;
    dev.printable_rect(&w, &h);
    int ancho = w - 2 * MARGEN, alto = h - 2 * MARGEN;
    std::vector<Linea> lineas = maquetar(doc, familia, ancho);
    if (lineas.empty()) lineas.push_back(Linea());
    dibujarPaginas(lineas, dev, ancho, alto, doc.numerosPagina);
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
    SuperficiePdf pdf;
    if (pdf.dialogo(nombreSugerido, Fl_Paged_Device::PORTRAIT, error) != 0) return false;   // cancelado: sin error
    imprimirEn(doc, familia, pdf);
    return pdf.terminar(error);
}

bool exportarPdfA(const DocTexto& doc, Fl_Font familia, const std::string& ruta, std::string& error) {
    SuperficiePdf pdf;
    if (!pdf.empezar(ruta, Fl_Paged_Device::LETTER, Fl_Paged_Device::PORTRAIT, error)) return false;
    imprimirEn(doc, familia, pdf);
    return pdf.terminar(error);
}

}  // namespace impresion
