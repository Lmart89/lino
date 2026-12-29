# 05 — Datos, rutas y persistencia

Lino no usa base de datos. Todo el estado persistente son archivos de texto o binarios
simples bajo `/mnt/us/lino/`, con escritura atómica (`archivo.tmp` + `rename`) cuando se
modifican desde la interfaz o los escáneres. No hay base de datos ni JSON en el dispositivo
(solo `lino_actualizar.py` lee JSON de la API de GitHub).

## 1. Árbol de datos en el Kindle

```text
/mnt/us/lino/
├─ lino, lino.sh, lino_*.py, Inter-*.ttf      runtime instalado
├─ config/
│  ├─ inicio.tsv          widgets de Inicio y Agenda (tamaño, posición y visibilidad)
│  ├─ accesos.tsv         ids del dock (máx. 5)
│  ├─ fondos.tsv          imagen elegida de inicio y reposo
│  ├─ apps/<id>/          configuración privada de cada add-on (LINO_APP_CONFIG)
│  └─ red.tsv             servidor SSH: ssh, ssh_auto, ssh_puerto, ssh_sin_contrasena, ssh_clave
├─ data/
│  ├─ calendario.tsv      eventos
│  ├─ notificaciones.tsv  notificaciones locales
│  ├─ actualizar/         estado.tsv, actualizar.log, copia/, nuevo/, lino.tar.gz temporal
│  └─ apps/<id>/          datos privados de cada add-on (LINO_APP_DATA)
│     ├─ fallos           contador de salidas con error
│     ├─ cuarentena       epoch hasta el que no se lanza
│     └─ widget.tsv       widget de notas (lo escribe la app; Lino solo lo lee)
├─ apps/<id>/             paquetes de add-ons instalados
├─ cache/
│  ├─ lanzadores/         manifest.tsv, icono_XX.a8, lanzar_XX.sh (lino_lanzadores.py)
│  ├─ apps/               manifest.tsv, icono_<id>.a8, icono_<id>_mini.a8, lanzar_<id>.sh
│  └─ fondos/             manifest.tsv, <tipo>_NN.l8, <tipo>_NN_mini.l8
├─ fondos/
│  ├─ <imágenes>          fondos de Inicio (de usuario)
│  └─ reposo/<imágenes>   fondos de pantalla de suspensión
└─ logs/
   ├─ lino.log            supervisor (lino.sh)
   ├─ apps/<id>.log       salida de cada add-on
   ├─ lanzadores.log      salida de lanzadores externos
   ├─ folio.log           salida de Folio (acceso heredado)
   └─ ssh.log             gestión de SSH (lino.c: ssh_reg)
```

Temporales/otros:

| Ruta | Uso |
| --- | --- |
| `/tmp/lino_lanzar` | Señal de lanzamiento: línea 1 `app:<id>` o `launcher:<ruta>`; línea 2 opcional clave de acción |
| `/tmp/lino_fb_entrada.raw` | Copia del framebuffer previa a la pausa de Amazon (`LINO_FB_ENTRADA`) |
| `/mnt/us/antifantasma` | Si existe, activa el filtro de toques fantasma del PW4 |
| `/mnt/us/antialias` | (no usado por Lino) |
| `/mnt/us/lino/apps/<id>/.disabled` | Oculta el add-on en el siguiente escaneo |
| `/mnt/us/documents/*.sh` | Lanzadores de Kindle de origen (solo lectura) |
| `/mnt/us/lvglprueba/bshlvgl` | Binario de Bible Study Hub (acceso heredado) |
| `/mnt/us/folio-text-editor/start.sh` | Lanzador de Folio (acceso heredado) |

## 2. Formatos exactos

### `config/accesos.tsv`
```text
# Lino accesos directos - un id por linea
biblia
folio
documentos
calendario
```
- Un id por línea; líneas vacías y con `#` se ignoran; sin duplicados; máximo 5; id
  truncado a 23 caracteres. Si el archivo no existe se usan los 4 accesos por defecto; si
  existe vacío, el dock queda vacío. Los add-ons se guardan como `app:<id>`. Escritura atómica.

### `config/inicio.tsv`
```text
# Lino inicio - version 2
# pagina	widget	variante	x	y	visible
0	biblia	grande	52	344	1
0	notas	mediano	52	526	1
1	calendario	grande	48	186	1
```
- `pagina`: 0 = Inicio, 1 = Agenda (cada widget pertenece a su página; se guarda tal cual).
- `widget`: `biblia` (Bible Study Hub), `notas` (solo si hay un add-on con `widget=notas`) o
  `calendario`.
- `variante`: `pequeno` (0), `mediano` (1) o `grande` (2).
- `x`, `y`: esquina superior izquierda en unidades de diseño (pantalla 1072×1448); se limita a
  `0 ≤ x ≤ 1072 − ancho` y `0 ≤ y ≤ 1448 − alto` con el tamaño de la variante.
- `visible`: `1` en el fondo, `0` quitado del fondo (se conserva variante y posición para
  restaurarlo desde Organizar).
- Lectura tolerante: acepta también el formato v1 de 3 columnas (`1\tcalendario\tmediano`),
  interpretado como posición por defecto y `visible=1`; valores desconocidos se ignoran, los
  campos que faltan usan el valor por defecto y un id duplicado se reemplaza por el último.
- Escritura atómica (`inicio.tsv.tmp` + `rename`) de todas las entradas conocidas en cada
  cambio (menú de toque largo, Organizar o tamaño del calendario). Si no existe el archivo se
  usan los valores por defecto.

Tamaños y valores por defecto (`WIDGETS[]` en `lino.c`):

| widget | página | pequeño / mediano / grande | por defecto |
| --- | --- | --- | --- |
| `biblia` | Inicio | 968×146 / 968×224 / 968×300 | pequeña, (52, 344) |
| `notas` | Inicio | 480×300 / 976×300 / 976×480 | mediana, (52, 526) |
| `calendario` | Agenda | 480×480 / 976×480 / 976×976 (2×2 / 4×2 / 4×4) | grande, (48, 186) |

`lino_calendario_variante()` / `lino_calendario_fijar_variante()` leen y escriben la entrada
`calendario` de este archivo (variante por defecto 2, grande).

### `config/fondos.tsv`
```text
# Lino fondos - archivo elegido para inicio y reposo
inicio	amanecer.png
reposo	lago.png
```
Valor vacío = sin imagen (fondo blanco). Se identifica la imagen por su **nombre original** en
la carpeta de fondos.

### `data/calendario.tsv`
Una línea por evento, tabuladores, escapado de tabs/saltos a espacios:
```text
2026-12-31	10:00	Estudio bíblico	
```
Campos: `fecha` (AAAA-MM-DD, 10), `hora` (HH:MM, 5), `título` (máx. 63 B, obligatorio),
`nota` (máx. 159 B, hoy vacía). Máximo 96 eventos. Líneas inválidas se ignoran. Se ordena por
fecha, hora y título.

### `data/notificaciones.tsv`
```text
09:30	Lino	Bienvenido a Lino
```
`hora<TAB>título<TAB>texto`; se leen hasta 12, se muestran 3. Borrar reescribe el archivo.

### `data/actualizar/estado.tsv`
```text
estado	disponible
version	0.8
texto	Hay una versión nueva: Lino 0.8.
```
Claves: `estado`, `version`, `texto`. Estados que entiende la UI: `buscando`, `al_dia`,
`disponible`, `error`, `instalado`; cualquier otro se trata como “trabajando”.

### `data/apps/<id>/widget.tsv` (solo lectura para Lino)
```text
tipo	notas
titulo	Mi nota
linea	primera línea
linea	segunda línea
linea	tercera línea
pie	texto del pie
```
La app la escribe atómicamente; Lino nunca la escribe. Límites en Lino: tipo 24 B, título 80 B,
línea 128 B, pie 96 B, hasta 3 líneas (`lino_apps.c: lino_widget_cargar`). Sin archivo, el
widget muestra “Sin notas guardadas”. Solo se dibuja el tipo `notas` y el primer add-on que
lo declare.

### `cache/apps/manifest.tsv`
Cabecera `# id\tnombre\tversion\tapi\ticono\tAncho\tAlto\ticono_mini\tMiniAncho\tMiniAlto\tresumen\tactions\twidget`.
Lino (`lino_apps.c`) exige las 10 primeras columnas y lee hasta 13 (compatible con
manifiestos antiguos de 11). Si falta icono o mini icono, la app se descarta al cargar.

### `cache/lanzadores/manifest.tsv`
Cabecera `# lanzador_lino\tnombre\ticono\tAncho\tAlto\torigen_sh\tperfil\tcomando`.
`lino_lanzadores.c` lee las **5 primeras columnas** (ruta del lanzador generado, nombre,
icono A8, ancho, alto); las demás son de diagnóstico.

### `cache/fondos/manifest.tsv`
Cabecera `# tipo\tarchivo_original\tnombre\tl8\tmini_l8\tancho\talto\tmini_ancho\tmini_alto`.
`lino_fondos.c` valida dimensiones (>0, ≤4096) y carga `.l8` bajo demanda.

### Iconos en caché (A8)
- Lanzadores y cajón: `160×240` bytes (un byte por píxel; 0 = transparente/sin tinta,
  255 = tinta).
- Miniaturas de add-ons: `56×56` bytes.
- Los escáneres generan la máscara como `255 - luminancia` de la imagen en gris (con
  autocontraste y fondo blanco si hay transparencia).

### Fondos en caché (L8)
- `.l8` de `1072×1448` bytes (gris, 0 negro … 255 blanco) y miniaturas `.l8` de `240×324`.
- Los de Inicio llevan autocontraste + mezcla con blanco al 62 %; los de reposo, contraste
  completo.

## 3. Escritura atómica

Patrón general en `lino_datos.c` y escáneres:

```c
snprintf(tmp, sizeof tmp, "%s.tmp", ruta);
FILE *f = fopen(tmp, "w");
/* escribir */
fclose(f);
if (rename(tmp, ruta) != 0) { remove(ruta); rename(tmp, ruta); }
```

Los escáneres usan `os.replace(tmp, manifiesto)` (Python) y `os.chmod(tmp, 0o755)` para los
lanzadores. Los add-ons deben usar el mismo patrón para `widget.tsv` y sus datos.

## 4. Persistencia de configuración en código (`lino_datos.c/.h`)

```c
void lino_datos_iniciar(void);                 /* lee config, eventos, accesos y fondos */

int  lino_eventos_total(void);
const LinoEvento *lino_evento(int i);
int  lino_evento_agregar(const char *fecha, const char *hora, const char *titulo, const char *nota);
void lino_evento_borrar(int i);
void lino_eventos_leer(void);
const char *lino_calendario_ruta(void);

int  lino_widget_conf_cargar(const char *id, LinoWidgetConf *salida);  /* 1 si existe */
void lino_widget_conf_guardar(const char *id, int pagina, int variante, int x, int y, int visible);
int  lino_calendario_variante(void);           /* 0 pequeño, 1 mediano, 2 grande */
void lino_calendario_fijar_variante(int v);    /* atajo de widget_conf_guardar("calendario", ...) */

int  lino_accesos_total(void);
const char *lino_acceso_id(int i);
void lino_acceso_quitar(int i);
void lino_acceso_mover(int i, int delta);
void lino_acceso_reasignar(int i, const char *id);

const char *lino_fondo_elegido(const char *tipo);            /* "inicio" | "reposo" */
void lino_fondo_elegir(const char *tipo, const char *archivo);
```

`LinoWidgetConf { char id[24]; int pagina, variante, x, y, visible; }`. Límites:
`LINO_MAX_EVENTOS 96`, `LINO_MAX_WIDGETS_CONF 8`, `LINO_TAM_WIDGET_ID 24`,
`LINO_MAX_ACCESOS 5`, `LINO_TAM_ACCESO_ID 24`, `LINO_TAM_TITULO 64`, `LINO_TAM_NOTA 160`.

## 5. Variables de entorno

### En el Kindle (las prepara `lino.sh` o los lanzadores generados)

| Variable | Quién la pone | Uso |
| --- | --- | --- |
| `LINO_FB_ENTRADA` | `lino.sh` | Ruta de la copia del framebuffer previa a la pausa |
| `LINO_APP_ID` | `cache/apps/lanzar_<id>.sh` | Id del add-on |
| `LINO_APP_API` | ídem | `1` |
| `LINO_APP_VERSION` | ídem | Versión del manifiesto |
| `LINO_APP_DIR` | ídem | Ruta absoluta del paquete |
| `LINO_APP_DATA` | ídem | `/mnt/us/lino/data/apps/<id>` |
| `LINO_APP_CONFIG` | ídem | `/mnt/us/lino/config/apps/<id>` |
| `LINO_APP_ACTION` | `lino.sh` al lanzar add-on | Clave de acción rápida (vacía si no hay) |
| `LINO_FONTS_DIR` | opcional | Carpeta de fuentes Inter (defecto `/mnt/us/lino`) |
| `DISPLAY` | `lino.sh` | `:0.0` para apps GTK/X11 |
| `TZ` | `lino.sh` | Zona horaria calculada con `date +%z` |
| `HOME`, `USER` | entorno del Kindle | Heredadas |

### De prueba / desarrollo (no necesarias en el Kindle)

| Variable | Componente | Efecto |
| --- | --- | --- |
| `LINO_DEMO=1` | `lino.c` | Modo demo: estado simulado, sin actualizador ni SSH |
| `LINO_DEMO_ESTADO="wifi bat brillo"` | `lino.c` | Fija estado en demo (p. ej. `1 94 12`) |
| `LINO_CALENDARIO` | `lino_datos.c` | Ruta alternativa de eventos |
| `LINO_INICIO` | `lino_datos.c` | Ruta alternativa de `inicio.tsv` |
| `LINO_ACCESOS` | `lino_datos.c` | Ruta alternativa de `accesos.tsv` |
| `LINO_FONDOS_CONF` | `lino_datos.c` | Ruta alternativa de `fondos.tsv` |
| `LINO_FONDOS_DIR`, `LINO_FONDOS_CACHE` | `lino_fondos.py` | Carpetas de fondos/caché |
| `LINO_FONDOS_MANIFEST` | `lino_fondos.c` | Manifiesto de fondos |
| `LINO_DOCUMENTS`, `LINO_LANZADORES_DIR` | `lino_lanzadores.py` | Origen y caché de lanzadores |
| `LINO_LANZADORES` | `lino_lanzadores.c` | Manifiesto de lanzadores |
| `LINO_APPS_DIR`, `LINO_APPS_CACHE`, `LINO_APPS_DATA`, `LINO_APPS_CONFIG` | `lino_apps.py` | Carpetas del escáner de add-ons |
| `LINO_APPS_MANIFEST`, `LINO_APPS_DATA` | `lino_apps.c` | Manifiesto y carpeta de datos/widget |
| `LINO_ACTUALIZAR_API`, `LINO_ACTUALIZAR_DIR`, `LINO_ACTUALIZAR_ESTADO` | `lino_actualizar.py` / `lino.c` | Pruebas del actualizador |
| `ZIG`, `LVGL`, `LINO_CORE` | scripts de compilación | Rutas de herramientas/checkouts |

> Nota: la ruta de `notificaciones.tsv` se construye con `RUTA_DIR_NOTIS`
> (`/mnt/us/lino/data`) en `lino.c`; revisa el código si necesitas redirigirla en pruebas.

## 6. Cachés y ciclo de vida

- **Se regeneran en cada arranque** de Lino y tras volver de cualquier app (los tres
  escáneres de `lino.sh`). Lino nunca escribe en `cache/`; solo lee.
- **Limpieza automática:** los escáneres borran archivos de caché que ya no corresponden a
  ninguna entrada actual (iconos A8, `lanzar_*.sh`, `.l8`, miniaturas).
- **Manifiestos atómicos:** si un escaneo falla a mitad, el manifiesto anterior permanece
  íntegro.
- **Orden de escaneo:** lanzadores → fondos → add-ons. Cada uno registra una línea de
  resumen en `logs/lino.log` (`lanzadores: N apps`, `fondos: X inicio, Y reposo`,
  `addons: N apps`).
- **Si Python/Pillow falta en el Kindle:** `lino.sh` anota “escaneo … fallido” y Lino
  arranca con la caché anterior.

## 7. Control de fallos de add-ons (persistido por `lino.sh`)

- `data/apps/<id>/fallos`: contador entero de salidas consecutivas con código ≠ 0.
- `data/apps/<id>/cuarentena`: epoch (segundos) hasta el que no se lanza.
- Reglas:
  - Salida `0`: borra `fallos` y `cuarentena`.
  - Salida ≠ 0: incrementa `fallos`. Al llegar a 3, escribe `cuarentena = now + 300`.
  - Antes de lanzar: si `cuarentena` existe y `now < hasta`, registra “addon en cuarentena,
    no se lanza” y vuelve a Lino. Si `hasta` ya pasó (o el contenido no es numérico), borra
    el archivo y permite reintentar.
