#include "prueba.h"
#include "../src/calc/formatos_calc.h"
#include "archivo.h"
#include "zip.h"
#include "odf.h"
#include "../src/calc/libro.h"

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

    std::string ruta = temporal("prueba_ofimatica.ods"), error;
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
    std::string ruta = temporal("prueba_lo.ods"), error, aviso;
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

PRUEBA("xlsx: textos, numeros, formulas compartidas y formatos") {
    std::string wb =
        "<workbook xmlns:r=\"r\"><sheets><sheet name=\"Ventas\" sheetId=\"1\" r:id=\"rId1\"/>"
        "<sheet name=\"Otra hoja\" sheetId=\"2\" r:id=\"rId2\"/></sheets></workbook>";
    std::string rels =
        "<Relationships><Relationship Id=\"rId1\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Target=\"/xl/worksheets/sheet2.xml\"/></Relationships>";
    std::string ss = "<sst><si><t>Producto</t></si><si><r><t>Pre</t></r><r><rPr><b/></rPr><t>cio</t></r></si><si><t>123</t></si></sst>";
    std::string st =
        "<styleSheet><numFmts><numFmt numFmtId=\"164\" formatCode=\"&quot;$&quot;#,##0.00\"/></numFmts>"
        "<fonts><font/><font><b/></font></fonts>"
        "<cellXfs><xf numFmtId=\"0\" fontId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\"/><xf numFmtId=\"164\" fontId=\"0\"/>"
        "<xf numFmtId=\"14\" fontId=\"0\"/><xf numFmtId=\"9\" fontId=\"0\"/></cellXfs></styleSheet>";
    std::string s1 =
        "<worksheet><cols><col min=\"1\" max=\"1\" width=\"20\"/></cols><sheetData>"
        "<row r=\"1\"><c r=\"A1\" t=\"s\" s=\"1\"><v>0</v></c><c r=\"B1\" t=\"s\"><v>1</v></c></row>"
        "<row r=\"2\"><c r=\"A2\" t=\"s\"><v>2</v></c><c r=\"B2\" s=\"2\"><v>10.5</v></c><c r=\"C2\"><f t=\"shared\" ref=\"C2:C3\" si=\"0\">B2*2</f><v>21</v></c></row>"
        "<row r=\"3\"><c r=\"B3\" s=\"2\"><v>4</v></c><c r=\"C3\"><f t=\"shared\" si=\"0\"/><v>8</v></c><c r=\"D3\"><f>SUM(B2:B3)</f><v>14.5</v></c></row>"
        "<row r=\"4\"><c r=\"A4\" s=\"3\"><v>45000</v></c><c r=\"B4\" s=\"4\"><v>0.25</v></c><c r=\"C4\" t=\"b\"><v>1</v></c>"
        "<c r=\"D4\"><f>XLOOKUP(1,B2:B3,C2:C3)</f><v>99</v></c><c r=\"E4\" t=\"inlineStr\"><is><t>suelto</t></is></c></row>"
        "</sheetData></worksheet>";
    std::string s2 = "<worksheet><sheetData><row r=\"1\"><c r=\"A1\"><f>Ventas!D3*2</f><v>29</v></c></row></sheetData></worksheet>";
    std::string datos = zip::crear({{"xl/workbook.xml", wb, true}, {"xl/_rels/workbook.xml.rels", rels, true},
                                    {"xl/sharedStrings.xml", ss, true}, {"xl/styles.xml", st, true},
                                    {"xl/worksheets/sheet1.xml", s1, true}, {"xl/worksheets/sheet2.xml", s2, true}});
    std::string ruta = temporal("prueba_ofimatica.xlsx"), error, aviso;
    CHECK(archivo::escribir(ruta, datos));
    Libro l;
    CHECK(formatos::abrirXlsx(ruta, l, error, aviso));
    CHECK_EQ(l.hojas(), 2);
    CHECK_EQ(l.nombreHoja(0), std::string("Ventas"));
    CHECK_EQ(l.crudo(0, 0, 1), std::string("Precio"));
    CHECK(l.formato(0, 0, 0).negrita);
    CHECK_EQ(l.crudo(0, 1, 0), std::string("'123"));       // texto que parece numero
    CHECK_EQ(l.mostrar(0, 1, 1), std::string("$10.50"));
    CHECK_EQ(l.crudo(0, 2, 2), std::string("=B3*2"));        // formula compartida desplazada
    CHECK_EQ(l.crudo(0, 2, 3), std::string("=SUMA(B2:B3)"));
    CHECK_EQ(l.mostrar(0, 2, 3), std::string("14.5"));
    CHECK_EQ(l.formato(0, 3, 0).tipo, Formato::FECHA);
    CHECK_EQ(l.mostrar(0, 3, 0), std::string("15/03/2023"));
    CHECK_EQ(l.mostrar(0, 3, 1), std::string("25%"));
    CHECK_EQ(l.mostrar(0, 3, 2), std::string("VERDADERO"));
    CHECK_EQ(l.crudo(0, 3, 3), std::string("99"));           // funcion desconocida: el valor
    CHECK_EQ(l.crudo(0, 3, 4), std::string("suelto"));
    CHECK_EQ(l.anchoColumna(0, 0), 145);
    CHECK_EQ(l.mostrar(1, 0, 0), std::string("29"));
    CHECK(aviso.find("1 fórmulas") != std::string::npos);
    archivo::borrar(ruta);
}

PRUEBA("ods y xlsx: colores y bordes") {
    Libro l;
    Formato f;
    f.fondo = 0xFFEE88;
    f.colorLetra = 0xC00000;
    f.bordes = Formato::ARRIBA | Formato::ABAJO | Formato::IZQ | Formato::DER;
    l.poner(0, 0, 0, "título");
    l.ponerFormato(0, 0, 0, f);
    Formato g;
    g.bordes = Formato::ABAJO;
    l.ponerFormato(0, 1, 2, g);   // una celda vacia con borde: tambien se guarda
    std::string ruta = temporal("prueba_colores.ods"), error, aviso;
    CHECK(formatos::guardarOds(l, ruta, error));
    Libro r;
    CHECK(formatos::abrirOds(ruta, r, error, aviso));
    CHECK(r.formato(0, 0, 0) == f);
    CHECK_EQ(r.formato(0, 1, 2).bordes, static_cast<int>(Formato::ABAJO));
    CHECK_EQ(r.formato(0, 1, 1).bordes, 0);
    archivo::borrar(ruta);

    std::string wb = "<workbook><sheets><sheet name=\"H\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>";
    std::string rels = "<Relationships><Relationship Id=\"rId1\" Target=\"worksheets/sheet1.xml\"/></Relationships>";
    std::string st = "<styleSheet><fonts><font/><font><b/><color rgb=\"FF1F4E79\"/></font><font><color theme=\"1\"/></font></fonts>"
                     "<fills><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
                     "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFDDEBF7\"/></patternFill></fill></fills>"
                     "<borders><border/><border><left style=\"thin\"/><right/><top style=\"medium\"><color auto=\"1\"/></top><bottom style=\"none\"/></border></borders>"
                     "<cellXfs><xf/><xf fontId=\"1\" fillId=\"2\" borderId=\"1\"/><xf fontId=\"2\" fillId=\"1\"/></cellXfs></styleSheet>";
    std::string s1 = "<worksheet><sheetData><row r=\"1\"><c r=\"A1\" s=\"1\" t=\"inlineStr\"><is><t>x</t></is></c>"
                     "<c r=\"B1\" s=\"2\"><v>1</v></c></row></sheetData></worksheet>";
    archivo::escribir(ruta = temporal("prueba_colores.xlsx"), zip::crear({{"xl/workbook.xml", wb, true}, {"xl/_rels/workbook.xml.rels", rels, true},
                                                                     {"xl/styles.xml", st, true}, {"xl/worksheets/sheet1.xml", s1, true}}));
    Libro x;
    CHECK(formatos::abrirXlsx(ruta, x, error, aviso));
    const Formato& a = x.formato(0, 0, 0);
    CHECK(a.negrita);
    CHECK_EQ(a.colorLetra, 0x1F4E79L);
    CHECK_EQ(a.fondo, 0xDDEBF7L);
    CHECK_EQ(a.bordes, static_cast<int>(Formato::IZQ | Formato::ARRIBA));
    const Formato& b = x.formato(0, 0, 1);           // color de tema y patron gris: sin color
    CHECK_EQ(b.colorLetra, static_cast<long>(Formato::SIN_COLOR));
    CHECK_EQ(b.fondo, static_cast<long>(Formato::SIN_COLOR));
    archivo::borrar(ruta);
}

PRUEBA("celdas combinadas: modelo, filas insertadas e instantanea") {
    Libro l;
    l.poner(0, 0, 0, "Título");
    l.poner(0, 0, 1, "se pierde");
    l.poner(0, 1, 1, "=1+1");
    CHECK(!l.combinar(0, 2, 2, 2, 2));               // una sola celda: nada
    CHECK(l.combinar(0, 0, 0, 1, 2));                 // A1:C2
    CHECK_EQ(l.crudo(0, 0, 0), std::string("Título"));
    CHECK_EQ(l.crudo(0, 0, 1), std::string(""));
    CHECK_EQ(l.crudo(0, 1, 1), std::string(""));
    const Libro::Combinada* m = l.combinadaEn(0, 1, 2);
    CHECK(m != nullptr);
    if (m) CHECK_EQ(m->c2, 2);
    CHECK(l.combinadaEn(0, 2, 0) == nullptr);
    int f1 = 1, c1 = 2, f2 = 3, c2 = 3;               // C2:D4 corta la combinada
    l.ampliar(0, f1, c1, f2, c2);
    CHECK_EQ(f1, 0); CHECK_EQ(c1, 0); CHECK_EQ(f2, 3); CHECK_EQ(c2, 3);

    l.insertarFilas(0, 1, 2);                         // dentro: crece
    CHECK(l.combinadaEn(0, 3, 0) != nullptr);
    CHECK(l.combinadaEn(0, 4, 0) == nullptr);
    l.insertarColumnas(0, 0, 1);                      // antes: se corre
    CHECK(l.combinadaEn(0, 0, 0) == nullptr);
    CHECK(l.combinadaEn(0, 0, 3) != nullptr);
    Libro::Instantanea ins = l.instantanea();
    l.eliminarColumnas(0, 2, 2);                      // quedan B..B: una columna, 4 filas
    m = l.combinadaEn(0, 0, 1);
    CHECK(m != nullptr);
    if (m) { CHECK_EQ(m->c2, 1); CHECK_EQ(m->f2, 3); }
    l.eliminarFilas(0, 1, 3);                         // queda una sola celda: deja de estar combinada
    CHECK(l.combinadas(0).empty());
    l.restaurar(ins);
    CHECK_EQ(l.combinadas(0).size(), static_cast<size_t>(1));
    CHECK_EQ(l.descombinar(0, 2, 2, 2, 2), 1);
    CHECK(l.combinadas(0).empty());
}

PRUEBA("celdas combinadas: ODS ida y vuelta, como LibreOffice y XLSX") {
    Libro l;
    l.poner(0, 0, 0, "Ventas del año");
    l.poner(0, 3, 1, "5");
    l.combinar(0, 0, 0, 0, 3);                        // A1:D1
    l.combinar(0, 2, 1, 3, 1);                        // B3:B4, la primera vacia
    std::string ruta = temporal("prueba_combinadas.ods"), error, aviso;
    CHECK(formatos::guardarOds(l, ruta, error));
    Libro r;
    CHECK(formatos::abrirOds(ruta, r, error, aviso));
    CHECK_EQ(r.combinadas(0).size(), static_cast<size_t>(2));
    const Libro::Combinada* m = r.combinadaEn(0, 0, 3);
    CHECK(m && m->f1 == 0 && m->c1 == 0 && m->f2 == 0);
    m = r.combinadaEn(0, 3, 1);
    CHECK(m && m->f1 == 2 && m->c1 == 1 && m->c2 == 1);
    CHECK_EQ(r.crudo(0, 0, 0), std::string("Ventas del año"));
    archivo::borrar(ruta);

    // LibreOffice: la celda cubierta guarda el contenido que quedo escondido
    std::string content =
        "<?xml version=\"1.0\"?><office:document-content xmlns:office=\"o\" xmlns:table=\"t\" xmlns:text=\"x\">"
        "<office:body><office:spreadsheet><table:table table:name=\"H\">"
        "<table:table-column table:number-columns-repeated=\"1024\"/>"
        "<table:table-row><table:table-cell table:number-columns-spanned=\"2\" table:number-rows-spanned=\"2\" office:value-type=\"string\"><text:p>a</text:p></table:table-cell>"
        "<table:covered-table-cell office:value-type=\"string\"><text:p>oculto</text:p></table:covered-table-cell>"
        "<table:table-cell table:number-columns-repeated=\"1022\"/></table:table-row>"
        "<table:table-row><table:covered-table-cell table:number-columns-repeated=\"2\"/><table:table-cell office:value-type=\"float\" office:value=\"7\"><text:p>7</text:p></table:table-cell></table:table-row>"
        "<table:table-row><table:table-cell table:number-columns-spanned=\"999999\" table:number-rows-spanned=\"999999\"/></table:table-row>"
        "</table:table></office:spreadsheet></office:body></office:document-content>";
    CHECK(archivo::escribir(ruta = temporal("prueba_combinadas_lo.ods"),
                            zip::crear({{"mimetype", "application/vnd.oasis.opendocument.spreadsheet", false}, {"content.xml", content, true}})));
    Libro lo;
    CHECK(formatos::abrirOds(ruta, lo, error, aviso));
    CHECK_EQ(lo.combinadas(0).size(), static_cast<size_t>(1));   // la enorme se ignora
    CHECK(lo.combinadaEn(0, 1, 1) != nullptr);
    CHECK_EQ(lo.crudo(0, 0, 1), std::string(""));
    CHECK_EQ(lo.mostrar(0, 1, 2), std::string("7"));
    archivo::borrar(ruta);

    std::string wb = "<workbook><sheets><sheet name=\"H\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>";
    std::string rels = "<Relationships><Relationship Id=\"rId1\" Target=\"worksheets/sheet1.xml\"/></Relationships>";
    std::string s1 = "<worksheet><sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>t</t></is></c></row></sheetData>"
                     "<mergeCells count=\"3\"><mergeCell ref=\"A1:C1\"/><mergeCell ref=\"E5:D2\"/><mergeCell ref=\"basura\"/></mergeCells></worksheet>";
    CHECK(archivo::escribir(ruta = temporal("prueba_combinadas.xlsx"),
                            zip::crear({{"xl/workbook.xml", wb, true}, {"xl/_rels/workbook.xml.rels", rels, true}, {"xl/worksheets/sheet1.xml", s1, true}})));
    Libro x;
    CHECK(formatos::abrirXlsx(ruta, x, error, aviso));
    CHECK_EQ(x.combinadas(0).size(), static_cast<size_t>(2));
    m = x.combinadaEn(0, 4, 4);
    CHECK(m && m->f1 == 1 && m->c1 == 3);
    archivo::borrar(ruta);
}

PRUEBA("primera fila fija: ODS ida y vuelta, settings de LibreOffice y XLSX") {
    Libro l;
    l.poner(0, 0, 0, "x");
    int h = l.agregarHoja("Datos");
    l.poner(h, 0, 0, "Mes");
    l.ponerFilaFija(h, true);
    l.insertarFilas(h, 3, 1);                          // no se pierde al mover filas
    CHECK(l.filaFija(h));
    CHECK(!l.filaFija(0));
    std::string ruta = temporal("prueba_fija.ods"), error, aviso;
    CHECK(formatos::guardarOds(l, ruta, error));
    Libro r;
    CHECK(formatos::abrirOds(ruta, r, error, aviso));
    CHECK(!r.filaFija(0));
    CHECK(r.filaFija(1));
    archivo::borrar(ruta);

    // LibreOffice con tres filas congeladas en una hoja y una en otra: solo la segunda cuenta
    std::string content =
        "<?xml version=\"1.0\"?><office:document-content><office:body><office:spreadsheet>"
        "<table:table table:name=\"A\"><table:table-row><table:table-cell/></table:table-row></table:table>"
        "<table:table table:name=\"B\"><table:table-row><table:table-cell/></table:table-row></table:table>"
        "</office:spreadsheet></office:body></office:document-content>";
    std::string ajustes =
        "<office:document-settings><office:settings><config:config-item-set config:name=\"ooo:view-settings\">"
        "<config:config-item-map-indexed config:name=\"Views\"><config:config-item-map-entry>"
        "<config:config-item-map-named config:name=\"Tables\">"
        "<config:config-item-map-entry config:name=\"A\"><config:config-item config:name=\"VerticalSplitMode\" config:type=\"short\">2</config:config-item>"
        "<config:config-item config:name=\"VerticalSplitPosition\" config:type=\"int\">3</config:config-item></config:config-item-map-entry>"
        "<config:config-item-map-entry config:name=\"B\"><config:config-item config:name=\"VerticalSplitMode\" config:type=\"short\">2</config:config-item>"
        "<config:config-item config:name=\"VerticalSplitPosition\" config:type=\"int\">1</config:config-item></config:config-item-map-entry>"
        "</config:config-item-map-named></config:config-item-map-entry></config:config-item-map-indexed>"
        "</config:config-item-set></office:settings></office:document-settings>";
    CHECK(archivo::escribir(ruta = temporal("prueba_fija_lo.ods"),
                            zip::crear({{"mimetype", "application/vnd.oasis.opendocument.spreadsheet", false},
                                        {"content.xml", content, true}, {"settings.xml", ajustes, true}})));
    Libro lo;
    CHECK(formatos::abrirOds(ruta, lo, error, aviso));
    CHECK(!lo.filaFija(0));
    CHECK(lo.filaFija(1));
    archivo::borrar(ruta);

    std::string wb = "<workbook><sheets><sheet name=\"H\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"I\" sheetId=\"2\" r:id=\"rId2\"/></sheets></workbook>";
    std::string rels = "<Relationships><Relationship Id=\"rId1\" Target=\"worksheets/sheet1.xml\"/>"
                       "<Relationship Id=\"rId2\" Target=\"worksheets/sheet2.xml\"/></Relationships>";
    std::string s1 = "<worksheet><sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/>"
                     "</sheetView></sheetViews><sheetData/></worksheet>";
    std::string s2 = "<worksheet><sheetViews><sheetView><pane ySplit=\"1\" state=\"split\"/></sheetView></sheetViews><sheetData/></worksheet>";
    CHECK(archivo::escribir(ruta = temporal("prueba_fija.xlsx"),
                            zip::crear({{"xl/workbook.xml", wb, true}, {"xl/_rels/workbook.xml.rels", rels, true},
                                        {"xl/worksheets/sheet1.xml", s1, true}, {"xl/worksheets/sheet2.xml", s2, true}})));
    Libro x;
    CHECK(formatos::abrirXlsx(ruta, x, error, aviso));
    CHECK(x.filaFija(0));
    CHECK(!x.filaFija(1));
    archivo::borrar(ruta);
}

PRUEBA("odf: alEmpaquetar recibe las partes y no escribe (autoguardado en otro hilo)") {
    Libro lb;
    lb.poner(0, 0, 0, "hola");
    lb.poner(0, 1, 0, "=LARGO(A1)");
    std::string ruta = temporal("mi_ofimatica_empaquetar.ods"), err;
    archivo::borrar(ruta);
    std::vector<zip::Entrada> partes;
    std::string rutaVista;
    odf::alEmpaquetar = [&](const std::string& r, std::vector<zip::Entrada> p) { rutaVista = r; partes = std::move(p); };
    bool ok = formatos::guardarOds(lb, ruta, err);
    odf::alEmpaquetar = nullptr;
    CHECK(ok);
    CHECK(!archivo::existe(ruta));   // no se escribio nada
    CHECK_EQ(rutaVista, ruta);
    CHECK(partes.size() >= 4);
    CHECK_EQ(partes[0].nombre, std::string("mimetype"));
    // lo que hace el hilo: comprimir y escribir; el archivo abre igual
    CHECK(archivo::escribir(ruta, zip::crear(partes, 1)));
    Libro otro;
    std::string aviso;
    CHECK(formatos::abrirOds(ruta, otro, err, aviso));
    CHECK_EQ(otro.mostrar(0, 1, 0), std::string("4"));
    archivo::borrar(ruta);
}
