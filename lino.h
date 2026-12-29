/* Lino: interfaz de inicio propia para Kindle (C + LVGL, sin KOReader ni BSH). */
#pragma once
#include "lvgl.h"

#define LINO_VERSION "0.7"

void lino_crear(void (*al_salir)(lv_event_t *));
void lino_salir(void);
void lino_dormir(int si);
int lino_codigo_salida(void);

/* Páginas del panel y de ajustes (también las usa el arnés de escritorio). */
void lino_mostrar_panel(void);
void lino_cerrar_panel(void);
int lino_panel_abierto(void);
void lino_abrir_ajustes(void);
void lino_abrir_acerca(void);
void lino_abrir_actualizar(void);
void lino_abrir_fondos(const char *tipo);
/* Lista de add-ons detectados en /mnt/us/lino/apps (Ajustes → Aplicaciones). */
void lino_abrir_apps(void);
/* Ajustes de red: Wi-Fi, dirección IP y servidor SSH (Ajustes → Ajustes de red). */
void lino_abrir_red(void);
/* Diálogo para cambiar el puerto del servidor SSH (también para pruebas). */
void lino_abrir_puerto_ssh(void);
/* Abre Calendario y su diálogo de Nuevo evento (también para pruebas). */
void lino_calendario_nuevo_evento(void);

/* Inicio tipo tableta: dos páginas y cajón de aplicaciones. */
void lino_ir_pagina(int n);
int lino_pagina_actual(void);
void lino_mostrar_cajon(void);
void lino_cerrar_cajon(void);
int lino_cajon_abierto(void);
