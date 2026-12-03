from pathlib import Path
import hashlib
if not __debug__: raise SystemExit('Run without Python optimization')
root=Path('/private/tmp/libdxfrw-text-shadow-implementation').resolve();manifest=Path('/private/tmp/text-shadow-identity-revalidation/270-manifest.txt');raw=manifest.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='83d4e0d6c44484826848c51da80e341221f14935a139bbdbbc116fddf9937bef'
rows=raw.decode().splitlines();assert len(rows)==270
seen=set()
for row in rows:
 name,digest=row.rsplit(' ',1);file=(root/name).resolve();assert file.is_relative_to(root) and name not in seen and file.is_file();seen.add(name)
 assert hashlib.sha256(file.read_bytes()).hexdigest()==digest,name
print('PASS 270 exact candidate build inputs, all unique')
