#ifndef XML_H
#define XML_H

#include <string>
#include <utility>
#include <vector>

// XML minimo para los formatos de oficina (ODF, OOXML).
//  - Escritor: arma el texto con el escapado correcto.
//  - analizar(): lee un documento a un arbol. Tolerante: ignora la declaracion,
//    comentarios, DOCTYPE e instrucciones; los espacios de nombres quedan como
//    prefijo en el nombre ("text:p").
namespace xml {

std::string escapar(const std::string& s);

struct Nodo {
    std::string nombre;                                       // vacio: nodo de texto
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<Nodo> hijos;
    std::string texto;                                        // solo en nodos de texto

    bool esTexto() const { return nombre.empty(); }
    const std::string* attr(const std::string& n) const;
    std::string attr(const std::string& n, const std::string& defecto) const;
    const Nodo* hijo(const std::string& n) const;             // primer hijo con ese nombre
    std::vector<const Nodo*> hijosLlamados(const std::string& n) const;
    const Nodo* buscar(const std::string& n) const;           // primer descendiente con ese nombre
    std::string textoTodo() const;                            // todo el texto de adentro, concatenado
};

// Devuelve el elemento raiz del documento. maxNodos limita la memoria del arbol
// (cada nodo ocupa ~120 bytes): un documento con mas se rechaza.
const size_t MAX_NODOS = 2000000;
bool analizar(const std::string& doc, Nodo& raiz, std::string& error, size_t maxNodos = MAX_NODOS);

class Escritor {
public:
    explicit Escritor(bool declaracion = true);
    Escritor& abrir(const std::string& nombre);
    Escritor& attr(const std::string& nombre, const std::string& valor);
    Escritor& texto(const std::string& t);
    Escritor& cerrar();
    Escritor& vacio(const std::string& nombre) { return abrir(nombre); }   // se cierra con cerrar()
    const std::string& resultado();

private:
    std::string out_;
    std::vector<std::string> pila_;
    bool etiquetaAbierta_ = false;   // falta el ">" del ultimo elemento abierto
    bool tieneContenido_ = false;
};

}  // namespace xml

#endif
