#!/bin/sh
# Exporta las muestras a PDF con los tres programas (sin pantalla) y comprueba con
# pdftotext (poppler) que el texto se puede leer, con tildes y eñes.
set -eu
cd "$(dirname "$0")/.."
dir=${SALIDA:-$(mktemp -d)}
mkdir -p "$dir"
make -s tools/muestras mi_ofimatica_texto mi_ofimatica_calc mi_ofimatica_presenta
./tools/muestras generar "$dir" > /dev/null
fallos=0
revisar() {   # programa entrada texto-esperado...
    prog=$1; ent=$2; shift 2
    env -u DISPLAY -u WAYLAND_DISPLAY "./mi_ofimatica_$prog" --pdf "$dir/$ent" "$dir/$ent.pdf"
    txt=$(pdftotext -enc UTF-8 "$dir/$ent.pdf" -)
    for t in "$@"; do
        if printf '%s' "$txt" | grep -qF "$t"; then echo "ok    $ent.pdf: $t"
        else echo "FALLO $ent.pdf: falta «$t»"; fallos=$((fallos + 1)); fi
    done
}
revisar texto muestra.odt "Informe mensual" "eñes y acentos: árbol." "• primer punto"
revisar calc muestra.ods "Producto" "32.5" "Resumen del mes" "PA"
revisar presenta muestra.odp "Título de la charla" "Subtítulo" "dos" "tres"
pdfinfo "$dir/muestra.odp.pdf" | grep -q "Pages: *2" || { echo "FALLO muestra.odp.pdf: no tiene 2 páginas"; fallos=$((fallos + 1)); }
[ "$fallos" -eq 0 ] && echo "PDF: todo bien" || { echo "PDF: $fallos fallos"; exit 1; }
