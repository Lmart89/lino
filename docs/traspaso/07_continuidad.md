# 07 — Continuidad: cómo extender Lino y qué queda pendiente

Guía práctica para retomar el producto. Cada tarea indica los archivos que se tocan, los
puntos de integración y cómo comprobar el resultado.

## 1. Receta: añadir un componente a la interfaz

1. Dibuja el componente en `lino.c` con las ayudas `caja`, `caja_clic`, `texto`,
   `texto_en`, `imagen`, `pulsable` y los tamaños `U(...)`.
2. Usa los colores de la paleta (`TINTA`, `BLANCO`, `GRIS`, `GRIS_2`, `LINEA`, `NUBE`,
   `PULSO`) y una fuente `f_*` existente; si necesitas un tamaño nuevo, añádelo en
   `cargar_fuentes()` (variable estática + `letra(&ttf_bold, U(px))`).
3. Si es una pantalla completa, crea una función pública `lino_abrir_xxx()` que:
   - cierre cajón/panel si aplica;
   - llame a `pagina_crear("Título", tipo)` con un `tipo` nuevo (y añade el caso en
     `pagina_cerrar_cb()` si Atrás debe volver a Ajustes en vez de cerrar);
   - construya el contenido y termine con `kp_limpiar()`.
4. Declara en `lino.h` la función pública si debe usarse desde fuera (pruebas/arnés).
5. Si el componente guarda estado en objetos LVGL que se destruyen, anula los punteros
   estáticos en la creación/cierre de la página (patrón `aj_*`, `red_*`, `act_olvidar()`).
6. Añade el icono si hace falta (ver receta de iconos).
7. Compila con `python armar.py` y prueba con el arnés/`LINO_DEMO=1`; después en PW3.

## 2. Receta: añadir un icono SVG

1. Coloca el SVG en `iconos/ui/` (genérico) o `iconos/lino/` (propio).
2. Comprueba que usa etiquetas soportadas por `lino_svg.py`: `path` (M/L/H/V/Q/C/A/Z),
   `circle`, `rect`, `polygon`; sin transformaciones complejas. Convierte trazos si hace falta.
3. Añade la tupla a `ICONOS` en `lino_iconos.py`: `("li_nombre", ruta, 56, 56)`.
4. Usa el icono en `lino.c` como `&li_nombre` con `imagen(padre, &li_nombre, COLOR)` o
   `lv_image_set_src`.
5. Recompila; `armar.py` regenera `obj/lino_iconos.c/.h` e imprime “iconos Lino: N imágenes A8”.

Los iconos para el **dock** están en `ACCESOS[]` (`icono` y `icono_din` si aplica). Los de
**add-ons y lanzadores** no son SVG compilados: provienen de los PNG de cada app/launcher y
los escáneres los convierten a A8.

## 3. Receta: añadir una opción a Ajustes

1. En `lino_abrir_ajustes()`, inserta una fila con `pagina_fila(pagina, y, &li_icono, "Título",
   valor, callback)` y ajusta los `y += U(120)` siguientes. La página es desplazable en
   vertical si crece demasiado; comprueba que el pie (“Lino 0.8 · …”) no pisa filas en PW3.
2. Define el callback `static void al_ajuste_xxx(lv_event_t *e)`.
3. Si la opción abre una subpágina, usa `pagina_crear()` con un `tipo` nuevo y haz que
   `pagina_cerrar_cb()` vuelva a Ajustes para ese tipo.
4. Si la fila muestra un valor dinámico, guarda su `lv_obj_t *` global y actualízalo en
   `estado_pintar()` (temporizador de 20 s) **y anúlalo** en `pagina_crear()`/cierre.

## 4. Receta: añadir un dato persistente

1. Formato TSV simple, documentado en [`05_datos_y_persistencia.md`](05_datos_y_persistencia.md).
2. Implementa lectura y escritura atómica (`tmp` + `rename`) en `lino_datos.c/.h` (si es
   configuración general) o en un módulo nuevo siguiendo el mismo patrón.
3. Añade una variable de entorno `LINO_XXX` para redirigir la ruta en pruebas, como las
   existentes.
4. Carga los datos en `lino_datos_iniciar()` y guarda en cada cambio del usuario.
5. Si el dato lo genera un escáner Python, sigue el patrón de `lino_apps.py`: manifiesto
   atómico, limpieza de entradas obsoletas, variables `LINO_*` de prueba.

## 5. Receta: añadir un lanzador externo o cambiar los de Documentos

- El escáner `lino_lanzadores.py` **solo lee** `# Name:`, `# DontUseFBInk` y `# Icon:
  data:image/png;base64,...` y nunca ejecuta el `.sh` original.
- `_extraer_orden()`:
  - si el script tiene una sola orden no comentada que empieza por `/`, genera un lanzador
    `directo` con esa orden y argumentos (`shlex.split`);
  - `gambatte-k2.sh` tiene caso especial (usa `$ARCH`, elige `armel` o `armhf` según
    `/lib/ld-linux-armhf.so.3`);
  - cualquier otro script se deja como `compatibilidad` (ejecuta el `.sh` original); hoy solo
    ocurre con `KindleForge.sh`.
- Para soportar un script complejo nuevo, añade un caso en `_extraer_orden()` o mejora el
  perfil `compatibilidad`; documenta el motivo.
- Los lanzadores generados se escriben en `cache/lanzadores/lanzar_XX.sh`; `lino.sh` solo
  ejecuta rutas que empiecen por `/mnt/us/lino/cache/lanzadores/lanzar_` o
  `/mnt/us/lino/cache/apps/lanzar_`.

## 6. Receta: crear un add-on nuevo

1. Copia `lino-apps/calculadora` o usa `sdk/plantilla/` como base.
2. Aporta `lino-app.tsv`, `icon.png` (256–2048 px cuadrado) y `src/*.c`.
3. Código mínimo:

   ```c
   #include "lvgl.h"
   #include "lino_app.h"
   #include "lino_ui.h"

   int main(void) {
       if (!lino_app_iniciar("Mi app")) return 1;
       lv_obj_t *raiz = lino_app_raiz();
       lino_ui_texto(raiz, lino_f_cuerpo, "Hola", LINO_TINTA);
       return lino_app_ejecutar();
   }
   ```

4. Persistencia: en `getenv("LINO_APP_DATA")`, con `tmp` + `rename`.
5. Acción rápida: lee `getenv("LINO_APP_ACTION")` al arrancar si declaras `actions`.
6. Widget: declara `widget notas` y escribe `widget.tsv` al abrir/guardar contenido.
7. Compila con `sdk/construir_addon.py`, valida y copia `build/paquete` a
   `/mnt/us/lino/apps/<id>/`. Reinicia Lino.
8. Si cambias el contrato (nuevos campos, nuevos `api`), actualiza a la vez
   `lino_apps_validar.py`, `docs/MINI_APPS.md`, `sdk/README.md` y las pruebas de
   `sdk/pruebas/`. La versión de API se sube solo cuando se rompa compatibilidad.

## 7. Puntos delicados del código (trampas conocidas)

- **Punteros LVGL colgantes:** `aj_wifi_val`, `aj_brillo_val`, `red_*` se limpian en
  `pagina_crear()` y cierre. Un fallo histórico (segfault en `lv_label_set_text` tras salir
  de Ajustes) vino de no anularlos.
- **Reconstruir dentro de un evento táctil:** evita borrar el contenedor que contiene la
  tarjeta pulsada desde su propio callback; usa `lv_async_call` (como hacen los selectores de
  fondos).
- **Limpieza de tinta:** toda capa o página que aparece/desaparece llama a `kp_limpiar()`;
  si no, quedan fantasmas.
- **Framebuffer ajeno:** cvm puede repintar; `main.c` y el runtime del SDK lo detectan cada
  700 ms. No añadas bucles largos bloqueantes sin ceder.
- **`lino.sh` y add-ons:** no reactivar Amazon para add-ons (deben seguir en `T`); sí para
  lanzadores externos GTK/X11. Un fallo aquí dejó ventanas sin mapear o apps tapadas.
- **Watchdog de procesos nuevos:** solo para lanzadores externos que pueden desprenderse;
  aplicado a add-ons confundía `kworker`/`dropbear` con la app.
- **Copia del framebuffer:** debe hacerse **antes** de `pausar_interfaz`; si no, la barra de
  Amazon queda a medias al volver.
- **Teclado compartido:** `kt_set_campo()` siempre con el mismo teclado; `kt_liberar()` solo
  al destruir la pantalla que lo contiene.
- **Entradas al despertar:** reabrir táctil/botones y resetear el indev; si no, el táctil
  del PW4 queda mudo tras suspensión real.
- **`/mnt/us` y permisos:** no confíes en `access(X_OK)`; en el código C las llamadas usan
  rutas absolutas y `stat`.
- **CRLF:** los scripts que van al Kindle se normalizan a LF en `armar.py`.

## 8. Verificación recomendada (sin Kindle y en PW3)

### En el PC
- `python armar.py` termina sin errores e imprime el tamaño.
- `python -m unittest discover -s sdk/pruebas -v` (21 pruebas: 16 de contrato + 5 del escáner).
- `python sdk/validar_paquete.py <paquete>` devuelve `OK`.
- Escape con `generate_image` no aplica: no hay emulador de dispositivo incluido. El arnés de
  escritorio (si se conserva en el espacio de trabajo) usa `LINO_DEMO=1` y variables `LINO_*`
  para abrir Inicio, Agenda, panel, Ajustes, fondos, reposo y calendario, y guarda capturas
  `host_*.png`.

### En PW3 (cuando el cambio toca el dispositivo)
- Arranque desde la tarjeta **Lino**, panel por toque y por gesto, Ajustes ida y vuelta.
- Cambio de página Inicio ↔ Agenda y apertura del cajón.
- Rebote: abrir una app/add-on y volver; Lino debe volver con PID nuevo y pantalla limpia.
- Salida a biblioteca: `Ajustes → Salir a la biblioteca` deja la biblioteca limpia y
  responde a toques; `awesome`, `JunoStatusBarDriver` y `cvm` en estado `S`.
- Si toca reposo: comprobar `KEY_POWER`/powerd, pantalla de suspensión y despertar con toques
  funcionando.
- Logs: `logs/lino.log`, `logs/apps/<id>.log`, `logs/ssh.log`.
- Dejar el dispositivo en estado conocido (dock original, sin archivos temporales, sin
  eventos de prueba).

## 9. Estado actual y próximos pasos

### Implementado y probado en PW3 (según README/LINO.md)
- Inicio (reloj, fecha, saludo, widget BSH, zona central, dock de 5 plazas, puntos),
  Agenda con widget de calendario y Organizar, gestos de página/cajón/panel.
- Panel con Wi-Fi, Luz, Reposo, Refrescar, brillo 0–24, notificaciones locales, Ajustes y
  Cerrar.
- Ajustes completo, Acerca de, fondos de usuario (Inicio/Agenda y reposo) con selector y
  persistencia, teclado general en Nuevo evento, cajón con add-ons y lanzadores de Documentos
  (5 columnas), menú contextual flotante del dock, Reasignar con add-ons.
- Add-ons fases 0–5: contrato, escáner, registro, lanzamiento y retorno, SDK gráfico,
  Archivos, Calculadora, KindlePad 0.4 (acciones, widget de notas), cuarentena.
- Salida limpia a la biblioteca (copia previa del framebuffer + espera GC16).
- Ajustes de red con IP en vivo y servidor SSH autónomo personalizable (puerto, `-n`,
  `-D`, autostart y cortafuegos); backend validado en el PW3 el 29 de diciembre de 2026
  (ver README). Falta tocar los diálogos en la pantalla del Kindle.
- Actualizar Lino desde GitHub: flujo probado con servidor local que imita a GitHub; el
  repositorio aún no tenía releases publicadas en la última verificación.

### Pendiente / ideas abiertas
- **Validar en PW3** reposo/despertar real, screensaver con imagen, Wi-Fi real desde el
  panel, brillo 0 y 24, los diálogos táctiles de Ajustes de red, y la página Actualizar
  Lino + reinicio 43.
- **PW4/K4:** la cruceta existe en `main.c` pero no está validada; K4 no tiene táctil.
  Arranque seguro que sustituya a la biblioteca de Amazon (hoy no hay gancho de inicio).
- **Add-ons:** interruptor UI para `.disabled`, widgets genéricos, reordenar widgets,
  notificaciones desde apps, migrar Calendario/Ajustes/Acerca a apps si se decide.
- **Actualizador:** publicar una release real con `python publicar.py` y probar el ciclo
  completo en el dispositivo.
- **Notificaciones:** persistencia con API para apps y más capacidad/gestión.
- **Pulido visual:** jerarquía, espaciados, iconografía y transiciones sin fantasmas.
- **Publicación:** decidir nombre definitivo del producto (Lino es provisional).
- **Pruebas:** ampliar pruebas del SDK (acciones, widget, cuarentena) y pruebas de host de
  la interfaz si se incorpora el arnés al repositorio.

### Archivos a revisar antes de publicar
- `lino.h` (`LINO_VERSION`) y `README.md` (estado, tamaño/md5 si se documenta).
- Cambios sin confirmar en el árbol: `lino.c`, `lino.h`, `README.md`, `lino_iconos.py`,
  `sdk/include/lino_ui.h`, `sdk/runtime/lino_ui.c`, `iconos/ui/red.svg`, `iconos/ui/ssh.svg`.
- Coherencia entre `docs/MINI_APPS.md`, `sdk/README.md` y el contrato si se tocó
  `lino_apps_validar.py`.

## 10. Licencia y créditos

- Lino se publica bajo **GNU AGPL v3.0** (`LICENSE`), heredada de la base de runtime de
  Kindle de Bible Study Hub. Las fuentes Inter van bajo SIL OFL (`fuentes/LICENSE-Inter.txt`).
- LVGL 9.6.0, Inter y Zig son las dependencias externas; la base de `kindle_pantalla.c`,
  el lector evdev y powerd procede del trabajo nativo de Bible Study Hub.
