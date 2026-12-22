#!/usr/bin/env python3
"""Descubre los lanzadores .sh de /mnt/us/documents para Lino.

Lee el nombre y el icono PNG incrustado en los propios launchers de Kindle y
deja un manifiesto TSV y miniaturas A8 en la caché de Lino. Lino solo lee esos
archivos; el escaneo se hace con Python/Pillow, disponible en el PW3.

Uso normal: python3 /mnt/us/lino/lino_lanzadores.py
Variables para pruebas: LINO_DOCUMENTS y LINO_LANZADORES_DIR.
"""
import base64
import io
import os
import re
import shlex
import sys

from PIL import Image, ImageDraw, ImageOps

ANCHO = 160
ALTO = 240
DOCS = os.environ.get("LINO_DOCUMENTS", "/mnt/us/documents")
CACHE = os.environ.get("LINO_LANZADORES_DIR", "/mnt/us/lino/cache/lanzadores")
NOMBRE_RE = re.compile(rb"^# Name:[ \t]*(.*?)[ \t]*\r?$", re.M)
DONT_RE = re.compile(rb"^# DontUseFBInk[ \t]*\r?$", re.M)
ICONO_RE = re.compile(rb"^# Icon:[ \t]*data:image/([a-zA-Z0-9.+-]+);base64,([^\r\n]+)", re.M)


def _bytes_alpha(imagen):
    """Luminancia -> máscara A8: tinta = alfa, blanco = transparente."""
    return bytes(255 - v for v in imagen.tobytes())


def _miniatura(icono):
    try:
        im = Image.open(io.BytesIO(icono))
        if im.mode in ("RGBA", "LA") or "transparency" in im.info:
            fondo = Image.new("RGBA", im.size, (255, 255, 255, 255))
            fondo.alpha_composite(im.convert("RGBA"))
            gris = fondo.convert("L")
        else:
            gris = im.convert("L")
        gris.thumbnail((ANCHO, ALTO), getattr(Image, "Resampling", Image).LANCZOS)
        lienzo = Image.new("L", (ANCHO, ALTO), 255)
        lienzo.paste(gris, ((ANCHO - gris.width) // 2, (ALTO - gris.height) // 2))
        lienzo = ImageOps.autocontrast(lienzo)
        return _bytes_alpha(lienzo)
    except Exception:
        return None


def _generico():
    """Icono neutro para un lanzador que no trae # Icon."""
    im = Image.new("L", (ANCHO, ALTO), 255)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((31, 57, 129, 183), radius=20, outline=35, width=5)
    for x, y in ((51, 78), (93, 78), (51, 132), (93, 132)):
        d.rounded_rectangle((x, y, x + 26, y + 22), radius=5, fill=45)
    return _bytes_alpha(ImageOps.autocontrast(im))


def _leer(ruta):
    try:
        with open(ruta, "rb") as f:
            return f.read()
    except OSError:
        return b""


def _extraer_orden(datos, fn):
    """Saca del launcher solo la orden y el directorio; nunca lo ejecuta.

    - Los lanzadores de una sola orden (BSH, Folio, KOReader, Consola…)
      aportan su comando absoluto y sus argumentos.
    - GambatteK2 usa bash, sed y $ARCH; se lanza su binario directamente.
    - Un script complejo (KindleForge, que además es instalador) se deja
      como perfil de compatibilidad con su propio .sh.
    """
    if fn == "gambatte-k2.sh":
        base = "/mnt/us/extensions/gambatte-k2"
        arch = "armhf" if os.path.exists("/lib/ld-linux-armhf.so.3") else "armel"
        return ([os.path.join(base, "gambatte-k2-" + arch)], base, "directo")

    texto = datos.decode("utf-8", "replace").replace("\r\n", "\n")
    lineas = []
    for raw in texto.split("\n"):
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        lineas.append(s)
    if len(lineas) == 1:
        try:
            argv = shlex.split(lineas[0], comments=True)
        except ValueError:
            argv = None
        if argv and argv[0].startswith("/") and " " not in argv[0]:
            return (argv, DOCS, "directo")
    return ([os.path.abspath(os.path.join(DOCS, fn))], DOCS, "compatibilidad")


def _escribir_lanzador(destino, fn, argv, cwd, perfil):
    """Genera nuestro propio .sh: /bin/sh, ruta y argumentos extraídos."""
    comando = " ".join(shlex.quote(a) for a in argv)
    with open(destino, "w", encoding="utf-8", newline="\n") as f:
        f.write("#!/bin/sh\n")
        f.write("# Lino: lanzador propio generado desde %s (%s).\n" % (fn, perfil))
        if perfil == "directo":
            f.write("# No usa la lógica del .sh original; ejecuta directamente la app.\n")
        else:
            f.write("# Perfil de compatibilidad: script original (lanzador complejo).\n")
        f.write("cd %s || exit 1\n" % shlex.quote(cwd))
        f.write("exec %s\n" % comando)
    try:
        os.chmod(destino, 0o755)
    except OSError:
        pass


def escanear():
    os.makedirs(CACHE, exist_ok=True)
    filas = []
    nombres_usados = set()
    generico = None
    try:
        archivos = sorted(f for f in os.listdir(DOCS) if f.endswith(".sh"))
    except OSError:
        archivos = []
    for fn in archivos:
        if fn == "Lino.sh":
            continue  # nuestro propio lanzador: no debe aparecer dentro de Lino
        if os.path.realpath(os.path.join(DOCS, fn)) == os.path.realpath(os.path.join(DOCS, "Lino.sh")):
            continue
        datos = _leer(os.path.join(DOCS, fn))
        nombre = NOMBRE_RE.search(datos)
        if not nombre or not DONT_RE.search(datos):
            continue  # no es un lanzador de app de Kindle (p. ej. toggle-ads.sh)
        try:
            titulo = nombre.group(1).decode("utf-8", "replace").strip()
        except Exception:
            titulo = fn[:-3]
        if not titulo:
            titulo = fn[:-3]
        n = len(filas)
        archivo_icono = "icono_%02d.a8" % n
        icono = None
        m = ICONO_RE.search(datos)
        if m:
            try:
                icono = _miniatura(base64.b64decode(m.group(2)))
            except Exception:
                icono = None
        if icono is None:
            if generico is None:
                generico = _generico()
            icono = generico
        with open(os.path.join(CACHE, archivo_icono), "wb") as f:
            f.write(icono)
        nombres_usados.add(archivo_icono)
        argv, cwd, perfil = _extraer_orden(datos, fn)
        archivo_lanzar = "lanzar_%02d.sh" % n
        ruta_lanzar = os.path.join(CACHE, archivo_lanzar)
        _escribir_lanzador(ruta_lanzar, fn, argv, cwd, perfil)
        nombres_usados.add(archivo_lanzar)
        ruta_origen = os.path.abspath(os.path.join(DOCS, fn))
        # Las 5 primeras columnas son las que lee lino_lanzadores.c; las
        # siguientes sirven para diagnóstico y para saber de dónde se extrajo.
        filas.append((ruta_lanzar, titulo, archivo_icono, ANCHO, ALTO,
                      ruta_origen, perfil, " ".join(argv)))

    # limpiar miniaturas antiguas que ya no correspondan
    try:
        for f in os.listdir(CACHE):
            if ((f.endswith(".a8") or (f.startswith("lanzar_") and f.endswith(".sh")))
                    and f not in nombres_usados):
                try:
                    os.remove(os.path.join(CACHE, f))
                except OSError:
                    pass
    except OSError:
        pass

    manifiesto = os.path.join(CACHE, "manifest.tsv")
    tmp = manifiesto + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Lino lanzadores - generado por lino_lanzadores.py\n")
        f.write("# lanzador_lino\tnombre\ticono\tAncho\tAlto\torigen_sh\tperfil\tcomando\n")
        for r in filas:
            f.write("\t".join(str(x) for x in r) + "\n")
    os.replace(tmp, manifiesto)
    print("lanzadores: %d apps -> %s" % (len(filas), manifiesto))
    for r in filas:
        print("  %s | %s | %s" % (r[1], os.path.basename(r[5]), r[6]))


if __name__ == "__main__":
    try:
        escanear()
    except Exception as e:
        print("error escaneando lanzadores: %s" % e, file=sys.stderr)
        sys.exit(1)
