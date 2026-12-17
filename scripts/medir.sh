#!/usr/bin/env bash
# Mide arranque y memoria de cada programa en la laptop de pruebas.
# La sesion grafica de SDDM guarda su autorizacion en /tmp/xauth_*.
# Cada programa, con MI_OFIMATICA_MEDIR=1, abre su ventana en la pantalla :0,
# reporta cuanto tardo y su memoria maxima, y se cierra solo.
#   scripts/medir.sh [archivo]   el archivo opcional se abre en cada programa
set -euo pipefail
EQUIPO=${EQUIPO:-asus-c60}
DESTINO=${DESTINO:-Proyectos/Ofimatica}

ssh "$EQUIPO" "cd '$DESTINO' && for b in mi_ofimatica*; do
    [ -x \"\$b\" ] || continue
    r=\$(DISPLAY=:0 XAUTHORITY=\$(ls -t /tmp/xauth_* 2>/dev/null | head -1) MI_OFIMATICA_MEDIR=1 timeout 20 ./\$b $* 2>/dev/null || true)
    printf '%-26s %s\n' \"\$b\" \"\$r\"
done"
