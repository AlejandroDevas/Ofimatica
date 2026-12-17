#!/bin/sh
# Arma los paquetes portables de Linux para esta arquitectura en dist/:
#   mi-ofimatica-linux-<arq>.tar.gz   cualquier distribucion (con instalar.sh adentro)
#   mi-ofimatica_<version>_<arq>.deb  Debian, Ubuntu, Mint...
# Usa el FLTK ligero (scripts/fltk_ligero.sh) y deja adentro FLTK, libjpeg, libpng,
# zlib y la biblioteca de C++: solo se necesitan X11, Xft y fontconfig, que trae
# cualquier escritorio. Para que sirva en distros viejas hay que armarlo en una
# vieja (la integracion continua usa Debian 11, glibc 2.31).
set -eu
cd "$(dirname "$0")/.."
VERSION=${VERSION:-$(sed -n 's/^VERSION ?= //p' Makefile)}
ARQ=$(uname -m)                                    # x86_64, aarch64
case "$ARQ" in x86_64) DEB_ARQ=amd64;; aarch64) DEB_ARQ=arm64;; *) DEB_ARQ=$ARQ;; esac
[ -x terceros/fltk/bin/fltk-config ] || scripts/fltk_ligero.sh

# Todo estatico menos lo del escritorio (X11, Xft, fontconfig, freetype) y glibc
# (si la distro no trae la .a, como Arch, queda dinamica: para probar sirve igual)
ESTATICAS=""
for l in jpeg png16 z; do
    if [ "$(${CXX:-g++} -print-file-name=lib$l.a)" != "lib$l.a" ]; then ESTATICAS="$ESTATICAS -l:lib$l.a"; else ESTATICAS="$ESTATICAS -l$l"; fi
done
FLTK=$(terceros/fltk/bin/fltk-config --use-images --ldstaticflags | sed 's/ -lpng16\b//g; s/ -lpng\b//g; s/ -ljpeg\b//g; s/ -lz\b//g')
make clean > /dev/null
make -j"$(nproc)" VERSION="$VERSION" LIBS="$FLTK $ESTATICAS -ldl -static-libstdc++ -static-libgcc"
make test > /dev/null
echo "Bibliotecas que usa:"; ldd mi_ofimatica_texto | sed 's/ (0x.*//'

RAIZ=dist/linux/mi-ofimatica
rm -rf dist/linux && mkdir -p "$RAIZ/bin" "$RAIZ/share/applications" "$RAIZ/share/icons/hicolor/scalable/apps" "$RAIZ/share/doc/mi-ofimatica"
cp mi_ofimatica mi_ofimatica_texto mi_ofimatica_calc mi_ofimatica_presenta "$RAIZ/bin/"
cp datos/*.desktop "$RAIZ/share/applications/"
cp datos/iconos/*.svg "$RAIZ/share/icons/hicolor/scalable/apps/"
cp docs/manual.md LICENSE "$RAIZ/share/doc/mi-ofimatica/"
cp instalar.sh "$RAIZ/"
echo "$VERSION" > "$RAIZ/VERSION"
tar czf "dist/mi-ofimatica-linux-$ARQ.tar.gz" -C dist/linux mi-ofimatica

command -v dpkg-deb >/dev/null || { echo "(sin dpkg-deb: no se arma el .deb)"; ls -la dist/*.tar.gz; exit 0; }
# .deb: los mismos archivos bajo /usr
DEB=dist/linux/deb
mkdir -p "$DEB/DEBIAN" "$DEB/usr"
cp -r "$RAIZ/bin" "$RAIZ/share" "$DEB/usr/"
TAM=$(du -sk "$DEB/usr" | cut -f1)
cat > "$DEB/DEBIAN/control" <<FIN
Package: mi-ofimatica
Version: $VERSION
Architecture: $DEB_ARQ
Maintainer: AlejandroDevas <283039716+AlejandroDevas@users.noreply.github.com>
Installed-Size: $TAM
Depends: libc6 (>= 2.31), libx11-6, libxft2, libfontconfig1, libfreetype6, libxinerama1, libxcursor1, libxfixes3, libxrender1
Recommends: hunspell-es | myspell-es
Section: editors
Priority: optional
Homepage: https://github.com/AlejandroDevas/Ofimatica
Description: Suite de oficina ligera para computadoras viejas
 Procesador de texto, hoja de calculo y presentaciones que arrancan en menos
 de un segundo y usan unos 13 MB de memoria. Abre y guarda ODT, ODS y ODP;
 abre DOCX, XLSX y PPTX; exporta a PDF.
FIN
printf '#!/bin/sh\nset -e\ncommand -v update-desktop-database >/dev/null && update-desktop-database -q /usr/share/applications || true\ncommand -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q /usr/share/icons/hicolor || true\n' > "$DEB/DEBIAN/postinst"
cp "$DEB/DEBIAN/postinst" "$DEB/DEBIAN/postrm"
chmod 755 "$DEB/DEBIAN/postinst" "$DEB/DEBIAN/postrm"
dpkg-deb --root-owner-group --build "$DEB" "dist/mi-ofimatica_${VERSION}_$DEB_ARQ.deb" > /dev/null
ls -la dist/*.tar.gz dist/*.deb
