#ifndef LINO_APPS_H
#define LINO_APPS_H

#include "lvgl.h"

#define LINO_MAX_MINI_APPS 32

/* Un add-on descubierto en /mnt/us/lino/apps por lino_apps.py. */
typedef struct {
    char id[40];
    char nombre[96];
    char version[32];
    char resumen[160];
    char archivo_icono[96];       /* .a8 de 160×240, relativo al manifiesto */
    char archivo_mini[96];        /* .a8 de 56×56 */
    int ancho, alto, mini_ancho, mini_alto;
    lv_image_dsc_t imagen;        /* máscara A8 para el cajón */
    lv_image_dsc_t imagen_mini;   /* máscara A8 para listas / futuro dock */
    uint8_t *datos;
    uint8_t *datos_mini;
} LinoMiniApp;

int lino_apps_cargar(void);
int lino_apps_total(void);
LinoMiniApp *lino_app(int i);
void lino_apps_liberar(void);

#endif
