#include <cstdlib>
#include "prueba.h"
#include "../src/comun/archivo.h"
#include "../src/comun/xml.h"
#include "../src/comun/zip.h"

PRUEBA("zip: crear y leer en memoria") {
    std::string grande(5000, 'a');
    for (size_t i = 0; i < grande.size(); i += 7) grande[i] = 'b';
    std::vector<zip::Entrada> e = {
        {"mimetype", "application/vnd.oasis.opendocument.text", false},
        {"content.xml", grande, true},
        {"vacio.txt", "", true},
        {"Pictures/ñandú.bin", std::string("\0\1\2\3", 4), true},
    };
    std::string z = zip::crear(e);
    CHECK(z.size() < grande.size());            // se comprimio
    CHECK_EQ(z.substr(30, 8), std::string("mimetype"));   // primero y sin comprimir (lo exige ODF)
    zip::Lector l;
    std::string err, out;
    CHECK(l.abrirDatos(z, err));
    CHECK_EQ(static_cast<int>(l.nombres().size()), 4);
    CHECK(l.leer("content.xml", out));
    CHECK_EQ(out, grande);
    CHECK(l.leer("vacio.txt", out));
    CHECK_EQ(out, std::string());
    CHECK(l.leer("Pictures/ñandú.bin", out));
    CHECK_EQ(out, std::string("\0\1\2\3", 4));
    CHECK(!l.leer("no-existe", out));
}

PRUEBA("zip: rechaza basura") {
    zip::Lector l;
    std::string err;
    CHECK(!l.abrirDatos("esto no es un zip, pero es largo de sobra para probar", err));
    CHECK(!err.empty());
}

PRUEBA("zip: lo lee unzip del sistema") {
    if (std::system("command -v unzip >/dev/null 2>&1") != 0) return;   // sin unzip: se omite
    std::string r = temporal("mi_ofimatica_prueba.zip");
    archivo::escribir(r, zip::crear({{"a.txt", std::string(1000, 'x'), true}, {"b.txt", "hola", true}}));
    CHECK_EQ(std::system(("unzip -tq " + r + " >/dev/null").c_str()), 0);
    archivo::borrar(r);
}

PRUEBA("xml: escribir y analizar") {
    xml::Escritor w;
    w.abrir("raiz").attr("a", "1 < 2 & \"x\"");
    w.abrir("vacio").cerrar();
    w.abrir("t").texto("hola <mundo> & áé").cerrar();
    std::string doc = w.resultado();
    CHECK(doc.find("<vacio/>") != std::string::npos);

    xml::Nodo raiz;
    std::string err;
    CHECK(xml::analizar(doc, raiz, err));
    CHECK_EQ(raiz.nombre, std::string("raiz"));
    CHECK_EQ(raiz.attr("a", ""), std::string("1 < 2 & \"x\""));
    CHECK(raiz.hijo("vacio") != nullptr);
    CHECK_EQ(raiz.hijo("t")->textoTodo(), std::string("hola <mundo> & áé"));
}

PRUEBA("xml: prolog, comentarios, CDATA, entidades numericas") {
    std::string doc = "\xEF\xBB\xBF<?xml version='1.0'?>\n<!DOCTYPE x [<!ENTITY a 'b'>]>\n<!-- c -->"
                      "<text:p xmlns:text='urn:x' text:style-name='P1'>a<text:s text:c='3'/>b<![CDATA[<c>]]>&#241;&#xE9;<!-- d --></text:p>";
    xml::Nodo raiz;
    std::string err;
    CHECK(xml::analizar(doc, raiz, err));
    CHECK_EQ(raiz.nombre, std::string("text:p"));
    CHECK_EQ(raiz.attr("text:style-name", ""), std::string("P1"));
    CHECK_EQ(static_cast<int>(raiz.hijos.size()), 3);
    CHECK_EQ(raiz.hijos[1].attr("text:c", ""), std::string("3"));
    CHECK_EQ(raiz.hijos[2].texto, std::string("b<c>ñé"));
}

PRUEBA("xml: errores") {
    xml::Nodo raiz;
    std::string err;
    CHECK(!xml::analizar("<a><b></a>", raiz, err));
    CHECK(!xml::analizar("<a>", raiz, err));
    CHECK(!xml::analizar("solo texto", raiz, err));
}

PRUEBA("zip: compresion rapida (la del autoguardado) se lee igual") {
    std::string grande;
    for (int i = 0; i < 2000; i++) grande += "<celda valor=\"" + std::to_string(i * 3) + "\"/>";
    std::string normal = zip::crear({{"content.xml", grande, true}});
    std::string rapida = zip::crear({{"content.xml", grande, true}}, 1);
    CHECK(rapida.size() < grande.size());   // comprime, aunque un poco menos
    zip::Lector l;
    std::string err, out;
    CHECK(l.abrirDatos(rapida, err));
    CHECK(l.leer("content.xml", out));
    CHECK_EQ(out, grande);
    CHECK(normal.size() <= rapida.size());
}
