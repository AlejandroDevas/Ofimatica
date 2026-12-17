#include "jpeg.h"
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <jpeglib.h>

namespace jpeg {

namespace {

// libjpeg termina el programa ante un error si no se le da otra salida.
struct Error {
    jpeg_error_mgr base;
    std::jmp_buf salto;
};

void alFallar(j_common_ptr c) { std::longjmp(reinterpret_cast<Error*>(c->err)->salto, 1); }
void sinMensajes(j_common_ptr) {}

}  // namespace

bool codificar(const unsigned char* px, int w, int h, int canales, int salto, int calidad, std::string& out) {
    if (!px || w <= 0 || h <= 0 || (canales != 1 && canales != 3 && canales != 4)) return false;
    if (salto <= 0) salto = w * canales;
    jpeg_compress_struct c;
    Error err;
    c.err = jpeg_std_error(&err.base);
    err.base.error_exit = alFallar;
    err.base.output_message = sinMensajes;
    unsigned char* mem = nullptr;
    unsigned long largo = 0;
    std::vector<unsigned char> linea(static_cast<size_t>(w) * 3);
    if (setjmp(err.salto)) {   // volvemos aca si libjpeg falla
        jpeg_destroy_compress(&c);
        std::free(mem);
        return false;
    }
    jpeg_create_compress(&c);
    jpeg_mem_dest(&c, &mem, &largo);
    c.image_width = static_cast<JDIMENSION>(w);
    c.image_height = static_cast<JDIMENSION>(h);
    c.input_components = canales == 1 ? 1 : 3;
    c.in_color_space = canales == 1 ? JCS_GRAYSCALE : JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, calidad < 1 ? 1 : calidad > 100 ? 100 : calidad, TRUE);
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < c.image_height) {
        const unsigned char* fila = px + static_cast<size_t>(c.next_scanline) * salto;
        JSAMPROW p;
        if (canales == 4) {   // RGBA -> RGB
            for (int x = 0; x < w; x++) for (int k = 0; k < 3; k++) linea[x * 3 + k] = fila[x * 4 + k];
            p = linea.data();
        } else p = const_cast<JSAMPROW>(fila);
        jpeg_write_scanlines(&c, &p, 1);
    }
    jpeg_finish_compress(&c);
    out.assign(reinterpret_cast<char*>(mem), largo);
    jpeg_destroy_compress(&c);
    std::free(mem);
    return true;
}

}  // namespace jpeg
