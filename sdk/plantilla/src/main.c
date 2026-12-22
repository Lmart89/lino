/* Plantilla mínima Fase 0: solo comprueba el contrato de proceso.
   La interfaz gráfica vendrá de la biblioteca del SDK en la Fase 3. */
#include <stdio.h>
#include <stdlib.h>

#include "lino_app.h"

int main(void) {
    const char *id = getenv(LINO_ENV_ID);
    const char *datos = getenv(LINO_ENV_DATA);
    printf("Hola desde %s (api %d)\n", id ? id : "plantilla", LINO_APP_API);
    if (datos) printf("datos: %s\n", datos);
    return LINO_APP_OK;
}
