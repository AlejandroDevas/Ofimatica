#include "impresion_calc.h"
#include <algorithm>
#include <vector>
#include <FL/Fl_PDF_File_Surface.H>
#include <FL/Fl_Printer.H>
#include <FL/fl_draw.H>

namespace impresion_calc {

namespace {

const int MARGEN = 40;
const int ALTO_FILA = 16;     // puntos
const double ESCALA = 0.75;   // pixeles de pantalla -> puntos

void imprimirEn(Libro& libro, int h, Fl_Paged_Device& dev) {
    int w, ht;
    dev.printable_rect(&w, &ht);
    int ancho = w - 2 * MARGEN, alto = ht - 2 * MARGEN - 16;   // 16 para el pie
    int uf, uc;
    libro.areaUsada(h, uf, uc);
    uf = std::max(uf, 0);
    uc = std::max(uc, 0);
    for (const Libro::Combinada& m : libro.combinadas(h))   // una combinada que empieza adentro, entera
        if (m.f1 <= uf && m.c1 <= uc) { uf = std::max(uf, std::min(m.f2, m.f1 + 200)); uc = std::max(uc, std::min(m.c2, m.c1 + 50)); }

    // columnas de cada pagina (a lo ancho)
    std::vector<std::pair<int, int>> bloquesCol;
    for (int c = 0; c <= uc;) {
        int ini = c, x = 0;
        while (c <= uc) {
            int cw = std::max(10, static_cast<int>(libro.anchoColumna(h, c) * ESCALA));
            if (x + cw > ancho && c > ini) break;
            x += cw;
            c++;
        }
        bloquesCol.emplace_back(ini, c - 1);
    }
    int filasPorPagina = std::max(1, alto / ALTO_FILA);
    int pagina = 0;
    for (auto& bc : bloquesCol) {
        for (int f0 = 0; f0 <= uf; f0 += filasPorPagina) {
            dev.begin_page();
            pagina++;
            dev.origin(MARGEN, MARGEN);
            int f1 = std::min(uf, f0 + filasPorPagina - 1);
            for (int f = f0; f <= f1; f++) {
                int y = (f - f0) * ALTO_FILA, x = 0;
                for (int c = bc.first; c <= bc.second; c++) {
                    int cw = std::max(10, static_cast<int>(libro.anchoColumna(h, c) * ESCALA));
                    // una combinada se dibuja entera desde cada celda, recortada a esa celda
                    int af = f, ac = c, bx = x, by = y, bw = cw, bh = ALTO_FILA;
                    if (const Libro::Combinada* m = libro.combinadaEn(h, f, c)) {
                        af = m->f1; ac = m->c1;
                        for (int k = m->c1; k < c; k++) bx -= std::max(10, static_cast<int>(libro.anchoColumna(h, k) * ESCALA));
                        bw = 0;
                        for (int k = m->c1; k <= m->c2; k++) bw += std::max(10, static_cast<int>(libro.anchoColumna(h, k) * ESCALA));
                        by -= (f - m->f1) * ALTO_FILA;
                        bh = (m->f2 - m->f1 + 1) * ALTO_FILA;
                        bx = std::max(bx, x - 4000); bw = std::min(bw, x + cw + 4000 - bx);
                        by = std::max(by, y - 4000); bh = std::min(bh, y + ALTO_FILA + 4000 - by);
                    }
                    fl_push_clip(x, y, cw + 1, ALTO_FILA + 1);
                    fl_color(FL_LIGHT2);
                    fl_rect(bx, by, bw + 1, bh + 1);
                    std::string t = libro.mostrar(h, af, ac);
                    if (!t.empty()) {
                        Valor v = libro.valor(h, af, ac);
                        const Formato& fmt = libro.formato(h, af, ac);
                        fl_font(fmt.negrita ? FL_HELVETICA_BOLD : FL_HELVETICA, 9);
                        fl_color(FL_BLACK);
                        Fl_Align a = FL_ALIGN_LEFT;
                        if (fmt.alineacion == Formato::CENTRO) a = FL_ALIGN_CENTER;
                        else if (fmt.alineacion == Formato::DERECHA) a = FL_ALIGN_RIGHT;
                        else if (fmt.alineacion == Formato::AUTO && v.tipo == Valor::NUMERO) a = FL_ALIGN_RIGHT;
                        else if (fmt.alineacion == Formato::AUTO && v.tipo != Valor::TEXTO) a = FL_ALIGN_CENTER;
                        fl_push_clip(bx, by, bw, bh);
                        fl_draw(t.c_str(), bx + 2, by, bw - 4, bh, a | FL_ALIGN_CLIP, 0, 0);
                        fl_pop_clip();
                    }
                    fl_pop_clip();
                    x += cw;
                }
            }
            fl_color(FL_BLACK);
            fl_font(FL_HELVETICA, 8);
            std::string pie = libro.nombreHoja(h) + " — " + std::to_string(pagina);
            fl_draw(pie.c_str(), (ancho - static_cast<int>(fl_width(pie.c_str()))) / 2, alto + 12);
            dev.end_page();
        }
    }
}

}  // namespace

bool imprimir(Libro& libro, int hoja, std::string& error) {
    Fl_Printer impresora;
    char* err = nullptr;
    int r = impresora.begin_job(0, nullptr, nullptr, &err);
    if (r == 1) return false;
    if (r != 0) {
        error = err ? err : "No se pudo iniciar la impresión.";
        delete[] err;
        return false;
    }
    imprimirEn(libro, hoja, impresora);
    impresora.end_job();
    return true;
}

bool exportarPdf(Libro& libro, int hoja, const std::string& nombreSugerido, std::string& error) {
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
    imprimirEn(libro, hoja, pdf);
    pdf.end_job();
    return true;
}

bool exportarPdfA(Libro& libro, int hoja, const std::string& ruta, std::string& error) {
    Fl_PDF_File_Surface pdf;
    char* err = nullptr;
    if (pdf.begin_document(ruta.c_str(), Fl_Paged_Device::LETTER, Fl_Paged_Device::PORTRAIT, &err) != 0) {
        error = err ? err : "No se pudo crear el PDF.";
        delete[] err;
        return false;
    }
    imprimirEn(libro, hoja, pdf);
    pdf.end_job();
    return true;
}

}  // namespace impresion_calc
