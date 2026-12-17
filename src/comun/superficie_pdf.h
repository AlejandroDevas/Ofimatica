#ifndef SUPERFICIE_PDF_H
#define SUPERFICIE_PDF_H

#include <FL/Fl_Paged_Device.H>
#include <string>
#include "pdf.h"

class ControladorPdf;

// Superficie de FLTK que escribe un PDF con pdf::Documento: todo lo que se dibuja con
// fl_color, fl_rectf, fl_draw, imagenes... entre begin_page y end_page va al PDF.
// No usa pango ni cairo (FLTK sin ellos no sabe hacer PDF). El texto va con las
// fuentes estandar del PDF (Helvetica, Times, Courier) y fl_width mide con ellas,
// asi que lo maquetado coincide con lo impreso.
class SuperficiePdf : public Fl_Paged_Device {
public:
    SuperficiePdf();
    ~SuperficiePdf() override;

    // Pregunta donde guardar y el tamano y la orientacion de la pagina.
    // 0 = listo, 1 = cancelado, 2 = error (en error).
    int dialogo(const std::string& sugerido, Page_Layout orientacion, std::string& error);
    // Sin preguntar (para --pdf y las pruebas).
    bool empezar(const std::string& ruta, Page_Format formato, Page_Layout orientacion, std::string& error);
    // Escribe el archivo.
    bool terminar(std::string& error);

    int begin_page() override;
    int end_page() override;
    void end_job() override;
    int printable_rect(int* w, int* h) override;
    void margins(int* left, int* top, int* right, int* bottom) override;
    void origin(int x, int y) override;
    void origin(int* x, int* y) override;
    void scale(float sx, float sy = 0) override;
    void rotate(float) override {}
    void translate(int x, int y) override;
    void untranslate() override;

    pdf::Documento& documento() { return doc_; }

private:
    ControladorPdf* ctl_;
    pdf::Documento doc_;
    std::string ruta_;
    double ancho_ = 612, alto_ = 792;
    int margen_ = 12;
    bool empezado_ = false, enPagina_ = false;
};

#endif
