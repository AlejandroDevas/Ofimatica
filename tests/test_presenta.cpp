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

    std::string ruta = temporal("prueba_ofimatica.odp"), error;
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

PRUEBA("presenta: importar PPTX") {
    // 4:3 (9 144 000 x 6 858 000 EMU): escala 900/6858000, centrada con 200 de margen a cada lado
    std::string pres =
        "<p:presentation xmlns:p=\"p\" xmlns:r=\"r\"><p:sldIdLst><p:sldId id=\"257\" r:id=\"rId3\"/><p:sldId id=\"256\" r:id=\"rId2\"/>"
        "<p:sldId id=\"258\" r:id=\"rId9\"/></p:sldIdLst><p:sldSz cx=\"9144000\" cy=\"6858000\"/></p:presentation>";
    std::string presRels =
        "<Relationships><Relationship Id=\"rId2\" Type=\"x/slide\" Target=\"slides/slide1.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"x/slide\" Target=\"slides/slide2.xml\"/></Relationships>";
    // diapositiva 2 (va primera): titulo heredado del diseño, cuerpo con viñetas, un grupo con una imagen y una tabla
    std::string s2 =
        "<p:sld><p:cSld><p:spTree>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph type=\"title\"/></p:nvPr></p:nvSpPr><p:spPr/>"
        "<p:txBody><a:p><a:r><a:rPr sz=\"4400\"/><a:t>Mi título</a:t></a:r></a:p></p:txBody></p:sp>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph idx=\"1\"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"457200\" y=\"1600200\"/><a:ext cx=\"8229600\" cy=\"4525963\"/></a:xfrm></p:spPr>"
        "<p:txBody><a:p><a:r><a:t>uno</a:t></a:r></a:p><a:p><a:r><a:t>dos</a:t></a:r><a:br/><a:r><a:t>tres</a:t></a:r></a:p><a:p/></p:txBody></p:sp>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph type=\"body\" idx=\"2\"/></p:nvPr></p:nvSpPr><p:spPr/><p:txBody><a:p/></p:txBody></p:sp>"
        "<p:grpSp><p:grpSpPr><a:xfrm><a:off x=\"1000000\" y=\"1000000\"/><a:ext cx=\"2000000\" cy=\"2000000\"/>"
        "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1000000\" cy=\"1000000\"/></a:xfrm></p:grpSpPr>"
        "<p:pic><p:blipFill><a:blip r:embed=\"rId5\"/></p:blipFill><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"500000\" cy=\"500000\"/></a:xfrm></p:spPr></p:pic>"
        "<p:pic><p:blipFill><a:blip r:embed=\"rId6\"/></p:blipFill><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1\" cy=\"1\"/></a:xfrm></p:spPr></p:pic>"
        "</p:grpSp>"
        "<p:graphicFrame/>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph type=\"sldNum\"/></p:nvPr></p:nvSpPr><p:spPr/><p:txBody><a:p><a:r><a:t>7</a:t></a:r></a:p></p:txBody></p:sp>"
        "</p:spTree></p:cSld></p:sld>";
    std::string s2Rels =
        "<Relationships><Relationship Id=\"rId1\" Type=\"http://x/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout2.xml\"/>"
        "<Relationship Id=\"rId5\" Type=\"x/image\" Target=\"../media/image1.png\"/>"
        "<Relationship Id=\"rId6\" Type=\"x/image\" Target=\"../media/image2.emf\"/></Relationships>";
    std::string layout =
        "<p:sldLayout><p:cSld><p:spTree><p:sp><p:nvSpPr><p:nvPr><p:ph type=\"title\"/></p:nvPr></p:nvSpPr>"
        "<p:spPr><a:xfrm><a:off x=\"457200\" y=\"274638\"/><a:ext cx=\"8229600\" cy=\"1143000\"/></a:xfrm></p:spPr></p:sp></p:spTree></p:cSld></p:sldLayout>";
    // diapositiva 1 (va segunda): un cuadro centrado en negrita sin ser marcador
    std::string s1 =
        "<p:sld><p:cSld><p:spTree><p:sp><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"9144000\" cy=\"6858000\"/></a:xfrm></p:spPr>"
        "<p:txBody><a:p><a:pPr algn=\"ctr\"/><a:r><a:rPr b=\"1\" sz=\"1800\"/><a:t>Gracias</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>";
    std::string png("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\x10\0\0\0\x10", 24);
    std::string datos = zip::crear({{"ppt/presentation.xml", pres, true}, {"ppt/_rels/presentation.xml.rels", presRels, true},
                                    {"ppt/slides/slide1.xml", s1, true}, {"ppt/slides/slide2.xml", s2, true},
                                    {"ppt/slides/_rels/slide2.xml.rels", s2Rels, true},
                                    {"ppt/slideLayouts/slideLayout2.xml", layout, true},
                                    {"ppt/media/image1.png", png, true}, {"ppt/media/image2.emf", "EMF", true}});
    std::string ruta = temporal("prueba_ofimatica.pptx"), error, aviso;
    CHECK(archivo::escribir(ruta, datos));
    Presentacion p;
    CHECK(formatos::abrirPptx(ruta, p, error, aviso));
    CHECK_EQ(p.diapositivas.size(), static_cast<size_t>(2));   // rId9 no existe: se salta
    const auto& a = p.diapositivas[0].cajas;
    CHECK_EQ(a.size(), static_cast<size_t>(3));                // titulo, cuerpo, imagen (sin el vacio ni el numero)
    if (a.size() == 3) {
        double e = 900.0 / 6858000;
        CHECK_EQ(a[0].texto, std::string("Mi título"));
        CHECK_EQ(a[0].y, static_cast<int>(274638 * e + 0.5));  // del diseño
        CHECK_EQ(a[0].x, static_cast<int>(200 + 457200 * e + 0.5));
        CHECK(a[0].negrita);
        CHECK_EQ(a[0].tamano, static_cast<int>(44 * 12700 * e + 0.5));
        CHECK_EQ(a[1].texto, std::string("uno\ndos\ntres"));
        CHECK(a[1].vinetas);
        CHECK_EQ(a[2].tipo, Caja::IMAGEN);
        CHECK_EQ(a[2].x, static_cast<int>(200 + 1000000 * e + 0.5));   // dentro del grupo, escalado x2
        CHECK_EQ(a[2].w, static_cast<int>(1000000 * e + 0.5));
        CHECK_EQ(p.imagenes.size(), static_cast<size_t>(1));
    }
    const auto& b = p.diapositivas[1].cajas;
    CHECK_EQ(b.size(), static_cast<size_t>(1));
    if (!b.empty()) {
        CHECK_EQ(b[0].alineacion, Caja::CENTRO);
        CHECK(b[0].negrita);
        CHECK(!b[0].vinetas);
        CHECK_EQ(b[0].w, 1200);
    }
    CHECK(aviso.find("1 elementos") != std::string::npos);   // la tabla
    CHECK(aviso.find("1 imágenes") != std::string::npos);    // el EMF
    CHECK(!formatos::abrirPptx(temporal("no_existe.pptx"), p, error, aviso));
    archivo::borrar(ruta);
}

PRUEBA("presenta: fondo, color de letra y notas en ODP") {
    Presentacion p;
    p.diapositivas.push_back(Presentacion::dePlantilla(Presentacion::TITULO_Y_VINETAS));
    p.diapositivas[0].fondo = 0x1f4e79;
    p.diapositivas[0].cajas[0].texto = "Título blanco";
    p.diapositivas[0].cajas[0].color = 0xffffff;
    p.diapositivas[0].notas = "Saludar al público\n  y presentar el tema";
    p.diapositivas[1].fondo = 0x1f4e79;   // mismo fondo: mismo estilo
    p.diapositivas[1].cajas[0].texto = "Normal";
    std::string ruta = temporal("prueba_colores.odp"), error;
    CHECK(formatos::guardarOdp(p, ruta, error));
    Presentacion q;
    CHECK(formatos::abrirOdp(ruta, q, error));
    CHECK_EQ(q.diapositivas.size(), static_cast<size_t>(2));
    if (q.diapositivas.size() == 2) {
        CHECK_EQ(q.diapositivas[0].fondo, 0x1f4e79L);
        CHECK_EQ(q.diapositivas[1].fondo, 0x1f4e79L);
        CHECK_EQ(q.diapositivas[0].cajas[0].color, 0xffffffL);
        CHECK_EQ(q.diapositivas[1].cajas[0].color, Caja::SIN_COLOR);
        CHECK_EQ(q.diapositivas[0].notas, p.diapositivas[0].notas);
        CHECK_EQ(q.diapositivas[1].notas, std::string());
    }
    archivo::borrar(ruta);
}

PRUEBA("presenta: fondo, color y notas de un PPTX") {
    std::string pres = "<p:presentation><p:sldIdLst><p:sldId r:id=\"rId2\"/></p:sldIdLst></p:presentation>";
    std::string rels = "<Relationships><Relationship Id=\"rId2\" Target=\"slides/slide1.xml\"/></Relationships>";
    std::string s1 =
        "<p:sld><p:cSld><p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"102030\"/></a:solidFill></p:bgPr></p:bg><p:spTree>"
        "<p:sp><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"6096000\" cy=\"1000000\"/></a:xfrm></p:spPr>"
        "<p:txBody><a:p><a:r><a:rPr><a:solidFill><a:srgbClr val=\"FFC000\"/></a:solidFill></a:rPr><a:t>Hola</a:t></a:r></a:p></p:txBody></p:sp>"
        "</p:spTree></p:cSld></p:sld>";
    std::string s1r = "<Relationships><Relationship Id=\"rId3\" Type=\"http://x/relationships/notesSlide\" Target=\"../notesSlides/notesSlide1.xml\"/></Relationships>";
    std::string notas =
        "<p:notes><p:cSld><p:spTree>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph type=\"sldImg\"/></p:nvPr></p:nvSpPr></p:sp>"
        "<p:sp><p:nvSpPr><p:nvPr><p:ph type=\"body\" idx=\"1\"/></p:nvPr></p:nvSpPr><p:txBody>"
        "<a:p><a:r><a:t>Hablar despacio</a:t></a:r></a:p><a:p><a:r><a:t>Mostrar el gráfico</a:t></a:r></a:p></p:txBody></p:sp>"
        "</p:spTree></p:cSld></p:notes>";
    std::string datos = zip::crear({{"ppt/presentation.xml", pres, true}, {"ppt/_rels/presentation.xml.rels", rels, true},
                                    {"ppt/slides/slide1.xml", s1, true}, {"ppt/slides/_rels/slide1.xml.rels", s1r, true},
                                    {"ppt/notesSlides/notesSlide1.xml", notas, true}});
    std::string ruta = temporal("prueba_notas.pptx"), error, aviso;
    CHECK(archivo::escribir(ruta, datos));
    Presentacion p;
    CHECK(formatos::abrirPptx(ruta, p, error, aviso));
    if (p.diapositivas.size() == 1 && p.diapositivas[0].cajas.size() == 1) {
        CHECK_EQ(p.diapositivas[0].fondo, 0x102030L);
        CHECK_EQ(p.diapositivas[0].cajas[0].color, 0xffc000L);
        CHECK_EQ(p.diapositivas[0].notas, std::string("Hablar despacio\nMostrar el gráfico"));
    } else CHECK(false);
    archivo::borrar(ruta);
}

PRUEBA("presenta: notas sin presentation:class (como las guarda LibreOffice)") {
    std::string content =
        "<office:document-content><office:body><office:presentation><draw:page>"
        "<presentation:notes><draw:page-thumbnail presentation:class=\"page\"/>"
        "<draw:frame draw:layer=\"layout\"><draw:text-box><text:p>Saludar</text:p><text:p>y seguir</text:p></draw:text-box></draw:frame>"
        "</presentation:notes></draw:page></office:presentation></office:body></office:document-content>";
    std::string ruta = temporal("prueba_notas_lo.odp"), error;
    archivo::escribir(ruta, zip::crear({{"mimetype", "application/vnd.oasis.opendocument.presentation", false},
                                        {"content.xml", content, true}}));
    Presentacion p;
    CHECK(formatos::abrirOdp(ruta, p, error));
    CHECK_EQ(p.diapositivas.size(), static_cast<size_t>(1));
    if (!p.diapositivas.empty()) CHECK_EQ(p.diapositivas[0].notas, std::string("Saludar\ny seguir"));
    archivo::borrar(ruta);
}

PRUEBA("presenta: estilos por partes y negrita de todo el cuadro") {
    Caja c;
    c.texto = "uno dos\ntres";
    c.estilos = "BBBBBBB" "A" "BBBB";               // todo en negrita (el salto no cuenta)
    c.normalizarEstilos();
    CHECK(c.negrita);
    CHECK(c.estilos.empty());
    c.negrita = false;
    c.estilos = "AAAACCC";                           // "dos" en cursiva; corto: se completa
    c.normalizarEstilos();
    CHECK(!c.negrita);
    CHECK_EQ(c.estilos.size(), c.texto.size());
    CHECK_EQ(c.bits(4), static_cast<int>(Caja::CURSIVA));
    CHECK_EQ(c.bits(10), 0);
    c.estilos = std::string(c.texto.size(), 'A');
    c.normalizarEstilos();
    CHECK(c.estilos.empty());
}

PRUEBA("presenta: temas") {
    Diapositiva d = Presentacion::dePlantilla(Presentacion::TITULO_Y_VINETAS);
    const auto& temas = Presentacion::temas();
    CHECK(temas.size() >= 4);
    Presentacion::aplicarTema(temas[1], d);
    CHECK_EQ(d.fondo, temas[1].fondo);
    CHECK_EQ(d.cajas[0].color, temas[1].titulo);
    CHECK_EQ(d.cajas[1].color, temas[1].texto);
    Diapositiva nueva = Presentacion::dePlantilla(Presentacion::DOS_COLUMNAS);
    Presentacion::copiarAspecto(d, nueva);
    CHECK_EQ(nueva.fondo, temas[1].fondo);
    CHECK_EQ(nueva.cajas[0].color, temas[1].titulo);
    CHECK_EQ(nueva.cajas.back().color, temas[1].texto);
    Presentacion::aplicarTema(temas[0], d);          // Blanco: sin colores
    CHECK_EQ(d.fondo, static_cast<long>(Caja::SIN_COLOR));
    CHECK_EQ(d.cajas[0].color, static_cast<long>(Caja::SIN_COLOR));
}

PRUEBA("presenta: estilos por partes en ODP y PPTX") {
    Presentacion p;
    Caja& c = p.diapositivas[0].cajas[1];
    c.texto = "Precio  final: $10\nsubrayado";
    c.estilos = std::string(c.texto.size(), 'A');
    for (size_t i = 0; i < 6; i++) c.estilos[i] = 'B';             // "Precio" negrita
    for (size_t i = 15; i < 18; i++) c.estilos[i] = 'D';           // "$10" negrita y cursiva
    for (size_t i = 19; i < c.texto.size(); i++) c.estilos[i] = 'E';   // linea 2 subrayada
    c.normalizarEstilos();
    std::string ruta = temporal("prueba_tramos.odp"), error, aviso;
    CHECK(formatos::guardarOdp(p, ruta, error));
    Presentacion r;
    CHECK(formatos::abrirOdp(ruta, r, error));
    const Caja& rc = r.diapositivas[0].cajas[1];
    CHECK_EQ(rc.texto, c.texto);
    CHECK_EQ(rc.estilos, c.estilos);
    CHECK_EQ(rc.negrita, c.negrita);
    CHECK(r.diapositivas[0].cajas[0].negrita);                 // el titulo sigue en negrita entera
    CHECK(r.diapositivas[0].cajas[0].estilos.empty());
    archivo::borrar(ruta);

    std::string pres = "<p:presentation><p:sldIdLst><p:sldId r:id=\"rId2\"/></p:sldIdLst></p:presentation>";
    std::string rels = "<Relationships><Relationship Id=\"rId2\" Target=\"slides/slide1.xml\"/></Relationships>";
    std::string s1 =
        "<p:sld><p:cSld><p:spTree><p:sp><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"6096000\" cy=\"1000000\"/></a:xfrm></p:spPr>"
        "<p:txBody><a:p><a:r><a:rPr b=\"1\"/><a:t>Hola</a:t></a:r><a:r><a:t> a </a:t></a:r><a:r><a:rPr i=\"1\" u=\"sng\"/><a:t>todos</a:t></a:r></a:p>"
        "<a:p><a:r><a:rPr u=\"none\"/><a:t>fin</a:t></a:r></a:p></p:txBody></p:sp>"
        "<p:sp><p:spPr><a:xfrm><a:off x=\"0\" y=\"2000000\"/><a:ext cx=\"6096000\" cy=\"1000000\"/></a:xfrm></p:spPr>"
        "<p:txBody><a:p><a:r><a:rPr b=\"1\"/><a:t>Todo</a:t></a:r></a:p><a:p><a:r><a:rPr b=\"1\"/><a:t>negrita</a:t></a:r></a:p></p:txBody></p:sp>"
        "</p:spTree></p:cSld></p:sld>";
    CHECK(archivo::escribir(ruta = temporal("prueba_tramos.pptx"),
                            zip::crear({{"ppt/presentation.xml", pres, true}, {"ppt/_rels/presentation.xml.rels", rels, true},
                                        {"ppt/slides/slide1.xml", s1, true}})));
    Presentacion x;
    CHECK(formatos::abrirPptx(ruta, x, error, aviso));
    if (x.diapositivas.size() == 1 && x.diapositivas[0].cajas.size() == 2) {
        const Caja& a = x.diapositivas[0].cajas[0];
        CHECK_EQ(a.texto, std::string("Hola a todos\nfin"));
        CHECK(!a.negrita);
        CHECK_EQ(a.bits(0), static_cast<int>(Caja::NEGRITA));
        CHECK_EQ(a.bits(5), 0);
        CHECK_EQ(a.bits(8), static_cast<int>(Caja::CURSIVA | Caja::SUBRAYADO));
        CHECK_EQ(a.bits(14), 0);
        const Caja& b = x.diapositivas[0].cajas[1];
        CHECK(b.negrita);
        CHECK(b.estilos.empty());
    } else CHECK(false);
    archivo::borrar(ruta);
}
