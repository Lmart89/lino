#include "lino_apps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LinoMiniApp apps[LINO_MAX_MINI_APPS];
static int n_apps;

static const char *ruta_manifiesto(void) {
    const char *e = getenv("LINO_APPS_MANIFEST");
    return (e && *e) ? e : "/mnt/us/lino/cache/apps/manifest.tsv";
}

static void liberar_app(LinoMiniApp *a) {
    free(a->datos);
    free(a->datos_mini);
    a->datos = a->datos_mini = NULL;
}

void lino_apps_liberar(void) {
    for (int i = 0; i < n_apps; i++) liberar_app(&apps[i]);
    memset(apps, 0, sizeof apps);
    n_apps = 0;
}

static int cargar_a8(const char *directorio, const char *archivo, int w, int h,
                     lv_image_dsc_t *imagen, uint8_t **datos) {
    if (!archivo[0] || w <= 0 || h <= 0 || w > 512 || h > 512) return 0;
    char ruta[1024];
    if (snprintf(ruta, sizeof ruta, "%s/%s", directorio, archivo) >= (int)sizeof ruta) return 0;
    FILE *f = fopen(ruta, "rb");
    if (!f) return 0;
    size_t bytes = (size_t)w * (size_t)h;
    uint8_t *buf = malloc(bytes);
    if (!buf) { fclose(f); return 0; }
    if (fread(buf, 1, bytes, f) != bytes) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    memset(imagen, 0, sizeof *imagen);
    imagen->header.magic = LV_IMAGE_HEADER_MAGIC;
    imagen->header.cf = LV_COLOR_FORMAT_A8;
    imagen->header.flags = 0;
    imagen->header.w = (uint32_t)w;
    imagen->header.h = (uint32_t)h;
    imagen->header.stride = (uint32_t)w;
    imagen->data_size = (uint32_t)bytes;
    imagen->data = buf;
    *datos = buf;
    return 1;
}

int lino_apps_cargar(void) {
    lino_apps_liberar();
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

    char linea[1600];
    while (fgets(linea, sizeof linea, f) && n_apps < LINO_MAX_MINI_APPS) {
        linea[strcspn(linea, "\r\n")] = 0;
        if (!linea[0] || linea[0] == '#') continue;
        char *campos[11] = {0};
        char *p = linea;
        for (int k = 0; k < 11; k++) {
            campos[k] = p;
            if (k == 10) break;
            char *t = strchr(p, '\t');
            if (!t) { campos[k + 1] = NULL; break; }
            *t = 0;
            p = t + 1;
        }
        if (!campos[0] || !campos[1] || !campos[2] || !campos[3] ||
            !campos[4] || !campos[5] || !campos[6] || !campos[7] ||
            !campos[8] || !campos[9] || !campos[10]) continue;
        if (!campos[0][0] || !campos[1][0] || !campos[4][0] || !campos[7][0]) continue;
        int w = atoi(campos[5]), h = atoi(campos[6]);
        int mw = atoi(campos[8]), mh = atoi(campos[9]);

        LinoMiniApp *a = &apps[n_apps];
        memset(a, 0, sizeof *a);
        snprintf(a->id, sizeof a->id, "%s", campos[0]);
        snprintf(a->nombre, sizeof a->nombre, "%s", campos[1]);
        snprintf(a->version, sizeof a->version, "%s", campos[2]);
        snprintf(a->archivo_icono, sizeof a->archivo_icono, "%s", campos[4]);
        snprintf(a->archivo_mini, sizeof a->archivo_mini, "%s", campos[7]);
        snprintf(a->resumen, sizeof a->resumen, "%s", campos[10]);
        a->ancho = w; a->alto = h; a->mini_ancho = mw; a->mini_alto = mh;
        if (!cargar_a8(directorio, campos[4], w, h, &a->imagen, &a->datos)) continue;
        if (!cargar_a8(directorio, campos[7], mw, mh, &a->imagen_mini, &a->datos_mini)) {
            liberar_app(a);
            continue;
        }
        n_apps++;
    }
    fclose(f);
    return n_apps;
}

int lino_apps_total(void) { return n_apps; }

LinoMiniApp *lino_app(int i) {
    return i >= 0 && i < n_apps ? &apps[i] : NULL;
}
