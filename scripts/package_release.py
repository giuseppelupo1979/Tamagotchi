#!/usr/bin/env python3
"""Create a source download from a fixed allowlist, never from the workspace wholesale."""
from pathlib import Path
import zipfile
root=Path(__file__).resolve().parents[1]
out=root/'build'/'tamagotchi-source.zip'
files=[root/x for x in ['Tamagotchi.ino','README.md','COLLAUDO.md','.gitignore']]
for folder in ['src','tests','scripts','assets/splash']:
    files += [p for p in (root/folder).rglob('*') if p.is_file() and '__pycache__' not in p.parts]
files += [p for p in (root/'cloud').iterdir() if p.is_file() and p.suffix in ['.mjs','.json','.md','.yml']]
files += [root/'cloud'/'Dockerfile',root/'cloud'/'.dockerignore']
files += [p for p in (root/'cloud'/'public').rglob('*') if p.is_file()]
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for p in sorted(set(files)):
        if p.exists():z.write(p,Path('Tamagotchi')/p.relative_to(root))
print(f'Source archive: {len(set(files))} allowlisted files, {out.stat().st_size} bytes')
