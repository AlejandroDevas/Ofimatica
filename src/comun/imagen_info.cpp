#include "imagen_info.h"

namespace imagen_info {

namespace {

unsigned b(const std::string& s, size_t i) { return static_cast<unsigned char>(s[i]); }
unsigned be16(const std::string& s, size_t i) { return b(s, i) << 8 | b(s, i + 1); }
unsigned le16(const std::string& s, size_t i) { return b(s, i) | b(s, i + 1) << 8; }
unsigned long be32(const std::string& s, size_t i) { return static_cast<unsigned long>(be16(s, i)) << 16 | be16(s, i + 2); }
long le32(const std::string& s, size_t i) {
    return static_cast<long>(static_cast<int>(le16(s, i) | static_cast<unsigned>(le16(s, i + 2)) << 16));
}

}  // namespace

bool dimensiones(const std::string& s, int& w, int& h) {
    w = h = 0;
    if (s.size() >= 24 && s.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0 && s.compare(12, 4, "IHDR") == 0) {
        unsigned long pw = be32(s, 16), ph = be32(s, 20);
        if (pw == 0 || ph == 0 || pw > 0x7fffffff || ph > 0x7fffffff) return false;
        w = static_cast<int>(pw); h = static_cast<int>(ph);
        return true;
    }
    if (s.size() >= 10 && (s.compare(0, 6, "GIF87a") == 0 || s.compare(0, 6, "GIF89a") == 0)) {
        w = static_cast<int>(le16(s, 6)); h = static_cast<int>(le16(s, 8));
        return w > 0 && h > 0;
    }
    if (s.size() >= 26 && s.compare(0, 2, "BM") == 0) {
        long bw = le32(s, 18), bh = le32(s, 22);
        if (bh < 0) bh = -bh;   // BMP de arriba hacia abajo
        if (bw <= 0 || bh <= 0 || bw > 0x7fffffff || bh > 0x7fffffff) return false;
        w = static_cast<int>(bw); h = static_cast<int>(bh);
        return true;
    }
    if (s.size() >= 4 && b(s, 0) == 0xFF && b(s, 1) == 0xD8) {
        // recorrer los segmentos hasta un SOFn (C0..CF salvo C4, C8, CC)
        size_t p = 2;
        while (p + 9 < s.size()) {
            if (b(s, p) != 0xFF) return false;
            unsigned m = b(s, p + 1);
            if (m == 0xFF) { p++; continue; }   // relleno
            if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { p += 2; continue; }
            if (m == 0xD9 || m == 0xDA) return false;   // fin o datos sin haber visto el tamaño
            unsigned largo = be16(s, p + 2);
            if (largo < 2) return false;
            if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
                h = static_cast<int>(be16(s, p + 5));
                w = static_cast<int>(be16(s, p + 7));
                return w > 0 && h > 0;
            }
            p += 2 + largo;
        }
        return false;
    }
    return false;
}

bool aceptable(const std::string& bytes, std::string& error) {
    int w, h;
    if (!dimensiones(bytes, w, h)) { error = "No se reconoce la imagen o está dañada."; return false; }
    if (static_cast<long long>(w) * h > MAX_PIXELES) {
        error = "La imagen es demasiado grande (" + std::to_string(w) + " × " + std::to_string(h) +
                " píxeles); el máximo es de 24 megapíxeles.";
        return false;
    }
    return true;
}

}  // namespace imagen_info
