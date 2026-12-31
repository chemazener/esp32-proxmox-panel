#!/usr/bin/env python3
"""Captura de la pantalla de estadísticas del panel: ./captura.py IP salida.png [ampliación]"""
import re, sys, urllib.request
from pathlib import Path
from PIL import Image
tok = re.search(r'API_TOKEN\s+"([^"]+)"', open(Path(__file__).parent.parent / "include/secrets.h").read()).group(1)
r = urllib.request.urlopen(urllib.request.Request(f"http://{sys.argv[1]}/captura", headers={"X-API-Key": tok}), timeout=20)
b = r.read()
print("bytes", len(b), "memoria libre/mayor bloque", r.headers["X-Memoria"], "encendido s", r.headers["X-Activo"])
im = Image.new("RGB", (320, 480)); px = im.load()
for i in range(0, len(b) - 1, 2):
    v = b[i] << 8 | b[i + 1]; n = i // 2
    px[n % 320, n // 320] = ((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31)
z = int(sys.argv[3]) if len(sys.argv) > 3 else 2
im.resize((320 * z, 480 * z), Image.NEAREST).save(sys.argv[2])
