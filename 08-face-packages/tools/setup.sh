#!/bin/sh
# What tools/orbit.py needs for --ble (bleak) and for .png pictures (pillow), into tools/venv only
cd "$(dirname "$0")" && python3 -m venv venv && venv/bin/pip install -q "bleak>=1,<4" pillow && venv/bin/pip list 2>/dev/null | grep -iE "bleak|pillow|pyobjc"
