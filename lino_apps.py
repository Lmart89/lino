#!/usr/bin/env python3
"""Descubre add-ons de Lino en /mnt/us/lino/apps y prepara su caché.

Para cada carpeta hija válida (lino-app.tsv + exec + icon.png) deja:
  - icono_<id>.a8       160×240 para el cajón de aplicaciones
  - icono_<id>_mini.a8   56×56 para listas y futura integración en el dock
  - lanzar_<id>.sh       lanzador generado con el entorno LINO_APP_*
y escribe de forma atómica manifest.tsv. Lino solo lee la caché resultante.

Variables para pruebas de escritorio:
  LINO_APPS_DIR, LINO_APPS_CACHE, LINO_APPS_DATA, LINO_APPS_CONFIG.
"""
from __future__ import annotations

import os
import shlex
import sys

from PIL import Image, ImageOps

import lino_apps_validar as val

APPS = os.environ.get("LINO_APPS_DIR", "/mnt/us/lino/apps")
CACHE = os.environ.get("LINO_APPS_CACHE", "/mnt/us/lino/cache/apps")
DATA_APPS = os.environ.get("LINO_APPS_DATA", "/mnt/us/lino/data/apps")
CONFIG_APPS = os.environ.get("LINO_APPS_CONFIG", "/mnt/us/lino/config/apps")

ANCHO, ALTO = 160, 240
MINI_ANCHO, MINI_ALTO = 56, 56


def _bytes_alpha(imagen):
    """Luminancia -> máscara A8: tinta = alfa, blanco = transparente."""
    return bytes(255 - v for v in imagen.tobytes())


def _gris_sobre_blanco(ruta):
    with Image.open(ruta) as src:
        src.load()
        if src.mode in ("RGBA", "LA") or "transparency" in src.info:
            fondo = Image.new("RGBA", src.size, (255, 255, 255, 255))
            fondo.alpha_composite(src.convert("RGBA"))
            return fondo.convert("L")
        return src.convert("L")


def _icono_drawer(gris):
    res = getattr(Image, "Resampling", Image).LANCZOS
    t = gris.copy()
    t.thumbnail((ANCHO, ALTO), res)
    lienzo = Image.new("L", (ANCHO, ALTO), 255)
    lienzo.paste(t, ((ANCHO - t.width) // 2, (ALTO - t.height) // 2))
    return _bytes_alpha(ImageOps.autocontrast(lienzo))


def _icono_mini(gris):
    res = getattr(Image, "Resampling", Image).LANCZOS
    t = gris.resize((MINI_ANCHO, MINI_ALTO), res)
    return _bytes_alpha(ImageOps.autocontrast(t))


def _ruta_interna(raiz, relativa):
    return os.path.realpath(os.path.join(os.path.realpath(raiz), relativa.replace("/", os.sep)))


def _escribir_lanzador(destino, app, idv, ruta_paquete, ruta_exec):
    datos = os.path.abspath(os.path.join(DATA_APPS, idv))
    conf = os.path.abspath(os.path.join(CONFIG_APPS, idv))
    os.makedirs(datos, exist_ok=True)
    os.makedirs(conf, exist_ok=True)
    env = {
        "LINO_APP_ID": idv,
        "LINO_APP_API": str(val.API_SOPORTADA),
        "LINO_APP_VERSION": app["version"],
        "LINO_APP_DIR": ruta_paquete,
        "LINO_APP_DATA": datos,
        "LINO_APP_CONFIG": conf,
    }
    tmp = destino + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write("#!/bin/sh\n")
        f.write("# Lino: lanzador de add-on generado por lino_apps.py. No editar.\n")
        f.write("cd %s || exit 1\n" % shlex.quote(ruta_paquete))
        for k, v in env.items():
            f.write("export %s=%s\n" % (k, shlex.quote(v)))
        f.write("exec %s\n" % shlex.quote(ruta_exec))
    os.chmod(tmp, 0o755)
    os.replace(tmp, destino)


def escanear():
    os.makedirs(APPS, exist_ok=True)
    os.makedirs(CACHE, exist_ok=True)
    filas = []
    usados = set()
    ids = set()
    try:
        nombres = sorted(f for f in os.listdir(APPS) if not f.startswith("."))
    except OSError:
        nombres = []

    for nombre in nombres:
        raiz = os.path.join(APPS, nombre)
        if not os.path.isdir(raiz):
            continue
        if os.path.exists(os.path.join(raiz, ".disabled")):
            print("addon deshabilitado: %s" % nombre)
            continue
        r = val.validar_paquete(raiz)
        if not r["ok"]:
            print("addon no válido %s: %s" % (nombre, "; ".join(r["errores"])), file=sys.stderr)
            continue
        for aviso in r["avisos"]:
            print("addon %s: %s" % (nombre, aviso))
        app = r["datos"]
        idv = app["id"]
        if idv in ids:
            print("addon duplicado id=%s en %s; se ignora" % (idv, nombre), file=sys.stderr)
            continue
        icon_path = _ruta_interna(raiz, app["icon"])
        exec_path = _ruta_interna(raiz, app["exec"])
        raiz_real = os.path.realpath(raiz)
        try:
            gris = _gris_sobre_blanco(icon_path)
            drawer = _icono_drawer(gris)
            mini = _icono_mini(gris)
        except Exception as e:
            print("addon no válido %s: icono: %s" % (nombre, e), file=sys.stderr)
            continue
        icono = "icono_%s.a8" % idv
        mini_n = "icono_%s_mini.a8" % idv
        lanzar = "lanzar_%s.sh" % idv
        try:
            with open(os.path.join(CACHE, icono), "wb") as f:
                f.write(drawer)
            with open(os.path.join(CACHE, mini_n), "wb") as f:
                f.write(mini)
            _escribir_lanzador(os.path.join(CACHE, lanzar), app, idv, raiz_real, exec_path)
        except OSError as e:
            print("addon no válido %s: no se pudo escribir caché: %s" % (nombre, e), file=sys.stderr)
            continue
        usados.update((icono, mini_n, lanzar))
        ids.add(idv)
        filas.append((idv, app["name"], app["version"], str(val.API_SOPORTADA),
                      icono, ANCHO, ALTO, mini_n, MINI_ANCHO, MINI_ALTO,
                      app.get("summary", ""), app.get("actions", ""), app.get("widget", "")))

    # Limpiar caché antigua que ya no corresponde a ningún add-on.
    try:
        for f in os.listdir(CACHE):
            if ((f.endswith(".a8") or (f.startswith("lanzar_") and f.endswith(".sh")))
                    and f not in usados):
                try:
                    os.remove(os.path.join(CACHE, f))
                except OSError:
                    pass
    except OSError:
        pass

    manifiesto = os.path.join(CACHE, "manifest.tsv")
    tmp = manifiesto + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Lino addons - generado por lino_apps.py\n")
        f.write("# id\tnombre\tversion\tapi\ticono\tAncho\tAlto\ticono_mini\tMiniAncho\tMiniAlto\t"
                "resumen\tactions\twidget\n")
        for fila in filas:
            f.write("\t".join(str(x) for x in fila) + "\n")
    os.replace(tmp, manifiesto)
    print("addons: %d apps -> %s" % (len(filas), manifiesto))
    for fila in filas:
        print("  %s | %s | v%s" % (fila[1], fila[0], fila[2]))


if __name__ == "__main__":
    try:
        escanear()
    except Exception as e:
        print("error escaneando addons: %s" % e, file=sys.stderr)
        sys.exit(1)
