#ifndef DOCUMENTO_H
#define DOCUMENTO_H

#include <string>

class Documento {
public:
    Documento();
    bool abrir(const std::string& ruta);
    bool guardar(const std::string& ruta);
    const std::string& contenido() const;
    void setContenido(const std::string& texto);
    bool modificado() const;
    void setModificado(bool m);

private:
    std::string contenido_;
    bool modificado_;
};

#endif