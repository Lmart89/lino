/* Lino: bucle de ejecución para Kindle.
 *
 * Pantalla: kindle_pantalla.c (framebuffer L8 y refresco parcial de tinta).
 * Táctil: lector propio de evdev con EVIOCGRAB; sin táctil (K4) la cruceta
 * mueve el foco mediante el grupo de LVGL.
 * Reposo: la app atiende los eventos de powerd y pinta su propia capa de reposo.
 * Salida normal: kp_cerrar() restaura la copia de la interfaz de Amazon.
 * Salida 42: el supervisor lino.sh abre otra app y vuelve a Lino al cerrarla.
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "lvgl.h"
#include "kindle_pantalla.h"
#include "lino.h"

/* Cierre automático por inactividad (24 h en el binario de Kindle). */
#ifndef MINUTOS_INACTIVO
#define MINUTOS_INACTIVO 1440
#endif

#define MAX_ENT 16
static struct pollfd ent[MAX_ENT];
static int es_tactil[MAX_ENT];
static int n_ent = 0;
static int fd_tactil = -1;

static volatile sig_atomic_t terminar = 0;
static void al_senal(int s) { (void)s; terminar = 1; }

/* ------------------------------------------------------------------ */
/* powerd: la pantalla se apaga y se enciende                           */
/* ------------------------------------------------------------------ */
/* Como KOReader: con la interfaz del Kindle en pausa (awesome detenido), la app recibe de powerd
   goingToScreenSaver (tapa cerrada: fuente 4; botón: 2; reposo) y pinta su propia pantalla de
   reposo; con outOfScreenSaver la quita y repinta. La app sigue abierta todo el tiempo: cerrarla
   en ese momento (y despertar a awesome con el Kindle a medio dormir) colgaba el Kindle. La
   música no se corta: kapd aplaza la suspensión mientras suena. El fd va en ent[n_ent], fuera
   del recorrido de los botones. */
static int fd_powerd = -1;
static pid_t pid_powerd = -1;
static int dormido = 0;
static char pbuf[256];
static size_t plen = 0;

__attribute__((unused)) static void escuchar_powerd(void) {
    int t[2];
    if (n_ent >= MAX_ENT || pipe(t) < 0) return;
    pid_t p = fork();
    if (p == 0) {
        setpgid(0, 0);
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 0); dup2(nul, 2); }
        dup2(t[1], 1);
        close(t[0]);
        close(t[1]);
        execl("/bin/sh", "sh", "-c",
              "exec lipc-wait-event -m com.lab126.powerd goingToScreenSaver,outOfScreenSaver", (char *)NULL);
        _exit(127);
    }
    close(t[1]);
    if (p < 0) { close(t[0]); return; }
    setpgid(p, p);
    fcntl(t[0], F_SETFL, O_NONBLOCK);
    fcntl(t[0], F_SETFD, FD_CLOEXEC);
    fd_powerd = t[0];
    pid_powerd = p;
    ent[n_ent].fd = fd_powerd;
    ent[n_ent].events = POLLIN;
    es_tactil[n_ent] = 0;
}

static void evento_powerd(const char *l);

static void leer_powerd(void) {
    for (;;) {
        ssize_t n = read(fd_powerd, pbuf + plen, sizeof pbuf - 1 - plen);
        if (n <= 0) {
            if (n == 0) {   /* lipc-wait-event terminó: dejar de escucharlo */
                close(fd_powerd);
                fd_powerd = -1;
            }
            return;
        }
        plen += (size_t)n;
        pbuf[plen] = 0;
        char *ini = pbuf, *fin;
        while ((fin = strchr(ini, '\n'))) {
            *fin = 0;
            evento_powerd(ini);
            ini = fin + 1;
        }
        plen = strlen(ini);
        memmove(pbuf, ini, plen + 1);
        if (plen >= sizeof pbuf - 1) plen = 0;
    }
}

static void dejar_powerd(void) {
    if (pid_powerd > 0) kill(-pid_powerd, SIGTERM);
    if (fd_powerd >= 0) close(fd_powerd);
}

#define BIT(arr, n) ((arr[(n) / (8 * sizeof(long))] >> ((n) % (8 * sizeof(long)))) & 1)

static void abrir_entradas(void) {
    /* una plaza queda libre al final: la tubería de powerd va en ent[n_ent] */
    for (int i = 0; i < 16 && n_ent < MAX_ENT - 1; i++) {
        char ruta[32], nombre[64] = "";
        snprintf(ruta, sizeof ruta, "/dev/input/event%d", i);
        int fd = open(ruta, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        ioctl(fd, EVIOCGNAME(sizeof nombre), nombre);
        unsigned long abs_bits[(ABS_MAX + 8 * sizeof(long)) / (8 * sizeof(long))];
        memset(abs_bits, 0, sizeof abs_bits);
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs_bits), abs_bits);
        int t = BIT(abs_bits, ABS_MT_POSITION_X) && fd_tactil < 0;
        if (t) {
            if (ioctl(fd, EVIOCGRAB, 1) < 0)
                fprintf(stderr, "táctil %s: no se pudo tomar en exclusiva (%s)\n", ruta, strerror(errno));
            fd_tactil = fd;
        }
        fprintf(stderr, "entrada %s: %s%s\n", ruta, nombre, t ? " (táctil)" : "");
        ent[n_ent].fd = fd;
        ent[n_ent].events = POLLIN;
        es_tactil[n_ent] = t;
        n_ent++;
    }
}

/* Sin táctil (K4) los botones se acaparan, para que cvm no reciba las
   pulsaciones acumuladas al reanudarse. Con táctil no: el botón de encendido
   del PW3/PW4 lo necesita powerd. */
static void acaparar_botones(void) {
    if (fd_tactil >= 0) return;
    for (int i = 0; i < n_ent; i++) ioctl(ent[i].fd, EVIOCGRAB, 1);
}

static void soltar_botones(void) {
    for (int i = 0; i < n_ent; i++) ioctl(ent[i].fd, EVIOCGRAB, 0);
}

/* ------------------------------------------------------------------ */
/* Táctil → LVGL                                                        */
/* ------------------------------------------------------------------ */

/* Lector propio en vez de lv_evdev. lv_evdev vacía de una vez todos los
   eventos pendientes y se queda solo con el estado final: si el dedo bajó y
   subió mientras se dibujaba un cuadro lento (el PW3, o un diálogo con fondo
   semitransparente), LVGL no veía la pulsación y el toque se perdía. Aquí cada
   cuadro del táctil (hasta SYN_REPORT) entra en una cola y LVGL los recibe de
   uno en uno (continue_reading), así que un toque corto siempre llega. */
#define MAX_TOQUES 32
static struct { int x, y, pulsado; } toques[MAX_TOQUES];
static int toq_ini = 0, toq_fin = 0;
static int t_x, t_y, t_pulsado;            /* lo que va llegando */
static int u_x, u_y, u_pulsado;            /* lo último entregado a LVGL */
static struct input_absinfo eje_x, eje_y;

static void meter_toque(void) {
    /* un movimiento con el mismo estado que el último en la cola lo sustituye */
    if (toq_ini != toq_fin) {
        int ult = (toq_fin + MAX_TOQUES - 1) % MAX_TOQUES;
        if (toques[ult].pulsado == t_pulsado) {
            toques[ult].x = t_x;
            toques[ult].y = t_y;
            return;
        }
    }
    int sig = (toq_fin + 1) % MAX_TOQUES;
    if (sig == toq_ini) toq_ini = (toq_ini + 1) % MAX_TOQUES;  /* llena: se pierde el más viejo */
    toques[toq_fin].x = t_x;
    toques[toq_fin].y = t_y;
    toques[toq_fin].pulsado = t_pulsado;
    toq_fin = sig;
}

/* Toques fantasma del PW4 (panel dañado): inventa contactos en dos franjas, arriba a la
   derecha (y 44-75) y abajo (y 1379-1423), las dos hacia x 600-1000. Solo si el Kindle tiene
   /mnt/us/antifantasma (el mismo arreglo para el resto del sistema): un contacto que EMPIEZA en
   una franja se ignora entero; uno que empieza fuera y pasa por ellas sigue normal. */
static int antifantasma = -1;    /* -1 sin mirar, 0 no, 1 sí */
static int ignorando = 0;

static int en_franja(int x, int y) {
    int w = kp_ancho(), h = kp_alto();
    if (y < h * 101 / 1448 && x >= w * 550 / 1072) return 1;
    if (y >= h * 1372 / 1448 && x >= w * 580 / 1072 && x < w * 1060 / 1072) return 1;
    return 0;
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
    data->point.x = escalar(u_x, &eje_x, kp_ancho());
    data->point.y = escalar(u_y, &eje_y, kp_alto());
    data->state = u_pulsado ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (antifantasma < 0) antifantasma = access("/mnt/us/antifantasma", F_OK) == 0;
    if (antifantasma) {
        static int antes = 0;
        if (u_pulsado && !antes && en_franja(data->point.x, data->point.y)) ignorando = 1;
        if (!u_pulsado) ignorando = 0;
        antes = u_pulsado;
        if (ignorando) data->state = LV_INDEV_STATE_RELEASED;
    }
    data->continue_reading = toq_ini != toq_fin;
}

static void leer_ejes(void) {
    if (ioctl(fd_tactil, EVIOCGABS(ABS_MT_POSITION_X), &eje_x) < 0) memset(&eje_x, 0, sizeof eje_x);
    if (ioctl(fd_tactil, EVIOCGABS(ABS_MT_POSITION_Y), &eje_y) < 0) memset(&eje_y, 0, sizeof eje_y);
}

static lv_indev_t *crear_tactil(void) {
    leer_ejes();
    lv_indev_t *t = lv_indev_create();
    lv_indev_set_type(t, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(t, leer_tactil);
    return t;
}

/* ------------------------------------------------------------------ */
/* Teclas → LVGL (cruceta y botones de página del K4)                  */
/* ------------------------------------------------------------------ */

/* Códigos del K4, de event_map_kindle4.lua de KOReader */
static uint32_t traducir(int codigo) {
    switch (codigo) {
    case 103: return LV_KEY_PREV;   /* arriba: control anterior */
    case 108: return LV_KEY_NEXT;   /* abajo: control siguiente */
    case 105: return LV_KEY_LEFT;   /* izquierda: baja el deslizador */
    case 106: return LV_KEY_RIGHT;  /* derecha: sube el deslizador */
    case 194:                       /* centro de la cruceta */
    case 28: return LV_KEY_ENTER;   /* Enter del K3 */
    case 191: case 104: return LV_KEY_NEXT; /* pasar página adelante */
    case 193: case 109: return LV_KEY_PREV; /* pasar página atrás */
    default: return 0;
    }
}

/* Cola de pulsaciones para el read_cb del teclado de LVGL */
#define MAX_COLA 32
static struct { uint32_t tecla; int abajo; } cola[MAX_COLA];
static int cola_ini = 0, cola_fin = 0;
static uint32_t ultima_tecla = 0;

static void encolar(uint32_t tecla, int abajo) {
    int sig = (cola_fin + 1) % MAX_COLA;
    if (sig == cola_ini) return; /* llena: se descarta */
    cola[cola_fin].tecla = tecla;
    cola[cola_fin].abajo = abajo;
    cola_fin = sig;
}

static void leer_teclado(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    if (cola_ini == cola_fin) {
        data->key = ultima_tecla;
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    data->key = ultima_tecla = cola[cola_ini].tecla;
    data->state = cola[cola_ini].abajo ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    cola_ini = (cola_ini + 1) % MAX_COLA;
    data->continue_reading = cola_ini != cola_fin;
}

/* Vuelve a abrir el táctil y los botones. Al despertar de una suspensión de verdad (con la
   música en pausa el Kindle sí se suspende) el táctil del PW4 se reinicia y la conexión vieja
   puede quedar muerta o sin la exclusiva: la app se veía bien pero no hacía caso a los toques.
   También si una entrada da error. Lo que quedó a medias del táctil se olvida. */
static lv_indev_t *tactil_lv;   /* el del main */

static void reabrir_entradas(const char *por) {
    /* si una entrada sigue fallando, no se reabre en bucle (gastaría batería): una vez cada 2 s */
    static struct timespec ultima;
    struct timespec ahora;
    clock_gettime(CLOCK_MONOTONIC, &ahora);
    if (ultima.tv_sec && ahora.tv_sec - ultima.tv_sec < 2) usleep(2000000);
    clock_gettime(CLOCK_MONOTONIC, &ultima);
    fprintf(stderr, "reabro las entradas (%s)\n", por);
    soltar_botones();
    for (int i = 0; i < n_ent; i++) close(ent[i].fd);
    n_ent = 0;
    fd_tactil = -1;
    abrir_entradas();
    if (fd_tactil >= 0) leer_ejes();
    else fprintf(stderr, "sin táctil al reabrir\n");
    acaparar_botones();
    if (fd_powerd >= 0) {          /* la tubería de powerd vuelve detrás de las entradas */
        ent[n_ent].fd = fd_powerd;
        ent[n_ent].events = POLLIN;
        es_tactil[n_ent] = 0;
    }
    toq_ini = toq_fin = 0;
    t_pulsado = u_pulsado = 0;
    if (tactil_lv) lv_indev_reset(tactil_lv, NULL);
}

/* Lee los botones que no son el táctil. La cruceta va a LVGL; el botón de encendido entra (o
   sale) de la suspensión de la app; otras teclas (sin táctil, K4) cierran la app. */
static void entrar_suspension(void);
static int leer_botones(void) {
    int salir = 0;
    struct input_event ev;
    for (int i = 0; i < n_ent; i++) {
        if (es_tactil[i] || !(ent[i].revents & POLLIN)) continue;
        while (read(ent[i].fd, &ev, sizeof ev) == sizeof ev) {
            if (ev.type != EV_KEY || ev.value == 2) continue; /* 2 = autorrepetición */
            /* El botón de encendido entra en la suspensión de la app aquí mismo, aunque powerd
               ignore el botón y no mande goingToScreenSaver. También sirve si murió el proceso
               de lipc-wait-event (antes, en ese caso, la tecla 116 cerraba la app). */
            if (ev.code == KEY_POWER) {
                if (ev.value == 1) entrar_suspension();
                continue;
            }
            /* En el PW3/PW4 (táctil), con powerd escuchando, ningún otro botón cierra la app:
               se sale con el panel → Salir. */
            if (fd_powerd >= 0 && fd_tactil >= 0) continue;
            uint32_t t = traducir(ev.code);
            if (t) encolar(t, ev.value == 1);
            else if (ev.value == 1) {
                fprintf(stderr, "tecla %d: salgo\n", ev.code);
                salir = 1;
            }
        }
    }
    return salir;
}

static void al_salir(lv_event_t *e) { (void)e; terminar = 1; }

void lino_dormir(int si);   /* lino.c */
/* Entrar y salir de la suspensión de la app. Se usan con los eventos de powerd y también con
   el botón de encendido leído directamente de event0: powerd ignora el botón si cree que la
   pantalla de arranque está puesta («Splash screen is on»), si preventScreenSaver está activo
   o si dos pulsaciones llegan a menos de 2 s; la app tiene que obedecerlo igualmente. */
static void entrar_suspension(void) {
    if (dormido) return;
    kp_esperar();        /* que no choque con un refresco que aún va */
    lino_dormir(1);
    lv_refr_now(NULL);   /* se pinta ya, una vez; mientras duerme no se refresca nada */
    kp_esperar();        /* y que termine entero antes de que el Kindle se duerma */
    dormido = 1;
    fprintf(stderr, "reposo: pantalla de suspension\n");
}

static void salir_suspension(void) {
    if (!dormido) return;
    dormido = 0;
    reabrir_entradas("al despertar");
    lino_dormir(0);
    lv_display_trigger_activity(lv_display_get_default());   /* la inactividad cuenta desde ahora */
    fprintf(stderr, "reposo: despierto\n");
}

static void evento_powerd(const char *l) {
    fprintf(stderr, "powerd: %s\n", l);
    if (!strncmp(l, "goingToScreenSaver", 18)) entrar_suspension();
    else if (!strncmp(l, "outOfScreenSaver", 16)) salir_suspension();
}

int main(void) {
    signal(SIGINT, al_senal);
    signal(SIGTERM, al_senal);

    lv_init();
    lv_display_t *disp = kp_crear();
    if (!disp) return 1;

    abrir_entradas();
    escuchar_powerd();
    lv_indev_t *tactil = NULL;
    if (fd_tactil >= 0) {
        tactil = tactil_lv = crear_tactil();
    } else {
        fprintf(stderr, "sin táctil: se maneja con la cruceta\n");
        acaparar_botones();
    }
    lv_group_t *grupo = lv_group_create();
    lv_group_set_default(grupo);
    lv_indev_t *teclado = lv_indev_create();
    lv_indev_set_type(teclado, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(teclado, leer_teclado);
    lv_indev_set_group(teclado, grupo);

    lino_crear(al_salir);
    lv_refr_now(disp);  /* primer cuadro: refresco completo, detecta el EPDC */

    while (!terminar) {
        uint32_t espera = dormido ? 0 : lv_timer_handler();
        if (espera > 200) espera = 200;

        /* cvm (la biblioteca de Amazon) sigue vivo y puede repintar portadas
           encima de Lino. Si el framebuffer ya no es nuestro, se restaura. */
        static uint32_t fb_rev;
        if (!dormido && lv_tick_elaps(fb_rev) >= 700) {
            fb_rev = lv_tick_get();
            if (kp_fb_ajeno()) {
                fprintf(stderr, "fb: otro repintó (cvm); repinto Lino\n");
                kp_fb_restaurar();
            }
        }

        int n_poll = n_ent + (fd_powerd >= 0);
        if (poll(ent, n_poll, dormido ? -1 : (int)espera) > 0) {
            if (fd_powerd >= 0 && (ent[n_ent].revents & (POLLIN | POLLHUP))) leer_powerd();
            if (dormido) {
                /* Dormido: los toques no cuentan; el botón de encendido despierta
                   aunque powerd no mande outOfScreenSaver. */
                int despertar = 0;
                struct input_event ev;
                for (int i = 0; i < n_ent; i++)
                    if (ent[i].revents & POLLIN)
                        while (read(ent[i].fd, &ev, sizeof ev) == sizeof ev)
                            if (!es_tactil[i] && ev.type == EV_KEY && ev.code == KEY_POWER &&
                                ev.value == 1)
                                despertar = 1;
                if (despertar) salir_suspension();
                continue;
            }
            /* una entrada que desapareció o falló: se vuelven a abrir todas */
            int fallo = 0;
            for (int i = 0; i < n_ent; i++)
                if (ent[i].revents & (POLLERR | POLLHUP | POLLNVAL)) fallo = 1;
            if (fallo) {
                reabrir_entradas("una entrada falló");
                continue;
            }
            if (leer_botones()) break;
            if (cola_ini != cola_fin) lv_indev_read(teclado);
            for (int i = 0; i < n_ent; i++)
                if (es_tactil[i] && (ent[i].revents & POLLIN) && tactil) {
                    /* Si el último estado era suelto, olvidar el puntero anterior
                       evita gestos fantasma al abrir o cerrar un panel. */
                    if (lv_indev_get_state(tactil) == LV_INDEV_STATE_RELEASED)
                        lv_indev_reset(tactil, NULL);
                    lv_indev_read(tactil);
                }
        }
        if (!dormido && lv_display_get_inactive_time(disp) > MINUTOS_INACTIVO * 60 * 1000) {
            fprintf(stderr, "%d min sin tocar: salgo\n", MINUTOS_INACTIVO);
            break;
        }
    }

    lino_salir();
    dejar_powerd();
    soltar_botones();

    if (lino_codigo_salida() == 42 || lino_codigo_salida() == 43) {
        /* 42: Lino pide abrir otra app de LVGL (p. ej. BSH-LVGL). 43: Lino
           pide reiniciarse tras una actualización. En ambos casos el
           supervisor conserva la pantalla y la entrada, así que aquí no se
           restaura la copia de la interfaz de Amazon. */
        int codigo = lino_codigo_salida();
        for (int i = 0; i < n_ent; i++) close(ent[i].fd);
        n_ent = 0;
        kp_cerrar_sin_restaurar();
        return codigo;
    }
    kp_cerrar();
    /* Red de seguridad si el lanzador ya no está: la interfaz de Amazon no
       debe quedar con awesome o la barra de estado detenidos. */
    system("killall -CONT cvm JunoStatusBarDriver awesome 2>/dev/null");
    return 0;
}
