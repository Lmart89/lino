#ifndef LINO_APP_H
#define LINO_APP_H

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

/* Reservado para la biblioteca de la Fase 3. Por ahora el SDK solo define
   el contrato de empaquetado y ciclo de vida (Fase 0). */

#ifdef __cplusplus
}
#endif

#endif /* LINO_APP_H */
