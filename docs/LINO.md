# Lino: notas técnicas y estado

Estado: **prototipo 0.3 (Fase 2 + accesos directos)**, probado en un Kindle PW3 el 21–22 de diciembre de 2026. Lino es el
nombre inicial del proyecto y puede cambiar. Todavía no sustituye a la biblioteca de Amazon
en el arranque: se abre desde su tarjeta de la biblioteca o desde una shell.

Lino no es BSH-LVGL ni un plugin de KOReader. La interfaz (`lino.c`), su modelo de pantallas y
sus iconos son propios. Para hablar con el hardware del Kindle reutiliza el driver de tinta
`kindle_pantalla.c` y el runtime de entrada/reposo de `main.c`, separados de BSH-LVGL en este
repositorio. La única relación funcional con BSH-LVGL es el puente opcional que abre
`/mnt/us/lvglprueba/bshlvgl` al pulsar su widget o su acceso directo; Folio Text Editor se
integra de forma parecida desde su propia ruta `/mnt/us/folio-text-editor/`.

## Estructura de la interfaz

### Inicio

- Barra superior de 78 px con hora, campana y contador de notificaciones, chevron central y
  Wi-Fi/batería a la derecha. Toda la barra es zona de gesto para abrir el panel.
- Reloj Inter Bold de 130 px, fecha en español y saludo según la hora.
- **Widget de Bible Study Hub** (tarjeta negra Continuar) siempre presente en Inicio. Si el
  binario `bshlvgl` no existe, el widget sigue visible y al pulsarlo se avisa; no se sale de
  Lino.
- **Página 0 — Inicio:** reloj, widget de Bible Study Hub, **zona central vacía** y un **dock
  inferior** con hasta cinco iconos. Por defecto hay cuatro: Bible Study Hub, Folio Text
  Editor, Documentos del Kindle y Calendario. Los azulejos miden **124×124 px** (un 20 % más)
  y el glifo se escala al 120 %; las etiquetas van en `f_app` (24 px) y admiten dos líneas.
  La fila se reparte a lo ancho del pie (hueco máximo 150 px; con menos accesos se recentra).
  **Iconos:** Bible Study Hub usa el logotipo actual de la app (hexágono con libro y cruz) y
  Folio Text Editor el suyo (cuaderno con F y pluma), tomados de sus SVG actuales
  (`iconos/lino/biblia.svg` → `li_biblia`, e `iconos/lino/folio.svg` → `li_folio`, rasterizados
  a 56×56 A8 y mostrados al 120 % en el azulejo). La tarjeta **Reasignar** usa los mismos iconos.
  Documentos del Kindle conserva `li_documentos`, Calendario `li_calendar` y Ajustes/Acerca sus
  iconos propios; el icono genérico `li_book` sigue siendo el de la tarjeta Continuar.
  El indicador de dos puntos se dibuja **encima de los iconos**. En Inicio están ocultos el
  texto «Organizar», la versión de Lino y la ayuda «Desliza arriba…»; el pie queda limpio
  (solo la píldora del sistema).
- **Editar accesos directos:** mantener pulsado (unos 400 ms) un icono del dock abre una
  **tarjeta flotante junto al icono**, por encima del dock (fondo blanco, borde negro, esquinas
  redondeadas y sombra; no es una hoja inferior ni se desliza desde abajo). Contiene:
  - una **acción dinámica** propia de la app (por ejemplo «Continuar lectura» en Bible Study
    Hub, «Abrir editor» en Folio, «Nuevo evento de hoy» en Calendario);
  - **Quitar** (elimina el acceso y los demás se recentran horizontalmente);
  - **Mover** (submenú para intercambiarlo con el vecino de la izquierda o derecha);
  - **Reasignar** (selector de app: Bible Study Hub, Folio Text Editor, Documentos del Kindle,
    Calendario, Ajustes o Acerca de Lino; si la app ya está en otro lugar, intercambian);
  - **Cancelar** (cierra la tarjeta sin modificar nada).
  También se cierra al **tocar fuera de la tarjeta**: la capa transparente a pantalla completa
  que la contiene atiende el toque exterior, sin activar el icono que haya debajo. Los
  submenús Mover y Reasignar se dibujan en la misma tarjeta flotante; Reasignar es más ancha
  (900 px) para sus dos columnas. El orden y los accesos se guardan al instante en
  `/mnt/us/lino/config/accesos.tsv`. Si el archivo no existe se cargan los cuatro accesos
  iniciales; si existe vacío, el dock queda vacío.
- **Página 1 — Agenda:** widget de Calendario redimensionable (2×2, 4×2 o 4×4) con eventos
  reales. Se llega deslizando de derecha a izquierda sobre una zona libre de la página; a la
  inversa se vuelve a Inicio. Conserva al pie la ayuda contextual, **Organizar** (abre la hoja
  de tamaño del widget), la versión y el indicador de dos puntos (en Agenda vuelve a su
  posición inferior, porque no hay dock).
- **Gestos:** además del cambio de página, **deslizar hacia arriba desde la zona inferior**
  (incluido el pie de la página) abre el cajón de aplicaciones; tocar o deslizar hacia abajo
  desde la barra superior abre el panel de control.
- **Cajón de aplicaciones = lanzadores de Documentos:** capa sobre Inicio que se abre con el
  gesto de abajo hacia arriba. No hay registro hardcodeado ni chips: la lista sale de los
  `.sh` de `/mnt/us/documents` que tienen `# Name:` y `# DontUseFBInk`, excluyendo el propio
  `Lino.sh` (`toggle-ads.sh` queda fuera porque no tiene `DontUseFBInk`). Se muestra como
  máximo **5 iconos por fila**, con el icono PNG del launcher escalado a 160×240 y su nombre.
  Se cierra con la flecha atrás.
- Temporizador de 20 s que actualiza reloj, estado de batería/Wi-Fi y brillo.

### Lanzadores de Documentos

- `lino.sh` ejecuta `python3 /mnt/us/lino/lino_lanzadores.py` antes de arrancar Lino (y tras
  volver de una app). El escáner lee `# Name:`, `# DontUseFBInk` y `# Icon:
  data:image/png;base64,...` de los lanzadores y **solo extrae información**: nombre, icono,
  ruta y orden. Convierte cada icono con Pillow a una máscara A8 de 160×240 (tinta = luminancia
  invertida), preservando la proporción del original. **No ejecuta el `.sh` original.**
- **Información extraída:**
  - En los lanzadores de una sola orden (`BSH-LVGL`, `BSH Text Editor`, `BibleStudyHub`,
    `Consola`, `Folio Text Editor`, `LVGL Consola`, `KOReader ASAP`) toma el comando absoluto
    y sus argumentos tal como aparecen.
  - En `gambatte-k2.sh` (usa bash, sed y `$ARCH`) genera directamente
    `/mnt/us/extensions/gambatte-k2/gambatte-k2-armel` o `-armhf` según exista
    `/lib/ld-linux-armhf.so.3`; en este PW3 es **armel**. El script original no se usa.
  - `KindleForge.sh` es un instalador con lógica compleja (sqlite, appmgrd): único perfil de
    `compatibilidad` que conserva su `.sh`; el resto usa perfil `directo`.
- Deja las miniaturas, `manifest.tsv` y **nuestros propios lanzadores** `lanzar_XX.sh` en
  `/mnt/us/lino/cache/lanzadores/`. Cada uno es un script mínimo generado:
  ```sh
  #!/bin/sh
  cd /mnt/us/extensions/gambatte-k2 || exit 1
  exec /mnt/us/extensions/gambatte-k2/gambatte-k2-armel
  ```
  `lino_lanzadores.c` lee las cinco primeras columnas del manifiesto (lanzador generado,
  nombre, icono, ancho, alto); las siguientes (origen, perfil, comando) son de diagnóstico.
  No hay iconos de apps de Documentos compilados en el binario. Si un launcher no trae
  `# Icon:` se usa un icono genérico.
- En el PW3 del 22 dic 2026 hay **9 lanzadores**: `BSH-LVGL.sh` y `BibleStudyHub.sh` (ambos con
  `# Name: Bible Study Hub`, aparecen los dos), `BSHTextEditor.sh`, `Consola.sh`,
  `Folio Text Editor.sh`, `KindleForge.sh`, `LVGL Consola.sh` (sin icono propio),
  `gambatte-k2.sh` y `koreader.sh`.
- Al tocar una tarjeta, Lino escribe
  `launcher:/mnt/us/lino/cache/lanzadores/lanzar_XX.sh` en `/tmp/lino_lanzar` y sale con
  código 42. `lino.sh` valida que la ruta sea uno de nuestros `lanzar_*.sh`, **reactiva la
  interfaz de Amazon (awesome, Juno, pillow, barra) y exporta `DISPLAY=:0.0` antes de ejecutar
  la app**, y espera su terminación. Las apps GTK/X11 como GambatteK2 necesitan ese display y
  el gestor de ventanas activo: con la UI pausada, el binario arrancaba pero su ventana no se
  mapeaba y la pantalla se quedaba con el último fotograma de Lino.
- Si el lanzador generado se desprende de su app, el watchdog observa procesos nuevos y el
  estado de `awesome`; cuando la app cierra o Amazon reanuda la UI, el bucle vuelve a pausar
  Amazon y relanza Lino. Los accesos heredados `bshlvgl`/`folio` del dock y del widget usan su
  ruta directa histórica. `Documentos del Kindle` sigue saliendo con código 0 a la biblioteca.

### Fondos personalizados y screensaver

- **Carpetas del usuario:**
  - `/mnt/us/lino/fondos/`: fondos de pantalla para **las dos páginas de Inicio**. Cualquier
    PNG, JPG/JPEG, WEBP, BMP, GIF o TIFF.
  - `/mnt/us/lino/fondos/reposo/`: imágenes de la pantalla de suspensión (screensaver).
  `lino.sh` crea ambas carpetas y ejecuta `lino_fondos.py` con Pillow al arrancar Lino y tras
  volver de una app. Se pueden añadir imágenes con el Kindle por USB; para verlas hay que
  relanzar Lino. En `fondos_ejemplo/` hay un set de ejemplo (amanecer, geometría, lago, noche).
- **Preparación:** las imágenes se recortan con `ImageOps.fit` a 1072×1448 y se convierten a L8.
  Las de Inicio pasan por autocontraste y se mezclan con blanco al 62 % para que el reloj, los
  textos y los iconos sigan siendo legibles. Las de reposo conservan el contraste completo.
  Se generan miniaturas L8 de 240×324; todo queda en `/mnt/us/lino/cache/fondos/` con
  `manifest.tsv`.
- **Elegir en la interfaz:** Ajustes tiene dos filas nuevas: **Fondo de pantalla** (aplica a
  Inicio y Agenda) e **Imagen de reposo**. Cada una abre un selector paginable con miniaturas,
  opción **Sin imagen** y la ruta donde copiar archivos si aún no hay ninguno. La primera
  tarjeta se pulsa completa (miniatura y nombre). Al elegir se aplica al momento (el fondo de
  Inicio se cambia bajo `raiz`, por detrás de las dos páginas y de la barra) y se guarda en
  `/mnt/us/lino/config/fondos.tsv` con las claves `inicio` y `reposo`. Selección vacía = fondo
  blanco original; si un archivo elegido desaparece, la interfaz vuelve al blanco.
- **Reposo:** `lino_dormir(1)` lee la imagen de reposo elegida y la pinta a pantalla completa;
  encima va una tarjeta blanca de 880×560 con «Lino», reloj, fecha e indicación de volver.
  Sin imagen conserva la pantalla blanca de reposo anterior. `lino_dormir(0)` quita la capa.
- **Pruebas de host:** se eligió `prueba_amanecer` desde Ajustes, se vio el fondo en Inicio y
  Agenda, se eligió `prueba_noche` como reposo y se capturó `lino_dormir(1)` con la imagen y
  la tarjeta blanca. Las capturas están en `docs/capturas/` (`54_…` a `59_…`).

### Calendario (Fase 2)

- **Datos:** `/mnt/us/lino/data/calendario.tsv`, una línea por evento:
  `AAAA-MM-DD<TAB>HH:MM<TAB>título<TAB>nota`. `lino_datos.c` ordena por fecha/hora y guarda
  con archivo temporal + rename; acepta `LINO_CALENDARIO` para pruebas.
- **App:** cabecera con atrás, título, **Hoy**, mes anterior/siguiente, rejilla mensual de
  7 columnas (5 o 6 semanas), día seleccionado y agenda del día. Botón **+ Agregar evento**
  y botón × por evento.
- **Nuevo evento:** diálogo con fecha seleccionada, campo de título con el **teclado general
  de BSH-LVGL** (`lino_teclado.c/.h`), hora con **− 30 / + 30**, guardar y cancelar. El título
  se valida no vacío; la nota queda vacía en esta versión. Pulsar ↵ en el teclado programa el
  mismo Guardar de forma diferida (`lv_async_call`) para no destruir el teclado en su evento.
- **Widgets:** Grande 4×4 (mes + agenda lateral + Agregar evento), Mediano 4×2 (tira semanal
  lunes-domingo + agenda del día) y Pequeño 2×2 (día grande + primer evento; toca para abrir
  la app). Puntos en días con eventos, círculo negro en el día seleccionado, flechas y Hoy
  activos. El registro de apps incluye Calendario.
- **Organizar:** hoja inferior con las tres variantes; se guarda en
  `/mnt/us/lino/config/inicio.tsv` (por defecto `grande`). Desde Inicio, Organizar muestra un
  aviso.

### Teclado general (BSH-LVGL)

- `lino_teclado.c/.h` es el teclado de BSH-LVGL (`teclado_kindle.c`, distribución/comportamiento
  de Folio) portado como módulo de Lino. API: `kt_crear(padre, fuente_letras, fuente_especial)`,
  `kt_set_campo(teclado, textarea)`, `kt_get_campo`, `kt_cerrar_globo()` y `kt_liberar()`.
- QWERTY española (ñ), mayúscula automática al inicio de frase, ⇧ de una pulsación / bloqueo,
  capas **123** y **#+=**, pulsación larga para variantes acentuadas (á, é, ¿, «»…), borrado
  continuo/palabra con ⌫ mantenido, doble espacio → `. ` y arrastre en el espacio para mover el
  cursor. Teclas monocromas con borde al pulsar y refresco parcial; el teclado entero se
  repinta solo al cambiar de capa o mayúsculas. Las fuentes `f_peq`/`f_app` de Lino reciben
  Montserrat 28 como respaldo para los símbolos ⇧ ⌫ ↵.
- **Uso actual:** el diálogo **Calendario → Nuevo evento** (única entrada de texto de la
  interfaz) lo crea y lo enlaza a su textarea con `kt_liberar()`/`kt_set_campo()`. Sustituye al
  `lv_keyboard` genérico, que ya no se usa. Cualquier app o campo nuevo puede reutilizarlo con
  esas tres llamadas; `kt_liberar()` se debe invocar al destruir la pantalla que lo contiene
  (lo hace `cal_dlg_cerrar`) para limpiar los punteros globales y cerrar el globo de variantes.
- **Prueba de host:** el teclado se ve en `<textarea>` Nuevo evento; enviando eventos de la
  botonera se obtuvo el texto `ERR `. **Prueba real en PW3:** se abrió Nuevo evento desde
  Calendario, se tecleó con toques reales F, E y espacio (`Fe `), se abrió la capa 123 y se
  volvió con ABC, se cerró con X sin guardar (ningún evento de prueba) y Lino siguió vivo.
  Capturas: `66_fase7_pw3_teclado_evento.png`, `67_fase7_pw3_teclado_escrito.png`,
  `68_fase7_pw3_teclado_123.png` (y `69`/`70` del arnés).

### Panel deslizable

- Capa a pantalla completa sobre `lv_layer_top()`; fondo blanco y refresco completo al abrir
  y cerrar.
- Cabecera con hora, fecha, engranaje de Ajustes y botón **Cerrar**.
- Gestos: tocar o deslizar hacia abajo desde la barra superior lo abre; deslizar hacia arriba
  sobre el panel o la cabecera lo cierra. El gesto se detecta al superar ~64–70 px, sin esperar
  a soltar.
- Cuatro azulejos de 478 × 148 px: Wi-Fi, Luz, Reposo y Refrescar. El estado activo es negro
  con icono/texto blancos; el inactivo es gris claro con tinta.
- Brillo: el rango real de `com.lab126.powerd flIntensity` es **0..24**. El deslizador es
  continuo (incrementos de 1) y **−** / **+** cambian exactamente un nivel. La etiqueta muestra
  el valor y el descriptor (`12/24 · Media`); los extremos son Apagada (0) y Máxima (24).
- El azulejo **Luz** alterna entre apagado (0) y el último brillo distinto de cero; el
  deslizador del panel permite cualquier valor intermedio. En Ajustes, tocar Brillo avanza
  también de uno en uno.
- Lista de hasta tres notificaciones, con icono, título, texto de hasta dos líneas, hora y
  botón ×. **Borrar todo** vacía la lista. Sin notificaciones se muestra una tarjeta con
  explicación.

### Ajustes, Acerca de y reposo

- Ajustes: Wi-Fi (conmutador), Brillo (avanza de uno en uno entre 0 y 24), Fondo de pantalla,
  Imagen de reposo, Aplicaciones, Acerca de Lino, Actualizar Lino, Actualizar pantalla y Salir
  a la biblioteca.
- **Actualizar Lino:** abre la página «Actualizar Lino», que lanza
  `/usr/bin/python3 /mnt/us/lino/lino_actualizar.py buscar|instalar <LINO_VERSION>` y lee
  `data/actualizar/estado.tsv` cada 350 ms. Si hay versión nueva muestra **Instalar Lino X**;
  al terminar, **Reiniciar Lino** sale con código 43 y el supervisor relanza Lino sin devolver
  la pantalla a Amazon. El script consulta `releases/latest` del repositorio
  `Lmart89/lino`, descarga `lino.tar.gz`, acepta solo archivos del runtime en plano, comprueba
  que `lino` sea un ELF y reemplaza los archivos (con copia previa en `data/actualizar/copia`
  y vuelta atrás si falla). Si el Kindle no tiene certificados raíz, reintenta la conexión
  sin verificar el certificado. Publicar una versión: `python publicar.py` en el PC.
- Acerca de: logotipo verbal, descripción breve, versión y tres características.
- `lino_dormir(1)` crea una capa blanca sobre `lv_layer_sys()` con reloj, fecha y la indicación
  de pulsar el botón de encendido. `lino_dormir(0)` la elimina. Se invoca desde
  `entrar_suspension`/`salir_suspension` de `main.c` con los eventos de powerd y el botón
  físico.

## Fuentes de datos

- **Actualización:** `data/actualizar/estado.tsv` (`estado<TAB>`, `version`, `texto`) y
  `data/actualizar/actualizar.log`.
- **Notificaciones:** `/mnt/us/lino/data/notificaciones.tsv`. Una notificación por línea:
  `hora<TAB>título<TAB>texto`. Se leen hasta 12 y se muestran las 3 primeras. Borrar una o
  todo reescribe el archivo. Si no existe, Lino muestra una notificación de bienvenida en
  memoria hasta que el usuario la quite.
- **Estado del sistema:** se consulta con `lipc-get-prop` (`wifid cmState`, `powerd battLevel`,
  `isCharging`, `flIntensity`) y se interpreta con tolerancia a valores inesperados. `flIntensity`
  se guarda tal cual (0–24). Para desarrollo existe `LINO_DEMO=1` y
  `LINO_DEMO_ESTADO="wifi batería brillo"` (por ejemplo `1 94 12`).
- **Lanzadores:** el protocolo general es
  `launcher:/mnt/us/lino/cache/lanzadores/lanzar_XX.sh` en `/tmp/lino_lanzar` y salida 42;
  `lino.sh` ejecuta nuestro lanzador generado y vigila el cierre (ver «Lanzadores de
  Documentos»). También conserva los destinos heredados directos `bshlvgl` y `folio` del
  dock/widget.
  **Documentos del Kindle** (acceso del dock) sale con código 0 y devuelve la biblioteca stock.
- **Accesos directos de Inicio:** `lino_datos.c/.h` lee y guarda hasta cinco ids en
  `/mnt/us/lino/config/accesos.tsv`; `LINO_ACCESOS` sustituye la ruta en pruebas de escritorio.
  `LINO_INICIO` y `LINO_CALENDARIO` hacen lo mismo para la variante y los eventos.
  La caché de launchers se puede redirigir con `LINO_DOCUMENTS` y `LINO_LANZADORES_DIR` al
  ejecutar el escáner, y con `LINO_LANZADORES` en Lino para el manifiesto.
- **Fondos:** imagenes del usuario en `/mnt/us/lino/fondos/` y `/mnt/us/lino/fondos/reposo/`.
  `lino_fondos.py` deja `.l8`, miniaturas y `manifest.tsv` en `/mnt/us/lino/cache/fondos/`;
  `lino_fondos.c/.h` carga el manifiesto y las imágenes (L8) bajo demanda. La selección se
  guarda en `/mnt/us/lino/config/fondos.tsv` vía `lino_datos.c/.h`. En pruebas de escritorio
  se pueden redirigir `LINO_FONDOS_DIR`, `LINO_FONDOS_CACHE`, `LINO_FONDOS_MANIFEST` y
  `LINO_FONDOS_CONF`.
- **Agenda:** `lino_datos.c/.h` (eventos y configuración de la variante).

## Compilación

`python armar.py` hace todo el proceso desde el código de este repositorio:

1. genera `lv_conf.h` desde `lv_conf_template.h` de LVGL 9.6.0 con los ajustes de pantalla L8,
   Tiny TTF, fuente Inter, stdlib de musl y refrescos a 50 ms;
2. compila los `.c` de `LVGL/src` en `obj/` y crea `obj/liblvgl.a` en paralelo;
3. ejecuta `lino_iconos.py` para convertir los SVG de la interfaz en `obj/lino_iconos.c/.h`;
4. enlaza `main.c`, `kindle_pantalla.c`, `lino.c`, `lino_datos.c`, `lino_lanzadores.c`,
   `lino_apps.c`, `lino_fondos.c`, `lino_teclado.c` y los iconos con `-static -s` para
   `arm-linux-musleabihf`, `cortex_a9` (PW3/PW4/K4);
5. copia las fuentes Inter, `lino.sh`, `lino_lanzadores.py`, `lino_fondos.py`, `lino_apps.py`
   y `lino_apps_validar.py`, y genera `salida/documents/Lino.sh`.

Variables útiles: `ZIG` apunta al ejecutable de Zig y `LVGL` a la carpeta de LVGL 9.6.0 si no
están en el `PATH` o en `terceros/lvgl-9.6.0`. La salida es `salida/lino/lino`
(1.011.088 bytes, aproximadamente 987 KB, con la configuración actual), `salida/lino/lino.sh`,
`salida/lino/lino_lanzadores.py`, `salida/lino/lino_fondos.py`, `salida/lino/lino_apps.py`,
`salida/lino/lino_apps_validar.py`, `salida/lino/Inter-*.ttf` y `salida/documents/Lino.sh`.
El escáner necesita Python 3 con Pillow en el Kindle (el PW3 lo tiene en `/usr/bin/python3`).

`obj/` y `salida/` están ignorados por git. Cambiar la configuración de LVGL borra `obj/`
automáticamente para recompilarla.

## Instalación y arranque

1. Crear `/mnt/us/lino/{data,config,apps,logs,cache/lanzadores,cache/fondos,fondos/reposo}` y
   copiar `lino`, `lino.sh`, `lino_lanzadores.py`, `lino_fondos.py` e `Inter-*.ttf` a
   `/mnt/us/lino/`. Lino vive en su propia carpeta, separada de `/mnt/us/lvglprueba/` (donde
   siguen BSH-LVGL y las demás pruebas nativas).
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

- **Ajustes de Inicio y brillo / Lino 0.3 (22 dic 2026, 07:33–07:45):** desplegado el binario
  de 982.600 bytes, md5 `f015b2356729a3223e5e19613b74fad7`. Probados con el PW3: Inicio con reloj,
  widget de Bible Study Hub, zona central vacía y dock de cuatro accesos; gesto hacia abajo
  desde la barra superior abre el panel; brillo `12/24` → **+** → `13` → **−** → `12` en
  `flIntensity`; gesto hacia arriba desde el pie abre el cajón con las seis apps; mantener
  pulsado Bible Study Hub abre el menú; **Cancelar** no crea ni cambia configuración;
  **Mover** a la derecha reordena y guarda; **Reasignar** a Ajustes guarda; **Quitar** deja
  tres iconos recentrados y guarda; se restauró el dock por defecto. Folio Text Editor abre
  desde el dock, se cierra con su propio menú y vuelve a Lino con la interfaz bien repintada.
  Documentos del Kindle devuelve la biblioteca de Amazon; Bible Study Hub abre y al volver
  Lino; la tarjeta de biblioteca vuelve a lanzar Lino.

- **Lanzadores de Documentos / Lino 0.3 (22 dic 2026, 08:12–08:24):** desplegado el binario de
  983.120 bytes, md5 `f32486836317907fefd9b601e9c72620`, con `lino.sh`
  (`4f096871ae5e3535dcf3cc27d2f9f738`) y `lino_lanzadores.py`
  (`ea11cf7f5d823a9a3ec15395ebbd0b11`). El escáner detectó los 9 launchers y el PW3 mostró el
  cajón nuevo con sus iconos propios en 5 columnas. Se abrió **Folio Text Editor** desde su
  tarjeta (launcher `Folio Text Editor.sh`), se cerró desde su menú y el supervisor relanzó
  Lino (PID nuevo) con la UI bien dibujada; se abrió **Bible Study Hub** mediante
  `BSH-LVGL.sh` y al cerrarlo también volvió Lino. Los logs muestran la pausa de Amazon de
  vuelta. En la primera prueba, matar el supervisor con SIGKILL dejó hijos `lipc-wait-event`
  heredando el `EVIOCGRAB` del táctil; se limpió el proceso huérfano y se comprobó después
  que el nuevo Lino toma el táctil correctamente. El resto de launchers no se abrió uno a uno.

- **Lanzadores propios y arreglo de GambatteK2 (22 dic 2026, 08:46–08:54):** binario de
  983.120 bytes, md5 `f32486836317907fefd9b601e9c72620`; `lino.sh`
  `96a2063c73fba789937c0d7eec122516`; `lino_lanzadores.py`
  `a3974aa1e2d2992d7f5fd92646253bda`. El escáner generó `lanzar_00.sh`…`lanzar_08.sh` con
  comando extraído (ocho directos, KindleForge en compatibilidad). **GambatteK2** abrió su
  ventana real desde el cajón, se pulsó **Quit** y Lino volvió con el táctil funcionando.
  Antes fallaba con `Gtk-WARNING: cannot open display` (el `.sh` ejecutaba bash y el binario no
  recibía `DISPLAY`); después, manteniendo la UI pausada, el proceso vivía pero la ventana no
  se mapeaba. La solución es ejecutar directamente `gambatte-k2-armel` y reactivar
  awesome/pillow/`DISPLAY=:0.0` antes de lanzar. También se volvieron a probar **Folio Text
  Editor** (`lanzar_04.sh`) y **Bible Study Hub** (`lanzar_00.sh`) con este flujo: abren y
  vuelven a Lino. Queda pendiente el resto de launchers.

- **Fondos personalizados e Inicio limpio (22 dic 2026):** build final de **994.592 bytes**,
  md5 `89b518441e42f54d914ec4d85d9358b2`; `lino.sh`
  `95b87170418035f8e1224876f1f0af5d`; `lino_fondos.py`
  `75364ba352715e2b3392e655e449d267`. En el arnés se cargaron 9 lanzadores y 4 fondos de
  prueba, se eligieron fondo de Inicio y de reposo y `lino_dormir(1)` pintó la imagen nocturna
  detrás de la tarjeta blanca con reloj/fecha. En el **PW3** se desplegó y comprobó: Inicio
  limpio con dock de 124 px, glifo al 120 % y puntos encima; Ajustes con Fondo de pantalla e
  Imagen de reposo; se eligió `amanecer.png` y se vio en Inicio y Agenda; **Sin imagen** volvió
  al fondo blanco; se cambió a `geometria.png` y de nuevo a `amanecer.png`; tras varios ciclos
  del temporizador de 20 s Lino seguía vivo y la selección persistió al relanzarlo. Se eligió
  `lago.png` como Imagen de reposo. No se forzó un reposo real en el PW3 (para no dejarlo
  dormido); el screensaver con imagen está validado en arnés.
- **Fallo encontrado y corregido durante la prueba física:** al salir de Ajustes, los punteros
  globales `aj_wifi_val`/`aj_brillo_val` seguían apuntando a etiquetas de la página ya borrada;
  el temporizador de 20 s las actualizaba y Lino hacía segfault (pc en
  `lv_label_set_text`/`lv_label_revert_dots`). `pagina_crear` ahora limpia esos punteros
  siempre antes de construir otra página. Además los selectores de fondos difieren la vuelta
  a Ajustes y la apertura con `lv_async_call`, fuera del evento de toque que destruye el
  contenedor desplazable. Tras el arreglo se repitieron las selecciones y se superó el ciclo
  del temporizador sin caídas.

- **Teclado general BSH-LVGL (22 dic 2026):** build de **1.001.888 bytes**, md5
  `9b7d0f1f81e4e33be261586028b689f4`. Se portó `teclado_kindle.c` de BSH-LVGL a
  `lino_teclado.c/.h` y se reemplazó el `lv_keyboard` del diálogo Nuevo evento por
  `kt_crear`/`kt_set_campo`; `kt_liberar` limpia el estado al cerrar el diálogo. En el PW3 se
  abrió Calendario → Nuevo evento, se escribieron `F`, `E` y espacio con toques reales (`Fe `),
  se cambió a la capa 123 y se volvió con ABC; se cerró la ventana sin guardar y Lino siguió
  vivo. En el arnés se enviaron eventos de la botonera y el campo recibió `ERR `.

- **Iconos del dock con las aplicaciones actuales (22 dic 2026):** build de **1.005.056
  bytes**, md5 `933a57b1cf761d6d5459252fd2d9ba69`. Se sustituyó el pictograma genérico de
  Bible Study Hub por `li_biblia` (logotipo actual de BSH: hexágono, libro y cruz, a partir de
  su `logo.svg`) y se actualizó `li_folio` con el logotipo actual de Folio (cuaderno, F y
  pluma, a partir de su `folio_icon.svg`; trazos convertidos a `path`/`rect` para
  `lino_svg.py`). Se generan 23 iconos A8. **Arnés:** Inicio y hoja Reasignar muestran ambos
  iconos nuevos. **PW3:** Inicio con el fondo amanecer muestra el hexágono de BSH y el
  cuaderno de Folio en el dock. Capturas `71_fase8_pw3_dock_iconos_apps.png`,
  `72_fase8_host_dock_iconos_apps.png` y `73_fase8_host_reasignar_iconos_apps.png`.

- **Menú contextual flotante del dock (22 dic 2026):** build de **1.005.472 bytes**, md5
  `ec522e0f75049bf79f0012c977723521`. El menú de pulsación larga deja de ser una hoja inferior:
  se dibuja como tarjeta flotante (640 px de ancho; 900 en Reasignar) alineada junto al icono
  pulsado y justo encima del dock, con sombra y borde. Altura adaptativa según las acciones
  disponibles. Un evento `CLICKED` en la capa de fondo cierra la tarjeta solo si el objetivo
  es el propio fondo; pulsar un botón interior no la cierra. **Arnés:** tocar en 60,360 cerró
  el menú (la etiqueta Mover desapareció); se reabrió y se completaron Mover, Reasignar,
  Quitar y Cancelar sin regresiones. **PW3:** pulsación larga real en Bible Study Hub abrió
  la tarjeta flotante con sus cinco acciones; toque real fuera (900,300) la cerró y devolvió
  el Inicio con el fondo amanecer. Capturas `74_fase9_pw3_menu_dock_flotante.png` …
  `79_fase9_host_menu_dock_cerrado.png`.

- **Add-ons: fases 1–2 (22 dic 2026):** build de **1.011.088 bytes**, md5
  `6a74788295402cbe35710b2d39fabc79`; `lino.sh`
  `291281e18c772c17bfcfaf8d5716cfd2`; `lino_apps.py`
  `07ea2500fce148e612cbff6e18498c55`; `lino_apps_validar.py`
  `7f4a53b30e4f2b0b6ff942e27e56c96f`. `lino_apps.py` escanea `/mnt/us/lino/apps/*` con las
  reglas de `lino_apps_validar.py`, convierte iconos PNG a A8 (160×240 y mini 56×56), genera
  `cache/apps/manifest.tsv` y un `lanzar_<id>.sh` con entorno `LINO_APP_*`; `lino_apps.c/.h`
  los carga. El cajón muestra primero los add-ons (contador `1 add-ons · 9 lanzadores`) y
  Ajustes → Aplicaciones añade la lista con icono, nombre, versión, resumen y «Toca para
  abrir». Al tocar, el dibujo escribe `app:<id>` y sale 42; `lino.sh` valida el id contra la
  caché, ejecuta el lanzador sin reactivar Amazon (sigue `T`) y registra la salida en
  `logs/apps/<id>.log`; después reescanea y relanza Lino. **Arnés:** 18 pruebas
  (contrato+escáner), cajón y Ajustes → Aplicaciones con `hola`. **PW3:** `hola` apareció en
  cajón y Ajustes; al tocarla se registraron `addon solicitado: hola`, salida 0 y «Hola desde
  hola (api 1)» en su log; volvió Lino con PID nuevo. Con un binario temporal que duerme 8 s
  se comprobó Lino ausente y `awesome` en `T`, sin repintado de Amazon. El validador ahora
  mira los bits de ejecución POSIX porque `os.access(X_OK)` daba falso en el FUSE de
  `/mnt/us`. El add-on temporal se borró y la caché quedó con `addons: 0 apps`. Capturas
  `80_fase10_pw3_cajon_addon.png` … `84_fase10_host_ajustes_apps.png`. Pendientes: SDK
  gráfico, apps reales, toggle UI de `.disabled`, dock/acciones/widgets.

- **Add-ons: Fase 3 — SDK gráfico y Calculadora (22 dic 2026):** `sdk/runtime/lino_app.c`
  monta LVGL, `kindle_pantalla`, el táctil con cola de toques (lector basado en `main.c`), la
  cabecera con Atrás y el bucle de eventos; `sdk/runtime/lino_ui.c` carga Inter desde
  `/mnt/us/lino` y ofrece tema, textos y botones; se copiaron `kindle_pantalla` y
  `lino_teclado` al SDK. `sdk/construir_addon.py` compila `src/*.c` + runtime contra
  `obj/liblvgl.a` y valida el paquete. **Calculadora 0.1.0** está en el repo hermano
  `C:\code projects\lino-apps\calculadora` (código, icono PNG 512×512 propio, manifiesto y
  binario ARM estático de **811.112 bytes**); instalada en `/mnt/us/lino/apps/calculadora`.
  La interfaz usa tarjeta de lectura (expresión + número grande), botones C/Borrar/%/÷/×/−/+/0–9/./=
  y los modos claro, borde y negro. **PW3:** pruebas táctiles reales
  `12 + 34 = 46`, `7 × 8 = 56`, `1.5 + 2.25 = 3.75`, `1 ÷ 0 = Error`, `50 % = 0.5`,
  `123`→Borrar=`12`; Atrás vuelve a Lino. **Fix `lino.sh`:** los add-ons ya no pasan por el
  watchdog de procesos nuevos (confundía kworkers/dropbear y bloqueaba el retorno tras cerrar
  Calculadora); el lanzador hace `exec` y el `wait` del supervisor espera a la app.
  `lino.sh` final md5 `5a89530de5209052d8fa139a7fc0e018`. Capturas `85`…`92`. Después se
  añadieron KindlePad y Archivos en la Fase 4 (siguiente viñeta).

- **Add-ons: Fase 4 — KindlePad y Archivos (22 dic 2026):** dos repositorios independientes.
  **KindlePad 0.1.0** (`C:\code projects\lino-apps\kindlepad`, commit `6679253`; binario
  830.576 bytes md5 `785c52b85526b14f319a89a2cedc810f`): icono PNG propio; lista de notas, editor
  multilínea con el teclado BSH-LVGL y autoguardado atómico en
  `data/apps/kindlepad/notes/nota_<época>.txt`; botones Nueva nota, Volver y Guardar.
  `Atrás` sale a Lino (cada cambio ya está guardado); vaciar el texto de una nota existente
  elimina su archivo. **PW3:** tecleó `Hola`, Enter y `Mundo` con toques reales; el archivo
  existió antes de Guardar; la lista mostró «1 nota»; reabrir mostró el texto; tras salir y
  relanzar la nota persistió; la nota de prueba se borró al final.
  **Archivos 0.1.0** (`C:\code projects\lino-apps\archivos`, commit `cb10f0f`; binario
  823.064 bytes md5 `36da177e73974a9097121a4957e9891e`): icono propio, explorador de solo
  lectura con inicio en `/mnt/us`, orden carpetas→archivos, botón Subir con límite en la raíz,
  ficha de archivo con tamaño exacto, fecha y ruta. **PW3:** `/mnt/us` → `documents` → `lino`;
  ficha de `Inter-Bold.ttf` (410.6 KB, 420.428 bytes, 21/12/2026 11:49:30, ruta completa);
  Volver y Subir repetido hasta la raíz. No se modificó ningún archivo. **PW3 final:** los tres
  add-ons instalados; cajón `addons: 3 apps` (Archivos, Calculadora, KindlePad); Lino en
  Inicio, FL=13, PS=0. Capturas `93`…`101`. Sin cambios en binario Lino ni `lino.sh`.

- **KindlePad 0.2.0 — bloc de notas tipo Notepad (22 dic 2026):** revisión de KindlePad,
  commit `ab24366`, binario **846.120 bytes** md5 `9627751a3149388e39c48b254ea393d1`. Sustituye
  la lista de notas por un editor directo con barra **Nuevo / Abrir / Guardar / Guardar como /
  Editar**, nombre y estado (`Sin cambios` / `Modificado`), teclado BSH-LVGL. **Abrir** recorre
  `/mnt/us` desde `/mnt/us/documents`, muestra cualquier archivo y lo abre si es texto (UTF-8,
  Latin-1, UTF-16 con BOM; rechaza binarios). **Guardar como** usa un campo de ruta completo
  con el mismo teclado, extensión libre (`.txt`, `.json`, `.xml`, `.sh`, …), escritura UTF-8
  atómica. **Editar** incluye Deshacer, Rehacer, Cortar, Copiar, Pegar, Seleccionar todo, Borrar
  todo e Insertar fecha y hora; la selección se hace arrastrando sobre el editor o con
  Seleccionar todo. Atrás y Nuevo piden confirmación con cambios sin guardar. SDK: nuevo hook
  `lino_app_al_atras()` y `lino_ui_boton_f()`. **PW3:** abrió `prueba.json`, `prueba.xml`,
  `script.sh`, `notas.txt` y `utf16.txt`; `binario.bin` se rechazó con aviso visible; se
  cambió `notas.txt` a `notas.json` desde Guardar como y se guardó; tras cerrar el diálogo el
  teclado volvió al documento (se tecleó `X` y se guardó); deshacer devolvió a «Sin cambios»;
  seleccionar todo/copiar/borrar todo/pegar restauró el texto; Nuevo y Atrás mostraron el
  diálogo de cambios sin guardar. Los archivos temporales se borraron y el PW3 quedó con Lino
  en Inicio, FL=13, PS=0. Capturas `102`…`114`.

- **KindlePad 0.3.0 — hasta 2 MiB en páginas de 8 KiB (23 dic 2026):** repo
  `lino-apps/kindlepad`, commit `64fa533`, binario **852.752 bytes** md5
  `67c2e590a6c805ca97eee29d872645ae`. Límite duro de **2.097.152 bytes**; un archivo mayor se
  rechaza con aviso (no se trunca) y una edición que supere el límite se revierte con
  «Límite de 2 MiB alcanzado». La barrera se valida en bytes UTF-8 (no solo el `max_length`
  de LVGL, que cuenta caracteres). El texto se reparte al abrir en páginas de unos **8 KiB**
  (~≤400 páginas) sin partir caracteres; la barra muestra **Página X de Y** y botones
  **Ir a**, **Anterior**, **Siguiente**. Las páginas de 64 KiB tardaban minutos en LVGL; con
  8 KiB la carga del archivo de 2 MiB tarda unos segundos. **Deshacer/Rehacer solo afectan a
  la página actual** (24 niveles y 4 MiB de presupuesto; se limpian al cambiar de página);
  las demás ediciones se conservan en memoria y `Guardar` concatena todas las páginas. En
  *Editar* se renombra a **Borrar página**. **PW3 (23 dic):** `exacto_2m.txt` 2.097.152 B →
  **259 páginas**, `grande.txt` 2.000.000 B → **247**; con el archivo exacto cargado, teclear
  una letra la revirtió y mostró «Límite de 2 MiB alcanzado»; `exceso_2m.txt` 2.097.153 B fue
  rechazado («El archivo supera el límite de 2 MiB»); en `grande.txt` se editó la página 1,
  se pasó a la 2 y Deshacer mostró «Nada que deshacer en esta página»; al volver y guardar,
  el archivo remoto pasó a 2.000.001 bytes con el md5 esperado; **Ir a** llevó de la página
  1 a la **247 de 247**. Los archivos temporales se borraron. Capturas `118`…`124`.
- **Salida de Lino a la biblioteca — restauración limpia (23 dic 2026):** el fallo se
  reprodujo al pulsar *Ajustes → Salir a la biblioteca*: la franja superior conservaba restos
  de Lino (hora duplicada y trama) y la biblioteca no respondía a los toques. La copia de
  framebuffer se tomaba en `kp_crear()` **después** de que `lino.sh` ocultara la barra de
  estado y parara awesome, así que estaba a medias. Ahora `lino.sh` guarda `/dev/fb0` en
  `/tmp/lino_fb_entrada.raw` antes de `pausar_interfaz` y exporta `LINO_FB_ENTRADA`;
  `kindle_pantalla.c` carga esa copia y `kp_cerrar()` llama `kp_esperar()` para que el GC16
  termine antes de reanudar la UI. **Binario Lino 1.011.296 bytes md5
  `fe3e9f9f9865abf04bcc48c46d1a786d`; `lino.sh` 9.307 bytes md5
  `582edb3f4a6c9f970d2d88f27fa144b7`.** Tras salir, captura `116` limpia y el toque en el menú
  superior de la biblioteca lo abrió (captura `117`); `awesome`, `JunoStatusBarDriver` y `cvm`
  quedaron en estado S. Durante el diagnóstico se reinició el framework por error: produjo
  un diálogo «Collecting Debug Info» de KPPMainAppV2 y el PW3 hubo que apagarlo a mano; se
  recuperó limpio. Capturas `115`…`117` y `125`.

- **Fase 5 — dock, acciones, widget de notas y cuarentena (23 dic 2026):** manifiesto
  opcional `actions` (≤4 `Etiqueta|clave`) y `widget` (`notas`); `manifest.tsv` añade dos
  columnas y `lino_apps.c` lee 13 (compatible con las 11 antiguas). **Reasignar** ofrece los
  add-ons con su icono mini como `app:<id>`; persiste en `config/accesos.tsv`. La tarjeta de
  pulsación larga muestra las acciones del add-on; al elegir una se escriben dos líneas en
  `/tmp/lino_lanzar`, `lino.sh` valida la clave y la pasa como `LINO_APP_ACTION`. Lino dibuja
  el widget de notas de Inicio a partir de `data/apps/<id>/widget.tsv` (solo lectura; tipo
  `notas`, título, ≤3 líneas y pie), pulsando abre el add-on. Si el add-on declara widget y
  aún no hay archivo se muestra «Sin notas guardadas». `lino.sh` cuenta las salidas con error
  en `data/apps/<id>/fallos`; tres consecutivas escriben `cuarentena` (epoch +300 s) y las
  peticiones se omiten con «addon en cuarentena, no se lanza»; una salida 0 lo limpia.
  **KindlePad 0.4.0** (commit `34bd95c`, binario 854.384 bytes md5
  `d9f62f0c9e931df7be372ada3a3a0de6`) declara dos acciones y `widget notas`, abre el selector
  con `LINO_APP_ACTION=abrir` y escribe `widget.tsv` atómicamente al abrir o guardar.
  **PW3:** el widget existió vacío y luego mostró `demo.txt` y sus tres líneas; tras borrar la
  página, escribir `Hola` y guardar mostró `Hola`. Reasigné el primer hueco a KindlePad y
  persistió; el menú mostró **Nueva nota** y **Abrir archivo**, y éste abrió KindlePad en el
  selector. El add-on temporal `prueba-falla` (que devuelve 1) se lanzó tres veces: Lino
  volvió cada vez, `fallos=3` y `cuarentena`; el cuarto intento se bloqueó y Lino volvió a
  iniciar. Después se borraron el add-on temporal y la demo, se restauró el dock original y se
  quitó el `widget.tsv` de prueba: el escáner volvió a `addons: 3 apps` y el PW3 quedó en la
  biblioteca de stock limpia, `FL=13`, `PS=0`. **Hashes actuales:** Lino 1.016.976 bytes md5
  `ba9872dab9727f42e6061ff136e48aab`; `lino.sh` 11.306 bytes md5
  `788259939f847fcb3b08f9a6de64b7ca`; `lino_apps.py` md5
  `c643ee89ba68b5d518fab1a25bbfd6c1`; `lino_apps_validar.py` md5
  `f9b9bb2e961ef02042851447c9d616a6`. Capturas `126`…`134`.

Capturas reales del PW3 en `docs/capturas/01_inicio.png` … `29_fase1_pw3_panel_brillo.png`,
`38_fase3_pw3_inicio_dock.png` … `47_fase3_pw3_bsh.png`,
`48_fase4_pw3_cajon_lanzadores.png` … `50_fase4_pw3_folio_vuelve_lino.png`,
`51_fase5_pw3_gambatte_abierto.png` … `53_fase5_pw3_folio_vuelve_lino.png`, las capturas del
arnés `54_fase6_host_inicio_limpio.png` … `59_fase6_host_reposo_con_fondo.png` y las del PW3
`60_fase6_pw3_inicio_limpio.png` … `65_fase6_pw3_inicio_geometria.png`,
`66_fase7_pw3_teclado_evento.png` … `70_fase7_host_teclado_escrito.png`, las del dock de apps
`71_fase8_pw3_dock_iconos_apps.png` … `73_fase8_host_reasignar_iconos_apps.png`, las del menú
flotante `74_fase9_pw3_menu_dock_flotante.png` … `79_fase9_host_menu_dock_cerrado.png` y las de
add-ons `80_fase10_pw3_cajon_addon.png` … `84_fase10_host_ajustes_apps.png`, y las de
Calculadora `85_fase11_pw3_cajon_calculadora.png` … `92_fase11_pw3_calculadora_borrar.png`,
y las de Fase 4 `93_fase12_pw3_cajon_tres_addons.png` … `101_fase12_pw3_archivos_detalle.png`,
y la revisión KindlePad 0.2 `102_fase13_pw3_kindlepad_editor_inicial.png` …
`114_fase13_pw3_kindlepad_nuevo_tras_descartar.png`, y la revisión 0.3 + salida de Lino
`115_fase14_stock_sucia_antes.png` … `125_fase14_stock_final_limpia.png`, y la Fase 5
`126_fase15_pw3_inicio_widget.png` … `134_fase15_stock_final_limpio.png`;
capturas del arnés de
Fase 2 en `docs/capturas/30_fase2_…` … `36_fase2_organizar.png`.
Los renders de escritorio (`host_*.png`) se hicieron con el arnés de host durante el
prototipo; no forman parte del binario.

## Límites conocidos y próximos pasos

- **Sin arranque automático.** No hay todavía gancho de inicio; la biblioteca de Amazon sigue
  siendo la vía de recuperación.
- **Reposo/despertar, Reposo y Wi-Fi real sin validar en aparato.** Están implementados, pero
  no se probaron para no dejar el Kindle sin conexión o dormido durante las pruebas.
- **Solo PW3 probado con táctil.** PW4/K4 y la cruceta no se han validado; K4 no tiene táctil.
- **Fondos personalizados / nueva disposición del dock:** validados en el PW3 para Inicio y
  Agenda, Ajustes, cambio/borrado de fondo y persistencia. El screensaver con imagen se probó
  con `lino_dormir(1)` en el arnés; falta verlo durante un reposo físico real. Las imágenes
  de Inicio se aclaran automáticamente: fondos muy oscuros o con mucho contraste pueden perder
  detalle.
- **Integración de apps parcial:** el cajón lista los lanzadores de Documentos mediante un
  manifiesto de comando extraído y lanzadores propios generados; solo `KindleForge.sh` (un
  instalador con lógica compleja) conserva su script como perfil de compatibilidad. Probados
  de ida y vuelta: Folio Text Editor, Bible Study Hub y GambatteK2. Quedan por validar
  individualmente BSH Text Editor, BibleStudyHub táctil, Consola, LVGL Consola, KOReader ASAP
  y KindleForge. Los launchers sin `# DontUseFBInk` (como `toggle-ads.sh`, que reinicia el
  Kindle) no se listan como aplicaciones. El dock mantiene su catálogo de accesos y
  «Documentos del Kindle» como salida a la biblioteca de Amazon.
- **Mini-apps add-on — fases 0–5 hechas:** contrato `api = 1` en [`MINI_APPS.md`](MINI_APPS.md),
  SDK gráfico en `sdk/runtime`, escáner/validador/registro, lanzamiento `app:<id>` con retorno
  desde el cajón y Ajustes → Aplicaciones. **Archivos**, **Calculadora** y **KindlePad 0.4**
  están instaladas y probadas en el PW3. El dock admite add-ons como `app:<id>` y persiste;
  las acciones del manifiesto pasan por `LINO_APP_ACTION`; el widget de notas lee
  `widget.tsv`; una app con 3 salidas con error seguidas entra en cuarentena 300 s. El
  habilitar/deshabilitar se hace por ahora con `.disabled`; no hay toggle en la UI. KindlePad
  es un editor de texto plano paginado de hasta 2 MiB con confirmación de cambios;
  Deshacer/Rehacer se limita a la página actual. Archivos es de solo lectura. El runtime del
  SDK es táctil y de una pantalla; no cubre powerd/reposo ni cruceta K4. Calendario, Ajustes y
  Acerca de Lino siguen compilados dentro de `lino.c` y no se migran en esta ruta. La salida a
  Amazon restaura la copia previa al pausado y espera al GC16; la biblioteca vuelve limpia y
  responde.
- **Notificaciones simples:** archivo TSV local, máximo tres visibles, sin listener del
  sistema ni historial.
- **Sin animaciones:** las transiciones son refrescos completos para evitar fantasmas en tinta.

Ideas para las siguientes iteraciones: pulir jerarquía/espaciados e iconografía; pantalla de
bloqueo y flujo de suspensión; panel de apps; más destinos en el supervisor; API de
notificaciones; ajustes de sistema; y, cuando sea estable, sustituir el arranque con una vía
de recuperación segura.
