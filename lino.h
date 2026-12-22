/* Lino: interfaz de inicio propia para Kindle (C + LVGL, sin KOReader ni BSH). */
#pragma once
#include "lvgl.h"

#define LINO_VERSION "0.1"

void lino_crear(void (*al_salir)(lv_event_t *));
void lino_salir(void);
void lino_dormir(int si);
int lino_codigo_salida(void);

/* Páginas del panel y de ajustes (también las usa el arnés de escritorio). */
void lino_mostrar_panel(void);
void lino_cerrar_panel(void);
int lino_panel_abierto(void);
void lino_abrir_ajustes(void);
void lino_abrir_acerca(void);
