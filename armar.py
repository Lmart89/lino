"""Compila Lino para Kindle y prepara su lanzador de biblioteca.

Qué hace:
  1. Genera lv_conf.h a partir de lv_conf_template.h de LVGL 9.6.
  2. Compila LVGL en obj/ y lo archiva como obj/liblvgl.a (reutiliza objetos).
  3. Convierte los SVG de iconos/ en obj/lino_iconos.c/.h.
  4. Enlaza main.c + kindle_pantalla.c + lino.c con LVGL (ARMv7 estático).
  5. Deja en salida/lino/ el binario y las fuentes; en salida/documents/
     genera Lino.sh, el lanzador de biblioteca con el icono de Lino incrustado.

Requisitos:
  - Python 3 con Pillow (para lino_iconos.py)
  - Zig (en PATH, en la variable ZIG o en la ruta por defecto de abajo)
  - Código fuente de LVGL 9.6.0 en terceros/lvgl-9.6.0 (o en la ruta de LVGL):
      git clone --depth 1 --branch v9.6.0 https://github.com/lvgl/lvgl.git terceros/lvgl-9.6.0

Uso: python armar.py
"""
import base64
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

AQUI = os.path.dirname(os.path.abspath(__file__))
LVGL = os.environ.get("LVGL") or os.path.join(AQUI, "terceros", "lvgl-9.6.0")
OBJ = os.path.join(AQUI, "obj")
SALIDA = os.path.join(AQUI, "salida")
DEST = os.path.join(SALIDA, "lino")
DOCS = os.path.join(SALIDA, "documents")
OBJETIVO = ["-target", "arm-linux-musleabihf", "-mcpu=cortex_a9"]

# Ajustes de LVGL para la pantalla de tinta (L8) y las fuentes TTF de Lino.
AJUSTES = [
    ("LV_COLOR_FORMAT_DEFAULT", "LV_COLOR_FORMAT_L8"),
    ("LV_USE_STDLIB_MALLOC", "LV_STDLIB_CLIB"),
    ("LV_USE_STDLIB_STRING", "LV_STDLIB_CLIB"),
    ("LV_USE_STDLIB_SPRINTF", "LV_STDLIB_CLIB"),
    ("LV_DEF_REFR_PERIOD", "50"),
    ("LV_USE_LOG", "1"),
    ("LV_LOG_LEVEL", "LV_LOG_LEVEL_WARN"),
    ("LV_LOG_PRINTF", "1"),
    ("LV_USE_TINY_TTF", "1"),
    ("LV_TINY_TTF_CACHE_GLYPH_CNT", "256"),
    ("LV_FONT_MONTSERRAT_28", "1"),   # símbolos del teclado en pantalla
    ("LV_USE_THEME_MONO", "1"),
    ("LV_BUILD_EXAMPLES", "0"),
    ("LV_BUILD_DEMOS", "0"),
]


def buscar_zig():
    for ruta in (os.environ.get("ZIG"), shutil.which("zig"),
                 r"C:\Users\LyB\tools\zig-x86_64-windows-0.17.1\zig.exe"):
        if ruta and os.path.exists(ruta):
            return ruta
    sys.exit("No encuentro zig. Instálalo, añádelo al PATH o define la variable ZIG.")


ZIG = buscar_zig()
CFLAGS = OBJETIVO + ["-O2", "-DLV_CONF_INCLUDE_SIMPLE", "-I", AQUI, "-I", LVGL,
                     "-I", OBJ, "-Wno-everything"]


def generar_conf():
    plantilla = os.path.join(LVGL, "lv_conf_template.h")
    if not os.path.exists(plantilla):
        sys.exit("Falta LVGL 9.6.0 en " + LVGL + "\n"
                 "  git clone --depth 1 --branch v9.6.0 https://github.com/lvgl/lvgl.git "
                 "terceros/lvgl-9.6.0")
    with open(plantilla, encoding="utf-8") as f:
        t = f.read()
    t = t.replace('#if 0 /* Set this to "1" to enable content */', "#if 1", 1)
    for macro, valor in AJUSTES:
        t, n = re.subn(rf"^(\s*#define {macro}\s+)\S.*$", rf"\g<1>{valor}", t, count=1,
                       flags=re.M)
        if n != 1:
            sys.exit("lv_conf: no encontré " + macro + " en la plantilla de LVGL")
    t = "/* Generado por armar.py desde lv_conf_template.h. No editar a mano. */\n" + t
    ruta = os.path.join(AQUI, "lv_conf.h")
    viejo = open(ruta, encoding="utf-8").read() if os.path.exists(ruta) else None
    if viejo != t:
        with open(ruta, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
        shutil.rmtree(OBJ, ignore_errors=True)


def fuentes_lvgl():
    for raiz, _, archivos in os.walk(os.path.join(LVGL, "src")):
        for a in archivos:
            if a.endswith(".c"):
                yield os.path.join(raiz, a)


def compilar_uno(c):
    rel = os.path.relpath(c, LVGL)
    o = os.path.join(OBJ, rel.replace(os.sep, "__")[:-2] + ".o")
    if os.path.exists(o) and os.path.getmtime(o) > os.path.getmtime(c):
        return o, None
    r = subprocess.run([ZIG, "cc", *CFLAGS, "-c", c, "-o", o],
                       capture_output=True, text=True)
    return o, (r.stderr if r.returncode else None)


def main():
    os.makedirs(OBJ, exist_ok=True)
    os.makedirs(DEST, exist_ok=True)
    os.makedirs(DOCS, exist_ok=True)
    generar_conf()
    os.makedirs(OBJ, exist_ok=True)

    lista = list(fuentes_lvgl())
    print(f"LVGL: {len(lista)} archivos .c")
    objetos, errores = [], []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as p:
        for i, (o, err) in enumerate(p.map(compilar_uno, lista), 1):
            if err:
                errores.append(err)
            objetos.append(o)
            if i % 50 == 0:
                print(f"  {i}/{len(lista)}")
    if errores:
        print("\n".join(errores[:5]))
        sys.exit(f"{len(errores)} archivos de LVGL no compilaron")

    lib = os.path.join(OBJ, "liblvgl.a")
    if os.path.exists(lib):
        os.remove(lib)
    lista_ar = os.path.join(OBJ, "objetos.txt")
    with open(lista_ar, "w", encoding="utf-8") as f:
        f.write("\n".join('"' + o.replace("\\", "/") + '"' for o in objetos))
    subprocess.run([ZIG, "ar", "rcs", lib, "@" + lista_ar], check=True)

    import lino_iconos
    lino_iconos.iconos(OBJ)

    for nombre in ("Inter-Regular.ttf", "Inter-SemiBold.ttf", "Inter-Bold.ttf",
                   "LICENSE-Inter.txt"):
        shutil.copyfile(os.path.join(AQUI, "fuentes", nombre), os.path.join(DEST, nombre))

    with open(os.path.join(AQUI, "lino.sh"), "rb") as f:
        sh = f.read().replace(b"\r\n", b"\n")
    with open(os.path.join(DEST, "lino.sh"), "wb") as f:
        f.write(sh)

    with open(os.path.join(AQUI, "lino_lanzadores.py"), "rb") as f:
        escaner = f.read().replace(b"\r\n", b"\n")
    with open(os.path.join(DEST, "lino_lanzadores.py"), "wb") as f:
        f.write(escaner)
    with open(os.path.join(AQUI, "lino_fondos.py"), "rb") as f:
        escaner_fondos = f.read().replace(b"\r\n", b"\n")
    with open(os.path.join(DEST, "lino_fondos.py"), "wb") as f:
        f.write(escaner_fondos)
    for nombre_py in ("lino_apps.py", "lino_apps_validar.py", "lino_actualizar.py"):
        with open(os.path.join(AQUI, nombre_py), "rb") as f:
            codigo = f.read().replace(b"\r\n", b"\n")
        with open(os.path.join(DEST, nombre_py), "wb") as f:
            f.write(codigo)

    with open(os.path.join(AQUI, "iconos", "lino_lanzador.png"), "rb") as f:
        icono = "# Icon: data:image/png;base64," + base64.b64encode(f.read()).decode("ascii")
    with open(os.path.join(DOCS, "Lino.sh"), "w", newline="\n", encoding="ascii") as f:
        f.write("#!/bin/sh\n# Name: Lino Inicio\n# Author: Lino\n" + icono +
                "\n# DontUseFBInk\n\n/mnt/us/lino/lino.sh\n")

    exe = os.path.join(DEST, "lino")
    propios = [os.path.join(AQUI, n) for n in ("main.c", "kindle_pantalla.c", "lino.c", "lino_datos.c",
                                                "lino_lanzadores.c", "lino_apps.c", "lino_fondos.c",
                                                "lino_teclado.c")]
    cmd = [ZIG, "cc", *CFLAGS, "-DMINUTOS_INACTIVO=1440", "-static", "-s", "-o", exe,
           *propios, os.path.join(OBJ, "lino_iconos.c"), lib, "-lm"]
    print("enlazando lino...")
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stderr[-12000:])
        sys.exit("falló el enlace de lino")
    print("lino:", os.path.getsize(exe) // 1024, "KB")
    print("Lino listo en", DEST)


if __name__ == "__main__":
    main()
