from pathlib import Path
import hashlib,sys
root=Path(sys.argv[1])
lines=[]
for path in sorted(root.rglob('*')):
    if path.is_file() and path.name!='SHA256SUMS':
        lines.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+str(path.relative_to(root)))
(root/'SHA256SUMS').write_text('\n'.join(lines)+'\n')
