#include "lino_fondos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LinoFondo fondos[LINO_MAX_FONDOS];
static int n_fondos;
static char directorio[512];

void lino_fondos_liberar(void) {
    for (int i = 0; i < n_fondos; i++) {
        free(fondos[i].datos);
        free(fondos[i].datos_mini);
    }
    memset(fondos, 0, sizeof fondos);
    n_fondos = 0;
}

static int _cargar_imagen(LinoFondo *f, const char *archivo, int w, int h,
                          lv_image_dsc_t *dsc, uint8_t **datos, int *cargada) {
    if (*cargada) return 1;
    char ruta[1024];
    if (snprintf(ruta, sizeof ruta, "%s/%s", directorio, archivo) >= (int)sizeof ruta) return 0;
    FILE *fich = fopen(ruta, "rb");
    if (!fich) return 0;
    size_t bytes = (size_t)w * (size_t)h;
    uint8_t *buf = malloc(bytes);
    if (!buf) { fclose(fich); return 0; }
    if (fread(buf, 1, bytes, fich) != bytes) {
        free(buf);
        fclose(fich);
        return 0;
    }
    fclose(fich);
    memset(dsc, 0, sizeof *dsc);
    dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf = LV_COLOR_FORMAT_L8;
    dsc->header.flags = 0;
    dsc->header.w = (uint32_t)w;
    dsc->header.h = (uint32_t)h;
    dsc->header.stride = (uint32_t)w;
    dsc->data_size = (uint32_t)bytes;
    dsc->data = buf;
    *datos = buf;
    *cargada = 1;
    (void)f;
    return 1;
}

const lv_image_dsc_t *lino_fondo_imagen(LinoFondo *f) {
    if (!f) return NULL;
    if (!_cargar_imagen(f, f->l8, f->ancho, f->alto, &f->imagen, &f->datos, &f->imagen_cargada))
        return NULL;
    return &f->imagen;
}

const lv_image_dsc_t *lino_fondo_miniatura(LinoFondo *f) {
    if (!f) return NULL;
    if (!_cargar_imagen(f, f->mini, f->mini_ancho, f->mini_alto, &f->miniatura,
                        &f->datos_mini, &f->mini_cargada))
        return NULL;
    return &f->miniatura;
}

int lino_fondos_cargar(void) {
    lino_fondos_liberar();
    const char *e = getenv("LINO_FONDOS_MANIFEST");
    const char *manifiesto = (e && *e) ? e : "/mnt/us/lino/cache/fondos/manifest.tsv";
    const char *barra = strrchr(manifiesto, '/');
    if (barra) {
        size_t n = (size_t)(barra - manifiesto);
        if (n >= sizeof directorio) n = sizeof directorio - 1;
        memcpy(directorio, manifiesto, n);
        directorio[n] = 0;
    } else {
        strcpy(directorio, ".");
    }
    FILE *f = fopen(manifiesto, "r");
    if (!f) return 0;
    char linea[1400];
    while (fgets(linea, sizeof linea, f) && n_fondos < LINO_MAX_FONDOS) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *campos[9] = {0};
        char *p = linea;
        for (int k = 0; k < 9; k++) {
            campos[k] = p;
            if (k == 8) break;
            char *t = strchr(p, '\t');
            if (!t) { campos[k + 1] = NULL; break; }
            *t = 0;
            p = t + 1;
        }
        if (!campos[1] || !campos[2] || !campos[3] || !campos[4] || !campos[5] ||
            !campos[6] || !campos[7] || !campos[8]) continue;
        int w = atoi(campos[5]), h = atoi(campos[6]);
        int mw = atoi(campos[7]), mh = atoi(campos[8]);
        if (w <= 0 || h <= 0 || mw <= 0 || mh <= 0 || w > 4096 || h > 4096) continue;
        LinoFondo *d = &fondos[n_fondos];
        memset(d, 0, sizeof *d);
        snprintf(d->tipo, sizeof d->tipo, "%s", campos[0]);
        snprintf(d->archivo, sizeof d->archivo, "%s", campos[1]);
        snprintf(d->nombre, sizeof d->nombre, "%s", campos[2]);
        snprintf(d->l8, sizeof d->l8, "%s", campos[3]);
        snprintf(d->mini, sizeof d->mini, "%s", campos[4]);
        d->ancho = w; d->alto = h; d->mini_ancho = mw; d->mini_alto = mh;
        n_fondos++;
    }
    fclose(f);
    return n_fondos;
}

int lino_fondos_total(void) { return n_fondos; }

LinoFondo *lino_fondo(int i) {
    return i >= 0 && i < n_fondos ? &fondos[i] : NULL;
}

LinoFondo *lino_fondo_buscar(const char *tipo, const char *archivo) {
    if (!tipo || !archivo || !*archivo) return NULL;
    for (int i = 0; i < n_fondos; i++)
        if (strcmp(fondos[i].tipo, tipo) == 0 && strcmp(fondos[i].archivo, archivo) == 0)
            return &fondos[i];
    return NULL;
}
