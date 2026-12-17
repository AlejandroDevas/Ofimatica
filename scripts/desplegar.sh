#!/usr/bin/env bash
# Compila en esta maquina y copia los programas a la laptop de pruebas.
#   scripts/desplegar.sh              solo copia
#   scripts/desplegar.sh calc         copia y abre mi_ofimatica_calc en su pantalla
# Variables: EQUIPO (por defecto asus-c60), DESTINO (por defecto ~/Proyectos/Ofimatica)
set -euo pipefail
cd "$(dirname "$0")/.."
EQUIPO=${EQUIPO:-asus-c60}
DESTINO=${DESTINO:-Proyectos/Ofimatica}

make -j"$(nproc)"
ssh "$EQUIPO" "mkdir -p '$DESTINO'"
rsync -az mi_ofimatica* "$EQUIPO:$DESTINO/"
[ -d tests/datos ] && rsync -az tests/datos "$EQUIPO:$DESTINO/"
echo "Copiado a $EQUIPO:$DESTINO"

if [ $# -gt 0 ]; then
    ssh "$EQUIPO" "cd '$DESTINO' && DISPLAY=:0 XAUTHORITY=\$(ls -t /tmp/xauth_* 2>/dev/null | head -1) nohup ./mi_ofimatica_$1 >/dev/null 2>&1 &"
    echo "Abierto mi_ofimatica_$1 en la pantalla de $EQUIPO"
fi
