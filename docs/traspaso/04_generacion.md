# 04 — Generación: compilación, assets y publicación

## 1. Requisitos

- **Python 3** con **Pillow** (`pip install pillow`) — iconos (compilación) y escáneres
  (Kindle).
- **Zig** en `PATH` o en `ZIG` (probado con 0.17.1; `armar.py` también busca una ruta por
  defecto de Windows en `C:\Users\LyB\tools\...`).
- **LVGL 9.6.0** en `terceros/lvgl-9.6.0` o en la variable `LVGL`:

  ```sh
  git clone --depth 1 --branch v9.6.0 https://github.com/lvgl/lvgl.git terceros/lvgl-9.6.0
  ```

- Para add-ons y pruebas en escritorio, C con x86 no es necesario: las apps se compilan con
  el mismo Zig apuntando a ARM.

## 2. `armar.py` — compilación completa

Es el único punto de entrada para compilar el binario de Lino. Pasos en orden:

1. **`generar_conf()`**: lee `lv_conf_template.h` de LVGL, activa el contenido y aplica los
   ajustes de `AJUSTES` con sustitución por regex; escribe `lv_conf.h` si cambió. Si cambia el
   contenido, **borra `obj/`** para recompilar LVGL entero. Ajustes clave:

   | Macro | Valor | Motivo |
   | --- | --- | --- |
   | `LV_COLOR_FORMAT_DEFAULT` | `LV_COLOR_FORMAT_L8` | Pantalla de tinta de 8 bits |
   | `LV_USE_STDLIB_MALLOC/STRING/SPRINTF` | `LV_STDLIB_CLIB` | musl estático |
   | `LV_DEF_REFR_PERIOD` | `50` | Periodo de refresco (ms) |
   | `LV_USE_LOG` / `LV_LOG_LEVEL` / `LV_LOG_PRINTF` | `1` / `WARN` / `1` | Logs a stderr |
   | `LV_USE_TINY_TTF`, `LV_TINY_TTF_CACHE_GLYPH_CNT` | `1`, `256` | Fuentes Inter en ejecución |
   | `LV_FONT_MONTSERRAT_28` | `1` | Símbolos del teclado |
   | `LV_USE_THEME_MONO` | `1` | Tema monocromo |
   | `LV_BUILD_EXAMPLES`, `LV_BUILD_DEMOS` | `0` | Tamaño |

2. **Compila LVGL**: recorre `LVGL/src/**/*.c`, compila en paralelo con `ThreadPoolExecutor`
   con `zig cc` y caché por `mtime` (cada objeto en `obj/` con nombre `ruta__archivo.o`).
   Flags: `-target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -DLV_CONF_INCLUDE_SIMPLE
   -I <lino> -I <lvgl> -I <lino>/obj -Wno-everything`. Archiva `obj/liblvgl.a` con
   `zig ar rcs @objetos.txt`.
3. **Iconos**: llama a `lino_iconos.iconos(OBJ)` → `obj/lino_iconos.c` y `.h`.
4. **Fuentes**: copia `Inter-Regular.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf` y
   `LICENSE-Inter.txt` desde `fuentes/` a `salida/lino/`.
5. **Scripts del runtime**: copia `lino.sh`, `lino_lanzadores.py`, `lino_fondos.py`,
   `lino_apps.py`, `lino_apps_validar.py` y `lino_actualizar.py` a `salida/lino/`,
   normalizando CRLF→LF (el Kindle necesita LF).
6. **Lanzador de biblioteca**: genera `salida/documents/Lino.sh` en ASCII con
   `# Name: Lino Inicio`, `# Author: Lino`, `# Icon: data:image/png;base64,<iconos/lino_lanzador.png>`
   y `# DontUseFBInk`, cuyo cuerpo ejecuta `/mnt/us/lino/lino.sh`.
7. **Enlace**: enlaza `main.c`, `kindle_pantalla.c`, `lino.c`, `lino_datos.c`,
   `lino_lanzadores.c`, `lino_apps.c`, `lino_fondos.c`, `lino_teclado.c`,
   `obj/lino_iconos.c` y `obj/liblvgl.a` con `-DMINUTOS_INACTIVO=1440 -static -s -lm` a
   `salida/lino/lino` (ARMv7 estático, ~1,0 MB).

Salida:

```text
salida/
├─ lino/
│  ├─ lino                 binario ARMv7 estático
│  ├─ lino.sh              supervisor de sesión
│  ├─ lino_lanzadores.py   escáner de Documentos
│  ├─ lino_fondos.py       escáner de fondos
│  ├─ lino_apps.py         escáner de add-ons
│  ├─ lino_apps_validar.py validador del contrato
│  ├─ lino_actualizar.py   actualizador desde GitHub
│  └─ Inter-*.ttf + LICENSE-Inter.txt
└─ documents/Lino.sh       lanzador de la biblioteca de Amazon
```

`obj/` y `salida/` están ignorados por git. `lv_conf.h` se versiona pero lo regenera
`armar.py` (no editar a mano).

### Iconos de la interfaz: `lino_iconos.py` + `lino_svg.py`

- `lino_iconos.py` contiene la lista `ICONOS = [(nombre_C, ruta_svg, ancho, alto), …]`; hoy
  son 25 iconos de 56×56: `li_book, li_biblia, li_settings, li_info, li_home, li_bell, li_wifi,
  li_refresh, li_moon, li_sun, li_close, li_chevron_up, li_chevron_down, li_back, li_battery,
  li_apps, li_arrow, li_calendar, li_notes, li_calculadora, li_folio, li_documentos, li_fondo,
  li_red, li_ssh`.
- Cada icono se rasteriza con `lino_svg.mascara(ruta, w, h)` a una máscara **A8** (0
  transparente, 255 tinta) con sobremuestreo 8× y se emite como `lv_image_dsc_t` en
  `obj/lino_iconos.c` + prototipos en `obj/lino_iconos.h`.
- `lino_svg.py` es un rasterizador SVG mínimo con Pillow: soporta trazos y rellenos simples
  (`path` M/L/H/V/Q/C/A/Z, `circle`, `rect`, `polygon`) y calcula la tinta de un color
  (`#000` → 255, `#fff` → 0, grises → luminancia invertida). No es un renderizador SVG
  completo: si un SVG usa otras etiquetas o transformaciones complejas, hay que simplificarlo
  (los logotipos de BSH y Folio se convirtieron a `path`/`rect` por eso).
- Para añadir un icono: colocar el SVG en `iconos/ui/` o `iconos/lino/`, añadir la tupla a
  `ICONOS`, usarlo en `lino.c` como `&li_xxx` con `imagen(padre, &li_xxx, COLOR)` y
  recompilar (`armar.py` regenera `obj/lino_iconos.c`). El archivo `iconos/lino_lanzador.png`
  se usa solo para `salida/documents/Lino.sh`.

## 3. `publicar.py` — publicación de versiones

```sh
python publicar.py [--sin-compilar]
```

1. Ejecuta `armar.py` (salvo `--sin-compilar`).
2. Lee la versión de `lino.h` (`#define LINO_VERSION "..."`).
3. Comprueba que existan en `salida/lino/` los archivos de `INCLUIR`: `lino`, `lino.sh`,
   `lino_actualizar.py`, `lino_apps.py`, `lino_apps_validar.py`, `lino_fondos.py`,
   `lino_lanzadores.py`, `Inter-Regular.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf`,
   `LICENSE-Inter.txt`.
4. Empaqueta `salida/lino.tar.gz` con esos archivos **en plano** (sin carpetas, uid/gid 0).
5. Con `gh` (GitHub CLI autenticado) crea la release `v<LINO_VERSION>` en `Lmart89/lino` o
   reemplaza el asset si ya existe (`--clobber`).

Conviene confirmar y subir los cambios a git antes de publicar. La release debe contener el
asset `lino.tar.gz` para que el actualizador la encuentre.

## 4. `lino_actualizar.py` — actualización desde el dispositivo

Uso:

```sh
python3 lino_actualizar.py buscar <version_actual>
python3 lino_actualizar.py instalar <version_actual>
```

Variables de prueba: `LINO_ACTUALIZAR_API` (URL de la API; por defecto
`https://api.github.com/repos/Lmart89/lino/releases/latest`), `LINO_ACTUALIZAR_DIR` (por
defecto `/mnt/us/lino`), `LINO_ACTUALIZAR_ESTADO` (por defecto
`<DIR>/data/actualizar/estado.tsv`).

Flujo:

- `_abrir(url)`: petición con `User-Agent: Lino`; si falla por certificado, reintenta sin
  verificar (algunos Kindle no tienen raíces).
- `ultima_version()`: lee `tag_name`/`name`, lo normaliza sin `v`, busca el asset
  `lino.tar.gz`.
- `comparar(actual)`: compara tuplas numéricas (`version_tupla`). Escribe estado:
  `buscando`, `error` (404 = “Todavía no hay versiones publicadas en GitHub”), `al_dia`,
  `disponible`.
- `instalar(actual)`:
  - Descarga el paquete a `data/actualizar/lino.tar.gz` (progreso en el estado cada 10 %).
  - `extraer()`: solo acepta archivos en plano (o dentro de una carpeta `lino/`) cuyo nombre
    cumpla `PERMITIDOS`: `lino`, `lino.sh`, `lino_[a-z_]+\.py`, `Inter-[A-Za-z]+\.ttf`,
    `LICENSE-Inter.txt`. Rechaza rutas ajenas y registra lo ignorado en el log.
  - Verifica que el paquete traiga `lino` y `lino.sh`; que `lino` empiece por `\x7fELF` y
    pese al menos 100 000 bytes.
  - Copia de seguridad en `data/actualizar/copia`, reemplaza con `os.replace` y permisos
    `0755` para binario/script y `0644` para el resto; si algo falla, restaura lo reemplazado.
  - Escribe `instalado` (“Lino X instalado. Reinicia Lino para usarlo.”).
- `estado()` escribe atómicamente `estado<TAB>clave`, `version<TAB>…`, `texto<TAB>…`; limpia
  tabuladores/saltos. Log en `data/actualizar/actualizar.log`.
- La interfaz (página tipo 5) solo lee el estado y muestra los botones según él. “Reiniciar
  Lino” sale con 43.

## 5. Compilación de add-ons (SDK)

```sh
python sdk/construir_addon.py --app <carpeta_app> --salida <carpeta_paquete>
```

- Por defecto `--salida` = `<app>/build/paquete` y `--lino` = padre de `sdk/` (o `LINO_CORE`).
- Requiere `obj/liblvgl.a` y `lv_conf.h` de Lino (haber ejecutado `armar.py`), `ZIG`/`zig` y
  `LVGL`/`terceros/lvgl-9.6.0`.
- Valida `lino-app.tsv` (campos obligatorios, regex de `id`), exige `src/*.c` no vacío y
  compila:

  ```text
  zig cc -target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -DLV_CONF_INCLUDE_SIMPLE
    -I <lino> -I <lvgl> -I <lino>/obj -I sdk/include -I sdk/runtime -I <app>/src
    -Wno-everything -static -s -o <salida>/<exec>
    src/*.c runtime/{lino_app.c,lino_ui.c,kindle_pantalla.c,lino_teclado.c} obj/liblvgl.a -lm
  ```

- Copia `lino-app.tsv` e icono al paquete, ejecuta `validar_paquete()` sobre la salida y
  muestra el tamaño del ejecutable (~810–930 KB).
- Plantilla mínima sin GUI: `sdk/plantilla/` (`construir.py` compila solo un `main.c` sin
  LVGL). Pruebas del contrato: `python -m unittest discover -s sdk/pruebas -v`.

## 6. Instalación en el Kindle

1. Crear la estructura en el Kindle (por SSH/SCP, p. ej. `root@192.168.1.3:2222`):

   ```sh
   mkdir -p /mnt/us/lino/{data,config,apps,logs,data/apps,config/apps,logs/apps,cache/lanzadores,cache/apps,cache/fondos,fondos/reposo}
   ```

2. Copiar desde `salida/lino/`: `lino`, `lino.sh`, `lino_lanzadores.py`, `lino_fondos.py`,
   `lino_apps.py`, `lino_apps_validar.py`, `lino_actualizar.py`, `Inter-*.ttf`.
   Copiar `salida/documents/Lino.sh` a `/mnt/us/documents/`.
3. En el Kindle: abrir **Inicio** en la biblioteca; la tarjeta **Lino** aparece en «Desde tu
   biblioteca». Tocar → `Lino.sh` → `/mnt/us/lino/lino.sh`. Alternativa manual:
   `cd /mnt/us/lino && ./lino.sh`.
4. Add-ons: copiar la carpeta del paquete a `/mnt/us/lino/apps/<id>/` y reiniciar Lino (o
   esperar al siguiente escaneo).

El lanzador de biblioteca necesita `/mnt/us/documents`; el escáner excluye `Lino.sh` para que
no se liste como app dentro de Lino.

## 7. Verificación tras cambios

- **Compilación:** `python armar.py` debe terminar con “Lino listo en salida\lino” y el
  tamaño del binario.
- **Contrato/SDK:** `python -m unittest discover -s sdk/pruebas -v` (16 pruebas de contrato +
  5 del escáner).
- **Arnés de escritorio (si está disponible en el espacio de trabajo):** con `LINO_DEMO=1`
  y variables `LINO_*` de rutas se pueden abrir páginas, tocar botones y ver capturas sin
  Kindle. En el historial se mencionan pruebas con `LINO_DEMO_ESTADO="1 94 12"` y capturas
  `host_*.png`.
- **PW3:** verificar lo indicado en [`07_continuidad.md`](07_continuidad.md). Tras instalar
  un build nuevo, conserva el anterior como copia (p. ej. `/mnt/us/lino/lino.anterior`).
- **Escáneres en el dispositivo:**
  - `cat /mnt/us/lino/cache/apps/manifest.tsv`
  - `ls /mnt/us/lino/cache/apps/` (`icono_<id>.a8`, `icono_<id>_mini.a8`, `lanzar_<id>.sh`)
  - `cat /mnt/us/lino/cache/lanzadores/manifest.tsv`
  - `cat /mnt/us/lino/cache/fondos/manifest.tsv`
  - `cat /mnt/us/lino/logs/lino.log` y `logs/apps/<id>.log`, `logs/ssh.log`,
    `data/actualizar/actualizar.log`

## 8. Riesgos y trampas de generación

- **CRLF:** el código y los `.sh` deben viajar con LF al Kindle; `armar.py` normaliza los
  scripts que copia. Si editas fuera de `armar.py`, cuida los finales de línea.
- **`obj/liblvgl.a` es requisito de los add-ons**; no borres `obj/` sin recompilar Lino.
- **`lino_iconos.c` se regenera en cada `armar.py`**; no edites `obj/` a mano.
- **Versión:** `LINO_VERSION` en `lino.h` controla la etiqueta de publicación y la versión
  que el actualizador compara. Súbela en cada release.
- **Permisos en `/mnt/us`:** el FUSE de Kindle hace que `os.access(X_OK)` falle aunque el modo
  sea 0777; el validador comprueba los bits de modo POSIX. En Windows no se comprueba el bit
  de ejecución.
- **Python en el Kindle:** el PW3 trae `/usr/bin/python3` con Pillow; los escáneres y el
  actualizador dependen de ello. Si falta, `lino.sh` registra el fallo en el log y Lino sigue
  arrancando con cachés previas.
