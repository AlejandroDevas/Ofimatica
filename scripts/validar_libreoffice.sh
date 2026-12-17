#!/usr/bin/env bash
# Valida los archivos de Mi Ofimática contra LibreOffice (lo corre la integración continua):
#  1. genera muestra.odt/.ods/.odp con nuestro código;
#  2. LibreOffice los abre y los vuelve a guardar en ODF, y los convierte a DOCX/XLSX/PPTX y a PDF;
#  3. nuestro código lee lo que guardó LibreOffice y revisa que el contenido siga igual.
# Si LibreOffice no puede abrir un archivo, la conversión falla y el paso 3 lo detecta.
set -euo pipefail
cd "$(dirname "$0")/.."
SOFFICE=${SOFFICE:-$(command -v soffice || command -v libreoffice)}
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
make -s tools/muestras
./tools/muestras generar "$dir"
mkdir -p "$dir/odf" "$dir/ooxml" "$dir/pdf"
lo() { "$SOFFICE" --headless --norestore -env:UserInstallation=file://"$dir/perfil" --convert-to "$1" --outdir "$2" "$3" >/dev/null 2>&1; }
lo odt "$dir/odf" "$dir/muestra.odt"
lo ods "$dir/odf" "$dir/muestra.ods"
lo odp "$dir/odf" "$dir/muestra.odp"
lo docx "$dir/ooxml" "$dir/muestra.odt"
lo xlsx "$dir/ooxml" "$dir/muestra.ods"
lo pptx "$dir/ooxml" "$dir/muestra.odp"
for f in odt ods odp; do lo pdf "$dir/pdf" "$dir/muestra.$f"; mv "$dir/pdf/muestra.pdf" "$dir/pdf/$f.pdf"; done
ls -la "$dir/odf" "$dir/ooxml" "$dir/pdf"
./tools/muestras comprobar "$dir"
