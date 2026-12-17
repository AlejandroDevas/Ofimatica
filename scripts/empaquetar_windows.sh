#!/bin/sh
# Arma los paquetes de Windows en dist/ (correr en MSYS2, UCRT64 o CLANGARM64):
#   mi-ofimatica-windows-<arq>.zip            portable: se descomprime y se usa
#   mi-ofimatica-<version>-windows-<arq>.exe  instalador (si esta Inno Setup)
# Los .exe ya traen FLTK, libjpeg y zlib. Se agregan Hunspell (con sus DLL) y los
# diccionarios de español de LibreOffice para el corrector.
set -eu
cd "$(dirname "$0")/.."
VERSION=${VERSION:-$(sed -n 's/^VERSION ?= //p' Makefile)}
case "${MSYSTEM:-}" in CLANGARM64) ARQ=arm64;; *) ARQ=x64;; esac
make -j"$(nproc)" VERSION="$VERSION"

DIR="dist/windows/Mi Ofimatica"
rm -rf dist/windows && mkdir -p "$DIR/diccionarios"
cp mi_ofimatica.exe mi_ofimatica_texto.exe mi_ofimatica_calc.exe mi_ofimatica_presenta.exe "$DIR/"
cp LICENSE "$DIR/LICENSE.txt"
cp docs/manual.md "$DIR/Manual.md"

# Hunspell y las DLL de las que depende (las del sistema de Windows no)
HUN=$(command -v libhunspell-1.7-0.dll || true)
if [ -n "$HUN" ]; then
    cp "$HUN" "$DIR/"
    ldd "$HUN" | awk '{print $3}' | grep -i "^/\(ucrt64\|clangarm64\|mingw64\|clang64\)/" | while read -r d; do cp "$d" "$DIR/"; done
fi
BASE=https://raw.githubusercontent.com/LibreOffice/dictionaries/master/es
for f in es_MX.aff es_MX.dic es_ES.aff es_ES.dic LICENSE.md README_hunspell_es.txt; do
    curl -fsSL -o "$DIR/diccionarios/$f" "$BASE/$f"
done
ls -la "$DIR" "$DIR/diccionarios"

mkdir -p dist
rm -f "dist/mi-ofimatica-windows-$ARQ.zip"
(cd dist/windows && zip -qr "../mi-ofimatica-windows-$ARQ.zip" "Mi Ofimatica")

ISCC=$(command -v iscc || command -v ISCC || ls "/c/Program Files (x86)/Inno Setup 6/ISCC.exe" 2>/dev/null || true)
if [ -n "$ISCC" ]; then
    "$ISCC" -Q "-DVersion=$VERSION" "-DArq=$ARQ" "-DOrigen=$(cygpath -w "$PWD/$DIR")" \
        "-DSalida=$(cygpath -w "$PWD/dist")" "$(cygpath -w "$PWD/datos/windows/instalador.iss")"
else
    echo "(sin Inno Setup: no se arma el instalador)"
fi
ls -la dist/*.zip dist/*.exe 2>/dev/null || true
