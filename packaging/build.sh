#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"
python_bin="${APE_BUILD_PYTHON:-$project_dir/.venv/bin/python}"
if [[ ! -x "$python_bin" ]]; then
  printf '%s\n' 'Build environment missing. Create .venv and install requirements-build.txt.' >&2
  exit 2
fi
version="$(tr -d '\r\n' < VERSION)"
case "$(uname -s)" in Linux) platform=linux ;; Darwin) platform=macos ;; MINGW*|MSYS*) platform=windows ;; *) printf 'Native package supported on Linux, macOS and Windows.\n' >&2; exit 2 ;; esac
case "$(uname -m)" in x86_64|amd64) architecture=x86_64 ;; aarch64|arm64) architecture=arm64 ;; *) printf 'Unsupported architecture.\n' >&2; exit 2 ;; esac
package_name="ape-$version-$platform-$architecture"
package_dir="$project_dir/dist/$package_name"
if [[ -e "$package_dir" ]]; then printf 'Output exists: %s\n' "$package_dir" >&2; exit 2; fi
exe=
make_command="${MAKE:-make}"
if [[ "$platform" == windows ]]; then exe=.exe; fi
"$make_command" all
"$python_bin" -m PyInstaller --noconfirm --clean --onedir --name ape-import \
  --distpath build/frozen --workpath build/pyinstaller --specpath build \
  --collect-all odf --collect-all openpyxl --collect-all xlrd --collect-all yaml \
  --copy-metadata openpyxl --copy-metadata xlrd --copy-metadata odfpy \
  --copy-metadata PyYAML --copy-metadata defusedxml --copy-metadata et_xmlfile \
  tools/import_data.py
mkdir -p "$package_dir/lib" "$package_dir/docs" "$package_dir/include"
cp build/libvisitio.a "$package_dir/lib/"
cp src/visitio.h "$package_dir/include/"
cp "build/ape$exe" "$package_dir/ape$exe"
cp "build/ape$exe" "$package_dir/visit-ledger$exe"
cp -R build/frozen/ape-import "$package_dir/lib/ape-import"
cp VERSION README.md "$package_dir/"
cp docs/DISTRIBUTION.md docs/DATA_FORMATS.md docs/VALIDATION.md docs/RELEASE_2.2.md "$package_dir/docs/"
cp -R examples "$package_dir/examples"
if [[ "$platform" == windows ]]; then
  cp packaging/APE.cmd "$package_dir/APE.cmd"
else
  cp packaging/install.sh "$package_dir/install.sh"
  cp scripts/ape-docker.sh "$package_dir/ape-docker.sh"
  cp packaging/APE.command "$package_dir/APE.command"
  chmod +x "$package_dir/ape" "$package_dir/install.sh" "$package_dir/ape-docker.sh" "$package_dir/APE.command"
fi
"$python_bin" packaging/licenses.py "$package_dir"
"$python_bin" packaging/checksums.py "$package_dir"
if [[ "$("$package_dir/ape$exe" --version)" != "Visit Ledger $version (APE)" ]]; then
  printf 'Native version does not match VERSION.\n' >&2; exit 2
fi
"$package_dir/ape$exe" stats --input "$project_dir/examples/visits.json" --format json > build/package-smoke.json
"$python_bin" -c 'import json; assert len(json.load(open("build/package-smoke.json"))) == 2'
if [[ "$platform" != windows ]]; then COPYFILE_DISABLE=1 tar -czf "dist/$package_name.tar.gz" -C dist "$package_name"; fi
"$python_bin" - "$package_dir" <<'PY'
from pathlib import Path
import sys,zipfile,os
root=Path(sys.argv[1])
with zipfile.ZipFile(Path(str(root)+'.zip'), 'w', zipfile.ZIP_DEFLATED) as archive:
    for path in sorted(root.rglob('*')):
        relative=path.relative_to(root.parent).as_posix()
        if path.is_symlink():
            info=zipfile.ZipInfo(relative);info.create_system=3;info.external_attr=0o120777 << 16
            archive.writestr(info,os.readlink(path))
        elif path.is_file():
            archive.write(path, relative)
PY
printf 'Ready: dist/%s\n' "$package_name"
