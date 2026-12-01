#!/usr/bin/env python3
"""Create a manifest for the just-built application binary; never publish a merged image."""
import hashlib,json,re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
f=root/'build/Tamagotchi.ino.bin';b=f.read_bytes()
assert b[0]==0xe9 and 100000<len(b)<=0x1e0000,'Not a valid-sized application image'
version=re.search(r'TAMA_VERSION "([^"]+)"',(root/'src/Version.h').read_text())[1]
manifest={'version':version,'size':len(b),'sha256':hashlib.sha256(b).hexdigest()}
(root/'build/firmware.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f'Manifest {version}: {len(b)} bytes, SHA-256 calculated')
