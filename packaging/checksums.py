from pathlib import Path
import hashlib,sys
root=Path(sys.argv[1])
lines=[]
for path in sorted(root.rglob('*')):
    if path.is_file() and path.name!='SHA256SUMS':
        lines.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+path.relative_to(root).as_posix())
(root/'SHA256SUMS').write_bytes(('\n'.join(lines)+'\n').encode())
