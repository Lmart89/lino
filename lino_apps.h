#ifndef LINO_APPS_H
#define LINO_APPS_H

#include "lvgl.h"

#define LINO_MAX_MINI_APPS 32
#define LINO_MAX_ACCIONES 4

typedef struct {
    char etiqueta[40];
    char clave[24];
} LinoAppAccion;

/* Contrato de solo lectura data/apps/<id>/widget.tsv (tipo «notas»). */
typedef struct {
    char tipo[24];
    char titulo[80];
    char linea[3][128];
    int n_lineas;
    char pie[96];
} LinoWidget;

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
    LinoAppAccion acciones[LINO_MAX_ACCIONES];
    int n_acciones;
    char widget[24];
} LinoMiniApp;

int lino_apps_cargar(void);
int lino_apps_total(void);
LinoMiniApp *lino_app(int i);
const LinoMiniApp *lino_app_por_id(const char *id);
int lino_widget_cargar(const LinoMiniApp *app, LinoWidget *salida);
void lino_apps_liberar(void);

#endif
