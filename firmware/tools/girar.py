#!/usr/bin/env python3
"""Gira la imagen del panel 180° (queda guardado): ./girar.py IP abajo|arriba   (dónde queda el USB)"""
import re, sys, urllib.request
from pathlib import Path
tok = re.search(r'API_TOKEN\s+"([^"]+)"', open(Path(__file__).parent.parent / "include/secrets.h").read()).group(1)
q = f"?usb={sys.argv[2]}" if len(sys.argv) > 2 else ""
print(urllib.request.urlopen(urllib.request.Request(f"http://{sys.argv[1]}/girar{q}", headers={"X-API-Key": tok}), timeout=10).read().decode().strip())
