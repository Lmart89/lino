"""Publica una versión de Lino en GitHub para que la app pueda actualizarse.

Uso: python publicar.py [--sin-compilar]

1. Compila Lino con armar.py (salvo --sin-compilar).
2. Empaqueta el runtime de salida/lino en salida/lino.tar.gz (archivos planos).
3. Crea la versión v<LINO_VERSION> en GitHub con gh y sube el paquete. Si la
   versión ya existe, reemplaza el paquete (--clobber).
Requiere GitHub CLI (gh) con sesión iniciada (gh auth login).
"""
import os
import re
import subprocess
import sys
import tarfile

AQUI = os.path.dirname(os.path.abspath(__file__))
DEST = os.path.join(AQUI, "salida", "lino")
PAQUETE = os.path.join(AQUI, "salida", "lino.tar.gz")
REPO = "Lmart89/lino"
INCLUIR = ("lino", "lino.sh", "lino_actualizar.py", "lino_apps.py", "lino_apps_validar.py",
           "lino_fondos.py", "lino_lanzadores.py", "Inter-Regular.ttf", "Inter-SemiBold.ttf",
           "Inter-Bold.ttf", "LICENSE-Inter.txt")


def version():
    with open(os.path.join(AQUI, "lino.h"), encoding="utf-8") as f:
        m = re.search(r'#define\s+LINO_VERSION\s+"([^"]+)"', f.read())
    if not m:
        sys.exit("No encuentro LINO_VERSION en lino.h")
    return m.group(1)


def main():
    if "--sin-compilar" not in sys.argv:
        subprocess.run([sys.executable, os.path.join(AQUI, "armar.py")], check=True)
    ver = version()
    faltan = [n for n in INCLUIR if not os.path.exists(os.path.join(DEST, n))]
    if faltan:
        sys.exit("Faltan archivos en salida/lino: " + ", ".join(faltan))
    with tarfile.open(PAQUETE, "w:gz") as t:
        for n in INCLUIR:
            ruta = os.path.join(DEST, n)
            info = t.gettarinfo(ruta, arcname=n)
            info.uid = info.gid = 0
            info.uname = info.gname = ""
            with open(ruta, "rb") as f:
                t.addfile(info, f)
    print("paquete:", PAQUETE, os.path.getsize(PAQUETE), "bytes")
    etiqueta = "v" + ver
    r = subprocess.run(["gh", "release", "view", etiqueta, "--repo", REPO],
                       capture_output=True, text=True)
    if r.returncode == 0:
        subprocess.run(["gh", "release", "upload", etiqueta, PAQUETE, "--clobber",
                        "--repo", REPO], check=True)
    else:
        subprocess.run(["gh", "release", "create", etiqueta, PAQUETE, "--repo", REPO,
                        "--title", "Lino " + ver,
                        "--notes", "Lino %s para Kindle. Se instala desde Ajustes → "
                                   "Actualizar Lino." % ver], check=True)
    print("publicado: https://github.com/%s/releases/tag/%s" % (REPO, etiqueta))


if __name__ == "__main__":
    main()
