/* Runtime mínimo de add-ons Lino (Fase 3): pantalla, táctil y bucle LVGL. */
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "lvgl.h"
#include "kindle_pantalla.h"
#include "lino_app.h"
#include "lino_ui.h"

static volatile sig_atomic_t terminar = 0;
static lv_display_t *disp;
static lv_indev_t *tactil;
static lv_obj_t *contenido;
static int ancho, alto;
static int fd_tactil = -1;
static int activo = 0;

static void al_senal(int s) { (void)s; terminar = 1; }
void lino_app_salir(void) { terminar = 1; }

static int (*al_atras_cb)(void);

void lino_app_al_atras(int (*cb)(void)) { al_atras_cb = cb; }

static void al_atras(lv_event_t *e) {
    (void)e;
    if (al_atras_cb && !al_atras_cb()) return;
    lino_app_salir();
}

int lino_app_ancho(void) { return ancho; }
int lino_app_alto(void) { return alto; }
lv_obj_t *lino_app_raiz(void) { return contenido; }

#define BIT(arr, n) ((arr[(n) / (8 * sizeof(long))] >> ((n) % (8 * sizeof(long)))) & 1)

static int abrir_tactil(void) {
    for (int i = 0; i < 16; i++) {
        char ruta[32], nombre[64] = "";
        snprintf(ruta, sizeof ruta, "/dev/input/event%d", i);
        int fd = open(ruta, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        ioctl(fd, EVIOCGNAME(sizeof nombre), nombre);
        unsigned long bits[(ABS_MAX + 8 * sizeof(long)) / (8 * sizeof(long))];
        memset(bits, 0, sizeof bits);
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof bits), bits);
        if (BIT(bits, ABS_MT_POSITION_X) && fd_tactil < 0) {
            if (ioctl(fd, EVIOCGRAB, 1) < 0)
                fprintf(stderr, "lino-sdk: táctil %s sin exclusiva (%s)\n", ruta, strerror(errno));
            fd_tactil = fd;
            fprintf(stderr, "lino-sdk: táctil %s: %s\n", ruta, nombre);
            return 1;
        }
        close(fd);
    }
    fprintf(stderr, "lino-sdk: sin táctil\n");
    return 0;
}

/* Cola de toques basada en el lector de Lino: entrega cada SYN_REPORT a LVGL
   en orden, sin perder un toque corto mientras la tinta se refresca. */
#define MAX_TOQUES 32
static struct { int x, y, pulsado; } toques[MAX_TOQUES];
static int toq_ini = 0, toq_fin = 0;
static int t_x, t_y, t_pulsado;
static int u_x, u_y, u_pulsado;
static struct input_absinfo eje_x, eje_y;

static void meter_toque(void) {
    if (toq_ini != toq_fin) {
        int ult = (toq_fin + MAX_TOQUES - 1) % MAX_TOQUES;
        if (toques[ult].pulsado == t_pulsado) {
            toques[ult].x = t_x;
            toques[ult].y = t_y;
            return;
        }
    }
    int sig = (toq_fin + 1) % MAX_TOQUES;
    if (sig == toq_ini) toq_ini = (toq_ini + 1) % MAX_TOQUES;
    toques[toq_fin].x = t_x;
    toques[toq_fin].y = t_y;
    toques[toq_fin].pulsado = t_pulsado;
    toq_fin = sig;
}

static int escalar(int v, const struct input_absinfo *a, int tam) {
    if (a->maximum <= a->minimum) return v;
    v = (v - a->minimum) * (tam - 1) / (a->maximum - a->minimum);
    return v < 0 ? 0 : v >= tam ? tam - 1 : v;
}

static void leer_tactil(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    struct input_event ev;
    while (read(fd_tactil, &ev, sizeof ev) == (ssize_t)sizeof ev) {
        if (ev.type == EV_ABS) {
            if (ev.code == ABS_MT_POSITION_X || ev.code == ABS_X) t_x = ev.value;
            else if (ev.code == ABS_MT_POSITION_Y || ev.code == ABS_Y) t_y = ev.value;
            else if (ev.code == ABS_MT_TRACKING_ID) t_pulsado = ev.value >= 0;
        } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
            t_pulsado = ev.value != 0;
        } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
            meter_toque();
        }
    }
    if (toq_ini != toq_fin) {
        u_x = toques[toq_ini].x;
        u_y = toques[toq_ini].y;
        u_pulsado = toques[toq_ini].pulsado;
        toq_ini = (toq_ini + 1) % MAX_TOQUES;
    }
    data->point.x = escalar(u_x, &eje_x, ancho);
    data->point.y = escalar(u_y, &eje_y, alto);
    data->state = u_pulsado ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->continue_reading = toq_ini != toq_fin;
}

int lino_app_iniciar(const char *titulo) {
    if (activo) return 1;
    signal(SIGINT, al_senal);
    signal(SIGTERM, al_senal);
    lv_init();
    disp = kp_crear();
    if (!disp) return 0;
    ancho = kp_ancho();
    alto = kp_alto();
    lino_ui_iniciar(ancho, alto);
    if (!abrir_tactil()) {
        kp_cerrar();
        return 0;
    }
    ioctl(fd_tactil, EVIOCGABS(ABS_MT_POSITION_X), &eje_x);
    ioctl(fd_tactil, EVIOCGABS(ABS_MT_POSITION_Y), &eje_y);
    tactil = lv_indev_create();
    lv_indev_set_type(tactil, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(tactil, leer_tactil);

    lv_obj_t *scr = lv_screen_active();
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, LINO_BLANCO, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *bt = lino_ui_caja_clic(scr);
    lv_obj_set_size(bt, lino_ui_u(78), lino_ui_u(78));
    lv_obj_set_pos(bt, lino_ui_u(40), lino_ui_u(30));
    lv_obj_set_style_bg_opa(bt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bt, LINO_NUBE, 0);
    lv_obj_set_style_bg_color(bt, LINO_PULSO, LV_STATE_PRESSED);
    lv_obj_set_style_radius(bt, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_event_cb(bt, al_atras, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bi = lino_ui_texto(bt, &lv_font_montserrat_28, LV_SYMBOL_LEFT, LINO_TINTA);
    lv_obj_center(bi);
    lino_ui_texto_en(scr, lino_f_titulo, titulo, lino_ui_u(140), lino_ui_u(34), LINO_TINTA);

    contenido = lino_ui_caja(scr);
    lv_obj_set_pos(contenido, 0, lino_ui_u(132));
    lv_obj_set_size(contenido, ancho, alto - lino_ui_u(132));
    activo = 1;
    return 1;
}

int lino_app_ejecutar(void) {
    if (!activo) return 1;
    lv_refr_now(disp);
    uint32_t fb_rev = 0;
    while (!terminar) {
        uint32_t espera = lv_timer_handler();
        if (espera > 120) espera = 120;
        /* cvm (la biblioteca de Amazon) sigue vivo aunque awesome/Juno estén
           pausados y puede repintar encima de la app, por ejemplo mientras
           indexa archivos nuevos. Si el framebuffer ya no es el nuestro,
           devolvemos el último cuadro de LVGL. */
        if (lv_tick_elaps(fb_rev) >= 700) {
            fb_rev = lv_tick_get();
            if (kp_fb_ajeno()) {
                fprintf(stderr, "fb: otro repintó (cvm); repinto la app\n");
                kp_fb_restaurar();
            }
        }
        struct pollfd p = { .fd = fd_tactil, .events = POLLIN };
        int r = poll(&p, 1, (int)espera);
        if (r > 0 && (p.revents & POLLIN)) {
            if (lv_indev_get_state(tactil) == LV_INDEV_STATE_RELEASED)
                lv_indev_reset(tactil, NULL);
            lv_indev_read(tactil);
        }
    }
    if (fd_tactil >= 0) { close(fd_tactil); fd_tactil = -1; }
    kp_cerrar();
    activo = 0;
    return 0;
}
