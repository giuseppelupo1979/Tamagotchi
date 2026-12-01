#!/usr/bin/env python3
"""Encode a 240x320 PNG as flash-resident RGB565; requires Pillow.

Default: the generic assets/splash/splash-240x320.png. Pass another PNG to
build a personal firmware locally (e.g. from assets/splash-privato/).
"""
import sys
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
source=Path(sys.argv[1]) if len(sys.argv)>1 else root/'assets/splash/splash-240x320.png'
image=Image.open(source).convert('RGB')
assert image.size==(240,320)
values=[((r>>3)<<11)|((g>>2)<<5)|(b>>3) for r,g,b in image.getdata()]
header='#pragma once\n#include <Arduino.h>\nnamespace splash {\nconstexpr uint32_t durationMs=5000;\nconst uint16_t pixels[240*320] PROGMEM = {\n'
header+='\n'.join(','.join(f'0x{v:04x}' for v in values[i:i+16])+',' for i in range(0,len(values),16))
header+='\n};\n}\n'
(root/'src/Splash.h').write_text(header)
print('Encoded 76800 RGB565 pixels: 153600 bytes in flash, no full-screen RAM allocation')
