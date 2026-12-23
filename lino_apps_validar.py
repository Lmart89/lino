#!/usr/bin/env python3
"""Contrato de paquetes de add-ons de Lino (api = 1).

Lo usan el escáner de dispositivos (lino_apps.py) y el SDK (sdk/validar_paquete.py).
No instala nada: valida manifiesto, ejecutable e icono y devuelve diagnóstico.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import stat
import sys
from pathlib import Path, PurePosixPath

API_SOPORTADA = 1
MANIFIESTO = "lino-app.tsv"
CAMPOS_OBLIGATORIOS = ("id", "name", "version", "api", "exec", "icon")
CAMPOS_CONOCIDOS = set(CAMPOS_OBLIGATORIOS) | {"summary", "actions", "widget"}

RE_ID = re.compile(r"^[a-z][a-z0-9-]{1,31}$")
RE_VERSION = re.compile(
    r"^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z][0-9A-Za-z.-]*)?$"
)
RE_CLAVE = re.compile(r"^[a-z][a-z0-9_-]*$")
RE_ACCION_CLAVE = re.compile(r"^[a-z][a-z0-9-]{0,23}$")
RE_WIDGET = re.compile(r"^[a-z][a-z0-9-]{0,23}$")


def _texto_visible(valor: str) -> bool:
    return all(c.isprintable() for c in valor)


def acciones_declaradas(valor: str) -> list[tuple[str, str]]:
    """Devuelve [(etiqueta, clave)] de un campo `actions` ya validado."""
    res: list[tuple[str, str]] = []
    if not valor:
        return res
    for trozo in valor.split(";"):
        trozo = trozo.strip()
        if not trozo or "|" not in trozo:
            continue
        etiqueta, clave = (x.strip() for x in trozo.split("|", 1))
        res.append((etiqueta, clave))
    return res


def _ruta_relativa(valor: str, etiqueta: str, carpeta: Path, errores: list[str]):
    """Resuelve una ruta POSIX relativa dentro del paquete y la comprueba."""
    if not valor:
        errores.append(f"{etiqueta}: ruta vacía")
        return None
    if "\\" in valor or "\x00" in valor or valor.startswith("/") or re.match(r"^[A-Za-z]:", valor):
        errores.append(f"{etiqueta}: debe ser una ruta relativa POSIX dentro del paquete")
        return None
    rel = PurePosixPath(valor)
    if not rel.parts or any(p in ("..", "") for p in rel.parts):
        errores.append(f"{etiqueta}: la ruta no puede salir de la carpeta del paquete")
        return None

    raiz = os.path.realpath(str(carpeta))
    ruta = os.path.realpath(os.path.join(raiz, *rel.parts))
    try:
        dentro = os.path.commonpath([raiz, ruta]) == raiz
    except ValueError:
        dentro = False
    if not dentro:
        errores.append(f"{etiqueta}: la ruta resuelta sale de la carpeta del paquete")
        return None
    if not os.path.isfile(ruta):
        errores.append(f"{etiqueta}: no existe el archivo {valor}")
        return None
    return ruta


def leer_manifiesto(ruta: Path, errores: list[str], avisos: list[str]) -> dict[str, str]:
    datos: dict[str, str] = {}
    try:
        texto = ruta.read_text(encoding="utf-8")
    except FileNotFoundError:
        errores.append(f"no existe {MANIFIESTO}")
        return datos
    except (OSError, UnicodeDecodeError) as e:
        errores.append(f"no se puede leer {MANIFIESTO}: {e}")
        return datos

    for num, linea in enumerate(texto.splitlines(), 1):
        s = linea.strip()
        if not s or s.startswith("#"):
            continue
        partes = s.split(None, 1)
        if len(partes) != 2:
            errores.append(f"{MANIFIESTO}:{num}: falta la clave o el valor")
            continue
        clave, valor = partes[0], partes[1].strip()
        if not RE_CLAVE.fullmatch(clave):
            errores.append(f"{MANIFIESTO}:{num}: clave no válida «{clave}»")
            continue
        if clave in datos:
            errores.append(f"{MANIFIESTO}:{num}: clave repetida «{clave}»")
            continue
        if clave not in CAMPOS_CONOCIDOS:
            avisos.append(f"{MANIFIESTO}:{num}: campo desconocido «{clave}» (se ignora en api 1)")
        datos[clave] = valor
    return datos


def validar_paquete(carpeta: str | os.PathLike[str]) -> dict:
    """Devuelve {ok, errores, avisos, datos, carpeta} sin lanzar excepciones."""
    raiz = Path(carpeta)
    errores: list[str] = []
    avisos: list[str] = []
    datos: dict[str, str] = {}

    if not raiz.is_dir():
        errores.append(f"la carpeta del paquete no existe: {raiz}")
        return {"ok": False, "errores": errores, "avisos": avisos, "datos": datos, "carpeta": str(raiz)}

    datos = leer_manifiesto(raiz / MANIFIESTO, errores, avisos)

    for c in CAMPOS_OBLIGATORIOS:
        if c not in datos or not datos.get(c, "").strip():
            errores.append(f"falta el campo obligatorio «{c}»")

    idv = datos.get("id", "")
    if idv and not RE_ID.fullmatch(idv):
        errores.append(f"id no válido «{idv}»: usa minúsculas, cifras y guion, 2–32 caracteres")

    name = datos.get("name", "")
    if name:
        if len(name) > 60 or not _texto_visible(name):
            errores.append("name debe tener 1–60 caracteres imprimibles")
    summary = datos.get("summary", "")
    if "summary" in datos:
        if not summary or len(summary) > 140 or not _texto_visible(summary):
            errores.append("summary debe tener 1–140 caracteres imprimibles")

    if "actions" in datos:
        valor = datos["actions"]
        if not valor or not _texto_visible(valor):
            errores.append("actions: debe ser texto imprimible no vacío")
        else:
            trozos = valor.split(";")
            if len(trozos) > 4:
                errores.append("actions: máximo 4 acciones rápidas")
            claves: set[str] = set()
            for i, trozo in enumerate(trozos, 1):
                trozo = trozo.strip()
                if trozo.count("|") != 1:
                    errores.append(f"actions:{i}: usa «Etiqueta|clave»")
                    continue
                etiqueta, clave = (x.strip() for x in trozo.split("|", 1))
                if not etiqueta or len(etiqueta) > 32 or not _texto_visible(etiqueta):
                    errores.append(f"actions:{i}: etiqueta vacía o de más de 32 caracteres")
                if not RE_ACCION_CLAVE.fullmatch(clave):
                    errores.append(f"actions:{i}: clave no válida «{clave}»")
                elif clave in claves:
                    errores.append(f"actions:{i}: clave repetida «{clave}»")
                else:
                    claves.add(clave)

    if "widget" in datos:
        valor = datos["widget"]
        if not valor or not _texto_visible(valor) or not RE_WIDGET.fullmatch(valor):
            errores.append("widget: usa un tipo corto en minúsculas, p. ej. notas")

    version = datos.get("version", "")
    if version and not RE_VERSION.fullmatch(version):
        errores.append(f"version no válida «{version}» (formato MAJOR.MINOR.PATCH)")

    api = datos.get("api", "")
    if api:
        try:
            api_n = int(api)
        except ValueError:
            errores.append(f"api no es un entero: «{api}»")
        else:
            if api_n != API_SOPORTADA:
                errores.append(f"api {api_n} no soportada por el validador v{API_SOPORTADA}")

    exec_path = None
    if datos.get("exec"):
        exec_path = _ruta_relativa(datos["exec"], "exec", raiz, errores)
        if exec_path and os.name == "posix":
            # En el montaje /mnt/us del Kindle os.access(X_OK) devuelve False
            # incluso para archivos 0777; los bits del modo sí son fiables.
            modo = os.stat(exec_path).st_mode
            if not (modo & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)):
                errores.append(f"exec: el archivo {datos['exec']} no tiene permiso de ejecución")

    icon_path = None
    if datos.get("icon"):
        icon_path = _ruta_relativa(datos["icon"], "icon", raiz, errores)
        if icon_path:
            try:
                from PIL import Image
            except ImportError:
                errores.append("icon: se necesita Pillow para validar el PNG")
            else:
                try:
                    with Image.open(icon_path) as im:
                        if im.format != "PNG":
                            errores.append(f"icon: {datos['icon']} no es un PNG")
                        ancho, alto = im.size
                        if ancho != alto:
                            errores.append(f"icon: debe ser cuadrado; mide {ancho}×{alto}")
                        if not (256 <= ancho <= 2048):
                            errores.append(f"icon: cada lado debe medir 256–2048 px; mide {ancho}")
                        im.verify()
                except Exception as e:
                    errores.append(f"icon: no se puede leer el PNG: {e}")

    return {
        "ok": not errores,
        "errores": errores,
        "avisos": avisos,
        "datos": datos,
        "carpeta": str(raiz),
    }


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description="Valida un paquete de add-on de Lino (api 1).")
    p.add_argument("--json", action="store_true", help="imprime el resultado como JSON")
    p.add_argument("carpeta", help="carpeta que contiene lino-app.tsv, exec e icon.png")
    a = p.parse_args(argv)
    res = validar_paquete(a.carpeta)
    if a.json:
        print(json.dumps(res, ensure_ascii=False, indent=2))
    else:
        for aviso in res["avisos"]:
            print("AVISO:", aviso)
        if res["ok"]:
            d = res["datos"]
            print(f"OK: {d.get('id')} — {d.get('name')} {d.get('version')}")
        else:
            for error in res["errores"]:
                print("ERROR:", error)
    return 0 if res["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
