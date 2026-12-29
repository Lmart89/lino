"""Iconos de Lino: convierte sus SVG en imágenes A8 de LVGL (obj/lino_iconos.c/.h)."""
import os

import lino_svg

AQUI = os.path.dirname(os.path.abspath(__file__))
UI = os.path.join(AQUI, "iconos", "ui")
LINO = os.path.join(AQUI, "iconos", "lino")

ICONOS = [
    ("li_book", os.path.join(UI, "book.svg"), 56, 56),
    ("li_biblia", os.path.join(LINO, "biblia.svg"), 56, 56),
    ("li_settings", os.path.join(UI, "settings.svg"), 56, 56),
    ("li_info", os.path.join(UI, "info.svg"), 56, 56),
    ("li_home", os.path.join(UI, "home.svg"), 56, 56),
    ("li_bell", os.path.join(LINO, "bell.svg"), 56, 56),
    ("li_wifi", os.path.join(LINO, "wifi.svg"), 56, 56),
    ("li_refresh", os.path.join(LINO, "refresh.svg"), 56, 56),
    ("li_moon", os.path.join(LINO, "moon.svg"), 56, 56),
    ("li_sun", os.path.join(LINO, "sun.svg"), 56, 56),
    ("li_close", os.path.join(LINO, "close.svg"), 56, 56),
    ("li_chevron_up", os.path.join(LINO, "chevron_up.svg"), 56, 56),
    ("li_chevron_down", os.path.join(LINO, "chevron_down.svg"), 56, 56),
    ("li_back", os.path.join(LINO, "back.svg"), 56, 56),
    ("li_battery", os.path.join(LINO, "battery.svg"), 56, 56),
    ("li_apps", os.path.join(UI, "apps.svg"), 56, 56),
    ("li_arrow", os.path.join(UI, "arrow.svg"), 56, 56),
    ("li_calendar", os.path.join(UI, "calendar.svg"), 56, 56),
    ("li_notes", os.path.join(UI, "notes.svg"), 56, 56),
    ("li_calculadora", os.path.join(LINO, "calculadora.svg"), 56, 56),
    ("li_folio", os.path.join(LINO, "folio.svg"), 56, 56),
    ("li_documentos", os.path.join(LINO, "documentos.svg"), 56, 56),
    ("li_fondo", os.path.join(LINO, "fondo.svg"), 56, 56),
    ("li_red", os.path.join(UI, "red.svg"), 56, 56),
    ("li_ssh", os.path.join(UI, "ssh.svg"), 56, 56),
]


def iconos(obj):
    os.makedirs(obj, exist_ok=True)
    c = ['/* Generado por lino_iconos.py desde los SVG de Lino. No editar. */',
         '#include "lvgl.h"', '#include "lino_iconos.h"', '']
    hdr = ['/* Generado por lino_iconos.py. Iconos de Lino en A8. */',
           '#pragma once', '#include "lvgl.h"', '']
    for nombre, ruta, w, h in ICONOS:
        m = lino_svg.mascara(ruta, w, h)
        datos = m.tobytes()
        filas = []
        for i in range(0, len(datos), 32):
            filas.append("    " + ",".join(str(b) for b in datos[i:i + 32]) + ",")
        c.append(f"static const uint8_t {nombre}_map[] = {{")
        c.extend(filas)
        c.append("};")
        c.append(f"const lv_image_dsc_t {nombre} = {{")
        c.append(f"    .header = {{ .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = {w}, .h = {h},"
                 f" .stride = {w} }},")
        c.append(f"    .data_size = {len(datos)},")
        c.append(f"    .data = {nombre}_map,")
        c.append("};")
        c.append("")
        hdr.append(f"extern const lv_image_dsc_t {nombre};   /* {os.path.basename(ruta)}, {w}x{h} */")
    with open(os.path.join(obj, "lino_iconos.c"), "w", encoding="utf-8", newline="\n") as s:
        s.write("\n".join(c) + "\n")
    with open(os.path.join(obj, "lino_iconos.h"), "w", encoding="utf-8", newline="\n") as s:
        s.write("\n".join(hdr) + "\n")
    print(f"iconos Lino: {len(ICONOS)} imágenes A8")


if __name__ == "__main__":
    import sys
    iconos(sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, "obj"))
