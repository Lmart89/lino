#!/usr/bin/env python3
"""Prepara los fondos personalizados para Lino.

El usuario deja imágenes en /mnt/us/lino/fondos/ (fondo de las dos páginas de
Inicio) y en /mnt/us/lino/fondos/reposo/ (pantalla de suspensión). Este script
con Pillow las recorta a la pantalla, las pasa a L8 y deja miniaturas y un
manifiesto en /mnt/us/lino/cache/fondos/. Lino no decodifica PNG/JPG: solo lee
esos .l8.

Variables para pruebas: LINO_FONDOS_DIR y LINO_FONDOS_CACHE.
"""
import os
import sys

from PIL import Image, ImageOps

ANCHO, ALTO = 1072, 1448
MINI_ANCHO, MINI_ALTO = 240, 324
ACLARAR_INICIO = 0.62   # mezcla con blanco: deja ver la foto sin tapar el texto
FONDOS = os.environ.get("LINO_FONDOS_DIR", "/mnt/us/lino/fondos")
CACHE = os.environ.get("LINO_FONDOS_CACHE", "/mnt/us/lino/cache/fondos")
EXTS = (".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".tif", ".tiff")


def _abrir(ruta):
    try:
        im = Image.open(ruta)
        im.load()
    except Exception:
        return None
    if im.mode in ("RGBA", "LA") or "transparency" in im.info:
        fondo = Image.new("RGBA", im.size, (255, 255, 255, 255))
        try:
            fondo.alpha_composite(im.convert("RGBA"))
        except Exception:
            return None
        im = fondo.convert("L")
    else:
        im = im.convert("L")
    return im


def _preparar(im, w, h, aclarar):
    try:
        gris = ImageOps.fit(im, (w, h), getattr(Image, "Resampling", Image).LANCZOS,
                            centering=(0.5, 0.5))
        gris = ImageOps.autocontrast(gris)
        if aclarar:
            blanco = Image.new("L", gris.size, 255)
            gris = Image.blend(gris, blanco, ACLARAR_INICIO)
        return gris
    except Exception:
        return None


def _listar(directorio):
    try:
        nombres = sorted(os.listdir(directorio), key=lambda s: s.lower())
    except OSError:
        return []
    salida = []
    for fn in nombres:
        if fn.startswith(".") or not fn.lower().endswith(EXTS):
            continue
        ruta = os.path.join(directorio, fn)
        if os.path.isfile(ruta) and "\t" not in fn and "\n" not in fn and "\r" not in fn:
            salida.append((fn, ruta))
    return salida


def escanear():
    os.makedirs(os.path.join(FONDOS, "reposo"), exist_ok=True)
    os.makedirs(CACHE, exist_ok=True)
    filas = []
    usados = set()
    counts = {"inicio": 0, "reposo": 0}
    for tipo, directorio in (("inicio", FONDOS), ("reposo", os.path.join(FONDOS, "reposo"))):
        for fn, ruta in _listar(directorio):
            im = _abrir(ruta)
            if im is None:
                print("aviso: no se pudo leer %s" % ruta)
                continue
            aclarar = (tipo == "inicio")
            grande = _preparar(im, ANCHO, ALTO, aclarar)
            mini = _preparar(im, MINI_ANCHO, MINI_ALTO, aclarar)
            if grande is None or mini is None:
                print("aviso: no se pudo preparar %s" % ruta)
                continue
            n = len(filas)
            base = "%s_%02d" % (tipo, n)
            archivo = base + ".l8"
            archivo_mini = base + "_mini.l8"
            with open(os.path.join(CACHE, archivo), "wb") as f:
                f.write(grande.tobytes())
            with open(os.path.join(CACHE, archivo_mini), "wb") as f:
                f.write(mini.tobytes())
            usados.add(archivo)
            usados.add(archivo_mini)
            visible = os.path.splitext(fn)[0]
            filas.append((tipo, fn, visible, archivo, archivo_mini,
                          ANCHO, ALTO, MINI_ANCHO, MINI_ALTO))
            counts[tipo] += 1

    try:
        for f in os.listdir(CACHE):
            if f.endswith(".l8") and f not in usados:
                try:
                    os.remove(os.path.join(CACHE, f))
                except OSError:
                    pass
    except OSError:
        pass

    manifiesto = os.path.join(CACHE, "manifest.tsv")
    tmp = manifiesto + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Lino fondos - generado por lino_fondos.py\n")
        f.write("# tipo\tarchivo_original\tnombre\tl8\tmini_l8\tancho\talto\tmini_ancho\tmini_alto\n")
        for r in filas:
            f.write("\t".join(str(x) for x in r) + "\n")
    os.replace(tmp, manifiesto)
    print("fondos: %d inicio, %d reposo -> %s" % (counts["inicio"], counts["reposo"], manifiesto))


if __name__ == "__main__":
    try:
        escanear()
    except Exception as e:
        print("error escaneando fondos: %s" % e, file=sys.stderr)
        sys.exit(1)
