#!/usr/bin/env python3
"""Compila la plantilla Fase 0 para probar el contrato de empaquetado.

Uso: python sdk/plantilla/construir.py
Requiere Zig (variable ZIG o en el PATH). Genera bin/hola (no versionado).
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parent
SDK = AQUI.parent


def main() -> int:
    zig = os.environ.get("ZIG") or shutil.which("zig")
    if not zig:
        print("Falta Zig: define ZIG o añádelo al PATH", file=sys.stderr)
        return 1
    bin_dir = AQUI / "bin"
    bin_dir.mkdir(exist_ok=True)
    exe = bin_dir / "hola"
    cmd = [
        zig, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a9",
        "-O2", "-static", "-s", "-I", str(SDK / "include"),
        "-o", str(exe), str(AQUI / "src" / "main.c"),
    ]
    r = subprocess.run(cmd)
    if r.returncode != 0:
        return r.returncode
    print("Plantilla compilada:", exe)
    return 0


if __name__ == "__main__":
    sys.exit(main())
