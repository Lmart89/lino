/* Lino: interfaz de inicio propia para Kindle, escrita con LVGL 9.6.
   No usa KOReader, ni BSH-LVGL ni el framework de Amazon: toma la pantalla,
   el táctil y la tinta con el driver de kindle_pantalla.c y dibuja su propia
   capa de inicio tipo tableta (reloj grande, accesos, panel deslizable de
   notificaciones y ajustes rápidos, ajustes y pantalla de reposo). */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <dirent.h>
#include <signal.h>
#include <fcntl.h>
#endif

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
#define TINTA_2     lv_color_hex(0x2B2B2B)
#define GRIS        lv_color_hex(0x3C3C3C)
#define GRIS_2      lv_color_hex(0x555555)
#define LINEA       lv_color_hex(0x4D4D4D)
#define NUBE        lv_color_hex(0xFAFAFA)
#define NUBE_2      lv_color_hex(0xFDFDFD)
#define PULSO       lv_color_hex(0xEAEAEA)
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
static TtfMem ttf_bold;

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
    cargar_ttf(&ttf_bold, "Inter-Bold.ttf");
    /* Toda la interfaz usa Inter Bold, dos puntos por encima del tamaño previo. */
    f_micro = letra(&ttf_bold, U(22));
    f_texto = letra(&ttf_bold, U(24));
    f_app = letra(&ttf_bold, U(26));
    f_peq = letra(&ttf_bold, U(28));
    f_titulo2 = letra(&ttf_bold, U(30));
    f_tile = f_titulo2;
    f_cuerpo = letra(&ttf_bold, U(29));
    f_fila = letra(&ttf_bold, U(32));
    f_fecha = letra(&ttf_bold, U(33));
    f_tarj_tit = letra(&ttf_bold, U(36));
    f_pag_tit = letra(&ttf_bold, U(46));
    f_panel_hora = letra(&ttf_bold, U(48));
    f_grande = letra(&ttf_bold, U(70));
    f_reloj = letra(&ttf_bold, U(132));
}

/* El teclado necesita un respaldo (Montserrat 28) para los glifos especiales
   (⇧ ⌫ ↵) que no están en Inter-Bold. Sólo se toca el respaldo si la fuente es
   un TTF real cargado en memoria: si Inter-Bold.ttf no se encontró, las f_* son
   la fuente const interna y escribir en ella reventaría (violación de acceso). */
static void teclado_fallback(lv_font_t *f) {
    if (ttf_bold.d && !f->fallback) f->fallback = &lv_font_montserrat_28;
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
/* Etiquetas de Ajustes de red; el temporizador de 20 s las mantiene vivas
   mientras la página está abierta (se limpian al crear/cerrar cualquier
   página, como aj_wifi_val). */
static lv_obj_t *red_wifi_val, *red_ip_val, *red_ssh_val, *red_clave_val;
static lv_obj_t *red_puerto_val, *red_auto_val, *red_pass_val, *red_clave_modo_val;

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

/* ------------------------------------------------------------------ */
/* Ajustes de red: IP de wlan0 y servidor SSH autónomo (dropbear)      */
/* ------------------------------------------------------------------ */

/* Lino gestiona su propio servidor SSH con el dropbear de KOReader (el
   único disponible en el PW3): lo arranca al iniciar Lino si está
   habilitado, lo vigila y lo relanza si deja de escuchar, y lo detiene o
   arranca al tocar la fila en Ajustes de red. El deseo se guarda en
   config/red.tsv para sobrevivir reinicios. */
#define RUTA_RED_CFG "/mnt/us/lino/config/red.tsv"
#define SSH_PUERTO   2222
#define SSH_PID      "/tmp/lino_dropbear.pid"
#define SSH_LOG      "/mnt/us/lino/logs/ssh.log"

/* Personalización al estilo del plugin SSH de KOReader: activar/detener el
   servidor, puerto (con su hueco en el cortafuegos), desactivar la
   comprobación de contraseña (-n) e iniciar SSH con Lino. La clave pública se
   muestra en su tarjeta. */
static int ssh_activo = 0;          /* hay un dropbear escuchando de verdad */
static int ssh_puerto = 0;          /* puerto real del dropbear activo */
static int ssh_deseo = 1;           /* Lino mantiene SSH ahora (esta sesión) */
static int ssh_habilitado = 1;      /* «Servidor SSH» persistido */
static int ssh_auto = 1;            /* «Iniciar SSH con Lino» (autostart) */
static int ssh_puerto_cfg = SSH_PUERTO;  /* puerto configurado */
static int ssh_sin_contrasena = 0;  /* -n: desactiva la comprobación de contraseña */
static int ssh_activo_n = 0;        /* el dropbear activo usa -n */
static char ssh_dir_claves[192] = ""; /* carpeta -D del dropbear activo (vacío = ninguna) */
static uint32_t ssh_ultimo_fallo = 0;
static char ssh_clave[192] = "";
static char ssh_clave_cfg[192] = "";  /* ruta propia de authorized_keys (vacío = automática) */

/* Registro propio de la gestión de SSH (se añade a logs/ssh.log, que es
   también donde dropbear escribe su salida). */
static void ssh_reg(const char *fmt, ...) {
#ifndef _WIN32
    FILE *f = fopen(SSH_LOG, "a");
    if (!f) return;
    fprintf(f, "[%ld] ", (long)time(NULL));
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
#else
    (void)fmt;
#endif
}

/* IPv4 de wlan0 con getifaddrs (sin subprocesses). */
static void red_ip_leer(char *b, size_t n) {
    snprintf(b, n, "Sin conexión");
#ifdef _WIN32
    return;
#else
    struct ifaddrs *lista, *a;
    if (getifaddrs(&lista) < 0) return;
    for (a = lista; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
        if (strcmp(a->ifa_name, "wlan0") != 0) continue;
        inet_ntop(AF_INET, &((struct sockaddr_in *)a->ifa_addr)->sin_addr, b, n);
        break;
    }
    freeifaddrs(lista);
#endif
}

/* Rutas conocidas de la clave pública en el Kindle, en orden de preferencia:
   la de KOReader (settings/SSH), la de JobMan (/mnt/us/.ssh) y la de root. */
static void ssh_clave_por_defecto(void) {
    static const char *candidatas[] = {
        "/mnt/us/koreader/settings/SSH/authorized_keys",
        "/mnt/us/.ssh/authorized_keys",
        "/root/.ssh/authorized_keys",
    };
    struct stat st;
    if (ssh_clave_cfg[0]) {
        snprintf(ssh_clave, sizeof ssh_clave, "%s", ssh_clave_cfg);
        return;
    }
    ssh_clave[0] = 0;
    for (unsigned i = 0; i < sizeof candidatas / sizeof *candidatas; i++) {
        /* stat en vez de access(F_OK): en el FUSE de /mnt/us, access() puede fallar */
        if (stat(candidatas[i], &st) == 0) {
            snprintf(ssh_clave, sizeof ssh_clave, "%s", candidatas[i]);
            return;
        }
    }
    snprintf(ssh_clave, sizeof ssh_clave, "%s", candidatas[0]);
}

/* Lee y guarda la configuración del servidor SSH en config/red.tsv.
   Sin archivo: activo, arranca con Lino, puerto 2222 y contraseña normal
   (comportamiento autónomo por defecto). */
static void ssh_config_leer(void) {
    ssh_habilitado = 1;
    ssh_auto = 1;
    ssh_puerto_cfg = SSH_PUERTO;
    ssh_sin_contrasena = 0;
    ssh_clave_cfg[0] = 0;
#ifndef _WIN32
    FILE *f = fopen(RUTA_RED_CFG, "r");
    if (f) {
        char linea[128];
        while (fgets(linea, sizeof linea, f)) {
            linea[strcspn(linea, "\r\n")] = 0;
            char *tab = strchr(linea, '\t');
            if (!tab) continue;
            *tab++ = 0;
            if (!strcmp(linea, "ssh")) ssh_habilitado = atoi(tab) ? 1 : 0;
            else if (!strcmp(linea, "ssh_auto")) ssh_auto = atoi(tab) ? 1 : 0;
            else if (!strcmp(linea, "ssh_puerto")) {
                int p = atoi(tab);
                if (p >= 1 && p <= 65535) ssh_puerto_cfg = p;
            } else if (!strcmp(linea, "ssh_sin_contrasena")) ssh_sin_contrasena = atoi(tab) ? 1 : 0;
            else if (!strcmp(linea, "ssh_clave") && tab[0] == '/') {
                snprintf(ssh_clave_cfg, sizeof ssh_clave_cfg, "%.*s",
                         (int)sizeof ssh_clave_cfg - 1, tab);
            }
        }
        fclose(f);
    }
    /* «Iniciar SSH con Lino» decide si el servidor arranca al abrir Lino. */
    ssh_deseo = (ssh_auto && ssh_habilitado) ? 1 : 0;
    ssh_reg("config: habilitado=%d auto=%d puerto=%d sin_contrasena=%d clave=%s -> deseo=%d",
            ssh_habilitado, ssh_auto, ssh_puerto_cfg, ssh_sin_contrasena,
            ssh_clave_cfg[0] ? ssh_clave_cfg : "auto", ssh_deseo);
#endif
}

static void ssh_config_guardar(void) {
#ifndef _WIN32
    mkdir("/mnt/us/lino/config", 0755);
    /* Escritura atómica: archivo temporal y rename. */
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s.tmp", RUTA_RED_CFG);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "ssh\t%d\nssh_auto\t%d\nssh_puerto\t%d\nssh_sin_contrasena\t%d\n",
            ssh_habilitado, ssh_auto, ssh_puerto_cfg, ssh_sin_contrasena);
    if (ssh_clave_cfg[0]) fprintf(f, "ssh_clave\t%s\n", ssh_clave_cfg);
    if (fclose(f) != 0) { unlink(tmp); return; }
    if (rename(tmp, RUTA_RED_CFG) != 0) unlink(tmp);
#endif
}

/* ¿Hay un socket TCP escuchando en el puerto? Se lee /proc/net/tcp sin
   lanzar subprocesos, así se puede comprobar desde el temporizador. */
static int ssh_puerto_abierto(int puerto) {
#ifdef _WIN32
    (void)puerto;
    return 0;
#else
    static const char *tablas[] = { "/proc/net/tcp", "/proc/net/tcp6" };
    int abierto = 0;
    for (int t = 0; t < 2 && !abierto; t++) {
        FILE *f = fopen(tablas[t], "r");
        if (!f) continue;
        char linea[256];
        if (!fgets(linea, sizeof linea, f)) { fclose(f); continue; }
        while (fgets(linea, sizeof linea, f)) {
            char local[128];
            unsigned estado = 0;
            if (sscanf(linea, " %*s %127s %*s %x", local, &estado) != 2) continue;
            if (estado != 0x0A) continue;   /* 0A = LISTEN */
            char *dp = strrchr(local, ':');
            if (dp && (int)strtol(dp + 1, NULL, 16) == puerto) { abierto = 1; break; }
        }
        fclose(f);
    }
    return abierto;
#endif
}

#ifndef _WIN32
/* Recorre /proc, anota los PID de dropbear/dropbearmulti y lee de su línea
   de órdenes el puerto (-p), la opción -n y la carpeta de claves (-D).
   Si hay varios, prefiere el que escucha en el puerto configurado. */
static int ssh_escanear(int *pids, int max_pids, int *puerto, int *con_n,
                        char *dir_claves, size_t n_dir) {
    int n = 0;
    *puerto = 0;
    if (con_n) *con_n = 0;
    if (dir_claves && n_dir) dir_claves[0] = 0;
    int cfg_puerto = 0, cfg_n = 0;
    char cfg_dir[192] = "";
    DIR *d = opendir("/proc");
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char ruta[64];
        snprintf(ruta, sizeof ruta, "/proc/%s/cmdline", e->d_name);
        FILE *f = fopen(ruta, "rb");
        if (!f) continue;
        char buf[1024];
        size_t k = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        if (!k) continue;
        buf[k] = 0;
        char *argv[32];
        int argc = 0;
        for (size_t i = 0; i < k && argc < 32; ) {
            argv[argc++] = buf + i;
            i += strlen(buf + i) + 1;
        }
        const char *base = strrchr(argv[0], '/');
        base = base ? base + 1 : argv[0];
        if (strcmp(base, "dropbear") && strcmp(base, "dropbearmulti")) continue;
        if (n < max_pids) pids[n] = atoi(e->d_name);
        n++;
        int mi_puerto = 0, mi_n = 0;
        char mi_dir[192] = "";
        for (int a = 1; a < argc; a++) {
            const char *t = argv[a];
            if (!strcmp(t, "-p") && a + 1 < argc) mi_puerto = atoi(argv[++a]);
            else if (!strncmp(t, "-p", 2) && t[2]) mi_puerto = atoi(t + 2);
            else if (!strcmp(t, "-D") && a + 1 < argc) {
                snprintf(mi_dir, sizeof mi_dir, "%s", argv[++a]);
            } else if (!strncmp(t, "-D", 2) && t[2]) {
                snprintf(mi_dir, sizeof mi_dir, "%s", t + 2);
            } else if (!strcmp(t, "-P") && a + 1 < argc) {
                a++;
            } else if (!strcmp(t, "-n")) {
                mi_n = 1;
            } else if (t[0] == '-' && t[1] && strchr(t, 'n') &&
                       !strchr(t, 'p') && !strchr(t, 'D') && !strchr(t, 'P') &&
                       !strchr(t, 'H')) {
                mi_n = 1;
            }
        }
        if (mi_puerto == ssh_puerto_cfg) {
            cfg_puerto = mi_puerto; cfg_n = mi_n;
            snprintf(cfg_dir, sizeof cfg_dir, "%s", mi_dir);
        } else {
            if (mi_puerto > 0) *puerto = mi_puerto;
            if (con_n) *con_n = mi_n;
            if (dir_claves && n_dir) snprintf(dir_claves, n_dir, "%s", mi_dir);
        }
    }
    closedir(d);
    if (cfg_puerto > 0) {
        *puerto = cfg_puerto;
        if (con_n) *con_n = cfg_n;
        if (dir_claves && n_dir) snprintf(dir_claves, n_dir, "%s", cfg_dir);
    }
    return n;
}
#endif

/* Lee el estado real: procesos dropbear y si su puerto está escuchando. */
static void ssh_leer(void) {
    ssh_activo_n = 0;
    ssh_dir_claves[0] = 0;
    if (es_demo) {
        ssh_activo = ssh_deseo;
        ssh_puerto = ssh_activo ? ssh_puerto_cfg : 0;
        ssh_activo_n = ssh_sin_contrasena;
        snprintf(ssh_clave, sizeof ssh_clave, "%s",
                 ssh_clave_cfg[0] ? ssh_clave_cfg
                                  : "/mnt/us/koreader/settings/SSH/authorized_keys");
        return;
    }
    ssh_activo = 0; ssh_puerto = 0; ssh_clave[0] = 0;
#ifndef _WIN32
    int pids[16], puerto = 0, con_n = 0;
    char dir_claves[160] = "";
    int n = ssh_escanear(pids, 16, &puerto, &con_n, dir_claves, sizeof dir_claves);
    if (n <= 0) { ssh_clave_por_defecto(); return; }
    if (puerto <= 0) puerto = ssh_puerto_cfg;   /* puerto por defecto del dropbear */
    ssh_puerto = puerto;
    ssh_activo = ssh_puerto_abierto(puerto) ? 1 : 0;
    ssh_activo_n = con_n ? 1 : 0;
    snprintf(ssh_dir_claves, sizeof ssh_dir_claves, "%s", dir_claves);
    if (ssh_clave_cfg[0]) ssh_clave_por_defecto();
    else if (dir_claves[0]) snprintf(ssh_clave, sizeof ssh_clave, "%s/authorized_keys", dir_claves);
    else ssh_clave_por_defecto();
#else
    ssh_clave_por_defecto();
#endif
}

#ifndef _WIN32
/* Hueco en el cortafuegos de Amazon, igual que hace el plugin SSH de KOReader:
   INPUT tcp al puerto y OUTPUT tcp desde el puerto. */
static void ssh_firewall_abrir(int puerto) {
    char cmd[640];
    snprintf(cmd, sizeof cmd,
        "iptables -C INPUT -p tcp --dport %d -m conntrack --ctstate NEW,ESTABLISHED -j ACCEPT 2>/dev/null || "
        "iptables -A INPUT -p tcp --dport %d -m conntrack --ctstate NEW,ESTABLISHED -j ACCEPT; "
        "iptables -C OUTPUT -p tcp --sport %d -m conntrack --ctstate ESTABLISHED -j ACCEPT 2>/dev/null || "
        "iptables -A OUTPUT -p tcp --sport %d -m conntrack --ctstate ESTABLISHED -j ACCEPT",
        puerto, puerto, puerto, puerto);
    errno = 0;
    int r = system(cmd);
    ssh_reg("firewall: abrir %d -> %d errno=%d", puerto, r, errno);
}

/* Cierra el hueco y limpia duplicados que hayan dejado arranques previos. */
static void ssh_firewall_cerrar(int puerto) {
    char cmd[640];
    snprintf(cmd, sizeof cmd,
        "i=0; while [ $i -lt 32 ] && iptables -D INPUT -p tcp --dport %d "
        "-m conntrack --ctstate NEW,ESTABLISHED -j ACCEPT 2>/dev/null; do i=$((i+1)); done; "
        "i=0; while [ $i -lt 32 ] && iptables -D OUTPUT -p tcp --sport %d "
        "-m conntrack --ctstate ESTABLISHED -j ACCEPT 2>/dev/null; do i=$((i+1)); done; true",
        puerto, puerto);
    errno = 0;
    int r = system(cmd);
    ssh_reg("firewall: cerrar %d -> %d errno=%d", puerto, r, errno);
}

/* Termina todos los dropbear (servidor y sesiones abiertas) y cierra el
   hueco del cortafuegos del puerto configurado. */
static void ssh_detener(void) {
    int pids[32], puerto = 0;
    int n = ssh_escanear(pids, 32, &puerto, NULL, NULL, 0);
    /* Guardar el puerto donde escuchaba antes de los escaneos siguientes:
       el último escaneo lo pone a 0 cuando ya no queda ningún dropbear. */
    int puerto_activo = puerto;
    ssh_reg("detener: %d dropbear", n);
    for (int i = 0; i < n && i < 32; i++)
        if (pids[i] > 1) kill(pids[i], SIGTERM);
    for (int espera = 0; espera < 12; espera++) {
        usleep(100000);
        if (ssh_escanear(pids, 32, &puerto, NULL, NULL, 0) <= 0) break;
    }
    n = ssh_escanear(pids, 32, &puerto, NULL, NULL, 0);
    for (int i = 0; i < n && i < 32; i++)
        if (pids[i] > 1) kill(pids[i], SIGKILL);
    if (n > 0) ssh_reg("detener: %d sobrevivieron, SIGKILL", n);
    /* Cierra el hueco del puerto configurado y también el del puerto donde
       escuchaba un dropbear ajeno a la configuración (p. ej. 2222 si la
       configuración ya es 2223), para no dejar reglas huérfanas. */
    ssh_firewall_cerrar(ssh_puerto_cfg);
    if (puerto_activo > 0 && puerto_activo != ssh_puerto_cfg)
        ssh_firewall_cerrar(puerto_activo);
    unlink(SSH_PID);
}

/* Lanza el dropbear de KOReader/JobMan en segundo plano con el puerto y las
   opciones configurados: -p <puerto>, -P <pid>, -n si se desactiva la
   comprobación de contraseña y -D <carpeta> si hay ruta propia de claves.
   Devuelve 1 si el proceso llegó a arrancar. */
static int ssh_clave_carpeta(char *b, size_t n);

static int ssh_lanzar_local(void) {
    static const char *dirs[] = { "/mnt/us/koreader", "/mnt/us/jobman/bin" };
    char puerto[16];
    snprintf(puerto, sizeof puerto, "%d", ssh_puerto_cfg);
    const char *extra = ssh_sin_contrasena ? "-n" : NULL;
    char dir_claves[192] = "";
    int clave_propia = ssh_clave_carpeta(dir_claves, sizeof dir_claves);
    for (int d = 0; d < 2; d++) {
        char ruta[256];
        snprintf(ruta, sizeof ruta, "%s/dropbear", dirs[d]);
        /* En /mnt/us (FUSE) access(X_OK) da EACCES aunque el archivo sea 0777;
           los bits de modo de stat sí son fiables. */
        struct stat st;
        if (stat(ruta, &st) != 0 || !(st.st_mode & 0111)) continue;
        ssh_reg("lanzar: fork %s puerto=%s sin_contrasena=%d", ruta, puerto, ssh_sin_contrasena);
        errno = 0;
        pid_t pid = fork();
        if (pid < 0) {
            ssh_reg("lanzar: fork fallo errno=%d", errno);
            return 0;
        }
        if (pid == 0) {
            setsid();
            if (chdir(dirs[d]) != 0) _exit(126);
            int dn = open("/dev/null", O_RDONLY);
            if (dn >= 0) { dup2(dn, 0); if (dn > 2) close(dn); }
            int lg = open(SSH_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (lg < 0) lg = open("/dev/null", O_WRONLY);
            if (lg >= 0) {
                dup2(lg, 1); dup2(lg, 2);
                if (lg > 2) close(lg);
            }
            char *argv[14];
            int na = 0;
            argv[na++] = (char *)"./dropbear";
            argv[na++] = (char *)"-E";
            argv[na++] = (char *)"-R";
            argv[na++] = (char *)"-p";
            argv[na++] = puerto;
            argv[na++] = (char *)"-P";
            argv[na++] = (char *)SSH_PID;
            if (extra) argv[na++] = (char *)extra;
            if (clave_propia) {
                argv[na++] = (char *)"-D";
                argv[na++] = dir_claves;
            }
            argv[na] = NULL;
            execv("./dropbear", argv);
            _exit(127);
        }
        int est = 0;
        pid_t w = waitpid(pid, &est, 0);
        int salida = WIFEXITED(est) ? WEXITSTATUS(est) : -1;
        ssh_reg("lanzar: waitpid=%d est=0x%x salida=%d errno=%d", (int)w, est, salida, errno);
        if (w == pid && WIFEXITED(est) && salida == 0) return 1;
        if (d == 0) {
            /* Respaldo por shell: mismo dropbear, arrancado con system(). */
            char cmd[640];
            char dcl[230] = "";
            if (clave_propia) snprintf(dcl, sizeof dcl, "-D '%s' ", dir_claves);
            snprintf(cmd, sizeof cmd,
                     "cd %s && ./dropbear -E -R -p %d -P %s %s%s</dev/null >>%s 2>&1 &",
                     dirs[d], ssh_puerto_cfg, SSH_PID,
                     ssh_sin_contrasena ? "-n " : "", dcl, SSH_LOG);
            errno = 0;
            int r = system(cmd);
            ssh_reg("lanzar: respaldo system=%d errno=%d", r, errno);
            if (r == 0) return 1;
        }
    }
    return 0;
}

static int ssh_esperar_escucha(int ms) {
    for (int t = 0; t < ms; t += 100) {
        if (ssh_puerto_abierto(ssh_puerto_cfg)) return 1;
        usleep(100000);
    }
    return ssh_puerto_abierto(ssh_puerto_cfg);
}

/* Arranca el servidor en el puerto configurado si no hay ninguno escuchando.
   Antes limpia dropbear colgados que no escuchan o que están en otro puerto. */
static int ssh_arrancar(void) {
    if (ssh_puerto_abierto(ssh_puerto_cfg)) return 1;
    int pids[16], puerto = 0;
    if (ssh_escanear(pids, 16, &puerto, NULL, NULL, 0) > 0) ssh_detener();
    ssh_firewall_abrir(ssh_puerto_cfg);
    int lanzo = ssh_lanzar_local();
    int escucha = lanzo ? ssh_esperar_escucha(2000) : 0;
    ssh_reg("arrancar: puerto=%d sin_contrasena=%d lanzo=%d escucha=%d",
            ssh_puerto_cfg, ssh_sin_contrasena, lanzo, escucha);
    return escucha;
}
#else
static void ssh_detener(void) {}
static int ssh_arrancar(void) { return 0; }
#endif

static void red_actualizar(void);

/* Activa o detiene el servidor SSH desde Ajustes de red. Deja el deseo
   guardado y confirma el estado real (escuchando o no) antes de avisar. */
static void ssh_cambiar(void) {
    if (es_demo) {
        ssh_deseo = ssh_deseo ? 0 : 1;
        ssh_habilitado = ssh_deseo;
        ssh_activo = ssh_deseo;
        ssh_puerto = ssh_activo ? ssh_puerto_cfg : 0;
        avisar(ssh_activo ? "Servidor SSH activado (demo)" : "Servidor SSH detenido (demo)");
        return;
    }
    ssh_leer();
    ssh_reg("cambiar: antes activo=%d puerto=%d", ssh_activo, ssh_puerto);
    if (ssh_activo) {
        ssh_deseo = ssh_habilitado = 0;
        ssh_config_guardar();
        ssh_detener();
        usleep(120000);
        ssh_leer();
        ssh_reg("cambiar: tras detener activo=%d", ssh_activo);
        avisar(ssh_activo ? "No se pudo detener el servidor SSH" : "Servidor SSH detenido");
    } else {
        ssh_deseo = ssh_habilitado = 1;
        ssh_config_guardar();
        ssh_ultimo_fallo = 0;
        int ok = ssh_arrancar();
        ssh_leer();
        ssh_reg("cambiar: tras arrancar ok=%d activo=%d puerto=%d", ok, ssh_activo, ssh_puerto);
        if (ok && ssh_activo) {
            char b[72];
            snprintf(b, sizeof b, "Servidor SSH activado · puerto %d", ssh_puerto);
            avisar(b);
        } else {
            avisar("Servidor SSH no disponible en este Kindle");
        }
    }
}

/* Aplica un puerto nuevo: si Lino mantiene el servidor activo, lo detiene
   (cierra el hueco del puerto anterior), guarda y lo relanza en el nuevo.
   Devuelve 1 si el cambio quedó aplicado (o si el servidor está parado). */
static int ssh_aplicar_puerto(int nuevo) {
    if (es_demo) {
        ssh_puerto_cfg = nuevo;
        ssh_leer();
        return 1;
    }
    ssh_leer();
    if (nuevo == ssh_puerto_cfg) return 1;
    ssh_reg("puerto: %d -> %d (deseo=%d activo=%d)", ssh_puerto_cfg, nuevo, ssh_deseo, ssh_activo);
    if (ssh_deseo) ssh_detener();
    ssh_puerto_cfg = nuevo;
    ssh_config_guardar();
    int ok = 1;
    if (ssh_deseo) {
        ssh_ultimo_fallo = 0;
        ok = ssh_arrancar();
    }
    ssh_leer();
    ssh_reg("puerto: tras aplicar ok=%d activo=%d puerto=%d", ok, ssh_activo, ssh_puerto);
    return ok && (!ssh_deseo || ssh_activo);
}

/* Igual para «Sin comprobación de contraseña» (-n): se guarda y, si Lino
   mantiene el servidor activo, se reinicia para que el cambio surta efecto
   de inmediato. */
static int ssh_aplicar_sin_contrasena(int activar) {
    if (es_demo) {
        ssh_sin_contrasena = activar;
        return 1;
    }
    if (ssh_sin_contrasena == activar) return 1;
    ssh_sin_contrasena = activar;
    ssh_config_guardar();
    if (!ssh_deseo) return 1;
    ssh_reg("sin_contrasena: %d", activar);
    ssh_detener();
    ssh_ultimo_fallo = 0;
    int ok = ssh_arrancar();
    ssh_leer();
    ssh_reg("sin_contrasena: tras aplicar ok=%d activo=%d puerto=%d", ok, ssh_activo, ssh_puerto);
    return ok && ssh_activo;
}

/* Carpeta que contiene authorized_keys a partir de la ruta propia
   (dropbear recibe la carpeta con -D). Devuelve 0 si la ruta no vale. */
static int ssh_clave_carpeta(char *b, size_t n) {
    if (!ssh_clave_cfg[0]) return 0;
    size_t l = strlen(ssh_clave_cfg);
    static const char nombre[] = "/authorized_keys";
    size_t nl = sizeof nombre - 1;
    if (l <= nl || strcmp(ssh_clave_cfg + l - nl, nombre) != 0) return 0;
    size_t dl = l - nl;
    if (dl >= n) return 0;
    memcpy(b, ssh_clave_cfg, dl);
    b[dl] = 0;
    return 1;
}

static int ssh_aplicar_clave(const char *ruta) {
    char antigua[sizeof ssh_clave_cfg];
    snprintf(antigua, sizeof antigua, "%s", ssh_clave_cfg);
    if (ruta && ruta[0]) {
        if (ruta[0] != '/' || strlen(ruta) >= sizeof ssh_clave_cfg) return 0;
        snprintf(ssh_clave_cfg, sizeof ssh_clave_cfg, "%s", ruta);
        char dir[192];
        if (!ssh_clave_carpeta(dir, sizeof dir)) {
            snprintf(ssh_clave_cfg, sizeof ssh_clave_cfg, "%s", antigua);
            return 0;
        }
    } else {
        ssh_clave_cfg[0] = 0;
    }
    ssh_config_guardar();
    /* Hecho falta reiniciar el servidor: dropbear fija la carpeta de claves al
       arrancar con -D. */
    if (!es_demo && ssh_deseo && strcmp(antigua, ssh_clave_cfg) != 0) {
        ssh_reg("clave: reiniciar servidor (%s -> %s)", antigua[0] ? antigua : "auto",
                ssh_clave_cfg[0] ? ssh_clave_cfg : "auto");
        ssh_detener();
        ssh_ultimo_fallo = 0;
        int ok = ssh_arrancar();
        ssh_leer();
        if (!ok || !ssh_activo) return 0;
    } else {
        ssh_leer();
    }
    ssh_reg("clave: %s -> %s", ssh_clave_cfg[0] ? ssh_clave_cfg : "auto", ssh_clave);
    return 1;
}

/* ¿El dropbear activo usa la configuración actual (puerto, -n y carpeta de
   claves)? Devuelve 1 si coincide; si no, deja el motivo en motivo. */
static int ssh_usa_cfg_actual(char *motivo, size_t n) {
    if (!ssh_activo) { snprintf(motivo, n, "no escucha"); return 0; }
    if (ssh_puerto != ssh_puerto_cfg) {
        snprintf(motivo, n, "puerto %d en vez de %d", ssh_puerto, ssh_puerto_cfg);
        return 0;
    }
    if ((ssh_activo_n ? 1 : 0) != (ssh_sin_contrasena ? 1 : 0)) {
        snprintf(motivo, n, "-n=%d en vez de %d", ssh_activo_n, ssh_sin_contrasena);
        return 0;
    }
    char dir_esp[192] = "";
    int propia = ssh_clave_carpeta(dir_esp, sizeof dir_esp);
    if (propia && strcmp(dir_esp, ssh_dir_claves) != 0) {
        snprintf(motivo, n, "claves en %s en vez de %s",
                 ssh_dir_claves[0] ? ssh_dir_claves : "auto", dir_esp);
        return 0;
    }
    if (!propia && ssh_dir_claves[0]) {
        snprintf(motivo, n, "claves en %s en vez de auto", ssh_dir_claves);
        return 0;
    }
    return 1;
}

/* Vigilancia periódica (también al arrancar Lino): si Lino mantiene SSH y
   deja de escuchar, o el dropbear activo no usa la configuración actual
   (puerto, -n, carpeta de claves), lo reinicia (con espera de 15 s entre
   fallos para no castigar el sistema). */
static void ssh_vigilar(lv_timer_t *t) {
    (void)t;
    if (es_demo || !ssh_deseo) return;
    uint32_t ahora = lv_tick_get();
    if (ssh_ultimo_fallo && ahora - ssh_ultimo_fallo < 15000) return;
    ssh_leer();
    char motivo[160];
    if (ssh_usa_cfg_actual(motivo, sizeof motivo)) {
        if (ssh_ultimo_fallo) ssh_reg("vigilar: SSH volvio a estar activo (puerto %d)", ssh_puerto);
        ssh_ultimo_fallo = 0;
        return;
    }
    ssh_reg("vigilar: %s (config puerto=%d n=%d clave=%s; activo puerto=%d n=%d clave=%s), reinicio",
            motivo, ssh_puerto_cfg, ssh_sin_contrasena,
            ssh_clave_cfg[0] ? ssh_clave_cfg : "auto",
            ssh_puerto, ssh_activo_n, ssh_dir_claves[0] ? ssh_dir_claves : "auto");
    /* Si ya escucha en el puerto configurado pero con otras opciones, hay que
       detenerlo antes: ssh_arrancar() no toca un puerto que ya escucha. */
    if (ssh_activo && ssh_puerto == ssh_puerto_cfg) ssh_detener();
    int ok = ssh_arrancar();
    ssh_leer();
    ssh_reg("vigilar: resultado ok=%d activo=%d puerto=%d", ok, ssh_activo, ssh_puerto);
    if (!ok || !ssh_activo) {
        ssh_ultimo_fallo = lv_tick_get();
        if (!ssh_ultimo_fallo) ssh_ultimo_fallo = 1;
    } else {
        ssh_ultimo_fallo = 0;
    }
    if (red_wifi_val) red_actualizar();
}

static void red_actualizar(void) {
    if (red_wifi_val)
        lv_label_set_text(red_wifi_val, est_wifi == 1 ? "Conectado"
                             : est_wifi == 0 ? "Desconectado" : "Sin conexión");
    if (red_ip_val) {
        char ip[48];
        red_ip_leer(ip, sizeof ip);
        lv_label_set_text(red_ip_val, ip);
    }
    if (red_ssh_val) {
        char b[80];
        if (ssh_activo) {
            if (ssh_puerto > 0) snprintf(b, sizeof b, "Activo · puerto %d", ssh_puerto);
            else snprintf(b, sizeof b, "Activo");
        } else {
            snprintf(b, sizeof b, "Inactivo");
        }
        lv_label_set_text(red_ssh_val, b);
    }
    if (red_puerto_val) {
        char b[16];
        snprintf(b, sizeof b, "%d", ssh_puerto_cfg);
        lv_label_set_text(red_puerto_val, b);
    }
    if (red_auto_val) lv_label_set_text(red_auto_val, ssh_auto ? "Sí" : "No");
    if (red_pass_val) lv_label_set_text(red_pass_val, ssh_sin_contrasena ? "Desactivada (peligro)" : "Activada");
    if (red_clave_modo_val) lv_label_set_text(red_clave_modo_val, ssh_clave_cfg[0] ? "Propia" : "Automática");
    if (red_clave_val)
        lv_label_set_text(red_clave_val, ssh_clave[0] ? ssh_clave : "Sin clave configurada");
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
    lv_obj_set_style_border_width(b, U(2), 0);
    lv_obj_set_style_border_color(b, LINEA, 0);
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
        lv_obj_set_style_border_width(v, U(2), 0);
        lv_obj_set_style_border_color(v, LINEA, 0);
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
        lv_obj_set_style_border_width(cb, U(2), 0);
        lv_obj_set_style_border_color(cb, LINEA, 0);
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
    lv_obj_set_style_border_width(cer, U(2), 0);
    lv_obj_set_style_border_color(cer, LINEA, 0);
    lv_obj_set_style_radius(cer, LV_RADIUS_CIRCLE, 0);
    pulsable(cer, al_panel_cerrar_btn, NULL);
    lv_obj_t *cu = imagen(cer, &li_chevron_up, TINTA);
    lv_image_set_scale(cu, 130);
    lv_obj_align(cu, LV_ALIGN_LEFT_MID, U(22), 0);
    texto_en(cer, f_app, "Cerrar", U(68), U(16), TINTA);
    lv_obj_t *cfg = caja_clic(cab);
    lv_obj_set_size(cfg, U(96), U(96));
    lv_obj_align(cfg, LV_ALIGN_RIGHT_MID, -(U(44) + U(166) + U(14)), 0);
    lv_obj_set_style_bg_opa(cfg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cfg, NUBE, 0);
    lv_obj_set_style_bg_color(cfg, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(cfg, U(2), 0);
    lv_obj_set_style_border_color(cfg, LINEA, 0);
    lv_obj_set_style_radius(cfg, LV_RADIUS_CIRCLE, 0);
    pulsable(cfg, al_abrir_ajustes_panel, NULL);
    lv_obj_t *gi = imagen(cfg, &li_settings, TINTA);
    lv_image_set_scale(gi, 180);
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
    lv_obj_set_style_border_width(b3, U(2), 0);
    lv_obj_set_style_border_color(b3, LINEA, 0);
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
    lv_obj_set_style_border_width(b4, U(2), 0);
    lv_obj_set_style_border_color(b4, LINEA, 0);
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
    lv_obj_set_style_border_width(br, U(2), 0);
    lv_obj_set_style_border_color(br, LINEA, 0);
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
    lv_obj_set_style_bg_color(p_slider, lv_color_hex(0xE2E2E2), LV_PART_MAIN);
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
    if (pagina_tipo == 3 || pagina_tipo == 4 || pagina_tipo == 5 || pagina_tipo == 6) {
        lino_abrir_ajustes();
        return;
    }
    act_olvidar();
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    pagina_tipo = 0;
    aj_wifi_val = aj_brillo_val = NULL;
    red_wifi_val = red_ip_val = red_ssh_val = red_clave_val = NULL;
    red_puerto_val = red_auto_val = red_pass_val = red_clave_modo_val = NULL;
    kp_limpiar();
}

static lv_obj_t *pagina_crear(const char *titulo, int tipo) {
    act_olvidar();
    if (pagina) { lv_obj_delete(pagina); pagina = NULL; }
    /* Las etiquetas de estado de Ajustes dejan de existir con su página. Si no
       se limpian, el temporizador de 20 s intenta actualizarlas ya liberadas. */
    aj_wifi_val = aj_brillo_val = NULL;
    red_wifi_val = red_ip_val = red_ssh_val = red_clave_val = NULL;
    red_puerto_val = red_auto_val = red_pass_val = red_clave_modo_val = NULL;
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
    lv_obj_set_style_border_width(bt, U(2), 0);
    lv_obj_set_style_border_color(bt, LINEA, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, pagina_cerrar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_back, TINTA);
    lv_obj_center(bi);
    texto_en(pagina, f_pag_tit, titulo, U(140), U(34), TINTA);
    return pagina;
}

static void al_ajuste_wifi(lv_event_t *e) { (void)e; al_wifi(NULL); if (pagina_tipo == 1) lino_abrir_ajustes(); }
static void al_ajuste_red(lv_event_t *e) { (void)e; lino_abrir_red(); }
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
    lv_obj_set_style_border_width(ning, U(2), 0);
    lv_obj_set_style_border_color(ning, LINEA, 0);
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
        lv_obj_set_style_border_width(c, elegido ? U(5) : U(2), 0);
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
    y += U(120);
    pagina_fila(pagina, y, &li_red, "Ajustes de red", NULL, al_ajuste_red);
    y += U(120);
    char bl[48];
    brillo_etiqueta(bl, sizeof bl, est_brillo);
    aj_brillo_val = pagina_fila(pagina, y, &li_sun, "Brillo", bl, al_ajuste_brillo);
    y += U(120);
    char vf[64];
    const char *sf = lino_fondo_elegido("inicio");
    if (!sf || !*sf) snprintf(vf, sizeof vf, "Ninguno");
    else if (!lino_fondo_buscar("inicio", sf)) snprintf(vf, sizeof vf, "No disponible");
    else snprintf(vf, sizeof vf, "%.26s", sf);
    pagina_fila(pagina, y, &li_fondo, "Fondo de pantalla", vf, al_ajuste_fondo);
    y += U(120);
    sf = lino_fondo_elegido("reposo");
    if (!sf || !*sf) snprintf(vf, sizeof vf, "Ninguno");
    else if (!lino_fondo_buscar("reposo", sf)) snprintf(vf, sizeof vf, "No disponible");
    else snprintf(vf, sizeof vf, "%.26s", sf);
    pagina_fila(pagina, y, &li_moon, "Imagen de reposo", vf, al_ajuste_reposo);
    y += U(120);
    int na = lino_apps_total();
    char ca[48];
    if (na <= 0) snprintf(ca, sizeof ca, "Ninguna");
    else snprintf(ca, sizeof ca, "%d app%s", na, na == 1 ? "" : "s");
    pagina_fila(pagina, y, &li_apps, "Aplicaciones", ca, al_ajuste_apps);
    y += U(120);
    pagina_fila(pagina, y, &li_info, "Acerca de Lino", "Lino " LINO_VERSION, al_ajuste_acerca);
    y += U(120);
    pagina_fila(pagina, y, &li_refresh, "Actualizar Lino", "Buscar", al_ajuste_actualizar);
    y += U(120);
    pagina_fila(pagina, y, &li_refresh, "Actualizar pantalla", NULL, al_ajuste_refrescar);
    y += U(120);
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

/* ------------------------------------------------------------------ */
/* Ajustes de red: Wi-Fi, dirección IP y servidor SSH                  */
/* ------------------------------------------------------------------ */

static void red_wifi_cb(lv_event_t *e) {
    (void)e;
    int antes = est_wifi;
    al_wifi(NULL);
    avisar(antes == 1 ? "Wi-Fi desactivado" : "Wi-Fi activado");
    red_actualizar();
}

static void red_ip_cb(lv_event_t *e) { (void)e; red_actualizar(); }

static void red_ssh_cb(lv_event_t *e) { (void)e; ssh_cambiar(); red_actualizar(); }

static void red_ssh_auto_cb(lv_event_t *e) {
    (void)e;
    ssh_auto = ssh_auto ? 0 : 1;
    ssh_config_guardar();
    avisar(ssh_auto ? "SSH se iniciará con Lino" : "SSH no se iniciará con Lino");
    red_actualizar();
}

static void red_ssh_pass_cb(lv_event_t *e) {
    (void)e;
    int activar = ssh_sin_contrasena ? 0 : 1;
    int ok = ssh_aplicar_sin_contrasena(activar);
    if (!ok) avisar("No se pudo reiniciar el servidor SSH");
    else avisar(activar ? "Comprobación de contraseña: desactivada"
                        : "Comprobación de contraseña: activada");
    red_actualizar();
}

static void red_reabrir_async(void *p) {
    (void)p;
    lino_abrir_red();
}

static void red_puerto_cb(lv_event_t *e) { (void)e; lino_abrir_puerto_ssh(); }
static void ssh_dlg_abrir(int modo);
static void red_clave_cb(lv_event_t *e) { (void)e; ssh_dlg_abrir(1); }

/* --- Diálogo para cambiar puerto SSH o ruta de authorized_keys -------- */

static lv_obj_t *ssh_dlg, *ssh_dlg_ta, *ssh_dlg_kb;
static int ssh_dlg_modo;   /* 0 = puerto, 1 = ruta de authorized_keys */

static void ssh_dlg_cerrar(void) {
    kt_liberar();
    if (ssh_dlg) { lv_obj_delete(ssh_dlg); ssh_dlg = NULL; }
    ssh_dlg_ta = NULL;
    ssh_dlg_kb = NULL;
    kp_limpiar();
}

static void ssh_dlg_cancelar_cb(lv_event_t *e) { (void)e; ssh_dlg_cerrar(); }

static void ssh_dlg_aplicar(void) {
    if (!ssh_dlg_ta) return;
    const char *t = lv_textarea_get_text(ssh_dlg_ta);
    int modo = ssh_dlg_modo;
    if (modo == 1) {
        /* Ruta de authorized_keys: vacía = detección automática. */
        if (t && t[0] && t[0] != '/') { avisar("La ruta debe empezar por /"); return; }
        if (t && t[0]) {
            size_t l = strlen(t);
            static const char fin[] = "/authorized_keys";
            if (l <= sizeof fin - 1 || strcmp(t + l - (sizeof fin - 1), fin) != 0) {
                avisar("La ruta debe terminar en /authorized_keys");
                return;
            }
        }
        char ruta[192];
        snprintf(ruta, sizeof ruta, "%s", t ? t : "");
        ssh_dlg_cerrar();
        int ok = ssh_aplicar_clave(ruta);
        avisar(ok ? (ruta[0] ? "Clave pública SSH actualizada" : "Clave SSH: ruta automática")
                  : "No se pudo guardar la ruta");
        lv_async_call(red_reabrir_async, NULL);
        return;
    }
    if (!t || !t[0]) { avisar("Escribe un puerto"); return; }
    char *fin = NULL;
    long v = strtol(t, &fin, 10);
    if (!fin || *fin || v < 1 || v > 65535) { avisar("Puerto no válido (1-65535)"); return; }
    ssh_dlg_cerrar();
    int ok = ssh_aplicar_puerto((int)v);
    avisar(ok ? "Puerto SSH actualizado" : "No se pudo aplicar el puerto SSH");
    /* Diferido: el clic viene del propio diálogo que acabamos de borrar. */
    lv_async_call(red_reabrir_async, NULL);
}

static void ssh_dlg_aplicar_async(void *p) {
    (void)p;
    ssh_dlg_aplicar();
}

static void ssh_dlg_guardar_cb(lv_event_t *e) {
    (void)e;
    /* Diferido para no destruir el teclado dentro de su propio evento. */
    lv_async_call(ssh_dlg_aplicar_async, NULL);
}

static void ssh_dlg_enter_cb(lv_event_t *e) { ssh_dlg_guardar_cb(e); }

static void ssh_dlg_abrir(int modo) {
    if (ssh_dlg) return;
    ssh_dlg_modo = modo;
    ssh_dlg = caja_clic(lv_layer_top());
    lv_obj_set_size(ssh_dlg, W, H);
    lv_obj_set_style_bg_opa(ssh_dlg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ssh_dlg, BLANCO, 0);

    lv_obj_t *bt = caja_clic(ssh_dlg);
    lv_obj_set_size(bt, U(78), U(78));
    lv_obj_set_pos(bt, U(40), U(30));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, NUBE, 0);
    lv_obj_set_style_border_width(bt, U(2), 0);
    lv_obj_set_style_border_color(bt, LINEA, 0);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    pulsable(bt, ssh_dlg_cancelar_cb, NULL);
    lv_obj_t *bi = imagen(bt, &li_close, TINTA);
    lv_obj_center(bi);
    texto_en(ssh_dlg, f_pag_tit, modo ? "Clave pública SSH" : "Puerto SSH", U(140), U(34), TINTA);

    lv_obj_t *sv = caja_clic(ssh_dlg);
    lv_obj_set_size(sv, U(220), U(64));
    lv_obj_set_pos(sv, W - U(52) - U(220), U(32));
    lv_obj_set_style_bg_opa(sv, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sv, TINTA, 0);
    lv_obj_set_style_radius(sv, LV_RADIUS_CIRCLE, 0);
    pulsable(sv, ssh_dlg_guardar_cb, NULL);
    lv_obj_t *sl = texto(sv, f_app, "Guardar");
    lv_obj_set_style_text_color(sl, BLANCO, 0);
    lv_obj_center(sl);

    texto_en(ssh_dlg, f_cuerpo, modo ? "Ruta completa de tu archivo authorized_keys."
                                       : "Puerto TCP donde escucha el servidor SSH (1-65535).",
             U(52), U(140), GRIS);
    texto_en(ssh_dlg, f_micro, modo ? "RUTA" : "PUERTO", U(52), U(206), GRIS_2);
    ssh_dlg_ta = lv_textarea_create(ssh_dlg);
    lv_obj_set_pos(ssh_dlg_ta, U(52), U(236));
    lv_obj_set_size(ssh_dlg_ta, U(968), U(96));
    lv_textarea_set_one_line(ssh_dlg_ta, true);
    lv_textarea_set_max_length(ssh_dlg_ta, modo ? 180 : 5);
    if (!modo) lv_textarea_set_accepted_chars(ssh_dlg_ta, "0123456789");
    lv_textarea_set_placeholder_text(ssh_dlg_ta, modo ? "/mnt/us/koreader/settings/SSH/authorized_keys" : "2222");
    lv_obj_set_style_bg_opa(ssh_dlg_ta, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ssh_dlg_ta, NUBE, 0);
    lv_obj_set_style_border_width(ssh_dlg_ta, U(2), 0);
    lv_obj_set_style_border_color(ssh_dlg_ta, LINEA, 0);
    lv_obj_set_style_radius(ssh_dlg_ta, U(26), 0);
    lv_obj_set_style_pad_left(ssh_dlg_ta, U(24), 0);
    lv_obj_set_style_pad_right(ssh_dlg_ta, U(24), 0);
    lv_obj_set_style_pad_top(ssh_dlg_ta, U(20), 0);
    lv_obj_set_style_pad_bottom(ssh_dlg_ta, U(20), 0);
    lv_obj_set_style_text_font(ssh_dlg_ta, f_peq, 0);
    lv_obj_set_style_text_color(ssh_dlg_ta, TINTA, 0);
    lv_obj_set_style_text_color(ssh_dlg_ta, GRIS_2, LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_text_font(ssh_dlg_ta, f_peq, LV_PART_TEXTAREA_PLACEHOLDER);

    texto_en(ssh_dlg, f_texto, modo ? "Vacío = buscar la ruta automáticamente."
                                       : "Toca 123 en el teclado para escribir números.",
             U(52), U(356), GRIS_2);
    texto_en(ssh_dlg, f_texto, modo ? "Se usa en cada inicio de sesión SSH nuevo."
                                       : "Al guardar se reinicia el servidor si está activo.",
             U(52), U(394), GRIS_2);

    /* Teclado general (el mismo de Nuevo evento); Montserrat 28 para ⇧ ⌫ ↵. */
    teclado_fallback((lv_font_t *)f_peq);
    teclado_fallback((lv_font_t *)f_app);
    ssh_dlg_kb = kt_crear(ssh_dlg, (lv_font_t *)f_peq, (lv_font_t *)f_app);
    lv_obj_align(ssh_dlg_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_event_cb(ssh_dlg_kb, ssh_dlg_enter_cb, LV_EVENT_READY, NULL);
    char pb[192];
    if (modo) snprintf(pb, sizeof pb, "%s", ssh_clave_cfg);
    else snprintf(pb, sizeof pb, "%d", ssh_puerto_cfg);
    lv_textarea_set_text(ssh_dlg_ta, pb);
    lv_textarea_set_cursor_pos(ssh_dlg_ta, LV_TEXTAREA_CURSOR_LAST);
    kt_set_campo(ssh_dlg_kb, ssh_dlg_ta);
    kp_limpiar();
}

void lino_abrir_puerto_ssh(void) { ssh_dlg_abrir(0); }

void lino_abrir_red(void) {
    if (ssh_dlg) ssh_dlg_cerrar();
    lino_cerrar_cajon();
    if (panel) { lv_obj_delete(panel); panel = NULL; panel_hora = panel_fecha = NULL; }
    pagina_crear("Ajustes de red", 6);
    ssh_leer();
    int y = U(136);
    red_wifi_val = pagina_fila(pagina, y, &li_wifi, "Wi-Fi", "", red_wifi_cb);
    y += U(120);
    red_ip_val = pagina_fila(pagina, y, &li_red, "Dirección IP", "", red_ip_cb);
    y += U(120);
    red_ssh_val = pagina_fila(pagina, y, &li_ssh, "Servidor SSH", "", red_ssh_cb);
    y += U(120);
    red_puerto_val = pagina_fila(pagina, y, &li_red, "Puerto SSH", "", red_puerto_cb);
    y += U(120);
    red_auto_val = pagina_fila(pagina, y, &li_refresh, "Iniciar SSH con Lino", "", red_ssh_auto_cb);
    y += U(120);
    red_pass_val = pagina_fila(pagina, y, &li_ssh, "Sin comprobación de contraseña", "", red_ssh_pass_cb);
    y += U(120);
    red_clave_modo_val = pagina_fila(pagina, y, &li_ssh, "Archivo de claves", "", red_clave_cb);
    y += U(128);
    lv_obj_t *card = caja(pagina);
    lv_obj_set_pos(card, U(48), y);
    lv_obj_set_size(card, U(976), U(280));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, NUBE, 0);
    lv_obj_set_style_border_width(card, U(2), 0);
    lv_obj_set_style_border_color(card, LINEA, 0);
    lv_obj_set_style_radius(card, U(26), 0);
    texto_en(card, f_app, "Clave pública SSH", U(32), U(28), TINTA);
    red_clave_val = texto_en(card, f_micro, "", U(32), U(80), GRIS);
    lv_obj_set_width(red_clave_val, U(912));
    lv_label_set_long_mode(red_clave_val, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_t *ayuda = texto_en(card, f_texto,
             "Copia ahí tu clave pública (authorized_keys) para entrar por SSH "
             "como root. Lino vigila el servidor cada 3 s y lo relanza si deja "
             "de escuchar.",
             U(32), U(152), GRIS_2);
    lv_obj_set_width(ayuda, U(912));
    lv_label_set_long_mode(ayuda, LV_LABEL_LONG_MODE_WRAP);
    red_actualizar();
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
    lv_obj_set_style_border_width(card, U(2), 0);
    lv_obj_set_style_border_color(card, LINEA, 0);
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
        lv_obj_set_style_border_width(p, U(2), 0);
        lv_obj_set_style_border_color(p, LINEA, 0);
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
    default: principal = 3; break;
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
    lv_obj_set_style_border_width(card, U(2), 0);
    lv_obj_set_style_border_color(card, LINEA, 0);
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
    lv_obj_set_style_border_width(act_btn2, U(2), 0);
    lv_obj_set_style_border_color(act_btn2, LINEA, 0);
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

/* Menú de toque prolongado de los widgets (definido más abajo). */
static int widget_clic_suprimido(void);
static void widget_largo_cb(lv_event_t *e);
static void widget_marcar_largo(lv_obj_t *raiz, const char *id);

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
    if (widget_clic_suprimido()) return;
    int d = (int)(intptr_t)lv_event_get_user_data(e);
    cal_sel_a = cal_vista_a; cal_sel_m = cal_vista_m; cal_sel_d = d;
    calendario_refrescar();
}

static void cal_semana_cb(lv_event_t *e) {
    if (widget_clic_suprimido()) return;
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
    if (widget_clic_suprimido()) return;
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    cal_mover_mes(delta);
    calendario_refrescar();
}

static void cal_hoy_cb(lv_event_t *e) {
    (void)e;
    if (widget_clic_suprimido()) return;
    int a, m, d;
    cal_hoy(&a, &m, &d);
    cal_vista_a = cal_sel_a = a; cal_vista_m = cal_sel_m = m; cal_sel_d = d;
    calendario_refrescar();
}

static void cal_widget_abrir_cb(lv_event_t *e) {
    (void)e;
    if (widget_clic_suprimido()) return;
    cal_app_abrir();
}
static void cal_widget_agregar_cb(lv_event_t *e) {
    (void)e;
    if (widget_clic_suprimido()) return;
    cal_dialogo_abrir();
}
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
    lv_obj_set_style_border_width(b, U(2), 0);
    lv_obj_set_style_border_color(b, LINEA, 0);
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
    widget_marcar_largo(cal_widget, "calendario");
}

/* ------------------------------------------------------------------ */
/* Widgets de Inicio y Agenda: configuración y menú de toque largo     */
/* ------------------------------------------------------------------ */

static int pagina_actual;

typedef struct {
    const char *id;             /* id persistido en config/inicio.tsv */
    const char *nombre;         /* nombre visible */
    int pagina;                 /* 0 = Inicio, 1 = Agenda */
    int x, y;                   /* posición por defecto (1072x1448) */
    int var_def;                /* variante por defecto */
    int w[3], h[3];             /* tamaño en unidades de diseño */
    const char *var_nom[3];     /* nombres de las variantes */
    const char *var_dim[3];     /* medida visible de cada variante */
} LinoWidgetDef;

#define WIDGET_ANCHO_DIS 1072
#define WIDGET_ALTO_DIS 1448

static const LinoWidgetDef WIDGETS[] = {
    {"biblia", "Bible Study Hub", 0, 52, 344, 0,
     {968, 968, 968}, {146, 224, 300},
     {"Pequeño", "Mediano", "Grande"}, {"968 × 146", "968 × 224", "968 × 300"}},
    {"notas", "Notas · KindlePad", 0, 52, 526, 1,
     {480, 976, 976}, {300, 300, 480},
     {"Pequeño", "Mediano", "Grande"}, {"480 × 300", "976 × 300", "976 × 480"}},
    {"calendario", "Calendario", 1, 48, 186, 2,
     {480, 976, 976}, {480, 480, 976},
     {"Pequeño", "Mediano", "Grande"}, {"2 × 2", "4 × 2", "4 × 4"}},
};
#define N_WIDGETS_DEF ((int)(sizeof WIDGETS / sizeof WIDGETS[0]))

static const LinoMiniApp *widget_notas_app(void) {
    for (int i = 0; i < lino_apps_total(); i++) {
        LinoMiniApp *a = lino_app(i);
        if (a && strcmp(a->widget, "notas") == 0) return a;
    }
    return NULL;
}

static int widget_def_disponible(const LinoWidgetDef *d) {
    if (!d) return 0;
    if (strcmp(d->id, "notas") == 0) return widget_notas_app() != NULL;
    return 1;
}

static const LinoWidgetDef *widget_def_por_id(const char *id) {
    if (!id) return NULL;
    for (int i = 0; i < N_WIDGETS_DEF; i++)
        if (strcmp(WIDGETS[i].id, id) == 0) return &WIDGETS[i];
    return NULL;
}

static void widget_conf_ajustar(const LinoWidgetDef *d, LinoWidgetConf *c) {
    int w = d->w[c->variante], h = d->h[c->variante];
    if (c->x < 0) c->x = 0;
    if (c->y < 0) c->y = 0;
    if (c->x > WIDGET_ANCHO_DIS - w) c->x = WIDGET_ANCHO_DIS - w;
    if (c->y > WIDGET_ALTO_DIS - h) c->y = WIDGET_ALTO_DIS - h;
}

/* Rellena la configuración efectiva de un widget: lo guardado o, si falta,
   los valores por defecto. La posición se limita a la pantalla. */
static void widget_conf_efectiva(const LinoWidgetDef *d, LinoWidgetConf *c) {
    memset(c, 0, sizeof *c);
    snprintf(c->id, sizeof c->id, "%s", d->id);
    c->pagina = d->pagina;
    c->variante = d->var_def;
    c->x = d->x;
    c->y = d->y;
    c->visible = 1;
    LinoWidgetConf g;
    if (lino_widget_conf_cargar(d->id, &g)) {
        if (g.variante >= 0 && g.variante <= 2) c->variante = g.variante;
        if (g.x >= 0 && g.y >= 0) { c->x = g.x; c->y = g.y; }
        c->visible = g.visible ? 1 : 0;
    }
    widget_conf_ajustar(d, c);
}

static void widget_conf_guardar_efectiva(const LinoWidgetDef *d, const LinoWidgetConf *c) {
    lino_widget_conf_guardar(d->id, d->pagina, c->variante, c->x, c->y, c->visible);
}

static void al_abrir_biblia(lv_event_t *e);
static void reconstruir_pagina_widgets(int pagina);
static void inicio_organizar_abrir(void);

/* --- Menú flotante de un widget (mismo patrón que el menú del dock) --- */

#define WM_ANCHO 640
#define WM_FILA_ALTO 80
#define WM_FILA_PASO 88
#define WM_PASO_MOVER 48

static lv_obj_t *wm;
static char wm_id[LINO_TAM_WIDGET_ID];
static int wm_modo;              /* 0 principal, 1 mover, 2 tamaño */
static uint32_t wm_largo_tick;

static int widget_clic_suprimido(void) {
    return wm_largo_tick && lv_tick_elaps(wm_largo_tick) < 1200;
}

static void wm_cerrar(void) {
    if (wm) { lv_obj_delete(wm); wm = NULL; }
    kp_limpiar();
}

/* Cerrar y redibujar el menú se difiere con lv_async_call: las acciones se
   disparan desde filas del propio menú y no se debe borrar su contenedor
   dentro del evento de clic. */
static void wm_cerrar_async(void *p) { (void)p; wm_cerrar(); }

static void wm_fondo_cb(lv_event_t *e) {
    if (lv_event_get_target(e) != wm) return;
    lv_async_call(wm_cerrar_async, NULL);
}

/* La tarjeta traga los clics en su fondo (título, separadores) para que no
   lleguen al velo y cierren el menú por accidente. */
static void wm_sheet_cb(lv_event_t *e) { (void)e; }

static void wm_fila(lv_obj_t *p, int y, int ancho, const char *txt, const char *sub,
                    lv_event_cb_t cb, int op, int activo) {
    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, U(24), y);
    lv_obj_set_size(c, ancho - U(48), U(WM_FILA_ALTO));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, activo ? TINTA : NUBE, 0);
    lv_obj_set_style_bg_color(c, activo ? TINTA_2 : PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(c, U(2), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
    lv_obj_set_style_radius(c, U(24), 0);
    pulsable(c, cb, (void *)(intptr_t)op);
    lv_obj_t *l = texto_en(c, f_app, txt, U(28), 0, activo ? BLANCO : TINTA);
    lv_obj_set_width(l, ancho - U(48) - U(56) - U(28));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(f_app));
    if (sub) {
        lv_obj_set_y(l, U(7));
        lv_obj_t *s = texto_en(c, f_micro, sub, U(28), U(43), activo ? lv_color_hex(0xC8C8C8) : GRIS);
        lv_obj_set_width(s, ancho - U(48) - U(56) - U(28));
        lv_label_set_long_mode(s, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(s, lv_font_get_line_height(f_micro));
    } else {
        lv_obj_align(l, LV_ALIGN_LEFT_MID, U(28), 0);
    }
    if (activo) {
        lv_obj_t *ck = texto_en(c, f_app, "✓", 0, 0, BLANCO);
        lv_obj_align(ck, LV_ALIGN_RIGHT_MID, -U(24), 0);
    }
}

static int wm_filas(void) {
    return wm_modo == 0 ? 4 : wm_modo == 1 ? 5 : 4;
}

static void wm_dibujar(void);
static void wm_dibujar_async(void *p) { (void)p; wm_dibujar(); }
static void wm_accion_cb(lv_event_t *e);
static void wm_mover_cb(lv_event_t *e);
static void wm_tamano_cb(lv_event_t *e);

static void wm_dibujar(void) {
    if (!wm) return;
    const LinoWidgetDef *d = widget_def_por_id(wm_id);
    if (!d) { wm_cerrar(); return; }
    lv_obj_clean(wm);

    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    int ancho = U(WM_ANCHO);
    int alto = U(134) + wm_filas() * U(WM_FILA_PASO);
    int wx = U(c.x), wy = U(c.y), ww = U(d->w[c.variante]), wh = U(d->h[c.variante]);
    int x = wx + (ww - ancho) / 2;
    if (x < U(24)) x = U(24);
    if (x + ancho > W - U(24)) x = W - ancho - U(24);
    int y = wy + wh + U(16);
    if (y + alto > H - U(24)) {
        int arriba = wy - alto - U(16);
        if (arriba >= U(24)) {
            y = arriba;
        } else {
            y = H - U(24) - alto;
            if (y < U(24)) y = U(24);
        }
    }

    lv_obj_t *sheet = caja_clic(wm);
    lv_obj_add_event_cb(sheet, wm_sheet_cb, LV_EVENT_CLICKED, NULL);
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

    int ry = U(118);
    if (wm_modo == 0) {
        texto_en(sheet, f_tarj_tit, d->nombre, U(56), U(30), TINTA);
        texto_en(sheet, f_micro, "WIDGET · MANTÉN PULSADO PARA EDITAR", U(56), U(80), GRIS_2);
        wm_fila(sheet, ry, ancho, "Eliminar del fondo", NULL, wm_accion_cb, 1, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Mover", NULL, wm_accion_cb, 2, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Cambiar tamaño", NULL, wm_accion_cb, 3, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Cancelar", NULL, wm_accion_cb, 0, 0);
    } else if (wm_modo == 1) {
        texto_en(sheet, f_tarj_tit, "Mover widget", U(56), U(30), TINTA);
        texto_en(sheet, f_micro, "TOCA UNA DIRECCIÓN PARA DESPLAZARLO", U(56), U(80), GRIS_2);
        wm_fila(sheet, ry, ancho, "← Mover a la izquierda", NULL, wm_mover_cb, -1, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Mover a la derecha →", NULL, wm_mover_cb, 1, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Mover arriba", NULL, wm_mover_cb, 2, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Mover abajo", NULL, wm_mover_cb, 3, 0);
        ry += U(WM_FILA_PASO);
        wm_fila(sheet, ry, ancho, "Listo", NULL, wm_accion_cb, 0, 0);
    } else {
        texto_en(sheet, f_tarj_tit, "Tamaño del widget", U(56), U(30), TINTA);
        texto_en(sheet, f_micro, d->nombre, U(56), U(80), GRIS_2);
        for (int i = 0; i < 3; i++) {
            wm_fila(sheet, ry, ancho, d->var_nom[i], d->var_dim[i], wm_tamano_cb, i, i == c.variante);
            ry += U(WM_FILA_PASO);
        }
        wm_fila(sheet, ry, ancho, "Listo", NULL, wm_accion_cb, 0, 0);
    }
    kp_limpiar();
}

static void wm_accion_cb(lv_event_t *e) {
    int op = (int)(intptr_t)lv_event_get_user_data(e);
    if (op == 1) {
        const LinoWidgetDef *d = widget_def_por_id(wm_id);
        if (!d) { lv_async_call(wm_cerrar_async, NULL); return; }
        LinoWidgetConf c;
        widget_conf_efectiva(d, &c);
        c.visible = 0;
        widget_conf_guardar_efectiva(d, &c);
        reconstruir_pagina_widgets(d->pagina);
        lv_async_call(wm_cerrar_async, NULL);
        avisar("Widget quitado del fondo");
    } else if (op == 2) {
        wm_modo = 1;
        lv_async_call(wm_dibujar_async, NULL);
    } else if (op == 3) {
        wm_modo = 2;
        lv_async_call(wm_dibujar_async, NULL);
    } else {
        lv_async_call(wm_cerrar_async, NULL);
    }
}

static void wm_mover_cb(lv_event_t *e) {
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    const LinoWidgetDef *d = widget_def_por_id(wm_id);
    if (!d) return;
    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    int dx = dir == -1 ? -1 : dir == 1 ? 1 : 0;
    int dy = dir == 2 ? -1 : dir == 3 ? 1 : 0;
    int nx = c.x + dx * WM_PASO_MOVER;
    int ny = c.y + dy * WM_PASO_MOVER;
    LinoWidgetConf prueba = c;
    prueba.x = nx;
    prueba.y = ny;
    widget_conf_ajustar(d, &prueba);
    if (prueba.x == c.x && prueba.y == c.y) {
        avisar("El widget ya está en el borde");
        return;
    }
    widget_conf_guardar_efectiva(d, &prueba);
    reconstruir_pagina_widgets(d->pagina);
    lv_async_call(wm_dibujar_async, NULL);
}

static void wm_tamano_cb(lv_event_t *e) {
    int v = (int)(intptr_t)lv_event_get_user_data(e);
    const LinoWidgetDef *d = widget_def_por_id(wm_id);
    if (!d) return;
    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    if (v == c.variante) return;
    c.variante = v;
    widget_conf_ajustar(d, &c);
    widget_conf_guardar_efectiva(d, &c);
    reconstruir_pagina_widgets(d->pagina);
    lv_async_call(wm_dibujar_async, NULL);
}

static void wm_abrir(const char *id) {
    if (wm) return;
    const LinoWidgetDef *d = widget_def_por_id(id);
    if (!d) return;
    snprintf(wm_id, sizeof wm_id, "%s", id);
    wm_modo = 0;
    wm = caja_clic(lv_layer_top());
    lv_obj_set_size(wm, W, H);
    lv_obj_set_style_bg_opa(wm, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(wm, wm_fondo_cb, LV_EVENT_CLICKED, NULL);
    wm_dibujar();
}

static void widget_largo_cb(lv_event_t *e) {
    const char *id = lv_event_get_user_data(e);
    wm_largo_tick = lv_tick_get();
    wm_abrir(id);
}

/* Engancha el toque largo a todos los hijos clicables del widget (días,
   botones, tarjeta pequeña...). El propio contenedor no es clicable para no
   bloquear los gestos de página en sus zonas vacías. */
static void widget_marcar_largo(lv_obj_t *raiz, const char *id) {
    if (!raiz) return;
    uint32_t n = lv_obj_get_child_count(raiz);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(raiz, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE))
            lv_obj_add_event_cb(c, widget_largo_cb, LV_EVENT_LONG_PRESSED, (void *)id);
        widget_marcar_largo(c, id);
    }
}

/* Toque largo sobre zonas vacías de un widget (el contenedor del calendario
   o el fondo de la página dentro de su rectángulo): el evento llega a la
   página y aquí se busca qué widget visible contiene el punto. */
static void pagina_largo_cb(lv_event_t *e) {
    int pagina = (int)(intptr_t)lv_event_get_user_data(e);
    if (pagina != pagina_actual || wm) return;
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_point_t pt;
    lv_indev_get_point(in, &pt);
    for (int i = 0; i < N_WIDGETS_DEF; i++) {
        const LinoWidgetDef *d = &WIDGETS[i];
        if (d->pagina != pagina || !widget_def_disponible(d)) continue;
        LinoWidgetConf c;
        widget_conf_efectiva(d, &c);
        if (!c.visible) continue;
        lv_area_t a;
        a.x1 = U(c.x);
        a.y1 = U(c.y);
        a.x2 = a.x1 + U(d->w[c.variante]) - 1;
        a.y2 = a.y1 + U(d->h[c.variante]) - 1;
        if (lv_area_is_point_on(&a, &pt, 0)) {
            wm_largo_tick = lv_tick_get();
            wm_abrir(d->id);
            break;
        }
    }
}

static void widget_biblia_cb(lv_event_t *e) {
    if (widget_clic_suprimido()) return;
    al_abrir_biblia(e);
}

static void widget_notas_cb(lv_event_t *e) {
    if (widget_clic_suprimido()) return;
    cajon_addon_cb(e);
}

static void calendario_widget_crear(lv_obj_t *p) {
    /* El propio widget no es clicable (deja pasar los gestos de página en
       sus zonas vacías); el toque largo se engancha a sus hijos clicables y
       al fondo de la página a través de la tabla de widgets. */
    const LinoWidgetDef *d = widget_def_por_id("calendario");
    LinoWidgetConf cfg;
    widget_conf_efectiva(d, &cfg);
    cal_widget = NULL;
    cal_variante = cfg.variante;
    if (!cfg.visible) return;
    cal_widget = caja(p);
    lv_obj_set_pos(cal_widget, U(cfg.x), U(cfg.y));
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
    lv_obj_set_style_border_width(bt, U(2), 0);
    lv_obj_set_style_border_color(bt, LINEA, 0);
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
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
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
        lv_obj_set_style_border_width(x, U(2), 0);
        lv_obj_set_style_border_color(x, LINEA, 0);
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
    lv_obj_set_style_border_width(bt, U(2), 0);
    lv_obj_set_style_border_color(bt, LINEA, 0);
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
    lv_obj_set_style_border_width(cal_dlg_ta, U(2), 0);
    lv_obj_set_style_border_color(cal_dlg_ta, LINEA, 0);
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
    lv_obj_set_style_border_width(men, U(2), 0);
    lv_obj_set_style_border_color(men, LINEA, 0);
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
    lv_obj_set_style_border_width(mas, U(2), 0);
    lv_obj_set_style_border_color(mas, LINEA, 0);
    lv_obj_set_style_radius(mas, U(26), 0);
    pulsable(mas, cal_dlg_hora_cb, (void *)(intptr_t)30);
    lv_obj_t *pl = texto(mas, f_app, "+ 30");
    lv_obj_center(pl);

    texto_en(cal_dialogo, f_texto, "El evento se guarda en la fecha seleccionada.", U(52), U(530), GRIS_2);

    /* Teclado general portado de BSH-LVGL (distribución Folio, botonera LVGL).
       Montserrat 28 es el respaldo para los símbolos ⇧ ⌫ ↵. */
    lv_font_t *letra_kb = (lv_font_t *)f_peq;
    lv_font_t *especial_kb = (lv_font_t *)f_app;
    teclado_fallback(letra_kb);
    teclado_fallback(especial_kb);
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
    const LinoWidgetDef *d = widget_def_por_id("calendario");
    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    if (c.variante == v) return;
    c.variante = v;
    widget_conf_ajustar(d, &c);
    widget_conf_guardar_efectiva(d, &c);
    cal_variante = v;
    if (cal_widget) {
        lv_obj_set_pos(cal_widget, U(c.x), U(c.y));
        calendario_widget_dibujar();
    }
    if (cal_editar) cal_editar_dibujar();
    kp_limpiar();
}

static void cal_editar_listo_cb(lv_event_t *e) { (void)e; cal_editar_cerrar(); }

/* Quitar / restaurar el widget de Calendario desde Organizar (Agenda). */
static void redibujar_agenda_async(void *p) { (void)p; reconstruir_pagina_widgets(1); }

static void cal_visibilidad_cb(lv_event_t *e) {
    (void)e;
    const LinoWidgetDef *d = widget_def_por_id("calendario");
    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    c.visible = !c.visible;
    widget_conf_guardar_efectiva(d, &c);
    /* Diferido: redibujar la hoja borra el botón pulsado. */
    lv_async_call(redibujar_agenda_async, NULL);
    avisar(c.visible ? "Calendario restaurado en Agenda" : "Calendario quitado del fondo");
}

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
    lv_obj_set_style_bg_color(han, lv_color_hex(0xBEBEBE), 0);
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
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
        lv_obj_set_style_radius(c, U(26), 0);
        pulsable(c, cal_variante_cb, (void *)(intptr_t)i);
        texto_en(c, f_titulo2, nombres[i], U(24), U(20), i == cal_variante ? BLANCO : TINTA);
        texto_en(c, f_app, tamanos[i], U(24), U(68), i == cal_variante ? lv_color_hex(0xC8C8C8) : GRIS);
        if (i == cal_variante) {
            lv_obj_t *ck = texto_en(c, f_app, "✓", 0, U(20), BLANCO);
            lv_obj_align(ck, LV_ALIGN_TOP_RIGHT, -U(24), U(20));
        }
    }

    LinoWidgetConf cc;
    widget_conf_efectiva(widget_def_por_id("calendario"), &cc);

    texto_en(sheet, f_texto, "El cambio se guarda al instante.", U(56), U(318), GRIS_2);

    /* Quitar del fondo o recuperarlo si estaba oculto. */
    lv_obj_t *tg = caja_clic(sheet);
    lv_obj_set_pos(tg, U(56), U(356));
    lv_obj_set_size(tg, U(400), U(64));
    lv_obj_set_style_bg_opa(tg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(tg, cc.visible ? BLANCO : TINTA, 0);
    lv_obj_set_style_bg_color(tg, cc.visible ? PULSO : TINTA_2, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(tg, U(2), 0);
    lv_obj_set_style_border_color(tg, cc.visible ? LINEA : TINTA, 0);
    lv_obj_set_style_radius(tg, LV_RADIUS_CIRCLE, 0);
    pulsable(tg, cal_visibilidad_cb, NULL);
    lv_obj_t *tgl = texto(tg, f_app, cc.visible ? "Quitar del fondo" : "Añadir al fondo");
    lv_obj_set_style_text_color(tgl, cc.visible ? TINTA : BLANCO, 0);
    lv_obj_center(tgl);

    lv_obj_t *ok = caja_clic(sheet);
    lv_obj_set_pos(ok, U(780), U(356));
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
    else inicio_organizar_abrir();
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
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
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
    lv_obj_set_style_border_width(c, U(2), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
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
            lv_obj_set_style_border_width(c, U(2), 0);
            lv_obj_set_style_border_color(c, LINEA, 0);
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
    if (!principal) {
        lv_obj_set_style_border_width(c, U(2), 0);
        lv_obj_set_style_border_color(c, LINEA, 0);
    }
    pulsable(c, cb, NULL);
    lv_obj_t *im = imagen(c, ic, principal ? BLANCO : TINTA);
    lv_obj_center(im);
    lv_obj_t *l = texto(p, f_app, tit);
    lv_obj_set_width(l, U(232));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, cx - U(116), y + U(134));
}

/* Tarjeta de Bible Study Hub (Inicio). Si BSH no está instalado, al pulsarla
   se avisa sin salir de Lino. Mantener pulsado abre su menú. */
static void widget_biblia_crear(lv_obj_t *p) {
    const LinoWidgetDef *d = widget_def_por_id("biblia");
    LinoWidgetConf cfg;
    widget_conf_efectiva(d, &cfg);
    if (!cfg.visible) return;
    int wd = d->w[cfg.variante], ht = d->h[cfg.variante];

    lv_obj_t *card = caja_clic(p);
    lv_obj_set_pos(card, U(cfg.x), U(cfg.y));
    lv_obj_set_size(card, U(wd), U(ht));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, TINTA, 0);
    lv_obj_set_style_bg_color(card, TINTA_2, LV_STATE_PRESSED);
    lv_obj_set_style_radius(card, U(30), 0);
    pulsable(card, widget_biblia_cb, NULL);
    lv_obj_add_event_cb(card, widget_largo_cb, LV_EVENT_LONG_PRESSED, (void *)"biblia");
    lv_obj_t *cc = caja(card);
    lv_obj_set_size(cc, U(86), U(86));
    lv_obj_set_style_bg_opa(cc, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cc, BLANCO, 0);
    lv_obj_set_style_radius(cc, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(cc, LV_ALIGN_LEFT_MID, U(28), 0);
    lv_obj_t *ci = imagen(cc, &li_book, TINTA);
    lv_image_set_scale(ci, 160);
    lv_obj_center(ci);
    /* El bloque de texto queda centrado en vertical en las tres alturas. */
    int oy = (ht - 146) / 2;
    texto_en(card, f_micro, "CONTINUAR", U(138), U(22 + oy), lv_color_hex(0xD2D2D2));
    texto_en(card, f_tarj_tit, "Bible Study Hub", U(138), U(46 + oy), BLANCO);
    texto_en(card, f_texto, "Lectura y estudio · RV1960", U(138), U(98 + oy), lv_color_hex(0xD6D6D6));
    lv_obj_t *go = imagen(card, &li_arrow, BLANCO);
    lv_image_set_scale(go, 140);
    lv_obj_align(go, LV_ALIGN_RIGHT_MID, -U(30), 0);
}

/* Widget de notas: lo declara un add-on (manifest widget=notas) y se alimenta
   de data/apps/<id>/widget.tsv, que la app escribe de forma atómica. Lino solo
   lo lee. Tocar la tarjeta abre el add-on. */
static void widget_notas_crear(lv_obj_t *p) {
    const LinoMiniApp *app = widget_notas_app();
    if (!app) return;
    const LinoWidgetDef *d = widget_def_por_id("notas");
    LinoWidgetConf cfg;
    widget_conf_efectiva(d, &cfg);
    if (!cfg.visible) return;
    int wd = d->w[cfg.variante], ht = d->h[cfg.variante];

    LinoWidget w;
    memset(&w, 0, sizeof w);
    int hay = lino_widget_cargar(app, &w);
    if (hay && strcmp(w.tipo, "notas") != 0) hay = 0;

    lv_obj_t *c = caja_clic(p);
    lv_obj_set_pos(c, U(cfg.x), U(cfg.y));
    lv_obj_set_size(c, U(wd), U(ht));
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, BLANCO, 0);
    lv_obj_set_style_bg_color(c, PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(c, U(2), 0);
    lv_obj_set_style_border_color(c, LINEA, 0);
    lv_obj_set_style_radius(c, U(34), 0);
    pulsable(c, widget_notas_cb, (void *)app);
    lv_obj_add_event_cb(c, widget_largo_cb, LV_EVENT_LONG_PRESSED, (void *)"notas");

    lv_obj_t *ic = imagen(c, &li_notes, TINTA);
    lv_image_set_scale(ic, 150);
    lv_obj_set_pos(ic, U(30), U(28));
    texto_en(c, f_micro, "NOTAS · KINDLEPAD", U(106), U(24), GRIS_2);
    const char *titulo = hay && w.titulo[0] ? w.titulo : "KindlePad";
    lv_obj_t *t = texto_en(c, f_tarj_tit, titulo, U(106), U(48), TINTA);
    lv_obj_set_width(t, U(wd) - U(140));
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
        lv_obj_set_width(l, U(wd) - U(72));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(f_texto));
        y += U(42);
    }
    const char *pie = hay && w.pie[0] ? w.pie : "Widget de notas · KindlePad";
    lv_obj_t *pl = texto_en(c, f_micro, pie, U(36), U(ht) - U(46), GRIS_2);
    lv_obj_set_width(pl, U(wd) - U(72));
    lv_label_set_long_mode(pl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(pl, lv_font_get_line_height(f_micro));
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

    /* Widgets configurables de Inicio: Bible Study Hub y Notas (si hay add-on). */
    widget_biblia_crear(p);
    widget_notas_crear(p);
    /* Los accesos directos viven en el dock inferior. */
    dock_crear(p);
}

static void construir_pagina_agenda(lv_obj_t *p) {
    texto_en(p, f_pag_tit, "Agenda", U(52), U(92), TINTA);
    calendario_widget_crear(p);
}

/* Reconstruye una página tras cambiar la configuración de un widget. */
static void reconstruir_pagina_widgets(int pagina) {
    if (pagina == 1) {
        cal_widget = NULL;
        cal_variante = lino_calendario_variante();
        if (paginas[1]) {
            lv_obj_clean(paginas[1]);
            construir_pagina_agenda(paginas[1]);
        }
        if (cal_editar) cal_editar_dibujar();
    } else {
        lbl_reloj = lbl_fecha = lbl_saludo = NULL;
        dock_cont = NULL;
        if (paginas[0]) {
            lv_obj_clean(paginas[0]);
            construir_pagina_inicio(paginas[0]);
        }
    }
    kp_limpiar();
}

/* --- Organizar Inicio: quitar y restaurar los widgets de la página 0 --- */

static lv_obj_t *inicio_editar;

static void inicio_organizar_dibujar(void);

static void inicio_editar_cerrar(void) {
    if (!inicio_editar) return;
    lv_obj_delete(inicio_editar);
    inicio_editar = NULL;
    kp_limpiar();
}

static void inicio_editar_fondo_cb(lv_event_t *e) {
    if (lv_event_get_target(e) != inicio_editar) return;
    inicio_editar_cerrar();
}

static void inicio_editar_listo_cb(lv_event_t *e) {
    (void)e;
    inicio_editar_cerrar();
}

static void inicio_organizar_redibujar_async(void *p) {
    (void)p;
    if (inicio_editar) inicio_organizar_dibujar();
}

static void inicio_organizar_toggle_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= N_WIDGETS_DEF) return;
    const LinoWidgetDef *d = &WIDGETS[idx];
    LinoWidgetConf c;
    widget_conf_efectiva(d, &c);
    c.visible = !c.visible;
    widget_conf_guardar_efectiva(d, &c);
    reconstruir_pagina_widgets(0);
    /* Diferido: redibujar la hoja borra la fila pulsada. */
    lv_async_call(inicio_organizar_redibujar_async, NULL);
    avisar(c.visible ? "Widget restaurado en Inicio" : "Widget quitado del fondo");
}

static void inicio_organizar_dibujar(void) {
    if (!inicio_editar) return;
    lv_obj_clean(inicio_editar);
    lv_obj_t *sheet = caja(inicio_editar);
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
    lv_obj_set_style_bg_color(han, lv_color_hex(0xBEBEBE), 0);
    lv_obj_set_style_radius(han, LV_RADIUS_CIRCLE, 0);

    texto_en(sheet, f_tarj_tit, "Organizar Inicio", U(56), U(40), TINTA);
    texto_en(sheet, f_micro, "MANTÉN PULSADO UN WIDGET PARA EDITARLO", U(56), U(90), GRIS_2);

    int ry = U(128);
    for (int i = 0; i < N_WIDGETS_DEF; i++) {
        const LinoWidgetDef *d = &WIDGETS[i];
        if (d->pagina != 0 || !widget_def_disponible(d)) continue;
        LinoWidgetConf c;
        widget_conf_efectiva(d, &c);

        lv_obj_t *row = caja_clic(sheet);
        lv_obj_set_pos(row, U(56), ry);
        lv_obj_set_size(row, W - U(112), U(84));
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(row, NUBE, 0);
        lv_obj_set_style_bg_color(row, PULSO, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(row, U(2), 0);
        lv_obj_set_style_border_color(row, LINEA, 0);
        lv_obj_set_style_radius(row, U(24), 0);
        pulsable(row, inicio_organizar_toggle_cb, (void *)(intptr_t)i);

        texto_en(row, f_app, d->nombre, U(24), U(10), TINTA);
        char st[128];
        snprintf(st, sizeof st, "%s · %s (%s)",
                 c.visible ? "En el fondo" : "Quitado del fondo",
                 d->var_nom[c.variante], d->var_dim[c.variante]);
        texto_en(row, f_micro, st, U(24), U(46), GRIS_2);

        /* Aspecto de botón; el toque lo captura la fila completa. */
        lv_obj_t *bt = caja(row);
        lv_obj_set_size(bt, U(190), U(56));
        lv_obj_align(bt, LV_ALIGN_RIGHT_MID, -U(14), 0);
        lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(bt, c.visible ? BLANCO : TINTA, 0);
        lv_obj_set_style_border_width(bt, U(2), 0);
        lv_obj_set_style_border_color(bt, c.visible ? LINEA : TINTA, 0);
        lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
        lv_obj_t *bl = texto(bt, f_app, c.visible ? "Quitar" : "Restaurar");
        lv_obj_set_style_text_color(bl, c.visible ? TINTA : BLANCO, 0);
        lv_obj_center(bl);

        ry += U(96);
    }

    texto_en(sheet, f_texto, "Los cambios se guardan al instante.", U(56), U(332), GRIS_2);

    lv_obj_t *ok = caja_clic(sheet);
    lv_obj_set_pos(ok, U(780), U(354));
    lv_obj_set_size(ok, U(236), U(64));
    lv_obj_set_style_bg_opa(ok, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ok, TINTA, 0);
    lv_obj_set_style_radius(ok, LV_RADIUS_CIRCLE, 0);
    pulsable(ok, inicio_editar_listo_cb, NULL);
    lv_obj_t *ol = texto(ok, f_app, "Listo");
    lv_obj_set_style_text_color(ol, BLANCO, 0);
    lv_obj_center(ol);
    kp_limpiar();
}

static void inicio_organizar_abrir(void) {
    if (inicio_editar || wm) return;
    inicio_editar = caja_clic(lv_layer_top());
    lv_obj_set_size(inicio_editar, W, H);
    lv_obj_set_style_bg_opa(inicio_editar, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(inicio_editar, inicio_editar_fondo_cb, LV_EVENT_CLICKED, NULL);
    inicio_organizar_dibujar();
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
    lv_obj_set_style_border_width(c, U(2), 0);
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
    lv_obj_set_style_border_width(c, U(2), 0);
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
    lv_obj_set_style_border_width(bt, U(2), 0);
    lv_obj_set_style_border_color(bt, LINEA, 0);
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
    /* La ayuda y la versión solo se ven en Agenda; Organizar está en las dos
       páginas: en Inicio va junto a los puntos (encima de la zona vacía del
       dock) para quitar o restaurar widgets, y en Agenda en el pie. */
    if (lbl_ayuda_pagina) {
        if (inicio) {
            lv_obj_add_flag(lbl_ayuda_pagina, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(lbl_ayuda_pagina, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(lbl_ayuda_pagina, "Desliza a la derecha para volver a Inicio");
        }
    }
    if (btn_organizar) {
        lv_obj_remove_flag(btn_organizar, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(btn_organizar, LV_ALIGN_TOP_RIGHT, -U(48), inicio ? U(1142) : U(1316));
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
    wm = NULL;
    wm_id[0] = 0;
    wm_modo = 0;
    wm_largo_tick = 0;
    inicio_editar = NULL;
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
        lv_obj_add_event_cb(paginas[i], pagina_largo_cb, LV_EVENT_LONG_PRESSED,
                            (void *)(intptr_t)i);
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
    lv_obj_set_style_bg_color(pil, lv_color_hex(0xCDCDCD), 0);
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
    if (red_wifi_val) {
        /* La página de red está abierta: refresca Wi-Fi, IP y SSH. */
        ssh_leer();
        red_actualizar();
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
    if (!es_demo) {
        /* SSH autónomo: lee la configuración (activo, iniciar con Lino, puerto,
           -n y claves); arranca o reinicia al iniciar Lino si el dropbear no
           usa la configuración y se vigila cada 3 s. */
        ssh_config_leer();
        ssh_vigilar(NULL);
        lv_timer_create(ssh_vigilar, 3000, NULL);
    }
}
