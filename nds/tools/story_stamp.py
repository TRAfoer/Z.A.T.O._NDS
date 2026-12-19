"""Emit a stable build identifier, outside the DLDI region modified by loaders."""
import hashlib
from pathlib import Path
import sys
out = Path(sys.argv[1])
h = hashlib.sha256(repr(sys.argv[2:]).encode())
for p in sorted([Path('Makefile'), *Path('source').glob('*.[ch]'), *Path('storyfs').rglob('*')]):
    if p.is_file():
        h.update(p.as_posix().encode() + b'\0')
        with p.open('rb') as f:
            h.update(hashlib.file_digest(f, 'sha256').digest())
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text('#define STORY_STAMP {' + ','.join(map(str, h.digest()[:16])) + '}\n',encoding='ascii')
