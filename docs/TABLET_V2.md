# Lino Tableta: de inicio a tableta de tinta electrónica

Estado: **diseño v2 actualizado** (22 dic 2026). Las fases 0, 1 y 2 están implementadas y los
ajustes de Inicio de la revisión del 22 dic (dock, menú contextual y brillo 0–24) ya están en
el PW3. La modularidad completa de apps sigue pendiente (ver «Ajustes de la revisión» al final
de la Fase 2).

## 1. Idea y principios

Lino no intenta imitar píxel a píxel a Android. Quiere dar la misma sensación de tableta
—varias pantallas, aplicaciones, widgets y controles al alcance— sobre una pantalla de tinta:

- **Tinta primero.** Sin color, sombras ni animaciones largas. Jerarquía por tamaño, peso,
  espacio y un único bloque negro. Refrescos completos en cambios de página/app; parciales
  para el reloj, el teclado y los widgets.
- **Toque grande.** Ningún objetivo menor de 64 px; los botones principales miden 100–150 px.
  Gestos con umbral y estado claro, nunca dependientes de arrastrar y soltar con precisión.
- **Modular y un solo dueño de la pantalla.** El shell de Lino (barra, Inicio, dock, gestos,
  panel y registro) debe ser pequeño. Las apps deben vivir en su propia ruta
  (`/mnt/us/lino/apps/<id>/` o su carpeta externa) con un manifiesto y un lanzador; no se
  enlazan todas dentro del binario del shell. Las externas (BSH-LVGL, Folio, Consola, KAP…)
  usan el hand-off ya probado con salida 42 y nunca hay dos apps LVGL pintando a la vez.
  Las apps integradas de la Fase 2 son el prototipo funcional; su extracción es trabajo
  pendiente y explícito de esta revisión.
- **Datos reales y persistentes.** Calendario, notas y configuración en `/mnt/us/lino/`; si
  falta un archivo, hay valores por defecto y no se inventan datos.
- **Cada iteración se puede usar.** Primero una vertical completa (calendario: datos → app →
  widget → redimensionado), no seis pantallas a medias.

Nombre de trabajo: **Lino**. La versión de esta evolución será la línea **0.2/0.3** del
repositorio.

## 2. Experiencia: mapa de pantallas

```text
Inicio (página 0)  ── deslizar izquierda ──►  Agenda (página 1)
       │                                            │
       ├─ tocar un icono del dock ─► app (interna o externa)
       ├─ mantener pulsado un icono ─► menú del acceso (quitar/mover/reasignar)
       ├─ deslizar arriba desde el pie ─► Cajón de aplicaciones
       └─ tocar/deslizar abajo en la barra superior ─► Panel de control
```

### 2.1 Página 0 — Inicio (revisión vigente, 22 dic 2026)

La propuesta anterior de ocho accesos en rejilla 4 × 2 queda **sustituida**. El Inicio actual,
ya en el PW3, es una pantalla tipo tableta con:

- barra de estado superior con hora, campana, Wi-Fi y batería; tocarla o deslizar hacia abajo
  abre el panel de control;
- **reloj grande**, fecha en español y saludo;
- **widget de Bible Study Hub** (tarjeta negra Continuar) siempre visible; si la app no está
  instalada, el widget sigue y avisa al pulsarlo;
- una **zona central vacía**, sin rejilla de accesos ni tarjetas;
- un **dock inferior con hasta cinco accesos directos** en iconos ampliados. Por defecto son
  cuatro: **Bible Study Hub**, **Folio Text Editor**, **Documentos del Kindle** y
  **Calendario**. Los azulejos miden **124 × 124 px** y el glifo se escala al 120 %; las
  etiquetas van a 24 px, admiten dos líneas y la fila se reparte a lo ancho del pie (hueco
  máximo 150 px; con menos de cinco accesos se recentra). Bible Study Hub y Folio muestran
  los logotipos actuales de sus apps (hexágono con libro/cruz y cuaderno con F/pluma); el
  resto conserva los iconos propios de Lino;
- **encima de los iconos**, centrados, los dos puntos del indicador de página;
- **sin textos al pie en Inicio**: ya no aparecen «Organizar», la versión `Lino 0.3` ni la
  ayuda «Desliza arriba…». Agenda mantiene ayuda, Organizar y versión para su widget.

**Edición de accesos.** Mantener pulsado un icono del dock (≈400 ms) abre una **tarjeta
flotante junto al icono**, por encima del dock —no una hoja deslizable desde abajo—, con una
acción dinámica propia de la app y las opciones **Quitar**, **Mover**, **Reasignar** y
**Cancelar**. La tarjeta es blanca, con borde negro, esquinas redondeadas y sombra; se ancla
horizontalmente al icono sin salirse de los márgenes. «Mover» abre un submenú para intercambiar
con el vecino izquierdo/derecho; «Reasignar» permite elegir entre Bible Study Hub, Folio Text
Editor, Documentos del Kindle, Calendario, Ajustes y Acerca de Lino (si ya estaba en el dock,
intercambian posiciones). «Cancelar» y **tocar fuera de la tarjeta** cierran el menú sin
modificar nada; el toque exterior no activa el icono que haya debajo. Al quitar un icono los
demás se recentran. El estado se guarda en `/mnt/us/lino/config/accesos.tsv`; el máximo es cinco.

**Gestos.** Deslizar a izquierda/derecha cambia de página. **Deslizar hacia arriba desde la
zona inferior** (incluido el pie) abre el cajón de aplicaciones. Tocar o deslizar hacia abajo
desde la barra superior abre el panel; deslizar hacia arriba sobre el panel lo cierra.

**Pendiente de esta revisión (punto 6 de modularidad).** El dock ya lanza apps externas desde
sus rutas mediante `lino.sh` (`bshlvgl`, `folio`) y Documentos del Kindle sale a la biblioteca
de Amazon. Sin embargo, Calendario, Ajustes y Acerca de Lino todavía están compilados dentro de
`lino.c`. El objetivo es extraerlos a `/mnt/us/lino/apps/<id>/` con un manifiesto y dejar el
shell pequeño; no se da por cumplida la modularidad completa hasta hacerlo.

### 2.2 Página 1 — Agenda

Es la segunda pantalla de inicio, a la que se llega **deslizando el dedo de derecha a
izquierda**. Muestra el widget de calendario a tamaño grande por defecto. El widget no es un
dibujo pasivo: se pulsa y abre la mini-app Calendario en el día/mes mostrado.

![Propuesta de página Agenda con el widget de calendario grande](diseno/02_agenda.png)

Cuando el usuario entra en **Organizar** puede:

- cambiar el tamaño del widget entre **Pequeño 2×2**, **Mediano 4×2** y **Grande 4×4**;
- quitar o añadir widgets de las mini-apps que ofrezcan vistas de inicio;
- ver una cuadrícula de 4 columnas y el espacio que ocupa cada tarjeta.

El tamaño no es libre píxel a píxel: es una variante válida del widget. Eso evita solapes,
textos cortados y combinaciones imposibles; si una app quiere otro tamaño, declara otra
variante. El cambio se guarda en `/mnt/us/lino/config/inicio.tsv`.

### 2.3 Cajón de aplicaciones: lanzadores reales de Documentos

La lista de apps ya **no es un registro fijo**: es la de los lanzadores `.sh` de
`/mnt/us/documents` que tienen `# Name:` y `# DontUseFBInk`. Se excluye el propio `Lino.sh`;
utilidades que no son apps (como `toggle-ads.sh`, sin `DontUseFBInk`, que además reinicia el
Kindle) no se listan. En el PW3 del 22 dic 2026 hay nueve entradas, incluidas las dos que se
llaman «Bible Study Hub» (`BSH-LVGL.sh` y `BibleStudyHub.sh`).

El cajón se abre con el gesto de abajo hacia arriba y se cierra con la flecha atrás. La rejilla
usa **como máximo 5 iconos por fila**, sin chips de grupo. Cada icono es el PNG `# Icon:` del
propio launcher (convertido a máscara A8 de 160×240 y mostrado en su marco), no un glifo
elegido a mano; si el launcher no trae icono se usa uno genérico. El escaneo lo hace
`lino_lanzadores.py` con Python/Pillow en cada arranque de Lino y deja `manifest.tsv`,
miniaturas y **lanzadores propios generados** `lanzar_XX.sh` en `cache/lanzadores/`; el `.sh`
original solo se lee, no se ejecuta (salvo el perfil de compatibilidad de KindleForge).

### 2.4 Marco de app y navegación

Toda mini-app integrada usa el mismo marco:

- barra de estado del sistema arriba (hora, notificaciones, Wi-Fi, batería). Deslizar hacia
  abajo desde ahí abre el panel, también dentro de una app;
- cabecera de app de ~88 px: círculo **atrás** a la izquierda, título, acción opcional a la
  derecha (por ejemplo «Hoy» o «Nueva nota»);
- contenido debajo;
- volver: flecha atrás, gesto desde el borde izquierdo hacia la derecha, o botón físico
  Atrás/Inicio cuando exista.

El marco y la barra de estado los pinta la shell; la app solo rellena el cuerpo. No hay dos
barras de estado ni cabeceras propias salvo que una app pida una vista especial.

### 2.5 Panel y ajustes globales

El panel actual se mantiene como **centro de control global** (Wi-Fi, brillo, reposo,
refresco y notificaciones) y debe seguir accesible desde cualquier app. Ajustes pasa a ser una
mini-app integrada con: Inicio (páginas, widgets, tamaños), Wi-Fi, Pantalla y brillo, Fecha y
hora, Apps (registro), Actualizar pantalla, Acerca de Lino y Salir a la biblioteca. La tarjeta
de brillo lleva **−** y **+** a los lados del deslizador para ajustar de un toque sin apuntar
con precisión al tirador. El rango real de `flIntensity` es **0–24**: el deslizador es continuo y
los botones cambian exactamente ±1; la etiqueta muestra valor y descriptor (`12/24 · Media`).

### 2.6 Ideas tomadas de la imagen de referencia

La imagen de concepto tipo Android para PW3 aportó varias ideas que ya forman parte de esta
evolución:

- **Barra superior con botón Inicio y hora centrada** en las apps, como referencia estable
  para volver a la shell. En las páginas de inicio se conserva la barra actual con reloj,
  campana y estado; el botón Inicio se incorporará al marco común de apps en la Fase 2.
- **Chips de categorías en el cajón** de aplicaciones (`Todas`, `Lino`, `Accesos`), ya
  implementados en la Fase 1.
- **Brillo con − / +** alrededor de la barra, ya implementado en el panel.
- **Calendario con agenda lateral:** además de la rejilla mensual, una columna con los
  eventos del día seleccionado y un botón **Agregar evento**. En pantalla de tableta
  (retrato 1072×1448) la agenda pasará debajo de la rejilla o a una columna estrecha según
  la variante; se probará la distribución en tinta antes de fijarla.
- **Notas con filtros** (`Todas`, `Notas`, `Destacadas`), acción principal **Nueva nota** y
  posible vista dividida. Los filtros y destacadas entran en Fase 3; la vista dividida se
  valora después.
- **Ajustes agrupados** (Conexiones, Pantalla, Sistema, Acerca de) con filas y chevrons, en
  lugar de una lista plana.
- **Aplicaciones recientes / multitarea** con tarjetas y «Cerrar todo»: se deja para una fase
  posterior, cuando haya varias apps integradas que lo justifiquen.
- **Catálogo futuro de apps:** además de Calendario, Notas, Calculadora, Archivos y Ajustes,
  la referencia sugiere Reloj, Navegador, Galería, Música/RSS y Lector. Navegador y medios
  son interesantes, pero se priorizan primero las apps ligeras y 100 % locales para tinta y
  batería.

Se mantiene la paleta en escala de grises, los iconos de línea, las tarjetas redondeadas y
la tipografía Inter; no se copian barras de color ni animaciones continuas de la referencia.

## 3. Mini-apps y widgets

### 3.1 Modelo

> **Actualización 22 dic 2026 — Fase 0 de add-ons.** Para las mini-apps nuevas se adopta el
> contrato [`docs/MINI_APPS.md`](MINI_APPS.md) (`api = 1`): código y binarios ARM propios en
> `/mnt/us/lino/apps/<id>/`, con manifiesto, icono PNG propio y SDK separado. Las fases 0–2 ya
> están implementadas (escáner, registro, cajón, Ajustes → Aplicaciones y lanzamiento con
> vuelta a Lino). Las tres primeras apps son **Calculadora**, **KindlePad** (icono propio,
> notas y teclado) y **Archivos** (explorador de solo lectura). El modelo de módulo C compilado que
> sigue describe la base actual y queda como referencia; no es la vía de los add-ons nuevos.

Una mini-app integrada es un módulo C registrado en una tabla estática. No es un proceso ni
un plugin dinámico en la primera versión: eso evita problemas de ABI, permisos y memoria y
permite compartir el mismo sistema visual.

```c
typedef struct {
    const char *id;                 /* "calendario" */
    const char *nombre;             /* "Calendario" */
    const lv_image_dsc_t *icono;
    const char *descripcion;
    void *(*abrir)(lv_obj_t *raiz, const LinoCtx *ctx);
    void (*cerrar)(void *estado);
} LinoApp;

typedef struct {
    const char *id;                 /* "calendario" */
    const char *nombre;
    const LinoApp *app;             /* dueño; puede ser NULL */
    int (*crear)(lv_obj_t *raiz, const LinoWidgetCtx *ctx);
    void (*cerrar)(void *estado);
} LinoWidget;
```

El contexto entrega rutas de datos/configuración, `lino_avisar()`, petición de refresco y
helpers de navegación. La shell crea la raíz de la app en `lv_layer_top()` y llama a
`abrir()`; al volver llama a `cerrar()` y borra esa raíz. Una app no puede asumir que su
estado visual sigue existiendo después de cerrarse.

Una misma app puede ofrecer widgets (Calendario → widget Calendario; Notas → widget Notas) y
compartir su modelo de datos. También puede haber widgets sin app completa (por ejemplo, un
reloj grande) cuando el registro de widgets lo permita.

### 3.2 Widgets y tamaño

El inicio usa una rejilla de **4 columnas**, margen 48, separación 16; en la PW3 cada celda
mide 232 px. Un widget declara sus variantes:

| Widget | Pequeño 2×2 | Mediano 4×2 | Grande 4×4 |
| --- | --- | --- | --- |
| Calendario | Hoy + próximo evento | Semana en tira + 2 eventos | Mes completo con agenda del día |
| Notas | Última nota | Campo rápido / 2 notas recientes | — (la app abre el editor) |

El modo **Organizar** se abre con el botón del pie o manteniendo pulsado un widget 0,7 s.
Los widgets muestran un borde punteado; al pulsar uno aparece una hoja inferior con sus
tamaños válidos (Pequeño / Mediano / Grande) y «Quitar del inicio». El diseño se mantiene en
un modelo de página (`pagina → lista de widgets → variante`) y se recalcula al instante. La
primera versión no necesita arrastrar libremente tarjetas: el orden se puede editar con
botones ↑/↓ o se deja según el registro.

Configuración inicial de ejemplo (`config/inicio.tsv`, formato v2 implementado):

```text
# Lino inicio - version 2
# pagina	widget	variante	x	y	visible
0	biblia	pequeno	52	344	1
0	notas	mediano	52	526	1
1	calendario	grande	48	186	1
```

`x`, `y` están en unidades de diseño 1072×1448 (se limitan a pantalla) y `visible` guarda si
el widget está en el fondo (`0` = quitado, conserva variante y posición). Las líneas antiguas
de 3 columnas (`1\tcalendario\tmediano`) se siguen leyendo con posición por defecto y
`visible=1`. Validación al leer: valores desconocidos o que no existen usan la variante por
defecto; nunca se rompe el inicio.

Implementación actual (resumen; detalle en `docs/traspaso/02_interfaz.md`):

- **Toque largo** en cualquier widget (BSH, Notas, Calendario o zonas vacías de su rectángulo)
  abre un menú flotante (`wm`) con **Eliminar del fondo**, **Mover** (pasos de 48 u con
  submenú que permanece abierto), **Cambiar tamaño** (Pequeño / Mediano / Grande, con ✓ en la
  activa) y **Cancelar**; tocar fuera cierra. Los clics de widgets se suprimen 1200 ms.
- **Variantes:** BSH 968×146 / 968×224 / 968×300 (por defecto pequeña en (52,344)); Notas
  480×300 / 976×300 / 976×480 (por defecto mediana en (52,526)); Calendario 480×480 / 976×480 /
  976×976 (2×2 / 4×2 / 4×4, por defecto grande en (48,186)).
- **Organizar** está en el pie de Inicio (y=1142) y de Agenda (y=1316): en Inicio abre la hoja
  con una fila por widget (estado + Quitar/Restaurar); en Agenda mantiene las tres variantes y
  añade Quitar/Añadir al fondo. Todo se guarda al instante en `inicio.tsv` (tmp + rename).

## 4. Datos y configuración en `/mnt/us/lino/`

Lino deja de compartir instalación con `/mnt/us/lvglprueba/`. Todo su estado queda en su
carpeta:

```text
/mnt/us/lino/
├─ lino                  binario
├─ lino.sh               supervisor de sesión
├─ Inter-*.ttf           tipografía (cwd del binario)
├─ config/
│  ├─ inicio.tsv         páginas y widgets
│  └─ ajustes.tsv        preferencias (formato de hora, página inicial, ...)
├─ data/
│  ├─ notificaciones.tsv ya usado por 0.1
│  ├─ calendario.tsv     eventos
│  └─ notas/             una nota por archivo .txt
├─ apps/                 futuros recursos/paquetes de apps propias
└─ logs/
   └─ lino.log
```

BSH-LVGL y las otras apps nativas siguen en `/mnt/us/lvglprueba/`; Lino solo los ejecuta a
través del supervisor. El lanzador de biblioteca apunta a `/mnt/us/lino/lino.sh`.

Formatos simples, legibles y con escritura atómica (archivo temporal + rename):

- `data/calendario.tsv`: `fecha(AAAA-MM-DD)  hora(HH:MM)  título  nota`; título y nota sin
  tabuladores ni saltos de línea. Una línea por evento; el id se asigna por orden.
- `data/notas/<id>.txt`: texto UTF-8 de la nota; el título es su primera línea.
- `config/ajustes.tsv`: `clave<TAB>valor`.
- `config/inicio.tsv`: líneas de widgets; se conserva `pagina` y `variante`.

La lectura es tolerante: archivo ausente → valores por defecto; línea inválida → se ignora y
se registra. Las fechas se calculan en C con aritmética civil (sin `libc` localizada que
dependa de la zona horaria del Kindle).

## 5. Estructura de código propuesta

La lógica actual de `lino.c` está muy concentrada en una sola pantalla. Antes de añadir
apps conviene separar piezas sin cambiar el aspecto:

| Módulo | Responsabilidad |
| --- | --- |
| `lino_ui.c/.h` | Tokens de estilo, botones, tarjetas, cabeceras, hojas, indicadores |
| `lino_shell.c/.h` | Barra de estado, marco de app, páginas de inicio, gestos y navegación |
| `lino_apps.c/.h` | Registro estático de apps y widgets, ciclo abrir/cerrar, cajón de apps |
| `lino_datos.c/.h` | TSV, configuración, fecha civil, escritura atómica, rutas |
| `lino_teclado.c/.h` | Teclado en pantalla monocromo y campos de texto |
| `apps/calendario.c/.h` | App Calendario + widget y sus variantes |
| `apps/notas.c/.h` | Notas: lista, editor y widget |
| `lino.c` | Inicio, panel, ajustes globales y orquestación visual |

Se puede hacer la separación y las páginas nuevas en la misma rama, pero el primer commit de
cada fase debe seguir compilando para el PW3.

## 6. Ruta de implementación recomendada

### Fase 0 — Raíz propia y base estable (hecha el 21 dic 2026)

- `/mnt/us/lino/` como carpeta de instalación; `salida/lino/` como salida de `armar.py`.
- Lanzador `Lino.sh` apuntando a `/mnt/us/lino/lino.sh`; notificaciones en
  `data/notificaciones.tsv`; logs en `logs/`.
- Mantener el binario anterior como respaldo y dejar la biblioteca de Amazon como vía de
  vuelta.

**Prueba:** abrir desde la biblioteca, panel, ajustes, ida y vuelta a BSH, salir a Amazon.

Estado: completada y verificada en el PW3 (binario de 880.936 bytes, md5
`d47bcb28566297906192ee42a8d63886`; `lino.sh` y el lanzador ya apuntan a `/mnt/us/lino/`).

### Fase 1 — Shell: páginas y cajón de apps (completada y verificada en PW3)

- Página 0 — **Inicio:** reloj, Continuar, y ocho accesos: **Apps**, Calendario, Notas,
  Ajustes / Biblia, Panel, Calculadora, Wi-Fi. Calendario, Notas y Calculadora avisan de que
  llegan en las próximas fases.
- Página 1 — **Agenda:** tarjeta de presentación del Calendario (la app y el widget real llegan
  en la Fase 2) y ayuda para volver.
- **Gestos horizontales** sobre zona libre: derecha→izquierda va a Agenda; izquierda→derecha
  vuelve a Inicio. Deslizar hacia arriba en la página abre el cajón. Cambio de página con
  refresco completo y sin animaciones; indicador de dos puntos y ayuda contextual al pie.
- **Organizar** y los accesos aún sin app muestran un aviso de próxima fase.
- **Cajón de apps** como capa sobre Inicio (la barra de estado sigue disponible): registro
  mínimo con Ajustes, Acerca de, Bible Study Hub y Biblioteca Kindle; chips **Todas / Lino /
  Accesos** que filtran la rejilla.
- **Panel:** se añadieron **−** y **+** a los lados del deslizador de brillo.
- Ajustes y Acerca de siguen siendo páginas de la shell (se abren desde el registro); la
  navegación de vuelta funciona desde la flecha.

**Prueba:** dos páginas con refresco limpio, ida y vuelta, sin toques perdidos ni fantasmas;
deslizar arriba abre el cajón; filtros; abrir Ajustes desde el cajón y volver; − / + de brillo.

Estado: **desplegada y probada en el PW3** el 22 dic 2026 (00:04–00:08), binario de 892.424
bytes, md5 `be601314c54a3fc9978697bf4d33073b`. Pasó el arnés y el aparato: deslizar
izquierda/derecha entre Inicio y Agenda, deslizar arriba para el cajón, chips Accesos y
Todas, Ajustes desde el cajón y vuelta, botones −/+ de brillo (`flIntensity` 7→12→6,
restaurado a 7), Biblia → BSH-LVGL → vuelta a Lino, y salida a Amazon mediante Biblioteca
Kindle del cajón. El binario anterior quedó como `/mnt/us/lino/lino.fase0.anterior`.

Capturas del arnés: [`20_fase1_inicio.png`](capturas/20_fase1_inicio.png),
[`21_fase1_agenda.png`](capturas/21_fase1_agenda.png),
[`22_fase1_cajon.png`](capturas/22_fase1_cajon.png).

Capturas reales del PW3: [`24_fase1_pw3_inicio.png`](capturas/24_fase1_pw3_inicio.png),
[`25_fase1_pw3_agenda.png`](capturas/25_fase1_pw3_agenda.png),
[`26_fase1_pw3_cajon.png`](capturas/26_fase1_pw3_cajon.png),
[`27_fase1_pw3_accesos.png`](capturas/27_fase1_pw3_accesos.png),
[`28_fase1_pw3_ajustes.png`](capturas/28_fase1_pw3_ajustes.png),
[`29_fase1_pw3_panel_brillo.png`](capturas/29_fase1_pw3_panel_brillo.png).

### Fase 2 — Vertical completa: Calendario (implementada; lista para verificación en PW3)

- **Datos** (`lino_datos.c/.h`): eventos en `/mnt/us/lino/data/calendario.tsv`
  (`fecha<TAB>hora<TAB>título<TAB>nota`, una línea por evento), carga tolerante, orden por
  fecha/hora y escritura temporal + rename. La variante del widget se guarda en
  `/mnt/us/lino/config/inicio.tsv`. Para pruebas de escritorio se pueden redirigir con
  `LINO_CALENDARIO` y `LINO_INICIO`.
- **App Calendario:** pantalla completa con cabecera, mes anterior/siguiente, **Hoy**, rejilla
  mensual de 7 columnas (soporta 5 o 6 filas), selección de día, agenda del día, alta y baja
  de eventos. La agenda muestra hasta tres eventos con botón ×; si hay más indica «+N eventos
  más».
- **Diálogo Nuevo evento:** fecha seleccionada, campo de título con el **teclado general
  portado de BSH-LVGL** (`lino_teclado.c/.h`, sustituye al teclado genérico de LVGL): QWERTY
  española, mayúsculas automáticas, capas 123/#+=, variantes acentuadas y símbolos con
  Montserrat 28 de respaldo. Hora con −30/+30 en pasos de media hora, **Guardar** y cancelar.
  Valida título no vacío y guarda en el día elegido.
- **Widget Calendario en Agenda:**
  - **Grande 4×4 (por defecto):** mes con cabecera y flechas + **agenda lateral** del día
    seleccionado, como en la imagen de referencia; botón **+ Agregar evento**.
  - **Mediano 4×2:** tira de la semana (lunes a domingo, con días de meses vecinos) y agenda
    del día seleccionado; botón **+ Agregar**.
  - **Pequeño 2×2:** fecha grande, día de la semana y el primer evento del día; al tocarlo abre
    la app Calendario.
  - Los días con eventos llevan punto, el día seleccionado va en círculo negro, las flechas
    cambian de mes y **Hoy** vuelve a la fecha actual. El registro de apps incluye ahora
    **Calendario**.
- **Organizar:** desde Agenda, el botón del pie abre una hoja inferior con **Pequeño 2×2**,
  **Mediano 4×2** y **Grande 4×4**; al elegir se redibuja el widget y se guarda al instante.
  Desde Inicio, Organizar avisa de que aún no hay widgets allí.
- **Interpretación de la referencia:** la agenda lateral del Calendario de la imagen se
  incorporó al widget grande; la app usa la agenda bajo la rejilla por ser retrato 1072×1448.

**Prueba de escritorio:** crear «Estudio bíblico» a las 09:30 para el 22 dic 2026, verlo en la
app y en el widget grande, cambiar a Mediano y Pequeño desde Organizar y comprobar los
archivos `calendario.tsv` e `inicio.tsv`. Falta repetir el flujo completo en el PW3.

Capturas del arnés: [`30_fase2_calendario_app.png`](capturas/30_fase2_calendario_app.png),
[`31_fase2_nuevo_evento.png`](capturas/31_fase2_nuevo_evento.png),
[`32_fase2_evento.png`](capturas/32_fase2_evento.png),
[`33_fase2_widget_grande.png`](capturas/33_fase2_widget_grande.png),
[`34_fase2_widget_mediano.png`](capturas/34_fase2_widget_mediano.png),
[`35_fase2_widget_pequeno.png`](capturas/35_fase2_widget_pequeno.png),
[`36_fase2_organizar.png`](capturas/36_fase2_organizar.png).

### Revisión de Inicio, brillo, accesos y gestos (aplicada el 22 dic 2026)

Esta revisión concreta las siete correcciones pedidas para la interfaz actual:

1. **Brillo 0–24:** el panel usa todo el rango real de `flIntensity` con deslizador continuo y
   **− / +** de un nivel; la etiqueta es `n/24 · descriptor`. El azulejo **Luz** alterna entre
   apagar y volver al último brillo. Validado en el PW3 con 12 → 13 → 12.
2. **Accesos en el pie:** Inicio muestra el dock con iconos miniatura; por defecto Bible Study
   Hub, Folio Text Editor, Documentos del Kindle y Calendario (máximo cinco).
3. **Reasignar o quitar:** mantener pulsado el icono abre el menú de edición; al quitar, los
   restantes se recentran. Persistencia en `config/accesos.tsv`.
4. **Menú contextual:** acciones dinámicas por app (p. ej. «Continuar lectura», «Abrir editor»,
   «Nuevo evento de hoy») y básicas **Quitar, Mover, Reasignar, Cancelar**. Reasignar se añadió
   como cuarta opción porque el punto 3 exige cambiar la app del acceso; los otros tres
   básicos se mantienen tal cual.
5. **Inicio:** reloj, widget de Bible Study Hub, zona central vacía y dock inferior.
6. **Modularidad:** soporte de apps externas por supervisor (`bshlvgl`, `folio`) y datos
   separados en `lino_datos.c`; **pendiente** extraer Calendario/Ajustes/Acerca de al binario
   principal a sus rutas `/mnt/us/lino/apps/`. El binario actual mide 982.600 bytes.
7. **Gestos:** barra superior → panel (toque o deslizar abajo); abajo→arriba desde el pie →
   cajón de aplicaciones; izquierda/derecha → Inicio/Agenda. Probados en el PW3.

**Verificado en el PW3** (07:33–07:45, Lino 0.3, 982.600 bytes, md5
`f015b2356729a3223e5e19613b74fad7`): dock por defecto y edición completa con Cancelar, Mover,
Reasignar, Quitar y recentrado; gesto de cajón desde abajo; panel por gesto; brillo ±1; Folio
abre desde el dock y vuelve a Lino al cerrarlo; Documentos del Kindle vuelve a la biblioteca;
Bible Study Hub abre desde el dock; la tarjeta de biblioteca relanza Lino. El build anterior
del PW3 quedó como `/mnt/us/lino/lino.fase2.anterior`.

Capturas reales: [`38_fase3_pw3_inicio_dock.png`](capturas/38_fase3_pw3_inicio_dock.png),
[`39_fase3_pw3_panel_brillo.png`](capturas/39_fase3_pw3_panel_brillo.png),
[`40_fase3_pw3_menu_accesos.png`](capturas/40_fase3_pw3_menu_accesos.png),
[`41_fase3_pw3_menu_mover.png`](capturas/41_fase3_pw3_menu_mover.png),
[`42_fase3_pw3_menu_reasignar.png`](capturas/42_fase3_pw3_menu_reasignar.png),
[`43_fase3_pw3_dock_quitado.png`](capturas/43_fase3_pw3_dock_quitado.png),
[`44_fase3_pw3_cajon_gesto.png`](capturas/44_fase3_pw3_cajon_gesto.png),
[`45_fase3_pw3_folio.png`](capturas/45_fase3_pw3_folio.png).

### Lanzadores de Documentos y retorno a Lino (aplicado el 22 dic 2026)

Requisitos de esta revisión y cómo quedan en el código:

1. **Listar desde Documentos.** `lino_lanzadores.py` recorre `/mnt/us/documents/*.sh`, lee
   `# Name:`, `# DontUseFBInk` e `# Icon:` y genera el manifiesto; `lino_lanzadores.c` lo
   carga al arrancar. No hay lista de apps fija en el cajón. Se excluye `Lino.sh`.
2. **Icono del launcher.** El PNG base64 incrustado en cada `.sh` se decodifica con Pillow,
   se convierte a gris/tinta y se guarda como máscara A8; Lino la pinta con su marco.
3. **Tamaño de rejilla y máximo 5 por fila.** Las miniaturas se guardan a 160×240; el cajón
   usa cinco columnas. `LVGL Consola.sh` no trae `# Icon:` y recibe un icono genérico.
4. **Nuestro propio lanzador y vuelta a Lino.** El escáner **no ejecuta los `.sh` de
   Documentos**: extrae de ellos el nombre, el icono, el directorio y la orden con sus
   argumentos, y genera `cache/lanzadores/lanzar_XX.sh` (`#!/bin/sh`, `cd`, `exec`). Lino pide
   `launcher:/mnt/us/lino/cache/lanzadores/lanzar_XX.sh` y sale con código 42. `lino.sh`
   valida la ruta, **reactiva la interfaz de Amazon (awesome/pillow/Juno) y exporta
   `DISPLAY=:0.0`**, ejecuta el lanzador propio, espera el cierre de la app y, si ésta se
   desprende, la vigila con el watchdog. Después vuelve a pausar Amazon y relanzar Lino.
   Ocho lanzadores usan perfil `directo`; `KindleForge.sh` (instalador complejo con sqlite y
   appmgrd) conserva un perfil `compatibilidad` con su script.

**Corrección de GambatteK2 (22 dic 2026):** su `.sh` usa bash, `sed` y `$ARCH`; al ejecutarlo
con la UI pausada fallaba con `Gtk-WARNING: cannot open display` (nuestro supervisor no tenía
`DISPLAY`) y, tras pasar `DISPLAY`, el proceso vivía pero la ventana no se mapeaba porque
awesome/pillow seguían pausados. El lanzador propio extrae la orden directa:
`/mnt/us/extensions/gambatte-k2/gambatte-k2-armel` (el PW3 es armel: no existe
`/lib/ld-linux-armhf.so.3`) y `lino.sh` reactiva la UI antes de abrirla. **Probado: la ventana
de GambatteK2 abre desde el cajón; Quit cierra y Lino vuelve** con el táctil funcionando.

**Pruebas en el PW3:** el escáner encontró los 9 lanzadores y el cajón se vio con sus iconos
y cinco columnas. Con los lanzadores propios generados, **Folio Text Editor** (`lanzar_04.sh`),
**Bible Study Hub** (`lanzar_00.sh`) y **GambatteK2** (`lanzar_07.sh`) abren desde el cajón y
vuelven a Lino al cerrarse. Queda pendiente probar uno a uno el resto de launchers (BSH Text
Editor, BibleStudyHub táctil, Consola, LVGL Consola, KOReader ASAP y KindleForge). Build:
983.120 bytes, md5 `f32486836317907fefd9b601e9c72620`; `lino.sh`
`96a2063c73fba789937c0d7eec122516`; `lino_lanzadores.py`
`a3974aa1e2d2992d7f5fd92646253bda`.

Capturas: [`48_fase4_pw3_cajon_lanzadores.png`](capturas/48_fase4_pw3_cajon_lanzadores.png),
[`49_fase4_pw3_folio_lanzador.png`](capturas/49_fase4_pw3_folio_lanzador.png),
[`50_fase4_pw3_folio_vuelve_lino.png`](capturas/50_fase4_pw3_folio_vuelve_lino.png),
[`51_fase5_pw3_gambatte_abierto.png`](capturas/51_fase5_pw3_gambatte_abierto.png),
[`52_fase5_pw3_gambatte_vuelve_lino.png`](capturas/52_fase5_pw3_gambatte_vuelve_lino.png).

### Fondos personalizados, screensaver y pie limpio (aplicado el 22 dic 2026)

- **Fondos de las dos páginas.** El usuario deja imágenes en `/mnt/us/lino/fondos/` (Inicio y
  Agenda) y en `/mnt/us/lino/fondos/reposo/` (screensaver). `lino_fondos.py` las recorta a
  1072×1448, las pasa a L8 gris y genera miniaturas de 240×324; las de Inicio se aclaran
  (mezcla 62 % con blanco) para que reloj/textos/iconos sigan legibles. Se eligen en
  **Ajustes → Fondo de pantalla** y **Ajustes → Imagen de reposo**, con selector de
  miniaturas y opción **Sin imagen**. La selección se guarda en
  `/mnt/us/lino/config/fondos.tsv`.
- **Reposo.** `lino_dormir(1)` pinta la imagen de reposo elegida a pantalla completa detrás
  de una tarjeta blanca de 880×560 con «Lino», reloj, fecha e indicación de encendido. Si no
  hay imagen seleccionada se mantiene la pantalla blanca original.
- **Inicio limpio.** En la página 0 se ocultan los textos del pie (Organizar, versión y
  ayuda). Los dos puntos se colocan a `y=1160`, justo encima del dock; Agenda conserva el pie
  con Organizar (necesario para el widget de Calendario), ayuda y versión.
- **Dock un 20 % mayor.** Azulejo 124×124, glifo a escala 120 % (307/256), etiquetas 24 px,
  separación adaptativa hasta 150 px y reparto a todo el ancho; con 4 accesos por defecto los
  centros quedan en x≈125, 399, 673, 947. Los iconos siguen siendo los de `iconos/lino|ui`.
- **Capturas del arnés:** `54_fase6_host_inicio_limpio.png`, `55_fase6_host_ajustes_fondos.png`,
  `56_fase6_host_selector_fondo.png`, `57_fase6_host_inicio_con_fondo.png`,
  `58_fase6_host_agenda_con_fondo.png`, `59_fase6_host_reposo_con_fondo.png`.
- **Verificado en el PW3 (22 dic 2026, build 994.592 bytes, md5
  `89b518441e42f54d914ec4d85d9358b2`):** Inicio limpio y dock ampliado; Ajustes con las dos
  filas nuevas; selección de `amanecer.png` visible en Inicio y Agenda; «Sin imagen» vuelve al
  blanco; cambio a `geometria.png` y vuelta a `amanecer.png`; la selección persiste al
  relanzar y el temporizador de 20 s ya no provoca el segfault que apareció en la primera
  prueba (punteros de Ajustes limpiados en `pagina_crear`). Se eligió `lago.png` para reposo;
  el reposo físico no se forzó. Capturas reales: `60_fase6_pw3_inicio_limpio.png` …
  `65_fase6_pw3_inicio_geometria.png`.

### Iconos del dock con las apps actuales (aplicado el 22 dic 2026)

- **Bible Study Hub** usa el logotipo vigente de BSH (`logo.svg`): hexágono con libro abierto y
  cruz. Se añadió como `iconos/lino/biblia.svg` → `li_biblia` (56×56 A8).
- **Folio Text Editor** usa su icono actual (`folio_icon.svg`): cuaderno con F y pluma;
  `iconos/lino/folio.svg` se rehízo a partir de él, con los trazos adaptados a `lino_svg.py`.
  Se regeneran 23 iconos A8 y la hoja **Reasignar** también usa los nuevos.
- **Verificado:** arnés (Inicio y Reasignar) y PW3 (Inicio con fondo amanecer). Capturas:
  `71_fase8_pw3_dock_iconos_apps.png`, `72_fase8_host_dock_iconos_apps.png`,
  `73_fase8_host_reasignar_iconos_apps.png`. Build de 1.005.056 bytes, md5
  `933a57b1cf761d6d5459252fd2d9ba69`.

### Fase 0 — contrato de add-ons (22 dic 2026)

- Nuevo documento normativo [`MINI_APPS.md`](MINI_APPS.md) para `api = 1`: paquete
  `/mnt/us/lino/apps/<id>/` con `lino-app.tsv`, `exec` relativo ejecutable e `icon.png` cuadrado
  propio; ciclo de vida con salida 42 y supervisor; variables `LINO_APP_*`; datos privados en
  `data/apps/<id>/`; integración por oleadas (cajón, dock, widgets).
- SDK inicial en `sdk/`: `include/lino_app.h`, `validar_paquete.py`, `plantilla/` (`id=hola`,
  icono propio, fuente C, compilación ARM con Zig), `pruebas/test_contrato.py` y README.
- Probado: 13 pruebas de contrato, plantilla ARM de 21.000 bytes validada con `OK: hola — Hola
  Lino 0.1.0`. No se tocó el binario actual de Lino; la detección automática queda para las
  fases 1–2.
- Primeras apps: **Calculadora**, **KindlePad** (con icono propio, notas y teclado) y
  **Archivos** (explorador de solo lectura de `/mnt/us`).


### Fases 1–2 — add-ons detectados, lanzados y de vuelta (22 dic 2026)

- `lino_apps.py` (con el contrato canónico `lino_apps_validar.py`) escanea `/mnt/us/lino/apps/`
  en cada arranque y vuelta de app. Valida el paquete, omite inválidos/duplicados/`.disabled`,
  convierte el icono a A8 160×240 y 56×56, y genera `cache/apps/manifest.tsv` y
  `cache/apps/lanzar_<id>.sh` con `LINO_APP_ID/API/VERSION/DIR/DATA/CONFIG`, además de crear
  `data/apps/<id>` y `config/apps/<id>`. Variables de prueba: `LINO_APPS_DIR`,
  `LINO_APPS_CACHE`, `LINO_APPS_DATA`, `LINO_APPS_CONFIG`; Lino lee `LINO_APPS_MANIFEST`.
- `lino_apps.c/.h` carga el registro. El cajón pone primero los add-ons (por ejemplo
  «1 add-ons · 9 lanzadores») con su icono propio; Ajustes gana la fila **Aplicaciones**
  (lista con icono, nombre, versión, resumen y «Toca para abrir»).
- El toque en una tarjeta escribe `app:<id>` y sale con 42. `lino.sh` valida el id, ejecuta el
  lanzador generado **sin reactivar** `awesome` (Amazon sigue en `T`; un add-on nativo dibuja
  como Lino), guarda la salida en `logs/apps/<id>.log`, reescanea y relanza Lino. Los
  lanzadores externos de Documentos siguen reactivando X11 como antes.
- **Probado en el PW3** con la plantilla temporal `hola`: apareció en el cajón y en Ajustes,
  `addon solicitado: hola`, salida 0, log «Hola desde hola (api 1)», y Lino volvió con PID
  nuevo. Con un binario temporal que duerme 8 s, `lino` no corría y `awesome` seguía `T`. Se
  corrigió el chequeo de ejecución (bits del modo POSIX, porque `os.access(X_OK)` falla en
  FUSE `/mnt/us`). El add-on temporal se borró y la caché volvió a `addons: 0 apps`.
- **Arnés:** 18 pruebas (13 de contrato + 5 del escáner), cajón con `Hola Lino` y lista en
  Ajustes. Capturas `80`…`84`. Build final de 1.011.088 bytes, md5
  `6a74788295402cbe35710b2d39fabc79`.
- Pendiente: activar/desactivar desde UI (`.disabled` por archivos por ahora), acciones
  rápidas, dock dinámico y widgets.

### Fase 3 — SDK gráfico y Calculadora (22 dic 2026)

- `sdk/runtime/lino_app.c` + `lino_ui.c` + `kindle_pantalla.c` + `lino_teclado.c` forman el
  SDK gráfico: `lino_app_iniciar("Título")` monta pantalla, fuentes Inter, táctil y cabecera
  con Atrás; `lino_ui.h` da tema, cajas, textos y botones; `lino_app_ejecutar()` atiende el
  bucle y cierra al salir. `sdk/construir_addon.py` compila y valida apps ARM independientes
  contra `obj/liblvgl.a` de Lino.
- **Calculadora 0.1.0** vive en `C:\code projects\lino-apps\calculadora` (repo propio,
  icono PNG 512×512 propio). Cuadrícula de botones C/Borrar/%/÷/×/−/+/0–9/./=; tarjeta de
  lectura con expresión y número grande; suma, resta, multiplicación y división con
  decimales, porcentaje, borrado y «Error» al dividir por cero.
- **Probada en PW3 con toques reales:** `12 + 34 = 46`, `7 × 8 = 56`, `1.5 + 2.25 = 3.75`,
  `1 ÷ 0 = Error`, `50 % = 0.5`, `123`→Borrar=`12`; Atrás vuelve a Lino. El cajón la muestra
  primera con su icono (`addons: 1 apps`). Capturas `85`…`92`.
- **Corrección `lino.sh`:** los add-ons no pasan por el watchdog de procesos nuevos: su
  lanzador hace `exec` y `wait` espera a la app; así no confunde kworkers/dropbear y Lino
  vuelve enseguida. `lino.sh` md5 `5a89530de5209052d8fa139a7fc0e018`; binario Lino
  `6a74788295402cbe35710b2d39fabc79` (1.011.088 bytes); binario Calculadora 811.112 bytes.
- Pendiente: Fase 4 (KindlePad y Archivos), Fase 5 (dock/acciones/widgets), powerd/reposo y
  cruceta K4 en el runtime del SDK.

### Menú contextual flotante del dock (aplicado el 22 dic 2026)

- La pulsación larga sobre un icono ya no despliega una hoja inferior: abre una **tarjeta
  flotante** por encima del dock, junto al icono pulsado, con borde y sombra. El ancho es 640 px
  (900 px en Reasignar) y la altura se adapta a sus filas; incluye las mismas opciones que
  antes: acción dinámica, Quitar, Mover, Reasignar y Cancelar.
- **Tocar fuera la cierra.** La capa transparente a pantalla completa atiende el toque exterior
  y destruye la tarjeta; si el clic viene de un botón interior no se cierra. El interior de la
  tarjeta no deja pasar la pulsación al Inicio.
- **Verificado:** arnés (toque fuera en 60,360 cerró y desapareció Mover; se reabrió y se
  completaron Mover, Reasignar, Quitar y Cancelar) y PW3 (pulsación larga real en Bible Study
  Hub, tarjeta visible; toque real en 900,300 la cerró y volvió el Inicio). Capturas
  `74_fase9_pw3_menu_dock_flotante.png` … `79_fase9_host_menu_dock_cerrado.png`. Build de
  1.005.472 bytes, md5 `ec522e0f75049bf79f0012c977723521`.

### Teclado general de BSH-LVGL (aplicado el 22 dic 2026)

- `lino_teclado.c/.h` es un port del `teclado_kindle.c` de BSH-LVGL: QWERTY española con ñ,
  mayúscula automática al inicio de frase, ⇧ de una pulsación/bloqueo, capas **123** y **#+=**,
  variantes acentuadas al mantener, borrado sostenido, doble espacio → `. ` y arrastre del
  espacio para mover el cursor. Todo en botonera monocroma con refresco parcial.
- API reutilizable: `kt_crear(padre, letra, especial)`, `kt_set_campo(teclado, textarea)`,
  `kt_get_campo`, `kt_cerrar_globo()` y `kt_liberar()`. El teclado actual del diálogo Nuevo
  evento es el único campo de texto de la interfaz; cualquier app nueva puede usar el mismo
  módulo. `cal_dlg_cerrar` llama a `kt_liberar()`.
- **Verificado en el PW3 (build de 1.001.888 bytes, md5
  `9b7d0f1f81e4e33be261586028b689f4`):** se abrió Calendario → Nuevo evento; con toques reales
  se escribió `Fe ` (F, E, espacio); se abrió la capa 123 y se volvió con ABC; se cerró el
  diálogo con X sin guardar y Lino siguió vivo. Capturas: `66_fase7_pw3_teclado_evento.png`,
  `67_fase7_pw3_teclado_escrito.png`, `68_fase7_pw3_teclado_123.png`; arnés: `69`, `70`.

### Fase 3 — Notas

- Lista y editor de notas, guardado automático, título = primera línea.
- Teclado en pantalla con teclas de ≥ 70 px y refresco parcial/razonable.
- Widget Notas 2×2 (última nota) y 4×2 (nota rápida) si la validación en tinta es cómoda.

### Fase 4 — Más herramientas y apps externas

- Calculadora, Temporizador/Alarma, Archivos; solo las que aporten valor real.
- Registro de apps externas y supervisor generalizado: BSH-LVGL, Consola, Buffy, KAP,
  Biblioteca Kindle (salida normal); KOReader como destino opcional más adelante.
- Las externas no se re-estilizan: abren a pantalla completa y devuelven a Lino.

### Fase 5 — Sistema: reposo, bloqueo y estabilidad

- Reposo/despertar validados; auto-suspensión tras inactividad en lugar de salir a las 24 h.
- Bloqueo de pantalla y reloj de reposo; Wi-Fi real; temperatura/brillo si el firmware lo
  permite; registro y actualización.
- Sesión larga de 30–60 min, PW4/K4 y pruebas de consumo/repintados.

### Fase 6 — Sustitución del inicio de Amazon

- Arranque automático con un gancho de upstart independiente, guardado y reversible.
- Respaldo: si Lino no llega a pintar o termina en pocos segundos, se reanuda la biblioteca
  de Amazon; archivo de desactivación en `/mnt/us/lino/` y entrada KUAL de recuperación.
- No se toca `lab126_gui`, `cvm` ni archivos del sistema más de lo probado; se mantiene el
  modelo de pausar solo `awesome`/`JunoStatusBarDriver`.
- Solo después de Fase 5 verde y con una sesión larga estable. Hasta entonces, la tarjeta
  **Lino** de la biblioteca sigue siendo el lanzador normal.

## 7. Por qué esta ruta

- **Primero vertical, luego horizontal.** El Calendario ejercita registro de app, datos,
  widget, edición y persistencia. Si funciona, añadir Notas o Calculadora es repetir el patrón,
  no rediseñar la shell.
- **Apps integradas primero, procesos después (criterio histórico).** Las primeras apps
  internas (Calendario) siguen compiladas en el binario. Desde la Fase 0 del 22 dic 2026 las
  mini-apps nuevas (Calculadora, KindlePad, Archivos) siguen la vía de add-ons con binario
  propio y contrato `api = 1`; reutilizan el protocolo de un dueño de pantalla y salida 42.
- **El arranque al final.** Un fallo de UI se recupera volviendo a la biblioteca; un fallo de
  arranque deja el Kindle sin interfaz. Por eso el gancho de boot solo entra cuando el resto
  está estable y con retorno de emergencia.
- **Lo que no se hace todavía:** plugins dinámicos C, HTML/WebView, arrastrar widgets con
  animación, sinfín de apps. Primero un sistema pequeño, rápido y fiable en tinta.

## 8. Criterios de aceptación de la primera vertical

1. Desde Inicio, un deslizamiento horizontal cambia a Agenda y a la inversa; el indicador
   refleja la página y no hay más de un refresco completo por cambio.
2. El cajón de apps lista Calendario, Notas y Ajustes (aunque Notas aún sea un marcador) y
   vuelve correctamente a Inicio.
3. Un evento creado en Calendario aparece en el widget de Agenda tras volver a Inicio.
4. El widget Calendario se redimensiona entre 2×2, 4×2 y 4×4 desde Organizar y el tamaño se
   conserva al salir y volver a entrar.
5. El panel se abre desde la barra de estado en Inicio, en Agenda y dentro de una app.
6. Salir a la biblioteca restaura Amazon y no quedan procesos de Lino; el lanzador de
   biblioteca sigue funcionando tras un reinicio del Kindle.


### Fase 4 — KindlePad y Archivos (aplicada el 22 dic 2026)

- **KindlePad 0.1.0** (`kindlepad`, repo `C:\code projects\lino-apps\kindlepad`, commit
  `6679253`, icono 512×512 propio): lista de notas con título/extracto/fecha, editor
  multilínea con teclado BSH-LVGL, autoguardado atómico en
  `data/apps/kindlepad/notes/nota_<época>.txt`, botones Nueva nota / Volver / Guardar. En el
  PW3 se escribió `Hola↵Mundo` con toques reales; la nota se creó al teclear, se guardó, se
  reabrió y persistió tras relanzar Lino. Binario 830.576 bytes md5
  `785c52b85526b14f319a89a2cedc810f`.
- **Archivos 0.1.0** (`archivos`, repo `C:\code projects\lino-apps\archivos`, commit
  `cb10f0f`, icono propio): explorador de solo lectura desde `/mnt/us`; carpetas primero y
  luego archivos por nombre; **Subir** respeta la raíz; ficha de archivo con tipo, tamaño,
  fecha y ruta. Probado en PW3 con `documents` → `lino` → ficha de `Inter-Bold.ttf` (410.6
  KB / 420.428 bytes / fecha / ruta) y regreso con Volver/Subir. Binario 823.064 bytes md5
  `36da177e73974a9097121a4957e9891e`.
- **PW3:** add-ons instalados `archivos`, `calculadora`, `kindlepad` (`addons: 3 apps`); la
  nota de prueba de KindlePad se borró después. Sin cambios de Lino ni `lino.sh`. Capturas
  `93_fase12_pw3_cajon_tres_addons.png` … `101_fase12_pw3_archivos_detalle.png`.
- Pendiente: Fase 5 (dock dinámico, acciones rápidas, widgets de add-ons), toggle UI de
  `.disabled`, borrar nota con botón explícito, y powerd/cruceta K4 en el SDK.


### Revisión KindlePad 0.2 — bloc de notas de texto plano (22 dic 2026)

- Se aplica el ajuste pedido para KindlePad: **abre directamente en el editor** con barra
  superior **Nuevo / Abrir / Guardar / Guardar como / Editar**, sin lista de notas.
- **Abrir** recorre `/mnt/us` y muestra cualquier archivo si contiene texto: probados JSON,
  XML, SH, TXT y UTF-16 con BOM; los binarios se rechazan con aviso. **Guardar como** permite
  escribir una ruta y una extensión libres; se probó `notas.txt` → `notas.json`, guardar y
  seguir editando. **Editar** añade Deshacer/Rehacer/Cortar/Copiar/Pegar/Seleccionar todo/
  Borrar todo/Insertar fecha y hora. Atrás/Nuevo confirman si hay cambios sin guardar.
- KindlePad pasa a **0.2.0**, repo `C:\code projects\lino-apps\kindlepad` commit
  `ab24366`, binario **846.120 bytes** md5 `9627751a3149388e39c48b254ea393d1`. El SDK añade
  `lino_app_al_atras()` y `lino_ui_boton_f()`. Lino y `lino.sh` no cambian de binario.
- PW3 final: Lino en Inicio, FL=13, PS=0; archivos temporales de prueba eliminados. Capturas
  `102_fase13_pw3_kindlepad_editor_inicial.png` …
  `114_fase13_pw3_kindlepad_nuevo_tras_descartar.png`.
- Siguiente: Fase 5 (dock dinámico, acciones rápidas, widgets de add-ons), toggle UI de
  `.disabled`, y fuera de esta revisión: Buscar/Reemplazar, resaltado de sintaxis y encodings
  de guardado distintos de UTF-8.


### Revisión 23 dic 2026 — KindlePad 0.3 (2 MiB paginado) y salida limpia de Lino

- **KindlePad 0.3.0** (repo `C:\code projects\lino-apps\kindlepad`, commit `64fa533`,
  binario 852.752 bytes md5 `67c2e590a6c805ca97eee29d872645ae`): límite duro de 2 MiB
  (2.097.152 bytes). Los archivos mayores se rechazan y las ediciones que superen el límite
  se revierten con aviso. El texto se trocea en páginas de ~8 KiB (≤400); barra
  `Página X de Y` con **Ir a / Anterior / Siguiente**. **Deshacer/Rehacer es solo de la
  página actual** (24 niveles, presupuesto 4 MiB, se limpia al cambiar de página); las demás
  páginas conservan sus cambios y `Guardar` las concatena. *Editar → Borrar página* reemplaza
  a «Borrar todo». `Ir a` abre un diálogo numérico con el teclado compartido. En PW3:
  `exacto_2m.txt`=2.097.152 B → 259 páginas; `grande.txt`=2.000.000 B → 247; `exceso_2m.txt`
  =2.097.153 B rechazado; límite al teclear verificado; edición de página 1 persistió tras
  pasar a la 2 y volver, se guardó (2.000.001 B, md5 esperado); Ir a 247 funcionó.
- **Salida a la biblioteca:** el framebuffer se copiaba después de que el supervisor ocultara
  la barra de estado y parara awesome, por lo que la restauración dejaba la zona superior con
  restos de Lino y la biblioteca no respondía. Ahora `lino.sh` guarda `/dev/fb0` en
  `/tmp/lino_fb_entrada.raw` antes de pausar y exporta `LINO_FB_ENTRADA`; `kp_crear()` carga
  esa copia y `kp_cerrar()` espera al GC16 con `kp_esperar()`. Lino 1.011.296 bytes md5
  `fe3e9f9f9865abf04bcc48c46d1a786d`; `lino.sh` md5 `582edb3f4a6c9f970d2d88f27fa144b7`.
  En el PW3 la salida dejó la biblioteca limpia y su menú superior respondió a un toque.
  El SDK añade además el vigilante de framebuffer contra repintados de cvm en
  `lino_app_ejecutar()`.
- **Estado final del PW3:** biblioteca de stock visible y limpia, sin Lino ni KindlePad
  corriendo; `awesome`, `JunoStatusBarDriver` y `cvm` en S; brillo 13, `PS=0`. Archivos
  temporales de prueba borrados. Capturas `115`…`125`.
- **Nota de diagnóstico:** un intento de reiniciar solo el framework provocó un diálogo de
  core dump de KPPMainAppV2 (como ya avisaba `lvglprueba.sh`: no hay que parar lab126_gui).
  Se recuperó con un apagado/encendido manual; no forma parte del arreglo.
- Pendiente de fases posteriores: Fase 5 (dock/acciones/widgets), Buscar/Reemplazar y
  resaltado de sintaxis, y encodings de guardado distintos de UTF-8.


### Fase 5 — dock de add-ons, acciones, widget de notas y cuarentena (23 dic 2026)

- **Contrato:** manifiesto opcional `actions` (hasta 4 `Etiqueta|clave`) y `widget`
  (`notas`). `manifest.tsv` añade `actions` y `widget`; el lector de Lino admite también las
  filas antiguas de 11 columnas. `lino_apps_validar.py` valida ambos campos (21 pruebas OK).
- **Dock:** Reasignar muestra los add-ons con su icono mini como `app:<id>` en una rejilla
  desplazable y persiste en `config/accesos.tsv`. La entrada de un add-on ausente/deshabilitado
  se omite sin romper el resto del dock. La pulsación larga de KindlePad mostró sus acciones
  `Nueva nota` y `Abrir archivo`; ésta exporta `LINO_APP_ACTION=abrir` y KindlePad 0.4 abre
  directamente el selector de archivos.
- **Widget de notas:** Lino lee `data/apps/<id>/widget.tsv` (`tipo=notas`, `titulo`, hasta 3
  `linea`, `pie`) y lo dibuja en Inicio debajo de Bible Study Hub. KindlePad 0.4 lo escribe
  atómicamente al abrir o guardar. PW3: primero se vio «Sin notas guardadas»; tras abrir
  `demo.txt` mostró nombre y tres líneas; tras borrar la página, escribir `Hola` y guardar,
  mostró `Hola`. Tocar la tarjeta abre KindlePad. Lino nunca escribe el widget.
- **Cuarentena:** `lino.sh` cuenta salidas con error por add-on (`data/apps/<id>/fallos`);
  tres seguidas crean `cuarentena` (epoch +300 s) y los intentos posteriores se omiten con
  «addon en cuarentena, no se lanza». Una salida 0 limpia ambos; al caducar se permite
  reintentar. El add-on temporal `prueba-falla` falló tres veces sin tumbar Lino; el cuarto
  intento se bloqueó y Lino volvió a iniciar. El add-on se borró después.
- **Estado final:** dock original restaurado (`biblia, folio, documentos, calendario`),
  `widget.tsv` de prueba eliminado y demo borrada; escaneo `addons: 3 apps`; PW3 en biblioteca
  de stock limpia, `FL=13`, `PS=0`. Hashes: Lino 1.016.976 bytes md5
  `ba9872dab9727f42e6061ff136e48aab`; `lino.sh` md5 `788259939f847fcb3b08f9a6de64b7ca`;
  KindlePad 0.4.0 854.384 bytes md5 `d9f62f0c9e931df7be372ada3a3a0de6` (commit `34bd95c`);
  capturas `126`…`134`.
- **Límites:** un solo tipo de widget (`notas`, el primer add-on habilitado que lo declare),
  sin reordenar widgets; la cuarentena expira a los 300 s y no hay UI para levantarla; borrar
  un add-on del dock no borra su id de `accesos.tsv` (si se reinstala, reaparece).
