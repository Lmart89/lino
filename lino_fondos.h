#ifndef LINO_FONDOS_H
#define LINO_FONDOS_H

#include "lvgl.h"

#define LINO_MAX_FONDOS 64

/* Imagen de fondo preparada por lino_fondos.py (L8; las de inicio ya vienen
   aclaradas para que el texto de la interfaz siga siendo legible). */
typedef struct {
    char tipo[12];             /* "inicio" o "reposo" */
    char archivo[160];         /* nombre original: clave de la selección */
    char nombre[160];          /* nombre visible en el selector */
    char l8[128];              /* archivo .l8 completo, relativo al manifiesto */
    char mini[128];            /* miniatura .l8 */
    int ancho, alto;
    int mini_ancho, mini_alto;
    lv_image_dsc_t imagen;
    uint8_t *datos;
    int imagen_cargada;
    lv_image_dsc_t miniatura;
    uint8_t *datos_mini;
    int mini_cargada;
} LinoFondo;

int lino_fondos_cargar(void);
int lino_fondos_total(void);
LinoFondo *lino_fondo(int i);
LinoFondo *lino_fondo_buscar(const char *tipo, const char *archivo);
const lv_image_dsc_t *lino_fondo_imagen(LinoFondo *f);
const lv_image_dsc_t *lino_fondo_miniatura(LinoFondo *f);
void lino_fondos_liberar(void);

#endif
