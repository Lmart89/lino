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
static int variante;

const char *lino_calendario_ruta(void) {
    const char *e = getenv("LINO_CALENDARIO");
    return e ? e : "/mnt/us/lino/data/calendario.tsv";
}

static const char *ruta_config(void) {
    const char *e = getenv("LINO_INICIO");
    return e ? e : "/mnt/us/lino/config/inicio.tsv";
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

static void leer_config(void) {
    variante = 2;
    FILE *f = fopen(ruta_config(), "r");
    if (!f) return;
    char linea[256];
    while (fgets(linea, sizeof linea, f)) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        int pagina = -1;
        char widget[64] = "", valor[64] = "";
        if (sscanf(linea, "%d\t%63[^\t]\t%63s", &pagina, widget, valor) == 3 &&
            pagina == 1 && strcmp(widget, "calendario") == 0) {
            if (strcmp(valor, "pequeno") == 0) variante = 0;
            else if (strcmp(valor, "mediano") == 0) variante = 1;
            else if (strcmp(valor, "grande") == 0) variante = 2;
        }
    }
    fclose(f);
    if (variante < 0 || variante > 2) variante = 2;
}

void lino_datos_iniciar(void) {
    leer_config();
    lino_eventos_leer();
}

int lino_calendario_variante(void) { return variante; }

void lino_calendario_fijar_variante(int v) {
    if (v < 0) v = 0;
    if (v > 2) v = 2;
    variante = v;
    asegurar_carpetas();
    const char *ruta = ruta_config();
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", ruta) >= (int)sizeof tmp) return;
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "# Lino inicio - version 1\n");
    fprintf(f, "# pagina\twidget\tvariante\n");
    fprintf(f, "1\tcalendario\t%s\n", variante_nombre(variante));
    fclose(f);
    if (rename(tmp, ruta) != 0) { remove(ruta); rename(tmp, ruta); }
}
