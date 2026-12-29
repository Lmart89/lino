# 02 — Interfaz de Lino

Todo el dibujo está en `lino.c` sobre LVGL 9.6, con utilidades propias (`caja`, `caja_clic`,
`texto`, `texto_en`, `imagen`, `pulsable`) y el teclado en `lino_teclado.c`. Escala: diseño
de referencia 1072×1448 con `U(v) = v * W / 1072`.

## 1. Tema y tipografía

Paleta (`lino.c`):

| Nombre | Valor | Uso |
| --- | --- | --- |
| `TINTA` | `#111111` | Texto principal, tarjetas negras, elemento seleccionado |
| `TINTA_2` | `#2B2B2B` | Estado pulsado de tarjetas negras |
| `BLANCO` | `#FFFFFF` | Fondo de pantalla, tarjetas, texto sobre negro |
| `GRIS` | `#3C3C3C` | Texto secundario |
| `GRIS_2` | `#555555` | Texto terciario, iconos inactivos |
| `LINEA` | `#4D4D4D` | Bordes de tarjetas, botones, filas y azulejos |
| `NUBE` | `#FAFAFA` | Fondo de azulejos y tarjetas suaves |
| `PULSO` | `#EAEAEA` | Estado pulsado y fondos de icono |

Tipografía: Inter Bold cargada en ejecución desde `Inter-Bold.ttf` con Tiny TTF (tamaño de
bufers en `cargar_fuentes()`). Escala de tamaños (en unidades de diseño):

| Variable | px | Uso típico |
| --- | --- | --- |
| `f_micro` | 22 | Etiquetas de iconos del cajón, pies, “Toca para abrir” |
| `f_texto` | 24 | Texto secundario, etiquetas de valor, tarjetas |
| `f_app` | 26 | Etiquetas del dock, títulos de tarjeta, botones |
| `f_peq` | 28 | Hora de barra, batería |
| `f_titulo2` | 30 | Saludo de Inicio, `f_tile` |
| `f_cuerpo` | 29 | Cuerpo de texto de Ajustes/Acerca |
| `f_fila` | 32 | Títulos de filas de Ajustes |
| `f_fecha` | 33 | Fecha bajo el reloj |
| `f_tarj_tit` | 36 | Título de la tarjeta de widget de notas |
| `f_pag_tit` | 46 | Título de páginas (Ajustes, Aplicaciones, cajón) |
| `f_panel_hora` | 48 | Hora de cabecera del panel |
| `f_grande` | 70 | Marca “Lino” en Acerca y reposo |
| `f_reloj` | 132 | Reloj de Inicio y de reposo |

Piezas de estilo comunes:

- **Botón “Atrás” circular** de 78×78 u (`NUBE`, borde `LINEA`, icono `li_back`): en páginas y
  cabecera de add-ons.
- **Filas de ajuste** (`pagina_fila`): tarjeta blanca 976×112 u con borde `LINEA`, radio 26,
  icono en caja `NUBE` 68×68, título `f_fila`, valor opcional a la derecha `f_texto`/`GRIS`.
- **Tarjetas de cajón/add-on**: tarjeta blanca 160×240 u con borde y clic; etiqueta debajo.
- **Aviso breve (toast)** `avisar(txt)`: etiqueta flotante temporal que se quita con temporizador.

## 2. Mapa de pantallas y capas

```text
lv_screen_active()
 └─ raiz (fondo blanco o imagen de fondo elegida)
     ├─ fondo_img (si hay fondo de Inicio)
     ├─ hojas
     │   ├─ páginas[0] = Inicio
     │   └─ páginas[1] = Agenda (se desplazan horizontalmente)
     ├─ pie: puntos de página, Organizar (en ambas páginas), ayuda y versión (solo Agenda)
     ├─ barra superior (78 px, siempre encima)
     └─ cajon (capa opcional al abrir aplicaciones)
lv_layer_top()
 ├─ panel (panel de control y notificaciones, opcional)
 ├─ pagina (Ajustes, Acerca, Fondos, Aplicaciones, Actualizar, Red, Calendario)
 ├─ wm (menú de toque largo de un widget)
 └─ cal_editar / inicio_editar (hojas Organizar de Agenda e Inicio)
lv_layer_sys()
 └─ reposo_capa (pantalla de suspensión)
```

Cada capa superior se destruye al cerrar y llama a `kp_limpiar()`.

## 3. Inicio (página 0)

Construido en `construir_inicio()` y `construir_pagina_inicio()`:

- **Barra superior** (78 u): hora, campana, insignia con contador de notificaciones (máx. “9”),
  chevron central, Wi-Fi y batería con icono a la derecha. Toda la barra es zona de gesto
  para el panel (toque o deslizar hacia abajo).
- **Reloj** grande `f_reloj` a la izquierda, con **fecha en español** y **saludo** según la
  hora (`saludo_hora()`).
- **Widget de Bible Study Hub** (`widget_biblia_crear`): tarjeta negra configurable (variante
  y posición de `inicio.tsv`; por defecto 968×146 en (52,344), bloque de texto centrado en
  vertical). Tocar: si `bshlvgl` existe en `/mnt/us/lvglprueba/bshlvgl` (`bsh_instalado()`),
  sale con código 42 y escribe `bshlvgl` en `/tmp/lino_lanzar`; si no, avisa “Bible Study Hub
  no está instalado”.
- **Widget de notas** (`widget_notas_crear`): solo si algún add-on declara `widget notas`.
  Configurable (por defecto mediano 976×300 en (52,526); pequeño 480×300, grande 976×480).
  Lee `data/apps/<id>/widget.tsv`; muestra icono `li_notes`, rótulo “NOTAS · KINDLEPAD”,
  título, hasta 3 líneas y pie a `alto − 46` (textos al ancho del widget). Sin archivo: “Sin
  notas guardadas” / “Abre KindlePad para escribir”. Tocar abre ese add-on.
- **Zona central despejada** entre widgets y dock.
- **Dock inferior** (`dock_crear`, `dock_redibujar`): hasta 5 accesos de 124×124 u con glifo
  al 120 % y etiqueta `f_app` (máx. 2 líneas). La fila se reparte a lo ancho del pie con
  separación máxima de 150 u y se recentra si hay menos accesos. El indicador de dos puntos
  queda encima de los iconos en Inicio.
- **Pie en Inicio**: **Organizar** se ve también aquí, alineado a la derecha en y=1142 (encima
  del dock); abajo siguen ocultos la versión y la ayuda. Queda la píldora gris del sistema
  (`0xCDCDCD`, 360×8 u).
- **Gestos de página** (`gesto_pagina_cb`): desliza horizontal > 80 u y dominante → cambia a
  Agenda (izquierda) o Inicio (derecha); desliza hacia arriba > 90 u y dominante →
  `lino_mostrar_cajon()`.

### Menú de toque largo de un widget

- Tabla `WIDGETS[]` en `lino.c` (`LinoWidgetDef`: id, nombre, página, posición por defecto,
  variante por defecto y tres tamaños con sus nombres y medidas). La configuración efectiva
  sale de `widget_conf_efectiva()` (`lino_widget_conf_cargar` + valores por defecto + clamp a
  pantalla).
- Toque largo (`LV_EVENT_LONG_PRESSED`) sobre la tarjeta de BSH, la de notas, o sobre
  cualquier hijo clicable del widget de calendario (celdas de día, botones; `widget_marcar_largo`
  engancha `widget_largo_cb` a cada hijo clicable al dibujar) abre `wm` (`wm_abrir`): velo
  transparente `caja_clic(lv_layer_top())` a pantalla completa; tocar fuera cierra sin activar
  nada de abajo. En zonas vacías de un widget el evento llega a `paginas[]` y `pagina_largo_cb`
  busca el widget visible que contiene el punto.
- Tarjeta blanca `U(640)` de ancho, borde `TINTA`, radio 34, anclada bajo el widget (encima o
  dentro de pantalla si no cabe). Filas de 80 u (paso 88) con título `f_tarj_tit` y subtítulo
  `f_micro`; la opción activa va en `TINTA` con texto `BLANCO` y `✓`. Alto
  `U(134) + filas·U(88)`.
- Modos (`wm_modo`): **0 principal** (`Eliminar del fondo`, `Mover`, `Cambiar tamaño`,
  `Cancelar`), **1 mover** (`← Mover a la izquierda`, `Mover a la derecha →`, `Mover arriba`,
  `Mover abajo`, `Listo`; paso de 48 u por pulsación, con clamp, el menú sigue abierto y se
  reancla), **2 tamaño** (`Pequeño`/`Mediano`/`Grande` con su medida y `Listo`; guarda
  variante, recoloca con clamp y redibuja).
- `wm_largo_tick` (como `dock_largo_tick`) suprime 1200 ms los clics: `widget_biblia_cb`,
  `widget_notas_cb` y los callbacks del calendario (`cal_dia_cb`, `cal_semana_cb`,
  `cal_mes_cb`, `cal_hoy_cb`, `cal_widget_abrir_cb`, `cal_widget_agregar_cb`) comprueban
  `widget_clic_suprimido()`.
- `reconstruir_pagina_widgets(pagina)` limpia y reconstruye la página tras un cambio de
  configuración; el cierre/redibujado de `wm` y de las hojas Organizar se difiere con
  `lv_async_call` para no borrar el contenedor de la fila pulsada en su propio callback.
- **Organizar en Inicio** (`inicio_organizar_abrir` → hoja `inicio_editar`, y≈1000): filas
  por widget de Inicio con nombre, estado (“En el fondo · variante (medida)” o “Quitado del
  fondo”) y `Quitar`/`Restaurar`; tocar la fila alterna la visibilidad guardando al instante;
  botón `Listo`.

### Catálogo del dock (`ACCESOS[]`)

Cada `LinoAcceso` tiene `id`, `nombre`, `icono`, `accion`, `dinamico`, `accion_dinamica` y
`app_id` (si no está vacío, es un add-on y se lanza como `app:<id>`).

| id | Nombre | Icono | Acción normal | Acción dinámica (pulsación larga) |
| --- | --- | --- | --- | --- |
| `biblia` | Bible Study Hub | `li_biblia` | Abrir BSH-LVGL | Continuar lectura |
| `folio` | Folio Text Editor | `li_folio` | Abrir Folio (`/mnt/us/folio-text-editor/start.sh`) | Abrir editor |
| `documentos` | Documentos del Kindle | `li_documentos` | Salir a la biblioteca (código 0) | (igual) |
| `calendario` | Calendario | `li_calendar` | Abrir app Calendario | Nuevo evento de hoy |
| `ajustes` | Ajustes | `li_settings` | Abrir Ajustes | Ajustes |
| `acerca` | Acerca de Lino | `li_info` | Abrir Acerca | Acerca de Lino |

Add-ons instalados: se añaden dinámicamente con `app:<id>` y su icono mini
(`acceso_apps_reconstruir()`); `acceso_opcion()`/`acceso_opciones_total()` alimentan
“Reasignar”.

## 4. Agenda (página 1)

- Widget de **Calendario** configurable (posición, visibilidad y tamaño en `inicio.tsv`; por
  defecto grande en (48,186)) con tres variantes: pequeño 2×2 (día grande + primer evento),
  mediano 4×2 (semana lunes–domingo + agenda del día) y grande 4×4 (mes + agenda lateral +
  “Agregar evento”). `calendario_widget_crear()` lee la conf efectiva; el propio contenedor
  no es clicable para no bloquear los gestos de página en sus zonas vacías y el toque largo
  se engancha a los hijos clicables con `widget_marcar_largo(cal_widget, "calendario")`.
- Funciones de dibujo: `calendario_widget_crear()`, `calendario_widget_dibujar()`,
  `cal_widget_pequeno/mediano/grande()`, `calendario_refrescar()`.
- Conserva al pie: ayuda “Desliza a la derecha para volver a Inicio”, **Organizar** (en y=1316),
  versión y puntos en posición inferior.
- Pie `al_organizar_cb`: en Agenda abre `cal_organizar_abrir()` (hoja inferior con 3 tamaños,
  guarda con `widget_conf_guardar_efectiva` y sincroniza `cal_variante`, más botón
  `Quitar del fondo` / `Añadir al fondo` junto a `Listo`, que alterna la visibilidad sin
  perder variante ni posición); en Inicio abre `inicio_organizar_abrir()`.
- Tocar el widget pequeño abre la app de Calendario.

## 5. App Calendario (interna, dentro de `lino.c`)

- **Datos:** `data/calendario.tsv` (`AAAA-MM-DD<TAB>HH:MM<TAB>título<TAB>nota`), máximo 96
  eventos (`LINO_MAX_EVENTOS`), ordenados por fecha/hora/título. Escritura atómica.
- **Estado de navegación:** año/mes visibles, día seleccionado; arranca en hoy
  (`calendario_iniciar_estado()`).
- **`cal_app_abrir()`** muestra la app en `pagina` (capa superior): cabecera con atrás,
  título, botón **Hoy**, mes anterior/siguiente, rejilla mensual de 7 columnas (5 o 6
  semanas) con puntos en días con eventos y círculo negro en el día seleccionado, agenda del
  día y botón **+ Agregar evento**; cada evento tiene botón × para borrar con confirmación
  de diálogo.
- **`cal_dialogo_abrir()`** (Nuevo evento): campo de título de una línea con el **teclado
  general** (`lino_teclado.c`), hora con −30 / +30 min, Guardar y Cancelar. ↵ del teclado
  dispara Guardar de forma diferida (`lv_async_call` → `cal_dlg_enter_async`) para no
  destruir el teclado dentro de su evento. `cal_dlg_cerrar()` llama a `kt_liberar()`.
- `lino_calendario_nuevo_evento()`: entrada pública para abrir Calendario y su diálogo
  (usada por la acción dinámica del dock y por pruebas).
- `cal_editar_*`: edición del tamaño y la visibilidad del widget desde la propia página
  Organizar (Agenda). `inicio_editar_*`: hoja equivalente para los widgets de Inicio.

## 6. Cajón de aplicaciones

`lino_mostrar_cajon()` / `lino_cerrar_cajon()` / `lino_cajon_abierto()`.

- Capa sobre `raiz` debajo de la barra superior (y=78 u) con fondo blanco.
- Cabecera con botón atrás circular y título **Aplicaciones**; a la derecha, contador:
  `N add-ons · M lanzadores` o `M lanzadores · Documentos`.
- Lista desplazable en rejilla de **5 columnas**, paso vertical 300 u; primero **add-ons**
  (icono 160×240 A8) y después **lanzadores de Documentos** (icono 160×240 A8).
- Toque en add-on: `cajon_addon_cb` escribe `app:<id>` en `/tmp/lino_lanzar`, fija
  `codigo_salida = 42` y llama a `cb_salir`.
- Toque en lanzador: `cajon_lanzador_cb` escribe `launcher:<ruta del lanzador generado>`.
- Pie: “Toca una app · al cerrarla vuelves a Lino · atrás para volver”.
- Si no hay nada: “No hay add-ons en /mnt/us/lino/apps ni lanzadores en /mnt/us/documents”.

## 7. Panel de control y notificaciones

`lino_mostrar_panel()` / `lino_cerrar_panel()` / `lino_panel_abierto()`; construcción en
`lino_abrir_panel_interno()`.

- Capa a pantalla completa en `lv_layer_top()`, fondo blanco, refresco completo al abrir y
  cerrar.
- Cabecera con hora, fecha, engranaje que abre Ajustes y botón **Cerrar**.
- **Gestos** (`gesto_panel_cb` en barra y en capas del panel): abrir tocando la barra superior
  o deslizando hacia abajo desde ella (> ~64–70 u); cerrar deslizando hacia arriba sobre el
  panel o su cabecera, o con Cerrar/engranaje.
- **Azulejos** (4): Wi-Fi, Luz, Reposo y Refrescar. Activo = negro con icono/texto blanco;
  inactivo = `NUBE`/`PULSO` con tinta. `panel_tile()` los coloca en rejilla de 2×2
  (478×148 u).
  - **Wi-Fi**: conmuta con `lipc-set-prop com.lab126.wifid cmState` (activar/desactivar);
    estado leído con `lipc-get-prop`. En el panel, si está conectado lo apaga y viceversa.
  - **Luz**: alterna entre 0 y el último brillo no nulo (`brillo_anterior`).
  - **Reposo**: `entrar_suspension()` simulado por `lino_dormir(1)`/`lino_dormir(0)` vía
    `al_reposo`.
  - **Refrescar**: refresco completo (`kp_limpiar()` / `al_refrescar`).
- **Brillo** (`flIntensity` 0..24): etiqueta `NN/24 · descriptor` (`brillo_texto`:
  Apagada, Mínima, Baja, Media, Alta, Máxima), deslizador continuo y botones **−** / **+** de
  un nivel. `aplicar_brillo()` escribe `lipc-set-prop com.lab126.powerd flIntensity N` y
  actualiza `est_brillo` y `brillo_anterior`.
- **Notificaciones** (`panel_lista_notis()`): lee hasta 12 de `data/notificaciones.tsv`,
  muestra hasta 3 visibles con icono, título, texto de hasta 2 líneas, hora y botón ×;
  **Borrar todo** vacía la lista y el archivo. Sin notificaciones: tarjeta explicativa; si
  no existe el archivo, se crea una notificación de bienvenida en memoria.
- Temporizador de 20 s (`reloj_tick`) actualiza etiquetas del panel mientras está abierto.

## 8. Ajustes

`lino_abrir_ajustes()` crea la página tipo 1 con `pagina_crear("Ajustes", 1)` (en
`lv_layer_top()`). Filas (`pagina_fila`, 120 u de paso):

| Fila | Valor mostrado | Acción |
| --- | --- | --- |
| Wi-Fi | Conectado / Desconectado / Sin conexión | Conmuta Wi-Fi y reconstruye Ajustes |
| Ajustes de red | — | Abre `lino_abrir_red()` |
| Brillo | etiqueta `brillo_etiqueta()` | Sube un nivel (`(est_brillo + 1) % 25`) |
| Fondo de pantalla | nombre o “Ninguno” / “No disponible” | Abre selector `inicio` |
| Imagen de reposo | nombre o “Ninguno” / “No disponible” | Abre selector `reposo` |
| Aplicaciones | “Ninguna” / “N app(s)” | Abre `lino_abrir_apps()` |
| Acerca de Lino | `Lino <versión>` | Abre `lino_abrir_acerca()` |
| Actualizar Lino | “Buscar” | Abre `lino_abrir_actualizar()` |
| Actualizar pantalla | — | Refresco completo y reconstruye Ajustes |
| Salir a la biblioteca | — | Sale con código 0 |

Al pie: “Lino <versión> · interfaz nativa para Kindle”. Los selectores de fondos se abren
con `lv_async_call` para no reconstruir la página dentro del evento de clic.

## 9. Ajustes de red (Wi-Fi, IP, SSH)

`lino_abrir_red()` → página tipo 6:

- Lee estado real de SSH con `ssh_leer()` y lo refresca con `red_actualizar()`.
- Filas: **Wi-Fi** (mismo `al_wifi`), **Dirección IP** (refresca al tocar; se obtiene con
  `getifaddrs` de `wlan0` en `red_ip_leer()`), **Servidor SSH** (toque alterna
  encender/detener), **Puerto SSH** (abre el diálogo numérico `lino_abrir_puerto_ssh()`,
  valida 1-65535, reinicia el servidor si está activo y abre su hueco en iptables),
  **Iniciar SSH con Lino** (`ssh_auto`: arranque automático), **Sin comprobación de
  contraseña** (`ssh_sin_contrasena`: opción `-n` de dropbear, desactiva la comprobación
  de contraseña; reinicia el servidor) y **Archivo de
  claves** (diálogo de texto con la ruta completa de `authorized_keys`; se pasa a dropbear
  con `-D <carpeta>`; vacío = ruta automática).
- Tarjeta **Clave pública SSH**: muestra la ruta de `authorized_keys` en uso y una ayuda.
  Con ruta propia se usa esa; si no, `ssh_clave_por_defecto()` (prioridad:
  `/mnt/us/koreader/settings/SSH/authorized_keys` y alternativas del sistema/KOReader).

Gestión de SSH (sección `Ajustes de red` de `lino.c`):

- Preferencia persistida en `config/red.tsv` (`ssh`, `ssh_auto`, `ssh_puerto`,
  `ssh_sin_contrasena` y `ssh_clave`), con escritura atómica (`tmp` + `rename`) en
  `ssh_config_guardar()` y lectura en `ssh_config_leer()`; por defecto habilitado, puerto
  2222, arranque con Lino y ruta de claves automática.
- `ssh_escanear()` recorre `/proc`, identifica procesos `dropbear`/`dropbearmulti`, deduce
  puerto, opción `-n` y directorio de claves (prefiere el que escucha en el puerto
  configurado); `ssh_puerto_abierto()` comprueba el puerto.
- `ssh_arrancar()`: si el puerto configurado no escucha, detiene dropbear previos, abre
  el cortafuegos y lanza el dropbear local en el puerto configurado (`ssh_lanzar_local()`:
  `-p`, `-P`, `-n` si procede y `-D <carpeta>` si hay ruta de claves propia; respaldo por
  `system()`), espera (`ssh_esperar_escucha`). `ssh_detener()` termina los procesos dropbear
  y cierra el hueco del cortafuegos.
- `ssh_cambiar()` alterna el deseo del usuario y aplica; `ssh_aplicar_puerto()`,
  `ssh_aplicar_sin_contrasena()` y `ssh_aplicar_clave()` guardan y reinician el servidor si
  está activo. `ssh_vigilar()` (al arrancar y cada 3 s vía temporizador en `lino_crear`)
  comprueba con `ssh_usa_cfg_actual()` que el dropbear activo use el puerto, `-n` y la
  carpeta de claves configurados; si no coincide o dejó de escuchar, lo detiene y lo
  relanza.
- Log propio en `logs/ssh.log` (`ssh_reg`), además de `logs/lino.log`.
- En compilaciones sin POSIX (host Windows) hay implementaciones vacías para que compile.

## 10. Actualizar Lino (Ajustes → Actualizar Lino)

- Página tipo 5 (`lino_abrir_actualizar()`): lanza
  `/usr/bin/python3 /mnt/us/lino/lino_actualizar.py buscar|instalar <LINO_VERSION>` en
  segundo plano y lee `data/actualizar/estado.tsv` cada 350 ms (`act_tick`, `act_leer`).
- Estados `act_estado`: `ACT_NADA`, `ACT_BUSCANDO`, `ACT_AL_DIA`, `ACT_DISPONIBLE`, `ACT_ERROR`,
  `ACT_TRABAJO`, `ACT_INSTALADO`.
- Botones dinámicos (`act_pintar()`):
  - disponible → “Instalar Lino X” + “Buscar de nuevo”;
  - instalado → “Reiniciar Lino” (escribe/rellena estado y sale con código **43**: el
    supervisor relanza Lino sin devolver la pantalla a Amazon);
  - al día/error/nada → “Buscar actualización”.
- En modo demo (`LINO_DEMO`) `act_lanzar()` no ejecuta el script.
- El protocolo de estado (`estado<TAB>…`, `version`, `texto`) lo escribe `lino_actualizar.py`
  (ver [`04_generacion.md`](04_generacion.md)).

## 11. Acerca de Lino

`lino_abrir_acerca()` → página tipo 2: marca “Lino”, subtítulo, tarjeta `NUBE` con tres
líneas de características (C + LVGL sin KOReader, gesto para el panel, ida y vuelta a Bible
Study Hub), versión y botón negro “Volver a Ajustes”.

## 12. Fondos personalizados

### Preparación (escáner)

`lino_fondos.py` (Pillow, se ejecuta en `lino.sh` al arrancar y tras volver de apps):

- Lee `/mnt/us/lino/fondos/*` (Inicio, tipo `inicio`) y `/mnt/us/lino/fondos/reposo/*`
  (tipo `reposo`). Extensiones: PNG, JPG/JPEG, WEBP, BMP, GIF, TIF/TIFF.
- Recorta con `ImageOps.fit` centrado a **1072×1448**, pasa a L8 y aplica autocontraste.
- Para `inicio` mezcla con blanco al 62 % (`ACLARAR_INICIO = 0.62`) para no tapar textos.
  Para `reposo` deja contraste completo.
- Genera miniaturas L8 de **240×324**.
- Escribe `cache/fondos/manifest.tsv` (columnas: `tipo`, `archivo_original`, `nombre`, `l8`,
  `mini_l8`, `ancho`, `alto`, `mini_ancho`, `mini_alto`) y borra `.l8` obsoletos.
- Variables: `LINO_FONDOS_DIR`, `LINO_FONDOS_CACHE`.

### Carga y uso en Lino

- `lino_fondos.c` carga el manifiesto (`LINO_FONDOS_MANIFEST`, por defecto
  `cache/fondos/manifest.tsv`) con hasta 64 entradas (`LINO_MAX_FONDOS`) y carga cada `.l8`
  bajo demanda (`lino_fondo_imagen()`, `lino_fondo_miniatura()`).
- Selección: `config/fondos.tsv` (`inicio<TAB>archivo`, `reposo<TAB>archivo`) vía
  `lino_datos.c` (`lino_fondo_elegido()`, `lino_fondo_elegir()`).
- Selector (`lino_abrir_fondos(tipo)`, página tipo 3): primera opción “Sin imagen” y rejilla
  de 3 columnas con miniaturas; tarjeta más borde grueso si está elegida. Si no hay imágenes,
  indica la carpeta donde copiarlas y que reinicie Lino. `fondo_elegir_cb()` guarda, aplica
  al fondo de `raiz` si es `inicio`, y vuelve a Ajustes con `lv_async_call`.
- `fondo_actualizar_raiz()` dibuja la imagen elegida como `fondo_img` debajo de todo
  (`lv_obj_move_to_index(..., 0)`); si falta el archivo o no hay selección, vuelve al blanco.
- En reposo, `lino_dormir(1)` pinta la imagen elegida a pantalla completa y, encima, una
  tarjeta blanca 880×560 u con “Lino”, reloj, fecha e indicación de pulsar encendido. Sin
  imagen: pantalla blanca con textos centrados.

## 13. Reposo y suspensión

- `lino_dormir(1)` crea `reposo_capa` en `lv_layer_sys()` (por encima de todo), opaca y
  clicable; pinta la pantalla de reposo y llama a `kp_limpiar()`. `lino_dormir(0)` la borra y
  refresca.
- `main.c` entra en reposo con eventos de powerd (`goingToScreenSaver`) o con `KEY_POWER`:
  `kp_esperar()`, `lino_dormir(1)`, `lv_refr_now(NULL)`, `kp_esperar()` y deja de procesar
  eventos/toques hasta despertar. Al despertar (`outOfScreenSaver` o `KEY_POWER`): reabre
  entradas, `lino_dormir(0)`, reinicia el contador de inactividad.
- El botón **Reposo** del panel invoca el mismo flujo.
- **Pendiente de validar en PW3**: reposo/despertar real y screensaver con imagen.

## 14. Teclado en pantalla (`lino_teclado.c/.h`)

Portado del teclado de BSH-LVGL; lo usa el diálogo Nuevo evento del Calendario y está
disponible para cualquier campo de texto (Lino o add-ons vía SDK).

- QWERTY española con **ñ**; filas: `q…p / a…l ñ / ⇧ z…m ⌫ / 123 , espacio . ↵`.
- Mayúscula automática al empezar frase; ⇧ de una pulsación / bloqueo.
- Capas **123** y **#+=** con números y signos (incluye `«» — – ° §`); vuelta con ABC.
- Variantes acentuadas al mantener una letra (`al_elegir_variante`, globo flotante
  `kt_cerrar_globo()`).
- Borrado sostenido/palabra; doble espacio → `. `; arrastre en espacio mueve el cursor.
- Teclas monocromas con borde al pulsar; repintado solo del área pulsada salvo cambio de capa
  o mayúsculas. Las fuentes de símbolos `⇧ ⌫ ↵` usan Montserrat 28 como respaldo.
- API: `kt_crear(padre, fuente_letras, fuente_especial)`, `kt_set_campo(teclado, textarea)`,
  `kt_get_campo(teclado)`, `kt_cerrar_globo()`, `kt_liberar()`.
- En campos de una línea, ↵ emite `LV_EVENT_READY` sobre el teclado (el diálogo lo captura).
- **Advertencia de uso compartido:** si cambias de campo con un mismo teclado, llama a
  `kt_set_campo()` con ese mismo teclado. No llames a `kt_liberar()` mientras el teclado
  principal siga vivo (no re-fija el puntero global). En el diálogo del calendario,
  `cal_dlg_cerrar()` llama a `kt_liberar()`.

## 15. Notificaciones y estado del sistema

- **Notificaciones locales:** `data/notificaciones.tsv`, una por línea
  `hora<TAB>título<TAB>texto`. Se leen hasta 12 (`MAX_NOTIS`), se muestran 3. Borrar una o
  todo reescribe el archivo con escritura temporal. Sin archivo, Lino crea una de bienvenida
  en memoria. La ruta se fija con `RUTA_DIR_NOTIS` y la variable de prueba `LINO_NOTIS` si
  estuviera definida en el código.
- **Estado del sistema** (`estado_leer()`): consulta `lipc-get-prop` para Wi-Fi (`wifid cmState`),
  batería (`powerd battLevel`), carga (`isCharging`) y brillo (`flIntensity` 0–24) con
  tolerancia a valores inesperados. En desarrollo: `LINO_DEMO=1` y
  `LINO_DEMO_ESTADO="wifi batería brillo"` (p. ej. `1 94 12`).
- El temporizador de 20 s refresca barra, reloj, panel y etiquetas vivas de Ajustes/Red.
