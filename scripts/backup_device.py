#!/usr/bin/env python3
"""Back up the complete 4 MB flash, retrying bounded USB reads."""
import hashlib
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
folder = root / 'backups'
folder.mkdir(exist_ok=True, mode=0o700)
os.umask(0o077)
output = folder / 'deskbuddy-original-2026-10-11.bin'
if output.exists():
    raise SystemExit('Original backup already exists; refusing to overwrite it')
tool = Path.home() / 'Library/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool'
size = 0x40000
parts = []
for address in range(0, 0x400000, size):
    part = folder / f'part-{address:06x}.bin'
    parts.append(part)
    if part.exists() and part.stat().st_size == size:
        continue
    for attempt in range(3):
        baud = '115200' if attempt < 2 else '57600'
        cmd = [str(tool), '--chip', 'esp32', '--port', '/dev/cu.usbserial-2140', '--baud', baud,
               'read-flash', hex(address), hex(size), str(part)]
        with (folder / 'backup-log.txt').open('ab') as log:
            result = subprocess.run(cmd, stdout=log, stderr=log)
        if result.returncode == 0 and part.stat().st_size == size:
            print(f'Backup {(address + size) * 100 // 0x400000}%', flush=True)
            break
        print(f'Retrying block {address:#x}, attempt {attempt+1}', flush=True)
    else:
        raise SystemExit(f'Backup failed at {address:#x}; do not flash')
with output.open('wb') as f:
    for part in parts:
        f.write(part.read_bytes())
assert output.stat().st_size == 0x400000
sha = hashlib.sha256(output.read_bytes()).hexdigest()
(folder / 'deskbuddy-original-2026-10-11.sha256').write_text(f'{sha}  {output.name}\n')
print(f'Full backup OK: {output.name} SHA256 {sha}', flush=True)
