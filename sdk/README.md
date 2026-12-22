# SDK de add-ons de Lino — Fase 0

Esta carpeta contiene el **contrato público** y las herramientas mínimas para que una
mini-app de Lino viva en su propio repositorio y se compile como ejecutable separado.

El documento normativo es [`docs/MINI_APPS.md`](../docs/MINI_APPS.md), contrato `api = 1`.

## Contenido

| Ruta | Qué es |
| --- | --- |
| `include/lino_app.h` | Versión de API, variables de entorno y códigos de salida |
| `validar_paquete.py` | Validador de un paquete: manifiesto, `exec` e icono PNG (fachada de `lino_apps_validar.py`) |
| `plantilla/` | Paquete de ejemplo `hola`: manifiesto, icono propio, fuente C y `construir.py` |
| `pruebas/test_contrato.py` | Pruebas positivas y negativas del contrato |

Los add-ons **no se enlazan dentro de Lino** ni modifican `lino.c`. Cada uno es un binario
ARM estático con su propio repositorio; el escáner `lino_apps.py` ya los descubre en
`/mnt/us/lino/apps/<id>/`, Lino los lista en el cajón y en Ajustes → Aplicaciones, y el
supervisor los lanza con `app:<id>`. El SDK gráfico (dibujo, tinta, tema, controles y
teclado) todavía no está incluido: llega en la Fase 3.

## Validar un paquete

```powershell
python sdk/validar_paquete.py <carpeta_del_paquete>
python sdk/validar_paquete.py --json <carpeta_del_paquete>
```

Devuelve `OK` con código 0 o `ERROR` con código 1. Usa Pillow para comprobar que el icono
sea PNG cuadrado de 256–2048 px. En Windows no se comprueba el bit de ejecución de `exec`
(sí se hace en el Kindle).

## Probar la plantilla

Con Zig disponible en `ZIG` o en el `PATH`:

```powershell
python sdk/plantilla/construir.py
python sdk/validar_paquete.py sdk/plantilla
```

La compilación escribe `sdk/plantilla/bin/hola` (ignorado por git). Es una fuente mínima que
imprime su `LINO_APP_ID` y vuelve con código 0: demuestra el empaquetado y el contrato de
proceso, todavía sin interfaz gráfica. El SDK de dibujo/tinta, tema, controles y teclado
llega en la Fase 3.

Pruebas del contrato:

```powershell
python -m unittest discover -s sdk/pruebas -v
```

## Próximos pasos

1. ~~Fase 1: escáner y registro (`lino_apps.py`, `lino_apps.c/.h`).~~ Hecha.
2. ~~Fase 2: `app:<id>` en el supervisor, cajón de apps y vuelta a Lino.~~ Hecha.
3. Fase 3: biblioteca de interfaz y **Calculadora** como primera app.
4. Fase 4: **KindlePad** (icono propio, notas y teclado) y **Archivos** en solo lectura.

Para probar un paquete en el PW3, copia su carpeta en `/mnt/us/lino/apps/` y reinicia Lino;
en el siguiente escaneo aparece en el cajón. Un `.disabled` dentro de la carpeta lo oculta.
