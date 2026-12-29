# 03 — Menús, gestos y navegación

## 1. Vista general de la navegación

```text
                     ┌───────────── panel (Wi-Fi, Luz, Reposo, Refrescar, brillo, notis) ──► Ajustes
                     │                 ▲ tocar/deslizar abajo barra superior; cerrar con ↑, Cerrar o engranaje
Inicio (pág. 0) ◄──► Agenda (pág. 1)  (deslizar ←/→ sobre zona libre; >80 u horizontales)
  │   │
  │   ├─ dock: toque = app/acción; mantener pulsado (~400 ms) = menú contextual flotante
  │   ├─ widget BSH → salida 42 a BSH-LVGL
  │   ├─ widget notas (add-on) → abre el add-on
  │   ├─ cajón (deslizar ↑ desde zona inferior, >90 u) → add-ons + lanzadores de Documentos
  │   └─ deslizar ↑ desde el pie también abre el cajón
  └─ Ajustes (desde engranaje del panel, dock o cajón → Reasignar)
       ├─ Ajustes de red (Wi-Fi, IP, SSH)
       ├─ Fondo de pantalla → selector
       ├─ Imagen de reposo → selector
       ├─ Aplicaciones → lista de add-ons → tocar = lanzar
       ├─ Acerca de Lino → Volver a Ajustes
       └─ Actualizar Lino → buscar / instalar / reiniciar
```

Todas las páginas que usan `pagina_crear()` viven en `lv_layer_top()` y tienen botón Atrás
circular (`pagina_cerrar_cb`). Según `pagina_tipo`:

| `pagina_tipo` | Página | Atrás lleva a |
| --- | --- | --- |
| 1 | Ajustes | Cierra la página (vuelve a Inicio) |
| 2 | Acerca de Lino | Cierra la página; también tiene “Volver a Ajustes” |
| 3 | Selector de fondos | Vuelve a Ajustes (vía `lv_async_call`) |
| 4 | Aplicaciones | Vuelve a Ajustes |
| 5 | Actualizar Lino | Vuelve a Ajustes |
| 6 | Ajustes de red | Vuelve a Ajustes |

Para 3, 4, 5 y 6 `pagina_cerrar_cb` llama directamente a `lino_abrir_ajustes()` en lugar de
destruir y volver a Inicio. `pagina_crear()` limpia los punteros de etiquetas (`aj_*`, `red_*`)
y llama a `act_olvidar()` al destruir la página anterior; cada apertura termina con
`kp_limpiar()`.

## 2. Gestos (tabla completa)

| Gesto | Zona | Resultado | Código |
| --- | --- | --- | --- |
| Toque | Barra superior | Abre el panel de control | `gesto_panel_cb` → `lino_mostrar_panel()` |
| Deslizar ↓ (>64–70 u) | Barra superior | Abre el panel | `gesto_panel_cb` |
| Deslizar ↑ | Panel o su cabecera | Cierra el panel | `gesto_panel_cb` |
| Toque en “Cerrar” / engranaje | Panel | Cierra / abre Ajustes | `al_panel_cerrar_btn`, `al_abrir_ajustes_panel` |
| Deslizar ← (>80 u, dominante) | Página Inicio/Agenda | Inicio → Agenda | `gesto_pagina_cb` → `lino_ir_pagina()` |
| Deslizar → (>80 u, dominante) | Página Inicio/Agenda | Agenda → Inicio | `gesto_pagina_cb` |
| Deslizar ↑ (>90 u, dominante) | Páginas de Inicio/Agenda | Abre el cajón | `lino_mostrar_cajon()` |
| Toque | Icono del dock | Ejecuta su acción | `dock_click_cb` |
| Pulsación larga (~400 ms) | Icono del dock | Abre el menú contextual flotante | `dock_largo_cb` |
| Toque fuera de la tarjeta | Capa de fondo del menú | Cierra el menú sin actuar | `dock_menu_fondo_cb` |
| Toque | Atrás del cajón o de una página | Cierra la capa | `cajon_cerrar_cb`, `pagina_cerrar_cb` |
| Arrastrar | Listas (cajón, Aplicaciones, Fondos, Calendario) | Desplazamiento vertical | LVGL scroll |

Los gestos de panel y página se activan al superar el umbral, sin esperar a soltar. El lector
de táctil entrega cada evento al instante gracias a la cola de toques de `main.c`.

## 3. Menú contextual del dock (pulsación larga)

Se abre con `dock_largo_cb` ~400 ms después (controlado con `dock_largo_tick`) y se construye
en `dock_menu_abrir()` / `dock_menu_dibujar()`. Es una **tarjeta flotante** (no hoja inferior):

- Fondo blanco, borde negro, esquinas redondeadas y sombra; ancho 640 u (900 u en
  Reasignar), colocada junto al icono pulsado y por encima del dock, con altura adaptativa.
- Contiene en orden:
  1. **Acción dinámica** de la app si existe (p. ej. “Continuar lectura” en Bible Study Hub,
     “Abrir editor” en Folio, “Nuevo evento de hoy” en Calendario), que llama a
     `accion_dinamica()`.
  2. **Quitar** (`dock_menu_accion_cb`): elimina el acceso con `lino_acceso_quitar()`; los
     demás se recentran.
  3. **Mover**: submenú (modo `dock_menu_modo`) para intercambiarlo con el vecino de
     izquierda/derecha (`lino_acceso_mover()`).
  4. **Reasignar**: submenú con dos columnas (ancho 900 u) que lista los accesos fijos
     (`ACCESOS[]`, incluidos Ajustes y Acerca de Lino) y los add-ons con su icono mini como
     `app:<id>`. `lino_acceso_reasignar()` intercambia si la app ya estaba en otro hueco.
  5. **Cancelar**: cierra sin cambios.
- Si el acceso es un add-on con `actions` declaradas, la tarjeta muestra sus acciones
  (hasta 4, `Etiqueta`) además de lo anterior; al elegir una se llama a
  `lanzar_addon_accion(id, clave)` y escribe **dos líneas** en `/tmp/lino_lanzar`:
  `app:<id>` y la clave.
- Un evento `CLICKED` en la capa de fondo cierra solo si el objetivo es el fondo; pulsar
  botones internos no cierra por burbujeo. Tocar fuera (capa transparente a pantalla
  completa) cierra sin activar lo que haya debajo.
- Persistencia: `config/accesos.tsv`, un id por línea, máximo 5 (`LINO_MAX_ACCESOS`). Sin
  archivo se cargan `biblia, folio, documentos, calendario`; si existe vacío, el dock queda
  vacío. Los add-ons se guardan como `app:<id>`; si el add-on desaparece, la entrada se omite
  al dibujar y reaparece si se reinstala.

## 4. Cajón de aplicaciones (menú de apps)

- Abre: `lino_mostrar_cajon()` (gesto ↑, API pública, pruebas). Cierra:
  `lino_cerrar_cajon()`, botón atrás o API.
- Contenido en `cajon_redibujar()`: primero `lino_app(0..total_addons-1)` (add-ons) y luego
  `lino_lanzador(0..total_lanzadores-1)` (lanzadores de Documentos).
- Rejilla de 5 columnas (`cols = 5`), ancho de columna `(W - 96 u)/5`, paso vertical 300 u.
- Cabecera: “Aplicaciones”, contador a la derecha, botón atrás; pie con ayuda.
- Al tocar una tarjeta se escribe `/tmp/lino_lanzar`, se fija `codigo_salida = 42` y se
  invoca `cb_salir`. El supervisor hace el resto (ver [`06_addons_y_sdk.md`](06_addons_y_sdk.md)).
- Tras volver de una app, `lino.sh` reescanea y relanza Lino, así que el cajón siempre refleja
  la caché actual.

## 5. Ajustes: árbol y navegación

```text
Ajustes (tipo 1)
 ├─ Wi-Fi ................ conmuta y reconstruye Ajustes
 ├─ Ajustes de red (tipo 6)
 │   ├─ Wi-Fi ............ conmuta + toast + refresco
 │   ├─ Dirección IP ..... refresca lectura de wlan0
 │   ├─ Servidor SSH ..... enciende/detiene dropbear o job sshd
 │   └─ Clave pública SSH (informativo, ruta authorized_keys)
 ├─ Brillo ............... +1 nivel (0..24) y reconstruye Ajustes
 ├─ Fondo de pantalla (tipo 3, "inicio")
 │   ├─ Sin imagen de fondo
 │   ├─ Miniaturas (3 columnas, 240×324 u por tarjeta 300×372 u)
 │   └─ Volver a Ajustes (async)
 ├─ Imagen de reposo (tipo 3, "reposo")  — idéntico, sin imagen: "Sin imagen de reposo"
 ├─ Aplicaciones (tipo 4)
 │   ├─ Vacío: instrucciones de instalación
 │   └─ Tarjeta: icono mini, nombre, versión, resumen, "Toca para abrir" → sale 42
 ├─ Acerca de Lino (tipo 2) → "Volver a Ajustes"
 ├─ Actualizar Lino (tipo 5)
 │   ├─ Buscar actualización ↔ Instalar Lino X (+ Buscar de nuevo)
 │   └─ Reiniciar Lino → sale con 43
 ├─ Actualizar pantalla .. kp_limpiar() y reconstruye Ajustes
 └─ Salir a la biblioteca → sale con 0 (devuelve biblioteca de Amazon)
```

Notas de comportamiento:

- `lino_abrir_ajustes()`, `lino_abrir_red()` y `lino_abrir_acerca()` cierran antes el cajón;
  Ajustes y Red cierran además el panel si está abierto.
- El selector de fondos y el botón Volver de Acerca se difieren con `lv_async_call` cuando
  destruyen el contenedor desde un evento de toque.
- El texto de la fila “Fondo/Imagen” se recalcula al abrir Ajustes (nombre ≤26 caracteres,
  “Ninguno” o “No disponible”).

## 6. Menús internos de la app Calendario

- **Navegación de mes:** flechas ‹ / › (`cal_mover_mes`), botón **Hoy** (`cal_hoy_cb`),
  selección de día (`cal_dia_cb`), selección de semana en el widget (`cal_semana_cb`).
- **Agenda del día:** eventos del día seleccionado con botón × para borrar (confirmación en
  diálogo antes de `lino_evento_borrar()`).
- **Nuevo evento:** botón “+ Agregar evento” o acción dinámica del dock; diálogo con campo,
  teclado, hora ±30 min, Guardar/Cancelar; ↵ en el teclado equivale a Guardar.
- **Organizar (desde Agenda):** hoja inferior con Pequeño (2×2), Mediano (4×2), Grande (4×4),
  botón `Quitar del fondo` / `Añadir al fondo` y `Listo`. Desde Inicio abre **Organizar
  Inicio** (`inicio_editar`): una fila por widget con su estado (“En el fondo · variante” /
  “Quitado del fondo”) y `Quitar`/`Restaurar`, más `Listo`.
- **Toque largo en un widget (Inicio o Agenda):** menú flotante `wm` con `Eliminar del fondo`,
  `Mover` (submenú: izquierda, derecha, arriba, abajo en pasos de 48 u y `Listo`) y
  `Cambiar tamaño` (Pequeño/Mediano/Grande con su medida y `Listo`); tocar fuera cierra sin
  activar lo de abajo. Tras un toque largo se suprimen los clics durante 1200 ms. Detalle en
  `02_interfaz.md`.
- Cierre de la app: botón atrás llama a `cal_app_cerrar_cb`, que destruye la página del
  calendario y vuelve a Inicio.

## 7. API pública de navegación (`lino.h`)

```c
void lino_crear(void (*al_salir)(lv_event_t *));
void lino_salir(void);
void lino_dormir(int si);
int  lino_codigo_salida(void);

void lino_mostrar_panel(void);   int lino_panel_abierto(void);  void lino_cerrar_panel(void);
void lino_abrir_ajustes(void);
void lino_abrir_acerca(void);
void lino_abrir_actualizar(void);
void lino_abrir_fondos(const char *tipo);   /* "inicio" o "reposo" */
void lino_abrir_apps(void);
void lino_abrir_red(void);
void lino_calendario_nuevo_evento(void);

void lino_ir_pagina(int n);      int lino_pagina_actual(void);
void lino_mostrar_cajon(void);   void lino_cerrar_cajon(void);  int lino_cajon_abierto(void);
```

Estas funciones también las usa el arnés de escritorio para probar pantallas sin tocar
físicamente. Al añadir una pantalla nueva, expón una función análoga y sigue el patrón de
`pagina_crear()`/`pagina_tipo` para que Atrás haga lo correcto.

## 8. Estados transitorios y avisos

- **Aviso breve:** `avisar(const char *txt)` muestra una etiqueta flotante que se quita con
  temporizador (`aviso_quitar`). Se usa para “no instalado”, “próxima fase”, Wi-Fi
  activado/desactivado, etc.
- **Demo:** `LINO_DEMO=1` evita conexiones reales (no ejecuta el actualizador ni gestiona SSH)
  y permite fijar `LINO_DEMO_ESTADO`.
- **Estados del panel:** el azulejo Wi-Fi/Luz cambia de estilo con `tile_estilo()` según
  `est_wifi`/`est_brillo > 0`; el resto de etiquetas se refresca con `panel_actualizar()`.
- **Regla de cierre:** toda capa/página al cerrarse llama a `kp_limpiar()` y anula sus
  punteros. Las transiciones no se animan.
