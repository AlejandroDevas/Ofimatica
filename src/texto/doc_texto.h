#ifndef DOC_TEXTO_H
#define DOC_TEXTO_H

#include <string>
#include <vector>

// Modelo del documento de texto, sin FLTK.
//
// El texto va en UTF-8 y cada byte tiene un byte de estilo en paralelo (es el
// formato que usa el "style buffer" de Fl_Text_Display, asi la vista no tiene
// que convertir nada). Cada linea es un parrafo; las lineas que empiezan con
// "• " son elementos de lista.
//
// Un byte de estilo es 'A' + indice, con
//   indice = parrafo * 12 + linea * 4 + (negrita | cursiva << 1)
//   linea:  0 nada, 1 subrayado, 2 error de ortografia (solo para dibujar)
namespace estilo {

enum Bits { NEGRITA = 1, CURSIVA = 2, SUBRAYADO = 4 };
enum Parrafo { NORMAL = 0, TITULO1, TITULO2, TITULO3, CANT_PARRAFOS };
const int CANT_ESTILOS = CANT_PARRAFOS * 12;

char codigo(int parrafo, int bits, bool ortografia = false);
int parrafo(char c);
int bits(char c);            // NEGRITA | CURSIVA | SUBRAYADO
bool ortografia(char c);
char conParrafo(char c, int parrafo);
char conBits(char c, int bits);
char conOrtografia(char c, bool error);

extern const char* const VINETA;   // "• "
const int LARGO_VINETA = 4;        // bytes de "• " en UTF-8

}  // namespace estilo

struct DocTexto {
    std::string texto;
    std::string estilos;   // mismo largo que texto

    void ponerTextoPlano(const std::string& t);   // todo con estilo normal

    // Recorrido por parrafos: [inicio, fin) sin el salto de linea.
    struct Parrafo { size_t inicio, fin; int tipo; bool lista; };
    std::vector<Parrafo> parrafos() const;

    // Tramos de un parrafo con los mismos bits de caracter.
    struct Tramo { size_t inicio, fin; int bits; };
    std::vector<Tramo> tramos(size_t inicio, size_t fin) const;

    // Agrega texto al final con un estilo.
    void agregar(const std::string& t, int parrafo, int bits);

    // Forma canonica: todo el parrafo (incluido su salto de linea final) tiene el
    // tipo de parrafo de su primer caracter, y los saltos de linea no llevan bits.
    void normalizar();
};

// Una tabla copiada de una hoja de calculo (texto separado por tabuladores, varias
// filas con la misma cantidad de columnas) convertida en texto con las columnas
// alineadas con tabuladores (cada 8 caracteres, como Fl_Text_Buffer). Si el
// texto no es una tabla, devuelve false y no toca "salida".
bool tablaComoTexto(const std::string& tsv, std::string& salida);

#endif
