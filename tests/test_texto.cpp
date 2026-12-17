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
    CHECK_EQ(d.texto, std::string("Título por estilo\ntodo negrita menos esto\nespacios colapsados cur  fin[1]\na\tb"));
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
    CHECK_EQ(d.texto, std::string("Informe\nHola mundo enlace\tfin\n\xE2\x80\xA2 item\na\tb"));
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
    CHECK(!tablaComoTexto("una sola linea\tcon tab", r));
    CHECK(!tablaComoTexto("a\tb\nc\n", r));             // filas distintas: no es tabla
    CHECK(!tablaComoTexto("texto normal\nen dos lineas\n", r));
    CHECK(tablaComoTexto("Producto\tPrecio\nManzanas verdes\t1.5\n\"con\ttab\"\t2\n", r));
    CHECK_EQ(r, std::string("Producto\tPrecio\nManzanas verdes\t1.5\ncon tab\t\t2\n"));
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
}
