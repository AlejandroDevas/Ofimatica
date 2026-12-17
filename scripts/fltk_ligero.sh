#!/bin/sh
# Compila FLTK 1.4 sin pango, cairo ni Wayland (solo X11 + Xft) en terceros/fltk.
# Si existe, el Makefile lo usa en vez del FLTK del sistema: los programas arrancan
# ~90 ms antes y usan ~8 MB menos en la ASUS (ver docs/rendimiento.md). El PDF
# no depende de pango: lo escribe src/comun/pdf.cpp.
#
#   scripts/fltk_ligero.sh          descarga, compila e instala en terceros/fltk
#   make clean && make              recompila los programas con el
#   rm -rf terceros/fltk            vuelve al FLTK del sistema
set -eu
VERSION=1.4.5
SHA256=b5a52489b7ffae196db2076adb4c1b18170db0d047f5e93539a382603461564b
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
DESTINO="$RAIZ/terceros/fltk"
TRABAJO=$(mktemp -d)
trap 'rm -rf "$TRABAJO"' EXIT

ARCHIVO="$TRABAJO/fltk-$VERSION-source.tar.bz2"
curl -sSLf -o "$ARCHIVO" "https://github.com/fltk/fltk/releases/download/release-$VERSION/fltk-$VERSION-source.tar.bz2"
echo "$SHA256  $ARCHIVO" | sha256sum -c --quiet
tar xjf "$ARCHIVO" -C "$TRABAJO"
cd "$TRABAJO/fltk-$VERSION"
./configure --prefix="$DESTINO" --disable-wayland --disable-gl --disable-test --disable-fluid \
    --enable-xft > configure.log   # pango y cairo vienen apagados si no se piden
grep -E "Graphics:" configure.log
# con las banderas de FLTK (-Os, sin -march=native: sirve en el C-60)
make -j"$(nproc)" > make.log
rm -rf "$DESTINO"
make install > install.log
echo "Listo: $DESTINO ($("$DESTINO/bin/fltk-config" --version))"
