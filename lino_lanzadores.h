#ifndef LINO_LANZADORES_H
#define LINO_LANZADORES_H

#include "lvgl.h"

#define LINO_MAX_LANZADORES 64

/* Una app descubierta en /mnt/us/documents por lino_lanzadores.py. */
typedef struct {
    char ruta[512];              /* lanzador .sh absoluto */
    char nombre[160];            /* # Name: del lanzador */
    char archivo_icono[96];      /* archivo .a8 relativo al manifiesto */
    int ancho, alto;
    lv_image_dsc_t imagen;       /* máscara A8 cargada en memoria */
    uint8_t *datos;
} LinoLanzador;

int lino_lanzadores_cargar(void);
int lino_lanzadores_total(void);
LinoLanzador *lino_lanzador(int i);
void lino_lanzadores_liberar(void);

#endif
