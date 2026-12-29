# 01 — Arquitectura de Lino

## 1. Qué es Lino

Lino es una interfaz de inicio nativa para Kindle escrita en **C sobre LVGL 9.6**, orientada
a tinta electrónica (pantalla objetivo 1072×1448, probada en PW3; previstas PW4 y K4). Dibuja
su propia experiencia tipo tableta: Inicio con reloj y dock, Agenda con widget de calendario,
cajón de aplicaciones, panel de control/notificaciones, Ajustes, Acerca de, fondos,
suspensión y un gestor de add-ons.

Se abre desde la tarjeta **Lino** de la biblioteca de Amazon (lanzador `/mnt/us/documents/Lino.sh`)
o a mano con `cd /mnt/us/lino && ./lino.sh`. No sustituye todavía al arranque de Amazon.

## 2. Capas y responsabilidades

```text
┌──────────────────────────────────────────────────────────────────────┐
│ lino.c  (LVGL)                                                       │
│  Inicio · Agenda/widget calendario · app Calendario · Cajón         │
│  Panel · Ajustes · Red/SSH · Fondos · Apps · Actualizar · Acerca    │
│  Teclado (lino_teclado.c) · Fondos (lino_fondos.c)                   │
│  Datos TSV (lino_datos.c) · Add-ons (lino_apps.c) · Launchers        │
├──────────────────────────────────────────────────────────────────────┤
│ main.c  (runtime de dispositivo)                                     │
│  poll() de entradas · táctil evdev con cola · cruceta K4 · powerd    │
│  suspensión/despertar · detección de repintado ajeno · salida        │
├──────────────────────────────────────────────────────────────────────┤
│ kindle_pantalla.c  (driver de pantalla)                              │
│  mmap /dev/fb0 · EPDC (PW2/Zelda/Rex/einkfb) · L8 → tinta            │
│  refrescos parciales por zonas · GC16 completo · copia de retorno    │
└──────────────────────────────────────────────────────────────────────┘
        ▲ procesos hijos desde lino.c (system/fork): lino_actualizar.py,
          dropbear (SSH), y lanzadores gestionados por lino.sh
```

### `lino_crear()` — inicialización

`lino_crear(void (*al_salir)(lv_event_t *))` es el punto de entrada de la interfaz:

1. Guarda `W`, `H` (`kp_ancho()`, `kp_alto()`) y detecta `LINO_DEMO` (modo de prueba).
2. Lee estado del sistema (`estado_leer()`: Wi-Fi, batería, brillo) salvo en demo.
3. `notis_leer()` — notificaciones de `data/notificaciones.tsv`.
4. `lino_datos_iniciar()` — eventos, variante de calendario, accesos, fondos elegidos.
5. `lino_lanzadores_cargar()` — manifiesto de Documentos.
6. `lino_apps_cargar()` + `acceso_apps_reconstruir()` — add-ons.
7. `lino_fondos_cargar()`, `calendario_iniciar_estado()`, `cargar_fuentes()`.
8. `construir_inicio()` — crea raíz, dos páginas, barra, dock, pie y cajón lógico.
9. Temporizador `reloj_tick` cada **20 s** (reloj, fecha, batería, Wi-Fi, brillo, contador).
10. Si no es demo: lee configuración SSH, arranca/verifica SSH y crea `ssh_vigilar` cada **3 s**.

La API pública está en `lino.h` (ver [`03_menus_y_navegacion.md`](03_menus_y_navegacion.md)).

### `main.c` — bucle de dispositivo

- **Pantalla/tinta:** `kp_crear()` crea el display LVGL L8 (`DIRECT`). `kp_limpiar()` pide un
  GC16 completo en el siguiente cuadro; `kp_esperar()` espera al refresco en curso.
- **Táctil:** abre `/dev/input/event0..15`; toma en exclusiva el primer dispositivo con
  `ABS_MT_POSITION_X` (`EVIOCGRAB`). Un lector propio (no `lv_evdev`) guarda cada cuadro del
  táctil en una cola circular de 32 entradas para no perder pulsaciones cortas durante
  refrescos lentos. Escala coordenadas con `input_absinfo`.
- **Anti-fantasma (PW4):** si existe `/mnt/us/antifantasma`, ignora contactos que empiezan en
  dos franjas concretas de la pantalla dañada.
- **Botones/cruceta:** traduce códigos del K4/K3 a `LV_KEY_*` y los entrega por una cola de
  teclado a un `LV_INDEV_TYPE_KEYPAD` con grupo por defecto.
- **Botón de encendido / powerd:** escucha `lipc-wait-event ... goingToScreenSaver,outOfScreenSaver`
  y también lee `KEY_POWER` directamente. Al dormir llama a `lino_dormir(1)`, fuerza un
  refresco, espera y detiene el bucle de eventos; al despertar reabre las entradas (el táctil
  del PW4 se reinicia al suspender) y llama a `lino_dormir(0)`.
- **Reapertura de entradas:** si una entrada falla (`POLLERR/HUP/NVAL`) o al despertar,
  `reabrir_entradas()` cierra y reabre todo (máximo una vez cada 2 s para no gastar batería).
- **Repintado ajeno:** cada 700 ms comprueba `kp_fb_ajeno()`. La biblioteca de Amazon (`cvm`)
  sigue viva y puede pintar encima; si detecta un cuadro ajeno, `kp_fb_restaurar()` repinta
  el último cuadro de Lino.
- **Inactividad:** si pasan `MINUTOS_INACTIVO` (1440 = 24 h, definido en compilación) sin
  toques, sale con código 0.
- **Salida:** `lino_salir()`, cierra powerd y suelta botones. Si el código de salida es
  **42** o **43**, cierra el framebuffer con `kp_cerrar_sin_restaurar()` y devuelve el código
  al supervisor (no restaura la pantalla de Amazon). En cualquier otro caso llama a
  `kp_cerrar()` (restaura la copia previa del framebuffer) y ejecuta
  `killall -CONT cvm JunoStatusBarDriver awesome` como red de seguridad.

## 3. Sesión completa: `lino.sh`

`lino.sh` es el supervisor. Su ciclo:

1. Crea carpetas (`data`, `config`, `apps`, `logs`, `cache/*`, `fondos/reposo`).
2. Registra `trap 'restaurar' 0` para devolver siempre el control a Amazon al salir.
3. **Guarda la pantalla original antes de tocar nada**:
   `cat /dev/fb0 > /tmp/lino_fb_entrada.raw` y exporta `LINO_FB_ENTRADA`. Esto permite que
   `kp_crear()`/`kp_cerrar()` devuelvan la biblioteca limpia (sin restos de Lino).
4. `pausar_interfaz`: oculta la barra de estado (pillow), descarga splash/screensaver
   (blanket) y detiene (`SIGSTOP`) `awesome` y `JunoStatusBarDriver` si están vivos.
5. `escanear_lanzadores`: ejecuta con Python 3 `lino_lanzadores.py`, `lino_fondos.py` y
   `lino_apps.py` (en ese orden, salida al log).
6. Exporta `TZ` (musl no lee `/etc/localtime`) y `DISPLAY=:0.0`.
7. Bucle principal:
   - `pausar_interfaz` (por si la app anterior reanudó Amazon).
   - `escanear_lanzadores`.
   - Ejecuta `/mnt/us/lino/lino` y guarda su código `rc`.
   - `rc == 43`: reinicio tras actualización → vuelve a lanzar Lino sin restaurar Amazon.
   - `rc == 42`: lee `/tmp/lino_lanzar` (línea 1 = destino; línea 2 opcional = acción):
     - `launcher:<ruta>`: solo se aceptan rutas bajo
       `/mnt/us/lino/cache/lanzadores/lanzar_*.sh`. Ejecuta con `reactivar_para_app`
       (despierta `awesome`, Juno, pillow y muestra la barra; las apps GTK/X11 como
       GambatteK2 necesitan Xorg activo y `DISPLAY`), espera y, si el lanzador se desprendió
       de su app, vigila procesos nuevos y el estado de `awesome` hasta que termine.
     - `app:<id>`: valida el id (`[a-z0-9-]`), usa
       `/mnt/us/lino/cache/apps/lanzar_<id>.sh`, comprueba cuarentena
       (`data/apps/<id>/cuarentena`), y ejecuta **sin reactivar Amazon** (el add-on dibuja
       en el framebuffer como Lino). Pasa `LINO_APP_ACTION` con la clave validada
       (`[a-z0-9-]`, máx. 24). Registra el resultado (fallos/cuarentena) y no aplica watchdog
       (el lanzador hace `exec` y `wait` espera a la app).
     - Valores heredados `bshlvgl` y `folio`: rutas directas ya probadas.
   - Cualquier otro `rc` cierra el bucle y el `trap` restaura Amazon.

Detalle del entorno que recibe un add-on en [`06_addons_y_sdk.md`](06_addons_y_sdk.md).

### Códigos de salida de Lino

| Código | Significado | Supervisor |
| --- | --- | --- |
| `0` | Salida normal: “Salir a la biblioteca”, “Documentos del Kindle”, inactividad 24 h, señal | Restaura Amazon y termina |
| `42` | Abrir app/lanzador/add-on; el destino está en `/tmp/lino_lanzar` | Ejecuta la app y relanza Lino |
| `43` | Reinicio tras actualización | Relanza Lino sin restaurar Amazon |
| otro | Fin inesperado | Restaura Amazon y termina |

## 4. Frontera de hardware (driver de tinta)

`kindle_pantalla.c`:

- Dibuja LVGL en un búfer L8 del tamaño de la pantalla (`0` negro, `255` blanco).
- Detecta la variante de EPDC probando ioctls: `PW2` (PW2/PW3), `Zelda` (Oasis 2/3),
  `Rex` (PW4/KT4) y `einkfb` (K3/K4). Soporta 8 bpp y 4 bpp.
- En cada cuadro copia al framebuffer solo las zonas cambiadas (hasta 16, unidas con margen
  de 8 px) y pide un refresco parcial (onda `AUTO`). El primer cuadro y `kp_limpiar()` usan
  GC16 completo.
- Guarda una **copia de pantalla** al abrir (`LINO_FB_ENTRADA` si existe; si no, la actual) y
  la devuelve en `kp_cerrar()` esperando primero al refresco (`kp_esperar()`).
- Mantiene una copia alineada de lo último pintado (`buf_lv`) para `kp_fb_ajeno()` (comparar
  framebuffer con lo nuestro) y `kp_fb_restaurar()` (volver a copiarlo y refrescar).

## 5. Modelo de estado en memoria de `lino.c`

No hay framework de estado: son variables estáticas de archivo (visibles en la parte
superior de `lino.c`). Las más importantes:

- Geometría y salida: `W`, `H`, `U(v)` (escala proporcional al ancho desde 1072), `cb_salir`,
  `codigo_salida`, `es_demo`.
- Fuentes Inter (Tiny TTF desde `Inter-Bold.ttf`): `f_micro, f_texto, f_app, f_peq, f_titulo2,
  f_cuerpo, f_fila, f_fecha, f_tarj_tit, f_pag_tit, f_panel_hora, f_grande, f_reloj`.
- Estado del sistema: `est_wifi`, `est_bat`, `est_cargando`, `est_brillo`, `brillo_anterior`.
- Notificaciones: `notis[]`, `n_notis`, `notis_archivo`.
- Panel: `panel`, etiquetas `panel_hora/panel_fecha`, azulejos y slider.
- Páginas: `pagina`, `pagina_tipo` (1 Ajustes, 2 Acerca, 3 Fondos, 4 Aplicaciones, 5
  Actualizar, 6 Red), etiquetas vivas `aj_*`, `red_*`.
- Actualización: `act_msg`, botones y temporizador de 350 ms.
- Inicio: `raiz`, `hojas`, `paginas[2]`, `pagina_actual`, `puntos[2]`, `btn_organizar`,
  `lbl_version_lino`, `lbl_ayuda_pagina`, `fondo_img`, `barra_*`, `btn_badge`.
- Cajón y dock: `cajon`, `cajon_lista`, `dock_cont`, `dock_menu`, `dock_menu_indice`,
  `dock_menu_modo`, `dock_cx[]`, `dock_menu_ancho`, `dock_largo_tick`, `ACCESOS_APP[]`.
- Widget/calendario: `cal_widget`, `cal_variante_app`, estado de mes/día seleccionado.
- Suspensión: `reposo_capa`.
- SSH: `ssh_activo`, `ssh_puerto`, `ssh_habilitado`, `ssh_ultimo_fallo`, `ssh_clave`.

**Regla:** al borrar una página o panel hay que anular los punteros a objetos LVGL que
viven en ella. `pagina_crear()` limpia `aj_wifi_val`, `aj_brillo_val`, `red_*` antes de crear
la nueva; `pagina_cerrar_cb()` también. `act_olvidar()` detiene el temporizador de
actualización.

## 6. Escalado y resolución

- Diseño de referencia: **1072×1448**.
- `U(v)` en `lino.c` y `lino_ui_u(v)` en el SDK multiplican por `W / 1072`.
- Los tamaños de letra se crean también con `U(px)` al cargar las fuentes.
- Cambiar de dispositivo con otra resolución no requiere tocar coordenadas, solo comprobar
  que fuentes, iconos y dock escalan bien. El driver detecta el tamaño real del framebuffer.

## 7. Decisiones de diseño relevantes

- **Sin animaciones**: transiciones por refresco completo (`kp_limpiar()`) para evitar
  fantasmas de tinta.
- **Pantalla blanca y tarjetas casi blancas** (`NUBE`, `PULSO`) con bordes `LINEA` oscuros;
  todo el texto de Lino usa **Inter Bold**.
- **Sin iconos binarios embebidos salvo los SVG de la interfaz**: los iconos de Lino se
  generan en compilación; los de apps y lanzadores se generan en el Kindle con Pillow.
- **Estado en archivos TSV planos** bajo `/mnt/us/lino/` (ver [`05_datos_y_persistencia.md`](05_datos_y_persistencia.md)).
- **La interfaz nunca toca la red**: la actualización se delega a `lino_actualizar.py`, que
  escribe un estado TSV que la UI sondea.
- **La UI no borra ni modifica archivos de usuario** salvo sus propios TSV de configuración.
- **Un fallo de una app no deja la pantalla sin interfaz**: el supervisor siempre relanza Lino.
