/* Datos locales de Lino: eventos de calendario y configuración de inicio. */
#pragma once
#include <stddef.h>

#define LINO_MAX_EVENTOS 96
#define LINO_TAM_TITULO 64
#define LINO_TAM_NOTA 160

typedef struct {
    char fecha[11];                 /* AAAA-MM-DD */
    char hora[6];                   /* HH:MM */
    char titulo[LINO_TAM_TITULO];
    char nota[LINO_TAM_NOTA];
} LinoEvento;

void lino_datos_iniciar(void);

int lino_eventos_total(void);
const LinoEvento *lino_evento(int i);
int lino_evento_agregar(const char *fecha, const char *hora, const char *titulo, const char *nota);
void lino_evento_borrar(int i);
void lino_eventos_leer(void);
const char *lino_calendario_ruta(void);

/* Variante del widget de calendario: 0 = pequeño (2x2), 1 = mediano (4x2), 2 = grande (4x4). */
int lino_calendario_variante(void);
void lino_calendario_fijar_variante(int v);
