#!/usr/bin/env python3
"""Validador de paquetes de add-ons — fachada del contrato de Lino.

La implementación vive en lino_apps_validar.py para que el escáner del Kindle y
el SDK compartan exactamente las mismas reglas.
"""
from __future__ import annotations
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from lino_apps_validar import (  # noqa: E402,F401
    API_SOPORTADA, CAMPOS_CONOCIDOS, CAMPOS_OBLIGATORIOS, MANIFIESTO,
    leer_manifiesto, main, validar_paquete,
)

if __name__ == "__main__":
    sys.exit(main())
