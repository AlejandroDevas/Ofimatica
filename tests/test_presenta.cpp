#include "prueba.h"
#include "../src/presenta/formatos_presenta.h"
#include "archivo.h"
#include "zip.h"

PRUEBA("presenta: plantillas") {
    Presentacion p;
    CHECK_EQ(p.diapositivas.size(), static_cast<size_t>(1));
    CHECK_EQ(p.diapositivas[0].cajas.size(), static_cast<size_t>(2));
    Diapositiva d = Presentacion::dePlantilla(Presentacion::DOS_COLUMNAS);
    CHECK_EQ(d.cajas.size(), static_cast<size_t>(3));
    CHECK(d.cajas[1].vinetas);
    CHECK(d.cajas[2].x > d.cajas[1].x + d.cajas[1].w - 1);
}

PRUEBA("presenta: imagenes compartidas y limpieza") {
    Presentacion p;
    std::string a = p.agregarImagen("bytesA", "png");
    std::string b = p.agregarImagen("bytesB", "jpg");
    CHECK_EQ(p.agregarImagen("bytesA", "png"), a);
    CHECK(a != b);
    Caja c;
    c.tipo = Caja::IMAGEN;
    c.imagen = b;
    p.diapositivas[0].cajas.push_back(c);
    p.limpiarImagenes();
    CHECK_EQ(p.imagenes.size(), static_cast<size_t>(1));
    CHECK(p.imagenes.count(b) == 1);
}

PRUEBA("presenta: ODP ida y vuelta") {
    Presentacion p;
    p.diapositivas[0].cajas[0].texto = "Mi charla";
    p.diapositivas[0].cajas[1].texto = "con  dos espacios & <símbolos>";
    Diapositiva d = Presentacion::dePlantilla(Presentacion::TITULO_Y_VINETAS);
    d.cajas[1].texto = "uno\ndos\ntres";
    p.diapositivas.push_back(d);
    Diapositiva im = Presentacion::dePlantilla(Presentacion::TITULO_E_IMAGEN);
    im.cajas[1].imagen = p.agregarImagen(std::string("\x89PNG\r\n\x1a\n datos", 14), "png");
    p.diapositivas.push_back(im);
    p.diapositivas.push_back(Presentacion::dePlantilla(Presentacion::TITULO_E_IMAGEN));   // marco vacio

    std::string ruta = "/tmp/prueba_ofimatica.odp", error;
    CHECK(formatos::guardarOdp(p, ruta, error));
    zip::Lector z;
    CHECK(z.abrir(ruta, error));
    CHECK(z.existe("Pictures/img1.png"));

    Presentacion r;
    CHECK(formatos::abrirOdp(ruta, r, error));
    CHECK_EQ(error, std::string(""));
    CHECK_EQ(r.diapositivas.size(), p.diapositivas.size());
    for (size_t i = 0; i < p.diapositivas.size() && i < r.diapositivas.size(); i++) {
        CHECK_EQ(r.diapositivas[i].cajas.size(), p.diapositivas[i].cajas.size());
        for (size_t k = 0; k < p.diapositivas[i].cajas.size() && k < r.diapositivas[i].cajas.size(); k++) {
            const Caja& a = p.diapositivas[i].cajas[k];
            const Caja& b = r.diapositivas[i].cajas[k];
            CHECK_EQ(b.texto, a.texto);
            CHECK_EQ(b.x, a.x);
            CHECK_EQ(b.w, a.w);
            CHECK_EQ(b.tamano, a.tamano);
            CHECK_EQ(b.negrita, a.negrita);
            CHECK_EQ(b.vinetas, a.vinetas);
            CHECK_EQ(b.alineacion, a.alineacion);
            CHECK_EQ(b.tipo, a.tipo);
            CHECK_EQ(b.imagen, a.imagen);
        }
    }
    CHECK(r.imagenes == p.imagenes);
    archivo::borrar(ruta);
}
