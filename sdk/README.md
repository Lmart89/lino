# SDK de add-ons de Lino — Fase 4 (revisión KindlePad 0.3)

Esta carpeta contiene el **contrato público** y las herramientas mínimas para que una
mini-app de Lino viva en su propio repositorio y se compile como ejecutable separado.

El documento normativo es [`docs/MINI_APPS.md`](../docs/MINI_APPS.md), contrato `api = 1`.

## Contenido

| Ruta | Qué es |
| --- | --- |
| `include/lino_app.h` | Versión de API, variables de entorno y códigos de salida |
| `include/lino_ui.h` | Tema monocromo, fuentes Inter, cajas, textos y botones |
| `runtime/lino_app.c` | Pantalla, táctil con cola de toques y bucle LVGL del add-on |
| `runtime/lino_ui.c` | Implementación del tema y fuentes del SDK |
| `runtime/kindle_pantalla.c/.h` | Driver de tinta compartido con Lino (copia de la Fase 3) |
| `runtime/lino_teclado.c/.h` | Teclado general de BSH-LVGL para campos de texto |
| `construir_addon.py` | Compila `src/*.c` + runtime con `liblvgl.a` de Lino y empaqueta |
| `validar_paquete.py` | Validador de un paquete: manifiesto, `exec` e icono PNG (fachada de `lino_apps_validar.py`) |
| `plantilla/` | Paquete de ejemplo `hola`: manifiesto, icono propio, fuente C y `construir.py` |
| `pruebas/test_contrato.py` | Pruebas positivas y negativas del contrato |

Los add-ons **no se enlazan dentro de Lino** ni modifican `lino.c`. Cada uno es un binario
ARM estático con su propio repositorio; el escáner `lino_apps.py` ya los descubre en
`/mnt/us/lino/apps/<id>/`, Lino los lista en el cajón y en Ajustes → Aplicaciones, y el
supervisor los lanza con `app:<id>`. El SDK gráfico ya está incluido: `lino_app_iniciar()`
monta pantalla, fuentes, cabecera y botón Atrás; `lino_ui.h` ofrece cajas, textos y botones
del tema; `lino_app_ejecutar()` atiende el táctil y termina ordenadamente.

## Validar un paquete

```powershell
python sdk/validar_paquete.py <carpeta_del_paquete>
python sdk/validar_paquete.py --json <carpeta_del_paquete>
```

Devuelve `OK` con código 0 o `ERROR` con código 1. Usa Pillow para comprobar que el icono
sea PNG cuadrado de 256–2048 px. En Windows no se comprueba el bit de ejecución de `exec`
(sí se hace en el Kindle).

## Probar la plantilla

Con Zig disponible en `ZIG` o en el `PATH`:

```powershell
python sdk/plantilla/construir.py
python sdk/validar_paquete.py sdk/plantilla
```

La compilación escribe `sdk/plantilla/bin/hola` (ignorado por git). Es una fuente mínima que
imprime su `LINO_APP_ID` y vuelve con código 0: demuestra el empaquetado y el contrato de
proceso sin interfaz gráfica. Para apps con interfaz se usa `construir_addon.py`.

## Compilar una app gráfica

Con Lino ya compilado (`python armar.py` en el checkout de Lino) y las variables `ZIG`,
`LVGL` y `LINO_CORE` apuntando a Zig, LVGL 9.6.0 y el checkout de Lino:

```powershell
python $env:LINO_CORE\sdk\construir_addon.py --app . --salida build\paquete
```

La app aporta `lino-app.tsv`, `icon.png` y `src/*.c`; el script compila también
`runtime/lino_app.c`, `runtime/lino_ui.c`, `runtime/kindle_pantalla.c` y
`runtime/lino_teclado.c`, enlaza con `obj/liblvgl.a` de Lino y valida el paquete resultante.
El binario es ARMv7 estático e independiente. La fuente de letras se carga en ejecución de
`/mnt/us/lino/Inter-*.ttf` (o `LINO_FONTS_DIR`).

API mínima:

```c
if (!lino_app_iniciar("Mi app")) return 1;
// construir lino_app_raiz() con lino_ui_boton/caja/texto…
return lino_app_ejecutar();  // vuelve al pulsar Atrás
```

Opciones añadidas en la revisión 0.2:

- `lino_app_al_atras(int (*cb)(void))`: hook opcional del botón Atrás de la cabecera; el
  callback devuelve `1` para salir o `0` para quedarse (KindlePad lo usa para confirmar
  cambios sin guardar).
- `lino_ui_boton_f(padre, texto, x, y, w, h, cb, dato, estilo, fuente)`: botón con fuente
  concreta; `lino_ui_boton()` equivale a pasar `lino_f_boton`. KindlePad usa `lino_f_app`
  para su barra compacta.
- Si se usa un teclado compartido y se cambia a otro campo, llamar `kt_set_campo()` con el
  mismo teclado; no usar `kt_liberar()` mientras el teclado principal siga vivo, porque
  `kt_set_campo()` no vuelve a fijar el puntero global `kt`.
- `lino_app_ejecutar()` comprueba cada 700 ms si otro proceso (cvm, que sigue vivo con los
  add-ons) repintó el framebuffer (`kp_fb_ajeno()`) y, en tal caso, devuelve el último
  cuadro de la app con `kp_fb_restaurar()`. No hay que hacer nada en la app.

## Fase 5: acciones y widget

- `lino-app.tsv` admite los campos opcionales `actions` (hasta 4 `Etiqueta|clave` separadas
  por `;`) y `widget` (tipo corto; `notas` es el único que Lino dibuja actualmente).
  `lino_apps_validar.py` los valida; `manifest.tsv` los pasa en dos columnas nuevas al final.
- Una acción del dock se lanza con `LINO_APP_ACTION=<clave>` en el entorno. Si la app
  pública acciones debe leer esa variable al arrancar y comportarse en consecuencia; sin
  acción, la variable llega vacía.
- Un widget de notas se activa declarando `widget notas` y escribiendo de forma atómica
  `LINO_APP_DATA/widget.tsv` (`tipo	notas`, `titulo`, hasta tres `linea`, `pie`). Lino solo
  lo lee al construir Inicio; la app debe actualizarlo al cambiar el contenido que quiera
  mostrar.
- El supervisor pone en cuarentena 300 s un add-on tras 3 salidas con código distinto de 0
  (`data/apps/<id>/fallos` y `data/apps/<id>/cuarentena`). Una salida normal limpia ambos.

Pruebas del contrato:

```powershell
python -m unittest discover -s sdk/pruebas -v
```

## Próximos pasos

1. ~~Fase 1: escáner y registro (`lino_apps.py`, `lino_apps.c/.h`).~~ Hecha.
2. ~~Fase 2: `app:<id>` en el supervisor, cajón de apps y vuelta a Lino.~~ Hecha.
3. ~~Fase 3: biblioteca de interfaz y **Calculadora** como primera app.~~ Hecha.
4. ~~Fase 4: **KindlePad** y **Archivos** en solo lectura.~~ Hecha; KindlePad 0.4 es un editor
   de texto plano tipo Notepad con abrir/guardar como libre, hasta 2 MiB en páginas de 8 KiB,
   acciones rápidas y widget de notas (revisión del 23 dic 2026).
5. ~~Fase 5: dock dinámico, acciones y widgets de add-ons.~~ Hecha el 23 dic 2026; ver
   [`docs/MINI_APPS.md`](../docs/MINI_APPS.md) sección 13.

Para probar un paquete en el PW3, copia su carpeta en `/mnt/us/lino/apps/` y reinicia Lino;
en el siguiente escaneo aparece en el cajón. Un `.disabled` dentro de la carpeta lo oculta.
