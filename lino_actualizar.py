#!/usr/bin/env python3
"""Actualiza Lino desde las versiones publicadas en GitHub.

Uso:
  python3 lino_actualizar.py buscar <version_actual>
  python3 lino_actualizar.py instalar <version_actual>

El resultado se escribe en /mnt/us/lino/data/actualizar/estado.tsv (clave<TAB>valor)
para que la interfaz de Lino muestre el estado. Para pruebas se pueden cambiar:
  LINO_ACTUALIZAR_API     URL de la API (por defecto releases/latest del repositorio)
  LINO_ACTUALIZAR_DIR     carpeta de instalación (por defecto /mnt/us/lino)
  LINO_ACTUALIZAR_ESTADO  archivo de estado (por defecto <DIR>/data/actualizar/estado.tsv)
"""
import json
import os
import re
import shutil
import ssl
import sys
import tarfile
import traceback
import urllib.error
import urllib.request

REPO = "Lmart89/lino"
API = os.environ.get("LINO_ACTUALIZAR_API",
                     "https://api.github.com/repos/%s/releases/latest" % REPO)
DIR = os.environ.get("LINO_ACTUALIZAR_DIR", "/mnt/us/lino")
DATOS = os.path.join(DIR, "data", "actualizar")
ESTADO = os.environ.get("LINO_ACTUALIZAR_ESTADO", os.path.join(DATOS, "estado.tsv"))
LOG = os.path.join(DATOS, "actualizar.log")
ASSET = "lino.tar.gz"
# Solo se instalan archivos del runtime de Lino, en plano. Nada de rutas ni otros nombres.
PERMITIDOS = re.compile(r"^(lino|lino\.sh|lino_[a-z_]+\.py|Inter-[A-Za-z]+\.ttf|LICENSE-Inter\.txt)$")
EJECTUTABLES = ("lino", "lino.sh")


def log(texto):
    try:
        os.makedirs(DATOS, exist_ok=True)
        with open(LOG, "a", encoding="utf-8") as f:
            f.write(texto.rstrip() + "\n")
    except OSError:
        pass


def estado(clave, texto, version=""):
    """Escribe el estado de forma atómica para que Lino lo lea sin verlo a medias."""
    os.makedirs(os.path.dirname(ESTADO), exist_ok=True)
    tmp = ESTADO + ".tmp"
    limpio = texto.replace("\t", " ").replace("\n", " ")
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write("estado\t%s\nversion\t%s\ntexto\t%s\n" % (clave, version, limpio))
    os.replace(tmp, ESTADO)


def version_tupla(v):
    nums = re.findall(r"\d+", str(v).lstrip("vV"))
    return tuple(int(n) for n in nums) or (0,)


def _abrir(url, timeout=25):
    req = urllib.request.Request(url, headers={"User-Agent": "Lino",
                                               "Accept": "application/vnd.github+json"})
    try:
        return urllib.request.urlopen(req, timeout=timeout, context=ssl.create_default_context())
    except (urllib.error.URLError, ssl.SSLError) as e:
        # Algunos Kindle no traen certificados raíz: se reintenta sin verificarlos.
        if "CERTIFICATE" not in str(e).upper():
            raise
        return urllib.request.urlopen(req, timeout=timeout,
                                      context=ssl._create_unverified_context())


def ultima_version():
    """Devuelve (version, url_del_paquete) de la última versión publicada.
    Lanza urllib.error.HTTPError 404 si no hay ninguna."""
    with _abrir(API) as r:
        datos = json.load(r)
    remota = str(datos.get("tag_name") or datos.get("name") or "").strip().lstrip("vV")
    url = ""
    for a in datos.get("assets") or []:
        if a.get("name") == ASSET:
            url = a.get("browser_download_url") or ""
            break
    if not remota or not url:
        raise ValueError("La versión publicada no trae %s" % ASSET)
    return remota, url


def comparar(actual):
    """Busca la última versión y escribe el estado. Devuelve (remota, url) si hay una
    versión nueva, o None si ya está al día o hubo un error."""
    estado("buscando", "Buscando en GitHub…")
    try:
        remota, url = ultima_version()
    except urllib.error.HTTPError as e:
        if e.code == 404:
            estado("error", "Todavía no hay versiones publicadas en GitHub.")
        else:
            estado("error", "GitHub respondió con un error (%d)." % e.code)
        log("buscar: HTTP %d" % e.code)
        return None
    except ValueError as e:
        estado("error", "La última versión publicada no es válida.")
        log("buscar: %s" % e)
        return None
    except Exception as e:
        estado("error", "No se pudo conectar con GitHub. Revisa el Wi-Fi.")
        log("buscar: %s" % e)
        return None
    if version_tupla(remota) <= version_tupla(actual):
        estado("al_dia", "Ya tienes la última versión: Lino %s." % actual, actual)
        return None
    estado("disponible", "Hay una versión nueva: Lino %s." % remota, remota)
    return remota, url


def buscar(actual):
    comparar(actual)


def bajar(url, paquete, remota):
    estado("descargando", "Descargando Lino %s…" % remota, remota)
    with _abrir(url, timeout=60) as r, open(paquete, "wb") as f:
        try:
            total = int(r.headers.get("Content-Length") or 0)
        except (TypeError, ValueError):
            total = 0
        leido = 0
        ultimo_pct = -10
        while True:
            trozo = r.read(65536)
            if not trozo:
                break
            f.write(trozo)
            leido += len(trozo)
            if total:
                pct = leido * 100 // total
                if pct >= ultimo_pct + 10:
                    ultimo_pct = pct
                    estado("descargando", "Descargando Lino %s… %d %%" % (remota, pct), remota)
    return leido


def extraer(paquete, nuevo):
    shutil.rmtree(nuevo, ignore_errors=True)
    os.makedirs(nuevo)
    extraidos = []
    with tarfile.open(paquete, "r:gz") as t:
        for m in t.getmembers():
            partes = [p for p in m.name.split("/") if p not in ("", ".")]
            if len(partes) == 2 and partes[0] != "lino":
                continue
            if len(partes) not in (1, 2):
                continue
            nombre = partes[-1]
            if not m.isfile() or not PERMITIDOS.match(nombre):
                log("extraer: se ignora %s" % m.name)
                continue
            origen = t.extractfile(m)
            if origen is None:
                continue
            with origen, open(os.path.join(nuevo, nombre), "wb") as f:
                shutil.copyfileobj(origen, f)
            extraidos.append(nombre)
    if "lino" not in extraidos or "lino.sh" not in extraidos:
        raise ValueError("El paquete no trae lino y lino.sh")
    ruta_lino = os.path.join(nuevo, "lino")
    with open(ruta_lino, "rb") as f:
        cabecera = f.read(4)
    if cabecera != b"\x7fELF" or os.path.getsize(ruta_lino) < 100000:
        raise ValueError("El binario lino del paquete no es válido")
    return extraidos


def instalar(actual):
    nueva = comparar(actual)
    if not nueva:
        return
    remota, url = nueva
    paquete = os.path.join(DATOS, ASSET)
    nuevo = os.path.join(DATOS, "nuevo")
    copia = os.path.join(DATOS, "copia")
    reemplazados = []
    try:
        if bajar(url, paquete, remota) < 1000:
            raise ValueError("La descarga quedó vacía")
        extraidos = extraer(paquete, nuevo)
        estado("instalando", "Instalando Lino %s…" % remota, remota)
        # Copia de seguridad de lo que se va a reemplazar.
        shutil.rmtree(copia, ignore_errors=True)
        os.makedirs(copia)
        for nombre in extraidos:
            destino = os.path.join(DIR, nombre)
            if os.path.exists(destino):
                shutil.copy2(destino, os.path.join(copia, nombre))
        for nombre in extraidos:
            origen = os.path.join(nuevo, nombre)
            modo = 0o755 if (nombre in EJECTUTABLES or nombre.endswith(".py")) else 0o644
            os.chmod(origen, modo)
            os.replace(origen, os.path.join(DIR, nombre))
            reemplazados.append(nombre)
    except Exception as e:
        log("instalar: %s\n%s" % (e, traceback.format_exc()))
        for nombre in reemplazados:
            viejo = os.path.join(copia, nombre)
            if os.path.exists(viejo):
                try:
                    os.replace(viejo, os.path.join(DIR, nombre))
                except OSError:
                    pass
        estado("error", "No se pudo instalar: %s" % str(e)[:80], "")
        return
    finally:
        shutil.rmtree(nuevo, ignore_errors=True)
        try:
            os.remove(paquete)
        except OSError:
            pass
    log("instalado %s (%s)" % (remota, ", ".join(extraidos)))
    estado("instalado", "Lino %s instalado. Reinicia Lino para usarlo." % remota, remota)


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("buscar", "instalar"):
        print(__doc__)
        return 2
    try:
        if sys.argv[1] == "buscar":
            buscar(sys.argv[2])
        else:
            instalar(sys.argv[2])
    except Exception as e:
        log("error: %s\n%s" % (e, traceback.format_exc()))
        estado("error", "Ocurrió un error al actualizar.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
