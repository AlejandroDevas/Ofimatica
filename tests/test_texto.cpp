#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "prueba.h"
#include <cstdio>
#include "../src/texto/corrector.h"
#include "../src/comun/archivo.h"
#include "../src/comun/zip.h"
#include "../src/texto/doc_texto.h"
#include "../src/texto/formatos_texto.h"

using namespace estilo;

static DocTexto ejemplo() {
    DocTexto d;
    d.agregar("Mi título", TITULO1, 0);
    d.agregar("\n", TITULO1, 0);
    d.agregar("Texto ", NORMAL, 0);
    d.agregar("negrita", NORMAL, NEGRITA);
    d.agregar(" y ", NORMAL, 0);
    d.agregar("cursiva subrayada", NORMAL, CURSIVA | SUBRAYADO);
    d.agregar(", con  dos espacios\ty tab.", NORMAL, 0);
    d.agregar("\n", NORMAL, 0);
    d.agregar(VINETA, NORMAL, 0);
    d.agregar("uno", NORMAL, 0);
    d.agregar("\n", NORMAL, 0);
    d.agregar(VINETA, NORMAL, 0);
    d.agregar("dos", NORMAL, NEGRITA);
    d.agregar("\n", NORMAL, 0);
    d.agregar("Sub", TITULO2, 0);
    d.normalizar();
    return d;
}

PRUEBA("texto: codigos de estilo") {
    for (int p = 0; p < CANT_PARRAFOS; p++)
        for (int b = 0; b < 8; b++)
            for (int o = 0; o < 2; o++) {
                char c = codigo(p, b, o);
                CHECK_EQ(parrafo(c), p);
                CHECK_EQ(bits(c), b);
                CHECK(static_cast<unsigned char>(c) - 'A' < CANT_ESTILOS);
                CHECK_EQ(ortografia(c), o && !(b & SUBRAYADO));   // el subrayado tapa la marca
            }
}

PRUEBA("texto: parrafos y tramos") {
    DocTexto d = ejemplo();
    auto ps = d.parrafos();
    CHECK_EQ(static_cast<int>(ps.size()), 5);
    CHECK_EQ(ps[0].tipo, static_cast<int>(TITULO1));
    CHECK(ps[2].lista && ps[3].lista && !ps[1].lista);
    CHECK_EQ(ps[4].tipo, static_cast<int>(TITULO2));
    auto ts = d.tramos(ps[1].inicio, ps[1].fin);
    CHECK_EQ(static_cast<int>(ts.size()), 5);
    CHECK_EQ(ts[1].bits, static_cast<int>(NEGRITA));
}

PRUEBA("texto: ODT ida y vuelta") {
    DocTexto d = ejemplo();
    std::string r = temporal("mi_ofimatica_prueba.odt"), err;
    CHECK(formatos::guardarOdt(d, r, err));
    DocTexto e;
    CHECK(formatos::abrirOdt(r, e, err));
    CHECK_EQ(e.texto, d.texto);
    CHECK_EQ(e.estilos, d.estilos);
    if (std::system("command -v unzip >/dev/null 2>&1") == 0)
        CHECK_EQ(std::system(("unzip -tq " + r + " >/dev/null").c_str()), 0);
    archivo::borrar(r);
}

PRUEBA("texto: ODT al estilo LibreOffice") {
    // Estilos con padres, parrafo con estilo automatico de titulo, tabla y nota.
    std::string content = R"(<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="o" xmlns:style="s" xmlns:text="t" xmlns:fo="f" xmlns:table="ta">
<office:automatic-styles>
 <style:style style:name="P1" style:family="paragraph" style:parent-style-name="Heading_20_2"/>
 <style:style style:name="P2" style:family="paragraph" style:parent-style-name="Standard">
   <style:text-properties fo:font-weight="bold"/></style:style>
 <style:style style:name="T1" style:family="text"><style:text-properties fo:font-style="italic"/></style:style>
 <style:style style:name="T2" style:family="text"><style:text-properties fo:font-weight="normal"/></style:style>
</office:automatic-styles>
<office:body><office:text>
 <text:sequence-decls/>
 <text:p text:style-name="P1">Título por estilo</text:p>
 <text:p text:style-name="P2">todo negrita <text:span text:style-name="T2">menos esto</text:span></text:p>
 <text:p>  espacios
   colapsados <text:span text:style-name="T1">cur</text:span><text:s text:c="2"/>fin<text:note><text:note-citation>1</text:note-citation><text:note-body><text:p>nota</text:p></text:note-body></text:note></text:p>
 <table:table><table:table-row><table:table-cell><text:p>a</text:p></table:table-cell><table:table-cell><text:p>b</text:p></table:table-cell></table:table-row></table:table>
</office:text></office:body></office:document-content>)";
    std::string r = temporal("mi_ofimatica_prueba2.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false},
                                     {"content.xml", content, true}}));
    DocTexto d;
    CHECK(formatos::abrirOdt(r, d, err));
    CHECK_EQ(d.texto, std::string("Título por estilo\ntodo negrita menos esto\nespacios colapsados cur  fin[1]\na\x1f" "b"));
    auto ps = d.parrafos();
    CHECK_EQ(ps[0].tipo, static_cast<int>(TITULO2));
    CHECK_EQ(bits(d.estilos[ps[1].inicio]), static_cast<int>(NEGRITA));
    CHECK_EQ(bits(d.estilos[ps[1].fin - 1]), 0);   // "menos esto" quita la negrita
    size_t cur = d.texto.find("cur");
    CHECK_EQ(bits(d.estilos[cur]), static_cast<int>(CURSIVA));
    archivo::borrar(r);
}

PRUEBA("texto: ODT de otro tipo se rechaza") {
    std::string r = temporal("mi_ofimatica_prueba3.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.spreadsheet", false},
                                     {"content.xml", "<a/>", true}}));
    DocTexto d;
    CHECK(!formatos::abrirOdt(r, d, err));
    CHECK(!err.empty());
    archivo::borrar(r);
}

PRUEBA("texto: Markdown ida y vuelta") {
    DocTexto d = ejemplo();
    std::string md = formatos::aMarkdown(d);
    CHECK(md.find("# Mi título\n") == 0);
    CHECK(md.find("**negrita**") != std::string::npos);
    CHECK(md.find("<u>*cursiva subrayada*</u>") != std::string::npos);
    CHECK(md.find("- uno\n- **dos**\n") != std::string::npos);
    DocTexto e = formatos::deMarkdown(md);
    CHECK_EQ(e.texto, d.texto);
    CHECK_EQ(e.estilos, d.estilos);
}

PRUEBA("texto: Markdown de afuera") {
    DocTexto d = formatos::deMarkdown("Linea uno\nsigue igual\n\n#### Chico\n* item con __negrita__ y _cursiva_\n\nnombre_con_guiones 2\\*3");
    CHECK_EQ(d.texto, std::string("Linea uno sigue igual\nChico\n\xE2\x80\xA2 item con negrita y cursiva\nnombre_con_guiones 2*3"));
    auto ps = d.parrafos();
    CHECK_EQ(ps[1].tipo, static_cast<int>(TITULO3));
    CHECK(ps[2].lista);
    CHECK_EQ(bits(d.estilos[d.texto.find("negrita")]), static_cast<int>(NEGRITA));
    CHECK_EQ(bits(d.estilos[d.texto.find("cursiva")]), static_cast<int>(CURSIVA));
    CHECK_EQ(bits(d.estilos[d.texto.find("con_")]), 0);
}

PRUEBA("texto: importar DOCX") {
    std::string documento = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>
<w:p><w:pPr><w:pStyle w:val="Ttulo1"/></w:pPr><w:r><w:t>Informe</w:t></w:r></w:p>
<w:p><w:r><w:t xml:space="preserve">Hola </w:t></w:r><w:r><w:rPr><w:b/><w:i w:val="0"/></w:rPr><w:t>mundo</w:t></w:r>
<w:hyperlink><w:r><w:rPr><w:u w:val="single"/></w:rPr><w:t xml:space="preserve"> enlace</w:t></w:r></w:hyperlink>
<w:del><w:r><w:delText>borrado</w:delText></w:r></w:del><w:r><w:tab/><w:t>fin</w:t></w:r></w:p>
<w:p><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>item</w:t></w:r></w:p>
<w:tbl><w:tr><w:tc><w:p><w:r><w:t>a</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>b</w:t></w:r></w:p></w:tc></w:tr></w:tbl>
<w:sectPr/></w:body></w:document>)";
    std::string estilos = R"(<w:styles xmlns:w="w"><w:style w:type="paragraph" w:styleId="Ttulo1"><w:name w:val="heading 1"/><w:rPr><w:b/></w:rPr></w:style></w:styles>)";
    std::string r = temporal("mi_ofimatica_prueba.docx"), err;
    archivo::escribir(r, zip::crear({{"word/document.xml", documento, true}, {"word/styles.xml", estilos, true}}));
    DocTexto d;
    CHECK(formatos::abrirDocx(r, d, err));
    CHECK_EQ(d.texto, std::string("Informe\nHola mundo enlace\tfin\n\xE2\x80\xA2 item\na\x1f" "b"));
    auto ps = d.parrafos();
    CHECK_EQ(ps[0].tipo, static_cast<int>(TITULO1));
    CHECK_EQ(bits(d.estilos[0]), 0);   // la negrita del estilo de titulo no se copia
    CHECK_EQ(bits(d.estilos[d.texto.find("mundo")]), static_cast<int>(NEGRITA));
    CHECK_EQ(bits(d.estilos[d.texto.find("enlace")]), static_cast<int>(SUBRAYADO));
    CHECK(ps[2].lista);
    archivo::borrar(r);
}

PRUEBA("texto: pegar una tabla de la hoja de calculo") {
    std::string r;
    CHECK(!tablaDeTsv("una sola linea\tcon tab", r));
    CHECK(!tablaDeTsv("a\tb\nc\n", r));             // filas distintas: no es tabla
    CHECK(!tablaDeTsv("texto normal\nen dos lineas\n", r));
    CHECK(tablaDeTsv("Producto\tPrecio\nManzanas verdes\t1.5\n\"con\ttab\"\t2\n", r));
    CHECK_EQ(r, std::string("Producto\x1fPrecio\nManzanas verdes\x1f" "1.5\ncon tab\x1f" "2"));
    CHECK(tablaDeTsv("a\x1f" "b\tc\nd\te\n", r));   // un separador que venga de afuera es un espacio
    CHECK_EQ(r, std::string("a b\x1f" "c\nd\x1f" "e"));
}

// Documento con una tabla de 2 x 3 entre dos parrafos: titulos en negrita y una
// fila centrada. La primera celda de una fila empieza con "1. ": no es lista.
static DocTexto conTabla() {
    DocTexto d;
    d.agregar("Antes", NORMAL, 0);
    d.agregar("\n", NORMAL, 0);
    d.agregar("Producto", NORMAL, NEGRITA);
    d.agregarCelda();
    d.agregar("Precio", NORMAL, NEGRITA);
    d.agregarCelda();
    d.agregar("Nota", NORMAL, NEGRITA);
    d.agregar("\n", NORMAL, 0);
    d.formatoFinal = CENTRO;
    d.agregar("1. Manzanas", NORMAL, 0);
    d.agregarCelda();
    d.agregar("12,50", NORMAL, 0);
    d.agregarCelda();
    d.agregar("\n", NORMAL, 0);
    d.formatoFinal = 0;
    d.agregar("Después", NORMAL, CURSIVA);
    d.normalizar();
    return d;
}

PRUEBA("texto: tablas en el modelo") {
    DocTexto d = conTabla();
    auto ps = d.parrafos();
    CHECK_EQ(ps.size(), static_cast<size_t>(4));
    CHECK(!ps[0].fila);
    CHECK(ps[1].fila && ps[2].fila);
    CHECK(!ps[2].lista);   // "1. Manzanas" es una celda, no un elemento de lista
    CHECK_EQ(ps[2].alineacion, static_cast<int>(CENTRO));
    CHECK_EQ(cantidadCeldas(d.texto, ps[1].inicio, ps[1].fin), 3);
    CHECK_EQ(cantidadCeldas(d.texto, ps[0].inicio, ps[0].fin), 1);
    CHECK_EQ(tablaVacia(2, 3), std::string("\x1f\x1f\n\x1f\x1f"));
    CHECK_EQ(celdasComoTab("a\x1f" "b"), std::string("a\tb"));
    // lo que viene de afuera no trae separadores
    DocTexto e;
    e.ponerTextoPlano("a\x1f" "b");
    CHECK_EQ(e.texto, std::string("a b"));
    e.agregar("c\x1f", NORMAL, 0);
    CHECK_EQ(e.texto, std::string("a bc "));
}

PRUEBA("texto: ODT con tabla, ida y vuelta") {
    DocTexto d = conTabla();
    std::string r = temporal("mi_ofimatica_tabla.odt"), err;
    CHECK(formatos::guardarOdt(d, r, err));
    zip::Lector z;
    std::string content;
    CHECK(z.abrir(r, err) && z.leer("content.xml", content));
    CHECK(content.find("<table:table ") != std::string::npos);
    CHECK(content.find("table:number-columns-repeated=\"3\"") != std::string::npos);
    CHECK(content.find("fo:border=") != std::string::npos);
    CHECK(content.find("<text:list ") == std::string::npos);   // la celda "1. Manzanas" no es lista
    DocTexto e;
    CHECK(formatos::abrirOdt(r, e, err));
    CHECK_EQ(e.texto, d.texto);
    CHECK_EQ(e.estilos, d.estilos);
    if (std::system("command -v unzip >/dev/null 2>&1") == 0)
        CHECK_EQ(std::system(("unzip -tq " + r + " >/dev/null").c_str()), 0);
    archivo::borrar(r);
}

PRUEBA("texto: tabla de LibreOffice (celdas repetidas, saltos y listas)") {
    std::string content = R"(<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="o" xmlns:text="t" xmlns:table="ta" xmlns:style="s" xmlns:fo="f">
<office:automatic-styles><style:style style:name="P1" style:family="paragraph"><style:paragraph-properties fo:text-align="end"/></style:style></office:automatic-styles>
<office:body><office:text><text:p>Arriba</text:p>
<table:table table:name="T"><table:table-column table:number-columns-repeated="3"/>
<table:table-header-rows><table:table-row><table:table-cell><text:p text:style-name="P1">uno<text:line-break/>dos</text:p></table:table-cell>
<table:table-cell table:number-columns-repeated="2"><text:p/></table:table-cell></table:table-row></table:table-header-rows>
<table:table-row><table:table-cell><text:list><text:list-item><text:p>item</text:p></text:list-item></text:list></table:table-cell>
<table:covered-table-cell/><table:table-cell><text:p>a</text:p><text:p>b</text:p></table:table-cell></table:table-row>
</table:table><text:p>Abajo</text:p></office:text></office:body></office:document-content>)";
    std::string r = temporal("mi_ofimatica_tabla_lo.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false},
                                     {"content.xml", content, true}}));
    DocTexto d;
    CHECK(formatos::abrirOdt(r, d, err));
    CHECK_EQ(d.texto, std::string("Arriba\nuno dos\x1f\x1f\nitem\x1f\x1f" "a b\nAbajo"));
    auto ps = d.parrafos();
    CHECK(ps[1].fila && ps[2].fila && !ps[3].fila);
    CHECK_EQ(ps[1].alineacion, static_cast<int>(DERECHA));
    archivo::borrar(r);
}

PRUEBA("texto: Markdown con tabla") {
    DocTexto d = conTabla();
    std::string md = formatos::aMarkdown(d);
    CHECK_EQ(md, std::string("Antes\n\n| **Producto** | **Precio** | **Nota** |\n| --- | --- | --- |\n"
                             "| 1. Manzanas | 12,50 |  |\n\n*Después*\n"));
    DocTexto e = formatos::deMarkdown(md);
    CHECK_EQ(e.texto, d.texto);
    // (la alineacion de la fila, que va en el salto, no existe en Markdown)
    for (size_t i = 0; i < d.texto.size(); i++)
        if (d.texto[i] != '\n') CHECK_EQ(bits(e.estilos[i]), bits(d.estilos[i]));
    // tabla de otro programa: sin barras en los bordes, una barra escapada y una fila corta
    DocTexto f = formatos::deMarkdown("Nombre | Dato\n:--- | ---:\nuno \\| dos | 1\ntres\n\nfin\n");
    CHECK_EQ(f.texto, std::string("Nombre\x1f" "Dato\nuno | dos\x1f" "1\ntres\x1f\nfin"));
    // una linea con barras sin la de separacion es texto
    DocTexto g = formatos::deMarkdown("a | b\nsigue\n");
    CHECK_EQ(g.texto, std::string("a | b sigue"));
    // un parrafo que empieza con barra se escapa
    DocTexto h;
    h.agregar("| no es tabla", NORMAL, 0);
    CHECK_EQ(formatos::aMarkdown(h), std::string("\\| no es tabla\n"));
    CHECK_EQ(formatos::deMarkdown(formatos::aMarkdown(h)).texto, h.texto);
}

PRUEBA("texto: DOCX con tabla (celdas combinadas, saltos y tablas anidadas)") {
    std::string doc = R"(<w:document xmlns:w="w"><w:body>
<w:tbl><w:tr><w:tc><w:tcPr><w:gridSpan w:val="2"/></w:tcPr><w:p><w:r><w:t>ancha</w:t><w:br/><w:t>dos</w:t></w:r></w:p></w:tc>
<w:tc><w:p><w:r><w:t>c</w:t></w:r></w:p></w:tc></w:tr>
<w:tr><w:tc><w:tbl><w:tr><w:tc><w:p><w:r><w:t>x</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>y</w:t></w:r></w:p></w:tc></w:tr></w:tbl></w:tc>
<w:tc><w:p/></w:tc><w:tc><w:p><w:r><w:t>z</w:t></w:r></w:p></w:tc></w:tr></w:tbl>
<w:p><w:r><w:t>fin</w:t></w:r></w:p></w:body></w:document>)";
    std::string r = temporal("mi_ofimatica_tabla.docx"), err;
    archivo::escribir(r, zip::crear({{"word/document.xml", doc, true}}));
    DocTexto d;
    CHECK(formatos::abrirDocx(r, d, err));
    CHECK_EQ(d.texto, std::string("ancha dos\x1f\x1f" "c\nx y\x1f\x1fz\nfin"));
    archivo::borrar(r);
}

PRUEBA("texto: DOCX de LibreOffice con títulos numerados") {
    // LibreOffice pone la numeración de capítulos (numPr) en los estilos Heading:
    // siguen siendo títulos, no listas. Una lista de verdad sí lleva viñeta.
    std::string estilos =
        "<w:styles><w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/>"
        "<w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr><w:outlineLvl w:val=\"0\"/></w:pPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Lista\"><w:name w:val=\"Normal\"/>"
        "<w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"2\"/></w:numPr></w:pPr></w:style></w:styles>";
    std::string doc =
        "<w:document><w:body>"
        "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr><w:r><w:t>Capítulo</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:pStyle w:val=\"Lista\"/></w:pPr><w:r><w:t>punto</w:t></w:r></w:p>"
        "</w:body></w:document>";
    std::string r = temporal("mi_ofimatica_titulos.docx"), err;
    archivo::escribir(r, zip::crear({{"word/document.xml", doc, true}, {"word/styles.xml", estilos, true}}));
    DocTexto d;
    CHECK(formatos::abrirDocx(r, d, err));
    CHECK_EQ(d.texto, std::string("Capítulo\n• punto"));
    auto ps = d.parrafos();
    CHECK(ps.size() == 2 && ps[0].tipo == estilo::TITULO1 && !ps[0].lista && ps[1].lista);
    archivo::borrar(r);
}

PRUEBA("texto: prefijo de lista numerada") {
    int n = -1;
    CHECK_EQ(prefijoLista("1. uno", 0, &n), static_cast<size_t>(3));
    CHECK_EQ(n, 1);
    CHECK_EQ(prefijoLista("x\n12. doce", 2, &n), static_cast<size_t>(4));
    CHECK_EQ(n, 12);
    CHECK_EQ(prefijoLista("\xE2\x80\xA2 vi", 0, &n), static_cast<size_t>(LARGO_VINETA));
    CHECK_EQ(n, 0);
    // no son listas: fecha, cero, sin espacio, decimal
    CHECK_EQ(prefijoLista("2024. Fue un año", 0, &n), static_cast<size_t>(0));
    CHECK_EQ(prefijoLista("0. nada", 0), static_cast<size_t>(0));
    CHECK_EQ(prefijoLista("01. nada", 0), static_cast<size_t>(0));
    CHECK_EQ(prefijoLista("3.5 kilos", 0), static_cast<size_t>(0));
    CHECK_EQ(prefijoLista("3.", 0), static_cast<size_t>(0));

    DocTexto d;
    d.agregar("1. uno\n2. dos\n", NORMAL, 0);
    d.agregar("1. Capítulo", TITULO1, 0);   // titulo numerado a mano: no es lista
    d.normalizar();
    auto ps = d.parrafos();
    CHECK(ps.size() == 3 && ps[0].lista && ps[0].numero == 1 && ps[1].numero == 2 && ps[0].prefijo == 3);
    CHECK(!ps[2].lista && ps[2].numero == 0);
}

static DocTexto conNumeradas() {
    DocTexto d;
    d.agregar("Pasos:\n", NORMAL, 0);
    d.agregar("1. Abrir\n2. ", NORMAL, 0);
    d.agregar("Cortar", NORMAL, NEGRITA);
    d.agregar("\n", NORMAL, 0);
    d.agregar(VINETA, NORMAL, 0);
    d.agregar("aparte\n", NORMAL, 0);
    d.agregar("5. Cinco\n6. Seis\nFin", NORMAL, 0);
    d.normalizar();
    return d;
}

PRUEBA("texto: ODT con listas numeradas y número de página") {
    DocTexto d = conNumeradas();
    d.numerosPagina = false;
    std::string r = temporal("mi_ofimatica_numeradas.odt"), err;
    CHECK(formatos::guardarOdt(d, r, err));
    zip::Lector z;
    std::string content, styles;
    CHECK(z.abrir(r, err) && z.leer("content.xml", content) && z.leer("styles.xml", styles));
    CHECK(content.find("text:list-level-style-number") != std::string::npos);
    CHECK(content.find("text:start-value=\"5\"") != std::string::npos);   // la segunda lista empieza en 5
    CHECK(content.find("1. ") == std::string::npos);                       // el numero lo pone la lista
    CHECK(styles.find("text:page-number") == std::string::npos);
    DocTexto l;
    CHECK(formatos::abrirOdt(r, l, err));
    CHECK_EQ(l.texto, d.texto);
    CHECK_EQ(l.estilos, d.estilos);
    CHECK(!l.numerosPagina);

    d.numerosPagina = true;
    CHECK(formatos::guardarOdt(d, r, err));
    CHECK(z.abrir(r, err) && z.leer("styles.xml", styles));
    CHECK(styles.find("<text:page-number") != std::string::npos);
    CHECK(formatos::abrirOdt(r, l, err) && l.numerosPagina);
    archivo::borrar(r);
}

PRUEBA("texto: ODT numerado escrito por LibreOffice") {
    // lista numerada con estilo propio, un elemento con dos parrafos, una lista
    // anidada con viñetas y una segunda lista que sigue la numeracion
    std::string content =
        "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
        "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\"><office:automatic-styles>"
        "<text:list-style style:name=\"N\"><text:list-level-style-number text:level=\"1\" style:num-format=\"1\" style:num-suffix=\".\"/>"
        "<text:list-level-style-bullet text:level=\"2\" text:bullet-char=\"-\"/></text:list-style>"
        "<text:list-style style:name=\"B\"><text:list-level-style-bullet text:level=\"1\" text:bullet-char=\"*\"/></text:list-style>"
        "</office:automatic-styles><office:body><office:text>"
        "<text:list text:style-name=\"N\">"
        "<text:list-item><text:p>uno</text:p><text:p>sigue uno</text:p></text:list-item>"
        "<text:list-item><text:p>dos</text:p>"
        "<text:list text:style-name=\"B\"><text:list-item><text:p>sub</text:p></text:list-item></text:list></text:list-item>"
        "</text:list>"
        "<text:p>medio</text:p>"
        "<text:list text:style-name=\"N\" text:continue-numbering=\"true\"><text:list-item><text:p>tres</text:p></text:list-item></text:list>"
        "</office:text></office:body></office:document-content>";
    std::string r = temporal("mi_ofimatica_lo_numerada.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false},
                                     {"content.xml", content, true}}));
    DocTexto d;
    CHECK(formatos::abrirOdt(r, d, err));
    CHECK_EQ(d.texto, std::string("1. uno\nsigue uno\n2. dos\n\xE2\x80\xA2 sub\nmedio\n3. tres"));
    CHECK(!d.numerosPagina);   // sin styles.xml: sin pie
    archivo::borrar(r);
}

PRUEBA("texto: Markdown con listas numeradas") {
    DocTexto d = conNumeradas();
    std::string md = formatos::aMarkdown(d);
    CHECK(md.find("1. Abrir\n2. **Cortar**\n") != std::string::npos);
    CHECK(md.find("5. Cinco\n6. Seis\n") != std::string::npos);
    DocTexto l = formatos::deMarkdown(md);
    CHECK_EQ(l.texto, d.texto);
    CHECK_EQ(l.estilos, d.estilos);
    // Markdown permite "1. 1. 1.": se numeran seguidos
    CHECK_EQ(formatos::deMarkdown("1. a\n1. b\n1. c\n").texto, std::string("1. a\n2. b\n3. c"));
    // un parrafo que empieza con un año no es lista y se escapa
    DocTexto g;
    g.agregar("2024. Fue un buen año", NORMAL, 0);
    g.normalizar();
    CHECK_EQ(formatos::deMarkdown(formatos::aMarkdown(g)).texto, g.texto);
}

PRUEBA("texto: DOCX con lista numerada (numbering.xml)") {
    std::string numeracion =
        "<w:numbering><w:abstractNum w:abstractNumId=\"0\"><w:lvl w:ilvl=\"0\"><w:start w:val=\"3\"/>"
        "<w:numFmt w:val=\"decimal\"/></w:lvl></w:abstractNum>"
        "<w:abstractNum w:abstractNumId=\"1\"><w:lvl w:ilvl=\"0\"><w:numFmt w:val=\"bullet\"/></w:lvl></w:abstractNum>"
        "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>"
        "<w:num w:numId=\"2\"><w:abstractNumId w:val=\"1\"/></w:num></w:numbering>";
    auto item = [](const char* id, const char* t) {
        return std::string("<w:p><w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"") + id +
               "\"/></w:numPr></w:pPr><w:r><w:t>" + t + "</w:t></w:r></w:p>";
    };
    std::string doc = "<w:document><w:body>" + item("1", "tres") + item("1", "cuatro") + item("2", "viñeta") +
                      item("1", "cinco") + "</w:body></w:document>";
    std::string r = temporal("mi_ofimatica_numerada.docx"), err;
    archivo::escribir(r, zip::crear({{"word/document.xml", doc, true}, {"word/numbering.xml", numeracion, true}}));
    DocTexto d;
    CHECK(formatos::abrirDocx(r, d, err));
    CHECK_EQ(d.texto, std::string("3. tres\n4. cuatro\n\xE2\x80\xA2 viñeta\n5. cinco"));
    archivo::borrar(r);
}

static DocTexto alineado() {
    DocTexto d;
    d.formatoFinal = CENTRO;
    d.agregar("Portada", TITULO1, 0);
    d.agregar("\n", TITULO1, 0);
    d.formatoFinal = IZQUIERDA;
    d.agregar("Normal ", NORMAL, 0);
    d.agregar("negrita", NORMAL, NEGRITA);
    d.agregar("\n", NORMAL, 0);
    d.formatoFinal = JUSTIFICADO;
    d.agregar("Justificado\n", NORMAL, 0);
    d.formatoFinal = CENTRO;
    d.agregar("1. centrado en lista\n", NORMAL, 0);
    d.formatoFinal = DERECHA;
    d.agregar("Firma", NORMAL, CURSIVA);   // el ultimo: su alineacion va aparte
    d.normalizar();
    return d;
}

PRUEBA("texto: alineación en el salto de línea") {
    DocTexto d = alineado();
    auto ps = d.parrafos();
    CHECK_EQ(static_cast<int>(ps.size()), 5);
    CHECK_EQ(ps[0].alineacion, static_cast<int>(CENTRO));
    CHECK_EQ(ps[1].alineacion, static_cast<int>(IZQUIERDA));
    CHECK_EQ(ps[2].alineacion, static_cast<int>(JUSTIFICADO));
    CHECK_EQ(ps[3].alineacion, static_cast<int>(CENTRO));
    CHECK_EQ(ps[4].alineacion, static_cast<int>(DERECHA));
    // el salto de linea guarda la alineacion, no la negrita del texto
    CHECK_EQ(bits(d.estilos[ps[1].fin]), static_cast<int>(IZQUIERDA));
    CHECK_EQ(alineacion(d.estilos[ps[2].fin]), static_cast<int>(JUSTIFICADO));
    CHECK_EQ(parrafo(d.estilos[ps[0].fin]), static_cast<int>(TITULO1));
    // normalizar no la borra
    std::string antes = d.estilos;
    d.normalizar();
    CHECK_EQ(d.estilos, antes);
    // y los tramos de texto no ven los bits del salto
    auto ts = d.tramos(ps[2].inicio, ps[2].fin);
    CHECK(ts.size() == 1 && ts[0].bits == 0);
}

PRUEBA("texto: ODT con alineación") {
    DocTexto d = alineado();
    std::string r = temporal("mi_ofimatica_alineado.odt"), err;
    CHECK(formatos::guardarOdt(d, r, err));
    zip::Lector z;
    std::string content;
    CHECK(z.abrir(r, err) && z.leer("content.xml", content));
    CHECK(content.find("fo:text-align=\"center\"") != std::string::npos);
    CHECK(content.find("fo:text-align=\"end\"") != std::string::npos);
    CHECK(content.find("fo:text-align=\"justify\"") != std::string::npos);
    CHECK(content.find("style:parent-style-name=\"Heading_20_1\"") != std::string::npos);   // titulo centrado
    DocTexto l;
    CHECK(formatos::abrirOdt(r, l, err));
    CHECK_EQ(l.texto, d.texto);
    CHECK_EQ(l.estilos, d.estilos);
    CHECK_EQ(l.formatoFinal, static_cast<int>(DERECHA));
    auto ps = l.parrafos();
    CHECK(ps[0].tipo == TITULO1 && ps[0].alineacion == CENTRO);
    archivo::borrar(r);
}

PRUEBA("texto: alineación de LibreOffice y de Word") {
    std::string content =
        "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
        "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
        "xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\"><office:automatic-styles>"
        "<style:style style:name=\"P1\" style:family=\"paragraph\" style:parent-style-name=\"Derecha\"/>"
        "<style:style style:name=\"Derecha\" style:family=\"paragraph\">"
        "<style:paragraph-properties fo:text-align=\"end\"/></style:style>"
        "<style:style style:name=\"P2\" style:family=\"paragraph\" style:parent-style-name=\"Derecha\">"
        "<style:paragraph-properties fo:text-align=\"start\"/></style:style>"
        "</office:automatic-styles><office:body><office:text>"
        "<text:p text:style-name=\"P1\">heredado</text:p><text:p text:style-name=\"P2\">propio</text:p>"
        "<text:p>nada</text:p></office:text></office:body></office:document-content>";
    std::string r = temporal("mi_ofimatica_lo_alineado.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false},
                                     {"content.xml", content, true}}));
    DocTexto d;
    CHECK(formatos::abrirOdt(r, d, err));
    auto ps = d.parrafos();
    CHECK(ps.size() == 3 && ps[0].alineacion == DERECHA && ps[1].alineacion == IZQUIERDA && ps[2].alineacion == IZQUIERDA);
    archivo::borrar(r);

    std::string estilos =
        "<w:styles><w:style w:type=\"paragraph\" w:styleId=\"Centrado\"><w:name w:val=\"Centrado\"/>"
        "<w:pPr><w:jc w:val=\"center\"/></w:pPr></w:style></w:styles>";
    std::string doc =
        "<w:document><w:body>"
        "<w:p><w:pPr><w:pStyle w:val=\"Centrado\"/></w:pPr><w:r><w:t>uno</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:jc w:val=\"both\"/></w:pPr><w:r><w:t>dos</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:pStyle w:val=\"Centrado\"/><w:jc w:val=\"right\"/></w:pPr><w:r><w:t>tres</w:t></w:r></w:p>"
        "</w:body></w:document>";
    r = temporal("mi_ofimatica_alineado.docx");
    archivo::escribir(r, zip::crear({{"word/document.xml", doc, true}, {"word/styles.xml", estilos, true}}));
    CHECK(formatos::abrirDocx(r, d, err));
    ps = d.parrafos();
    CHECK(ps.size() == 3 && ps[0].alineacion == CENTRO && ps[1].alineacion == JUSTIFICADO && ps[2].alineacion == DERECHA);
    archivo::borrar(r);
}

PRUEBA("texto: interlineado y sangría en el salto de línea") {
    // todos los formatos y tipos de parrafo se codifican y se leen sin perderse
    for (int t = 0; t < CANT_PARRAFOS; t++)
        for (int f = 0; f < CANT_FORMATOS; f++) {
            char c = codigoSalto(t, f);
            CHECK(c != 0 && c != '\n' && c != '\t' && c != '\r');
            CHECK_EQ(parrafo(c), t);
            CHECK_EQ(formato(c), f);
            CHECK_EQ(formato(conParrafo(c, (t + 1) % CANT_PARRAFOS)), f);   // cambiar el tipo no lo borra
            CHECK(!ortografia(c));
            if (f >= 4) {   // con solo alineacion el codigo es el de texto (el editor no le pone negrita)
                CHECK_EQ(conBits(c, NEGRITA), c);
                CHECK_EQ(conOrtografia(c, true), c);
            }
            CHECK(indiceVista(c) >= 0 && indiceVista(c) < CANT_ESTILOS);
            // nunca se confunde con un codigo de texto
            int u = static_cast<unsigned char>(c);
            if (f >= 4) CHECK(u < 'A' || u >= 'A' + CANT_ESTILOS);
        }
    CHECK_EQ(formatoCon(DERECHA, DOBLE, IZQUIERDA_2), 2 + 4 * (2 + 3 * 3));
    int f = formatoCon(CENTRO, UNO_Y_MEDIO, PRIMERA_LINEA);
    CHECK(alineacionDe(f) == CENTRO && interlineadoDe(f) == UNO_Y_MEDIO && sangriaDe(f) == PRIMERA_LINEA);
    CHECK_EQ(alineacion(conAlineacion(codigoSalto(NORMAL, f), JUSTIFICADO)), static_cast<int>(JUSTIFICADO));
    CHECK_EQ(interlineadoDe(formato(conAlineacion(codigoSalto(NORMAL, f), JUSTIFICADO))), static_cast<int>(UNO_Y_MEDIO));

    DocTexto d;
    d.formatoFinal = formatoCon(JUSTIFICADO, DOBLE, PRIMERA_LINEA);
    d.agregar("Uno\n", NORMAL, 0);
    d.formatoFinal = formatoCon(IZQUIERDA, SENCILLO, IZQUIERDA_1);
    d.agregar("\xE2\x80\xA2 en lista\n", NORMAL, 0);   // en las listas la sangria no cuenta
    d.agregar("Cita", NORMAL, CURSIVA);
    d.normalizar();
    auto ps = d.parrafos();
    CHECK_EQ(static_cast<int>(ps.size()), 3);
    CHECK_EQ(ps[0].formato, formatoCon(JUSTIFICADO, DOBLE, PRIMERA_LINEA));
    CHECK_EQ(ps[0].alineacion, static_cast<int>(JUSTIFICADO));
    CHECK_EQ(ps[1].formato, 0);
    CHECK_EQ(ps[2].formato, formatoCon(IZQUIERDA, SENCILLO, IZQUIERDA_1));
}

PRUEBA("texto: medidas de ODF y formato leído") {
    CHECK(std::fabs(cmDeLargo("1.25cm") - 1.25) < 1e-9);
    CHECK(std::fabs(cmDeLargo("0.5in") - 1.27) < 1e-9);
    CHECK(std::fabs(cmDeLargo("12.7mm") - 1.27) < 1e-9);
    CHECK(std::fabs(cmDeLargo("36pt") - 1.27) < 1e-9);
    CHECK(std::fabs(cmDeLargo("-0.635cm") + 0.635) < 1e-9);
    CHECK(cmDeLargo("") < -1e8 && cmDeLargo("abc") < -1e8 && cmDeLargo("3em") < -1e8);
    FormatoLeido padre, hijo;
    padre.interlineado = 2;
    padre.margen = 1.27;
    hijo.alineacion = CENTRO;
    padre.heredar(hijo);
    CHECK_EQ(padre.formato(false), formatoCon(CENTRO, DOBLE, IZQUIERDA_1));
    CHECK_EQ(padre.formato(true), formatoCon(CENTRO, DOBLE, SIN_SANGRIA));
    FormatoLeido f;
    f.interlineado = 1.15;   // el de Word: sencillo
    f.margen = 0.2;
    f.primera = 1.0;
    CHECK_EQ(f.formato(false), formatoCon(IZQUIERDA, SENCILLO, PRIMERA_LINEA));
    f.primera = -0.6;         // sangria francesa: no es de primera linea
    f.interlineado = 1.5;
    CHECK_EQ(f.formato(false), formatoCon(IZQUIERDA, UNO_Y_MEDIO, SIN_SANGRIA));
    f.margen = 2.6;
    CHECK_EQ(f.formato(false), formatoCon(IZQUIERDA, UNO_Y_MEDIO, IZQUIERDA_2));
}

PRUEBA("texto: ODT con interlineado y sangría") {
    DocTexto d;
    d.formatoFinal = formatoCon(CENTRO, DOBLE, SIN_SANGRIA);
    d.agregar("Titulo\n", TITULO2, 0);
    d.formatoFinal = formatoCon(JUSTIFICADO, DOBLE, PRIMERA_LINEA);
    d.agregar("Primer párrafo del trabajo.\n", NORMAL, 0);
    d.formatoFinal = formatoCon(IZQUIERDA, SENCILLO, IZQUIERDA_1);
    d.agregar("Una cita larga.\n", NORMAL, CURSIVA);
    d.formatoFinal = formatoCon(IZQUIERDA, UNO_Y_MEDIO, SIN_SANGRIA);
    d.agregar("\xE2\x80\xA2 lista a 1,5\n", NORMAL, 0);
    d.formatoFinal = formatoCon(DERECHA, SENCILLO, IZQUIERDA_2);
    d.agregar("Fin", NORMAL, 0);
    d.normalizar();
    std::string r = temporal("mi_ofimatica_interlineado.odt"), err;
    CHECK(formatos::guardarOdt(d, r, err));
    zip::Lector z;
    std::string content;
    CHECK(z.abrir(r, err) && z.leer("content.xml", content));
    CHECK(content.find("fo:line-height=\"200%\"") != std::string::npos);
    CHECK(content.find("fo:line-height=\"150%\"") != std::string::npos);
    CHECK(content.find("fo:text-indent=\"1.25cm\"") != std::string::npos);
    CHECK(content.find("fo:margin-left=\"1.25cm\"") != std::string::npos);
    CHECK(content.find("fo:margin-left=\"2.50cm\"") != std::string::npos);
    DocTexto l;
    CHECK(formatos::abrirOdt(r, l, err));
    CHECK_EQ(l.texto, d.texto);
    CHECK_EQ(l.estilos, d.estilos);
    CHECK_EQ(l.formatoFinal, d.formatoFinal);
    archivo::borrar(r);
}

PRUEBA("texto: interlineado y sangría de LibreOffice y de Word") {
    std::string content =
        "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
        "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
        "xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\"><office:automatic-styles>"
        "<style:style style:name=\"Doble\" style:family=\"paragraph\">"
        "<style:paragraph-properties fo:line-height=\"200%\" fo:text-indent=\"0.5in\"/></style:style>"
        "<style:style style:name=\"P1\" style:family=\"paragraph\" style:parent-style-name=\"Doble\"/>"
        "<style:style style:name=\"P2\" style:family=\"paragraph\" style:parent-style-name=\"Doble\">"
        "<style:paragraph-properties fo:margin-left=\"1cm\" fo:text-indent=\"0cm\" fo:line-height=\"115%\"/></style:style>"
        "</office:automatic-styles><office:body><office:text>"
        "<text:p text:style-name=\"P1\">heredado</text:p><text:p text:style-name=\"P2\">cita</text:p>"
        "<text:list><text:list-item><text:p text:style-name=\"P2\">item</text:p></text:list-item></text:list>"
        "</office:text></office:body></office:document-content>";
    std::string r = temporal("mi_ofimatica_lo_interlineado.odt"), err;
    archivo::escribir(r, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false},
                                     {"content.xml", content, true}}));
    DocTexto d;
    CHECK(formatos::abrirOdt(r, d, err));
    auto ps = d.parrafos();
    CHECK_EQ(static_cast<int>(ps.size()), 3);
    if (ps.size() == 3) {
        CHECK_EQ(ps[0].formato, formatoCon(IZQUIERDA, DOBLE, PRIMERA_LINEA));
        CHECK_EQ(ps[1].formato, formatoCon(IZQUIERDA, SENCILLO, IZQUIERDA_1));
        CHECK_EQ(ps[2].formato, formatoCon(IZQUIERDA, SENCILLO, SIN_SANGRIA));   // lista: sin sangria propia
    }
    archivo::borrar(r);

    std::string estilos =
        "<w:styles><w:style w:type=\"paragraph\" w:styleId=\"Trabajo\"><w:name w:val=\"Trabajo\"/>"
        "<w:pPr><w:spacing w:after=\"0\" w:line=\"480\" w:lineRule=\"auto\"/><w:ind w:firstLine=\"709\"/></w:pPr></w:style></w:styles>";
    std::string doc =
        "<w:document><w:body>"
        "<w:p><w:pPr><w:pStyle w:val=\"Trabajo\"/></w:pPr><w:r><w:t>uno</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:spacing w:line=\"360\" w:lineRule=\"auto\"/><w:ind w:left=\"1418\"/></w:pPr><w:r><w:t>dos</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:pStyle w:val=\"Trabajo\"/><w:spacing w:line=\"276\"/><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr>"
        "<w:r><w:t>tres</w:t></w:r></w:p>"
        "<w:p><w:pPr><w:spacing w:line=\"400\" w:lineRule=\"exact\"/></w:pPr><w:r><w:t>cuatro</w:t></w:r></w:p>"
        "</w:body></w:document>";
    r = temporal("mi_ofimatica_interlineado.docx");
    archivo::escribir(r, zip::crear({{"word/document.xml", doc, true}, {"word/styles.xml", estilos, true}}));
    CHECK(formatos::abrirDocx(r, d, err));
    ps = d.parrafos();
    CHECK_EQ(static_cast<int>(ps.size()), 4);
    if (ps.size() == 4) {
        CHECK_EQ(ps[0].formato, formatoCon(IZQUIERDA, DOBLE, PRIMERA_LINEA));
        CHECK_EQ(ps[1].formato, formatoCon(IZQUIERDA, UNO_Y_MEDIO, IZQUIERDA_2));
        CHECK_EQ(ps[2].formato, formatoCon(IZQUIERDA, SENCILLO, IZQUIERDA_1));   // 1,27 cm y francesa
        CHECK_EQ(ps[3].formato, formatoCon(IZQUIERDA, SENCILLO, SIN_SANGRIA));   // alto exacto: no se entiende
    }
    archivo::borrar(r);
}

namespace {
std::vector<std::string> separar(const std::string& t) {
    std::vector<std::string> v;
    corrector::palabras(t, [&](size_t a, size_t z) { v.push_back(t.substr(a, z - a)); });
    return v;
}
}  // namespace

PRUEBA("corrector: separar palabras en UTF-8") {
    std::vector<std::string> v = separar("¿Cómo estás? ¡Bien! «Casa» —dijo— “árbol” y el 3er MP3 de 2024; don't, Ñandú…");
    std::vector<std::string> esperado = {"Cómo", "estás", "Bien", "Casa", "dijo", "árbol", "el", "de", "don't", "Ñandú"};
    CHECK_EQ(v.size(), esperado.size());
    for (size_t i = 0; i < v.size() && i < esperado.size(); i++) CHECK_EQ(v[i], esperado[i]);
    CHECK(separar("a y o").empty());                           // de una letra: no se revisan
    CHECK_EQ(separar("casa'").size(), static_cast<size_t>(1));
    CHECK_EQ(separar("casa'")[0], std::string("casa"));        // el apostrofo del final no
    CHECK_EQ(separar("bien-hecho").size(), static_cast<size_t>(2));
    CHECK_EQ(separar("Пример ελληνικά").size(), static_cast<size_t>(2));   // otros alfabetos
    CHECK(separar(std::string("\xff\xfe abc\xc3", 7)).size() == 1);       // UTF-8 roto: no se cae
}

PRUEBA("corrector: Hunspell con diccionario en español (si esta instalado)") {
    Hunspell h;
    std::string error;
    bool exigir = std::getenv("MI_OFIMATICA_EXIGIR_HUNSPELL") != nullptr;
    if (!h.cargar("", error)) {
        std::printf("    [Hunspell no disponible: se salta]\n");
        CHECK(!exigir);
        CHECK(!error.empty());
        return;
    }
    std::printf("    [Hunspell con %s]\n", h.diccionario().c_str());
    for (const char* bien : {"casa", "Cómo", "árbol", "ñandú", "estás", "pingüino", "Ciudad"}) {
        bool ok = h.bien(bien);
        if (!ok) std::printf("    marcada sin razón: %s\n", bien);
        CHECK(ok);
    }
    for (const char* mal : {"cása", "kasa", "arbolito_", "pinguinoo", "esttás"}) {
        bool ok = h.bien(mal);
        if (ok) std::printf("    no se marcó: %s\n", mal);
        CHECK(!ok);
    }
    // el texto de un documento entero: ninguna palabra correcta queda marcada
    std::string t = "¿Cómo están? «Buenos días», dijo el señor. ¡Qué alegría!";
    int marcadas = 0;
    corrector::palabras(t, [&](size_t a, size_t z) { if (!h.bien(t.substr(a, z - a))) marcadas++; });
    CHECK_EQ(marcadas, 0);

    // sugerencias (en UTF-8, aunque el diccionario sea ISO-8859-1) y agregar
    auto sug = h.sugerencias("esttás");
    CHECK(!sug.empty() && sug.size() <= 5);
    CHECK(std::find(sug.begin(), sug.end(), std::string("estás")) != sug.end());
    sug = h.sugerencias("arbol");
    CHECK(std::find(sug.begin(), sug.end(), std::string("árbol")) != sug.end());
    CHECK(h.sugerencias("herrores", 2).size() <= 2);
    CHECK(!h.bien("pinguinoo"));
    h.agregar("pinguinoo");
    CHECK(h.bien("pinguinoo"));
    h.agregar("ñañañá");
    CHECK(h.bien("ñañañá"));
}

PRUEBA("corrector: siguiente error y apariciones de una palabra") {
    std::string t = "Una erorr y otra erorr, pero no erorres ni Erorr. Fin malo";
    auto bien = [](const std::string& p) { return p.find("erorr") == std::string::npos && p != "malo" && p != "Erorr"; };
    size_t a = 0, z = 0;
    CHECK(corrector::siguienteError(t, 0, bien, a, z) && t.substr(a, z - a) == "erorr" && a == 4);
    CHECK(corrector::siguienteError(t, z, bien, a, z) && a == 17);
    CHECK(corrector::siguienteError(t, 18, bien, a, z) && t.substr(a, z - a) == "erorres");   // empieza despues de 18
    CHECK(corrector::siguienteError(t, z, bien, a, z) && t.substr(a, z - a) == "Erorr");
    CHECK(corrector::siguienteError(t, z, bien, a, z) && t.substr(a, z - a) == "malo");
    CHECK(!corrector::siguienteError(t, z, bien, a, z));
    CHECK(!corrector::siguienteError("", 0, bien, a, z));
    // solo la palabra entera y con las mismas mayusculas
    auto ap = corrector::apariciones(t, "erorr");
    CHECK(ap.size() == 2 && ap[0] == 4 && ap[1] == 17);
    CHECK(corrector::apariciones(t, "").empty());
    CHECK_EQ(corrector::apariciones("árbol, arbol y árbol.", "árbol").size(), static_cast<size_t>(2));
}

PRUEBA("corrector: palabra en una posición y diccionario personal") {
    std::string t = "Hola, ¿cómo estás? don't";
    size_t a = 0, z = 0;
    CHECK(corrector::palabraEn(t, 0, a, z) && a == 0 && z == 4);
    CHECK(corrector::palabraEn(t, 4, a, z) && t.substr(a, z - a) == "Hola");    // justo al final
    CHECK(!corrector::palabraEn(t, 5, a, z));                                    // en el espacio
    size_t p = t.find("cómo") + 2;                                               // a mitad de la ó
    CHECK(corrector::palabraEn(t, p, a, z) && t.substr(a, z - a) == "cómo");
    CHECK(corrector::palabraEn(t, t.size(), a, z) && t.substr(a, z - a) == "don't");
    CHECK(!corrector::palabraEn("", 0, a, z));

    auto v = corrector::palabrasDelDiccionario("# mis palabras\r\nOfimática\r\n\n  Ñuñoa \ntuit\n");
    CHECK_EQ(v.size(), static_cast<size_t>(3));
    if (v.size() == 3) CHECK(v[0] == "Ofimática" && v[1] == "Ñuñoa" && v[2] == "tuit");
    CHECK_EQ(corrector::conPalabra("", "uno"), std::string("uno\n"));
    CHECK_EQ(corrector::conPalabra("uno", "dos"), std::string("uno\ndos\n"));
    CHECK_EQ(corrector::conPalabra("uno\ndos\n", "dos"), std::string("uno\ndos\n"));   // no se repite
}
