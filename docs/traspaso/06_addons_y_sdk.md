# 06 — Add-ons, SDK y contrato `api = 1`

Documento normativo completo: [`../MINI_APPS.md`](../MINI_APPS.md). Aquí se resume lo
necesario para trabajar en el código y para crear o migrar apps.

## 1. Dos vías de extensión

| Vía | Dónde vive | Interfaz | Uso |
| --- | --- | --- | --- |
| **Add-on Lino** | `/mnt/us/lino/apps/<id>/` | Binario propio con el SDK; ocupa toda la pantalla | Mini-apps nativas para Lino |
| **Lanzador de Documentos** | `/mnt/us/documents/*.sh` | App de terceros con su UI (Folio, BSH, KOReader…) | Apps ya existentes |

Un `.sh` suelto en Documentos no se convierte en add-on. Los add-ons **no se enlazan dentro
de `lino.c`** ni añaden código al núcleo.

## 2. Paquete y manifiesto

```text
/mnt/us/lino/apps/<id>/
├─ lino-app.tsv       manifiesto obligatorio (UTF-8)
├─ bin/<ejecutable>   ruta declarada en exec (relativa al paquete)
├─ icon.png           icono cuadrado 256–2048 px
└─ …                  recursos propios
```

`lino-app.tsv`: clave y valor por línea separados por espacios/tabs; líneas vacías y `#` se
ignoran; clave repetida o mal formada = error; campo desconocido = aviso e ignorar.

```tsv
# lino-app 1
id          hola
name        Hola Lino
version     0.1.0
api         1
exec        bin/hola
icon        icon.png
summary     Plantilla mínima de add-on para Lino
actions     Nueva nota|nueva; Abrir archivo|abrir
widget      notas
```

| Campo | Oblig. | Regla |
| --- | --- | --- |
| `id` | sí | `^[a-z][a-z0-9-]{1,31}$` (2–32, minúsculas/cifras/guion, empieza en minúscula); nombre de la carpeta |
| `name` | sí | 1–60 caracteres imprimibles |
| `version` | sí | semver `MAJOR.MINOR.PATCH` con prelanzamiento/metadatos opcionales |
| `api` | sí | entero; solo `1` |
| `exec` | sí | ruta relativa POSIX, sin `\`, sin absoluta ni `..`, dentro del paquete, archivo existente y ejecutable (bits POSIX); sin argumentos |
| `icon` | sí | PNG cuadrado, lado 256–2048 px (se valida con Pillow) |
| `summary` | no | 1–140 caracteres imprimibles |
| `actions` | no | hasta 4 `Etiqueta|clave` separadas por `;`; etiqueta 1–32 imprimibles; clave `^[a-z][a-z0-9-]{0,23}$`; sin duplicados |
| `widget` | no | `^[a-z][a-z0-9-]{0,23}$`; hoy solo `notas` se dibuja |

- `.disabled` dentro del paquete oculta la app en el siguiente escaneo (no hay interruptor UI).
- Id duplicado: se conserva la primera carpeta válida; el resto se ignora con aviso.
- Validador canónico: `lino_apps_validar.py` (`validar_paquete()` devuelve
  `{ok, errores, avisos, datos, carpeta}` sin lanzar excepciones). Fachada:
  `sdk/validar_paquete.py [--json] <carpeta>` (código 0 = OK, 1 = ERROR).

## 3. Descubrimiento: `lino_apps.py` → `lino_apps.c`

`lino_apps.py` (en `lino.sh` en cada arranque y tras volver de apps):

1. Recorre en orden alfabético `/mnt/us/lino/apps/*` (ignora `.*`), salta `.disabled`.
2. Valida cada carpeta con `lino_apps_validar.validar_paquete()`.
3. Convierte el PNG a máscaras A8: `icono_<id>.a8` (160×240, cajón) y
   `icono_<id>_mini.a8` (56×56, listas y dock), con fondo blanco si tiene transparencia y
   autocontraste.
4. Escribe `lanzar_<id>.sh` (atómico, 0755): `cd` a la carpeta real del paquete, `export` de
   `LINO_APP_ID/API/VERSION/DIR/DATA/CONFIG` (crea las dos carpetas privadas) y `exec` al
   ejecutable.
5. Borra de la caché iconos y lanzadores que ya no corresponden a ningún add-on.
6. Escribe `cache/apps/manifest.tsv` de forma atómica (13 columnas, ver
   [`05_datos_y_persistencia.md`](05_datos_y_persistencia.md)).

`lino_apps.c` lee el manifiesto al arrancar (`lino_apps_cargar()`), carga iconos y expone:
`lino_apps_total()`, `lino_app(i)` (`LinoMiniApp *`), `lino_app_por_id(id)`,
`lino_widget_cargar(app, &widget)`, `lino_apps_liberar()`. Límites:
`LINO_MAX_MINI_APPS 32`, `LINO_MAX_ACCIONES 4`, iconos ≤512 px por lado.

## 4. Ciclo de vida de un add-on

```text
[Lino] usuario toca add-on (cajón, Ajustes→Aplicaciones, widget o dock)
   │  escribe /tmp/lino_lanzar:  app:<id>   [y línea 2: clave de acción]
   │  codigo_salida = 42  →  cb_salir()
   ▼
[main.c] kp_cerrar_sin_restaurar() y return 42
   ▼
[lino.sh] valida id y ruta cache/apps/lanzar_<id>.sh
   │  comprueba cuarentena (data/apps/<id>/cuarentena)
   │  ejecuta lanzador con LINO_APP_ACTION=<clave>  (sin reactivar Amazon)
   │  wait al lanzador (que hace exec del binario)
   │  registrar_resultado_addon(rc, id): fallos/cuarentena
   │  bucle: pausar_interfaz → escanear → relanzar Lino
   ▼
[Add-on] lino_app_iniciar(titulo) → UI → lino_app_ejecutar() → Atrás
   │  sale con 0 (o error)
   ▼
[Lino nuevo proceso] caché regenerada; si hay widget, lee widget.tsv
```

- Un solo dueño de pantalla/táctil/framebuffer: mientras corre el add-on, Lino no existe.
- La interfaz de Amazon sigue pausada (`awesome` en `T`): el add-on dibuja en el framebuffer
  igual que Lino.
- No hay watchdog para add-ons (solo para lanzadores externos que se desprenden).
- Logs: `logs/apps/<id>.log` (salida combinada de la app) y `logs/lino.log` (supervisor).
- **Sin estado visual entre aperturas:** persistir en `LINO_APP_DATA` (escritura atómica) y
  configuración en `LINO_APP_CONFIG`.
- **Sin procesos residentes, notificaciones ni servicios en segundo plano** en `api = 1`.

## 5. SDK (`lino/sdk/`)

```text
sdk/
├─ README.md
├─ construir_addon.py      compila src/*.c + runtime con obj/liblvgl.a y empaqueta
├─ validar_paquete.py      fachada de lino_apps_validar.py
├─ include/
│  ├─ lino_app.h           contrato del proceso
│  └─ lino_ui.h            tema, fuentes, cajas, textos y botones
├─ runtime/
│  ├─ lino_app.c           pantalla, táctil con cola de toques, cabecera, bucle LVGL
│  ├─ lino_ui.c            tema y fuentes Inter del SDK
│  ├─ kindle_pantalla.c/.h copia del driver de tinta
│  └─ lino_teclado.c/.h    teclado BSH-LVGL
├─ plantilla/              paquete «hola» mínimo (sin GUI)
└─ pruebas/
   ├─ test_contrato.py     16 pruebas del validador
   └─ test_addons_scan.py  5 pruebas del escáner
```

### `include/lino_app.h`

```c
#define LINO_APP_API 1
#define LINO_ENV_ID "LINO_APP_ID"         /* etc.: API, VERSION, DIR, DATA, CONFIG */
#define LINO_APP_OK 0
#define LINO_APP_ERROR 1

int  lino_app_iniciar(const char *titulo);
int  lino_app_ejecutar(void);
void lino_app_salir(void);
void lino_app_al_atras(int (*cb)(void));   /* cb: 1 = salir, 0 = quedarse */
lv_obj_t *lino_app_raiz(void);
int  lino_app_ancho(void);
int  lino_app_alto(void);
```

Comportamiento (`runtime/lino_app.c`):

- `lino_app_iniciar()` abre framebuffer (`kp_crear`), carga fuentes Inter, abre el táctil con
  `EVIOCGRAB` (misma cola de toques que `main.c`), pinta pantalla blanca y cabecera común con
  botón Atrás circular (78 u) y título.
- `lino_app_ejecutar()` dibuja el primer cuadro, atiende toques y **cada 700 ms** comprueba
  `kp_fb_ajeno()`: si otro proceso (cvm) repintó encima, restaura el último cuadro
  (`kp_fb_restaurar()`). `lino_app_al_atras()` intercepta el botón Atrás.
- Al salir restaura la copia previa del framebuffer (`kp_cerrar`) y devuelve 0.
- `LINO_FB_ENTRADA` es la copia de pantalla que dejó `lino.sh`; el SDK la reutiliza.

### `include/lino_ui.h`

- Paleta monocroma: `LINO_TINTA #111111`, `LINO_TINTA_2 #2B2B2B`, `LINO_BLANCO`, `LINO_GRIS
  #3C3C3C`, `LINO_GRIS_2 #555555`, `LINO_LINEA #4D4D4D`, `LINO_NUBE #FAFAFA`, `LINO_PULSO #EAEAEA`.
- `lino_ui_u(v)` escala desde 1072×1448.
- Fuentes Inter (Tiny TTF): `lino_f_micro` (20 u), `lino_f_texto` (22), `lino_f_app` (24),
  `lino_f_cuerpo` (27), `lino_f_boton` (38), `lino_f_titulo` (44), `lino_f_grande` (68),
  `lino_f_display` (92). Se cargan de `LINO_FONTS_DIR` o `/mnt/us/lino`
  (`Inter-Regular.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf`).
- Constructores: `lino_ui_caja`, `lino_ui_caja_clic`, `lino_ui_texto`, `lino_ui_texto_en`,
  `lino_ui_boton` (estilos `LINO_BOTON_CLARO`, `LINO_BOTON_OSCURO`, `LINO_BOTON_BORDE`),
  `lino_ui_boton_f` (fuente concreta).
- `lino_ui_iniciar(ancho, alto)` lo llama `lino_app_iniciar()`; una app normalmente no lo usa.

### Teclado y driver desde el SDK

- `runtime/lino_teclado.h`: `kt_crear`, `kt_set_campo`, `kt_get_campo`, `kt_cerrar_globo`,
  `kt_liberar`. Misma API que en Lino. Advertencia: compartir teclado entre campos llamando a
  `kt_set_campo()` con el mismo teclado; no `kt_liberar()` mientras el principal siga vivo.
- `runtime/kindle_pantalla.h`: `kp_crear`, `kp_cerrar`, `kp_cerrar_sin_restaurar`, `kp_ancho`,
  `kp_alto`, `kp_variante`, `kp_limpiar`, `kp_esperar`, `kp_fb_ajeno`, `kp_fb_restaurar`. En
  apps normales el runtime lo gestiona todo; solo se usan directo en apps con dibujo por
  frames (Pong/Galaga: `kp_esperar()`/`kp_limpiar()` por frame).

Ejemplo mínimo completo y compilación en [`../../sdk/README.md`](../../sdk/README.md) y en
[`../../../Lino-struct.md`](../../../Lino-struct.md) (raíz del espacio de trabajo).

## 6. Integración con la interfaz de Lino

### Automática (oleada 1)
Todo add-on válido aparece:
- primero en el **cajón** (antes de los lanzadores de Documentos);
- en **Ajustes → Aplicaciones** con icono mini, nombre, versión, resumen y “Toca para abrir”.

### Dock (oleada 2, manual)
Mantener pulsado un icono del dock → **Reasignar** → elegir el add-on (icono mini). Se guarda
como `app:<id>` en `config/accesos.tsv`. Si el add-on desaparece, la entrada se omite al
dibujar y reaparece si se reinstala.

### Acciones rápidas
- El manifiesto declara `actions` (hasta 4). Con ello, la pulsación larga del icono del dock
  muestra las acciones en la tarjeta flotante.
- Al elegir una, Lino escribe dos líneas en `/tmp/lino_lanzar` (`app:<id>` y la clave);
  `lino.sh` sanea la clave (`[a-z0-9-]`, ≤24) y la pasa como `LINO_APP_ACTION`.
- La app lee `LINO_APP_ACTION` al arrancar y ajusta su comportamiento (KindlePad:
  `abrir` abre directamente el selector de archivos).

### Widget de solo lectura (`notas`)
- La app declara `widget notas` y escribe atómicamente `LINO_APP_DATA/widget.tsv`.
- Lino lo lee al construir Inicio y dibuja la tarjeta de notas debajo de Bible Study Hub
  (primer add-on habilitado que lo declare). Tocarla abre el add-on.
- Formato y límites en [`05_datos_y_persistencia.md`](05_datos_y_persistencia.md).

### Cuarentena
- 3 salidas con código ≠ 0 consecutivas → 300 s sin lanzar (`data/apps/<id>/fallos`,
  `data/apps/<id>/cuarentena`). Una salida 0 limpia ambos. Al expirar, se reintenta.

## 7. Apps de referencia (`../lino-apps/`)

| App | id / versión | Acciones / widget | Patrones que enseña |
| --- | --- | --- | --- |
| `archivos` | `archivos` 0.3.0 | ninguno | Explorador de solo lectura; módulos `arch_fs` y `arch_red` (HTTP :8080 + FTP); teclado BSH |
| `calculadora` | `calculadora` 0.1.0 | ninguno | App gráfica mínima: `lino_app_iniciar` + rejilla de botones + `lino_app_ejecutar`; sin persistencia |
| `kindlepad` | `kindlepad` 0.4.0 | `Nueva nota|nueva; Abrir archivo|abrir`, `widget notas` | Acciones rápidas, widget atómico, `lino_app_al_atras` con confirmación, teclado, paginación 2 MiB |
| `pong` | `pong` 1.0.0 | ninguno | Lógica separada de LVGL (`juego.c`), pruebas host x86 con indev simulado, `kp_esperar`/`kp_limpiar` por frame, récords atómicos |
| `galaga` | `galaga` 0.1.0 | ninguno | Shooter arcade en tinta (mismo patrón de juego que Pong: lógica separada y dibujo por frames) |

Compilar cualquiera:

```sh
python <ruta_lino>/sdk/construir_addon.py --app . --salida build/paquete
```

## 8. Límites del contrato `api = 1`

- Sin procesos residentes, notificaciones, widgets genéricos ni segundo plano.
- Un único tipo de widget (`notas`) y un solo widget activo; sin reordenación de widgets.
- Máximo 4 acciones por app y 32 add-ons listados.
- Sin UI de habilitar/deshabilitar (`.disabled` y Reasignar del dock).
- El runtime del SDK es táctil y de una pantalla; no implementa powerd/reposo ni cruceta K4.
- El SDK no enlaza `lino.c`.
- En `/mnt/us`, `os.access(X_OK)` no es fiable; se comprueban bits de modo.
- Las fuentes Inter se cargan en ejecución; una app puede traer las suyas con fallback.
