# Lino

**Lino** es una interfaz de inicio nativa para Kindle, escrita en C sobre LVGL 9.6 y pensada
para pantallas de tinta electrónica. No es un tema ni un plugin de KOReader: dibuja su propia
experiencia de tableta, con reloj, accesos directos, panel deslizable de notificaciones y
ajustes rápidos.

> **Nombre inicial:** Lino es el nombre provisional del proyecto hasta que se decida uno
> definitivo. Estado actual: **prototipo 0.3 (Fase 2)**, funcionando en un Kindle PW3.

![Inicio de Lino en un Kindle PW3](docs/capturas/01_inicio.png)

## Qué ofrece

- **Inicio limpio:** reloj grande, fecha en español, saludo y barra de estado con hora, Wi-Fi,
  batería y contador de notificaciones.
- **Dos páginas de inicio:** Inicio (Apps, Calendario, Notas, Ajustes / Biblia, Panel,
  Calculadora, Wi-Fi) y **Agenda**, a la que se llega deslizando a la izquierda. Al pie:
  indicador de páginas, ayuda contextual y **Organizar**.
- **Cajón de aplicaciones:** capa sobre Inicio abierta desde el acceso **Apps**, con chips
  **Todas / Lino / Accesos** y un registro mínimo de aplicaciones (Ajustes, Acerca de, Bible
  Study Hub y Biblioteca Kindle), más **Calendario** ya operativo. Notas y Calculadora siguen
  siendo marcadores de las próximas fases.
- **Calendario:** app completa con rejilla mensual, navegación, selección de día, agenda y
  alta/baja de eventos. Incluye un widget en la página Agenda con tres tamaños (2×2, 4×2 y
  4×4) y modo **Organizar** para cambiar el tamaño; los eventos y la variante se guardan en
  `/mnt/us/lino/data/calendario.tsv` y `/mnt/us/lino/config/inicio.tsv`.
- **Tarjeta Continuar:** abre Bible Study Hub si BSH-LVGL está instalado.
- **Rejilla de accesos:** Apps, Calendario, Notas y Ajustes en la primera fila; Biblia, Panel,
  Calculadora y Wi-Fi en la segunda.
- **Panel deslizable:** se abre tocando la barra superior o deslizando hacia abajo desde ella.
  - Wi-Fi, Luz, Reposo y Refrescar.
  - Brillo en cinco posiciones (0, 6, 12, 18, 24 de `flIntensity`), con **−** y **+** a los
    lados del deslizador.
  - Notificaciones: borrar una o **Borrar todo**.
  - Engranaje para Ajustes y botón **Cerrar**.
- **Notificaciones locales:** se leen de `/mnt/us/lino/data/notificaciones.tsv`
  (`hora<TAB>título<TAB>texto`, una por línea). Si no existe, Lino muestra una bienvenida.
- **Ajustes y Acerca de Lino.**
- **Pantalla de reposo** propia (ya conectada a `powerd`, pendiente de validar en el PW3).
- **Puente con BSH-LVGL:** la tarjeta Continuar o el acceso Biblia abren BSH-LVGL; al salir de
  BSH-LVGL se vuelve a Lino. El supervisor `lino.sh` conserva la pausa de la interfaz de
  Amazon entre ambas apps.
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
| `salida/lino/lino.sh` | Supervisor de sesión: pausa Amazon, lanza Lino, gestiona la vuelta desde BSH-LVGL y restaura al salir |
| `salida/lino/Inter-*.ttf` | Fuentes Inter que Lino carga al arrancar |
| `salida/documents/Lino.sh` | Lanzador de biblioteca **Lino Inicio** con el icono de Lino incrustado |

`armar.py` genera `lv_conf.h` y compila LVGL solo la primera vez; después reutiliza `obj/` y
solo recompila lo que haya cambiado. No usa SQLite ni KOReader.

## Instalación en un Kindle con acceso a shell

Con el Kindle por SSH/SCP (por ejemplo en `192.168.1.3:2222`):

```sh
ssh root@KINDLE 'mkdir -p /mnt/us/lino/data /mnt/us/lino/config /mnt/us/lino/apps /mnt/us/lino/logs'
scp salida/lino/lino salida/lino/lino.sh \
    salida/lino/Inter-*.ttf root@KINDLE:/mnt/us/lino/
scp salida/documents/Lino.sh root@KINDLE:/mnt/us/documents/
```

Luego abre **Inicio** en la biblioteca del Kindle: la tarjeta **Lino** aparece en «Desde tu
biblioteca». Al tocarla se ejecuta `/mnt/us/lino/lino.sh` y se abre Lino. Si ya tenías la
biblioteca abierta, refresca el inicio (o reinicia la interfaz) para ver el icono.

Para lanzarlo a mano: `cd /mnt/us/lino && ./lino.sh`. Los datos de Lino viven en
`/mnt/us/lino/data/` (notificaciones, y en el futuro calendario y notas), la configuración en
`/mnt/us/lino/config/` y los futuros mini-apps/recursos en `/mnt/us/lino/apps/`.

La tarjeta **Continuar / Biblia** necesita que BSH-LVGL esté instalado en
`/mnt/us/lvglprueba/bshlvgl`; sin él, Lino funciona igual y avisa de que la app no está
disponible. El acceso **Kindle** cierra Lino y devuelve la biblioteca de Amazon.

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
- **Iconos:** SVG propios en `iconos/lino/` y una selección de `iconos/ui/`; se convierten a
  máscaras A8 de LVGL en tiempo de compilación con `lino_svg.py`.
- **Sesión:** `lino.sh` pausa `awesome` y `JunoStatusBarDriver`, descarga splash/screensaver y
  lanza Lino. Un `trap EXIT` restaura siempre Amazon. El código de salida 42 encadena Lino →
  BSH-LVGL → Lino sin devolver la pantalla a la biblioteca.

La explicación detallada, las pruebas realizadas y los límites conocidos están en
[`docs/LINO.md`](docs/LINO.md).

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

Probado en **PW3 5.16.2.1.1**: inicio, panel por toque y por deslizamiento, cierre por
deslizamiento, Ajustes, Acerca de, azulejo Luz, Borrado de notificaciones, lanzamiento desde
la biblioteca, ida y vuelta a BSH-LVGL y salida a la biblioteca de Amazon.

La **Fase 1** quedó verificada en el PW3 el 22 dic 2026: Inicio ⇄ Agenda con deslizamiento,
cajón por deslizamiento arriba, chips Todas/Accesos, Ajustes desde el cajón, −/+ de brillo,
ida y vuelta a BSH-LVGL y salida a Amazon desde el cajón.

La **Fase 2** (Lino 0.3, 967.728 bytes) está implementada y validada en el arnés de escritorio:
Calendario con eventos, alta/baja, widgets 2×2 / 4×2 / 4×4, agenda lateral y Organizar con
persistencia. El despliegue final y la prueba completa en el PW3 quedan pendientes de la
próxima sesión con el aparato despierto.

Pendiente / mejoras abiertas:

- **Fase 3 — Notas:** editor, teclado en pantalla y widget; después más herramientas.
- Validar reposo/despertar, `Reposo`, Wi-Fi real y el resto de combinaciones de brillo en el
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
