#include "zip.h"
#include "plataforma.h"
#include <zlib.h>
#include <ctime>
#include "archivo.h"
#include <utility>

namespace zip {

namespace {

void u16(std::string& s, unsigned v) { s += char(v & 0xff); s += char((v >> 8) & 0xff); }
void u32(std::string& s, unsigned long v) { u16(s, v & 0xffff); u16(s, (v >> 16) & 0xffff); }

unsigned l16(const std::string& s, size_t p) {
    return static_cast<unsigned char>(s[p]) | (static_cast<unsigned char>(s[p + 1]) << 8);
}
unsigned long l32(const std::string& s, size_t p) {
    return l16(s, p) | (static_cast<unsigned long>(l16(s, p + 2)) << 16);
}

// Deflate "crudo" (sin cabecera zlib), que es lo que usa ZIP.
bool desinflar(const std::string& in, std::string& out, int nivel) {
    z_stream z{};
    if (deflateInit2(&z, nivel, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
    out.resize(deflateBound(&z, in.size()));
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.data()));
    z.avail_in = static_cast<uInt>(in.size());
    z.next_out = reinterpret_cast<Bytef*>(&out[0]);
    z.avail_out = static_cast<uInt>(out.size());
    int r = deflate(&z, Z_FINISH);
    out.resize(z.total_out);
    deflateEnd(&z);
    return r == Z_STREAM_END;
}

bool inflar(const char* in, size_t n, size_t tamano, std::string& out) {
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK) return false;
    out.resize(tamano);
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in));
    z.avail_in = static_cast<uInt>(n);
    z.next_out = reinterpret_cast<Bytef*>(tamano ? &out[0] : nullptr);
    z.avail_out = static_cast<uInt>(tamano);
    int r = inflate(&z, Z_FINISH);
    bool ok = (r == Z_STREAM_END) && z.total_out == tamano;
    inflateEnd(&z);
    return ok;
}

}  // namespace

std::string crear(const std::vector<Entrada>& entradas, int nivel) {
    time_t t = time(nullptr);
    tm lt;
    plataforma::tiempoLocal(t, lt);
    unsigned hora = (lt.tm_hour << 11) | (lt.tm_min << 5) | (lt.tm_sec / 2);
    unsigned fecha = ((lt.tm_year - 80) << 9) | ((lt.tm_mon + 1) << 5) | lt.tm_mday;

    std::string out, central;
    for (const Entrada& e : entradas) {
        unsigned long crc = crc32(0L, reinterpret_cast<const Bytef*>(e.datos.data()), static_cast<uInt>(e.datos.size()));
        std::string comprimido;
        unsigned metodo = 0;
        if (e.comprimir && e.datos.size() > 64 && desinflar(e.datos, comprimido, nivel) && comprimido.size() < e.datos.size())
            metodo = 8;
        const std::string& cuerpo = metodo ? comprimido : e.datos;
        size_t desplazamiento = out.size();

        // Cabecera local
        u32(out, 0x04034b50); u16(out, 20); u16(out, 0x0800 /* nombres en UTF-8 */); u16(out, metodo);
        u16(out, hora); u16(out, fecha); u32(out, crc); u32(out, cuerpo.size()); u32(out, e.datos.size());
        u16(out, e.nombre.size()); u16(out, 0);
        out += e.nombre;
        out += cuerpo;

        // Entrada del directorio central
        u32(central, 0x02014b50); u16(central, 20); u16(central, 20); u16(central, 0x0800); u16(central, metodo);
        u16(central, hora); u16(central, fecha); u32(central, crc); u32(central, cuerpo.size()); u32(central, e.datos.size());
        u16(central, e.nombre.size()); u16(central, 0); u16(central, 0); u16(central, 0); u16(central, 0);
        u32(central, 0); u32(central, desplazamiento);
        central += e.nombre;
    }
    size_t inicioCentral = out.size();
    out += central;
    u32(out, 0x06054b50); u16(out, 0); u16(out, 0);
    u16(out, entradas.size()); u16(out, entradas.size());
    u32(out, central.size()); u32(out, inicioCentral); u16(out, 0);
    return out;
}

bool Lector::abrir(const std::string& ruta, std::string& error) {
    std::string d;
    long long tam = archivo::tamano(ruta);
    if (tam > static_cast<long long>(MAX_ARCHIVO)) { error = "El archivo es demasiado grande (más de 256 MB)."; return false; }
    if (!archivo::leer(ruta, d)) { error = "No se pudo leer el archivo."; return false; }
    return abrirDatos(std::move(d), error);
}

bool Lector::abrirDatos(std::string datos, std::string& error) {
    datos_ = std::move(datos);
    entradas_.clear();
    // El fin del directorio central esta al final (puede haber un comentario despues).
    if (datos_.size() < 22) { error = "No es un archivo ZIP (¿está dañado?)."; return false; }
    size_t fin = std::string::npos;
    size_t limite = datos_.size() > 65557 ? datos_.size() - 65557 : 0;
    for (size_t p = datos_.size() - 22 + 1; p-- > limite;) {
        if (l32(datos_, p) == 0x06054b50) { fin = p; break; }
    }
    if (fin == std::string::npos) { error = "No es un archivo ZIP (¿está dañado?)."; return false; }
    unsigned n = l16(datos_, fin + 10);
    size_t p = l32(datos_, fin + 16);
    for (unsigned i = 0; i < n; i++) {
        if (p + 46 > datos_.size() || l32(datos_, p) != 0x02014b50) { error = "El índice del ZIP está dañado."; return false; }
        Info e;
        e.metodo = l16(datos_, p + 10);
        e.crc = l32(datos_, p + 16);
        e.comprimido = l32(datos_, p + 20);
        e.original = l32(datos_, p + 24);
        unsigned largoNombre = l16(datos_, p + 28), extra = l16(datos_, p + 30), comentario = l16(datos_, p + 32);
        size_t local = l32(datos_, p + 42);
        if (p + 46 + largoNombre > datos_.size()) { error = "El índice del ZIP está dañado."; return false; }
        e.nombre = datos_.substr(p + 46, largoNombre);
        if (local + 30 > datos_.size() || l32(datos_, local) != 0x04034b50) { error = "Una entrada del ZIP está dañada."; return false; }
        e.desplazamiento = local + 30 + l16(datos_, local + 26) + l16(datos_, local + 28);
        if (e.desplazamiento + e.comprimido > datos_.size()) { error = "El ZIP está incompleto."; return false; }
        if (e.original > MAX_ENTRADA) {
            error = "«" + e.nombre + "» ocupa más de 64 MB descomprimido: es demasiado para abrirlo aquí.";
            return false;
        }
        // deflate no comprime mas de ~1032 a 1: si dice mas, el indice miente
        if (e.metodo == 8 && e.original > e.comprimido * 1100 + 1024) { error = "El índice del ZIP está dañado."; return false; }
        entradas_.push_back(e);
        p += 46 + largoNombre + extra + comentario;
    }
    return true;
}

bool Lector::existe(const std::string& nombre) const {
    for (const Info& e : entradas_) if (e.nombre == nombre) return true;
    return false;
}

bool Lector::leer(const std::string& nombre, std::string& out) const {
    for (const Info& e : entradas_) {
        if (e.nombre != nombre) continue;
        const char* d = datos_.data() + e.desplazamiento;
        bool ok;
        if (e.metodo == 0) { out.assign(d, e.comprimido); ok = true; }
        else if (e.metodo == 8) ok = inflar(d, e.comprimido, e.original, out);
        else return false;   // metodo no soportado
        return ok && crc32(0L, reinterpret_cast<const Bytef*>(out.data()), static_cast<uInt>(out.size())) == e.crc;
    }
    return false;
}

std::vector<std::string> Lector::nombres() const {
    std::vector<std::string> v;
    for (const Info& e : entradas_) v.push_back(e.nombre);
    return v;
}

}  // namespace zip
