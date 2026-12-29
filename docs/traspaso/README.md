# Lino — documentación de traspaso para agentes y desarrolladores

> Carpeta: `lino/docs/traspaso/`
> Estado documentado: **Lino 0.7** (`#define LINO_VERSION "0.7"` en `lino.h`), contrato de
> add-ons **api = 1**. Fecha de revisión: 28 de diciembre de 2026.
> El árbol de trabajo tiene cambios sin confirmar en `lino.c`, `lino.h`, `README.md`,
> `lino_iconos.py`, `sdk/include/lino_ui.h`, `sdk/runtime/lino_ui.c` y los SVG nuevos
> `iconos/ui/red.svg` y `iconos/ui/ssh.svg`. Revísalos antes de publicar.

Estos documentos describen **cómo funciona Lino de forma técnica**: su arquitectura, su
interfaz, su generación (compilación, iconos, fondos), sus menús y navegación, sus datos,
los add-ons y las pautas para continuar el desarrollo sin perder contexto. Están escritos
para que otra herramienta o agente de código pueda retomar el producto leyendo solo esta
carpeta y el código.

## Índice

| Documento | Contenido |
| --- | --- |
| [`01_arquitectura.md`](01_arquitectura.md) | Visión general, procesos, capas, arranque, ciclo de sesión y códigos de salida |
| [`02_interfaz.md`](02_interfaz.md) | Sistema visual, pantallas, panel, ajustes, calendario, teclado, fondos y reposo |
| [`03_menus_y_navegacion.md`](03_menus_y_navegacion.md) | Menús, gestos, cajón, dock, menú contextual, navegación entre pantallas y estados |
| [`04_generacion.md`](04_generacion.md) | Compilación (`armar.py`), assets, fuentes, salida, publicación y actualización |
| [`05_datos_y_persistencia.md`](05_datos_y_persistencia.md) | Rutas en el Kindle, formatos TSV, cachés, variables de entorno y pruebas |
| [`06_addons_y_sdk.md`](06_addons_y_sdk.md) | Contrato `api = 1`, SDK, ciclo de vida de add-ons, acciones, widget y cuarentena |
| [`07_continuidad.md`](07_continuidad.md) | Guías paso a paso para extender Lino, limitaciones y próximos pasos |

## Mapa del repositorio en 30 segundos

| Archivo / carpeta | Papel |
| --- | --- |
| `main.c` | Bucle de ejecución en el Kindle: pantalla, táctil, botones, powerd, selección de código de salida |
| `kindle_pantalla.c/.h` | Driver de tinta (framebuffer L8 + EPDC) y refrescos |
| `lino.c/.h` | Toda la interfaz dibujada con LVGL: Inicio, Agenda, cajón, panel, ajustes, calendario, fondos, red y actualización; API pública de Lino |
| `lino_datos.c/.h` | Persistencia TSV: eventos, variante del widget, accesos del dock, fondos elegidos |
| `lino_lanzadores.c/.h` | Carga del manifiesto de lanzadores de Documentos y sus iconos A8 |
| `lino_lanzadores.py` | Escáner de `/mnt/us/documents/*.sh` → manifiesto, iconos y lanzadores propios |
| `lino_apps.c/.h` | Carga del manifiesto de add-ons, iconos y lectura del widget de notas |
| `lino_apps.py` | Escáner de `/mnt/us/lino/apps/<id>` → iconos A8, lanzador y manifiesto |
| `lino_apps_validar.py` | Validador canónico del contrato de paquetes |
| `lino_fondos.c/.h` | Carga de fondos L8 y miniaturas de caché |
| `lino_fondos.py` | Prepara imágenes de usuario a L8 + miniaturas + manifiesto |
| `lino_teclado.c/.h` | Teclado en pantalla QWERTY español reutilizable |
| `lino.sh` | Supervisor de sesión: pausa Amazon, escanea, lanza Lino, lanza apps, restaura Amazon |
| `lino_actualizar.py` | Busca, descarga e instala versiones desde GitHub |
| `armar.py` | Compilación completa (LVGL, iconos, enlace, salida) |
| `publicar.py` | Empaqueta `salida/lino` y publica versión en GitHub con `gh` |
| `lino_iconos.py`, `lino_svg.py` | Convertir SVG de `iconos/` a máscaras A8 de compilación |
| `sdk/` | Contrato, runtime gráfico, constructor de add-ons, plantilla y pruebas |
| `docs/` | `LINO.md` (notas y verificación), `MINI_APPS.md` (contrato), `TABLET_V2.md` (diseño v2), capturas y diseño |
| `iconos/`, `fuentes/` | SVG fuente e Inter (OFL) |
| Repos hermanos (`../lino-apps/`) | Apps de ejemplo: `archivos`, `calculadora`, `kindlepad`, `pong`, `galaga` |

Lino **no** usa Java, KOReader, SQLite ni el framework de UI de Amazon. Es un binario C
estático ARMv7 que escribe directamente en el framebuffer de tinta.

## Comandos más usados

```sh
# Compilar Lino (requiere Python 3 + Pillow, Zig y LVGL 9.6.0 en terceros/lvgl-9.6.0 o LVGL)
python armar.py

# Compilar un add-on (requiere Lino ya compilado, para obj/liblvgl.a)
python ../lino/sdk/construir_addon.py --app . --salida build/paquete

# Validar un paquete
python sdk/validar_paquete.py <carpeta_del_paquete>

# Pruebas del contrato y del escáner
python -m unittest discover -s sdk/pruebas -v

# Publicar versión v<LINO_VERSION> en GitHub (gh autenticado)
python publicar.py
```

Detalle completo en [`04_generacion.md`](04_generacion.md) y [`06_addons_y_sdk.md`](06_addons_y_sdk.md).

## Reglas de oro para un agente que modifique Lino

1. **No enlaces add-ons dentro de `lino.c`.** Las apps son binarios separados con su propio
   repositorio; el núcleo solo conoce el contrato y la caché generada por los escáneres.
2. **No añadas dependencias nuevas** (JSON, SQLite, frameworks). El patrón es TSV, escritura
   atómica (`tmp` + `rename`) y Python con Pillow solo en los escáneres de escritorio/Kindle.
3. **Respeta las variables de entorno de prueba** (`LINO_DEMO`, `LINO_ACCESOS`, etc.). Son
   el mecanismo de verificación sin Kindle; no las elimines.
4. **Un solo dueño de pantalla y táctil.** Mientras corre un add-on o un lanzador externo,
   Lino no corre. La coordinación es por código de salida y `/tmp/lino_lanzar`.
5. **Limpia punteros globales al destruir páginas** (etiquetas de Ajustes, Red, Actualizar).
   El temporizador de 20 s los actualiza y un puntero colgante provoca segfault (ya ocurrió).
6. **Llama a `kp_limpiar()`** en transiciones grandes para evitar fantasmas en tinta.
7. **Documenta los cambios de contrato** en `docs/MINI_APPS.md` y en `sdk/README.md`; la
   fuente canónica de validación es `lino_apps_validar.py`.
8. **Prueba en host** cuando sea posible (arnés de escritorio con `LINO_DEMO=1`); indica en
   tu entrega qué se probó en arnés y qué queda pendiente en el PW3.

## Documentos normativos previos

Esta carpeta resume y actualiza; ante duda de contrato, mandan:

- [`../MINI_APPS.md`](../MINI_APPS.md) — contrato de add-ons `api = 1`.
- [`../LINO.md`](../LINO.md) — notas técnicas históricas y verificaciones en PW3.
- [`../../sdk/README.md`](../../sdk/README.md) — uso del SDK.
- [`../../../Lino-struct.md`](../../../Lino-struct.md) — guía para construir apps (en la raíz
  del espacio de trabajo, fuera del repositorio).
