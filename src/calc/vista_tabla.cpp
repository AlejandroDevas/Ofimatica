#include "vista_tabla.h"
#include <algorithm>
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include "estilo.h"

namespace {
const int ALTO_FILA = 22;
const int ASA = 6;   // lado del cuadradito para rellenar

// Con alto contraste claro el fondo es blanco y los grises de FLTK se pierden:
// la cuadricula y los encabezados llevan grises fijos.
Fl_Color colorRejilla() {
    return estilo_visual::contrasteAplicado() == estilo_visual::ALTO_CLARO ? fl_rgb_color(110, 110, 110) : FL_LIGHT2;
}
Fl_Color colorEncabezado() {
    return estilo_visual::contrasteAplicado() == estilo_visual::ALTO_CLARO ? fl_rgb_color(215, 215, 215) : FL_GRAY;
}
}

VistaTabla::VistaTabla(int x, int y, int w, int h, Libro* libro) : Fl_Table(x, y, w, h), libro_(libro) {
    // row_height_all() recalcula la tabla por cada fila (cuadratico con 65 536 filas):
    // se fija el alto con una sola fila y al agregar el resto FLTK copia el ultimo alto.
    rows(1);
    row_height(0, ALTO_FILA);
    rows(Libro::FILAS);
    anchosPorDefecto();
    row_header(1);
    col_header(1);
    row_header_width(52);
    col_header_height(ALTO_FILA);
    col_resize(1);
    col_resize_min(12);
    end();
}

void VistaTabla::anchosPorDefecto() {
    cols(1);
    col_width(0, Libro::ANCHO_COLUMNA);
    cols(Libro::COLUMNAS);
}

void VistaTabla::ponerHoja(int h) {
    hoja_ = h;
    fijarPrimeraFila(libro_->filaFija(h));
    anchosPorDefecto();
    for (auto& kv : libro_->anchosColumnas(h)) col_width(kv.first, kv.second);
    fSel_ = cSel_ = fAnc_ = cAnc_ = 0;
    row_position(0);
    col_position(0);
    redraw();
}

void VistaTabla::recargarAnchos() {
    int fila = row_position(), col = col_position();
    anchosPorDefecto();
    for (auto& kv : libro_->anchosColumnas(hoja_)) col_width(kv.first, kv.second);
    row_position(fila);
    col_position(col);
    redraw();
}

// Una celda: fondo, texto con su formato, bordes, seleccion y asa.
void VistaTabla::dibujarCelda(int R, int C, int X, int Y, int W, int H, int R2, int C2) {
    if (R2 < R) R2 = R;
    if (C2 < C) C2 = C;
    int f1, c1, f2, c2;
    rango(f1, c1, f2, c2);
    bool enRango = R >= f1 && R <= f2 && C >= c1 && C <= c2;
    bool activa = R == fSel_ && C == cSel_;
    bool enRelleno = false;
    if (rellenando_) {
        int a = std::min(f1, fRell_), b = std::max(f2, fRell_), p = std::min(c1, cRell_), q = std::max(c2, cRell_);
        enRelleno = R >= a && R <= b && C >= p && C <= q && !enRango;
    }
    const Formato& fmt = libro_->formato(hoja_, R, C);
    auto rgb = [](long c) { return fl_rgb_color((c >> 16) & 255, (c >> 8) & 255, c & 255); };
    fl_push_clip(X, Y, W, H);
    Fl_Color fondo = fmt.fondo != Formato::SIN_COLOR ? rgb(fmt.fondo) : FL_WHITE;
    if (enRango && !activa) fondo = fl_color_average(fondo, FL_SELECTION_COLOR, 0.80f);
    else if (enRelleno) fondo = fl_color_average(fondo, FL_SELECTION_COLOR, 0.92f);
    fl_color(fondo);
    fl_rectf(X, Y, W, H);

    std::string texto = libro_->mostrar(hoja_, R, C);
    if (!texto.empty()) {
        Valor v = libro_->valor(hoja_, R, C);
        fl_font(fmt.negrita ? FL_HELVETICA_BOLD : FL_HELVETICA, 14);
        fl_color(v.tipo == Valor::ERROR ? FL_RED : (fmt.colorLetra != Formato::SIN_COLOR ? rgb(fmt.colorLetra) : FL_BLACK));
        Fl_Align alinear = FL_ALIGN_LEFT;
        switch (fmt.alineacion) {
            case Formato::IZQUIERDA: alinear = FL_ALIGN_LEFT; break;
            case Formato::CENTRO: alinear = FL_ALIGN_CENTER; break;
            case Formato::DERECHA: alinear = FL_ALIGN_RIGHT; break;
            default:
                if (v.tipo == Valor::NUMERO) alinear = FL_ALIGN_RIGHT;
                else if (v.tipo == Valor::ERROR || v.tipo == Valor::LOGICO) alinear = FL_ALIGN_CENTER;
        }
        // un numero que no cabe se muestra como ### (como en todas las hojas)
        if (v.tipo == Valor::NUMERO && fl_width(texto.c_str()) > W - 6) texto = std::string(std::max(1, (W - 6) / 8), '#');
        // el ultimo 0 desactiva los "@simbolos" de FLTK
        fl_draw(texto.c_str(), X + 3, Y, W - 6, H, alinear | FL_ALIGN_CLIP, 0, 0);
    }
    fl_color(colorRejilla());
    fl_rect(X, Y, W, H);
    // bordes de la celda (encima de la cuadricula)
    if (fmt.bordes) {
        fl_color(FL_BLACK);
        if (fmt.bordes & Formato::ARRIBA) fl_xyline(X, Y, X + W - 1);
        if (fmt.bordes & Formato::ABAJO) fl_xyline(X, Y + H - 1, X + W - 1);
        if (fmt.bordes & Formato::IZQ) fl_yxline(X, Y, Y + H - 1);
        if (fmt.bordes & Formato::DER) fl_yxline(X + W - 1, Y, Y + H - 1);
    }
    // borde del rango
    fl_color(FL_SELECTION_COLOR);
    if (enRango) {
        if (R == f1) fl_xyline(X, Y, X + W - 1);
        if (R2 == f2) fl_xyline(X, Y + H - 1, X + W - 1);
        if (C == c1) fl_yxline(X, Y, Y + H - 1);
        if (C2 == c2) fl_yxline(X + W - 1, Y, Y + H - 1);
    }
    if (activa) { fl_rect(X, Y, W, H); fl_rect(X + 1, Y + 1, W - 2, H - 2); }
    if (R2 == f2 && C2 == c2) fl_rectf(X + W - ASA, Y + H - ASA, ASA, ASA);   // asa
    fl_pop_clip();
}

// La combinada se dibuja entera desde cada celda que la compone, recortada a esa
// celda: asi sale bien aunque su primera celda este fuera de la vista.
void VistaTabla::dibujarParte(const Libro::Combinada& m, int R, int C, int X, int Y, int W, int H, bool soloFila) {
    int bx = X, bw = 0;
    for (int k = m.c1; k < C; k++) bx -= col_width(k);
    for (int k = m.c1; k <= m.c2; k++) bw += col_width(k);
    int by = Y, bh = H;
    if (!soloFila) {   // filas: todas de ALTO_FILA, salvo la primera si esta fija (alto 0)
        auto alto = [&](int a, int b) { return b < a ? 0 : (b - a + 1) * ALTO_FILA - ((fija_ && a == 0) ? ALTO_FILA : 0); };
        by -= alto(m.f1, R - 1);
        bh = alto(m.f1, m.f2);
    }
    // X11 dibuja con coordenadas de 16 bits: una combinada enorme se recorta cerca de la celda
    const int LEJOS = 8000;
    if (bx < X - LEJOS) { bw -= X - LEJOS - bx; bx = X - LEJOS; }
    if (by < Y - LEJOS) { bh -= Y - LEJOS - by; by = Y - LEJOS; }
    bw = std::min(bw, X + W + LEJOS - bx);
    bh = std::min(bh, Y + H + LEJOS - by);
    fl_push_clip(X, Y, W, H);
    dibujarCelda(m.f1, m.c1, bx, by, bw, bh, soloFila ? m.f1 : m.f2, m.c2);
    fl_pop_clip();
}

void VistaTabla::fijarPrimeraFila(bool si) {
    if (si == fija_) return;
    fija_ = si;
    col_header_height(si ? 2 * ALTO_FILA : ALTO_FILA);
    row_height(0, si ? 0 : ALTO_FILA);
    redraw();
}

void VistaTabla::draw() {
    Fl_Table::draw();
    if (!fija_) return;
    // la esquina de arriba a la izquierda (tix/tiy: donde empiezan los datos): el
    // numero de la fila fija, debajo del espacio de las letras
    int x0 = tix - row_header_width(), y0 = tiy - ALTO_FILA;
    bool activa = fSel_ == 0 || fAnc_ == 0;
    fl_push_clip(x0, tiy - col_header_height(), row_header_width(), col_header_height());
    fl_draw_box(FL_THIN_UP_BOX, x0, y0, row_header_width(), ALTO_FILA,
                activa ? fl_color_average(FL_SELECTION_COLOR, colorEncabezado(), 0.35f) : colorEncabezado());
    fl_color(FL_FOREGROUND_COLOR);
    fl_font(activa ? FL_HELVETICA_BOLD : FL_HELVETICA, 13);
    fl_draw("1", x0, y0, row_header_width(), ALTO_FILA, FL_ALIGN_CENTER, 0, 0);
    fl_pop_clip();
}

void VistaTabla::guardarAnchos() {
    // solo puede haber cambiado una columna visible
    int r1, r2, c1, c2;
    visible_cells(r1, r2, c1, c2);
    bool cambio = false;
    for (int c = std::max(0, c1 - 1); c <= std::min(c2 + 1, Libro::COLUMNAS - 1); c++) {
        if (col_width(c) == libro_->anchoColumna(hoja_, c)) continue;
        libro_->ponerAnchoColumna(hoja_, c, col_width(c));
        cambio = true;
    }
    if (cambio && alCambiarAncho) alCambiarAncho();
}

// La celda activa (fSel_, cSel_) se queda quieta al extender: lo que se mueve es
// el otro extremo del rango (fAnc_, cAnc_).
void VistaTabla::seleccionar(int fila, int col, bool extender) {
    fila = std::max(0, std::min(fila, Libro::FILAS - 1));
    col = std::max(0, std::min(col, Libro::COLUMNAS - 1));
    if (!extender)
        if (const Libro::Combinada* m = libro_->combinadaEn(hoja_, fila, col)) { fila = m->f1; col = m->c1; }
    fAnc_ = fila; cAnc_ = col;
    if (!extender) { fSel_ = fila; cSel_ = col; }
    asegurarVisible(fila, col);
    redraw();
}

void VistaTabla::seleccionarRango(int f1, int c1, int f2, int c2) {
    seleccionar(f1, c1);
    fAnc_ = std::min(f2, Libro::FILAS - 1);
    cAnc_ = std::min(c2, Libro::COLUMNAS - 1);
    redraw();
}

void VistaTabla::rango(int& f1, int& c1, int& f2, int& c2) const {
    f1 = std::min(fSel_, fAnc_); f2 = std::max(fSel_, fAnc_);
    c1 = std::min(cSel_, cAnc_); c2 = std::max(cSel_, cAnc_);
    if (!libro_->combinadas(hoja_).empty()) libro_->ampliar(hoja_, f1, c1, f2, c2);
}

void VistaTabla::vecina(int df, int dc, int& f, int& c) const {
    f = fSel_; c = cSel_;
    const Libro::Combinada* m = libro_->combinadaEn(hoja_, f, c);
    if (m) {
        if (df > 0) f = m->f2;
        if (dc > 0) c = m->c2;
    }
    f += df; c += dc;
}

void VistaTabla::asegurarVisible(int fila, int col) {
    int r1, r2, c1, c2;
    visible_cells(r1, r2, c1, c2);
    if (fija_ && fila == 0) r1 = 0;   // la fila fija siempre esta a la vista: no mover
    if (fila < r1) row_position(fila);
    else if (fila >= r2) row_position(std::max(0, fila - tih / ALTO_FILA + 1));
    if (col < c1) {
        col_position(col);
    } else if (col >= c2) {
        int izq = col, suma = col_width(col);
        while (izq > 0 && suma + col_width(izq - 1) <= tiw) { izq--; suma += col_width(izq); }
        col_position(izq);
    }
}

bool VistaTabla::sobreAsa() const {
    int f1, c1, f2, c2;
    rango(f1, c1, f2, c2);
    int X, Y, W, H;
    if (const_cast<VistaTabla*>(this)->find_cell(CONTEXT_CELL, f2, c2, X, Y, W, H) != 0) return false;
    int ex = Fl::event_x(), ey = Fl::event_y();
    return ex >= X + W - ASA - 1 && ex <= X + W + 2 && ey >= Y + H - ASA - 1 && ey <= Y + H + 2;
}

void VistaTabla::celdaBajoRaton(int& f, int& c) {
    int R, C;
    ResizeFlag rf;
    if (cursor2rowcol(R, C, rf) == CONTEXT_CELL) { f = R; c = C; return; }
    // fuera del area de celdas: la mas cercana en la direccion del raton
    int r1, r2, c1, c2;
    visible_cells(r1, r2, c1, c2);
    int ex = Fl::event_x(), ey = Fl::event_y();
    f = ey < tiy ? std::max(0, r1 - 1) : (ey >= tiy + tih ? std::min(Libro::FILAS - 1, r2 + 1) : fSel_);
    c = ex < tix ? std::max(0, c1 - 1) : (ex >= tix + tiw ? std::min(Libro::COLUMNAS - 1, c2 + 1) : cSel_);
    if (ey >= tiy && ey < tiy + tih) {
        for (int r = r1; r <= r2; r++) {
            int X, Y, W, H;
            if (find_cell(CONTEXT_CELL, r, std::max(c1, 0), X, Y, W, H) == 0 && ey >= Y && ey < Y + H) { f = r; break; }
        }
    }
    if (ex >= tix && ex < tix + tiw) {
        for (int k = c1; k <= c2; k++) {
            int X, Y, W, H;
            if (find_cell(CONTEXT_CELL, std::max(r1, 0), k, X, Y, W, H) == 0 && ex >= X && ex < X + W) { c = k; break; }
        }
    }
}

void VistaTabla::draw_cell(TableContext contexto, int R, int C, int X, int Y, int W, int H) {
    int f1, c1, f2, c2;
    rango(f1, c1, f2, c2);
    switch (contexto) {
    case CONTEXT_STARTPAGE:
        fl_font(FL_HELVETICA, 14);
        return;

    case CONTEXT_COL_HEADER:
    case CONTEXT_ROW_HEADER: {
        bool activa = (contexto == CONTEXT_COL_HEADER) ? (C >= c1 && C <= c2) : (R >= f1 && R <= f2);
        std::string etiqueta = contexto == CONTEXT_COL_HEADER ? Formula::nombreColumna(C) : std::to_string(R + 1);
        if (contexto == CONTEXT_COL_HEADER && fija_) {   // debajo de la letra, la fila 1 fija
            if (const Libro::Combinada* m = libro_->combinadaEn(hoja_, 0, C))
                dibujarParte(*m, 0, C, X, Y + ALTO_FILA, W, H - ALTO_FILA, true);
            else dibujarCelda(0, C, X, Y + ALTO_FILA, W, H - ALTO_FILA);
            H = ALTO_FILA;
        }
        fl_push_clip(X, Y, W, H);
        fl_draw_box(FL_THIN_UP_BOX, X, Y, W, H, activa ? fl_color_average(FL_SELECTION_COLOR, colorEncabezado(), 0.35f) : colorEncabezado());
        fl_color(FL_FOREGROUND_COLOR);
        fl_font(activa ? FL_HELVETICA_BOLD : FL_HELVETICA, 13);
        fl_draw(etiqueta.c_str(), X, Y, W, H, FL_ALIGN_CENTER, 0, 0);
        fl_pop_clip();
        return;
    }

    case CONTEXT_CELL:
        if (fija_ && R == 0) return;   // la primera fila fija se dibuja en el encabezado
        if (const Libro::Combinada* m = libro_->combinadaEn(hoja_, R, C)) dibujarParte(*m, R, C, X, Y, W, H, false);
        else dibujarCelda(R, C, X, Y, W, H);
        return;
    default:
        return;
    }
}

bool VistaTabla::teclado() {
    int tecla = Fl::event_key();
    int estado = Fl::event_state();
    bool ctrl = (estado & (FL_CTRL | FL_META)) != 0;
    if (estado & FL_ALT) return false;
    bool shift = (estado & FL_SHIFT) != 0;

    int f = shift ? fAnc_ : fSel_, c = shift ? cAnc_ : cSel_;   // con Shift se mueve el extremo
    int salto = std::max(1, tih / ALTO_FILA - 1);
    switch (tecla) {
        case FL_Up:        f = ctrl ? 0 : f - 1; break;
        case FL_Down:      if (shift) f++; else vecina(1, 0, f, c); break;
        case FL_Left:      c = ctrl ? 0 : c - 1; break;
        case FL_Right:     if (shift) c++; else vecina(0, 1, f, c); break;
        case FL_Page_Up:   f -= salto; break;
        case FL_Page_Down: f += salto; break;
        case FL_Home:      c = 0; if (ctrl) f = 0; break;
        case FL_End: {
            int uf, uc;
            libro_->areaUsada(hoja_, uf, uc);
            c = std::max(uc, 0);
            if (ctrl) f = std::max(uf, 0);
            break;
        }
        case FL_Tab:       vecina(0, shift ? -1 : 1, f, c); shift = false; break;
        case FL_Enter:
        case FL_KP_Enter:
        case FL_F + 2:
            if (ctrl) return false;
            if (alEditar) alEditar();
            return true;
        case FL_Delete:
        case FL_BackSpace:
            if (ctrl) return false;
            if (alBorrar) alBorrar();
            return true;
        default: {
            if (ctrl) return false;   // atajos de menu (Ctrl+S...) no son nuestros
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
    if (alMover) alMover(f, c, shift);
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

    case FL_PASTE:
        if (alPegar) alPegar(Fl::event_text());
        return 1;

    case FL_MOVE:
        if (sobreAsa()) { fl_cursor(FL_CURSOR_CROSS); return 1; }
        break;

    case FL_PUSH: {
        int R, C;
        ResizeFlag rf;
        TableContext ctx = cursor2rowcol(R, C, rf);
        if (Fl::event_button() == 3) {
            if (ctx == CONTEXT_CELL) {
                int f1, c1, f2, c2;
                rango(f1, c1, f2, c2);
                if (!(R >= f1 && R <= f2 && C >= c1 && C <= c2) && alMover) alMover(R, C, false);
                Fl::focus(this);
                if (alMenuContextual) alMenuContextual(Fl::event_x_root(), Fl::event_y_root());
                return 1;
            }
            break;
        }
        if (Fl::event_button() != 1) break;
        if (rf != RESIZE_NONE) break;   // redimensionar columnas: lo hace Fl_Table
        Fl::focus(this);
        if (sobreAsa()) {
            rellenando_ = true;
            fRell_ = std::max(fSel_, fAnc_);
            cRell_ = std::max(cSel_, cAnc_);
            return 1;
        }
        if (ctx == CONTEXT_CELL) {
            if (alMover) alMover(R, C, (Fl::event_state() & FL_SHIFT) != 0);
            if (Fl::event_clicks() > 0 && alEditar) alEditar();   // doble clic
            else arrastrando_ = true;
            return 1;
        }
        if (ctx == CONTEXT_COL_HEADER && fija_ && Fl::event_y() >= tiy - ALTO_FILA && alMover) {   // la fila fija
            alMover(0, C, (Fl::event_state() & FL_SHIFT) != 0);
            if (Fl::event_clicks() > 0 && alEditar) alEditar();
            return 1;
        }
        if (ctx == CONTEXT_COL_HEADER && alMover) {   // columna entera (hasta el area usada)
            int uf, uc;
            libro_->areaUsada(hoja_, uf, uc);
            alMover(0, C, false);
            seleccionar(std::max(uf, 0), C, true);
            return 1;
        }
        if (ctx == CONTEXT_ROW_HEADER && alMover) {
            int uf, uc;
            libro_->areaUsada(hoja_, uf, uc);
            alMover(R, 0, false);
            fAnc_ = R; cAnc_ = std::max(uc, 0);
            redraw();
            return 1;
        }
        break;
    }

    case FL_DRAG:
        if (rellenando_) {
            int f, c;
            celdaBajoRaton(f, c);
            // el relleno va en una sola direccion: la que mas se alejo del rango
            int f1, c1, f2, c2;
            rango(f1, c1, f2, c2);
            int df = f > f2 ? f - f2 : (f < f1 ? f1 - f : 0);
            int dc = c > c2 ? c - c2 : (c < c1 ? c1 - c : 0);
            if (df >= dc) { fRell_ = f; cRell_ = c2; } else { fRell_ = f2; cRell_ = c; }
            redraw();
            return 1;
        }
        if (arrastrando_) {
            int f, c;
            celdaBajoRaton(f, c);
            if ((f != fAnc_ || c != cAnc_) && alMover) alMover(f, c, true);
            return 1;
        }
        break;

    case FL_RELEASE:
        if (rellenando_) {
            rellenando_ = false;
            redraw();
            if (alRellenar) alRellenar(fRell_, cRell_);
            return 1;
        }
        if (arrastrando_) { arrastrando_ = false; return 1; }
        {
            int r = Fl_Table::handle(e);
            guardarAnchos();   // por si termino de redimensionar una columna
            return r;
        }
    }
    return Fl_Table::handle(e);
}
