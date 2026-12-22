#!/usr/bin/env python3
"""Compila un add-on de Lino (ARMv7 estático) y prepara su paquete instalable.

Uso:
  python sdk/construir_addon.py --app <carpeta_app> --salida <carpeta_paquete>

La app debe tener lino-app.tsv, icon.png y fuentes C en src/*.c. Usa el LVGL ya
compilado de Lino (obj/liblvgl.a) y su lv_conf.h; por eso hay que ejecutar antes
`python armar.py` en el checkout de Lino. Variables:
  ZIG       compilador (o en PATH)
  LVGL      raíz del código de LVGL 9.6.0
  LINO_CORE checkout de Lino (por defecto, el padre de sdk/)
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

SDK = Path(__file__).resolve().parent
sys.path.insert(0, str(SDK.parent))
import lino_apps_validar as val  # noqa: E402


def main() -> int:
    p = argparse.ArgumentParser(description="Compila y empaqueta un add-on de Lino.")
    p.add_argument("--app", required=True, help="carpeta fuente con lino-app.tsv, icon.png y src/")
    p.add_argument("--salida", default=None, help="carpeta del paquete resultante (por defecto app/build/paquete)")
    p.add_argument("--lino", default=os.environ.get("LINO_CORE", str(SDK.parent)))
    p.add_argument("--lvgl", default=os.environ.get("LVGL", str(SDK.parent / "terceros" / "lvgl-9.6.0")))
    a = p.parse_args()

    app = Path(a.app).resolve()
    salida = Path(a.salida).resolve() if a.salida else app / "build" / "paquete"
    lino = Path(a.lino).resolve()
    lvgl = Path(a.lvgl).resolve()
    zig = os.environ.get("ZIG") or shutil.which("zig")
    if not zig:
        print("Falta Zig: define ZIG o añádelo al PATH", file=sys.stderr)
        return 1

    manifiesto = app / "lino-app.tsv"
    if not manifiesto.is_file():
        print("No existe", manifiesto, file=sys.stderr)
        return 1
    errores: list[str] = []
    avisos: list[str] = []
    datos = val.leer_manifiesto(manifiesto, errores, avisos)
    for w in avisos:
        print("AVISO:", w)
    if errores or not all(datos.get(k) for k in val.CAMPOS_OBLIGATORIOS):
        for e in errores:
            print("ERROR:", e, file=sys.stderr)
        if not errores:
            print("ERROR: faltan campos obligatorios en", manifiesto, file=sys.stderr)
        return 1
    if not val.RE_ID.fullmatch(datos["id"]):
        print("ERROR: id no válido", file=sys.stderr)
        return 1
    lvgl_lib = lino / "obj" / "liblvgl.a"
    if not lvgl_lib.is_file() or not (lino / "lv_conf.h").is_file():
        print("Falta la compilación de Lino:", lvgl_lib, "o su lv_conf.h. Ejecuta armar.py antes.", file=sys.stderr)
        return 1

    fuentes = sorted((app / "src").glob("*.c"))
    if not fuentes:
        print("No hay fuentes .c en", app / "src", file=sys.stderr)
        return 1
    runtime = [SDK / "runtime" / n for n in ("lino_app.c", "lino_ui.c", "kindle_pantalla.c", "lino_teclado.c")]
    faltan = [str(f) for f in runtime if not f.is_file()]
    if faltan:
        print("Faltan fuentes del SDK:", ", ".join(faltan), file=sys.stderr)
        return 1

    salida.mkdir(parents=True, exist_ok=True)
    exe = salida / datos["exec"]
    exe.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        zig, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a9", "-O2",
        "-DLV_CONF_INCLUDE_SIMPLE", "-I", str(lino), "-I", str(lvgl),
        "-I", str(lino / "obj"), "-I", str(SDK / "include"), "-I", str(SDK / "runtime"),
        "-I", str(app / "src"), "-Wno-everything", "-static", "-s", "-o", str(exe),
        *[str(f) for f in fuentes], *[str(f) for f in runtime], str(lvgl_lib), "-lm",
    ]
    print("compilando", datos["id"], "…")
    r = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        sys.stderr.write(r.stderr[-12000:])
        print("falló la compilación de", datos["id"], file=sys.stderr)
        return r.returncode
    shutil.copyfile(manifiesto, salida / "lino-app.tsv")
    shutil.copyfile(app / datos["icon"], salida / datos["icon"])
    res = val.validar_paquete(salida)
    if not res["ok"]:
        for e in res["errores"]:
            print("ERROR paquete:", e, file=sys.stderr)
        return 1
    print("paquete listo:", salida)
    print("  %s %s — ejecutable %d bytes" % (datos["name"], datos["version"], exe.stat().st_size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
