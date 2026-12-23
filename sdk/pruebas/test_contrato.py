#!/usr/bin/env python3
"""Pruebas del contrato de paquetes de add-ons (Fase 0)."""
from __future__ import annotations

import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

AQUI = Path(__file__).resolve().parent
SDK = AQUI.parent
sys.path.insert(0, str(SDK))

from validar_paquete import validar_paquete  # noqa: E402

PLANTILLA = SDK / "plantilla"


class ContratoTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.pkg = Path(self.tmp.name) / "hola"
        shutil.copytree(PLANTILLA, self.pkg, ignore=shutil.ignore_patterns("bin"))
        self.dummy_exec()

    def tearDown(self):
        self.tmp.cleanup()

    def dummy_exec(self):
        b = self.pkg / "bin"
        b.mkdir(exist_ok=True)
        exe = b / "hola"
        exe.write_bytes(b"#!/bin/sh\nexit 0\n")
        try:
            os.chmod(exe, 0o755)
        except OSError:
            pass

    def manifiesto(self) -> Path:
        return self.pkg / "lino-app.tsv"

    def cambiar(self, de: str, a: str):
        t = self.manifiesto().read_text(encoding="utf-8")
        self.assertIn(de, t)
        self.manifiesto().write_text(t.replace(de, a, 1), encoding="utf-8")

    def test_plantilla_valida(self):
        r = validar_paquete(self.pkg)
        self.assertTrue(r["ok"], r["errores"])
        self.assertEqual(r["datos"]["id"], "hola")
        self.assertEqual(r["avisos"], [])

    def test_campo_futuro_avisa(self):
        with self.manifiesto().open("a", encoding="utf-8") as f:
            f.write("\ncapabilities extra\n")
        r = validar_paquete(self.pkg)
        self.assertTrue(r["ok"])
        self.assertTrue(any("capabilities" in a for a in r["avisos"]))

    def test_acciones_y_widget_validos(self):
        with self.manifiesto().open("a", encoding="utf-8") as f:
            f.write("\nactions     Nueva nota|nueva; Abrir archivo|abrir\nwidget      notas\n")
        r = validar_paquete(self.pkg)
        self.assertTrue(r["ok"], r["errores"])
        self.assertEqual(r["datos"]["widget"], "notas")
        self.assertIn("Nueva nota|nueva", r["datos"]["actions"])

    def test_accion_invalida(self):
        with self.manifiesto().open("a", encoding="utf-8") as f:
            f.write("\nactions     Nueva nota|Nueva Nota\n")
        r = validar_paquete(self.pkg)
        self.assertFalse(r["ok"])

    def test_widget_invalido(self):
        with self.manifiesto().open("a", encoding="utf-8") as f:
            f.write("\nwidget      Widget con espacios\n")
        r = validar_paquete(self.pkg)
        self.assertFalse(r["ok"])

    def test_falta_exec(self):
        self.manifiesto().write_text(
            "\n".join(l for l in self.manifiesto().read_text(encoding="utf-8").splitlines()
                      if not l.startswith("exec ")) + "\n",
            encoding="utf-8",
        )
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_api_no_soportada(self):
        self.cambiar("api         1", "api         2")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_exec_no_puede_salir(self):
        self.cambiar("exec        bin/hola", "exec        ../bin/hola")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_exec_no_absoluto(self):
        self.cambiar("exec        bin/hola", "exec        /bin/sh")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_exec_inexistente(self):
        (self.pkg / "bin" / "hola").unlink()
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_icono_no_cuadrado(self):
        Image.new("L", (256, 300), 0).save(self.pkg / "icon.png")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_icono_pequeno(self):
        Image.new("L", (128, 128), 0).save(self.pkg / "icon.png")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_icono_no_png(self):
        Image.new("RGB", (256, 256), "white").save(self.pkg / "icon.png", format="JPEG")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_id_invalido(self):
        self.cambiar("id          hola", "id          Hola App")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_version_invalida(self):
        self.cambiar("version     0.1.0", "version     1.0")
        self.assertFalse(validar_paquete(self.pkg)["ok"])

    def test_clave_repetida(self):
        with self.manifiesto().open("a", encoding="utf-8") as f:
            f.write("\nname        Otro nombre\n")
        self.assertFalse(validar_paquete(self.pkg)["ok"])


if __name__ == "__main__":
    unittest.main()
