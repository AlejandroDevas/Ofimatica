#include "vista_tabla.h"
#include <algorithm>
#include <FL/Fl.H>
#include <FL/fl_draw.H>

namespace {
const int ALTO_FILA = 22;
const int ANCHO_COL = 90;
}

VistaTabla::VistaTabla(int x, int y, int w, int h, Libro* hoja)
    : Fl_Table(x, y, w, h), hoja_(hoja), fSel_(0), cSel_(0) {
    rows(Libro::FILAS);
    cols(Libro::COLUMNAS);
    row_header(1);
    col_header(1);
    row_header_width(45);
    col_header_height(ALTO_FILA);
    row_height_all(ALTO_FILA);
    col_width_all(ANCHO_COL);
    col_resize(1);
    end();
}

void VistaTabla::seleccionar(int fila, int col) {
    fSel_ = std::max(0, std::min(fila, Libro::FILAS - 1));
    cSel_ = std::max(0, std::min(col, Libro::COLUMNAS - 1));
    asegurarVisible();
    redraw();
}

void VistaTabla::asegurarVisible() {
    int r1, r2, c1, c2;
    visible_cells(r1, r2, c1, c2);

    if (fSel_ < r1) row_position(fSel_);
    else if (fSel_ >= r2) row_position(std::max(0, fSel_ - tih / ALTO_FILA + 1));

    if (cSel_ < c1) {
        col_position(cSel_);
    } else if (cSel_ >= c2) {
        int izq = cSel_, suma = col_width(cSel_);
        while (izq > 0 && suma + col_width(izq - 1) <= tiw) { izq--; suma += col_width(izq); }
        col_position(izq);
    }
}

void VistaTabla::draw_cell(TableContext contexto, int R, int C, int X, int Y, int W, int H) {
    switch (contexto) {
    case CONTEXT_STARTPAGE:
        fl_font(FL_HELVETICA, 14);
        return;

    case CONTEXT_COL_HEADER:
    case CONTEXT_ROW_HEADER: {
        bool activa = (contexto == CONTEXT_COL_HEADER) ? (C == cSel_) : (R == fSel_);
        char etiqueta[16];
        if (contexto == CONTEXT_COL_HEADER) std::snprintf(etiqueta, sizeof etiqueta, "%s", Formula::nombreColumna(C).c_str());
        else std::snprintf(etiqueta, sizeof etiqueta, "%d", R + 1);
        fl_push_clip(X, Y, W, H);
        fl_draw_box(FL_THIN_UP_BOX, X, Y, W, H, activa ? fl_color_average(FL_SELECTION_COLOR, FL_GRAY, 0.35f) : FL_GRAY);
        fl_color(FL_BLACK);
        fl_font(activa ? FL_HELVETICA_BOLD : FL_HELVETICA, 14);
        fl_draw(etiqueta, X, Y, W, H, FL_ALIGN_CENTER, 0, 0);
        fl_pop_clip();
        return;
    }

    case CONTEXT_CELL: {
        bool sel = (R == fSel_ && C == cSel_);
        Valor v = hoja_->valor(0, R, C);
        std::string texto = hoja_->mostrar(0, R, C);

        fl_push_clip(X, Y, W, H);
        fl_color(sel ? fl_color_average(FL_WHITE, FL_SELECTION_COLOR, 0.85f) : FL_WHITE);
        fl_rectf(X, Y, W, H);

        fl_font(FL_HELVETICA, 14);
        fl_color(v.tipo == Valor::ERROR ? FL_RED : FL_BLACK);
        Fl_Align alinear = FL_ALIGN_LEFT;
        if (v.tipo == Valor::NUMERO) alinear = FL_ALIGN_RIGHT;
        else if (v.tipo == Valor::ERROR) alinear = FL_ALIGN_CENTER;
        // el ultimo 0 desactiva los "@simbolos" de FLTK: un texto que empiece con @ se dibuja tal cual
        fl_draw(texto.c_str(), X + 4, Y, W - 8, H, alinear | FL_ALIGN_CLIP, 0, 0);

        fl_color(FL_LIGHT2);
        fl_rect(X, Y, W, H);
        if (sel) {
            fl_color(FL_SELECTION_COLOR);
            fl_rect(X, Y, W, H);
            fl_rect(X + 1, Y + 1, W - 2, H - 2);
        }
        fl_pop_clip();
        return;
    }
    default:
        return;
    }
}

bool VistaTabla::teclado() {
    int tecla = Fl::event_key();
    int estado = Fl::event_state();
    if (estado & (FL_CTRL | FL_ALT | FL_META)) return false;   // atajos de menu (Ctrl+S...) no son nuestros

    int f = fSel_, c = cSel_;
    switch (tecla) {
        case FL_Up:        f--; break;
        case FL_Down:      f++; break;
        case FL_Left:      c--; break;
        case FL_Right:     c++; break;
        case FL_Page_Up:   f -= 10; break;
        case FL_Page_Down: f += 10; break;
        case FL_Home:      c = 0; break;
        case FL_End:       c = Libro::COLUMNAS - 1; break;
        case FL_Tab:       c += (estado & FL_SHIFT) ? -1 : 1; break;
        case FL_Enter:
        case FL_KP_Enter:
        case FL_F + 2:
            if (alEditar) alEditar();
            return true;
        case FL_Delete:
        case FL_BackSpace:
            if (alBorrar) alBorrar();
            return true;
        default: {
            // Tecla imprimible: empieza a escribir en la barra de formulas y le reenvia la tecla
            const char* t = Fl::event_text();
            if (Fl::event_length() > 0 && static_cast<unsigned char>(t[0]) >= 32 && t[0] != 127 && alEscribir) {
                alEscribir();
                Fl_Widget* destino = Fl::focus();
                if (destino && destino != this) return destino->handle(FL_KEYBOARD) != 0;
                return true;
            }
            return false;
        }
    }
    if (alMover) alMover(f, c);
    return true;
}

int VistaTabla::handle(int e) {
    switch (e) {
    case FL_FOCUS:
    case FL_UNFOCUS:
        redraw();
        return 1;

    case FL_KEYBOARD:
        if (teclado()) return 1;
        break;

    case FL_PUSH:
        if (Fl::event_button() == 1) {
            int R, C;
            ResizeFlag rf;
            TableContext ctx = cursor2rowcol(R, C, rf);
            if (ctx == CONTEXT_CELL && rf == RESIZE_NONE) {
                Fl::focus(this);
                if (alMover) alMover(R, C);
                if (Fl::event_clicks() > 0 && alEditar) alEditar();   // doble clic
                return 1;
            }
        }
        break;
    }
    return Fl_Table::handle(e);
}
