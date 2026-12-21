#include "prueba.h"
#include "../src/comun/utf8.h"
#include "../src/comun/xml.h"
#include "../src/comun/zip.h"
#include "../src/comun/archivo.h"
#include "../src/calc/libro.h"
#include "../src/calc/formatos_calc.h"
#include "../src/texto/doc_texto.h"
#include "../src/texto/formatos_texto.h"

PRUEBA("utf8: validar y sanear") {
    CHECK(utf8::valido("año, acción, €, 日本, 😀"));
    CHECK(!utf8::valido("a\xf1o"));             // Latin-1
    CHECK(!utf8::valido("\xed\xa0\x80"));       // sustituto
    CHECK(!utf8::valido("\xc0\xaf"));           // forma larga de '/'
    CHECK(!utf8::valido("\xe2\x82"));           // incompleto
    CHECK(utf8::limpio("hola\tmundo\r\n"));
    CHECK(!utf8::limpio(std::string("a\0b", 3)));
    CHECK_EQ(utf8::sanear("a\xf1o"), std::string("a\xEF\xBF\xBDo"));
    CHECK_EQ(utf8::sanear(std::string("an\0te\x01s\x1f", 8)), std::string("antes"));
    CHECK_EQ(utf8::sanear("año"), std::string("año"));
    std::string s;
    utf8::agregar(s, 0); utf8::agregar(s, 1); utf8::agregar(s, 0xD800); utf8::agregar(s, 0x110000);
    CHECK(s.empty());
    utf8::agregar(s, 0xF1); utf8::agregar(s, 0x20AC); utf8::agregar(s, 0x1F600);
    CHECK_EQ(s, std::string("ñ€😀"));
}

PRUEBA("utf8: abrir archivos de texto en otras codificaciones") {
    utf8::Codificacion c;
    CHECK_EQ(utf8::deArchivo("a\xf1o \x80 \x93" "ok\x94", c), std::string("año € “ok”"));
    CHECK_EQ(c, utf8::CP1252);
    CHECK_EQ(utf8::deArchivo("\xEF\xBB\xBF" "año", c), std::string("año"));
    CHECK_EQ(c, utf8::UTF8_BOM);
    CHECK_EQ(utf8::deArchivo("año", c), std::string("año"));
    CHECK_EQ(c, utf8::UTF8);
    // UTF-16 con y sin BOM (el "Unicode" del Bloc de notas), con un emoji
    CHECK_EQ(utf8::deArchivo(std::string("\xFF\xFE" "a\0\xF1\0" "=\xD8\x00\xDE", 10), c), std::string("añ😀"));
    CHECK_EQ(c, utf8::UTF16LE);
    CHECK_EQ(utf8::deArchivo(std::string("\0h\0o\0l\0a", 8), c), std::string("hola"));
    CHECK_EQ(c, utf8::UTF16BE);
    // y de vuelta, igual que estaba
    bool perdido;
    CHECK_EQ(utf8::aArchivo("año € “ok”", utf8::CP1252, perdido), std::string("a\xf1o \x80 \x93" "ok\x94"));
    CHECK(!perdido);
    utf8::aArchivo("ő", utf8::CP1252, perdido);
    CHECK(perdido);
    CHECK_EQ(utf8::deArchivo(utf8::aArchivo("añ😀", utf8::UTF16LE, perdido), c), std::string("añ😀"));
    CHECK_EQ(utf8::deArchivo(utf8::aArchivo("añ😀", utf8::UTF16BE, perdido), c), std::string("añ😀"));
    std::string t = "uno\r\ndos\rtres\n";
    CHECK(utf8::aSaltosUnix(t));
    CHECK_EQ(t, std::string("uno\ndos\ntres\n"));
    CHECK_EQ(utf8::aSaltosWindows("a\nb"), std::string("a\r\nb"));
}

PRUEBA("utf8: mayusculas, comparar y ordenar en español") {
    CHECK_EQ(utf8::mayusculas("año ñandú über çé"), std::string("AÑO ÑANDÚ ÜBER ÇÉ"));
    CHECK_EQ(utf8::minusculas("ÁRBOL ŐŠŁ ΑΒΓ ДЖ ÿŸ"), std::string("árbol őšł αβγ дж ÿÿ"));
    std::string m = "Ação";
    CHECK_EQ(utf8::mayusculas(m).size(), m.size());   // el largo no cambia
    CHECK(utf8::igualesSinMayusculas("ACCIÓN", "acción"));
    CHECK(!utf8::igualesSinMayusculas("accion", "acción"));
    CHECK(utf8::comparar("árbol", "Arco") < 0);
    CHECK(utf8::comparar("nube", "ñandú") < 0);
    CHECK(utf8::comparar("ñandú", "oso") < 0);
    CHECK(utf8::comparar("Zoe", "Álvaro") > 0);
    CHECK_EQ(utf8::comparar("casa", "CASA"), 0);
    CHECK(utf8::comparar("a", "á") != 0);
}

PRUEBA("utf8: el XML nunca sale con bytes invalidos ni pierde texto") {
    CHECK_EQ(xml::escapar("Jos\xe9 & <b>"), std::string("Jos\xEF\xBF\xBD &amp; &lt;b&gt;"));
    CHECK_EQ(xml::escapar(std::string("a\0b\x1f" "c", 5)), std::string("abc"));
    xml::Nodo r;
    std::string err;
    CHECK(xml::analizar("<p>antes&#0;despues&#1;x&#xD800;y&#xF1;</p>", r, err));
    CHECK_EQ(r.textoTodo(), std::string("antesdespuesxyñ"));
    CHECK(xml::analizar(std::string("<p>a\0b\xf1</p>", 11), r, err));
    CHECK_EQ(r.textoTodo(), std::string("ab\xEF\xBF\xBD"));
}

PRUEBA("utf8: un ODT con &#0; no corta el texto") {
    std::string cont = "<?xml version=\"1.0\"?><office:document-content><office:body><office:text>"
                       "<text:p>antes&#0;despues</text:p><text:p>segundo</text:p></office:text></office:body></office:document-content>";
    std::string ruta = temporal("nulo.odt"), err;
    CHECK(archivo::escribir(ruta, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.text", false}, {"content.xml", cont, true}})));
    DocTexto d;
    CHECK(formatos::abrirOdt(ruta, d, err));
    CHECK_EQ(d.texto, std::string("antesdespues\nsegundo"));
    CHECK_EQ(d.texto.size(), d.estilos.size());
    archivo::borrar(ruta);
}

PRUEBA("utf8: hoja con tildes (MAYUSC, ordenar, CSV en Latin-1)") {
    Libro l;
    l.poner(0, 0, 0, "=MAYUSC(\"año ñandú\")");
    l.poner(0, 0, 1, "=MINUSC(\"ÁRBOL\")");
    l.poner(0, 0, 2, "=\"árbol\"<\"Arco\"");
    l.poner(0, 0, 3, "=\"Ñandú\">\"Nube\"");
    l.poner(0, 0, 4, "=\"ACCIÓN\"=\"acción\"");
    CHECK_EQ(l.valor(0, 0, 0).txt, std::string("AÑO ÑANDÚ"));
    CHECK_EQ(l.valor(0, 0, 1).txt, std::string("árbol"));
    CHECK_EQ(l.valor(0, 0, 2).num, 1.0);
    CHECK_EQ(l.valor(0, 0, 3).num, 1.0);
    CHECK_EQ(l.valor(0, 0, 4).num, 1.0);
    const char* nombres[] = {"Óscar", "zorro", "Ñandú", "árbol", "Nube", "Álvaro", "oso", "ala"};
    for (int i = 0; i < 8; i++) l.poner(0, 10 + i, 0, nombres[i]);
    l.ordenar(0, 10, 0, 17, 0, 0, true);
    std::string orden;
    for (int i = 0; i < 8; i++) orden += l.valor(0, 10 + i, 0).txt + " ";
    CHECK_EQ(orden, std::string("ala Álvaro árbol Nube Ñandú Óscar oso zorro "));

    // un CSV de Excel en Windows (Latin-1) queda en UTF-8, y el ODS guardado es UTF-8 valido
    Libro c;
    c.deCsv(0, std::string("Nombre;A\xf1o\nJos\xe9;2020\n"));
    CHECK_EQ(c.valor(0, 0, 1).txt, std::string("Año"));
    CHECK_EQ(c.valor(0, 1, 0).txt, std::string("José"));
    c.poner(0, 2, 0, "Jos\xe9");   // aunque algo llegue mal por otro camino
    std::string ruta = temporal("latin1.ods"), err;
    CHECK(formatos::guardarOds(c, ruta, err));
    zip::Lector z;
    CHECK(z.abrir(ruta, err));
    std::string xml;
    CHECK(z.leer("content.xml", xml));
    CHECK(utf8::valido(xml));
    CHECK(xml.find("Año") != std::string::npos);
    archivo::borrar(ruta);
}
