# Mini-apps y add-ons de Lino — contrato v1

Estado: **fases 0–2 implementadas** (22 dic 2026). Contrato congelado para `api = 1`,
esqueleto del SDK, validador, escáner/registro y lanzamiento con vuelta a Lino desde el
cajón y Ajustes → Aplicaciones. Las fases 3–5 (SDK gráfico, primeras apps, dock/widgets)
siguen pendientes. Este documento es la referencia para no acoplar las apps a `lino.c`.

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

- `include/lino_app.h`: versión de API, nombres de variables de entorno y códigos de salida.
- `validar_paquete.py`: validador de manifiesto, `exec` e icono; devuelve diagnóstico claro.
- `plantilla/`: paquete de ejemplo (`id=hola`) con manifiesto, icono PNG propio y una fuente C
  mínima para comprobar el empaquetado.
- `pruebas/test_contrato.py`: pruebas positivas y negativas del contrato.

La biblioteca de interfaz se incorporará en la Fase 3 (driver de tinta/táctil, tema, fuentes,
controles, cabecera, teclado general de BSH-LVGL y empaquetado). Cada app enlazará esa
biblioteca en su propio binario estático ARM; no se enlaza `lino.c`.

## 6. Primeras apps

| App | id del paquete | Objetivo | Lo que ejercita |
| --- | --- | --- | --- |
| **KindlePad** | `kindlepad` | Bloc de notas: lista de notas, editor de texto y guardado local | **Icono propio** (`icon.png` propio de KindlePad), teclado general, datos persistentes y primer widget de notas |
| **Calculadora** | `calculadora` | Operaciones aritméticas básicas en tinta | App mínima sin teclado ni persistencia; piloto técnico del empaquetado y del SDK |
| **Archivos** | `archivos` | Explorador del almacenamiento del Kindle para ver carpetas, archivos y sus datos; empieza en solo lectura | Permisos, navegación por `/mnt/us/`, listas y manejo de muchos elementos |

Orden de desarrollo propuesto:

1. **Calculadora**: la vertical más pequeña para validar SDK, icono propio, lanzamiento y
   vuelta a Lino en el PW3.
2. **KindlePad**: primer app de producto. Su icono se diseña en su propio repositorio; usa el
   teclado general y guarda notas en `LINO_APP_DATA`.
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
| **3 — SDK y primera vertical** | SDK de interfaz, plantilla definitiva y Calculadora en su repo | Calculadora se instala y funciona desde el cajón |
| **4 — KindlePad y Archivos** | KindlePad con icono propio, notas, teclado y persistencia; Archivos en solo lectura | Ambas se instalan por separado y vuelven a Lino; KindlePad conserva notas |
| **5 — Dock, widgets y dureza** | Asignación de add-ons al dock, acciones, widget de notas y pruebas de fallos | Reasignar persiste; widget se actualiza; borrar/crashear una app no rompe Lino |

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

No están en esta entrega: el SDK gráfico, las apps reales, el interruptor UI de
habilitar/deshabilitar (por ahora se usa el archivo `.disabled`), las acciones rápidas, el dock
dinámico y los widgets de add-ons.
