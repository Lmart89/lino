#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "lino_ui.h"

typedef struct { void *d; size_t n; } TtfMem;
static TtfMem ttf_bold;
static int w_app, h_app;

const lv_font_t *lino_f_titulo, *lino_f_cuerpo, *lino_f_app, *lino_f_texto;
const lv_font_t *lino_f_micro, *lino_f_boton, *lino_f_display, *lino_f_grande;

int lino_ui_u(int v) { return (int)((int64_t)v * w_app / 1072); }

static void cargar_ttf(TtfMem *t, const char *nombre) {
    const char *dir = getenv("LINO_FONTS_DIR");
    if (!dir || !*dir) dir = "/mnt/us/lino";
    char ruta[1024];
    snprintf(ruta, sizeof ruta, "%s/%s", dir, nombre);
    FILE *f = fopen(ruta, "rb");
    if (!f) {
        fprintf(stderr, "lino-sdk: no se pudo abrir la fuente %s\n", ruta);
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return; }
    void *d = malloc((size_t)n);
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(d);
        return;
    }
    fclose(f);
    t->d = d;
    t->n = (size_t)n;
}

static const lv_font_t *letra(TtfMem *t, int px) {
    if (!t->d) return LV_FONT_DEFAULT;
    lv_font_t *f = lv_tiny_ttf_create_data(t->d, t->n, px);
    return f ? f : LV_FONT_DEFAULT;
}

void lino_ui_iniciar(int ancho, int alto) {
    w_app = ancho;
    h_app = alto;
    cargar_ttf(&ttf_bold, "Inter-Bold.ttf");
    /* Toda la interfaz usa Inter Bold, dos puntos por encima del tamaño previo. */
    lino_f_micro = letra(&ttf_bold, lino_ui_u(22));
    lino_f_texto = letra(&ttf_bold, lino_ui_u(24));
    lino_f_app = letra(&ttf_bold, lino_ui_u(26));
    lino_f_cuerpo = letra(&ttf_bold, lino_ui_u(29));
    lino_f_boton = letra(&ttf_bold, lino_ui_u(40));
    lino_f_titulo = letra(&ttf_bold, lino_ui_u(46));
    lino_f_grande = letra(&ttf_bold, lino_ui_u(70));
    lino_f_display = letra(&ttf_bold, lino_ui_u(94));
}

lv_obj_t *lino_ui_caja(lv_obj_t *padre) {
    lv_obj_t *o = lv_obj_create(padre);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t *lino_ui_caja_clic(lv_obj_t *padre) {
    lv_obj_t *o = lino_ui_caja(padre);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t *lino_ui_texto(lv_obj_t *padre, const lv_font_t *fuente, const char *txt,
                        lv_color_t color) {
    lv_obj_t *l = lv_label_create(padre);
    lv_obj_set_style_text_font(l, fuente, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, txt);
    return l;
}

lv_obj_t *lino_ui_texto_en(lv_obj_t *padre, const lv_font_t *fuente, const char *txt,
                           int x, int y, lv_color_t color) {
    lv_obj_t *l = lino_ui_texto(padre, fuente, txt, color);
    lv_obj_set_pos(l, x, y);
    return l;
}

lv_obj_t *lino_ui_boton_f(lv_obj_t *padre, const char *txt, int x, int y, int w, int h,
                          lv_event_cb_t cb, void *dato, int estilo, const lv_font_t *fuente) {
    lv_obj_t *c = lino_ui_caja_clic(padre);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, lino_ui_u(28), 0);
    if (estilo == LINO_BOTON_OSCURO) {
        lv_obj_set_style_bg_color(c, LINO_TINTA, 0);
        lv_obj_set_style_bg_color(c, LINO_TINTA_2, LV_STATE_PRESSED);
    } else if (estilo == LINO_BOTON_BORDE) {
        lv_obj_set_style_bg_color(c, LINO_BLANCO, 0);
        lv_obj_set_style_bg_color(c, LINO_PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(c, lino_ui_u(2), 0);
        lv_obj_set_style_border_color(c, LINO_LINEA, 0);
    } else {
        lv_obj_set_style_bg_color(c, LINO_NUBE, 0);
        lv_obj_set_style_bg_color(c, LINO_PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(c, lino_ui_u(2), 0);
        lv_obj_set_style_border_color(c, LINO_LINEA, 0);
    }
    if (cb) lv_obj_add_event_cb(c, cb, LV_EVENT_CLICKED, dato);
    lv_obj_t *l = lino_ui_texto(c, fuente, txt,
                                estilo == LINO_BOTON_OSCURO ? LINO_BLANCO : LINO_TINTA);
    lv_obj_center(l);
    return c;
}

lv_obj_t *lino_ui_boton(lv_obj_t *padre, const char *txt, int x, int y, int w, int h,
                        lv_event_cb_t cb, void *dato, int estilo) {
    return lino_ui_boton_f(padre, txt, x, y, w, h, cb, dato, estilo, lino_f_boton);
}
