from pathlib import Path
import hashlib
if not __debug__: raise SystemExit('Run without Python optimization')
root=Path('/private/tmp/libdxfrw-text-appearance-implementation').resolve();manifest=Path('/private/tmp/text-appearance-identity-revalidation/270-manifest.txt');raw=manifest.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='8f3835718b60004000f72ca902f505866c8a29845ff28e7426b423a595cc1136'
rows=raw.decode().splitlines();assert len(rows)==270
seen=set()
for row in rows:
 name,digest=row.rsplit(' ',1);file=(root/name).resolve();assert file.is_relative_to(root) and name not in seen and file.is_file();seen.add(name)
 assert hashlib.sha256(file.read_bytes()).hexdigest()==digest,name
print('PASS 270 exact candidate build inputs, all unique')
