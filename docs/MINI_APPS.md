# Mini-apps y add-ons de Lino — contrato v1

Estado: **fases 0–5 implementadas** (22–23 dic 2026). Contrato congelado para `api = 1`,
SDK gráfico con pantalla/táctil/tema/teclado, validador, escáner/registro, lanzamiento con
vuelta a Lino y tres apps reales en repositorios propios: **Archivos**, **Calculadora** y
**KindlePad** (0.4, hasta 2 MiB en páginas de 8 KiB, con acciones y widget de notas). La
fase 5 añade dock dinámico, acciones rápidas, widgets y cuarentena. Este documento es la
referencia para no acoplar las apps a `lino.c`.

## 1. Dos vías de extensión

| Vía | Dónde vive | Cómo se dibuja | Cuándo usarla |
| --- | --- | --- | --- |
| **Add-on Lino** | `/mnt/us/lino/apps/<id>/` | Binario propio con el SDK de Lino; ocupa la pantalla mientras está abierto | Mini-apps hechas específicamente para Lino |
| **Lanzador externo de Documentos** | `/mnt/us/documents/*.sh` | App de terceros con su propia interfaz (Folio, Bible Study Hub, KOReader…) | Apps ya existentes para Kindle |

Los lanzadores de Documentos y su escáner actual no cambian. Un `.sh` suelto en Documentos no
se convierte en add-on. Los add-ons son ejecutables ARM propios, con su código y su repositorio
fuera de Lino; el núcleo solo conoce el contrato y el registro que descubre sus manifiestos.

## 2. Paquete

```text
/mnt/us/lino/apps/<id>/
├── lino-app.tsv       manifiesto obligatorio
├── bin/<ejecutable>   ruta declarada en exec (relativa a esta carpeta)
├── icon.png           icono propio de la app
└── …                  recursos propios
```

`lino-app.tsv` es UTF-8, con una clave y un valor por línea separados por espacios o
tabuladores; las líneas vacías y las que empiezan por `#` se ignoran. Ejemplo de la plantilla:

```text
# lino-app 1
id          hola
name        Hola Lino
version     0.1.0
api         1
exec        bin/hola
icon        icon.png
summary     Plantilla mínima de add-on para Lino
```

### Campos v1

| Campo | Obligatorio | Regla |
| --- | --- | --- |
| `id` | sí | `[a-z][a-z0-9-]{1,31}`; identificador estable, sin espacios ni mayúsculas |
| `name` | sí | 1–60 caracteres imprimibles; es el nombre visible |
| `version` | sí | `MAJOR.MINOR.PATCH` con prelanzamiento/metadatos opcionales (`0.1.0`, `1.0.0-rc.1`) |
| `api` | sí | entero; esta versión de Lino solo acepta `1` |
| `exec` | sí | ruta relativa, regular y ejecutable, sin salir de la carpeta del paquete; sin argumentos |
| `icon` | sí | PNG cuadrado de 256–2048 px; el icono de la app, no un glifo de Lino |
| `summary` | no | hasta 140 caracteres; descripción corta para el gestor de apps |

Reglas para el escáner y el validador:

- Claves repetidas, campos obligatorios vacíos o claves mal formadas son error.
- Un campo desconocido se avisa y se ignora; los campos futuros (`actions`, `widget`,
  `capabilities`…) no forman parte de `api = 1` todavía.
- `exec` e `icon` se resuelven con `realpath` y deben quedar dentro del paquete; no se admiten
  rutas absolutas ni `..`. En el host Windows no se comprueba el bit ejecutable; en el Kindle sí.
- La carpeta se instala idealmente con el mismo nombre que `id`. Al escanear se ordena por
  carpeta y un `id` duplicado solo conserva la primera aparición válida; el resto se registra
  como aviso. Un paquete inválido se ignora sin afectar a Lino ni a las demás apps.
- El icono se convierte en tiempo de escaneo a las máscaras A8 que use Lino. La app entrega
  solo su PNG original; no se incrusta en el binario de Lino.

El validador de referencia es `sdk/validar_paquete.py`; su implementación canónica es
`lino_apps_validar.py`, compartida con el escáner del dispositivo. El escáner `lino_apps.py`
aplica estas reglas, genera la caché y los iconos.

## 3. Ciclo de vida

1. Lino escribe `/tmp/lino_lanzar` con `app:<id>` y termina con código **42** (el mismo
   mecanismo que ya usa para los lanzadores externos).
2. `lino.sh` valida el id contra `/mnt/us/lino/cache/apps/lanzar_<id>.sh` (generado por el
   escáner, nunca un comando del manifiesto), prepara las carpetas privadas de datos y el
   log, y ejecuta el binario con su carpeta como directorio de trabajo. La interfaz de
   Amazon sigue pausada: un add-on nativo dibuja en el framebuffer como Lino; no se reactiva
   `awesome` para él.
3. Mientras el add-on está abierto no corre Lino: hay un solo dueño de pantalla, táctil y
   framebuffer. La app recibe:

   | Variable | Contenido |
   | --- | --- |
   | `LINO_APP_ID` | id del manifiesto |
   | `LINO_APP_API` | `1` |
   | `LINO_APP_VERSION` | versión declarada por la app |
   | `LINO_APP_DIR` | ruta absoluta de su paquete |
   | `LINO_APP_DATA` | `/mnt/us/lino/data/apps/<id>/` |
   | `LINO_APP_CONFIG` | `/mnt/us/lino/config/apps/<id>/` |

4. Al salir el add-on —con `0` o con error— el supervisor registra el código, vuelve a
   escanear `/mnt/us/lino/apps/` y relanza Lino. Un fallo del add-on nunca deja la pantalla
   sin interfaz. La Fase 5 añadirá cuarentena ante bucles de fallo consecutivos.

El add-on no conserva estado visual entre aperturas: guarda lo que necesite en
`LINO_APP_DATA`. Los logs de supervisor van a `/mnt/us/lino/logs/lino.log` y la salida de la
app a `/mnt/us/lino/logs/apps/<id>.log`.

En `api = 1` no hay proceso residente, notificaciones ni servicio en segundo plano. El
usuario vuelve con la interfaz estándar del SDK (cabecera con atrás).

## 4. Descubrimiento e integración visual

El escáner `lino_apps.py` se ejecuta al arrancar Lino y después de volver de cualquier app
(incluidos los lanzadores externos). Lee los manifiestos, valida y genera de forma atómica
`/mnt/us/lino/cache/apps/manifest.tsv`, los iconos A8 (`icono_<id>.a8` de 160×240 para el
cajón e `icono_<id>_mini.a8` de 56×56 para listas) y los lanzadores
`lanzar_<id>.sh`. Lino los carga con `lino_apps.c/.h`, que expone
`lino_apps_total()`, `lino_app()`, `lino_apps_cargar()` y `lino_apps_liberar()`.

Variables de prueba: `LINO_APPS_DIR`, `LINO_APPS_CACHE`, `LINO_APPS_DATA` y
`LINO_APPS_CONFIG` para el escáner; `LINO_APPS_MANIFEST` para el lector de Lino.
Una carpeta `.disabled` dentro del paquete lo oculta en el siguiente escaneo.

Exposición por oleadas:

1. **Oleada 1 — automática:** todo add-on válido aparece en el cajón de aplicaciones y en
   Ajustes → Aplicaciones. Desaparece al borrar su carpeta o marcar `.disabled`.
2. **Oleada 2 — opcional:** puede colocarse en el dock mediante **Reasignar** como
   `app:<id>`; su icono puede ser el propio. Las acciones rápidas opcionales del manifiesto
   aparecerán en la tarjeta flotante de pulsación larga.
3. **Oleada 3 — widgets:** solo mediante un contrato de solo lectura
   `data/apps/<id>/widget.tsv` que la app actualiza atómicamente; Lino lo dibuja con su tema
   y diseño. No se lanzará una app para pintar el Inicio.

Un add-on quitado se omite del registro; si estaba en el dock, esa entrada se marca no
disponible o se omite sin romper la configuración.

## 5. SDK

`sdk/` contiene el contrato y las piezas mínimas para que cada app viva en su propio
repositorio:

- `include/lino_app.h` + `runtime/lino_app.c`: contrato y runtime de la Fase 3. `lino_app_iniciar("Título")`
  crea la pantalla, carga las fuentes Inter, abre el táctil con cola de toques y pinta la
  cabecera común con botón Atrás; `lino_app_raiz()` es el área de contenido;
  `lino_app_ejecutar()` atiende el táctil hasta que se pulsa Atrás y cierra la pantalla.
- `include/lino_ui.h` + `runtime/lino_ui.c`: paleta monocroma, fuentes (`lino_f_titulo`,
  `lino_f_cuerpo`, `lino_f_app`, `lino_f_texto`, `lino_f_micro`, `lino_f_boton`,
  `lino_f_display`, `lino_f_grande`) y ayudas `lino_ui_caja`, `lino_ui_texto`,
  `lino_ui_boton` (estilos claro/oscuro/borde) y `lino_ui_u`.
- `runtime/kindle_pantalla.c/.h` y `runtime/lino_teclado.c/.h`: copias de la Fase 3 del
  driver de tinta de Lino y del teclado general de BSH-LVGL para apps que los necesiten.
- `construir_addon.py`: compila `src/*.c` + runtime con `obj/liblvgl.a` de Lino (ARMv7
  estático, `-s`), copia manifiesto/icono y valida el paquete. Requiere Lino compilado,
  `ZIG`, `LVGL` y `LINO_CORE`. Las fuentes se leen en ejecución de `/mnt/us/lino` o
  `LINO_FONTS_DIR`.
- `validar_paquete.py`, `plantilla/` y `pruebas/`: contrato y pruebas de empaquetado.

Cada app enlaza esa biblioteca en su propio binario estático ARM; no se enlaza `lino.c`.
El runtime inicial está orientado a apps táctiles de una pantalla; aún no implementa powerd,
reposo/suspensión ni entrada por cruceta (PW3/PW4 con táctil).

## 6. Primeras apps

| App | id del paquete | Objetivo | Lo que ejercita |
| --- | --- | --- | --- |
| **KindlePad** | `kindlepad` | Bloc de notas de texto plano tipo Notepad: entra al editor, abre archivos de texto y guarda como con extensión libre | **Icono propio** (`icon.png` propio de KindlePad), teclado general, edición/deshacer, guardar cualquier ruta y confirmación de cambios |
| **Calculadora** | `calculadora` | Operaciones aritméticas básicas en tinta | App mínima sin teclado ni persistencia; piloto técnico del empaquetado y del SDK |
| **Archivos** | `archivos` | Explorador del almacenamiento del Kindle para ver carpetas, archivos y sus datos; empieza en solo lectura | Permisos, navegación por `/mnt/us/`, listas y manejo de muchos elementos |

Orden de desarrollo propuesto:

1. **Calculadora**: la vertical más pequeña para validar SDK, icono propio, lanzamiento y
   vuelta a Lino en el PW3.
2. **KindlePad**: primer app de producto. Su icono se diseña en su propio repositorio; usa el
   teclado general y funciona como Notepad: abre cualquier archivo de texto y guarda como
   texto plano con la extensión que elija el usuario.
3. **Archivos**: navegación de solo lectura por `/mnt/us/` con migas de pan y metadatos
   (nombre, tamaño, fecha, tipo); operaciones de escritura solo con confirmación en una
   fase posterior.

Todas se construyen como ejecutables independientes y se instalan copiando su carpeta en
`/mnt/us/lino/apps/`. Ninguna añade código a `lino.c`.

## 7. Fases

| Fase | Entrega | Criterio para cerrar |
| --- | --- | --- |
| **0 — Contrato** | Hecha: este documento, `sdk/`, validador, plantilla compilable y pruebas | La plantilla empacada valida; los casos inválidos se rechazan |
| **1 — Registro** | Hecha: `lino_apps.py`, `lino_apps_validar.py`, caché de apps/iconos y `lino_apps.c/.h` | Copiar una carpeta válida la registra; un manifiesto roto no afecta a Lino |
| **2 — Lanzar y volver** | Hecha: `app:<id>` en `lino.sh`, cajón y Ajustes → Aplicaciones | Un add-on real abre, sale y Lino vuelve en el PW3 |
| **3 — SDK y primera vertical** | Hecha: SDK gráfico, `construir_addon.py` y **Calculadora** en su propio repo | Calculadora se instala y funciona desde el cajón |
| **4 — KindlePad y Archivos** | Hecha y revisada: KindlePad 0.2 (icono propio, editor de texto plano tipo Notepad con abrir/guardar como libre); Archivos en solo lectura | Ambas se instalan por separado y vuelven a Lino; KindlePad abre texto, guarda con extensión libre y conserva cambios |
| **5 — Dock, widgets y dureza** | Hecha: `app:<id>` en dock/Reasignar, `actions`, widget de notas y cuarentena | Reasignar persiste; widget se actualiza; borrar/crashear una app no rompe Lino |

La Fase 0 no modifica `lino.c`, `lino.sh` ni el binario actual de Lino.

## 8. Estado verificado (fases 0–2, 22 dic 2026)

- Build de Lino: **1.011.088 bytes**, md5 `6a74788295402cbe35710b2d39fabc79`.
  `lino.sh` `291281e18c772c17bfcfaf8d5716cfd2`, `lino_apps.py`
  `07ea2500fce148e612cbff6e18498c55`, `lino_apps_validar.py`
  `7f4a53b30e4f2b0b6ff942e27e56c96f`.
- **18 pruebas** (`sdk/pruebas`): 13 de contrato y 5 del escáner (paquete válido,
  inválido, `.disabled`, id duplicado y limpieza de caché). La plantilla ARM valida y los
  add-ons inválidos se omiten con diagnóstico.
- **PW3 con la plantilla temporal `hola`:** el cajón mostró **Hola Lino** antes de los nueve
  lanzadores; Ajustes → Aplicaciones mostró la tarjeta `Hola Lino 0.1.0` con descripción.
  Al tocar la tarjeta, Lino salió con 42, el supervisor registró `app solicitada: app:hola`,
  `addon solicitado: hola` y la salida de la app fue `0`, con
  `logs/apps/hola.log` = «Hola desde hola (api 1)» / datos en `/mnt/us/lino/data/apps/hola`.
  Después volvió solo a Lino (PID nuevo) y reescaneó `addons: 1`.
- **Interfaz pausada durante el add-on:** se sustituyó temporalmente el ejecutable por uno
  que duerme 8 s; en marcha, `lino` no estaba y `awesome` seguía en estado `T`. La pantalla
  mantuvo el último cuadro de Lino, sin que la biblioteca de Amazon la tapara. Al salir
  volvió Lino (PID nuevo).
- **Corrección del validador en el PW3:** `os.access(X_OK)` devolvía `False` en `/mnt/us`
  (FUSE) aunque el archivo fuera 0777; ahora se comprueban los bits de ejecución del modo
  POSIX. Tras el arreglo el escáner aceptó el paquete.
- **Limpieza:** se borró el add-on temporal, el supervisor volvió a registrar
  `addons: 0 apps` y vació iconos/lanzadores de la caché. El PW3 quedó con Lino abierto,
  brillo 13, `PS=0`, sin add-ons de prueba.

Capturas: `80_fase10_pw3_cajon_addon.png`, `81_fase10_pw3_ajustes_apps.png`,
`82_fase10_pw3_addon_en_marcha.png`, `83_fase10_host_cajon_addons.png`,
`84_fase10_host_ajustes_apps.png`.

No estaban en aquella entrega: KindlePad, Archivos, el interruptor UI de
habilitar/deshabilitar (por ahora se usa el archivo `.disabled`), las acciones rápidas, el dock
dinámico y los widgets de add-ons. KindlePad y Archivos se añadieron en la fase 4 (sección 10).


## 9. Fase 3 — SDK gráfico y Calculadora (22 dic 2026)

- **SDK gráfico:** `sdk/runtime/lino_app.c` + `lino_ui.c` y cabeceras públicas
  `lino_app.h`/`lino_ui.h`. `lino_app_iniciar()` pinta una pantalla blanca con cabecera
  (círculo Atrás + título), carga Inter desde `/mnt/us/lino`, crea el táctil y entrega la
  zona de contenido; `lino_ui_boton()` y `lino_ui_texto()` aplican el tema de Lino.
- **Empaquetado:** `sdk/construir_addon.py` compila las fuentes de la app + runtime con
  `liblvgl.a` de Lino, enlaza estático ARMv7 y valida el paquete final.
- **Calculadora 0.1.0:** repositorio hermano `C:\code projects\lino-apps\calculadora`
  (código, icono PNG propio y manifiesto). Interfaz: tarjeta de lectura con expresión y
  número grande; teclas C, Borrar, %, ÷, ×, −, +, 0–9, punto y =; estilos claro/borde/negro.
  Operaciones: +, −, ×, ÷ con decimales, porcentaje, borrado y error en división por cero.
  binario ARM estático de **811.112 bytes**.
- **Instalada en el PW3** en `/mnt/us/lino/apps/calculadora/`; el escáner la detecta
  (`addons: 1 apps`, `Calculadora | calculadora | v0.1.0`), aparece como primera app del
  cajón con su icono propio y se abre/cierra con Atrás. **Pruebas táctiles reales:**
  `12 + 34 = 46`, `7 × 8 = 56`, `1.5 + 2.25 = 3.75`, `1 ÷ 0 = Error`, `50 % = 0.5`,
  `123` → Borrar = `12`; Atrás devolvió a Lino con PID nuevo.
- **Supervisor:** durante la prueba se detectó que el watchdog de procesos nuevos de
  `lino.sh` confundía `kworker`/`dropbear` con la app al volver de Calculadora y no relanzaba
  Lino. Se excluye de ese watchdog a los add-ons: su lanzador hace `exec`, por lo que `wait`
  ya espera a la app. `lino.sh` final: md5 `5a89530de5209052d8fa139a7fc0e018`.
- **Estado del PW3:** Calculadora instalada; Lino abierto en Inicio, brillo 13, `PS=0`.
  Capturas: `85_fase11_pw3_cajon_calculadora.png` … `92_fase11_pw3_calculadora_borrar.png`.


## 10. Fase 4 — KindlePad y Archivos (22 dic 2026)

- **KindlePad 0.1.0**: repositorio hermano `C:\code projects\lino-apps\kindlepad` (commit
  `6679253`), icono PNG 512×512 propio, binario ARM estático **830.576 bytes**,
  md5 `785c52b85526b14f319a89a2cedc810f`. Lista de notas con título, extracto y fecha; editor
  multilínea con el teclado general de BSH-LVGL; autoguardado en
  `/mnt/us/lino/data/apps/kindlepad/notes/nota_<época>.txt`; botones **Nueva nota**,
  **Volver** y **Guardar**. Vaciado el texto de una nota existente, su archivo se elimina.
  **PW3:** con toques reales se escribió `Hola`, salto de línea y `Mundo`; el archivo se creó
  al teclear, Guardar volvió a la lista «1 nota», tocar la tarjeta reabrió el texto y tras
  Atrás → relanzar KindlePad la nota seguía allí. La nota de prueba se borró al terminar.
- **Archivos 0.1.0**: repositorio hermano `C:\code projects\lino-apps\archivos` (commit
  `cb10f0f`), icono PNG 512×512 propio, binario ARM estático **823.064 bytes**,
  md5 `36da177e73974a9097121a4957e9891e`. Explorador de **solo lectura** desde `/mnt/us`
  (orden: carpetas primero, luego archivos, por nombre), botón **Subir** con límite en la
  raíz, ficha de archivo con tipo, tamaño en bytes, fecha de modificación y ruta. **PW3:**
  recorrido `/mnt/us` → `documents` → `lino`, ficha de `Inter-Bold.ttf` (410.6 KB, 420.428
  bytes, 21/12/2026 11:49:30, ruta completa), Volver y Subir de nuevo hasta la raíz. No
  escribe, renombra ni borra.
- **Estado del PW3:** instalados `archivos`, `calculadora` y `kindlepad`; el cajón muestra
  los tres (`addons: 3 apps`, `Archivos | archivos | v0.1.0`,
  `Calculadora | calculadora | v0.1.0`, `KindlePad | kindlepad | v0.1.0`). Lino sigue en
  Inicio, brillo 13, `PS=0`; sin cambios de binario Lino ni de `lino.sh` en esta fase.
  Capturas `93_fase12_pw3_cajon_tres_addons.png` … `101_fase12_pw3_archivos_detalle.png`.
- Pendiente de fases posteriores: interruptor UI de habilitar/deshabilitar, botón explícito
  de borrar nota, dock dinámico, acciones rápidas y widgets de add-ons. El SDK sigue siendo
  táctil y de una pantalla (sin powerd/reposo ni cruceta K4).


## 11. Revisión KindlePad 0.2.0 — editor de texto plano tipo Notepad (22 dic 2026)

- **Repositorio y binario:** `C:\code projects\lino-apps\kindlepad`, commit `ab24366`;
  binario ARM estático **846.120 bytes**, md5 `9627751a3149388e39c48b254ea393d1`; versión
  `0.2.0`. Sustituye la lista de notas y el autoguardado de 0.1 por un editor de documentos.
- **Interfaz:** al abrir se entra directamente al editor (`Sin título.txt`, teclado BSH-LVGL
  visible). Barra superior compacta: **Nuevo**, **Abrir**, **Guardar**, **Guardar como**,
  **Editar**; debajo, nombre de archivo y estado **Sin cambios** / **Modificado**. Editor
  con selección por arrastre. El botón Atrás de la cabecera y Nuevo / Abrir piden confirmación
  cuando hay cambios sin guardar (Descartar / Cancelar).
- **Abrir cualquier texto:** navegador de solo lectura integrado desde `/mnt/us/documents`
  (Subir hasta `/mnt/us`), lista carpetas y archivos de cualquier extensión. Al tocar un
  archivo prueba a leerlo como texto: UTF-8 (con o sin BOM), UTF-16 con BOM y fallback
  Latin-1. Un archivo sin bytes nulos y con proporción baja de caracteres de control se
  muestra; los binarios se rechazan con «No se pudo abrir: No parece un archivo de texto».
  Se normalizan los saltos de línea al abrir. Límite de lectura/entrada: 64 KiB de archivo
  (se avisa si se trunca); máximo del editor 128 KiB. El contenido y la extensión no se
  validan semánticamente: `.json`, `.xml` o `.sh` se editan como texto plano.
- **Guardar como:** campo único de ruta completa editado con el mismo teclado, prellenado con
  la ruta actual o `<carpeta>/Sin título.txt`; las rutas relativas se resuelven en la última
  carpeta usada. Extensión libre y sin validación (`.txt`, `.json`, `.xml`, `.sh`, …), texto
  guardado en UTF-8 sin BOM mediante archivo temporal y `rename`. **Guardar** reutiliza la ruta
  actual. Después del diálogo el teclado se reenfoca al documento con `kt_set_campo()`.
- **Editar:** Deshacer, Rehacer, Cortar, Copiar, Pegar, Seleccionar todo, Borrar todo e
  Insertar fecha y hora. La pila de deshacer agrupa ráfagas de tecleo (~1,2 s; 24 niveles) y
  también guarda operaciones de edición; el portapapeles es interno de la sesión. La selección
  usa las selecciones del label del `lv_textarea` con índices de carácter UTF-8 convertidos a
  bytes. El estado se recalcula contra el último texto abierto/guardado.
- **SDK (Lino):** `lino_app_al_atras(int (*cb)(void))` permite interceptar el Atrás de la
  cabecera (devolver 0 para quedarse, 1 para salir); `lino_ui_boton_f()` añade botón con
  fuente elegida para barras compactas. No cambia el binario de Lino ni `lino.sh`; se enlazan
  en el próximo binario de add-on (KindlePad 0.2 ya los usa).
- **Verificado en PW3 (toques reales):** abrir `prueba.json`, `prueba.xml`, `script.sh`,
  `notas.txt` y `utf16.txt` mostró su texto; `binario.bin` (cabecera PNG) fue rechazado;
  `notas.txt` editado con una `H` pasó a «Modificado»; Deshacer devolvió a «Sin cambios»;
  Guardar como cambió la extensión a `.json`, guardó y al cerrar el diálogo el teclado siguió
  editando el documento (se añadió `X` y Guardar escribió el archivo); Seleccionar todo
  resaltó el texto, Copiar → Borrar todo → Pegar restauró el texto; Nuevo con cambios pidió
  confirmación, Descartar dejó un documento nuevo; Atrás mostró la confirmación de cambios.
  Los archivos temporales (`/mnt/us/documents/0_kp_prueba`) se borraron al terminar.
- **Estado final del PW3:** `archivos`, `calculadora`, `kindlepad` instalados; KindlePad
  0.2.0 en `/mnt/us/lino/apps/kindlepad/`; Lino abierto en Inicio, FL=13, PS=0; sin datos de
  notas antiguas. Capturas `102_fase13_pw3_kindlepad_editor_inicial.png` …
  `114_fase13_pw3_kindlepad_nuevo_tras_descartar.png`.
- **Limitaciones actuales:** la selección de texto es por arrastre y el portapapeles no cruza
  sesiones; no hay Buscar/Reemplazar ni resaltado de sintaxis; los archivos se guardan siempre
  como UTF-8 con saltos LF; los archivos de entrada mayores de 64 KiB se truncan. No se tocó
  Archivos ni Calculadora.


## 12. KindlePad 0.3 — archivos de hasta 2 MiB en páginas (23 dic 2026)

- **Versión:** repo `C:\code projects\lino-apps\kindlepad`, commit `64fa533`; binario ARM
  estático **852.752 bytes**, md5 `67c2e590a6c805ca97eee29d872645ae`; manifiesto `0.3.0`.
  Sustituye el límite de 64 KiB de 0.2 por un máximo duro de **2 MiB = 2.097.152 bytes**.
- **Límite:** si el archivo supera 2 MiB se rechaza al abrir con «El archivo supera el límite
  de 2 MiB»; no se trunca. Al teclear, una edición que haga que el documento supere 2 MiB se
  revierte y muestra «Límite de 2 MiB alcanzado». La comprobación es en bytes UTF-8: no bastaba
  `lv_textarea_set_max_length()` porque LVGL cuenta caracteres (un acento ocupa 2 bytes).
- **Paginación:** el texto se trocea al abrir en páginas de unos **8 KiB**, buscando el último
  salto de línea en los 512 bytes anteriores al corte y si no hay salto, retrocediendo hasta
  un límite de carácter UTF-8. Hasta **400 páginas**. Las páginas iniciales pueden crecer al
  editar (el límite es el documento completo). Se probó antes con páginas de 64 KiB: LVGL
  tardaba minutos en maquetar la primera; 8 KiB tarda unos segundos para un archivo de 2 MiB.
- **Barra de página:** `Página X de Y`, botones **Ir a** (diálogo con campo numérico y el
  teclado compartido), **Anterior** y **Siguiente**. Solo se carga en `lv_textarea` la página
  visible. Al abrir, el cursor queda al final de la primera página; al cambiar de página,
  al inicio.
- **Deshacer/Rehacer por página:** pilas de 24 niveles con presupuesto de 4 MiB de
  instantáneas de la página actual. Al cambiar de página se limpian las pilas; no se puede
  deshacer una edición de otra página. Los cambios hechos en páginas ya visitadas permanecen
  en `paginas[]` y se incluyen al guardar. `Editar → Borrar página` y selección/cortar/copiar/
  pegar trabajan solo sobre la página visible. `Guardar` escribe todas las páginas en orden.
  La referencia de cambios es el documento completo concatenado; tras deshacer se compara
  para volver a «Sin cambios» cuando corresponde.
- **SDK:** `lino_app_ejecutar()` añade un vigilante cada 700 ms (`kp_fb_ajeno()` /
  `kp_fb_restaurar()`); `cvm` sigue vivo con los add-ons y durante la prueba de archivos
  grandes repintó portadas encima de la lista del selector de KindlePad.
- **Verificado en PW3 (23 dic):** `exacto_2m.txt` (2.097.152 B) abrió en **259 páginas**;
  `grande.txt` (2.000.000 B) abrió en **247**; `exceso_2m.txt` (2.097.153 B) fue rechazado con
  el aviso; en el archivo exacto, intentar teclear una letra la revirtió y mostró «Límite de
  2 MiB alcanzado»; tras editar con `A` la página 1 de `grande.txt`, Deshacer devolvió a
  «Sin cambios»; se volvió a editar y se pasó a la página 2: Deshacer mostró «Nada que
  deshacer en esta página», y al volver a la página 1 la edición seguía; Guardar produjo un
  archivo de 2.000.001 bytes con md5 `30bd9e3bb8b10000c4682f5f0ede85c1` (el esperado);
  **Ir a 247** llevó a «Página 247 de 247» con la última línea `fina`. El archivo de prueba y
  su carpeta `0_kp_grande` se borraron al terminar.
- **Salida de Lino:** `lino.sh` guarda `/dev/fb0` en `/tmp/lino_fb_entrada.raw` antes de
  `pausar_interfaz` y exporta `LINO_FB_ENTRADA`; `kindle_pantalla.c` usa esa copia en
  `kp_crear()` y `kp_cerrar()` espera al GC16 con `kp_esperar()`. Binario Lino 1.011.296 bytes
  md5 `fe3e9f9f9865abf04bcc48c46d1a786d`; `lino.sh` md5 `582edb3f4a6c9f970d2d88f27fa144b7`.
  PW3: tras Salir a la biblioteca, la pantalla restaurada quedó limpia y su menú superior
  respondió a un toque; awesome/Juno/cvm en S. Capturas `115`…`125`.
- **Limitaciones actuales:** la selección es por arrastre y el portapapeles es de sesión; no
  hay Buscar/Reemplazar ni resaltado; siempre se guarda UTF-8 con LF. La página puede crecer
  hasta el total de 2 MiB; no hay repartición automática de una página que crezca mucho (el
  Deshacer está acotado por presupuesto). Archivos sigue siendo de solo lectura.


## 13. Fase 5 — dock dinámico, acciones, widget y cuarentena (23 dic 2026)

- **Manifiesto:** se añaden los campos opcionales `actions` y `widget`. `actions` admite hasta
  4 acciones `Etiqueta|clave` separadas por `;` (etiqueta 1–32 caracteres imprimibles, clave
  `[a-z][a-z0-9-]{0,23}` sin duplicados). `widget` es un tipo corto `[a-z][a-z0-9-]{0,23}`;
  Lino reconoce `notas`. Siguen siendo errores las claves mal formadas, repetidas o los campos
  desconocidos (se avisa y se ignoran). `lino_apps_validar.py` canónico y `sdk/validar_paquete.py`
  validan ambos campos; 21 pruebas pasan.
- **Registro:** `manifest.tsv` añade dos columnas al final (`actions`, `widget`) después de
  `resumen`; `lino_apps.c` lee 13 columnas y admite las 11 antiguas. `LinoMiniApp` guarda
  `acciones[4]` (etiqueta y clave) y `widget`.
- **Dock:** *Reasignar* ofrece los seis accesos integrados y todos los add-ons instalados con su
  icono mini 56×56 como `app:<id>`. La rejilla es de dos columnas y se desplaza si hay más de
  seis filas. La elección se guarda en `config/accesos.tsv` y persiste entre lanzamientos de
  Lino. Si un add-on del dock desaparece o se deshabilita, su entrada se omite al dibujar
  (no rompe el resto) y vuelve si se reinstala. El dock sigue siendo de 5 plazas.
- **Acciones rápidas:** la tarjeta flotante de pulsación larga de un add-on muestra sus
  `actions` antes de Quitar/Mover/Reasignar/Cancelar. Al elegir una, Lino escribe dos líneas
  en `/tmp/lino_lanzar` (`app:<id>` y la clave); `lino.sh` valida la clave (`[a-z0-9-]`,
  ≤24), la pasa al lanzador como `LINO_APP_ACTION` y sigue el camino normal de app → vuelta a
  Lino. La tarjeta sigue mostrando el nombre de la acción registrada en el manifiesto.
- **Widget de notas:** Lino lee `data/apps/<id>/widget.tsv` solo para add-ons cuyo manifiesto
  declara `widget=notas`. Formato: `tipo	notas`, `titulo	…`, hasta tres `linea	…` y
  `pie	…`; las líneas `#` se ignoran y se recortan a los tamaños internos. Lino lo dibuja en
  Inicio debajo de la tarjeta de Bible Study Hub (blanco, borde de Lino, icono de notas,
  título, tres líneas y pie); tocar la tarjeta abre el add-on. Lino nunca escribe ese archivo.
  La app lo reemplaza con `temp + rename`. Si el add-on declara el widget pero aún no hay
  archivo, se ve el estado «Sin notas guardadas».
- **KindlePad 0.4.0:** repo `lino-apps/kindlepad`, commit `34bd95c`; binario 854.384 bytes
  md5 `d9f62f0c9e931df7be372ada3a3a0de6`. Manifiesto con
  `actions Nueva nota|nueva; Abrir archivo|abrir` y `widget notas`. Respeta
  `LINO_APP_ACTION=abrir` abriendo el selector de archivos al arrancar. Escribe
  `widget.tsv` atómicamente al abrir o guardar: título = nombre del archivo, tres primeras
  líneas no vacías del documento y pie = `KindlePad · N páginas`.
- **Cuarentena:** `lino.sh` cuenta las salidas con código distinto de 0 por add-on en
  `data/apps/<id>/fallos`. Tras tres consecutivas escribe `data/apps/<id>/cuarentena` con
  epoch + 300 s, registra «addon en cuarentena 300s» y las peticiones siguientes se omiten
  con «addon en cuarentena, no se lanza» (Lino vuelve igualmente). Una salida normal
  (código 0) borra ambos archivos; al expirar el plazo se permite reintentar. El contador no
  afecta a lanzadores externos.
- **Verificado en PW3 (23 dic):** el widget aparece en Inicio aunque todavía no haya archivo
  (estado vacío). *Ajustes → Reasignar* mostró los 3 add-ons además de los integrados; asigné
  `app:kindlepad` al primer hueco, persistió en `config/accesos.tsv` y siguió en el dock tras
  entrar y salir de aplicaciones. La pulsación larga de KindlePad mostró **Nueva nota** y
  **Abrir archivo**; elegir *Abrir archivo* lanzó KindlePad con el selector de archivos.
  Abrí `demo.txt` y el widget de Inicio pasó a mostrar su nombre y primeras líneas; después
  borré la página, escribí `Hola`, guardé y el widget mostró `Hola` (el archivo
  `widget.tsv` se actualizó atómicamente). Se creó un add-on temporal `prueba-falla`
  (script que devuelve 1): tres lanzamientos volvieron a Lino con `fallos=3` y
  `cuarentena`; el cuarto registró «addon en cuarentena, no se lanza» y Lino volvió a iniciar.
  Luego se borró el add-on temporal y el archivo de prueba; al reiniciar el escáner volvió a
  `addons: 3 apps`. El dock se restauró a `biblia, folio, documentos, calendario`, se borró
  el `widget.tsv` de prueba (vuelve el estado vacío) y el PW3 quedó en la biblioteca de stock
  limpia, `FL=13`, `PS=0`. Capturas `126`…`134`.
- **Hashes Lino:** binario 1.016.976 bytes md5 `ba9872dab9727f42e6061ff136e48aab`;
  `lino.sh` 11.306 bytes md5 `788259939f847fcb3b08f9a6de64b7ca`; `lino_apps.py`
  `c643ee89ba68b5d518fab1a25bbfd6c1`; `lino_apps_validar.py`
  `f9b9bb2e961ef02042851447c9d616a6`.
- **Límites de la fase:** el widget dibujado es el tipo «notas» (se muestra el primer add-on
  habilitado que lo declare); no hay reordenación múltiple de widgets ni widgets genéricos por
  archivo sin manifiesto. La cuarentena es local al supervisor y expira a 300 s; no hay UI
  para levantar/ocultar apps salvo `.disabled` y Reasignar. La eliminación de un add-on en el
  dock se omite sin borrar la entrada de `accesos.tsv` (si vuelve, reaparece).
