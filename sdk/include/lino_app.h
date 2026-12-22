#ifndef LINO_APP_H
#define LINO_APP_H

#include "lvgl.h"

/*
 * Lino App SDK — contrato público del proceso add-on (api = 1).
 *
 * Este encabezado fija la versión y los nombres que el supervisor de Lino
 * pasa al ejecutable. La biblioteca de interfaz (dibujo, tinta, tema,
 * controles y teclado) se añade en la Fase 3; el add-on es siempre un
 * ejecutable independiente y nunca enlaza lino.c.
 */

#define LINO_APP_API 1

/* Variables de entorno que el supervisor prepara antes de executar la app. */
#define LINO_ENV_ID      "LINO_APP_ID"
#define LINO_ENV_API     "LINO_APP_API"
#define LINO_ENV_VERSION "LINO_APP_VERSION"
#define LINO_ENV_DIR     "LINO_APP_DIR"
#define LINO_ENV_DATA    "LINO_APP_DATA"
#define LINO_ENV_CONFIG  "LINO_APP_CONFIG"

/* Códigos de salida. Cualquier código vuelve al supervisor; 0 es salida normal. */
#define LINO_APP_OK     0
#define LINO_APP_ERROR  1

#ifdef __cplusplus
extern "C" {
#endif

/* --- Runtime de interfaz (Fase 3) ------------------------------------ */

/* Inicia pantalla, táctil, fuentes y la cabecera común con botón Atrás.
   Devuelve 1 si pudo iniciar; llamar una sola vez. */
int lino_app_iniciar(const char *titulo);
/* Dibuja el primer cuadro y atiende los toques hasta que se pulsa Atrás,
   se recibe SIGINT/SIGTERM o se llama a lino_app_salir(). Devuelve 0. */
int lino_app_ejecutar(void);
/* Pide terminar el bucle de forma ordenada. */
void lino_app_salir(void);
/* Hook opcional del botón Atrás de la cabecera. El callback devuelve 1 para
   salir o 0 para quedarse (por ejemplo mientras muestra una confirmación). */
void lino_app_al_atras(int (*cb)(void));
/* Raíz del contenido de la app (debajo de la cabecera). */
lv_obj_t *lino_app_raiz(void);
int lino_app_ancho(void);
int lino_app_alto(void);

#ifdef __cplusplus
}
#endif

#endif /* LINO_APP_H */
