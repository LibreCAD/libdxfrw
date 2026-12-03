from pathlib import Path
import hashlib
if not __debug__: raise SystemExit('Run without Python optimization')
root=Path('/private/tmp/libdxfrw-text-color-implementation').resolve();manifest=Path('/private/tmp/text-color-270-manifest.txt');raw=manifest.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='f99239a433de89d5d5304d1b1c5d0fc5cf0c013417ee35175feacaacd3e965e4'
rows=raw.decode().splitlines();assert len(rows)==270
seen=set()
for row in rows:
 name,digest=row.rsplit(' ',1);file=(root/name).resolve();assert file.is_relative_to(root) and name not in seen and file.is_file();seen.add(name)
 assert hashlib.sha256(file.read_bytes()).hexdigest()==digest,name
print('PASS 270 exact candidate build inputs, all unique')
