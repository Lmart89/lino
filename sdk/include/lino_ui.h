#ifndef LINO_UI_H
#define LINO_UI_H

#include "lvgl.h"

/* Paleta monocroma y medidas del tema de Lino para add-ons: fondos casi
   blancos y bordes con líneas oscuras para que todo quede bien delimitado. */
#define LINO_TINTA   lv_color_hex(0x111111)
#define LINO_TINTA_2 lv_color_hex(0x2B2B2B)
#define LINO_BLANCO  lv_color_white()
#define LINO_GRIS    lv_color_hex(0x3C3C3C)
#define LINO_GRIS_2  lv_color_hex(0x555555)
#define LINO_LINEA   lv_color_hex(0x4D4D4D)
#define LINO_NUBE    lv_color_hex(0xFAFAFA)
#define LINO_PULSO   lv_color_hex(0xEAEAEA)

/* Escala las medidas del diseño 1072×1448 como en Lino. */
int lino_ui_u(int v);

/* Fuentes Inter cargadas por el runtime del SDK. */
extern const lv_font_t *lino_f_titulo;
extern const lv_font_t *lino_f_cuerpo;
extern const lv_font_t *lino_f_app;
extern const lv_font_t *lino_f_texto;
extern const lv_font_t *lino_f_micro;
extern const lv_font_t *lino_f_boton;
extern const lv_font_t *lino_f_display;
extern const lv_font_t *lino_f_grande;

/* Carga las fuentes desde LINO_FONTS_DIR (por defecto /mnt/us/lino).
   Lo llama lino_app_iniciar(); una app normalmente no necesita llamarlo. */
void lino_ui_iniciar(int ancho, int alto);

/* Ayudas de construcción del tema Lino (todo se coloca en píxeles reales). */
lv_obj_t *lino_ui_caja(lv_obj_t *padre);
lv_obj_t *lino_ui_caja_clic(lv_obj_t *padre);
lv_obj_t *lino_ui_texto(lv_obj_t *padre, const lv_font_t *fuente, const char *txt,
                        lv_color_t color);
lv_obj_t *lino_ui_texto_en(lv_obj_t *padre, const lv_font_t *fuente, const char *txt,
                           int x, int y, lv_color_t color);

enum {
    LINO_BOTON_CLARO = 0,   /* fondo casi blanco con borde oscuro, tinta oscura */
    LINO_BOTON_OSCURO = 1,  /* azulejo negro, texto blanco */
    LINO_BOTON_BORDE = 2    /* blanco con borde oscuro */
};

/* Botón redondeado con etiqueta centrada. cb recibe dato como user_data. */
lv_obj_t *lino_ui_boton(lv_obj_t *padre, const char *txt, int x, int y, int w, int h,
                        lv_event_cb_t cb, void *dato, int estilo);
/* Igual, con una fuente concreta (útil para barras compactas). */
lv_obj_t *lino_ui_boton_f(lv_obj_t *padre, const char *txt, int x, int y, int w, int h,
                          lv_event_cb_t cb, void *dato, int estilo, const lv_font_t *fuente);

#endif /* LINO_UI_H */
