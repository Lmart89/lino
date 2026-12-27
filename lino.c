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
#include "lino_datos.h"
#include "lino_lanzadores.h"
#include "lino_apps.h"
#include "lino_fondos.h"
#include "lino_teclado.h"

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
static void fondo_actualizar_raiz(void);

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

static int est_wifi = -1, est_bat = -1, est_cargando = 0, est_brillo = 12;
static int brillo_anterior = 12;

/* flIntensity del Kindle va de 0 a 24: el panel ofrece todos los valores. */
static const char *brillo_texto(int v) {
    if (v <= 0) return "Apagada";
    if (v <= 5) return "Muy baja";
    if (v <= 10) return "Baja";
    if (v <= 15) return "Media";
    if (v <= 20) return "Alta";
    return "Máxima";
}

static void brillo_etiqueta(char *b, size_t n, int v) {
    snprintf(b, n, "%d/24 · %s", v, brillo_texto(v));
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
        if (fl >= 0) {
            if (fl > 24) fl = 24;
            est_brillo = fl;
            if (fl > 0) brillo_anterior = fl;
        }
    }
    pclose(p);
}

static void aplicar_brillo(int nivel) {
    if (nivel < 0) nivel = 0;
    if (nivel > 24) nivel = 24;
    est_brillo = nivel;
    if (nivel > 0) brillo_anterior = nivel;
    if (!es_demo) {
        char cmd[128];
        snprintf(cmd, sizeof cmd, "lipc-set-prop com.lab126.powerd flIntensity %d >/dev/null 2>&1",
                 nivel);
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

/* Actualizar Lino desde GitHub (página y estado de la descarga) */
static lv_obj_t *act_msg, *act_btn, *act_btn_lbl, *act_btn2, *act_btn2_lbl;
static lv_timer_t *act_timer;
static int act_estado;
static char act_remota[32], act_texto[240];

static void act_olvidar(void) {
    if (act_timer) { lv_timer_delete(act_timer); act_timer = NULL; }
    act_msg = act_btn = act_btn_lbl = act_btn2 = act_btn2_lbl = NULL;
}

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
        char bl[48];
        brillo_etiqueta(bl, sizeof bl, est_brillo);
        lv_label_set_text(p_luz_s, bl);
    }
    if (p_slider) {
        if (lv_slider_get_value(p_slider) != est_brillo)
            lv_slider_set_value(p_slider, est_brillo, LV_ANIM_OFF);
        brillo_etiqueta(b, sizeof b, est_brillo);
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
    if (est_brillo == 0) aplicar_brillo(brillo_anterior > 0 ? brillo_anterior : 12);
    else aplicar_brillo(0);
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
        char bl[48];
        brillo_etiqueta(bl, sizeof bl, v);
        lv_label_set_text(p_luz_s, bl);
    }
    char b[48];
    brillo_etiqueta(b, sizeof b, v);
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
    if (v > 24) v = 24;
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
    char luz_sub[48];
    brillo_etiqueta(luz_sub, sizeof luz_sub, est_brillo);
    panel_tile(panel, U(546), U(120), &li_sun, "Luz", luz_sub, al_brillo_tile,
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

    /* Brillo: todo el rango 0..24 del frontlight, con pasos de 1. */
    lv_obj_t *br = caja(panel);
    lv_obj_set_pos(br, U(48), U(456));
    lv_obj_set_size(br, U(976), U(132));
    lv_obj_set_style_bg_opa(br, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(br, NUBE, 0);
    lv_obj_set_style_radius(br, U(30), 0);
    texto_en(br, f_peq, "Brillo", U(30), U(18), TINTA);
    char bs[48];
    brillo_etiqueta(bs, sizeof bs, est_brillo);
    p_brillo_lbl = texto_en(br, f_texto, bs, 0, U(20), GRIS);
    lv_obj_align(p_brillo_lbl, LV_ALIGN_TOP_RIGHT, -U(30), U(20));
    p_slider = lv_slider_create(br);
    lv_obj_remove_style_all(p_slider);
    lv_obj_set_size(p_slider, U(760), U(18));
    lv_obj_set_pos(p_slider, U(96), U(80));
    lv_obj_set_ext_click_area(p_slider, U(34));
    lv_slider_set_range(p_slider, 0, 24);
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
    if (pagina_tipo == 3 || pagina_tipo == 4 || pagina_tipo == 5) { lino_abrir_ajustes(); return; }
    act_olvidar();
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    pagina_tipo = 0;
    aj_wifi_val = aj_brillo_val = NULL;
    kp_limpiar();
}

static lv_obj_t *pagina_crear(const char *titulo, int tipo) {
    act_olvidar();
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    /* Las etiquetas de estado de Ajustes dejan de existir con su página. Si no
       se limpian, el temporizador de 20 s intenta actualizarlas ya liberadas. */
    aj_wifi_val = aj_brillo_val = NULL;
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
static void al_ajuste_brillo(lv_event_t *e) { (void)e; aplicar_brillo((est_brillo + 1) % 25); if (pagina_tipo == 1) lino_abrir_ajustes(); }
static void al_ajuste_acerca(lv_event_t *e) { (void)e; lino_abrir_acerca(); }
static void al_ajuste_actualizar(lv_event_t *e) { (void)e; lino_abrir_actualizar(); }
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

/* ------------------------------------------------------------------ */
/* Selector de fondos personalizados (Inicio/Agenda y reposo)          */
/* ------------------------------------------------------------------ */

static char fondo_selector_tipo[12];

static void fondo_volver_ajustes_async(void *p) {
    (void)p;
    lino_abrir_ajustes();
}

static void fondo_elegir_cb(lv_event_t *e) {
    LinoFondo *f = lv_event_get_user_data(e);
    if (f) lino_fondo_elegir(f->tipo, f->archivo);
    else lino_fondo_elegir(fondo_selector_tipo, "");
    if (strcmp(fondo_selector_tipo, "inicio") == 0) fondo_actualizar_raiz();
    /* El selector vive en un contenedor desplazable y el toque acaba de
       pulsarlo: reconstruir la página dentro del propio evento dejaría
       punteros vivos de LVGL al contenedor borrado. Se difiere al siguiente
       ciclo del bucle de eventos. */
    lv_async_call(fondo_volver_ajustes_async, NULL);
}

void lino_abrir_fondos(const char *tipo) {
    lino_cerrar_cajon();
    int es_reposo = (tipo && strcmp(tipo, "reposo") == 0);
    snprintf(fondo_selector_tipo, sizeof fondo_selector_tipo, "%s", es_reposo ? "reposo" : "inicio");
    pagina_crear(es_reposo ? "Imagen de reposo" : "Fondo de pantalla", 3);
    lv_obj_t *pg = pagina;
    const char *sel = lino_fondo_elegido(fondo_selector_tipo);
    int sin_imagen = (!sel || !*sel);

    /* Primera opción: quitar el fondo. */
    lv_obj_t *ning = caja_clic(pg);
    lv_obj_set_pos(ning, U(48), U(116));
    lv_obj_set_size(ning, U(976), U(72));
    lv_obj_set_style_bg_opa(ning, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ning, sin_imagen ? TINTA : NUBE, 0);
    lv_obj_set_style_bg_color(ning, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(ning, U(24), 0);
    pulsable(ning, fondo_elegir_cb, NULL);
    lv_obj_t *ln = texto(ning, f_app, es_reposo ? "Sin imagen de reposo" : "Sin imagen de fondo");
    lv_obj_set_style_text_color(ln, sin_imagen ? BLANCO : TINTA, 0);
    lv_obj_set_pos(ln, U(28), U(20));

    lv_obj_t *lista = caja(pg);
    lv_obj_set_pos(lista, 0, U(212));
    lv_obj_set_size(lista, W, H - U(212));
    lv_obj_add_flag(lista, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(lista, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(lista, LV_SCROLLBAR_MODE_OFF);

    int colw = (W - U(96)) / 3;
    int n = 0;
    for (int i = 0; i < lino_fondos_total(); i++) {
        LinoFondo *f = lino_fondo(i);
        if (!f || strcmp(f->tipo, fondo_selector_tipo) != 0) continue;
        int col = n % 3;
        int row = n / 3;
        int cx = U(48) + colw / 2 + col * colw;
        int y = row * U(392);
        int elegido = (sel && strcmp(sel, f->archivo) == 0);
        /* Toda la tarjeta (marco + nombre) es pulsable. */
        lv_obj_t *hit = caja_clic(lista);
        lv_obj_set_pos(hit, cx - U(150), y);
        lv_obj_set_size(hit, U(300), U(372));
        pulsable(hit, fondo_elegir_cb, f);
        lv_obj_t *c = caja(hit);
        lv_obj_set_pos(c, U(30), 0);
        lv_obj_set_size(c, U(240), U(324));
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, BLANCO, 0);
        lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_radius(c, U(14), 0);
        lv_obj_set_style_border_width(c, elegido ? U(5) : U(1), 0);
        lv_obj_set_style_border_color(c, elegido ? TINTA : LINEA, 0);
        lv_obj_set_style_clip_corner(c, true, 0);
        const lv_image_dsc_t *d = lino_fondo_miniatura(f);
        if (d) {
            lv_obj_t *im = lv_image_create(c);
            lv_image_set_src(im, d);
            lv_image_set_pivot(im, f->mini_ancho / 2, f->mini_alto / 2);
            lv_image_set_scale(im, (uint32_t)(256 * U(240) / f->mini_ancho));
            lv_obj_center(im);
        }
        lv_obj_t *l = texto(hit, f_texto, f->nombre);
        lv_obj_set_width(l, U(300));
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(f_texto));
        lv_obj_set_pos(l, 0, U(334));
        n++;
    }
    if (n == 0) {
        char aviso[320];
        snprintf(aviso, sizeof aviso,
                 "No hay imágenes todavía.\nAñade PNG o JPG en %s y reinicia Lino.",
                 es_reposo ? "/mnt/us/lino/fondos/reposo/" : "/mnt/us/lino/fondos/");
        lv_obj_t *l = texto_en(lista, f_texto, aviso, U(56), U(16), GRIS);
        lv_obj_set_width(l, U(960));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    }
    kp_limpiar();
}

static void fondo_abrir_async(void *p) { lino_abrir_fondos((const char *)p); }
static void al_ajuste_fondo(lv_event_t *e) { (void)e; lv_async_call(fondo_abrir_async, "inicio"); }
static void al_ajuste_reposo(lv_event_t *e) { (void)e; lv_async_call(fondo_abrir_async, "reposo"); }
static void cajon_addon_cb(lv_event_t *e);
static void al_ajuste_apps(lv_event_t *e) { (void)e; lino_abrir_apps(); }

void lino_abrir_ajustes(void) {
    lino_cerrar_cajon();
    if (panel) { lv_obj_delete(panel); panel = NULL; panel_hora = panel_fecha = NULL; }
    pagina_crear("Ajustes", 1);
    int y = U(136);
    aj_wifi_val = pagina_fila(pagina, y, &li_wifi, "Wi-Fi",
                              est_wifi == 1 ? "Conectado" : est_wifi == 0 ? "Desconectado" : "Sin conexión",
                              al_ajuste_wifi);
    y += U(128);
    char bl[48];
    brillo_etiqueta(bl, sizeof bl, est_brillo);
    aj_brillo_val = pagina_fila(pagina, y, &li_sun, "Brillo", bl, al_ajuste_brillo);
    y += U(128);
    char vf[64];
    const char *sf = lino_fondo_elegido("inicio");
    if (!sf || !*sf) snprintf(vf, sizeof vf, "Ninguno");
    else if (!lino_fondo_buscar("inicio", sf)) snprintf(vf, sizeof vf, "No disponible");
    else snprintf(vf, sizeof vf, "%.26s", sf);
    pagina_fila(pagina, y, &li_fondo, "Fondo de pantalla", vf, al_ajuste_fondo);
    y += U(128);
    sf = lino_fondo_elegido("reposo");
    if (!sf || !*sf) snprintf(vf, sizeof vf, "Ninguno");
    else if (!lino_fondo_buscar("reposo", sf)) snprintf(vf, sizeof vf, "No disponible");
    else snprintf(vf, sizeof vf, "%.26s", sf);
    pagina_fila(pagina, y, &li_moon, "Imagen de reposo", vf, al_ajuste_reposo);
    y += U(128);
    int na = lino_apps_total();
    char ca[48];
    if (na <= 0) snprintf(ca, sizeof ca, "Ninguna");
    else snprintf(ca, sizeof ca, "%d app%s", na, na == 1 ? "" : "s");
    pagina_fila(pagina, y, &li_apps, "Aplicaciones", ca, al_ajuste_apps);
    y += U(128);
    pagina_fila(pagina, y, &li_info, "Acerca de Lino", "Lino " LINO_VERSION, al_ajuste_acerca);
    y += U(128);
    pagina_fila(pagina, y, &li_refresh, "Actualizar Lino", "Buscar", al_ajuste_actualizar);
    y += U(128);
    pagina_fila(pagina, y, &li_refresh, "Actualizar pantalla", NULL, al_ajuste_refrescar);
    y += U(128);
    pagina_fila(pagina, y, &li_home, "Salir a la biblioteca", NULL, al_ajuste_salir);
    lv_obj_t *pie = texto_en(pagina, f_texto, "Lino " LINO_VERSION "  ·  interfaz nativa para Kindle",
                             0, 0, GRIS_2);
    lv_obj_align(pie, LV_ALIGN_BOTTOM_MID, 0, -U(34));
    kp_limpiar();
}

void lino_abrir_apps(void) {
    lino_cerrar_cajon();
    pagina_crear("Aplicaciones", 4);
    lv_obj_t *pg = pagina;
    int n = lino_apps_total();
    char subtitulo[80];
    snprintf(subtitulo, sizeof subtitulo, "%d add-on%s · /mnt/us/lino/apps",
             n, n == 1 ? "" : "s");
    texto_en(pg, f_texto, subtitulo, U(52), U(108), GRIS_2);

    lv_obj_t *lista = caja(pg);
    lv_obj_set_pos(lista, 0, U(160));
    lv_obj_set_size(lista, W, H - U(160));
    lv_obj_add_flag(lista, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(lista, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(lista, LV_SCROLLBAR_MODE_OFF);

    if (n == 0) {
        lv_obj_t *msg = texto_en(lista, f_cuerpo,
            "No hay add-ons instalados.\nCopia una carpeta con lino-app.tsv, exec e icon.png en /mnt/us/lino/apps y reinicia Lino.",
            U(52), U(30), GRIS);
        lv_obj_set_width(msg, U(968));
        lv_label_set_long_mode(msg, LV_LABEL_LONG_MODE_WRAP);
    }
    for (int i = 0; i < n; i++) {
        LinoMiniApp *app = lino_app(i);
        if (!app) continue;
        lv_obj_t *c = caja_clic(lista);
        lv_obj_set_pos(c, U(48), U(20) + i * U(164));
        lv_obj_set_size(c, U(976), U(148));
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, BLANCO, 0);
        lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
        lv_obj_set_style_radius(c, U(26), 0);
        pulsable(c, cajon_addon_cb, app);
        lv_obj_t *im = imagen(c, &app->imagen_mini, TINTA);
        lv_obj_align(im, LV_ALIGN_LEFT_MID, U(26), 0);
        texto_en(c, f_app, app->nombre, U(108), U(24), TINTA);
        lv_obj_t *ver = texto_en(c, f_texto, app->version, 0, U(30), GRIS);
        lv_obj_align(ver, LV_ALIGN_TOP_RIGHT, -U(28), 0);
        const char *res = app->resumen[0] ? app->resumen : "Add-on de Lino";
        lv_obj_t *rs = texto_en(c, f_texto, res, U(108), U(68), GRIS);
        lv_obj_set_width(rs, U(810));
        lv_label_set_long_mode(rs, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(rs, lv_font_get_line_height(f_texto));
        texto_en(c, f_micro, "Toca para abrir", U(108), U(106), GRIS_2);
    }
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
/* Actualizar Lino desde GitHub                                        */
/* ------------------------------------------------------------------ */
/* La interfaz solo lanza lino_actualizar.py y lee data/actualizar/estado.tsv
   cada 350 ms. El script consulta GitHub, descarga y reemplaza los archivos;
   la interfaz nunca toca la red. */

#define RUTA_ACT_ESTADO "/mnt/us/lino/data/actualizar/estado.tsv"
#define RUTA_ACT_SCRIPT "/mnt/us/lino/lino_actualizar.py"

enum { ACT_NADA, ACT_BUSCANDO, ACT_AL_DIA, ACT_DISPONIBLE, ACT_ERROR, ACT_TRABAJO, ACT_INSTALADO };

static const char *act_ruta_estado(void) {
    const char *e = getenv("LINO_ACTUALIZAR_ESTADO");
    return e ? e : RUTA_ACT_ESTADO;
}

static void act_pintar(void) {
    if (!act_msg) return;
    lv_label_set_text(act_msg, act_texto);
    int principal = 0, segundo = 0;
    switch (act_estado) {
    case ACT_BUSCANDO: case ACT_TRABAJO: break;   /* sin botones mientras trabaja */
    case ACT_DISPONIBLE: principal = 1; segundo = 1; break;
    case ACT_INSTALADO: principal = 2; break;
    default: principal = 0; break;
    }
    if (!principal) {
        lv_obj_add_flag(act_btn, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(act_btn, LV_OBJ_FLAG_HIDDEN);
        const char *etq = principal == 2 ? "Reiniciar Lino" :
                          principal == 1 ? "Instalar Lino" : "Buscar actualización";
        char b[80];
        if (principal == 1 && act_remota[0]) {
            snprintf(b, sizeof b, "Instalar Lino %s", act_remota);
            etq = b;
        }
        lv_label_set_text(act_btn_lbl, etq);
        lv_obj_center(act_btn_lbl);
    }
    if (segundo) lv_obj_remove_flag(act_btn2, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(act_btn2, LV_OBJ_FLAG_HIDDEN);
}

static void act_leer(void) {
    FILE *f = fopen(act_ruta_estado(), "r");
    if (!f) return;
    char linea[320], est[24] = "", ver[32] = "", txt[240] = "";
    while (fgets(linea, sizeof linea, f)) {
        linea[strcspn(linea, "\r\n")] = 0;
        char *tab = strchr(linea, '\t');
        if (!tab) continue;
        *tab++ = 0;
        if (!strcmp(linea, "estado")) snprintf(est, sizeof est, "%s", tab);
        else if (!strcmp(linea, "version")) snprintf(ver, sizeof ver, "%s", tab);
        else if (!strcmp(linea, "texto")) snprintf(txt, sizeof txt, "%s", tab);
    }
    fclose(f);
    if (!est[0] || !txt[0]) return;
    int n = ACT_TRABAJO;
    if (!strcmp(est, "buscando")) n = ACT_BUSCANDO;
    else if (!strcmp(est, "al_dia")) n = ACT_AL_DIA;
    else if (!strcmp(est, "disponible")) n = ACT_DISPONIBLE;
    else if (!strcmp(est, "error")) n = ACT_ERROR;
    else if (!strcmp(est, "instalado")) n = ACT_INSTALADO;
    if (n != act_estado || strcmp(txt, act_texto) != 0 || strcmp(ver, act_remota) != 0) {
        act_estado = n;
        snprintf(act_texto, sizeof act_texto, "%s", txt);
        snprintf(act_remota, sizeof act_remota, "%s", ver);
        act_pintar();
    }
}

static void act_tick(lv_timer_t *t) {
    (void)t;
    if (act_msg) act_leer();
}

static void act_lanzar(const char *accion) {
    if (es_demo) return;
    unlink(act_ruta_estado());
    act_estado = ACT_BUSCANDO;
    snprintf(act_texto, sizeof act_texto, "%s", strcmp(accion, "instalar") == 0 ?
             "Descargando e instalando la versión nueva…" : "Buscando en GitHub…");
    act_pintar();
    char cmd[512];
    snprintf(cmd, sizeof cmd, "/usr/bin/python3 '%s' %s '%s' >/dev/null 2>&1 &",
             RUTA_ACT_SCRIPT, accion, LINO_VERSION);
    system(cmd);
}

static void act_btn_cb(lv_event_t *e) {
    (void)e;
    if (act_estado == ACT_DISPONIBLE) act_lanzar("instalar");
    else if (act_estado == ACT_INSTALADO) { codigo_salida = 43; cb_salir(NULL); }
    else if (act_estado == ACT_NADA || act_estado == ACT_AL_DIA || act_estado == ACT_ERROR) act_lanzar("buscar");
}
static void act_btn2_cb(lv_event_t *e) { (void)e; act_lanzar("buscar"); }

void lino_abrir_actualizar(void) {
    lino_cerrar_cajon();
    pagina_crear("Actualizar Lino", 5);
    lv_obj_t *ver = texto_en(pagina, f_pag_tit, "Lino " LINO_VERSION, 0, 0, TINTA);
    lv_obj_align(ver, LV_ALIGN_TOP_MID, 0, U(150));
    lv_obj_t *sub = texto_en(pagina, f_cuerpo, "Busca versiones nuevas en github.com/Lmart89/lino",
                             0, 0, GRIS);
    lv_obj_set_width(sub, U(900));
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, U(250));
    lv_obj_t *card = caja(pagina);
    lv_obj_set_size(card, U(976), U(300));
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, U(350));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, NUBE, 0);
    lv_obj_set_style_radius(card, U(32), 0);
    act_msg = texto_en(card, f_cuerpo, "", U(44), U(44), TINTA);
    lv_obj_set_width(act_msg, U(888));
    lv_label_set_long_mode(act_msg, LV_LABEL_LONG_MODE_WRAP);

    act_btn = caja_clic(pagina);
    lv_obj_set_size(act_btn, U(440), U(76));
    lv_obj_align(act_btn, LV_ALIGN_BOTTOM_MID, 0, -U(54));
    lv_obj_set_style_bg_opa(act_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(act_btn, TINTA, 0);
    lv_obj_set_style_radius(act_btn, LV_RADIUS_CIRCLE, 0);
    pulsable(act_btn, act_btn_cb, NULL);
    act_btn_lbl = texto(act_btn, f_app, "Buscar actualización");
    lv_obj_set_style_text_color(act_btn_lbl, BLANCO, 0);
    lv_obj_center(act_btn_lbl);

    act_btn2 = caja_clic(pagina);
    lv_obj_set_size(act_btn2, U(440), U(72));
    lv_obj_align(act_btn2, LV_ALIGN_BOTTOM_MID, 0, -U(152));
    lv_obj_set_style_bg_opa(act_btn2, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(act_btn2, NUBE, 0);
    lv_obj_set_style_radius(act_btn2, LV_RADIUS_CIRCLE, 0);
    pulsable(act_btn2, act_btn2_cb, NULL);
    act_btn2_lbl = texto(act_btn2, f_app, "Buscar de nuevo");
    lv_obj_center(act_btn2_lbl);

    act_estado = ACT_NADA;
    snprintf(act_texto, sizeof act_texto, "Toca «Buscar actualización» para revisar GitHub.");
    act_remota[0] = 0;
    act_leer();
    /* Un «instalado» de la versión que ya está en marcha es del arranque anterior. */
    if (act_estado == ACT_INSTALADO && strcmp(act_remota, LINO_VERSION) == 0) {
        unlink(act_ruta_estado());
        act_estado = ACT_NADA;
        snprintf(act_texto, sizeof act_texto, "Toca «Buscar actualización» para revisar GitHub.");
    }
    act_pintar();
    act_timer = lv_timer_create(act_tick, 350, NULL);
    kp_limpiar();
}

/* ------------------------------------------------------------------ */
/* Calendario: datos, widget, app y diálogo                            */
/* ------------------------------------------------------------------ */

static int cal_variante;
static int cal_vista_a, cal_vista_m;
static int cal_sel_a, cal_sel_m, cal_sel_d;
static int cal_sem_a[7], cal_sem_m[7], cal_sem_d[7];
static lv_obj_t *cal_widget, *cal_app, *cal_editar, *cal_dialogo;
static lv_obj_t *cal_dlg_ta, *cal_dlg_hora_lbl, *cal_dlg_kb;
static int cal_dlg_hora;

static void calendario_refrescar(void);
static void cal_app_mostrar(void);
static void cal_app_abrir(void);
static void cal_dialogo_abrir(void);
static void cal_organizar_abrir(void);
static void cal_editar_dibujar(void);
static void cal_editar_cerrar(void);
static void cal_editar_listo_cb(lv_event_t *e);
static void calendario_widget_crear(lv_obj_t *p);
static void calendario_widget_dibujar(void);

static const char *CAL_MESES[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                                  "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
static const char *CAL_MESES_CORTOS[] = {"ene", "feb", "mar", "abr", "may", "jun", "jul",
                                         "ago", "sep", "oct", "nov", "dic"};
static const char *CAL_DIAS[] = {"lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo"};

static int cal_bisiesto(int a) { return (a % 4 == 0 && a % 100 != 0) || a % 400 == 0; }

static int cal_dias_mes(int a, int m) {
    static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 31;
    if (m == 2 && cal_bisiesto(a)) return 29;
    return d[m - 1];
}

/* 0 = lunes ... 6 = domingo. */
static int cal_dia_semana(int anio, int mes, int dia) {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = anio;
    if (mes < 3) y--;
    int w = (y + y / 4 - y / 100 + y / 400 + t[mes - 1] + dia) % 7;   /* 0 = domingo */
    if (w < 0) w += 7;
    return (w + 6) % 7;
}

static void cal_hoy(int *a, int *m, int *d) {
    time_t s = time(NULL);
    struct tm tm;
    localtime_r(&s, &tm);
    *a = tm.tm_year + 1900; *m = tm.tm_mon + 1; *d = tm.tm_mday;
}

static void cal_sumar_dias(int *a, int *m, int *d, int delta) {
    while (delta > 0) {
        (*d)++;
        if (*d > cal_dias_mes(*a, *m)) {
            *d = 1; (*m)++;
            if (*m > 12) { *m = 1; (*a)++; }
        }
        delta--;
    }
    while (delta < 0) {
        (*d)--;
        if (*d < 1) {
            (*m)--;
            if (*m < 1) { *m = 12; (*a)--; }
            *d = cal_dias_mes(*a, *m);
        }
        delta++;
    }
}

static void cal_iso(char *b, size_t n, int a, int m, int d) {
    snprintf(b, n, "%04d-%02d-%02d", a, m, d);
}

static void cal_capitalizar(char *s) {
    if (s && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
}

static void cal_mes_titulo(char *b, size_t n, int a, int m) {
    snprintf(b, n, "%s %d", CAL_MESES[m - 1], a);
    cal_capitalizar(b);
}

static void cal_fecha_corta(char *b, size_t n, int m, int d) {
    snprintf(b, n, "%d %s", d, CAL_MESES_CORTOS[m - 1]);
}

static void cal_fecha_larga(char *b, size_t n, int a, int m, int d) {
    snprintf(b, n, "%s, %d de %s", CAL_DIAS[cal_dia_semana(a, m, d)], d, CAL_MESES[m - 1]);
}

static int cal_eventos_fecha(int a, int m, int d, int *ids, int max) {
    char iso[12];
    cal_iso(iso, sizeof iso, a, m, d);
    int total = 0, n = lino_eventos_total();
    for (int i = 0; i < n; i++) {
        const LinoEvento *e = lino_evento(i);
        if (e && strcmp(e->fecha, iso) == 0) {
            if (ids && total < max) ids[total] = i;
            total++;
        }
    }
    return total;
}

static void calendario_iniciar_estado(void) {
    cal_variante = lino_calendario_variante();
    if (cal_variante < 0 || cal_variante > 2) cal_variante = 2;
    int a, m, d;
    cal_hoy(&a, &m, &d);
    cal_vista_a = cal_sel_a = a;
    cal_vista_m = cal_sel_m = m;
    cal_sel_d = d;
    cal_widget = NULL;
}

static void cal_dia_cb(lv_event_t *e) {
    int d = (int)(intptr_t)lv_event_get_user_data(e);
    cal_sel_a = cal_vista_a; cal_sel_m = cal_vista_m; cal_sel_d = d;
    calendario_refrescar();
}

static void cal_semana_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i > 6) return;
    cal_sel_a = cal_sem_a[i]; cal_sel_m = cal_sem_m[i]; cal_sel_d = cal_sem_d[i];
    cal_vista_a = cal_sel_a; cal_vista_m = cal_sel_m;
    calendario_refrescar();
}

static void cal_mover_mes(int delta) {
    int a = cal_vista_a, m = cal_vista_m + delta;
    while (m < 1) { m += 12; a--; }
    while (m > 12) { m -= 12; a++; }
    cal_vista_a = a; cal_vista_m = m;
    int ha, hm, hd;
    cal_hoy(&ha, &hm, &hd);
    cal_sel_a = a; cal_sel_m = m;
    cal_sel_d = (a == ha && m == hm) ? hd : 1;
}

static void cal_mes_cb(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    cal_mover_mes(delta);
    calendario_refrescar();
}

static void cal_hoy_cb(lv_event_t *e) {
    (void)e;
    int a, m, d;
    cal_hoy(&a, &m, &d);
    cal_vista_a = cal_sel_a = a; cal_vista_m = cal_sel_m = m; cal_sel_d = d;
    calendario_refrescar();
}

static void cal_widget_abrir_cb(lv_event_t *e) { (void)e; cal_app_abrir(); }
static void cal_widget_agregar_cb(lv_event_t *e) { (void)e; cal_dialogo_abrir(); }
static void cal_app_agregar_cb(lv_event_t *e) { (void)e; cal_dialogo_abrir(); }
static void cal_app_cerrar_cb(lv_event_t *e) {
    (void)e;
    if (cal_app) { lv_obj_delete(cal_app); cal_app = NULL; }
    kp_limpiar();
}
static void cal_evento_borrar_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    lino_evento_borrar(i);
    calendario_refrescar();
}

static lv_obj_t *cal_boton_redondo(lv_obj_t *p, int x, int y, int d, const char *g,
                                   lv_event_cb_t cb, void *dato) {
    lv_obj_t *b = caja_clic(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, d, d);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, NUBE, 0);
    lv_obj_set_style_bg_color(b, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    pulsable(b, cb, dato);
    lv_obj_t *l = texto(b, f_tarj_tit, g);
    lv_obj_center(l);
    return b;
}

static void cal_dibujar_semana_cab(lv_obj_t *p, int x0, int y0, int ancho, const lv_font_t *font,
                                   lv_color_t color) {
    static const char *letras[] = {"L", "M", "X", "J", "V", "S", "D"};
    int cw = ancho / 7;
    for (int i = 0; i < 7; i++) {
        lv_obj_t *l = texto(p, font, letras[i]);
        lv_obj_set_width(l, cw);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(l, color, 0);
        lv_obj_set_pos(l, x0 + i * cw, y0);
    }
}

static void cal_pintar_dia(lv_obj_t *c, int cw, int row_h, int diam, int numero, int seleccionado,
                           int con_evento, const lv_font_t *font, lv_color_t color) {
    int ccx = cw / 2;
    int ccy = row_h / 2 - U(4);
    if (seleccionado) {
        lv_obj_t *cir = caja(c);
        lv_obj_set_pos(cir, ccx - diam / 2, ccy - diam / 2);
        lv_obj_set_size(cir, diam, diam);
        lv_obj_set_style_bg_opa(cir, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cir, TINTA, 0);
        lv_obj_set_style_radius(cir, LV_RADIUS_CIRCLE, 0);
    }
    char b[8];
    snprintf(b, sizeof b, "%d", numero);
    lv_obj_t *l = texto(c, font, b);
    lv_obj_set_width(l, cw);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(l, seleccionado ? BLANCO : color, 0);
    lv_obj_set_pos(l, 0, ccy - lv_font_get_line_height(font) / 2 - U(2));
    if (con_evento) {
        lv_obj_t *dot = caja(c);
        lv_obj_set_size(dot, U(8), U(8));
        lv_obj_set_pos(dot, ccx - U(4), ccy + (seleccionado ? diam / 2 - U(11) : U(18)));
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dot, seleccionado ? BLANCO : TINTA, 0);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    }
}

static int cal_dibujar_mes(lv_obj_t *p, int x0, int y0, int ancho, int row_h, int diam,
                           const lv_font_t *font, lv_color_t color) {
    int primero = cal_dia_semana(cal_vista_a, cal_vista_m, 1);
    int nd = cal_dias_mes(cal_vista_a, cal_vista_m);
    int cw = ancho / 7;
    int nrows = (primero + nd + 6) / 7;
    for (int d = 1; d <= nd; d++) {
        int idx = primero + d - 1, col = idx % 7, row = idx / 7;
        lv_obj_t *c = caja_clic(p);
        lv_obj_set_pos(c, x0 + col * cw, y0 + row * row_h);
        lv_obj_set_size(c, cw, row_h);
        pulsable(c, cal_dia_cb, (void *)(intptr_t)d);
        int sel = (cal_vista_a == cal_sel_a && cal_vista_m == cal_sel_m && cal_sel_d == d);
        cal_pintar_dia(c, cw, row_h, diam, d, sel, cal_eventos_fecha(cal_vista_a, cal_vista_m, d, NULL, 0) > 0,
                       font, color);
    }
    return y0 + nrows * row_h;
}

static void cal_dibujar_semana(lv_obj_t *p, int x0, int y0, int ancho, int row_h, int diam,
                               const lv_font_t *font) {
    int a = cal_sel_a, m = cal_sel_m, d = cal_sel_d;
    int wd = cal_dia_semana(a, m, d);
    cal_sumar_dias(&a, &m, &d, -wd);
    int cw = ancho / 7;
    for (int i = 0; i < 7; i++) {
        cal_sem_a[i] = a; cal_sem_m[i] = m; cal_sem_d[i] = d;
        lv_obj_t *c = caja_clic(p);
        lv_obj_set_pos(c, x0 + i * cw, y0);
        lv_obj_set_size(c, cw, row_h);
        pulsable(c, cal_semana_cb, (void *)(intptr_t)i);
        int sel = (a == cal_sel_a && m == cal_sel_m && d == cal_sel_d);
        cal_pintar_dia(c, cw, row_h, diam, d, sel, cal_eventos_fecha(a, m, d, NULL, 0) > 0, font, TINTA);
        cal_sumar_dias(&a, &m, &d, 1);
    }
}

static void cal_cabecera_mes(lv_obj_t *p) {
    char mes[64];
    cal_mes_titulo(mes, sizeof mes, cal_vista_a, cal_vista_m);
    texto_en(p, f_tarj_tit, mes, U(28), U(16), TINTA);
    cal_boton_redondo(p, U(548), U(14), U(56), "‹", cal_mes_cb, (void *)(intptr_t)-1);
    cal_boton_redondo(p, U(616), U(14), U(56), "›", cal_mes_cb, (void *)(intptr_t)1);
    lv_obj_t *hoy = texto(p, f_app, "Hoy");
    lv_obj_set_width(hoy, U(80));
    lv_obj_set_style_text_align(hoy, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(hoy, GRIS, 0);
    lv_obj_set_pos(hoy, U(444), U(28));
    lv_obj_set_ext_click_area(hoy, U(22));
    pulsable(hoy, cal_hoy_cb, NULL);
}

static void cal_widget_grande(void) {
    lv_obj_t *p = cal_widget;
    cal_cabecera_mes(p);
    cal_dibujar_semana_cab(p, U(24), U(84), U(648), f_micro, GRIS_2);
    cal_dibujar_mes(p, U(24), U(116), U(648), U(124), U(62), f_tarj_tit, TINTA);

    lv_obj_t *lin = caja(p);
    lv_obj_set_pos(lin, U(696), U(22));
    lv_obj_set_size(lin, U(2), U(932));
    lv_obj_set_style_bg_opa(lin, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(lin, LINEA, 0);

    texto_en(p, f_micro, "AGENDA", U(716), U(24), GRIS_2);
    char corta[32];
    cal_fecha_corta(corta, sizeof corta, cal_sel_m, cal_sel_d);
    texto_en(p, f_peq, corta, U(716), U(50), TINTA);
    texto_en(p, f_micro, CAL_DIAS[cal_dia_semana(cal_sel_a, cal_sel_m, cal_sel_d)], U(716), U(88), GRIS_2);

    int ids[6];
    int total = cal_eventos_fecha(cal_sel_a, cal_sel_m, cal_sel_d, ids, 4);
    int y = U(126);
    int max = total < 4 ? total : 4;
    for (int i = 0; i < max; i++) {
        const LinoEvento *ev = lino_evento(ids[i]);
        if (!ev) continue;
        texto_en(p, f_micro, ev->hora, U(716), y, GRIS_2);
        lv_obj_t *t = texto_en(p, f_app, ev->titulo, U(716), y + U(24), TINTA);
        lv_obj_set_width(t, U(226));
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(t, lv_font_get_line_height(f_app));
        y += U(86);
    }
    if (total == 0) {
        texto_en(p, f_texto, "Sin eventos", U(716), U(132), GRIS);
        texto_en(p, f_micro, "Toca + para crear", U(716), U(164), GRIS_2);
    } else if (total > 4) {
        char b[32];
        snprintf(b, sizeof b, "+%d más", total - 4);
        texto_en(p, f_texto, b, U(716), y, GRIS_2);
    }

    lv_obj_t *add = caja_clic(p);
    lv_obj_set_pos(add, U(706), U(884));
    lv_obj_set_size(add, U(244), U(64));
    lv_obj_set_style_bg_opa(add, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(add, TINTA, 0);
    lv_obj_set_style_radius(add, LV_RADIUS_CIRCLE, 0);
    pulsable(add, cal_widget_agregar_cb, NULL);
    lv_obj_t *al = texto(add, f_app, "+ Agregar evento");
    lv_obj_set_style_text_color(al, BLANCO, 0);
    lv_obj_center(al);

    texto_en(p, f_micro, "Toca un día para ver su agenda", U(28), U(930), GRIS_2);
}

static void cal_widget_mediano(void) {
    lv_obj_t *p = cal_widget;
    cal_cabecera_mes(p);
    cal_dibujar_semana_cab(p, U(28), U(84), U(920), f_micro, GRIS_2);
    cal_dibujar_semana(p, U(28), U(114), U(920), U(104), U(56), f_peq);

    lv_obj_t *lin = caja(p);
    lv_obj_set_pos(lin, U(28), U(236));
    lv_obj_set_size(lin, U(920), U(2));
    lv_obj_set_style_bg_opa(lin, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(lin, LINEA, 0);

    char largo[80];
    cal_fecha_larga(largo, sizeof largo, cal_sel_a, cal_sel_m, cal_sel_d);
    cal_capitalizar(largo);
    texto_en(p, f_peq, largo, U(32), U(248), TINTA);

    int ids[3];
    int total = cal_eventos_fecha(cal_sel_a, cal_sel_m, cal_sel_d, ids, 2);
    int y = U(292);
    int max = total < 2 ? total : 2;
    for (int i = 0; i < max; i++) {
        const LinoEvento *ev = lino_evento(ids[i]);
        if (!ev) continue;
        texto_en(p, f_micro, ev->hora, U(32), y + U(3), GRIS_2);
        lv_obj_t *t = texto_en(p, f_app, ev->titulo, U(108), y, TINTA);
        lv_obj_set_width(t, U(560));
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(t, lv_font_get_line_height(f_app));
        y += U(48);
    }
    if (total == 0) {
        texto_en(p, f_texto, "Sin eventos", U(32), U(292), GRIS);
        texto_en(p, f_micro, "Toca + Agregar para crear uno", U(32), U(326), GRIS_2);
    } else if (total > 2) {
        char b[32];
        snprintf(b, sizeof b, "+%d más", total - 2);
        texto_en(p, f_texto, b, U(32), y, GRIS_2);
    }

    lv_obj_t *add = caja_clic(p);
    lv_obj_set_pos(add, U(708), U(394));
    lv_obj_set_size(add, U(240), U(58));
    lv_obj_set_style_bg_opa(add, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(add, TINTA, 0);
    lv_obj_set_style_radius(add, LV_RADIUS_CIRCLE, 0);
    pulsable(add, cal_widget_agregar_cb, NULL);
    lv_obj_t *al = texto(add, f_app, "+ Agregar");
    lv_obj_set_style_text_color(al, BLANCO, 0);
    lv_obj_center(al);
}

static void cal_widget_pequeno(void) {
    lv_obj_t *root = caja_clic(cal_widget);
    lv_obj_set_pos(root, 0, 0);
    lv_obj_set_size(root, U(480), U(480));
    pulsable(root, cal_widget_abrir_cb, NULL);

    int wd = cal_dia_semana(cal_sel_a, cal_sel_m, cal_sel_d);
    texto_en(root, f_micro, CAL_DIAS[wd], U(28), U(22), GRIS_2);
    char num[8];
    snprintf(num, sizeof num, "%d", cal_sel_d);
    texto_en(root, f_reloj, num, U(20), U(42), TINTA);
    texto_en(root, f_peq, CAL_MESES[cal_sel_m - 1], U(190), U(90), TINTA);
    char anio[16];
    snprintf(anio, sizeof anio, "%d", cal_sel_a);
    texto_en(root, f_texto, anio, U(190), U(128), GRIS);

    lv_obj_t *lin = caja(root);
    lv_obj_set_pos(lin, U(28), U(238));
    lv_obj_set_size(lin, U(424), U(2));
    lv_obj_set_style_bg_opa(lin, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(lin, LINEA, 0);

    texto_en(root, f_micro, "AGENDA", U(28), U(258), GRIS_2);
    int ids[3];
    int total = cal_eventos_fecha(cal_sel_a, cal_sel_m, cal_sel_d, ids, 2);
    if (total > 0) {
        const LinoEvento *ev = lino_evento(ids[0]);
        if (ev) {
            lv_obj_t *t = texto_en(root, f_titulo2, ev->titulo, U(28), U(288), TINTA);
            lv_obj_set_width(t, U(424));
            lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(t, lv_font_get_line_height(f_titulo2));
            texto_en(root, f_app, ev->hora, U(28), U(330), GRIS);
        }
        if (total > 1) {
            char b[32];
            snprintf(b, sizeof b, "y %d más", total - 1);
            texto_en(root, f_texto, b, U(28), U(368), GRIS_2);
        }
    } else {
        texto_en(root, f_titulo2, "Sin eventos", U(28), U(288), TINTA);
        texto_en(root, f_texto, "Toca para abrir el calendario", U(28), U(326), GRIS);
    }
    texto_en(root, f_micro, "Toca para abrir Calendario", U(28), U(430), GRIS_2);
}

static void calendario_widget_dibujar(void) {
    if (!cal_widget) return;
    lv_obj_clean(cal_widget);
    lv_obj_set_size(cal_widget, cal_variante == 0 ? U(480) : U(976), cal_variante == 2 ? U(976) : U(480));
    if (cal_variante == 0) cal_widget_pequeno();
    else if (cal_variante == 1) cal_widget_mediano();
    else cal_widget_grande();
}

static void calendario_widget_crear(lv_obj_t *p) {
    cal_widget = caja(p);
    lv_obj_set_pos(cal_widget, U(48), U(186));
    lv_obj_set_style_bg_opa(cal_widget, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cal_widget, BLANCO, 0);
    lv_obj_set_style_border_width(cal_widget, U(2), 0);
    lv_obj_set_style_border_color(cal_widget, LINEA, 0);
    lv_obj_set_style_radius(cal_widget, U(34), 0);
    calendario_widget_dibujar();
}

/* --- Aplicación Calendario ----------------------------------------- */

static void calendario_refrescar(void) {
    calendario_widget_dibujar();
    if (cal_app) cal_app_mostrar();
}

static void cal_app_mostrar(void) {
    if (cal_app) { lv_obj_delete(cal_app); cal_app = NULL; }
    cal_app = caja_clic(lv_layer_top());
    lv_obj_set_size(cal_app, W, H);
    lv_obj_set_style_bg_opa(cal_app, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cal_app, BLANCO, 0);

    lv_obj_t *bt = caja_clic(cal_app);
    lv_obj_set_size(bt, U(78), U(78));
    lv_obj_set_pos(bt, U(40), U(30));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, NUBE, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, cal_app_cerrar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_back, TINTA);
    lv_obj_center(bi);
    texto_en(cal_app, f_pag_tit, "Calendario", U(140), U(34), TINTA);
    lv_obj_t *hoy = texto(cal_app, f_app, "Hoy");
    lv_obj_set_style_text_color(hoy, GRIS, 0);
    lv_obj_align(hoy, LV_ALIGN_TOP_RIGHT, -U(52), U(46));
    lv_obj_set_ext_click_area(hoy, U(22));
    pulsable(hoy, cal_hoy_cb, NULL);

    char mes[64];
    cal_mes_titulo(mes, sizeof mes, cal_vista_a, cal_vista_m);
    texto_en(cal_app, f_tarj_tit, mes, U(52), U(132), TINTA);
    cal_boton_redondo(cal_app, U(880), U(128), U(64), "‹", cal_mes_cb, (void *)(intptr_t)-1);
    cal_boton_redondo(cal_app, U(952), U(128), U(64), "›", cal_mes_cb, (void *)(intptr_t)1);

    cal_dibujar_semana_cab(cal_app, U(52), U(196), U(968), f_micro, GRIS_2);
    int fin = cal_dibujar_mes(cal_app, U(52), U(236), U(968), U(110), U(62), f_tarj_tit, TINTA);

    lv_obj_t *lin = caja(cal_app);
    lv_obj_set_pos(lin, U(52), fin + U(14));
    lv_obj_set_size(lin, U(968), U(2));
    lv_obj_set_style_bg_opa(lin, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(lin, LINEA, 0);

    char largo[80];
    cal_fecha_larga(largo, sizeof largo, cal_sel_a, cal_sel_m, cal_sel_d);
    cal_capitalizar(largo);
    texto_en(cal_app, f_peq, largo, U(52), fin + U(30), TINTA);

    lv_obj_t *add = caja_clic(cal_app);
    lv_obj_set_pos(add, U(720), fin + U(22));
    lv_obj_set_size(add, U(300), U(64));
    lv_obj_set_style_bg_opa(add, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(add, TINTA, 0);
    lv_obj_set_style_radius(add, LV_RADIUS_CIRCLE, 0);
    pulsable(add, cal_app_agregar_cb, NULL);
    lv_obj_t *al = texto(add, f_app, "+ Agregar evento");
    lv_obj_set_style_text_color(al, BLANCO, 0);
    lv_obj_center(al);

    int ids[4];
    int total = cal_eventos_fecha(cal_sel_a, cal_sel_m, cal_sel_d, ids, 3);
    int y = fin + U(98);
    if (total == 0) {
        texto_en(cal_app, f_cuerpo, "Sin eventos para este día.", U(52), y + U(4), GRIS);
        texto_en(cal_app, f_texto, "Toca + Agregar evento para crear uno.", U(52), y + U(44), GRIS_2);
    }
    int max = total < 3 ? total : 3;
    for (int i = 0; i < max; i++) {
        const LinoEvento *ev = lino_evento(ids[i]);
        if (!ev) continue;
        lv_obj_t *c = caja(cal_app);
        lv_obj_set_pos(c, U(48), y);
        lv_obj_set_size(c, U(976), U(112));
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, NUBE, 0);
        lv_obj_set_style_radius(c, U(26), 0);
        texto_en(c, f_peq, ev->hora, U(24), U(36), TINTA);
        lv_obj_t *t = texto_en(c, f_app, ev->titulo, U(148), U(28), TINTA);
        lv_obj_set_width(t, U(690));
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(t, lv_font_get_line_height(f_app));
        if (ev->nota[0]) {
            lv_obj_t *nt = texto_en(c, f_texto, ev->nota, U(148), U(62), GRIS);
            lv_obj_set_width(nt, U(690));
            lv_label_set_long_mode(nt, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(nt, lv_font_get_line_height(f_texto));
        }
        lv_obj_t *x = caja_clic(c);
        lv_obj_set_size(x, U(60), U(60));
        lv_obj_align(x, LV_ALIGN_RIGHT_MID, -U(22), 0);
        lv_obj_set_style_bg_opa(x, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(x, BLANCO, 0);
        lv_obj_set_style_bg_color(x, PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_radius(x, LV_RADIUS_CIRCLE, 0);
        pulsable(x, cal_evento_borrar_cb, (void *)(intptr_t)ids[i]);
        lv_obj_t *xi = imagen(x, &li_close, TINTA);
        lv_image_set_scale(xi, 110);
        lv_obj_center(xi);
        y += U(126);
    }
    if (total > 3) {
        char b[32];
        snprintf(b, sizeof b, "+%d eventos más", total - 3);
        texto_en(cal_app, f_app, b, U(52), y, GRIS_2);
    }
    kp_limpiar();
}

static void cal_app_abrir(void) {
    if (cal_editar) cal_editar_cerrar();
    cal_vista_a = cal_sel_a;
    cal_vista_m = cal_sel_m;
    cal_app_mostrar();
}

/* --- Diálogo para agregar un evento --------------------------------- */

static void cal_dlg_actualizar_hora(void) {
    if (!cal_dlg_hora_lbl) return;
    char b[16];
    snprintf(b, sizeof b, "%02d:%02d", cal_dlg_hora / 60, cal_dlg_hora % 60);
    lv_label_set_text(cal_dlg_hora_lbl, b);
}

static void cal_dlg_hora_cb(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    cal_dlg_hora += delta;
    if (cal_dlg_hora < 0) cal_dlg_hora += 24 * 60;
    if (cal_dlg_hora >= 24 * 60) cal_dlg_hora -= 24 * 60;
    cal_dlg_actualizar_hora();
}

static void cal_dlg_cerrar(void) {
    kt_liberar();
    if (cal_dialogo) { lv_obj_delete(cal_dialogo); cal_dialogo = NULL; }
    cal_dlg_ta = NULL;
    cal_dlg_hora_lbl = NULL;
    cal_dlg_kb = NULL;
    kp_limpiar();
}

static void cal_dlg_cancelar_cb(lv_event_t *e) { (void)e; cal_dlg_cerrar(); }

static void cal_dlg_guardar_cb(lv_event_t *e) {
    (void)e;
    if (!cal_dlg_ta) return;
    const char *t = lv_textarea_get_text(cal_dlg_ta);
    if (!t || !t[0]) { avisar("Escribe un título"); return; }
    char fecha[12], hora[8];
    cal_iso(fecha, sizeof fecha, cal_sel_a, cal_sel_m, cal_sel_d);
    snprintf(hora, sizeof hora, "%02d:%02d", cal_dlg_hora / 60, cal_dlg_hora % 60);
    if (!lino_evento_agregar(fecha, hora, t, "")) { avisar("No se pudo guardar el evento"); return; }
    cal_dlg_cerrar();
    calendario_refrescar();
}

static void cal_dlg_enter_async(void *p) {
    (void)p;
    cal_dlg_guardar_cb(NULL);
}

static void cal_dlg_enter_cb(lv_event_t *e) {
    (void)e;
    /* Diferido para no destruir el teclado dentro de su propio evento. */
    lv_async_call(cal_dlg_enter_async, NULL);
}

static void cal_dialogo_abrir(void) {
    if (cal_dialogo) return;
    cal_dlg_hora = 9 * 60;
    cal_dialogo = caja_clic(lv_layer_top());
    lv_obj_set_size(cal_dialogo, W, H);
    lv_obj_set_style_bg_opa(cal_dialogo, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cal_dialogo, BLANCO, 0);

    lv_obj_t *bt = caja_clic(cal_dialogo);
    lv_obj_set_size(bt, U(78), U(78));
    lv_obj_set_pos(bt, U(40), U(30));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, NUBE, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, cal_dlg_cancelar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_close, TINTA);
    lv_obj_center(bi);
    texto_en(cal_dialogo, f_pag_tit, "Nuevo evento", U(140), U(34), TINTA);

    lv_obj_t *sv = caja_clic(cal_dialogo);
    lv_obj_set_size(sv, U(220), U(64));
    lv_obj_set_pos(sv, W - U(52) - U(220), U(32));
    lv_obj_set_style_bg_opa(sv, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sv, TINTA, 0);
    lv_obj_set_style_radius(sv, LV_RADIUS_CIRCLE, 0);
    pulsable(sv, cal_dlg_guardar_cb, NULL);
    lv_obj_t *sl = texto(sv, f_app, "Guardar");
    lv_obj_set_style_text_color(sl, BLANCO, 0);
    lv_obj_center(sl);

    char fecha_txt[96], completo[128];
    cal_fecha_larga(fecha_txt, sizeof fecha_txt, cal_sel_a, cal_sel_m, cal_sel_d);
    snprintf(completo, sizeof completo, "%s de %d", fecha_txt, cal_sel_a);
    texto_en(cal_dialogo, f_cuerpo, completo, U(52), U(140), GRIS);

    texto_en(cal_dialogo, f_micro, "TÍTULO", U(52), U(206), GRIS_2);
    cal_dlg_ta = lv_textarea_create(cal_dialogo);
    lv_obj_set_pos(cal_dlg_ta, U(52), U(236));
    lv_obj_set_size(cal_dlg_ta, U(968), U(96));
    lv_textarea_set_one_line(cal_dlg_ta, true);
    lv_textarea_set_max_length(cal_dlg_ta, LINO_TAM_TITULO - 1);
    lv_textarea_set_placeholder_text(cal_dlg_ta, "Escribe el título");
    lv_obj_set_style_bg_opa(cal_dlg_ta, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cal_dlg_ta, NUBE, 0);
    lv_obj_set_style_border_width(cal_dlg_ta, 0, 0);
    lv_obj_set_style_radius(cal_dlg_ta, U(26), 0);
    lv_obj_set_style_pad_left(cal_dlg_ta, U(24), 0);
    lv_obj_set_style_pad_right(cal_dlg_ta, U(24), 0);
    lv_obj_set_style_pad_top(cal_dlg_ta, U(20), 0);
    lv_obj_set_style_pad_bottom(cal_dlg_ta, U(20), 0);
    lv_obj_set_style_text_font(cal_dlg_ta, f_peq, 0);
    lv_obj_set_style_text_color(cal_dlg_ta, TINTA, 0);
    lv_obj_set_style_text_color(cal_dlg_ta, GRIS_2, LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_text_font(cal_dlg_ta, f_peq, LV_PART_TEXTAREA_PLACEHOLDER);

    texto_en(cal_dialogo, f_micro, "HORA", U(52), U(370), GRIS_2);
    lv_obj_t *men = caja_clic(cal_dialogo);
    lv_obj_set_pos(men, U(52), U(412));
    lv_obj_set_size(men, U(120), U(88));
    lv_obj_set_style_bg_opa(men, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(men, NUBE, 0);
    lv_obj_set_style_radius(men, U(26), 0);
    pulsable(men, cal_dlg_hora_cb, (void *)(intptr_t)-30);
    lv_obj_t *ml = texto(men, f_app, "− 30");
    lv_obj_center(ml);
    cal_dlg_hora_lbl = texto_en(cal_dialogo, f_pag_tit, "09:00", U(190), U(424), TINTA);
    lv_obj_set_width(cal_dlg_hora_lbl, U(300));
    lv_obj_set_style_text_align(cal_dlg_hora_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *mas = caja_clic(cal_dialogo);
    lv_obj_set_pos(mas, U(512), U(412));
    lv_obj_set_size(mas, U(120), U(88));
    lv_obj_set_style_bg_opa(mas, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(mas, NUBE, 0);
    lv_obj_set_style_radius(mas, U(26), 0);
    pulsable(mas, cal_dlg_hora_cb, (void *)(intptr_t)30);
    lv_obj_t *pl = texto(mas, f_app, "+ 30");
    lv_obj_center(pl);

    texto_en(cal_dialogo, f_texto, "El evento se guarda en la fecha seleccionada.", U(52), U(530), GRIS_2);

    /* Teclado general portado de BSH-LVGL (distribución Folio, botonera LVGL).
       Montserrat 28 es el respaldo para los símbolos ⇧ ⌫ ↵. */
    lv_font_t *letra_kb = (lv_font_t *)f_peq;
    lv_font_t *especial_kb = (lv_font_t *)f_app;
    if (!letra_kb->fallback) letra_kb->fallback = &lv_font_montserrat_28;
    if (!especial_kb->fallback) especial_kb->fallback = &lv_font_montserrat_28;
    cal_dlg_kb = kt_crear(cal_dialogo, letra_kb, especial_kb);
    lv_obj_align(cal_dlg_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_event_cb(cal_dlg_kb, cal_dlg_enter_cb, LV_EVENT_READY, NULL);
    kt_set_campo(cal_dlg_kb, cal_dlg_ta);
    kp_limpiar();
}

void lino_calendario_nuevo_evento(void) {
    cal_app_abrir();
    cal_dialogo_abrir();
}

/* --- Organizar: tamaño del widget de calendario --------------------- */

static void cal_variante_cb(lv_event_t *e) {
    int v = (int)(intptr_t)lv_event_get_user_data(e);
    if (v == cal_variante) return;
    cal_variante = v;
    lino_calendario_fijar_variante(v);
    calendario_widget_dibujar();
    if (cal_editar) cal_editar_dibujar();
    kp_limpiar();
}

static void cal_editar_listo_cb(lv_event_t *e) { (void)e; cal_editar_cerrar(); }

static void cal_editar_dibujar(void) {
    if (!cal_editar) return;
    lv_obj_clean(cal_editar);
    lv_obj_t *sheet = caja(cal_editar);
    lv_obj_set_pos(sheet, 0, U(1000));
    lv_obj_set_size(sheet, W, H - U(1000));
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sheet, BLANCO, 0);
    lv_obj_set_style_border_width(sheet, U(2), 0);
    lv_obj_set_style_border_color(sheet, LINEA, 0);
    lv_obj_set_style_radius(sheet, U(34), 0);

    lv_obj_t *han = caja(sheet);
    lv_obj_set_pos(han, W / 2 - U(60), U(20));
    lv_obj_set_size(han, U(120), U(8));
    lv_obj_set_style_bg_opa(han, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(han, GRIS_2, 0);
    lv_obj_set_style_radius(han, LV_RADIUS_CIRCLE, 0);

    texto_en(sheet, f_tarj_tit, "Calendario", U(56), U(46), TINTA);
    texto_en(sheet, f_texto, "Tamaño del widget", U(56), U(94), GRIS);

    const char *nombres[3] = {"Pequeño", "Mediano", "Grande"};
    const char *tamanos[3] = {"2 × 2", "4 × 2", "4 × 4"};
    for (int i = 0; i < 3; i++) {
        int x = 56 + i * 328;
        lv_obj_t *c = caja_clic(sheet);
        lv_obj_set_pos(c, U(x), U(144));
        lv_obj_set_size(c, U(300), U(156));
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, i == cal_variante ? TINTA : NUBE, 0);
        lv_obj_set_style_bg_color(c, i == cal_variante ? TINTA_2 : PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_radius(c, U(26), 0);
        pulsable(c, cal_variante_cb, (void *)(intptr_t)i);
        texto_en(c, f_titulo2, nombres[i], U(24), U(20), i == cal_variante ? BLANCO : TINTA);
        texto_en(c, f_app, tamanos[i], U(24), U(68), i == cal_variante ? lv_color_hex(0xC8C8C8) : GRIS);
        if (i == cal_variante) {
            lv_obj_t *ck = texto_en(c, f_app, "✓", 0, U(20), BLANCO);
            lv_obj_align(ck, LV_ALIGN_TOP_RIGHT, -U(24), U(20));
        }
    }

    texto_en(sheet, f_texto, "El cambio se guarda al instante.", U(56), U(330), GRIS_2);
    lv_obj_t *ok = caja_clic(sheet);
    lv_obj_set_pos(ok, U(780), U(336));
    lv_obj_set_size(ok, U(236), U(64));
    lv_obj_set_style_bg_opa(ok, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ok, TINTA, 0);
    lv_obj_set_style_radius(ok, LV_RADIUS_CIRCLE, 0);
    pulsable(ok, cal_editar_listo_cb, NULL);
    lv_obj_t *ol = texto(ok, f_app, "Listo");
    lv_obj_set_style_text_color(ol, BLANCO, 0);
    lv_obj_center(ol);
}

static void cal_editar_cerrar(void) {
    if (!cal_editar) return;
    lv_obj_delete(cal_editar);
    cal_editar = NULL;
    kp_limpiar();
}

static void cal_organizar_abrir(void) {
    if (cal_editar || cal_dialogo || cal_app) return;
    cal_editar = caja_clic(lv_layer_top());
    lv_obj_set_size(cal_editar, W, H);
    lv_obj_set_style_bg_opa(cal_editar, LV_OPA_TRANSP, 0);
    cal_editar_dibujar();
    kp_limpiar();
}

/* ------------------------------------------------------------------ */
/* Inicio tipo tableta: páginas, gestos y cajón de apps                */
/* ------------------------------------------------------------------ */

static lv_obj_t *raiz;
static lv_obj_t *lbl_reloj, *lbl_fecha, *lbl_saludo;
static lv_obj_t *btn_badge;
static lv_obj_t *hojas, *paginas[2], *puntos[2], *lbl_ayuda_pagina, *cajon;
static lv_obj_t *cajon_lista;
static int pagina_actual;
static Gesto gesto_pagina = {0, 0, 0, 0};
static lv_obj_t *fondo_img, *btn_organizar, *lbl_version_lino;

static void fondo_actualizar_raiz(void) {
    if (fondo_img) {
        lv_obj_delete(fondo_img);
        fondo_img = NULL;
    }
    if (!raiz) return;
    LinoFondo *f = lino_fondo_buscar("inicio", lino_fondo_elegido("inicio"));
    const lv_image_dsc_t *d = f ? lino_fondo_imagen(f) : NULL;
    if (!d) return;
    fondo_img = lv_image_create(raiz);
    lv_image_set_src(fondo_img, d);
    lv_image_set_pivot(fondo_img, 0, 0);
    lv_image_set_scale_x(fondo_img, (uint32_t)((int64_t)W * 256 / f->ancho));
    lv_image_set_scale_y(fondo_img, (uint32_t)((int64_t)H * 256 / f->alto));
    lv_obj_set_pos(fondo_img, 0, 0);
    lv_obj_move_to_index(fondo_img, 0);
}

static void lanzar_externa(const char *id) {
    FILE *f = fopen(RUTA_LANZAR, "w");
    if (!f) { avisar("No se puede abrir la app"); return; }
    fprintf(f, "%s\n", id);
    fclose(f);
    codigo_salida = 42;
    cb_salir(NULL);
}

static void al_abrir_biblia(lv_event_t *e) {
    (void)e;
    if (!bsh_instalado()) { avisar("Bible Study Hub no está instalado"); return; }
    lanzar_externa("bshlvgl");
}

static void al_abrir_folio(lv_event_t *e) {
    (void)e;
    struct stat st;
    if (stat("/mnt/us/folio-text-editor/start.sh", &st) != 0) {
        avisar("Folio Text Editor no está instalado");
        return;
    }
    lanzar_externa("folio");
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
static void al_calendario_cb(lv_event_t *e) { (void)e; cal_app_abrir(); }
static void al_notas_cb(lv_event_t *e) { (void)e; avisar("Notas: próxima fase"); }
static void al_calculadora_cb(lv_event_t *e) { (void)e; avisar("Calculadora: próxima fase"); }
static void al_organizar_cb(lv_event_t *e) {
    (void)e;
    if (pagina_actual == 1) cal_organizar_abrir();
    else avisar("Aún no hay widgets en Inicio");
}

/* ------------------------------------------------------------------ */
/* Accesos directos de Inicio (dock)                                   */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *id;
    const char *nombre;
    const lv_image_dsc_t *icono;
    void (*accion)(void);
    const char *dinamico;
    void (*accion_dinamica)(void);
    char app_id[40];              /* no vacío: add-on, se lanza con app:<id> */
} LinoAcceso;

static void dock_biblia(void) { al_abrir_biblia(NULL); }
static void dock_folio(void) { al_abrir_folio(NULL); }
static void dock_documentos(void) { al_salir_kindle(NULL); }
static void dock_calendario(void) { cal_app_abrir(); }
static void dock_ajustes(void) { lino_abrir_ajustes(); }
static void dock_acerca(void) { lino_abrir_acerca(); }
static void dock_din_biblia(void) { al_abrir_biblia(NULL); }
static void dock_din_folio(void) { al_abrir_folio(NULL); }
static void dock_din_documentos(void) { al_salir_kindle(NULL); }
static void dock_din_calendario(void) { lino_calendario_nuevo_evento(); }
static void dock_din_ajustes(void) { lino_abrir_ajustes(); }
static void dock_din_acerca(void) { lino_abrir_acerca(); }

static const LinoAcceso ACCESOS[] = {
    {"biblia", "Bible Study Hub", &li_biblia, dock_biblia, "Continuar lectura", dock_din_biblia},
    {"folio", "Folio Text Editor", &li_folio, dock_folio, "Abrir editor", dock_din_folio},
    {"documentos", "Documentos del Kindle", &li_documentos, dock_documentos, "Ir a la biblioteca", dock_din_documentos},
    {"calendario", "Calendario", &li_calendar, dock_calendario, "Nuevo evento de hoy", dock_din_calendario},
    {"ajustes", "Ajustes", &li_settings, dock_ajustes, "Abrir ajustes", dock_din_ajustes},
    {"acerca", "Acerca de Lino", &li_info, dock_acerca, "Ver información", dock_din_acerca},
};
#define N_ACCESOS ((int)(sizeof ACCESOS / sizeof ACCESOS[0]))

/* Accesos dinámicos para los add-ons instalados. Se reconstruyen al cargar
   lino_apps: el cajón, el dock y Reasignar comparten estas entradas. */
static LinoAcceso ACCESOS_APP[LINO_MAX_MINI_APPS];
static char ACCESOS_APP_IDS[LINO_MAX_MINI_APPS][LINO_TAM_ACCESO_ID];
static int n_accesos_app;

static void acceso_apps_reconstruir(void) {
    n_accesos_app = 0;
    memset(ACCESOS_APP, 0, sizeof ACCESOS_APP);
    memset(ACCESOS_APP_IDS, 0, sizeof ACCESOS_APP_IDS);
    int n = lino_apps_total();
    if (n > LINO_MAX_MINI_APPS) n = LINO_MAX_MINI_APPS;
    for (int i = 0; i < n; i++) {
        LinoMiniApp *app = lino_app(i);
        if (!app || !app->id[0]) continue;
        LinoAcceso *a = &ACCESOS_APP[n_accesos_app];
        snprintf(ACCESOS_APP_IDS[n_accesos_app], LINO_TAM_ACCESO_ID, "app:%s", app->id);
        a->id = ACCESOS_APP_IDS[n_accesos_app];
        a->nombre = app->nombre;
        a->icono = &app->imagen_mini;
        a->app_id[0] = 0;
        snprintf(a->app_id, sizeof a->app_id, "%s", app->id);
        n_accesos_app++;
    }
}

static lv_obj_t *dock_cont, *dock_menu;
static int dock_menu_indice, dock_menu_modo;
static int dock_cx[LINO_MAX_ACCESOS];
static int dock_menu_ancho;
static uint32_t dock_largo_tick;

static const LinoAcceso *acceso_por_id(const char *id) {
    if (!id) return NULL;
    for (int i = 0; i < N_ACCESOS; i++) if (strcmp(ACCESOS[i].id, id) == 0) return &ACCESOS[i];
    if (strncmp(id, "app:", 4) == 0) {
        for (int i = 0; i < n_accesos_app; i++)
            if (strcmp(ACCESOS_APP[i].id, id) == 0) return &ACCESOS_APP[i];
    }
    return NULL;
}

static int acceso_opciones_total(void) { return N_ACCESOS + n_accesos_app; }

static const LinoAcceso *acceso_opcion(int i) {
    if (i < 0) return NULL;
    if (i < N_ACCESOS) return &ACCESOS[i];
    i -= N_ACCESOS;
    return i < n_accesos_app ? &ACCESOS_APP[i] : NULL;
}

static void dock_menu_abrir(int indice);
static void dock_menu_cerrar(void);
static void dock_menu_dibujar(void);
static void dock_redibujar(void);

static void lanzar_addon_accion(const char *id, const char *accion) {
    if (!id || !id[0]) return;
    FILE *f = fopen(RUTA_LANZAR, "w");
    if (!f) { avisar("No se puede abrir la app"); return; }
    fprintf(f, "app:%s\n", id);
    if (accion && accion[0]) fprintf(f, "%s\n", accion);
    fclose(f);
    codigo_salida = 42;
    cb_salir(NULL);
}

static void dock_accion_app(const LinoAcceso *a) {
    if (!a) return;
    if (a->app_id[0]) lanzar_addon_accion(a->app_id, "");
    else if (a->accion) a->accion();
}

static void dock_click_cb(lv_event_t *e) {
    if (dock_largo_tick && lv_tick_elaps(dock_largo_tick) < 1200) return;
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    const char *id = lino_acceso_id(idx);
    const LinoAcceso *a = acceso_por_id(id);
    dock_accion_app(a);
}

static void dock_largo_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    dock_largo_tick = lv_tick_get();
    dock_menu_abrir(idx);
}

static void dock_redibujar(void) {
    if (!dock_cont) return;
    lv_obj_clean(dock_cont);
    const LinoAcceso *ent[LINO_MAX_ACCESOS];
    int ids[LINO_MAX_ACCESOS];
    int n = 0;
    for (int i = 0; i < lino_accesos_total() && n < LINO_MAX_ACCESOS; i++) {
        const LinoAcceso *a = acceso_por_id(lino_acceso_id(i));
        if (!a) continue;
        ent[n] = a;
        ids[n] = i;
        n++;
    }
    if (n == 0) return;

    /* Iconos un 20 % más grandes (124 px, glifo 56→≈67 px) y repartidos a
       lo ancho del pie; con menos accesos la fila vuelve a centrarse. */
    int tile = U(124), gap = U(150);
    if (n > 1) {
        int avail = W - U(64);
        int auto_gap = (avail - n * tile) / (n - 1);
        if (auto_gap < gap) gap = auto_gap;
    }
    int total = n * tile + (n - 1) * gap;
    int start = (W - total) / 2;
    int y = U(200);
    memset(dock_cx, 0, sizeof dock_cx);
    for (int i = 0; i < n; i++) {
        int cx = start + i * (tile + gap) + tile / 2;
        dock_cx[ids[i]] = cx;
        lv_obj_t *c = caja_clic(dock_cont);
        lv_obj_set_pos(c, cx - tile / 2, y);
        lv_obj_set_size(c, tile, tile);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, NUBE, 0);
        lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_radius(c, U(34), 0);
        lv_obj_add_event_cb(c, dock_click_cb, LV_EVENT_CLICKED, (void *)(intptr_t)ids[i]);
        lv_obj_add_event_cb(c, dock_largo_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)ids[i]);
        lv_obj_t *im = imagen(c, ent[i]->icono, TINTA);
        lv_image_set_scale(im, 307);
        lv_obj_center(im);
        lv_obj_t *l = texto(dock_cont, f_app, ent[i]->nombre);
        lv_obj_set_width(l, U(190));
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_pos(l, cx - U(95), y + tile + U(10));
    }
}

static void dock_crear(lv_obj_t *p) {
    dock_cont = caja(p);
    lv_obj_set_pos(dock_cont, 0, U(1000));
    lv_obj_set_size(dock_cont, W, U(420));
    dock_redibujar();
}

static void dock_menu_cerrar(void) {
    if (dock_menu) { lv_obj_delete(dock_menu); dock_menu = NULL; }
    kp_limpiar();
}

static void dock_menu_fondo_cb(lv_event_t *e) {
    /* El fondo transparente de la capa es lo que recibe el toque fuera de la
       tarjeta. Si el evento viene de un botón hijo, no cerramos aquí. */
    if (lv_event_get_target(e) != dock_menu) return;
    dock_menu_cerrar();
}

static void dock_fila(lv_obj_t *p, int y, const char *txt, lv_event_cb_t cb, int op) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, U(24), y);
    lv_obj_set_size(c, dock_menu_ancho - U(48), U(72));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, NUBE, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(c, U(24), 0);
    pulsable(c, cb, (void *)(intptr_t)op);
    texto_en(c, f_app, txt, U(28), U(20), TINTA);
}

static void dock_menu_accion_cb(lv_event_t *e) {
    int op = (int)(intptr_t)lv_event_get_user_data(e);
    if (op >= 10) {
        const LinoAcceso *a = acceso_por_id(lino_acceso_id(dock_menu_indice));
        const LinoMiniApp *ma = a && a->app_id[0] ? lino_app_por_id(a->app_id) : NULL;
        int k = op - 10;
        if (ma && k >= 0 && k < ma->n_acciones) {
            char aid[40], clave[24];
            snprintf(aid, sizeof aid, "%s", ma->id);
            snprintf(clave, sizeof clave, "%s", ma->acciones[k].clave);
            dock_menu_cerrar();
            lanzar_addon_accion(aid, clave);
        }
        return;
    }
    if (op == 1) {
        const LinoAcceso *a = acceso_por_id(lino_acceso_id(dock_menu_indice));
        dock_menu_cerrar();
        if (a && a->accion_dinamica) a->accion_dinamica();
    } else if (op == 2) {
        lino_acceso_quitar(dock_menu_indice);
        dock_menu_cerrar();
        dock_redibujar();
        avisar("Acceso quitado");
    } else if (op == 3) {
        dock_menu_modo = 1;
        dock_menu_dibujar();
        kp_limpiar();
    } else if (op == 4) {
        dock_menu_modo = 2;
        dock_menu_dibujar();
        kp_limpiar();
    } else {
        dock_menu_cerrar();
    }
}

static void dock_menu_mover_cb(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    lino_acceso_mover(dock_menu_indice, delta);
    dock_menu_cerrar();
    dock_redibujar();
    avisar(delta < 0 ? "Acceso movido a la izquierda" : "Acceso movido a la derecha");
}

static void dock_menu_elige_cb(lv_event_t *e) {
    int ci = (int)(intptr_t)lv_event_get_user_data(e);
    const LinoAcceso *op = acceso_opcion(ci);
    if (!op) return;
    lino_acceso_reasignar(dock_menu_indice, op->id);
    dock_menu_cerrar();
    dock_redibujar();
    avisar("Acceso reasignado");
}

static void dock_menu_dibujar(void) {
    if (!dock_menu) return;
    lv_obj_clean(dock_menu);
    const LinoAcceso *a = acceso_por_id(lino_acceso_id(dock_menu_indice));
    if (!a) { dock_menu_modo = 0; }
    const LinoMiniApp *app_dock = a && a->app_id[0] ? lino_app_por_id(a->app_id) : NULL;

    int filas = 4;
    if (dock_menu_modo == 0) {
        if (app_dock) filas += app_dock->n_acciones;
        else if (a && a->dinamico && a->accion_dinamica) filas++;
    } else if (dock_menu_modo == 1) {
        filas = 1 + (dock_menu_indice > 0 ? 1 : 0) +
                (dock_menu_indice + 1 < lino_accesos_total() ? 1 : 0);
    }
    int ancho = dock_menu_modo == 2 ? U(900) : U(640);
    int opciones = acceso_opciones_total();
    int opciones_filas = (opciones + 1) / 2;
    if (opciones_filas < 1) opciones_filas = 1;
    int grid_max = 6;
    int grid_h = (opciones_filas > grid_max ? grid_max : opciones_filas) * U(94);
    int alto = dock_menu_modo == 2 ? U(224) + grid_h : U(134) + filas * U(82);
    dock_menu_ancho = ancho;
    int x = dock_cx[dock_menu_indice] - ancho / 2;
    if (x < U(24)) x = U(24);
    if (x + ancho > W - U(24)) x = W - ancho - U(24);
    int y = U(1180) - alto;

    lv_obj_t *sheet = caja(dock_menu);
    lv_obj_set_pos(sheet, x, y);
    lv_obj_set_size(sheet, ancho, alto);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sheet, BLANCO, 0);
    lv_obj_set_style_border_width(sheet, U(2), 0);
    lv_obj_set_style_border_color(sheet, TINTA, 0);
    lv_obj_set_style_radius(sheet, U(34), 0);
    lv_obj_set_style_shadow_width(sheet, U(22), 0);
    lv_obj_set_style_shadow_color(sheet, TINTA, 0);
    lv_obj_set_style_shadow_opa(sheet, LV_OPA_20, 0);
    lv_obj_set_style_shadow_offset_y(sheet, U(8), 0);

    if (dock_menu_modo == 0) {
        texto_en(sheet, f_tarj_tit, a ? a->nombre : "Acceso", U(56), U(34), TINTA);
        texto_en(sheet, f_micro, "ACCESO DIRECTO · MANTÉN PULSADO PARA EDITAR", U(56), U(82), GRIS_2);
        int y = U(116);
        if (app_dock && app_dock->n_acciones > 0) {
            for (int i = 0; i < app_dock->n_acciones; i++) {
                dock_fila(sheet, y, app_dock->acciones[i].etiqueta, dock_menu_accion_cb, 10 + i);
                y += U(82);
            }
        } else if (a && a->dinamico && a->accion_dinamica) {
            dock_fila(sheet, y, a->dinamico, dock_menu_accion_cb, 1);
            y += U(82);
        }
        dock_fila(sheet, y, "Quitar", dock_menu_accion_cb, 2);
        y += U(82);
        dock_fila(sheet, y, "Mover", dock_menu_accion_cb, 3);
        y += U(82);
        dock_fila(sheet, y, "Reasignar", dock_menu_accion_cb, 4);
        y += U(82);
        dock_fila(sheet, y, "Cancelar", dock_menu_accion_cb, 5);
    } else if (dock_menu_modo == 1) {
        texto_en(sheet, f_tarj_tit, "Mover acceso", U(56), U(34), TINTA);
        texto_en(sheet, f_micro, a ? a->nombre : "", U(56), U(82), GRIS_2);
        int y = U(116);
        if (dock_menu_indice > 0) {
            dock_fila(sheet, y, "← Mover a la izquierda", dock_menu_mover_cb, -1);
            y += U(82);
        }
        if (dock_menu_indice + 1 < lino_accesos_total()) {
            dock_fila(sheet, y, "Mover a la derecha →", dock_menu_mover_cb, 1);
            y += U(82);
        }
        dock_fila(sheet, y, "Cancelar", dock_menu_accion_cb, 5);
    } else {
        texto_en(sheet, f_tarj_tit, "Reasignar acceso", U(56), U(34), TINTA);
        texto_en(sheet, f_micro, "ELIGE UNA APLICACIÓN PARA ESTE LUGAR", U(56), U(82), GRIS_2);
        lv_obj_t *grid = caja(sheet);
        lv_obj_set_pos(grid, 0, U(116));
        lv_obj_set_size(grid, ancho, grid_h);
        lv_obj_add_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(grid, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(grid, LV_SCROLLBAR_MODE_OFF);
        int margen = U(24), hueco = U(16);
        int colw = (ancho - 2 * margen - hueco) / 2;
        const char *actual_id = lino_acceso_id(dock_menu_indice);
        for (int i = 0; i < opciones; i++) {
            const LinoAcceso *op = acceso_opcion(i);
            if (!op) continue;
            int col = i % 2, row = i / 2;
            int x = margen + col * (colw + hueco);
            int y = row * U(94);
            lv_obj_t *c = caja_clic(grid);
            lv_obj_set_pos(c, x, y);
            lv_obj_set_size(c, colw, U(84));
            lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(c,
                actual_id && strcmp(op->id, actual_id) == 0 ? PULSO : NUBE, 0);
            lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
            lv_obj_set_style_radius(c, U(22), 0);
            pulsable(c, dock_menu_elige_cb, (void *)(intptr_t)i);
            lv_obj_t *ic = imagen(c, op->icono, TINTA);
            lv_obj_set_pos(ic, U(14), U(14));
            lv_obj_t *l = texto_en(c, f_app, op->nombre, U(82), U(25), TINTA);
            lv_obj_set_width(l, colw - U(94));
            lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(l, lv_font_get_line_height(f_app));
        }
        dock_fila(sheet, U(116) + grid_h + U(12), "Cancelar", dock_menu_accion_cb, 5);
    }
}

static void dock_menu_abrir(int indice) {
    if (dock_menu) return;
    if (indice < 0 || indice >= lino_accesos_total()) return;
    dock_menu_indice = indice;
    dock_menu_modo = 0;
    dock_menu = caja_clic(lv_layer_top());
    lv_obj_set_size(dock_menu, W, H);
    lv_obj_set_style_bg_opa(dock_menu, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(dock_menu, dock_menu_fondo_cb, LV_EVENT_CLICKED, NULL);
    dock_menu_dibujar();
    kp_limpiar();
}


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

/* Widget de notas: lo declara un add-on (manifest widget=notas) y se alimenta
   de data/apps/<id>/widget.tsv, que la app escribe de forma atómica. Lino solo
   lo lee. Tocar la tarjeta abre el add-on. */
static void widget_notas_crear(lv_obj_t *p) {
    const LinoMiniApp *app = NULL;
    LinoWidget w;
    memset(&w, 0, sizeof w);
    int hay = 0;
    for (int i = 0; i < lino_apps_total(); i++) {
        LinoMiniApp *a = lino_app(i);
        if (!a || strcmp(a->widget, "notas") != 0) continue;
        app = a;
        hay = lino_widget_cargar(a, &w);
        if (hay && strcmp(w.tipo, "notas") != 0) hay = 0;
        break;
    }
    if (!app) return;

    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, U(52), U(526));
    lv_obj_set_size(c, U(968), U(300));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, BLANCO, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(c, U(2), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
    lv_obj_set_style_radius(c, U(34), 0);
    pulsable(c, cajon_addon_cb, (void *)app);

    lv_obj_t *ic = imagen(c, &li_notes, TINTA);
    lv_image_set_scale(ic, 150);
    lv_obj_set_pos(ic, U(30), U(28));
    texto_en(c, f_micro, "NOTAS · KINDLEPAD", U(106), U(24), GRIS_2);
    const char *titulo = hay && w.titulo[0] ? w.titulo : "KindlePad";
    lv_obj_t *t = texto_en(c, f_tarj_tit, titulo, U(106), U(48), TINTA);
    lv_obj_set_width(t, U(968) - U(140));
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(t, lv_font_get_line_height(f_tarj_tit));

    const char *l1 = hay && w.n_lineas > 0 ? w.linea[0] : "Sin notas guardadas";
    const char *l2 = hay && w.n_lineas > 1 ? w.linea[1] :
                     (hay ? "" : "Abre KindlePad para escribir");
    const char *l3 = hay && w.n_lineas > 2 ? w.linea[2] : "";
    const char *linea[3] = {l1, l2, l3};
    int y = U(108);
    for (int i = 0; i < 3; i++) {
        if (!linea[i][0] && i > 0) continue;
        lv_obj_t *l = texto_en(c, f_texto, linea[i], U(36), y, i == 0 && !hay ? GRIS : TINTA);
        lv_obj_set_width(l, U(968) - U(72));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(f_texto));
        y += U(42);
    }
    const char *pie = hay && w.pie[0] ? w.pie : "Widget de notas · KindlePad";
    texto_en(c, f_micro, pie, U(36), U(254), GRIS_2);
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

    /* Widget de Bible Study Hub: siempre presente en Inicio. Si no está
       instalado, al pulsarlo se avisa sin salir de Lino. */
    lv_obj_t *card = caja_clic(p);
    lv_obj_set_pos(card, U(52), U(344));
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

    /* Widget de notas del primer add-on que lo declare y tenga widget.tsv. */
    widget_notas_crear(p);
    /* Los accesos directos viven en el dock inferior. */
    dock_crear(p);
}

static void construir_pagina_agenda(lv_obj_t *p) {
    texto_en(p, f_pag_tit, "Agenda", U(52), U(92), TINTA);
    calendario_widget_crear(p);
}

/* ------------------------------------------------------------------ */
/* Cajón de aplicaciones: lanzadores .sh descubiertos en Documentos     */
/* ------------------------------------------------------------------ */

static void cajon_lanzador_cb(lv_event_t *e) {
    LinoLanzador *app = lv_event_get_user_data(e);
    if (!app || !app->ruta[0]) return;
    FILE *f = fopen(RUTA_LANZAR, "w");
    if (!f) { avisar("No se puede abrir la app"); return; }
    /* Protocolo: el supervisor valida y ejecuta nuestro lanzador generado
       (cache/lanzadores/lanzar_XX.sh) y, tras vigilar el cierre de la app,
       pausa Amazon y relanza Lino. */
    fprintf(f, "launcher:%s\n", app->ruta);
    fclose(f);
    codigo_salida = 42;
    cb_salir(NULL);
}

static void cajon_addon_cb(lv_event_t *e) {
    LinoMiniApp *app = lv_event_get_user_data(e);
    if (!app || !app->id[0]) return;
    FILE *f = fopen(RUTA_LANZAR, "w");
    if (!f) { avisar("No se puede abrir la app"); return; }
    /* Protocolo Fase 2: lino.sh valida el id y ejecuta el lanzador generado
       en cache/apps con el entorno LINO_APP_* y su carpeta de datos. */
    fprintf(f, "app:%s\n", app->id);
    fclose(f);
    codigo_salida = 42;
    cb_salir(NULL);
}

static void cajon_cerrar_cb(lv_event_t *e) { (void)e; lino_cerrar_cajon(); }

static void cajon_tile(lv_obj_t *p, int cx, int y, LinoLanzador *app) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, cx - U(80), y);
    lv_obj_set_size(c, U(160), U(240));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, BLANCO, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(c, U(12), 0);
    lv_obj_set_style_border_width(c, U(1), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
    lv_obj_set_style_clip_corner(c, true, 0);
    pulsable(c, cajon_lanzador_cb, app);
    lv_obj_t *im = imagen(c, &app->imagen, TINTA);
    lv_image_set_pivot(im, app->ancho / 2, app->alto / 2);
    lv_image_set_scale(im, (uint32_t)(256 * U(160) / app->ancho));
    lv_obj_center(im);
    lv_obj_t *l = texto(p, f_micro, app->nombre);
    lv_obj_set_width(l, U(190));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(l, cx - U(95), y + U(250));
}

static void cajon_addon_tile(lv_obj_t *p, int cx, int y, LinoMiniApp *app) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, cx - U(80), y);
    lv_obj_set_size(c, U(160), U(240));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, BLANCO, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(c, U(12), 0);
    lv_obj_set_style_border_width(c, U(1), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
    lv_obj_set_style_clip_corner(c, true, 0);
    pulsable(c, cajon_addon_cb, app);
    lv_obj_t *im = imagen(c, &app->imagen, TINTA);
    lv_image_set_pivot(im, app->ancho / 2, app->alto / 2);
    lv_image_set_scale(im, (uint32_t)(256 * U(160) / app->ancho));
    lv_obj_center(im);
    lv_obj_t *l = texto(p, f_micro, app->nombre);
    lv_obj_set_width(l, U(190));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(l, cx - U(95), y + U(250));
}

static void cajon_redibujar(void) {
    if (!cajon_lista) return;
    lv_obj_clean(cajon_lista);
    int total_addons = lino_apps_total();
    int total_lanzadores = lino_lanzadores_total();
    int total = total_addons + total_lanzadores;
    if (total == 0) {
        texto_en(cajon_lista, f_texto,
                 "No hay add-ons en /mnt/us/lino/apps ni lanzadores en /mnt/us/documents",
                 U(56), U(20), GRIS);
        return;
    }
    /* Como máximo 5 iconos por fila. Primero los add-ons de Lino (icono propio
       160×240) y después los lanzadores descubiertos en Documentos. */
    const int cols = 5;
    int colw = (W - U(96)) / cols;
    int x0 = U(48) + colw / 2;
    int pitch = U(300);
    for (int i = 0; i < total; i++) {
        int cx = x0 + (i % cols) * colw;
        int y = (i / cols) * pitch;
        if (i < total_addons) {
            LinoMiniApp *app = lino_app(i);
            if (!app) continue;
            cajon_addon_tile(cajon_lista, cx, y, app);
        } else {
            LinoLanzador *app = lino_lanzador(i - total_addons);
            if (!app) continue;
            cajon_tile(cajon_lista, cx, y, app);
        }
    }
}

void lino_mostrar_cajon(void) {
    if (cajon || !raiz) return;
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
    char cuenta[64];
    if (lino_apps_total() > 0)
        snprintf(cuenta, sizeof cuenta, "%d add-ons · %d lanzadores",
                 lino_apps_total(), lino_lanzadores_total());
    else
        snprintf(cuenta, sizeof cuenta, "%d lanzadores · Documentos", lino_lanzadores_total());
    lv_obj_t *lc = texto(cajon, f_texto, cuenta);
    lv_obj_set_style_text_color(lc, GRIS, 0);
    lv_obj_align(lc, LV_ALIGN_TOP_RIGHT, -U(48), U(40));

    cajon_lista = caja(cajon);
    lv_obj_set_pos(cajon_lista, 0, U(118));
    lv_obj_set_size(cajon_lista, W, H - U(78) - U(118) - U(60));
    lv_obj_add_flag(cajon_lista, LV_OBJ_FLAG_SCROLLABLE);
    cajon_redibujar();

    texto_centrado(cajon, f_texto, "Toca una app · al cerrarla vuelves a Lino · atrás para volver", U(1280), GRIS_2);
    kp_limpiar();
}

void lino_cerrar_cajon(void) {
    if (!cajon) return;
    lv_obj_delete(cajon);
    cajon = NULL;
    cajon_lista = NULL;
    kp_limpiar();
}

int lino_cajon_abierto(void) { return cajon != NULL; }

static void pintar_paginas(void) {
    if (paginas[0]) lv_obj_set_pos(paginas[0], -pagina_actual * W, 0);
    if (paginas[1]) lv_obj_set_pos(paginas[1], (1 - pagina_actual) * W, 0);
    int inicio = pagina_actual == 0;
    int py = inicio ? U(1160) : U(1324);
    for (int i = 0; i < 2; i++) {
        if (!puntos[i]) continue;
        lv_obj_set_pos(puntos[i], W / 2 + (i == 0 ? -U(18) : U(10)), py);
        lv_obj_set_style_bg_color(puntos[i], i == pagina_actual ? TINTA : GRIS_2, 0);
    }
    /* Inicio queda limpio de textos en el pie; Organizar/ayuda/versión
       siguen disponibles en Agenda para redimensionar su widget. */
    if (lbl_ayuda_pagina) {
        if (inicio) {
            lv_obj_add_flag(lbl_ayuda_pagina, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(lbl_ayuda_pagina, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(lbl_ayuda_pagina, "Desliza a la derecha para volver a Inicio");
        }
    }
    if (btn_organizar) {
        if (inicio) lv_obj_add_flag(btn_organizar, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(btn_organizar, LV_OBJ_FLAG_HIDDEN);
    }
    if (lbl_version_lino) {
        if (inicio) lv_obj_add_flag(lbl_version_lino, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(lbl_version_lino, LV_OBJ_FLAG_HIDDEN);
    }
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
    fondo_img = NULL; btn_organizar = NULL; lbl_version_lino = NULL;
    cajon_lista = NULL;
    cal_widget = NULL;
    dock_cont = NULL;
    dock_menu = NULL;
    dock_menu_indice = -1;
    dock_menu_modo = 0;
    dock_largo_tick = 0;
    pagina_actual = 0;

    raiz = caja(lv_screen_active());
    lv_obj_set_size(raiz, W, H);
    lv_obj_set_style_bg_opa(raiz, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(raiz, BLANCO, 0);
    /* Fondo personalizado: debajo de las dos páginas y de la barra. */
    fondo_actualizar_raiz();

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

    /* Pie de Agenda: ayuda, Organizar y versión. En Inicio estos textos se
       ocultan; los puntos se colocan encima de los iconos. */
    lbl_ayuda_pagina = texto(raiz, f_texto, "");
    lv_obj_set_width(lbl_ayuda_pagina, U(900));
    lv_obj_set_style_text_align(lbl_ayuda_pagina, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl_ayuda_pagina, GRIS_2, 0);
    lv_obj_align(lbl_ayuda_pagina, LV_ALIGN_TOP_MID, 0, U(1264));

    for (int i = 0; i < 2; i++) {
        puntos[i] = caja(raiz);
        lv_obj_set_size(puntos[i], U(16), U(16));
        lv_obj_set_pos(puntos[i], W / 2 + (i == 0 ? -U(18) : U(10)), U(1160));
        lv_obj_set_style_bg_opa(puntos[i], LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(puntos[i], GRIS_2, 0);
        lv_obj_set_style_radius(puntos[i], LV_RADIUS_CIRCLE, 0);
    }
    btn_organizar = texto(raiz, f_app, "Organizar");
    lv_obj_set_style_text_color(btn_organizar, GRIS, 0);
    lv_obj_align(btn_organizar, LV_ALIGN_TOP_RIGHT, -U(48), U(1316));
    lv_obj_set_ext_click_area(btn_organizar, U(24));
    pulsable(btn_organizar, al_organizar_cb, NULL);

    lbl_version_lino = texto(raiz, f_micro, "Lino " LINO_VERSION);
    lv_obj_set_style_text_color(lbl_version_lino, GRIS_2, 0);
    lv_obj_align(lbl_version_lino, LV_ALIGN_BOTTOM_LEFT, U(52), -U(36));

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
    if (aj_brillo_val) {
        char bl[48];
        brillo_etiqueta(bl, sizeof bl, est_brillo);
        lv_label_set_text(aj_brillo_val, bl);
    }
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

        LinoFondo *rf = lino_fondo_buscar("reposo", lino_fondo_elegido("reposo"));
        const lv_image_dsc_t *rd = rf ? lino_fondo_imagen(rf) : NULL;
        if (rd) {
            lv_obj_t *im = lv_image_create(reposo_capa);
            lv_image_set_src(im, rd);
            lv_image_set_pivot(im, 0, 0);
            lv_image_set_scale_x(im, (uint32_t)((int64_t)W * 256 / rf->ancho));
            lv_image_set_scale_y(im, (uint32_t)((int64_t)H * 256 / rf->alto));
            lv_obj_set_pos(im, 0, 0);

            /* Panel blanco legible sobre la imagen de screensaver. */
            lv_obj_t *pan = caja(reposo_capa);
            lv_obj_set_size(pan, U(880), U(560));
            lv_obj_align(pan, LV_ALIGN_CENTER, 0, -U(10));
            lv_obj_set_style_bg_opa(pan, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(pan, BLANCO, 0);
            lv_obj_set_style_radius(pan, U(44), 0);
            lv_obj_set_style_border_width(pan, U(2), 0);
            lv_obj_set_style_border_color(pan, LINEA, 0);
            lv_obj_t *t = texto(pan, f_grande, "Lino");
            lv_obj_align(t, LV_ALIGN_TOP_MID, 0, U(26));
            lv_obj_t *h = texto(pan, f_reloj, hb);
            lv_obj_align(h, LV_ALIGN_TOP_MID, 0, U(110));
            lv_obj_t *f = texto(pan, f_cuerpo, fb);
            lv_obj_set_style_text_color(f, GRIS, 0);
            lv_obj_align(f, LV_ALIGN_TOP_MID, 0, U(272));
            lv_obj_t *m = texto(pan, f_texto, "Pulsa el botón de encendido para volver");
            lv_obj_set_style_text_color(m, GRIS_2, 0);
            lv_obj_align(m, LV_ALIGN_BOTTOM_MID, 0, -U(28));
        } else {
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
        }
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
        est_wifi = 1; est_bat = 94; est_brillo = 12;
        if (e) sscanf(e, "%d %d %d", &est_wifi, &est_bat, &est_brillo);
        if (est_brillo < 0) est_brillo = 0;
        if (est_brillo > 24) est_brillo = 24;
        if (est_brillo > 0) brillo_anterior = est_brillo;
    } else {
        estado_leer();
    }
    notis_leer();
    lino_datos_iniciar();
    lino_lanzadores_cargar();
    lino_apps_cargar();
    acceso_apps_reconstruir();
    lino_fondos_cargar();
    calendario_iniciar_estado();
    cargar_fuentes();
    lv_obj_t *scr = lv_screen_active();
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, BLANCO, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    construir_inicio();
    lv_timer_create(reloj_tick, 20000, NULL);
}
