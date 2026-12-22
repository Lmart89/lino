#include "lino_lanzadores.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LinoLanzador lanzadores[LINO_MAX_LANZADORES];
static int n_lanzadores;

static const char *ruta_manifiesto(void) {
    const char *e = getenv("LINO_LANZADORES");
    return (e && *e) ? e : "/mnt/us/lino/cache/lanzadores/manifest.tsv";
}

void lino_lanzadores_liberar(void) {
    for (int i = 0; i < n_lanzadores; i++) {
        free(lanzadores[i].datos);
        lanzadores[i].datos = NULL;
    }
    memset(lanzadores, 0, sizeof lanzadores);
    n_lanzadores = 0;
}

int lino_lanzadores_cargar(void) {
    lino_lanzadores_liberar();
    const char *manifiesto = ruta_manifiesto();
    FILE *f = fopen(manifiesto, "r");
    if (!f) return 0;

    char directorio[512];
    const char *barra = strrchr(manifiesto, '/');
    if (barra) {
        size_t n = (size_t)(barra - manifiesto);
        if (n >= sizeof directorio) n = sizeof directorio - 1;
        memcpy(directorio, manifiesto, n);
        directorio[n] = 0;
    } else {
        strcpy(directorio, ".");
    }

    char linea[1200];
    while (fgets(linea, sizeof linea, f) && n_lanzadores < LINO_MAX_LANZADORES) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *campos[5] = {0};
        char *p = linea;
        for (int k = 0; k < 5; k++) {
            campos[k] = p;
            if (k == 4) break;
            char *t = strchr(p, '\t');
            if (!t) { campos[k + 1] = NULL; break; }
            *t = 0;
            p = t + 1;
        }
        if (!campos[0] || !campos[1] || !campos[2] || !campos[3] || !campos[4]) continue;
        int w = atoi(campos[3]), h = atoi(campos[4]);
        if (w <= 0 || h <= 0 || w > 512 || h > 512) continue;

        char senda[1024];
        if (snprintf(senda, sizeof senda, "%s/%s", directorio, campos[2]) >= (int)sizeof senda) continue;
        FILE *fi = fopen(senda, "rb");
        if (!fi) continue;
        size_t bytes = (size_t)w * (size_t)h;
        uint8_t *datos = malloc(bytes);
        if (!datos) { fclose(fi); break; }
        if (fread(datos, 1, bytes, fi) != bytes) {
            free(datos);
            fclose(fi);
            continue;
        }
        fclose(fi);

        LinoLanzador *l = &lanzadores[n_lanzadores];
        memset(l, 0, sizeof *l);
        snprintf(l->ruta, sizeof l->ruta, "%s", campos[0]);
        snprintf(l->nombre, sizeof l->nombre, "%s", campos[1]);
        snprintf(l->archivo_icono, sizeof l->archivo_icono, "%s", campos[2]);
        l->ancho = w;
        l->alto = h;
        l->datos = datos;
        l->imagen.header.magic = LV_IMAGE_HEADER_MAGIC;
        l->imagen.header.cf = LV_COLOR_FORMAT_A8;
        l->imagen.header.flags = 0;
        l->imagen.header.w = (uint32_t)w;
        l->imagen.header.h = (uint32_t)h;
        l->imagen.header.stride = (uint32_t)w;
        l->imagen.data_size = (uint32_t)bytes;
        l->imagen.data = datos;
        n_lanzadores++;
    }
    fclose(f);
    return n_lanzadores;
}

int lino_lanzadores_total(void) { return n_lanzadores; }

LinoLanzador *lino_lanzador(int i) {
    return i >= 0 && i < n_lanzadores ? &lanzadores[i] : NULL;
}
