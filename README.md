# Lino

**Lino** es una interfaz de inicio nativa para Kindle, escrita en C sobre LVGL 9.6 y pensada
para pantallas de tinta electrónica. No es un tema ni un plugin de KOReader: dibuja su propia
experiencia de tableta, con reloj, accesos directos, panel deslizable de notificaciones y
ajustes rápidos.

> **Nombre inicial:** Lino es el nombre provisional del proyecto hasta que se decida uno
> definitivo. Estado actual: **0.8**, funcionando en un Kindle PW3.

![Inicio de Lino en un Kindle PW3](docs/capturas/01_inicio.png)

## Qué ofrece

- **Inicio tipo tableta:** reloj grande, fecha en español y saludo; **widget de Bible Study Hub**
  siempre visible; una zona central despejada; y un **dock inferior con hasta cinco accesos
  directos**.
- **Accesos directos editables:** por defecto, Bible Study Hub, Folio Text Editor, Documentos
  del Kindle y Calendario. Mantén pulsado un icono para abrir su **menú contextual flotante**:
  una tarjeta junto al icono, por encima del dock, con acción dinámica de la app, **Quitar**,
  **Mover**, **Reasignar** y **Cancelar**. Ya no es una hoja deslizable desde abajo. Tocar
  fuera de la tarjeta también la cierra. Al quitar uno, los restantes se recentran
  horizontalmente. La lista se guarda en `/mnt/us/lino/config/accesos.tsv` (sin archivo se
  usan los cuatro accesos iniciales).
- **Dock ampliado y pie limpio:** los iconos del dock miden ahora 124 px (un 20 % más que
  104 px) y su glifo se escala un 20 %; la fila se reparte a lo ancho del pie. Los dos puntos
  del indicador de página se colocan **encima de los iconos** en Inicio. En Inicio se ocultan
  la versión de Lino y la ayuda «Desliza arriba…», pero **Organizar** sigue disponible en las
  dos páginas (en Inicio, encima del dock).
- **Fondos personalizados:** se puede elegir una imagen de fondo que se aplica a **las dos
  páginas de Inicio** y otra para la pantalla de suspensión. El usuario deja sus propias
  imágenes (PNG, JPG, WEBP, BMP, GIF, TIFF) en `/mnt/us/lino/fondos/` para Inicio y en
  `/mnt/us/lino/fondos/reposo/` para el screensaver. En **Ajustes → Fondo de pantalla** y
  **Ajustes → Imagen de reposo** aparecen miniaturas y la opción «Sin imagen». La elección se
  guarda en `/mnt/us/lino/config/fondos.tsv`.
  - Las imágenes de Inicio se recortan a 1072×1448, pasan a escala de grises y se aclaran
    automáticamente para no tapar el reloj, los textos ni los iconos.
  - Las de reposo se muestran a contraste completo detrás de una tarjeta blanca con reloj,
    fecha y la indicación de encendido. Sin imagen seleccionada se mantiene la pantalla blanca.
  - El escaneo lo hace `lino_fondos.py` con Pillow al arrancar Lino (y tras volver de una app);
    las .l8 y las miniaturas quedan en `/mnt/us/lino/cache/fondos/`. Hay un set de ejemplo en
    [`fondos_ejemplo/`](fondos_ejemplo/).
- **Dos páginas de inicio:** Inicio y **Agenda**, a la que se llega deslizando a la izquierda.
  Al pie: indicador de páginas, ayuda contextual y **Organizar**.
- **Mini-apps add-on (fases 0–5):** contrato `api = 1` y SDK gráfico en `sdk/` para apps
  separadas con su propio binario, repositorio e icono. El escáner `lino_apps.py` valida
  `/mnt/us/lino/apps/<id>/`, genera iconos A8 y lanzadores; Lino las lista primero en el
  cajón y en **Ajustes → Aplicaciones**. Al tocar una, Lino sale con 42, el supervisor la
  ejecuta manteniendo Amazon en pausa y al salir reescanea y vuelve a Lino. En el PW3 están
  instaladas **Archivos** (explorador de solo lectura), **Calculadora** y **KindlePad 0.4**
  (editor de texto plano tipo Notepad: archivos de hasta 2 MiB en páginas, con extensión libre,
  acciones rápidas en el dock y widget de notas). Un add-on puede ocupar un hueco del dock
  como `app:<id>`, ofrecer acciones y alimentar un widget de solo lectura; una app que falla
  tres veces seguidas entra en cuarentena temporal.
- **Gestos:** deslizar a izquierda/derecha cambia de página; deslizar hacia arriba desde la
  parte inferior abre el cajón de aplicaciones; tocar o deslizar hacia abajo desde la barra
  superior abre el panel de control.
- **Cajón de aplicaciones = lanzadores de Documentos:** al arrancar, Lino escanea los `.sh` de
  `/mnt/us/documents` con `# Name:` y `# DontUseFBInk` y **solo extrae su información**: nombre,
  icono PNG (`# Icon:`) y la orden/directorio que contienen. No ejecuta el `.sh` original.
  Excluye `Lino.sh` y utilidades sin esa marca (como `toggle-ads.sh`). Muestra **como máximo
  5 iconos por fila**, con el icono real convertido a tinta y escalado a 160×240 (genérico si
  el launcher no trae icono). En el PW3 lista nueve entradas: **Bible Study Hub** (de
  `BSH-LVGL.sh`), **BSH Text Editor**, **Bible Study Hub** (de `BibleStudyHub.sh`), **Consola**,
  **Folio Text Editor**, **KindleForge**, **LVGL Consola**, **GambatteK2** y **KOReader ASAP**.
- **Lanzadores propios de Lino:** el escáner genera `cache/lanzadores/lanzar_XX.sh`, scripts
  mínimos con `/bin/sh`, `cd` y `exec` de la app extraída (por ejemplo, `Folio Text Editor` →
  `/mnt/us/folio-text-editor/start.sh --kual --asap`, o **GambatteK2** directamente a
  `/mnt/us/extensions/gambatte-k2/gambatte-k2-armel`). Así se evita la lógica frágil del `.sh`
  original. `KindleForge.sh` es un instalador con lógica compleja y conserva un perfil de
  compatibilidad con su script; el resto usa el lanzador propio.
- **Calendario:** app completa con rejilla mensual, navegación, selección de día, agenda y
  alta/baja de eventos. Incluye un widget en la página Agenda con tres tamaños (2×2, 4×2 y
  4×4); los eventos se guardan en `/mnt/us/lino/data/calendario.tsv`.
- **Widgets editables con toque largo (0.8):** mantén pulsado un widget (Bible Study Hub,
  Notas o Calendario) para abrir su menú flotante: **Eliminar del fondo**, **Mover**
  (izquierda/derecha/arriba/abajo en pasos de 48 u), **Cambiar tamaño** (Pequeño / Mediano /
  Grande) y **Cancelar**; tocar fuera cierra sin activar lo de abajo. **Organizar** (en Inicio
  y Agenda) permite quitar y restaurar cada widget. Tamaño, posición y visibilidad se guardan
  al instante en `/mnt/us/lino/config/inicio.tsv` (formato v2 con
  `pagina<TAB>widget<TAB>variante<TAB>x<TAB>y<TAB>visible`; sigue leyendo el formato antiguo
  de 3 columnas).
- **Teclado general de BSH-LVGL:** el diálogo de Nuevo evento usa el mismo teclado en pantalla
  de BSH-LVGL, portado como módulo reutilizable `lino_teclado.c/.h`: QWERTY español con ñ,
  mayúsculas automáticas al empezar frase, bloqueo de mayúsculas, capas **123** y **#+=**,
  variantes acentuadas al mantener una letra, borrado sostenido y espacio inteligente.
  Sustituye al teclado genérico `lv_keyboard` de LVGL; su API (`kt_crear`, `kt_set_campo`,
  `kt_liberar`) queda disponible para cualquier otra entrada de texto de las apps de Lino.
  Hoy las entradas de texto de la interfaz son el título de Nuevo evento y los
  diálogos de **Puerto SSH** y **Archivo de claves** de Ajustes de red.
- **Panel deslizable:** se abre tocando la barra superior o deslizando hacia abajo desde ella.
  - Wi-Fi, Luz, Reposo y Refrescar. Luz alterna entre apagado y el último brillo usado.
  - **Brillo de 0 a 24** (`flIntensity`): deslizador continuo y botones **−** / **+** que
    cambian de uno en uno; la etiqueta muestra el valor exacto y su rango.
  - Notificaciones: borrar una o **Borrar todo**.
  - Engranaje para Ajustes y botón **Cerrar**.
- **Notificaciones locales:** se leen de `/mnt/us/lino/data/notificaciones.tsv`
  (`hora<TAB>título<TAB>texto`, una por línea). Si no existe, Lino muestra una bienvenida.
- **Ajustes, Acerca de Lino y ajustes de red.** Los Ajustes incluyen ahora
  **Ajustes de red**: Wi-Fi activar/desactivar, dirección IP asignada a `wlan0`
  (en vivo) y el **servidor SSH autónomo**: Lino arranca al inicio su propio
  dropbear (`/mnt/us/koreader/dropbear`, puerto 2222, claves en
  `/mnt/us/koreader/settings/SSH/authorized_keys`), lo vigila cada 3 s y lo
  relanza solo si deja de escuchar; la fila «Servidor SSH» lo activa o lo
  detiene al tocarla. El servidor es personalizable desde **Ajustes de red**:
  puerto TCP (1-65535, con su hueco en el cortafuegos), «Iniciar SSH con
  Lino» (arranque automático), «Sin comprobación de contraseña» (opción `-n` de
  dropbear: desactiva la comprobación de contraseña; es peligroso) y «Archivo de claves»
  (ruta completa de `authorized_keys`, que se pasa a dropbear con `-D`; vacío
  = ruta automática). Las opciones se guardan en `config/red.tsv` (`ssh`,
  `ssh_auto`, `ssh_puerto`, `ssh_sin_contrasena`, `ssh_clave`). Los intentos
  y resultados quedan en `logs/ssh.log`. Al arrancar, si el dropbear que escucha no
  usa la configuración actual (puerto, `-n` o carpeta de claves), Lino lo reinicia.
  Así el acceso SSH por red se gestiona desde Lino sin depender de abrir otra app.
- **Diseño 0.7 (Lino y add-ons):** fondos casi blancos (`NUBE`/`PULSO` claros) en lugar de
  grises, bordes de tarjetas, botones, filas y azulejos delimitados con líneas oscuras
  (`LINEA`), y tipografía **Inter Bold** dos puntos más grande que antes en toda la interfaz
  (Lino y el tema del SDK que usan Archivos, Calculadora, KindlePad, Pong y Galaga).
- **Actualizar Lino desde GitHub:** en **Ajustes → Actualizar Lino** se busca la última versión
  publicada en `github.com/Lmart89/lino`, se descarga `lino.tar.gz` y se instalan el binario,
  `lino.sh`, los escáneres y las fuentes. Luego se reinicia Lino sin devolver la pantalla a
  Amazon (código de salida 43). El script `lino_actualizar.py` hace la descarga y escribe el
  estado en `/mnt/us/lino/data/actualizar/estado.tsv`; la interfaz solo lo lee.
- **Pantalla de reposo** propia (ya conectada a `powerd`, pendiente de validar en el PW3).
- **Lanzamiento y vuelta a Lino:** al tocar una app del cajón, Lino pide
  `launcher:/mnt/us/lino/cache/lanzadores/lanzar_XX.sh` y sale con código 42. `lino.sh` valida
  la ruta, **reactiva la interfaz normal de Amazon antes de arrancar la app** (las apps GTK/X11
  como GambatteK2 necesitan Xorg/awesome activos y `DISPLAY=:0.0`), ejecuta el lanzador propio
  y espera a que la app cierre. Si el lanzador se desprende de su app, un watchdog vigila los
  procesos nuevos y el estado de `awesome`. Al terminar vuelve a pausar Amazon y relanza Lino.
  **Documentos del Kindle** (acceso del dock) sigue saliendo a la biblioteca de Amazon.
- **Lanzador de biblioteca:** `Lino.sh` es un scriptlet de shell con su propio icono; en el PW3
  aparece como tarjeta **Lino** en «Desde tu biblioteca» de la pantalla de Inicio.

![Panel de control y notificaciones](docs/capturas/02_panel.png)

Más capturas en [`docs/capturas/`](docs/capturas/).

## Cómo se arma

Requisitos:

- Python 3 con Pillow (`pip install pillow`).
- [Zig](https://ziglang.org/) en el `PATH` (probado con Zig 0.17.1; también se puede indicar
  con la variable `ZIG`).
- Código fuente de **LVGL 9.6.0**, descargado en `terceros/lvgl-9.6.0`:

  ```sh
  git clone --depth 1 --branch v9.6.0 https://github.com/lvgl/lvgl.git terceros/lvgl-9.6.0
  ```

  Si ya lo tienes en otra ruta, indícala con la variable `LVGL`.

```sh
python armar.py
```

El resultado queda en `salida/`. El runtime completo se instala en su propia carpeta
**`/mnt/us/lino/`**, separado de `/mnt/us/lvglprueba/` y del resto de pruebas nativas:

| Archivo | Uso |
| --- | --- |
| `salida/lino/lino` | Binario ARMv7 estático para PW3/PW4/K4 (probado en PW3) |
| `salida/lino/lino.sh` | Supervisor de sesión: pausa Amazon, lanza Lino, ejecuta y vigila los launchers de Documentos y restaura al salir |
| `salida/lino/lino_lanzadores.py` | Escáner Python/Pillow de lanzadores e iconos → `cache/lanzadores/manifest.tsv` |
| `salida/lino/lino_fondos.py` | Escáner de fondos y screensaver del usuario → `cache/fondos/manifest.tsv` |
| `salida/lino/lino_actualizar.py` | Busca, descarga e instala versiones nuevas desde GitHub |
| `salida/lino/Inter-*.ttf` | Fuentes Inter que Lino carga al arrancar |
| `salida/documents/Lino.sh` | Lanzador de biblioteca **Lino Inicio** con el icono de Lino incrustado |

`armar.py` genera `lv_conf.h` y compila LVGL solo la primera vez; después reutiliza `obj/` y
solo recompila lo que haya cambiado. No usa SQLite ni KOReader.

Para publicar una versión y que el botón **Actualizar Lino** la encuentre:

```sh
python publicar.py
```

Compila Lino, empaqueta el runtime en `salida/lino.tar.gz` y crea la versión `v<LINO_VERSION>`
en GitHub con `gh` (requiere GitHub CLI con sesión iniciada). Sube el paquete aunque el
trabajo local no esté confirmado en git; conviene confirmarlo y subirlo antes.

## Instalación en un Kindle con acceso a shell

Con el Kindle por SSH/SCP (por ejemplo en `192.168.1.3:2222`):

```sh
ssh root@KINDLE 'mkdir -p /mnt/us/lino/data /mnt/us/lino/config /mnt/us/lino/apps /mnt/us/lino/logs'
scp salida/lino/lino salida/lino/lino.sh salida/lino/lino_lanzadores.py \
    salida/lino/lino_fondos.py salida/lino/Inter-*.ttf root@KINDLE:/mnt/us/lino/
scp salida/documents/Lino.sh root@KINDLE:/mnt/us/documents/
```

Luego abre **Inicio** en la biblioteca del Kindle: la tarjeta **Lino** aparece en «Desde tu
biblioteca». Al tocarla se ejecuta `/mnt/us/lino/lino.sh` y se abre Lino. Si ya tenías la
biblioteca abierta, refresca el inicio (o reinicia la interfaz) para ver el icono.

Para lanzarlo a mano: `cd /mnt/us/lino && ./lino.sh`. Los datos de Lino viven en
`/mnt/us/lino/data/` (notificaciones y calendario), la configuración en
`/mnt/us/lino/config/` (`inicio.tsv`, `accesos.tsv` y `fondos.tsv`), las imágenes del usuario
en `/mnt/us/lino/fondos/` y `/mnt/us/lino/fondos/reposo/`, la caché de launchers en
`/mnt/us/lino/cache/lanzadores/`, la de fondos en `/mnt/us/lino/cache/fondos/` y los futuros
mini-apps/recursos en `/mnt/us/lino/apps/`.

El **widget y acceso Bible Study Hub** necesita que BSH-LVGL esté instalado en
`/mnt/us/lvglprueba/bshlvgl`; sin él, Lino funciona igual y avisa de que la app no está
disponible. Folio Text Editor se toma de `/mnt/us/folio-text-editor/` y se lanza con su
`start.sh --kual --asap`. **Documentos del Kindle** cierra Lino y devuelve la biblioteca de
Amazon.

## Cómo está hecho

- **Lenguaje:** C + LVGL 9.6, binario estático ARMv7 (musl). Sin Java, KOReader ni dependencias
  de la interfaz de Amazon.
- **Pantalla:** `kindle_pantalla.c` escribe en el framebuffer de 8 bits (`mxc_epdc_fb`) y usa
  refrescos parciales de tinta; las transiciones grandes hacen un refresco completo para
  evitar fantasmas.
- **Entrada:** lector propio de `evdev` con `EVIOCGRAB` para el táctil, cola de toques y grupo
  de teclado de LVGL para la cruceta.
- **Tipografía:** Inter Regular, SemiBold y Bold mediante Tiny TTF; licencia OFL en
  `fuentes/LICENSE-Inter.txt`.
- **Iconos:** SVG propios en `iconos/lino/` (incluidos los logotipos actuales de Bible Study
  Hub y Folio para el dock) y una selección de `iconos/ui/`; se convierten a máscaras A8 de
  LVGL en tiempo de compilación con `lino_svg.py`.
- **Sesión:** `lino.sh` pausa `awesome` y `JunoStatusBarDriver`, descarga splash/screensaver y
  lanza Lino. Un `trap EXIT` restaura siempre Amazon. El código de salida 42 encadena Lino →
  BSH-LVGL o Folio → Lino sin devolver la pantalla a la biblioteca; tras cualquier app externa
  se vuelve a pausar la interfaz de Amazon antes de relanzar Lino.

La explicación detallada, las pruebas realizadas y los límites conocidos están en
[`docs/LINO.md`](docs/LINO.md). Para retomar el desarrollo con otras herramientas o agentes de
código hay una carpeta de traspaso técnica en [`docs/traspaso/`](docs/traspaso/README.md)
(arquitectura, interfaz, menús, generación, datos, add-ons y continuidad).

## Hacia una tableta Lino (v2)

El siguiente salto está planificado y diseñado en
[`docs/TABLET_V2.md`](docs/TABLET_V2.md): inicio con páginas deslizables, cajón de
aplicaciones, mini-apps integradas y widgets redimensionables (Calendario 2×2, 4×2 y 4×4;
Notas), con todo el estado en `/mnt/us/lino/`.

Bocetos de diseño: [Inicio](docs/diseno/01_inicio.png) ·
[Agenda con calendario](docs/diseno/02_agenda.png) ·
[Cajón de apps](docs/diseno/03_cajon_apps.png) ·
[Editar tamaño del widget](docs/diseno/04_organizar.png).

## Estado y próximos pasos

Build actual **Lino 0.8**: 1.068.640 bytes, md5 `d4676b976b8a070e274cc67a2ab8d214`.

**Verificado en el arnés de escritorio el 29 de diciembre de 2026 (0.8):** los modos `widgets`,
`keep_widgets` y `legacy` del arnés de host recorren el toque largo en Notas, Bible Study Hub
y una celda del Calendario (menú principal, Mover con reanclaje, Cambiar tamaño, Eliminar del
fondo), la restauración desde Organizar en Inicio y Añadir al fondo en Agenda, la supresión
del clic tras el toque largo, la persistencia de `inicio.tsv` entre reinicios y la lectura del
formato v1 de 3 columnas. Los modos `ui` y el flujo completo anterior siguen pasando. Falta
confirmarlo con toques físicos y refrescos de tinta en el PW3.

**Verificado en el PW3 el 28 de diciembre de 2026:** el diseño 0.7 (Inicio con tipografía
Inter Bold más grande y bordes oscuros) se ve correctamente en el dispositivo, y el servidor
SSH autónomo se probó matando el dropbear que escuchaba en el puerto 2222: Lino lo detectó y
lanzó su propio dropbear (`/tmp/lino_dropbear.pid`) en ~1,1 s sin intervención externa. Pista:
en el FUSE de `/mnt/us`, `access(X_OK)` devuelve `EACCES` aunque el archivo sea 0777; por eso
la gestión de SSH comprueba los bits de modo con `stat()`.

**Verificado en el arnés de escritorio el 29 de diciembre de 2026:** la personalización de
SSH en Ajustes de red muestra las siete filas y la tarjeta de clave pública; en el modo `ui`
se cambió el puerto a 2223 y se aplicó, «Sin comprobación de contraseña» pasó a
«Desactivada (peligro)», «Iniciar SSH con Lino» pasó a «No», y «Archivo de claves» abre su
diálogo, rechaza rutas que no terminan en `/authorized_keys` y acepta una ruta propia
(`/mnt/us/.ssh/authorized_keys`).

**Verificado en el PW3 el 29 de diciembre de 2026 (builds `fe3c605a…` y final
`48959748…`):** con la configuración en `/mnt/us/lino/config/red.tsv` aplicada por Lino al
arrancar y sesiones SSH sobre el dropbear de Lino:

- Puerto 2223 + `-n` + ruta propia `/mnt/us/.ssh/authorized_keys`: Lino detectó el dropbear
  anterior en 2222, lo detuvo, cerró las reglas de 2222, abrió las de 2223 y lanzó
  `./dropbear -E -R -p 2223 -P /tmp/lino_dropbear.pid -n -D /mnt/us/.ssh`; se entró por el
  puerto 2223 con la clave de esa carpeta nueva. `iptables -S` quedó con una sola regla
  INPUT `--dport 2223` y una OUTPUT `--sport 2223`.
- Matar el dropbear que escuchaba en 2223: Lino lo relanzó en ~1–2 s con los mismos
  argumentos (`-n -D /mnt/us/.ssh`) y sin duplicar reglas de cortafuegos.
- «Iniciar SSH con Lino» apagado (`ssh_auto 0`): al arrancar Lino con `deseo=0` no lanzó
  ningún dropbear nuevo; al restaurar `ssh_auto 1` y puerto 2222 volvió a lanzar
  `./dropbear -E -R -p 2222` sin `-n` ni `-D` y con solo las reglas de 2222.
- El primer arranque con el build `fe3c605a…` dejó las reglas viejas de 2222 al cambiar de
  puerto; se corrigió en `ssh_detener()` (guardar el puerto detectado antes de reescanear) y
  el build `48959748…` cerró 2222 y 2223 correctamente en las dos transiciones.
- El framebuffer del PW3 tras los reinicios muestra la pantalla de Inicio de Lino; quedó
  restaurado a puerto 2222, sin contraseña desactivada, sin clave propia y autostart activado.

Pendiente en el PW3: tocar físicamente los diálogos de Puerto SSH y Archivo de claves (su
lógica y su UI están probadas en el arnés de escritorio) y la persistencia tras un reinicio
del Kindle.

**Probado en el PC el 27 de diciembre de 2026 (sin PW3):** `lino_actualizar.py buscar`
contra GitHub real responde «Todavía no hay versiones publicadas en GitHub» (el repositorio aún
no tiene versiones). Con un servidor local que imita a GitHub se probaron: versión nueva
disponible, ya al día, error 404, descarga, validación del paquete (ignora rutas ajenas) e
instalación con permisos correctos. La página **Ajustes → Actualizar Lino** y el reinicio con
código de salida 43 compilan, pero no se han visto en el PW3.

**Verificado en el arnés de escritorio** el 22 de diciembre de 2026 (build 0.3):

- Inicio limpio: sin «Organizar», versión ni ayuda al pie; dock de iconos 124 px (glifo al
  120 %) repartido a lo ancho y los dos puntos encima. Agenda conserva su pie.
- Ajustes muestra **Fondo de pantalla** e **Imagen de reposo**. Se eligió una imagen desde
  las miniaturas, se aplicó en Inicio y Agenda, y se quitó con «Sin imagen».
- `lino_dormir(1)` mostró el screensaver elegido a pantalla completa con la tarjeta blanca de
  reloj/fecha; sin imagen mantiene la pantalla blanca anterior.
- Se repitieron las pruebas de lanzadores, dock y brillo del arnés: 9 lanzadores y 4 fondos
  cargados.

**Verificado en el PW3** el 22 de diciembre de 2026 (11:13–11:33):

- Inicio limpio con dock de 124 px, glifo al 120 %, etiquetas a 24 px y los dos puntos encima;
  Agenda conserva su pie con Organizar, ayuda y versión.
- En Ajustes aparecen Fondo de pantalla e Imagen de reposo con las miniaturas `amanecer`,
  `geometria` y `lago`. Se eligió `amanecer.png`, se vio el fondo en Inicio y Agenda, y se
  guardó en `config/fondos.tsv`.
- Se probó **Sin imagen** (vuelve al fondo blanco), se eligió `geometria.png`, se cambió de
  nuevo a `amanecer.png` y tras superar varios ciclos del temporizador de 20 s Lino siguió
  vivo. La selección de Inicio persiste al relanzar Lino.
- Se eligió `lago.png` como Imagen de reposo; la renderización del screensaver con imagen se
  validó en el arnés (no se forzó un reposo real durante las pruebas para no dejar el PW3
  dormido). El PW3 queda con `amanecer.png` de fondo y `lago.png` como screensaver elegido.
- **Corrección encontrada en la prueba física:** al cambiar de página desde Ajustes, los
  punteros globales `aj_wifi_val`/`aj_brillo_val` seguían apuntando a etiquetas de la página
  borrada; el temporizador de 20 s las actualizaba y Lino hacía segfault. Ahora `pagina_crear`
  los limpia siempre antes de construir otra página. Los selectores de fondos difieren además
  el cambio de página con `lv_async_call`, fuera del evento de toque.

**Teclado BSH-LVGL verificado en el PW3** el 22 de diciembre de 2026 (build de 1.001.888 bytes,
md5 `9b7d0f1f81e4e33be261586028b689f4`): se abrió Calendario → Nuevo evento y se vio el teclado
BSH-LVGL en lugar del teclado genérico. Con toques reales se escribieron `F`, `E` y espacio
(el campo mostró `Fe `, con mayúscula inicial automática y cambio a minúsculas); se abrió la
capa **123** con números/signos y se volvió con **ABC**; se cerró el diálogo sin guardar y no
quedó ningún evento de prueba. Lino siguió vivo tras cerrar.

**Iconos del dock con las apps actuales — verificado el 22 de diciembre de 2026** (build de
1.005.056 bytes, md5 `933a57b1cf761d6d5459252fd2d9ba69`): Inicio en el PW3 muestra el logotipo
actual de Bible Study Hub (hexágono, libro y cruz) y el de Folio Text Editor (cuaderno con F y
pluma) en el dock; el arnés comprobó también la hoja **Reasignar** con ambos iconos. Las
capturas están en `docs/capturas/71_fase8_pw3_dock_iconos_apps.png` y `72`/`73` del arnés.

**Menú flotante del dock — verificado el 22 de diciembre de 2026** (build de 1.005.472 bytes,
md5 `ec522e0f75049bf79f0012c977723521`): al mantener pulsado Bible Study Hub en el PW3 se abre
una tarjeta blanca con borde y sombra, junto al icono y por encima del dock; conserva las cinco
acciones (Continuar lectura, Quitar, Mover, Reasignar, Cancelar), con los submenús también en
tarjeta flotante. Un toque fuera (probado en 900,300) la cierra sin actuar sobre el fondo. El
arnés comprobó además que tocar fuera cierra, que los botones internos no cierran por burbujeo
y que Mover/Reasignar/Quitar siguen funcionando. Capturas: `74_fase9_pw3_menu_dock_flotante.png`
… `79_fase9_host_menu_dock_cerrado.png`.

**Fase 3 — SDK gráfico y Calculadora, verificada el 22 de diciembre de 2026:** `sdk/runtime`
incluye `lino_app.c` (pantalla, táctil, cabecera y bucle) y `lino_ui.c` (tema, fuentes Inter,
cajas, textos y botones), además de copias del driver de tinta y del teclado de BSH-LVGL;
`sdk/construir_addon.py` compila la app + runtime con `liblvgl.a` de Lino. La **Calculadora
0.1.0** vive en su repositorio hermano `C:\code projects\lino-apps\calculadora`, con
código, icono PNG propio y binario ARM de **811.112 bytes**. En el PW3 quedó instalada en
`/mnt/us/lino/apps/calculadora/`; se probó con toques reales: `12 + 34 = 46`, `7 × 8 = 56`,
`1.5 + 2.25 = 3.75`, `1 ÷ 0 = Error`, `50 % = 0.5`, `123` → Borrar = `12`, y Atrás volvió a
Lino con PID nuevo. Durante la prueba se corrigió `lino.sh`: el watchdog de procesos nuevos
confundía `kworker`/`dropbear` con la app y retrasaba el retorno; los add-ons ya no pasan por
ese watchdog (su lanzador hace `exec` y `wait` espera a la app). Capturas `85`…`92` en
`docs/capturas/`.

**Fase 4 — KindlePad y Archivos, verificada el 22 de diciembre de 2026:** dos repositorios
hermanos nuevos. **KindlePad 0.1.0** (`kindlepad`, commit `6679253`; binario 830.576 bytes,
md5 `785c52b85526b14f319a89a2cedc810f`) tiene icono propio y usa el teclado de BSH-LVGL:
lista de notas, editor multilínea y autoguardado en
`/mnt/us/lino/data/apps/kindlepad/notes/nota_<época>.txt`. En el PW3 se tecleó con toques
reales `Hola↵Mundo`, se guardó, se reabrió y persistió tras salir y relanzar Lino (la nota de
prueba se borró después). **Archivos 0.1.0** (`archivos`, commit `cb10f0f`; binario 823.064
bytes, md5 `36da177e73974a9097121a4957e9891e`) es un explorador de solo lectura desde
`/mnt/us`: probado en el PW3 entrando en `documents` y `lino`, viendo `Inter-Bold.ttf` con
ficha (410.6 KB, 420.428 bytes, fecha y ruta) y volviendo con Subir/Volver; Subir respeta la
raíz. El cajón muestra los tres add-ons (`addons: 3 apps`). Capturas `93`…`101` en
`docs/capturas/`. No hay cambios de binario ni de `lino.sh` respecto a la Fase 3.

**KindlePad 0.2.0 — editor de texto plano tipo Notepad, verificado el 22 de diciembre de 2026:**
revisión de KindlePad (commit `ab24366`; binario 846.120 bytes, md5
`9627751a3149388e39c48b254ea393d1`). Al abrir entra directo al editor con barra **Nuevo**,
**Abrir**, **Guardar**, **Guardar como** y **Editar**, teclado BSH-LVGL y estado
`Sin cambios`/`Modificado`. **Abrir** navega `/mnt/us` y lee XML, SH, TXT, JSON y UTF-16 con
BOM (también UTF-8 sin BOM y Latin-1); rechaza binarios. **Guardar como** acepta ruta y
extensión libres y escribe UTF-8; se probó cambiar `notas.txt` a `notas.json` con el teclado,
guardar y volver a editar y guardar con el mismo teclado. **Editar** ofrece Deshacer, Rehacer,
Cortar, Copiar, Pegar, Seleccionar todo, Borrar todo e Insertar fecha y hora: en el PW3 se
probó deshacer `H` volviendo a «Sin cambios», seleccionar todo (resaltado), copiar, borrar
todo y pegar de vuelta el texto. Atrás y Nuevo piden confirmación si hay cambios sin guardar
(hook nuevo `lino_app_al_atras` en el SDK; `lino_ui_boton_f` añade el botón compacto).
Pruebas PW3 con archivos temporales en `/mnt/us/documents/0_kp_prueba` (luego borrados):
`prueba.json`, `prueba.xml`, `script.sh`, `notas.txt`, `utf16.txt` y `binario.bin` (rechazado).
Capturas `102`…`114` en `docs/capturas/`. Sin cambios en el binario de Lino ni en `lino.sh`;
sí cambian las cabeceras/runtime del SDK que se enlazan en add-ons nuevos.

**KindlePad 0.3.0 — archivos de hasta 2 MiB en páginas de 8 KiB, y arreglo de la salida de
Lino (23 de diciembre de 2026):** KindlePad (commit `64fa533`; binario 852.752 bytes md5
`67c2e590a6c805ca97eee29d872645ae`) sube el límite de 64 KiB a **2 MiB exactos** (2.097.152
bytes) y rechaza los archivos o pulsaciones que lo superen, sin truncar. El texto se trocea
al abrir en páginas de unos 8 KiB (≤400 páginas) y el editor añade barra `Página X de Y`,
**Ir a**, **Anterior** y **Siguiente**. **Deshacer/Rehacer solo afectan a la página actual**:
24 niveles y 4 MiB de presupuesto de instantáneas, pilas limpiadas al cambiar de página;
los cambios de otras páginas se conservan y se concatenan al guardar. Las páginas de 64 KiB
tardaban minutos en maquetarse en LVGL; con 8 KiB la apertura tarda unos segundos. **PW3:**
`exacto_2m.txt` (2.097.152 B) → 259 páginas; `grande.txt` (2.000.000 B) → 247; intentar
teclear en el archivo exacto se revierte con «Límite de 2 MiB alcanzado»; `exceso_2m.txt`
(2.097.153 B) se rechaza con «El archivo supera el límite de 2 MiB»; en `grande.txt` se
editó la página 1, se pasó a la 2 y Deshacer mostró «Nada que deshacer en esta página»;
se volvió a la 1, se guardó y el archivo remoto quedó en 2.000.001 bytes con el md5 esperado;
**Ir a** llevó a la página 247 de 247. Los archivos temporales se borraron después.

**Salida de Lino a la biblioteca (corregida el 23 de diciembre de 2026):** tras *Ajustes →
Salir a la biblioteca* la franja superior quedaba con restos de Lino (hora duplicada, trama
de la cabecera) y la biblioteca no aceptaba toques. `kp_crear()` copiaba el framebuffer
después de que `lino.sh` hubiera ocultado la barra de estado y pausado awesome; la copia
estaba a medias. Ahora `lino.sh` guarda `/dev/fb0` en `/tmp/lino_fb_entrada.raw` **antes**
de `pausar_interfaz` y exporta `LINO_FB_ENTRADA`; `kp_crear()` carga esa copia y `kp_cerrar()`
espera al completo GC16 con `kp_esperar()` antes de reanudar la UI. Con el binario Lino de
**1.011.296 bytes** (md5 `fe3e9f9f9865abf04bcc48c46d1a786d`) y `lino.sh` md5
`582edb3f4a6c9f970d2d88f27fa144b7` la salida deja la biblioteca limpia (captura `116`) y
el toque en su menú superior la abre (captura `117`); `awesome`, `JunoStatusBarDriver` y
`cvm` quedan en estado S. El SDK añade además un vigilante de framebuffer (`kp_fb_ajeno` /
`kp_fb_restaurar`) cada 700 ms en `lino_app_ejecutar()` para que cvm no deje un repintado
encima de las apps. La prueba forzó un reinicio de diagnóstico del PW3; se recuperó con
apagado/encendido manual y los archivos temporales se eliminaron. Capturas `115`…`125` en
`docs/capturas/`.

**Fase 5 — dock de add-ons, acciones, widget de notas y cuarentena, verificada el 23 de
diciembre de 2026:** Lino 0.3 (binario 1.016.976 bytes md5
`ba9872dab9727f42e6061ff136e48aab`; `lino.sh` 11.306 bytes md5
`788259939f847fcb3b08f9a6de64b7ca`; `lino_apps.py` md5
`c643ee89ba68b5d518fab1a25bbfd6c1`; `lino_apps_validar.py` md5
`f9b9bb2e961ef02042851447c9d616a6`). Contrato: manifiesto opcional `actions` (hasta 4
`Etiqueta|clave` separadas por `;`) y `widget` (`notas`); `manifest.tsv` añade dos columnas.
**Reasignar** incluye los add-ons con su icono y guarda `app:<id>` en `config/accesos.tsv`;
persiste entre lanzamientos. La pulsación larga de KindlePad mostró sus acciones **Nueva
nota** y **Abrir archivo**; ésta pasó por `LINO_APP_ACTION` y abrió KindlePad 0.4.0
(commit `34bd95c`; binario 854.384 bytes md5 `d9f62f0c9e931df7be372ada3a3a0de6`) directamente
en el selector de archivos. KindlePad escribe atómicamente `data/apps/kindlepad/widget.tsv`;
Lino lo lee y dibuja el widget en Inicio debajo de Bible Study Hub: primero «Sin notas
guardadas» (sin archivo), después `demo.txt` con sus tres líneas y tras borrar la página,
teclear `Hola` y guardar mostró `Hola` (se actualizó). La tarjeta abre KindlePad. Un add-on
temporal `prueba-falla` que sale con código 1 se lanzó tres veces: Lino volvió cada vez y
dejó `fallos=3` y `cuarentena`; el cuarto intento se omitió con «addon en cuarentena, no se
lanza» y Lino volvió a iniciar. Luego se borraron add-on, demo y `widget.tsv`; el siguiente
escaneo dio `addons: 3 apps`; se restauró el dock original (`biblia, folio, documentos,
calendario`) y el PW3 quedó en su biblioteca de stock limpia, `FL=13`, `PS=0`. Capturas
`126`…`134` en `docs/capturas/`. Detalle: `docs/MINI_APPS.md` sección 13 y
[`docs/LINO.md`](docs/LINO.md).

**Fases 1–2 de add-ons — verificadas el 22 de diciembre de 2026** (build de 1.011.088 bytes,
md5 `6a74788295402cbe35710b2d39fabc79`; `lino.sh`
`291281e18c772c17bfcfaf8d5716cfd2`; `lino_apps.py` `07ea2500fce148e612cbff6e18498c55`;
`lino_apps_validar.py` `7f4a53b30e4f2b0b6ff942e27e56c96f`): 18 pruebas en `sdk/pruebas`. En el
PW3 se instaló una plantilla temporal `hola` y el cajón la mostró antes de los nueve
lanzadores; Ajustes → Aplicaciones mostró su ficha. Al tocarla, el log registró
`app:hola`, `addon solicitado: hola` y salida 0, con «Hola desde hola (api 1)» en
`logs/apps/hola.log`, y Lino volvió con PID nuevo. Con un ejecutable temporal que duerme 8 s
se comprobó que durante el add-on Lino no corre y `awesome` sigue pausado (`T`), sin que
Amazon repinte encima. Corregido en el PW3 el chequeo de permiso de ejecución (el FUSE de
`/mnt/us` hacía que `os.access(X_OK)` diera falso con modo 0777). El add-on temporal se
borró; el escáner pasó a `addons: 0 apps` y la caché quedó limpia. Capturas `80`…`84`.
Después llegarían la Fase 3 (SDK y Calculadora) y la Fase 4 (KindlePad y Archivos).

La **Fase 2** (Calendario, widgets 2×2 / 4×2 / 4×4, Organizar y persistencia) está
implementada y validada en el arnés; en el PW3 quedó guardada la variante **Mediano** de la
configuración (`config/inicio.tsv`). La prueba física completa de alta/baja de eventos sigue
recomendada antes de dar la Fase 2 por cerrada al 100 %.

Pendiente / mejoras abiertas:

- **Mini-apps add-on:** fases 0–5 hechas y probadas (contrato, escáner/registro, lanzamiento y
  vuelta, SDK gráfico, **Archivos**, **Calculadora** y **KindlePad 0.4**, dock dinámico,
  acciones rápidas, widget de notas y cuarentena, todo en el PW3). Tampoco hay aún interruptor
  UI de habilitar/deshabilitar: se usa `.disabled`; la cuarentena por fallos es automática
  (3 salidas con error consecutivas, 300 s). El widget dibujado es de tipo `notas` y uno
  activo; no hay aún widgets genéricos ni reordenación de widgets. KindlePad es un editor de
  texto plano paginado de hasta 2 MiB, con extensión libre; Deshacer/Rehacer se limita a la
  página actual y guarda `widget.tsv` al abrir o guardar. Archivos es deliberadamente de solo
  lectura. Las apps tienen su propio código, repositorio y binario ARM; no se enlazan dentro
  de `lino.c`. El runtime gráfico del SDK es táctil y de una pantalla; powerd/reposo y la
  cruceta de K4 quedan para más adelante. La salida de Lino a Amazon restaura la copia previa
  al pausado y espera al GC16; la UI vuelve limpia y responde.
- **App interna:** Calendario, Ajustes y Acerca de Lino siguen compilados dentro de `lino.c`;
  no es requisito para los add-ons y se decidirá más adelante si se migran.
- Validar reposo/despertar, `Reposo`, Wi-Fi real y el comportamiento de brillo 0 y 24 en el
  aparato.
- Pulir detalles visuales y de interacción (jerarquía, espaciados, iconos, transiciones sin
  fantasmas).
- Notificaciones persistentes con API para apps y pantalla de bloqueo más completa.
- PW4/K4 (cruceta) y arranque seguro que sustituya a la biblioteca de Amazon.

## Estructura

```text
.
├─ armar.py                 compilación completa y lanzador
├─ lino.c / lino.h          interfaz: inicio, panel, ajustes, reposo
├─ lino_datos.c / .h        eventos de calendario y configuración de inicio
├─ lino_lanzadores.c / .h   manifiesto y máscaras A8 de los launchers descubiertos
├─ lino_lanzadores.py       escáner de Documentos (.sh → nombre, icono PNG → A8)
├─ lino_apps.c / .h          registro de add-ons: iconos y metadatos para cajón/Ajustes
├─ lino_apps.py              escáner de /mnt/us/lino/apps → iconos A8 y lanzar_<id>.sh
├─ lino_apps_validar.py      contrato de paquetes api 1 compartido con el SDK
├─ lino_fondos.c / .h       imágenes L8 de fondo y screensaver elegidas
├─ lino_fondos.py           recorta/aclara fondos del usuario y genera miniaturas .l8
├─ lino_teclado.c / .h      teclado general portado de BSH-LVGL (botonera, variantes, capas)
├─ fondos_ejemplo/          set de fondos y screensavers de ejemplo
├─ sdk/                     contrato, runtime gráfico, constructor de add-ons, plantilla y pruebas
├─ main.c                   bucle runtime: pantalla, táctil, botones y powerd
├─ kindle_pantalla.c / .h   framebuffer/EPDC y refrescos de tinta
├─ lino_iconos.py           SVG → C A8 (se ejecuta al compilar)
├─ lino_svg.py              rasterizador mínimo de SVG a máscara de tinta
├─ lino.sh                  supervisor de sesión
├─ iconos/                  iconos SVG de Lino y el icono del lanzador
├─ fuentes/                 Inter + licencia OFL
└─ docs/                    documentación y capturas
```

## Licencia

Lino se publica bajo **GNU AGPL v3.0** (ver [`LICENSE`](LICENSE)), la misma licencia del
proyecto del que procede la base de runtime de Kindle (Bible Study Hub). Las fuentes Inter se
distribuyen bajo SIL Open Font License; su licencia está en `fuentes/`.

## Créditos

- [LVGL](https://lvgl.io/) 9.6.0 — biblioteca gráfica.
- [Inter](https://rsms.me/inter/) — tipografía.
- [Zig](https://ziglang.org/) — compilador cruzado.
- La base de `kindle_pantalla.c`, el lector evdev y el manejo de powerd proviene del trabajo
  nativo de Bible Study Hub; Lino separa su interfaz y sus propios iconos y flujo.
