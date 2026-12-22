# Lino Tableta: de inicio a tableta de tinta electrónica

Estado: **propuesta de diseño v2** (21 dic 2026). La versión 0.1 ya funciona en el PW3; este
documento define cómo convertirla en una shell completa, con páginas de inicio, cajón de
aplicaciones, widgets y mini-apps.

## 1. Idea y principios

Lino no intenta imitar píxel a píxel a Android. Quiere dar la misma sensación de tableta
—varias pantallas, aplicaciones, widgets y controles al alcance— sobre una pantalla de tinta:

- **Tinta primero.** Sin color, sombras ni animaciones largas. Jerarquía por tamaño, peso,
  espacio y un único bloque negro. Refrescos completos en cambios de página/app; parciales
  para el reloj, el teclado y los widgets.
- **Toque grande.** Ningún objetivo menor de 64 px; los botones principales miden 100–150 px.
  Gestos con umbral y estado claro, nunca dependientes de arrastrar y soltar con precisión.
- **Un solo dueño de la pantalla.** Las mini-apps integradas viven en el mismo binario de Lino.
  Las apps externas (BSH-LVGL, Consola, KAP, futuro KOReader) siguen el protocolo de hand-off
  ya probado con salida 42; nunca hay dos apps LVGL pintando a la vez.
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
       ├─ tocar Apps / deslizar arriba ─► Cajón de apps
       │                                      └─ abre mini-app integrada o externa
       ├─ deslizar arriba desde la barra ─► Panel de control/notificaciones
       └─ engranaje / tienda de apps ─► Ajustes (mini-app interna)
```

### 2.1 Página 0 — Inicio

Se conserva la identidad actual: reloj grande, fecha y saludo; barra de estado con campana y
contador; tarjeta Continuar para Bible Study Hub; ocho accesos en rejilla 4 × 2. La primera
fila se convierte en el centro de la tableta:

| Fila | Accesos propuestos |
| --- | --- |
| 1 | **Apps** (cuadrícula, abre el cajón), **Calendario**, **Notas**, **Ajustes** |
| 2 | **Biblia** (BSH-LVGL), **Panel**, **Calculadora**, **Wi-Fi** |

`Refrescar` y `Reposo` ya están en el panel de control y dejan de duplicarse en Inicio.
`Acerca de` pasa a Ajustes. La primera fila negra puede ser **Apps**; Calendario y Notas son
las dos primeras mini-apps.

Al pie: indicador de páginas (dos puntos), botón **Organizar** y la píldora del sistema. Un
deslizamiento horizontal sobre cualquier zona libre (o desde el tercio inferior) cambia de
página; el gesto vertical desde la barra superior sigue abriendo el panel.

La tarjeta de ayuda «Panel de notificaciones» puede convertirse en una tarjeta de una sola
línea sobre el indicador, o desaparecer cuando el chevron de la barra y el hábito ya estén
asentados. Se decidirá con el uso, no hace falta forzarla ahora.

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

### 2.3 Cajón de apps

Una pantalla completa, con una rejilla de 4 columnas y grupos:

- **Lino:** Calendario, Notas, Calculadora, Archivos, Ajustes.
- **Accesos externos:** Bible Study Hub, Consola, Buffy Task Manager, Reproductor (KAP) y
  Biblioteca Kindle, cada uno con una flecha/insignia que indica que cambia de app.

Se abre desde el acceso **Apps** o deslizando hacia arriba desde el borde inferior de Inicio
(excepto si empieza sobre un widget pulsable). Una fila de chips —**Todas**, **Lino**,
**Accesos**— filtra la rejilla, como en un cajón de Android. En la Fase 1 el registro contiene
Ajustes, Acerca de, Bible Study Hub y Biblioteca Kindle; las demás entran con sus fases. El
buscador llega más adelante.

La rejilla de apps no es una lista de iconos dibujada a mano: se genera del registro de
mini-apps. Añadir una app será registrarla y, si es externa, añadir su entrada al supervisor.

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
con precisión al tirador.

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

Configuración inicial de ejemplo (`config/inicio.tsv`):

```text
# version 1
# pagina  widget       variante  columna  fila
1         calendario   grande    0        0
```

Validación al leer: si una variante no existe o se sale de la rejilla, se usa la variante por
defecto y se escribe una línea en el log; nunca se rompe el inicio.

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
- **Diálogo Nuevo evento:** fecha seleccionada, campo de título con teclado en pantalla LVGL
  (estilo monocromo, Montserrat 28 para los símbolos del teclado), hora con −30/+30 en pasos
  de media hora, **Guardar** y cancelar. Valida título no vacío y guarda en el día elegido.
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
- **Apps integradas primero, procesos después.** Las mini-apps en el mismo binario dan un
  aspecto coherente y no multiplican los problemas de memoria/tinta. Las externas siguen el
  protocolo ya probado (un dueño de pantalla, salida 42).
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
