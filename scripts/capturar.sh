#!/usr/bin/env bash
# Abre un programa en la laptop de pruebas, guarda una captura de su ventana y la trae.
#   scripts/capturar.sh texto|calc|presenta|lanzador [archivo-en-la-laptop] [salida.png]
# Las capturas quedan en capturas/ (ignorada por git).
# TECLAS="hola{Return}{ctrl+b}" simula al usuario antes de capturar (ver medicion.h).
# Las capturas de dialogos abiertos se traen como <salida>.dialogoN.png.
# AISLADO=1 usa una configuracion vacia y aparte (no toca Recientes ni el zoom del usuario).
set -euo pipefail
cd "$(dirname "$0")/.."
EQUIPO=${EQUIPO:-asus-c60}
DESTINO=${DESTINO:-Proyectos/Ofimatica}
prog=$1; arch=${2:-}; salida=${3:-capturas/$prog.png}
bin=mi_ofimatica_$prog; [ "$prog" = lanzador ] && bin=mi_ofimatica
mkdir -p "$(dirname "$salida")"
aparte=""; [ "${AISLADO:-0}" = 1 ] && aparte="rm -rf /tmp/mo_cfg_capt /tmp/mo_datos_capt && export XDG_CONFIG_HOME=/tmp/mo_cfg_capt XDG_DATA_HOME=/tmp/mo_datos_capt &&"
ssh "$EQUIPO" "cd '$DESTINO' && rm -f /tmp/captura.png* && $aparte MI_OFIMATICA_TECLAS='${TECLAS:-}' DISPLAY=:0 XAUTHORITY=\$(ls -t /tmp/xauth_* 2>/dev/null | head -1) \
    MI_OFIMATICA_CAPTURA=/tmp/captura.png MI_OFIMATICA_ESPERA=${ESPERA:-2} timeout 30 ./$bin $arch >/dev/null 2>&1 || true; \
    rm -rf /tmp/mo_cfg_capt /tmp/mo_datos_capt"
scp -q "$EQUIPO:/tmp/captura.png" "$salida"
for d in $(ssh "$EQUIPO" "ls /tmp/captura.png.dialogo*.png 2>/dev/null" || true); do scp -q "$EQUIPO:$d" "${salida%.png}.$(basename "$d" | sed 's/captura.png.//')"; done
echo "$salida"
