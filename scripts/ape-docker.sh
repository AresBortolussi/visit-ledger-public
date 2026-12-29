#!/usr/bin/env bash
set -euo pipefail
working_dir="$(pwd -P)"
script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
version_file="$script_dir/VERSION"
[[ -f "$version_file" ]] || version_file="$script_dir/../VERSION"
image="${APE_DOCKER_IMAGE:-ape:$(tr -d '\r\n' < "$version_file")}"
if ! command -v docker >/dev/null 2>&1; then printf 'Docker is not installed or not in PATH. Use the portable native package instead.\n' >&2; exit 2; fi
# Docker --mount is a CSV record: escape complete fields, including commas/quotes.
escaped_dir="${working_dir//\"/\"\"}"
mount_spec="type=bind,\"source=$escaped_dir\",\"target=$escaped_dir\""
terminal=(-i)
if [[ -t 0 && -t 1 ]]; then terminal=(-it); fi
exec docker run --rm "${terminal[@]}" \
  --mount "$mount_spec" --workdir "$working_dir" \
  --user "$(id -u):$(id -g)" --env HOME=/tmp --env TMPDIR=/tmp \
  --network none --cap-drop ALL --security-opt no-new-privileges:true \
  --read-only --tmpfs /tmp:rw,nosuid,nodev,size=256m \
  "$image" "$@"
