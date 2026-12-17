#ifndef FORMATOS_TEXTO_H
#define FORMATOS_TEXTO_H

#include <string>
#include "doc_texto.h"

// Lectura y escritura del documento de texto en distintos formatos (sin FLTK).
namespace formatos {

bool guardarOdt(const DocTexto& doc, const std::string& ruta, std::string& error);
bool abrirOdt(const std::string& ruta, DocTexto& doc, std::string& error);

std::string aMarkdown(const DocTexto& doc);
DocTexto deMarkdown(const std::string& md);

// Word (.docx): solo lectura (Fase 5).
bool abrirDocx(const std::string& ruta, DocTexto& doc, std::string& error);

}  // namespace formatos

#endif
