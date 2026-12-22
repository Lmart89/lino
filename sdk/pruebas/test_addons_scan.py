#!/usr/bin/env python3
"""Pruebas del escáner de add-ons (Fase 1/2): manifiesto, iconos, lanzadores."""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

AQUI = Path(__file__).resolve().parent
SDK = AQUI.parent
RAIZ = SDK.parent
ESCANER = RAIZ / "lino_apps.py"
PLANTILLA = SDK / "plantilla"


class EscanerTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name)
        self.apps = self.base / "apps"
        self.cache = self.base / "cache"
        self.data = self.base / "data"
        self.conf = self.base / "conf"
        self.apps.mkdir()
        self.pkg = self.apps / "hola"
        shutil.copytree(PLANTILLA, self.pkg, ignore=shutil.ignore_patterns("bin", ".gitignore"))
        b = self.pkg / "bin"
        b.mkdir()
        exe = b / "hola"
        exe.write_bytes(b"#!/bin/sh\nexit 0\n")
        try:
            os.chmod(exe, 0o755)
        except OSError:
            pass

    def tearDown(self):
        self.tmp.cleanup()

    def scan(self):
        env = os.environ.copy()
        env.update({
            "LINO_APPS_DIR": str(self.apps),
            "LINO_APPS_CACHE": str(self.cache),
            "LINO_APPS_DATA": str(self.data),
            "LINO_APPS_CONFIG": str(self.conf),
        })
        return subprocess.run([sys.executable, str(ESCANER)], env=env,
                              capture_output=True, text=True, encoding="utf-8", errors="replace")

    def filas(self):
        lineas = (self.cache / "manifest.tsv").read_text(encoding="utf-8").splitlines()
        return [l.split("\t") for l in lineas if l and not l.startswith("#")]

    def test_escanea_iconos_manifiesto_y_lanzador(self):
        r = self.scan()
        self.assertEqual(r.returncode, 0, r.stderr)
        filas = self.filas()
        self.assertEqual(len(filas), 1, r.stderr)
        fila = filas[0]
        self.assertEqual(fila[0], "hola")
        self.assertEqual(fila[3], "1")
        self.assertEqual(fila[5:7], ["160", "240"])
        self.assertEqual(fila[8:10], ["56", "56"])
        self.assertEqual((self.cache / fila[4]).stat().st_size, 160 * 240)
        self.assertEqual((self.cache / fila[7]).stat().st_size, 56 * 56)
        lanzar = self.cache / "lanzar_hola.sh"
        self.assertTrue(lanzar.exists())
        texto = lanzar.read_text(encoding="utf-8")
        self.assertIn("LINO_APP_ID=hola", texto)
        self.assertIn("LINO_APP_DATA=", texto)
        self.assertIn("exec ", texto)
        self.assertTrue((self.data / "hola").is_dir())
        self.assertTrue((self.conf / "hola").is_dir())

    def test_paquete_invalido_se_omite(self):
        malo = self.apps / "roto"
        shutil.copytree(self.pkg, malo)
        m = malo / "lino-app.tsv"
        m.write_text(m.read_text(encoding="utf-8").replace("api         1", "api         9"),
                     encoding="utf-8")
        r = self.scan()
        self.assertEqual(r.returncode, 0)
        self.assertEqual([f[0] for f in self.filas()], ["hola"])
        self.assertIn("no válido roto", r.stderr)

    def test_disabled_se_omite(self):
        (self.pkg / ".disabled").write_text("", encoding="utf-8")
        r = self.scan()
        self.assertEqual(r.returncode, 0)
        self.assertEqual(self.filas(), [])
        self.assertIn("deshabilitado", r.stdout)

    def test_id_duplicado_solo_uno(self):
        copia = self.apps / "hola-copia"
        shutil.copytree(self.pkg, copia)
        r = self.scan()
        self.assertEqual(r.returncode, 0)
        self.assertEqual(len(self.filas()), 1)
        self.assertIn("duplicado", r.stderr)

    def test_limpia_cache_obsoleta(self):
        self.assertEqual(self.scan().returncode, 0)
        viejo1 = self.cache / "icono_viejo.a8"
        viejo2 = self.cache / "lanzar_viejo.sh"
        viejo1.write_bytes(b"x")
        viejo2.write_text("x", encoding="utf-8")
        self.assertEqual(self.scan().returncode, 0)
        self.assertFalse(viejo1.exists())
        self.assertFalse(viejo2.exists())


if __name__ == "__main__":
    unittest.main()
