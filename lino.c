/* Lino: interfaz de inicio propia para Kindle, escrita con LVGL 9.6.
   No usa KOReader, ni BSH-LVGL ni el framework de Amazon: toma la pantalla,
   el táctil y la tinta con el driver de kindle_pantalla.c y dibuja su propia
   capa de inicio tipo tableta (reloj grande, accesos, panel deslizable de
   notificaciones y ajustes rápidos, ajustes y pantalla de reposo). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

#include "lvgl.h"
#include "lino.h"
#include "lino_iconos.h"
#include "kindle_pantalla.h"

#define TINTA       lv_color_hex(0x111111)
#define BLANCO      lv_color_white()
#define TINTA_2     lv_color_hex(0x333333)
#define GRIS        lv_color_hex(0x5E5E5E)
#define GRIS_2      lv_color_hex(0x8A8A8A)
#define LINEA       lv_color_hex(0xDADADA)
#define NUBE        lv_color_hex(0xF1F1F1)
#define NUBE_2      lv_color_hex(0xF7F7F7)
#define PULSO       lv_color_hex(0xE6E6E6)
#define RUTA_LANZAR "/tmp/lino_lanzar"
#define RUTA_DIR_NOTIS "/mnt/us/lino/data"

static int W, H;
#define U(v) ((int)((int64_t)(v) * W / 1072))

static void (*cb_salir)(lv_event_t *);
static int codigo_salida;
static int es_demo;

/* ------------------------------------------------------------------ */
/* Letras                                                              */
/* ------------------------------------------------------------------ */

typedef struct { void *d; size_t n; } TtfMem;
static TtfMem ttf_regular, ttf_semibold, ttf_bold;

static const lv_font_t *f_micro, *f_texto, *f_app, *f_peq, *f_titulo2;
static const lv_font_t *f_tile, *f_cuerpo, *f_fila, *f_fecha, *f_tarj_tit;
static const lv_font_t *f_pag_tit, *f_panel_hora, *f_grande, *f_reloj;

static void cargar_ttf(TtfMem *t, const char *ruta) {
    FILE *f = fopen(ruta, "rb");
    if (!f) { perror(ruta); return; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *d = malloc((size_t)n);
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) {
        fclose(f); free(d); return;
    }
    fclose(f);
    t->d = d; t->n = (size_t)n;
}

static const lv_font_t *letra(TtfMem *t, int px) {
    if (!t->d) return LV_FONT_DEFAULT;
    lv_font_t *f = lv_tiny_ttf_create_data(t->d, t->n, px);
    return f ? f : LV_FONT_DEFAULT;
}

static void cargar_fuentes(void) {
    cargar_ttf(&ttf_regular, "Inter-Regular.ttf");
    cargar_ttf(&ttf_semibold, "Inter-SemiBold.ttf");
    cargar_ttf(&ttf_bold, "Inter-Bold.ttf");
    f_micro = letra(&ttf_semibold, U(20));
    f_texto = letra(&ttf_regular, U(22));
    f_app = letra(&ttf_semibold, U(24));
    f_peq = letra(&ttf_semibold, U(26));
    f_titulo2 = letra(&ttf_semibold, U(28));
    f_tile = f_titulo2;
    f_cuerpo = letra(&ttf_regular, U(27));
    f_fila = letra(&ttf_semibold, U(30));
    f_fecha = letra(&ttf_regular, U(31));
    f_tarj_tit = letra(&ttf_semibold, U(34));
    f_pag_tit = letra(&ttf_semibold, U(44));
    f_panel_hora = letra(&ttf_semibold, U(46));
    f_grande = letra(&ttf_bold, U(68));
    f_reloj = letra(&ttf_bold, U(130));
}

/* ------------------------------------------------------------------ */
/* Ayudas de dibujo                                                    */
/* ------------------------------------------------------------------ */

static lv_obj_t *caja(lv_obj_t *padre) {
    lv_obj_t *o = lv_obj_create(padre);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static lv_obj_t *caja_clic(lv_obj_t *padre) {
    lv_obj_t *o = caja(padre);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static lv_obj_t *texto(lv_obj_t *padre, const lv_font_t *f, const char *t) {
    lv_obj_t *l = lv_label_create(padre);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, TINTA, 0);
    lv_label_set_text(l, t);
    return l;
}

static lv_obj_t *texto_en(lv_obj_t *padre, const lv_font_t *f, const char *t,
                          int x, int y, lv_color_t c) {
    lv_obj_t *l = texto(padre, f, t);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static lv_obj_t *imagen(lv_obj_t *padre, const lv_image_dsc_t *d, lv_color_t c) {
    lv_obj_t *i = lv_image_create(padre);
    lv_image_set_src(i, d);
    lv_obj_set_style_image_recolor(i, c, 0);
    lv_obj_set_style_image_recolor_opa(i, LV_OPA_COVER, 0);
    return i;
}

static void pulsable(lv_obj_t *o, lv_event_cb_t cb, void *dato) {
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, dato);
}

static void fecha_es(char *b, size_t n) {
    static const char *DIAS[] = {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"};
    static const char *MESES[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                                  "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
    time_t s = time(NULL);
    struct tm tm;
    localtime_r(&s, &tm);
    snprintf(b, n, "%s, %d de %s", DIAS[tm.tm_wday], tm.tm_mday, MESES[tm.tm_mon]);
}

static void hora_hm(char *b, size_t n) {
    time_t s = time(NULL);
    struct tm tm;
    localtime_r(&s, &tm);
    snprintf(b, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

static const char *saludo_hora(int h) {
    return h < 12 ? "Buenos días" : h < 19 ? "Buenas tardes" : "Buenas noches";
}

/* ------------------------------------------------------------------ */
/* Aviso breve (toast)                                                 */
/* ------------------------------------------------------------------ */

static lv_obj_t *aviso_obj;
static lv_timer_t *aviso_timer;

static void aviso_quitar(lv_timer_t *t) {
    (void)t;
    if (aviso_obj) { lv_obj_delete(aviso_obj); aviso_obj = NULL; }
    aviso_timer = NULL;
}

static void avisar(const char *txt) {
    if (aviso_timer) { lv_timer_delete(aviso_timer); aviso_timer = NULL; }
    if (aviso_obj) { lv_obj_delete(aviso_obj); aviso_obj = NULL; }
    aviso_obj = caja(lv_layer_top());
    lv_obj_set_size(aviso_obj, U(520), U(66));
    lv_obj_align(aviso_obj, LV_ALIGN_BOTTOM_MID, 0, -U(94));
    lv_obj_set_style_bg_opa(aviso_obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(aviso_obj, TINTA, 0);
    lv_obj_set_style_radius(aviso_obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_t *l = texto(aviso_obj, f_app, txt);
    lv_obj_set_style_text_color(l, BLANCO, 0);
    lv_obj_center(l);
    aviso_timer = lv_timer_create(aviso_quitar, 1900, NULL);
    lv_timer_set_repeat_count(aviso_timer, 1);
}

/* ------------------------------------------------------------------ */
/* Estado del sistema (batería, Wi-Fi, luz)                            */
/* ------------------------------------------------------------------ */

static int est_wifi = -1, est_bat = -1, est_cargando = 0, est_brillo = 2;

static const int BRILLO_VAL[] = {0, 6, 12, 18, 24};
static const char *BRILLO_LBL[] = {"Apagada", "Baja", "Media", "Alta", "Máxima"};

static int brillo_a_nivel(int v) {
    if (v <= 0) return 0;
    if (v <= 8) return 1;
    if (v <= 14) return 2;
    if (v <= 20) return 3;
    return 4;
}

static void estado_leer(void) {
    if (es_demo) return;
    FILE *p = popen("lipc-get-prop com.lab126.wifid cmState; "
                    "lipc-get-prop com.lab126.powerd battLevel; "
                    "lipc-get-prop com.lab126.powerd isCharging; "
                    "lipc-get-prop com.lab126.powerd flIntensity 2>/dev/null", "r");
    if (!p) return;
    char w[32] = "";
    int bat = -1, carg = 0, fl = -1;
    if (fscanf(p, "%31s %d %d %d", w, &bat, &carg, &fl) >= 2) {
        if (w[0]) est_wifi = strcmp(w, "CONNECTED") == 0;
        if (bat >= 0) est_bat = bat;
        est_cargando = carg;
        if (fl >= 0) est_brillo = brillo_a_nivel(fl);
    }
    pclose(p);
}

static void aplicar_brillo(int nivel) {
    if (nivel < 0) nivel = 0;
    if (nivel > 4) nivel = 4;
    est_brillo = nivel;
    if (!es_demo) {
        char cmd[128];
        snprintf(cmd, sizeof cmd, "lipc-set-prop com.lab126.powerd flIntensity %d >/dev/null 2>&1",
                 BRILLO_VAL[nivel]);
        system(cmd);
    }
}

/* ------------------------------------------------------------------ */
/* Notificaciones                                                      */
/* ------------------------------------------------------------------ */

#define MAX_NOTIS 12
#define MAX_TITULO 96
#define MAX_TEXTO 240

typedef struct { char hora[24], titulo[MAX_TITULO], texto[MAX_TEXTO]; } Noti;
static Noti notis[MAX_NOTIS];
static int n_notis;
static int notis_archivo = -1;

static const char *ruta_notis(void) {
    const char *e = getenv("LINO_NOTIS");
    return e ? e : RUTA_DIR_NOTIS "/notificaciones.tsv";
}

static void noti_limpia(char *s) {
    for (char *p = s; *p; p++) if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
}

static void notis_leer(void) {
    n_notis = 0;
    notis_archivo = 0;
    FILE *f = fopen(ruta_notis(), "r");
    if (!f) {
        /* Primera vez: una notificación de bienvenida en memoria. Solo se
           guarda el archivo al quitarla o al crear otras notificaciones. */
        snprintf(notis[0].hora, sizeof notis[0].hora, "Ahora");
        snprintf(notis[0].titulo, sizeof notis[0].titulo, "Bienvenido a Lino");
        snprintf(notis[0].texto, sizeof notis[0].texto,
                 "Desliza desde la barra superior para abrir este panel cuando quieras.");
        n_notis = 1;
        return;
    }
    notis_archivo = 1;
    char linea[420];
    while (fgets(linea, sizeof linea, f) && n_notis < MAX_NOTIS) {
        linea[strcspn(linea, "\r\n")] = 0;
        char *a = linea;
        char *b = strchr(a, '\t');
        if (!b) continue;
        *b++ = 0;
        char *c = strchr(b, '\t');
        if (c) *c++ = 0;
        Noti *n = &notis[n_notis];
        snprintf(n->hora, sizeof n->hora, "%.23s", a[0] ? a : "Ahora");
        snprintf(n->titulo, sizeof n->titulo, "%.95s", b);
        snprintf(n->texto, sizeof n->texto, "%.239s", c ? c : "");
        noti_limpia(n->hora); noti_limpia(n->titulo); noti_limpia(n->texto);
        n_notis++;
    }
    fclose(f);
}

static void notis_guardar(void) {
    const char *ruta = ruta_notis();
    if (!getenv("LINO_NOTIS")) {
#ifndef _WIN32
        mkdir(RUTA_DIR_NOTIS, 0755);
#endif
    }
    FILE *f = fopen(ruta, "w");
    if (!f) return;
    for (int i = 0; i < n_notis; i++)
        fprintf(f, "%s\t%s\t%s\n", notis[i].hora, notis[i].titulo, notis[i].texto);
    fclose(f);
    notis_archivo = 1;
}

static void notis_quitar(int i) {
    if (i < 0 || i >= n_notis) return;
    for (int j = i; j + 1 < n_notis; j++) notis[j] = notis[j + 1];
    n_notis--;
    notis_guardar();
}

static void notis_limpiar_todo(void) {
    n_notis = 0;
    notis_guardar();
}

/* ------------------------------------------------------------------ */
/* Panel de control y notificaciones                                   */
/* ------------------------------------------------------------------ */

static lv_obj_t *panel;
static lv_obj_t *panel_hora, *panel_fecha;
static lv_obj_t *p_wifi, *p_wifi_ico, *p_wifi_t, *p_wifi_s;
static lv_obj_t *p_luz, *p_luz_ico, *p_luz_t, *p_luz_s;
static lv_obj_t *p_brillo_lbl, *p_slider;
static lv_obj_t *p_lista;
static lv_obj_t *barra_wifi, *barra_bat, *barra_bat_ico;
static lv_obj_t *barra_hora, *barra_badge, *barra_badge_txt;
static lv_obj_t *aj_wifi_val, *aj_brillo_val;
static lv_obj_t *pagina;
static int pagina_tipo;

static int bsh_instalado(void) {
    if (es_demo) return 1;
    struct stat st;
    return stat("/mnt/us/lvglprueba/bshlvgl", &st) == 0;
}

static void panel_actualizar(void);
static void estado_pintar(void);
static void panel_lista_notis(void);
static void lino_abrir_panel_interno(void);

typedef struct { int x0, y0, hecho; int abrir; } Gesto;

static void gesto_panel_cb(lv_event_t *e) {
    Gesto *g = lv_event_get_user_data(e);
    lv_event_code_t c = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_point_t pt;
    lv_indev_get_point(in, &pt);
    if (c == LV_EVENT_PRESSED) {
        g->x0 = pt.x; g->y0 = pt.y; g->hecho = 0;
    } else if (c == LV_EVENT_PRESSING) {
        if (!g->hecho) {
            if (g->abrir && pt.y - g->y0 > U(64)) {
                g->hecho = 1;
                lino_mostrar_panel();
            } else if (!g->abrir && g->y0 - pt.y > U(70)) {
                g->hecho = 1;
                lino_cerrar_panel();
            }
        }
    } else if (c == LV_EVENT_RELEASED) {
        if (g->abrir && !g->hecho &&
            abs(pt.x - g->x0) < U(34) && abs(pt.y - g->y0) < U(34)) {
            g->hecho = 1;
            lino_mostrar_panel();
        }
        g->hecho = 0;
    }
}

static Gesto gesto_barra = {0, 0, 0, 1};
static Gesto gesto_panel_raiz = {0, 0, 0, 0};
static Gesto gesto_panel_cab = {0, 0, 0, 0};

static void tile_estilo(lv_obj_t *box, lv_obj_t *ico, lv_obj_t *tit, lv_obj_t *sub, int activo) {
    lv_obj_set_style_bg_color(box, activo ? TINTA : NUBE, 0);
    lv_obj_set_style_bg_color(box, activo ? TINTA : PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_image_recolor(ico, activo ? BLANCO : TINTA, 0);
    lv_obj_set_style_text_color(tit, activo ? BLANCO : TINTA, 0);
    lv_obj_set_style_text_color(sub, activo ? lv_color_hex(0xC8C8C8) : GRIS, 0);
}

static void panel_actualizar(void) {
    if (!panel) return;
    char b[32];
    if (p_wifi) {
        int on = est_wifi == 1;
        tile_estilo(p_wifi, p_wifi_ico, p_wifi_t, p_wifi_s, on);
        const char *s = est_wifi == 1 ? "Conectado" : est_wifi == 0 ? "Desconectado" : "Sin conexión";
        lv_label_set_text(p_wifi_s, s);
    }
    if (p_luz) {
        tile_estilo(p_luz, p_luz_ico, p_luz_t, p_luz_s, est_brillo > 0);
        lv_label_set_text(p_luz_s, BRILLO_LBL[est_brillo]);
    }
    if (p_slider) {
        if (lv_slider_get_value(p_slider) != est_brillo)
            lv_slider_set_value(p_slider, est_brillo, LV_ANIM_OFF);
        snprintf(b, sizeof b, "%s  ·  %d/4", BRILLO_LBL[est_brillo], est_brillo);
        lv_label_set_text(p_brillo_lbl, b);
    }
    estado_pintar();
}

static void al_wifi(lv_event_t *e) {
    (void)e;
    if (es_demo) {
        est_wifi = est_wifi == 1 ? 0 : 1;
    } else {
        int nuevo = est_wifi != 1;
        char cmd[128];
        snprintf(cmd, sizeof cmd,
                 "lipc-set-prop com.lab126.wifid enable %d >/dev/null 2>&1", nuevo);
        system(cmd);
        est_wifi = nuevo;
    }
    estado_pintar();
    panel_actualizar();
}

static void al_brillo_tile(lv_event_t *e) {
    (void)e;
    aplicar_brillo((est_brillo + 1) % 5);
    panel_actualizar();
}

static void al_refrescar(lv_event_t *e) {
    (void)e;
    kp_limpiar();
    avisar("Pantalla actualizada");
}

static void al_reposo(lv_event_t *e) {
    (void)e;
    if (es_demo) { avisar("Reposo (vista previa)"); return; }
    system("lipc-set-prop -i com.lab126.powerd powerButton 1 >/dev/null 2>&1");
}

static void al_panel_cerrar_btn(lv_event_t *e) {
    (void)e;
    lino_cerrar_panel();
}

static void al_abrir_ajustes_panel(lv_event_t *e) {
    (void)e;
    lino_cerrar_panel();
    lino_abrir_ajustes();
}

static void al_borrar_todo(lv_event_t *e) {
    (void)e;
    notis_limpiar_todo();
    panel_lista_notis();
    estado_pintar();
}

static void slider_brillo_cb(lv_event_t *e) {
    (void)e;
    if (!p_slider) return;
    int v = (int)lv_slider_get_value(p_slider);
    est_brillo = v;
    if (p_luz) {
        tile_estilo(p_luz, p_luz_ico, p_luz_t, p_luz_s, v > 0);
        lv_label_set_text(p_luz_s, BRILLO_LBL[v]);
    }
    char b[32];
    snprintf(b, sizeof b, "%s  ·  %d/4", BRILLO_LBL[v], v);
    if (p_brillo_lbl) lv_label_set_text(p_brillo_lbl, b);
}

static void slider_brillo_soltado(lv_event_t *e) {
    (void)e;
    aplicar_brillo(est_brillo);
}

static void al_brillo_paso(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    int v = est_brillo + delta;
    if (v < 0) v = 0;
    if (v > 4) v = 4;
    if (v == est_brillo) return;
    aplicar_brillo(v);
    panel_actualizar();
}

static lv_obj_t *panel_tile(lv_obj_t *padre, int x, int y, const lv_image_dsc_t *ic,
                            const char *tit, const char *sub, lv_event_cb_t cb,
                            lv_obj_t **box, lv_obj_t **ico, lv_obj_t **lt, lv_obj_t **ls) {
    lv_obj_t *b = caja_clic(padre);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, U(478), U(148));
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, NUBE, 0);
    lv_obj_set_style_bg_color(b, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(b, U(30), 0);
    pulsable(b, cb, NULL);
    lv_obj_t *i = imagen(b, ic, TINTA);
    lv_obj_align(i, LV_ALIGN_LEFT_MID, U(28), 0);
    lv_obj_t *t = texto_en(b, f_peq, tit, U(108), U(28), TINTA);
    lv_obj_t *s = texto_en(b, f_texto, sub, U(108), U(74), GRIS);
    *box = b; *ico = i; *lt = t; *ls = s;
    return b;
}

static void noti_quitar_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    notis_quitar(i);
    panel_lista_notis();
    if (panel) { /* recrear la lista no cambia el resto */ }
}

static void panel_lista_notis(void) {
    if (!panel || !p_lista) return;
    lv_obj_clean(p_lista);
    if (n_notis == 0) {
        lv_obj_t *v = caja(p_lista);
        lv_obj_set_size(v, U(976), U(150));
        lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(v, NUBE_2, 0);
        lv_obj_set_style_radius(v, U(26), 0);
        lv_obj_t *ic = imagen(v, &li_bell, GRIS_2);
        lv_image_set_scale(ic, 160);
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, U(30), 0);
        texto_en(v, f_tile, "Sin notificaciones", U(112), U(34), TINTA);
        texto_en(v, f_texto, "Aquí aparecerán los avisos de Lino y de sus apps.", U(112), U(80), GRIS);
        return;
    }
    int max = n_notis < 3 ? n_notis : 3;
    for (int i = 0; i < max; i++) {
        Noti *n = &notis[i];
        lv_obj_t *c = caja(p_lista);
        lv_obj_set_size(c, U(976), U(154));
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, BLANCO, 0);
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
        lv_obj_set_style_radius(c, U(26), 0);
        lv_obj_t *cb = caja_clic(c);
        lv_obj_set_size(cb, U(64), U(64));
        lv_obj_set_style_radius(cb, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(cb, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cb, NUBE, 0);
        lv_obj_align(cb, LV_ALIGN_RIGHT_MID, -U(22), 0);
        pulsable(cb, noti_quitar_cb, (void *)(intptr_t)i);
        lv_obj_t *xi = imagen(cb, &li_close, TINTA);
        lv_image_set_scale(xi, 110);
        lv_obj_center(xi);

        lv_obj_t *ic = caja(c);
        lv_obj_set_size(ic, U(68), U(68));
        lv_obj_set_style_radius(ic, U(22), 0);
        lv_obj_set_style_bg_opa(ic, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(ic, NUBE, 0);
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, U(24), 0);
        lv_obj_t *bi = imagen(ic, &li_bell, TINTA);
        lv_image_set_scale(bi, 150);
        lv_obj_center(bi);

        lv_obj_t *ht = texto_en(c, f_micro, n->hora, 0, U(24), GRIS_2);
        lv_obj_align(ht, LV_ALIGN_TOP_RIGHT, -U(102), U(24));
        lv_obj_t *tt = texto_en(c, f_peq, n->titulo, U(112), U(22), TINTA);
        lv_obj_set_width(tt, U(640));
        lv_label_set_long_mode(tt, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_t *tx = texto_en(c, f_texto, n->texto, U(112), U(66), GRIS);
        lv_obj_set_width(tx, U(700));
        lv_obj_set_height(tx, lv_font_get_line_height(f_texto) * 2);
        lv_label_set_long_mode(tx, LV_LABEL_LONG_MODE_DOTS);
    }
}

static void lino_abrir_panel_interno(void) {
    if (panel) return;
    estado_leer();
    panel = caja_clic(lv_layer_top());
    lv_obj_set_size(panel, W, H);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(panel, BLANCO, 0);
    lv_obj_add_event_cb(panel, gesto_panel_cb, LV_EVENT_PRESSED, &gesto_panel_raiz);
    lv_obj_add_event_cb(panel, gesto_panel_cb, LV_EVENT_PRESSING, &gesto_panel_raiz);
    lv_obj_add_event_cb(panel, gesto_panel_cb, LV_EVENT_RELEASED, &gesto_panel_raiz);

    /* Cabecera con hora, fecha y botón Cerrar */
    lv_obj_t *cab = caja_clic(panel);
    lv_obj_set_pos(cab, 0, 0);
    lv_obj_set_size(cab, W, U(112));
    lv_obj_add_event_cb(cab, gesto_panel_cb, LV_EVENT_PRESSED, &gesto_panel_cab);
    lv_obj_add_event_cb(cab, gesto_panel_cb, LV_EVENT_PRESSING, &gesto_panel_cab);
    lv_obj_add_event_cb(cab, gesto_panel_cb, LV_EVENT_RELEASED, &gesto_panel_cab);
    char hb[16], fb[80];
    hora_hm(hb, sizeof hb);
    fecha_es(fb, sizeof fb);
    panel_hora = texto_en(cab, f_panel_hora, hb, U(48), U(22), TINTA);
    panel_fecha = texto_en(cab, f_texto, fb, U(48), U(78), GRIS);
    lv_obj_t *cer = caja_clic(cab);
    lv_obj_set_size(cer, U(166), U(64));
    lv_obj_align(cer, LV_ALIGN_RIGHT_MID, -U(44), 0);
    lv_obj_set_style_bg_opa(cer, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cer, NUBE, 0);
    lv_obj_set_style_radius(cer, LV_RADIUS_CIRCLE, 0);
    pulsable(cer, al_panel_cerrar_btn, NULL);
    lv_obj_t *cu = imagen(cer, &li_chevron_up, TINTA);
    lv_image_set_scale(cu, 130);
    lv_obj_align(cu, LV_ALIGN_LEFT_MID, U(22), 0);
    texto_en(cer, f_app, "Cerrar", U(68), U(16), TINTA);
    lv_obj_t *cfg = caja_clic(cab);
    lv_obj_set_size(cfg, U(68), U(68));
    lv_obj_align(cfg, LV_ALIGN_RIGHT_MID, -(U(44) + U(166) + U(14)), 0);
    lv_obj_set_style_bg_opa(cfg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cfg, NUBE, 0);
    lv_obj_set_style_bg_color(cfg, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(cfg, LV_RADIUS_CIRCLE, 0);
    pulsable(cfg, al_abrir_ajustes_panel, NULL);
    lv_obj_t *gi = imagen(cfg, &li_settings, TINTA);
    lv_image_set_scale(gi, 130);
    lv_obj_center(gi);

    /* Gestión rápida: cuatro azulejos */
    panel_tile(panel, U(48), U(120), &li_wifi, "Wi-Fi",
               est_wifi == 1 ? "Conectado" : "Sin conexión", al_wifi,
               &p_wifi, &p_wifi_ico, &p_wifi_t, &p_wifi_s);
    panel_tile(panel, U(546), U(120), &li_sun, "Luz", BRILLO_LBL[est_brillo], al_brillo_tile,
               &p_luz, &p_luz_ico, &p_luz_t, &p_luz_s);
    lv_obj_t *b3 = caja_clic(panel);
    lv_obj_set_pos(b3, U(48), U(286));
    lv_obj_set_size(b3, U(478), U(148));
    lv_obj_set_style_bg_opa(b3, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b3, NUBE, 0);
    lv_obj_set_style_bg_color(b3, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(b3, U(30), 0);
    pulsable(b3, al_reposo, NULL);
    lv_obj_t *i3 = imagen(b3, &li_moon, TINTA);
    lv_obj_align(i3, LV_ALIGN_LEFT_MID, U(28), 0);
    texto_en(b3, f_peq, "Reposo", U(108), U(28), TINTA);
    texto_en(b3, f_texto, "Suspender el Kindle", U(108), U(74), GRIS);
    lv_obj_t *b4 = caja_clic(panel);
    lv_obj_set_pos(b4, U(546), U(286));
    lv_obj_set_size(b4, U(478), U(148));
    lv_obj_set_style_bg_opa(b4, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b4, NUBE, 0);
    lv_obj_set_style_bg_color(b4, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(b4, U(30), 0);
    pulsable(b4, al_refrescar, NULL);
    lv_obj_t *i4 = imagen(b4, &li_refresh, TINTA);
    lv_obj_align(i4, LV_ALIGN_LEFT_MID, U(28), 0);
    texto_en(b4, f_peq, "Refrescar", U(108), U(28), TINTA);
    texto_en(b4, f_texto, "Redibujar la pantalla", U(108), U(74), GRIS);

    /* Brillo: pista de 5 posiciones (0, 6, 12, 18, 24 en el frontlight) */
    lv_obj_t *br = caja(panel);
    lv_obj_set_pos(br, U(48), U(456));
    lv_obj_set_size(br, U(976), U(132));
    lv_obj_set_style_bg_opa(br, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(br, NUBE, 0);
    lv_obj_set_style_radius(br, U(30), 0);
    texto_en(br, f_peq, "Brillo", U(30), U(18), TINTA);
    char bs[48];
    snprintf(bs, sizeof bs, "%s  ·  %d/4", BRILLO_LBL[est_brillo], est_brillo);
    p_brillo_lbl = texto_en(br, f_texto, bs, 0, U(20), GRIS);
    lv_obj_align(p_brillo_lbl, LV_ALIGN_TOP_RIGHT, -U(30), U(20));
    p_slider = lv_slider_create(br);
    lv_obj_remove_style_all(p_slider);
    lv_obj_set_size(p_slider, U(760), U(18));
    lv_obj_set_pos(p_slider, U(96), U(80));
    lv_obj_set_ext_click_area(p_slider, U(34));
    lv_slider_set_range(p_slider, 0, 4);
    lv_slider_set_value(p_slider, est_brillo, LV_ANIM_OFF);
    lv_obj_set_style_bg_opa(p_slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(p_slider, lv_color_hex(0xD6D6D6), LV_PART_MAIN);
    lv_obj_set_style_radius(p_slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(p_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(p_slider, TINTA, LV_PART_INDICATOR);
    lv_obj_set_style_radius(p_slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(p_slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_bg_color(p_slider, TINTA, LV_PART_KNOB);
    lv_obj_set_style_radius(p_slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(p_slider, U(18), LV_PART_KNOB);
    lv_obj_add_event_cb(p_slider, slider_brillo_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(p_slider, slider_brillo_soltado, LV_EVENT_RELEASED, NULL);
    lv_obj_t *men = texto_en(br, f_panel_hora, "−", U(32), U(50), TINTA);
    lv_obj_set_ext_click_area(men, U(30));
    pulsable(men, al_brillo_paso, (void *)(intptr_t)-1);
    lv_obj_t *mas = texto_en(br, f_panel_hora, "+", 0, U(50), TINTA);
    lv_obj_align(mas, LV_ALIGN_TOP_RIGHT, -U(38), U(50));
    lv_obj_set_ext_click_area(mas, U(30));
    pulsable(mas, al_brillo_paso, (void *)(intptr_t)1);

    /* Notificaciones */
    texto_en(panel, f_peq, "Notificaciones", U(48), U(612), TINTA);
    lv_obj_t *ver = texto_en(panel, f_app, "Borrar todo", 0, U(614), GRIS);
    lv_obj_align(ver, LV_ALIGN_TOP_RIGHT, -U(48), U(614));
    lv_obj_set_ext_click_area(ver, U(24));
    pulsable(ver, al_borrar_todo, NULL);

    p_lista = caja(panel);
    lv_obj_set_pos(p_lista, U(48), U(664));
    lv_obj_set_size(p_lista, U(976), U(520));
    lv_obj_set_flex_flow(p_lista, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(p_lista, U(14), 0);
    panel_lista_notis();
    panel_actualizar();
    kp_limpiar();
}

/* ------------------------------------------------------------------ */
/* Páginas: Ajustes y Acerca de Lino                                   */
/* ------------------------------------------------------------------ */

static void pagina_cerrar_cb(lv_event_t *e) {
    (void)e;
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    pagina_tipo = 0;
    aj_wifi_val = aj_brillo_val = NULL;
    kp_limpiar();
}

static lv_obj_t *pagina_crear(const char *titulo, int tipo) {
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    pagina_tipo = tipo;
    pagina = caja_clic(lv_layer_top());
    lv_obj_set_size(pagina, W, H);
    lv_obj_set_pos(pagina, 0, 0);
    lv_obj_set_style_bg_opa(pagina, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pagina, BLANCO, 0);
    lv_obj_t *bt = caja_clic(pagina);
    lv_obj_set_size(bt, U(78), U(78));
    lv_obj_set_pos(bt, U(40), U(30));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, NUBE, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, pagina_cerrar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_back, TINTA);
    lv_obj_center(bi);
    texto_en(pagina, f_pag_tit, titulo, U(140), U(34), TINTA);
    return pagina;
}

static void al_ajuste_wifi(lv_event_t *e) { (void)e; al_wifi(NULL); if (pagina_tipo == 1) lino_abrir_ajustes(); }
static void al_ajuste_brillo(lv_event_t *e) { (void)e; aplicar_brillo((est_brillo + 1) % 5); if (pagina_tipo == 1) lino_abrir_ajustes(); }
static void al_ajuste_acerca(lv_event_t *e) { (void)e; lino_abrir_acerca(); }
static void al_ajuste_refrescar(lv_event_t *e) { al_refrescar(e); if (pagina_tipo == 1) lino_abrir_ajustes(); }
static void al_ajuste_salir(lv_event_t *e) { (void)e; codigo_salida = 0; cb_salir(NULL); }

static lv_obj_t *pagina_fila(lv_obj_t *p, int y, const lv_image_dsc_t *ic, const char *tit,
                             const char *val, lv_event_cb_t cb) {
    lv_obj_t *f = caja_clic(p);
    lv_obj_set_pos(f, U(48), y);
    lv_obj_set_size(f, U(976), U(112));
    lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(f, BLANCO, 0);
    lv_obj_set_style_bg_color(f, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(f, U(2), 0);
    lv_obj_set_style_border_color(f, LINEA, 0);
    lv_obj_set_style_radius(f, U(26), 0);
    pulsable(f, cb, NULL);
    lv_obj_t *c = caja(f);
    lv_obj_set_size(c, U(68), U(68));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, NUBE, 0);
    lv_obj_set_style_radius(c, U(20), 0);
    lv_obj_align(c, LV_ALIGN_LEFT_MID, U(22), 0);
    lv_obj_t *ii = imagen(c, ic, TINTA);
    lv_image_set_scale(ii, 150);
    lv_obj_center(ii);
    texto_en(f, f_fila, tit, U(112), U(32), TINTA);
    if (val) {
        lv_obj_t *v = texto_en(f, f_texto, val, 0, U(38), GRIS);
        lv_obj_align(v, LV_ALIGN_RIGHT_MID, -U(30), 0);
        return v;
    }
    return NULL;
}

void lino_abrir_ajustes(void) {
    lino_cerrar_cajon();
    if (panel) { lv_obj_delete(panel); panel = NULL; panel_hora = panel_fecha = NULL; }
    pagina_crear("Ajustes", 1);
    int y = U(136);
    aj_wifi_val = pagina_fila(pagina, y, &li_wifi, "Wi-Fi",
                              est_wifi == 1 ? "Conectado" : est_wifi == 0 ? "Desconectado" : "Sin conexión",
                              al_ajuste_wifi);
    y += U(128);
    aj_brillo_val = pagina_fila(pagina, y, &li_sun, "Brillo", BRILLO_LBL[est_brillo], al_ajuste_brillo);
    y += U(128);
    pagina_fila(pagina, y, &li_info, "Acerca de Lino", "Lino " LINO_VERSION, al_ajuste_acerca);
    y += U(128);
    pagina_fila(pagina, y, &li_refresh, "Actualizar pantalla", NULL, al_ajuste_refrescar);
    y += U(128);
    pagina_fila(pagina, y, &li_home, "Salir a la biblioteca", NULL, al_ajuste_salir);
    lv_obj_t *pie = texto_en(pagina, f_texto, "Lino " LINO_VERSION "  ·  interfaz nativa para Kindle",
                             0, 0, GRIS_2);
    lv_obj_align(pie, LV_ALIGN_BOTTOM_MID, 0, -U(34));
    kp_limpiar();
}

static void al_volver_acerca(lv_event_t *e) { (void)e; lino_abrir_ajustes(); }

void lino_abrir_acerca(void) {
    lino_cerrar_cajon();
    pagina_crear("Acerca de", 2);
    lv_obj_t *nom = texto(pagina, f_grande, "Lino");
    lv_obj_align(nom, LV_ALIGN_TOP_MID, 0, U(160));
    lv_obj_t *sub = texto(pagina, f_cuerpo, "Interfaz de inicio nativa para Kindle");
    lv_obj_set_style_text_color(sub, GRIS, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, U(248));
    lv_obj_t *card = caja(pagina);
    lv_obj_set_size(card, U(976), U(420));
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, U(336));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, NUBE, 0);
    lv_obj_set_style_radius(card, U(32), 0);
    const char *lineas[] = {"Escrita en C con LVGL 9.6 y sin KOReader.",
                            "Desliza desde arriba para abrir el panel.",
                            "Abre Bible Study Hub y vuelve a Lino al salir."};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *p = caja(card);
        lv_obj_set_size(p, U(56), U(56));
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(p, BLANCO, 0);
        lv_obj_set_pos(p, U(36), U(58 + i * 108));
        lv_obj_t *ii = imagen(p, i == 0 ? &li_apps : i == 1 ? &li_bell : &li_book, TINTA);
        lv_image_set_scale(ii, 130);
        lv_obj_center(ii);
        lv_obj_t *lt = texto_en(card, f_cuerpo, lineas[i], U(116), U(66 + i * 108), TINTA);
        lv_obj_set_width(lt, U(790));
        lv_obj_set_height(lt, lv_font_get_line_height(f_cuerpo));
        lv_label_set_long_mode(lt, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_t *ver = texto_en(pagina, f_cuerpo, "Versión " LINO_VERSION, 0, 0, GRIS_2);
    lv_obj_align(ver, LV_ALIGN_TOP_MID, 0, U(800));
    lv_obj_t *vol = caja_clic(pagina);
    lv_obj_set_size(vol, U(360), U(76));
    lv_obj_align(vol, LV_ALIGN_BOTTOM_MID, 0, -U(58));
    lv_obj_set_style_bg_opa(vol, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(vol, TINTA, 0);
    lv_obj_set_style_radius(vol, LV_RADIUS_CIRCLE, 0);
    pulsable(vol, al_volver_acerca, NULL);
    lv_obj_t *vl = texto(vol, f_app, "Volver a Ajustes");
    lv_obj_set_style_text_color(vl, BLANCO, 0);
    lv_obj_center(vl);
    kp_limpiar();
}

/* ------------------------------------------------------------------ */
/* Inicio tipo tableta: páginas, gestos y cajón de apps                */
/* ------------------------------------------------------------------ */

static lv_obj_t *raiz;
static lv_obj_t *lbl_reloj, *lbl_fecha, *lbl_saludo;
static lv_obj_t *btn_badge;
static lv_obj_t *hojas, *paginas[2], *puntos[2], *lbl_ayuda_pagina, *cajon;
static lv_obj_t *cajon_lista, *cajon_chips[3];
static int cajon_filtro;
static int pagina_actual;
static Gesto gesto_pagina = {0, 0, 0, 0};

static void al_abrir_biblia(lv_event_t *e) {
    (void)e;
    if (!bsh_instalado()) { avisar("Bible Study Hub no está instalado"); return; }
    FILE *f = fopen(RUTA_LANZAR, "w");
    if (!f) { avisar("No se puede abrir la app"); return; }
    fputs("bshlvgl\n", f);
    fclose(f);
    codigo_salida = 42;
    cb_salir(NULL);
}

static void al_salir_kindle(lv_event_t *e) {
    (void)e;
    codigo_salida = 0;
    cb_salir(NULL);
}

static void al_abrir_panel_cb(lv_event_t *e) { (void)e; lino_mostrar_panel(); }
static void al_abrir_ajustes_cb(lv_event_t *e) { (void)e; lino_abrir_ajustes(); }
static void al_abrir_acerca_cb(lv_event_t *e) { (void)e; lino_abrir_acerca(); }
static void al_abrir_cajon_cb(lv_event_t *e) { (void)e; lino_mostrar_cajon(); }
static void al_calendario_cb(lv_event_t *e) { (void)e; avisar("Calendario: próxima fase"); }
static void al_notas_cb(lv_event_t *e) { (void)e; avisar("Notas: próxima fase"); }
static void al_calculadora_cb(lv_event_t *e) { (void)e; avisar("Calculadora: próxima fase"); }
static void al_organizar_cb(lv_event_t *e) { (void)e; avisar("Organizar: próxima fase"); }

static lv_obj_t *texto_centrado(lv_obj_t *p, const lv_font_t *f, const char *t, int y, lv_color_t c) {
    lv_obj_t *l = texto_en(p, f, t, U(100), y, c);
    lv_obj_set_width(l, W - U(200));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void gesto_pagina_cb(lv_event_t *e) {
    Gesto *g = lv_event_get_user_data(e);
    lv_event_code_t c = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_point_t pt;
    lv_indev_get_point(in, &pt);
    if (c == LV_EVENT_PRESSED) {
        g->x0 = pt.x; g->y0 = pt.y; g->hecho = 0;
    } else if (c == LV_EVENT_PRESSING) {
        if (g->hecho) return;
        int dx = pt.x - g->x0, dy = pt.y - g->y0;
        if (abs(dx) > U(80) && abs(dx) > abs(dy) * 2) {
            g->hecho = 1;
            int destino = dx < 0 ? pagina_actual + 1 : pagina_actual - 1;
            if (destino >= 0 && destino <= 1) lino_ir_pagina(destino);
        } else if (dy < -U(90) && abs(dy) > abs(dx) * 2) {
            g->hecho = 1;
            lino_mostrar_cajon();
        }
    } else if (c == LV_EVENT_RELEASED) {
        g->hecho = 0;
    }
}

static void acceso_home(lv_obj_t *p, int cx, int y, const lv_image_dsc_t *ic,
                        const char *tit, int principal, lv_event_cb_t cb) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, cx - U(62), y);
    lv_obj_set_size(c, U(124), U(124));
    lv_obj_set_style_radius(c, U(34), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, principal ? TINTA : NUBE, 0);
    lv_obj_set_style_bg_color(c, principal ? TINTA_2 : PULSO, LV_STATE_PRESSED);
    pulsable(c, cb, NULL);
    lv_obj_t *im = imagen(c, ic, principal ? BLANCO : TINTA);
    lv_obj_center(im);
    lv_obj_t *l = texto(p, f_app, tit);
    lv_obj_set_width(l, U(232));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, cx - U(116), y + U(134));
}

static void construir_pagina_inicio(lv_obj_t *p) {
    char hb[16];
    hora_hm(hb, sizeof hb);
    time_t ss = time(NULL);
    struct tm tmv;
    localtime_r(&ss, &tmv);
    char fb[80];
    fecha_es(fb, sizeof fb);

    lbl_reloj = texto_en(p, f_reloj, hb, U(52), U(96), TINTA);
    lv_obj_set_style_text_letter_space(lbl_reloj, -U(2), 0);
    lbl_fecha = texto_en(p, f_fecha, fb, U(56), U(264), GRIS);
    lbl_saludo = texto_en(p, f_titulo2, saludo_hora(tmv.tm_hour), 0, U(266), GRIS);
    lv_obj_align(lbl_saludo, LV_ALIGN_TOP_RIGHT, -U(56), U(266));

    int bsh = bsh_instalado();
    int y = U(344);
    if (bsh) {
        lv_obj_t *card = caja_clic(p);
        lv_obj_set_pos(card, U(52), y);
        lv_obj_set_size(card, U(968), U(146));
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(card, TINTA, 0);
        lv_obj_set_style_bg_color(card, TINTA_2, LV_STATE_PRESSED);
        lv_obj_set_style_radius(card, U(30), 0);
        pulsable(card, al_abrir_biblia, NULL);
        lv_obj_t *cc = caja(card);
        lv_obj_set_size(cc, U(86), U(86));
        lv_obj_set_style_bg_opa(cc, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cc, BLANCO, 0);
        lv_obj_set_style_radius(cc, LV_RADIUS_CIRCLE, 0);
        lv_obj_align(cc, LV_ALIGN_LEFT_MID, U(28), 0);
        lv_obj_t *ci = imagen(cc, &li_book, TINTA);
        lv_image_set_scale(ci, 160);
        lv_obj_center(ci);
        texto_en(card, f_micro, "CONTINUAR", U(138), U(22), lv_color_hex(0xBFBFBF));
        texto_en(card, f_tarj_tit, "Bible Study Hub", U(138), U(46), BLANCO);
        texto_en(card, f_texto, "Lectura y estudio · RV1960", U(138), U(98), lv_color_hex(0xC4C4C4));
        lv_obj_t *go = imagen(card, &li_arrow, BLANCO);
        lv_image_set_scale(go, 140);
        lv_obj_align(go, LV_ALIGN_RIGHT_MID, -U(30), 0);
        y += U(180);
    }

    int grid_y = bsh ? U(552) : U(390);
    int col = (W - U(96)) / 4;
    int cx0 = U(48) + col / 2;
    acceso_home(p, cx0 + 0 * col, grid_y, &li_apps, "Apps", 1, al_abrir_cajon_cb);
    acceso_home(p, cx0 + 1 * col, grid_y, &li_calendar, "Calendario", 0, al_calendario_cb);
    acceso_home(p, cx0 + 2 * col, grid_y, &li_notes, "Notas", 0, al_notas_cb);
    acceso_home(p, cx0 + 3 * col, grid_y, &li_settings, "Ajustes", 0, al_abrir_ajustes_cb);
    int gy2 = grid_y + U(224);
    acceso_home(p, cx0 + 0 * col, gy2, &li_book, "Biblia", 0, al_abrir_biblia);
    acceso_home(p, cx0 + 1 * col, gy2, &li_bell, "Panel", 0, al_abrir_panel_cb);
    acceso_home(p, cx0 + 2 * col, gy2, &li_calculadora, "Calculadora", 0, al_calculadora_cb);
    acceso_home(p, cx0 + 3 * col, gy2, &li_wifi, "Wi-Fi", 0, al_wifi);
}

static void construir_pagina_agenda(lv_obj_t *p) {
    texto_en(p, f_pag_tit, "Agenda", U(52), U(92), TINTA);

    lv_obj_t *card = caja(p);
    lv_obj_set_pos(card, U(48), U(186));
    lv_obj_set_size(card, U(976), U(976));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, BLANCO, 0);
    lv_obj_set_style_border_width(card, U(2), 0);
    lv_obj_set_style_border_color(card, LINEA, 0);
    lv_obj_set_style_radius(card, U(34), 0);

    lv_obj_t *cir = caja(p);
    lv_obj_set_size(cir, U(160), U(160));
    lv_obj_set_pos(cir, W / 2 - U(80), U(486));
    lv_obj_set_style_bg_opa(cir, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cir, NUBE, 0);
    lv_obj_set_style_radius(cir, LV_RADIUS_CIRCLE, 0);
    lv_obj_t *ic = imagen(cir, &li_calendar, TINTA);
    lv_image_set_scale(ic, 280);
    lv_obj_center(ic);

    texto_centrado(p, f_tarj_tit, "Calendario", U(682), TINTA);
    texto_centrado(p, f_cuerpo, "Calendario y agenda, con tamaños 2×2, 4×2 y 4×4.", U(738), GRIS);

    lv_obj_t *pill = caja(p);
    lv_obj_set_size(pill, U(270), U(56));
    lv_obj_set_pos(pill, W / 2 - U(135), U(812));
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pill, NUBE, 0);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, 0);
    lv_obj_t *ptxt = texto(pill, f_micro, "PRÓXIMAMENTE");
    lv_obj_set_style_text_color(ptxt, GRIS, 0);
    lv_obj_center(ptxt);

    texto_centrado(p, f_texto, "Mientras tanto, toca Apps para abrir Ajustes o Bible Study Hub.", U(1036), GRIS_2);
}

/* Registro mínimo de apps (Fase 1). El cajón se dibuja a partir de esta tabla. */
typedef struct {
    const char *grupo;
    const char *nombre;
    const lv_image_dsc_t *icono;
    void (*accion)(void);
} LinoAppReg;

static void app_ajustes(void) { lino_abrir_ajustes(); }
static void app_acerca(void) { lino_abrir_acerca(); }
static void app_biblia(void) { lino_cerrar_cajon(); al_abrir_biblia(NULL); }
static void app_kindle(void) { lino_cerrar_cajon(); al_salir_kindle(NULL); }

static LinoAppReg APPS[] = {
    {"LINO", "Ajustes", &li_settings, app_ajustes},
    {"LINO", "Acerca de", &li_info, app_acerca},
    {"ACCESOS", "Bible Study Hub", &li_book, app_biblia},
    {"ACCESOS", "Biblioteca Kindle", &li_home, app_kindle},
};

static void cajon_accion_cb(lv_event_t *e) {
    LinoAppReg *a = lv_event_get_user_data(e);
    if (a && a->accion) a->accion();
}

static void cajon_cerrar_cb(lv_event_t *e) { (void)e; lino_cerrar_cajon(); }

static void cajon_tile(lv_obj_t *p, int cx, int y, LinoAppReg *app) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, cx - U(62), y);
    lv_obj_set_size(c, U(124), U(124));
    lv_obj_set_style_radius(c, U(34), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, NUBE, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    pulsable(c, cajon_accion_cb, app);
    lv_obj_t *im = imagen(c, app->icono, TINTA);
    lv_obj_center(im);
    lv_obj_t *l = texto(p, f_app, app->nombre);
    lv_obj_set_width(l, U(232));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, cx - U(116), y + U(134));
}

static void cajon_redibujar(void) {
    if (!cajon_lista) return;
    lv_obj_clean(cajon_lista);
    int col = (W - U(96)) / 4;
    int cx0 = U(48) + col / 2;
    int y = 0, c = 0;
    const char *gr = NULL;
    for (unsigned i = 0; i < sizeof APPS / sizeof APPS[0]; i++) {
        if (cajon_filtro == 1 && strcmp(APPS[i].grupo, "LINO") != 0) continue;
        if (cajon_filtro == 2 && strcmp(APPS[i].grupo, "ACCESOS") != 0) continue;
        if (!gr || strcmp(gr, APPS[i].grupo) != 0) {
            if (c) { y += U(220); c = 0; }
            texto_en(cajon_lista, f_micro, APPS[i].grupo, U(48), y, GRIS_2);
            gr = APPS[i].grupo;
            y += U(64);
        }
        cajon_tile(cajon_lista, cx0 + c * col, y, &APPS[i]);
        c++;
        if (c == 4) { y += U(220); c = 0; }
    }
}

static void cajon_filtro_cb(lv_event_t *e) {
    int f = (int)(intptr_t)lv_event_get_user_data(e);
    cajon_filtro = f;
    for (int i = 0; i < 3; i++) {
        if (!cajon_chips[i]) continue;
        int sel = i == f;
        lv_obj_set_style_bg_color(cajon_chips[i], sel ? TINTA : NUBE, 0);
        lv_obj_t *l = lv_obj_get_child(cajon_chips[i], 0);
        if (l) lv_obj_set_style_text_color(l, sel ? BLANCO : TINTA, 0);
    }
    cajon_redibujar();
    kp_limpiar();
}

void lino_mostrar_cajon(void) {
    if (cajon || !raiz) return;
    cajon_filtro = 0;
    cajon = caja_clic(raiz);
    lv_obj_set_pos(cajon, 0, U(78));
    lv_obj_set_size(cajon, W, H - U(78));
    lv_obj_set_style_bg_opa(cajon, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cajon, BLANCO, 0);

    lv_obj_t *bt = caja_clic(cajon);
    lv_obj_set_size(bt, U(78), U(78));
    lv_obj_set_pos(bt, U(40), U(14));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, NUBE, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, cajon_cerrar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_back, TINTA);
    lv_obj_center(bi);
    texto_en(cajon, f_pag_tit, "Aplicaciones", U(140), U(22), TINTA);

    /* Filtros tipo Android: Todas / Lino / Accesos. */
    const char *etiquetas[3] = {"Todas", "Lino", "Accesos"};
    int anchos[3] = {130, 112, 150};
    int x = 48;
    for (int i = 0; i < 3; i++) {
        lv_obj_t *ch = caja_clic(cajon);
        cajon_chips[i] = ch;
        lv_obj_set_pos(ch, U(x), U(112));
        lv_obj_set_size(ch, U(anchos[i]), U(56));
        lv_obj_set_style_bg_opa(ch, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(ch, i == 0 ? TINTA : NUBE, 0);
        lv_obj_set_style_radius(ch, LV_RADIUS_CIRCLE, 0);
        pulsable(ch, cajon_filtro_cb, (void *)(intptr_t)i);
        lv_obj_t *l = texto(ch, f_app, etiquetas[i]);
        lv_obj_set_style_text_color(l, i == 0 ? BLANCO : TINTA, 0);
        lv_obj_center(l);
        x += anchos[i] + 12;
    }
    cajon_lista = caja(cajon);
    lv_obj_set_pos(cajon_lista, 0, U(192));
    lv_obj_set_size(cajon_lista, W, U(1040));
    cajon_redibujar();

    texto_centrado(cajon, f_texto, "Desliza desde arriba para el panel · atrás para volver", U(1280), GRIS_2);
    kp_limpiar();
}

void lino_cerrar_cajon(void) {
    if (!cajon) return;
    lv_obj_delete(cajon);
    cajon = NULL;
    cajon_lista = NULL;
    cajon_chips[0] = cajon_chips[1] = cajon_chips[2] = NULL;
    kp_limpiar();
}

int lino_cajon_abierto(void) { return cajon != NULL; }

static void pintar_paginas(void) {
    if (paginas[0]) lv_obj_set_pos(paginas[0], -pagina_actual * W, 0);
    if (paginas[1]) lv_obj_set_pos(paginas[1], (1 - pagina_actual) * W, 0);
    for (int i = 0; i < 2; i++)
        if (puntos[i]) lv_obj_set_style_bg_color(puntos[i], i == pagina_actual ? TINTA : GRIS_2, 0);
    if (lbl_ayuda_pagina)
        lv_label_set_text(lbl_ayuda_pagina, pagina_actual == 0 ?
                          "Desliza a la izquierda para ver tu Agenda" :
                          "Desliza a la derecha para volver a Inicio");
}

void lino_ir_pagina(int n) {
    if (n < 0 || n > 1) return;
    if (n == pagina_actual) return;
    pagina_actual = n;
    pintar_paginas();
    kp_limpiar();
}

int lino_pagina_actual(void) { return pagina_actual; }

static void construir_barra_inicio(lv_obj_t *bar) {
    char hb[16];
    hora_hm(hb, sizeof hb);
    barra_hora = texto(bar, f_peq, hb);
    lv_obj_align(barra_hora, LV_ALIGN_LEFT_MID, U(48), 0);
    lv_obj_t *campana = imagen(bar, &li_bell, TINTA);
    lv_image_set_scale(campana, 140);
    lv_obj_align(campana, LV_ALIGN_LEFT_MID, U(160), 0);
    btn_badge = caja(bar);
    lv_obj_set_size(btn_badge, U(32), U(32));
    lv_obj_align(btn_badge, LV_ALIGN_LEFT_MID, U(194), -U(8));
    lv_obj_set_style_bg_opa(btn_badge, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(btn_badge, TINTA, 0);
    lv_obj_set_style_radius(btn_badge, LV_RADIUS_CIRCLE, 0);
    barra_badge_txt = texto(btn_badge, f_micro, "1");
    lv_obj_set_style_text_color(barra_badge_txt, BLANCO, 0);
    lv_obj_center(barra_badge_txt);
    lv_obj_t *chev = imagen(bar, &li_chevron_down, GRIS_2);
    lv_image_set_scale(chev, 100);
    lv_obj_align(chev, LV_ALIGN_TOP_MID, 0, U(2));
    lv_obj_t *der = caja(bar);
    lv_obj_set_size(der, U(270), U(78));
    lv_obj_align(der, LV_ALIGN_RIGHT_MID, -U(26), 0);
    lv_obj_set_flex_flow(der, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(der, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(der, U(14), 0);
    barra_wifi = imagen(der, &li_wifi, TINTA);
    lv_image_set_scale(barra_wifi, 156);
    barra_bat_ico = imagen(der, &li_battery, TINTA);
    lv_image_set_scale(barra_bat_ico, 156);
    barra_bat = texto(der, f_peq, "--");
}

static void construir_inicio(void) {
    if (raiz) { lv_obj_delete(raiz); raiz = NULL; }
    lbl_reloj = lbl_fecha = lbl_saludo = NULL;
    barra_hora = barra_wifi = barra_bat = barra_bat_ico = NULL;
    btn_badge = NULL;
    hojas = NULL; paginas[0] = paginas[1] = NULL;
    puntos[0] = puntos[1] = NULL; lbl_ayuda_pagina = NULL; cajon = NULL;
    cajon_lista = NULL; cajon_chips[0] = cajon_chips[1] = cajon_chips[2] = NULL;
    cajon_filtro = 0;
    pagina_actual = 0;

    raiz = caja(lv_screen_active());
    lv_obj_set_size(raiz, W, H);
    lv_obj_set_style_bg_opa(raiz, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(raiz, BLANCO, 0);

    hojas = caja(raiz);
    lv_obj_set_pos(hojas, 0, 0);
    lv_obj_set_size(hojas, W, H);
    for (int i = 0; i < 2; i++) {
        paginas[i] = caja_clic(hojas);
        lv_obj_set_pos(paginas[i], i * W, 0);
        lv_obj_set_size(paginas[i], W, H);
        lv_obj_add_event_cb(paginas[i], gesto_pagina_cb, LV_EVENT_PRESSED, &gesto_pagina);
        lv_obj_add_event_cb(paginas[i], gesto_pagina_cb, LV_EVENT_PRESSING, &gesto_pagina);
        lv_obj_add_event_cb(paginas[i], gesto_pagina_cb, LV_EVENT_RELEASED, &gesto_pagina);
    }
    construir_pagina_inicio(paginas[0]);
    construir_pagina_agenda(paginas[1]);

    /* Pie de las páginas: ayuda, puntos, Organizar, versión y píldora. */
    lbl_ayuda_pagina = texto(raiz, f_texto, "");
    lv_obj_set_width(lbl_ayuda_pagina, U(900));
    lv_obj_set_style_text_align(lbl_ayuda_pagina, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl_ayuda_pagina, GRIS_2, 0);
    lv_obj_align(lbl_ayuda_pagina, LV_ALIGN_TOP_MID, 0, U(1264));

    for (int i = 0; i < 2; i++) {
        puntos[i] = caja(raiz);
        lv_obj_set_size(puntos[i], U(16), U(16));
        lv_obj_set_pos(puntos[i], W / 2 + (i == 0 ? -U(18) : U(10)), U(1324));
        lv_obj_set_style_bg_opa(puntos[i], LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(puntos[i], GRIS_2, 0);
        lv_obj_set_style_radius(puntos[i], LV_RADIUS_CIRCLE, 0);
    }
    lv_obj_t *org = texto(raiz, f_app, "Organizar");
    lv_obj_set_style_text_color(org, GRIS, 0);
    lv_obj_align(org, LV_ALIGN_TOP_RIGHT, -U(48), U(1316));
    lv_obj_set_ext_click_area(org, U(24));
    pulsable(org, al_organizar_cb, NULL);

    lv_obj_t *pie = texto(raiz, f_micro, "Lino " LINO_VERSION);
    lv_obj_set_style_text_color(pie, GRIS_2, 0);
    lv_obj_align(pie, LV_ALIGN_BOTTOM_LEFT, U(52), -U(36));

    lv_obj_t *pil = caja(raiz);
    lv_obj_set_size(pil, U(360), U(8));
    lv_obj_align(pil, LV_ALIGN_BOTTOM_MID, 0, -U(18));
    lv_obj_set_style_bg_opa(pil, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pil, lv_color_hex(0xB7B7B7), 0);
    lv_obj_set_style_radius(pil, LV_RADIUS_CIRCLE, 0);

    /* Barra de estado: va la última para quedar por encima de las páginas. */
    lv_obj_t *bar = caja_clic(raiz);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, W, U(78));
    lv_obj_add_event_cb(bar, gesto_panel_cb, LV_EVENT_PRESSED, &gesto_barra);
    lv_obj_add_event_cb(bar, gesto_panel_cb, LV_EVENT_PRESSING, &gesto_barra);
    lv_obj_add_event_cb(bar, gesto_panel_cb, LV_EVENT_RELEASED, &gesto_barra);
    construir_barra_inicio(bar);
    lv_obj_move_foreground(bar);

    pintar_paginas();
    estado_pintar();
}

static void estado_pintar(void) {
    if (barra_wifi)
        lv_obj_set_style_image_recolor(barra_wifi, est_wifi == 1 ? TINTA : GRIS_2, 0);
    if (barra_bat) {
        char b[16];
        if (est_bat >= 0) snprintf(b, sizeof b, "%d%%", est_bat);
        else snprintf(b, sizeof b, "--");
        lv_label_set_text(barra_bat, b);
    }
    if (aj_wifi_val) {
        lv_label_set_text(aj_wifi_val, est_wifi == 1 ? "Conectado" : est_wifi == 0 ? "Desconectado" : "Sin conexión");
    }
    if (aj_brillo_val) lv_label_set_text(aj_brillo_val, BRILLO_LBL[est_brillo]);
    if (btn_badge) {
        if (n_notis > 0) {
            lv_obj_remove_flag(btn_badge, LV_OBJ_FLAG_HIDDEN);
            char b[8];
            snprintf(b, sizeof b, "%d", n_notis > 9 ? 9 : n_notis);
            lv_label_set_text(barra_badge_txt, b);
        } else lv_obj_add_flag(btn_badge, LV_OBJ_FLAG_HIDDEN);
    }
}

static void reloj_tick(lv_timer_t *t) {
    (void)t;
    char hb[16], fb[80];
    time_t s = time(NULL);
    struct tm tm;
    localtime_r(&s, &tm);
    snprintf(hb, sizeof hb, "%02d:%02d", tm.tm_hour, tm.tm_min);
    fecha_es(fb, sizeof fb);
    if (lbl_reloj) lv_label_set_text(lbl_reloj, hb);
    if (lbl_fecha) lv_label_set_text(lbl_fecha, fb);
    if (lbl_saludo) lv_label_set_text(lbl_saludo, saludo_hora(tm.tm_hour));
    if (barra_hora) lv_label_set_text(barra_hora, hb);
    if (panel_hora) lv_label_set_text(panel_hora, hb);
    if (panel_fecha) lv_label_set_text(panel_fecha, fb);
    estado_leer();
    estado_pintar();
    if (panel) panel_actualizar();
}

/* ------------------------------------------------------------------ */
/* API pública y suspensión                                            */
/* ------------------------------------------------------------------ */

void lino_mostrar_panel(void) {
    if (panel) return;
    lino_abrir_panel_interno();
}

void lino_cerrar_panel(void) {
    if (!panel) return;
    lv_obj_delete(panel);
    panel = NULL;
    panel_hora = panel_fecha = NULL;
    p_wifi = p_wifi_ico = p_wifi_t = p_wifi_s = NULL;
    p_luz = p_luz_ico = p_luz_t = p_luz_s = NULL;
    p_brillo_lbl = p_slider = p_lista = NULL;
    estado_pintar();
    kp_limpiar();
}

int lino_panel_abierto(void) { return panel != NULL; }

static lv_obj_t *reposo_capa;

void lino_dormir(int si) {
    if (si) {
        if (reposo_capa) return;
        reposo_capa = caja(lv_layer_sys());
        lv_obj_set_size(reposo_capa, W, H);
        lv_obj_set_style_bg_opa(reposo_capa, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(reposo_capa, BLANCO, 0);
        lv_obj_add_flag(reposo_capa, LV_OBJ_FLAG_CLICKABLE);
        char hb[16], fb[80];
        hora_hm(hb, sizeof hb);
        fecha_es(fb, sizeof fb);
        lv_obj_t *t = texto(reposo_capa, f_grande, "Lino");
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, U(330));
        lv_obj_t *h = texto(reposo_capa, f_reloj, hb);
        lv_obj_align(h, LV_ALIGN_TOP_MID, 0, U(470));
        lv_obj_t *f = texto(reposo_capa, f_cuerpo, fb);
        lv_obj_set_style_text_color(f, GRIS, 0);
        lv_obj_align(f, LV_ALIGN_TOP_MID, 0, U(700));
        lv_obj_t *m = texto(reposo_capa, f_texto, "Pulsa el botón de encendido para volver");
        lv_obj_set_style_text_color(m, GRIS_2, 0);
        lv_obj_align(m, LV_ALIGN_BOTTOM_MID, 0, -U(120));
        kp_limpiar();
    } else if (reposo_capa) {
        lv_obj_delete(reposo_capa);
        reposo_capa = NULL;
        kp_limpiar();
    }
}

void lino_salir(void) {
    /* Nada persistente que guardar todavía; las notificaciones se guardan al
       crearlas o quitarlas. */
}

int lino_codigo_salida(void) { return codigo_salida; }

void lino_crear(void (*al_salir)(lv_event_t *)) {
    cb_salir = al_salir;
    codigo_salida = 0;
    W = kp_ancho();
    H = kp_alto();
    es_demo = getenv("LINO_DEMO") != NULL;
    if (es_demo) {
        const char *e = getenv("LINO_DEMO_ESTADO");
        est_wifi = 1; est_bat = 94; est_brillo = 2;
        if (e) sscanf(e, "%d %d %d", &est_wifi, &est_bat, &est_brillo);
        if (est_brillo < 0) est_brillo = 0;
        if (est_brillo > 4) est_brillo = 4;
    } else {
        estado_leer();
    }
    notis_leer();
    cargar_fuentes();
    lv_obj_t *scr = lv_screen_active();
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, BLANCO, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    construir_inicio();
    lv_timer_create(reloj_tick, 20000, NULL);
}
