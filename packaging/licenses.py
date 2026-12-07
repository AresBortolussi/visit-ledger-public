"""Collect the licenses shipped with the frozen data adapter."""
from importlib import metadata
from pathlib import Path
import sys
import builtins
import PyInstaller

root = Path(sys.argv[1])
notices = root/'third-party'
notices.mkdir(exist_ok=True)
(notices/'YYJSON-LICENSE.txt').write_bytes((Path(__file__).resolve().parents[1]/'third_party/yyjson/LICENSE').read_bytes())
summary=['# Third-party components', '', 'The C engine remains separate from the bundled Python data adapter.', '', 'Native JSON parser: yyjson 0.13.0 (MIT), see YYJSON-LICENSE.txt.', '']
for name in ('openpyxl','xlrd','odfpy','PyYAML','defusedxml','et_xmlfile','pyinstaller'):
    package=metadata.distribution(name)
    summary.extend([f'## {name} {package.version}', package.metadata.get('License-Expression') or package.metadata.get('License') or 'See included package metadata and license files.', ''])
    target=notices/name
    target.mkdir(exist_ok=True)
    (target/'METADATA.txt').write_text(package.read_text('METADATA') or package.read_text('PKG-INFO') or f'{name} {package.version}',encoding='utf-8')
    for item in package.files or []:
        if any(part.lower().startswith(('license','licence','copying','copyright')) for part in item.parts):
            path=Path(package.locate_file(item))
            if path.is_file():
                dest=target/str(item).replace('/','_')
                dest.write_bytes(path.read_bytes())
for name in ('COPYING.txt','COPYING'):
    candidate=Path(PyInstaller.HOMEPATH)/name
    if candidate.is_file():
        (notices/'PYINSTALLER-COPYING.txt').write_bytes(candidate.read_bytes())
builtins.license._Printer__setup()
(notices/'PYTHON-LICENSE.txt').write_text('\n'.join(builtins.license._Printer__lines)+'\n',encoding='utf-8')
(root/'THIRD_PARTY_NOTICES.md').write_text('\n'.join(summary),encoding='utf-8')
