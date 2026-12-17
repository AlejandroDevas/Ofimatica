// Archivos dañados, truncados o hechos a proposito: los lectores tienen que
// devolver false con un mensaje, nunca colgarse ni romper la memoria.
// (Para verlo de verdad: make asan, que corre esto con AddressSanitizer.)
#include <algorithm>
#include <cstdlib>
#include <functional>
#include "prueba.h"
#include "../src/calc/formatos_calc.h"
#include "../src/presenta/formatos_presenta.h"
#include "../src/texto/doc_texto.h"
#include "../src/texto/formatos_texto.h"
#include "archivo.h"
#include "imagen_info.h"
#include "jpeg.h"
#include "xml.h"
#include "zip.h"

namespace {

// Con FUZZ=n en el entorno se hacen n veces mas intentos, con otra semilla
// (FUZZ=50 make asan, para una pasada larga).
int fuzz() { const char* f = std::getenv("FUZZ"); return f ? std::max(1, std::atoi(f)) : 1; }

struct Azar {   // determinista: el mismo fallo se repite en cada corrida
    unsigned long s = 12345 + 7919ul * static_cast<unsigned long>(fuzz() - 1);
    unsigned long operator()(unsigned long n) { s = s * 6364136223846793005UL + 1442695040888963407UL; return (s >> 33) % n; }
};

using Abridor = std::function<bool(const std::string& ruta, std::string& error)>;
const std::string RUTA = temporal("prueba_ofimatica_dañado");

int abrirTodo(const Abridor& abrir, const std::string& bytes) {
    archivo::escribir(RUTA, bytes);
    std::string error;
    bool ok = abrir(RUTA, error);
    if (!ok && error.empty()) CHECK(!"un lector fallo sin decir por que");
    return ok ? 1 : 0;
}

// Mutaciones del XML de adentro (lo que de verdad ejercita los lectores).
std::string mutarXml(std::string x, Azar& az) {
    if (x.empty()) return x;
    static const char* basura[] = {"<", ">", "&", "&#99999999;", "\"", "</a>", "<a>", "=", "&#x;", "]]>", "\xFF\xFE", "<!--", "9999999999", "-1"};
    switch (az(5)) {
        case 0: return x.substr(0, az(x.size()));                            // truncar
        case 1: { size_t p = az(x.size()); return x.erase(p, az(40) + 1); }  // borrar un trozo
        case 2: return x.insert(az(x.size()), basura[az(14)]);
        case 3: { x[az(x.size())] = static_cast<char>(az(256)); return x; }
        default: {   // duplicar un trozo (etiquetas repetidas o sin cerrar)
            size_t p = az(x.size()), n = std::min<size_t>(az(200), x.size() - p);
            return x.insert(az(x.size()), x.substr(p, n));
        }
    }
}

void maltratar(const char* formato, const std::string& valido, const Abridor& abrir) {
    Azar az;
    CHECK_EQ(abrirTodo(abrir, valido), 1);
    // 1. truncado en muchos puntos y bytes cambiados al azar (sobre el ZIP)
    for (int i = 1; i <= 40; i++) abrirTodo(abrir, valido.substr(0, valido.size() * i / 41));
    for (int i = 0; i < 150 * fuzz(); i++) {
        std::string m = valido;
        for (int k = 0; k < 1 + static_cast<int>(az(4)); k++) m[az(m.size())] = static_cast<char>(az(256));
        abrirTodo(abrir, m);
    }
    // 2. ZIP sano con el XML de adentro dañado
    zip::Lector z;
    std::string err;
    CHECK(z.abrirDatos(valido, err));
    std::vector<zip::Entrada> entradas;
    for (const std::string& n : z.nombres()) {
        zip::Entrada e;
        e.nombre = n;
        z.leer(n, e.datos);
        e.comprimir = n != "mimetype";
        entradas.push_back(e);
    }
    int abiertos = 0, total = 0;
    for (int i = 0; i < 400 * fuzz(); i++) {
        std::vector<zip::Entrada> m = entradas;
        size_t cual = az(m.size());
        if (m[cual].nombre.find(".xml") == std::string::npos) continue;
        for (int k = 0; k < 1 + static_cast<int>(az(3)); k++) m[cual].datos = mutarXml(m[cual].datos, az);
        abiertos += abrirTodo(abrir, zip::crear(m));
        total++;
    }
    std::cerr << "    [" << formato << ": " << abiertos << " de " << total << " archivos dañados se abrieron igual]\n";
    archivo::borrar(RUTA);
}

std::string bytesDe(const std::string& ruta) { std::string b; archivo::leer(ruta, b); archivo::borrar(ruta); return b; }

}  // namespace

PRUEBA("robustez: ODT y DOCX dañados") {
    DocTexto d;
    d.agregar("Título\n", estilo::TITULO1, 0);
    d.agregar("Texto con ", estilo::NORMAL, 0);
    d.agregar("negrita\n", estilo::NORMAL, estilo::NEGRITA);
    d.agregar("• una viñeta\n", estilo::NORMAL, estilo::CURSIVA);
    std::string err;
    CHECK(formatos::guardarOdt(d, temporal("r.odt"), err));
    maltratar("odt", bytesDe(temporal("r.odt")), [](const std::string& r, std::string& e) { DocTexto x; return formatos::abrirOdt(r, x, e); });

    std::string doc = "<w:document><w:body><w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr><w:r><w:t>Hola</w:t></w:r></w:p>"
                      "<w:p><w:r><w:rPr><w:b/></w:rPr><w:t xml:space=\"preserve\">mundo </w:t></w:r><w:r><w:tab/><w:t>fin</w:t></w:r></w:p></w:body></w:document>";
    std::string docx = zip::crear({{"[Content_Types].xml", "<Types/>", true}, {"word/document.xml", doc, true}});
    maltratar("docx", docx, [](const std::string& r, std::string& e) { DocTexto x; return formatos::abrirDocx(r, x, e); });
}

PRUEBA("robustez: ODS y XLSX dañados") {
    Libro l;
    l.poner(0, 0, 0, "Producto");
    l.poner(0, 1, 1, "12.5");
    l.poner(0, 2, 1, "=SUMA(B1:B2)*2");
    l.poner(0, 3, 0, "50%");
    l.ponerAnchoColumna(0, 0, 150);
    int h = l.agregarHoja("Otra");
    l.poner(h, 0, 0, "=Hoja1!B3");
    std::string err;
    CHECK(formatos::guardarOds(l, temporal("r.ods"), err));
    maltratar("ods", bytesDe(temporal("r.ods")), [](const std::string& r, std::string& e) { Libro x; std::string a; return formatos::abrirOds(r, x, e, a); });

    std::string wb = "<workbook><sheets><sheet name=\"H\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>";
    std::string rels = "<Relationships><Relationship Id=\"rId1\" Target=\"worksheets/sheet1.xml\"/></Relationships>";
    std::string ss = "<sst><si><t>uno</t></si><si><t>dos</t></si></sst>";
    std::string st = "<styleSheet><numFmts><numFmt numFmtId=\"164\" formatCode=\"0.00%\"/></numFmts><fonts><font/><font><b/></font></fonts>"
                     "<cellXfs><xf numFmtId=\"0\" fontId=\"0\"/><xf numFmtId=\"164\" fontId=\"1\"/></cellXfs></styleSheet>";
    std::string s1 = "<worksheet><cols><col min=\"1\" max=\"3\" width=\"12\"/></cols><sheetData>"
                     "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\" s=\"1\"><v>0.5</v></c></row>"
                     "<row r=\"2\"><c r=\"A2\"><f t=\"shared\" ref=\"A2:A3\" si=\"0\">B1*2</f><v>1</v></c><c r=\"XFD1048576\"><v>1</v></c></row>"
                     "<row r=\"3\"><c r=\"A3\"><f t=\"shared\" si=\"0\"/></c><c r=\"B3\" t=\"s\"><v>7</v></c></row></sheetData></worksheet>";
    std::string xlsx = zip::crear({{"xl/workbook.xml", wb, true}, {"xl/_rels/workbook.xml.rels", rels, true}, {"xl/sharedStrings.xml", ss, true},
                                   {"xl/styles.xml", st, true}, {"xl/worksheets/sheet1.xml", s1, true}});
    maltratar("xlsx", xlsx, [](const std::string& r, std::string& e) { Libro x; std::string a; return formatos::abrirXlsx(r, x, e, a); });
}

PRUEBA("robustez: ODP dañado") {
    Presentacion p;
    p.diapositivas[0].cajas[0].texto = "Título";
    Diapositiva d = Presentacion::dePlantilla(Presentacion::TITULO_E_IMAGEN);
    d.cajas[1].imagen = p.agregarImagen(std::string("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\x10\0\0\0\x10", 24), "png");
    p.diapositivas.push_back(d);
    std::string err;
    CHECK(formatos::guardarOdp(p, temporal("r.odp"), err));
    maltratar("odp", bytesDe(temporal("r.odp")), [](const std::string& r, std::string& e) { Presentacion x; return formatos::abrirOdp(r, x, e); });
}

PRUEBA("robustez: bombas ZIP y tamaños falsos") {
    std::string ceros(1 << 20, '\0');
    std::string z = zip::crear({{"content.xml", ceros, true}});
    zip::Lector l;
    std::string err, out;
    CHECK(l.abrirDatos(z, err));
    CHECK(l.leer("content.xml", out));
    CHECK_EQ(out.size(), ceros.size());
    // el indice dice 100 MB: se rechaza sin reservar nada
    auto conTamano = [&](unsigned long tam) {
        std::string m = z;
        size_t cd = m.rfind(std::string("PK\x01\x02", 4));
        for (int i = 0; i < 4; i++) m[cd + 24 + i] = static_cast<char>((tam >> (8 * i)) & 0xff);
        return m;
    };
    CHECK(!l.abrirDatos(conTamano(100ul << 20), err));
    CHECK(err.find("64 MB") != std::string::npos);
    CHECK(!l.abrirDatos(conTamano(0xFFFFFFFFul), err));
    // dice menos de lo que hay: la descompresion se detiene y falla
    CHECK(l.abrirDatos(conTamano(10), err));
    CHECK(!l.leer("content.xml", out));
    // proporcion imposible para deflate (2 MB a partir de 1 KB)
    std::string chico = zip::crear({{"a.xml", std::string(100000, 'a'), true}});
    size_t cd = chico.rfind(std::string("PK\x01\x02", 4));
    unsigned long dos = 2ul << 20;
    for (int i = 0; i < 4; i++) chico[cd + 24 + i] = static_cast<char>((dos >> (8 * i)) & 0xff);
    CHECK(!l.abrirDatos(chico, err));
}

PRUEBA("robustez: XML enorme, profundo o con entidades raras") {
    xml::Nodo n;
    std::string err;
    std::string profundo;
    for (int i = 0; i < 100000; i++) profundo += "<a>";
    CHECK(!xml::analizar(profundo, n, err));
    CHECK(err.find("profundo") != std::string::npos);

    std::string muchos = "<r>";
    for (int i = 0; i < 2000; i++) muchos += "<c/>x";
    muchos += "</r>";
    CHECK(xml::analizar(muchos, n, err));
    CHECK(!xml::analizar(muchos, n, err, 1000));
    CHECK(err.find("demasiado grande") != std::string::npos);
    CHECK(n.hijos.empty());

    // muchos '&' sin ';' no deben volver lento el analisis (antes era cuadratico)
    std::string amp = "<r>" + std::string(2000000, '&') + "</r>";
    CHECK(xml::analizar(amp, n, err));
    CHECK_EQ(n.textoTodo().size(), static_cast<size_t>(2000000));
    CHECK(xml::analizar("<r a=\"&#1114112;&#0;&#xD800;&#x;\">&#99999999999999999999;</r>", n, err));
}

PRUEBA("robustez: tamaño de imagenes sin decodificar") {
    int w, h;
    std::string png("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x01\x00\0\0\0\xC8", 24);   // 256 x 200
    CHECK(imagen_info::dimensiones(png, w, h));
    CHECK_EQ(w, 256); CHECK_EQ(h, 200);
    std::string enorme("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x4E\x20\0\0\x4E\x20", 24);   // 20000 x 20000
    std::string err;
    CHECK(!imagen_info::aceptable(enorme, err));
    CHECK(err.find("20000") != std::string::npos);
    std::string gif("GIF89a\x40\x01\xF0\x00", 10);   // 320 x 240
    CHECK(imagen_info::dimensiones(gif, w, h));
    CHECK_EQ(w, 320); CHECK_EQ(h, 240);
    // JPEG: SOI, APP0 de 16 bytes, SOF0 con 480 x 640
    std::string jpg("\xFF\xD8\xFF\xE0\x00\x10JFIF\0\x01\x01\0\0\x01\0\x01\0\0\xFF\xC0\x00\x11\x08\x01\xE0\x02\x80\x03", 30);
    jpg += std::string(20, '\0');
    CHECK(imagen_info::dimensiones(jpg, w, h));
    CHECK_EQ(w, 640); CHECK_EQ(h, 480);
    std::string png2;
    CHECK(archivo::leer("tests/datos/imagen.png", png2));
    CHECK(imagen_info::dimensiones(png2, w, h));
    CHECK_EQ(w, 2000); CHECK_EQ(h, 1200);
    // truncados o basura: nunca leen fuera
    for (size_t n = 0; n < jpg.size(); n++) imagen_info::dimensiones(jpg.substr(0, n), w, h);
    for (size_t n = 0; n < 24; n++) CHECK(!imagen_info::dimensiones(png.substr(0, n), w, h));
    CHECK(!imagen_info::dimensiones("BM", w, h));
}

PRUEBA("jpeg: codificar fotos") {
    const int W = 640, H = 480;
    std::vector<unsigned char> rgb(W * H * 3), rgba(W * H * 4);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {   // un degradado, como una foto
            unsigned char p[3] = {static_cast<unsigned char>(x * 255 / W), static_cast<unsigned char>(y * 255 / H), 128};
            for (int k = 0; k < 3; k++) { rgb[(y * W + x) * 3 + k] = p[k]; rgba[(y * W + x) * 4 + k] = p[k]; }
            rgba[(y * W + x) * 4 + 3] = 255;
        }
    std::string a, b;
    CHECK(jpeg::codificar(rgb.data(), W, H, 3, 0, 85, a));
    CHECK(jpeg::codificar(rgba.data(), W, H, 4, W * 4, 85, b));
    int w, h;
    CHECK(imagen_info::dimensiones(a, w, h));
    CHECK_EQ(w, W); CHECK_EQ(h, H);
    CHECK(a.size() < static_cast<size_t>(W * H / 4));   // mucho menos que los pixeles crudos
    CHECK(a.size() > 1000);
    CHECK(b.size() > 1000);
    std::string c;
    CHECK(!jpeg::codificar(rgb.data(), 0, H, 3, 0, 85, c));
    CHECK(!jpeg::codificar(rgb.data(), W, H, 2, 0, 85, c));
    std::cerr << "    [JPEG 640x480 calidad 85: " << a.size() / 1024 << " KB]\n";
}

PRUEBA("robustez: PPTX dañado") {
    std::string pres = "<p:presentation><p:sldIdLst><p:sldId r:id=\"rId2\"/><p:sldId r:id=\"rId3\"/></p:sldIdLst>"
                       "<p:sldSz cx=\"12192000\" cy=\"6858000\"/></p:presentation>";
    std::string rels = "<Relationships><Relationship Id=\"rId2\" Target=\"slides/slide1.xml\"/>"
                       "<Relationship Id=\"rId3\" Target=\"/ppt/slides/../slides/slide2.xml\"/></Relationships>";
    std::string s1 = "<p:sld><p:cSld><p:spTree><p:sp><p:nvSpPr><p:nvPr><p:ph type=\"title\"/></p:nvPr></p:nvSpPr><p:spPr/>"
                     "<p:txBody><a:p><a:r><a:rPr sz=\"4400\" b=\"1\"/><a:t>Hola</a:t></a:r></a:p></p:txBody></p:sp>"
                     "<p:grpSp><p:grpSpPr><a:xfrm><a:off x=\"1\" y=\"1\"/><a:ext cx=\"10\" cy=\"10\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"5\"/></a:xfrm></p:grpSpPr>"
                     "<p:pic><p:blipFill><a:blip r:embed=\"rId1\"/></p:blipFill><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"5\" cy=\"5\"/></a:xfrm></p:spPr></p:pic>"
                     "</p:grpSp></p:spTree></p:cSld></p:sld>";
    std::string s1r = "<Relationships><Relationship Id=\"rId1\" Target=\"../media/a.png\"/>"
                      "<Relationship Id=\"rId9\" Type=\"x/slideLayout\" Target=\"../../../../../etc/passwd\"/></Relationships>";
    std::string s2 = "<p:sld><p:cSld><p:spTree><p:sp><p:spPr><a:xfrm><a:off x=\"-99999999999\" y=\"1e300\"/><a:ext cx=\"1e308\" cy=\"5\"/></a:xfrm></p:spPr>"
                     "<p:txBody><a:p><a:r><a:t>x</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>";
    std::string png("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\x10\0\0\0\x10", 24);
    std::string pptx = zip::crear({{"ppt/presentation.xml", pres, true}, {"ppt/_rels/presentation.xml.rels", rels, true},
                                   {"ppt/slides/slide1.xml", s1, true}, {"ppt/slides/_rels/slide1.xml.rels", s1r, true},
                                   {"ppt/slides/slide2.xml", s2, true}, {"ppt/media/a.png", png, true}});
    maltratar("pptx", pptx, [](const std::string& r, std::string& e) { Presentacion x; std::string a; return formatos::abrirPptx(r, x, e, a); });
}
