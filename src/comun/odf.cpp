#include "odf.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "archivo.h"
#include <utility>

namespace odf {

const char* const MIME_TEXTO = "application/vnd.oasis.opendocument.text";
const char* const MIME_HOJA = "application/vnd.oasis.opendocument.spreadsheet";
const char* const MIME_PRESENTACION = "application/vnd.oasis.opendocument.presentation";

void espaciosDeNombres(xml::Escritor& w) {
    w.attr("xmlns:office", "urn:oasis:names:tc:opendocument:xmlns:office:1.0")
     .attr("xmlns:style", "urn:oasis:names:tc:opendocument:xmlns:style:1.0")
     .attr("xmlns:text", "urn:oasis:names:tc:opendocument:xmlns:text:1.0")
     .attr("xmlns:table", "urn:oasis:names:tc:opendocument:xmlns:table:1.0")
     .attr("xmlns:draw", "urn:oasis:names:tc:opendocument:xmlns:drawing:1.0")
     .attr("xmlns:fo", "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0")
     .attr("xmlns:xlink", "http://www.w3.org/1999/xlink")
     .attr("xmlns:dc", "http://purl.org/dc/elements/1.1/")
     .attr("xmlns:meta", "urn:oasis:names:tc:opendocument:xmlns:meta:1.0")
     .attr("xmlns:number", "urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0")
     .attr("xmlns:presentation", "urn:oasis:names:tc:opendocument:xmlns:presentation:1.0")
     .attr("xmlns:svg", "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0")
     .attr("xmlns:of", "urn:oasis:names:tc:opendocument:xmlns:of:1.2")
     .attr("office:version", "1.3");
}

static std::string tipoMedio(const std::string& ruta) {
    std::string e = archivo::extension(ruta);
    if (e == "png") return "image/png";
    if (e == "jpg" || e == "jpeg") return "image/jpeg";
    if (e == "gif") return "image/gif";
    if (e == "svg") return "image/svg+xml";
    if (e == "xml") return "text/xml";
    return "application/octet-stream";
}

std::function<void(const std::string&, std::vector<zip::Entrada>)> alEmpaquetar;

bool guardar(const std::string& ruta, const char* mime, const std::string& content,
             const std::string& styles, const std::vector<zip::Entrada>& extras, std::string& error) {
    xml::Escritor meta;
    meta.abrir("office:document-meta");
    espaciosDeNombres(meta);
    meta.abrir("office:meta").abrir("meta:generator").texto("MiOfimatica/1.0").cerrar();
    meta.cerrar().cerrar();

    xml::Escritor man;
    man.abrir("manifest:manifest")
       .attr("xmlns:manifest", "urn:oasis:names:tc:opendocument:xmlns:manifest:1.0")
       .attr("manifest:version", "1.3");
    man.abrir("manifest:file-entry").attr("manifest:full-path", "/").attr("manifest:version", "1.3")
       .attr("manifest:media-type", mime).cerrar();
    for (const char* p : {"content.xml", "styles.xml", "meta.xml"})
        man.abrir("manifest:file-entry").attr("manifest:full-path", p).attr("manifest:media-type", "text/xml").cerrar();
    for (const zip::Entrada& e : extras)
        man.abrir("manifest:file-entry").attr("manifest:full-path", e.nombre)
           .attr("manifest:media-type", tipoMedio(e.nombre)).cerrar();

    std::vector<zip::Entrada> partes = {
        {"mimetype", mime, false},
        {"content.xml", content, true},
        {"styles.xml", styles, true},
        {"meta.xml", meta.resultado(), true},
    };
    for (const zip::Entrada& e : extras) {
        zip::Entrada x = e;
        // las imagenes ya vienen comprimidas: no vale la pena volver a comprimirlas
        std::string ext = archivo::extension(e.nombre);
        if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "gif") x.comprimir = false;
        partes.push_back(x);
    }
    partes.push_back({"META-INF/manifest.xml", man.resultado(), true});

    if (alEmpaquetar) {
        alEmpaquetar(ruta, std::move(partes));
        return true;
    }
    if (!archivo::escribir(ruta, zip::crear(partes))) {
        error = "No se pudo escribir (¿disco lleno o sin permiso?).";
        return false;
    }
    return true;
}

bool abrir(const std::string& ruta, const char* mime, zip::Lector& paquete,
           xml::Nodo& content, xml::Nodo& styles, std::string& error) {
    if (!paquete.abrir(ruta, error)) return false;
    std::string m;
    if (paquete.leer("mimetype", m)) {
        // "...opendocument.text" tambien acepta "...opendocument.text-template"
        if (m.compare(0, std::strlen(mime), mime) != 0) {
            error = "El archivo es de otro tipo (" + m + ").";
            return false;
        }
    }
    std::string datos;
    if (!paquete.leer("content.xml", datos)) { error = "Al archivo le falta content.xml (¿está dañado?)."; return false; }
    if (!xml::analizar(datos, content, error)) { error = "content.xml: " + error; return false; }
    styles = xml::Nodo();
    if (paquete.leer("styles.xml", datos)) {
        std::string e2;
        xml::analizar(datos, styles, e2);   // si styles.xml falla, se abre igual sin estilos
    }
    return true;
}

double aPuntos(const std::string& medida) {
    char* fin = nullptr;
    double v = std::strtod(medida.c_str(), &fin);
    std::string u = fin ? fin : "";
    if (u == "cm") return v * 72.0 / 2.54;
    if (u == "mm") return v * 72.0 / 25.4;
    if (u == "in" || u == "inch") return v * 72.0;
    if (u == "pc") return v * 12.0;
    if (u == "px") return v * 0.75;
    return v;   // pt o sin unidad
}

std::string cm(double puntos) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.3fcm", puntos * 2.54 / 72.0);
    return buf;
}

std::string color(long c) {
    char b[8];
    std::snprintf(b, sizeof b, "#%06lx", static_cast<unsigned long>(c) & 0xffffff);
    return b;
}

long colorDe(const std::string& s) {
    if (s.size() != 7 || s[0] != '#') return -1;
    char* fin = nullptr;
    long v = std::strtol(s.c_str() + 1, &fin, 16);
    return (fin && *fin == 0) ? v : -1;
}

}  // namespace odf
