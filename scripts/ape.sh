#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
make -s -C "$project_dir" all
export APE_IMPORTER="$project_dir/scripts/import-source.sh"
if [[ "${1:-}" == "import" ]]; then
  shift
  exec python3 "$project_dir/tools/import_data.py" "$@"
fi
exec "$project_dir/build/ape" "$@"

