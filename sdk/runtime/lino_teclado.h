#ifndef LINO_TECLADO_H
#define LINO_TECLADO_H

#include "lvgl.h"

/* Teclado general de Lino, basado en el teclado de BSH-LVGL.
   letra: fuente de las teclas de letras; especial: la de 123, ABC…
   Manda LV_EVENT_READY al pulsar ↵ en un campo de una sola línea. */
lv_obj_t *kt_crear(lv_obj_t *padre, const lv_font_t *letra, const lv_font_t *especial);
void kt_set_campo(lv_obj_t *teclado, lv_obj_t *ta);
lv_obj_t *kt_get_campo(lv_obj_t *teclado);
/* Cierra el globo de variantes si está abierto. */
void kt_cerrar_globo(void);
/* Limpia los punteros globales al destruir la pantalla que contiene el teclado. */
void kt_liberar(void);

#endif
