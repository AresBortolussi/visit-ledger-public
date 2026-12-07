#!/usr/bin/env bash
set -euo pipefail
package_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
installation_prefix="${HOME}/.local"
if [[ "${1:-}" == '--prefix' && $# == 2 ]]; then installation_prefix="$2"
elif [[ $# != 0 ]]; then printf 'Usage: install.sh [--prefix ABSOLUTE_DIRECTORY]\n' >&2; exit 2; fi
if [[ "$installation_prefix" != /* ]]; then printf 'The installation prefix must be absolute.\n' >&2; exit 2; fi
version="$(tr -d '\r\n' < "$package_dir/VERSION")"
installation_target="$installation_prefix/lib/ape-$version"
launcher="$installation_prefix/bin/ape"
if [[ -L "$launcher" ]] && [[ "$(readlink "$launcher")" == "$installation_target/ape" ]]; then
  printf 'Already installed: %s\n' "$launcher"; exit 0
fi
if [[ -e "$launcher" || -L "$launcher" ]]; then
  if [[ ! -L "$launcher" ]]; then printf 'Refusing to replace an existing program: %s\n' "$launcher" >&2; exit 2; fi
  case "$(readlink "$launcher")" in "$installation_prefix"/lib/ape-*/ape) ;; *) printf 'Refusing to replace an unrelated symlink.\n' >&2; exit 2 ;; esac
fi
if [[ -e "$installation_target" ]]; then printf 'Version directory already exists: %s\n' "$installation_target" >&2; exit 2; fi
mkdir -p "$installation_prefix/lib" "$installation_prefix/bin"
staging_dir="$(mktemp -d "$installation_prefix/lib/.ape-install-XXXXXX")"
trap 'rm -rf -- "$staging_dir"' EXIT
cp -R "$package_dir/." "$staging_dir/"
mv -- "$staging_dir" "$installation_target"
ln -sfn -- "$installation_target/ape" "$launcher"
printf 'Installed: %s\nRun it directly, or add %s/bin to PATH.\n' "$launcher" "$installation_prefix"
