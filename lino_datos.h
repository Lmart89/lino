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

/* Accesos directos de la parte inferior de Inicio (máximo 5). */
#define LINO_MAX_ACCESOS 5
#define LINO_TAM_ACCESO_ID 24
int lino_accesos_total(void);
const char *lino_acceso_id(int i);
void lino_acceso_quitar(int i);
void lino_acceso_mover(int i, int delta);
void lino_acceso_reasignar(int i, const char *id);

/* Fondos elegidos por el usuario: tipo es "inicio" (las dos páginas de Inicio)
   o "reposo" (pantalla de suspensión). archivo vacío = sin imagen. */
const char *lino_fondo_elegido(const char *tipo);
void lino_fondo_elegir(const char *tipo, const char *archivo);
