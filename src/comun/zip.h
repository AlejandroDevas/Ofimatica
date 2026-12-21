#ifndef ZIP_H
#define ZIP_H

#include <string>
#include <vector>

// Contenedor ZIP minimo (lo justo para ODF y OOXML): sin cifrado, sin ZIP64.
// La compresion la hace zlib, que ya esta en cualquier Linux.
namespace zip {

struct Entrada {
    std::string nombre;     // "content.xml", "Pictures/img1.png"
    std::string datos;
    bool comprimir = true;  // ODF exige que "mimetype" vaya sin comprimir y primero
};

// Arma el ZIP completo en memoria. nivel: el de zlib (-1 = el normal, 1 = el mas
// rapido, que usa el autoguardado).
std::string crear(const std::vector<Entrada>& entradas, int nivel = -1);

// Limites contra archivos dañados o hechos a proposito ("bombas ZIP"): en un
// equipo con 2 GB, un archivo que se descomprime a gigas no debe colgarlo.
const size_t MAX_ENTRADA = 64u << 20;    // una entrada descomprimida: 64 MB
const size_t MAX_ARCHIVO = 256u << 20;   // el ZIP completo

class Lector {
public:
    bool abrir(const std::string& ruta, std::string& error);
    bool abrirDatos(std::string datos, std::string& error);   // ZIP ya en memoria

    bool existe(const std::string& nombre) const;
    bool leer(const std::string& nombre, std::string& out) const;
    std::vector<std::string> nombres() const;

private:
    struct Info { std::string nombre; unsigned metodo; size_t comprimido, original, desplazamiento; unsigned crc; };
    std::string datos_;
    std::vector<Info> entradas_;
};

}  // namespace zip

#endif
