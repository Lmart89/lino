/* Persistencia sencilla en TSV para Lino. Sin JSON ni SQLite: archivos de texto
   fáciles de leer, con escritura temporal + rename. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lino_datos.h"

#ifndef _WIN32
#include <sys/stat.h>
#endif

static LinoEvento eventos[LINO_MAX_EVENTOS];
static int n_eventos;
static LinoWidgetConf widgets_conf[LINO_MAX_WIDGETS_CONF];
static int n_widgets_conf;
static char accesos[LINO_MAX_ACCESOS][LINO_TAM_ACCESO_ID];
static int n_accesos;
static char fondo_inicio[160], fondo_reposo[160];

static void leer_accesos(void);
static void guardar_accesos(void);
static void leer_fondos_config(void);
static void guardar_fondos_config(void);

const char *lino_calendario_ruta(void) {
    const char *e = getenv("LINO_CALENDARIO");
    return e ? e : "/mnt/us/lino/data/calendario.tsv";
}

static const char *ruta_config(void) {
    const char *e = getenv("LINO_INICIO");
    return e ? e : "/mnt/us/lino/config/inicio.tsv";
}

static const char *ruta_accesos(void) {
    const char *e = getenv("LINO_ACCESOS");
    return e ? e : "/mnt/us/lino/config/accesos.tsv";
}

static const char *ruta_fondos_config(void) {
    const char *e = getenv("LINO_FONDOS_CONF");
    return e ? e : "/mnt/us/lino/config/fondos.tsv";
}

static void asegurar_carpetas(void) {
#ifndef _WIN32
    if (!getenv("LINO_CALENDARIO")) mkdir("/mnt/us/lino/data", 0755);
    if (!getenv("LINO_INICIO")) mkdir("/mnt/us/lino/config", 0755);
#endif
}

static void copiar_campo(char *dst, size_t tam, const char *src) {
    if (!dst || tam == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    for (; src[i] && i + 1 < tam; i++) {
        char c = src[i];
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
        dst[i] = c;
    }
    dst[i] = 0;
    while (i > 0 && dst[i - 1] == ' ') dst[--i] = 0;
}

static int cmp_evento(const void *a, const void *b) {
    const LinoEvento *x = a, *y = b;
    int c = strcmp(x->fecha, y->fecha);
    if (c) return c;
    c = strcmp(x->hora, y->hora);
    if (c) return c;
    return strcmp(x->titulo, y->titulo);
}

static void ordenar_eventos(void) {
    if (n_eventos > 1) qsort(eventos, (size_t)n_eventos, sizeof eventos[0], cmp_evento);
}

void lino_eventos_leer(void) {
    n_eventos = 0;
    FILE *f = fopen(lino_calendario_ruta(), "r");
    if (!f) return;
    char linea[640];
    while (fgets(linea, sizeof linea, f) && n_eventos < LINO_MAX_EVENTOS) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *fecha = linea;
        char *hora = strchr(fecha, '\t');
        if (!hora) continue;
        *hora++ = 0;
        char *titulo = strchr(hora, '\t');
        if (!titulo) continue;
        *titulo++ = 0;
        char *nota = strchr(titulo, '\t');
        if (nota) *nota++ = 0;
        if (strlen(fecha) != 10 || strlen(hora) != 5) continue;
        LinoEvento *e = &eventos[n_eventos];
        copiar_campo(e->fecha, sizeof e->fecha, fecha);
        copiar_campo(e->hora, sizeof e->hora, hora);
        copiar_campo(e->titulo, sizeof e->titulo, titulo);
        copiar_campo(e->nota, sizeof e->nota, nota ? nota : "");
        if (!e->titulo[0]) continue;
        n_eventos++;
    }
    fclose(f);
    ordenar_eventos();
}

static int guardar_eventos(void) {
    asegurar_carpetas();
    const char *ruta = lino_calendario_ruta();
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", ruta) >= (int)sizeof tmp) return 0;
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    for (int i = 0; i < n_eventos; i++)
        fprintf(f, "%s\t%s\t%s\t%s\n", eventos[i].fecha, eventos[i].hora, eventos[i].titulo,
                eventos[i].nota);
    fclose(f);
    if (rename(tmp, ruta) != 0) { remove(ruta); if (rename(tmp, ruta) != 0) return 0; }
    return 1;
}

int lino_eventos_total(void) { return n_eventos; }

const LinoEvento *lino_evento(int i) {
    return i >= 0 && i < n_eventos ? &eventos[i] : NULL;
}

int lino_evento_agregar(const char *fecha, const char *hora, const char *titulo, const char *nota) {
    if (n_eventos >= LINO_MAX_EVENTOS || !fecha || !hora || !titulo || !titulo[0]) return 0;
    LinoEvento *e = &eventos[n_eventos];
    copiar_campo(e->fecha, sizeof e->fecha, fecha);
    copiar_campo(e->hora, sizeof e->hora, hora);
    copiar_campo(e->titulo, sizeof e->titulo, titulo);
    copiar_campo(e->nota, sizeof e->nota, nota ? nota : "");
    n_eventos++;
    ordenar_eventos();
    return guardar_eventos();
}

void lino_evento_borrar(int i) {
    if (i < 0 || i >= n_eventos) return;
    for (int j = i; j + 1 < n_eventos; j++) eventos[j] = eventos[j + 1];
    n_eventos--;
    guardar_eventos();
}

static const char *variante_nombre(int v) {
    return v == 0 ? "pequeno" : v == 1 ? "mediano" : "grande";
}

static int variante_valor(const char *s) {
    if (!s) return -1;
    if (strcmp(s, "pequeno") == 0) return 0;
    if (strcmp(s, "mediano") == 0) return 1;
    if (strcmp(s, "grande") == 0) return 2;
    return -1;
}

/* Corta una línea por tabuladores. Devuelve el número de campos (hasta max). */
static int dividir_tabs(char *linea, char **campos, int max) {
    int n = 0;
    char *p = linea;
    while (n < max) {
        campos[n++] = p;
        char *tab = strchr(p, '\t');
        if (!tab) break;
        *tab = 0;
        p = tab + 1;
    }
    return n;
}

/* Lee config/inicio.tsv. Formato actual:
     pagina<TAB>widget<TAB>variante<TAB>x<TAB>y<TAB>visible
   También acepta el formato antiguo de 3 columnas
     pagina<TAB>widget<TAB>variante
   (posición por defecto y widget visible). */
static void leer_config(void) {
    n_widgets_conf = 0;
    FILE *f = fopen(ruta_config(), "r");
    if (!f) return;
    char linea[256];
    while (fgets(linea, sizeof linea, f)) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *campos[6] = {0};
        int nf = dividir_tabs(linea, campos, 6);
        if (nf < 3) continue;
        char *fin = NULL;
        long pagina = strtol(campos[0], &fin, 10);
        if (fin == campos[0] || (pagina != 0 && pagina != 1)) continue;
        char *id = campos[1];
        while (*id == ' ') id++;
        char *fi = id + strlen(id);
        while (fi > id && fi[-1] == ' ') *--fi = 0;
        if (!id[0]) continue;
        int variante = variante_valor(campos[2]);
        if (variante < 0) continue;
        int x = -1, y = -1, visible = 1;
        if (nf >= 5) {
            long vx = strtol(campos[3], &fin, 10);
            if (fin != campos[3] && vx >= 0 && vx <= 4096) x = (int)vx;
            long vy = strtol(campos[4], &fin, 10);
            if (fin != campos[4] && vy >= 0 && vy <= 4096) y = (int)vy;
            if (x < 0 || y < 0) { x = -1; y = -1; }
        }
        if (nf >= 6) visible = atoi(campos[5]) ? 1 : 0;
        LinoWidgetConf *c = NULL;
        for (int i = 0; i < n_widgets_conf; i++)
            if (strcmp(widgets_conf[i].id, id) == 0) { c = &widgets_conf[i]; break; }
        if (!c) {
            if (n_widgets_conf >= LINO_MAX_WIDGETS_CONF) continue;
            c = &widgets_conf[n_widgets_conf++];
        }
        memset(c, 0, sizeof *c);
        snprintf(c->id, sizeof c->id, "%s", id);
        c->pagina = (int)pagina;
        c->variante = variante;
        c->x = x;
        c->y = y;
        c->visible = visible;
    }
    fclose(f);
}

static void guardar_config(void) {
    asegurar_carpetas();
    const char *ruta = ruta_config();
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", ruta) >= (int)sizeof tmp) return;
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "# Lino inicio - version 2\n");
    fprintf(f, "# pagina\twidget\tvariante\tx\ty\tvisible\n");
    for (int i = 0; i < n_widgets_conf; i++) {
        LinoWidgetConf *c = &widgets_conf[i];
        fprintf(f, "%d\t%s\t%s\t%d\t%d\t%d\n", c->pagina, c->id,
                variante_nombre(c->variante), c->x, c->y, c->visible);
    }
    fclose(f);
    if (rename(tmp, ruta) != 0) { remove(ruta); rename(tmp, ruta); }
}

int lino_widget_conf_cargar(const char *id, LinoWidgetConf *salida) {
    if (!id || !salida) return 0;
    for (int i = 0; i < n_widgets_conf; i++) {
        if (strcmp(widgets_conf[i].id, id) == 0) {
            *salida = widgets_conf[i];
            return 1;
        }
    }
    return 0;
}

void lino_widget_conf_guardar(const char *id, int pagina, int variante, int x, int y, int visible) {
    if (!id || !id[0]) return;
    if (variante < 0) variante = 0;
    if (variante > 2) variante = 2;
    LinoWidgetConf *c = NULL;
    for (int i = 0; i < n_widgets_conf; i++)
        if (strcmp(widgets_conf[i].id, id) == 0) { c = &widgets_conf[i]; break; }
    if (!c) {
        if (n_widgets_conf >= LINO_MAX_WIDGETS_CONF) return;
        c = &widgets_conf[n_widgets_conf++];
        memset(c, 0, sizeof *c);
        snprintf(c->id, sizeof c->id, "%s", id);
    }
    c->pagina = pagina == 0 ? 0 : 1;
    c->variante = variante;
    c->x = x;
    c->y = y;
    c->visible = visible ? 1 : 0;
    guardar_config();
}

void lino_datos_iniciar(void) {
    leer_config();
    lino_eventos_leer();
    leer_accesos();
    leer_fondos_config();
}

int lino_calendario_variante(void) {
    LinoWidgetConf c;
    if (lino_widget_conf_cargar("calendario", &c) && c.variante >= 0 && c.variante <= 2)
        return c.variante;
    return 2;
}

void lino_calendario_fijar_variante(int v) {
    if (v < 0) v = 0;
    if (v > 2) v = 2;
    LinoWidgetConf c;
    if (!lino_widget_conf_cargar("calendario", &c)) {
        memset(&c, 0, sizeof c);
        snprintf(c.id, sizeof c.id, "calendario");
        c.pagina = 1;
        c.x = c.y = -1;
        c.visible = 1;
    }
    c.variante = v;
    lino_widget_conf_guardar(c.id, c.pagina, c.variante, c.x, c.y, c.visible);
}

static const char *ACCESOS_DEFECTO[] = {"biblia", "folio", "documentos", "calendario"};

static void leer_accesos(void) {
    n_accesos = 0;
    FILE *f = fopen(ruta_accesos(), "r");
    if (!f) {
        int n = (int)(sizeof ACCESOS_DEFECTO / sizeof ACCESOS_DEFECTO[0]);
        for (int i = 0; i < n && i < LINO_MAX_ACCESOS; i++)
            snprintf(accesos[n_accesos++], LINO_TAM_ACCESO_ID, "%s", ACCESOS_DEFECTO[i]);
        return;
    }
    char linea[128];
    while (fgets(linea, sizeof linea, f) && n_accesos < LINO_MAX_ACCESOS) {
        linea[strcspn(linea, "\r\n")] = 0;
        char *p = linea;
        while (*p == ' ' || *p == '\t') p++;
        char *fin = p + strlen(p);
        while (fin > p && (fin[-1] == ' ' || fin[-1] == '\t')) *--fin = 0;
        if (!*p || *p == '#') continue;
        int dup = 0;
        for (int i = 0; i < n_accesos; i++) if (strcmp(accesos[i], p) == 0) dup = 1;
        if (dup) continue;
        snprintf(accesos[n_accesos++], LINO_TAM_ACCESO_ID, "%.23s", p);
    }
    fclose(f);
}

static void guardar_accesos(void) {
    asegurar_carpetas();
    const char *ruta = ruta_accesos();
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", ruta) >= (int)sizeof tmp) return;
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "# Lino accesos directos - un id por linea\n");
    for (int i = 0; i < n_accesos; i++) fprintf(f, "%s\n", accesos[i]);
    fclose(f);
    if (rename(tmp, ruta) != 0) { remove(ruta); rename(tmp, ruta); }
}

int lino_accesos_total(void) { return n_accesos; }

const char *lino_acceso_id(int i) {
    return i >= 0 && i < n_accesos ? accesos[i] : NULL;
}

void lino_acceso_quitar(int i) {
    if (i < 0 || i >= n_accesos) return;
    for (int j = i; j + 1 < n_accesos; j++) memcpy(accesos[j], accesos[j + 1], LINO_TAM_ACCESO_ID);
    n_accesos--;
    guardar_accesos();
}

void lino_acceso_mover(int i, int delta) {
    int j = i + delta;
    if (i < 0 || i >= n_accesos || j < 0 || j >= n_accesos) return;
    char tmp[LINO_TAM_ACCESO_ID];
    memcpy(tmp, accesos[i], LINO_TAM_ACCESO_ID);
    memcpy(accesos[i], accesos[j], LINO_TAM_ACCESO_ID);
    memcpy(accesos[j], tmp, LINO_TAM_ACCESO_ID);
    guardar_accesos();
}

void lino_acceso_reasignar(int i, const char *id) {
    if (i < 0 || i >= n_accesos || !id || !id[0]) return;
    char nuevo[LINO_TAM_ACCESO_ID];
    snprintf(nuevo, sizeof nuevo, "%.23s", id);
    for (int j = 0; j < n_accesos; j++) {
        if (j != i && strcmp(accesos[j], nuevo) == 0) {
            /* La app ya estaba en otro lugar: intercambiar posiciones. */
            char viejo[LINO_TAM_ACCESO_ID];
            memcpy(viejo, accesos[i], LINO_TAM_ACCESO_ID);
            snprintf(accesos[i], LINO_TAM_ACCESO_ID, "%s", nuevo);
            snprintf(accesos[j], LINO_TAM_ACCESO_ID, "%s", viejo);
            guardar_accesos();
            return;
        }
    }
    snprintf(accesos[i], LINO_TAM_ACCESO_ID, "%s", nuevo);
    guardar_accesos();
}

static void leer_fondos_config(void) {
    fondo_inicio[0] = fondo_reposo[0] = 0;
    FILE *f = fopen(ruta_fondos_config(), "r");
    if (!f) return;
    char linea[300];
    while (fgets(linea, sizeof linea, f)) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *tab = strchr(linea, '\t');
        if (!tab) continue;
        *tab = 0;
        if (strcmp(linea, "inicio") == 0) snprintf(fondo_inicio, sizeof fondo_inicio, "%s", tab + 1);
        else if (strcmp(linea, "reposo") == 0) snprintf(fondo_reposo, sizeof fondo_reposo, "%s", tab + 1);
    }
    fclose(f);
}

static void guardar_fondos_config(void) {
    asegurar_carpetas();
    const char *ruta = ruta_fondos_config();
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", ruta) >= (int)sizeof tmp) return;
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "# Lino fondos - archivo elegido para inicio y reposo\n");
    fprintf(f, "inicio\t%s\n", fondo_inicio);
    fprintf(f, "reposo\t%s\n", fondo_reposo);
    fclose(f);
    if (rename(tmp, ruta) != 0) { remove(ruta); rename(tmp, ruta); }
}

const char *lino_fondo_elegido(const char *tipo) {
    return (tipo && strcmp(tipo, "reposo") == 0) ? fondo_reposo : fondo_inicio;
}

void lino_fondo_elegir(const char *tipo, const char *archivo) {
    if (!archivo) archivo = "";
    if (tipo && strcmp(tipo, "reposo") == 0)
        snprintf(fondo_reposo, sizeof fondo_reposo, "%s", archivo);
    else
        snprintf(fondo_inicio, sizeof fondo_inicio, "%s", archivo);
    guardar_fondos_config();
}
