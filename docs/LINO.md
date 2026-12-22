# Lino: notas técnicas y estado

Estado: **prototipo 0.3 (Fase 2)**, probado en un Kindle PW3 el 21–22 de diciembre de 2026. Lino es el
nombre inicial del proyecto y puede cambiar. Todavía no sustituye a la biblioteca de Amazon
en el arranque: se abre desde su tarjeta de la biblioteca o desde una shell.

Lino no es BSH-LVGL ni un plugin de KOReader. La interfaz (`lino.c`), su modelo de pantallas y
sus iconos son propios. Para hablar con el hardware del Kindle reutiliza el driver de tinta
`kindle_pantalla.c` y el runtime de entrada/reposo de `main.c`, separados de BSH-LVGL en este
repositorio. La única relación funcional con BSH-LVGL es el puente opcional que abre
`/mnt/us/lvglprueba/bshlvgl` al pulsar Biblia o Continuar.

## Estructura de la interfaz

### Inicio

- Barra superior de 78 px con hora, campana y contador de notificaciones, chevron central y
  Wi-Fi/batería a la derecha. Toda la barra es zona de gesto para abrir el panel.
- Reloj Inter Bold de 130 px, fecha en español y saludo según la hora.
- Tarjeta negra Continuar con **Bible Study Hub** si el binario `bshlvgl` existe.
- **Página 0 — Inicio:** ocho accesos (4 × 2): Apps, Calendario, Notas, Ajustes / Biblia,
  Panel, Calculadora, Wi-Fi. Calendario abre la app; Notas y Calculadora son marcadores de
  próximas fases.
- **Página 1 — Agenda:** widget de Calendario redimensionable (2×2, 4×2 o 4×4) con eventos
  reales. Se llega deslizando de derecha a izquierda sobre una zona libre de la página; a la
  inversa se vuelve a Inicio. El pie tiene indicador de dos puntos, ayuda contextual y
  **Organizar**, que abre la hoja de tamaño del widget.
- **Cajón de aplicaciones:** capa sobre Inicio; se abre con el acceso **Apps** o deslizando
  hacia arriba en la página. Registro mínimo actual: Ajustes, Acerca de, Bible Study Hub y
  Biblioteca Kindle. Chips **Todas / Lino / Accesos** filtran la rejilla. Se cierra con la
  flecha atrás; las acciones internas cierran el cajón antes de abrir su página o salir.
- Temporizador de 20 s que actualiza reloj, estado de batería/Wi-Fi y brillo.

### Calendario (Fase 2)

- **Datos:** `/mnt/us/lino/data/calendario.tsv`, una línea por evento:
  `AAAA-MM-DD<TAB>HH:MM<TAB>título<TAB>nota`. `lino_datos.c` ordena por fecha/hora y guarda
  con archivo temporal + rename; acepta `LINO_CALENDARIO` para pruebas.
- **App:** cabecera con atrás, título, **Hoy**, mes anterior/siguiente, rejilla mensual de
  7 columnas (5 o 6 semanas), día seleccionado y agenda del día. Botón **+ Agregar evento**
  y botón × por evento.
- **Nuevo evento:** diálogo con fecha seleccionada, campo de título con teclado LVGL
  monocromo, hora con **− 30 / + 30**, guardar y cancelar. El título se valida no vacío; la
  nota queda vacía en esta versión.
- **Widgets:** Grande 4×4 (mes + agenda lateral + Agregar evento), Mediano 4×2 (tira semanal
  lunes-domingo + agenda del día) y Pequeño 2×2 (día grande + primer evento; toca para abrir
  la app). Puntos en días con eventos, círculo negro en el día seleccionado, flechas y Hoy
  activos. El registro de apps incluye Calendario.
- **Organizar:** hoja inferior con las tres variantes; se guarda en
  `/mnt/us/lino/config/inicio.tsv` (por defecto `grande`). Desde Inicio, Organizar muestra un
  aviso.

### Panel deslizable

- Capa a pantalla completa sobre `lv_layer_top()`; fondo blanco y refresco completo al abrir
  y cerrar.
- Cabecera con hora, fecha, engranaje de Ajustes y botón **Cerrar**.
- Gestos: tocar o deslizar hacia abajo desde la barra superior lo abre; deslizar hacia arriba
  sobre el panel o la cabecera lo cierra. El gesto se detecta al superar ~64–70 px, sin esperar
  a soltar.
- Cuatro azulejos de 478 × 148 px: Wi-Fi, Luz, Reposo y Refrescar. El estado activo es negro
  con icono/texto blancos; el inactivo es gris claro con tinta.
- Brillo: control de 0 a 4 con pista fina, tirador amplio y etiqueta de nivel; **−** y **+**
  a los lados avanzan un paso (útil en tinta sin apuntar al tirador). Los valores enviados a
  `com.lab126.powerd flIntensity` son 0, 6, 12, 18 y 24.
- Lista de hasta tres notificaciones, con icono, título, texto de hasta dos líneas, hora y
  botón ×. **Borrar todo** vacía la lista. Sin notificaciones se muestra una tarjeta con
  explicación.

### Ajustes, Acerca de y reposo

- Ajustes: Wi-Fi (conmutador), Brillo (ciclo), Acerca de Lino, Actualizar pantalla y Salir a la
  biblioteca.
- Acerca de: logotipo verbal, descripción breve, versión y tres características.
- `lino_dormir(1)` crea una capa blanca sobre `lv_layer_sys()` con reloj, fecha y la indicación
  de pulsar el botón de encendido. `lino_dormir(0)` la elimina. Se invoca desde
  `entrar_suspension`/`salir_suspension` de `main.c` con los eventos de powerd y el botón
  físico.

## Fuentes de datos

- **Notificaciones:** `/mnt/us/lino/data/notificaciones.tsv`. Una notificación por línea:
  `hora<TAB>título<TAB>texto`. Se leen hasta 12 y se muestran las 3 primeras. Borrar una o
  todo reescribe el archivo. Si no existe, Lino muestra una notificación de bienvenida en
  memoria hasta que el usuario la quite.
- **Estado del sistema:** se consulta con `lipc-get-prop` (`wifid cmState`, `powerd battLevel`,
  `isCharging`, `flIntensity`) y se interpreta con tolerancia a valores inesperados. Para
  desarrollo existe `LINO_DEMO=1` y `LINO_DEMO_ESTADO="wifi batería brillo"`.
- **Aplicaciones:** escribir `bshlvgl` en `/tmp/lino_lanzar` y salir con código 42 hace que
  `lino.sh` ejecute BSH-LVGL y relance Lino al terminar. No hay todavía más destinos.
- **Agenda:** `lino_datos.c/.h` (eventos y configuración de la variante). La variable
  `LINO_INICIO` sustituye la ruta de `inicio.tsv` en pruebas de escritorio.

## Compilación

`python armar.py` hace todo el proceso desde el código de este repositorio:

1. genera `lv_conf.h` desde `lv_conf_template.h` de LVGL 9.6.0 con los ajustes de pantalla L8,
   Tiny TTF, fuente Inter, stdlib de musl y refrescos a 50 ms;
2. compila los `.c` de `LVGL/src` en `obj/` y crea `obj/liblvgl.a` en paralelo;
3. ejecuta `lino_iconos.py` para convertir los SVG en `obj/lino_iconos.c/.h`;
4. enlaza `main.c`, `kindle_pantalla.c`, `lino.c` y los iconos con `-static -s` para
   `arm-linux-musleabihf`, `cortex_a9` (PW3/PW4/K4);
5. copia las fuentes Inter, `lino.sh` y genera `salida/documents/Lino.sh`.

Variables útiles: `ZIG` apunta al ejecutable de Zig y `LVGL` a la carpeta de LVGL 9.6.0 si no
están en el `PATH` o en `terceros/lvgl-9.6.0`. La salida es `salida/lino/lino`
(aproximadamente 945 KB con la configuración actual), `salida/lino/lino.sh`,
`salida/lino/Inter-*.ttf` y `salida/documents/Lino.sh`.

`obj/` y `salida/` están ignorados por git. Cambiar la configuración de LVGL borra `obj/`
automáticamente para recompilarla.

## Instalación y arranque

1. Crear `/mnt/us/lino/{data,config,apps,logs}` y copiar `lino`, `lino.sh` e
   `Inter-*.ttf` a `/mnt/us/lino/`. Lino vive en su propia carpeta, separada de
   `/mnt/us/lvglprueba/` (donde siguen BSH-LVGL y las demás pruebas nativas).
2. Copiar `Lino.sh` a `/mnt/us/documents/`. Es un scriptlet de Kindle: metadatos `# Name:
   Lino Inicio`, icono PNG de 1024×1536 incrustado en `# Icon:` y `# DontUseFBInk`.
3. En el Kindle: Inicio → «Desde tu biblioteca» → **Lino**. La tarjeta lleva una cuadrícula de
   apps y el texto «Lino / Inicio nativo». Si el inicio ya estaba abierto antes de copiar el
   lanzador, hay que refrescar/cerrar el inicio para verlo.
4. El scriptlet ejecuta `/mnt/us/lino/lino.sh`.

El Kindle puede estar con la biblioteca abierta: `lino.sh` pausa `awesome` y
`JunoStatusBarDriver`, oculta la barra de estado, descarga splash/screensaver y solo entonces
abre Lino. `trap 'restaurar' 0` reanuda esos procesos y reabre el inicio de Amazon por
cualquier vía de salida. `cvm` no se detiene para que powerd siga atendiendo el botón;
`main.c` detecta si la biblioteca repinta encima y restaura el framebuffer de Lino.

Para lanzar sin pasar por la biblioteca: `cd /mnt/us/lino && ./lino.sh`.

## Verificación en PW3

Fecha: 21 dic 2026. PW3 5.16.2.1.1, framebuffer 1072 × 1448, tinta `mxc_epdc_fb`.

- Abre en Inicio con hora, fecha, saludo, batería (90–94 %) y Wi-Fi conectado.
- Tocar la barra superior abre el panel; deslizar hacia abajo desde la barra también;
  deslizar hacia arriba sobre el panel lo cierra.
- Ajustes y Acerca de abren y vuelven con la flecha. Se corrigió en el aparato un texto de
  Acerca de que se salía de la tarjeta (texto más corto y ancho limitado).
- Luz: de Media (`flIntensity` 10) a Alta (18); el panel muestra «Alta · 3/4». Se restauró el
  valor 10 al terminar.
- Borrar todo deja `/mnt/us/lino/data/notificaciones.tsv` vacío y quita el contador de la campana.
- La tarjeta **Lino** apareció en primera posición de «Desde tu biblioteca»; tocarla ejecutó
  el lanzador de shell y abrió Lino. Capturas 10 y 11.
- Biblia abre BSH-LVGL 1.0 (Lino registra salida 42); Ajustes → Salir de BSH-LVGL relanza Lino
  y vuelve a Inicio. Capturas 04 y 05.
- El acceso Kindle sale con código 0 y devuelve la biblioteca de Amazon con `awesome`, `cvm`
  y `JunoStatusBarDriver` activos.
- **Build autónomo desplegado:** el 21 dic 2026 a las 22:25 se instaló el binario compilado
  solo desde este repositorio (874.600 bytes, md5 `61d5967ad319c603557e3874203b39e6`) y se
  comprobaron inicio, panel por toque y por deslizamiento, Ajustes desde el engranaje,
  ida y vuelta a BSH-LVGL y salida normal a Amazon. El binario anterior quedó como
  `/mnt/us/lvglprueba/lino.anterior`.
- **Raíz propia `/mnt/us/lino`:** el 21 dic 2026 a las 22:58 se migró la instalación a su
  carpeta dedicada (`lino` de 880.936 bytes, md5
  `d47bcb28566297906192ee42a8d63886`; `lino.sh`; fuentes; `data/notificaciones.tsv`;
  `logs/lino.log`). Se arrancó con `/mnt/us/lino/lino.sh` y desde la tarjeta **Lino** de la
  biblioteca, se comprobaron el panel, la ida y vuelta a BSH-LVGL (ejecutándolo desde su
  propia carpeta para que encuentre sus fuentes) y la salida normal a Amazon.
- **Fase 1 / Lino 0.2 en PW3 (22 dic 2026, 00:04–00:08):** desplegado el binario de 892.424
  bytes, md5 `be601314c54a3fc9978697bf4d33073b`. Probados de verdad con toques y
  deslizamientos: Inicio → Agenda (izquierda), vuelta (derecha), cajón por deslizamiento
  arriba, chip Accesos, chip Todas, Ajustes desde el cajón y vuelta con la flecha, −/+ de
  brillo (`flIntensity` 7→12→6, restaurado a 7), tarjeta Biblia → BSH-LVGL → vuelta a Lino
  y salida a Amazon mediante Biblioteca Kindle del cajón. El binario anterior quedó como
  `/mnt/us/lino/lino.fase0.anterior`.
- **Fase 2 / Lino 0.3 — arnés de escritorio:** el binario de 967.728 bytes
  (md5 `33a9e8cb14dd0986a42033f21a5b7d09`) se probó con el arnés: crear «Estudio bíblico» el
  22 dic 2026 a las 09:30 con el teclado en pantalla y +30, verlo en la app y en el widget
  grande, redimensionar a mediano y pequeño con Organizar, y comprobar los archivos
  `calendario.tsv` e `inicio.tsv`. En el PW3 solo se alcanzó a cargar el inicio antes de que
  el aparato se durmiera; las pruebas físicas del calendario quedan pendientes.

Capturas reales del PW3 en `docs/capturas/01_inicio.png` … `29_fase1_pw3_panel_brillo.png`;
capturas del arnés de Fase 2 en `docs/capturas/30_fase2_…` … `36_fase2_organizar.png`.
Los renders de escritorio (`host_*.png`) se hicieron con el arnés de host durante el
prototipo; no forman parte del binario.

## Límites conocidos y próximos pasos

- **Sin arranque automático.** No hay todavía gancho de inicio; la biblioteca de Amazon sigue
  siendo la vía de recuperación.
- **Reposo/despertar, Reposo y Wi-Fi real sin validar en aparato.** Están implementados, pero
  no se probaron para no dejar el Kindle sin conexión o dormido durante las pruebas.
- **Solo PW3 probado con táctil.** PW4/K4 y la cruceta no se han validado; K4 no tiene táctil.
- **Un solo destino de app (`bshlvgl`).** Falta un registro de apps y puentes para KAP, Consola
  o Buffy Task Manager.
- **Notificaciones simples:** archivo TSV local, máximo tres visibles, sin listener del
  sistema ni historial.
- **Sin animaciones:** las transiciones son refrescos completos para evitar fantasmas en tinta.

Ideas para las siguientes iteraciones: pulir jerarquía/espaciados e iconografía; pantalla de
bloqueo y flujo de suspensión; panel de apps; más destinos en el supervisor; API de
notificaciones; ajustes de sistema; y, cuando sea estable, sustituir el arranque con una vía
de recuperación segura.
