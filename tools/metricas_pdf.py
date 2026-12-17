#!/usr/bin/env python3
"""Genera src/comun/metricas_pdf.inc: anchos de las 12 fuentes estandar del PDF
(Helvetica, Times y Courier con sus variantes) para los codigos 32..255 de
WinAnsiEncoding, en milesimas del tamano de letra.

Uso: tools/metricas_pdf.py DIR_AFM WINANSI_PY > src/comun/metricas_pdf.inc
  DIR_AFM: carpeta con los AFM de Adobe (p. ej. matplotlib/mpl-data/fonts/pdfcorefonts)
  WINANSI_PY: reportlab/pdfbase/_fontdata_enc_winansi.py (la lista de nombres de glifos)
"""
import ast, sys, os

dir_afm, winansi_py = sys.argv[1], sys.argv[2]
src = open(winansi_py).read()
winansi = ast.literal_eval(src[src.index('(', src.index('WinAnsiEncoding')):src.rindex(')') + 1])

FUENTES = ["Helvetica", "Helvetica-Bold", "Helvetica-Oblique", "Helvetica-BoldOblique",
           "Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique",
           "Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic"]

print("// Generado por tools/metricas_pdf.py con los AFM de las fuentes estandar de Adobe")
print("// (\"may be used, copied, and distributed for any purpose and without charge\").")
print("// Por fuente: ascendente, descendente y el ancho de los codigos WinAnsi 32..255.")
for f in FUENTES:
    anchos, asc, desc = {}, 0, 0
    for linea in open(os.path.join(dir_afm, f + ".afm"), encoding="latin-1"):
        if linea.startswith("Ascender"): asc = int(linea.split()[1])
        elif linea.startswith("Descender"): desc = int(linea.split()[1])
        elif linea.startswith("C "):
            campos = dict(p.strip().split(" ", 1) for p in linea.split(";") if p.strip())
            anchos[campos["N"]] = int(float(campos["WX"]))
    fila = [anchos.get(winansi[c] or "", anchos.get("bullet", 350)) for c in range(32, 256)]
    print("{%d, %d, {%s}}," % (asc, desc, ",".join(map(str, fila))))
