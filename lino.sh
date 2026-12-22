#!/bin/sh
# Lino: capa de inicio LVGL propia.
# Toma la pantalla una vez, pausa la interfaz de Amazon y la devuelve SIEMPRE
# al salir (trap de EXIT). Lino puede pedir abrir BSH-LVGL y volver a Lino al
# cerrarlo: el bucle conserva la pausa de la interfaz de stock entre apps.

DIR="/mnt/us/lino"
# BSH-LVGL es una app externa opcional: sigue viviendo en su carpeta.
BSH_DIR="/mnt/us/lvglprueba"
mkdir -p "${DIR}/data" "${DIR}/config" "${DIR}/apps" "${DIR}/logs"
LOG="${DIR}/logs/lino.log"
cd "${DIR}" || exit 1

trap "" TERM

restaurar() {
    killall -CONT cvm 2>/dev/null
    killall -CONT JunoStatusBarDriver 2>/dev/null
    killall -CONT awesome 2>/dev/null
    lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null
    lipc-set-prop com.lab126.pillow disableEnablePillow enable 2>/dev/null
    lipc-set-prop com.lab126.pillow interrogatePillow '{"pillowId": "default_status_bar", "function": "nativeBridge.showMe();"}' 2>/dev/null
    lipc-set-prop com.lab126.appmgrd start app://com.lab126.booklet.home 2>/dev/null
}
trap 'restaurar' 0

pausar_interfaz() {
    lipc-set-prop com.lab126.pillow disableEnablePillow disable 2>/dev/null
    lipc-set-prop com.lab126.pillow interrogatePillow '{"pillowId": "default_status_bar", "function": "nativeBridge.hideMe();"}' 2>/dev/null
    lipc-set-prop com.lab126.blanket unload splash 2>/dev/null
    lipc-set-prop com.lab126.blanket unload screensaver 2>/dev/null
    lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null
    if pidof awesome >/dev/null 2>&1; then
        killall -STOP awesome 2>/dev/null
        if pidof JunoStatusBarDriver >/dev/null 2>&1; then
            killall -STOP JunoStatusBarDriver 2>/dev/null
        fi
    fi
}
pausar_interfaz
usleep 400000 2>/dev/null || sleep 1

# Hora local (musl no lee /etc/localtime)
TZ=$(date +%z | awk '{s=substr($0,1,1); printf "LOC%s%d:%s", (s=="-"?"+":"-"), substr($0,2,2)+0, substr($0,4,2)}')
export TZ

while :; do
    # La app que acaba de salir (BSH, Folio/KOReader, …) pudo reanudar awesome,
    # Juno o pillow en su limpieza: se vuelve a pausar la interfaz de Amazon.
    pausar_interfaz
    echo "--- $(date) ---" >>"${LOG}"
    "${DIR}/lino" >>"${LOG}" 2>&1
    rc=$?
    echo "lino salida: ${rc}" >>"${LOG}"
    [ "${rc}" -eq 42 ] || break
    app="$(cat /tmp/lino_lanzar 2>/dev/null | tr -d ' \r\n')"
    echo "app solicitada: ${app}" >>"${LOG}"
    case "${app}" in
        bshlvgl)
            # BSH-LVGL carga sus fuentes desde su propio directorio: lanzarlo
            # desde ahí sin cambiar el cwd del supervisor (que debe seguir
            # siendo /mnt/us/lino para relanzar Lino con sus Inter).
            ( cd "${BSH_DIR}" && ./bshlvgl >>"${BSH_DIR}/bshlvgl.log" 2>&1 )
            echo "app salida: $?" >>"${LOG}"
            ;;
        folio)
            # Folio Text Editor es un plugin de KOReader. Su lanzador se ocupa
            # de sus propias pausas y fuentes; al terminar, el bucle vuelve a
            # pausar Amazon y relanza Lino.
            ( cd /mnt/us/folio-text-editor && ./start.sh --kual --asap >>"${DIR}/logs/folio.log" 2>&1 )
            echo "app salida: $?" >>"${LOG}"
            ;;
        *)
            echo "app desconocida; se vuelve a Lino" >>"${LOG}"
            ;;
    esac
    usleep 200000 2>/dev/null || sleep 1
done
exit 0
