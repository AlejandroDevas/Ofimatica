#include "prueba.h"
#include "../src/calc/formatos_calc.h"
#include "archivo.h"
#include "zip.h"

PRUEBA("ods: ida y vuelta con hojas, formulas y formatos") {
    Libro l;
    l.poner(0, 0, 0, "Producto");
    l.poner(0, 0, 1, "Precio");
    l.poner(0, 1, 0, "Pan");
    l.poner(0, 1, 1, "12.5");
    l.poner(0, 2, 0, "Leche");
    l.poner(0, 2, 1, "20");
    l.poner(0, 3, 1, "=SUMA(B2:B3)");
    l.poner(0, 4, 1, "50%");
    l.poner(0, 5, 0, "'007");
    l.poner(0, 10, 40, "lejos");
    Formato f;
    f.tipo = Formato::MONEDA;
    f.negrita = true;
    f.alineacion = Formato::CENTRO;
    l.ponerFormato(0, 3, 1, f);
    l.ponerAnchoColumna(0, 0, 150);
    int h = l.agregarHoja("Mis datos");
    l.poner(h, 0, 0, "=Hoja1!B4*2");
    l.poner(h, 1, 0, "=SI(A1>10,\"alto\",\"bajo\")");

    std::string ruta = "/tmp/prueba_ofimatica.ods", error;
    CHECK(formatos::guardarOds(l, ruta, error));
    zip::Lector z;
    CHECK(z.abrir(ruta, error));
    CHECK(z.existe("content.xml"));

    Libro r;
    std::string aviso;
    CHECK(formatos::abrirOds(ruta, r, error, aviso));
    CHECK_EQ(error, std::string(""));
    CHECK_EQ(r.hojas(), 2);
    CHECK_EQ(r.nombreHoja(1), std::string("Mis datos"));
    CHECK_EQ(r.crudo(0, 0, 0), std::string("Producto"));
    CHECK_EQ(r.crudo(0, 3, 1), std::string("=SUMA(B2:B3)"));
    CHECK_EQ(r.mostrar(0, 3, 1), std::string("$32.50"));
    CHECK(r.formato(0, 3, 1) == f);
    CHECK_EQ(r.mostrar(0, 4, 1), std::string("50%"));
    CHECK_EQ(r.mostrar(0, 5, 0), std::string("007"));
    CHECK_EQ(r.crudo(0, 10, 40), std::string("lejos"));
    CHECK_EQ(r.anchoColumna(0, 0), 150);
    CHECK_EQ(r.anchoColumna(0, 1), Libro::ANCHO_COLUMNA);
    CHECK_EQ(r.crudo(1, 0, 0), std::string("=Hoja1!B4*2"));
    CHECK_EQ(r.mostrar(1, 1, 0), std::string("alto"));
    archivo::borrar(ruta);
}

PRUEBA("ods: filas y columnas repetidas como las escribe LibreOffice") {
    std::string content =
        "<?xml version=\"1.0\"?><office:document-content xmlns:office=\"o\" xmlns:table=\"t\" xmlns:text=\"x\">"
        "<office:body><office:spreadsheet><table:table table:name=\"Ventas\">"
        "<table:table-column table:number-columns-repeated=\"16384\"/>"
        "<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"3\"><text:p>3</text:p></table:table-cell>"
        "<table:table-cell table:number-columns-repeated=\"2\" office:value-type=\"string\"><text:p>x</text:p></table:table-cell>"
        "<table:table-cell table:formula=\"of:=[.A1]*2\" office:value-type=\"float\" office:value=\"6\"><text:p>6</text:p></table:table-cell>"
        "<table:table-cell table:number-columns-repeated=\"16380\"/></table:table-row>"
        "<table:table-row table:number-rows-repeated=\"1048575\"><table:table-cell table:number-columns-repeated=\"16384\"/></table:table-row>"
        "</table:table></office:spreadsheet></office:body></office:document-content>";
    std::string datos = zip::crear({{"mimetype", "application/vnd.oasis.opendocument.spreadsheet", false},
                                    {"content.xml", content, true}});
    std::string ruta = "/tmp/prueba_lo.ods", error, aviso;
    CHECK(archivo::escribir(ruta, datos));
    Libro l;
    CHECK(formatos::abrirOds(ruta, l, error, aviso));
    CHECK_EQ(l.nombreHoja(0), std::string("Ventas"));
    CHECK_EQ(l.crudo(0, 0, 2), std::string("x"));
    CHECK_EQ(l.mostrar(0, 0, 3), std::string("6"));
    CHECK_EQ(l.cantidadCeldas(0), static_cast<size_t>(4));
    CHECK_EQ(aviso, std::string(""));
    archivo::borrar(ruta);
}
