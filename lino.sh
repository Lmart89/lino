#!/bin/sh
# Lino: capa de inicio LVGL propia.
# Toma la pantalla una vez, pausa la interfaz de Amazon y la devuelve SIEMPRE
# al salir (trap de EXIT). Lino puede pedir abrir un lanzador .sh de
# /mnt/us/documents; el supervisor lo ejecuta, vigila que la app termine y
# vuelve a Lino sin dejar que Amazon se quede como interfaz.

DIR="/mnt/us/lino"
BSH_DIR="/mnt/us/lvglprueba"
mkdir -p "${DIR}/data" "${DIR}/config" "${DIR}/apps" "${DIR}/logs" \
    "${DIR}/data/apps" "${DIR}/config/apps" "${DIR}/logs/apps" \
    "${DIR}/cache/lanzadores" "${DIR}/cache/apps" "${DIR}/cache/fondos" "${DIR}/fondos/reposo"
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
# Guarda la pantalla de serie ANTES de ocultar su barra de estado y parar awesome.
# kp_crear() la usará como copia para devolverla al salir. Si se copia después de
# pausar, la barra queda a medias y aparecen restos de Lino en la zona superior.
cat /dev/fb0 > /tmp/lino_fb_entrada.raw 2>/dev/null
export LINO_FB_ENTRADA=/tmp/lino_fb_entrada.raw
pausar_interfaz
usleep 400000 2>/dev/null || sleep 1

escanear_lanzadores() {
    if [ -f "${DIR}/lino_lanzadores.py" ] && command -v python3 >/dev/null 2>&1; then
        python3 "${DIR}/lino_lanzadores.py" >>"${LOG}" 2>&1 || \
            echo "escaneo de lanzadores fallido" >>"${LOG}"
    fi
    if [ -f "${DIR}/lino_fondos.py" ] && command -v python3 >/dev/null 2>&1; then
        python3 "${DIR}/lino_fondos.py" >>"${LOG}" 2>&1 || \
            echo "escaneo de fondos fallido" >>"${LOG}"
    fi
    if [ -f "${DIR}/lino_apps.py" ] && command -v python3 >/dev/null 2>&1; then
        python3 "${DIR}/lino_apps.py" >>"${LOG}" 2>&1 || \
            echo "escaneo de add-ons fallido" >>"${LOG}"
    fi
}

listar_pids() {
    for d in /proc/[0-9]*; do
        [ -d "$d" ] && echo "${d#/proc/}"
    done
}

estado_awesome() {
    p_awesome="$(pidof awesome | awk '{print $1}')"
    [ -n "${p_awesome}" ] || { echo "none"; return; }
    awk '{print $3}' "/proc/${p_awesome}/stat" 2>/dev/null || echo "?"
}

reactivar_para_app() {
    # Algunas apps (GambatteK2 es GTK/X11) necesitan que la interfaz normal
    # de Amazon esté activa para que su ventana se mapee en Xorg. Lino ya
    # salió; el lanzador propio corre con la UI normal y al volver se re-pausa.
    killall -CONT cvm 2>/dev/null
    killall -CONT awesome 2>/dev/null
    killall -CONT JunoStatusBarDriver 2>/dev/null
    lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null
    lipc-set-prop com.lab126.pillow disableEnablePillow enable 2>/dev/null
    lipc-set-prop com.lab126.pillow interrogatePillow '{"pillowId": "default_status_bar", "function": "nativeBridge.showMe();"}' 2>/dev/null
    usleep 250000 2>/dev/null || sleep 1
}

# Cuarentena de add-ons: tres salidas con error consecutivas bloquean el
# lanzamiento durante 300 s. Una salida normal limpia el contador. El archivo
# de cuarentena es data/apps/<id>/cuarentena (epoch hasta el que bloquea).
addon_en_cuarentena() {
    _id="$1"
    [ -n "${_id}" ] || return 1
    _base="${DIR}/data/apps/${_id}"
    _cu="${_base}/cuarentena"
    if [ -f "${_cu}" ]; then
        _hasta=$(cat "${_cu}" 2>/dev/null)
        _ahora=$(date +%s)
        case "${_hasta}" in
            ''|*[!0-9]*) rm -f "${_cu}" ;;
            *) if [ "${_ahora}" -lt "${_hasta}" ]; then return 0; fi
               rm -f "${_cu}" ;;
        esac
    fi
    return 1
}

registrar_resultado_addon() {
    _rc="$1"
    _id="$2"
    [ -n "${_id}" ] || return 0
    _base="${DIR}/data/apps/${_id}"
    mkdir -p "${_base}" 2>/dev/null
    if [ "${_rc}" -eq 0 ]; then
        rm -f "${_base}/fallos" "${_base}/cuarentena"
        return 0
    fi
    _n=0
    [ -f "${_base}/fallos" ] && _n=$(cat "${_base}/fallos" 2>/dev/null)
    case "${_n}" in ''|*[!0-9]*) _n=0 ;; esac
    _n=$((_n + 1))
    echo "${_n}" >"${_base}/fallos"
    if [ "${_n}" -ge 3 ]; then
        echo $(( $(date +%s) + 300 )) >"${_base}/cuarentena"
        echo "addon en cuarentena 300s: ${_id} (fallos=${_n}, rc=${_rc})" >>"${LOG}"
    fi
}

# Ejecuta nuestro lanzador generado (runtime propio de Lino) y espera a que la
# app cierre. El generador solo extrajo comando/argumentos del .sh original.
# Si el lanzador vuelve antes que su app (por ejemplo, porque la arrancó con
# appmgrd y se desprendió), el watchdog espera a los procesos nuevos que
# aparecieron durante el lanzamiento. Solo después se reanuda la pausa de Lino.
ejecutar_lanzador() {
    ruta_lanzador="$1"
    log_apps="${2:-${DIR}/logs/lanzadores.log}"
    reanimar_amazon="${3:-1}"
    accion_app="${4:-}"
    pids_antes="/tmp/lino_pids_antes.$$"
    # Add-ons nativos: la interfaz de Amazon sigue pausada; la app dibuja en
    # el framebuffer como Lino. Apps externas (GTK/X11) sí la necesitan activa.
    if [ "${reanimar_amazon}" = "1" ]; then reactivar_para_app; fi
    listar_pids >"${pids_antes}"
    ( cd "${DIR}" && LINO_APP_ACTION="${accion_app}" "$ruta_lanzador" >>"${log_apps}" 2>&1 ) &
    pid_lanzador=$!
    wait "${pid_lanzador}"
    log_local=$?
    echo "app salida: ${log_local}" >>"${LOG}"

    if [ "${reanimar_amazon}" != "1" ]; then
        # Add-on Lino: el lanzador generado hace exec del binario, así que wait
        # ya ha esperado a la app. No se aplica el watchdog de procesos nuevos
        # (que aquí confundiría kworkers o sesiones SSH con la app).
        registrar_resultado_addon "${log_local}" "${addon_id}"
        rm -f "${pids_antes}"
        return
    fi

    # Los lanzadores de KOReader/Folio/BSH reanudan awesome en su limpieza.
    # Si la interfaz de Amazon ya volvió, no hay que esperar procesos nuevos:
    # el bucle la vuelve a pausar y relanza Lino de inmediato.
    if [ "$(estado_awesome)" != "T" ]; then
        echo "watchdog: interfaz de Amazon reanudada; Lino la vuelve a pausar" >>"${LOG}"
        rm -f "${pids_antes}"
        return
    fi

    # Si el lanzador se desprendió de su app (algunos scripts arrancan la app
    # en segundo plano y retornan), esperar mientras la app siga viva. La señal
    # de cierre es que awesome vuelva a estar reanudado o que desaparezcan los
    # procesos nuevos que aparecieron durante el lanzamiento.
    intentos=0
    while :; do
        if [ "$(estado_awesome)" != "T" ]; then
            echo "watchdog: interfaz de Amazon reanudada; Lino la vuelve a pausar" >>"${LOG}"
            break
        fi
        nuevos=""
        for d in /proc/[0-9]*; do
            [ -d "$d" ] || continue
            p="${d#/proc/}"
            [ "${p}" = "$$" ] && continue
            [ "${p}" = "${pid_lanzador}" ] && continue
            grep -qx "${p}" "${pids_antes}" 2>/dev/null && continue
            com="$(cat "${d}/comm" 2>/dev/null)"
            [ -n "${com}" ] || continue
            case "${com}" in
                sh|ash|sleep|grep|awk|sed|cat|python3|ps|usleep|killall|lipc-set-prop|lipc-get-prop|rm|cp|mv|chmod|touch|date|cut|tr|head|tail|sort|tee|xargs|dirname|basename|lino)
                    continue
                    ;;
            esac
            nuevos="${nuevos} ${p}:${com}"
        done
        [ -z "${nuevos}" ] && break
        if [ $((intentos % 10)) -eq 0 ]; then
            echo "watchdog app activa (${intentos}s):${nuevos}" >>"${LOG}"
        fi
        sleep 1
        intentos=$((intentos + 1))
    done
    rm -f "${pids_antes}"
}

# Hora local (musl no lee /etc/localtime)
TZ=$(date +%z | awk '{s=substr($0,1,1); printf "LOC%s%d:%s", (s=="-"?"+":"-"), substr($0,2,2)+0, substr($0,4,2)}')
export TZ
# Las apps GTK del Kindle (p. ej. GambatteK2) necesitan el display de Xorg.
export DISPLAY="${DISPLAY:-:0.0}"

while :; do
    # La app que acaba de salir (BSH, Folio/KOReader, …) pudo reanudar awesome,
    # Juno o pillow en su limpieza: se vuelve a pausar la interfaz de Amazon.
    pausar_interfaz
    escanear_lanzadores
    echo "--- $(date) ---" >>"${LOG}"
    "${DIR}/lino" >>"${LOG}" 2>&1
    rc=$?
    echo "lino salida: ${rc}" >>"${LOG}"
    [ "${rc}" -eq 42 ] || [ "${rc}" -eq 43 ] || break
    # 43: Lino se reinicia tras instalarse una actualización; la pantalla sigue
    # siendo de Lino (no se devuelve a Amazon).
    if [ "${rc}" -eq 43 ]; then
        echo "reinicio pedido (actualizacion)" >>"${LOG}"
        usleep 200000 2>/dev/null || sleep 1
        continue
    fi
    app=""
    accion=""
    { IFS= read -r app; IFS= read -r accion; } </tmp/lino_lanzar 2>/dev/null || true
    echo "app solicitada: ${app}" >>"${LOG}"
    [ -n "${accion}" ] && echo "accion solicitada: ${accion}" >>"${LOG}"
    # Las acciones rápidas son claves cortas validadas por el escáner; aun así
    # no dejamos pasar nada que no sea [a-z0-9-] ni más de 24 caracteres.
    case "${accion}" in
        ""|*[!a-z0-9-]*) accion="" ;;
        *) accion=$(printf '%.24s' "${accion}") ;;
    esac
    ruta=""
    es_addon=0
    addon_id=""
    case "${app}" in
        launcher:*) ruta="${app#launcher:}" ;;
        app:*)
            addon_id="${app#app:}"
            case "${addon_id}" in
                ""|*[!a-z0-9-]*) addon_id="" ;;
                *) ruta="${DIR}/cache/apps/lanzar_${addon_id}.sh"; es_addon=1 ;;
            esac
            ;;
        *)
            ;;
    esac
    case "${ruta}" in
        /mnt/us/lino/cache/lanzadores/lanzar_*.sh|/mnt/us/lino/cache/apps/lanzar_*.sh) ;;
        *) ruta="" ;;
    esac
    if [ "${es_addon}" = "1" ] && [ -n "${ruta}" ] && addon_en_cuarentena "${addon_id}"; then
        echo "addon en cuarentena, no se lanza: ${addon_id}" >>"${LOG}"
    elif [ -n "${ruta}" ] && [ -f "${ruta}" ]; then
        if [ "${es_addon}" = "1" ]; then
            echo "addon solicitado: ${addon_id}" >>"${LOG}"
            ejecutar_lanzador "${ruta}" "${DIR}/logs/apps/${addon_id}.log" 0 "${accion}"
        else
            ejecutar_lanzador "${ruta}"
        fi
    elif [ "${app}" = "bshlvgl" ]; then
        # Accesos heredados del dock/widget: ruta directa ya probada.
        ( cd "${BSH_DIR}" && ./bshlvgl >>"${BSH_DIR}/bshlvgl.log" 2>&1 )
        echo "app salida: $?" >>"${LOG}"
    elif [ "${app}" = "folio" ]; then
        # Acceso heredado del dock/widget: ruta directa ya probada.
        ( cd /mnt/us/folio-text-editor && ./start.sh --kual --asap >>"${DIR}/logs/folio.log" 2>&1 )
        echo "app salida: $?" >>"${LOG}"
    else
        echo "app desconocida o lanzador inexistente: ${app}" >>"${LOG}"
    fi
    usleep 200000 2>/dev/null || sleep 1
done
exit 0
